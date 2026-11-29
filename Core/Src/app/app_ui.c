#include "app_ui.h"
#include "app_keys.h"
#include "app_dino.h"
#include "board_adc.h"
#include "board_buzzer.h"
#include "board_lcd.h"
#include "board_uart.h"
#include "board_ws2812.h"
#include "main.h"
#include "lvgl.h"

#include <stddef.h>

/*
 * 按键版小控制台。屏幕不支持触摸，所以：
 *   - 用 LV_INDEV_TYPE_KEYPAD + lv_group 做菜单焦点移动（LVGL 原生方式）
 *   - K1/K2 = 上/下（LV_KEY_PREV / LV_KEY_NEXT）
 *   - K3    = 确认（LV_KEY_ENTER）
 *   - K4    = 返回（LV_KEY_ESC，页面里直接读按键处理）
 */

#define UI_MENU_COUNT 3U
#define UI_INFO_ROWS  5U

/* 配色：深色底 + 青绿点缀，护眼也省得整屏高亮太刺眼 */
#define COL_BG        0x0B0E14U
#define COL_CARD      0x161C27U
#define COL_CARD_HI   0x212B3AU
#define COL_TEXT      0xE9EFF7U
#define COL_MUTED     0x8A94A6U
#define COL_ACCENT    0x33D6C0U
#define COL_ACCENT_D  0x1C6F66U

typedef enum
{
  PAGE_HOME = 0,
  PAGE_INFO,
  PAGE_RAINBOW,
  PAGE_DINO
} Ui_Page;

static lv_obj_t *s_home;
static lv_obj_t *s_info;
static lv_obj_t *s_rainbow;

static lv_obj_t *s_clock_label;
static lv_obj_t *s_menu_btn[UI_MENU_COUNT];

static lv_obj_t *s_info_value[UI_INFO_ROWS];
static lv_obj_t *s_key_box[APP_KEY_COUNT];

static lv_obj_t *s_swatch;
static lv_obj_t *s_swatch_hex;
static uint8_t s_hue;

static lv_group_t *s_group;

static uint8_t s_page;
static uint32_t s_buzzer_off_tick;

/* ------------------------------------------------------------------ */
/* 基础小工具                                                          */
/* ------------------------------------------------------------------ */

static lv_obj_t *Screen_Create(uint32_t bg)
{
  lv_obj_t *screen = lv_obj_create(NULL);

  lv_obj_remove_style_all(screen);
  lv_obj_set_scrollable(screen, false);
  lv_obj_set_style_pad_all(screen, 0, 0);
  lv_obj_set_style_bg_color(screen, lv_color_hex(bg), 0);
  lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
  return screen;
}

static lv_obj_t *Plain_Box(lv_obj_t *parent)
{
  lv_obj_t *obj = lv_obj_create(parent);

  lv_obj_remove_style_all(obj);
  lv_obj_set_scrollable(obj, false);
  lv_obj_set_style_pad_all(obj, 0, 0);
  lv_obj_set_style_radius(obj, 0, 0);
  lv_obj_set_style_border_width(obj, 0, 0);
  lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, 0);
  return obj;
}

static lv_obj_t *Card(lv_obj_t *parent, int32_t x, int32_t y,
                      int32_t w, int32_t h, uint32_t color, int32_t radius)
{
  lv_obj_t *obj = Plain_Box(parent);

  lv_obj_set_pos(obj, x, y);
  lv_obj_set_size(obj, w, h);
  lv_obj_set_style_radius(obj, radius, 0);
  lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
  lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
  return obj;
}

static lv_obj_t *Text(lv_obj_t *parent, const char *text,
                      const lv_font_t *font, uint32_t color)
{
  lv_obj_t *label = lv_label_create(parent);

  lv_obj_set_style_text_font(label, font, 0);
  lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
  lv_label_set_text(label, text);
  return label;
}

/* ------------------------------------------------------------------ */
/* 主菜单                                                              */
/* ------------------------------------------------------------------ */

