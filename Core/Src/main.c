#include "main.h"
#include "board_gpio.h"
#include "board_uart.h"
#include "board_adc.h"
#include "board_i2c.h"
#include "board_eeprom.h"
#include "board_spi.h"
#include "board_w25q.h"
#include "board_gd25q.h"
#include "board_fsmc.h"
#include "board_sram.h"
#include "board_w5500.h"
#include "board_lora.h"
#include "board_buzzer.h"
#include "board_ds18b20.h"
#include "board_ws2812.h"
#include "board_sd.h"
#include "board_nand.h"
#include "board_esp32.h"
#include "board_lcd.h"
#include "board_lvgl.h"
#include "board_touch.h"
#include "app_keys.h"
#include "app_ui.h"

/* 红绿蓝三色的亮度（0~255）。想更亮/更暗只改这一个值。*/
#define WS2812_BRIGHTNESS 24U

static void PrintStageBegin(uint8_t stage, const char *name)
{
  Board_UART_Printf(&huart1, "[%02u] %s START\r\n", stage, name);
}

static void PrintStageOk(uint8_t stage, const char *name)
{
  Board_UART_Printf(&huart1, "[%02u] %s OK\r\n", stage, name);
}

int main(void)
{
  HAL_Init();
  SystemClock_Config();

  Board_UART1_Init();
  Board_UART_Print(&huart1, "\r\n=== STM32F103ZET6 staged self-test ===\r\n");

  PrintStageBegin(1U, "UART1");
  PrintStageOk(1U, "UART1");

  PrintStageBegin(2U, "GPIO");
  Board_GPIO_Init();
  HAL_GPIO_WritePin(BOARD_LED_GPIO_PORT, BOARD_LED_PIN, GPIO_PIN_SET);
  HAL_Delay(100U);
  HAL_GPIO_WritePin(BOARD_LED_GPIO_PORT, BOARD_LED_PIN, GPIO_PIN_RESET);
  HAL_Delay(100U);
  HAL_GPIO_WritePin(BOARD_LED_GPIO_PORT, BOARD_LED_PIN, GPIO_PIN_SET);
  PrintStageOk(2U, "GPIO");

  PrintStageBegin(3U, "UART2/ESP32");
  Board_ESP32_Init();
  Board_UART_Printf(&huart1, "[03] UART2/ESP32 OK ESP_EN=%d\r\n",
                    (int)HAL_GPIO_ReadPin(BOARD_ESP_EN_GPIO_PORT, BOARD_ESP_EN_PIN));

  PrintStageBegin(4U, "I2C2/EEPROM");
  Board_I2C2_Init();
  uint8_t eepromData[4] = {0x11U, 0x22U, 0x33U, 0x44U};
  uint8_t eepromRead[4] = {0U};
  HAL_StatusTypeDef eepromWriteStatus = Board_EEPROM_Write(0x00U, eepromData, sizeof(eepromData));
  HAL_Delay(10U);
  HAL_StatusTypeDef eepromReadStatus = Board_EEPROM_Read(0x00U, eepromRead, sizeof(eepromRead));
  Board_UART_Printf(&huart1, "[04] I2C2/EEPROM OK write=%d read=%d match=%d data=%02X%02X%02X%02X\r\n",
                    (int)eepromWriteStatus,
                    (int)eepromReadStatus,
                    memcmp(eepromData, eepromRead, sizeof(eepromData)) == 0 ? 1 : 0,
                    eepromRead[0], eepromRead[1], eepromRead[2], eepromRead[3]);

  PrintStageBegin(5U, "ADC1");
  Board_ADC_Init();
  Board_UART_Printf(&huart1, "[05] ADC1 OK raw=%lu\r\n", (unsigned long)Board_ADC_ReadRaw());

  PrintStageBegin(6U, "SPI1/NOR");
  Board_SPI1_Init();
  uint32_t w25qId = Board_W25Q_ReadId();
  uint32_t gd25qId = Board_GD25Q_ReadId();
  Board_UART_Printf(&huart1, "[06] SPI1/NOR OK W25Q=%06lX GD25Q=%06lX\r\n",
                    (unsigned long)w25qId, (unsigned long)gd25qId);

  PrintStageBegin(7U, "FSMC/SRAM");
  Board_FSMC_Init();
  uint16_t sramPattern[4] = {0xA55AU, 0x5AA5U, 0x1234U, 0x5678U};
  uint8_t sramErrors = 0U;
  uint16_t sramReadback[4] = {0U};
  for (uint8_t index = 0U; index < 4U; index++)
  {
    uint32_t sramOffset = (uint32_t)index * 2U;
    Board_SRAM_Write16(sramOffset, sramPattern[index]);
    sramReadback[index] = Board_SRAM_Read16(sramOffset);
    if (sramReadback[index] != sramPattern[index])
    {
      sramErrors++;
    }
  }
  Board_UART_Printf(&huart1, "[07] FSMC/SRAM OK errors=%u read=%04X,%04X,%04X,%04X\r\n",
                    (unsigned int)sramErrors,
                    (unsigned int)sramReadback[0],
                    (unsigned int)sramReadback[1],
                    (unsigned int)sramReadback[2],
                    (unsigned int)sramReadback[3]);

  PrintStageBegin(8U, "W5500");
  Board_W5500_Init();
  Board_UART_Printf(&huart1, "[08] W5500 OK version=0x%02X\r\n", (unsigned int)Board_W5500_ReadReg(0x001FU));

  PrintStageBegin(9U, "LLCC68");
  Board_LoRa_Init();
  Board_UART_Printf(&huart1, "[09] LLCC68 OK reg00=0x%02X\r\n", (unsigned int)Board_LoRa_ReadReg(0x00U));

  PrintStageBegin(10U, "NAND");
  HAL_StatusTypeDef nandStatus = Board_NAND_Init();
  if (nandStatus == HAL_OK)
  {
    NAND_IDTypeDef nandId = {0};
    nandStatus = Board_NAND_ReadId(&nandId);
    Board_UART_Printf(&huart1, "[10] NAND OK status=%d id=%02X%02X%02X%02X\r\n",
                      (int)nandStatus,
                      (unsigned int)nandId.Maker_Id,
                      (unsigned int)nandId.Device_Id,
                      (unsigned int)nandId.Third_Id,
                      (unsigned int)nandId.Fourth_Id);
  }
  else
  {
    Board_UART_Printf(&huart1, "[10] NAND FAIL status=%d\r\n", (int)nandStatus);
  }

  PrintStageBegin(11U, "SENSORS");
  Board_Buzzer_Set(0U);
  Board_WS2812_SetColor(WS2812_BRIGHTNESS, 0U, 0U);
  float temperature = 0.0f;
  uint8_t ds18b20Status = Board_DS18B20_ReadTemperature(&temperature);
  Board_UART_Printf(&huart1, "[11] SENSORS OK DS18B20=%u\r\n", (unsigned int)ds18b20Status);

  PrintStageBegin(12U, "SDIO/SD");
  if (Board_SD_IsPresent() != 0U)
  {
    HAL_StatusTypeDef sdStatus = HAL_TIMEOUT;
    for (uint8_t attempt = 0U; (attempt < 3U) && (sdStatus != HAL_OK); attempt++)
    {
      sdStatus = Board_SD_Init();
      if (sdStatus != HAL_OK)
      {
        HAL_Delay(100U);
      }
    }
    Board_UART_Printf(&huart1, "[12] SDIO/SD %s status=%d\r\n",
                      sdStatus == HAL_OK ? "OK" : "FAIL", (int)sdStatus);
  }
  else
  {
    Board_UART_Print(&huart1, "[12] SDIO/SD SKIP no card\r\n");
  }

  PrintStageBegin(13U, "LCD/LVGL");
  uint8_t lvglReady = 0U;
  if (Board_LCD_Init() == 0U)
  {
    Board_UART_Printf(&huart1, "[13] LCD OK id=0x%04X panel=%s %ux%u\r\n",
                      (unsigned int)Board_LCD_GetId(), Board_LCD_GetPanelName(),
                      (unsigned int)Board_LCD_GetWidth(),
                      (unsigned int)Board_LCD_GetHeight());

    uint16_t lcdProbe[6] = {0};
    Board_LCD_BusProbe(lcdProbe);
    Board_UART_Printf(&huart1,
                      "[13] PROBE cmd=%04X dat=%04X A10=%04X,%04X A16=%04X,%04X\r\n",
                      (unsigned int)lcdProbe[0], (unsigned int)lcdProbe[1],
                      (unsigned int)lcdProbe[2], (unsigned int)lcdProbe[3],
                      (unsigned int)lcdProbe[4], (unsigned int)lcdProbe[5]);
    Board_LCD_DisplayTest();
    if (Board_LVGL_Init() == 0U)
    {
      lvglReady = 1U;
      Board_UART_Printf(&huart1, "[13] LVGL OK touch=%d\r\n",
                        (int)Board_Touch_IsReady());

      App_UI_Init();

      uint8_t i2cFound[8] = {0};
      uint8_t i2cCount = Board_Touch_ScanBus(i2cFound, (uint8_t)sizeof(i2cFound));
      Board_UART_Printf(&huart1, "[13] I2C1 devices=%u", (unsigned int)i2cCount);
      for (uint8_t i = 0U; (i < i2cCount) && (i < sizeof(i2cFound)); i++)
      {
        Board_UART_Printf(&huart1, " 0x%02X", (unsigned int)i2cFound[i]);
      }
      Board_UART_Print(&huart1, "\r\n");

      uint8_t sclHigh = 0U;
      uint8_t sdaHigh = 0U;
      Board_Touch_CheckWiring(&sclHigh, &sdaHigh);
      Board_UART_Printf(&huart1, "[13] TP WIRE scl=%u sda=%u (1=有上拉/接着 0=悬空)\r\n",
                        (unsigned int)sclHigh, (unsigned int)sdaHigh);
    }
    else
    {
      Board_UART_Print(&huart1, "[13] LVGL FAIL init\r\n");
    }
  }
  else
  {
    Board_UART_Print(&huart1, "[13] LCD FAIL fsmc/panel\r\n");
  }

  Board_UART_Print(&huart1, "=== self-test finished ===\r\n");
  Board_UART_Printf(&huart1, "[KEY] 1=%u 2=%u 3=%u 4=%u (P=按下)\r\n",
                    (unsigned int)Board_Key_IsPressed(1U),
                    (unsigned int)Board_Key_IsPressed(2U),
                    (unsigned int)Board_Key_IsPressed(3U),
                    (unsigned int)Board_Key_IsPressed(4U));

  uint32_t heartbeatTime = HAL_GetTick();

  for (;;)
  {
    if (lvglReady != 0U)
    {
      /* 按键采样 -> 页面逻辑 -> LVGL 刷新。
       * 5 ms 的节奏对 4 个键的消抖足够，也不会让界面发卡。*/
      App_Keys_Poll();
      App_UI_Process();
      Board_LVGL_Process();
    }

    if ((uint32_t)(HAL_GetTick() - heartbeatTime) >= 2000U)
    {
      heartbeatTime += 2000U;
      HAL_GPIO_TogglePin(BOARD_LED_GPIO_PORT, BOARD_LED_PIN);
      Board_UART_Print(&huart1, "HEARTBEAT\r\n");
    }

    HAL_Delay(5U);
  }
}

void SystemClock_Config(void)
{
  RCC_OscInitTypeDef osc = {0};
  RCC_ClkInitTypeDef clk = {0};

  osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  osc.HSEState = RCC_HSE_ON;
  osc.PLL.PLLState = RCC_PLL_ON;
  osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  osc.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&osc) != HAL_OK)
  {
    Error_Handler();
  }

  clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                  RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
  clk.APB1CLKDivider = RCC_HCLK_DIV2;
  clk.APB2CLKDivider = RCC_HCLK_DIV1;
  if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

void Error_Handler(void)
{
  __disable_irq();
  for (;;)
  {
  }
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
  (void)file;
  (void)line;
}
#endif
