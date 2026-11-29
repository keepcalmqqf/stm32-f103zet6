#ifndef BOARD_DS18B20_H
#define BOARD_DS18B20_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

uint8_t Board_DS18B20_ReadTemperature(float *temperature);

#ifdef __cplusplus
}
#endif

#endif
