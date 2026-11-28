#ifndef BOARD_NAND_H
#define BOARD_NAND_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

HAL_StatusTypeDef Board_NAND_Init(void);
HAL_StatusTypeDef Board_NAND_ReadId(NAND_IDTypeDef *id);

#ifdef __cplusplus
}
#endif

#endif