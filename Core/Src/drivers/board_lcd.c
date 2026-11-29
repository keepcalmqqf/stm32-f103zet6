#include "board_lcd.h"

void Board_LCD_WriteReg(uint16_t reg, uint16_t value)
{
  BOARD_LCD_REG = reg;
  BOARD_LCD_DATA = value;
}