static const char *const s_menu_title[UI_MENU_COUNT] = {
  "DINO RUN", "RAINBOW LIGHT", "SYSTEM INFO"
};
static const char *const s_menu_sub[UI_MENU_COUNT] = {
  "jump with any key", "WS2812 colour demo", "uptime / adc / keys"
};
static const char *const s_menu_badge[UI_MENU_COUNT] = {
  "D", "R", "I"
};

static void Page_OpenDino(void);
static void Page_OpenRainbow(void);
static void Page_OpenInfo(void);

static void Menu_Item_Cb(lv_event_t *event)
{
  uintptr_t index = (uintptr_t)lv_event_get_user_data(event);

  App_Buzzer_Beep(30U);

  if (index == 0U)
  {
    Page_OpenDino();
  }
  else if (index == 1U)
  {
    Page_OpenRainbow();
  }
  else
  {
    Page_OpenInfo();
  }
}

/*
 * 焦点高亮：lv_group 移焦点时会给对象发 FOCUSED / DEFOCUSED。
 * 这里直接改本地样式，而不是 lv_obj_add_style(btn, ..., LV_STATE_FOCUSED)——
 * 对象自己的本地样式优先级高于“附加样式”（lv_obj_add_style 会把样式排在本地样式之后），
 * 底色和边框宽度都是在 Plain_Box 里按本地样式写的，附加的 FOCUSED 样式会被盖掉。
 */
static void Menu_Focus_Cb(lv_event_t *event)
{
  lv_obj_t *btn = lv_event_get_target_obj(event);

  lv_obj_set_style_bg_color(btn, lv_color_hex(COL_CARD_HI), 0);
  lv_obj_set_style_border_width(btn, 2, 0);
  lv_obj_set_style_border_opa(btn, LV_OPA_COVER, 0);
  lv_obj_set_style_border_color(btn, lv_color_hex(COL_ACCENT), 0);
}

static void Menu_Defocus_Cb(lv_event_t *event)
{
  lv_obj_t *btn = lv_event_get_target_obj(event);

  lv_obj_set_style_bg_color(btn, lv_color_hex(COL_CARD), 0);
  lv_obj_set_style_border_width(btn, 0, 0);
}

