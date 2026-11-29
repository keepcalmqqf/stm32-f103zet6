#include "board_lcd_panels.h"

typedef struct
{
  uint16_t cmd;
  uint8_t len;
  uint8_t delay_ms;
  const uint16_t *data;
} LcdInitCmd;

static void write_cmd(uint16_t cmd)
{
  BOARD_LCD_REG = cmd;
}

static void write_data(uint16_t value)
{
  BOARD_LCD_DATA = value;
}

static void run_sequence(const LcdInitCmd *seq, uint16_t count)
{
  for (uint16_t i = 0U; i < count; i++)
  {
    write_cmd(seq[i].cmd);
    for (uint8_t j = 0U; j < seq[i].len; j++)
    {
      write_data(seq[i].data[j]);
    }
    if (seq[i].delay_ms != 0U)
    {
      HAL_Delay(seq[i].delay_ms);
    }
  }
}

/* ------------------------------------------------------------------------- */
/* ILI9341 240x320                                                           */
/* ------------------------------------------------------------------------- */
static const uint16_t ili9341_cf[] = {0x00U, 0xC1U, 0x30U};
static const uint16_t ili9341_ed[] = {0x64U, 0x03U, 0x12U, 0x81U};
static const uint16_t ili9341_e8[] = {0x85U, 0x00U, 0x78U};
static const uint16_t ili9341_cb[] = {0x39U, 0x2CU, 0x00U, 0x34U, 0x02U};
static const uint16_t ili9341_f7[] = {0x20U};
static const uint16_t ili9341_ea[] = {0x00U, 0x00U};
static const uint16_t ili9341_c0[] = {0x23U};
static const uint16_t ili9341_c1[] = {0x10U};
static const uint16_t ili9341_c5[] = {0x3EU, 0x28U};
static const uint16_t ili9341_c7[] = {0x86U};
static const uint16_t ili9341_b1[] = {0x00U, 0x18U};
static const uint16_t ili9341_b6[] = {0x08U, 0x82U, 0x27U};
static const uint16_t ili9341_f2[] = {0x00U};
static const uint16_t ili9341_26[] = {0x01U};
static const uint16_t ili9341_pgamma[] = {
  0x0FU, 0x31U, 0x2BU, 0x0CU, 0x0EU, 0x08U, 0x4EU, 0xF1U,
  0x37U, 0x07U, 0x10U, 0x03U, 0x0EU, 0x09U, 0x00U};
static const uint16_t ili9341_ngamma[] = {
  0x00U, 0x0EU, 0x14U, 0x03U, 0x11U, 0x07U, 0x31U, 0xC1U,
  0x48U, 0x08U, 0x0FU, 0x0CU, 0x31U, 0x36U, 0x0FU};

static const LcdInitCmd ili9341_seq[] = {
  {0x00CFU, 3U, 0U, ili9341_cf},
  {0x00EDU, 4U, 0U, ili9341_ed},
  {0x00E8U, 3U, 0U, ili9341_e8},
  {0x00CBU, 5U, 0U, ili9341_cb},
  {0x00F7U, 1U, 0U, ili9341_f7},
  {0x00EAU, 2U, 0U, ili9341_ea},
  {0x00C0U, 1U, 0U, ili9341_c0},
  {0x00C1U, 1U, 0U, ili9341_c1},
  {0x00C5U, 2U, 0U, ili9341_c5},
  {0x00C7U, 1U, 0U, ili9341_c7},
  {0x00B1U, 2U, 0U, ili9341_b1},
  {0x00B6U, 3U, 0U, ili9341_b6},
  {0x00F2U, 1U, 0U, ili9341_f2},
  {0x0026U, 1U, 0U, ili9341_26},
  {0x00E0U, 15U, 0U, ili9341_pgamma},
  {0x00E1U, 15U, 0U, ili9341_ngamma},
};

