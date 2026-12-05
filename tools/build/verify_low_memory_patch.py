#!/usr/bin/env python3
"""Verify the preserved v0.3.1 binary patch without modifying either input."""
import argparse
import hashlib
from pathlib import Path
import struct

STOCK = "8fad0fc5c9b234499a7fd3316087fd56d9bd7598cd269684e425ea9e8e070219"
PATCHED = "ba27a737f0d6b7c2cc724d5ac229d9d647c1a2afba377b13afb0f4c99a358aff"
PATCHES = [(0xB0E30, 20000, 2000), (0xFA380, 10000, 1000), (0xFA384, 160000, 16000)]

def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("stock", type=Path)
    ap.add_argument("patched", type=Path)
    args = ap.parse_args()
    stock, patched = args.stock.read_bytes(), args.patched.read_bytes()
    if hashlib.sha256(stock).hexdigest() != STOCK:
        raise SystemExit("Stock binary SHA-256 does not match upstream v0.3.1")
    if hashlib.sha256(patched).hexdigest() != PATCHED:
        raise SystemExit("Patched binary SHA-256 does not match the hardware reference")
    expected = bytearray(stock)
    for offset, before, after in PATCHES:
        if struct.unpack_from("<I", stock, offset)[0] != before:
            raise SystemExit(f"Unexpected value at {offset:#x}")
        struct.pack_into("<I", expected, offset, after)
        print(f"{offset:#08x}: {before} -> {after}")
    if expected != patched:
        raise SystemExit("Binary contains changes beyond the three GC constants")
    print("PASS: exactly the three GC constants changed; all other bytes match")

if __name__ == "__main__":
    main()
