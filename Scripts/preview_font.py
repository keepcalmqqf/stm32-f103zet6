#!/usr/bin/env python3
"""Render a sample string from assets/font_bank.bin into assets/font_preview.png."""
from pathlib import Path
import struct

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
BANK = ROOT / "assets" / "font_bank.bin"
PREVIEW = ROOT / "assets" / "font_preview.png"
SAMPLE = "中文测试设备面板"


def main() -> None:
    bank = BANK.read_bytes()
    header = struct.unpack_from("<4sIIII", bank, 0)
    assert header[0] == b"WFNT", "bad font bank"
    entry = bank[64:128]
    code_off, code_len, bitmap_off, bitmap_len, cell, _, _, stride = struct.unpack_from(
        "<IIIIHHBB", entry, 0
    )
    glyph_count = struct.unpack_from("<I", entry, 24)[0]

    table = bank[code_off:code_off + code_len]
    codes = {
        struct.unpack_from("<II", table, i * 8)[0]: struct.unpack_from("<II", table, i * 8)[1]
        for i in range(glyph_count)
    }

    image = Image.new("L", (cell * len(SAMPLE), cell), 0)
    pixels = image.load()
    for index, ch in enumerate(SAMPLE):
        gid = codes[ord(ch)]
        base = bitmap_off + gid * stride * cell
        for y in range(cell):
            for x in range(cell):
                byte = bank[base + y * stride + x // 2]
                nibble = (byte >> 4) if x % 2 == 0 else (byte & 0x0F)
                pixels[index * cell + x, y] = nibble * 17

    image.resize((image.width * 4, image.height * 4)).save(PREVIEW)
    print(f"preview: {PREVIEW} ({cell}px x {len(SAMPLE)} glyphs)")


if __name__ == "__main__":
    main()
