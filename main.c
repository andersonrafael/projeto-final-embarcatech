/**
 * Plataforma IoT de Monitoramento Ativo com Estabilização e Detecção de Proximidade
 * Autor: Francisco Anderson Rafael da Silva
 * Data: 12 de Janeiro de 2026
 * 
 * Firmware para Bitdoglab (Raspberry Pi Pico W) com FreeRTOS
 */

#include <stdio.h>
#include <string.h>
#include <math.h>
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "hardware/i2c.h"
#include "hardware/pwm.h"
#include "hardware/gpio.h"

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"

// Bibliotecas dos drivers (devem ser incluídas)
#include "mpu6050.h"
#include "vl53l0x.h"
#include "ssd1306.h"
#include "mqtt_client.h"

// ========== CONFIGURAÇÕES ==========

// Pinos I2C
#define I2C_PORT i2c0
#define I2C_SDA_PIN 4
#define I2C_SCL_PIN 5
#define I2C_FREQ 400000

// Pino Servo (PWM)
#define SERVO_PIN 15
#define SERVO_FREQ 50 // 50Hz para SG90

// Pino Buzzer
#define BUZZER_PIN 16

// Wi-Fi
#define WIFI_SSID "SEU_WIFI_SSID"
#define WIFI_PASSWORD "SUA_SENHA_WIFI"

// MQTT
#define MQTT_BROKER_IP "192.168.1.100"
#define MQTT_BROKER_PORT 1883
#define MQTT_CLIENT_ID "plataforma_iot_001"
#define MQTT_USERNAME "usuario"
#define MQTT_PASSWORD "senha"

// Tópicos MQTT
#define TOPIC_INCLINACAO_X "plataforma/inclinacao/x"
#define TOPIC_INCLINACAO_Y "plataforma/inclinacao/y"
#define TOPIC_DISTANCIA "plataforma/distancia"
#define TOPIC_ALERTA "plataforma/alerta"
#define TOPIC_STATUS "plataforma/status"

// Limites críticos
#define ANGULO_CRITICO 30.0f // graus
#define DISTANCIA_CRITICA 100 // mm

// Prioridades das tarefas
#define PRIORITY_MPU6050 (tskIDLE_PRIORITY + 3)
#define PRIORITY_VL53L0X (tskIDLE_PRIORITY + 2)
#define PRIORITY_SERVO (tskIDLE_PRIORITY + 3)
#define PRIORITY_DISPLAY (tskIDLE_PRIORITY + 1)
#define PRIORITY_BUZZER (tskIDLE_PRIORITY + 2)
#define PRIORITY_MQTT (tskIDLE_PRIORITY + 1)

// ========== ESTRUTURAS DE DADOS ==========

typedef struct {
    float angle_x;
    float angle_y;
    float angle_z;
    uint32_t timestamp;
} imu_data_t;

typedef struct {
    uint16_t distance_mm;
    uint32_t timestamp;
} distance_data_t;

typedef struct {
    bool alerta_inclinacao;
    bool alerta_proximidade;
    uint32_t timestamp;
} alert_status_t;

typedef struct {
    imu_data_t imu;
    distance_data_t distance;
    alert_status_t alerts;
} system_state_t;

// ========== VARIÁVEIS GLOBAIS ==========

// Estado do sistema
static system_state_t g_system_state = {0};

// Semáforos e Mutexes
static SemaphoreHandle_t xMutexSystemState;
static SemaphoreHandle_t xSemaphoreWifiConnected;

// Filas
static QueueHandle_t xQueueIMU;
static QueueHandle_t xQueueDistance;
static QueueHandle_t xQueueAlerts;
static QueueHandle_t xQueueServoControl;

// ========== INICIALIZAÇÃO DO HARDWARE ==========

