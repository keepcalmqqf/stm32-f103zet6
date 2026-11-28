#ifndef BOARD_GPIO_H
#define BOARD_GPIO_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

void Board_GPIO_Init(void);
uint8_t Board_Key_IsPressed(uint8_t keyIndex);

#ifdef __cplusplus
}
#endif

#endif