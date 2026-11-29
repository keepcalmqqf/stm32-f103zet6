#ifndef BOARD_LCD_PANELS_H
#define BOARD_LCD_PANELS_H

#ifdef __cplusplus
extern "C" {
#endif

#include "board_lcd.h"

/* 面板描述：分辨率、绘图命令风格、默认扫描方向 */
typedef struct
{
  Board_LcdPanel panel;
  const char *name;
  uint16_t width;
  uint16_t height;
  uint16_t id;
  uint8_t cmd_16bit; /* 1: NT35510 风格（2A00/2B00/2C00），0: ILI 风格（2A/2B/2C） */
  uint8_t madctl;    /* 写入 0x36（或 0x3600）的值 */
} Board_LcdInfo;

/* 上电复位后读一次原始 ID，用于自动识别控制器 */
uint16_t Board_LcdPanels_ReadRawId(void);

/* 按指定控制器写入初始化序列，并回填面板信息 */
void Board_LcdPanels_Init(Board_LcdPanel panel, Board_LcdInfo *info);

#ifdef __cplusplus
}
#endif

#endif
