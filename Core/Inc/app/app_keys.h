#ifndef APP_KEYS_H
#define APP_KEYS_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/*
 * 板载 4 键的软件层（屏幕无触摸，全部交互靠这 4 个键）。
 *
 * 物理连接见 board_pins.h：
 *   KEY-1 = PF8   低有效      KEY-3 = PF10  高有效
 *   KEY-2 = PF9   低有效      KEY-4 = PF11  高有效
 *
 * 界面里的角色固定为：
 *   K1 上移      K2 下移      K3 确认      K4 返回
 */
typedef enum
{
  APP_KEY_PREV = 0,
  APP_KEY_NEXT = 1,
  APP_KEY_OK = 2,
  APP_KEY_BACK = 3
} App_KeyId;

#define APP_KEY_COUNT 4U

/* 采样两个电平后生效（约 10~20 ms）。*/
void App_Keys_Init(void);

/* 主循环里周期调用（建议 5~10 ms 一次），内部完成消抖和事件生成。*/
void App_Keys_Poll(void);

/* 当前稳定电平：1 按下 / 0 松开 */
uint8_t App_Keys_IsDown(uint8_t key);

/* 取一次性事件：读到返回 1 并清零，没有返回 0 */
uint8_t App_Keys_TakePress(uint8_t key);
uint8_t App_Keys_TakeRelease(uint8_t key);

/* 取任意键的按下事件，*key 写入是哪个键；返回 1 表示取到了 */
uint8_t App_Keys_TakeAnyPress(uint8_t *key);

/* 当前按住的时长（ms），没按住返回 0 */
uint32_t App_Keys_HoldMs(uint8_t key);

/* 丢掉所有尚未取走的边沿事件（切页面时用，避免上一页的按键漏到新页面）*/
void App_Keys_ClearEvents(void);

#ifdef __cplusplus
}
#endif

#endif
