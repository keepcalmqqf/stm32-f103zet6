#ifndef BOARD_LCD_H
#define BOARD_LCD_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f1xx_hal.h"

#define BOARD_LCD_BASE ((volatile uint16_t *)0x6C000000U)
#define BOARD_LCD_REG (*(volatile uint16_t *)(BOARD_LCD_BASE))
#define BOARD_LCD_DATA (*(volatile uint16_t *)(BOARD_LCD_BASE + 0x00020000U))

void Board_LCD_WriteReg(uint16_t reg, uint16_t value);

#ifdef __cplusplus
}
#endif

#endif
