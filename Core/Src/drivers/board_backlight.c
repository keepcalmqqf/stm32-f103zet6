#include "board_backlight.h"

/* TIM3 挂在 APB1，72 MHz 定时器时钟。
 * PSC=0，ARR=3599 -> 72e6 / 3600 = 20 kHz，人眼不闪、也不干扰摄像头。 */
#define BOARD_BACKLIGHT_PERIOD 3599U

static TIM_HandleTypeDef htim3;
static uint8_t s_percent = 100U;

void Board_Backlight_Init(void)
{
  GPIO_InitTypeDef gpio = {0};
  TIM_OC_InitTypeDef oc = {0};

  __HAL_RCC_TIM3_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /* PB0 复用推挽，交给 TIM3_CH3 */
  gpio.Pin = BOARD_LCD_BL_PIN;
  gpio.Mode = GPIO_MODE_AF_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(BOARD_LCD_BL_GPIO_PORT, &gpio);

  htim3.Instance = TIM3;
  htim3.Init.Prescaler = 0U;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = BOARD_BACKLIGHT_PERIOD;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_PWM_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }

  oc.OCMode = TIM_OCMODE_PWM1;
  oc.Pulse = BOARD_BACKLIGHT_PERIOD;
  /* 板子背光高有效；如果哪天换成低有效屏，把 BOARD_LCD_BACKLIGHT_ACTIVE_HIGH 改成 0 即可 */
  oc.OCPolarity = (BOARD_LCD_BACKLIGHT_ACTIVE_HIGH != 0) ? TIM_OCPOLARITY_HIGH : TIM_OCPOLARITY_LOW;
  oc.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim3, &oc, TIM_CHANNEL_3) != HAL_OK)
  {
    Error_Handler();
  }

  if (HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_3) != HAL_OK)
  {
    Error_Handler();
  }

  Board_Backlight_SetPercent(100U);
}

void Board_Backlight_SetPercent(uint8_t percent)
{
  uint32_t compare;

  if (percent > 100U)
  {
    percent = 100U;
  }
  s_percent = percent;

  compare = ((uint32_t)percent * (BOARD_BACKLIGHT_PERIOD + 1U)) / 100U;
  __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_3, compare);
}

uint8_t Board_Backlight_GetPercent(void)
{
  return s_percent;
}

void Board_Backlight_On(uint8_t on)
{
  Board_Backlight_SetPercent((on != 0U) ? 100U : 0U);
}
