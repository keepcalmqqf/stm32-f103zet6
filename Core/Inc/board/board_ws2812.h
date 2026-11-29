#ifndef BOARD_WS2812_H
#define BOARD_WS2812_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

void Board_WS2812_SetColor(uint8_t red, uint8_t green, uint8_t blue);

#ifdef __cplusplus
}
#endif

#endif
