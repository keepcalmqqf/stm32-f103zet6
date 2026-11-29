# STM32-F103ZET6 开发板外设清单

按功能分类列出板上全部外设、接口引脚、在本工程中的作用与实测状态。
依据：原理图 `docs/schematic/STM32-F103ZET6开发板.pdf`（13 页）、`board_pins.h` 与分阶段自检日志。

## 1. 主控、电源与调试

| 外设 | 型号 / 接口 | 作用 | 状态 |
| --- | --- | --- | --- |
| 主控 MCU | STM32F103ZET6，LQFP144，512 KB Flash / 64 KB SRAM | 运行全部板级驱动与 LVGL 界面 | 正常，72 MHz |
| 主时钟 | HSE 8 MHz 晶振，PLL ×9 | 系统主频 72 MHz，SysTick 1 ms | 正常 |
| 低速时钟 | LSE 32.768 kHz（板载晶振） | RTC 时基；程序只开 HSE，未初始化 LSE/RTC。PC14/PC15 被晶振占用，GD25Q 因此无法使用 PC14 片选 | 未启用 |
| 5 V 降压 | MT2492 Buck | 12 V/5 V 输入转 5 V，供蜂鸣器、WS2812、LCD 背光 | 正常 |
| 3.3 V LDO | AMS1117-3.3 | 数字与模拟 3.3 V 供电 | 正常 |
| USB 保护 | SR05 | USB D+/D- ESD 与浪涌保护 | 正常 |
| 复位 | NRST 按键 + 100 nF | 手动复位 | 正常 |
| 启动选择 | BOOT0 / BOOT1 排针 | 选择 Flash / 系统存储器 / SRAM 启动 | 正常 |
| 调试口 | SWD 8 针排座（含 UART1） | ST-LINK 下载与调试，兼顾串口 | 正常，SN 066FFF515471525067245437 |

## 2. 存储

| 外设 | 型号 / 接口 | 作用 | 状态 |
| --- | --- | --- | --- |
| 外部 SRAM | IS62WV51216BLL-55TLI，1 MB，FSMC NE3，16 位 | 扩展内存，验证 FSMC 并口时序与地址线完整性 | 通过，整片棋盘测试 `errors=0` |
| EEPROM | M24C02，I2C2（PB10/PB11） | 掉电保存参数、校准值、设备配置 | 通过，写读回 `11 22 33 44` |
| NOR Flash 1 | W25Q32JVSSIQ，4 MB，SPI1，CS=PC13 | 存字库、图片、界面资源（当前放 6929 字中文字库，见 `docs/EXTERNAL_RESOURCES.md`） | 通过，ID `EF4016`，擦/写/读回 PASS |
| NOR Flash 2 | GD25Q32ESIGR，SPI1，CS=PC14 | 设计为第二片 NOR | **不可用**：U5 八个脚全悬空，PC14 还接 LSE，读不到 ID，已移出自检 |
| NAND Flash | W29N01HVSINA，1 Gbit，FSMC NCE2 | 大容量数据/日志存储，验证 NAND 时序 | 通过，ID `EF F1 00 95` |
| SD 卡座 | SDIO：D0–D3=PC8–PC11、CK=PC12、CMD=PD2，CD=PG8 | 读写 SD 卡，做文件系统载体 | 通过空卡检测；插卡按约 391 kHz、1 位模式识别 |

## 3. 通信与网络

| 外设 | 型号 / 接口 | 作用 | 状态 |
| --- | --- | --- | --- |
| 有线以太网 | W5500 + HR911105A，SPI2，CS=PG7 / INT=PG6 / RST=PD3 | 硬件 TCP/IP，给板子接网线联网 | **FAIL**：`version=0x00`，MISO 无驱动，疑似芯片未焊或未供电 |
| Wi-Fi / BLE | ESP32-C3FN4，USART2（PA2/PA3），EN=PE4 | 无线协处理器，MCU 发 AT 指令扩展 Wi-Fi/BLE | 通过串口与 EN 控制（未跑 AT 业务） |
| LoRa | LLCC68 + MXD8621C，SPI1，CS=PG14 / RST=PG13 / BUSY=PE2 / TXEN=PE6 / RXEN=PE5 | Sub-GHz 远距离收发（470 MHz / SF9 / BW125） | 通过，`status=0x22`，发包含 `TX_DONE` |
| 调试串口 | USART1（PA9/PA10），115200 8N1 | 输出 14 阶段自检日志与心跳，定位故障外设 | 通过（板上无 USB-UART，需外接 USB-TTL 到 CN1） |
| USB 设备口 | USB1（PA11=DM / PA12=DP），经 SR05 | USB CDC 虚拟串口，免驱，做回环 | 通过，插线后 `state=3 ready=1`，PC 出现 COM 口 |
| 常用端口引出排针 | 两排 2.54 mm 排针 | 引出未占用 GPIO，方便外接模块 | 正常 |

