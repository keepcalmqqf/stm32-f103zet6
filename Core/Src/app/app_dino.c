#include "app_dino.h"
#include "app_keys.h"
#include "app_ui.h"
#include "board_eeprom.h"
#include "board_uart.h"
#include "main.h"
#include "lvgl.h"

#include <stddef.h>

/*
 * Dino Run —— 屏幕不能触摸，所以这里只有一个操作：任意键起跳，K4 退出。
 *
 * 画面 320x480 竖屏，全部用最朴素的矩形拼像素风：
 *   恐龙 7 块、仙人掌每个 5 块、地面杂物 5 块、云 2 组。
 * 每帧只移动变化的那几块，LVGL 的脏矩形会把重绘面积压到很小，
 * 72 MHz 的 F103 也能跑到 40 fps。
 */

#define DINO_TICK_MS      25U
#define DINO_SCREEN_W     320
#define DINO_SCREEN_H     480
#define DINO_GROUND_Y     392
#define DINO_START_X      30
#define DINO_SPRITE_W     26
#define DINO_SPRITE_H     38
#define DINO_TOP_Y        (DINO_GROUND_Y - DINO_SPRITE_H)

#define DINO_GRAVITY      1500.0f  /* px/s^2 */
#define DINO_JUMP_VY      (-520.0f) /* 起跳速度，跳高约 90 px，滞空约 0.69 s */
#define DINO_SPEED_START  170.0f   /* px/s */
#define DINO_SPEED_MAX    420.0f
#define DINO_SPEED_GAIN   0.028f   /* 每前进 1 px 增加多少 px/s */
#define DINO_SCORE_PER_PX 12.0f
#define DINO_NIGHT_SCORE  250      /* 每 250 分切换一次昼夜 */
#define DINO_EXIT_HOLD_MS 600U     /* 游戏中长按 K4 才退出，防止误触 */

#define DINO_CACTUS_MAX   3U
#define DINO_CLOUD_MAX    2U
#define DINO_PEBBLE_MAX   5U
#define DINO_PART_MAX     48U
#define DINO_LABEL_MAX    8U

/* 最高分存 24C02 的 0x08 页（8 字节一页，正好一次写满）*/
#define DINO_HI_ADDR      0x08U
#define DINO_HI_MAGIC0    'D'
#define DINO_HI_MAGIC1    'N'
#define DINO_HI_MAGIC2    'O'
#define DINO_HI_MAGIC3    '1'

#define COL_PAPER         0xF7F4ECU
#define COL_INK           0x4A4A4AU
#define COL_CLOUD         0xCFCABDU
#define COL_PAPER_NIGHT   0x12151BU
#define COL_INK_NIGHT     0xE7E4DAU
#define COL_CLOUD_NIGHT   0x39404DU

typedef enum
{
  PART_INK = 0,
  PART_PAPER,
  PART_CLOUD
} Part_Role;

typedef enum
{
  DINO_IDLE = 0,
  DINO_RUN,
  DINO_DEAD
} Dino_State;

typedef struct
{
  lv_obj_t *obj;
  uint8_t role;
} Dino_Item;

static lv_obj_t *s_screen;
static lv_obj_t *s_card;
static lv_obj_t *s_dino;
static lv_obj_t *s_leg1;
static lv_obj_t *s_leg2;
static lv_obj_t *s_hi_label;
static lv_obj_t *s_score_label;
static lv_obj_t *s_hint_label;
static lv_obj_t *s_overlay;
static lv_obj_t *s_over_score;
static lv_obj_t *s_over_hi;

static lv_obj_t *s_cactus[DINO_CACTUS_MAX];
static uint8_t s_cactus_h[DINO_CACTUS_MAX];
static float s_cactus_x[DINO_CACTUS_MAX];
static uint8_t s_cactus_on[DINO_CACTUS_MAX];

static lv_obj_t *s_cloud[DINO_CLOUD_MAX];
static float s_cloud_x[DINO_CLOUD_MAX];
static const int32_t s_cloud_y[DINO_CLOUD_MAX] = {72, 146};

static lv_obj_t *s_pebble[DINO_PEBBLE_MAX];
static float s_pebble_x[DINO_PEBBLE_MAX];

