#include "board_usb_cdc.h"
#include "usbd_core.h"
#include "usbd_desc.h"
#include "usbd_cdc.h"

#define USB_RX_RING_SIZE      256U

USBD_HandleTypeDef hUsbDeviceFS;

static uint8_t s_rxEpBuffer[CDC_DATA_FS_MAX_PACKET_SIZE];
static uint8_t s_txBuffer[CDC_DATA_FS_MAX_PACKET_SIZE];
static volatile uint8_t s_txBusy;
static volatile uint8_t s_dtr;

static uint8_t s_rxRing[USB_RX_RING_SIZE];
static volatile uint16_t s_rxRingHead;
static volatile uint16_t s_rxRingTail;

/* ------------------------------------------------------------------ */
/* CDC 类回调（都在 USB 中断里跑，只做搬运）                          */
/* ------------------------------------------------------------------ */
static void RxRingPush(const uint8_t *data, uint32_t length)
{
  for (uint32_t i = 0U; i < length; i++)
  {
    uint16_t next = (uint16_t)((s_rxRingHead + 1U) % USB_RX_RING_SIZE);

    if (next != s_rxRingTail)
    {
      s_rxRing[s_rxRingHead] = data[i];
      s_rxRingHead = next;
    }
  }
}

static int8_t CDC_Init_FS(void)
{
  s_txBusy = 0U;
  (void)USBD_CDC_SetTxBuffer(&hUsbDeviceFS, s_txBuffer, 0U);
  (void)USBD_CDC_SetRxBuffer(&hUsbDeviceFS, s_rxEpBuffer);
  return (int8_t)USBD_OK;
}

static int8_t CDC_DeInit_FS(void)
{
  s_txBusy = 0U;
  s_dtr = 0U;
  return (int8_t)USBD_OK;
}

static int8_t CDC_Control_FS(uint8_t cmd, uint8_t *pbuf, uint16_t length)
{
  (void)length;

  switch (cmd)
  {
    case CDC_SET_LINE_CODING:   /* 0x20：波特率/校验等，虚拟串口不关心 */
      break;

    case CDC_SET_CONTROL_LINE_STATE: /* 0x22：bit0=DTR，bit1=RTS */
      s_dtr = (uint8_t)(pbuf[0] & 0x01U);
      break;

    case CDC_SEND_BREAK:        /* 0x23 */
      break;

    default:
      break;
  }

  return (int8_t)USBD_OK;
}

static int8_t CDC_Receive_FS(uint8_t *Buf, uint32_t *Len)
{
  RxRingPush(Buf, *Len);
  (void)USBD_CDC_SetRxBuffer(&hUsbDeviceFS, s_rxEpBuffer);
  (void)USBD_CDC_ReceivePacket(&hUsbDeviceFS);
  return (int8_t)USBD_OK;
}

static int8_t CDC_TransmitCplt_FS(uint8_t *Buf, uint32_t *Len, uint8_t epnum)
{
  (void)Buf;
  (void)Len;
  (void)epnum;
  s_txBusy = 0U;
  return (int8_t)USBD_OK;
}

static USBD_CDC_ItfTypeDef s_cdcFops = {
  CDC_Init_FS,
  CDC_DeInit_FS,
  CDC_Control_FS,
  CDC_Receive_FS,
  CDC_TransmitCplt_FS,
};

/* ------------------------------------------------------------------ */
/* 对外接口                                                            */
/* ------------------------------------------------------------------ */
uint8_t Board_USB_Init(void)
{
  if (USBD_Init(&hUsbDeviceFS, &FS_Desc, DEVICE_FS) != USBD_OK)
  {
    return 1U;
  }
  if (USBD_RegisterClass(&hUsbDeviceFS, &USBD_CDC) != USBD_OK)
  {
    return 2U;
  }
  if (USBD_CDC_RegisterInterface(&hUsbDeviceFS, &s_cdcFops) != USBD_OK)
  {
    return 3U;
  }
  if (USBD_Start(&hUsbDeviceFS) != USBD_OK)
  {
    return 4U;
  }

  return 0U;
}

