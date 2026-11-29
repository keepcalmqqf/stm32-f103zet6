# STM32-F103ZET6 开发板总结

## 原理图

- 原始原理图：`docs/schematic/STM32-F103ZET6开发板.pdf`
- SHA-256：`FE944C0CFA91CD0E841F4334A87597838C7BA31140C9B7CB4A1F0570274C8CE5`
- 原理图共 13 页，覆盖电源、MCU、SRAM、EEPROM、NOR/NAND Flash、SD 卡、小电路、W5500、ESP32-C3、模拟量采集、TFT-LCD 和 LLCC68。

## 芯片与外设

| 类别 | 器件 | 接口/说明 |
| --- | --- | --- |
| 主控 | `STM32F103ZET6` | LQFP144，512 KB Flash，64 KB SRAM |
| 电源 | `MT2492` | 5 V Buck |
| 电源 | `AMS1117-3.3V` | 3.3 V LDO |
| USB 保护 | `SR05` | USB ESD/保护 |
| SRAM | `IS62WV51216BLL-55TLI` | FSMC Bank3 / NE3，16 bit 器件 |
| EEPROM | `M24C02-WMN6TP` | I2C2，PB10/PB11 |
| NOR Flash | `W25Q32JVSSIQ` | SPI1，CS=PC13 |
| NOR Flash | `GD25Q32ESIGR` | SPI1，CS=PC14 |
| NAND Flash | `W29N01HVSINA` | FSMC Bank2 / NCE2 |
| SD 卡 | SDIO 卡座 | PC8-PC12、PD2、PG8 卡检测 |
| 以太网 | `W5500` + `HR911105A` | SPI2，CS=PG7，INT=PG6，RST=PD3 |
| Wi-Fi/BLE | `ESP32-C3FN4` | USART2，PA2/PA3，EN=PE4 |
| LoRa | `LLCC68` + `MXD8621C` | SPI1，CS=PE6，RST=PE2，BUSY=PE5，TXEN=PG13，RXEN=PG14 |
| 显示 | TFT-LCD 40P 接口 | FSMC NE4，RST=PG15，触控 I2C1 |
| 传感器 | `DS18B20` | 单总线，PB1 |
| RGB LED | LED5 / `WS2812` | PG11 |
| 其他 | 蜂鸣器、4 按键、LED-1、LED-3 | PC3、PF11/PF10/PF9/PF8、PA0、PA8 |
| 模拟量 | ADC1_IN10 | PC0，板上有 0-3.3 V / 4-20 mA 采集接口 |

注意：原理图第 3 页标题写的是 SDRAM，但器件型号 `IS62WV51216BLL` 实际是 SRAM。当前原理图中没有找到 CAN/RS485 收发器，也没有板载 USB-UART 芯片。

## 关键引脚

| 功能 | 引脚 |
| --- | --- |
| LED-1 | PA0（低电平点亮） |
| LED-3 | PA8（低电平点亮绿色） |
| W25Q CS | PC13 |
| GD25Q CS | PC14 |
| KEY1-KEY4 | PF11、PF10、PF9、PF8 |
| Buzzer | PC3 |
| DS18B20 | PB1 |
| WS2812 / LED5 | PG11 |
| USART1 | PA9/PA10，115200 |
| USART2 / ESP32 | PA2/PA3 |
| I2C2 EEPROM | PB10/PB11 |
| SPI1 | PA5/PA6/PA7 |
| SPI2 | PB13/PB14/PB15 |
| W5500 | CS=PG7，INT=PG6，RST=PD3 |
| LLCC68 | CS=PE6，RST=PE2，BUSY=PE5，TXEN=PG13，RXEN=PG14 |
| SD CD | PG8 |
| LCD RST | PG15 |
| ESP32 EN | PE4 |
| ADC | PC0 / ADC1_IN10 |

## 工程状态