static Dino_Item s_parts[DINO_PART_MAX];
static uint8_t s_part_count;
static Dino_Item s_labels[DINO_LABEL_MAX];
static uint8_t s_label_count;

static lv_timer_t *s_timer;
static uint32_t s_last_tick;
static uint32_t s_leg_tick;

static float s_dino_y;
static float s_vy;
static float s_speed;
static float s_distance;
static float s_spawn_left;
static int32_t s_score;
static int32_t s_hi;
static int32_t s_shown_score;
static uint8_t s_on_ground;
static uint8_t s_state;
static uint8_t s_night;
static uint8_t s_run_phase;
static uint8_t s_exit_request;

/* ------------------------------------------------------------------ */
/* 调色板                                                              */
/* ------------------------------------------------------------------ */

static lv_color_t Role_Color(uint8_t role)
{
  if (role == PART_PAPER)
  {
    return lv_color_hex(s_night != 0U ? COL_PAPER_NIGHT : COL_PAPER);
  }
  if (role == PART_CLOUD)
  {
    return lv_color_hex(s_night != 0U ? COL_CLOUD_NIGHT : COL_CLOUD);
  }
  return lv_color_hex(s_night != 0U ? COL_INK_NIGHT : COL_INK);
}

static void Pal_Apply(void)
{
  uint8_t i;

  if (s_screen != NULL)
  {
    lv_obj_set_style_bg_color(s_screen, Role_Color(PART_PAPER), 0);
  }

  for (i = 0U; i < s_part_count; i++)
  {
    if (s_parts[i].obj != NULL)
    {
      lv_obj_set_style_bg_color(s_parts[i].obj, Role_Color(s_parts[i].role), 0);
    }
  }

  for (i = 0U; i < s_label_count; i++)
  {
    if (s_labels[i].obj != NULL)
    {
      lv_obj_set_style_text_color(s_labels[i].obj, Role_Color(s_labels[i].role), 0);
    }
  }

  if (s_card != NULL)
  {
    lv_obj_set_style_bg_color(s_card, Role_Color(PART_PAPER), 0);
    lv_obj_set_style_border_color(s_card, Role_Color(PART_INK), 0);
  }
}

/* ------------------------------------------------------------------ */
/* 建模小工具                                                          */
/* ------------------------------------------------------------------ */

static lv_obj_t *Box_Create(lv_obj_t *parent, int32_t x, int32_t y,
                            int32_t w, int32_t h, uint8_t role)
{
  lv_obj_t *obj = lv_obj_create(parent);

  lv_obj_remove_style_all(obj);
  lv_obj_set_scrollable(obj, false);
  lv_obj_set_pos(obj, x, y);
  lv_obj_set_size(obj, w, h);
  lv_obj_set_style_pad_all(obj, 0, 0);
  lv_obj_set_style_radius(obj, 0, 0);
  lv_obj_set_style_border_width(obj, 0, 0);
  lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(obj, Role_Color(role), 0);

  if (s_part_count < DINO_PART_MAX)
  {
    s_parts[s_part_count].obj = obj;
    s_parts[s_part_count].role = role;
    s_part_count++;
  }
  return obj;
}

/* 透明容器：把一组方块聚成一个精灵，整体移动只要一次 set_pos */
static lv_obj_t *Holder_Create(lv_obj_t *parent, int32_t x, int32_t y,
                               int32_t w, int32_t h)
{
  lv_obj_t *obj = lv_obj_create(parent);

  lv_obj_remove_style_all(obj);
  lv_obj_set_scrollable(obj, false);
  lv_obj_set_pos(obj, x, y);
  lv_obj_set_size(obj, w, h);
  lv_obj_set_style_pad_all(obj, 0, 0);
  lv_obj_set_style_radius(obj, 0, 0);
  lv_obj_set_style_border_width(obj, 0, 0);
  lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, 0);
  return obj;
}

