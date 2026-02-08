/**
 * Driver SSD1306 - Display OLED 128x64
 * Interface I2C
 */

#ifndef SSD1306_H
#define SSD1306_H

#include "hardware/i2c.h"
#include <stdint.h>
#include <stdbool.h>

// Endereço I2C padrão
#define SSD1306_ADDRESS 0x3C

// Dimensões do display
#define SSD1306_WIDTH  128
#define SSD1306_HEIGHT 64

// Comandos
#define SSD1306_SETCONTRAST 0x81
#define SSD1306_DISPLAYALLON_RESUME 0xA4
#define SSD1306_DISPLAYALLON 0xA5
#define SSD1306_NORMALDISPLAY 0xA6
#define SSD1306_INVERTDISPLAY 0xA7
#define SSD1306_DISPLAYOFF 0xAE
#define SSD1306_DISPLAYON 0xAF
#define SSD1306_SETDISPLAYOFFSET 0xD3
#define SSD1306_SETCOMPINS 0xDA
#define SSD1306_SETVCOMDETECT 0xDB
#define SSD1306_SETDISPLAYCLOCKDIV 0xD5
#define SSD1306_SETPRECHARGE 0xD9
#define SSD1306_SETMULTIPLEX 0xA8
#define SSD1306_SETLOWCOLUMN 0x00
#define SSD1306_SETHIGHCOLUMN 0x10
#define SSD1306_SETSTARTLINE 0x40
#define SSD1306_MEMORYMODE 0x20
#define SSD1306_COLUMNADDR 0x21
#define SSD1306_PAGEADDR 0x22
#define SSD1306_COMSCANINC 0xC0
#define SSD1306_COMSCANDEC 0xC8
#define SSD1306_SEGREMAP 0xA0
#define SSD1306_CHARGEPUMP 0x8D

typedef struct {
    i2c_inst_t *i2c;
    uint8_t address;
    uint8_t buffer[SSD1306_WIDTH * SSD1306_HEIGHT / 8];
} ssd1306_t;

/**
 * Inicializa o display SSD1306
 * @param display Ponteiro para estrutura SSD1306
 * @param i2c Interface I2C
 * @param address Endereço I2C
 * @return 0 se sucesso, -1 se erro
 */
int ssd1306_init(ssd1306_t *display, i2c_inst_t *i2c, uint8_t address);

/**
 * Limpa o buffer do display
 * @param display Ponteiro para estrutura SSD1306
 */
void ssd1306_clear(ssd1306_t *display);

/**
 * Atualiza o display com o conteúdo do buffer
 * @param display Ponteiro para estrutura SSD1306
 */
void ssd1306_update(ssd1306_t *display);

/**
 * Define um pixel no buffer
 * @param display Ponteiro para estrutura SSD1306
 * @param x Coordenada X
 * @param y Coordenada Y
 * @param on true para acender, false para apagar
 */
void ssd1306_draw_pixel(ssd1306_t *display, int x, int y, bool on);

/**
 * Desenha uma string no buffer
 * @param display Ponteiro para estrutura SSD1306
 * @param x Coordenada X inicial
 * @param y Coordenada Y inicial
 * @param str String a ser desenhada
 * @param size Tamanho da fonte (1 = 8x8)
 * @param on true para texto branco, false para preto
 */
void ssd1306_draw_string(ssd1306_t *display, int x, int y, const char *str, 
                         int size, bool on);

/**
 * Inverte as cores do display
 * @param display Ponteiro para estrutura SSD1306
 * @param invert true para inverter
 */
void ssd1306_invert(ssd1306_t *display, bool invert);

#endif // SSD1306_H
