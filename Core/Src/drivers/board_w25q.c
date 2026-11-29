#include "board_w25q.h"
#include "board_pins.h"
#include "board_spi.h"

#include <string.h>

#define W25Q_CMD_READ_ID        0x9FU
#define W25Q_CMD_READ_DATA      0x03U
#define W25Q_CMD_WRITE_ENABLE   0x06U
#define W25Q_CMD_READ_STATUS    0x05U
#define W25Q_CMD_PAGE_PROGRAM   0x02U
#define W25Q_CMD_SECTOR_ERASE   0x20U
#define W25Q_STATUS_WIP         0x01U

static void W25Q_Select(void)
{
  HAL_GPIO_WritePin(BOARD_W25Q_CS_GPIO_PORT, BOARD_W25Q_CS_PIN, GPIO_PIN_RESET);
}

static void W25Q_Deselect(void)
{
  HAL_GPIO_WritePin(BOARD_W25Q_CS_GPIO_PORT, BOARD_W25Q_CS_PIN, GPIO_PIN_SET);
}

static void W25Q_SendAddress(uint32_t address)
{
  Board_SPI_TransferByte(&hspi1, (uint8_t)(address >> 16));
  Board_SPI_TransferByte(&hspi1, (uint8_t)(address >> 8));
  Board_SPI_TransferByte(&hspi1, (uint8_t)address);
}

static HAL_StatusTypeDef W25Q_CheckRange(uint32_t address, uint32_t length)
{
  if ((address > BOARD_W25Q_TOTAL_SIZE) ||
      (length > BOARD_W25Q_TOTAL_SIZE - address))
  {
    return HAL_ERROR;
  }
  return HAL_OK;
}

uint32_t Board_W25Q_ReadId(void)
{
  uint32_t id = 0U;

  W25Q_Select();
  Board_SPI_TransferByte(&hspi1, W25Q_CMD_READ_ID);
  id |= (uint32_t)Board_SPI_TransferByte(&hspi1, 0xFFU) << 16;
  id |= (uint32_t)Board_SPI_TransferByte(&hspi1, 0xFFU) << 8;
  id |= (uint32_t)Board_SPI_TransferByte(&hspi1, 0xFFU);
  W25Q_Deselect();

  return id;
}

void Board_W25Q_Read(uint32_t address, uint8_t *data, uint32_t length)
{
  if ((data == NULL) || (length == 0U) || (W25Q_CheckRange(address, length) != HAL_OK))
  {
    return;
  }

  W25Q_Select();
  Board_SPI_TransferByte(&hspi1, W25Q_CMD_READ_DATA);
  W25Q_SendAddress(address);
  for (uint32_t index = 0U; index < length; index++)
  {
    data[index] = Board_SPI_TransferByte(&hspi1, 0xFFU);
  }
  W25Q_Deselect();
}

HAL_StatusTypeDef Board_W25Q_WriteEnable(void)
{
  W25Q_Select();
  Board_SPI_TransferByte(&hspi1, W25Q_CMD_WRITE_ENABLE);
  W25Q_Deselect();
  return HAL_OK;
}

uint8_t Board_W25Q_ReadStatus(void)
{
  uint8_t status;

  W25Q_Select();
  Board_SPI_TransferByte(&hspi1, W25Q_CMD_READ_STATUS);
  status = Board_SPI_TransferByte(&hspi1, 0xFFU);
  W25Q_Deselect();

  return status;
}

HAL_StatusTypeDef Board_W25Q_WaitBusy(uint32_t timeout_ms)
{
  uint32_t start = HAL_GetTick();

  while ((Board_W25Q_ReadStatus() & W25Q_STATUS_WIP) != 0U)
  {
    if ((HAL_GetTick() - start) >= timeout_ms)
    {
      return HAL_TIMEOUT;
    }
  }
  return HAL_OK;
}

