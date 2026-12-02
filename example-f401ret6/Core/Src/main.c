/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "ssd1306.h"
#include <string.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define RX_BUFF_SIZE 128
#define TX_BUFF_SIZE 80
#define SCREEN_W     128
#define SCREEN_H     64
#define MAX_RADIUS   142
#define MAX_TEXT_LEN 100
#define STR_HELPER(x) #x
#define STR(x) STR_HELPER(x)
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
SPI_HandleTypeDef hspi1;
DMA_HandleTypeDef hdma_spi1_tx;

UART_HandleTypeDef huart2;
DMA_HandleTypeDef hdma_usart2_rx;
DMA_HandleTypeDef hdma_usart2_tx;

/* USER CODE BEGIN PV */
uint8_t rx_buffer[RX_BUFF_SIZE];
uint8_t tx_buffer[TX_BUFF_SIZE];
volatile uint8_t command_is_ready = 0;
volatile uint8_t dma_is_busy = 0;
volatile uint8_t len = 0;
volatile uint8_t discard_until_eol = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_SPI1_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */
void CLI_Print(const char* msg);
void Process_command(SSD1306_t* dev, char* cmd);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_SPI1_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */


  HAL_UARTEx_ReceiveToIdle_DMA(&huart2, rx_buffer, RX_BUFF_SIZE - 1);
  __HAL_DMA_DISABLE_IT(&hdma_usart2_rx, DMA_IT_HT);

  static uint8_t screen1_buf[128 * 64 / 8] = {0};
  static uint8_t screen2_buf[128 * 64 / 8] = {0};

  SSD1306_t display1 = {
      .hspi = &hspi1,
      .cs_port = GPIOB,
      .cs_pin = GPIO_PIN_2,
      .dc_port = GPIOB,
      .dc_pin = GPIO_PIN_1,
      .res_port = GPIOB,
      .res_pin = GPIO_PIN_0,
      .width = 128,
      .height = 64,
      .draw_buffer = screen1_buf,
	  .dma_buffer = screen2_buf
  };

  if(!ssd1306_Init(&display1)){
      Error_Handler();
  }

  ssd1306_Fill(&display1, Black);
  ssd1306_UpdateScreen(&display1);
  ssd1306_CopyBuffer(&display1);

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
	  if(command_is_ready){
		  if (len >= RX_BUFF_SIZE) len = RX_BUFF_SIZE - 1;

		  uint8_t last = (len > 0) ? rx_buffer[len - 1] : 0;
		  uint8_t ends_with_eol = (last == '\n' || last == '\r');

		  rx_buffer[len] = '\0';

		  if(discard_until_eol){
	          if(ends_with_eol){
	        	  discard_until_eol = 0;
	          }
	      }else if(len == RX_BUFF_SIZE - 1 && !ends_with_eol){
	          CLI_Print("Command too long\r\n");
	          discard_until_eol = 1;
	      }else{
	          while (len > 0 && (rx_buffer[len - 1] == '\n' || rx_buffer[len - 1] == '\r' || rx_buffer[len - 1] == ' ')) {
	              rx_buffer[--len] = '\0';
	          }
	          if (len > 0) {
	              Process_command(&display1, (char*)rx_buffer);
	          }
	      }

	      command_is_ready = 0;
	      HAL_UARTEx_ReceiveToIdle_DMA(&huart2, rx_buffer, RX_BUFF_SIZE - 1);
	      __HAL_DMA_DISABLE_IT(&hdma_usart2_rx, DMA_IT_HT);
	  }

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE2);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief SPI1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI1_Init(void)
{

  /* USER CODE BEGIN SPI1_Init 0 */

  /* USER CODE END SPI1_Init 0 */

  /* USER CODE BEGIN SPI1_Init 1 */

  /* USER CODE END SPI1_Init 1 */
  /* SPI1 parameter configuration*/
  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 10;
  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI1_Init 2 */

  /* USER CODE END SPI1_Init 2 */

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA2_CLK_ENABLE();
  __HAL_RCC_DMA1_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA1_Stream5_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Stream5_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Stream5_IRQn);
  /* DMA1_Stream6_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Stream6_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Stream6_IRQn);
  /* DMA2_Stream3_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA2_Stream3_IRQn, 1, 0);
  HAL_NVIC_EnableIRQ(DMA2_Stream3_IRQn);

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, SSD1306_RES_Pin|SSD1306_DC_Pin|SSD1306_CS_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pins : SSD1306_RES_Pin SSD1306_DC_Pin SSD1306_CS_Pin */
  GPIO_InitStruct.Pin = SSD1306_RES_Pin|SSD1306_DC_Pin|SSD1306_CS_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart) {
    if (huart->Instance == huart2.Instance) {
    	dma_is_busy = 0;
        HAL_UARTEx_ReceiveToIdle_DMA(&huart2, rx_buffer, RX_BUFF_SIZE - 1);
        __HAL_DMA_DISABLE_IT(&hdma_usart2_rx, DMA_IT_HT);
    }
}

