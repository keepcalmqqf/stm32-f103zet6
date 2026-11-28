#ifndef BOARD_SPI_FLASH_H
#define BOARD_SPI_FLASH_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "board_pins.h"

extern SPI_HandleTypeDef hspi1;

void Board_NORFlash_Init(void);
uint32_t Board_W25Q_ReadId(void);
uint32_t Board_GD25Q_ReadId(void);
void Board_NORFlash_Read(uint16_t csPin, uint32_t address, uint8_t *data, uint32_t length);

#ifdef __cplusplus
}
#endif

#endif