HAL_StatusTypeDef Board_W25Q_SectorErase(uint32_t address)
{
  if ((address % BOARD_W25Q_SECTOR_SIZE) != 0U) return HAL_ERROR;
  if (W25Q_CheckRange(address, BOARD_W25Q_SECTOR_SIZE) != HAL_OK) return HAL_ERROR;

  if (Board_W25Q_WriteEnable() != HAL_OK) return HAL_ERROR;

  W25Q_Select();
  Board_SPI_TransferByte(&hspi1, W25Q_CMD_SECTOR_ERASE);
  W25Q_SendAddress(address);
  W25Q_Deselect();

  return Board_W25Q_WaitBusy(2000U);
}

HAL_StatusTypeDef Board_W25Q_PageProgram(uint32_t address, const uint8_t *data, uint32_t length)
{
  if ((data == NULL) || (length == 0U) || (length > BOARD_W25Q_PAGE_SIZE)) return HAL_ERROR;
  if (W25Q_CheckRange(address, length) != HAL_OK) return HAL_ERROR;
  if ((address % BOARD_W25Q_PAGE_SIZE) + length > BOARD_W25Q_PAGE_SIZE) return HAL_ERROR;

  if (Board_W25Q_WriteEnable() != HAL_OK) return HAL_ERROR;

  W25Q_Select();
  Board_SPI_TransferByte(&hspi1, W25Q_CMD_PAGE_PROGRAM);
  W25Q_SendAddress(address);
  for (uint32_t index = 0U; index < length; index++)
  {
    Board_SPI_TransferByte(&hspi1, data[index]);
  }
  W25Q_Deselect();

  return Board_W25Q_WaitBusy(1000U);
}

HAL_StatusTypeDef Board_W25Q_EraseRange(uint32_t address, uint32_t length)
{
  uint32_t start;
  uint32_t end;

  if (length == 0U) return HAL_OK;
  if (W25Q_CheckRange(address, length) != HAL_OK) return HAL_ERROR;

  start = address & ~(BOARD_W25Q_SECTOR_SIZE - 1U);
  end = (address + length + BOARD_W25Q_SECTOR_SIZE - 1U) &
        ~(BOARD_W25Q_SECTOR_SIZE - 1U);
  if (end > BOARD_W25Q_TOTAL_SIZE) return HAL_ERROR;

  for (uint32_t sector = start; sector < end; sector += BOARD_W25Q_SECTOR_SIZE)
  {
    if (Board_W25Q_SectorErase(sector) != HAL_OK) return HAL_ERROR;
  }
  return HAL_OK;
}

HAL_StatusTypeDef Board_W25Q_Program(uint32_t address, const uint8_t *data, uint32_t length)
{
  uint32_t offset = 0U;

  if ((data == NULL) && (length != 0U)) return HAL_ERROR;
  if (W25Q_CheckRange(address, length) != HAL_OK) return HAL_ERROR;

  while (offset < length)
  {
    uint32_t page_offset = (address + offset) % BOARD_W25Q_PAGE_SIZE;
    uint32_t chunk = BOARD_W25Q_PAGE_SIZE - page_offset;
    if (chunk > (length - offset)) chunk = length - offset;

    if (Board_W25Q_PageProgram(address + offset, &data[offset], chunk) != HAL_OK)
    {
      return HAL_ERROR;
    }
    offset += chunk;
  }
  return HAL_OK;
}

HAL_StatusTypeDef Board_W25Q_Verify(uint32_t address, const uint8_t *data, uint32_t length)
{
  uint8_t buf[BOARD_W25Q_PAGE_SIZE];
  uint32_t offset = 0U;

  if ((data == NULL) && (length != 0U)) return HAL_ERROR;
  if (W25Q_CheckRange(address, length) != HAL_OK) return HAL_ERROR;

  while (offset < length)
  {
    uint32_t chunk = length - offset;
    if (chunk > sizeof(buf)) chunk = sizeof(buf);

    Board_W25Q_Read(address + offset, buf, chunk);
    if (memcmp(buf, &data[offset], chunk) != 0) return HAL_ERROR;
    offset += chunk;
  }
  return HAL_OK;
}
