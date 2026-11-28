#include "board_fsmc.h"
#include "main.h"
#include "board_pins.h"
#include "stm32f1xx_ll_fsmc.h"

static SRAM_HandleTypeDef sram_handle;

static void FSMC_GPIO_Init(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_FSMC_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOF_CLK_ENABLE();
  __HAL_RCC_GPIOG_CLK_ENABLE();

  gpio.Mode = GPIO_MODE_AF_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;

  gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_4 | GPIO_PIN_5 |
             GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
  HAL_GPIO_Init(GPIOD, &gpio);

  gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 |
             GPIO_PIN_10 | GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
  HAL_GPIO_Init(GPIOE, &gpio);

  gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5;
  HAL_GPIO_Init(GPIOF, &gpio);

  gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1;
  HAL_GPIO_Init(GPIOE, &gpio);

  gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5 |
             GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
  HAL_GPIO_Init(GPIOG, &gpio);
}

void Board_FSMC_Init(void)
{
  FSMC_NORSRAM_TimingTypeDef timing = {0};

  FSMC_GPIO_Init();

  timing.AddressSetupTime = 2U;
  timing.AddressHoldTime = 1U;
  timing.DataSetupTime = 5U;
  timing.BusTurnAroundDuration = 0U;
  timing.CLKDivision = 2U;
  timing.DataLatency = 2U;
  timing.AccessMode = FSMC_ACCESS_MODE_A;

  sram_handle.Instance = FSMC_NORSRAM_DEVICE;
  sram_handle.Extended = FSMC_NORSRAM_EXTENDED_DEVICE;
  sram_handle.Init.NSBank = FSMC_NORSRAM_BANK3;
  sram_handle.Init.DataAddressMux = FSMC_DATA_ADDRESS_MUX_DISABLE;
  sram_handle.Init.MemoryType = FSMC_MEMORY_TYPE_SRAM;
  sram_handle.Init.MemoryDataWidth = FSMC_NORSRAM_MEM_BUS_WIDTH_8;
  sram_handle.Init.BurstAccessMode = FSMC_BURST_ACCESS_MODE_DISABLE;
  sram_handle.Init.WaitSignalPolarity = FSMC_WAIT_SIGNAL_POLARITY_LOW;
  sram_handle.Init.WrapMode = FSMC_WRAP_MODE_DISABLE;
  sram_handle.Init.WaitSignalActive = FSMC_WAIT_TIMING_BEFORE_WS;
  sram_handle.Init.WriteOperation = FSMC_WRITE_OPERATION_ENABLE;
  sram_handle.Init.WaitSignal = FSMC_WAIT_SIGNAL_DISABLE;
  sram_handle.Init.ExtendedMode = FSMC_EXTENDED_MODE_DISABLE;
  sram_handle.Init.AsynchronousWait = FSMC_ASYNCHRONOUS_WAIT_DISABLE;
  sram_handle.Init.WriteBurst = FSMC_WRITE_BURST_DISABLE;
  sram_handle.Init.PageSize = FSMC_PAGE_SIZE_NONE;
  if (HAL_SRAM_Init(&sram_handle, &timing, NULL) != HAL_OK)
  {
    Error_Handler();
  }
}

void Board_SRAM_Write16(uint32_t offset, uint16_t value)
{
  BOARD_SRAM_BASE[offset >> 1] = value;
}

uint16_t Board_SRAM_Read16(uint32_t offset)
{
  return BOARD_SRAM_BASE[offset >> 1];
}

void Board_LCD_WriteReg(uint16_t reg, uint16_t value)
{
  BOARD_LCD_REG = reg;
  BOARD_LCD_DATA = value;
}
