#include "board_sram.h"

void Board_SRAM_Write16(uint32_t offset, uint16_t value)
{
  BOARD_SRAM_BASE[offset >> 1] = value;
}

uint16_t Board_SRAM_Read16(uint32_t offset)
{
  return BOARD_SRAM_BASE[offset >> 1];
}
