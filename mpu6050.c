/**
 * Implementação do driver MPU6050
 */

#include "mpu6050.h"
#include "pico/stdlib.h"
#include <stdio.h>

// Funções auxiliares para I2C
static int mpu6050_write_byte(mpu6050_t *mpu, uint8_t reg, uint8_t data) {
    uint8_t buffer[2] = {reg, data};
    int result = i2c_write_blocking(mpu->i2c, mpu->address, buffer, 2, false);
    return (result == 2) ? 0 : -1;
}

static int mpu6050_read_bytes(mpu6050_t *mpu, uint8_t reg, uint8_t *data, size_t len) {
    int result = i2c_write_blocking(mpu->i2c, mpu->address, &reg, 1, true);
    if (result != 1) return -1;
    
    result = i2c_read_blocking(mpu->i2c, mpu->address, data, len, false);
    return (result == (int)len) ? 0 : -1;
}

int mpu6050_init(mpu6050_t *mpu, i2c_inst_t *i2c, uint8_t address) {
    mpu->i2c = i2c;
    mpu->address = address;
    
    // Verifica comunicação
    uint8_t who_am_i;
    if (mpu6050_read_bytes(mpu, MPU6050_REG_WHO_AM_I, &who_am_i, 1) != 0) {
        printf("[MPU6050] Erro na comunicação I2C\n");
        return -1;
    }
    
    if (who_am_i != 0x68) {
        printf("[MPU6050] WHO_AM_I inválido: 0x%02X (esperado 0x68)\n", who_am_i);
        return -1;
    }
    
    // Acorda o sensor (sai do modo sleep)
    if (mpu6050_write_byte(mpu, MPU6050_REG_PWR_MGMT_1, 0x00) != 0) {
        printf("[MPU6050] Erro ao acordar o sensor\n");
        return -1;
    }
    
    sleep_ms(100); // Aguarda estabilização
    
    // Configura acelerômetro (±2g)
    if (mpu6050_write_byte(mpu, MPU6050_REG_ACCEL_CONFIG, MPU6050_ACCEL_RANGE_2G) != 0) {
        printf("[MPU6050] Erro ao configurar acelerômetro\n");
        return -1;
    }
    
    // Configura giroscópio (±250°/s)
    if (mpu6050_write_byte(mpu, MPU6050_REG_GYRO_CONFIG, MPU6050_GYRO_RANGE_250) != 0) {
        printf("[MPU6050] Erro ao configurar giroscópio\n");
        return -1;
    }
    
    printf("[MPU6050] Inicializado (WHO_AM_I: 0x%02X)\n", who_am_i);
    return 0;
}

int mpu6050_read_accel(mpu6050_t *mpu, int16_t accel[3]) {
    uint8_t data[6];
    
    if (mpu6050_read_bytes(mpu, MPU6050_REG_ACCEL_XOUT_H, data, 6) != 0) {
        return -1;
    }
    
    accel[0] = (int16_t)((data[0] << 8) | data[1]); // X
    accel[1] = (int16_t)((data[2] << 8) | data[3]); // Y
    accel[2] = (int16_t)((data[4] << 8) | data[5]); // Z
    
    return 0;
}

int mpu6050_read_gyro(mpu6050_t *mpu, int16_t gyro[3]) {
    uint8_t data[6];
    
    if (mpu6050_read_bytes(mpu, MPU6050_REG_GYRO_XOUT_H, data, 6) != 0) {
        return -1;
    }
    
    gyro[0] = (int16_t)((data[0] << 8) | data[1]); // X
    gyro[1] = (int16_t)((data[2] << 8) | data[3]); // Y
    gyro[2] = (int16_t)((data[4] << 8) | data[5]); // Z
    
    return 0;
}

int mpu6050_read_temp(mpu6050_t *mpu, float *temp) {
    uint8_t data[2];
    
    if (mpu6050_read_bytes(mpu, 0x41, data, 2) != 0) {
        return -1;
    }
    
    int16_t raw_temp = (int16_t)((data[0] << 8) | data[1]);
    *temp = (raw_temp / 340.0f) + 36.53f;
    
    return 0;
}
