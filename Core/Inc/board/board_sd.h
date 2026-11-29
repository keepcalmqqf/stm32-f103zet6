#ifndef BOARD_SD_H
#define BOARD_SD_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "board_pins.h"

HAL_StatusTypeDef Board_SD_Init(void);
HAL_StatusTypeDef Board_SD_ReadBlocks(uint8_t *data, uint32_t blockAddress, uint32_t blockCount);
HAL_StatusTypeDef Board_SD_WriteBlocks(const uint8_t *data, uint32_t blockAddress, uint32_t blockCount);
uint8_t Board_SD_IsPresent(void);

/* 失败时看 HAL 错误码定位（CRC/超时/无响应），成功时给容量信息 */
uint32_t Board_SD_LastError(void);
const HAL_SD_CardInfoTypeDef *Board_SD_GetInfo(void);

#ifdef __cplusplus
}
#endif

#endif