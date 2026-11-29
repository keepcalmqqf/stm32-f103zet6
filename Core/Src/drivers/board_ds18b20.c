#include "board_ds18b20.h"
#include "board_pins.h"

#include <stddef.h>

/*
 * DS18B20 单总线（1-Wire）时序，全部用 DWT 周期计数做微秒级延时。
 * 旧代码用 HAL_Delay(1) 当 1 us 用，读时隙被拉长到 1 ms，采样点早过了器件
 * 的 15~60 us 有效窗口，读回来永远是全 1，温度是假的。
 *
 * 标准（DS18B20 datasheet）：
 *   复位    拉低 480~960 us，释放后 15~60 us 内器件拉低应答，再等 480 us
 *   写 1    拉低 1~15 us 后释放，时隙总长 > 60 us
 *   写 0    拉低 60~120 us，时隙总长 > 60 us
 *   读      拉低 > 1 us 后释放，释放后 15 us 内采样，时隙总长 > 60 us
 */

#define DS18B20_ROM_SKIP          0xCCU
#define DS18B20_CMD_CONVERT_T     0x44U
#define DS18B20_CMD_READ_SCRATCH  0xBEU
#define DS18B20_CONVERSION_MS     750U

static uint8_t s_timing_ready;

static void DS18B20_TimingInit(void)
{
  if (s_timing_ready != 0U)
  {
    return;
  }
  SystemCoreClockUpdate();
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0U;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
  s_timing_ready = 1U;
}

static void DS18B20_DelayUs(uint32_t microseconds)
{
  uint32_t start = DWT->CYCCNT;
  uint32_t cycles = microseconds * (SystemCoreClock / 1000000UL);

  while ((DWT->CYCCNT - start) < cycles)
  {
  }
}

/* 输出低电平时用开漏，避免和器件同时驱动总线；释放时切回输入靠外部 10k 上拉 */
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
  gpio.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(BOARD_DS18B20_GPIO_PORT, &gpio);
}

static void DS18B20_DriveLow(void)
{
  DS18B20_OutputMode();
  HAL_GPIO_WritePin(BOARD_DS18B20_GPIO_PORT, BOARD_DS18B20_PIN, GPIO_PIN_RESET);
}

/* 返回 1 表示有器件应答（存在脉冲） */
static uint8_t DS18B20_Reset(void)
{
  uint8_t presence;

  DS18B20_DriveLow();
  DS18B20_DelayUs(480U);
  DS18B20_InputMode();
  DS18B20_DelayUs(70U);
  presence = (HAL_GPIO_ReadPin(BOARD_DS18B20_GPIO_PORT, BOARD_DS18B20_PIN) == GPIO_PIN_RESET) ? 1U : 0U;
  DS18B20_DelayUs(420U);
  return presence;
}

static void DS18B20_WriteBit(uint8_t bit)
{
  DS18B20_DriveLow();
  if (bit != 0U)
  {
    DS18B20_DelayUs(2U);
    DS18B20_InputMode();
    DS18B20_DelayUs(62U);
  }
  else
  {
    DS18B20_DelayUs(62U);
    DS18B20_InputMode();
    DS18B20_DelayUs(2U);
  }
}

static uint8_t DS18B20_ReadBit(void)
{
  uint8_t value;

  DS18B20_DriveLow();
  DS18B20_DelayUs(2U);
  DS18B20_InputMode();
  DS18B20_DelayUs(10U);
  value = (HAL_GPIO_ReadPin(BOARD_DS18B20_GPIO_PORT, BOARD_DS18B20_PIN) == GPIO_PIN_SET) ? 1U : 0U;
  DS18B20_DelayUs(52U);
  return value;
}

static void DS18B20_WriteByte(uint8_t value)
{
  for (uint8_t bitIndex = 0U; bitIndex < 8U; bitIndex++)
  {
    DS18B20_WriteBit((uint8_t)((value >> bitIndex) & 0x01U));
  }
}

static uint8_t DS18B20_ReadByte(void)
{
  uint8_t value = 0U;

  for (uint8_t bitIndex = 0U; bitIndex < 8U; bitIndex++)
  {
    if (DS18B20_ReadBit() != 0U)
    {
      value |= (uint8_t)(1U << bitIndex);
    }
  }
  return value;
}

/* Dallas/Maxim CRC8，多项式 x^8 + x^5 + x^4 + 1 */
static uint8_t DS18B20_Crc8(const uint8_t *data, uint8_t length)
{
  uint8_t crc = 0U;

  for (uint8_t index = 0U; index < length; index++)
  {
    uint8_t byte = data[index];

    for (uint8_t bit = 0U; bit < 8U; bit++)
    {
      uint8_t mix = (uint8_t)((crc ^ byte) & 0x01U);

      crc >>= 1U;
      if (mix != 0U)
      {
        crc ^= 0x8CU;
      }
      byte >>= 1U;
    }
  }
  return crc;
}

uint8_t Board_DS18B20_StartConversion(void)
{
  DS18B20_TimingInit();

  if (DS18B20_Reset() == 0U)
  {
    return 0U;
  }
  DS18B20_WriteByte(DS18B20_ROM_SKIP);
  DS18B20_WriteByte(DS18B20_CMD_CONVERT_T);
  return 1U;
}

uint8_t Board_DS18B20_ReadScratchpad(float *temperature)
{
  uint8_t scratchpad[9] = {0U};
  int16_t raw;
  float value;

  if (temperature == NULL)
  {
    return 0U;
  }

  DS18B20_TimingInit();

  if (DS18B20_Reset() == 0U)
  {
    return 0U;
  }
  DS18B20_WriteByte(DS18B20_ROM_SKIP);
  DS18B20_WriteByte(DS18B20_CMD_READ_SCRATCH);

  for (uint8_t index = 0U; index < sizeof(scratchpad); index++)
  {
    scratchpad[index] = DS18B20_ReadByte();
  }

  if (DS18B20_Crc8(scratchpad, 8U) != scratchpad[8])
  {
    return 0U;
  }

  raw = (int16_t)(((uint16_t)scratchpad[1] << 8) | (uint16_t)scratchpad[0]);
  value = (float)raw / 16.0f;
  *temperature = value;
  return 1U;
}

uint8_t Board_DS18B20_ReadTemperature(float *temperature)
{
  float value = 0.0f;

  if (Board_DS18B20_StartConversion() == 0U)
  {
    return 0U;
  }

  HAL_Delay(DS18B20_CONVERSION_MS);

  if (Board_DS18B20_ReadScratchpad(&value) == 0U)
  {
    return 0U;
  }

  *temperature = value;
  return 1U;
}
