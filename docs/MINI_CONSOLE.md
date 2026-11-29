# 按键版小控制台（MINI ARCADE）· 已废弃

> **这份文档描述的是旧界面，已于「首页重写」中整体替换。**当前界面是设备面板 + 5 个子页，`app_dino.c` 已删除，请以 `docs/DASHBOARD.md` 为准；下面内容只保留作为历史记录（旧的按键映射思路、Dino 参数、换屏注意事项仍可参考）。

屏幕是 3.5 寸 320×480 的 4 线电阻屏，模块上没有触摸控制芯片，所以整套界面只靠板载 4 个按键操作。
这份文档说明界面层的结构、按键映射、游戏参数，以及换屏/调参时要改哪里。

## 1. 结构

```text
Core/Src/app/app_boot.c   开机动画（芯片图标 + 标题 + 进度条），播完才建主菜单
Core/Src/app/app_keys.c   4 键采样、消抖、按下/松开边沿、长按计时
Core/Src/app/app_ui.c     主菜单、系统信息页、WS2812 彩虹页、按键 -> LVGL keypad、页面切换
Core/Src/app/app_dino.c   Dino Run 小游戏（自己的 screen + 25 ms 定时器）
Core/Src/drivers/board_lvgl.c 只做移植层：lv_init、显示设备、条带刷新、触摸（有就挂）
```

调用顺序（`main.c`）：

```c
Board_LCD_Init();        /* 面板初始化 */
Board_LVGL_Init();       /* lv_init + 显示注册，不建界面 */
App_Keys_Init();         /* 动画里要能按键跳过 */
App_Boot_Start();        /* 开机动画：建屏 + 进场 */
App_Boot_Run();          /* 泵动画，播完或按键跳过才返回 */
App_UI_Init();           /* 按键层 + 主菜单，加载首页 */
App_Boot_Close();        /* 主菜单在前台了，删动画屏 */

for (;;)
{
  App_Keys_Poll();       /* 5 ms 一次采样 */
  App_UI_Process();      /* 蜂鸣器关断、游戏退出收尾 */
  Board_LVGL_Process();  /* lv_timer_handler() */
  HAL_Delay(5);
}
```

### 开机动画（app_boot.c）

| 宏 | 当前值 | 含义 |
| --- | --- | --- |
| `BOOT_INTRO_MS` | 700 | 外框/芯片/标题/副标题淡入的时长 |
| `BOOT_FILL_MS` | 1900 | 进度条从 0 到 100% 的时长（smoothstep 曲线） |
| `BOOT_HOLD_MS` | 320 | 100% 之后的停顿，然后进主菜单 |
| `BOOT_SKIP_MS` | 400 | 这个时间之后任意键可跳过 |
| `BOOT_LED_PEAK` | 24 | 动画期间 WS2812 峰值亮度（1/10 左右） |

改动画只要动这几个宏；配色沿用 `app_ui.c` 的深色底 + 青绿点缀。
注意**不要给带子对象的大容器做 opa 动画**：LVGL v9 会为它申请整块图层缓冲（320×400 约 250 KB），
28 KB 的 LVGL 堆一帧就能力竭。现在所有淡入都是逐个叶子对象做的。

## 2. 按键

| 键 | 引脚 | 有效电平 | 界面角色 | LVGL 键值 |
| --- | --- | --- | --- | --- |
| K1 | PF8 | 低 | 上移 | `LV_KEY_PREV` |
| K2 | PF9 | 低 | 下移 | `LV_KEY_NEXT` |
| K3 | PF10 | 高 | 确认 | `LV_KEY_ENTER` |
| K4 | PF11 | 高 | 返回 | `LV_KEY_ESC` |

`app_keys` 的用法：

```c
App_Keys_IsDown(APP_KEY_OK);            /* 稳定电平 */
App_Keys_TakePress(APP_KEY_BACK);       /* 一次性按下事件，取走即清零 */
App_Keys_TakeAnyPress(&key);            /* 任意键按下，游戏里用这个 */
App_Keys_HoldMs(APP_KEY_OK);            /* 按住时长，做长按功能时用 */
```

