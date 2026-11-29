#!/usr/bin/env python3
"""Program assets/font_bank.bin into W25Q through UART1.

Firmware protocol:
  host -> AA 55 01 <len:u32le> <crc32:u32le>
  dev  -> ACK
  loop: host -> 512-byte chunk; dev -> ACK
  dev  -> ACK (final OK) or NACK (CRC/program failure)
"""
from __future__ import annotations

import argparse
import struct
import sys
import time
import zlib
from pathlib import Path

import serial

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_BANK = ROOT / "assets" / "font_bank.bin"
SYNC = bytes((0xAA, 0x55, 0x01))
ACK = 0x06
NACK = 0x15
CHUNK = 512


def wait_reply(port: serial.Serial, timeout: float) -> int:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        data = port.read(1)
        if not data:
            continue
        if data[0] in (ACK, NACK):
            return data[0]
    raise TimeoutError("no ACK/NACK from board")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True, help="UART1 COM port, e.g. COM3")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--file", type=Path, default=DEFAULT_BANK)
    args = parser.parse_args()

    data = args.file.read_bytes()
    crc = zlib.crc32(data) & 0xFFFFFFFF
    print(f"file={args.file} size={len(data)} crc={crc:08X}")

    with serial.Serial(args.port, args.baud, timeout=2) as port:
        port.reset_input_buffer()
        port.write(SYNC + struct.pack("<II", len(data), crc))
        reply = wait_reply(port, 10)
        if reply == NACK:
            print("board rejected the header")
            return 1
        print("header ACK, streaming...")

        total = 0
        while total < len(data):
            chunk = data[total:total + CHUNK]
            port.write(chunk)
            reply = wait_reply(port, 10)
            if reply == NACK:
                print(f"program failed at offset {total}")
                return 1
            total += len(chunk)
            if total % (CHUNK * 32) == 0:
                print(f"  {total}/{len(data)}")

        final = wait_reply(port, 10)
        if final == ACK:
            print("done: font bank programmed and verified")
            return 0
        print("done: CRC mismatch on board")
        return 1


if __name__ == "__main__":
    sys.exit(main())
