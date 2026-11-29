#include "board_lcd.h"
#include "board_lcd_panels.h"
#include "board_pins.h"

#define BOARD_LCD_DATA_PTR ((volatile uint16_t *)(BOARD_LCD_BASE + (1UL << 11)))

static SRAM_HandleTypeDef s_lcd_fsmc;
static Board_LcdInfo s_info;
static uint16_t s_raw_id;
static uint8_t s_ready;

static void Board_LCD_GPIO_Init(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_FSMC_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOF_CLK_ENABLE();
  __HAL_RCC_GPIOG_CLK_ENABLE();

  gpio.Mode = GPIO_MODE_AF_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;

  /* D2/D3/D13/D14/D15 + NOE/NWE */
  gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_4 | GPIO_PIN_5 |
             GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_14 | GPIO_PIN_15;
  HAL_GPIO_Init(GPIOD, &gpio);

  /* D4 ~ D12 */
  gpio.Pin = GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11 |
             GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
  HAL_GPIO_Init(GPIOE, &gpio);

  /* A10(RS) + NE4 */
  gpio.Pin = GPIO_PIN_0 | GPIO_PIN_12;
  HAL_GPIO_Init(GPIOG, &gpio);

  /* 复位和背光用普通推挽输出 */
  gpio.Mode = GPIO_MODE_OUTPUT_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  gpio.Pin = BOARD_LCD_RST_PIN;
  HAL_GPIO_Init(BOARD_LCD_RST_GPIO_PORT, &gpio);
  gpio.Pin = BOARD_LCD_BL_PIN;
  HAL_GPIO_Init(BOARD_LCD_BL_GPIO_PORT, &gpio);

  HAL_GPIO_WritePin(BOARD_LCD_RST_GPIO_PORT, BOARD_LCD_RST_PIN, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(BOARD_LCD_BL_GPIO_PORT, BOARD_LCD_BL_PIN,
                    BOARD_LCD_BACKLIGHT_ACTIVE_HIGH ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

static uint8_t Board_LCD_FSMC_Init(void)
{
  FSMC_NORSRAM_TimingTypeDef read_timing = {0};
  FSMC_NORSRAM_TimingTypeDef write_timing = {0};

  /* 读时序按 ILI 系列最慢的读周期取：4 + 30 个 HCLK 约 470 ns（72 MHz）。
   * 读只用于识别控制器，慢一点不影响刷新。写时序按 8080 的 66 ns 下限：
   * ADDSET=0 + DATAST=3 → (0+1)+(3+1) = 5 HCLK ≈ 69 ns，比原来的 111 ns 快 1.6 倍，
   * 整屏 320x480 从约 17 ms 降到约 11 ms。 */
  read_timing.AddressSetupTime = 4U;
  read_timing.AddressHoldTime = 1U;
  read_timing.DataSetupTime = 30U;
  read_timing.BusTurnAroundDuration = 0U;
  read_timing.CLKDivision = 0U;
  read_timing.DataLatency = 0U;
  read_timing.AccessMode = FSMC_ACCESS_MODE_A;

  write_timing.AddressSetupTime = 0U;
  write_timing.AddressHoldTime = 1U;
  write_timing.DataSetupTime = 3U;
  write_timing.BusTurnAroundDuration = 0U;
  write_timing.CLKDivision = 0U;
  write_timing.DataLatency = 0U;
  write_timing.AccessMode = FSMC_ACCESS_MODE_A;

  s_lcd_fsmc.Instance = FSMC_NORSRAM_DEVICE;
  s_lcd_fsmc.Extended = FSMC_NORSRAM_EXTENDED_DEVICE;
  s_lcd_fsmc.Init.NSBank = FSMC_NORSRAM_BANK4;
  s_lcd_fsmc.Init.DataAddressMux = FSMC_DATA_ADDRESS_MUX_DISABLE;
  s_lcd_fsmc.Init.MemoryType = FSMC_MEMORY_TYPE_SRAM;
  s_lcd_fsmc.Init.MemoryDataWidth = FSMC_NORSRAM_MEM_BUS_WIDTH_16;
  s_lcd_fsmc.Init.BurstAccessMode = FSMC_BURST_ACCESS_MODE_DISABLE;
  s_lcd_fsmc.Init.WaitSignalPolarity = FSMC_WAIT_SIGNAL_POLARITY_LOW;
  s_lcd_fsmc.Init.WrapMode = FSMC_WRAP_MODE_DISABLE;
  s_lcd_fsmc.Init.WaitSignalActive = FSMC_WAIT_TIMING_BEFORE_WS;
  s_lcd_fsmc.Init.WriteOperation = FSMC_WRITE_OPERATION_ENABLE;
  s_lcd_fsmc.Init.WaitSignal = FSMC_WAIT_SIGNAL_DISABLE;
  s_lcd_fsmc.Init.ExtendedMode = FSMC_EXTENDED_MODE_ENABLE;
  s_lcd_fsmc.Init.AsynchronousWait = FSMC_ASYNCHRONOUS_WAIT_DISABLE;
  s_lcd_fsmc.Init.WriteBurst = FSMC_WRITE_BURST_DISABLE;
  s_lcd_fsmc.Init.PageSize = FSMC_PAGE_SIZE_NONE;

  return (HAL_SRAM_Init(&s_lcd_fsmc, &read_timing, &write_timing) == HAL_OK) ? 0U : 1U;
}

static void Board_LCD_Reset(void)
{
  HAL_GPIO_WritePin(BOARD_LCD_RST_GPIO_PORT, BOARD_LCD_RST_PIN, GPIO_PIN_RESET);
  HAL_Delay(BOARD_LCD_RESET_LOW_MS);
  HAL_GPIO_WritePin(BOARD_LCD_RST_GPIO_PORT, BOARD_LCD_RST_PIN, GPIO_PIN_SET);
  HAL_Delay(BOARD_LCD_RESET_WAIT_MS);
}

static Board_LcdPanel Board_LCD_Identify(uint16_t raw_id)
{
  switch (raw_id)
  {
    case 0x9341U:
      return BOARD_LCD_PANEL_ILI9341;
    case 0x9486U:
      return BOARD_LCD_PANEL_ILI9486;
    case 0x9488U:
      return BOARD_LCD_PANEL_ILI9488;
    case 0x5510U:
    case 0x8000U:
      return BOARD_LCD_PANEL_NT35510;
    default:
      return BOARD_LCD_FALLBACK_PANEL;
  }
}

uint8_t Board_LCD_Init(void)
{
  Board_LcdPanel panel = BOARD_LCD_PANEL_FORCE;
  uint8_t forced = (BOARD_LCD_PANEL_FORCE != BOARD_LCD_PANEL_AUTO) ? 1U : 0U;
  uint16_t raw_id = 0U;

  s_ready = 0U;
  Board_LCD_GPIO_Init();
  if (Board_LCD_FSMC_Init() != 0U)
  {
    return 1U;
  }

  Board_LCD_Reset();

  if (panel == BOARD_LCD_PANEL_AUTO)
  {
    raw_id = Board_LcdPanels_ReadRawId();
    panel = Board_LCD_Identify(raw_id);
  }

  Board_LcdPanels_Init(panel, &s_info);
  s_raw_id = (forced != 0U) ? s_info.id : raw_id;

  Board_LCD_Clear(0x0000U);
  Board_LCD_Backlight(1U);
  s_ready = 1U;
  return 0U;
}

Board_LcdPanel Board_LCD_GetPanel(void)
{
  return s_info.panel;
}

const char *Board_LCD_GetPanelName(void)
{
  return s_info.name;
}

uint16_t Board_LCD_GetId(void)
{
  return s_raw_id;
}

uint16_t Board_LCD_GetWidth(void)
{
  return s_info.width;
}

uint16_t Board_LCD_GetHeight(void)
{
  return s_info.height;
}

void Board_LCD_Backlight(uint8_t on)
{
  GPIO_PinState level = (on != 0U) ? GPIO_PIN_SET : GPIO_PIN_RESET;
  if (BOARD_LCD_BACKLIGHT_ACTIVE_HIGH == 0)
  {
    level = (level == GPIO_PIN_SET) ? GPIO_PIN_RESET : GPIO_PIN_SET;
  }
  HAL_GPIO_WritePin(BOARD_LCD_BL_GPIO_PORT, BOARD_LCD_BL_PIN, level);
}

void Board_LCD_WriteReg(uint16_t reg, uint16_t value)
{
  BOARD_LCD_REG = reg;
  BOARD_LCD_DATA = value;
}

uint16_t Board_LCD_ReadData(void)
{
  return BOARD_LCD_DATA;
}

void Board_LCD_SetWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
  volatile uint16_t *dat = BOARD_LCD_DATA_PTR;

  if (s_info.cmd_16bit != 0U)
  {
    BOARD_LCD_REG = 0x2A00U;
    *dat = (uint16_t)(x0 >> 8U);
    BOARD_LCD_REG = 0x2A01U;
    *dat = (uint16_t)(x0 & 0x00FFU);
    BOARD_LCD_REG = 0x2A02U;
    *dat = (uint16_t)(x1 >> 8U);
    BOARD_LCD_REG = 0x2A03U;
    *dat = (uint16_t)(x1 & 0x00FFU);

    BOARD_LCD_REG = 0x2B00U;
    *dat = (uint16_t)(y0 >> 8U);
    BOARD_LCD_REG = 0x2B01U;
    *dat = (uint16_t)(y0 & 0x00FFU);
    BOARD_LCD_REG = 0x2B02U;
    *dat = (uint16_t)(y1 >> 8U);
    BOARD_LCD_REG = 0x2B03U;
    *dat = (uint16_t)(y1 & 0x00FFU);
  }
  else
  {
    BOARD_LCD_REG = 0x002AU;
    *dat = (uint16_t)(x0 >> 8U);
    *dat = (uint16_t)(x0 & 0x00FFU);
    *dat = (uint16_t)(x1 >> 8U);
    *dat = (uint16_t)(x1 & 0x00FFU);

    BOARD_LCD_REG = 0x002BU;
    *dat = (uint16_t)(y0 >> 8U);
    *dat = (uint16_t)(y0 & 0x00FFU);
    *dat = (uint16_t)(y1 >> 8U);
    *dat = (uint16_t)(y1 & 0x00FFU);
  }
}

void Board_LCD_BlitRect(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1,
                        const uint16_t *pixels)
{
  volatile uint16_t *dat = BOARD_LCD_DATA_PTR;
  uint32_t count;

  if (s_ready == 0U)
  {
    return;
  }

  Board_LCD_SetWindow(x0, y0, x1, y1);
  BOARD_LCD_REG = (s_info.cmd_16bit != 0U) ? 0x2C00U : 0x002CU;

  count = (uint32_t)(x1 - x0 + 1U) * (uint32_t)(y1 - y0 + 1U);
  /* 一次展开 8 个像素，主要是省循环判断和指针自增的指令开销，
   * 写口本身还是 16 位 halfword，不改变总线时序。 */
  while (count >= 8U)
  {
    *dat = *pixels++;
    *dat = *pixels++;
    *dat = *pixels++;
    *dat = *pixels++;
    *dat = *pixels++;
    *dat = *pixels++;
    *dat = *pixels++;
    *dat = *pixels++;
    count -= 8U;
  }
  while (count-- != 0U)
  {
    *dat = *pixels++;
  }
}

void Board_LCD_Clear(uint16_t color)
{
  volatile uint16_t *dat = BOARD_LCD_DATA_PTR;
  uint32_t count;

  if (s_info.width == 0U)
  {
    return;
  }

  Board_LCD_SetWindow(0U, 0U, (uint16_t)(s_info.width - 1U), (uint16_t)(s_info.height - 1U));
  BOARD_LCD_REG = (s_info.cmd_16bit != 0U) ? 0x2C00U : 0x002CU;

  count = (uint32_t)s_info.width * (uint32_t)s_info.height;
  while (count >= 8U)
  {
    *dat = color;
    *dat = color;
    *dat = color;
    *dat = color;
    *dat = color;
    *dat = color;
    *dat = color;
    *dat = color;
    count -= 8U;
  }
  while (count-- != 0U)
  {
    *dat = color;
  }
}

void Board_LCD_DisplayTest(void)
{
  uint8_t i;

  /* 亮/灭交替：背光无论高有效还是低有效，只要线路通了都能看到闪 */
  for (i = 0U; i < 2U; i++)
  {
    Board_LCD_Backlight(1U);
    HAL_Delay(120U);
    Board_LCD_Backlight(0U);
    HAL_Delay(120U);
  }
  Board_LCD_Backlight(1U);
  HAL_Delay(100U);

  if (s_ready == 0U)
  {
    return;
  }

  Board_LCD_Clear(0xF800U);
  HAL_Delay(200U);
  Board_LCD_Clear(0x07E0U);
  HAL_Delay(200U);
  Board_LCD_Clear(0x001FU);
  HAL_Delay(200U);
  Board_LCD_Clear(0x0000U);
}

void Board_LCD_BusProbe(uint16_t *out)
{
  volatile uint16_t *dat_a10 = (volatile uint16_t *)(BOARD_LCD_BASE + (1UL << 11));
  volatile uint16_t *dat_a16 = (volatile uint16_t *)(BOARD_LCD_BASE + (1UL << 17));

  /* 命令口和数据口各写一个特征值再读回：读回等于写入值说明没人驱动总线 */
  BOARD_LCD_REG = 0x1234U;
  out[0] = BOARD_LCD_REG;
  BOARD_LCD_DATA = 0x5A5AU;
  out[1] = BOARD_LCD_DATA;

  /* 两组 RS 偏移各读一次 ID */
  BOARD_LCD_REG = 0x00D3U;
  out[2] = *dat_a10;
  out[3] = *dat_a10;

  BOARD_LCD_REG = 0x00D3U;
  out[4] = *dat_a16;
  out[5] = *dat_a16;
}