/* ------------------------------------------------------------------------- */
/* ILI9488 / ILI9486 320x480                                                 */
/* ------------------------------------------------------------------------- */
static const uint16_t ili9488_pgamma[] = {
  0x00U, 0x03U, 0x09U, 0x08U, 0x16U, 0x0AU, 0x3FU, 0x78U,
  0x4CU, 0x09U, 0x0AU, 0x16U, 0x1EU, 0x0FU, 0x00U};
static const uint16_t ili9488_ngamma[] = {
  0x00U, 0x10U, 0x15U, 0x0EU, 0x17U, 0x14U, 0x14U, 0x2EU,
  0x44U, 0x07U, 0x0EU, 0x14U, 0x19U, 0x1BU, 0x09U};
static const uint16_t ili9488_c0[] = {0x10U, 0x10U};
static const uint16_t ili9488_c1[] = {0x41U};
static const uint16_t ili9488_c5[] = {0x00U, 0x22U, 0x80U};
static const uint16_t ili9488_b0[] = {0x00U};
static const uint16_t ili9488_b1[] = {0xB0U};
static const uint16_t ili9488_b4[] = {0x02U};
static const uint16_t ili9488_b6[] = {0x02U, 0x02U, 0x3BU};
static const uint16_t ili9488_e9[] = {0x00U};
static const uint16_t ili9488_f7[] = {0xA9U, 0x51U, 0x2CU, 0x82U};

static const LcdInitCmd ili9488_seq[] = {
  {0x00F7U, 4U, 0U, ili9488_f7},
  {0x00C0U, 2U, 0U, ili9488_c0},
  {0x00C1U, 1U, 0U, ili9488_c1},
  {0x00C5U, 3U, 0U, ili9488_c5},
  {0x00B0U, 1U, 0U, ili9488_b0},
  {0x00B1U, 1U, 0U, ili9488_b1},
  {0x00B4U, 1U, 0U, ili9488_b4},
  {0x00B6U, 3U, 0U, ili9488_b6},
  {0x00E9U, 1U, 0U, ili9488_e9},
  {0x00E0U, 15U, 0U, ili9488_pgamma},
  {0x00E1U, 15U, 0U, ili9488_ngamma},
};

/* ------------------------------------------------------------------------- */
/* NT35510 800x480（正点原子 ATK-4.3 模块同系列参数）                         */
/* ------------------------------------------------------------------------- */
static const uint8_t nt35510_gamma[52] = {
  0x00U, 0x33U, 0x00U, 0x34U, 0x00U, 0x3AU, 0x00U, 0x4AU,
  0x00U, 0x5CU, 0x00U, 0x81U, 0x00U, 0xA6U, 0x00U, 0xE5U,
  0x01U, 0x13U, 0x01U, 0x54U, 0x01U, 0x82U, 0x01U, 0xCAU,
  0x02U, 0x00U, 0x02U, 0x01U, 0x02U, 0x34U, 0x02U, 0x67U,
  0x02U, 0x84U, 0x02U, 0xA4U, 0x02U, 0xB7U, 0x02U, 0xCFU,
  0x02U, 0xDEU, 0x02U, 0xF2U, 0x02U, 0xFEU, 0x03U, 0x10U,
  0x03U, 0x33U, 0x03U, 0x6DU};

static void nt35510_unlock(void)
{
  BOARD_LCD_REG = 0xF000U;
  write_data(0x0055U);
  BOARD_LCD_REG = 0xF001U;
  write_data(0x00AAU);
  BOARD_LCD_REG = 0xF002U;
  write_data(0x0052U);
  BOARD_LCD_REG = 0xF003U;
  write_data(0x0008U);
  BOARD_LCD_REG = 0xF004U;
  write_data(0x0001U);
}

static void nt35510_write(uint16_t reg, uint16_t value)
{
  BOARD_LCD_REG = reg;
  write_data(value);
}

