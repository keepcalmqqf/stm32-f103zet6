#ifndef BOARD_I2C_EEPROM_H
#define BOARD_I2C_EEPROM_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

void Board_I2C2_Init(void);
HAL_StatusTypeDef Board_EEPROM_Write(uint16_t address, const uint8_t *data, uint16_t length);
HAL_StatusTypeDef Board_EEPROM_Read(uint16_t address, uint8_t *data, uint16_t length);

#ifdef __cplusplus
}
#endif

#endif