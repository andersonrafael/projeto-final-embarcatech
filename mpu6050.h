/**
 * Driver MPU6050 - Acelerômetro e Giroscópio 6-eixos
 * Interface I2C
 */

#ifndef MPU6050_H
#define MPU6050_H

#include "hardware/i2c.h"
#include <stdint.h>

// Endereço I2C do MPU6050
#define MPU6050_ADDRESS 0x68

// Registradores importantes
#define MPU6050_REG_PWR_MGMT_1   0x6B
#define MPU6050_REG_ACCEL_XOUT_H 0x3B
#define MPU6050_REG_GYRO_XOUT_H  0x43
#define MPU6050_REG_WHO_AM_I     0x75
#define MPU6050_REG_ACCEL_CONFIG 0x1C
#define MPU6050_REG_GYRO_CONFIG  0x1B

// Configurações
#define MPU6050_ACCEL_RANGE_2G  0x00
#define MPU6050_GYRO_RANGE_250  0x00

typedef struct {
    i2c_inst_t *i2c;
    uint8_t address;
} mpu6050_t;

/**
 * Inicializa o MPU6050
 * @param mpu Ponteiro para estrutura MPU6050
 * @param i2c Interface I2C
 * @param address Endereço I2C do dispositivo
 * @return 0 se sucesso, -1 se erro
 */
int mpu6050_init(mpu6050_t *mpu, i2c_inst_t *i2c, uint8_t address);

/**
 * Lê dados do acelerômetro
 * @param mpu Ponteiro para estrutura MPU6050
 * @param accel Array de 3 elementos para armazenar X, Y, Z
 * @return 0 se sucesso, -1 se erro
 */
int mpu6050_read_accel(mpu6050_t *mpu, int16_t accel[3]);

/**
 * Lê dados do giroscópio
 * @param mpu Ponteiro para estrutura MPU6050
 * @param gyro Array de 3 elementos para armazenar X, Y, Z
 * @return 0 se sucesso, -1 se erro
 */
int mpu6050_read_gyro(mpu6050_t *mpu, int16_t gyro[3]);

/**
 * Lê temperatura do sensor
 * @param mpu Ponteiro para estrutura MPU6050
 * @param temp Ponteiro para armazenar temperatura em °C
 * @return 0 se sucesso, -1 se erro
 */
int mpu6050_read_temp(mpu6050_t *mpu, float *temp);

#endif // MPU6050_H
