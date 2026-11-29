/**
 * @file lv_conf.h
 * Configuration file for LVGL v9.6.0
 * 目标板：STM32F103ZET6 / 72 MHz / 64 KB SRAM / 800x480 RGB565 并口屏
 *
 * 未在此处列出的选项由 lv_conf_internal.h 提供默认值（控件默认全开，
 * 由链接器 --gc-sections 裁掉未用到的代码）。
 */

/* clang-format off */
#if 1 /*Set it to "1" to enable content*/

#ifndef LV_CONF_H
#define LV_CONF_H

#include <stdint.h>

/*====================
   MEMORY / STDLIB
 *====================*/

/* 内存池从内部 SRAM 静态分配：28 KB。320x480 屏的绘图缓冲另占 7.7 KB
 * （缓冲数组按 800 宽预留，实际只用前 320 宽 × 12 行）。
 * 按键版界面（主菜单 + 信息页 + 彩虹页 + Dino 小游戏）约 50 个控件，
 * 20 KB 余量偏紧，这里给到 28 KB。*/
#define LV_USE_STDLIB_MALLOC LV_STDLIB_BUILTIN
#define LV_USE_STDLIB_STRING LV_STDLIB_BUILTIN
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_BUILTIN

#define LV_MEM_SIZE (32U * 1024U)          /*[bytes]*/
#define LV_MEM_ADR 0x0                     /*0: 由 LVGL 自行定义静态数组*/

/*====================
   OS / TICK
 *====================*/

/* 裸机主循环，tick 通过 lv_tick_set_cb(HAL_GetTick) 提供（见 board_lvgl.c）。*/
#define LV_USE_OS LV_OS_NONE

/*====================
   RENDERING
 *====================*/

/* 输出格式：RGB565，小端（FSMC 16 位并口直接可用）*/
#define LV_COLOR_FORMAT_DEFAULT LV_COLOR_FORMAT_RGB565

#define LV_COLOR_MIX_ROUND_OFS 0

/* 默认刷新周期 30 ms，沿用原工程的刷新节奏*/
#define LV_DEF_REFR_PERIOD 30

#define LV_DPI_DEF 130

/* 绘图缓冲按 4 字节对齐，便于 32 位搬运*/
#define LV_DRAW_BUF_STRIDE_ALIGN 1
#define LV_DRAW_BUF_ALIGN 4

/* 图层缓冲（控件 opa < 255 / 变换时才会申请）。28 KB 堆内只留 4 KB 上限，
 * 按键界面不用半透明和变换，上限给小一点，把堆留给控件。申请不到时 LVGL 会降级。*/
#define LV_DRAW_LAYER_SIMPLE_BUF_SIZE (4 * 1024)
#define LV_DRAW_LAYER_MAX_MEMORY 0

/* 软件渲染器（F103 无 GPU）*/
#define LV_USE_DRAW_SW 1
#define LV_DRAW_SW_SUPPORT_RGB565 1
/* 界面只用 RGB565，没有图片解码，格式化只留面板直接能用的和图层/字体要用的：
 * ARGB8888 给半透明图层，A8 给字体和蒙版，其余关掉省 Flash。*/
#define LV_DRAW_SW_SUPPORT_RGB565_SWAPPED 1
#define LV_DRAW_SW_SUPPORT_RGB565A8 0
#define LV_DRAW_SW_SUPPORT_RGB888 0
#define LV_DRAW_SW_SUPPORT_XRGB8888 0
#define LV_DRAW_SW_SUPPORT_ARGB8888 1
#define LV_DRAW_SW_SUPPORT_ARGB8888_PREMULTIPLIED 1
#define LV_DRAW_SW_SUPPORT_L8 0
#define LV_DRAW_SW_SUPPORT_AL88 0
#define LV_DRAW_SW_SUPPORT_A8 1
#define LV_DRAW_SW_SUPPORT_I1 0

#define LV_DRAW_SW_DRAW_UNIT_CNT 1

/* 圆角、阴影、渐变等复杂图形必需*/
#define LV_DRAW_SW_COMPLEX 1
#define LV_GRADIENT_MAX_STOPS 2
#define LV_DRAW_SW_SHADOW_CACHE_SIZE 0
#define LV_DRAW_SW_CIRCLE_CACHE_SIZE 4

/*====================
   LOG / ASSERT
 *====================*/

#define LV_USE_LOG 0

#define LV_USE_ASSERT_NULL 1
#define LV_USE_ASSERT_MALLOC 1
#define LV_USE_ASSERT_STYLE 0
#define LV_USE_ASSERT_MEM_INTEGRITY 0
#define LV_USE_ASSERT_OBJ 0

/*====================
   THEME / LAYOUT
 *====================*/

#define LV_USE_THEME_DEFAULT 1
#define LV_THEME_DEFAULT_DARK 0
#define LV_THEME_DEFAULT_GROW 1
#define LV_THEME_DEFAULT_TRANSITION_TIME 80

#define LV_USE_THEME_SIMPLE 1
#define LV_USE_THEME_MONO 0

#define LV_USE_FLEX 1
#define LV_USE_GRID 1

/*====================
   TEXT
 *====================*/

#define LV_TXT_ENC LV_TXT_ENC_UTF8
#define LV_TXT_BREAK_CHARS " ,.;:-_)]}"
#define LV_TXT_COLOR_CMD "#"

#define LV_USE_BIDI 0
#define LV_USE_ARABIC_PERSIAN_CHARS 0

/*====================
   FONTS
 *====================*/

#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_20 1          /* 标题"LVGL 9.6 / STM32F103ZET6"用*/
#define LV_FONT_MONTSERRAT_28 1          /* 开机动画的 STM32F103ZET6 大标题 */

#define LV_FONT_DEFAULT LV_FONT_DEFAULT_MONTSERRAT_14

#define LV_FONT_FMT_TXT_LARGE 0
#define LV_USE_FONT_COMPRESSED 0
#define LV_USE_FONT_PLACEHOLDER 1

/*====================
   IMAGE / FS
 *====================*/

/* 不使用图片解码器和文件系统，节省 Flash*/
#define LV_CACHE_DEF_SIZE 0
#define LV_USE_LODEPNG 0
#define LV_USE_LIBPNG 0
#define LV_USE_BMP 0
#define LV_USE_TJPGD 0
#define LV_USE_GIF 0
#define LV_USE_SVG 0
#define LV_USE_FREETYPE 0
#define LV_USE_TINY_TTF 0

#define LV_USE_FS_STDIO 0
#define LV_USE_FS_POSIX 0
#define LV_USE_FS_WIN32 0
#define LV_USE_FS_FATFS 0
#define LV_USE_FS_LITTLEFS 0

/*====================
   MONITOR / DEBUG
 *====================*/

#define LV_USE_PERF_MONITOR 0
#define LV_USE_MEM_MONITOR 0
#define LV_USE_REFR_DEBUG 0
#define LV_USE_SNAPSHOT 0
#define LV_USE_MONKEY 0
#define LV_USE_GRIDNAV 0

/*====================
   EXAMPLES / DEMOS
 *====================*/

#define LV_BUILD_EXAMPLES 0
#define LV_BUILD_DEMOS 0

/*--END OF LV_CONF_H--*/

#endif /*LV_CONF_H*/

#endif /*End of "Content enable"*/
