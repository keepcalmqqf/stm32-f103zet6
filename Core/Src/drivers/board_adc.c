#include "board_adc.h"

static ADC_HandleTypeDef adc_handle;

void Board_ADC_Init(void)
{
  ADC_ChannelConfTypeDef channel = {0};

  __HAL_RCC_ADC1_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();

  GPIO_InitTypeDef gpio = {0};
  gpio.Pin = BOARD_ADC_INPUT_PIN;
  gpio.Mode = GPIO_MODE_ANALOG;
  gpio.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(BOARD_ADC_INPUT_GPIO_PORT, &gpio);

  adc_handle.Instance = ADC1;
  adc_handle.Init.ScanConvMode = ADC_SCAN_DISABLE;
  adc_handle.Init.ContinuousConvMode = DISABLE;
  adc_handle.Init.DiscontinuousConvMode = DISABLE;
  adc_handle.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  adc_handle.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  adc_handle.Init.NbrOfConversion = 1;
  if (HAL_ADC_Init(&adc_handle) != HAL_OK)
  {
    Error_Handler();
  }

  channel.Channel = BOARD_ADC_CHANNEL;
  channel.Rank = ADC_REGULAR_RANK_1;
  channel.SamplingTime = ADC_SAMPLETIME_55CYCLES_5;
  if (HAL_ADC_ConfigChannel(&adc_handle, &channel) != HAL_OK)
  {
    Error_Handler();
  }
}

uint32_t Board_ADC_ReadRaw(void)
{
  if (HAL_ADC_Start(&adc_handle) != HAL_OK)
  {
    return 0U;
  }
  if (HAL_ADC_PollForConversion(&adc_handle, 100U) != HAL_OK)
  {
    return 0U;
  }
  return HAL_ADC_GetValue(&adc_handle);
}

float Board_ADC_ReadVoltage(void)
{
  return (float)Board_ADC_ReadRaw() * 3.3f / 4095.0f;
}

/* ---------------- ADC3：两路 4~20 mA ---------------- */

#define BOARD_ADC3_CH1_PIN GPIO_PIN_6 /* PF6 = ADC3_IN4 */
#define BOARD_ADC3_CH2_PIN GPIO_PIN_7 /* PF7 = ADC3_IN5 */
#define BOARD_ADC3_SENSE_OHM 150.0f
#define BOARD_ADC3_VREF 3.3f

static ADC_HandleTypeDef adc3_handle;
static uint8_t s_adc3_err;

uint8_t Board_ADC3_LastError(void)
{
  return s_adc3_err;
}

void Board_ADC3_Init(void)
{
  ADC_ChannelConfTypeDef channel = {0};
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_ADC3_CLK_ENABLE();
  __HAL_RCC_GPIOF_CLK_ENABLE();

  gpio.Pin = BOARD_ADC3_CH1_PIN | BOARD_ADC3_CH2_PIN;
  gpio.Mode = GPIO_MODE_ANALOG;
  gpio.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOF, &gpio);

  /* F103 的 ADC 在扫描模式下只在整组结束才置 EOC，逐通道读会卡住，
   * 所以这里关掉扫描，按"单通道、软件触发、每次换通道"的方式采两路。 */
  adc3_handle.Instance = ADC3;
  adc3_handle.Init.ScanConvMode = ADC_SCAN_DISABLE;
  adc3_handle.Init.ContinuousConvMode = DISABLE;
  adc3_handle.Init.DiscontinuousConvMode = DISABLE;
  adc3_handle.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  adc3_handle.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  adc3_handle.Init.NbrOfConversion = 1;
  if (HAL_ADC_Init(&adc3_handle) != HAL_OK)
  {
    Error_Handler();
  }

  /* 4~20 mA 走长线，采样时间拉到最长，降低源阻抗影响 */
  channel.Channel = ADC_CHANNEL_4;
  channel.Rank = ADC_REGULAR_RANK_1;
  channel.SamplingTime = ADC_SAMPLETIME_239CYCLES_5;
  if (HAL_ADC_ConfigChannel(&adc3_handle, &channel) != HAL_OK)
  {
    Error_Handler();
  }
}

/* 换一个规则通道（每次都占 Rank1） */
static uint8_t Board_ADC3_SelectChannel(uint32_t adc_channel)
{
  ADC_ChannelConfTypeDef channel = {0};

  channel.Channel = adc_channel;
  channel.Rank = ADC_REGULAR_RANK_1;
  channel.SamplingTime = ADC_SAMPLETIME_239CYCLES_5;

  return (HAL_ADC_ConfigChannel(&adc3_handle, &channel) == HAL_OK) ? 1U : 0U;
}

/* 单次转换：等 EOC 后取值 */
static uint8_t Board_ADC3_SampleOnce(uint32_t adc_channel, uint16_t *value)
{
  uint32_t guard = 0U;

  if (Board_ADC3_SelectChannel(adc_channel) == 0U)
  {
    return 0U;
  }
  if (HAL_ADC_Start(&adc3_handle) != HAL_OK)
  {
    return 0U;
  }

  while (__HAL_ADC_GET_FLAG(&adc3_handle, ADC_FLAG_EOC) == RESET)
  {
    if (++guard > 100000U)
    {
      (void)HAL_ADC_Stop(&adc3_handle);
      return 0U;
    }
  }

  *value = (uint16_t)HAL_ADC_GetValue(&adc3_handle);
  (void)HAL_ADC_Stop(&adc3_handle);
  return 1U;
}

uint8_t Board_ADC3_ReadRaw(uint16_t *ch1_raw, uint16_t *ch2_raw)
{
  s_adc3_err = 0U;

  if ((ch1_raw == 0) || (ch2_raw == 0))
  {
    s_adc3_err = 1U;
    return 0U;
  }

  if (Board_ADC3_SampleOnce(ADC_CHANNEL_4, ch1_raw) == 0U)
  {
    s_adc3_err = 2U;
    return 0U;
  }

  if (Board_ADC3_SampleOnce(ADC_CHANNEL_5, ch2_raw) == 0U)
  {
    s_adc3_err = 3U;
    return 0U;
  }

  return 1U;
}

float Board_ADC3_RawToMilliamp(uint16_t raw)
{
  float voltage = (float)raw * BOARD_ADC3_VREF / 4095.0f;

  return voltage * 1000.0f / BOARD_ADC3_SENSE_OHM;
}