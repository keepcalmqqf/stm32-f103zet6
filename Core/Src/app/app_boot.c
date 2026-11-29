#include "app_boot.h"

#include "app_keys.h"
#include "board_buzzer.h"
#include "board_lcd.h"
#include "board_uart.h"
#include "board_ws2812.h"
#include "main.h"
#include "lvgl.h"

#include <stddef.h>

/*
 * 开机动画：深色底 -> 芯片图标放大浮现 -> 标题/副标题淡入 -> 进度条填充 -> 进主菜单。
 *
 * 只动叶子对象的 opa / size / width，不对大容器做整层透明度动画：
 * LVGL 对带子对象的容器做 opa<255 时会申请整块图层缓冲（320x400 约 250 KB），
 * 本工程 LVGL 堆只有 28 KB，一帧就会 assert。所以下面所有淡入都是逐对象做。
 */

/* ---- 时间轴（ms） ---- */
#define BOOT_INTRO_MS 700U
#define BOOT_FILL_MS  1900U
#define BOOT_HOLD_MS  320U
#define BOOT_SKIP_MS  400U
#define BOOT_TOTAL_MS (BOOT_INTRO_MS + BOOT_FILL_MS + BOOT_HOLD_MS)

/* ---- 几何 ---- */
#define BOOT_TRACK_W  240
#define BOOT_TRACK_H  8
#define BOOT_HEAD_W   4

/* ---- 配色（与 app_ui.c 保持一致） ---- */
#define COL_BG       0x0B0E14U
#define COL_BG_LOW   0x05070BU
#define COL_CARD     0x141A24U
#define COL_TRACK    0x1A2230U
#define COL_TEXT     0xE9EFF7U
#define COL_MUTED    0x8A94A6U
#define COL_DIM      0x5A6478U
#define COL_ACCENT   0x33D6C0U
#define COL_ACCENT_D 0x1C6F66U
#define COL_RING     0x1E5F58U
#define COL_HEAD     0x9FFFF4U

/* WS2812 动画峰值亮度：3.3 V 直驱 5 V 灯珠，压在 1/10 以内更稳（与界面待机值同量级） */
#define BOOT_LED_PEAK 24U

static lv_obj_t *s_scr;
static lv_obj_t *s_ring;
static lv_obj_t *s_chip;
static lv_obj_t *s_die;
static lv_obj_t *s_pin[4];
static lv_obj_t *s_title;
static lv_obj_t *s_sub;
static lv_obj_t *s_track;
static lv_obj_t *s_fill;
static lv_obj_t *s_head;
static lv_obj_t *s_pct;
static lv_obj_t *s_status;
static lv_obj_t *s_hint;

static uint8_t s_skipped;

/* ------------------------------------------------------------------ */
/* 小工具                                                              */
/* ------------------------------------------------------------------ */

static lv_obj_t *Plain_Box(lv_obj_t *parent)
{
  lv_obj_t *obj = lv_obj_create(parent);

  lv_obj_remove_style_all(obj);
  lv_obj_set_scrollable(obj, false);
  lv_obj_set_style_pad_all(obj, 0, 0);
  lv_obj_set_style_border_width(obj, 0, 0);
  lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, 0);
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

/* ---- 动画执行器 ---- */

static void Anim_Opa(void *obj, int32_t value)
{
  lv_obj_set_style_opa((lv_obj_t *)obj, (lv_opa_t)value, 0);
}

static void Anim_Square(void *obj, int32_t value)
{
  lv_obj_set_size((lv_obj_t *)obj, value, value);
}

static void Fade_In(lv_obj_t *obj, uint32_t delay, uint32_t duration)
{
  lv_anim_t anim;

  lv_obj_set_style_opa(obj, LV_OPA_TRANSP, 0);
  lv_anim_init(&anim);
  lv_anim_set_var(&anim, obj);
  lv_anim_set_exec_cb(&anim, Anim_Opa);
  lv_anim_set_values(&anim, LV_OPA_TRANSP, LV_OPA_COVER);
  lv_anim_set_delay(&anim, delay);
  lv_anim_set_duration(&anim, duration);
  lv_anim_set_path_cb(&anim, lv_anim_path_ease_out);
  (void)lv_anim_start(&anim);
}

static void Grow(lv_obj_t *obj, int32_t from, int32_t to,
                 uint32_t delay, uint32_t duration)
{
  lv_anim_t anim;

  lv_obj_set_size(obj, from, from);
  lv_anim_init(&anim);
  lv_anim_set_var(&anim, obj);
  lv_anim_set_exec_cb(&anim, Anim_Square);
  lv_anim_set_values(&anim, from, to);
  lv_anim_set_delay(&anim, delay);
  lv_anim_set_duration(&anim, duration);
  lv_anim_set_path_cb(&anim, lv_anim_path_ease_out);
  (void)lv_anim_start(&anim);
}

