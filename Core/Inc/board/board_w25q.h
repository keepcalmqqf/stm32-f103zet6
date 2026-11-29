#ifndef BOARD_W25Q_H
#define BOARD_W25Q_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stddef.h>

#define BOARD_W25Q_PAGE_SIZE    256U
#define BOARD_W25Q_SECTOR_SIZE  4096U
#define BOARD_W25Q_TOTAL_SIZE   (4U * 1024U * 1024U)

uint32_t Board_W25Q_ReadId(void);
void Board_W25Q_Read(uint32_t address, uint8_t *data, uint32_t length);

HAL_StatusTypeDef Board_W25Q_WriteEnable(void);
uint8_t Board_W25Q_ReadStatus(void);
HAL_StatusTypeDef Board_W25Q_WaitBusy(uint32_t timeout_ms);
HAL_StatusTypeDef Board_W25Q_SectorErase(uint32_t address);
HAL_StatusTypeDef Board_W25Q_PageProgram(uint32_t address, const uint8_t *data, uint32_t length);
HAL_StatusTypeDef Board_W25Q_EraseRange(uint32_t address, uint32_t length);
HAL_StatusTypeDef Board_W25Q_Program(uint32_t address, const uint8_t *data, uint32_t length);
HAL_StatusTypeDef Board_W25Q_Verify(uint32_t address, const uint8_t *data, uint32_t length);

#ifdef __cplusplus
}
#endif

#endif
