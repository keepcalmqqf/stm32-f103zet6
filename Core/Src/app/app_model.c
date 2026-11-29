#include "app_model.h"

#include "board_adc.h"
#include "board_ds18b20.h"
#include "board_usb_cdc.h"
#include "main.h"

/* 采样节奏：便宜的先采，DS18B20 拆成「发转换」和「读结果」两步，中间只等时钟 */
#define MODEL_SAMPLE_PERIOD_MS 1000U
#define MODEL_TEMP_WAIT_MS     800U   /* 手册 750 ms，留 50 ms 余量 */

typedef enum
{
  MODEL_IDLE = 0,
  MODEL_WAIT_TEMP
} Model_State;

static App_Model s_model;
static Model_State s_state;
static uint32_t s_last_sample_ms;
static uint32_t s_temp_deadline_ms;

static void Model_SampleFast(void)
{
  uint16_t ch1 = 0U;
  uint16_t ch2 = 0U;

  s_model.uptime_s = HAL_GetTick() / 1000U;

  s_model.adc_raw = (uint16_t)Board_ADC_ReadRaw();
  s_model.adc_mv = ((uint32_t)s_model.adc_raw * 3300U) / 4096U;

  if (Board_ADC3_ReadRaw(&ch1, &ch2) == 0U)
  {
    s_model.ch1_raw = ch1;
    s_model.ch2_raw = ch2;
    /* I(µA) = V(mV) / 150 Ω × 1000 = V(mV) × 1000 / 150 */
    s_model.ch1_micro_a = ((uint32_t)ch1 * 3300U / 4096U) * 1000U / 150U;
    s_model.ch2_micro_a = ((uint32_t)ch2 * 3300U / 4096U) * 1000U / 150U;
  }
  else
  {
    s_model.ch1_raw = 0U;
    s_model.ch2_raw = 0U;
    s_model.ch1_micro_a = 0U;
    s_model.ch2_micro_a = 0U;
  }

  s_model.usb_state = Board_USB_GetState();
  s_model.usb_ready = Board_USB_IsReady();
  s_model.seq++;
}

void App_Model_Init(void)
{
  s_state = MODEL_IDLE;
  s_last_sample_ms = HAL_GetTick();
  s_temp_deadline_ms = 0U;

  Model_SampleFast();

  /* 开机就把第一次转换发出去，界面第一次进 SENSORS 时已经有数 */
  if (Board_DS18B20_StartConversion() != 0U)
  {
    s_state = MODEL_WAIT_TEMP;
    s_temp_deadline_ms = HAL_GetTick() + MODEL_TEMP_WAIT_MS;
  }
}

void App_Model_Tick(void)
{
  const uint32_t now = HAL_GetTick();

  if (s_state == MODEL_WAIT_TEMP)
  {
    if ((int32_t)(now - s_temp_deadline_ms) >= 0)
    {
      float temperature = 0.0f;

      if (Board_DS18B20_ReadScratchpad(&temperature) != 0U)
      {
        s_model.temp_milli_c = (int32_t)(temperature * 1000.0f);
        s_model.temp_valid = 1U;
      }
      else
      {
        s_model.temp_valid = 0U;
      }
      s_model.seq++;
      s_state = MODEL_IDLE;
      s_last_sample_ms = now;
    }
    return;
  }

  if ((uint32_t)(now - s_last_sample_ms) >= MODEL_SAMPLE_PERIOD_MS)
  {
    Model_SampleFast();
    s_last_sample_ms = now;

    if (Board_DS18B20_StartConversion() != 0U)
    {
      s_state = MODEL_WAIT_TEMP;
      s_temp_deadline_ms = now + MODEL_TEMP_WAIT_MS;
    }
    else
    {
      s_model.temp_valid = 0U;
    }
  }
}

const App_Model *App_Model_Get(void)
{
  return &s_model;
}