static lv_obj_t *Ink_Label(lv_obj_t *parent, const lv_font_t *font, uint8_t role)
{
  lv_obj_t *label = lv_label_create(parent);

  lv_obj_remove_style_all(label);
  lv_obj_set_style_text_font(label, font, 0);
  lv_obj_set_style_text_color(label, Role_Color(role), 0);

  if (s_label_count < DINO_LABEL_MAX)
  {
    s_labels[s_label_count].obj = label;
    s_labels[s_label_count].role = role;
    s_label_count++;
  }
  return label;
}

static void Cactus_Build(lv_obj_t *parent, uint8_t height)
{
  int32_t arm_left_y = (int32_t)((int32_t)height * 3 / 10);
  int32_t arm_right_y = (int32_t)((int32_t)height * 2 / 10) + 3;

  (void)Box_Create(parent, 9, 0, 8, (int32_t)height, PART_INK);       /* 主干 */
  (void)Box_Create(parent, 0, arm_left_y, 9, 6, PART_INK);            /* 左横枝 */
  (void)Box_Create(parent, 0, arm_left_y - 8, 6, 10, PART_INK);       /* 左竖枝 */
  (void)Box_Create(parent, 17, arm_right_y, 9, 6, PART_INK);          /* 右横枝 */
  (void)Box_Create(parent, 21, arm_right_y - 8, 5, 10, PART_INK);     /* 右竖枝 */
}

static void Dino_Build_Sprite(void)
{
  s_dino = Holder_Create(s_screen, DINO_START_X, DINO_TOP_Y, DINO_SPRITE_W, DINO_SPRITE_H);

  (void)Box_Create(s_dino, 0, 16, 8, 6, PART_INK);    /* 尾巴 */
  (void)Box_Create(s_dino, 4, 10, 16, 16, PART_INK);  /* 身体 */
  (void)Box_Create(s_dino, 10, 0, 14, 12, PART_INK);  /* 头 */
  (void)Box_Create(s_dino, 18, 8, 8, 6, PART_INK);    /* 吻部 */
  (void)Box_Create(s_dino, 18, 4, 3, 3, PART_PAPER);  /* 眼睛 */
  (void)Box_Create(s_dino, 4, 21, 5, 4, PART_INK);    /* 前爪 */
  s_leg1 = Box_Create(s_dino, 6, 26, 5, 12, PART_INK);
  s_leg2 = Box_Create(s_dino, 14, 26, 5, 12, PART_INK);
}

