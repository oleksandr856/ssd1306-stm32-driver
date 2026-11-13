#pragma once

#include <stdint.h>
#include <stddef.h>

#include "ssd1306_conf.h"

#include "stm32f4xx_hal.h"
#include "stm32f4xx_hal_gpio.h"

typedef enum{
	Black = 0x00,
	White = 0x01
} SSD1306_COLOR;

typedef struct{
	SPI_HandleTypeDef* hspi;
	GPIO_TypeDef* cs_port;
	uint16_t cs_pin;
	GPIO_TypeDef* dc_port;
	uint16_t dc_pin;
	GPIO_TypeDef* res_port;
	uint16_t res_pin;

	uint8_t width;
	uint8_t height;

	uint8_t CursorX;
	uint8_t CursorY;
	uint8_t StartX;
	uint8_t IsInitialized;
	uint8_t DisplayOn;
	volatile uint8_t dma_is_busy;

	uint8_t* draw_buffer;
	uint8_t* dma_buffer;
} SSD1306_t;

typedef struct {
	const uint8_t width;
	const uint8_t height;
	const uint16_t *const data;
    const uint8_t *const char_width;
} SSD1306_Font_t;

typedef struct {
	uint8_t x;
	uint8_t y;
} SSD1306_VERTEX;

static inline void SSD1306_CS_HIGH(SSD1306_t* dev){
	dev->cs_port->BSRR = dev->cs_pin;
}

static inline void SSD1306_CS_LOW(SSD1306_t* dev){
	dev->cs_port->BSRR = dev->cs_pin << 16;
}

static inline void SSD1306_DC_DATA(SSD1306_t* dev){
	dev->dc_port->BSRR = dev->dc_pin;
}

static inline void SSD1306_DC_CMD(SSD1306_t* dev){
	dev->dc_port->BSRR = dev->dc_pin << 16;
}

static inline void SSD1306_RESET_HIGH(SSD1306_t* dev){
	dev->res_port->BSRR = dev->res_pin;
}

static inline void SSD1306_RESET_LOW(SSD1306_t* dev){
	dev->res_port->BSRR = dev->res_pin << 16;
}

static inline void SSD1306_DELAY(uint16_t ms){
	HAL_Delay(ms);
}

static inline uint16_t SSD1306_GET_BUFFER_SIZE(SSD1306_t* dev){
    return (dev->width * dev->height) / 8;
}

void ssd1306_Init(SSD1306_t* dev);
void ssd1306_Fill(SSD1306_t* dev, SSD1306_COLOR color);
void ssd1306_UpdateScreen(SSD1306_t* dev);
void ssd1306_CopyBuffer(SSD1306_t* dev);
void ssd1306_DrawPixel(SSD1306_t* dev, uint8_t x, uint8_t y, SSD1306_COLOR color);
uint8_t ssd1306_WriteChar(SSD1306_t* dev, char ch, SSD1306_Font_t font, SSD1306_COLOR color);
uint8_t ssd1306_WriteString(SSD1306_t* dev, char* str, SSD1306_Font_t font, SSD1306_COLOR color);
void ssd1306_SetCursor(SSD1306_t* dev, uint8_t x, uint8_t y);
void ssd1306_DrawLine(SSD1306_t* dev, uint8_t x1, uint8_t y1, uint8_t x2, uint8_t y2, SSD1306_COLOR color);
void ssd1306_DrawRectangle(SSD1306_t* dev, uint8_t x1, uint8_t y1, uint8_t x2, uint8_t y2, SSD1306_COLOR color);
void ssd1306_FillRectangle(SSD1306_t* dev, uint8_t x1, uint8_t y1, uint8_t x2, uint8_t y2, SSD1306_COLOR color);
void ssd1306_DrawPolyLine(SSD1306_t* dev, SSD1306_VERTEX* vertex, uint8_t vertices, SSD1306_COLOR color);
void ssd1306_DrawArc(SSD1306_t* dev, uint8_t x, uint8_t y, uint16_t radius, uint16_t start_angle, uint16_t sweep, SSD1306_COLOR color);
void ssd1306_DrawCircle(SSD1306_t* dev, uint8_t x, uint8_t y, uint16_t radius, SSD1306_COLOR color);
void ssd1306_FillCircle(SSD1306_t* dev, uint8_t x,uint8_t y,uint8_t radius,SSD1306_COLOR color);


void ssd1306_SetDisplayOn(SSD1306_t* dev, uint8_t state);
void ssd1306_SetContrast(SSD1306_t* dev, uint8_t value);


void ssd1306_Reset(SSD1306_t* dev);
void ssd1306_WriteCommand(SSD1306_t* dev, uint8_t cmd);
void ssd1306_WriteData(SSD1306_t* dev, uint8_t* buffer, size_t buffer_size);