/* ------------------------------------------------------------------ */
/* 建屏                                                                */
/* ------------------------------------------------------------------ */

static void Boot_Build(void)
{
  uint8_t i;

  s_scr = lv_obj_create(NULL);
  lv_obj_remove_style_all(s_scr);
  lv_obj_set_scrollable(s_scr, false);
  lv_obj_set_style_pad_all(s_scr, 0, 0);
  lv_obj_set_style_bg_color(s_scr, lv_color_hex(COL_BG), 0);
  /* 上深下黑的竖向渐变，屏幕黑边不会显得是一块死板的纯色 */
  lv_obj_set_style_bg_grad_color(s_scr, lv_color_hex(COL_BG_LOW), 0);
  lv_obj_set_style_bg_grad_dir(s_scr, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_bg_opa(s_scr, LV_OPA_COVER, 0);
  lv_screen_load(s_scr);

  /* 最外层的一圈暗描边：像晶振/封装的外框 */
  s_ring = Plain_Box(s_scr);
  lv_obj_set_style_radius(s_ring, 46, 0);
  lv_obj_set_style_border_width(s_ring, 1, 0);
  lv_obj_set_style_border_color(s_ring, lv_color_hex(COL_RING), 0);
  lv_obj_set_style_border_opa(s_ring, 150, 0);
  lv_obj_set_size(s_ring, 150, 150);
  lv_obj_align(s_ring, LV_ALIGN_CENTER, 0, -110);

  /* 芯片本体 */
  s_chip = Plain_Box(s_scr);
  lv_obj_set_style_radius(s_chip, 24, 0);
  lv_obj_set_style_bg_color(s_chip, lv_color_hex(COL_CARD), 0);
  lv_obj_set_style_bg_opa(s_chip, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(s_chip, 2, 0);
  lv_obj_set_style_border_color(s_chip, lv_color_hex(COL_ACCENT), 0);
  lv_obj_set_style_border_opa(s_chip, LV_OPA_COVER, 0);
  lv_obj_align(s_chip, LV_ALIGN_CENTER, 0, -110);

  /* 芯片中间的晶圆方块 + F1 丝印 */
  s_die = Plain_Box(s_chip);
  lv_obj_set_style_radius(s_die, 14, 0);
  lv_obj_set_style_bg_color(s_die, lv_color_hex(COL_ACCENT_D), 0);
  lv_obj_set_style_bg_opa(s_die, LV_OPA_COVER, 0);
  lv_obj_center(s_die);

  lv_obj_t *die_text = Text(s_die, "F1", &lv_font_montserrat_20, COL_TEXT);
  lv_obj_center(die_text);

  /* 四个方向的引脚刻线，给外框一点“封装引脚”的暗示 */
  {
    static const int16_t pin_pos[4][2] = {
      {-1, 0}, {1, 0}, {0, -1}, {0, 1}
    };

    for (i = 0U; i < 4U; i++)
    {
      lv_obj_t *pin = Plain_Box(s_scr);

      lv_obj_set_style_bg_color(pin, lv_color_hex(COL_ACCENT_D), 0);
      lv_obj_set_style_bg_opa(pin, LV_OPA_COVER, 0);
      lv_obj_set_style_radius(pin, 1, 0);
      if (pin_pos[i][0] != 0)
      {
        lv_obj_set_size(pin, 14, 2);
      }
      else
      {
        lv_obj_set_size(pin, 2, 14);
      }
      lv_obj_align(pin, LV_ALIGN_CENTER,
                   (int32_t)pin_pos[i][0] * 88,
                   -110 + (int32_t)pin_pos[i][1] * 88);
      s_pin[i] = pin;
    }
  }

  s_title = Text(s_scr, "STM32F103ZET6", &lv_font_montserrat_28, COL_ACCENT);
  lv_obj_set_style_text_letter_space(s_title, 1, 0);
  lv_obj_align(s_title, LV_ALIGN_CENTER, 0, 58);

  s_sub = Text(s_scr, "CORTEX-M3 / 72MHZ / 512K FLASH", &lv_font_montserrat_14, COL_MUTED);
  lv_obj_align(s_sub, LV_ALIGN_CENTER, 0, 98);

  /* 进度条：底槽 + 填充 + 高亮头 */
  s_track = Plain_Box(s_scr);
  lv_obj_set_style_radius(s_track, BOOT_TRACK_H / 2, 0);
  lv_obj_set_style_bg_color(s_track, lv_color_hex(COL_TRACK), 0);
  lv_obj_set_style_bg_opa(s_track, LV_OPA_COVER, 0);
  lv_obj_set_size(s_track, BOOT_TRACK_W, BOOT_TRACK_H);
  lv_obj_align(s_track, LV_ALIGN_CENTER, 0, 130);

  s_fill = Plain_Box(s_track);
  lv_obj_set_style_radius(s_fill, BOOT_TRACK_H / 2, 0);
  lv_obj_set_style_bg_color(s_fill, lv_color_hex(COL_ACCENT), 0);
  lv_obj_set_style_bg_opa(s_fill, LV_OPA_COVER, 0);
  lv_obj_set_pos(s_fill, 0, 0);
  lv_obj_set_size(s_fill, 0, BOOT_TRACK_H);

  s_head = Plain_Box(s_track);
  lv_obj_set_style_radius(s_head, BOOT_HEAD_W / 2, 0);
  lv_obj_set_style_bg_color(s_head, lv_color_hex(COL_HEAD), 0);
  lv_obj_set_style_bg_opa(s_head, LV_OPA_COVER, 0);
  lv_obj_set_size(s_head, BOOT_HEAD_W, BOOT_TRACK_H);
  lv_obj_add_flag(s_head, LV_OBJ_FLAG_HIDDEN);

  s_pct = Text(s_scr, "0%", &lv_font_montserrat_14, COL_MUTED);
  lv_obj_align(s_pct, LV_ALIGN_CENTER, 0, 150);

  s_status = Text(s_scr, "INITIALIZING", &lv_font_montserrat_14, COL_ACCENT);
  lv_obj_align(s_status, LV_ALIGN_CENTER, 0, 176);

  s_hint = Text(s_scr, "PRESS ANY KEY TO SKIP", &lv_font_montserrat_14, COL_DIM);
  lv_obj_align(s_hint, LV_ALIGN_BOTTOM_MID, 0, -18);

  /* 进场：外框先亮，芯片从 62 px 长到 110 px，文字按顺序淡入 */
  Fade_In(s_ring, 0U, 320U);
  Fade_In(s_chip, 40U, 220U);
  Grow(s_chip, 62, 110, 40U, 460U);
  Fade_In(s_die, 200U, 260U);
  Grow(s_die, 30, 52, 180U, 360U);

  Fade_In(s_title, 320U, 340U);
  Fade_In(s_sub, 470U, 300U);
  Fade_In(s_track, 620U, 260U);
  Fade_In(s_fill, 620U, 260U);
  Fade_In(s_head, 620U, 260U);
  Fade_In(s_pct, 620U, 260U);
  Fade_In(s_status, 700U, 260U);
  Fade_In(s_hint, 1500U, 400U);

  for (i = 0U; i < 4U; i++)
  {
    Fade_In(s_pin[i], 120U + (uint32_t)i * 60U, 260U);
  }
}

/* ------------------------------------------------------------------ */
/* 进度与灯效                                                          */
/* ------------------------------------------------------------------ */

static uint8_t Progress_From_Elapsed(uint32_t elapsed)
{
  uint32_t t;
  uint32_t x;
  uint32_t smooth;   /* (3x^2 - 2x^3)，x 归一化到 0..1000 */

  if (elapsed <= BOOT_INTRO_MS)
  {
    return 0U;
  }
  t = elapsed - BOOT_INTRO_MS;
  if (t >= BOOT_FILL_MS)
  {
    return 100U;
  }

  x = (t * 1000U) / BOOT_FILL_MS;
  /* smoothstep: p = 3x² - 2x³，两头慢中间快，看着像真在跑自检 */
  smooth = (3U * x * x * 1000U - 2U * x * x * x) / 10000000U;
  return (uint8_t)smooth;
}

static void Boot_SetProgress(uint8_t pct)
{
  int32_t width = (int32_t)(((uint32_t)BOOT_TRACK_W * pct) / 100U);

  lv_obj_set_width(s_fill, width);
  if (width > BOOT_HEAD_W)
  {
    lv_obj_set_pos(s_head, width - BOOT_HEAD_W, 0);
    lv_obj_remove_flag(s_head, LV_OBJ_FLAG_HIDDEN);
  }
  else
  {
    lv_obj_add_flag(s_head, LV_OBJ_FLAG_HIDDEN);
  }
  lv_label_set_text_fmt(s_pct, "%u%%", (unsigned int)pct);
}

static uint8_t Boot_Stage(uint8_t pct, uint32_t elapsed)
{
  if (elapsed < BOOT_INTRO_MS)
  {
    return 0U;
  }
  if (pct >= 100U)
  {
    return 4U;
  }
  if (pct < 34U)
  {
    return 1U;
  }
  if (pct < 67U)
  {
    return 2U;
  }
  return 3U;
}

static void Boot_SetStatus(uint8_t stage)
{
  static const char *const text[5] = {
    "INITIALIZING", "CLOCK 72MHZ", "FSMC + SRAM OK", "LVGL 9.6 START", "READY"
  };

  lv_label_set_text(s_status, text[(stage < 5U) ? stage : 4U]);
}

static void Boot_SetLed(uint8_t brightness)
{
  /* 主色 COL_ACCENT 按亮度缩放 */
  uint8_t red = (uint8_t)((0x33U * brightness) / 255U);
  uint8_t green = (uint8_t)((0xD6U * brightness) / 255U);
  uint8_t blue = (uint8_t)((0xC0U * brightness) / 255U);

  Board_WS2812_SetColor(red, green, blue);
}

/* ------------------------------------------------------------------ */
/* 对外接口                                                            */
/* ------------------------------------------------------------------ */

void App_Boot_Start(void)
{
  s_skipped = 0U;
  Board_WS2812_SetColor(0U, 0U, 0U);
  Boot_Build();
  Board_UART_Print(&huart1, "[BOOT] splash start (any key to skip)\r\n");
}

void App_Boot_Run(void)
{
  const uint32_t start = HAL_GetTick();
  uint32_t last_led = 0U;
  uint8_t last_pct = 0xFFU;
  uint8_t last_stage = 0xFFU;

  for (;;)
  {
    const uint32_t elapsed = (uint32_t)(HAL_GetTick() - start);
    const uint8_t pct = Progress_From_Elapsed(elapsed);
    const uint8_t stage = Boot_Stage(pct, elapsed);

    App_Keys_Poll();

    if (pct != last_pct)
    {
      Boot_SetProgress(pct);
      last_pct = pct;
    }

    /* 状态文字只在跨阶段时改，避免每帧重排整行文本 */
    if (stage != last_stage)
    {
      Boot_SetStatus(stage);
      last_stage = stage;
    }

    /* WS2812 40 ms 更新一次就够了，写入 24 bit 也要占 0.7 ms */
    if ((uint32_t)(HAL_GetTick() - last_led) >= 40U)
    {
      last_led = HAL_GetTick();
      Boot_SetLed((uint8_t)(((uint32_t)pct * BOOT_LED_PEAK) / 100U));
    }

    (void)lv_timer_handler();

    if (elapsed >= BOOT_SKIP_MS)
    {
      uint8_t key = 0U;

      if (App_Keys_TakeAnyPress(&key) != 0U)
      {
        s_skipped = 1U;
        Boot_SetProgress(100U);
        Board_UART_Printf(&huart1, "[BOOT] splash skipped by K%u at %lums\r\n",
                          (unsigned int)(key + 1U), (unsigned long)elapsed);
        break;
      }
    }

    if (elapsed >= BOOT_TOTAL_MS)
    {
      break;
    }

    HAL_Delay(5U);
  }

  /* 收尾：进度拉满、短鸣一声、灯亮一档，然后交给 App_UI_Init */
  Boot_SetProgress(100U);
  Boot_SetStatus(4U);
  Board_WS2812_SetColor(0U, 28U, 24U);
  Board_Buzzer_Set(1U);
  HAL_Delay(30U);
  Board_Buzzer_Set(0U);

  if (s_skipped == 0U)
  {
    Board_UART_Printf(&huart1, "[BOOT] splash done %lums\r\n",
                      (unsigned long)(HAL_GetTick() - start));
  }
}

void App_Boot_Close(void)
{
  if (s_scr == NULL)
  {
    return;
  }

  /* 调用方已经 lv_screen_load 过主菜单，这里删的屏不在前台 */
  lv_obj_delete(s_scr);
  s_scr = NULL;
  s_ring = NULL;
  s_chip = NULL;
  s_die = NULL;
  s_title = NULL;
  s_sub = NULL;
  s_track = NULL;
  s_fill = NULL;
  s_head = NULL;
  s_pct = NULL;
  s_status = NULL;
  s_hint = NULL;

  for (uint8_t i = 0U; i < 4U; i++)
  {
    s_pin[i] = NULL;
  }
}

uint8_t App_Boot_WasSkipped(void)
{
  return s_skipped;
}
