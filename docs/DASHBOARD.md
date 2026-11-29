# 设备面板界面（DASHBOARD）

开机动画结束后进入的界面。整体是「一个常驻首页 + 5 个按需构建的子页」，界面文字全英文，操作全部靠 KEY1~KEY4。取代了早期的 `MINI ARCADE` 游戏机菜单（旧记录见 `docs/MINI_CONSOLE.md`，仅作历史参考）。

## 1. 界面结构

```text
┌────────────────────────────────────────┐
│ STM32F103ZET6              ● USB       │  顶栏：型号 + USB CDC 指示点
├────────────────────────────────────────┤
│  00:01:23                              │  运行时长卡（40..140）
│  运行时长                              │
│  ┌──────┐ ┌──────┐ ┌──────┐            │  三格实时指标（84×34）
│  │28.6 C│ │1.65 V│ │12.3mA│            │  DS18B20 / ADC1 PC0 / 4-20 mA CH1
│  └──────┘ └──────┘ └──────┘            │
├────────────────────────────────────────┤
│ [1] 传感器     TEMP / ADC / 4-20MA     │  y=152 + i*60，288×56
│ [2] 存储       W25Q / SD / EEPROM      │
│ [3] 无线       LORA 470MHZ TX          │
│ [4] 灯光       WS2812 / BL / BUZZER    │
│ [5] 系统       CLOCK / MEM / KEYS      │
├────────────────────────────────────────┤
│ K1 K2 MOVE   K3 OK                     │
└────────────────────────────────────────┘
```

首页刷新只改文字，不重建控件：`Home_Refresh()` 每秒按 `App_Model` 快照更新时钟和三格指标；US 状态的圆点由 `usb_ready` 决定颜色。中文标题与“运行时长”使用 W25Q 外部字库（`App_FontRes_Get20/16`），字库烧录见 `docs/EXTERNAL_RESOURCES.md`。

## 2. 页注册表

子页不是一次性全部建好，而是「用的时候建、离开就删」，`app_ui.c` 里只有一张表管这件事：

```c
typedef enum { PAGE_SENSORS, PAGE_STORAGE, PAGE_RADIO, PAGE_LIGHT, PAGE_SYSTEM, PAGE_COUNT } Page_Id;
static lv_obj_t *s_page_obj[PAGE_COUNT];   /* NULL = 未构建 */
```

| 接口 | 作用 |
| --- | --- |
| `Page_Build(id)` | 新建一个 screen 并调用对应 `Xxx_Build(scr)`，返回 screen |
| `Page_Open(id)` | 未构建则先建，然后 `lv_screen_load` 切页、清空 group 焦点、清按键事件 |
| `Page_Close(id)` | `lv_obj_delete` 释放整页并把指针置 NULL，同时清掉该页的 footer 指针 |
| `App_UI_GoHome()` | 切回首页 → **循环关闭所有子页** → 恢复 `SENSORS..SYSTEM` 的 group 焦点到第 1 项 → WS2812 回待机微光 |
| `Ui_Tick()`（100 ms） | 统一处理：footer toast 到期清除、首页刷新、子页里 K4 返回、分派各页 `Xxx_Tick()` |

好处：加一个页面只需在枚举、`Page_Build/Page_Close` 的 switch、`Ui_Tick` 的分派各加一行，`App_UI_GoHome` 不用改（它按 `PAGE_COUNT` 循环释放）。同时 LVGL 堆只需要容纳「首页 + 当前页」。

## 3. 数据层：非阻塞采样

`Board_DS18B20_ReadTemperature()` 内部有 `HAL_Delay(750)`，直接放 UI 里会卡住整屏。所以改成两个原语 + 一个采样器：

- `Board_DS18B20_StartConversion()`：只发 `0x44`，立刻返回
- `Board_DS18B20_ReadScratchpad()`：复位 + `0xBE` + 读 9 字节 + CRC8
- 原来的 `Board_DS18B20_ReadTemperature()` 保留为「两者 + 延时 750 ms」的包装，自检第 11 阶段照旧调用

`app_model.c` 的主循环状态机（`App_Model_Tick()`，由 `main.c` 每轮调用）：

```text
IDLE ──每 1000 ms──> 采 ADC1/ADC3 + 发 DS18B20 转换 ──> WAIT_TEMP
WAIT_TEMP ──800 ms 后──> 读回温度（带 CRC）──> 更新快照 ──> IDLE
```

快照结构 `App_Model`（全局只读，界面直接引用）：

| 字段 | 含义 |
| --- | --- |
| `seq` | 每次采样自增，界面用它判断「有没有新数据」 |
| `uptime_s` | 上电秒数 |
| `temp_valid` / `temp_milli_c` | 温度有效标志 / 毫摄氏度（未接传感器时为 0） |
| `adc_raw` / `adc_mv` | ADC1 PC0 原始码 / 毫伏 |
| `ch1_raw` / `ch2_raw` | ADC3 两路 4-20 mA 原始码 |
| `ch1_micro_a` / `ch2_micro_a` | 换算后的微安（用于 mA 显示与 4 mA 下限判断） |
| `usb_state` / `usb_ready` | USB CDC 状态机 / 是否就绪（首页圆点、SYSTEM 页 USB 行） |

界面侧只读快照并比较 `seq`，不做任何阻塞等待。

## 4. 设置持久化

