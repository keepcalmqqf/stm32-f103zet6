#ifndef BOARD_SPI_H
#define BOARD_SPI_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

extern SPI_HandleTypeDef hspi1;
extern SPI_HandleTypeDef hspi2;

void Board_SPI1_Init(void);
void Board_SPI2_Init(void);
uint8_t Board_SPI_TransferByte(SPI_HandleTypeDef *spi, uint8_t value);

#ifdef __cplusplus
}
#endif

#endif
