#!/usr/bin/env python3
"""Генератор фирменных обоев Nebula OS (без внешних зависимостей).

Рисует диагональный градиент "глубокий космос" с мягким свечением
туманности и россыпью звёзд, пишет готовый PNG:

    python3 assets/generate-wallpaper.py de/data/wallpapers/nebula-default.png
"""

import math
import random
import struct
import sys
import zlib

W, H = 1920, 1080

# опорные цвета градиента (сверху-слева вниз-вправо)
TOP = (18, 20, 31)        # #12141f — глубокий космос
MID = (43, 36, 82)        # фиолетовая дымка
BOT = (16, 26, 48)        # синяя глубина

# центры "туманностей": (x, y, радиус, цвет, сила)
NEBULAE = [
    (0.72, 0.30, 0.55, (124, 92, 255), 0.55),   # фирменный фиолетовый
    (0.25, 0.75, 0.50, (58, 120, 210), 0.40),   # синее свечение
    (0.55, 0.60, 0.35, (190, 84, 160), 0.25),   # розовый отблеск
]


def lerp(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


def base_color(x, y):
    t = (x / W + y / H) / 2
    if t < 0.5:
        return lerp(TOP, MID, t * 2)
    return lerp(MID, BOT, (t - 0.5) * 2)


def main(out_path):
    random.seed(20260710)  # воспроизводимая картинка

    stars = {}
    for _ in range(900):
        x = random.randrange(W)
        y = random.randrange(H)
        brightness = random.choice([60, 90, 130, 180, 230])
        stars[(x, y)] = brightness
        if brightness > 170:  # яркие звёзды получают "крест"
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                stars.setdefault((x + dx, y + dy), brightness // 3)

    raw = bytearray()
    for y in range(H):
        raw.append(0)  # фильтр строки PNG: None
        for x in range(W):
            r, g, b = base_color(x, y)
            for cx, cy, rad, col, power in NEBULAE:
                dx = (x / W - cx)
                dy = (y / H - cy) * (H / W)
                d = math.sqrt(dx * dx + dy * dy) / rad
                if d < 1.0:
                    glow = power * (1.0 - d) ** 2
                    r += (col[0] - r) * glow
                    g += (col[1] - g) * glow
                    b += (col[2] - b) * glow
            s = stars.get((x, y))
            if s:
                r = min(255, r + s)
                g = min(255, g + s)
                b = min(255, b + s * 1.05)
            raw += bytes((int(min(255, max(0, r))),
                          int(min(255, max(0, g))),
                          int(min(255, max(0, b)))))

    def chunk(tag, data):
        block = tag + data
        return (struct.pack(">I", len(data)) + block +
                struct.pack(">I", zlib.crc32(block) & 0xffffffff))

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(bytes(raw), 9))
    png += chunk(b"IEND", b"")

    with open(out_path, "wb") as f:
        f.write(png)
    print(f"OK: {out_path} ({len(png) // 1024} КиБ)")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "nebula-default.png")
