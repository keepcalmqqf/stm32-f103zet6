#include "board_nand.h"
#include "board_pins.h"
#include "stm32f1xx_ll_fsmc.h"

static NAND_HandleTypeDef hnand;

void HAL_NAND_MspInit(NAND_HandleTypeDef *hnandHandle)
{
  GPIO_InitTypeDef gpio = {0};

  if (hnandHandle->Instance != FSMC_NAND_DEVICE)
  {
    return;
  }

  __HAL_RCC_FSMC_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOE_CLK_ENABLE();

  gpio.Mode = GPIO_MODE_AF_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_4 | GPIO_PIN_5 |
             GPIO_PIN_6 | GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 |
             GPIO_PIN_10 | GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13 |
             GPIO_PIN_14 | GPIO_PIN_15;
  HAL_GPIO_Init(GPIOD, &gpio);

  gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 |
             GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7 |
             GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11 |
             GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
  HAL_GPIO_Init(GPIOE, &gpio);
}

HAL_StatusTypeDef Board_NAND_Init(void)
{
  FSMC_NAND_PCC_TimingTypeDef timing = {0};

  timing.SetupTime = 2U;
  timing.WaitSetupTime = 3U;
  timing.HoldSetupTime = 2U;
  timing.HiZSetupTime = 1U;

  hnand.Instance = FSMC_NAND_DEVICE;
  hnand.Init.NandBank = FSMC_NAND_BANK2;
  hnand.Init.Waitfeature = FSMC_NAND_PCC_WAIT_FEATURE_DISABLE;
  hnand.Init.MemoryDataWidth = FSMC_NAND_PCC_MEM_BUS_WIDTH_8;
  hnand.Init.EccComputation = FSMC_NAND_ECC_DISABLE;
  hnand.Init.ECCPageSize = FSMC_NAND_ECC_PAGE_SIZE_2048BYTE;
  hnand.Init.TCLRSetupTime = 0U;
  hnand.Init.TARSetupTime = 0U;

  return HAL_NAND_Init(&hnand, &timing, &timing);
}

HAL_StatusTypeDef Board_NAND_ReadId(NAND_IDTypeDef *id)
{
  return HAL_NAND_Read_ID(&hnand, id);
}