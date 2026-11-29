#include "board_lora.h"
#include "board_pins.h"
#include "board_spi.h"

/*
 * LLCC68 / SX126x 的 SPI 有个 BUSY 握手：片选前后都要等 BUSY 拉低，
 * 否则发过去的命令会被丢掉。旧代码完全没看 BUSY，复位脚也只拉高没打低脉冲。
 * 另外 SX126x 系列没有芯片 ID 寄存器，读地址 0x00 没有意义，
 * 识别只能靠 GetStatus(0xC0) 看芯片模式位。
 */

#define BOARD_LORA_BUSY_TIMEOUT_MS 50U
#define BOARD_LORA_CMD_GET_STATUS  0xC0U

static uint8_t LoRa_WaitBusyMs(uint32_t timeoutMs)
{
  uint32_t start = HAL_GetTick();

  while (HAL_GPIO_ReadPin(BOARD_LORA_BUSY_GPIO_PORT, BOARD_LORA_BUSY_PIN) == GPIO_PIN_SET)
  {
    if ((uint32_t)(HAL_GetTick() - start) > timeoutMs)
    {
      return 0U;
    }
  }
  return 1U;
}

static uint8_t LoRa_WaitBusy(void)
{
  return LoRa_WaitBusyMs(BOARD_LORA_BUSY_TIMEOUT_MS);
}

static void LoRa_Select(void)
{
  (void)LoRa_WaitBusy();
  HAL_GPIO_WritePin(BOARD_LORA_CS_GPIO_PORT, BOARD_LORA_CS_PIN, GPIO_PIN_RESET);
}

static void LoRa_Unselect(void)
{
  HAL_GPIO_WritePin(BOARD_LORA_CS_GPIO_PORT, BOARD_LORA_CS_PIN, GPIO_PIN_SET);
  (void)LoRa_WaitBusy();
}

void Board_LoRa_Init(void)
{
  /* 片选先释放，收发使能先关掉（RXEN 板上经 R58 接 3V3，这里只保证不打架） */
  HAL_GPIO_WritePin(BOARD_LORA_CS_GPIO_PORT, BOARD_LORA_CS_PIN, GPIO_PIN_SET);
  HAL_GPIO_WritePin(BOARD_LORA_TXEN_GPIO_PORT, BOARD_LORA_TXEN_PIN, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(BOARD_LORA_RXEN_GPIO_PORT, BOARD_LORA_RXEN_PIN, GPIO_PIN_RESET);

  /* 硬复位：拉低 2 ms 再释放。SX126x 的 POR 最长要十几毫秒，
   * BUSY 从复位到落下的窗口给到 200 ms（旧代码只等 50 ms 且看错引脚）。 */
  HAL_GPIO_WritePin(BOARD_LORA_RST_GPIO_PORT, BOARD_LORA_RST_PIN, GPIO_PIN_RESET);
  HAL_Delay(2U);
  HAL_GPIO_WritePin(BOARD_LORA_RST_GPIO_PORT, BOARD_LORA_RST_PIN, GPIO_PIN_SET);
  (void)LoRa_WaitBusyMs(200U);
  HAL_Delay(1U);
}

uint8_t Board_LoRa_ReadReg(uint8_t address)
{
  uint8_t tx[2] = {(uint8_t)(address & 0x7FU), 0x00U};
  uint8_t rx[2] = {0U, 0U};

  LoRa_Select();
  (void)HAL_SPI_TransmitReceive(&hspi1, tx, rx, sizeof(tx), 100U);
  LoRa_Unselect();
  return rx[1];
}

void Board_LoRa_WriteReg(uint8_t address, uint8_t value)
{
  uint8_t tx[2] = {(uint8_t)(address | 0x80U), value};

  LoRa_Select();
  (void)HAL_SPI_Transmit(&hspi1, tx, sizeof(tx), 100U);
  LoRa_Unselect();
}

uint8_t Board_LoRa_GetStatus(void)
{
  uint8_t tx[2] = {BOARD_LORA_CMD_GET_STATUS, 0x00U};
  uint8_t rx[2] = {0U, 0U};

  LoRa_Select();
  (void)HAL_SPI_TransmitReceive(&hspi1, tx, rx, sizeof(tx), 100U);
  LoRa_Unselect();
  return rx[1];
}

uint8_t Board_LoRa_IsReady(void)
{
  return LoRa_WaitBusy();
}

void Board_LoRa_Diagnose(Board_LoRa_Diag *out)
{
  GPIO_InitTypeDef gpio = {0};

  if (out == 0)
  {
    return;
  }

  out->cs_level = (HAL_GPIO_ReadPin(BOARD_LORA_CS_GPIO_PORT, BOARD_LORA_CS_PIN) == GPIO_PIN_SET) ? 1U : 0U;
  out->rst_level = (HAL_GPIO_ReadPin(BOARD_LORA_RST_GPIO_PORT, BOARD_LORA_RST_PIN) == GPIO_PIN_SET) ? 1U : 0U;
  out->busy_idle = (HAL_GPIO_ReadPin(BOARD_LORA_BUSY_GPIO_PORT, BOARD_LORA_BUSY_PIN) == GPIO_PIN_SET) ? 1U : 0U;

  /* BUSY 加内部下拉：若还能被拉到 0，说明这条线没有芯片在驱动（模块没焊/没供电） */
  gpio.Pin = BOARD_LORA_BUSY_PIN;
  gpio.Mode = GPIO_MODE_INPUT;
  gpio.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(BOARD_LORA_BUSY_GPIO_PORT, &gpio);
  HAL_Delay(2U);
  out->busy_pulldown = (HAL_GPIO_ReadPin(BOARD_LORA_BUSY_GPIO_PORT, BOARD_LORA_BUSY_PIN) == GPIO_PIN_SET) ? 1U : 0U;

  gpio.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(BOARD_LORA_BUSY_GPIO_PORT, &gpio);

  /* 再完整复位一次，看 BUSY 会不会自己落下 */
  HAL_GPIO_WritePin(BOARD_LORA_RST_GPIO_PORT, BOARD_LORA_RST_PIN, GPIO_PIN_RESET);
  HAL_Delay(2U);
  HAL_GPIO_WritePin(BOARD_LORA_RST_GPIO_PORT, BOARD_LORA_RST_PIN, GPIO_PIN_SET);
  HAL_Delay(200U);
  out->busy_after = (HAL_GPIO_ReadPin(BOARD_LORA_BUSY_GPIO_PORT, BOARD_LORA_BUSY_PIN) == GPIO_PIN_SET) ? 1U : 0U;

  out->status_slow = Board_LoRa_GetStatus();
}
