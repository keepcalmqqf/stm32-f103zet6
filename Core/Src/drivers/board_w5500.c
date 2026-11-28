#include "board_w5500.h"

static SPI_HandleTypeDef spi_handle;

static void SPI2_Init(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_SPI2_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  gpio.Pin = GPIO_PIN_13 | GPIO_PIN_15;
  gpio.Mode = GPIO_MODE_AF_PP;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOB, &gpio);

  gpio.Pin = GPIO_PIN_14;
  gpio.Mode = GPIO_MODE_INPUT;
  gpio.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOB, &gpio);

  spi_handle.Instance = SPI2;
  spi_handle.Init.Mode = SPI_MODE_MASTER;
  spi_handle.Init.Direction = SPI_DIRECTION_2LINES;
  spi_handle.Init.DataSize = SPI_DATASIZE_8BIT;
  spi_handle.Init.CLKPolarity = SPI_POLARITY_LOW;
  spi_handle.Init.CLKPhase = SPI_PHASE_1EDGE;
  spi_handle.Init.NSS = SPI_NSS_SOFT;
  spi_handle.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_4;
  spi_handle.Init.FirstBit = SPI_FIRSTBIT_MSB;
  spi_handle.Init.TIMode = SPI_TIMODE_DISABLE;
  spi_handle.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  if (HAL_SPI_Init(&spi_handle) != HAL_OK)
  {
    Error_Handler();
  }
}

void Board_W5500_Init(void)
{
  SPI2_Init();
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
  HAL_SPI_TransmitReceive(&spi_handle, tx, rx, sizeof(tx), 100U);
  HAL_GPIO_WritePin(BOARD_W5500_CS_GPIO_PORT, BOARD_W5500_CS_PIN, GPIO_PIN_SET);
  return rx[2];
}

void Board_W5500_WriteReg(uint16_t address, uint8_t value)
{
  uint8_t tx[3] = {(uint8_t)(address >> 8), (uint8_t)address, value};

  HAL_GPIO_WritePin(BOARD_W5500_CS_GPIO_PORT, BOARD_W5500_CS_PIN, GPIO_PIN_RESET);
  HAL_SPI_Transmit(&spi_handle, tx, sizeof(tx), 100U);
  HAL_GPIO_WritePin(BOARD_W5500_CS_GPIO_PORT, BOARD_W5500_CS_PIN, GPIO_PIN_SET);
}