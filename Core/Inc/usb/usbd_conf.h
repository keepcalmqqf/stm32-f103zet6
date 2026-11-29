#ifndef __USBD_CONF_H
#define __USBD_CONF_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f1xx_hal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* USB 设备口（原理图第 1 页 USB1 → PA12=USB-DP / PA11=USB-DN）
 * 这里只跑 FS 设备模式，一个 CDC 类，USB 库的运行参数都集中在本文件。 */

#define USBD_MAX_NUM_INTERFACES        2U   /* CDC 要有通信接口 + 数据接口 */
#define USBD_MAX_NUM_CONFIGURATION     1U
#define USBD_MAX_SUPPORTED_CLASS       1U
#define USBD_MAX_CLASS_ENDPOINTS       3U   /* EP1 IN/OUT + EP2 CMD */
#define USBD_MAX_CLASS_INTERFACES      2U
#define USBD_MAX_STR_DESC_SIZ          128U
#define USBD_DEBUG_LEVEL               0U
#define USBD_SELF_POWERED              1U
#define USBD_MAX_POWER                 0x32U /* 100 mA */
#define USBD_SUPPORT_USER_STRING_DESC  0U
#define USBD_CLASS_USER_STRING_DESC    0U
#define USBD_CLASS_BOS_ENABLED         0U
#define USBD_LPM_ENABLED               0U
#define USBD_USER_REGISTER_CALLBACK    0U

/* 注意：不要定义 USE_USBD_COMPOSITE —— 库内部用 #ifdef 判断，
 * 一旦定义（哪怕是 0）就会切到复合设备那套带 ClassId 的接口。 */

#define DEVICE_FS                      0U

/* USB 库用到的内存/延时接口，直接映射到 newlib 的 heap 和 HAL 延时 */
#define USBD_malloc                    malloc
#define USBD_free                      free
#define USBD_memset                    memset
#define USBD_memcpy                    memcpy
#define USBD_Delay                     HAL_Delay

#ifdef __cplusplus
}
#endif

#endif /* __USBD_CONF_H */
