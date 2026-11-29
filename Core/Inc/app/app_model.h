#ifndef APP_MODEL_H
#define APP_MODEL_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * 全局数据快照：界面只读这里，不直接碰驱动。
 *
 * 为什么要这一层：DS18B20 一次转换要 750 ms，ADC3 换通道也有几十微秒，
 * 直接在 LVGL 的 100 ms 定时器里读，界面必然一顿一顿。
 * 这里用主循环里的协作式状态机采样，每次只推进一步，界面永远读缓存。
 */

typedef struct
{
  uint32_t seq;            /* 每完成一轮采样 +1，界面靠它判断要不要刷新文本 */
  uint32_t uptime_s;

  uint8_t  temp_valid;     /* 1=最近一次 CRC 通过 */
  int32_t  temp_milli_c;   /* 温度 ×1000，避免在界面里用浮点格式化 */

  uint16_t adc_raw;        /* ADC1_IN10 (PC0) 原始值 */
  uint32_t adc_mv;

  uint16_t ch1_raw;        /* ADC3_IN4 (PF6) 4~20 mA */
  uint16_t ch2_raw;        /* ADC3_IN5 (PF7) 4~20 mA */
  uint32_t ch1_micro_a;    /* 电流 ×1e6 不好算，这里存 µA，显示时 /1000 */
  uint32_t ch2_micro_a;

  uint8_t  usb_state;
  uint8_t  usb_ready;
} App_Model;

void App_Model_Init(void);

/* 主循环每轮调一次，内部自己限速，不阻塞 */
void App_Model_Tick(void);

const App_Model *App_Model_Get(void);

#ifdef __cplusplus
}
#endif

#endif /* APP_MODEL_H */
