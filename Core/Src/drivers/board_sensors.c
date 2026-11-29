#include "board_sensors.h"
#include "board_pins.h"

#define WS2812_LED_COUNT 1U

/*
 * WS2812 时序（VDD=5V 规格 T0H=400 T0L=850 T1H=800 T1L=450ns，±150ns）。
 * T0H 特意取 300ns（仍在规格内）：本板 3.3V 驱动 5V WS2812 处在阈值边缘，
 * 高电平被拉长时 0 码容易被判成 1，导致本应熄灭的通道也点亮、颜色发白偏亮。
 * 压低 T0H 可给 0 码留出向下裕量。
 */
#define WS2812_T0H_NS   300U
#define WS2812_T0L_NS   850U
#define WS2812_T1H_NS   800U
#define WS2812_T1L_NS   450U

/*
 * DWT 延时循环的固定开销补偿，单位为核心时钟周期。
 * 旧版在 WS2812_SET()/CLEAR() 之间夹杂 mul/umull/lsrs 等指令，
 * -O2 下实测高电平比设定值多约 9 cycles、低电平多约 12 cycles（72MHz），
 * 时序裕量被压到规格边缘（0 码 ~500ns、1 码 ~900ns）。
 * 这里预计算高/低电平 cycle 数，并在 SET/CLEAR 之间只保留延时循环，
 * 把裕量还给规格中心值。
 */
#define WS2812_HIGH_OVERHEAD_CYCLES  7U
#define WS2812_LOW_OVERHEAD_CYCLES   7U

#define WS2812_SET()    (BOARD_WS2812_GPIO_PORT->BSRR = BOARD_WS2812_PIN)
#define WS2812_CLEAR()  (BOARD_WS2812_GPIO_PORT->BSRR = ((uint32_t)BOARD_WS2812_PIN << 16))

static uint32_t ws2812T0H = 0U;
static uint32_t ws2812T0L = 0U;
static uint32_t ws2812T1H = 0U;
static uint32_t ws2812T1L = 0U;

static uint32_t WS2812_CyclesFromNs(uint32_t nanoseconds)
{
  return (nanoseconds * (SystemCoreClock / 1000000UL)) / 1000UL;
}

static void WS2812_InitTiming(void)
{
  SystemCoreClockUpdate();
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0U;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

  ws2812T0H = WS2812_CyclesFromNs(WS2812_T0H_NS) - WS2812_HIGH_OVERHEAD_CYCLES;
  ws2812T0L = WS2812_CyclesFromNs(WS2812_T0L_NS) - WS2812_LOW_OVERHEAD_CYCLES;
  ws2812T1H = WS2812_CyclesFromNs(WS2812_T1H_NS) - WS2812_HIGH_OVERHEAD_CYCLES;
  ws2812T1L = WS2812_CyclesFromNs(WS2812_T1L_NS) - WS2812_LOW_OVERHEAD_CYCLES;
}

/* 只在 SET/CLEAR 之间调用；循环体保持为空，避免额外指令插进波形。*/
static void WS2812_DelayCycles(uint32_t cycles)
{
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
    /* 在拉高之前把两个周期数都取好，保证 SET/CLEAR 之间只有延时循环。*/
    uint32_t highCycles = bit ? ws2812T1H : ws2812T0H;
    uint32_t lowCycles = bit ? ws2812T1L : ws2812T0L;

    WS2812_SET();
    WS2812_DelayCycles(highCycles);
    WS2812_CLEAR();
    WS2812_DelayCycles(lowCycles);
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
  /* >50us 低电平即可复位并锁存，280us 留足裕量。*/
  WS2812_DelayCycles(WS2812_CyclesFromNs(280000U));
}
