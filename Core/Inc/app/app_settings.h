#ifndef APP_SETTINGS_H
#define APP_SETTINGS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * 掉电保存的用户设置（M24C02，8 字节一页，一次写完）。
 * 布局：[0xA5][ver=1][led_mode][led_bright][backlight][chk]
 * chk = 0x5A ^ 前 5 字节之和；校验不过就整组回默认值，不会拿脏数据去点灯。
 */

#define APP_LED_MODE_IDLE    0U   /* 待机微光：固定暗青 */
#define APP_LED_MODE_RAINBOW 1U   /* 色轮 */
#define APP_LED_MODE_BREATH  2U   /* 呼吸 */
#define APP_LED_MODE_SINGLE  3U   /* 单色（青色） */
#define APP_LED_MODE_COUNT   4U

typedef struct
{
  uint8_t led_mode;
  uint8_t led_bright;   /* LED 峰值亮度 1~255 */
  uint8_t backlight;    /* 背光 0~100 % */
} App_Settings;

void App_Settings_Load(App_Settings *settings);
void App_Settings_Save(const App_Settings *settings);

#ifdef __cplusplus
}
#endif

#endif /* APP_SETTINGS_H */