static void Home_Build(void)
{
  uint8_t i;

  s_home = Screen_Create(COL_BG);

  lv_obj_t *brand = Text(s_home, "MINI ARCADE", &lv_font_montserrat_20, COL_ACCENT);
  lv_obj_align(brand, LV_ALIGN_TOP_LEFT, 16, 14);

  lv_obj_t *chip = Text(s_home, "F103ZET6", &lv_font_montserrat_14, COL_MUTED);
  lv_obj_align(chip, LV_ALIGN_TOP_RIGHT, -16, 20);

  /* 时钟卡片：板子没有 RTC，这里显示上电后的运行时长 */
  lv_obj_t *clock_card = Card(s_home, 16, 54, 288, 88, COL_CARD, 14);
  s_clock_label = Text(clock_card, "00:00:00", &lv_font_montserrat_20, COL_TEXT);
  lv_obj_set_pos(s_clock_label, 18, 12);
  lv_obj_t *caption = Text(clock_card, "UPTIME  SINCE RESET", &lv_font_montserrat_14, COL_MUTED);
  lv_obj_set_pos(caption, 18, 52);

  /* 三个菜单项，K1/K2 移焦点，K3 进入 */
  for (i = 0U; i < UI_MENU_COUNT; i++)
  {
    lv_obj_t *btn = Plain_Box(s_home);
    lv_obj_set_pos(btn, 16, 158 + (int32_t)i * 68);
    lv_obj_set_size(btn, 288, 60);
    lv_obj_set_style_radius(btn, 14, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(COL_CARD), 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_clickable(btn, true);
    lv_obj_add_event_cb(btn, Menu_Item_Cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
    lv_obj_add_event_cb(btn, Menu_Focus_Cb, LV_EVENT_FOCUSED, NULL);
    lv_obj_add_event_cb(btn, Menu_Defocus_Cb, LV_EVENT_DEFOCUSED, NULL);

    lv_obj_t *badge = Card(btn, 10, 10, 40, 40, COL_ACCENT_D, 10);
    lv_obj_t *badge_text = Text(badge, s_menu_badge[i], &lv_font_montserrat_20, COL_TEXT);
    lv_obj_center(badge_text);

    lv_obj_t *title = Text(btn, s_menu_title[i], &lv_font_montserrat_20, COL_TEXT);
    lv_obj_set_pos(title, 64, 8);
    lv_obj_t *sub = Text(btn, s_menu_sub[i], &lv_font_montserrat_14, COL_MUTED);
    lv_obj_set_pos(sub, 64, 34);

    s_menu_btn[i] = btn;
  }

  lv_obj_t *hint = Text(s_home, "K1 K2 MOVE   K3 OK   K4 BACK",
                        &lv_font_montserrat_14, COL_MUTED);
  lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -14);
}

/* ------------------------------------------------------------------ */
/* 系统信息                                                            */
/* ------------------------------------------------------------------ */

static const char *const s_info_name[UI_INFO_ROWS] = {
  "UPTIME", "ADC RAW", "ADC VOLT", "PANEL", "LVGL"
};

static void Info_Refresh(uint32_t hour, uint32_t minute, uint32_t second)
{
  uint32_t raw = Board_ADC_ReadRaw();
  uint32_t milli_volt = (raw * 3300U) / 4096U;
  uint8_t i;

  lv_label_set_text_fmt(s_info_value[0], "%02lu:%02lu:%02lu",
                        (unsigned long)hour, (unsigned long)minute, (unsigned long)second);
  lv_label_set_text_fmt(s_info_value[1], "%lu", (unsigned long)raw);
  lv_label_set_text_fmt(s_info_value[2], "%lu.%03lu V",
                        (unsigned long)(milli_volt / 1000U),
                        (unsigned long)(milli_volt % 1000U));
  lv_label_set_text_fmt(s_info_value[3], "%s %ux%u", Board_LCD_GetPanelName(),
                        (unsigned int)Board_LCD_GetWidth(),
                        (unsigned int)Board_LCD_GetHeight());
  lv_label_set_text_fmt(s_info_value[4], "%d.%d.%d", LVGL_VERSION_MAJOR,
                        LVGL_VERSION_MINOR, LVGL_VERSION_PATCH);

  /* 按键监视：按下去哪一个，哪一格变亮 */
  for (i = 0U; i < APP_KEY_COUNT; i++)
  {
    lv_obj_set_style_bg_color(s_key_box[i],
                              lv_color_hex(App_Keys_IsDown(i) ? COL_ACCENT : COL_CARD_HI), 0);
  }
}

static void Info_Build(void)
{
  static const char *const key_name[APP_KEY_COUNT] = {"K1", "K2", "K3", "K4"};
  uint8_t i;

  s_info = Screen_Create(COL_BG);

  lv_obj_t *title = Text(s_info, "SYSTEM INFO", &lv_font_montserrat_20, COL_ACCENT);
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 16);

  lv_obj_t *card = Card(s_info, 16, 60, 288, 232, COL_CARD, 14);
  for (i = 0U; i < UI_INFO_ROWS; i++)
  {
    lv_obj_t *name = Text(card, s_info_name[i], &lv_font_montserrat_14, COL_MUTED);
    lv_obj_set_pos(name, 14, 12 + (int32_t)i * 44);

    s_info_value[i] = Text(card, "--", &lv_font_montserrat_14, COL_TEXT);
    lv_obj_align(s_info_value[i], LV_ALIGN_TOP_RIGHT, -14, 12 + (int32_t)i * 44);
  }

  lv_obj_t *key_caption = Text(s_info, "BUTTON MONITOR", &lv_font_montserrat_14, COL_MUTED);
  lv_obj_set_pos(key_caption, 16, 310);

  for (i = 0U; i < APP_KEY_COUNT; i++)
  {
    lv_obj_t *box = Card(s_info, 16 + (int32_t)i * 74, 336, 62, 62, COL_CARD_HI, 12);
    lv_obj_t *label = Text(box, key_name[i], &lv_font_montserrat_20, COL_TEXT);
    lv_obj_center(label);
    s_key_box[i] = box;
  }

  lv_obj_t *hint = Text(s_info, "K4  BACK", &lv_font_montserrat_14, COL_MUTED);
  lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -14);
}

