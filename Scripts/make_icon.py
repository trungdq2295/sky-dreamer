"""Draws the app icon: make_icon.py <file.png>"""
import math
import random
import struct
import sys
import zlib

SIZE = 1024
EDGE, RADIUS = 100, 186


def smooth(a, b, v):
    t = min(1.0, max(0.0, (v - a) / (b - a)))
    return t * t * (3 - 2 * t)


def ridge(x, seed, rough):
    return sum(abs(math.sin(x * 0.0042 * 2 ** o + seed * (o + 1.7))) * rough / 1.9 ** o for o in range(6))


def coverage(x, y):
    half = SIZE / 2 - EDGE
    dx, dy = abs(x - SIZE / 2) - half + RADIUS, abs(y - SIZE / 2) - half + RADIUS
    d = math.hypot(max(dx, 0), max(dy, 0)) + min(max(dx, dy), 0) - RADIUS
    return min(1.0, max(0.0, 0.5 - d))


def aurora(x, y):
    r = g = b = 0.0
    for base, sway, seed, level in ((560, 70, 0.4, 1.0), (400, 55, 2.1, 0.55)):
        foot = base + sway * math.sin(x * 0.0075 + seed) + sway * 0.4 * math.sin(x * 0.019 + seed * 3) - (x - 512) * 0.18
        up = foot - y
        if up < -30:
            continue
        ray = 0.62 + 0.38 * math.sin(x * 0.055 + 3 * math.sin(x * 0.013 + seed)) * math.sin(x * 0.021 + seed)
        glow = level * ray * smooth(-30, 25, up) * math.exp(-max(0, up) / (150 + 60 * ray))
        purple = smooth(60, 330, up)
        r += glow * (0.10 + 0.75 * purple)
        g += glow * (1.0 - 0.72 * purple)
        b += glow * (0.50 + 0.30 * purple)
    return r, g, b


def main(path):
    rng = random.Random(4)
    stars = {}
    for _ in range(170):
        cx, cy, size, level = rng.uniform(100, 924), rng.uniform(100, 640), rng.choice((1.2, 1.2, 1.7, 2.8)), rng.uniform(0.4, 1)
        for y in range(int(cy - 9), int(cy + 10)):
            for x in range(int(cx - 9), int(cx + 10)):
                stars[x, y] = stars.get((x, y), 0) + level * math.exp(-((x - cx) ** 2 + (y - cy) ** 2) / (size * size))
    shore = 745
    far = [shore - 60 - ridge(x, 1.3, 85) * (0.35 + abs(x - 540) / 420) for x in range(SIZE)]
    near = [shore + 8 - max(0, abs(x - 560) - 130) * 0.62 - ridge(x, 4.2, 42) * smooth(90, 260, abs(x - 560)) for x in range(SIZE)]
    rows = bytearray()
    for y in range(SIZE):
        rows.append(0)
        for x in range(SIZE):
            alpha = coverage(x + 0.5, y + 0.5)
            if alpha == 0:
                rows += b'\0\0\0\0'
                continue
            sky_y = y if y < shore else 2 * shore - y
            t = sky_y / shore
            r, g, b = 0.016 + 0.05 * t * t, 0.03 + 0.12 * t * t, 0.10 + 0.20 * t * t
            shimmer = x + (6 * math.sin(y * 0.55) + 3 * math.sin(y * 0.23 + x * 0.02)) * (y >= shore)
            ar, ag, ab = aurora(shimmer, sky_y)
            star = stars.get((x, y), 0) if y < shore else 0
            r, g, b = r + ar + star, g + ag + star, b + ab + star
            column = min(SIZE - 1, max(0, int(shimmer)))
            for line, rock, snow in ((far, (0.07, 0.10, 0.19), (0.30, 0.42, 0.55)), (near, (0.025, 0.04, 0.08), (0.13, 0.22, 0.29))):
                cover = smooth(-1, 1, sky_y - line[column])
                if cover:
                    depth = sky_y - line[column]
                    lit = math.exp(-depth / 45) * (0.5 + 0.5 * math.sin(column * 0.11 + depth * 0.09))
                    r, g, b = (c * (1 - cover) + (k + (s - k) * lit) * cover for c, k, s in zip((r, g, b), rock, snow))
            if y >= shore:
                fade = 0.62 - 0.35 * (y - shore) / (SIZE - shore)
                r, g, b = r * fade, g * fade, b * fade + 0.02
            lamp = math.exp(-((x - 372) ** 2 + (y - 728) ** 2) / 60) + 0.35 * math.exp(-((x - 372) ** 2 + (y - 728) ** 2) / 1500)
            r, g, b = r + lamp * 1.3, g + lamp * 0.72, b + lamp * 0.25
            rows += bytes(int(255 * (1 - math.exp(-1.6 * max(0, c))) ** 0.8) for c in (r, g, b)) + bytes([int(255 * alpha)])
    chunk = lambda kind, data: struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', SIZE, SIZE, 8, 6, 0, 0, 0))
                + chunk(b'IDAT', zlib.compress(bytes(rows), 9)) + chunk(b'IEND', b''))


if __name__ == '__main__':
    main(sys.argv[1])
