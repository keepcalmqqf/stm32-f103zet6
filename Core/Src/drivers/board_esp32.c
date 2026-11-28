#include "board_esp32.h"
#include "board_uart.h"
#include "board_pins.h"

void Board_ESP32_Init(void)
{
  Board_UART2_Init(115200U);
  Board_ESP32_Enable(1U);
}

void Board_ESP32_Enable(uint8_t enabled)
{
  HAL_GPIO_WritePin(BOARD_ESP_EN_GPIO_PORT, BOARD_ESP_EN_PIN,
                    enabled ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void Board_ESP32_Send(const uint8_t *data, uint16_t length)
{
  HAL_UART_Transmit(&huart2, data, length, HAL_MAX_DELAY);
}