static void nt35510_init(const Board_LcdInfo *info)
{
  nt35510_unlock();

  /* AVDD / AVEE / VCL / VGH / VGL 电源电压 */
  nt35510_write(0xB000U, 0x0DU);
  nt35510_write(0xB001U, 0x0DU);
  nt35510_write(0xB002U, 0x0DU);
  nt35510_write(0xB600U, 0x34U);
  nt35510_write(0xB601U, 0x34U);
  nt35510_write(0xB602U, 0x34U);
  nt35510_write(0xB100U, 0x0DU);
  nt35510_write(0xB101U, 0x0DU);
  nt35510_write(0xB102U, 0x0DU);
  nt35510_write(0xB700U, 0x34U);
  nt35510_write(0xB701U, 0x34U);
  nt35510_write(0xB702U, 0x34U);
  nt35510_write(0xB200U, 0x00U);
  nt35510_write(0xB201U, 0x00U);
  nt35510_write(0xB202U, 0x00U);
  nt35510_write(0xB800U, 0x24U);
  nt35510_write(0xB801U, 0x24U);
  nt35510_write(0xB802U, 0x24U);
  nt35510_write(0xBF00U, 0x01U);
  nt35510_write(0xB300U, 0x0FU);
  nt35510_write(0xB301U, 0x0FU);
  nt35510_write(0xB302U, 0x0FU);
  nt35510_write(0xB900U, 0x34U);
  nt35510_write(0xB901U, 0x34U);
  nt35510_write(0xB902U, 0x34U);
  nt35510_write(0xB500U, 0x08U);
  nt35510_write(0xB501U, 0x08U);
  nt35510_write(0xB502U, 0x08U);
  nt35510_write(0xC200U, 0x03U);
  nt35510_write(0xBA00U, 0x24U);
  nt35510_write(0xBA01U, 0x24U);
  nt35510_write(0xBA02U, 0x24U);
  nt35510_write(0xBC00U, 0x00U);
  nt35510_write(0xBC01U, 0x78U);
  nt35510_write(0xBC02U, 0x00U);
  nt35510_write(0xBD00U, 0x00U);
  nt35510_write(0xBD01U, 0x78U);
  nt35510_write(0xBD02U, 0x00U);
  nt35510_write(0xBE00U, 0x00U);
  nt35510_write(0xBE01U, 0x64U);

  /* 6 组 Gamma（D100~D133 起，每组 52 字节） */
  for (uint16_t page = 0U; page < 6U; page++)
  {
    for (uint16_t i = 0U; i < 52U; i++)
    {
      nt35510_write((uint16_t)(0xD100U + (page << 8U) + i), nt35510_gamma[i]);
    }
  }

  /* LV2 Page 0 */
  BOARD_LCD_REG = 0xF000U;
  write_data(0x0055U);
  BOARD_LCD_REG = 0xF001U;
  write_data(0x00AAU);
  BOARD_LCD_REG = 0xF002U;
  write_data(0x0052U);
  BOARD_LCD_REG = 0xF003U;
  write_data(0x0008U);
  BOARD_LCD_REG = 0xF004U;
  write_data(0x0000U);

  nt35510_write(0xB100U, 0xCCU);
  nt35510_write(0xB101U, 0x00U);
  nt35510_write(0xB600U, 0x05U);
  nt35510_write(0xB700U, 0x70U);
  nt35510_write(0xB701U, 0x70U);
  nt35510_write(0xB800U, 0x01U);
  nt35510_write(0xB801U, 0x03U);
  nt35510_write(0xB802U, 0x03U);
  nt35510_write(0xB803U, 0x03U);
  nt35510_write(0xBC00U, 0x05U);
  nt35510_write(0xBC01U, 0x00U);
  nt35510_write(0xBC02U, 0x00U);
  nt35510_write(0xC900U, 0x11U);
  nt35510_write(0xC901U, 0x02U);
  nt35510_write(0xC902U, 0x50U);
  nt35510_write(0xC903U, 0x50U);
  nt35510_write(0xC904U, 0x50U);
  nt35510_write(0x3500U, 0x00U);

  /* 扫描方向 + 16 位 RGB565 */
  nt35510_write(0x3600U, (uint16_t)info->madctl);
  nt35510_write(0x3A00U, 0x55U);

  nt35510_write(0x2100U, 0x00U);
  nt35510_write(0x1100U, 0x00U);
  HAL_Delay(120U);
  BOARD_LCD_REG = 0x2900U;
}

