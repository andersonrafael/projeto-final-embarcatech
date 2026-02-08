/**
 * Implementação do driver VL53L0X
 * Baseado na biblioteca Pololu VL53L0X
 */

#include "vl53l0x.h"
#include "pico/stdlib.h"
#include <stdio.h>

// Funções auxiliares I2C
static int vl53l0x_write_reg(vl53l0x_t *sensor, uint8_t reg, uint8_t value) {
    uint8_t data[2] = {reg, value};
    int result = i2c_write_blocking(sensor->i2c, sensor->address, data, 2, false);
    return (result == 2) ? 0 : -1;
}

static int vl53l0x_write_reg16(vl53l0x_t *sensor, uint8_t reg, uint16_t value) {
    uint8_t data[3] = {reg, (uint8_t)(value >> 8), (uint8_t)(value & 0xFF)};
    int result = i2c_write_blocking(sensor->i2c, sensor->address, data, 3, false);
    return (result == 3) ? 0 : -1;
}

static int vl53l0x_read_reg(vl53l0x_t *sensor, uint8_t reg, uint8_t *value) {
    int result = i2c_write_blocking(sensor->i2c, sensor->address, &reg, 1, true);
    if (result != 1) return -1;
    
    result = i2c_read_blocking(sensor->i2c, sensor->address, value, 1, false);
    return (result == 1) ? 0 : -1;
}

static int vl53l0x_read_reg16(vl53l0x_t *sensor, uint8_t reg, uint16_t *value) {
    uint8_t data[2];
    int result = i2c_write_blocking(sensor->i2c, sensor->address, &reg, 1, true);
    if (result != 1) return -1;
    
    result = i2c_read_blocking(sensor->i2c, sensor->address, data, 2, false);
    if (result != 2) return -1;
    
    *value = (data[0] << 8) | data[1];
    return 0;
}

int vl53l0x_init(vl53l0x_t *sensor, i2c_inst_t *i2c) {
    sensor->i2c = i2c;
    sensor->address = VL53L0X_ADDRESS;
    sensor->io_timeout = 500; // 500ms padrão
    sensor->did_timeout = false;
    
    // Verifica modelo
    uint8_t model_id;
    if (vl53l0x_read_reg(sensor, VL53L0X_REG_IDENTIFICATION_MODEL_ID, &model_id) != 0) {
        printf("[VL53L0X] Erro na comunicação I2C\n");
        return -1;
    }
    
    if (model_id != 0xEE) {
        printf("[VL53L0X] Model ID inválido: 0x%02X (esperado 0xEE)\n", model_id);
        return -1;
    }
    
    // Inicialização básica do sensor
    // Baseado na sequência de inicialização do VL53L0X API
    
    // Configuração inicial
    vl53l0x_write_reg(sensor, 0x88, 0x00);
    vl53l0x_write_reg(sensor, 0x80, 0x01);
    vl53l0x_write_reg(sensor, 0xFF, 0x01);
    vl53l0x_write_reg(sensor, 0x00, 0x00);
    vl53l0x_write_reg(sensor, 0xFF, 0x00);
    vl53l0x_write_reg(sensor, 0x09, 0x00);
    vl53l0x_write_reg(sensor, 0x10, 0x00);
    vl53l0x_write_reg(sensor, 0x11, 0x00);
    vl53l0x_write_reg(sensor, 0x24, 0x01);
    vl53l0x_write_reg(sensor, 0x25, 0xFF);
    vl53l0x_write_reg(sensor, 0x75, 0x00);
    vl53l0x_write_reg(sensor, 0xFF, 0x01);
    vl53l0x_write_reg(sensor, 0x4E, 0x2C);
    vl53l0x_write_reg(sensor, 0x48, 0x00);
    vl53l0x_write_reg(sensor, 0x30, 0x20);
    vl53l0x_write_reg(sensor, 0xFF, 0x00);
    
    // Configura modo de alta precisão
    vl53l0x_write_reg(sensor, 0x30, 0x09);
    
    sleep_ms(100);
    
    printf("[VL53L0X] Inicializado (Model ID: 0x%02X)\n", model_id);
    return 0;
}

int vl53l0x_start_continuous(vl53l0x_t *sensor) {
    // Configura medição contínua com período de 33ms
    vl53l0x_write_reg16(sensor, 0x04, 0); // Inter-measurement period
    vl53l0x_write_reg(sensor, VL53L0X_REG_SYSRANGE_START, 0x02);
    return 0;
}

void vl53l0x_stop_continuous(vl53l0x_t *sensor) {
    vl53l0x_write_reg(sensor, VL53L0X_REG_SYSRANGE_START, 0x01);
}

int vl53l0x_read_distance(vl53l0x_t *sensor, uint16_t *distance_mm) {
    // Inicia medição única
    vl53l0x_write_reg(sensor, 0x80, 0x01);
    vl53l0x_write_reg(sensor, 0xFF, 0x01);
    vl53l0x_write_reg(sensor, 0x00, 0x00);
    vl53l0x_write_reg(sensor, 0x91, 0x3C);
    vl53l0x_write_reg(sensor, 0x00, 0x01);
    vl53l0x_write_reg(sensor, 0xFF, 0x00);
    vl53l0x_write_reg(sensor, 0x80, 0x00);
    
    vl53l0x_write_reg(sensor, VL53L0X_REG_SYSRANGE_START, 0x01);
    
    // Aguarda medição completar
    uint8_t status;
    uint32_t start_time = to_ms_since_boot(get_absolute_time());
    
    do {
        vl53l0x_read_reg(sensor, VL53L0X_REG_RESULT_RANGE_STATUS, &status);
        
        if (sensor->io_timeout > 0 && 
            (to_ms_since_boot(get_absolute_time()) - start_time) > sensor->io_timeout) {
            sensor->did_timeout = true;
            return -1;
        }
    } while ((status & 0x01) == 0);
    
    // Lê resultado
    uint16_t range;
    vl53l0x_read_reg16(sensor, 0x1E, &range);
    
    *distance_mm = range;
    return 0;
}

void vl53l0x_set_timeout(vl53l0x_t *sensor, uint16_t timeout) {
    sensor->io_timeout = timeout;
}
