# STM32-F103ZET6 基础工程

基于 ST 官方 `STM32Cube_FW_F1_V1.8.7` 的 HAL/CMSIS 裸机工程，目标芯片为 `STM32F103ZET6`（LQFP144，512 KB Flash，64 KB SRAM）。工程当前包含原理图归档、板级驱动和分阶段外设自检。

当前实现：

- HSE 8 MHz，经 PLL 倍频到 72 MHz，SysTick 1 ms
- USART1（PA9/PA10）115200 baud，输出分阶段自检日志
- GPIO、ADC、I2C EEPROM、SPI NOR、FSMC/SRAM/NAND、SDIO、W5500、LLCC68、ESP32、DS18B20、蜂鸣器、WS2812（LED5，DIN=PG11）等板级驱动，每个器件对应 `Core/Src/drivers/` 下的独立源文件
- 自检时保持 LED3（PA8）绿色常亮；默认开启 `WS2812_COLOR_TEST` 验证模式，LED5（PG11）每秒依次切换红/绿/蓝，并从串口打印当前颜色。亮度由 `main.c` 中的 `WS2812_BRIGHTNESS` 宏统一控制（当前 24，范围 0~255）
- WS2812 采用 DWT 周期计数的位时序驱动，T0H 取 300 ns 以留出 0 码裕量。驱动细节见 `Core/Src/drivers/board_ws2812.c`
- 完成后每 2 秒翻转 PA0 上的 LED-1（低电平点亮）并打印心跳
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
- `docs/schematic/STM32-F103ZET6开发板.pdf`：原理图原件归档

## 目录结构

```text
Core/                       应用代码、中断、启动文件和链接脚本
Core/Inc/board/             板级驱动头文件（board_*.h，与源文件一一对应）
Core/Src/drivers/           板级驱动实现（board_*.c，按器件分文件）
Drivers/CMSIS/              CMSIS 与 STM32F1 设备头文件
Drivers/STM32F1xx_HAL_Driver/  官方 HAL 驱动
docs/                       原理图与项目文档
Scripts/                    构建与烧录脚本
```

其中传感器与指示类驱动已按器件拆分：

| 器件 | 源文件 | 头文件 |
| --- | --- | --- |
| WS2812 / LED5 | `board_ws2812.c` | `board_ws2812.h` |
| DS18B20 | `board_ds18b20.c` | `board_ds18b20.h` |
| 蜂鸣器 | `board_buzzer.c` | `board_buzzer.h` |

CMake 通过 `GLOB_RECURSE` 自动收集 `Core/Src/drivers/*.c`，新增驱动无需修改构建脚本。
