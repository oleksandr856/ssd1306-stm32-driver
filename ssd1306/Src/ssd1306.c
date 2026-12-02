#include "ssd1306.h"
#include <string.h>
#include <stdlib.h>
#include <math.h>

static SSD1306_t* active_devs[SSD1306_MAX_DEVS];



void ssd1306_Reset(SSD1306_t* dev){
	SSD1306_CS_HIGH(dev);
	SSD1306_RESET_LOW(dev);
	SSD1306_DELAY(10);
	SSD1306_RESET_HIGH(dev);
}

static void ssd1306_WaitDma(SSD1306_t* dev){
    uint32_t start = HAL_GetTick();
    while(dev->dma_is_busy){
        if(HAL_GetTick() - start > 100){
            HAL_SPI_Abort(dev->hspi);
            SSD1306_CS_HIGH(dev);
            dev->dma_is_busy = 0;
            break;
        }
    }
}

void ssd1306_WriteCommand(SSD1306_t* dev, uint8_t cmd){
    ssd1306_WaitDma(dev);
    SSD1306_CS_LOW(dev);
    SSD1306_DC_CMD(dev);
    HAL_SPI_Transmit(dev->hspi, &cmd, 1, HAL_MAX_DELAY);
    SSD1306_CS_HIGH(dev);
}

void ssd1306_WriteData(SSD1306_t* dev, uint8_t* buffer, size_t buffer_size){
	SSD1306_CS_LOW(dev);
	SSD1306_DC_DATA(dev);
	dev->dma_is_busy = 1;

	if(HAL_SPI_Transmit_DMA(dev->hspi, buffer, buffer_size) != HAL_OK){
        SSD1306_CS_HIGH(dev);
        dev->dma_is_busy = 0;
    }
}

void ssd1306_SetDisplayOn(SSD1306_t* dev, uint8_t state){
	uint8_t on = (state != 0);
    ssd1306_WriteCommand(dev, on ? 0xAF : 0xAE);
    dev->DisplayOn = on;
}

void ssd1306_SetContrast(SSD1306_t* dev, uint8_t value){
	ssd1306_WriteCommand(dev, 0x81);
	ssd1306_WriteCommand(dev, value);
}

void ssd1306_Fill(SSD1306_t* dev, SSD1306_COLOR color){
	uint8_t fill_val = (color == Black) ? 0x00 : 0xFF;
	memset(dev->draw_buffer, fill_val, SSD1306_GET_BUFFER_SIZE(dev));
}

uint8_t ssd1306_Init(SSD1306_t* dev){
	uint8_t registered = 0;
	for(uint8_t i = 0; i < SSD1306_MAX_DEVS; i++){
		if(active_devs[i] == dev){
			registered = 1;
			break;
		}else if(active_devs[i] == NULL){
			registered = 1;
			active_devs[i] = dev;
			break;
		}
	}
	if(!registered){
		return 0;
	}

	ssd1306_Reset(dev);

	SSD1306_DELAY(100);

	ssd1306_WriteCommand(dev, 0xAE);

	ssd1306_WriteCommand(dev, 0xA8);
	ssd1306_WriteCommand(dev, dev->height - 1);

	ssd1306_WriteCommand(dev, 0xDA);
	ssd1306_WriteCommand(dev, (dev->height == 64) ? 0x12 : 0x02);

	ssd1306_WriteCommand(dev, 0xD3);
	ssd1306_WriteCommand(dev, 0x00);

	ssd1306_WriteCommand(dev, 0x40);

	ssd1306_WriteCommand(dev, 0xA0);

	ssd1306_WriteCommand(dev, 0xC0);

	ssd1306_SetContrast(dev, 255);

	ssd1306_WriteCommand(dev, 0xA4);

	ssd1306_WriteCommand(dev, 0xA6);

	ssd1306_WriteCommand(dev, 0xD5);
	ssd1306_WriteCommand(dev, 0x80);

	ssd1306_WriteCommand(dev, 0x8D);
	ssd1306_WriteCommand(dev, 0x14);

	ssd1306_WriteCommand(dev, 0x20);
	ssd1306_WriteCommand(dev, 0x00);

	ssd1306_Fill(dev, Black);
	ssd1306_WriteCommand(dev, 0xAF);

	dev->DisplayOn = 1;
	dev->IsInitialized = 1;

    return 1;
}

