#ifndef BOARD_SENSORS_H
#define BOARD_SENSORS_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

void Board_Buzzer_Set(uint8_t enabled);
uint8_t Board_DS18B20_ReadTemperature(float *temperature);
void Board_WS2812_SetColor(uint8_t red, uint8_t green, uint8_t blue);

#ifdef __cplusplus
}
#endif

#endif