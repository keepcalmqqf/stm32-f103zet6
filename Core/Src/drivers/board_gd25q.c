#include "board_gd25q.h"
#include "board_pins.h"
#include "board_spi.h"

uint32_t Board_GD25Q_ReadId(void)
{
  uint32_t id = 0U;

  HAL_GPIO_WritePin(BOARD_GD25Q_CS_GPIO_PORT, BOARD_GD25Q_CS_PIN, GPIO_PIN_SET);
  HAL_Delay(1U);
  HAL_GPIO_WritePin(BOARD_GD25Q_CS_GPIO_PORT, BOARD_GD25Q_CS_PIN, GPIO_PIN_RESET);
  Board_SPI_TransferByte(&hspi1, 0x9FU);
  id |= (uint32_t)Board_SPI_TransferByte(&hspi1, 0xFFU) << 16;
  id |= (uint32_t)Board_SPI_TransferByte(&hspi1, 0xFFU) << 8;
  id |= (uint32_t)Board_SPI_TransferByte(&hspi1, 0xFFU);
  HAL_GPIO_WritePin(BOARD_GD25Q_CS_GPIO_PORT, BOARD_GD25Q_CS_PIN, GPIO_PIN_SET);

  return id;
}

void Board_GD25Q_Read(uint32_t address, uint8_t *data, uint32_t length)
{
  HAL_GPIO_WritePin(BOARD_GD25Q_CS_GPIO_PORT, BOARD_GD25Q_CS_PIN, GPIO_PIN_RESET);
  Board_SPI_TransferByte(&hspi1, 0x03U);
  Board_SPI_TransferByte(&hspi1, (uint8_t)(address >> 16));
  Board_SPI_TransferByte(&hspi1, (uint8_t)(address >> 8));
  Board_SPI_TransferByte(&hspi1, (uint8_t)address);
  for (uint32_t index = 0U; index < length; index++)
  {
    data[index] = Board_SPI_TransferByte(&hspi1, 0xFFU);
  }
  HAL_GPIO_WritePin(BOARD_GD25Q_CS_GPIO_PORT, BOARD_GD25Q_CS_PIN, GPIO_PIN_SET);
}
