# LVGL 集成说明（STM32F103ZET6）

本文记录本工程接入 LVGL 9.6 的方式、硬件依据、内存预算和后续换屏方法。

## 1. 结果概览

- 中间件：LVGL `v9.6.0`（`lvgl` 仓库最新稳定版），源码放在 `Middlewares/lvgl/`，由 CMake 编译成静态库 `lvgl`。
  v9 起公共头文件移到 `Middlewares/lvgl/include/lvgl/`，根目录的 `lvgl.h` 只是转发壳，包含路径需要同时给出 `Middlewares/lvgl`、`.../include`、`.../include/lvgl`。
- 显示驱动：`board_lcd` 从原来的空壳补齐为完整的 8080 并口屏驱动（FSMC NE4 / 16 bit）。
- 实际屏幕：3.5 寸 `ILI9486`，320×480，已点亮。`board_lcd.h` 里 `BOARD_LCD_PANEL_FORCE` 固定为 `ILI9486`，不走读 ID 自动识别（本板读 ID 回读值等于命令字节，不可用）。
- 移植层：`board_lvgl` 只负责 tick、显示刷新回调和输入设备注册（触摸芯片存在才挂），不建界面；界面在 `Core/Src/app/app_ui.c` 里按按键操作来搭，详见 `docs/MINI_CONSOLE.md`。
- 输入：该屏是 4 线电阻触摸，模块上没有触摸控制芯片，I2C1 扫不到设备。`board_touch` 的 GT911 驱动与 I2C1 扫描/上拉诊断保留备用；LVGL 当前的点击输入由 KEY1~KEY4 模拟。
- 构建结果：Flash 约 396 KB / 512 KB；静态 RAM 约 50.8 KB / 64 KB，剩余约 11 KB 作为栈空间。

## 2. 硬件依据（原理图 `docs/schematic/STM32-F103ZET6开发板.pdf`）

| 信号 | 引脚 | 说明 |
| --- | --- | --- |
| FSMC_D0 ~ D15 | PD/PE 复用 | 16 位数据总线 |
| FSMC_NE4 | PG12 | 片选，基地址 `0x6C000000` |
| FSMC_A10 | PG0 | RS（0 命令 / 1 数据） |
| FSMC_NWE / NOE | PD5 / PD4 | 写 / 读使能 |
| LCD-RST | PG15 | 复位，低有效 |
| LCD-BG | PB0 | 背光，高电平点亮 |
| 触摸电极 | 屏排线 X+/X-/Y+/Y- | 4 线电阻屏，模块无控制芯片 |
| GT-INT / GT-RST | PC1 / PC2 | 原理图引出，本屏未使用 |
| I2C1-SCL / SDA | PB6 / PB7 | 原 GT911 触摸总线，当前扫描无设备 |

16 位总线下 FSMC 内部地址右移一位，`HADDR[n+1]` 对应 `FSMC_A[n]`，因此 `RS=A10` 的数据口偏移是 `1 << 11 = 0x800`：

```c
#define BOARD_LCD_BASE 0x6C000000U
#define BOARD_LCD_REG  (*(volatile uint16_t *)(BOARD_LCD_BASE))
#define BOARD_LCD_DATA (*(volatile uint16_t *)(BOARD_LCD_BASE + (1UL << 11)))
```

## 3. 代码结构

| 文件 | 作用 |
| --- | --- |
| `Core/Src/drivers/board_lcd.c` | FSMC/GPIO/复位/背光、控制器识别、开窗与填充 |
| `Core/Src/drivers/board_lcd_panels.c` | 各控制器初始化序列（ILI9341 / ILI9488·9486 / NT35510） |
| `Core/Src/drivers/board_lvgl.c` | LVGL 初始化、刷新回调、触摸输入（有就挂），不建界面 |
| `Core/Src/drivers/board_touch.c` | GT911 触摸驱动 + I2C1 扫描/上拉诊断（当前屏无触摸芯片，保留备用） |
| `Core/Inc/lv_conf.h` | LVGL 裁剪配置（v9 格式） |
| `Middlewares/lvgl/` | LVGL 9.6.0 源码 |

调用顺序（`main.c` 阶段 13）：

```c
if (Board_LCD_Init() == 0U)          /* FSMC + 面板初始化 */
{
  Board_LCD_BusProbe(lcdProbe);       /* 命令/数据口与 A10、A16 偏移回读，打印诊断 */
  Board_LCD_DisplayTest();            /* 背光闪两下 + 红/绿/蓝刷屏 */
  if (Board_LVGL_Init() == 0U)        /* lv_init + 显示/输入注册 + 示例界面 */
  {
    lvglReady = 1U;
  }
}

for (;;)
{
  if (lvglReady != 0U)
  {
    Board_LVGL_Process();            /* 即 lv_timer_handler() */
  }
}
```

