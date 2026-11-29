#include "board_lvgl.h"
#include "board_lcd.h"
#include "board_touch.h"
#include "lvgl.h"

/* 单缓冲、按行条带刷新。
 * 缓冲按"最宽 320 像素 × 20 行"静态分配 = 12.8 KB；原来按 800 宽预留 19.2 KB，
 * 实际只用 7.7 KB，白扔了 11.5 KB SRAM。面板更宽时下面会按上限自动减行数。*/
#define LVGL_DRAW_BUF_MAX_WIDTH 320U
#define LVGL_DRAW_BUF_LINES     20U
#define LVGL_DRAW_BUF_MIN_LINES 6U

/* LVGL v9 的绘图缓冲按字节计，且要求按 LV_DRAW_BUF_ALIGN(4) 对齐。*/
static uint8_t s_draw_buf[LVGL_DRAW_BUF_MAX_WIDTH * LVGL_DRAW_BUF_LINES * 2U]
    __attribute__((aligned(4)));
static lv_display_t *s_disp;
static lv_indev_t *s_indev;

static uint32_t Tick_GetCallback(void)
{
  return (uint32_t)HAL_GetTick();
}

static void Disp_FlushCallback(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
  /* RGB565 输出时缓冲内就是 16 位像素，可直接交给 LCD 驱动搬运。*/
  Board_LCD_BlitRect((uint16_t)area->x1, (uint16_t)area->y1,
                     (uint16_t)area->x2, (uint16_t)area->y2,
                     (const uint16_t *)px_map);
  lv_display_flush_ready(disp);
}

/* 触摸只是“如果有就接上”，界面本身不依赖它（按键版界面见 app_ui.c）。*/
static void Touch_ReadCallback(lv_indev_t *indev, lv_indev_data_t *data)
{
  uint16_t x = 0U;
  uint16_t y = 0U;

  (void)indev;

  if (Board_Touch_Read(&x, &y) != 0U)
  {
    data->state = LV_INDEV_STATE_PRESSED;
    data->point.x = x;
    data->point.y = y;
  }
  else
  {
    data->state = LV_INDEV_STATE_RELEASED;
  }
}

uint8_t Board_LVGL_Init(void)
{
  uint32_t draw_buf_size;
  uint32_t width;
  uint32_t lines = LVGL_DRAW_BUF_LINES;

  width = (uint32_t)Board_LCD_GetWidth();
  if (width == 0U)
  {
    return 1U;
  }

  /* 面板比 320 宽时按缓冲上限自动减行数，保证不越界 */
  while ((lines > LVGL_DRAW_BUF_MIN_LINES) &&
         ((width * lines * 2U) > (uint32_t)sizeof(s_draw_buf)))
  {
    lines--;
  }
  if ((width * lines * 2U) > (uint32_t)sizeof(s_draw_buf))
  {
    return 1U;
  }

  lv_init();
  lv_tick_set_cb(Tick_GetCallback);

  s_disp = lv_display_create((int32_t)Board_LCD_GetWidth(), (int32_t)Board_LCD_GetHeight());
  if (s_disp == NULL)
  {
    return 1U;
  }
  lv_display_set_color_format(s_disp, LV_COLOR_FORMAT_RGB565);
  lv_display_set_flush_cb(s_disp, Disp_FlushCallback);

  draw_buf_size = width * lines * 2U;
  lv_display_set_buffers(s_disp, s_draw_buf, NULL, draw_buf_size,
                         LV_DISPLAY_RENDER_MODE_PARTIAL);

  if (Board_Touch_Init() == 0U)
  {
    s_indev = lv_indev_create();
    if (s_indev != NULL)
    {
      lv_indev_set_type(s_indev, LV_INDEV_TYPE_POINTER);
      lv_indev_set_read_cb(s_indev, Touch_ReadCallback);
    }
  }

  return 0U;
}

void Board_LVGL_Process(void)
{
  (void)lv_timer_handler();
}

lv_display_t *Board_LVGL_GetDisplay(void)
{
  return s_disp;
}
