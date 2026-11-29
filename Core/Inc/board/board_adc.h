#ifndef BOARD_ADC_H
#define BOARD_ADC_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "board_pins.h"

/* ADC1_IN10(PC0)：板上 0~3.3 V 电位器 */
void Board_ADC_Init(void);
uint32_t Board_ADC_ReadRaw(void);
float Board_ADC_ReadVoltage(void);

/* ADC3_IN4(PF6) / ADC3_IN5(PF7)：板上两路 4~20 mA 采集
 * 原理图第 11 页：150 Ω 采样电阻 + ZMM3V3 钳位，4 mA -> 0.60 V，20 mA -> 3.00 V。
 * 两路走 ADC3 规则组（Rank1=CH4，Rank2=CH5），软件触发 + 扫描模式。 */
void Board_ADC3_Init(void);

/* 一次采样同时取出两路原始值，返回 1 成功 / 0 超时 */
uint8_t Board_ADC3_ReadRaw(uint16_t *ch1_raw, uint16_t *ch2_raw);

/* 失败定位：0=正常，1=HAL_ADC_Start 失败，2=CH4 EOC 超时，3=CH5 EOC 超时 */
uint8_t Board_ADC3_LastError(void);

/* 原始值 -> 毫安（按 150 Ω 采样电阻换算） */
float Board_ADC3_RawToMilliamp(uint16_t raw);

#ifdef __cplusplus
}
#endif

#endif