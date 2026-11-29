#ifndef APP_DINO_H
#define APP_DINO_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/* Dino Run：一个只用按键（跳跃）的小游戏页面。
 * 页面自己创建/销毁 screen 与定时器，不依赖触摸。*/
void App_Dino_Open(void);
void App_Dino_Close(void);

/* 游戏里按 K4 会置位退出请求，由上层挑合适的时机取走并关闭页面
 * （避免在定时器回调里删掉定时器自己）*/
uint8_t App_Dino_TakeExitRequest(void);

#ifdef __cplusplus
}
#endif

#endif
