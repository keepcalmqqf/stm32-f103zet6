#include "app_ui.h"

#include "app_keys.h"
#include "app_model.h"
#include "app_settings.h"
#include "board_backlight.h"
#include "board_buzzer.h"
#include "board_eeprom.h"
#include "board_lcd.h"
#include "board_lora.h"
#include "board_nand.h"
#include "board_sd.h"
#include "board_uart.h"
#include "board_w25q.h"
#include "board_ws2812.h"
#include "main.h"
#include "lvgl.h"

#include <stddef.h>

/*
 * 设备仪表盘（K1~K4 操作，无触摸）。
 *
 * 结构：
 *   首页 Home_Build()      常驻，显示运行时长 + 三格实时指标 + 5 个入口
 *   子页 Page_Build(id)    按需创建，Page_Close(id) 离开即删
 *   Ui_Tick() 100 ms       首页刷新 / 当前页 tick / K4 返回 / toast 自动清除
 *
 * 数据全部来自 App_Model 的缓存快照，界面里不出现任何阻塞驱动调用。
 */

/* ---- 配色 ---- */
#define COL_BG        0x0B0E14U
#define COL_CARD      0x161C27U
#define COL_CARD_HI   0x212B3AU
#define COL_TEXT      0xE9EFF7U
#define COL_MUTED     0x8A94A6U
#define COL_ACCENT    0x33D6C0U
#define COL_ACCENT_D  0x1C6F66U
#define COL_WARN      0xFF7A59U

#define UI_MENU_COUNT 5U
#define UI_PAGE_HOME  0xFFU

/* 冒烟开关：置 1 时开机把 5 个页面各建一次、跑一遍布局、立刻删掉并打日志。
 * 只用来在实验室确认新增页面不会把 LVGL 堆吃穿，正常固件保持 0。*/
#ifndef APP_UI_SMOKE_TEST
#define APP_UI_SMOKE_TEST 0
#endif

/* 行距等布局常量（320×480 竖屏） */
#define UI_ROW_NAME_X   14
#define UI_ROW_VALUE_X  (-14)

typedef enum
{
  PAGE_SENSORS = 0,
  PAGE_STORAGE,
  PAGE_RADIO,
  PAGE_LIGHT,
  PAGE_SYSTEM,
  PAGE_COUNT
} Page_Id;

/* ---- 全局状态 ---- */
static lv_obj_t *s_home;
static lv_obj_t *s_menu_btn[UI_MENU_COUNT];
static lv_obj_t *s_clock_label;
static lv_obj_t *s_metric_label[3];
static lv_obj_t *s_usb_dot;

static lv_obj_t *s_page_obj[PAGE_COUNT];

/* 传感器页 */
static lv_obj_t *s_sensor_value[4];
static uint32_t s_sensor_seq;

/* 存储页 */
static lv_obj_t *s_storage_value[4];
static uint8_t s_storage_phase;

/* 无线电页 */
static lv_obj_t *s_radio_value[4];
static uint32_t s_radio_tx_count;

/* 灯效页 */
static lv_obj_t *s_light_swatch;
static lv_obj_t *s_light_mode;
static lv_obj_t *s_light_bright;
static uint8_t s_led_hue;
static uint8_t s_led_breath;

/* 系统页 */
static lv_obj_t *s_sys_value[6];
static lv_obj_t *s_sys_key[APP_KEY_COUNT];

/* 共享 */
static lv_obj_t *s_footer;          /* 当前页底部的反馈行 */
static uint32_t s_footer_until;
static lv_group_t *s_group;
static uint8_t s_page;
static uint8_t s_settings_dirty;
static App_Settings s_settings;
static uint32_t s_buzzer_off_tick;
static uint32_t s_last_sec;
static uint32_t s_last_seq;

static const char *const s_menu_title[UI_MENU_COUNT] = {
  "SENSORS", "STORAGE", "RADIO", "LIGHT", "SYSTEM"
};
static const char *const s_menu_sub[UI_MENU_COUNT] = {
  "TEMP / ADC / 4-20MA", "W25Q / SD / EEPROM", "LORA 470MHZ TX",
  "WS2812 / BL / BUZZER", "CLOCK / MEM / KEYS"
};
static const char *const s_menu_badge[UI_MENU_COUNT] = {"1", "2", "3", "4", "5"};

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

/* 页面标题统一放这儿，省得每页抄一遍 */
static lv_obj_t *Page_Title(lv_obj_t *parent, const char *title)
{
  lv_obj_t *label = Text(parent, title, &lv_font_montserrat_20, COL_ACCENT);

  lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 14);
  return label;
}

static void Ui_Toast(lv_obj_t *label, const char *text)
{
  if (label == NULL)
  {
    return;
  }
  s_footer = label;
  s_footer_until = HAL_GetTick() + 1600U;
  lv_label_set_text(label, text);
}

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

