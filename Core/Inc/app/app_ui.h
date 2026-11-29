#ifndef APP_UI_H
#define APP_UI_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/*
 * 设备仪表盘界面（屏幕无触摸，全部交互走板载 4 键）。
 *
 * 首页：顶栏（型号 + USB 状态）、运行时长卡、三格实时指标（温度 / 电位器 / 4-20 mA）、
 *       5 个功能入口（SENSORS / STORAGE / RADIO / LIGHT / SYSTEM）。
 *
 * 页面生命周期统一走页注册表：只有首页常驻，子页按需建、离开即删，
 * 任意时刻保证「首页 + 一个子页」，不会把 28 KB 的 LVGL 堆吃穿。
 */
void App_UI_Init(void);

/* 主循环里调用：处理蜂鸣器关断等零碎事 */
void App_UI_Process(void);

/* 回首页：释放所有子页、重建菜单焦点、LED 回待机色 */
void App_UI_GoHome(void);

/* 蜂鸣器响 ms 毫秒，非阻塞 */
void App_Buzzer_Beep(uint16_t ms);

#ifdef __cplusplus
}
#endif

#endif
