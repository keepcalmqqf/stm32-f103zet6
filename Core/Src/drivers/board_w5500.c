#include "board_w5500.h"
#include "board_spi.h"

void Board_W5500_Init(void)
{
  Board_SPI2_Init();
  HAL_GPIO_WritePin(BOARD_W5500_RST_GPIO_PORT, BOARD_W5500_RST_PIN, GPIO_PIN_RESET);
  HAL_Delay(10U);
  HAL_GPIO_WritePin(BOARD_W5500_RST_GPIO_PORT, BOARD_W5500_RST_PIN, GPIO_PIN_SET);
  HAL_Delay(10U);
}

uint8_t Board_W5500_ReadReg(uint16_t address)
{
  uint8_t tx[3] = {(uint8_t)(address >> 8), (uint8_t)address, 0U};
  uint8_t rx[3] = {0};

  HAL_GPIO_WritePin(BOARD_W5500_CS_GPIO_PORT, BOARD_W5500_CS_PIN, GPIO_PIN_RESET);
  HAL_SPI_TransmitReceive(&hspi2, tx, rx, sizeof(tx), 100U);
  HAL_GPIO_WritePin(BOARD_W5500_CS_GPIO_PORT, BOARD_W5500_CS_PIN, GPIO_PIN_SET);
  return rx[2];
}

void Board_W5500_WriteReg(uint16_t address, uint8_t value)
{
  uint8_t tx[3] = {(uint8_t)(address >> 8), (uint8_t)address, value};

  HAL_GPIO_WritePin(BOARD_W5500_CS_GPIO_PORT, BOARD_W5500_CS_PIN, GPIO_PIN_RESET);
  HAL_SPI_Transmit(&hspi2, tx, sizeof(tx), 100U);
  HAL_GPIO_WritePin(BOARD_W5500_CS_GPIO_PORT, BOARD_W5500_CS_PIN, GPIO_PIN_SET);
}
