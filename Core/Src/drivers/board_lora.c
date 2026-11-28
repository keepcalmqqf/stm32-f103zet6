#include "board_lora.h"
#include "board_pins.h"

extern SPI_HandleTypeDef hspi1;

void Board_LoRa_Init(void)
{
  HAL_GPIO_WritePin(BOARD_LORA_TXEN_GPIO_PORT, BOARD_LORA_TXEN_PIN, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(BOARD_LORA_RXEN_GPIO_PORT, BOARD_LORA_RXEN_PIN, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(BOARD_LORA_CS_GPIO_PORT, BOARD_LORA_CS_PIN, GPIO_PIN_SET);
  HAL_GPIO_WritePin(BOARD_LORA_RST_GPIO_PORT, BOARD_LORA_RST_PIN, GPIO_PIN_SET);
  HAL_Delay(10U);
}

uint8_t Board_LoRa_ReadReg(uint8_t address)
{
  uint8_t tx[2] = {address & 0x7FU, 0U};
  uint8_t rx[2] = {0};

  HAL_GPIO_WritePin(BOARD_LORA_CS_GPIO_PORT, BOARD_LORA_CS_PIN, GPIO_PIN_RESET);
  HAL_SPI_TransmitReceive(&hspi1, tx, rx, sizeof(tx), 100U);
  HAL_GPIO_WritePin(BOARD_LORA_CS_GPIO_PORT, BOARD_LORA_CS_PIN, GPIO_PIN_SET);
  return rx[1];
}

void Board_LoRa_WriteReg(uint8_t address, uint8_t value)
{
  uint8_t tx[2] = {address | 0x80U, value};

  HAL_GPIO_WritePin(BOARD_LORA_CS_GPIO_PORT, BOARD_LORA_CS_PIN, GPIO_PIN_RESET);
  HAL_SPI_Transmit(&hspi1, tx, sizeof(tx), 100U);
  HAL_GPIO_WritePin(BOARD_LORA_CS_GPIO_PORT, BOARD_LORA_CS_PIN, GPIO_PIN_SET);
}