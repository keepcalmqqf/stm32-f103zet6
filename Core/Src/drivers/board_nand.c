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

  /* 只配 NAND 真正用到的脚，别把邻居抢走：
   *   PD0/PD1   = D2/D3        PD4/PD5 = NOE/NWE      PD6 = NWAIT
   *   PD7       = NCE2         PD11/PD12 = ALE/CLE(A16/A17)
   *   PD14/PD15 = D0/D1        PE7~PE10 = D4~D7
   * 注意：PE2=LORA-RST、PE4=ESP32-EN、PE5=LORA-BUSY、PE6=LORA-CS，
   * 旧代码把 GPIOE 0~15 全配成复用，NAND 初始化后 LoRa/ESP32 的控制脚
   * 会被 FSMC 地址线接管。 */
  gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_4 | GPIO_PIN_5 |
             GPIO_PIN_6 | GPIO_PIN_7 | GPIO_PIN_11 | GPIO_PIN_12 |
             GPIO_PIN_14 | GPIO_PIN_15;
  HAL_GPIO_Init(GPIOD, &gpio);

  gpio.Pin = GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10;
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