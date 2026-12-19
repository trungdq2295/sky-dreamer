"""Height of the fjord in metres. X points north, Y points east, sea level is 0."""
import math
import sys
from array import array
from multiprocessing import Pool

RESOLUTION = 2017
SPACING = 4.0
MAX_HEIGHT = 1280.0
HALF_SIZE = (RESOLUTION - 1) * SPACING / 2

HEAD_X = -300.0
HALF_WIDTH = 260.0


def smoothstep(a, b, v):
    t = min(1.0, max(0.0, (v - a) / (b - a)))
    return t * t * (3 - 2 * t)


def _hash(ix, iy):
    n = (ix * 374761393 + iy * 668265263) & 0xFFFFFFFF
    n = ((n ^ (n >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((n ^ (n >> 16)) & 0xFFFF) / 65535.0


def noise(x, y):
    ix, iy = math.floor(x), math.floor(y)
    fx, fy = x - ix, y - iy
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    a = _hash(ix, iy) * (1 - fx) + _hash(ix + 1, iy) * fx
    b = _hash(ix, iy + 1) * (1 - fx) + _hash(ix + 1, iy + 1) * fx
    return a * (1 - fy) + b * fy


def ridges(x, y):
    total, amplitude, scale, weight = 0.0, 0.5, 1 / 1500.0, 1.0
    for octave in range(6):
        r = 1 - abs(2 * noise(x * scale + octave * 17.3, y * scale - octave * 9.1) - 1)
        r = r * r * weight
        total += r * amplitude
        weight = min(1.0, r * 1.8)
        amplitude *= 0.5
        scale *= 2.07
    return total


def shore_distance(x, y):
    """Metres from the waterline: positive on land, negative at sea."""
    side = abs(y - 140 * math.sin((x - HEAD_X) / 1700.0)) - HALF_WIDTH
    behind = HEAD_X - x
    corner = 160.0
    dx, dy = behind + corner, side + corner
    return math.hypot(max(dx, 0), max(dy, 0)) + min(max(dx, dy), 0) - corner


def height(x, y):
    shore = shore_distance(x, y)
    if shore <= 0:
        return max(-60.0, shore * 0.22) - 0.3 * smoothstep(0, -4, shore)
    beach = 2.6 * smoothstep(0, 45, shore) + shore * 0.012
    beach += 0.5 * noise(x / 23, y / 23) * smoothstep(15, 60, shore)
    side = abs(y - 140 * math.sin((x - HEAD_X) / 1700.0)) - HALF_WIDTH
    walls = smoothstep(0, 750, side)
    valley = 0.42 * smoothstep(500, 3200, HEAD_X - x)
    rise = max(walls, valley)
    # The nearest peaks stay lower, to keep the sky open above the cabin.
    peaks = rise * (420 + 1050 * ridges(x, y)) * (0.6 + 0.4 * smoothstep(700, 2000, side))
    peaks *= 1 - 0.97 * smoothstep(2900, 3950, x)
    return min(MAX_HEIGHT - 1, beach + peaks)


def _row(j):
    y = -HALF_SIZE + j * SPACING
    return array('H', (
        min(65535, max(0, round(32768 + height(-HALF_SIZE + i * SPACING, y) / MAX_HEIGHT * 32768)))
        for i in range(RESOLUTION))).tobytes()


if __name__ == '__main__':
    with Pool() as pool, open(sys.argv[1], 'wb') as out:
        for row in pool.imap(_row, range(RESOLUTION), chunksize=16):
            out.write(row)
