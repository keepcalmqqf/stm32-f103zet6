#ifndef BOARD_LORA_H
#define BOARD_LORA_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

void Board_LoRa_Init(void);
uint8_t Board_LoRa_ReadReg(uint8_t address);
void Board_LoRa_WriteReg(uint8_t address, uint8_t value);

#ifdef __cplusplus
}
#endif

#endif