/* ------------------------------------------------------------------ */
/* 首页                                                                */
/* ------------------------------------------------------------------ */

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

static void Page_Open(Page_Id id);

static void Menu_Item_Cb(lv_event_t *event)
{
  uintptr_t index = (uintptr_t)lv_event_get_user_data(event);

  App_Buzzer_Beep(30U);

  switch (index)
  {
    case 0U: Page_Open(PAGE_SENSORS); break;
    case 1U: Page_Open(PAGE_STORAGE); break;
    case 2U: Page_Open(PAGE_RADIO); break;
    case 3U: Page_Open(PAGE_LIGHT); break;
    default: Page_Open(PAGE_SYSTEM); break;
  }
}

static void Home_Build(void)
{
  uint8_t i;

  s_home = Screen_Create(COL_BG);

  lv_obj_t *brand = Text(s_home, "STM32F103ZET6", &lv_font_montserrat_14, COL_ACCENT);
  lv_obj_set_pos(brand, 16, 12);

  lv_obj_t *usb_text = Text(s_home, "USB", &lv_font_montserrat_14, COL_MUTED);
  lv_obj_align(usb_text, LV_ALIGN_TOP_RIGHT, -34, 12);

  s_usb_dot = Card(s_home, 0, 0, 10, 10, COL_CARD_HI, 5);
  lv_obj_align(s_usb_dot, LV_ALIGN_TOP_RIGHT, -16, 15);

  /* 运行时长 + 三格实时指标 */
  lv_obj_t *card = Card(s_home, 16, 40, 288, 100, COL_CARD, 14);

  s_clock_label = Text(card, "00:00:00", &lv_font_montserrat_20, COL_TEXT);
  lv_obj_set_pos(s_clock_label, 16, 8);

  lv_obj_t *caption = Text(card, "UPTIME SINCE RESET", &lv_font_montserrat_14, COL_MUTED);
  lv_obj_set_pos(caption, 16, 36);

  for (i = 0U; i < 3U; i++)
  {
    lv_obj_t *cell = Card(card, 8 + (int32_t)i * 92, 58, 84, 34, COL_CARD_HI, 10);
    s_metric_label[i] = Text(cell, "--", &lv_font_montserrat_14, COL_TEXT);
    lv_obj_center(s_metric_label[i]);
  }

  /* 5 个入口 */
  for (i = 0U; i < UI_MENU_COUNT; i++)
  {
    lv_obj_t *btn = Plain_Box(s_home);
    lv_obj_set_pos(btn, 16, 152 + (int32_t)i * 60);
    lv_obj_set_size(btn, 288, 56);
    lv_obj_set_style_radius(btn, 14, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(COL_CARD), 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_clickable(btn, true);
    lv_obj_add_event_cb(btn, Menu_Item_Cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
    lv_obj_add_event_cb(btn, Menu_Focus_Cb, LV_EVENT_FOCUSED, NULL);
    lv_obj_add_event_cb(btn, Menu_Defocus_Cb, LV_EVENT_DEFOCUSED, NULL);

    /* 徽章用一个带底色的 label 就够：单个对象比「卡片 + 文字」省一半堆 */
    lv_obj_t *badge = Text(btn, s_menu_badge[i], &lv_font_montserrat_20, COL_TEXT);
    lv_obj_set_style_bg_color(badge, lv_color_hex(COL_ACCENT_D), 0);
    lv_obj_set_style_bg_opa(badge, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(badge, 10, 0);
    lv_obj_set_style_pad_all(badge, 8, 0);
    lv_obj_set_pos(badge, 8, 10);

    lv_obj_t *title = Text(btn, s_menu_title[i], &lv_font_montserrat_20, COL_TEXT);
    lv_obj_set_pos(title, 54, 4);
    lv_obj_t *sub = Text(btn, s_menu_sub[i], &lv_font_montserrat_14, COL_MUTED);
    lv_obj_set_pos(sub, 54, 28);

    s_menu_btn[i] = btn;
  }

  lv_obj_t *hint = Text(s_home, "K1 K2 MOVE   K3 OK", &lv_font_montserrat_14, COL_MUTED);
  lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -8);
}

static void Home_Refresh(void)
{
  const App_Model *model = App_Model_Get();

  if (model->uptime_s != s_last_sec)
  {
    uint32_t sec = model->uptime_s;

    s_last_sec = sec;
    lv_label_set_text_fmt(s_clock_label, "%02lu:%02lu:%02lu",
                          (unsigned long)((sec / 3600U) % 100U),
                          (unsigned long)((sec / 60U) % 60U),
                          (unsigned long)(sec % 60U));
  }

  if (model->seq != s_last_seq)
  {
    int32_t milli = model->temp_milli_c;
    int32_t abs_milli = (milli < 0) ? -milli : milli;

    s_last_seq = model->seq;

    if (model->temp_valid != 0U)
    {
      lv_label_set_text_fmt(s_metric_label[0], "%s%d.%d C", (milli < 0) ? "-" : "",
                            (int)(abs_milli / 1000), (int)((abs_milli % 1000) / 100));
    }
    else
    {
      lv_label_set_text(s_metric_label[0], "-- C");
    }

    lv_label_set_text_fmt(s_metric_label[1], "%lu.%02lu V",
                          (unsigned long)(model->adc_mv / 1000U),
                          (unsigned long)((model->adc_mv % 1000U) / 10U));

    lv_label_set_text_fmt(s_metric_label[2], "%lu.%02lu mA",
                          (unsigned long)(model->ch1_micro_a / 1000U),
                          (unsigned long)((model->ch1_micro_a % 1000U) / 10U));

    lv_obj_set_style_bg_color(s_usb_dot,
                              lv_color_hex((model->usb_ready != 0U) ? COL_ACCENT : COL_CARD_HI), 0);
  }
}

/* ------------------------------------------------------------------ */
/* SENSORS                                                             */
/* ------------------------------------------------------------------ */

static const char *const s_sensor_name[4] = {
  "DS18B20", "ADC1 PC0", "4-20MA 1", "4-20MA 2"
};

static void Sensors_Build(lv_obj_t *scr)
{
  uint8_t i;

  Page_Title(scr, "SENSORS");

  lv_obj_t *card = Card(scr, 16, 50, 288, 210, COL_CARD, 14);

  for (i = 0U; i < 4U; i++)
  {
    lv_obj_t *name = Text(card, s_sensor_name[i], &lv_font_montserrat_14, COL_MUTED);
    lv_obj_set_pos(name, UI_ROW_NAME_X, 18 + (int32_t)i * 52);

    s_sensor_value[i] = Text(card, "--", &lv_font_montserrat_14, COL_TEXT);
    lv_obj_align(s_sensor_value[i], LV_ALIGN_TOP_RIGHT, UI_ROW_VALUE_X, 18 + (int32_t)i * 52);
  }

  s_footer = Text(scr, "", &lv_font_montserrat_14, COL_ACCENT);
  lv_obj_align(s_footer, LV_ALIGN_BOTTOM_MID, 0, -44);

  lv_obj_t *hint = Text(scr, "K3 SAVE SNAPSHOT   K4 BACK", &lv_font_montserrat_14, COL_MUTED);
  lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -18);
}

static void Sensors_Tick(void)
{
  const App_Model *model = App_Model_Get();

  /* 采样器一秒才更新一次，文本跟着 seq 走，不做 10 Hz 无意义重排 */
  if (model->seq != s_sensor_seq)
  {
    int32_t milli = model->temp_milli_c;
    int32_t abs_milli = (milli < 0) ? -milli : milli;

    s_sensor_seq = model->seq;

    if (model->temp_valid != 0U)
    {
      lv_label_set_text_fmt(s_sensor_value[0], "%s%d.%02d C", (milli < 0) ? "-" : "",
                            (int)(abs_milli / 1000), (int)((abs_milli % 1000) / 10));
    }
    else
    {
      lv_label_set_text(s_sensor_value[0], "-- (no sensor)");
    }

    lv_label_set_text_fmt(s_sensor_value[1], "%lu.%02lu V  raw %u",
                          (unsigned long)(model->adc_mv / 1000U),
                          (unsigned long)((model->adc_mv % 1000U) / 10U),
                          (unsigned int)model->adc_raw);
    lv_label_set_text_fmt(s_sensor_value[2], "%lu.%02lu mA",
                          (unsigned long)(model->ch1_micro_a / 1000U),
                          (unsigned long)((model->ch1_micro_a % 1000U) / 10U));
    lv_label_set_text_fmt(s_sensor_value[3], "%lu.%02lu mA",
                          (unsigned long)(model->ch2_micro_a / 1000U),
                          (unsigned long)((model->ch2_micro_a % 1000U) / 10U));
  }

  if (App_Keys_TakePress(APP_KEY_OK) != 0U)
  {
    /* 标定快照：温度 ×16 的原始值 + 两路原始码，正好 8 字节一页 */
    const App_Model *m = App_Model_Get();
    uint8_t payload[8];
    int16_t temp_raw = (int16_t)((m->temp_milli_c * 16) / 1000);
    HAL_StatusTypeDef status;

    payload[0] = (uint8_t)((uint16_t)temp_raw >> 8);
    payload[1] = (uint8_t)((uint16_t)temp_raw & 0xFFU);
    payload[2] = (uint8_t)(m->adc_raw >> 8);
    payload[3] = (uint8_t)(m->adc_raw & 0xFFU);
    payload[4] = (uint8_t)(m->ch1_raw >> 8);
    payload[5] = (uint8_t)(m->ch1_raw & 0xFFU);
    payload[6] = (uint8_t)(m->ch2_raw >> 8);
    payload[7] = (uint8_t)(m->ch2_raw & 0xFFU);

    status = Board_EEPROM_Write(0x40U, payload, sizeof(payload));
    App_Buzzer_Beep(30U);
    Ui_Toast(s_footer, (status == HAL_OK) ? "SNAPSHOT SAVED @0x40" : "EEPROM WRITE FAIL");
  }
}

/* ------------------------------------------------------------------ */
/* STORAGE                                                             */
/* ------------------------------------------------------------------ */

static const char *const s_storage_name[4] = {
  "W25Q32 NOR", "SD CARD", "EEPROM", "NAND"
};

static void Storage_Build(lv_obj_t *scr)
{
  uint8_t i;
  uint32_t nor_id = Board_W25Q_ReadId();
  uint8_t eeprom_probe[4] = {0U};
  HAL_StatusTypeDef eeprom_status;

  Page_Title(scr, "STORAGE");

  lv_obj_t *card = Card(scr, 16, 50, 288, 210, COL_CARD, 14);

  for (i = 0U; i < 4U; i++)
  {
    lv_obj_t *name = Text(card, s_storage_name[i], &lv_font_montserrat_14, COL_MUTED);
    lv_obj_set_pos(name, UI_ROW_NAME_X, 18 + (int32_t)i * 52);

    s_storage_value[i] = Text(card, "--", &lv_font_montserrat_14, COL_TEXT);
    lv_obj_align(s_storage_value[i], LV_ALIGN_TOP_RIGHT, UI_ROW_VALUE_X, 18 + (int32_t)i * 52);
  }

  lv_label_set_text_fmt(s_storage_value[0], "%06lX  4MB", (unsigned long)nor_id);

  eeprom_status = Board_EEPROM_Read(0x00U, eeprom_probe, sizeof(eeprom_probe));
  lv_label_set_text(s_storage_value[2], (eeprom_status == HAL_OK) ? "256B  RW OK" : "NO ACK");

  {
    NAND_IDTypeDef nand_id = {0};

    if (Board_NAND_ReadId(&nand_id) == HAL_OK)
    {
      lv_label_set_text_fmt(s_storage_value[3], "%02X%02X%02X%02X  1GBIT",
                            (unsigned int)nand_id.Maker_Id, (unsigned int)nand_id.Device_Id,
                            (unsigned int)nand_id.Third_Id, (unsigned int)nand_id.Fourth_Id);
    }
    else
    {
      lv_label_set_text(s_storage_value[3], "READ FAIL");
    }
  }

  lv_label_set_text(s_storage_value[1], "PRESS TO SCAN");
  s_storage_phase = 0U;

  s_footer = Text(scr, "", &lv_font_montserrat_14, COL_ACCENT);
  lv_obj_align(s_footer, LV_ALIGN_BOTTOM_MID, 0, -44);

  lv_obj_t *hint = Text(scr, "K3 4KB CRC TEST   K4 BACK", &lv_font_montserrat_14, COL_MUTED);
  lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -18);
}

