#include "app_keys.h"
#include "board_gpio.h"
#include "board_pins.h"

#include <stddef.h>

/* 连续几次采样一致才认电平变化：2 次 @ 主循环 5~10 ms => 10~20 ms 消抖。
 * 比原来自检代码的 3 次更快，跳跃这种要手感的地方不会觉得迟钝。*/
#define APP_KEY_SETTLE_SAMPLES 2U

static uint8_t s_raw[APP_KEY_COUNT];        /* 最近一次读到的原始电平 */
static uint8_t s_stable[APP_KEY_COUNT];     /* 消抖后的稳定电平 */
static uint8_t s_settle[APP_KEY_COUNT];     /* 连续一致次数 */
static uint8_t s_press_event[APP_KEY_COUNT];
static uint8_t s_release_event[APP_KEY_COUNT];
static uint32_t s_down_tick[APP_KEY_COUNT];

void App_Keys_Init(void)
{
  for (uint8_t i = 0U; i < APP_KEY_COUNT; i++)
  {
    s_raw[i] = Board_Key_IsPressed((uint8_t)(i + 1U)) ? 1U : 0U;
    s_stable[i] = s_raw[i];
    s_settle[i] = 0U;
    s_press_event[i] = 0U;
    s_release_event[i] = 0U;
    s_down_tick[i] = HAL_GetTick();
  }
}

void App_Keys_Poll(void)
{
  for (uint8_t i = 0U; i < APP_KEY_COUNT; i++)
  {
    uint8_t raw = Board_Key_IsPressed((uint8_t)(i + 1U)) ? 1U : 0U;

    if (raw != s_raw[i])
    {
      s_raw[i] = raw;
      s_settle[i] = 0U;
    }
    else if (s_settle[i] < APP_KEY_SETTLE_SAMPLES)
    {
      s_settle[i]++;
    }
    else
    {
      /* 已经稳定，无需处理 */
    }

    if ((s_settle[i] >= APP_KEY_SETTLE_SAMPLES) && (s_stable[i] != raw))
    {
      s_stable[i] = raw;
      if (raw != 0U)
      {
        s_press_event[i] = 1U;
        s_down_tick[i] = HAL_GetTick();
      }
      else
      {
        s_release_event[i] = 1U;
      }
    }
  }
}

uint8_t App_Keys_IsDown(uint8_t key)
{
  return (key < APP_KEY_COUNT) ? s_stable[key] : 0U;
}

uint8_t App_Keys_TakePress(uint8_t key)
{
  if (key >= APP_KEY_COUNT)
  {
    return 0U;
  }
  if (s_press_event[key] != 0U)
  {
    s_press_event[key] = 0U;
    return 1U;
  }
  return 0U;
}

uint8_t App_Keys_TakeRelease(uint8_t key)
{
  if (key >= APP_KEY_COUNT)
  {
    return 0U;
  }
  if (s_release_event[key] != 0U)
  {
    s_release_event[key] = 0U;
    return 1U;
  }
  return 0U;
}

uint8_t App_Keys_TakeAnyPress(uint8_t *key)
{
  for (uint8_t i = 0U; i < APP_KEY_COUNT; i++)
  {
    if (s_press_event[i] != 0U)
    {
      s_press_event[i] = 0U;
      if (key != NULL)
      {
        *key = i;
      }
      return 1U;
    }
  }
  return 0U;
}

uint32_t App_Keys_HoldMs(uint8_t key)
{
  if ((key >= APP_KEY_COUNT) || (s_stable[key] == 0U))
  {
    return 0U;
  }
  return (uint32_t)(HAL_GetTick() - s_down_tick[key]);
}

void App_Keys_ClearEvents(void)
{
  for (uint8_t i = 0U; i < APP_KEY_COUNT; i++)
  {
    s_press_event[i] = 0U;
    s_release_event[i] = 0U;
  }
}
