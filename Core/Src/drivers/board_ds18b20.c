#include "board_ds18b20.h"
#include "board_pins.h"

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
