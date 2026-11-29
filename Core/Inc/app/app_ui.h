#ifndef APP_UI_H
#define APP_UI_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/* 按键界面：主菜单 / 系统信息 / WS2812 彩虹 / Dino 小游戏。
 * 屏幕不支持触摸，全部交互走板载 4 键。*/
void App_UI_Init(void);

/* 主循环里调用：处理蜂鸣器关断、游戏退出请求等零碎事 */
void App_UI_Process(void);

/* 回到主菜单（菜单项、游戏、页面都用它返回）*/
void App_UI_GoHome(void);

/* 蜂鸣器响 ms 毫秒，非阻塞 */
void App_Buzzer_Beep(uint16_t ms);

#ifdef __cplusplus
}
#endif

#endif