消抖规则：连续 2 次采样一致才认电平变化（主循环 5 ms 一次，约 10 ms 生效）。
主循环里每轮都要调用 `App_Keys_Poll()`，否则事件不会产生。

## 3. 无触摸界面的键盘导航

菜单用的是 LVGL 原生方案，没有自己写焦点逻辑：

```c
s_group = lv_group_create();
lv_group_set_wrap(s_group, true);

lv_indev_t *keypad = lv_indev_create();
lv_indev_set_type(keypad, LV_INDEV_TYPE_KEYPAD);
lv_indev_set_read_cb(keypad, Keypad_Read);
lv_indev_set_group(keypad, s_group);
```

`Keypad_Read` 把按键的“按下沿”翻译成一次 `LV_INDEV_STATE_PRESSED`，其余时间返回 `RELEASED`，
这样 `LV_KEY_NEXT/PREV` 会自动在 group 里移焦点，`LV_KEY_ENTER` 会往焦点控件发 `LV_EVENT_CLICKED`。

菜单项的焦点样式是一份 `LV_STATE_FOCUSED` 样式（2 px 青绿描边 + 提亮底色）：

```c
lv_obj_add_style(btn, &s_style_focus, LV_STATE_FOCUSED);
```

进游戏/子页面时把 group 清空（`lv_group_remove_all_objs`），避免看不见的菜单项还在吃按键；
回首页时重新 `lv_group_add_obj` 并 `lv_group_focus_obj(第一个)`。

## 4. 页面

| 页面 | 内容 | 操作 |
| --- | --- | --- |
| 主菜单 | `MINI ARCADE` 标题、上电运行时长卡片、3 个菜单项、底部按键提示 | K1/K2 移焦点，K3 进入 |
| DINO RUN | 像素恐龙、仙人掌、云、地面石子、实时分数、最高分 | K1~K3 起跳；游戏中长按 K4（0.6 s）退出，结束后 K1~K3 重开、K4 直接回菜单 |
| RAINBOW LIGHT | 224×224 色块 + `0xRRGGBB`，同步驱动 WS2812（亮度 1/8） | K4 返回 |
| SYSTEM INFO | 运行时长、ADC 原始值/电压、面板型号分辨率、LVGL 版本、4 键实时状态 | K4 返回 |

`SYSTEM INFO` 里的按键格子会跟着实际按键变亮，用来快速确认 4 个键的极性和接线对不对。

除主菜单外，其余三个页面都是**按需创建、离开即销毁**：`Page_OpenXxx()` 里发现指针为空才 `Build()`，
`App_UI_GoHome()` 里 `lv_obj_delete()` 后把指针清空。这样任何时刻堆里只有「主菜单 + 一个页面」。

## 5. Dino Run

物理与计分参数都在 `app_dino.c` 顶部：

| 宏 | 当前值 | 含义 |
| --- | --- | --- |
| `DINO_GRAVITY` | 1500 | 重力 px/s² |
| `DINO_JUMP_VY` | -520 | 起跳速度，跳高约 90 px，滞空约 0.69 s |
| `DINO_SPEED_START` | 170 | 初始前进速度 px/s |
| `DINO_SPEED_MAX` | 420 | 速度上限 |
| `DINO_SPEED_GAIN` | 0.028 | 每前进 1 px 增加的速度 |
| `DINO_SCORE_PER_PX` | 12 | 每 12 px 记 1 分 |
| `DINO_NIGHT_SCORE` | 250 | 每 250 分切换一次白天/黑天配色 |
| DINO_TICK_MS | 25 | 逻辑帧 40 fps，物理按实际 dt 积分 |
| DINO_EXIT_HOLD_MS | 600 | 游戏中长按 K4 多久退出（防误触） |

想更好跳：把 `DINO_JUMP_VY` 调得更负（如 -600）或把 `DINO_GRAVITY` 调小；
想更简单：把 `DINO_SPEED_START` 降到 140、`DINO_SPEED_GAIN` 降到 0.02。

