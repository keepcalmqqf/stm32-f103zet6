#include "board_eeprom.h"
#include "board_i2c.h"

HAL_StatusTypeDef Board_EEPROM_Write(uint16_t address, const uint8_t *data, uint16_t length)
{
  return HAL_I2C_Mem_Write(&hi2c2, 0xA0U, address, I2C_MEMADD_SIZE_8BIT,
                           (uint8_t *)data, length, 100U);
}

HAL_StatusTypeDef Board_EEPROM_Read(uint16_t address, uint8_t *data, uint16_t length)
{
  return HAL_I2C_Mem_Read(&hi2c2, 0xA0U, address, I2C_MEMADD_SIZE_8BIT,
                          data, length, 100U);
}