static uint32_t Crc32_Update(uint32_t crc, const uint8_t *data, uint32_t length)
{
  while (length-- != 0U)
  {
    crc ^= *data++;
    for (uint8_t bit = 0U; bit < 8U; bit++)
    {
      crc = (crc >> 1U) ^ (0xEDB88320U & (uint32_t)(-(int32_t)(crc & 1U)));
    }
  }
  return crc;
}

static void Storage_Tick(void)
{
  const App_Model *model = App_Model_Get();

  (void)model;

  /* 第一拍先把 “SCANNING” 画出来，第二拍才做会阻塞的 SD 初始化 */
  if (s_storage_phase == 0U)
  {
    s_storage_phase = 1U;
    lv_label_set_text(s_storage_value[1], "SCANNING...");
    return;
  }

  if (s_storage_phase == 1U)
  {
    HAL_StatusTypeDef status = HAL_ERROR;

    s_storage_phase = 2U;

    if (Board_SD_IsPresent() == 0U)
    {
      lv_label_set_text(s_storage_value[1], "NO CARD");
    }
    else
    {
      for (uint8_t attempt = 0U; (attempt < 2U) && (status != HAL_OK); attempt++)
      {
        status = Board_SD_Init();
      }
      if (status == HAL_OK)
      {
        const HAL_SD_CardInfoTypeDef *info = Board_SD_GetInfo();
        uint32_t bytes = (uint32_t)info->LogBlockNbr * (uint32_t)info->LogBlockSize;

        lv_label_set_text_fmt(s_storage_value[1], "%lu MB  OK",
                              (unsigned long)(bytes / (1024U * 1024U)));
      }
      else
      {
        lv_label_set_text_fmt(s_storage_value[1], "INIT FAIL 0x%08lX",
                              (unsigned long)Board_SD_LastError());
      }
    }
    return;
  }

  if (App_Keys_TakePress(APP_KEY_OK) != 0U)
  {
    uint8_t chunk[128];
    uint32_t crc = 0xFFFFFFFFU;
    uint32_t start = HAL_GetTick();

    for (uint32_t offset = 0U; offset < 4096U; offset += sizeof(chunk))
    {
      Board_W25Q_Read(offset, chunk, sizeof(chunk));
      crc = Crc32_Update(crc, chunk, sizeof(chunk));
    }
    crc ^= 0xFFFFFFFFU;

    App_Buzzer_Beep(30U);
    lv_label_set_text_fmt(s_footer, "4KB CRC %08lX %lums", (unsigned long)crc,
                          (unsigned long)(HAL_GetTick() - start));
    s_footer_until = HAL_GetTick() + 2500U;
  }
}

