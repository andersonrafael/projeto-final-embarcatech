/**
 * Driver VL53L0X - Sensor de Distância Time-of-Flight
 * Interface I2C
 */

#ifndef VL53L0X_H
#define VL53L0X_H

#include "hardware/i2c.h"
#include <stdint.h>

// Endereço I2C padrão do VL53L0X
#define VL53L0X_ADDRESS 0x29

// Registradores principais
#define VL53L0X_REG_IDENTIFICATION_MODEL_ID        0xC0
#define VL53L0X_REG_SYSRANGE_START                 0x00
#define VL53L0X_REG_RESULT_RANGE_STATUS            0x14
#define VL53L0X_REG_RESULT_INTERRUPT_STATUS        0x13

typedef struct {
    i2c_inst_t *i2c;
    uint8_t address;
    uint16_t io_timeout;
    bool did_timeout;
} vl53l0x_t;

/**
 * Inicializa o VL53L0X
 * @param sensor Ponteiro para estrutura VL53L0X
 * @param i2c Interface I2C
 * @return 0 se sucesso, -1 se erro
 */
int vl53l0x_init(vl53l0x_t *sensor, i2c_inst_t *i2c);

/**
 * Configura o sensor para medições contínuas
 * @param sensor Ponteiro para estrutura VL53L0X
 * @return 0 se sucesso, -1 se erro
 */
int vl53l0x_start_continuous(vl53l0x_t *sensor);

/**
 * Lê a distância medida
 * @param sensor Ponteiro para estrutura VL53L0X
 * @param distance_mm Ponteiro para armazenar distância em mm
 * @return 0 se sucesso, -1 se erro
 */
int vl53l0x_read_distance(vl53l0x_t *sensor, uint16_t *distance_mm);

/**
 * Para medições contínuas
 * @param sensor Ponteiro para estrutura VL53L0X
 */
void vl53l0x_stop_continuous(vl53l0x_t *sensor);

/**
 * Define timeout para operações I2C
 * @param sensor Ponteiro para estrutura VL53L0X
 * @param timeout Timeout em ms
 */
void vl53l0x_set_timeout(vl53l0x_t *sensor, uint16_t timeout);

#endif // VL53L0X_H
