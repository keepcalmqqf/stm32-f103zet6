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
| SD 卡 | SDIO 卡座 | PC8-PC12、PD2、PG8 卡检测（CD 需上拉） |
| 以太网 | `W5500` + `HR911105A` | SPI2，CS=PG7，INT=PG6，RST=PD3 |
| Wi-Fi/BLE | `ESP32-C3FN4` | USART2，PA2/PA3，EN=PE4 |
| LoRa | `LLCC68` + `MXD8621C` | SPI1，CS=PG14，RST=PG13，BUSY=PE2，TXEN=PE6，RXEN=PE5（第 13 页对照表） |
| 显示 | TFT-LCD 3.5 寸 `ILI9486`，320×480 | 40P 接口，FSMC NE4 16 位并口，RS=A10，RST=PG15，背光=PB0；触摸为 4 线电阻屏，模块无触摸控制芯片 |
| 传感器 | `DS18B20` | 单总线，PC3（18B20-DATA，10k 上拉） |
| RGB LED | LED5 / `WS2812` | PG11 |
| 其他 | 蜂鸣器、4 按键、LED-1、LED-3 | 蜂鸣器 PB1（AO3400A 低边开关）、PF11/PF10/PF9/PF8、PA0、PA8 |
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
| Buzzer | PB1 |
| DS18B20 | PC3 |
| WS2812 / LED5 | PG11 |
| USART1 | PA9/PA10，115200 |
| USART2 / ESP32 | PA2/PA3 |
| I2C2 EEPROM | PB10/PB11 |
| SPI1 | PA5/PA6/PA7 |
| SPI2 | PB13/PB14/PB15 |
| W5500 | CS=PG7，INT=PG6，RST=PD3 |
| LLCC68 | CS=PG14，RST=PG13，BUSY=PE2，TXEN=PE6，RXEN=PE5 |
| SD CD | PG8 |
| LCD 片选 / RS | FSMC_NE4=PG12，FSMC_A10=PG0（16 位并口，数据 D0-D15） |
| LCD RST / 背光 | PG15 / PB0 |
| GT911 触摸（未使用） | I2C1 SCL=PB6、SDA=PB7，INT=PC1，RST=PC2；当前 3.5 寸屏为电阻屏，I2C1 上无设备 |
| ESP32 EN | PE4 |
| ADC1 | PC0 / ADC1_IN10（电位器 0~3.3 V） |
| ADC3 | PF6=ADC3_IN4、PF7=ADC3_IN5（两路 4~20 mA，150 Ω 采样） |
| 背光 PWM | PB0 = TIM3_CH3，20 kHz，0~100% 可调 |
| USB 设备口 | PA12=USB-DP、PA11=USB-DN（USB1 座，经 SR05 ESD + 共模电感），CDC 虚拟串口 |

## 工程状态