/* ------------------------------------------------------------------ */
/* RADIO                                                               */
/* ------------------------------------------------------------------ */

static const char *const s_radio_name[4] = {
  "STATUS", "FREQ / MOD", "TX COUNT", "LAST TX"
};

static void Radio_Build(lv_obj_t *scr)
{
  uint8_t i;
  uint8_t status = Board_LoRa_GetStatus();

  Page_Title(scr, "RADIO");

  lv_obj_t *card = Card(scr, 16, 50, 288, 210, COL_CARD, 14);

  for (i = 0U; i < 4U; i++)
  {
    lv_obj_t *name = Text(card, s_radio_name[i], &lv_font_montserrat_14, COL_MUTED);
    lv_obj_set_pos(name, UI_ROW_NAME_X, 18 + (int32_t)i * 52);

    s_radio_value[i] = Text(card, "--", &lv_font_montserrat_14, COL_TEXT);
    lv_obj_align(s_radio_value[i], LV_ALIGN_TOP_RIGHT, UI_ROW_VALUE_X, 18 + (int32_t)i * 52);
  }

  lv_label_set_text_fmt(s_radio_value[0], "0x%02X  %s", (unsigned int)status,
                        (status == 0x22U) ? "STDBY" : "CHECK");
  lv_label_set_text(s_radio_value[1], "470M SF9 BW125");
  lv_label_set_text_fmt(s_radio_value[2], "%lu PKTS", (unsigned long)s_radio_tx_count);
  lv_label_set_text(s_radio_value[3], "-");

  s_footer = Text(scr, "", &lv_font_montserrat_14, COL_ACCENT);
  lv_obj_align(s_footer, LV_ALIGN_BOTTOM_MID, 0, -44);

  lv_obj_t *hint = Text(scr, "K3 SEND PACKET   K4 BACK", &lv_font_montserrat_14, COL_MUTED);
  lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -18);
}

