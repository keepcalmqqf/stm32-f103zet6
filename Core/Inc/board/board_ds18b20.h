#ifndef BOARD_DS18B20_H
#define BOARD_DS18B20_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

uint8_t Board_DS18B20_ReadTemperature(float *temperature);

/* 拆开的两步版本：给界面用，别让 750 ms 的转换把 LVGL 卡住。
 *   1) StartConversion() 发 0x44 后立即返回；
 *   2) 自己等 ≥750 ms（或用主循环计时），再 ReadScratchpad() 读 9 字节并校验 CRC8。*/
uint8_t Board_DS18B20_StartConversion(void);
uint8_t Board_DS18B20_ReadScratchpad(float *temperature);

#ifdef __cplusplus
}
#endif

#endif