## 4. v9 移植要点（与 v8 的差异）

| 项目 | v8.3 写法 | v9.6 写法 |
| --- | --- | --- |
| tick | `LV_TICK_CUSTOM` 宏 + `HAL_GetTick()` | `lv_tick_set_cb(Tick_GetCallback)` |
| 显示设备 | `lv_disp_drv_init` / `lv_disp_drv_register` | `lv_display_create(w, h)` + `lv_display_set_flush_cb` + `lv_display_set_buffers` |
| 刷新完成 | `lv_disp_flush_ready(drv)` | `lv_display_flush_ready(disp)` |
| 刷新回调 | `lv_disp_drv_t *` + `lv_color_t *` | `lv_display_t *` + `uint8_t *px_map` |
| 输入设备 | `lv_indev_drv_init` / `lv_indev_drv_register` | `lv_indev_create` + `lv_indev_set_type` + `lv_indev_set_read_cb` |
| 当前屏幕 | `lv_scr_act()` | `lv_screen_active()` |
| 按钮 | `lv_btn_create()` | `lv_button_create()` |
| 主动发事件 | `lv_event_send(obj, code, param)` | `lv_obj_send_event(obj, code, param)` |

另外两点在 v9 里必须注意：

1. `LV_COLOR_DEPTH` 已被 `LV_COLOR_FORMAT_DEFAULT` 取代，本工程用 `LV_COLOR_FORMAT_RGB565`。
2. 绘图缓冲按**字节**给，且要与 `LV_DRAW_BUF_ALIGN`（默认 4）对齐。v9 在 `PARTIAL` 模式下按“整屏宽 × N 行”切片渲染，所以 12 行条带仍然是 `800 × 12 × 2 = 19200` 字节，`px_map` 行间连续，可直接当 `uint16_t *` 交给 LCD 驱动。

## 5. 内存预算

| 项目 | 大小 | 说明 |
| --- | --- | --- |
| LVGL 堆 `LV_MEM_SIZE` | 28 KB | `Core/Inc/lv_conf.h`，控件与样式都从这里分配 |
| 绘图缓冲 | 800 × 12 × 2 = 19.2 KB（上限） | 单缓冲、按 12 行条带刷新；当前 320 宽只用 7.7 KB |
| 其他 `.data/.bss` | 约 3 KB | 原有自检代码 + 驱动状态 |
| 合计 | 约 50.8 KB | 剩余约 11 KB 给栈 |

绘图缓冲按屏宽动态使用：240/320/480 宽的屏幕只用前 `width * 12` 个像素，静态占用上限仍是 800 宽。

图层缓冲（`LV_DRAW_LAYER_SIMPLE_BUF_SIZE`）限制在 4 KB，只在控件 `opa < 255` 或做缩放/旋转时临时申请；申请失败 LVGL 会自动降级，不影响常规界面。

刷新时每次最多传 12 行，一次 `Board_LCD_BlitRect()` 完成开窗和像素搬运，没有 DMA：

- 800×480 整屏刷新约 32 ms（16 位 FSMC 写周期约 5 个 HCLK），320×480 约 13 ms。
- LVGL 默认刷新周期 30 ms（`LV_DEF_REFR_PERIOD`），局部刷新足够流畅。

## 6. 屏幕识别与换屏

`board_lcd.h` 里有两个宏：

```c
#define BOARD_LCD_PANEL_FORCE   BOARD_LCD_PANEL_ILI9486  /* 当前 3.5 寸屏，固定不走识别 */
#define BOARD_LCD_FALLBACK_PANEL BOARD_LCD_PANEL_ILI9486
```

`FORCE` 不等于 `AUTO` 时直接按该面板初始化，`Board_LCD_GetId()` 返回初始化表里登记的值（ILI9486 → `0x9486`），完全不读 ID。

改回 `BOARD_LCD_PANEL_AUTO` 时才走自动识别：

1. 写 `0xD3` 读 ID4，匹配 `0x9341 / 0x9486 / 0x9488`；
2. 否则解锁 NT35510 扩展命令集，读 `0xC500 / 0xC501`，匹配 `0x5510 / 0x8000`；
3. 都不匹配时使用 `BOARD_LCD_FALLBACK_PANEL`。

本板读 ID 不可靠：`0xD3` 之后的回读值会等于刚写入的命令字节（日志里出现 `id=0xD3D3`），说明控制器没有驱动数据线，读到的是命令口电平。因此阶段 13 增加了 `PROBE` 和刷屏自检，看这几点定位：