static void Radio_Tick(void)
{
  if (App_Keys_TakePress(APP_KEY_OK) != 0U)
  {
    static const uint8_t payload[8] = {'S', 'T', 'M', '3', '2', 'L', 'R', '!'};
    Board_LoRaTxResult result = {0U, 0U, 0U};
    uint32_t start = HAL_GetTick();
    uint8_t ok = Board_LoRa_Transmit(payload, (uint8_t)sizeof(payload), -9, &result);
    uint32_t elapsed = HAL_GetTick() - start;

    s_radio_tx_count++;
    lv_label_set_text_fmt(s_radio_value[2], "%lu PKTS", (unsigned long)s_radio_tx_count);

    if (ok != 0U)
    {
      lv_label_set_text_fmt(s_radio_value[3], "OK irq=0x%04X %lums",
                            (unsigned int)result.irq, (unsigned long)elapsed);
      Board_WS2812_SetColor(0U, 24U, 36U);
    }
    else
    {
      lv_label_set_text_fmt(s_radio_value[3], "FAIL irq=0x%04X",
                            (unsigned int)result.irq);
      Board_WS2812_SetColor(40U, 0U, 0U);
    }

    App_Buzzer_Beep((ok != 0U) ? 30U : 120U);
    Ui_Toast(s_footer, (ok != 0U) ? "PACKET SENT" : "TX FAILED");
  }
}

/* ------------------------------------------------------------------ */
/* LIGHT                                                               */
/* ------------------------------------------------------------------ */

static const char *const s_light_mode_name[APP_LED_MODE_COUNT] = {
  "IDLE", "RAINBOW", "BREATH", "SINGLE"
};

