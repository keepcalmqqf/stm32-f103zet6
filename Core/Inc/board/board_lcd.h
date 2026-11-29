#ifndef BOARD_LCD_H
#define BOARD_LCD_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f1xx_hal.h"

/*
 * 硬件连接（见原理图 TFT-LCD 接口页）：
 *   数据总线   FSMC_D0 ~ FSMC_D15，16 位并口（8080 时序）
 *   片选       FSMC_NE4        -> PG12
 *   命令/数据  FSMC_A10 (RS)   -> PG0
 *   写使能     FSMC_NWE        -> PD5
 *   读使能     FSMC_NOE        -> PD4
 *   复位       LCD-RST         -> PG15
 *   背光       LCD-BG          -> PB0
 *   触摸       GT911，I2C1(SCL=PB6 / SDA=PB7)，INT=PC1，RST=PC2
 *
 * FSMC 16 位总线与地址线的换算：HADDR[n+1] 对应 FSMC_A[n]，
 * 所以 A10 作 RS 时数据口偏移为 1 << (10 + 1) = 0x800。
 */
#define BOARD_LCD_BASE 0x6C000000U
#define BOARD_LCD_REG (*(volatile uint16_t *)(BOARD_LCD_BASE))
#define BOARD_LCD_DATA (*(volatile uint16_t *)(BOARD_LCD_BASE + (1UL << 11)))

/* 屏幕控制器型号。识别失败时回落到 BOARD_LCD_FALLBACK_PANEL（当前为 ILI9486）。
 * 也可以直接固定成某一种，避免识别结果不确定。 */
typedef enum
{
  BOARD_LCD_PANEL_AUTO = 0,
  BOARD_LCD_PANEL_ILI9341, /* 240 x 320 */
  BOARD_LCD_PANEL_ILI9486, /* 320 x 480 */
  BOARD_LCD_PANEL_ILI9488, /* 320 x 480 */
  BOARD_LCD_PANEL_NT35510  /* 800 x 480 */
} Board_LcdPanel;

/* 当前模块为 3.5 寸 320x480 (ILI9486)，直接固定，避免读 ID 失败后走错初始化表。
 * 换屏或要自动识别时把这里改回 BOARD_LCD_PANEL_AUTO。 */
#ifndef BOARD_LCD_PANEL_FORCE
#define BOARD_LCD_PANEL_FORCE BOARD_LCD_PANEL_ILI9486
#endif

/* 自动识别失败时使用的控制器（同时也是面板尺寸的上限参考）。
 * 注意：LVGL 绘图缓冲不再按 BOARD_LCD_MAX_WIDTH 分配，见 board_lvgl.c。 */
#ifndef BOARD_LCD_FALLBACK_PANEL
#define BOARD_LCD_FALLBACK_PANEL BOARD_LCD_PANEL_ILI9486
#endif

#define BOARD_LCD_MAX_WIDTH 800U
#define BOARD_LCD_MAX_HEIGHT 480U

/* 复位脉冲宽度和上电等待，单位 ms */
#define BOARD_LCD_RESET_LOW_MS 10U
#define BOARD_LCD_RESET_WAIT_MS 120U

/* 初始化整屏，返回 0 表示总线/控制器可用。 */
uint8_t Board_LCD_Init(void);

/* 已识别（或强制指定）的控制器信息 */
Board_LcdPanel Board_LCD_GetPanel(void);
const char *Board_LCD_GetPanelName(void);
uint16_t Board_LCD_GetId(void);
uint16_t Board_LCD_GetWidth(void);
uint16_t Board_LCD_GetHeight(void);

/* 背光开关，1 点亮，0 熄灭 */
void Board_LCD_Backlight(uint8_t on);

/* 底层寄存器访问 */
void Board_LCD_WriteReg(uint16_t reg, uint16_t value);
uint16_t Board_LCD_ReadData(void);

/* 设置绘图窗口（含端点），随后可连续写入像素 */
void Board_LCD_SetWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);

/* 把一块 RGB565 像素流写进指定区域，像素按行紧密排列 */
void Board_LCD_BlitRect(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1,
                        const uint16_t *pixels);

/* 整屏填充 */
void Board_LCD_Clear(uint16_t color);

/*
 * 联调自检：先让背光按亮/灭交替闪 3 次，再刷红、绿、蓝各 400 ms。
 * 背光一次都不闪 => 模块没供电、没插好或背光极性不对；
 * 能闪但刷不出颜色 => 背光是好的，问题在 FSMC/RS/初始化序列。
 */
void Board_LCD_DisplayTest(void);

/*
 * 总线探测，结果依次放进 out[0..5]：
 *   out[0] 命令口写 0x1234 后回读   out[1] 数据口写 0x5A5A 后回读
 *   out[2..3] 按 A10 偏移(0x800)读两次   out[4..5] 按 A16 偏移(0x20000)读两次
 * 回读值等于写入值，说明总线上没有器件在驱动；两个偏移读出的值不同，
 * 说明 RS 实际接的不是当前假设的那根地址线。
 */
void Board_LCD_BusProbe(uint16_t *out);

#ifdef __cplusplus
}
#endif

#endif
