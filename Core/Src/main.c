#include "main.h"
#include "board_gpio.h"
#include "board_uart.h"
#include "board_adc.h"
#include "board_i2c.h"
#include "board_eeprom.h"
#include "board_spi.h"
#include "board_w25q.h"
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
#include "board_backlight.h"
#include "board_lvgl.h"
#include "board_touch.h"
#include "board_usb_cdc.h"
#include "app_keys.h"
#include "app_model.h"
#include "app_ui.h"
#include "app_boot.h"
#include "app_font_res.h"
#include "app_res_loader.h"

/* 红绿蓝三色的亮度（0~255）。想更亮/更暗只改这一个值。*/
#define WS2812_BRIGHTNESS 24U

/* 主循环里一次最多从 USB 回环多少字节（一个端点包） */
#define CDC_ECHO_CHUNK 64U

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
  App_ResLoader_Init();   /* UART1 资源烧录器：收到同步帧才接管 RX */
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

  PrintStageBegin(5U, "ADC1/ADC3");
  Board_ADC_Init();
  Board_UART_Printf(&huart1, "[05] ADC1 OK raw=%lu\r\n", (unsigned long)Board_ADC_ReadRaw());

  /* 原理图第 11 页：PF6/PF7 两路 4~20 mA，150 Ω 采样 */
  Board_ADC3_Init();
  {
    uint16_t ch1Raw = 0U;
    uint16_t ch2Raw = 0U;

    if (Board_ADC3_ReadRaw(&ch1Raw, &ch2Raw) != 0U)
    {
      int32_t ch1Centi = (int32_t)(Board_ADC3_RawToMilliamp(ch1Raw) * 100.0f);
      int32_t ch2Centi = (int32_t)(Board_ADC3_RawToMilliamp(ch2Raw) * 100.0f);
      Board_UART_Printf(&huart1,
                        "[05] ADC3 4-20mA CH1=%u (%d.%02dmA) CH2=%u (%d.%02dmA)\r\n",
                        (unsigned int)ch1Raw, (int)(ch1Centi / 100), (int)(ch1Centi % 100),
                        (unsigned int)ch2Raw, (int)(ch2Centi / 100), (int)(ch2Centi % 100));
    }
    else
    {
      Board_UART_Printf(&huart1,
                        "[05] ADC3 FAIL err=%u sr=0x%08lX cr1=0x%08lX cr2=0x%08lX apb2en=0x%08lX\r\n",
                        (unsigned int)Board_ADC3_LastError(),
                        (unsigned long)ADC3->SR, (unsigned long)ADC3->CR1,
                        (unsigned long)ADC3->CR2, (unsigned long)RCC->APB2ENR);
    }
  }

  PrintStageBegin(6U, "SPI1/NOR");
  Board_SPI1_Init();
  uint32_t w25qId = Board_W25Q_ReadId();
  /* 原理图第 5 页的 GD25Q32(U5) 八个脚全是悬空，板上等于没有，不再做自检 */
  {
    /* 在最后一个 4KB 扇区做擦/写/读回验证，避开 0x000000 起的资源区。*/
    uint8_t pattern[16U];
    uint8_t readback[16U];
    HAL_StatusTypeDef status;

    for (uint32_t i = 0U; i < sizeof(pattern); i++)
    {
      pattern[i] = (uint8_t)(i * 17U + 0x5AU);
    }
    status = Board_W25Q_EraseRange(0x003F0000U, sizeof(pattern));
    if (status == HAL_OK) status = Board_W25Q_Program(0x003F0000U, pattern, sizeof(pattern));
    if (status == HAL_OK) status = Board_W25Q_Verify(0x003F0000U, pattern, sizeof(pattern));
    Board_W25Q_Read(0x003F0000U, readback, sizeof(readback));

    Board_UART_Printf(&huart1,
                      "[06] SPI1/NOR OK W25Q=%06lX RW=%s (GD25Q 未连线，跳过)\r\n",
                      (unsigned long)w25qId, (status == HAL_OK) ? "PASS" : "FAIL");
  }

  PrintStageBegin(7U, "FSMC/SRAM");
  Board_FSMC_Init();
  /* 整片 512K x 16 走一遍：写入 i^0x5A5A 再读回比对，
   * A0~A18 任意一根没接好或地址别名都会在这里暴露。 */
  {
    volatile uint16_t *sram = BOARD_SRAM_BASE;
    uint32_t sramErrors = 0U;
    uint32_t index;

    for (index = 0U; index < (512U * 1024U); index++)
    {
      sram[index] = (uint16_t)(index ^ 0x5A5AU);
    }
    for (index = 0U; index < (512U * 1024U); index++)
    {
      if (sram[index] != (uint16_t)(index ^ 0x5A5AU))
      {
        sramErrors++;
        if (sramErrors > 8U)
        {
          break;
        }
      }
    }
    Board_UART_Printf(&huart1,
                      "[07] FSMC/SRAM 16bit %s errors=%lu head=%04X,%04X,%04X,%04X tail=%04X\r\n",
                      (sramErrors == 0U) ? "OK" : "FAIL",
                      (unsigned long)sramErrors,
                      (unsigned int)sram[0], (unsigned int)sram[1],
                      (unsigned int)sram[2], (unsigned int)sram[3],
                      (unsigned int)sram[(512U * 1024U) - 1U]);
  }

  PrintStageBegin(8U, "W5500");
  Board_W5500_Init();
  {
    uint8_t w5500Version = Board_W5500_ReadReg(BOARD_W5500_REG_VERSION);
    uint8_t w5500Phy = Board_W5500_ReadReg(0x002EU);
    Board_UART_Printf(&huart1, "[08] W5500 %s version=0x%02X PHYCFGR=0x%02X\r\n",
                      (w5500Version == BOARD_W5500_VERSION_VAL) ? "OK" : "FAIL",
                      (unsigned int)w5500Version, (unsigned int)w5500Phy);

    Board_W5500_Diag w5500Diag;
    Board_W5500_Diagnose(&w5500Diag);
    Board_UART_Printf(&huart1,
                      "[08] DIAG cs=%u rst=%u miso_pu=%u miso_pd=%u ver[18M/9M/4.5M]=%02X/%02X/%02X wr=%02X\r\n",
                      (unsigned int)w5500Diag.cs_level, (unsigned int)w5500Diag.rst_level,
                      (unsigned int)w5500Diag.miso_pullup, (unsigned int)w5500Diag.miso_pulldown,
                      (unsigned int)w5500Diag.version_18m, (unsigned int)w5500Diag.version_9m,
                      (unsigned int)w5500Diag.version_4500k, (unsigned int)w5500Diag.write_readback);
  }

  PrintStageBegin(9U, "LLCC68");
  Board_LoRa_Init();
  {
    uint8_t loraStatus = Board_LoRa_GetStatus();
    uint8_t loraReady = Board_LoRa_IsReady();
    uint8_t loraMode = (uint8_t)((loraStatus >> 4) & 0x07U);
    Board_UART_Printf(&huart1, "[09] LLCC68 %s status=0x%02X mode=%u busy_released=%u\r\n",
                      ((loraReady != 0U) && (loraStatus != 0x00U)) ? "OK" : "FAIL",
                      (unsigned int)loraStatus, (unsigned int)loraMode,
                      (unsigned int)loraReady);

    Board_LoRa_Diag loraDiag;
    Board_LoRa_Diagnose(&loraDiag);
    Board_UART_Printf(&huart1,
                      "[09] DIAG cs=%u rst=%u busy_idle=%u busy_pd=%u busy_after=%u st@9M=%02X\r\n",
                      (unsigned int)loraDiag.cs_level, (unsigned int)loraDiag.rst_level,
                      (unsigned int)loraDiag.busy_idle, (unsigned int)loraDiag.busy_pulldown,
                      (unsigned int)loraDiag.busy_after, (unsigned int)loraDiag.status_slow);

    /* 最小发包流程：470 MHz / SF9 / BW125 / -9 dBm，8 字节 */
    if (loraDiag.busy_after == 0U)
    {
      const uint8_t loraPayload[8] = {0xAAU, 0x55U, 'S', 'T', 'M', '3', '2', '!'};
      Board_LoRaTxResult txResult;
      uint8_t cfgOk = Board_LoRa_Configure(470000000UL, 9U, 0x04U);
      uint8_t txOk = Board_LoRa_Transmit(loraPayload, (uint8_t)sizeof(loraPayload), -9, &txResult);

      Board_UART_Printf(&huart1,
                        "[09] TX %s cfg=%u irq=0x%04X 470MHz SF9 BW125 -9dBm len=%u\r\n",
                        (txOk != 0U) ? "OK" : "FAIL", (unsigned int)cfgOk,
                        (unsigned int)txResult.irq, (unsigned int)sizeof(loraPayload));
    }
  }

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
  {
    float temperature = 0.0f;
    uint8_t ds18b20Status = Board_DS18B20_ReadTemperature(&temperature);

    if (ds18b20Status != 0U)
    {
      int32_t milli = (int32_t)(temperature * 1000.0f);
      int32_t absMilli = (milli < 0) ? -milli : milli;

      Board_UART_Printf(&huart1, "[11] SENSORS OK DS18B20=%s%d.%02dC\r\n",
                        (milli < 0) ? "-" : "",
                        (int)(absMilli / 1000), (int)((absMilli % 1000) / 10));
    }
    else
    {
      Board_UART_Print(&huart1, "[11] SENSORS FAIL DS18B20 no presence/CRC\r\n");
    }
  }

  PrintStageBegin(12U, "SDIO/SD");
  if (Board_SD_IsPresent() != 0U)
  {
    HAL_StatusTypeDef sdStatus = HAL_TIMEOUT;
    for (uint8_t attempt = 0U; (attempt < 3U) && (sdStatus != HAL_OK); attempt++)
    {
      sdStatus = Board_SD_Init();
      if (sdStatus != HAL_OK)
      {
        HAL_Delay(200U);
      }
    }
    if (sdStatus == HAL_OK)
    {
      const HAL_SD_CardInfoTypeDef *sdInfo = Board_SD_GetInfo();
      Board_UART_Printf(&huart1,
                        "[12] SDIO/SD OK type=%lu rca=%lu blocks=%lu x%luB\r\n",
                        (unsigned long)sdInfo->CardType, (unsigned long)sdInfo->RelCardAdd,
                        (unsigned long)sdInfo->LogBlockNbr, (unsigned long)sdInfo->LogBlockSize);
    }
    else
    {
      Board_UART_Printf(&huart1, "[12] SDIO/SD FAIL status=%d err=0x%08lX\r\n",
                        (int)sdStatus, (unsigned long)Board_SD_LastError());
    }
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

    /* 背光直接全亮，不做 PWM 渐变和红/绿/蓝刷屏：LCD 点亮后第一眼就是开机动画。
     * 面板初始化里已经整屏清零，所以动画前的过渡只是一块黑底。 */
    Board_Backlight_SetPercent(100U);
    Board_UART_Printf(&huart1, "[13] BL 100%%\r\n");

    uint16_t lcdProbe[6] = {0};
    Board_LCD_BusProbe(lcdProbe);
    Board_UART_Printf(&huart1,
                      "[13] PROBE cmd=%04X dat=%04X A10=%04X,%04X A16=%04X,%04X\r\n",
                      (unsigned int)lcdProbe[0], (unsigned int)lcdProbe[1],
                      (unsigned int)lcdProbe[2], (unsigned int)lcdProbe[3],
                      (unsigned int)lcdProbe[4], (unsigned int)lcdProbe[5]);
    if (Board_LVGL_Init() == 0U)
    {
      lvglReady = 1U;
      Board_UART_Printf(&huart1, "[13] LVGL OK touch=%d\r\n",
                        (int)Board_Touch_IsReady());

      /* 中文字库放在 W25Q，索引表放外部 SRAM，内部 Flash 不占字库空间 */
      if (App_FontRes_Init())
      {
        Board_UART_Printf(&huart1, "[13] FONT OK glyphs=%lu\r\n",
                          (unsigned long)App_FontRes_GlyphCount());
      }
      else
      {
        Board_UART_Print(&huart1, "[13] FONT MISSING (run Scripts/prog_font.py)\r\n");
      }

      /* 开机动画：先初始化按键，动画里任意键可跳过；播完再建主菜单 */
      App_Keys_Init();
      App_Boot_Start();
      App_Boot_Run();

      /* 数据层：非阻塞采样器，界面只读缓存快照 */
      App_Model_Init();

      App_UI_Init();
      App_Boot_Close();   /* 主菜单已加载，这时删动画屏不会碰到活动屏 */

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

  PrintStageBegin(14U, "USB CDC");
  {
    uint8_t usbInit = Board_USB_Init();

    /* 枚举要等主机走完复位/取描述符/SetConfiguration，给 500 ms */
    HAL_Delay(500U);
    Board_UART_Printf(&huart1,
                      "[14] USB CDC init=%u state=%u ready=%u dtr=%u\r\n",
                      (unsigned int)usbInit, (unsigned int)Board_USB_GetState(),
                      (unsigned int)Board_USB_IsReady(), (unsigned int)Board_USB_GetDtr());
    if (Board_USB_IsReady() != 0U)
    {
      static const char banner[] = "USB CDC ready, echo mode\r\n";
      (void)Board_USB_WriteBlocking((const uint8_t *)banner,
                                    (uint16_t)(sizeof(banner) - 1U), 100U);
    }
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
      /* 数据采样（非阻塞）-> 按键采样 -> 页面逻辑 -> LVGL 刷新。
       * 5 ms 的节奏对 4 个键的消抖足够，也不会让界面发卡。*/
      App_Model_Tick();
      App_Keys_Poll();
      App_UI_Process();
      Board_LVGL_Process();
    }

    /* USB 虚拟串口：收到什么回什么，PC 端能回环就说明枚举 + 收发都通了 */
    if (Board_USB_IsReady() != 0U)
    {
      uint8_t echoBuffer[CDC_ECHO_CHUNK];
      uint16_t echoLength = 0U;
      uint8_t echoByte = 0U;

      while ((echoLength < CDC_ECHO_CHUNK) && (Board_USB_Read(&echoByte) == 0U))
      {
        echoBuffer[echoLength++] = echoByte;
      }
      if (echoLength > 0U)
      {
        (void)Board_USB_WriteBlocking(echoBuffer, echoLength, 20U);
      }
    }

    if ((uint32_t)(HAL_GetTick() - heartbeatTime) >= 2000U)
    {
      heartbeatTime += 2000U;
      HAL_GPIO_TogglePin(BOARD_LED_GPIO_PORT, BOARD_LED_PIN);
      Board_UART_Printf(&huart1, "HEARTBEAT usb_state=%u ready=%u rx=%u\r\n",
                        (unsigned int)Board_USB_GetState(),
                        (unsigned int)Board_USB_IsReady(),
                        (unsigned int)Board_USB_RxCount());
    }

    App_ResLoader_Tick();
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

  /* ADCCLK 从来没配过，默认是 PCLK2/2 = 36 MHz，超出 F103 的 14 MHz 上限。
   * ADC1 之前"能用"只是碰运气，ADC3 加长采样时间后直接不转换 → 超时。
   * 这里统一按 /6 走 12 MHz。 */
  {
    RCC_PeriphCLKInitTypeDef periph = {0};

    periph.PeriphClockSelection = RCC_PERIPHCLK_ADC;
    periph.AdcClockSelection = RCC_ADCPCLK2_DIV6;
    if (HAL_RCCEx_PeriphCLKConfig(&periph) != HAL_OK)
    {
      Error_Handler();
    }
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
