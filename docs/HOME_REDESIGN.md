# 首页重写方案（Home / Dashboard）

目标：把上电后的第一屏从「MINI ARCADE 游戏机菜单」改成**能看懂这块板子状态的设备仪表盘 + 功能入口**，
并把「进入首页 / 离开子页」的流程从逐页手写改成统一的页注册表，之后加页面不用再改 `GoHome`。

约束前提（都来自当前实测，不是推测）：

- 屏幕 320×480 竖屏，**没有可用触摸**，只有 K1~K4（K1 上、K2 下、K3 确认、K4 返回）。
- 字形只有 montserrat 14 / 20 / 28，**不含中文**，所以屏幕文案继续用英文，中文说明只写在文档和串口日志里。
- LVGL 堆 `LV_MEM_SIZE = 28 KB`，内核约占 8 KB；首页约 7 KB，**任意时刻只允许「首页 + 一个子页」驻留**。
- 唯一硬件 FAIL 是 W5500（`version=0x00`），GD25Q32 未焊接，触摸无控制芯片——这三项不进界面。

## 1. 首页布局

```
┌──────────────────────────────────────┐ y=0
│ STM32F103ZET6               USB ●    │  顶栏 32px
├──────────────────────────────────────┤ y=40
│  01:23:45                            │
│  UPTIME                              │  状态卡 96px
│  ┌────────┬────────┬────────┐        │
│  │ 27.1 C │ 1.65 V │ 4.02 mA│        │  三格指标：温度 / 电位器 / 电流环
│  └────────┴────────┴────────┘        │
├──────────────────────────────────────┤ y=144
│ ▸ SENSORS    TEMP / ADC / 4-20 MA    │  每项 58px，共 5 项
│   STORAGE    W25Q / SD / EEPROM      │
│   RADIO      LORA 470MHZ TX          │
│   LIGHT      WS2812 / BL / BUZZER    │
│   SYSTEM     CLOCK / MEM / KEYS      │
├──────────────────────────────────────┤
│ K1 K2 MOVE   K3 OK                   │  底部提示
└──────────────────────────────────────┘ y=480
```

要点：状态卡里的三个数字是**实时**的（1 s 刷新），不按键也能看出板子在采集；顶栏 USB 圆点跟着插拔变色。
菜单从 3 项变 5 项，正好对应 5 个真实可用的功能域，不塞做不了的东西。

## 2. 功能页与数据来源

| 页面 | 数据来源（全部是现有驱动） | 实测状态 | 交互 |
| --- | --- | --- | --- |
| SENSORS | `Board_DS18B20_*`、`Board_ADC_ReadRaw`、`Board_ADC3_ReadRaw/RawToMilliamp` | 温度、电位器、双路 4-20 mA 全部通过 | 1 s 刷新；K3 把当前三项存进 EEPROM 做一次「标定快照」 |
| STORAGE | `Board_W25Q_ReadId/Read`、`Board_SD_*`、`Board_EEPROM_*` | W25Q `EF4016` 通过；SD 空槽 SKIP；EEPROM 写读回一致 | 显示 W25Q ID、SD 类型/容量/状态；K3 跑一次 4 KB 读写校验 |
| RADIO | `Board_LoRa_Configure/Transmit/GetStatus` | 470 MHz / SF9 / BW125，`irq=0x0001` | K3 发一包 8 字节，显示发送次数、IRQ、耗时 ms |
| LIGHT | `Board_WS2812_SetColor`、`Board_Backlight_SetPercent`、`Board_Buzzer_Set` | 三色循环已验证、背光 20 kHz PWM 通过 | K1/K2 调亮度；K3 切「色轮 / 呼吸 / 单色」；进页短鸣一声 |
| SYSTEM | uptime、`lv_mem_monitor`、`Board_Key_IsPressed`、`Board_USB_GetState` | 全部通过 | 按键监视格子（按哪个亮哪个）、LVGL 堆余量、Flash/RAM 占用、USB 状态 |

**不进界面的**：W5500（硬件无响应）、GD25Q32（U5 悬空 + PC14 冲突 LSE）、触摸（电阻屏无芯片）、RTC（LSE 未启用）。

## 3. 导航层重写（这次真正要改的骨架）

现状问题：`App_UI_GoHome()` 里逐个 `if (s_info) lv_obj_delete(...)`、逐个把成员指针清空；
`Ui_Tick` 里用 `s_page == PAGE_XXX` 分支各写一遍按键处理。加一个页面要改三处，漏一处就是野指针。

改成页注册表：

```c
typedef enum { PAGE_SENSORS, PAGE_STORAGE, PAGE_RADIO, PAGE_LIGHT, PAGE_SYSTEM, PAGE_COUNT } Page_Id;

static lv_obj_t *s_page_obj[PAGE_COUNT];   /* 按需创建，离开即删 */

static lv_obj_t *Page_Build(Page_Id id);   /* 内部 switch，建屏 */
static void      Page_Tick(Page_Id id);    /* 可选：页内有刷新就实现 */
static void      Page_Close(Page_Id id);   /* 默认 lv_obj_delete + 置空 */
```

