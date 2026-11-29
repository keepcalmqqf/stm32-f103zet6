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

/* ================= 最小收发流程（SX126x / LLCC68） =================
 * SX126x 的命令格式：CS 低 → 操作码 → 参数 → CS 高，
 * 每条命令前后都要等 BUSY 落下，否则芯片会丢命令。
 * 读类命令在操作码之后还要多发哑字节，第 2 个字节是芯片状态，再往后才是数据。 */

#define LORA_OP_SET_STANDBY        0x80U
#define LORA_OP_SET_PACKET_TYPE    0x8AU
#define LORA_OP_SET_RF_FREQUENCY   0x86U
#define LORA_OP_SET_PA_CONFIG      0x95U
#define LORA_OP_SET_TX_PARAMS      0x8EU
#define LORA_OP_SET_MOD_PARAMS     0x8BU
#define LORA_OP_SET_PKT_PARAMS     0x8CU
#define LORA_OP_SET_BUFFER_BASE    0x8FU
#define LORA_OP_SET_DIO_IRQ_PARAMS 0x08U
#define LORA_OP_WRITE_BUFFER       0x0EU
#define LORA_OP_SET_TX             0x83U
#define LORA_OP_GET_IRQ_STATUS     0x12U
#define LORA_OP_CLEAR_IRQ_STATUS   0x02U
#define LORA_OP_SET_REGULATOR      0x96U
#define LORA_OP_CALIBRATE_IMAGE    0x98U

#define LORA_IRQ_TX_DONE 0x0001U
#define LORA_IRQ_TIMEOUT 0x0200U

static void LoRa_SendCmd(uint8_t opcode, const uint8_t *params, uint8_t length)
{
  uint8_t frame[12];
  uint8_t index;

  frame[0] = opcode;
  for (index = 0U; (index < length) && (index < (uint8_t)(sizeof(frame) - 1U)); index++)
  {
    frame[index + 1U] = params[index];
  }

  LoRa_Select();
  (void)HAL_SPI_Transmit(&hspi1, frame, (uint16_t)(length + 1U), 100U);
  LoRa_Unselect();
}

static uint16_t LoRa_ReadIrq(void)
{
  /* 0x12 后面依次是：芯片状态、IRQ 高字节、IRQ 低字节 */
  uint8_t tx[4] = {LORA_OP_GET_IRQ_STATUS, 0x00U, 0x00U, 0x00U};
  uint8_t rx[4] = {0U, 0U, 0U, 0U};

  LoRa_Select();
  (void)HAL_SPI_TransmitReceive(&hspi1, tx, rx, sizeof(tx), 100U);
  LoRa_Unselect();

  return (uint16_t)(((uint16_t)rx[2] << 8) | rx[3]);
}

uint8_t Board_LoRa_Configure(uint32_t freq_hz, uint8_t sf, uint8_t bw_code)
{
  uint8_t param[8];
  uint64_t rf_freq;
  uint8_t ok = 1U;

  /* 频点换算：rfFreq = freq * 2^25 / 32 MHz */
  rf_freq = ((uint64_t)freq_hz << 25) / 32000000ULL;

  param[0] = 0x00U; /* STDBY_RC */
  LoRa_SendCmd(LORA_OP_SET_STANDBY, param, 1U);

  param[0] = 0x01U; /* DC-DC */
  LoRa_SendCmd(LORA_OP_SET_REGULATOR, param, 1U);

  /* 470~510 MHz 段的镜像校准参数 */
  param[0] = 0x75U;
  param[1] = 0x81U;
  LoRa_SendCmd(LORA_OP_CALIBRATE_IMAGE, param, 2U);
  HAL_Delay(5U);

  param[0] = (uint8_t)(rf_freq >> 24);
  param[1] = (uint8_t)(rf_freq >> 16);
  param[2] = (uint8_t)(rf_freq >> 8);
  param[3] = (uint8_t)(rf_freq);
  LoRa_SendCmd(LORA_OP_SET_RF_FREQUENCY, param, 4U);

  param[0] = 0x01U; /* LoRa */
  LoRa_SendCmd(LORA_OP_SET_PACKET_TYPE, param, 1U);

  /* PA：dutyCycle=0x04, hpMax=0x07, deviceSel=0x00, paLut=0x01 */
  param[0] = 0x04U;
  param[1] = 0x07U;
  param[2] = 0x00U;
  param[3] = 0x01U;
  LoRa_SendCmd(LORA_OP_SET_PA_CONFIG, param, 4U);

  /* 调制参数：SF / BW / CR=4-5 / LDRO 关 */
  param[0] = sf;
  param[1] = bw_code;
  param[2] = 0x01U;
  param[3] = 0x00U;
  LoRa_SendCmd(LORA_OP_SET_MOD_PARAMS, param, 4U);

  /* 包参数：前导 8 字节、显式头、长度先给 1、CRC 开、IQ 不反转 */
  param[0] = 0x00U;
  param[1] = 0x08U;
  param[2] = 0x00U;
  param[3] = 0x01U;
  param[4] = 0x01U;
  param[5] = 0x00U;
  LoRa_SendCmd(LORA_OP_SET_PKT_PARAMS, param, 6U);

  /* 只把 TX_DONE / TIMEOUT 映射到 DIO1，避免上电就乱触发 */
  param[0] = (uint8_t)(LORA_IRQ_TX_DONE >> 8);
  param[1] = (uint8_t)(LORA_IRQ_TX_DONE);
  param[2] = (uint8_t)(LORA_IRQ_TX_DONE >> 8);
  param[3] = (uint8_t)(LORA_IRQ_TX_DONE);
  param[4] = 0x00U;
  param[5] = 0x00U;
  param[6] = 0x00U;
  param[7] = 0x00U;
  LoRa_SendCmd(LORA_OP_SET_DIO_IRQ_PARAMS, param, 8U);

  /* 参数下发完再确认一次芯片还活着 */
  if (Board_LoRa_GetStatus() == 0x00U)
  {
    ok = 0U;
  }

  return ok;
}