uint8_t Board_USB_IsReady(void)
{
  return (hUsbDeviceFS.dev_state == USBD_STATE_CONFIGURED) ? 1U : 0U;
}

uint8_t Board_USB_GetState(void)
{
  return hUsbDeviceFS.dev_state;
}

uint8_t Board_USB_GetDtr(void)
{
  return s_dtr;
}

uint8_t Board_USB_Write(const uint8_t *data, uint16_t length)
{
  uint16_t chunk;

  if ((hUsbDeviceFS.dev_state != USBD_STATE_CONFIGURED) || (length == 0U))
  {
    return 1U;
  }
  if (s_txBusy != 0U)
  {
    return 2U;
  }

  /* 一个端点包最多 64 字节，超出的部分由调用方自己分段重试 */
  chunk = (length > CDC_DATA_FS_MAX_PACKET_SIZE) ? (uint16_t)CDC_DATA_FS_MAX_PACKET_SIZE : length;

  memcpy(s_txBuffer, data, chunk);
  s_txBusy = 1U;
  (void)USBD_CDC_SetTxBuffer(&hUsbDeviceFS, s_txBuffer, chunk);
  if (USBD_CDC_TransmitPacket(&hUsbDeviceFS) != USBD_OK)
  {
    s_txBusy = 0U;
    return 3U;
  }

  return 0U;
}

uint8_t Board_USB_WriteBlocking(const uint8_t *data, uint16_t length, uint32_t timeoutMs)
{
  uint32_t start = HAL_GetTick();
  uint16_t sent = 0U;

  while (sent < length)
  {
    uint16_t chunk = (uint16_t)(length - sent);
    uint8_t status;

    if (chunk > CDC_DATA_FS_MAX_PACKET_SIZE)
    {
      chunk = (uint16_t)CDC_DATA_FS_MAX_PACKET_SIZE;
    }

    while ((uint32_t)(HAL_GetTick() - start) < timeoutMs)
    {
      status = Board_USB_Write(&data[sent], chunk);
      if (status == 0U)
      {
        break;
      }
      if (status != 2U)   /* 不是"忙"就是真出错，别再等 */
      {
        return status;
      }
    }

    if ((uint32_t)(HAL_GetTick() - start) >= timeoutMs)
    {
      return 4U;
    }

    /* 等这一包发完再送下一包 */
    while ((s_txBusy != 0U) && ((uint32_t)(HAL_GetTick() - start) < timeoutMs))
    {
    }
    if (s_txBusy != 0U)
    {
      return 4U;
    }

    sent = (uint16_t)(sent + chunk);
  }

  /* 整 64 字节包之后补一个 ZLP，否则主机要等超时才收到数据 */
  if ((length > 0U) && ((length % CDC_DATA_FS_MAX_PACKET_SIZE) == 0U))
  {
    s_txBusy = 1U;
    (void)USBD_CDC_SetTxBuffer(&hUsbDeviceFS, s_txBuffer, 0U);
    (void)USBD_CDC_TransmitPacket(&hUsbDeviceFS);
    while ((s_txBusy != 0U) && ((uint32_t)(HAL_GetTick() - start) < timeoutMs))
    {
    }
  }

  return 0U;
}

uint8_t Board_USB_Read(uint8_t *byte)
{
  if ((byte == NULL) || (s_rxRingHead == s_rxRingTail))
  {
    return 1U;
  }

  *byte = s_rxRing[s_rxRingTail];
  s_rxRingTail = (uint16_t)((s_rxRingTail + 1U) % USB_RX_RING_SIZE);
  return 0U;
}

uint16_t Board_USB_RxCount(void)
{
  return (uint16_t)((s_rxRingHead + USB_RX_RING_SIZE - s_rxRingTail) % USB_RX_RING_SIZE);
}
