#ifndef BOARD_SRAM_H
#define BOARD_SRAM_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f1xx_hal.h"

#define BOARD_SRAM_BASE ((volatile uint16_t *)0x68000000U)

void Board_SRAM_Write16(uint32_t offset, uint16_t value);
uint16_t Board_SRAM_Read16(uint32_t offset);

#ifdef __cplusplus
}
#endif

#endif
