#!/usr/bin/env python3
"""Builds & runs the Native Vulkan 1.3 headless QA harness on Lavapipe and converts PPM captures to PNG."""

import pathlib
import struct
import subprocess
import sys
import zlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
BUILD_DIR = ROOT / "native-qa" / "build"
OUT_DIR = ROOT / "test-artifacts" / "native-vulkan"


def ppm_to_png(ppm_path: pathlib.Path, png_path: pathlib.Path) -> None:
    data = ppm_path.read_bytes()
    header_end = 0
    tokens: list[bytes] = []
    i = 0
    while len(tokens) < 4:
        while i < len(data) and data[i] in b" \t\r\n":
            i += 1
        if data[i : i + 1] == b"#":
            while i < len(data) and data[i] != 10:
                i += 1
            continue
        start = i
        while i < len(data) and data[i] not in b" \t\r\n":
            i += 1
        tokens.append(data[start:i])
    header_end = i + 1
    assert tokens[0] == b"P6"
    w, h = int(tokens[1]), int(tokens[2])
    rgb = data[header_end:]
    assert len(rgb) == w * h * 3

    raw = bytearray()
    stride = w * 3
    for y in range(h):
        raw.append(0)
        raw.extend(rgb[y * stride : (y + 1) * stride])

    def chunk(tag: bytes, payload: bytes) -> bytes:
        crc = zlib.crc32(tag + payload) & 0xFFFFFFFF
        return struct.pack(">I", len(payload)) + tag + payload + struct.pack(">I", crc)

    ihdr = struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)
    png = (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", ihdr)
        + chunk(b"IDAT", zlib.compress(bytes(raw), level=6))
        + chunk(b"IEND", b"")
    )
    png_path.write_bytes(png)
    ppm_path.unlink(missing_ok=True)


def main() -> int:
    subprocess.run(["python3", str(ROOT / "scripts" / "compile_shaders.py")], check=True)
    subprocess.run(
        ["cmake", "-S", str(ROOT / "native-qa"), "-B", str(BUILD_DIR), "-G", "Ninja"],
        check=True,
    )
    subprocess.run(["cmake", "--build", str(BUILD_DIR), "--parallel"], check=True)
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    subprocess.run([str(BUILD_DIR / "ie10_vulkan_qa"), str(OUT_DIR)], check=True)

    converted = 0
    for ppm in sorted(OUT_DIR.glob("*.ppm")):
        png = ppm.with_suffix(".png")
        ppm_to_png(ppm, png)
        converted += 1
    print(f"[QA] Converted {converted} Vulkan 1.3 Lavapipe renders to PNG in {OUT_DIR.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