`app_settings.c` 把界面里能改的三项写进 M24C02 的 `0x20` 槽位（`0x40` 留给 SENSORS 页的标定快照）：

```text
[0] 0xA5  magic
[1] 1     version
[2] led_mode     0=IDLE 1=RAINBOW 2=BREATH 3=SINGLE
[3] led_bright   0..255
[4] backlight    0..100 (%)
[5] chk          0x5A ^ 前 5 字节之和
```

上电 `App_Settings_Load()` 校验 magic/version/chk，任一不过就退回默认值（IDLE / 24 / 100%）。LIGHT 页改动只置 `dirty`，离开该页回到首页时才落盘一次，避免每次按键都写 EEPROM。

## 5. 五个子页

| 页 | 卡片内容 | K3 动作 |
| --- | --- | --- |
| `SENSORS` | DS18B20 温度、ADC1 PC0（电压 + raw）、4-20 mA CH1/CH2（mA，并标出是否低于 4 mA 下限） | 把温度 ×16 原始值 + 三路原始码共 8 字节写 EEPROM `0x40`（标定快照） |
| `STORAGE` | W25Q32 NOR（ID，4 MB）、SD 卡（容量/状态）、EEPROM（256 B 读写）、NAND（ID `EF F1 00 95`，1 Gbit） | 对 NOR 前 4 KB 做读 + CRC32，结果和时间打到 footer |
| `RADIO` | LLCC68 状态码、470 MHz / SF9 / BW125、发送计数、上一次发送结果（`irq`） | `Board_LoRa_Transmit` 发一包测试数据，回填 `TX_DONE` 与耗时 |
| `LIGHT` | 140×140 色块（当前色）、MODE 名称、BRIGHT 数值 | 切换模式；K1/K2 调亮度，色块与 WS2812 同步 |
| `SYSTEM` | UPTIME、CPU（Cortex-M3 72 MHz）、FLASH/RAM、LVGL 版本 9.6.0、PANEL（ILI9486 320×480）、USB CDC 状态；下方 4 个按键格实时显示按下状态 | 无 |

每页底部有 `K4 BACK` 提示行；`SENSORS`/`STORAGE`/`RADIO` 的 footer 兼作操作结果提示（toast，3 s 自动清空）。

## 6. 按键

KEY1~KEY4（PF8~PF11）经 `app_keys` 消抖后，映射到 LVGL keypad 的 `LV_KEY_PREV / NEXT / ENTER / ESC`：

| 键 | 界面含义 |
| --- | --- |
| K1 / K2 | 上 / 下移动焦点（首页选入口；LIGHT 页调亮度；全局焦点切换靠它们） |
| K3 | 确认（进入子页、执行该页动作、切模式） |
| K4 | 返回首页（子页统一在 `Ui_Tick` 里处理，各页不用自己写） |

开机动画期间任意键可跳过（400 ms 之后生效），进入首页后按键才交给 LVGL。

## 7. 资源占用（实测）

| 项 | 数值 |
| --- | --- |
| Flash | `text+data` ≈ 383 KB / 512 KB |
| 静态 RAM | `bss` 51.6 KB（其中 LVGL 堆 32 KB），剩约 12 KB 给栈 |
| LVGL 堆：首页建完 | 余 10.9 KB（首页约占 13 KB） |
| LVGL 堆：最差子页（SYSTEM） | 余 4.9 KB |

`LV_MEM_SIZE` 从 28 KB 提到 32 KB 的原因：SYSTEM 页要建 6 行文字 + 4 个按键格，28 KB 时对象分配失败会触发 LVGL 断言直接卡死。首页的 5 个编号徽章也从「卡片 + 文字」两个对象合成「一个带底色/圆角的 label」，省出约 1 KB。

冒烟测试：`app_ui.c` 顶部 `APP_UI_SMOKE_TEST` 置 1 后，启动时会依次构建五个页面、打印各自堆余量再全部释放（串口 `[SMOKE] page N ok, heap free=...`），正式固件必须置 0。

## 8. 加一个新页面

1. `app_ui.h` 的 `Page_Id` 里加枚举值（放在 `PAGE_COUNT` 之前）
2. 写 `Xxx_Build(lv_obj_t *scr)`，用 `Page_Title()` + `Card()` + `Text()` 搭布局，`s_footer` 指向本页提示行
3. 写 `Xxx_Tick()`，用 `App_Keys_TakePress(APP_KEY_OK)` 取 K3，读写 `App_Model_Get()` 或驱动
4. `Page_Build` / `Page_Close` 的 switch、`Ui_Tick` 的分派各加一行
5. 首页 `s_menu_title` / `s_menu_sub` / `s_menu_badge` 数组各加一项，并把 `UI_MENU_COUNT` 改大（菜单行 y=152 + i*60 会自动排）

不需要动 `App_UI_GoHome`，新增的子页会被循环一并释放。

## 9. 已知限制

- 屏幕是 4 线电阻触摸、模块上没有控制芯片，I2C1 扫不到设备，交互只有 K1~K4（`board_touch` 的 GT911 驱动保留未用）
- W5500 无响应（版本号读回 `0x00`）、GD25Q32（U5 悬空且 PC14 与 LSE 冲突）不在界面里体现
- RTC 未启用（LSE 未接晶振），UPTIME 用 `HAL_GetTick()` 计算，复位即归零
