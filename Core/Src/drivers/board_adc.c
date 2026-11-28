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