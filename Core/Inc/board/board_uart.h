#ifndef BOARD_UART_H
#define BOARD_UART_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "board_pins.h"
#include <string.h>

extern UART_HandleTypeDef huart1;
extern UART_HandleTypeDef huart2;

void Board_UART1_Init(void);
void Board_UART2_Init(uint32_t baudRate);
void Board_UART_Print(UART_HandleTypeDef *uart, const char *text);
void Board_UART_Printf(UART_HandleTypeDef *uart, const char *format, ...);

#ifdef __cplusplus
}
#endif

#endif