static void Light_Build(lv_obj_t *scr)
{
  Page_Title(scr, "LIGHT");

  s_light_swatch = Card(scr, 90, 54, 140, 140, COL_ACCENT_D, 26);

  s_light_mode = Text(scr, "MODE  IDLE", &lv_font_montserrat_20, COL_TEXT);
  lv_obj_align(s_light_mode, LV_ALIGN_TOP_MID, 0, 214);

  s_light_bright = Text(scr, "BRIGHT  24", &lv_font_montserrat_14, COL_MUTED);
  lv_obj_align(s_light_bright, LV_ALIGN_TOP_MID, 0, 248);

  lv_obj_t *hint = Text(scr, "K1 K2 BRIGHT   K3 MODE   K4 BACK",
                        &lv_font_montserrat_14, COL_MUTED);
  lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -18);
}

static void Light_Apply(void)
{
  uint8_t red;
  uint8_t green;
  uint8_t blue;
  uint8_t bright = s_settings.led_bright;
  uint32_t color;

  if (s_settings.led_mode == APP_LED_MODE_RAINBOW)
  {
    s_led_hue = (uint8_t)(s_led_hue + 4U);
    Hsv_To_Rgb(s_led_hue, 200U, bright, &red, &green, &blue);
  }
  else if (s_settings.led_mode == APP_LED_MODE_BREATH)
  {
    uint8_t level;

    s_led_breath = (uint8_t)((s_led_breath + 1U) % 24U);
    level = (s_led_breath < 12U) ? (uint8_t)(s_led_breath * 2U)
                                 : (uint8_t)((24U - s_led_breath) * 2U);
    Hsv_To_Rgb(125U, 200U, (uint8_t)(((uint16_t)bright * level) / 24U), &red, &green, &blue);
  }
  else if (s_settings.led_mode == APP_LED_MODE_SINGLE)
  {
    Hsv_To_Rgb(125U, 200U, bright, &red, &green, &blue);
  }
  else
  {
    /* 待机微光：固定暗青，和开机完成时的状态一致 */
    red = 0U;
    green = 10U;
    blue = 8U;
  }

  Board_WS2812_SetColor(red, green, blue);
  color = ((uint32_t)red << 16) | ((uint32_t)green << 8) | blue;
  lv_obj_set_style_bg_color(s_light_swatch, lv_color_hex(color), 0);
  lv_label_set_text_fmt(s_light_mode, "MODE  %s", s_light_mode_name[s_settings.led_mode]);
  lv_label_set_text_fmt(s_light_bright, "BRIGHT  %u", (unsigned int)s_settings.led_bright);
}

static void Light_Tick(void)
{
  if (App_Keys_TakePress(APP_KEY_PREV) != 0U)
  {
    s_settings.led_bright = (uint8_t)((s_settings.led_bright >= 120U) ? 128U
                                                                     : (s_settings.led_bright + 8U));
    s_settings_dirty = 1U;
    App_Buzzer_Beep(15U);
  }
  if (App_Keys_TakePress(APP_KEY_NEXT) != 0U)
  {
    s_settings.led_bright = (uint8_t)((s_settings.led_bright <= 16U) ? 8U
                                                                    : (s_settings.led_bright - 8U));
    s_settings_dirty = 1U;
    App_Buzzer_Beep(15U);
  }
  if (App_Keys_TakePress(APP_KEY_OK) != 0U)
  {
    s_settings.led_mode = (uint8_t)((s_settings.led_mode + 1U) % APP_LED_MODE_COUNT);
    s_settings_dirty = 1U;
    App_Buzzer_Beep(30U);
  }

  Light_Apply();
}

/* ------------------------------------------------------------------ */
/* SYSTEM                                                              */
/* ------------------------------------------------------------------ */

static const char *const s_sys_name[6] = {
  "UPTIME", "CPU", "FLASH", "LVGL", "PANEL", "USB"
};

static void System_Build(lv_obj_t *scr)
{
  static const char *const key_name[APP_KEY_COUNT] = {"K1", "K2", "K3", "K4"};
  uint8_t i;

  Page_Title(scr, "SYSTEM");

  lv_obj_t *card = Card(scr, 16, 48, 288, 214, COL_CARD, 14);
#if APP_UI_SMOKE_TEST
  Board_UART_Print(&huart1, "[SMOKE]   sys card\r\n");
#endif

  for (i = 0U; i < 6U; i++)
  {
    lv_obj_t *name = Text(card, s_sys_name[i], &lv_font_montserrat_14, COL_MUTED);
    lv_obj_set_pos(name, 14, 12 + (int32_t)i * 34);

    s_sys_value[i] = Text(card, "--", &lv_font_montserrat_14, COL_TEXT);
    lv_obj_align(s_sys_value[i], LV_ALIGN_TOP_RIGHT, -14, 12 + (int32_t)i * 34);
#if APP_UI_SMOKE_TEST
    Board_UART_Printf(&huart1, "[SMOKE]   sys row %u\r\n", (unsigned int)i);
#endif
  }

  lv_obj_t *key_caption = Text(scr, "BUTTON MONITOR", &lv_font_montserrat_14, COL_MUTED);
  lv_obj_set_pos(key_caption, 16, 276);
#if APP_UI_SMOKE_TEST
  Board_UART_Print(&huart1, "[SMOKE]   sys caption\r\n");
#endif

  for (i = 0U; i < APP_KEY_COUNT; i++)
  {
    lv_obj_t *box = Card(scr, 16 + (int32_t)i * 74, 300, 66, 60, COL_CARD_HI, 12);
    lv_obj_t *label = Text(box, key_name[i], &lv_font_montserrat_20, COL_TEXT);
    lv_obj_center(label);
    s_sys_key[i] = box;
#if APP_UI_SMOKE_TEST
    Board_UART_Printf(&huart1, "[SMOKE]   sys key %u\r\n", (unsigned int)i);
#endif
  }

  lv_obj_t *hint = Text(scr, "K4 BACK", &lv_font_montserrat_14, COL_MUTED);
  lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -14);
}

