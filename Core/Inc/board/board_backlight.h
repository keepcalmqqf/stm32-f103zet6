#ifndef BOARD_BACKLIGHT_H
#define BOARD_BACKLIGHT_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "board_pins.h"

/* LCD 背光：PB0 = TIM3_CH3（原理图第 12 页 LCD-BG）。
 * 之前只有 GPIO 通断，现在改成 20 kHz PWM，可 0~100% 调亮度。 */
void Board_Backlight_Init(void);

/* percent: 0=灭，100=最亮（超出范围自动截断） */
void Board_Backlight_SetPercent(uint8_t percent);
uint8_t Board_Backlight_GetPercent(void);

/* 兼容旧接口：1=最亮，0=熄灭 */
void Board_Backlight_On(uint8_t on);

#ifdef __cplusplus
}
#endif

#endif
