#ifndef BOARD_USB_CDC_H
#define BOARD_USB_CDC_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/* 板载 USB1 设备口（原理图第 1 页）：PA12=USB-DP、PA11=USB-DN，
 * 板上没有 USB-UART，这个口就是唯一原生上位机通道。
 * 做成 CDC-ACM 虚拟串口，插上电脑就是一路 COM。 */

/* 返回值：0=成功，其它=USBD 错误码（1 失败 / 2 忙） */
uint8_t Board_USB_Init(void);

/* 已枚举（主机完成 SET_CONFIGURATION）才算 ready */
uint8_t Board_USB_IsReady(void);

/* USBD 状态机状态，见 USBD_STATE_* */
uint8_t Board_USB_GetState(void);

/* 主机是否置了 DTR（打开串口工具时为 1） */
uint8_t Board_USB_GetDtr(void);

/* 发送：非阻塞，返回 0 表示已塞进端点，2 表示上一次还没发完 */
uint8_t Board_USB_Write(const uint8_t *data, uint16_t length);

/* 发送：等到发完或超时，返回 0 表示发完 */
uint8_t Board_USB_WriteBlocking(const uint8_t *data, uint16_t length, uint32_t timeoutMs);

/* 接收：从环形缓冲取一个字节，0=取到，1=空 */
uint8_t Board_USB_Read(uint8_t *byte);

/* 环形缓冲里还有多少字节 */
uint16_t Board_USB_RxCount(void);

#ifdef __cplusplus
}
#endif

#endif