void HAL_UARTEx_RxEventCallback (UART_HandleTypeDef * huart, uint16_t Size){
	if(huart->Instance == huart2.Instance){
		if(!command_is_ready){
			len = Size;
			command_is_ready = 1;
		}
	}
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart) {
    if (huart->Instance == huart2.Instance) {
        dma_is_busy = 0;
    }
}

void CLI_Print(const char* msg){
	uint32_t start = HAL_GetTick();
	while(dma_is_busy){
	    if(HAL_GetTick() - start > 50) return;
	}
	size_t msg_len = strlen(msg);

	if (msg_len >= TX_BUFF_SIZE) {
		msg_len = TX_BUFF_SIZE - 1;
	}

    memcpy(tx_buffer, msg, msg_len);
    dma_is_busy = 1;
    if(HAL_UART_Transmit_DMA(&huart2, tx_buffer, msg_len) != HAL_OK){
    	dma_is_busy = 0;
    }
}

void CLI_Printf(const char* fmt, ...){
	char buf[TX_BUFF_SIZE];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(buf, sizeof(buf), fmt, ap);
	va_end(ap);
	CLI_Print(buf);
}

static int check_x(int v){
	if(v < 0 || v >= SCREEN_W){
		CLI_Printf("Error: x=%d, must be 0..%d\r\n", v, SCREEN_W - 1);
		return 0;
	}
	return 1;
}

static int check_y(int v){
	if(v < 0 || v >= SCREEN_H){
		CLI_Printf("Error: y=%d, must be 0..%d\r\n", v, SCREEN_H - 1);
		return 0;
	}
	return 1;
}

static int check_r(int v){
	if(v < 0 || v > MAX_RADIUS){
		CLI_Printf("Error: r=%d, must be 0..%d\r\n", v, MAX_RADIUS);
		return 0;
	}
	return 1;
}

static int check_angle(int v){
	if(v < 0 || v > 360){
		CLI_Printf("Error: angle=%d, must be 0..360\r\n", v);
		return 0;
	}
	return 1;
}

static void refresh(SSD1306_t* dev, const char* done_msg){
	ssd1306_UpdateScreen(dev);
	ssd1306_CopyBuffer(dev);
	CLI_Print(done_msg);
}

static const char* const help_lines[] = {
	"Commands (x: 0..127, y: 0..63):\r\n",
	"  clear\r\n",
	"  contrast <0..255>\r\n",
	"  print <x> <y> <text, max " STR(MAX_TEXT_LEN) " chars> (use \\n for new line)\r\n",
	"  draw line <x1> <y1> <x2> <y2>\r\n",
	"  draw rectangle <x1> <y1> <x2> <y2>\r\n",
	"  fill rectangle <x1> <y1> <x2> <y2>\r\n",
	"  draw arc <x> <y> <r> <start> <sweep>\r\n",
	"  draw circle <x> <y> <r>\r\n",
	"  fill circle <x> <y> <r>\r\n",
};

static void unescape(char* s){
	char* r = s;
	char* w = s;
	while(*r){
		if(r[0] == '\\' && r[1] == 'n'){
			*w++ = '\n';
			r += 2;
		}else if(r[0] == '\\' && r[1] == '\\'){
			*w++ = '\\';
			r += 2;
		}else{
			*w++ = *r++;
		}
	}
	*w = '\0';
}

