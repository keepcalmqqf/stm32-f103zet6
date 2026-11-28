#include "board_spi_flash.h"

SPI_HandleTypeDef hspi1;

static void SPI1_Init(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_SPI1_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

  gpio.Pin = GPIO_PIN_5 | GPIO_PIN_7;
  gpio.Mode = GPIO_MODE_AF_PP;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOA, &gpio);

  gpio.Pin = GPIO_PIN_6;
  gpio.Mode = GPIO_MODE_INPUT;
  gpio.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &gpio);

  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_4;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
}

static uint8_t SPI_TransferByte(uint8_t value)
{
  uint8_t result = 0U;
  if (HAL_SPI_TransmitReceive(&hspi1, &value, &result, 1U, 100U) != HAL_OK)
  {
    return 0U;
  }
  return result;
}

void Board_NORFlash_Init(void)
{
  SPI1_Init();
}

uint32_t Board_W25Q_ReadId(void)
{
  uint32_t id = 0U;

  HAL_GPIO_WritePin(BOARD_W25Q_CS_GPIO_PORT, BOARD_W25Q_CS_PIN, GPIO_PIN_RESET);
  SPI_TransferByte(0x9FU);
  id |= (uint32_t)SPI_TransferByte(0xFFU) << 16;
  id |= (uint32_t)SPI_TransferByte(0xFFU) << 8;
  id |= (uint32_t)SPI_TransferByte(0xFFU);
  HAL_GPIO_WritePin(BOARD_W25Q_CS_GPIO_PORT, BOARD_W25Q_CS_PIN, GPIO_PIN_SET);

  return id;
}

uint32_t Board_GD25Q_ReadId(void)
{
  uint32_t id = 0U;

  HAL_GPIO_WritePin(BOARD_GD25Q_CS_GPIO_PORT, BOARD_GD25Q_CS_PIN, GPIO_PIN_SET);
  HAL_Delay(1U);
  HAL_GPIO_WritePin(BOARD_GD25Q_CS_GPIO_PORT, BOARD_GD25Q_CS_PIN, GPIO_PIN_RESET);
  SPI_TransferByte(0x9FU);
  id |= (uint32_t)SPI_TransferByte(0xFFU) << 16;
  id |= (uint32_t)SPI_TransferByte(0xFFU) << 8;
  id |= (uint32_t)SPI_TransferByte(0xFFU);
  HAL_GPIO_WritePin(BOARD_GD25Q_CS_GPIO_PORT, BOARD_GD25Q_CS_PIN, GPIO_PIN_SET);

  return id;
}

void Board_NORFlash_Read(uint16_t csPin, uint32_t address, uint8_t *data, uint32_t length)
{
  GPIO_TypeDef *csPort = GPIOC;

  HAL_GPIO_WritePin(csPort, csPin, GPIO_PIN_RESET);
  SPI_TransferByte(0x03U);
  SPI_TransferByte((uint8_t)(address >> 16));
  SPI_TransferByte((uint8_t)(address >> 8));
  SPI_TransferByte((uint8_t)address);
  for (uint32_t index = 0U; index < length; index++)
  {
    data[index] = SPI_TransferByte(0xFFU);
  }
  HAL_GPIO_WritePin(csPort, csPin, GPIO_PIN_SET);
}
