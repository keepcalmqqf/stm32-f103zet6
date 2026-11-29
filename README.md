# STM32-F103ZET6 基础工程

基于 ST 官方 `STM32Cube_FW_F1_V1.8.7` 的 HAL/CMSIS 裸机工程，目标芯片为 `STM32F103ZET6`（LQFP144，512 KB Flash，64 KB SRAM）。工程当前包含原理图归档、板级驱动和分阶段外设自检。

当前实现：

- HSE 8 MHz，经 PLL 倍频到 72 MHz，SysTick 1 ms
- USART1（PA9/PA10）115200 baud，输出分阶段自检日志
- GPIO、ADC、I2C EEPROM、SPI NOR、FSMC/SRAM/NAND、SDIO、W5500、LLCC68、ESP32、DS18B20、蜂鸣器、WS2812（LED5，DIN=PG11）等板级驱动，每个器件对应 `Core/Src/drivers/` 下的独立源文件
- 自检时保持 LED3（PA8）绿色常亮；LED5（PG11，WS2812）进入界面后是待机微光，打开「RAINBOW LIGHT」页面会跟着色轮变换（亮度压到 1/8，3.3 V 直驱 5 V 灯珠时更稳妥）
- 板上 5 个灯：电源红灯（3V3 经 RN2 直连 GND，上电常亮，无 MCU 控制）、LED-1 黄灯 PA0（心跳）、LED-2 蓝灯 PA1（预留状态灯，工程未使用，可做 PWM 呼吸灯）、LED-3 绿灯 PA8（系统正常）、LED5 WS2812 PG11（网络名 LED-0，全彩灯效）
- WS2812 采用 DWT 周期计数的位时序驱动，T0H 取 300 ns 以留出 0 码裕量。驱动细节见 `Core/Src/drivers/board_ws2812.c`
- TFT-LCD 为 3.5 寸 320×480（ILI9486），走 FSMC NE4 16 位并口：RS=PG0/A10（数据口偏移 `0x800`）、RST=PG15、背光=PB0
- `board_lcd` 保留 ILI9341 / ILI9488·9486 / NT35510 三套初始化表。本板读 ID 不可靠（回读值等于刚写入的命令字节），所以 `BOARD_LCD_PANEL_FORCE` 固定为 `ILI9486`；换屏时改回 `BOARD_LCD_PANEL_AUTO`
- 自检第 13 阶段点亮 LCD 后不再做背光渐变和红/绿/蓝刷屏：背光直接全亮、总线探测只走串口，屏幕上第一眼就是开机动画，播完直接进按键版「MINI ARCADE」：主菜单（运行时长 + 3 个菜单项）、`DINO RUN` 跳跃小游戏、`RAINBOW LIGHT` 灯效页、`SYSTEM INFO` 状态页
- 已接入 LVGL 9.6.0：`Middlewares/lvgl` 源码 + `board_lvgl` 移植层，单缓冲 20 行条带刷新（`lv_display` / `lv_indev` 接口）；字体启用 montserrat 14/20/28（28 号只给开机动画大标题用，约 37 KB Flash）
- 该屏是 4 线电阻触摸，模块上没有触摸控制芯片，I2C1 扫不到任何设备；`board_touch` 保留 GT911 驱动和 I2C1 扫描/上拉诊断但不参与交互。界面全部由 KEY1~KEY4（PF8~PF11）操作，走 LVGL 原生 `LV_INDEV_TYPE_KEYPAD` + `lv_group` 焦点导航：K1/K2 上下移动、K3 确认、K4 返回
- 已完成每 2 秒翻转 PA0 上的 LED-1（低电平点亮）并打印心跳
- 开机动画：LVGL 开机页（芯片图标放大浮现 → `STM32F103ZET6` 标题 → 240×8 进度条 + 阶段状态行），约 2.9 s；400 ms 后任意键可跳过，播完自动进 `MINI ARCADE` 主菜单。WS2812 亮度随进度爬升，收尾短鸣一声。实现在 `Core/Src/app/app_boot.c`
- CMake + Ninja 构建，生成 `.elf`、`.hex`、`.bin` 和 `.map`

## 构建

```powershell
cmake -S . -B build/Debug -G Ninja
cmake --build build/Debug
```

如果本机允许运行 PowerShell 脚本，也可以执行：

```powershell
./Scripts/build.ps1
```

## 烧录

使用 STM32CubeProgrammer CLI：

```powershell
STM32_Programmer_CLI -c "port=SWD freq=4000" -w build/Debug/stm32-f103zet6.hex -v -s
```

自检串口：USART1（PA9/PA10），115200 8N1。原理图板上没有板载 USB-UART 芯片，需要外接 USB-TTL 模块接到 `CN1` 的 `UART1-TX/UART1-RX/GND`。

## 文档

- `docs/BOARD_SUMMARY.md`：原理图外设、芯片清单、引脚映射、工程现状和自检结果
- `docs/PERIPHERALS.md`：全板外设清单（按电源/存储/通信/显示交互/传感模拟分类，含型号、引脚、作用和实测状态）与引脚对照速查表
- `docs/LVGL_INTEGRATION.md`：LVGL 接入方式、内存预算、屏幕识别与换屏方法
- `docs/MINI_CONSOLE.md`：按键版小控制台（菜单 / 状态 / 灯效 / Dino）的结构、按键映射和扩展方法
- `docs/schematic/STM32-F103ZET6开发板.pdf`：原理图原件归档

## 目录结构

```text
Core/                       应用代码、中断、启动文件和链接脚本
Core/Inc/board/             板级驱动头文件（board_*.h，与源文件一一对应）
Core/Inc/app/               按键界面层头文件（app_keys / app_ui / app_dino / app_boot）
Core/Inc/lv_conf.h          LVGL 裁剪配置
Core/Src/drivers/           板级驱动实现（board_*.c，按器件分文件）
Core/Src/app/               按键界面与小游戏实现
Drivers/CMSIS/              CMSIS 与 STM32F1 设备头文件
Drivers/STM32F1xx_HAL_Driver/  官方 HAL 驱动
Middlewares/lvgl/           LVGL 9.6.0 源码（CMake 编译为 lvgl 静态库）
docs/                       原理图与项目文档
Scripts/                    构建与烧录脚本
```

其中传感器与指示类驱动已按器件拆分：

| 器件 | 源文件 | 头文件 |
| --- | --- | --- |
| WS2812 / LED5 | `board_ws2812.c` | `board_ws2812.h` |
| DS18B20 | `board_ds18b20.c` | `board_ds18b20.h` |
| 蜂鸣器 | `board_buzzer.c` | `board_buzzer.h` |
| TFT-LCD（FSMC 并口，3.5 寸 ILI9486） | `board_lcd.c` / `board_lcd_panels.c` | `board_lcd.h` / `board_lcd_panels.h` |
| LVGL 移植（显示注册 + 条带刷新） | `board_lvgl.c` | `board_lvgl.h` |
| GT911 触摸（当前屏为电阻屏，驱动保留未用） | `board_touch.c` | `board_touch.h` |
| 按键采样与消抖（K1~K4 边沿/长按） | `app_keys.c` | `app_keys.h` |
| 按键界面：主菜单 / 状态页 / 彩虹页 / keypad 输入 | `app_ui.c` | `app_ui.h` |
| Dino Run 小游戏 | `app_dino.c` | `app_dino.h` |
| 开机动画（芯片图标 / 标题 / 进度条 / 状态行） | `app_boot.c` | `app_boot.h` |

CMake 通过 `GLOB_RECURSE` 自动收集 `Core/Src/drivers/*.c`，新增驱动无需修改构建脚本。
