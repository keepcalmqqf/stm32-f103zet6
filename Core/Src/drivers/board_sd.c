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

  /* 板上 SD 座没看到 CMD/DAT 外部上拉（原理图第 7 页），而 SDIO 协议要求
   * CMD/DAT 空闲为高，否则识别阶段回读全是 0/CRC 错 → HAL_ERROR。
   * 先用内部上拉兜住，识别阶段只跑约 391 kHz，够用。 */
  gpio.Mode = GPIO_MODE_AF_PP;
  gpio.Pull = GPIO_PULLUP;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  gpio.Pin = GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11 | GPIO_PIN_12;
  HAL_GPIO_Init(GPIOC, &gpio);

  gpio.Pin = GPIO_PIN_2;
  HAL_GPIO_Init(GPIOD, &gpio);
}

HAL_StatusTypeDef Board_SD_Init(void)
{
  HAL_StatusTypeDef status;

  /* 上一次失败会留在 BUSY/ERROR 状态，重试前先回到 RESET */
  if (hsd.State != HAL_SD_STATE_RESET)
  {
    (void)HAL_SD_DeInit(&hsd);
    hsd.State = HAL_SD_STATE_RESET;
  }

  hsd.Instance = SDIO;
  hsd.Init.ClockEdge = SDIO_CLOCK_EDGE_RISING;
  hsd.Init.ClockBypass = SDIO_CLOCK_BYPASS_DISABLE;
  hsd.Init.ClockPowerSave = SDIO_CLOCK_POWER_SAVE_DISABLE;
  hsd.Init.BusWide = SDIO_BUS_WIDE_1B;
  hsd.Init.HardwareFlowControl = SDIO_HARDWARE_FLOW_CONTROL_DISABLE;
  /* SDIOCLK = HCLK = 72 MHz，SDIO_CK = 72 MHz / (2 + 182) ≈ 391 kHz，低于 SD 规范的 400 kHz 识别上限。
   * 注意：HAL 里的 0x76 是按 48 MHz 算的（F1 上会跑成 600 kHz），这里不能用。 */
  hsd.Init.ClockDiv = 0xB4U;
  status = HAL_SD_Init(&hsd);
  return status;
}

uint32_t Board_SD_LastError(void)
{
  return (uint32_t)hsd.ErrorCode;
}

const HAL_SD_CardInfoTypeDef *Board_SD_GetInfo(void)
{
  return &hsd.SdCard;
}

uint8_t Board_SD_IsPresent(void)
{
  /* 卡座 CD 是机械触点接 GND：插入=0，空=1（内部上拉） */
  return BOARD_KEY_PRESSED(BOARD_SD_CD_GPIO_PORT, BOARD_SD_CD_PIN);
}

HAL_StatusTypeDef Board_SD_ReadBlocks(uint8_t *data, uint32_t blockAddress, uint32_t blockCount)
{
  return HAL_SD_ReadBlocks(&hsd, data, blockAddress, blockCount, 1000U);
}

HAL_StatusTypeDef Board_SD_WriteBlocks(const uint8_t *data, uint32_t blockAddress, uint32_t blockCount)
{
  return HAL_SD_WriteBlocks(&hsd, (uint8_t *)data, blockAddress, blockCount, 1000U);
}