- `cmd` / `dat` 回读等于写入值（`0x1234` / `0x5A5A`）→ 总线上没有器件响应读；
- `A10` 与 `A16` 两组 `0xD3` 回读不同 → RS 实际不是 A10，需要改地址偏移；
- 背光闪但刷不出颜色 → 背光和供电正常，问题在 FSMC/RS/初始化序列；
- 背光完全不闪 → 模块没供电、没插好或背光极性反了（`BOARD_LCD_BACKLIGHT_ACTIVE_HIGH`）。

串口输出格式：

```text
[13] LCD OK id=0x9486 panel=ILI9486 320x480
[13] PROBE cmd=.... dat=.... A10=....,.... A16=....,....
[13] LVGL OK touch=0
[13] I2C1 devices=0
[13] TP WIRE scl=... sda=... (1=有上拉/接着 0=悬空)
```

换屏时把 `BOARD_LCD_PANEL_FORCE` 改成对应枚举（或 `AUTO`）；分辨率超过 800×480 还要同步改 `BOARD_LCD_MAX_WIDTH` / `BOARD_LCD_MAX_HEIGHT`，绘图缓冲按这两个上限分配。

## 7. 需要按实物确认的三个点

1. **扫描方向**：`board_lcd_panels.c` 中每个面板的 `madctl`（ILI 写 `0x36`，NT35510 写 `0x3600`）。
   当前 ILI 系列取 `0x48`（竖屏 320×480），NT35510 取 `0x60`（横屏 800×480）。
   如果显示上下/左右翻转，改这一个字节即可（`0x00 / 0x20 / 0x40 / 0x60 / 0x80 / 0xA0 / 0xC0 / 0xE0`）。
2. **颜色顺序**：如果红蓝反了，给 `madctl` 加上 `0x08`（BGR 位）。
3. **背光极性**：`board_pins.h` 的 `BOARD_LCD_BACKLIGHT_ACTIVE_HIGH`，默认高电平点亮；屏幕不亮先把它改成 0 试一次。

## 8. 触摸现状与可选方案

该 3.5 寸模块是 4 线电阻触摸，玻璃上只有 X+/X-/Y+/Y- 四根电极，没有 GT911 一类 I2C 控制器，所以 I2C1 扫描结果恒为 0，`TP WIRE` 可用于确认 SCL/SDA 是否被模块上拉（悬空说明排线没通或模块没有上拉）。

当前界面交互用 KEY1~KEY4（PF8~PF11，见 `app_keys.c`，2 次采样去抖），走 LVGL 的 `LV_INDEV_TYPE_KEYPAD` + `lv_group`，不需要触摸。

后续二选一：

- **ADC 四线采样**：X+ / Y+ 接两路 ADC（板上有 ADC1_IN10/PC0，另一路需另找引脚），X- / Y- 用 GPIO 推挽驱动，分两次测 X、Y 坐标。成本最低，需要自己写采样与小滤波。
- **外接 XPT2046**：SPI 触摸小板，驱动简单、坐标稳定，需要占用 SPI 与一根中断线。

`board_touch.c` 里 GT911 的初始化、扫描、读点接口先保留，换成 GT911 屏时可直接用。

## 9. 已知限制

- 只实现了 ILI9341、ILI9488/9486、NT35510 三种初始化序列；若排线是 SSD1963（ID `0x5761`）或其它控制器，需要补一张初始化表。
- GT911 驱动按 800×480 坐标直接送给 LVGL。将来换回 GT911 屏且面板是 320×480 时，需要在 `Touch_ReadCallback` 里按比例缩放。
- 屏幕缓冲放在内部 SRAM，没有使用板载 IS62WV51216；原因是此前 16 位 FSMC 模式尚不稳定，先保证图形链路可靠。
- v9 比 v8 代码量大（Flash 从约 244 KB 增至约 377 KB），原因是 v9 渲染管线、字体与控件实现更重；512 KB Flash 仍有约 135 KB 余量。

## 10. 验证

```powershell
cmake -S . -B build/Debug -G Ninja
cmake --build build/Debug
STM32_Programmer_CLI -c "port=SWD freq=4000" -w build/Debug/stm32-f103zet6.hex -v -s
```

当前构建：Flash 385808 B（约 377 KB / 512 KB），`.bss` 43088 B（约 42 KB / 64 KB）。

上电后串口 115200 应依次出现 01~13 阶段日志。阶段 13 的屏幕表现是：背光闪两下 → 红、绿、蓝各 200 ms → 进入 `MINI ARCADE` 主菜单（运行时长卡片 + 3 个菜单项）。K1/K2 移焦点、K3 进入、K4 返回，串口打印 `[APP] mini arcade ready (K1-K4)`。