## 4. 显示与交互

| 外设 | 型号 / 接口 | 作用 | 状态 |
| --- | --- | --- | --- |
| TFT-LCD | 3.5 寸 ILI9486，320×480，FSMC NE4 16 位，RS=PG0(A10)，RST=PG15 | 主显示，跑 LVGL 9.6 的 MINI ARCADE（菜单 / Dino / 彩虹灯 / 状态页） | 通过，已点亮 |
| 背光 | PB0 = TIM3_CH3，20 kHz PWM | 0–100% 调光，自检时做背光闪烁 | 通过 |
| 触摸 | 4 线电阻屏，模块无控制芯片；GT911 走 I2C1（PB6/PB7） | 设计为触摸输入 | **未使用**：I2C1 扫不到设备，交互改由按键完成 |
| 按键 KEY1 | PF8，按下接 GND（低有效） | LVGL 焦点上移 | 通过 |
| 按键 KEY2 | PF9，按下接 GND（低有效） | LVGL 焦点下移 | 通过 |
| 按键 KEY3 | PF10，按下接 3V3（高有效） | 确认 / 进入 | 通过 |
| 按键 KEY4 | PF11，按下接 3V3（高有效） | 返回 / 退出 | 通过 |
| 蜂鸣器 | 5 V 有源蜂鸣器 + AO3400A 低边开关，PB1 | 按键音、报警提示 | 通过 |
| 红灯 | 3V3 → RN2 2 kΩ → LED → GND | 电源指示，上电常亮 | 无 MCU 控制 |
| 黄灯 LED-1 | PA0，低电平点亮（RN2 2 kΩ 到 3V3） | 运行心跳，完成后每 2 s 翻转 | 通过 |
| 蓝灯 LED-2 | PA1，低电平点亮（RN2 2 kΩ 到 3V3） | 预留状态灯，可做呼吸灯（PA1 支持 TIM2_CH2 / TIM5_CH2 PWM） | **工程未使用**，代码无引用 |
| 绿灯 LED-3 | PA8，低电平点亮（RN2 2 kΩ 到 3V3） | 自检/系统正常指示，常亮 | 通过 |
| 全彩灯 LED5 | WS2812，DIN=PG11（网络名 LED-0），5 V 供电 | RGB 灯效，待机微光、「RAINBOW LIGHT」页跟色轮 | 通过，DWT 位时序驱动 |

## 5. 传感与模拟量

| 外设 | 型号 / 接口 | 作用 | 状态 |
| --- | --- | --- | --- |
| 温度传感器 | DS18B20，单总线 PC3，R20 10 kΩ 上拉，H9 插座 | 板载/外接温度采集，DWT 微秒时序 + 存在脉冲 + CRC8 | 通过，串口打印实际温度 |
| 模拟输入 1 | ADC1_IN10（PC0） | 0–3.3 V 电位器/模拟量采集 | 通过，原始值随旋钮变化 |
| 电流环输入 1 | ADC3_IN4（PF6），150 Ω 采样 | 4–20 mA 工业变送器接口 | 通过，空载 0.00 mA |
| 电流环输入 2 | ADC3_IN5（PF7），150 Ω 采样 | 4–20 mA 工业变送器接口 | 通过 |

## 6. 资源占用与注意事项