uint8_t Board_LoRa_Transmit(const uint8_t *data, uint8_t length, int8_t power_dbm,
                            Board_LoRaTxResult *result)
{
  uint8_t param[12];
  uint32_t start;
  uint16_t irq = 0U;

  if ((data == 0) || (length == 0U) || (result == 0))
  {
    return 0U;
  }

  result->configured = 1U;
  result->tx_done = 0U;
  result->irq = 0U;

  /* 回到待机，确保上一次的状态清干净 */
  param[0] = 0x00U;
  LoRa_SendCmd(LORA_OP_SET_STANDBY, param, 1U);

  /* 缓冲区基址：TX 0x00，RX 0x00 */
  param[0] = 0x00U;
  param[1] = 0x00U;
  LoRa_SendCmd(LORA_OP_SET_BUFFER_BASE, param, 2U);

  /* 写 FIFO：操作码 + 偏移 + 数据 */
  param[0] = 0x00U;
  for (uint8_t index = 0U; index < length; index++)
  {
    param[index + 1U] = data[index];
  }
  LoRa_SendCmd(LORA_OP_WRITE_BUFFER, param, (uint8_t)(length + 1U));

  /* 包长跟着实际负载更新 */
  param[0] = 0x00U;
  param[1] = 0x08U;
  param[2] = 0x00U;
  param[3] = length;
  param[4] = 0x01U;
  param[5] = 0x00U;
  LoRa_SendCmd(LORA_OP_SET_PKT_PARAMS, param, 6U);

  /* 发射功率（有符号）+ 200 us 爬坡 */
  param[0] = (uint8_t)power_dbm;
  param[1] = 0x04U;
  LoRa_SendCmd(LORA_OP_SET_TX_PARAMS, param, 2U);

  /* 清中断后开跑 */
  param[0] = (uint8_t)((LORA_IRQ_TX_DONE | LORA_IRQ_TIMEOUT) >> 8);
  param[1] = (uint8_t)((LORA_IRQ_TX_DONE | LORA_IRQ_TIMEOUT) & 0xFFU);
  LoRa_SendCmd(LORA_OP_CLEAR_IRQ_STATUS, param, 2U);

  /* 超时 1 s（单位 15.625 us -> 64000 = 0x00FA00） */
  param[0] = 0x00U;
  param[1] = 0xFAU;
  param[2] = 0x00U;
  LoRa_SendCmd(LORA_OP_SET_TX, param, 3U);

  start = HAL_GetTick();
  while ((uint32_t)(HAL_GetTick() - start) < 2000U)
  {
    irq = LoRa_ReadIrq();
    if ((irq & (LORA_IRQ_TX_DONE | LORA_IRQ_TIMEOUT)) != 0U)
    {
      break;
    }
  }

  result->irq = irq;
  result->tx_done = ((irq & LORA_IRQ_TX_DONE) != 0U) ? 1U : 0U;

  param[0] = (uint8_t)((LORA_IRQ_TX_DONE | LORA_IRQ_TIMEOUT) >> 8);
  param[1] = (uint8_t)((LORA_IRQ_TX_DONE | LORA_IRQ_TIMEOUT) & 0xFFU);
  LoRa_SendCmd(LORA_OP_CLEAR_IRQ_STATUS, param, 2U);

  return result->tx_done;
}