static void System_Tick(void)
{
  const App_Model *model = App_Model_Get();
  static uint32_t last_text_ms;
  uint8_t i;

  /* 文字 500 ms 刷一次，按键格子每拍都刷（跟着手走才跟得上） */
  if ((uint32_t)(HAL_GetTick() - last_text_ms) >= 500U)
  {
    last_text_ms = HAL_GetTick();

    lv_label_set_text_fmt(s_sys_value[0], "%02lu:%02lu:%02lu",
                          (unsigned long)((model->uptime_s / 3600U) % 100U),
                          (unsigned long)((model->uptime_s / 60U) % 60U),
                          (unsigned long)(model->uptime_s % 60U));
    lv_label_set_text(s_sys_value[1], "CORTEX-M3 72MHZ");
    lv_label_set_text(s_sys_value[2], "512KB / 64KB RAM");
    lv_label_set_text_fmt(s_sys_value[3], "%d.%d.%d", LVGL_VERSION_MAJOR,
                          LVGL_VERSION_MINOR, LVGL_VERSION_PATCH);
    lv_label_set_text_fmt(s_sys_value[4], "%s %ux%u", Board_LCD_GetPanelName(),
                          (unsigned int)Board_LCD_GetWidth(),
                          (unsigned int)Board_LCD_GetHeight());
    lv_label_set_text(s_sys_value[5], (model->usb_ready != 0U) ? "CDC READY" : "CDC IDLE");
  }

  for (i = 0U; i < APP_KEY_COUNT; i++)
  {
    lv_obj_set_style_bg_color(s_sys_key[i],
                              lv_color_hex((App_Keys_IsDown(i) != 0U) ? COL_ACCENT : COL_CARD_HI), 0);
  }
}

/* ------------------------------------------------------------------ */
/* 页面注册表                                                          */
/* ------------------------------------------------------------------ */

static lv_obj_t *Page_Build(Page_Id id)
{
  lv_obj_t *scr;

#if APP_UI_SMOKE_TEST
  Board_UART_Printf(&huart1, "[SMOKE] build %u start\r\n", (unsigned int)id);
#endif

  scr = Screen_Create(COL_BG);

  switch (id)
  {
    case PAGE_SENSORS: Sensors_Build(scr); break;
    case PAGE_STORAGE: Storage_Build(scr); break;
    case PAGE_RADIO:   Radio_Build(scr); break;
    case PAGE_LIGHT:   Light_Build(scr); break;
    case PAGE_SYSTEM:  System_Build(scr); break;
    default: break;
  }

#if APP_UI_SMOKE_TEST
  Board_UART_Printf(&huart1, "[SMOKE] build %u done\r\n", (unsigned int)id);
#endif
  return scr;
}

static void Page_Close(Page_Id id)
{
  uint8_t i;

  if (s_page_obj[id] == NULL)
  {
    return;
  }

  lv_obj_delete(s_page_obj[id]);
  s_page_obj[id] = NULL;

#if APP_UI_SMOKE_TEST
  Board_UART_Printf(&huart1, "[SMOKE] close %u done\r\n", (unsigned int)id);
#endif

  if (s_footer != NULL)
  {
    s_footer = NULL;
    s_footer_until = 0U;
  }

  switch (id)
  {
    case PAGE_SENSORS:
      for (i = 0U; i < 4U; i++)
      {
        s_sensor_value[i] = NULL;
      }
      break;
    case PAGE_STORAGE:
      for (i = 0U; i < 4U; i++)
      {
        s_storage_value[i] = NULL;
      }
      break;
    case PAGE_RADIO:
      for (i = 0U; i < 4U; i++)
      {
        s_radio_value[i] = NULL;
      }
      break;
    case PAGE_LIGHT:
      s_light_swatch = NULL;
      s_light_mode = NULL;
      s_light_bright = NULL;
      break;
    case PAGE_SYSTEM:
      for (i = 0U; i < 6U; i++)
      {
        s_sys_value[i] = NULL;
      }
      for (i = 0U; i < APP_KEY_COUNT; i++)
      {
        s_sys_key[i] = NULL;
      }
      break;
    default:
      break;
  }
}