- 构建系统：CMake + Ninja + `arm-none-eabi-gcc`。
- HAL/CMSIS：来自 `STM32Cube_FW_F1_V1.8.7`。
- 系统时钟：HSE 8 MHz，经 PLL 到 72 MHz。
- 板级驱动按器件拆分为独立的 `board_*.c` / `board_*.h`，位于 `Core/Src/drivers/` 与 `Core/Inc/board/`，由 CMake 通配自动收集。
- TFT-LCD：3.5 寸 ILI9486（320×480）已点亮，面板通过 `BOARD_LCD_PANEL_FORCE` 固定，RS 用 A10、数据口偏移 `0x800`；读 ID 不可靠，详见“已知问题”。
- 触摸：该屏是 4 线电阻屏，模块上没有触摸控制芯片，LVGL 输入暂由 KEY1~KEY4 模拟点击代替。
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
| 05 | ADC1 / ADC3 | ADC1_IN10 原始值随电位器变化；ADC3 采 PF6/PF7 两路 4~20 mA（空载 0.00 mA） |
| 06 | SPI1 / W25Q | 通过，ID=`EF4016`，末扇区擦/写/读回 `RW=PASS`；GD25Q 已确认未连线，移出自检 |
| 07 | FSMC / SRAM | **通过**：16 位总线，整片 1 MB 棋盘测试 `errors=0` |
| 08 | W5500 | **FAIL**：`version=0x00`；DIAG 显示 CS/RST 空闲高、MISO 上拉能到 1、加下拉变 0、18M/9M/4.5M 三种速率读回全 0、写读回也 0 → 线上没有芯片在驱动，属硬件（未焊/未供电） |
| 09 | LLCC68 | **通过**：`status=0x22 mode=2`；最小发包 `TX OK irq=0x0001`（470 MHz / SF9 / BW125 / -9 dBm / 8 字节） |
| 10 | NAND | 通过，ID=`EF F1 00 95`；MspInit 只配 NAND 自己的脚，不再抢 LoRa/ESP32 |
| 11 | DS18B20 / LED3 / LED5 | DS18B20 用 DWT 做 1-Wire 时序 + 存在脉冲 + CRC 校验，串口打印实际温度；LED3 绿色常亮；LED5 三色显示已验证正常，进入界面后作为待机微光，在 `LIGHT` 页跟随选中的档位变色（亮度 1/8） |
| 12 | SDIO / SD | 卡座 CD 改内部上拉后能正确判断空卡槽（`SKIP no card`）；插卡后按约 391 kHz（`ClockDiv=0xB4`，SDIOCLK=HCLK=72 MHz）做 1 位识别，失败会打印 HAL 错误码 |
| 13 | LCD / LVGL | 通过：3.5 寸 ILI9486 320×480 已点亮。串口先打印 `LCD OK`、`BL 100%`、`PROBE`（总线回读）、`LVGL OK`、`FONT OK glyphs=6929`（或 `FONT MISSING`）、`I2C1 devices`、`TP WIRE`；屏幕点亮后不再做背光渐变和纯色刷屏，第一眼就是约 2.9 s 开机动画（`[BOOT] splash start/done`，任意键可跳过），随后进入设备面板首页（运行时长 + 温度/电压/4-20 mA 三格指标 + 5 个中文入口），详见 `docs/DASHBOARD.md`。触摸无设备，全部用 K1~K4 操作 |
| 14 | USB CDC | 驱动就绪：`init=0`、状态机随主机走（插上数据线后为 `state=3 ready=1`）。未插 USB 线时打印 `state=4`（SUSPENDED），属正常；用 PC 打开对应 COM 口，敲什么回什么 |

完成后每 2 秒翻转 PA0 上的 LED-1 并打印 `HEARTBEAT`。

## 本轮修正（对照原理图）

1. **蜂鸣器和 DS18B20 引脚原来接反了**：第 8 页 `BUZZER-EN` = PB1（AO3400A 栅极），`18B20-DATA` = PC3（H9 插座 + R20 10k 上拉）。`board_pins.h` 已对调，之前“测温度”实际在拨蜂鸣器 MOS 管、“蜂鸣”实际在拉 DS18B20 数据线。
2. **NAND 的 `HAL_NAND_MspInit` 把 PE0~PE15 全配成 FSMC 复用**，把 PE2/PE4/PE5/PE6（LORA-RST / ESP32-EN / LORA-BUSY / LORA-CS）从 GPIO 抢走。现在只配 D0~D7、NOE/NWE/NWAIT、NCE2、ALE/CLE。
3. **`Board_FSMC_Init` 把 PG13/PG14 配成 A24/A25**（板子上是 LORA-TXEN/RXEN），每次刷屏都会带着翻转；同时漏了 A6~A9（PF12~PF15）和 A16（PD11），SRAM 实际只有前 128 字节可信。引脚表已收敛。
4. **DS18B20 驱动重写**：原来用 `HAL_Delay(1)` 当 1 µs，读时隙 1 ms，采样点早过了有效窗口，且从不检查存在脉冲、永远返回成功。现在用 DWT 计数做 µs 级时序，加存在脉冲判断和 Dallas CRC8。
5. **W5500 / LLCC68 驱动**按芯片手册修正（见下）。
6. **性能**：LCD 写时序 111 ns → 69 ns；LVGL 绘图缓冲从 19.2 KB 降到 12.8 KB（条带 12 → 20 行）；刷屏循环 8 像素展开；LVGL 关掉未用的像素格式，Flash 从约 396 KB 降到约 333 KB，静态 RAM 从约 50.8 KB 降到约 44.3 KB。

## 第二轮修正（上板实测后）

