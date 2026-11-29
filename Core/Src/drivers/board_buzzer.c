#include "board_buzzer.h"
#include "board_pins.h"

void Board_Buzzer_Set(uint8_t enabled)
{
  HAL_GPIO_WritePin(BOARD_BUZZER_GPIO_PORT, BOARD_BUZZER_PIN,
                    enabled ? GPIO_PIN_SET : GPIO_PIN_RESET);
}
