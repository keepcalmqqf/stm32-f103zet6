#ifndef BOARD_LORA_H
#define BOARD_LORA_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

void Board_LoRa_Init(void);
uint8_t Board_LoRa_ReadReg(uint8_t address);
void Board_LoRa_WriteReg(uint8_t address, uint8_t value);

/* SX126x 没有 ID 寄存器，用 GetStatus(0xC0) 的返回值判断 SPI 通路是否通：
 * bit7:5 = 芯片模式（2=STDBY_RC, 3=STDBY_XOSC, 4=FS, 5=RX, 6=TX） */
uint8_t Board_LoRa_GetStatus(void);

/* BUSY 是否已释放（SPI 通路基本可用的标志） */
uint8_t Board_LoRa_IsReady(void);

/* 起不来的分层定位：先看 BUSY 是不是被外部上拉/悬空钉死，再看 SPI 有没有回读 */
typedef struct
{
  uint8_t cs_level;       /* LORA-CS(PG14) 空闲电平，应为 1 */
  uint8_t rst_level;      /* LORA-RST(PG13) 空闲电平，应为 1 */
  uint8_t busy_idle;      /* 复位前 BUSY(PE2) 电平 */
  uint8_t busy_pulldown;  /* BUSY 加内部下拉后的电平：0=线在飘（模块没驱动） */
  uint8_t busy_after;     /* 复位 + 200 ms 后 BUSY 电平，0=正常释放 */
  uint8_t status_slow;    /* 9 MHz 下 GetStatus(0xC0) 的返回值 */
} Board_LoRa_Diag;

void Board_LoRa_Diagnose(Board_LoRa_Diag *out);

/* ---- 最小收发流程（SX126x 命令序列）---- */
typedef struct
{
  uint8_t configured; /* 1=参数全部下发成功 */
  uint8_t tx_done;    /* 1=等到 TX_DONE 中断 */
  uint16_t irq;       /* GetIrqStatus 原始值（bit0=TX_DONE, bit1=RX_DONE, bit9=TIMEOUT） */
} Board_LoRaTxResult;

/* freq_hz 建议 470000000（470 MHz）；sf=7~12；bw_code 见 SX126x 手册（0x04=125 kHz） */
uint8_t Board_LoRa_Configure(uint32_t freq_hz, uint8_t sf, uint8_t bw_code);

/* 发一包：power_dbm 为负值表示降功率（自检里用 -9 dBm 避免空载发射太猛） */
uint8_t Board_LoRa_Transmit(const uint8_t *data, uint8_t length, int8_t power_dbm,
                            Board_LoRaTxResult *result);

#ifdef __cplusplus
}
#endif

#endif