画面全部由矩形拼成（恐龙 8 块、仙人掌每个 5 块、云每组 2 块），每帧只移动变动的几块，
靠 LVGL 的脏矩形把重绘面积压到 1 万像素以内，320×480 的条带刷新压力很小。

最高分存在 24C02 的 `0x08` 页（8 字节一页一次写完）：

```text
[D][N][O][1]  score_lo score_hi  ~score_lo ~score_hi
```

校验不过（新板、EEPROM 没焊、内容被擦）就按 0 分处理，不会卡死。

## 6. 资源占用（当前构建）

| 项目 | 数值 |
| --- | --- |
| Flash（`.isr_vector + .text + .rodata + .data`） | 约 384 KB / 512 KB |
| 静态 RAM（`.data + .bss`） | 约 45.7 KB / 64 KB |
| LVGL 堆 `LV_MEM_SIZE` | 28 KB |
| 绘图缓冲 | 320 × 20 行 × 2 B = 12.8 KB |
| 剩余 RAM（栈 + malloc） | 约 18 KB |

LVGL 堆实测（`lv_mem_monitor`；控件都是「矩形拼图」风格，单个控件约 170~270 B）：

| 时刻 | 堆余量 |
| --- | --- |
| 建完主菜单（LVGL 内核 + 主菜单） | 14.3 KB |
| 进 SYSTEM INFO | 8.3 KB |
| 进 RAINBOW LIGHT | 13.0 KB |
| 进 DINO RUN（并真实渲染 40 帧） | 4.9 KB |
| 各页面返回主菜单后 | 14.3 KB（无泄漏，碎片率 < 10%） |

拆开看：LVGL 内核（主题、显示、输入设备、组）约 8 KB，主菜单约 6.3 KB，信息页约 6.3 KB，
彩虹页约 1.5 KB，游戏页约 9.7 KB。所以**三个页面常驻 + 游戏页必然超过 28 KB**——
早期版本正是在进游戏时堆耗尽、触发 `LV_ASSERT_MALLOC` 卡死的。加页面请沿用按需创建的做法。

## 7. 上板先确认这几件事

1. **方向**：界面应当竖屏显示，标题在顶部。若上下/左右颠倒，改 `board_lcd_panels.c` 里 ILI9486 的 `madctl`（`0x48`，可试 `0x00 / 0x28 / 0x88 / 0xE8` 等）。
2. **颜色顺序**：如果红蓝反了，给 `madctl` 或 `0x3A` 像素格式改 BGR 位。
3. **按键**：进 `SYSTEM INFO` 逐个按 K1~K4，对应格子必须亮。若 K1/K2 常亮或反相，检查 `board_pins.h` 里 `BOARD_KEYx_ACTIVE_HIGH`。
4. **蜂鸣器**：菜单确认和撞车会响 30/220 ms；如果一直响或完全不响，多半是 `Board_Buzzer_Set` 的有效电平与实际模块相反。
5. **WS2812**：`RAINBOW LIGHT` 页应跟屏幕色块同色。3.3 V 直驱 5 V 灯珠靠的是时序裕量，亮度已经压到 1/8。

## 8. 加新页面

1. 在 `app_ui.c` 里加一条 `Page_xxx_Build()`（`Screen_Create(COL_BG)` 起手），在 `Page_OpenXxx()` 里 `if (s_xxx == NULL)` 才建，并在 `App_UI_GoHome()` 里释放（别塞进 `App_UI_Init`，堆不够）。
2. 菜单项数量改 `UI_MENU_COUNT`，同步补 `s_menu_title/_sub/_badge` 三张表。
3. 页面里要返回就在自己的定时器里判断 `App_Keys_TakePress(APP_KEY_BACK)`，然后调用 `App_UI_GoHome()`。
4. 需要焦点控件（按钮、列表）就 `lv_group_add_obj(s_group, obj)`，不要触摸也能用 K1~K4 操作。