void Process_command(SSD1306_t* dev, char* cmd){
	int val, val1, val2, val3, val4, val5;
	int pos = 0;
	char text[MAX_TEXT_LEN + 1];

	if(strcmp(cmd, "help") == 0){
		for(size_t i = 0; i < sizeof(help_lines) / sizeof(help_lines[0]); i++){
			CLI_Print(help_lines[i]);
		}
	}
	else if(strcmp(cmd, "clear") == 0){
		ssd1306_Fill(dev, Black);
		refresh(dev, "OK: screen cleared\r\n");
	}
	else if(sscanf(cmd, "contrast %d %n", &val, &pos) == 1 && cmd[pos] == '\0'){
		if(val < 0 || val > 255){
			CLI_Printf("Error: contrast=%d, must be 0..255\r\n", val);
			return;
		}
		ssd1306_SetContrast(dev, val);
		CLI_Print("OK: contrast changed\r\n");
	}
	else if(sscanf(cmd, "print %d %d %" STR(MAX_TEXT_LEN) "[^\n] %n", &val1, &val2, text, &pos) == 3 && cmd[pos] == '\0'){
		if(!check_x(val1) || !check_y(val2)) return;
		unescape(text);
		ssd1306_SetCursor(dev, val1, val2);
		uint8_t fits = ssd1306_WriteString(dev, text, Font_6x8, White);
		refresh(dev, fits ? "OK: text printed\r\n"
		                  : "Warning: text cut off by screen edge\r\n");
	}
	else if(sscanf(cmd, "draw line %d %d %d %d %n", &val1, &val2, &val3, &val4, &pos) == 4 && cmd[pos] == '\0'){
		if(!check_x(val1) || !check_y(val2) || !check_x(val3) || !check_y(val4)) return;
		ssd1306_DrawLine(dev, val1, val2, val3, val4, White);
		refresh(dev, "OK: line drawn\r\n");
	}
	else if(sscanf(cmd, "draw rectangle %d %d %d %d %n", &val1, &val2, &val3, &val4, &pos) == 4 && cmd[pos] == '\0'){
		if(!check_x(val1) || !check_y(val2) || !check_x(val3) || !check_y(val4)) return;
		ssd1306_DrawRectangle(dev, val1, val2, val3, val4, White);
		refresh(dev, "OK: rectangle drawn\r\n");
	}
	else if(sscanf(cmd, "fill rectangle %d %d %d %d %n", &val1, &val2, &val3, &val4, &pos) == 4 && cmd[pos] == '\0'){
		if(!check_x(val1) || !check_y(val2) || !check_x(val3) || !check_y(val4)) return;
		ssd1306_FillRectangle(dev, val1, val2, val3, val4, White);
		refresh(dev, "OK: rectangle filled\r\n");
	}
	else if(sscanf(cmd, "draw arc %d %d %d %d %d %n", &val1, &val2, &val3, &val4, &val5, &pos) == 5 && cmd[pos] == '\0'){
		if(!check_x(val1) || !check_y(val2) || !check_r(val3) ||
		   !check_angle(val4) || !check_angle(val5)) return;
		ssd1306_DrawArc(dev, val1, val2, val3, val4, val5, White);
		refresh(dev, "OK: arc drawn\r\n");
	}
	else if(sscanf(cmd, "draw circle %d %d %d %n", &val1, &val2, &val3, &pos) == 3 && cmd[pos] == '\0'){
		if(!check_x(val1) || !check_y(val2) || !check_r(val3)) return;
		ssd1306_DrawCircle(dev, val1, val2, val3, White);
		refresh(dev, "OK: circle drawn\r\n");
	}
	else if(sscanf(cmd, "fill circle %d %d %d %n", &val1, &val2, &val3, &pos) == 3 && cmd[pos] == '\0'){
		if(!check_x(val1) || !check_y(val2) || !check_r(val3)) return;
		ssd1306_FillCircle(dev, val1, val2, val3, White);
		refresh(dev, "OK: circle filled\r\n");
	}
	else if(strncmp(cmd, "print ", 5) == 0){
		CLI_Print("Usage: print <x> <y> <text, max " STR(MAX_TEXT_LEN) " chars>\r\n");
	}
	else{
		CLI_Print("Unknown or malformed command, type 'help'\r\n");
	}
}
/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
