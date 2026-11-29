#include "usbd_desc.h"
#include "usbd_conf.h"

/* VID/PID 沿用 ST 虚拟串口那组：Windows 10/11 会直接挂 usbser.sys，
 * 插上就多一个 COM 口，不需要装驱动。 */
#define USBD_VID                       0x0483U
#define USBD_PID                       0x5740U
#define USBD_LANGID_STRING             0x0409U
#define USBD_MANUFACTURER_STRING       "STM32F103ZET6"
#define USBD_PRODUCT_STRING            "Virtual COM Port"
#define USBD_CONFIGURATION_STRING      "CDC Config"
#define USBD_INTERFACE_STRING          "CDC Interface"

#define USBD_DEVICE_DESC_SIZE          18U
#define USBD_SERIAL_CHARS              24U  /* 96 bit UID 全打成十六进制 */

/* 设备描述符：bDeviceClass=0x02 让主机直接按 CDC 认，不用看接口 */
static uint8_t s_deviceDesc[USBD_DEVICE_DESC_SIZE] = {
  USBD_DEVICE_DESC_SIZE,        /* bLength */
  USB_DESC_TYPE_DEVICE,         /* bDescriptorType */
  0x00U, 0x02U,                 /* bcdUSB = 2.00 */
  0x02U,                        /* bDeviceClass = CDC */
  0x00U,                        /* bDeviceSubClass */
  0x00U,                        /* bDeviceProtocol */
  0x40U,                        /* bMaxPacketSize0 = 64 */
  (uint8_t)(USBD_VID & 0xFFU), (uint8_t)(USBD_VID >> 8),
  (uint8_t)(USBD_PID & 0xFFU), (uint8_t)(USBD_PID >> 8),
  0x00U, 0x01U,                 /* bcdDevice = 1.00 */
  0x01U,                        /* iManufacturer */
  0x02U,                        /* iProduct */
  0x03U,                        /* iSerialNumber */
  0x01U                         /* bNumConfigurations */
};

static uint8_t s_langIdDesc[4] = {
  0x04U, USB_DESC_TYPE_STRING,
  (uint8_t)(USBD_LANGID_STRING & 0xFFU), (uint8_t)(USBD_LANGID_STRING >> 8)
};

/* 字符串描述符只有一条请求在处理，一个静态缓冲够用 */
static uint8_t s_stringDesc[USBD_MAX_STR_DESC_SIZ];

static uint8_t *MakeStringDesc(const char *ascii, uint16_t *length)
{
  uint16_t index;
  uint16_t chars = (uint16_t)strlen(ascii);

  if (chars > ((USBD_MAX_STR_DESC_SIZ - 2U) / 2U))
  {
    chars = (USBD_MAX_STR_DESC_SIZ - 2U) / 2U;
  }

  s_stringDesc[0] = (uint8_t)(2U + (chars * 2U));
  s_stringDesc[1] = USB_DESC_TYPE_STRING;
  for (index = 0U; index < chars; index++)
  {
    s_stringDesc[2U + (index * 2U)] = (uint8_t)ascii[index];
    s_stringDesc[3U + (index * 2U)] = 0U;
  }

  *length = s_stringDesc[0];
  return s_stringDesc;
}

static uint8_t *GetDeviceDescriptor(USBD_SpeedTypeDef speed, uint16_t *length)
{
  (void)speed;
  *length = USBD_DEVICE_DESC_SIZE;
  return s_deviceDesc;
}

static uint8_t *GetLangIDStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length)
{
  (void)speed;
  *length = sizeof(s_langIdDesc);
  return s_langIdDesc;
}

static uint8_t *GetManufacturerStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length)
{
  (void)speed;
  return MakeStringDesc(USBD_MANUFACTURER_STRING, length);
}

static uint8_t *GetProductStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length)
{
  (void)speed;
  return MakeStringDesc(USBD_PRODUCT_STRING, length);
}

/* 序列号取芯片 96 bit 唯一 ID（0x1FFFF7E8），每块板都不一样，
 * 插多块板时 Windows 才能分到不同的 COM 口号。 */
static uint8_t *GetSerialStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length)
{
  static char serial[USBD_SERIAL_CHARS + 1U];
  static const char hex[] = "0123456789ABCDEF";
  uint32_t word;
  uint8_t index = 0U;

  (void)speed;

  for (uint8_t i = 0U; i < 3U; i++)
  {
    word = *(volatile uint32_t *)(UID_BASE + (i * 4U));
    for (int8_t nibble = 7; nibble >= 0; nibble--)
    {
      serial[index++] = hex[(word >> ((uint8_t)nibble * 4U)) & 0x0FU];
    }
  }
  serial[index] = '\0';

  return MakeStringDesc(serial, length);
}

static uint8_t *GetConfigStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length)
{
  (void)speed;
  return MakeStringDesc(USBD_CONFIGURATION_STRING, length);
}

static uint8_t *GetInterfaceStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length)
{
  (void)speed;
  return MakeStringDesc(USBD_INTERFACE_STRING, length);
}

USBD_DescriptorsTypeDef FS_Desc = {
  GetDeviceDescriptor,
  GetLangIDStrDescriptor,
  GetManufacturerStrDescriptor,
  GetProductStrDescriptor,
  GetSerialStrDescriptor,
  GetConfigStrDescriptor,
  GetInterfaceStrDescriptor,
};