static void Dino_Build(void)
{
  uint8_t i;
  static const uint8_t cactus_height[DINO_CACTUS_MAX] = {34U, 42U, 30U};

  s_part_count = 0U;
  s_label_count = 0U;

  s_screen = lv_obj_create(NULL);
  lv_obj_remove_style_all(s_screen);
  lv_obj_set_scrollable(s_screen, false);
  lv_obj_set_style_pad_all(s_screen, 0, 0);
  lv_obj_set_style_bg_opa(s_screen, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(s_screen, Role_Color(PART_PAPER), 0);

  /* 地面：一条 2 px 的线，加几颗随速度滚动的小石子，用来体现“在跑” */
  (void)Box_Create(s_screen, 0, DINO_GROUND_Y, DINO_SCREEN_W, 2, PART_INK);
  for (i = 0U; i < DINO_PEBBLE_MAX; i++)
  {
    s_pebble_x[i] = 6.0f + (float)i * 62.0f;
    s_pebble[i] = Box_Create(s_screen, (int32_t)s_pebble_x[i], DINO_GROUND_Y + 6,
                             4, 2, PART_INK);
  }


  /* 云 */
  for (i = 0U; i < DINO_CLOUD_MAX; i++)
  {
    lv_obj_t *cloud = Holder_Create(s_screen, 0, s_cloud_y[i], 34, 12);
    (void)Box_Create(cloud, 0, 4, 26, 8, PART_CLOUD);
    (void)Box_Create(cloud, 9, 0, 16, 9, PART_CLOUD);
    s_cloud[i] = cloud;
    s_cloud_x[i] = 50.0f + (float)i * 150.0f;
    lv_obj_set_x(cloud, (int32_t)s_cloud_x[i]);
  }


  /* 仙人掌：三种高度，随机挑一个搬出来用 */
  for (i = 0U; i < DINO_CACTUS_MAX; i++)
  {
    s_cactus_h[i] = cactus_height[i];
    s_cactus[i] = Holder_Create(s_screen, -100, DINO_GROUND_Y - (int32_t)cactus_height[i],
                                26, (int32_t)cactus_height[i]);
    Cactus_Build(s_cactus[i], cactus_height[i]);
    lv_obj_set_hidden(s_cactus[i], true);
    s_cactus_on[i] = 0U;
    s_cactus_x[i] = -100.0f;
  }


  Dino_Build_Sprite();


  /* 顶部计分 */
  s_hi_label = Ink_Label(s_screen, &lv_font_montserrat_14, PART_INK);
  lv_obj_align(s_hi_label, LV_ALIGN_TOP_LEFT, 12, 12);
  s_score_label = Ink_Label(s_screen, &lv_font_montserrat_20, PART_INK);
  lv_obj_align(s_score_label, LV_ALIGN_TOP_RIGHT, -12, 8);

  /* 底部提示 */
  s_hint_label = Ink_Label(s_screen, &lv_font_montserrat_14, PART_CLOUD);
  lv_label_set_text(s_hint_label, "K1-K3 JUMP   HOLD K4 EXIT");
  lv_obj_align(s_hint_label, LV_ALIGN_BOTTOM_MID, 0, -14);


  /* 结束面板：整屏透明遮罩 + 中间一张卡片 */
  s_overlay = Holder_Create(s_screen, 0, 0, DINO_SCREEN_W, DINO_SCREEN_H);
  lv_obj_set_hidden(s_overlay, true);

  s_card = lv_obj_create(s_overlay);
  lv_obj_remove_style_all(s_card);
  lv_obj_set_scrollable(s_card, false);
  lv_obj_set_size(s_card, 236, 176);
  lv_obj_align(s_card, LV_ALIGN_CENTER, 0, 0);
  lv_obj_set_style_pad_all(s_card, 0, 0);
  lv_obj_set_style_radius(s_card, 16, 0);
  lv_obj_set_style_bg_opa(s_card, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(s_card, Role_Color(PART_PAPER), 0);
  lv_obj_set_style_border_width(s_card, 2, 0);
  lv_obj_set_style_border_color(s_card, Role_Color(PART_INK), 0);

  lv_obj_t *title = Ink_Label(s_card, &lv_font_montserrat_20, PART_INK);
  lv_label_set_text(title, "GAME OVER");
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 18);

  s_over_score = Ink_Label(s_card, &lv_font_montserrat_14, PART_INK);
  lv_obj_align(s_over_score, LV_ALIGN_TOP_MID, 0, 62);

  s_over_hi = Ink_Label(s_card, &lv_font_montserrat_14, PART_INK);
  lv_obj_align(s_over_hi, LV_ALIGN_TOP_MID, 0, 88);

  lv_obj_t *hint = Ink_Label(s_card, &lv_font_montserrat_14, PART_CLOUD);
  lv_label_set_text(hint, "K1-K3 RETRY");
  lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 126);

  lv_obj_t *hint2 = Ink_Label(s_card, &lv_font_montserrat_14, PART_CLOUD);
  lv_label_set_text(hint2, "K4 MENU");
  lv_obj_align(hint2, LV_ALIGN_TOP_MID, 0, 148);
}

/* ------------------------------------------------------------------ */
/* 最高分（EEPROM）                                                    */
/* ------------------------------------------------------------------ */

static void Hi_Load(void)
{
  uint8_t buf[8];

  s_hi = 0;
  if (Board_EEPROM_Read(DINO_HI_ADDR, buf, (uint16_t)sizeof(buf)) != HAL_OK)
  {
    return;
  }
  if ((buf[0] != DINO_HI_MAGIC0) || (buf[1] != DINO_HI_MAGIC1) ||
      (buf[2] != DINO_HI_MAGIC2) || (buf[3] != DINO_HI_MAGIC3))
  {
    return;
  }
  if ((buf[6] != (uint8_t)(~buf[4])) || (buf[7] != (uint8_t)(~buf[5])))
  {
    return;
  }
  s_hi = (int32_t)((uint16_t)buf[5] << 8 | (uint16_t)buf[4]);
}

