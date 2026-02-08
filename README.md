# Plataforma IoT de Monitoramento Ativo com Estabilização e Detecção de Proximidade

**Autor:** Francisco Anderson Rafael da Silva  
**Data:** 12 de Janeiro de 2026  
**Plataforma:** Bitdoglab (Raspberry Pi Pico W)

## 📋 Descrição do Projeto

Sistema IoT embarcado que utiliza sensores de movimento (MPU6050) e proximidade (VL53L0X) para monitorar e estabilizar ativamente uma plataforma, com comunicação MQTT para monitoramento remoto.

## 🔧 Componentes de Hardware

- **Raspberry Pi Pico W (Bitdoglab)** - Microcontrolador principal
- **MPU6050** - Sensor de aceleração e giroscópio (6 eixos)
- **VL53L0X** - Sensor de distância Time-of-Flight
- **Servo SG90** - Atuador para estabilização
- **Display OLED SSD1306** - Interface visual local (128x64)
- **Buzzer** - Alertas sonoros

## 🏗️ Arquitetura do Firmware

### Sistema Operacional
- **FreeRTOS** - Gerenciamento multitarefa em tempo real

### Tarefas Principais

1. **task_mpu6050** (50Hz) - Leitura do sensor de inclinação
   - Aplica filtro complementar para estabilidade
   - Calcula ângulos de inclinação (pitch/roll)
   
2. **task_servo_control** - Controle do servo motor
   - Algoritmo de estabilização proporcional
   - Responde aos dados do MPU6050
   
3. **task_vl53l0x** (10Hz) - Medição de distância
   - Detecção de proximidade contínua
   
4. **task_display** (5Hz) - Atualização do OLED
   - Exibe ângulos, distância e status
   
5. **task_alert_monitor** - Monitoramento de condições críticas
   - Verifica limites de inclinação (>30°)
   - Verifica proximidade crítica (<100mm)
   
6. **task_buzzer** - Alertas sonoros
   - Padrão intermitente em condições críticas
   
7. **task_mqtt** (1Hz) - Comunicação IoT
   - Publica dados em formato JSON
   - Suporte a TLS/SSL
   
8. **task_wifi** - Gerenciamento de conectividade
   - Reconexão automática

## 📡 Comunicação MQTT

### Tópicos

- `plataforma/inclinacao/x` - Ângulo de inclinação no eixo X
- `plataforma/inclinacao/y` - Ângulo de inclinação no eixo Y
- `plataforma/distancia` - Distância medida em mm
- `plataforma/alerta` - Status de alertas
- `plataforma/status` - Status geral do sistema

### Formato dos Dados (JSON)

```json
{
  "angle": 15.32,
  "timestamp": 123456
}
```

### Segurança Implementada

✅ Autenticação (usuário/senha)  
✅ TLS/SSL para criptografia  
✅ Tópicos hierárquicos com controle de acesso  
⚠️ OTA (planejado para versões futuras)

## 🔌 Conexões I2C

| Dispositivo | Endereço I2C | SDA | SCL |
|-------------|--------------|-----|-----|
| MPU6050     | 0x68         | GP4 | GP5 |
| VL53L0X     | 0x29         | GP4 | GP5 |
| SSD1306     | 0x3C         | GP4 | GP5 |

## 🎛️ Pinos GPIO

- **Servo Motor (PWM):** GP15
- **Buzzer:** GP16
- **I2C SDA:** GP4
- **I2C SCL:** GP5

## 🛠️ Compilação

### Pré-requisitos

