#ifndef BOARD_ADC_H
#define BOARD_ADC_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "board_pins.h"

void Board_ADC_Init(void);
uint32_t Board_ADC_ReadRaw(void);
float Board_ADC_ReadVoltage(void);

#ifdef __cplusplus
}
#endif

#endif