void ssd1306_UpdateScreen(SSD1306_t* dev){
	ssd1306_WaitDma(dev);

	uint8_t* temp = dev->draw_buffer;
	dev->draw_buffer = dev->dma_buffer;
	dev->dma_buffer = temp;

	ssd1306_WriteCommand(dev, 0x21);
	ssd1306_WriteCommand(dev, 0);
	ssd1306_WriteCommand(dev, dev->width - 1);
	ssd1306_WriteCommand(dev, 0x22);
	ssd1306_WriteCommand(dev, 0);
	ssd1306_WriteCommand(dev, dev->height / 8 - 1);

	ssd1306_WriteData(dev, dev->dma_buffer, SSD1306_GET_BUFFER_SIZE(dev));
}

void ssd1306_CopyBuffer(SSD1306_t* dev){
	memcpy(dev->draw_buffer, dev->dma_buffer, SSD1306_GET_BUFFER_SIZE(dev));
}

void ssd1306_DrawPixel(SSD1306_t* dev, int16_t x, int16_t y, SSD1306_COLOR color){
	if(x < 0 || y < 0 || x >= dev->width || y >= dev->height){
        return;
    }

	if(color == White){
		dev->draw_buffer[x + y/SSD1306_PAGE_HEIGHT * dev->width] |= 1 << (y % SSD1306_PAGE_HEIGHT);
	}else{
		dev->draw_buffer[x + y/SSD1306_PAGE_HEIGHT * dev->width] &= ~(1 << (y % SSD1306_PAGE_HEIGHT));
	}
}

uint8_t ssd1306_WriteChar(SSD1306_t* dev, char ch, SSD1306_Font_t font, SSD1306_COLOR color){
	uint16_t b, i, j;

	if(ch == '\n'){
		if(dev->CursorY + 2 * font.height > dev->height){
			return 0;
		}

		dev->CursorY += font.height;
		dev->CursorX = dev->StartX;
		return 1;
	}
	if(ch < 32 || ch > 126){
		return 0;
	}

	uint8_t ch_width = font.char_width ? font.char_width[ch - 32] : font.width;

	if(dev->CursorX + ch_width > dev->width|| dev->CursorY + font.height > dev->height){
		return 0;
	}

	for(i = 0; i < font.height; i++){
		b = font.data[(ch - 32) * font.height + i];
		for(j = 0; j < ch_width; j++){
			if((1 << (15 - j)) & b){
				ssd1306_DrawPixel(dev, dev->CursorX + j, dev->CursorY + i, (SSD1306_COLOR) color);
			}else{
				ssd1306_DrawPixel(dev, dev->CursorX + j, dev->CursorY + i, (SSD1306_COLOR) !color);
			}
		}
	}

	dev->CursorX += ch_width;

	return 1;
}

uint8_t ssd1306_WriteString(SSD1306_t* dev, const char* str, SSD1306_Font_t font, SSD1306_COLOR color){
	while(*str){
		if(ssd1306_WriteChar(dev, *str, font, color) != 1){
			return 0;
		}
		str++;
	}

	return 1;
}

uint8_t  ssd1306_SetCursor(SSD1306_t* dev, uint8_t x, uint8_t y){
	if(x >= dev->width || y >= dev->height){
		return 0;
	}

	dev->CursorX = x;
	dev->CursorY = y;
	dev->StartX = x;
	return 1;
}

//Bresenham's Line Algorithm
void ssd1306_DrawLine(SSD1306_t* dev, int16_t x1, int16_t y1, int16_t x2, int16_t y2, SSD1306_COLOR color){
	int32_t deltaX = abs(x2 - x1);
	int32_t deltaY = abs(y2 - y1);
    int32_t signX = ((x1 < x2) ? 1 : -1);
    int32_t signY = ((y1 < y2) ? 1 : -1);
    int32_t error = deltaX - deltaY;
    int32_t error2;

    ssd1306_DrawPixel(dev, x2, y2, color);

    while((x1 != x2) || (y1 != y2)) {
        ssd1306_DrawPixel(dev, x1, y1, color);
        error2 = error * 2;
        if(error2 > -deltaY) {
            error -= deltaY;
            x1 += signX;
        }

        if(error2 < deltaX) {
            error += deltaX;
            y1 += signY;
        }
    }
}

void ssd1306_DrawRectangle(SSD1306_t* dev, int16_t x1, int16_t y1, int16_t x2, int16_t y2, SSD1306_COLOR color){
	ssd1306_DrawLine(dev, x1, y1, x2, y1, color);
	ssd1306_DrawLine(dev, x2, y1, x2, y2, color);
	ssd1306_DrawLine(dev, x2, y2, x1, y2, color);
	ssd1306_DrawLine(dev, x1, y2, x1, y1, color);
}

