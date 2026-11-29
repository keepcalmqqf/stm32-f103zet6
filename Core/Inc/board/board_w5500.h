#ifndef BOARD_W5500_H
#define BOARD_W5500_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "board_pins.h"

/* 常用块（BSB=0）里的几个寄存器 */
#define BOARD_W5500_REG_VERSION 0x0039U /* 正常应为 0x04 */
#define BOARD_W5500_VERSION_VAL 0x04U

void Board_W5500_Init(void);

/* 读写"常用寄存器块"（BSB=0，地址 0x0000~0x003F） */
uint8_t Board_W5500_ReadReg(uint16_t address);
void Board_W5500_WriteReg(uint16_t address, uint8_t value);

/* 带块选择的通用访问：bsb 见 W5500 手册（0=常用, 1=SOCK0 寄存器, ...） */
uint8_t Board_W5500_ReadRegBsb(uint8_t bsb, uint16_t address);
void Board_W5500_WriteRegBsb(uint8_t bsb, uint16_t address, uint8_t value);

/* 读不到 VERSIONR 时的分层定位：先看 MISO 线是不是被拉死（芯片没焊/没供电），
 * 再看不同 SPI 速率下能否读通，最后用"写→读回"确认 MOSI 通路。 */
typedef struct
{
  uint8_t version_18m;    /* 18 MHz 读 VERSIONR */
  uint8_t version_9m;     /* 9 MHz 读 VERSIONR */
  uint8_t version_4500k;  /* 4.5 MHz 读 VERSIONR */
  uint8_t miso_pullup;    /* MISO(PB14) 内部上拉时的电平：1=悬空/正常，0=被拉死 */
  uint8_t miso_pulldown;  /* MISO(PB14) 内部下拉时的电平：1=外部强上拉或芯片在驱动 */
  uint8_t write_readback; /* 向 0x001E 写 0xA5 后读回的值 */
  uint8_t rst_level;      /* W5500-RST(PD3) 当前电平 */
  uint8_t cs_level;       /* W5500-CS(PG7) 空闲电平 */
} Board_W5500_Diag;

void Board_W5500_Diagnose(Board_W5500_Diag *out);

#ifdef __cplusplus
}
#endif

#endif
