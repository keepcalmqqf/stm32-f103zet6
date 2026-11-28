#include "board_uart.h"

#include <stdarg.h>
#include <stdio.h>

UART_HandleTypeDef huart1;
UART_HandleTypeDef huart2;

void Board_UART1_Init(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_USART1_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

  gpio.Pin = BOARD_USART1_TX_PIN;
  gpio.Mode = GPIO_MODE_AF_PP;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(BOARD_USART1_TX_GPIO_PORT, &gpio);

  gpio.Pin = BOARD_USART1_RX_PIN;
  gpio.Mode = GPIO_MODE_INPUT;
  gpio.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(BOARD_USART1_RX_GPIO_PORT, &gpio);

  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200U;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
}

void Board_UART2_Init(uint32_t baudRate)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_USART2_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

  gpio.Pin = BOARD_USART2_TX_PIN;
  gpio.Mode = GPIO_MODE_AF_PP;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(BOARD_USART2_TX_GPIO_PORT, &gpio);

  gpio.Pin = BOARD_USART2_RX_PIN;
  gpio.Mode = GPIO_MODE_INPUT;
  gpio.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(BOARD_USART2_RX_GPIO_PORT, &gpio);

  huart2.Instance = USART2;
  huart2.Init.BaudRate = baudRate;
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
}

void Board_UART_Print(UART_HandleTypeDef *uart, const char *text)
{
  uint16_t length = (uint16_t)strlen(text);

  (void)HAL_UART_Transmit(uart, (const uint8_t *)text, length, 100U);
}

void Board_UART_Printf(UART_HandleTypeDef *uart, const char *format, ...)
{
  char text[192];
  va_list args;
  int length;

  va_start(args, format);
  length = vsnprintf(text, sizeof(text), format, args);
  va_end(args);

  if (length < 0)
  {
    return;
  }
  if ((size_t)length >= sizeof(text))
  {
    length = (int)sizeof(text) - 1;
  }

  (void)HAL_UART_Transmit(uart, (const uint8_t *)text, (uint16_t)length, 100U);
}
