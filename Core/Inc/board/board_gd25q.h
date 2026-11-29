#ifndef BOARD_GD25Q_H
#define BOARD_GD25Q_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

uint32_t Board_GD25Q_ReadId(void);
void Board_GD25Q_Read(uint32_t address, uint8_t *data, uint32_t length);

#ifdef __cplusplus
}
#endif

#endif