1. **LLCC68 的 CS/RST/BUSY 与 TXEN/RXEN 整体错位**：第 13 页右下角的「网络 ↔ MCU 引脚」对照表写明 `LORA-CS=PG14`、`LORA-RST=PG13`、`LORA-BUSY=PE2`、`LORA-TXEN=PE6`、`LORA-RXEN=PE5`，旧代码写的是 PE6/PE2/PE5/PG13/PG14。因为 RXEN 在板上经 R58 上拉到 3V3，旧代码读“BUSY”实际读到的是 RXEN 的高电平，所以永远超时。改完后 `status=0x22`、`mode=2`（STDBY_RC）一次点亮。复位后的 BUSY 等待窗口同时从 50 ms 放宽到 200 ms。
2. **SD 卡检测（CD）极性配错**：`GPIO_Init` 里 SD_CD 沿用了 KEY3/4 的**下拉**，空卡槽也读成 0，导致每次都当“有卡”去初始化并报 `status=1`。改成上拉（触点接 GND，插入=0/空=1），现在空卡槽直接 `SKIP no card`。
3. **SDIO 总线加了内部上拉**：板上 CMD/DAT 没有外部上拉，识别阶段必然 CRC 错；PC8~PC12、PD2 改为 `GPIO_PULLUP`，并在每次重试前 `HAL_SD_DeInit` 把状态清回 RESET。
4. **自检加了分层诊断行**：`[08] DIAG`（CS/RST 电平、MISO 上下拉探针、三种 SPI 速率读版本、写读回）与 `[09] DIAG`（CS/RST 电平、BUSY 上下拉探针、复位后 BUSY、慢速 GetStatus），失败时不用猜是代码还是硬件。

## 第三轮修正（补齐缺失驱动）

1. **ADC3 双路 4~20 mA**：`board_adc.c` 新增 `Board_ADC3_Init/ReadRaw/RawToMilliamp`。F103 的 ADC 在扫描模式下只在整组结束置 EOC，逐通道读会卡死，所以改成"单通道 + 每次换通道"。换算按 150 Ω 采样电阻，`I(mA) = V/150*1000`。
2. **ADCCLK 一直是 36 MHz**：`SystemClock_Config` 从没配过 ADCPRE，默认 PCLK2/2 = 36 MHz，超过 F103 的 14 MHz 上限（ADC1 之前能用纯属侥幸）。已改成 `/6 = 12 MHz`。
3. **背光 PWM**：新增 `board_backlight.c`，PB0 交给 TIM3_CH3，PSC=0/ARR=3599 → 20 kHz，`Board_Backlight_SetPercent()` 0~100% 可调；`Board_LCD_Backlight()` 保留兼容，内部走 PWM。
4. **LLCC68 最小收发**：`board_lora.c` 新增 `Board_LoRa_Configure()`（Standby→DC-DC→镜像校准→频点→PacketType→PA→调制/包参数→DIO 映射）与 `Board_LoRa_Transmit()`（写 FIFO→SetTx→轮询 IRQ），实测 `irq=0x0001`（TX_DONE）。

## 第四轮：USB CDC（虚拟串口）

1. **ST 官方 USB Device Library 落地**：工程原来只有 HAL 的 PCD/LL_USB，缺 Middlewares 层。现按官方包 `stm32-mw-usb-device` v2.11.7 引入 `Core`（usbd_core/ctlreq/ioreq）与 `Class/CDC`，放在 `Middlewares/ST/STM32_USB_Device_Library/`。注意官方库用 `#ifdef USE_USBD_COMPOSITE` 判断复合模式，`usbd_conf.h` 里**不能**定义这个宏（哪怕值是 0），否则会切到带 `ClassId` 的另一套接口。
2. **胶水层**：`Core/Src/usb/usbd_conf.c` 负责 HAL PCD 适配（USB 时钟、PA11/PA12 设为 AF_PP、`USB_LP_CAN1_RX0_IRQn`、F1 的 PMA 手工分配 0x18/0x58/0x98/0xD8/0x118），`usbd_desc.c` 出设备描述符与字符串（序列号取芯片 96 bit UID，多板并存不会抢同一个 COM 口号）。VID/PID 用 ST 的 `0483:5740`，Win10/11 自动挂 `usbser.sys`，免装驱动。
3. **应用层**：`board_usb_cdc.c` 提供 `Board_USB_Init/IsReady/Read/Write/WriteBlocking/RxCount`，接收走 256 B 环形缓冲（中断里只搬运），发送按 64 B 端点包分片并自动补 ZLP。主循环里做回环：PC 端敲什么，虚拟串口回什么。
4. **踩坑**：`hpcd_USB_FS.pData` 必须指回 `USBD_HandleTypeDef`，只设 `pdev->pData` 的话主机一发复位，HAL 回调就拿空指针去访问状态机，表现为自检停在 `[14] USB CDC START` 之后不动。
5. **验证**：`[14] USB CDC init=0`；没插 USB 数据线时 `state=4`（SUSPENDED）属正常，插上后 `HEARTBEAT` 里会变成 `usb_state=3 ready=1`，PC 设备管理器多出 `USB 串行设备 (COMx)`，回环可用。