1. **Pico SDK** instalado e configurado
2. **FreeRTOS Kernel** (baixe em https://github.com/FreeRTOS/FreeRTOS-Kernel)
3. **CMake** (versão 3.13 ou superior)
4. **ARM GCC Toolchain**

### Configuração do Ambiente

```bash
# Configure a variável de ambiente do Pico SDK
export PICO_SDK_PATH=/caminho/para/pico-sdk

# Clone o FreeRTOS Kernel no diretório do projeto
git clone https://github.com/FreeRTOS/FreeRTOS-Kernel.git
```

### Compilar o Projeto

```bash
# Crie diretório de build
mkdir build
cd build

# Configure o CMake
cmake ..

# Compile
make -j4
```

O arquivo `plataforma_iot.uf2` será gerado no diretório `build/`.

## 📤 Upload para a Pico W

1. Conecte a Raspberry Pi Pico W ao computador segurando o botão **BOOTSEL**
2. Copie o arquivo `plataforma_iot.uf2` para o drive que aparecer
3. O dispositivo reiniciará automaticamente

## ⚙️ Configuração

Edite as seguintes constantes no arquivo `main.c`:

```c
// Wi-Fi
#define WIFI_SSID "SEU_WIFI_SSID"
#define WIFI_PASSWORD "SUA_SENHA_WIFI"

// MQTT Broker
#define MQTT_BROKER_IP "192.168.1.100"
#define MQTT_BROKER_PORT 1883
#define MQTT_USERNAME "usuario"
#define MQTT_PASSWORD "senha"

// Limites Críticos
#define ANGULO_CRITICO 30.0f      // graus
#define DISTANCIA_CRITICA 100     // mm
```

## 🐛 Debug

### Via UART
A saída de debug está configurada para UART (pinos TX/RX padrão da Pico):
- Baud rate: 115200
- Conecte um conversor USB-Serial para visualizar logs

### Via USB
Também está habilitada a saída USB CDC para debug via porta USB nativa.

## 📊 Monitoramento

### Dashboard Local (Display OLED)
Exibe em tempo real:
- Ângulos de inclinação (X e Y)
- Distância medida
- Status de alertas

### Dashboard Remoto (MQTT)
Recomenda-se usar:
- **Node-RED** para visualização
- **Mosquitto** como broker MQTT
- **Grafana** para gráficos históricos

Exemplo de configuração Node-RED:
1. Adicione nó MQTT In
2. Configure tópicos `plataforma/#`
3. Use nó Dashboard para visualização

## 🔒 Segurança

### Credenciais
⚠️ **IMPORTANTE:** Nunca comite credenciais no código!

Considere:
- Arquivo de configuração separado (`.gitignore`)
- Variáveis de ambiente
- Armazenamento seguro na flash

### TLS/SSL
Para produção, configure certificados adequados:
```c
// Adicione certificados CA no código
const char *ca_cert = "-----BEGIN CERTIFICATE-----\n...";
```

## 📈 Performance

### Taxas de Atualização
- MPU6050: 50Hz (20ms)
- VL53L0X: 10Hz (100ms)
- Display: 5Hz (200ms)
- MQTT: 1Hz (1000ms)

### Uso de Memória
- Stack total: ~12KB
- Heap: 32KB
- Buffer display: 1KB

## 🧪 Testes

### Teste de Inclinação
1. Incline a plataforma gradualmente
2. Observe correção do servo
3. Verifique alerta acima de 30°

### Teste de Proximidade
1. Aproxime objeto do sensor VL53L0X
2. Verifique leitura no display
3. Confirme alerta abaixo de 100mm

### Teste MQTT
```bash
# Subscreva aos tópicos
mosquitto_sub -h 192.168.1.100 -t "plataforma/#" -v

# Deve ver mensagens como:
# plataforma/inclinacao/x {"angle":15.32,"timestamp":123456}
```

## 🚀 Próximos Passos

- [ ] Implementar OTA (Over-The-Air) updates
- [ ] Dashboard web completo
- [ ] Calibração automática do MPU6050
- [ ] Controle PID avançado para estabilização
- [ ] Suporte a múltiplos servos
- [ ] Log em SD card
- [ ] Modo de economia de energia

## 📚 Referências

1. [Pico SDK Documentation](https://www.raspberrypi.com/documentation/pico-sdk/)
2. [FreeRTOS Documentation](https://www.freertos.org/Documentation/RTOS_book.html)
3. [MPU6050 Datasheet](https://invensense.tdk.com/products/motion-tracking/6-axis/mpu-6050/)
4. [VL53L0X Datasheet](https://www.st.com/en/imaging-and-photonics-solutions/vl53l0x.html)
5. [MQTT Protocol Specification](https://mqtt.org/mqtt-specification/)

videos demostrativos: 
video 1: https://drive.google.com/file/d/16mrfWZINzeJ3vME8omcu5sLR9TH5kh3e/view?usp=drive_link
video 2: https://drive.google.com/file/d/1QM-4wkLY13PkV6VKnGWw3AtkANddZqJm/view?usp=drive_link


## 📄 Licença

Este projeto é desenvolvido para fins educacionais como parte do Projeto Final - Fase 2.

---

**Desenvolvido com ❤️ na Bitdoglab**