/* ------------------------------------------------------------------ */
/* WS2812 彩虹                                                         */
/* ------------------------------------------------------------------ */

static void Hsv_To_Rgb(uint8_t h, uint8_t s, uint8_t v,
                       uint8_t *r, uint8_t *g, uint8_t *b)
{
  uint8_t region = (uint8_t)(h / 43U);
  uint8_t remainder = (uint8_t)((uint8_t)(h - (uint8_t)(region * 43U)) * 6U);
  uint8_t p = (uint8_t)(((uint16_t)v * (255U - s)) / 255U);
  uint8_t q = (uint8_t)(((uint16_t)v * (255U - ((uint16_t)s * remainder) / 255U)) / 255U);
  uint8_t t = (uint8_t)(((uint16_t)v * (255U - ((uint16_t)s * (255U - remainder)) / 255U)) / 255U);

  switch (region)
  {
    case 0U: *r = v; *g = t; *b = p; break;
    case 1U: *r = q; *g = v; *b = p; break;
    case 2U: *r = p; *g = v; *b = t; break;
    case 3U: *r = p; *g = q; *b = v; break;
    case 4U: *r = t; *g = p; *b = v; break;
    default: *r = v; *g = p; *b = q; break;
  }
}

static void Rainbow_Build(void)
{
  s_rainbow = Screen_Create(COL_BG);

  lv_obj_t *title = Text(s_rainbow, "WS2812 RAINBOW", &lv_font_montserrat_20, COL_ACCENT);
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 16);

  s_swatch = Card(s_rainbow, 48, 62, 224, 224, COL_ACCENT, 28);

  s_swatch_hex = Text(s_rainbow, "0x000000", &lv_font_montserrat_20, COL_TEXT);
  lv_obj_align(s_swatch_hex, LV_ALIGN_TOP_MID, 0, 304);

  lv_obj_t *chip = Text(s_rainbow, "LED5 / PG11", &lv_font_montserrat_14, COL_MUTED);
  lv_obj_align(chip, LV_ALIGN_TOP_MID, 0, 340);

  lv_obj_t *hint = Text(s_rainbow, "K4  BACK", &lv_font_montserrat_14, COL_MUTED);
  lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -14);
}

static void Rainbow_Tick(lv_timer_t *timer)
{
  uint8_t red;
  uint8_t green;
  uint8_t blue;

  (void)timer;

  if (s_page != PAGE_RAINBOW)
  {
    return;
  }

  s_hue = (uint8_t)(s_hue + 2U);
  Hsv_To_Rgb(s_hue, 210U, 255U, &red, &green, &blue);

  lv_obj_set_style_bg_color(s_swatch,
                            lv_color_hex(((uint32_t)red << 16) | ((uint32_t)green << 8) | blue), 0);
  lv_label_set_text_fmt(s_swatch_hex, "0x%02X%02X%02X",
                        (unsigned int)red, (unsigned int)green, (unsigned int)blue);

  /* 3.3 V 驱动 5 V 灯珠，亮度压到 1/8，颜色够看又不容易发热 */
  Board_WS2812_SetColor((uint8_t)(red / 8U), (uint8_t)(green / 8U), (uint8_t)(blue / 8U));
}

/* ------------------------------------------------------------------ */
/* 页面切换                                                            */
/* ------------------------------------------------------------------ */