void hardware_init(void) {
    stdio_init_all();
    
    // Inicializa I2C
    i2c_init(I2C_PORT, I2C_FREQ);
    gpio_set_function(I2C_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(I2C_SDA_PIN);
    gpio_pull_up(I2C_SCL_PIN);
    
    // Inicializa PWM para Servo
    gpio_set_function(SERVO_PIN, GPIO_FUNC_PWM);
    uint slice_num = pwm_gpio_to_slice_num(SERVO_PIN);
    pwm_config config = pwm_get_default_config();
    pwm_config_set_clkdiv(&config, 64.0f);
    pwm_config_set_wrap(&config, 39062); // 50Hz (125MHz / 64 / 39062.5 ≈ 50Hz)
    pwm_init(slice_num, &config, true);
    
    // Inicializa Buzzer
    gpio_init(BUZZER_PIN);
    gpio_set_dir(BUZZER_PIN, GPIO_OUT);
    gpio_put(BUZZER_PIN, 0);
}

// ========== FUNÇÕES DE CONTROLE DO SERVO ==========

void servo_set_angle(float angle) {
    // SG90: 0° = 1ms pulse, 90° = 1.5ms, 180° = 2ms
    // Para 50Hz (20ms período): wrap = 39062
    // 1ms = 1953, 2ms = 3906
    
    if (angle < 0) angle = 0;
    if (angle > 180) angle = 180;
    
    uint16_t pulse_width = 1953 + (angle / 180.0f) * 1953;
    uint slice_num = pwm_gpio_to_slice_num(SERVO_PIN);
    pwm_set_gpio_level(SERVO_PIN, pulse_width);
}

// ========== FILTRO COMPLEMENTAR ==========

void complementary_filter(float accel_angle, float gyro_rate, float *filtered_angle, float dt) {
    const float alpha = 0.98f;
    *filtered_angle = alpha * (*filtered_angle + gyro_rate * dt) + (1.0f - alpha) * accel_angle;
}

// ========== TAREFAS DO FREERTOS ==========

/**
 * Tarefa de Leitura do MPU6050
 * Lê acelerômetro e giroscópio, calcula ângulos de inclinação
 */
void task_mpu6050(void *pvParameters) {
    mpu6050_t mpu;
    imu_data_t imu_data;
    
    // Inicializa MPU6050
    if (mpu6050_init(&mpu, I2C_PORT, MPU6050_ADDRESS) != 0) {
        printf("[MPU6050] Erro na inicialização!\n");
        vTaskDelete(NULL);
    }
    
    printf("[MPU6050] Inicializado com sucesso\n");
    
    float filtered_angle_x = 0.0f;
    float filtered_angle_y = 0.0f;
    TickType_t last_wake_time = xTaskGetTickCount();
    const TickType_t frequency = pdMS_TO_TICKS(20); // 50Hz
    
    while (1) {
        int16_t accel[3], gyro[3];
        
        // Lê dados brutos
        if (mpu6050_read_accel(&mpu, accel) == 0 && 
            mpu6050_read_gyro(&mpu, gyro) == 0) {
            
            // Converte para unidades físicas
            float ax = accel[0] / 16384.0f; // ±2g
            float ay = accel[1] / 16384.0f;
            float az = accel[2] / 16384.0f;
            
            float gx = gyro[0] / 131.0f; // ±250°/s
            float gy = gyro[1] / 131.0f;
            float gz = gyro[2] / 131.0f;
            
            // Calcula ângulos do acelerômetro
            float accel_angle_x = atan2(ay, sqrt(ax*ax + az*az)) * 180.0f / M_PI;
            float accel_angle_y = atan2(-ax, sqrt(ay*ay + az*az)) * 180.0f / M_PI;
            
            // Aplica filtro complementar
            float dt = 0.02f; // 20ms
            complementary_filter(accel_angle_x, gx, &filtered_angle_x, dt);
            complementary_filter(accel_angle_y, gy, &filtered_angle_y, dt);
            
            // Atualiza dados
            imu_data.angle_x = filtered_angle_x;
            imu_data.angle_y = filtered_angle_y;
            imu_data.angle_z = gz;
            imu_data.timestamp = xTaskGetTickCount();
            
            // Envia para fila
            xQueueSend(xQueueIMU, &imu_data, 0);
            
            // Atualiza estado global
            if (xSemaphoreTake(xMutexSystemState, portMAX_DELAY)) {
                g_system_state.imu = imu_data;
                xSemaphoreGive(xMutexSystemState);
            }
        }
        
        vTaskDelayUntil(&last_wake_time, frequency);
    }
}

/**
 * Tarefa de Controle do Servo SG90
 * Estabiliza a plataforma baseado nos dados do MPU6050
 */
void task_servo_control(void *pvParameters) {
    imu_data_t imu_data;
    float target_angle = 90.0f; // Posição neutra
    
    printf("[SERVO] Tarefa iniciada\n");
    servo_set_angle(target_angle);
    
    while (1) {
        if (xQueueReceive(xQueueIMU, &imu_data, portMAX_DELAY)) {
            // Algoritmo de estabilização
            // Ajusta o servo para compensar a inclinação
            float correction = imu_data.angle_y * 0.5f; // Ganho proporcional
            target_angle = 90.0f + correction;
            
            // Limita o ângulo
            if (target_angle < 0) target_angle = 0;
            if (target_angle > 180) target_angle = 180;
            
            servo_set_angle(target_angle);
        }
    }
}

/**
 * Tarefa de Leitura do VL53L0X
 * Mede distância continuamente
 */
void task_vl53l0x(void *pvParameters) {
    vl53l0x_t sensor;
    distance_data_t distance_data;
    
    // Inicializa VL53L0X
    if (vl53l0x_init(&sensor, I2C_PORT) != 0) {
        printf("[VL53L0X] Erro na inicialização!\n");
        vTaskDelete(NULL);
    }
    
    printf("[VL53L0X] Inicializado com sucesso\n");
    
    TickType_t last_wake_time = xTaskGetTickCount();
    const TickType_t frequency = pdMS_TO_TICKS(100); // 10Hz
    
    while (1) {
        uint16_t distance_mm;
        
        if (vl53l0x_read_distance(&sensor, &distance_mm) == 0) {
            distance_data.distance_mm = distance_mm;
            distance_data.timestamp = xTaskGetTickCount();
            
            // Envia para fila
            xQueueSend(xQueueDistance, &distance_data, 0);
            
            // Atualiza estado global
            if (xSemaphoreTake(xMutexSystemState, portMAX_DELAY)) {
                g_system_state.distance = distance_data;
                xSemaphoreGive(xMutexSystemState);
            }
        }
        
        vTaskDelayUntil(&last_wake_time, frequency);
    }
}

/**
 * Tarefa de Interface com Display OLED
 * Atualiza display com informações do sistema
 */
void task_display(void *pvParameters) {
    ssd1306_t display;
    char buffer[32];
    
    // Inicializa SSD1306
    if (ssd1306_init(&display, I2C_PORT, SSD1306_ADDRESS) != 0) {
        printf("[DISPLAY] Erro na inicialização!\n");
        vTaskDelete(NULL);
    }
    
    printf("[DISPLAY] Inicializado com sucesso\n");
    ssd1306_clear(&display);
    
    while (1) {
        if (xSemaphoreTake(xMutexSystemState, portMAX_DELAY)) {
            ssd1306_clear(&display);
            
            // Linha 1: Título
            ssd1306_draw_string(&display, 0, 0, "Plataforma IoT", 1, true);
            
            // Linha 2-3: Ângulos
            snprintf(buffer, sizeof(buffer), "X:%.1f Y:%.1f", 
                     g_system_state.imu.angle_x, 
                     g_system_state.imu.angle_y);
            ssd1306_draw_string(&display, 0, 16, buffer, 1, true);
            
            // Linha 4: Distância
            snprintf(buffer, sizeof(buffer), "Dist: %umm", 
                     g_system_state.distance.distance_mm);
            ssd1306_draw_string(&display, 0, 32, buffer, 1, true);
            
            // Linha 5: Alertas
            if (g_system_state.alerts.alerta_inclinacao || 
                g_system_state.alerts.alerta_proximidade) {
                ssd1306_draw_string(&display, 0, 48, "ALERTA ATIVO!", 1, true);
            } else {
                ssd1306_draw_string(&display, 0, 48, "Status: OK", 1, true);
            }
            
            ssd1306_update(&display);
            xSemaphoreGive(xMutexSystemState);
        }
        
        vTaskDelay(pdMS_TO_TICKS(200)); // Atualiza a 5Hz
    }
}

/**
 * Tarefa de Alerta Sonoro (Buzzer)
 * Ativa buzzer em condições críticas
 */
void task_buzzer(void *pvParameters) {
    alert_status_t alerts;
    bool buzzer_state = false;
    
    printf("[BUZZER] Tarefa iniciada\n");
    
    while (1) {
        if (xQueueReceive(xQueueAlerts, &alerts, portMAX_DELAY)) {
            if (alerts.alerta_inclinacao || alerts.alerta_proximidade) {
                // Padrão de beep intermitente
                for (int i = 0; i < 3; i++) {
                    gpio_put(BUZZER_PIN, 1);
                    vTaskDelay(pdMS_TO_TICKS(100));
                    gpio_put(BUZZER_PIN, 0);
                    vTaskDelay(pdMS_TO_TICKS(100));
                }
            } else {
                gpio_put(BUZZER_PIN, 0);
            }
        }
    }
}

/**
 * Tarefa de Monitoramento de Alertas
 * Verifica condições críticas e dispara alertas
 */
void task_alert_monitor(void *pvParameters) {
    alert_status_t alerts = {0};
    
    printf("[ALERT] Tarefa de monitoramento iniciada\n");
    
    while (1) {
        if (xSemaphoreTake(xMutexSystemState, portMAX_DELAY)) {
            // Verifica inclinação crítica
            float angle_magnitude = sqrt(
                g_system_state.imu.angle_x * g_system_state.imu.angle_x +
                g_system_state.imu.angle_y * g_system_state.imu.angle_y
            );
            
            alerts.alerta_inclinacao = (angle_magnitude > ANGULO_CRITICO);
            
            // Verifica proximidade crítica
            alerts.alerta_proximidade = 
                (g_system_state.distance.distance_mm < DISTANCIA_CRITICA);
            
            alerts.timestamp = xTaskGetTickCount();
            
            // Atualiza estado global
            g_system_state.alerts = alerts;
            
            xSemaphoreGive(xMutexSystemState);
            
            // Envia para fila do buzzer
            xQueueSend(xQueueAlerts, &alerts, 0);
        }
        
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

/**
 * Tarefa de Comunicação MQTT
 * Publica dados dos sensores via MQTT
 */
void task_mqtt(void *pvParameters) {
    mqtt_client_t client;
    char payload[128];
    
    printf("[MQTT] Aguardando conexão Wi-Fi...\n");
    
    // Aguarda conexão Wi-Fi
    xSemaphoreTake(xSemaphoreWifiConnected, portMAX_DELAY);
    
    printf("[MQTT] Conectando ao broker...\n");
    
    // Inicializa cliente MQTT com TLS
    mqtt_client_config_t config = {
        .broker_ip = MQTT_BROKER_IP,
        .broker_port = MQTT_BROKER_PORT,
        .client_id = MQTT_CLIENT_ID,
        .username = MQTT_USERNAME,
        .password = MQTT_PASSWORD,
        .use_tls = true
    };
    
    if (mqtt_client_init(&client, &config) != 0) {
        printf("[MQTT] Erro ao conectar ao broker!\n");
        vTaskDelete(NULL);
    }
    
    printf("[MQTT] Conectado ao broker com sucesso\n");
    
    while (1) {
        if (xSemaphoreTake(xMutexSystemState, portMAX_DELAY)) {
            // Publica inclinação X
            snprintf(payload, sizeof(payload), 
                     "{\"angle\":%.2f,\"timestamp\":%lu}", 
                     g_system_state.imu.angle_x,
                     g_system_state.imu.timestamp);
            mqtt_client_publish(&client, TOPIC_INCLINACAO_X, payload);
            
            // Publica inclinação Y
            snprintf(payload, sizeof(payload), 
                     "{\"angle\":%.2f,\"timestamp\":%lu}", 
                     g_system_state.imu.angle_y,
                     g_system_state.imu.timestamp);
            mqtt_client_publish(&client, TOPIC_INCLINACAO_Y, payload);
            
            // Publica distância
            snprintf(payload, sizeof(payload), 
                     "{\"distance\":%u,\"timestamp\":%lu}", 
                     g_system_state.distance.distance_mm,
                     g_system_state.distance.timestamp);
            mqtt_client_publish(&client, TOPIC_DISTANCIA, payload);
            
            // Publica status de alerta
            snprintf(payload, sizeof(payload), 
                     "{\"inclinacao\":%s,\"proximidade\":%s,\"timestamp\":%lu}",
                     g_system_state.alerts.alerta_inclinacao ? "true" : "false",
                     g_system_state.alerts.alerta_proximidade ? "true" : "false",
                     g_system_state.alerts.timestamp);
            mqtt_client_publish(&client, TOPIC_ALERTA, payload);
            
            xSemaphoreGive(xMutexSystemState);
        }
        
        vTaskDelay(pdMS_TO_TICKS(1000)); // Publica a cada 1s
    }
}

/**
 * Tarefa de Gerenciamento Wi-Fi
 * Conecta e mantém conexão Wi-Fi
 */
void task_wifi(void *pvParameters) {
    printf("[WiFi] Iniciando conexão...\n");
    
    if (cyw43_arch_init()) {
        printf("[WiFi] Falha ao inicializar CYW43!\n");
        vTaskDelete(NULL);
    }
    
    cyw43_arch_enable_sta_mode();
    
    while (1) {
        printf("[WiFi] Conectando a %s...\n", WIFI_SSID);
        
        if (cyw43_arch_wifi_connect_timeout_ms(WIFI_SSID, WIFI_PASSWORD, 
            CYW43_AUTH_WPA2_AES_PSK, 30000) == 0) {
            
            printf("[WiFi] Conectado com sucesso!\n");
            
            // Sinaliza que Wi-Fi está conectado
            xSemaphoreGive(xSemaphoreWifiConnected);
            
            // Mantém conexão
            while (cyw43_wifi_link_status(&cyw43_state, CYW43_ITF_STA) == CYW43_LINK_UP) {
                vTaskDelay(pdMS_TO_TICKS(5000));
            }
            
            printf("[WiFi] Conexão perdida. Reconectando...\n");
        } else {
            printf("[WiFi] Falha na conexão. Tentando novamente em 10s...\n");
            vTaskDelay(pdMS_TO_TICKS(10000));
        }
    }
}

// ========== MAIN ==========

int main(void) {
    // Inicializa hardware
    hardware_init();
    
    printf("\n===========================================\n");
    printf("Plataforma IoT de Monitoramento Ativo\n");
    printf("Autor: Francisco Anderson Rafael da Silva\n");
    printf("===========================================\n\n");
    
    // Cria semáforos e mutexes
    xMutexSystemState = xSemaphoreCreateMutex();
    xSemaphoreWifiConnected = xSemaphoreCreateBinary();
    
    // Cria filas
    xQueueIMU = xQueueCreate(10, sizeof(imu_data_t));
    xQueueDistance = xQueueCreate(10, sizeof(distance_data_t));
    xQueueAlerts = xQueueCreate(5, sizeof(alert_status_t));
    xQueueServoControl = xQueueCreate(5, sizeof(float));
    
    // Cria tarefas
    xTaskCreate(task_wifi, "WiFi", 1024, NULL, tskIDLE_PRIORITY + 1, NULL);
    xTaskCreate(task_mpu6050, "MPU6050", 512, NULL, PRIORITY_MPU6050, NULL);
    xTaskCreate(task_vl53l0x, "VL53L0X", 512, NULL, PRIORITY_VL53L0X, NULL);
    xTaskCreate(task_servo_control, "Servo", 256, NULL, PRIORITY_SERVO, NULL);
    xTaskCreate(task_display, "Display", 512, NULL, PRIORITY_DISPLAY, NULL);
    xTaskCreate(task_alert_monitor, "AlertMonitor", 256, NULL, PRIORITY_BUZZER, NULL);
    xTaskCreate(task_buzzer, "Buzzer", 256, NULL, PRIORITY_BUZZER, NULL);
    xTaskCreate(task_mqtt, "MQTT", 1024, NULL, PRIORITY_MQTT, NULL);
    
    printf("[MAIN] Iniciando FreeRTOS scheduler...\n");
    
    // Inicia o scheduler do FreeRTOS
    vTaskStartScheduler();
    
    // Nunca deve chegar aqui
    while (1) {
        tight_loop_contents();
    }
    
    return 0;
}