- 构建系统：CMake + Ninja + `arm-none-eabi-gcc`。
- HAL/CMSIS：来自 `STM32Cube_FW_F1_V1.8.7`。
- 系统时钟：HSE 8 MHz，经 PLL 到 72 MHz。
- 板级驱动按器件拆分为独立的 `board_*.c` / `board_*.h`，位于 `Core/Src/drivers/` 与 `Core/Inc/board/`，由 CMake 通配自动收集。
- 最终固件已通过 ST-LINK 烧录并校验，校验结果 `Download verified successfully`。
- ST-LINK 序列号：`066FFF515471525067245437`。
- 已确认 `COM3` 115200 可以收到完整自检日志和心跳。

## 分阶段自检

自检入口：`Core/Src/main.c`。每阶段先打印 `START`，完成后打印结果；若某阶段卡住，可通过最后一条日志定位故障外设。

当前实测结果：

| 阶段 | 外设 | 结果 |
| --- | --- | --- |
| 01 | UART1 | 通过 |
| 02 | GPIO | 通过 |
| 03 | UART2 / ESP32 EN | 通过，ESP_EN=1 |
| 04 | I2C2 / EEPROM | 通过，写读回 `11 22 33 44` |
| 05 | ADC1 | 通过，原始值约 2110 |
| 06 | SPI1 / W25Q | 通过，ID=`EF4016` |
| 07 | FSMC / SRAM | 通过，当前以 8 位 FSMC 配置读写正确 |
| 08 | W5500 | 初始化不卡死，版本寄存器读数为 `0x00` |
| 09 | LLCC68 | 初始化不卡死，寄存器读数为 `0x00` |
| 10 | NAND | 通过，ID=`EF F1 00 95` |
| 11 | DS18B20 / LED3 / LED5 | DS18B20 检测到器件，LED3 绿色常亮；`WS2812_COLOR_TEST` 默认开启，主循环每秒切换 LED5 红/绿/蓝并通过串口打印。三色显示已验证正常，亮度由 `WS2812_BRIGHTNESS` 宏控制（当前 24） |
| 12 | SDIO / SD | 当前无卡，跳过 |

完成后每 2 秒翻转 PA0 上的 LED-1 并打印 `HEARTBEAT`。

## 已知问题与后续计划

1. **SRAM 位宽**：原理图器件是 16 bit `IS62WV51216BLL`，但当前只有将 FSMC 配成 8 bit 时读写测试稳定通过。16 bit 模式下的 NBL0/NBL1 与地址线配置仍需继续校正。相关代码：`Core/Src/drivers/board_fsmc.c`。
2. **GD25Q32**：目前读 ID 为 `000000`，需要检查 PC14 片选、SPI 模式、WP/HOLD 引脚状态。
3. **W5500**：版本寄存器读数为 `0x00`。W5500 SPI 帧格式应按 `ADDR[15:8] | (CTRL<<3) | OP` 编码，当前驱动仍待修正。
4. **LLCC68**：寄存器读数为 `0x00`，需确认复位释放、BUSY 等待和 SPI 模式。
5. **PC13 用途**：PC13 用于 W25Q 片选，板载 LED-1 使用 PA0；升级旧固件时需注意该引脚映射已修正。
6. **USB-UART**：板上没有 USB-UART 芯片，调试时需外接 USB-TTL 到 `CN1` 的 UART1 接口。
7. **WS2812 固定显示白色（已解决）**：根因是位时序驱动在 `-O2` 下，编译器将 `mul`/`umull` 等计算插入 `SET`/`CLEAR` 之间，使 0 码高电平被拉长到判定边界，本应熄灭的通道被误判为 1，三色混合呈白色。修复措施：预计算高低电平周期数、SET/CLEAR 之间仅保留 DWT 延时循环、T0H 从 400 ns 调整为 300 ns。5 V 供电与 3.3 V MCU 的电平差异会压缩裕量，但实测非根因，未增加硬件电平转换。相关代码：`Core/Src/drivers/board_ws2812.c`。

## 常用命令

```powershell
cmake -S . -B build/Debug -G Ninja
cmake --build build/Debug
STM32_Programmer_CLI -c "port=SWD freq=4000" -w build/Debug/stm32-f103zet6.hex -v -s
```

监听串口：

```powershell
$port = [System.IO.Ports.SerialPort]::new('COM3', 115200)
$port.Open()
```