void App_UI_GoHome(void)
{
  uint8_t i;

  s_page = PAGE_HOME;
  lv_screen_load(s_home);

  /* 动态页离场即释放，否则三个页面常驻会把 LVGL 堆吃穿 */
  if (s_info != NULL)
  {
    lv_obj_delete(s_info);
    s_info = NULL;
    for (i = 0U; i < UI_INFO_ROWS; i++)
    {
      s_info_value[i] = NULL;
    }
    for (i = 0U; i < APP_KEY_COUNT; i++)
    {
      s_key_box[i] = NULL;
    }
  }
  if (s_rainbow != NULL)
  {
    lv_obj_delete(s_rainbow);
    s_rainbow = NULL;
    s_swatch = NULL;
    s_swatch_hex = NULL;
  }

  lv_group_remove_all_objs(s_group);
  for (i = 0U; i < UI_MENU_COUNT; i++)
  {
    lv_group_add_obj(s_group, s_menu_btn[i]);
  }
  lv_group_focus_obj(s_menu_btn[0]);

  App_Keys_ClearEvents();
  Board_WS2812_SetColor(0U, 10U, 8U);
}

static void Page_OpenDino(void)
{
  s_page = PAGE_DINO;
  lv_group_remove_all_objs(s_group);
  App_Dino_Open();
}

static void Page_OpenRainbow(void)
{
  if (s_rainbow == NULL)
  {
    Rainbow_Build();
  }
  s_page = PAGE_RAINBOW;
  lv_group_remove_all_objs(s_group);
  lv_screen_load(s_rainbow);
  Rainbow_Tick(NULL);   /* 先刷一帧颜色，别让第一眼看到占位色 */
  App_Keys_ClearEvents();
}

static void Page_OpenInfo(void)
{
  uint32_t sec = HAL_GetTick() / 1000U;

  if (s_info == NULL)
  {
    Info_Build();
  }
  s_page = PAGE_INFO;
  lv_group_remove_all_objs(s_group);
  lv_screen_load(s_info);
  Info_Refresh((sec / 3600U) % 100U, (sec / 60U) % 60U, sec % 60U);
  App_Keys_ClearEvents();
}

/* ------------------------------------------------------------------ */
/* 定时任务                                                            */
/* ------------------------------------------------------------------ */

static void Ui_Tick(lv_timer_t *timer)
{
  uint32_t sec = HAL_GetTick() / 1000U;
  uint32_t hour = (sec / 3600U) % 100U;
  uint32_t minute = (sec / 60U) % 60U;
  uint32_t second = sec % 60U;

  (void)timer;

  if (s_page == PAGE_HOME)
  {
    lv_label_set_text_fmt(s_clock_label, "%02lu:%02lu:%02lu",
                          (unsigned long)hour, (unsigned long)minute, (unsigned long)second);
    return;
  }

  if (s_page == PAGE_INFO)
  {
    Info_Refresh(hour, minute, second);
    if (App_Keys_TakePress(APP_KEY_BACK) != 0U)
    {
      App_UI_GoHome();
    }
    return;
  }

  if (s_page == PAGE_RAINBOW)
  {
    if (App_Keys_TakePress(APP_KEY_BACK) != 0U)
    {
      App_UI_GoHome();
    }
  }
}

/* ------------------------------------------------------------------ */
/* 按键 -> LVGL keypad                                                 */
/* ------------------------------------------------------------------ */

static void Keypad_Read(lv_indev_t *indev, lv_indev_data_t *data)
{
  static const uint32_t key_map[APP_KEY_COUNT] = {
    LV_KEY_PREV, LV_KEY_NEXT, LV_KEY_ENTER, LV_KEY_ESC
  };
  static uint8_t last_down[APP_KEY_COUNT];
  static uint32_t last_key;
  uint32_t pressed = 0U;
  uint8_t i;

  (void)indev;

  for (i = 0U; i < APP_KEY_COUNT; i++)
  {
    uint8_t down = App_Keys_IsDown(i);

    if ((down != 0U) && (last_down[i] == 0U) && (pressed == 0U))
    {
      pressed = key_map[i];
    }
    last_down[i] = down;
  }

  if (pressed != 0U)
  {
    last_key = pressed;
    data->state = LV_INDEV_STATE_PRESSED;
  }
  else
  {
    data->state = LV_INDEV_STATE_RELEASED;
  }
  data->key = last_key;
  data->continue_reading = false;
}

