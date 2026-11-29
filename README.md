# STM32-F103ZET6 基础工程

基于 ST 官方 `STM32Cube_FW_F1_V1.8.7` 的 HAL/CMSIS 裸机工程，目标芯片为 `STM32F103ZET6`（LQFP144，512 KB Flash，64 KB SRAM）。工程当前包含原理图归档、板级驱动和分阶段外设自检。

当前实现：

- HSE 8 MHz，经 PLL 倍频到 72 MHz，SysTick 1 ms
- USART1（PA9/PA10）115200 baud，输出分阶段自检日志
- GPIO、ADC、I2C EEPROM、SPI NOR、FSMC/SRAM/NAND、SDIO、W5500、LLCC68、ESP32、DS18B20、蜂鸣器、WS2812（LED5，DIN=PG11）等板级驱动，每个器件对应 `Core/Src/drivers/` 下的独立源文件
- 自检时保持 LED3（PA8）绿色常亮；LED5（PG11，WS2812）进入界面后是待机微光，打开 `LIGHT` 页会跟着选中的颜色变色（亮度压到 1/8，3.3 V 直驱 5 V 灯珠时更稳妥）
- 板上 5 个灯：电源红灯（3V3 经 RN2 直连 GND，上电常亮，无 MCU 控制）、LED-1 黄灯 PA0（心跳）、LED-2 蓝灯 PA1（预留状态灯，工程未使用，可做 PWM 呼吸灯）、LED-3 绿灯 PA8（系统正常）、LED5 WS2812 PG11（网络名 LED-0，全彩灯效）
- WS2812 采用 DWT 周期计数的位时序驱动，T0H 取 300 ns 以留出 0 码裕量。驱动细节见 `Core/Src/drivers/board_ws2812.c`
- TFT-LCD 为 3.5 寸 320×480（ILI9486），走 FSMC NE4 16 位并口：RS=PG0/A10（数据口偏移 `0x800`）、RST=PG15、背光=PB0
- `board_lcd` 保留 ILI9341 / ILI9488·9486 / NT35510 三套初始化表。本板读 ID 不可靠（回读值等于刚写入的命令字节），所以 `BOARD_LCD_PANEL_FORCE` 固定为 `ILI9486`；换屏时改回 `BOARD_LCD_PANEL_AUTO`
- 自检第 13 阶段点亮 LCD 后不再做背光渐变和红/绿/蓝刷屏：背光直接全亮、总线探测只走串口，屏幕上第一眼就是开机动画，播完直接进「设备面板」首页：顶栏型号 + USB 状态、运行时长卡、三格实时指标（DS18B20 温度 / 电位器电压 / 两路 4-20 mA），下面 5 个中文入口「传感器 / 存储 / 无线 / 灯光 / 系统」
- 界面改成「页注册表」结构：首页常驻，子页按需构建、离开即释放（`s_page_obj[PAGE_COUNT]` + `App_UI_GoHome` 统一回收），LVGL 堆占用只有「首页 + 当前页」的量级。实时数据由非阻塞采样器 `app_model` 提供：每 1 s 采快路数据并发 DS18B20 转换，800 ms 后读结果，不在 UI 线程里 `HAL_Delay`
- 界面上的设置（LED 模式 / 亮度 / 背光）写入 M24C02 的 `0x20` 槽位，上电自动恢复，校验失败回默认值（idle / 24 / 100%），实现在 `app_settings.c`
- 已接入 LVGL 9.6.0：`Middlewares/lvgl` 源码 + `board_lvgl` 移植层，单缓冲 20 行条带刷新（`lv_display` / `lv_indev` 接口）；字体启用 montserrat 14/20/28（28 号只给开机动画大标题用，约 37 KB Flash）
- 中文字库外置到 W25Q32（4 MB NOR）：微软雅黑 GB2312 6929 字，16/20 px A4 点阵，索引表放外部 SRAM，内部 Flash 不存字库位图；UART1 提供分包烧录器。详见 `docs/EXTERNAL_RESOURCES.md`
- 该屏是 4 线电阻触摸，模块上没有触摸控制芯片，I2C1 扫不到任何设备；`board_touch` 保留 GT911 驱动和 I2C1 扫描/上拉诊断但不参与交互。界面全部由 KEY1~KEY4（PF8~PF11）操作，走 LVGL 原生 `LV_INDEV_TYPE_KEYPAD` + `lv_group` 焦点导航：K1/K2 上下移动、K3 确认、K4 返回
- 已完成每 2 秒翻转 PA0 上的 LED-1（低电平点亮）并打印心跳
- 开机动画：LVGL 开机页（芯片图标放大浮现 → `STM32F103ZET6` 标题 → 240×8 进度条 + 阶段状态行），约 2.9 s；400 ms 后任意键可跳过，播完自动进设备面板首页。WS2812 亮度随进度爬升，收尾短鸣一声。实现在 `Core/Src/app/app_boot.c`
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
- `docs/DASHBOARD.md`：设备面板首页 + 5 个子页的布局、页注册表、采样器与按键映射，扩展新页的方法
- `docs/EXTERNAL_RESOURCES.md`：W25Q 资源库格式、中文字库生成/烧录步骤、LVGL 字体接口与约束
- `docs/HOME_REDESIGN.md`：首页重写的方案与取舍（为什么去掉小游戏、哪些器件不纳入、堆占用实测）
- `docs/MINI_CONSOLE.md`：旧「按键版小控制台」的记录，已被上面的面板结构取代，仅作历史参考
- `docs/schematic/STM32-F103ZET6开发板.pdf`：原理图原件归档

## 目录结构

```text
Core/                       应用代码、中断、启动文件和链接脚本
Core/Inc/board/             板级驱动头文件（board_*.h，与源文件一一对应）
Core/Inc/app/               界面层、数据层与资源层头文件（app_keys / app_ui / app_model / app_settings / app_boot / app_font_res / app_res_loader）
Core/Inc/lv_conf.h          LVGL 裁剪配置
Core/Src/drivers/           板级驱动实现（board_*.c，按器件分文件）
Core/Src/app/               界面、数据采样、设置持久化与外部资源字体实现
assets/                     外部资源二进制（font_bank.bin 中文字库）
Drivers/CMSIS/              CMSIS 与 STM32F1 设备头文件
Drivers/STM32F1xx_HAL_Driver/  官方 HAL 驱动
Middlewares/lvgl/           LVGL 9.6.0 源码（CMake 编译为 lvgl 静态库）
docs/                       原理图与项目文档
Scripts/                    构建/烧录脚本与资源生成、串口烧录工具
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
| 按键界面：面板首页 / 5 个子页 / 页注册表 / keypad 输入 | `app_ui.c` | `app_ui.h` |
| 非阻塞数据采样器（温度 / ADC / 4-20 mA / USB 状态快照） | `app_model.c` | `app_model.h` |
| 设置持久化（M24C02 `0x20`：LED 模式 / 亮度 / 背光） | `app_settings.c` | `app_settings.h` |
| 开机动画（芯片图标 / 标题 / 进度条 / 状态行） | `app_boot.c` | `app_boot.h` |
| 外部中文字库（W25Q + 外部 SRAM 索引 + LVGL 字体回调） | `app_font_res.c` | `app_font_res.h` |
| UART1 资源库烧录器 | `app_res_loader.c` | `app_res_loader.h` |

CMake 通过 `GLOB_RECURSE` 自动收集 `Core/Src/drivers/*.c`，新增驱动无需修改构建脚本。
