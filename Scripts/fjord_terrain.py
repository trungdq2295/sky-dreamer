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


# The climb: a trail cut into the mountain east of the cabin, zig-zagging up to a lookout.
TRAIL_START = (-440.0, 80.0)
TRAIL_ENDS = (-440.0, -720.0)
TRAIL_LEGS = 3
TRAIL_RISE = 0.42
TRAIL_TURN = 14.0
TRAIL_WIDTH = 2.5
LOOKOUT_RADIUS = 7.0
_CELL = 20.0


def _mountain(x, y):
    shore = shore_distance(x, y)
    middle = y - 140 * math.sin((x - HEAD_X) / 1700.0)
    side = abs(middle) - HALF_WIDTH
    # The east wall comes in close behind the cabin, where the trail climbs it.
    if middle > 0:
        side += 225 * (1 - smoothstep(250, 650, abs(x + 560)))
    rise = max(smoothstep(0, 750, side), 0.42 * smoothstep(500, 3200, HEAD_X - x))
    # The nearest peaks stay lower, to keep the sky open above the cabin.
    peaks = rise * (420 + 1050 * ridges(x, y)) * (0.6 + 0.4 * smoothstep(700, 2000, side))
    peaks *= 1 - 0.97 * smoothstep(2900, 3950, x)
    beach = 2.6 * smoothstep(0, 45, shore) + shore * 0.012
    beach += 0.5 * noise(x / 23, y / 23) * smoothstep(15, 60, shore)
    return beach + peaks


def _uphill_to(x, h, y):
    """The y on the mountain face east of the valley where the ground stands at height h."""
    low, high = y - 5, y + 400
    for _ in range(40):
        middle = (low + high) / 2
        low, high = (middle, high) if _mountain(x, middle) < h else (low, middle)
    return (low + high) / 2


def _trail():
    x, y = TRAIL_START
    y = _uphill_to(x, _mountain(x, y) + 1, y - 60)
    h = _mountain(x, y)
    points = [(x, y, h)]

    def walk(nx, rise, ny=None):
        nonlocal x, y, h
        # Climbs a share of the real distance walked; on the open face, the step lands where the ground has that height.
        fixed, nh = ny, h
        ny = y if ny is None else ny
        for _ in range(4):
            nh = h + rise * TRAIL_RISE * math.hypot(nx - x, ny - y)
            if fixed is None:
                ny = _uphill_to(nx, nh, y - 3)
        x, y, h = nx, ny, nh
        points.append((x, y, h))

    for leg in range(TRAIL_LEGS):
        start, end = TRAIL_ENDS if leg % 2 == 0 else TRAIL_ENDS[::-1]
        step = 2.0 if end > start else -2.0
        while (x - end) * step < 0:
            walk(x + step, 1.0)
        if leg < TRAIL_LEGS - 1:
            # A hairpin round a half circle up the slope, so the legs above and below stay apart.
            middle = y + TRAIL_TURN
            for i in range(1, 21):
                a = math.pi * i / 20
                walk(end + math.copysign(TRAIL_TURN, step) * math.sin(a), 1.0, middle - TRAIL_TURN * math.cos(a))
            # Back onto the open face little by little.
            turn_y = y
            for i in range(1, 21):
                walk(x - step, 1.0, turn_y + (_uphill_to(x - step, h, turn_y - 60) - turn_y) * smoothstep(0, 20, i))
    # Level for the last stretch, so it runs into the lookout without a step.
    for _ in range(18):
        walk(x + step, 0.0)
    cells = {}
    for i, ((x0, y0, h0), (x1, y1, h1)) in enumerate(zip(points, points[1:])):
        for cx in range(int((min(x0, x1) - 16) // _CELL), int((max(x0, x1) + 16) // _CELL) + 1):
            for cy in range(int((min(y0, y1) - 16) // _CELL), int((max(y0, y1) + 16) // _CELL) + 1):
                cells.setdefault((cx, cy), []).append(i)
    return points, cells


TRAIL, _TRAIL_CELLS = _trail()
LOOKOUT = TRAIL[-1]


def trail(x, y):
    """Distance in metres to the middle of the trail, and the trail's height there."""
    best, height_there = 1e9, 0.0
    for i in _TRAIL_CELLS.get((int(x // _CELL), int(y // _CELL)), ()):
        (x0, y0, h0), (x1, y1, h1) = TRAIL[i], TRAIL[i + 1]
        dx, dy = x1 - x0, y1 - y0
        u = min(1.0, max(0.0, ((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy)))
        d = math.hypot(x - x0 - u * dx, y - y0 - u * dy)
        if d < best:
            best, height_there = d, h0 + u * (h1 - h0)
    lookout = math.hypot(x - LOOKOUT[0], y - LOOKOUT[1])
    if lookout < LOOKOUT_RADIUS + 12 and lookout - LOOKOUT_RADIUS < best:
        best, height_there = max(0.0, lookout - LOOKOUT_RADIUS), LOOKOUT[2]
    return best, height_there


def height(x, y):
    shore = shore_distance(x, y)
    if shore <= 0:
        return max(-60.0, shore * 0.22) - 0.3 * smoothstep(0, -4, shore)
    land = _mountain(x, y)
    distance, level = trail(x, y)
    # The trail is cut into the slope and built up where it crosses a dip, so it stays flat across.
    return min(MAX_HEIGHT - 1, level + (land - level) * smoothstep(TRAIL_WIDTH, TRAIL_WIDTH + 7, distance))


def _row(j):
    y = -HALF_SIZE + j * SPACING
    return array('H', (
        min(65535, max(0, round(32768 + height(-HALF_SIZE + i * SPACING, y) / MAX_HEIGHT * 32768)))
        for i in range(RESOLUTION))).tobytes()


if __name__ == '__main__':
    with Pool() as pool, open(sys.argv[1], 'wb') as out:
        for row in pool.imap(_row, range(RESOLUTION), chunksize=16):
            out.write(row)