static void Hi_Save(void)
{
  uint8_t buf[8];

  buf[0] = DINO_HI_MAGIC0;
  buf[1] = DINO_HI_MAGIC1;
  buf[2] = DINO_HI_MAGIC2;
  buf[3] = DINO_HI_MAGIC3;
  buf[4] = (uint8_t)(s_hi & 0xFF);
  buf[5] = (uint8_t)((s_hi >> 8) & 0xFF);
  buf[6] = (uint8_t)(~buf[4]);
  buf[7] = (uint8_t)(~buf[5]);
  (void)Board_EEPROM_Write(DINO_HI_ADDR, buf, (uint16_t)sizeof(buf));
}

/* ------------------------------------------------------------------ */
/* 状态                                                                */
/* ------------------------------------------------------------------ */

static void Hud_Update(void)
{
  lv_label_set_text_fmt(s_hi_label, "HI %05d", (int)s_hi);
  lv_label_set_text_fmt(s_score_label, "%05d", (int)s_score);
  s_shown_score = s_score;
}

static void Dino_Pose_Run(uint8_t phase)
{
  if (phase != 0U)
  {
    lv_obj_set_y(s_leg1, 26);
    lv_obj_set_height(s_leg1, 8);
    lv_obj_set_y(s_leg2, 26);
    lv_obj_set_height(s_leg2, 12);
  }
  else
  {
    lv_obj_set_y(s_leg1, 26);
    lv_obj_set_height(s_leg1, 12);
    lv_obj_set_y(s_leg2, 26);
    lv_obj_set_height(s_leg2, 8);
  }
}

static void Dino_Pose_Air(void)
{
  lv_obj_set_y(s_leg1, 26);
  lv_obj_set_height(s_leg1, 8);
  lv_obj_set_y(s_leg2, 26);
  lv_obj_set_height(s_leg2, 8);
}

static void Dino_Reset(void)
{
  uint8_t i;

  s_score = 0;
  s_shown_score = -1;
  s_distance = 0.0f;
  s_speed = DINO_SPEED_START;
  s_dino_y = (float)DINO_TOP_Y;
  s_vy = 0.0f;
  s_on_ground = 1U;
  s_state = DINO_RUN;
  s_run_phase = 0U;
  s_spawn_left = 640.0f;
  s_last_tick = lv_tick_get();
  s_leg_tick = s_last_tick;

  if (s_night != 0U)
  {
    s_night = 0U;
    Pal_Apply();
  }

  lv_obj_set_pos(s_dino, DINO_START_X, DINO_TOP_Y);
  Dino_Pose_Run(0U);

  for (i = 0U; i < DINO_CACTUS_MAX; i++)
  {
    s_cactus_on[i] = 0U;
    s_cactus_x[i] = -100.0f;
    lv_obj_set_hidden(s_cactus[i], true);
  }

  for (i = 0U; i < DINO_PEBBLE_MAX; i++)
  {
    s_pebble_x[i] = 6.0f + (float)i * 62.0f;
    lv_obj_set_pos(s_pebble[i], (int32_t)s_pebble_x[i], DINO_GROUND_Y + 6);
  }

  for (i = 0U; i < DINO_CLOUD_MAX; i++)
  {
    s_cloud_x[i] = 50.0f + (float)i * 150.0f;
    lv_obj_set_pos(s_cloud[i], (int32_t)s_cloud_x[i], s_cloud_y[i]);
  }

  lv_obj_set_hidden(s_overlay, true);

  Hud_Update();
  App_Keys_ClearEvents();
}

static void Dino_Crash(void)
{
  s_state = DINO_DEAD;

  App_Buzzer_Beep(220U);

  if (s_score > s_hi)
  {
    s_hi = s_score;
    Hi_Save();
  }

  lv_label_set_text_fmt(s_over_score, "SCORE  %05d", (int)s_score);
  lv_label_set_text_fmt(s_over_hi, "BEST   %05d", (int)s_hi);
  lv_obj_set_hidden(s_overlay, false);

  Hud_Update();
  Board_UART_Printf(&huart1, "DINO crash score=%ld hi=%ld\r\n",
                    (long)s_score, (long)s_hi);
}