## 已知问题与后续计划

1. **SRAM 位宽（已通过）**：硬件是 16 位 `IS62WV51216BLL`（第 3 页，A0~A18、NBL0→UB#、NBL1→LB#）。改成 16 位总线并补齐 A6~A9/A16~A18 后，上板整片 1 MB 棋盘测试 `errors=0`。注意该页 UB#/LB# 与 NBL0/NBL1 是交叉接的，半字访问没影响，将来做字节访问要自己换序。
2. **GD25Q32（硬件缺线，不再处理）**：第 5 页 U5 的 8 个脚全部悬空，PC14 还接着 32.768 kHz LSE 晶振，读不到 ID 是必然结果。要用得改板飞线。
3. **W5500（软件侧已正确，硬件无响应）**：SPI 帧已改为 4 字节 `addrH addrL ctrl data`，控制字 = `BSB<<3 | RWB`，版本寄存器读 `0x0039`。实测 `version=0x00`，且 DIAG 显示：CS=PG7 空闲高、RST=PD3 空闲高、MISO(PB14) 内部上拉读到 1、内部下拉读到 0（说明线上没有芯片驱动）、18 MHz/9 MHz/4.5 MHz 三种速率全读 0、向 `0x001E` 写 0xA5 读回仍是 0。软件能做的都做了，下一步只能查硬件：量 U7 的 VDD(28 脚)/AVDD 是否 3.3 V、芯片是否焊上、PG7 与 U7 的 SCSn(32 脚) 是否导通。
4. **LLCC68（已通过）**：引脚按第 13 页对照表重排后一次点亮，`GetStatus=0x22`、模式 2（STDBY_RC）。后续要发包时，TXEN/RXEN 也已经是 PE6/PE5，可直接按 SX126x 手册写 SetStandby → SetPacketType → SetRfFrequency 流程。
5. **PC13 用途**：PC13 用于 W25Q 片选，板载 LED-1 使用 PA0；升级旧固件时需注意该引脚映射已修正。
6. **USB-UART**：板上没有 USB-UART 芯片。调试可以走 UART1（外接 USB-TTL 到 `CN1`），也可以直接用板载 USB1 口的 CDC 虚拟串口（见「第四轮：USB CDC」）。
7. **WS2812 固定显示白色（已解决）**：根因是位时序驱动在 `-O2` 下，编译器将 `mul`/`umull` 等计算插入 `SET`/`CLEAR` 之间，使 0 码高电平被拉长到判定边界，本应熄灭的通道被误判为 1，三色混合呈白色。修复措施：预计算高低电平周期数、SET/CLEAR 之间仅保留 DWT 延时循环、T0H 从 400 ns 调整为 300 ns。5 V 供电与 3.3 V MCU 的电平差异会压缩裕量，但实测非根因，未增加硬件电平转换。相关代码：`Core/Src/drivers/board_ws2812.c`。
8. **LCD 读 ID 不可靠（已绕过）**：本板用 `0xD3` 读 ID，回读值等于刚写入的命令字节（例如 `0xD3D3`），说明读通路拿不到控制器响应，而写通路正常。现在固定 `BOARD_LCD_PANEL_FORCE = ILI9486` 直接走初始化表；换屏时改回 `BOARD_LCD_PANEL_AUTO`，并看串口 `PROBE` 行判断故障：回读等于写入说明总线上没人驱动，A10 与 A16 两组回读不同说明 RS 实际不是 A10。相关代码：`board_lcd.c`、`board_lcd_panels.c`。
9. **触摸未解决**：3.5 寸模块是 4 线电阻屏，没有 GT911 类控制芯片，I2C1 扫不到任何设备（`TP WIRE` 可看 SCL/SDA 是否被模块上拉）。当前界面全部由 KEY1~KEY4 操作（LVGL `LV_INDEV_TYPE_KEYPAD` + `lv_group`，见 `docs/DASHBOARD.md`），不依赖触摸。后续二选一：ADC 采 X+/Y+ 做四线电阻坐标，或外接 XPT2046 小板（SPI）。`board_touch.c` 里的 GT911 驱动与扫描/诊断接口暂时保留。
10. **扫描方向与颜色**：ILI 系列 `madctl` 当前 `0x48`（竖屏 320×480）。上下或左右翻转就改这一个字节（`0x00/0x20/0x40/0x60/0x80/0xA0/0xC0/0xE0`）；红蓝反了再加 `0x08`（BGR）。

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


