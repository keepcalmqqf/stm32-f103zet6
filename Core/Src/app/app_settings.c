#include "app_settings.h"

#include "board_eeprom.h"
#include "board_uart.h"
#include "main.h"

#define SETTINGS_ADDR     0x20U
#define SETTINGS_MAGIC    0xA5U
#define SETTINGS_VERSION  0x01U
#define SETTINGS_LEN      6U

static uint8_t Settings_Checksum(const uint8_t *bytes)
{
  uint8_t sum = 0U;

  for (uint8_t index = 0U; index < (SETTINGS_LEN - 1U); index++)
  {
    sum = (uint8_t)(sum + bytes[index]);
  }
  return (uint8_t)(sum ^ 0x5AU);
}

void App_Settings_Load(App_Settings *settings)
{
  uint8_t raw[SETTINGS_LEN] = {0U};

  settings->led_mode = APP_LED_MODE_IDLE;
  settings->led_bright = 24U;
  settings->backlight = 100U;

  if (Board_EEPROM_Read(SETTINGS_ADDR, raw, SETTINGS_LEN) != HAL_OK)
  {
    return;
  }
  if ((raw[0] != SETTINGS_MAGIC) || (raw[1] != SETTINGS_VERSION) ||
      (raw[5] != Settings_Checksum(raw)))
  {
    return;
  }

  settings->led_mode = (raw[2] < APP_LED_MODE_COUNT) ? raw[2] : APP_LED_MODE_IDLE;
  settings->led_bright = (raw[3] == 0U) ? 1U : raw[3];
  settings->backlight = (raw[4] > 100U) ? 100U : raw[4];
}

void App_Settings_Save(const App_Settings *settings)
{
  uint8_t raw[SETTINGS_LEN];

  raw[0] = SETTINGS_MAGIC;
  raw[1] = SETTINGS_VERSION;
  raw[2] = settings->led_mode;
  raw[3] = settings->led_bright;
  raw[4] = settings->backlight;
  raw[5] = Settings_Checksum(raw);

  if (Board_EEPROM_Write(SETTINGS_ADDR, raw, SETTINGS_LEN) != HAL_OK)
  {
    Board_UART_Print(&huart1, "[APP] settings save failed\r\n");
  }
  HAL_Delay(6U);   /* M24C02 页写周期典型 5 ms */
}
