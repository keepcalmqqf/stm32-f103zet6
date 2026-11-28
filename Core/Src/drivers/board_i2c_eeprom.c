#include "board_i2c_eeprom.h"
#include "board_pins.h"

static I2C_HandleTypeDef i2c_handle;

void Board_I2C2_Init(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_I2C2_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  gpio.Pin = BOARD_I2C2_SCL_PIN | BOARD_I2C2_SDA_PIN;
  gpio.Mode = GPIO_MODE_AF_OD;
  gpio.Pull = GPIO_PULLUP;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOB, &gpio);

  i2c_handle.Instance = I2C2;
  i2c_handle.Init.ClockSpeed = 100000U;
  i2c_handle.Init.DutyCycle = I2C_DUTYCYCLE_2;
  i2c_handle.Init.OwnAddress1 = 0U;
  i2c_handle.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  i2c_handle.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  i2c_handle.Init.OwnAddress2 = 0U;
  i2c_handle.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  i2c_handle.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&i2c_handle) != HAL_OK)
  {
    Error_Handler();
  }
}

HAL_StatusTypeDef Board_EEPROM_Write(uint16_t address, const uint8_t *data, uint16_t length)
{
  return HAL_I2C_Mem_Write(&i2c_handle, 0xA0U, address, I2C_MEMADD_SIZE_8BIT,
                           (uint8_t *)data, length, 100U);
}

HAL_StatusTypeDef Board_EEPROM_Read(uint16_t address, uint8_t *data, uint16_t length)
{
  return HAL_I2C_Mem_Read(&i2c_handle, 0xA0U, address, I2C_MEMADD_SIZE_8BIT,
                          data, length, 100U);
}