- `Page_Open(id)`：`s_page_obj[id]` 为空才 `Page_Build`，然后清 group 焦点、`lv_screen_load`、清按键事件。
- `App_UI_GoHome()`：`lv_screen_load(s_home)` → **循环**删除 `s_page_obj[]` 里所有非空项 → 重新把 5 个菜单项加回 group 并聚焦第一项 → 清按键事件 → WS2812 回待机色。
- 只留一个 100 ms `Ui_Tick`：首页刷时钟和三个指标；当前页有 `Page_Tick` 就转发，没有就什么都不做。K4 返回统一在 tick 里判 `App_Keys_TakePress(APP_KEY_BACK)`，不再散落在各页。

这样加第 6 个页面只需要：枚举加一项 + `Page_Build` 加一个 case + 菜单表加一行。

## 4. 数据层（首页要实时，就不能在 UI 里阻塞）

`Board_DS18B20_ReadTemperature()` 内部 `HAL_Delay(750)` 等转换，直接在 200 ms 的 UI 定时器里调，
界面每 750 ms 卡一次（还会把心跳打印挤掉）。所以加一个**协作式采样器**，主循环里每次推进一步：

```
IDLE --(每 1 s)--> START_CONVERT --(等 750 ms)--> READ_SCRATCH --(成功)--> IDLE
                    ※ 只发 0x44，立即返回        ※ 只读 9 字节 + CRC
```

需要在驱动里拆两个函数（旧接口保留为包装，自检阶段 11 继续用）：

```c
uint8_t Board_DS18B20_StartConversion(void);          /* 复位 + SKIP ROM + 0x44，不等待 */
uint8_t Board_DS18B20_ReadScratchpad(float *temp);     /* 复位 + 0xBE + 9 字节 + CRC8 */
uint8_t Board_DS18B20_ReadTemperature(float *temp);    /* = Start + HAL_Delay(750) + Read，兼容 */
```

采样结果放进一个全局快照结构，UI 只读快照：

```c
typedef struct {
  uint32_t uptime_s;
  float    temp_c;      uint8_t temp_valid;
  uint32_t adc_raw;     uint32_t adc_mv;
  uint16_t ch1_raw, ch2_raw;  float ch1_ma, ch2_ma;
  uint8_t  usb_state, usb_ready;
} App_Model;
extern volatile App_Model g_model;
```

ADC 两路、USB 状态各 1 s 采一次（都是微秒级，随便采）；SD/LoRa 只在进页时按需初始化，不常驻。

## 5. 分步实施（每步都能编译+烧录+验收）

| 步 | 内容 | 验收标准 |
| --- | --- | --- |
| 1 | 导航层：页注册表 + `Page_Open/Close` + `GoHome` 循环释放，**视觉不变** | 三个旧页面各进出 20 次，`lv_mem_monitor` 余量稳定 ≥ 13 KB，无 assert |
| 2 | 数据层：`App_Model` + 采样器 + DS18B20 拆分接口 | 串口每秒打一行 temp/adc；界面滑动时心跳不丢帧 |
| 3 | 首页改版：顶栏 + 状态卡 + 5 项菜单 | 温度、电压、电流实时变化；USB 顶栏点随插拔变色 |
| 4 | 五个功能页，按 SENSORS → STORAGE → RADIO → LIGHT → SYSTEM 顺序逐个交付 | 每页单独烧录验证一次，返回后堆余量回到首页值 |
| 5 | EEPROM 存设置（亮度/灯效模式/上次页面）+ 文档更新 | 断电重启后亮度、灯效模式保持 |

## 6. 资源预算

| 项目 | 现在 | 改完预估 |
| --- | --- | --- |
| Flash | 384 KB / 512 KB | +12~16 KB（5 个页面代码），约 396~400 KB |
| 静态 RAM | 45.7 KB / 64 KB | +0.3 KB（快照结构），基本不变 |
| LVGL 堆 | 28 KB | 首页约 7 KB，子页最大约 6 KB（SYSTEM），峰值 ≤ 21 KB，留 7 KB |
| 单页驻留 | 已是 | 保持：只允许「首页 + 当前页」 |

如果 SYSTEM 页真的把堆吃到 26 KB 以上，把 `LV_MEM_SIZE` 抬到 32 KB（RAM 还有 18 KB 余量，够）。

## 7. 风险

1. **DS18B20 750 ms 阻塞** —— 用第 4 节的采样器解决，UI 永不直接调用阻塞接口。
2. **SD 初始化可能阻塞约 1 s**（3 次重试 × 200 ms）—— 进 STORAGE 页先显示 `SCANNING...` 再初始化，串口同步打印结果。
3. **无中文字形** —— 界面全英文；要中文得生成 16 px 常用字库（约 40~60 KB Flash），当前余量 118 KB 能做，但要额外一步。
4. **W5500 / GD25Q / 触摸不可用** —— 页面里只显示「N/A」，不做假数据，也不给入口。
5. **Flash 余量** —— 改完约剩 110 KB，够；再加中文字库就只剩 50~60 KB，要权衡。

## 8. 待确认项（已确认，方案已实施）

1. 首页形态：**采用「仪表盘 + 5 个入口」**（备选的纯列表、保留 ARCADE 均未采用）。
2. Dino 小游戏：**删除**，`app_dino.c/h` 已移除，`app_ui` 内相关引用一并清掉。
3. 界面语言：**全英文**，不加中文字库。

实施完成后，第 5~6 节的实测数据已被实际值取代，最新结论见 `docs/DASHBOARD.md`：Flash `text+data` ≈ 383 KB，`bss` 51.6 KB，首页占 LVGL 堆约 13 KB，最差子页（SYSTEM）占约 6 KB，32 KB 堆下最小余量 4.9 KB。