static void Cactus_Spawn(void)
{
  uint8_t i;
  uint8_t picked = DINO_CACTUS_MAX;

  /* 随便挑一个当前没用的槽位 */
  for (i = 0U; i < DINO_CACTUS_MAX; i++)
  {
    if (s_cactus_on[i] == 0U)
    {
      picked = i;
      if (lv_rand(0U, 1U) == 0U)
      {
        break;
      }
    }
  }
  if (picked >= DINO_CACTUS_MAX)
  {
    return;
  }

  s_cactus_x[picked] = (float)DINO_SCREEN_W + 10.0f;
  s_cactus_on[picked] = 1U;
  lv_obj_set_pos(s_cactus[picked], (int32_t)s_cactus_x[picked],
                 DINO_GROUND_Y - (int32_t)s_cactus_h[picked]);
  lv_obj_set_hidden(s_cactus[picked], false);
}

static uint8_t Dino_Hit(void)
{
  uint8_t i;
  /* 判定盒比图形小一圈，按键操作手感更宽容 */
  int32_t dx1 = DINO_START_X + 6;
  int32_t dx2 = DINO_START_X + DINO_SPRITE_W - 3;
  int32_t dy1 = (int32_t)s_dino_y + 8;
  int32_t dy2 = (int32_t)s_dino_y + DINO_SPRITE_H;

  for (i = 0U; i < DINO_CACTUS_MAX; i++)
  {
    int32_t cx1;
    int32_t cy1;

    if (s_cactus_on[i] == 0U)
    {
      continue;
    }

    cx1 = (int32_t)s_cactus_x[i] + 4;
    cy1 = DINO_GROUND_Y - (int32_t)s_cactus_h[i] + 2;

    if ((dx1 < (cx1 + 18)) && (dx2 > cx1) && (dy1 < DINO_GROUND_Y) && (dy2 > cy1))
    {
      return 1U;
    }
  }
  return 0U;
}

