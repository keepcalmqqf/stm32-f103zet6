#ifndef APP_BOOT_H
#define APP_BOOT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * 开机动画（LVGL）。
 *
 * 调用顺序（见 main.c 第 13 阶段）：
 *   Board_LVGL_Init();   // 显示设备就绪
 *   App_Keys_Init();     // 动画期间要能按键跳过
 *   App_Boot_Start();    // 建屏 + 起进场动画
 *   App_Boot_Run();      // 泵 LVGL 直到播完 / 按键跳过
 *   App_UI_Init();       // 建主菜单并切过去
 *   App_Boot_Close();    // 主菜单已在前面，这时删动画屏才安全
 *
 * 时间轴：进场 700 ms + 进度条 1900 ms + 停顿 320 ms ≈ 2.9 s。
 * 400 ms 之后任意键可跳过；跳过与播完都会打印一行 UART 日志。
 */

void App_Boot_Start(void);
void App_Boot_Run(void);
void App_Boot_Close(void);
uint8_t App_Boot_WasSkipped(void);

#ifdef __cplusplus
}
#endif

#endif /* APP_BOOT_H */
