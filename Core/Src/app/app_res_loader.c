#include "app_res_loader.h"
#include "app_font_res.h"
#include "board_uart.h"
#include "board_w25q.h"

#include <stdbool.h>
#include <string.h>

#define RES_RX_RING_SIZE   1024U
#define RES_CHUNK_SIZE     512U
#define RES_SYNC1          0xAAU
#define RES_SYNC2          0x55U
#define RES_CMD_PROGRAM    0x01U
#define RES_ACK            0x06U
#define RES_NACK           0x15U

typedef enum
{
  RES_ST_SYNC1 = 0U,
  RES_ST_SYNC2,
  RES_ST_CMD,
  RES_ST_LEN,
  RES_ST_CRC,
  RES_ST_DATA,
} ResState;

static volatile uint8_t s_rxRing[RES_RX_RING_SIZE];
static volatile uint16_t s_rxHead;
static volatile uint16_t s_rxTail;
static uint8_t s_rxByte;

static ResState s_state = RES_ST_SYNC1;
static uint8_t s_header[8U];
static uint8_t s_headerIndex;
static uint32_t s_expected;
static uint32_t s_expectedCrc;
static uint32_t s_received;
static uint32_t s_calcCrc;
static uint32_t s_writeAddr;
static uint32_t s_erasedSector;
static uint8_t s_chunk[RES_CHUNK_SIZE];
static uint16_t s_chunkLen;

static void ResRxPush(uint8_t byte)
{
  uint16_t next = (uint16_t)((s_rxHead + 1U) % RES_RX_RING_SIZE);
  if (next != s_rxTail)
  {
    s_rxRing[s_rxHead] = byte;
    s_rxHead = next;
  }
}

static bool ResRxPop(uint8_t *byte)
{
  if (s_rxHead == s_rxTail)
  {
    return false;
  }
  *byte = s_rxRing[s_rxTail];
  s_rxTail = (uint16_t)((s_rxTail + 1U) % RES_RX_RING_SIZE);
  return true;
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    ResRxPush(s_rxByte);
    (void)HAL_UART_Receive_IT(huart, &s_rxByte, 1U);
  }
}

void USART1_IRQHandler(void)
{
  HAL_UART_IRQHandler(&huart1);
}

static void ResSendByte(uint8_t byte)
{
  (void)HAL_UART_Transmit(&huart1, &byte, 1U, 50U);
}

static uint32_t ResCrc32Update(uint32_t crc, const uint8_t *data, uint32_t length)
{
  for (uint32_t i = 0U; i < length; i++)
  {
    crc ^= data[i];
    for (uint32_t bit = 0U; bit < 8U; bit++)
    {
      uint32_t mask = (crc & 1U) != 0U ? 0xEDB88320U : 0U;
      crc = (crc >> 1) ^ mask;
    }
  }
  return crc;
}

static uint32_t ResReadU32LE(const uint8_t *p)
{
  return ((uint32_t)p[0]) | ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void ResReset(void)
{
  s_state = RES_ST_SYNC1;
  s_headerIndex = 0U;
  s_expected = 0U;
  s_expectedCrc = 0U;
  s_received = 0U;
  s_calcCrc = 0U;
  s_writeAddr = 0U;
  s_erasedSector = 0xFFFFFFFFU;
  s_chunkLen = 0U;
}

static HAL_StatusTypeDef ResProgramChunk(void)
{
  uint32_t sector = s_writeAddr & ~(BOARD_W25Q_SECTOR_SIZE - 1U);

  if (sector != s_erasedSector)
  {
    if (Board_W25Q_EraseRange(sector, BOARD_W25Q_SECTOR_SIZE) != HAL_OK)
    {
      return HAL_ERROR;
    }
    s_erasedSector = sector;
  }
  return Board_W25Q_Program(s_writeAddr, s_chunk, s_chunkLen);
}

static void ResHandleByte(uint8_t byte)
{
  switch (s_state)
  {
    case RES_ST_SYNC1:
      if (byte == RES_SYNC1) s_state = RES_ST_SYNC2;
      break;

    case RES_ST_SYNC2:
      s_state = (byte == RES_SYNC2) ? RES_ST_CMD : RES_ST_SYNC1;
      break;

    case RES_ST_CMD:
      if (byte == RES_CMD_PROGRAM)
      {
        s_headerIndex = 0U;
        s_state = RES_ST_LEN;
      }
      else
      {
        s_state = RES_ST_SYNC1;
      }
      break;

    case RES_ST_LEN:
    case RES_ST_CRC:
      s_header[s_headerIndex++] = byte;
      if (s_headerIndex == 4U)
      {
        if (s_state == RES_ST_LEN)
        {
          s_expected = ResReadU32LE(s_header);
          s_headerIndex = 0U;
          s_state = RES_ST_CRC;
        }
        else
        {
          s_expectedCrc = ResReadU32LE(s_header);
          if ((s_expected == 0U) || (s_expected > APP_FONT_BANK_MAX_SIZE))
          {
            ResSendByte(RES_NACK);
            ResReset();
            break;
          }
          s_received = 0U;
          s_calcCrc = 0xFFFFFFFFU;
          s_writeAddr = 0U;
          s_erasedSector = 0xFFFFFFFFU;
          s_chunkLen = 0U;
          s_state = RES_ST_DATA;
          ResSendByte(RES_ACK);
          Board_UART_Printf(&huart1, "[RES] receiving %lu bytes\r\n",
                            (unsigned long)s_expected);
        }
      }
      break;

    case RES_ST_DATA:
      s_chunk[s_chunkLen++] = byte;
      s_received++;
      s_calcCrc = ResCrc32Update(s_calcCrc, &byte, 1U);

      if ((s_chunkLen == RES_CHUNK_SIZE) || (s_received == s_expected))
      {
        if (ResProgramChunk() != HAL_OK)
        {
          ResSendByte(RES_NACK);
          Board_UART_Print(&huart1, "[RES] program FAIL\r\n");
          ResReset();
          break;
        }
        s_writeAddr += s_chunkLen;
        s_chunkLen = 0U;
        ResSendByte(RES_ACK);

        if (s_received == s_expected)
        {
          uint32_t crc = ~s_calcCrc;
          if (crc == s_expectedCrc)
          {
            ResSendByte(RES_ACK);
            Board_UART_Printf(&huart1, "[RES] bank OK len=%lu crc=%08lX\r\n",
                              (unsigned long)s_expected, (unsigned long)crc);
          }
          else
          {
            ResSendByte(RES_NACK);
            Board_UART_Printf(&huart1, "[RES] CRC FAIL got=%08lX want=%08lX\r\n",
                              (unsigned long)crc, (unsigned long)s_expectedCrc);
          }
          ResReset();
        }
      }
      break;

    default:
      ResReset();
      break;
  }
}

void App_ResLoader_Init(void)
{
  ResReset();
  HAL_NVIC_SetPriority(USART1_IRQn, 5U, 0U);
  HAL_NVIC_EnableIRQ(USART1_IRQn);
  (void)HAL_UART_Receive_IT(&huart1, &s_rxByte, 1U);
}

void App_ResLoader_Tick(void)
{
  uint8_t byte;

  while (ResRxPop(&byte))
  {
    ResHandleByte(byte);
  }
}
