#!/usr/bin/env python3
"""Generate the external font bank binary for the STM32F103ZET6 board.

Output: assets/font_bank.bin

Binary layout (little endian):
  header   64 bytes: magic 'WFNT', version, bank_size, font_count, reserved
  entries  2 x 64 bytes: code table / bitmap offsets and metrics
  code tables: uint32 unicode + uint32 glyph id (0-based), sorted by unicode
  bitmaps: fixed-cell A4 (4 bpp) rows, high nibble first, stride aligned to 4

Dependencies: fonttools, pillow
"""
from __future__ import annotations

import struct
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
OUT_PATH = ROOT / "assets" / "font_bank.bin"
FONT_PATH = Path(r"C:\Windows\Fonts\msyh.ttc")
FONT_INDEX = 0

BANK_MAGIC = b"WFNT"
BANK_VERSION = 1
HEADER_SIZE = 64
ENTRY_SIZE = 64
FONTS = ((16, 8), (20, 12))  # (cell_px, bitmap_stride_bytes)


def collect_chars() -> list[int]:
    """GB2312 Hanzi + common CJK/fullwidth punctuation, sorted by codepoint."""
    codes: set[int] = set()
    for cp in range(0x4E00, 0xA000):
        try:
            chr(cp).encode("gb2312")
            codes.add(cp)
        except UnicodeEncodeError:
            pass
    for cp in list(range(0x3001, 0x3040)) + list(range(0xFF01, 0xFF61)):
        codes.add(cp)
    codes.update({0x00B7, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2026})
    return sorted(codes)


def render_glyph(font: ImageFont.FreeTypeFont, ch: str, cell: int) -> Image.Image:
    img = Image.new("L", (cell, cell), 0)
    draw = ImageDraw.Draw(img)
    box = draw.textbbox((0, 0), ch, font=font)
    w = max(1, box[2] - box[0])
    h = max(1, box[3] - box[1])
    x = (cell - w) // 2 - box[0]
    y = (cell - h) // 2 - box[1]
    draw.text((x, y), ch, font=font, fill=255)
    return img


def pack_a4(img: Image.Image, cell: int, stride: int) -> bytes:
    out = bytearray(stride * cell)
    px = img.load()
    for y in range(cell):
        for x in range(cell):
            nibble = px[x, y] >> 4
            idx = y * stride + x // 2
            if x % 2 == 0:
                out[idx] |= nibble << 4
            else:
                out[idx] |= nibble
    return bytes(out)


def align4(value: int) -> int:
    return (value + 3) & ~3


def build_font(codes: list[int], cell: int, stride: int) -> tuple[bytes, bytes, dict]:
    font = ImageFont.truetype(str(FONT_PATH), size=cell, index=FONT_INDEX)
    code_table = bytearray()
    bitmaps = bytearray()
    for gid, cp in enumerate(codes):
        code_table += struct.pack("<II", cp, gid)
        bitmaps += pack_a4(render_glyph(font, chr(cp), cell), cell, stride)
    info = {
        "cell": cell,
        "stride": stride,
        "glyph_count": len(codes),
        "code_len": len(code_table),
        "bitmap_len": len(bitmaps),
    }
    return bytes(code_table), bytes(bitmaps), info


def pad(data: bytes, size: int) -> bytes:
    return data + b"\x00" * (size - len(data))


def main() -> None:
    codes = collect_chars()
    entries: list[tuple[bytes, bytes, dict]] = []
    for cell, stride in FONTS:
        entries.append(build_font(codes, cell, stride))

    offset = HEADER_SIZE + ENTRY_SIZE * len(entries)
    placed: list[tuple[int, int, int, int, dict]] = []
    for code_table, bitmaps, info in entries:
        offset = align4(offset)
        code_off = offset
        offset += info["code_len"]
        offset = align4(offset)
        bitmap_off = offset
        offset += info["bitmap_len"]
        placed.append((code_off, bitmap_off, code_off, bitmap_off, info))

    # Rebuild entries with final offsets.
    entry_bytes = bytearray()
    for code_off, bitmap_off, _, _, info in placed:
        entry = struct.pack(
            "<IIIIHHBBBBIIIII",
            code_off,
            info["code_len"],
            bitmap_off,
            info["bitmap_len"],
            info["cell"],
            info["cell"],
            4,            # bpp
            info["stride"],
            0, 0,         # reserved
            info["glyph_count"],
            info["cell"] * 16,  # adv_w, 8.4 format
            0, 0, 0,      # reserved
        )
        entry_bytes += pad(entry, ENTRY_SIZE)

    header = struct.pack("<4sIIII", BANK_MAGIC, BANK_VERSION, offset, len(entries), 0)
    bank = bytearray(pad(header, HEADER_SIZE) + entry_bytes)
    for (code_off, bitmap_off, _, _, info), (code_table, bitmaps, _) in zip(placed, entries):
        assert len(bank) == code_off, (len(bank), code_off)
        bank += code_table
        while len(bank) % 4:
            bank += b"\x00"
        assert len(bank) == bitmap_off, (len(bank), bitmap_off)
        bank += bitmaps
        while len(bank) % 4:
            bank += b"\x00"

    OUT_PATH.parent.mkdir(parents=True, exist_ok=True)
    OUT_PATH.write_bytes(bank)

    print(f"font: {FONT_PATH}")
    print(f"glyphs: {len(codes)} (GB2312 Hanzi + punctuation)")
    for _, _, _, _, info in placed:
        print(f"  {info['cell']}px: stride={info['stride']} "
              f"code={info['code_len']}B bitmap={info['bitmap_len']}B")
    print(f"bank size: {len(bank)} bytes ({len(bank) / 1024:.1f} KiB)")
    print(f"written: {OUT_PATH}")


if __name__ == "__main__":
    main()