/* ------------------------------------------------------------------------- */
/* 对外接口                                                                  */
/* ------------------------------------------------------------------------- */
uint16_t Board_LcdPanels_ReadRawId(void)
{
  uint16_t r1;
  uint16_t r2;
  uint16_t id;

  /* ILI 系列：0xD3 读 ID，返回 3 字节（0x00, 0x94, 0x86）。
   * 16 位并口上每次读回两个字节，先出的字节落在低 8 位：
   *   r1 = 0x0094 -> 型号高字节 0x94
   *   r2 = 0x8600 -> 型号低字节 0x86 */
  BOARD_LCD_REG = 0x00D3U;
  r1 = BOARD_LCD_DATA;
  r2 = BOARD_LCD_DATA;
  id = (uint16_t)(((r1 & 0x00FFU) << 8U) | ((r2 >> 8U) & 0x00FFU));
  if ((id != 0x0000U) && (id != 0xFFFFU))
  {
    return id;
  }

  /* NT35510：解锁扩展命令后读 C500 / C501 */
  BOARD_LCD_REG = 0xF000U;
  nt35510_unlock();
  BOARD_LCD_REG = 0xC500U;
  r1 = BOARD_LCD_DATA;
  BOARD_LCD_REG = 0xC501U;
  r2 = BOARD_LCD_DATA;
  id = (uint16_t)((((r1 & 0x00FFU) << 8U) | (r2 & 0x00FFU)) >> 0U);
  return id;
}

void Board_LcdPanels_Init(Board_LcdPanel panel, Board_LcdInfo *info)
{
  info->panel = panel;

  switch (panel)
  {
    case BOARD_LCD_PANEL_ILI9341:
      info->name = "ILI9341";
      info->width = 240U;
      info->height = 320U;
      info->id = 0x9341U;
      info->cmd_16bit = 0U;
      info->madctl = 0x48U;
      run_sequence(ili9341_seq, (uint16_t)(sizeof(ili9341_seq) / sizeof(ili9341_seq[0])));
      break;

    case BOARD_LCD_PANEL_ILI9486:
    case BOARD_LCD_PANEL_ILI9488:
      info->panel = panel;
      info->name = (panel == BOARD_LCD_PANEL_ILI9486) ? "ILI9486" : "ILI9488";
      info->width = 320U;
      info->height = 480U;
      info->id = (panel == BOARD_LCD_PANEL_ILI9486) ? 0x9486U : 0x9488U;
      info->cmd_16bit = 0U;
      info->madctl = 0x48U;
      run_sequence(ili9488_seq, (uint16_t)(sizeof(ili9488_seq) / sizeof(ili9488_seq[0])));
      break;

    case BOARD_LCD_PANEL_NT35510:
    default:
      info->panel = BOARD_LCD_PANEL_NT35510;
      info->name = "NT35510";
      info->width = 800U;
      info->height = 480U;
      info->id = 0x5510U;
      info->cmd_16bit = 1U;
      info->madctl = 0x60U;
      nt35510_init(info);
      return;
  }

  /* ILI 系列：扫描方向、16 位 RGB565、退出睡眠、开显示 */
  BOARD_LCD_REG = 0x0036U;
  write_data((uint16_t)info->madctl);
  BOARD_LCD_REG = 0x003AU;
  write_data(0x0055U);
  BOARD_LCD_REG = 0x0011U;
  HAL_Delay(120U);
  BOARD_LCD_REG = 0x0029U;
  HAL_Delay(20U);
}
