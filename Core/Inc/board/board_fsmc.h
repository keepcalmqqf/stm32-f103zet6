#ifndef BOARD_FSMC_H
#define BOARD_FSMC_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f1xx_hal.h"

#define BOARD_SRAM_BASE ((volatile uint16_t *)0x68000000U)
#define BOARD_LCD_BASE ((volatile uint16_t *)0x6C000000U)
#define BOARD_LCD_REG (*(volatile uint16_t *)(BOARD_LCD_BASE))
#define BOARD_LCD_DATA (*(volatile uint16_t *)(BOARD_LCD_BASE + 0x00020000U))

void Board_FSMC_Init(void);
void Board_SRAM_Write16(uint32_t offset, uint16_t value);
uint16_t Board_SRAM_Read16(uint32_t offset);
void Board_LCD_WriteReg(uint16_t reg, uint16_t value);

#ifdef __cplusplus
}
#endif

#endif