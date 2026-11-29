#ifndef BOARD_I2C_H
#define BOARD_I2C_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

extern I2C_HandleTypeDef hi2c2;

void Board_I2C2_Init(void);

#ifdef __cplusplus
}
#endif

#endif