- **FSMC 一条总线挂三个器件**：NE2 = NAND，NE3 = SRAM，NE4 = LCD。SRAM 1 MB 需要 A0–A18 全部参与（A10–A15 = PG0–PG5 在 NE3 周期同样是地址线）；只有在 NE4 周期里 A10 才变成 LCD 的 RS，改地址映射时要三处一起看。
- **SPI1 总线分配**：W25Q32（PC13）、LLCC68（PG14）、GD25Q32（PC14，未焊接），共用 PA5/PA6/PA7。
- **SPI2 专供 W5500**（PB13/PB14/PB15）。
- **未使用、可自由分配**：PA1（LED-2），以及各页排针引出的空闲 IO。PC1/PC2 没有外设业务，但 `board_touch` 每次启动都会把它们配成推挽输出并打复位脉冲，挪用前要先摘掉触摸初始化。
- **硬件缺线/缺芯片**：GD25Q32（全悬空）、W5500（无响应）、触摸控制（电阻屏无芯片）、板载 USB-UART（本来就没有）。
- 自检共 14 个阶段，唯一硬件 FAIL 是 W5500；SD 空槽时第 12 阶段打印 `SKIP no card`，USB 需插线枚举后才有 `ready=1`，LCD/LVGL 依赖 3.5 寸 ILI9486 面板。失败项会打印 `DIAG` 行（电平探针、多速率读回、写读回），便于区分软件与硬件问题。

## 7. 外设—引脚对照速查

| 外设 | 引脚 | 备注 |
| --- | --- | --- |
| 电源红灯 | 无 | 3V3 → RN2 2 kΩ → LED → GND，常亮 |
| LED-1（黄） | PA0 | 低电平点亮，心跳 |
| LED-2（蓝） | PA1 | 低电平点亮，预留未用；兼 ADC1_IN1 |
| LED-3（绿） | PA8 | 低电平点亮，系统正常 |
| LED5（WS2812） | PG11 | 网络名 LED-0，DIN 串 1 kΩ |
| KEY1 | PF8 | 按下接 GND，低有效 |
| KEY2 | PF9 | 按下接 GND，低有效 |
| KEY3 | PF10 | 按下接 3V3，高有效 |
| KEY4 | PF11 | 按下接 3V3，高有效 |
| 蜂鸣器 | PB1 | AO3400A 低边开关，5 V 有源蜂鸣器 |
| DS18B20 | PC3 | 单总线，R20 10 kΩ 上拉，H9 插座 |
| ADC1 模拟输入 | PC0（ADC1_IN10） | 0–3.3 V 电位器 |
| ADC3 电流环 1 | PF6（ADC3_IN4） | 150 Ω 采样，4–20 mA |
| ADC3 电流环 2 | PF7（ADC3_IN5） | 150 Ω 采样，4–20 mA |
| 调试串口 | PA9=TX / PA10=RX | USART1，115200 8N1 |
| ESP32-C3 | PA2=TX / PA3=RX，PE4=EN | USART2 |
| USB 设备 | PA11=DM / PA12=DP | 经 SR05 + 共模电感 |
| EEPROM | PB10=SCL / PB11=SDA | I2C2，M24C02 |
| GT911 触摸（未用） | PB6=SCL / PB7=SDA，PC1=INT / PC2=RST | I2C1，当前屏无该芯片 |
| SPI1 总线 | PA5=SCK / PA6=MISO / PA7=MOSI | 三从机共用 |
| W25Q32 | PC13=CS | 4 MB NOR |
| GD25Q32 | PC14=CS | 与 LSE 冲突，硬件悬空 |
| LLCC68 | PG14=CS / PG13=RST / PE2=BUSY / PE6=TXEN / PE5=RXEN | SPI1 + 前端 MXD8621C |
| SPI2 总线 | PB13=SCK / PB14=MISO / PB15=MOSI | 专供 W5500 |
| W5500 | PG7=CS / PG6=INT / PD3=RST | 以太网，当前硬件无响应 |
| SD 卡 | PC8–PC12=SDIO，PD2=CMD，PG8=CD | CMD/DAT 需内部上拉 |
| LCD 片选 | PG12（FSMC_NE4） | 3.5 寸 ILI9486 |
| LCD 命令/数据 | PG0（FSMC_A10） | 数据口偏移 `0x800` |
| LCD 复位 / 背光 | PG15 / PB0（TIM3_CH3） | 背光 20 kHz PWM |
| SRAM 片选 | PG10（FSMC_NE3） | IS62WV51216BLL，16 位 |
| NAND 片选 | PG9（FSMC_NCE2） | W29N01HVSINA |
| FSMC 地址补充 | PD11（A16），PF12–PF15（A6–A9） | SRAM 全片寻址需要 |
| 调试口 | PA13=SWDIO / PA14=SWCLK | ST-LINK |
| 低速晶振 | PC14/PC15 | 32.768 kHz LSE |

> 注：FSMC 数据线与地址线的其余引脚（PD/PE 端口）由 `board_fsmc.c` 统一配置，改动时以该文件为准。