/* ------------------------------------------------------------------ */
/* 对外接口                                                            */
/* ------------------------------------------------------------------ */

void App_UI_Init(void)
{
  App_Keys_Init();

  s_group = lv_group_create();
  lv_group_set_wrap(s_group, true);

  lv_indev_t *keypad = lv_indev_create();
  lv_indev_set_type(keypad, LV_INDEV_TYPE_KEYPAD);
  lv_indev_set_read_cb(keypad, Keypad_Read);
  lv_indev_set_group(keypad, s_group);

  /* 只有主菜单常驻；信息页 / 彩虹页 / 游戏页按需创建、离开即释放，省 LVGL 堆 */
  Home_Build();
  App_UI_GoHome();

  (void)lv_timer_create(Ui_Tick, 200U, NULL);
  (void)lv_timer_create(Rainbow_Tick, 60U, NULL);

  Board_UART_Print(&huart1, "[APP] mini arcade ready (K1-K4)\r\n");

  { /* TEMP SELFTEST: 依次进出四页并打印堆余量，验证完删除 */
    lv_mem_monitor_t mon;

    lv_mem_monitor(&mon);
    Board_UART_Printf(&huart1, "[DBG] base free=%u frag=%u\r\n", (unsigned)mon.free_size, (unsigned)mon.frag_pct);

    Page_OpenDino();
    lv_mem_monitor(&mon);
    Board_UART_Printf(&huart1, "[DBG] dino free=%u frag=%u\r\n", (unsigned)mon.free_size, (unsigned)mon.frag_pct);
    App_Dino_Close();
    App_UI_GoHome();
    lv_mem_monitor(&mon);
    Board_UART_Printf(&huart1, "[DBG] back-home free=%u frag=%u\r\n", (unsigned)mon.free_size, (unsigned)mon.frag_pct);

    Page_OpenInfo();
    lv_mem_monitor(&mon);
    Board_UART_Printf(&huart1, "[DBG] info free=%u frag=%u\r\n", (unsigned)mon.free_size, (unsigned)mon.frag_pct);
    App_UI_GoHome();
    lv_mem_monitor(&mon);
    Board_UART_Printf(&huart1, "[DBG] back-home2 free=%u frag=%u\r\n", (unsigned)mon.free_size, (unsigned)mon.frag_pct);

    Page_OpenRainbow();
    lv_mem_monitor(&mon);
    Board_UART_Printf(&huart1, "[DBG] rainbow free=%u frag=%u\r\n", (unsigned)mon.free_size, (unsigned)mon.frag_pct);
    App_UI_GoHome();
    lv_mem_monitor(&mon);
    Board_UART_Printf(&huart1, "[DBG] back-home3 free=%u frag=%u\r\n", (unsigned)mon.free_size, (unsigned)mon.frag_pct);
  }
}

void App_UI_Process(void)
{
  if ((s_buzzer_off_tick != 0U) && ((int32_t)(HAL_GetTick() - s_buzzer_off_tick) >= 0))
  {
    Board_Buzzer_Set(0U);
    s_buzzer_off_tick = 0U;
  }

  /* 游戏里按 K4 只是置位请求，这里统一收尾，避免在定时器回调里删自己 */
  if (App_Dino_TakeExitRequest() != 0U)
  {
    App_UI_GoHome();
    App_Dino_Close();
  }
}

void App_Buzzer_Beep(uint16_t ms)
{
  Board_Buzzer_Set(1U);
  s_buzzer_off_tick = HAL_GetTick() + (uint32_t)ms;
}
