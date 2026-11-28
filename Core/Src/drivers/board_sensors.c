#include "board_sensors.h"
#include "board_pins.h"

#define WS2812_LED_COUNT 1U
#define WS2812_T0H_NS   400U
#define WS2812_T0L_NS   850U
#define WS2812_T1H_NS   800U
#define WS2812_T1L_NS   450U
#define WS2812_SET()    (BOARD_WS2812_GPIO_PORT->BSRR = BOARD_WS2812_PIN)
#define WS2812_CLEAR()  (BOARD_WS2812_GPIO_PORT->BSRR = ((uint32_t)BOARD_WS2812_PIN << 16))

static uint32_t ws2812CyclesPerUs = 0U;

static void WS2812_InitTiming(void)
{
  SystemCoreClockUpdate();
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0U;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
  ws2812CyclesPerUs = SystemCoreClock / 1000000UL;
}

static void WS2812_DelayNs(uint32_t nanoseconds)
{
  uint32_t cycles = (nanoseconds * ws2812CyclesPerUs) / 1000UL;
  uint32_t start = DWT->CYCCNT;

  while ((DWT->CYCCNT - start) < cycles)
  {
  }
}

static void DS18B20_OutputMode(void)
{
  GPIO_InitTypeDef gpio = {0};
  gpio.Pin = BOARD_DS18B20_PIN;
  gpio.Mode = GPIO_MODE_OUTPUT_OD;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(BOARD_DS18B20_GPIO_PORT, &gpio);
}

static void DS18B20_InputMode(void)
{
  GPIO_InitTypeDef gpio = {0};
  gpio.Pin = BOARD_DS18B20_PIN;
  gpio.Mode = GPIO_MODE_INPUT;
  gpio.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(BOARD_DS18B20_GPIO_PORT, &gpio);
}

static void DS18B20_ResetPulse(void)
{
  DS18B20_OutputMode();
  HAL_GPIO_WritePin(BOARD_DS18B20_GPIO_PORT, BOARD_DS18B20_PIN, GPIO_PIN_RESET);
  HAL_Delay(1U);
  DS18B20_InputMode();
}

static uint8_t DS18B20_ReadBit(void)
{
  uint8_t value;
  DS18B20_OutputMode();
  HAL_GPIO_WritePin(BOARD_DS18B20_GPIO_PORT, BOARD_DS18B20_PIN, GPIO_PIN_RESET);
  HAL_Delay(1U);
  DS18B20_InputMode();
  value = HAL_GPIO_ReadPin(BOARD_DS18B20_GPIO_PORT, BOARD_DS18B20_PIN) != GPIO_PIN_RESET;
  HAL_Delay(1U);
  return value;
}

static void DS18B20_WriteBit(uint8_t bit)
{
  DS18B20_OutputMode();
  HAL_GPIO_WritePin(BOARD_DS18B20_GPIO_PORT, BOARD_DS18B20_PIN, GPIO_PIN_RESET);
  if (bit)
  {
    __NOP();
    HAL_GPIO_WritePin(BOARD_DS18B20_GPIO_PORT, BOARD_DS18B20_PIN, GPIO_PIN_SET);
  }
  HAL_Delay(1U);
}

void Board_Buzzer_Set(uint8_t enabled)
{
  HAL_GPIO_WritePin(BOARD_BUZZER_GPIO_PORT, BOARD_BUZZER_PIN,
                    enabled ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

uint8_t Board_DS18B20_ReadTemperature(float *temperature)
{
  uint8_t data[2] = {0};
  int16_t raw;

  DS18B20_ResetPulse();
  DS18B20_WriteBit(1U);
  DS18B20_WriteBit(1U);
  DS18B20_WriteBit(0U);
  DS18B20_WriteBit(0U);
  DS18B20_WriteBit(1U);
  DS18B20_WriteBit(1U);
  DS18B20_WriteBit(1U);
  DS18B20_WriteBit(1U);
  HAL_Delay(750U);

  DS18B20_ResetPulse();
  DS18B20_WriteBit(1U);
  DS18B20_WriteBit(0U);
  DS18B20_WriteBit(0U);
  DS18B20_WriteBit(1U);
  DS18B20_WriteBit(1U);
  DS18B20_WriteBit(1U);
  DS18B20_WriteBit(1U);

  for (uint8_t bitIndex = 0U; bitIndex < 8U; bitIndex++)
  {
    data[0] >>= 1;
    if (DS18B20_ReadBit())
    {
      data[0] |= 0x80U;
    }
  }
  for (uint8_t bitIndex = 0U; bitIndex < 8U; bitIndex++)
  {
    data[1] >>= 1;
    if (DS18B20_ReadBit())
    {
      data[1] |= 0x80U;
    }
  }

  raw = (int16_t)((uint16_t)data[1] << 8 | data[0]);
  *temperature = (float)raw / 16.0f;
  return 1U;
}

static void WS2812_WriteByte(uint8_t value)
{
  for (uint8_t bitIndex = 0U; bitIndex < 8U; bitIndex++)
  {
    uint8_t bit = (value & (0x80U >> bitIndex)) != 0U;
    WS2812_SET();
    WS2812_DelayNs(bit ? WS2812_T1H_NS : WS2812_T0H_NS);
    WS2812_CLEAR();
    WS2812_DelayNs(bit ? WS2812_T1L_NS : WS2812_T0L_NS);
  }
}

void Board_WS2812_SetColor(uint8_t red, uint8_t green, uint8_t blue)
{
  GPIO_InitTypeDef gpio = {0};
  uint32_t primask;

  __HAL_RCC_GPIOG_CLK_ENABLE();
  gpio.Pin = BOARD_WS2812_PIN;
  gpio.Mode = GPIO_MODE_OUTPUT_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(BOARD_WS2812_GPIO_PORT, &gpio);
  WS2812_CLEAR();

  WS2812_InitTiming();

  primask = __get_PRIMASK();
  __disable_irq();
  for (uint8_t ledIndex = 0U; ledIndex < WS2812_LED_COUNT; ledIndex++)
  {
    WS2812_WriteByte(green);
    WS2812_WriteByte(red);
    WS2812_WriteByte(blue);
  }
  if ((primask & 1U) == 0U)
  {
    __enable_irq();
  }
  WS2812_DelayNs(280000U);
}
