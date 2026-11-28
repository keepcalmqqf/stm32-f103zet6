#ifndef BOARD_ESP32_H
#define BOARD_ESP32_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "board_pins.h"

void Board_ESP32_Init(void);
void Board_ESP32_Enable(uint8_t enabled);
void Board_ESP32_Send(const uint8_t *data, uint16_t length);

#ifdef __cplusplus
}
#endif

#endif