#ifndef BOARD_TOUCH_H
#define BOARD_TOUCH_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f1xx_hal.h"

/* GT911 电容触摸（I2C1: SCL=PB6, SDA=PB7, INT=PC1, RST=PC2）
 * 返回 0 表示找到触摸芯片，1 表示未检测到。 */
uint8_t Board_Touch_Init(void);

/* 触摸是否可用 */
uint8_t Board_Touch_IsReady(void);

/* 扫描 I2C1 总线，把所有应答的 7 位地址写进 found（最多 max 个），返回个数。
 * 模块没插、没供电、或者根本没有触摸芯片时返回 0。 */
uint8_t Board_Touch_ScanBus(uint8_t *found, uint8_t max);

/* 线路检测：把 SCL/SDA 设成下拉输入再读电平。
 * 读到 1 说明线上有外部上拉（模块接着），读到 0 说明这条线是悬空的。 */
void Board_Touch_CheckWiring(uint8_t *scl_high, uint8_t *sda_high);

/* 读一次触摸点：有按下返回 1，并把坐标写入 x/y */
uint8_t Board_Touch_Read(uint16_t *x, uint16_t *y);

#ifdef __cplusplus
}
#endif

#endif
