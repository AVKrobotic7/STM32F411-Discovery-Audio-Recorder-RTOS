#ifndef __ST7735_RTOS_H
#define __ST7735_RTOS_H

#include "main.h"

// Пины SPI4 управления дисплеем (Порт E)
#define LCD_CS_PORT   GPIOE
#define LCD_CS_PIN    GPIO_PIN_11
#define LCD_DC_PORT   GPIOE
#define LCD_DC_PIN    GPIO_PIN_13
#define LCD_RST_PORT  GPIOE
#define LCD_RST_PIN   GPIO_PIN_15

#define ST7735_WIDTH  128
#define ST7735_HEIGHT 160

// Палитра 16-бит RGB565
#define BLACK   0x0000
#define BLUE    0x001F
#define RED     0xF800
#define GREEN   0x07E0
#define WHITE   0xFFFF
#define YELLOW  0xFFE0

void ST7735_Init(SPI_HandleTypeDef *hspi);
void ST7735_FillScreen(uint16_t color);
void ST7735_WriteString(uint16_t x, uint16_t y, const char* str, uint16_t color, uint16_t bg);
// Додайте цей рядок у файл st7735_rtos.h до інших прототипів (наприклад, під функцією FillScreen)
void ST7735_DrawRectangle(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);


#endif