void ssd1306_FillRectangle(SSD1306_t* dev, int16_t x1, int16_t y1, int16_t x2, int16_t y2, SSD1306_COLOR color){
	int16_t startx, endx, starty, endy;

	if(x1 < x2){
		startx = x1;
		endx = x2;
	}else{
		startx = x2;
		endx = x1;
	}

	if(y1 < y2){
		starty = y1;
		endy = y2;
	}else{
		starty = y2;
		endy = y1;
	}

	for(int16_t x = startx; x <= endx; x++){
		for(int16_t y = starty; y <= endy; y++){
			ssd1306_DrawPixel(dev, x, y, color);
		}
	}
}


void ssd1306_DrawPolyLine(SSD1306_t* dev, SSD1306_VERTEX* vertex, uint16_t vertices, SSD1306_COLOR color){
	if(!vertices){
		return;
	}

	for(uint16_t i = 1; i < vertices; i++){
		ssd1306_DrawLine(dev, vertex[i - 1].x, vertex[i - 1].y, vertex[i].x, vertex[i].y, color);
	}
}

#define DEG_TO_RAD 0.01745329252f

static float ssd1306_DegToRad(float par_deg){
	return (par_deg * DEG_TO_RAD);
}

static uint16_t ssd1306_NormTo0_360(uint16_t par_deg){
	uint16_t deg = par_deg % 360;

	if(deg == 0 && par_deg != 0){
		deg = 360;
	}

	return deg;
}

void ssd1306_DrawArc(SSD1306_t* dev, int16_t x, int16_t y, uint16_t radius, uint16_t start_angle, uint16_t sweep, SSD1306_COLOR color){
	int16_t xp1, yp1, xp2, yp2;

	uint16_t start = ssd1306_NormTo0_360(start_angle);
	uint16_t angle = ssd1306_NormTo0_360(sweep);

	uint16_t sections = ((uint32_t)angle * radius) / 200 + 1;
	if(sections > 180) sections = 180;

	float step = ssd1306_DegToRad(angle) / sections;
	float rad = ssd1306_DegToRad(start);

	xp1 = x + (int16_t)lroundf(cosf(rad) * radius);
    yp1 = y + (int16_t)lroundf(sinf(rad) * radius);

	for(uint16_t  i = 0; i < sections; i++){
		rad += step;
		if(i == sections - 1){
			rad = ssd1306_DegToRad(start + angle);
		}

		xp2 = x + (int16_t)lroundf(cosf(rad) * radius);
        yp2 = y + (int16_t)lroundf(sinf(rad) * radius);

		ssd1306_DrawLine(dev, xp1, yp1, xp2, yp2, color);

		xp1 = xp2;
		yp1 = yp2;
	}
}

void ssd1306_DrawCircle(SSD1306_t* dev, int16_t x, int16_t y, uint16_t radius, SSD1306_COLOR color){
	ssd1306_DrawArc(dev, x, y, radius, 0, 360, color);
}

void ssd1306_FillCircle(SSD1306_t* dev, int16_t x, int16_t y, uint16_t radius, SSD1306_COLOR color){
    int32_t dx = -radius;
    int32_t dy = 0;
    int32_t err = 2 - 2 * radius;
    int32_t e2;

    do {
    	for (int32_t px = x + dx; px <= x - dx; px++) {
   	        ssd1306_DrawPixel(dev, px, y + dy, color);
   	        ssd1306_DrawPixel(dev, px, y - dy, color);
   	    }

        e2 = err;

        if (e2 <= dy) {
            dy++;
            err += dy * 2 + 1;

            if (-dx == dy && e2 <= dx) {
                e2 = 0;
            }
        }

        if (e2 > dx) {
            dx++;
            err += dx * 2 + 1;
        }

    } while (dx <= 0);
}

void HAL_SPI_TxCpltCallback(SPI_HandleTypeDef* hspi){
	for(uint8_t i = 0; i < SSD1306_MAX_DEVS; i++){
		if(active_devs[i] != NULL && hspi->Instance == active_devs[i]->hspi->Instance){
			while(__HAL_SPI_GET_FLAG(active_devs[i]->hspi, SPI_FLAG_BSY));

			SSD1306_CS_HIGH(active_devs[i]);
			active_devs[i]->dma_is_busy = 0;
			break;
		}
	}
}

void HAL_SPI_ErrorCallback(SPI_HandleTypeDef* hspi){
    for(uint8_t i = 0; i < SSD1306_MAX_DEVS; i++){
        if(active_devs[i] != NULL && hspi->Instance == active_devs[i]->hspi->Instance){
            SSD1306_CS_HIGH(active_devs[i]);
            active_devs[i]->dma_is_busy = 0;
            break;
        }
    }
}
