#include "board_fsmc.h"
#include "main.h"
#include "board_pins.h"
#include "stm32f1xx_ll_fsmc.h"

static SRAM_HandleTypeDef sram_handle;

/*
 * FSMC 引脚（原理图 SDRAM 页 / MCU 页）。
 *   D0..D15  : PD14 PD15 PD0 PD1 PE7..PE15 PD8 PD9 PD10
 *   A0..A5   : PF0..PF5      A6..A9  : PF12..PF15
 *   A10..A15 : PG0..PG5      A16..A18: PD11..PD13
 *   NE3=PG10   NOE=PD4   NWE=PD5   NBL0/NBL1=PE0/PE1
 *
 * 明确不能碰的邻居：
 *   PG13/PG14 = LORA-RST / LORA-CS（FSMC 的 A24/A25，这里用不到）
 *   PG15      = LCD-RST
 *   PE2 = LORA-BUSY，PE5/PE6 = LORA-RXEN/TXEN，PE4 = ESP32-EN
 *   PF6/PF7   = 两路 4-20 mA 模拟输入      PF8~PF11 = 按键
 * 旧代码把 PG13/PG14/PG15 也配成了复用，刷屏时这两根会跟着地址线翻转；
 * 同时漏了 PF12~PF15(A6~A9) 和 PD11(A16)，SRAM 实际只有前 128 字节可信。
 */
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

  /* D2/D3 + NOE/NWE + D13/D14/D15 + D0/D1 + A16/A17/A18 */
  gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_4 | GPIO_PIN_5 |
             GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 |
             GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13 |
             GPIO_PIN_14 | GPIO_PIN_15;
  HAL_GPIO_Init(GPIOD, &gpio);

  /* NBL0/NBL1 + D4..D12 */
  gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 |
             GPIO_PIN_10 | GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13 |
             GPIO_PIN_14 | GPIO_PIN_15;
  HAL_GPIO_Init(GPIOE, &gpio);

  /* A0..A5 + A6..A9 */
  gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 | GPIO_PIN_4 |
             GPIO_PIN_5 | GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
  HAL_GPIO_Init(GPIOF, &gpio);

  /* A10..A15 + NE2(NAND) + NCE3(SRAM) + NE4(LCD) */
  gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 | GPIO_PIN_4 |
             GPIO_PIN_5 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_12;
  HAL_GPIO_Init(GPIOG, &gpio);
}

void Board_FSMC_Init(void)
{
  FSMC_NORSRAM_TimingTypeDef timing = {0};

  FSMC_GPIO_Init();

  /* IS62WV51216BLL-55：地址建立 0 + 数据保持 3 = 5 HCLK ≈ 69 ns，留 14 ns 裕量。
   * 8 位模式会白扔一半带宽，也让 16 位读写语义对不上，这里按器件走 16 位。 */
  timing.AddressSetupTime = 0U;
  timing.AddressHoldTime = 1U;
  timing.DataSetupTime = 3U;
  timing.BusTurnAroundDuration = 0U;
  timing.CLKDivision = 2U;
  timing.DataLatency = 2U;
  timing.AccessMode = FSMC_ACCESS_MODE_A;

  sram_handle.Instance = FSMC_NORSRAM_DEVICE;
  sram_handle.Extended = FSMC_NORSRAM_EXTENDED_DEVICE;
  sram_handle.Init.NSBank = FSMC_NORSRAM_BANK3;
  sram_handle.Init.DataAddressMux = FSMC_DATA_ADDRESS_MUX_DISABLE;
  sram_handle.Init.MemoryType = FSMC_MEMORY_TYPE_SRAM;
  sram_handle.Init.MemoryDataWidth = FSMC_NORSRAM_MEM_BUS_WIDTH_16;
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