static void Dino_Tick(lv_timer_t *timer)
{
  uint32_t now = lv_tick_get();
  uint32_t elapsed = lv_tick_elaps(s_last_tick);
  float dt;
  uint8_t key;
  uint8_t i;

  (void)timer;

  /* 已经请求退出了，等上层把页面关掉，别再动任何东西 */
  if (s_exit_request != 0U)
  {
    return;
  }

  s_last_tick = now;
  if (elapsed > 100U)
  {
    elapsed = 100U;
  }
  dt = (float)elapsed / 1000.0f;

  /* ---- 按键：任何键起跳；K4 在结束面板上直接回菜单，游戏中要长按 ---- */
  while (App_Keys_TakeAnyPress(&key) != 0U)
  {
    if (key == (uint8_t)APP_KEY_BACK)
    {
      if (s_state == DINO_DEAD)
      {
        s_exit_request = 1U;
        return;
      }
      continue;
    }
    if (s_state == DINO_DEAD)
    {
      Dino_Reset();
      return;
    }
    if (s_on_ground != 0U)
    {
      s_vy = DINO_JUMP_VY;
      s_on_ground = 0U;
      Dino_Pose_Air();
    }
  }

  if (App_Keys_HoldMs((uint8_t)APP_KEY_BACK) >= DINO_EXIT_HOLD_MS)
  {
    s_exit_request = 1U;
    return;
  }

  if (s_state != DINO_RUN)
  {
    return;
  }

  /* ---- 速度、里程、分数 ---- */
  s_speed = DINO_SPEED_START + (s_distance * DINO_SPEED_GAIN);
  if (s_speed > DINO_SPEED_MAX)
  {
    s_speed = DINO_SPEED_MAX;
  }
  s_distance += s_speed * dt;
  s_score = (int32_t)(s_distance / DINO_SCORE_PER_PX);

  /* ---- 跳跃 ---- */
  if (s_on_ground == 0U)
  {
    s_vy += DINO_GRAVITY * dt;
    s_dino_y += s_vy * dt;
    if (s_dino_y >= (float)DINO_TOP_Y)
    {
      s_dino_y = (float)DINO_TOP_Y;
      s_vy = 0.0f;
      s_on_ground = 1U;
      Dino_Pose_Run(s_run_phase);
    }
    lv_obj_set_y(s_dino, (int32_t)s_dino_y);
  }

  /* ---- 跑步动画 ---- */
  if ((s_on_ground != 0U) && (lv_tick_elaps(s_leg_tick) >= 90U))
  {
    s_leg_tick = now;
    s_run_phase = (uint8_t)(s_run_phase ^ 1U);
    Dino_Pose_Run(s_run_phase);
  }

  /* ---- 地面石子 ---- */
  for (i = 0U; i < DINO_PEBBLE_MAX; i++)
  {
    s_pebble_x[i] -= s_speed * dt;
    if (s_pebble_x[i] < -6.0f)
    {
      s_pebble_x[i] = (float)DINO_SCREEN_W + (float)lv_rand(0U, 70U);
    }
    lv_obj_set_x(s_pebble[i], (int32_t)s_pebble_x[i]);
  }

  /* ---- 云（慢速飘）---- */
  for (i = 0U; i < DINO_CLOUD_MAX; i++)
  {
    s_cloud_x[i] -= s_speed * 0.28f * dt;
    if (s_cloud_x[i] < -40.0f)
    {
      s_cloud_x[i] = (float)DINO_SCREEN_W + (float)lv_rand(0U, 80U);
    }
    lv_obj_set_x(s_cloud[i], (int32_t)s_cloud_x[i]);
  }

  /* ---- 仙人掌生成与移动 ---- */
  s_spawn_left -= s_speed * dt;
  if (s_spawn_left <= 0.0f)
  {
    Cactus_Spawn();
    /* 间隔 0.9~1.7 s 的路程：够起跳，又不至于等太久 */
    s_spawn_left = s_speed * (0.90f + ((float)lv_rand(0U, 100U) / 100.0f) * 0.80f);
  }

  for (i = 0U; i < DINO_CACTUS_MAX; i++)
  {
    if (s_cactus_on[i] == 0U)
    {
      continue;
    }
    s_cactus_x[i] -= s_speed * dt;
    if (s_cactus_x[i] < -40.0f)
    {
      s_cactus_on[i] = 0U;
      lv_obj_set_hidden(s_cactus[i], true);
      continue;
    }
    lv_obj_set_x(s_cactus[i], (int32_t)s_cactus_x[i]);
  }

  /* ---- 白天/黑天 ---- */
  {
    uint8_t night = (uint8_t)(((s_score / DINO_NIGHT_SCORE) & 1) != 0);
    if (night != s_night)
    {
      s_night = night;
      Pal_Apply();
    }
  }

  /* ---- 计分与碰撞 ---- */
  if (s_score != s_shown_score)
  {
    Hud_Update();
  }

  if (Dino_Hit() != 0U)
  {
    Dino_Crash();
  }
}

/* ------------------------------------------------------------------ */
/* 对外接口                                                            */
/* ------------------------------------------------------------------ */

void App_Dino_Open(void)
{
  s_exit_request = 0U;
  s_night = 0U;

  Dino_Build();
  Hi_Load();
  Dino_Reset();
  lv_screen_load(s_screen);

  lv_rand_set_seed(HAL_GetTick() | 1U);
  s_timer = lv_timer_create(Dino_Tick, DINO_TICK_MS, NULL);

  Board_UART_Printf(&huart1, "DINO start hi=%ld\r\n", (long)s_hi);
}

void App_Dino_Close(void)
{
  if (s_timer != NULL)
  {
    lv_timer_delete(s_timer);
    s_timer = NULL;
  }
  if (s_screen != NULL)
  {
    lv_obj_delete(s_screen);
    s_screen = NULL;
  }

  s_card = NULL;
  s_dino = NULL;
  s_overlay = NULL;
  s_hi_label = NULL;
  s_score_label = NULL;
  s_part_count = 0U;
  s_label_count = 0U;
  s_state = DINO_IDLE;
}

uint8_t App_Dino_TakeExitRequest(void)
{
  if (s_exit_request != 0U)
  {
    s_exit_request = 0U;
    return 1U;
  }
  return 0U;
}
