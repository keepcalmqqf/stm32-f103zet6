#include "board_sd.h"

static SD_HandleTypeDef hsd;

void HAL_SD_MspInit(SD_HandleTypeDef *hsdHandle)
{
  GPIO_InitTypeDef gpio = {0};

  if (hsdHandle->Instance != SDIO)
  {
    return;
  }

  __HAL_RCC_SDIO_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();

  gpio.Mode = GPIO_MODE_AF_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  gpio.Pin = GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11 | GPIO_PIN_12;
  HAL_GPIO_Init(GPIOC, &gpio);

  gpio.Pin = GPIO_PIN_2;
  HAL_GPIO_Init(GPIOD, &gpio);
}

HAL_StatusTypeDef Board_SD_Init(void)
{
  hsd.Instance = SDIO;
  hsd.Init.ClockEdge = SDIO_CLOCK_EDGE_RISING;
  hsd.Init.ClockBypass = SDIO_CLOCK_BYPASS_DISABLE;
  hsd.Init.ClockPowerSave = SDIO_CLOCK_POWER_SAVE_DISABLE;
  hsd.Init.BusWide = SDIO_BUS_WIDE_1B;
  hsd.Init.HardwareFlowControl = SDIO_HARDWARE_FLOW_CONTROL_DISABLE;
  hsd.Init.ClockDiv = 0x76U;
  return HAL_SD_Init(&hsd);
}

HAL_StatusTypeDef Board_SD_ReadBlocks(uint8_t *data, uint32_t blockAddress, uint32_t blockCount)
{
  return HAL_SD_ReadBlocks(&hsd, data, blockAddress, blockCount, 1000U);
}

HAL_StatusTypeDef Board_SD_WriteBlocks(const uint8_t *data, uint32_t blockAddress, uint32_t blockCount)
{
  return HAL_SD_WriteBlocks(&hsd, (uint8_t *)data, blockAddress, blockCount, 1000U);
}

uint8_t Board_SD_IsPresent(void)
{
  return BOARD_KEY_PRESSED(BOARD_SD_CD_GPIO_PORT, BOARD_SD_CD_PIN);
}
