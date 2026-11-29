#ifndef APP_RES_LOADER_H
#define APP_RES_LOADER_H

#ifdef __cplusplus
extern "C" {
#endif

/* UART1 binary loader for the W25Q resource bank.
 * Host tool: Scripts/prog_font.py
 */
void App_ResLoader_Init(void);
void App_ResLoader_Tick(void);

#ifdef __cplusplus
}
#endif

#endif
