#ifndef BOARD_W5500_H
#define BOARD_W5500_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "board_pins.h"

void Board_W5500_Init(void);
uint8_t Board_W5500_ReadReg(uint16_t address);
void Board_W5500_WriteReg(uint16_t address, uint8_t value);

#ifdef __cplusplus
}
#endif

#endif