#ifndef BOARD_LVGL_H
#define BOARD_LVGL_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f1xx_hal.h"
#include "lvgl.h"

/* 初始化 LVGL：注册显示设备（FSMC 并口屏），触摸芯片存在时顺便注册指针输入。
 * 这里只做移植层，不创建界面；界面在 app_ui.c 里按按键操作来搭。
 * 返回 0 表示成功；屏幕未初始化或内存不足时返回 1。*/
uint8_t Board_LVGL_Init(void);

/* 主循环里调用，负责 LVGL 定时任务和界面刷新 */
void Board_LVGL_Process(void);

/* 显示设备句柄（需要在别的模块里挂输入设备时用）*/
lv_display_t *Board_LVGL_GetDisplay(void);

#ifdef __cplusplus
}
#endif

#endif