static void Page_Open(Page_Id id)
{
  if (s_page_obj[id] == NULL)
  {
    s_page_obj[id] = Page_Build(id);
  }

  s_page = (uint8_t)id;
  lv_group_remove_all_objs(s_group);
  lv_screen_load(s_page_obj[id]);
  App_Keys_ClearEvents();
}

void App_UI_GoHome(void)
{
  const uint8_t previous = s_page;
  uint8_t i;

  s_page = UI_PAGE_HOME;
  lv_screen_load(s_home);

  /* 不管当前在哪个子页，一次循环全部释放；以后加页不用再改这里 */
  for (i = 0U; i < (uint8_t)PAGE_COUNT; i++)
  {
    Page_Close((Page_Id)i);
  }

  if ((previous == (uint8_t)PAGE_LIGHT) && (s_settings_dirty != 0U))
  {
    App_Settings_Save(&s_settings);
    s_settings_dirty = 0U;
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

/* ------------------------------------------------------------------ */
/* 定时任务                                                            */
/* ------------------------------------------------------------------ */

static void Ui_Tick(lv_timer_t *timer)
{
  (void)timer;

  if ((s_footer != NULL) && (s_footer_until != 0U) &&
      ((int32_t)(HAL_GetTick() - s_footer_until) >= 0))
  {
    lv_label_set_text(s_footer, "");
    s_footer_until = 0U;
  }

  if (s_page == UI_PAGE_HOME)
  {
    Home_Refresh();
    return;
  }

  /* 子页里 K4 统一在这里收口，各页不用自己写返回 */
  if (App_Keys_TakePress(APP_KEY_BACK) != 0U)
  {
    App_UI_GoHome();
    return;
  }

  switch (s_page)
  {
    case PAGE_SENSORS: Sensors_Tick(); break;
    case PAGE_STORAGE: Storage_Tick(); break;
    case PAGE_RADIO:   Radio_Tick(); break;
    case PAGE_LIGHT:   Light_Tick(); break;
    case PAGE_SYSTEM:  System_Tick(); break;
    default: break;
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

  App_Settings_Load(&s_settings);
  Board_Backlight_SetPercent(s_settings.backlight);

  s_group = lv_group_create();
  lv_group_set_wrap(s_group, true);

  lv_indev_t *keypad = lv_indev_create();
  lv_indev_set_type(keypad, LV_INDEV_TYPE_KEYPAD);
  lv_indev_set_read_cb(keypad, Keypad_Read);
  lv_indev_set_group(keypad, s_group);

  Home_Build();
  App_UI_GoHome();

  (void)lv_timer_create(Ui_Tick, 100U, NULL);

  Board_UART_Printf(&huart1, "[APP] dashboard ready (led_mode=%u bright=%u bl=%u%%)\r\n",
                    (unsigned int)s_settings.led_mode, (unsigned int)s_settings.led_bright,
                    (unsigned int)s_settings.backlight);

#if APP_UI_SMOKE_TEST
  {
    lv_mem_monitor_t mon;

    lv_mem_monitor_core(&mon);
    Board_UART_Printf(&huart1, "[SMOKE] home built, heap free=%lu\r\n",
                      (unsigned long)mon.free_size);
  }
  for (uint8_t id = 0U; id < (uint8_t)PAGE_COUNT; id++)
  {
    lv_mem_monitor_t mon;

    s_page_obj[id] = Page_Build((Page_Id)id);
    if (s_page_obj[id] == NULL)
    {
      Board_UART_Printf(&huart1, "[SMOKE] page %u BUILD FAIL\r\n", (unsigned int)id);
      continue;
    }
    lv_obj_update_layout(s_page_obj[id]);
    lv_mem_monitor_core(&mon);
    Board_UART_Printf(&huart1, "[SMOKE] page %u ok, heap free=%lu\r\n",
                      (unsigned int)id, (unsigned long)mon.free_size);
    Page_Close((Page_Id)id);
  }
  Board_UART_Print(&huart1, "[SMOKE] all pages built and freed\r\n");
#endif
}

void App_UI_Process(void)
{
  if ((s_buzzer_off_tick != 0U) && ((int32_t)(HAL_GetTick() - s_buzzer_off_tick) >= 0))
  {
    Board_Buzzer_Set(0U);
    s_buzzer_off_tick = 0U;
  }
}

void App_Buzzer_Beep(uint16_t ms)
{
  Board_Buzzer_Set(1U);
  s_buzzer_off_tick = HAL_GetTick() + (uint32_t)ms;
}
