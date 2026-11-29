# 外部资源与中文字库

## 结论

资源放在板载 `W25Q32JVSSIQ`（4 MB NOR，SPI1，CS=PC13）里，索引表开机搬到 `IS62WV51216BLL`（1 MB 外部 SRAM，FSMC NE3）。内部 Flash 只保留解码代码和字体对象，不存字库位图；F103 没有 XIP，外部 Flash 仅作数据存储，不用于原地执行代码。

当前字库：**微软雅黑 / GB2312 常用字 6929 个**，16 px 与 20 px 两档 A4（4 bpp）点阵，资源文件约 2.54 MiB，占用 W25Q 前 3 MB 空间。

## 资源库格式

`assets/font_bank.bin`（小端）：

| 区域 | 大小 | 说明 |
| --- | --- | --- |
| Bank header | 64 B | `WFNT`、版本、总长度、字体条目数 |
| Font entries | 2 × 64 B | 码表/位图偏移、字符数、字号、bpp、stride、advance |
| 16 px 码表 | 6929 × 8 B | `uint32 unicode` + `uint32 gid`，按 Unicode 升序 |
| 16 px 位图 | 6929 × 8 × 16 B | A4，每行 8 B，高位在前 |
| 20 px 码表 | 6929 × 8 B | 同上 |
| 20 px 位图 | 6929 × 12 × 20 B | A4，每行 12 B（4 字节对齐） |

字库地址固定从 W25Q `0x000000` 开始。自检阶段 6 的擦写测试放在最后一个 4 KB 扇区 `0x3F0000`，与资源区不冲突。

## 生成字库

依赖：`fonttools`、`pillow`、`pyserial`。

```powershell
python -m pip install --user fonttools pillow pyserial
python Scripts/gen_font_bank.py
python Scripts/preview_font.py   # 可选：生成 assets/font_preview.png 检查字形
```

生成脚本默认使用 `C:\Windows\Fonts\msyh.ttc`。要换字体或改字号，修改 `Scripts/gen_font_bank.py` 顶部的 `FONT_PATH`、`FONTS`。

## 烧录字库到 W25Q

1. 构建并烧录固件（固件里包含 UART1 资源加载器）：

```powershell
cmake --build build/Debug -j4
STM32_Programmer_CLI -c "port=SWD freq=4000" -w build/Debug/stm32-f103zet6.hex -v -s
```

2. 用 UART1（PA9/PA10，115200 8N1）连接主机。本板实测 ST-Link 的虚拟串口 `COM3` 已直连 UART1，无需外接 USB-TTL；运行：

```powershell
python Scripts/prog_font.py --port COM3
```

脚本按 512 B 分包，每包等板子 ACK，最后校验 CRC32。2.6 MB 在 115200 波特下实测约 5 分 14 秒。日志应出现：

```text
[RES] receiving 2660928 bytes
[RES] bank OK len=2660928 crc=XXXXXXXX
```

3. 复位板子，自检应打印：

```text
[06] SPI1/NOR OK W25Q=EF4016 RW=PASS
[13] FONT OK glyphs=6929
```

若显示 `[13] FONT MISSING`，说明资源库未烧录或头校验失败，重跑第 2 步。

## 固件接口

```c
#include "app_font_res.h"

const lv_font_t *f16 = App_FontRes_Get16();
const lv_font_t *f20 = App_FontRes_Get20();
lv_obj_set_style_text_font(label, f20, 0);
lv_label_set_text(label, "传感器");
```

字库未就绪时，这两个接口退回内置 Montserrat 14/20，界面不会崩，但中文会显示为占位符。ASCII、数字仍由 `fallback` 指向 Montserrat，中文标题使用外部字库。

当前界面已使用外部中文字体：首页五个入口标题（传感器 / 存储 / 无线 / 灯光 / 系统）和运行时长卡上的“运行时长”。

## 加载协议与实现位置

| 功能 | 文件 |
| --- | --- |
| W25Q 擦/写/读/校验 | `Core/Src/drivers/board_w25q.c` |
| 资源库解析、码表装载、LVGL 字体回调 | `Core/Src/app/app_font_res.c` |
| UART1 分包烧录器（中断环形缓冲 + ACK 状态机） | `Core/Src/app/app_res_loader.c` |
| 字库生成 / 预览 / 烧录脚本 | `Scripts/gen_font_bank.py`、`preview_font.py`、`prog_font.py` |

UART1 帧格式：`AA 55 01 <len:u32le> <crc32:u32le>`，板子回 `0x06` 后按 512 B 分包发送，每包回 `0x06`；全部发完再回一个最终 `0x06`（成功）或 `0x15`（失败）。

## 约束

- 资源区上限 3 MB（W25Q 共 4 MB，最后 1 MB 留给自检与后续数据）。
- 每个字号的码表最多 8192 个字形（外部 SRAM 每字号分配 64 KB）。
- 中文字形按 4 bpp 解码到 LVGL 的 A8 draw buffer，单字形 SPI 读取 128 B（16 px）或 240 B（20 px）。
- `lv_font_glyph_dsc_t.adv_w` 的单位是像素；资源条目里的 `adv_w` 是 `cell*16` 的 8.4 定点值，回调中必须右移 4 位再写入，否则每个汉字会按 256/320 px 步进，出现巨大字间距并截断。
- 这是数据存储方案，不是代码 XIP；新增功能仍受内部 512 KB Flash 限制。
