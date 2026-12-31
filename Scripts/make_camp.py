"""Shapes the seated figure, the campfire, the log and the chair as OBJ files in cm, facing +X: make_camp.py <folder>

Needs numpy 2.3.4. The results are kept in Art, so this only runs when a shape should change.
"""
import sys

import numpy as np

V = lambda *a: np.array(a, float)


def noise(p, scale, seed=0):
    q = p / scale + seed * 17.3
    i = np.floor(q)
    f = q - i
    f = f * f * (3 - 2 * f)
    total = 0
    for c in np.ndindex(2, 2, 2):
        h = np.sin((i + c) @ V(127.1, 311.7, 74.7)) * 43758.5453
        total = total + (h - np.floor(h)) * np.prod(np.where(np.array(c) == 1, f, 1 - f), -1)
    return total - 0.5


def capsule(p, a, b, r1, r2):
    a, b = V(*a), V(*b)
    t = np.clip((p - a) @ (b - a) / ((b - a) @ (b - a)), 0, 1)
    return np.linalg.norm(p - a - t[..., None] * (b - a), axis=-1) - (r1 + (r2 - r1) * t), t


def ellipsoid(p, c, r):
    q = p - V(*c)
    k0, k1 = np.linalg.norm(q / V(*r), axis=-1), np.linalg.norm(q / V(*r) ** 2, axis=-1)
    return k0 * (k0 - 1) / np.maximum(k1, 1e-6)


def box(p, c, half, tilt=0.0, soft=0.8):
    q = p - V(*c)
    s, k = np.sin(np.radians(tilt)), np.cos(np.radians(tilt))
    q = np.stack([q[..., 0] * k + q[..., 2] * s, q[..., 1], -q[..., 0] * s + q[..., 2] * k], -1)
    d = np.abs(q) - V(*half) + soft
    return np.linalg.norm(np.maximum(d, 0), axis=-1) + np.minimum(d.max(-1), 0) - soft


def join(k, *shapes):
    d = shapes[0]
    for e in shapes[1:]:
        h = np.clip(0.5 + 0.5 * (e - d) / k, 0, 1)
        d = e * (1 - h) + d * h - k * h * (1 - h)
    return d


def surface(shape, low, high, step):
    axes = [np.arange(l, h + step, step) for l, h in zip(low, high)]
    d = shape(np.stack(np.meshgrid(*axes, indexing='ij'), -1))
    inside = d < 0
    n = np.array(d.shape) - 1
    corners = [tuple(slice(c[a], c[a] + n[a]) for a in range(3)) for c in np.ndindex(2, 2, 2)]
    count = sum(inside[c].astype(int) for c in corners)
    cells = np.argwhere((count > 0) & (count < 8))
    index = np.full(n, -1)
    index[tuple(cells.T)] = np.arange(len(cells))
    spots, hits = np.zeros((len(cells), 3)), np.zeros((len(cells), 1))
    for a in range(3):
        for u, v in np.ndindex(2, 2):
            c = np.insert([u, v], a, 0)
            e = np.insert([u, v], a, 1)
            d0, d1 = d[tuple((cells + c).T)], d[tuple((cells + e).T)]
            cross = (d0 < 0) != (d1 < 0)
            t = np.where(cross, d0 / np.where(cross, d0 - d1, 1), 0)
            spots += np.where(cross[:, None], c + t[:, None] * (e - c), 0)
            hits += cross[:, None]
    points = V(*low) + (cells + spots / hits) * step
    e = 0.4 * step
    normal = np.stack([shape(points + e * axis) - shape(points - e * axis) for axis in np.eye(3)], -1)
    normal /= np.maximum(np.linalg.norm(normal, axis=-1, keepdims=True), 1e-9)
    faces = []
    for a in range(3):
        b, c = (a + 1) % 3, (a + 2) % 3
        first, second = [slice(None)] * 3, [slice(None)] * 3
        first[a], second[a] = slice(0, -1), slice(1, None)
        one, two = inside[tuple(first)], inside[tuple(second)]
        for flip in (False, True):
            at = np.argwhere(one & ~two if not flip else ~one & two)
            at = at[(at[:, b] > 0) & (at[:, c] > 0) & (at[:, b] < n[b]) & (at[:, c] < n[c])]
            ring = []
            for db, dc in ((1, 1), (0, 1), (0, 0), (1, 0)):
                k = at.copy()
                k[:, b] -= db
                k[:, c] -= dc
                ring.append(index[tuple(k.T)])
            faces.append(np.stack(ring[::-1] if flip else ring, -1))
    return points, normal, np.concatenate(faces)


def save(path, parts):
    start = 1
    with open(path, 'w') as f:
        for material, (points, normals, faces) in parts.items():
            f.write(f'usemtl {material}\n')
            for x, y, z in points:
                f.write(f'v {x:.2f} {-y:.2f} {z:.2f}\nvt {x / 40 + y / 90:.3f} {z / 40 + y / 60:.3f}\n')
            for x, y, z in normals:
                f.write(f'vn {x:.2f} {-y:.2f} {z:.2f}\n')
            for quad in faces + start:
                f.write('f ' + ' '.join(f'{i}/{i}/{i}' for i in quad[::-1]) + '\n')
            start += len(points)
    print(path, sum(len(p[2]) for p in parts.values()) * 2, 'triangles')


def puffy(distance, along, rows):
    return distance + 1.1 * np.exp(-((np.abs((along * rows) % 1 - 0.5) / 0.16) ** 2)) - 0.5


# The sitter leans on the knees. SkyDreamerCharacter.cpp turns the body at the hips, the head at the neck and the arms at the elbows.
def coat(p):
    q = p * V(1, 0.80, 1)
    lower, t = capsule(q, (-1, 0, 54), (7, 0, 77), 18.5, 17)
    upper, u = capsule(q, (7, 0, 77), (24, 0, 91), 17, 14)
    shoulders, _ = capsule(p, (24, -14, 93), (24, 14, 93), 10, 10)
    collar, _ = capsule(p, (22, 0, 94), (32, 0, 101), 11, 10)
    arms = []
    for s in (-1, 1):
        arm, v = capsule(p, (25, s * 20, 93), (38, s * 22, 68), 8.4, 7.4)
        arms.append(puffy(arm, v, 3))
    body = join(5, puffy(lower, t, 3), puffy(upper, u, 2), shoulders, collar)
    # Flat underneath, where it rests on the seat.
    return np.maximum(join(3, body, *arms) + 0.9 * noise(p, 7), 44 - p[..., 2])


def hood(p):
    shell = join(4, ellipsoid(p, (3.5, 0, 115), (14.5, 13.5, 15.5)), ellipsoid(p, (-2, 0, 103), (11.5, 13, 9)))
    return np.maximum(shell, -ellipsoid(p, (19, 0, 114), (15, 9.8, 12))) + 0.9 * noise(p, 7)


def forearms(p):
    parts = []
    for s in (-1, 1):
        arm, t = capsule(p, (38, s * 22, 67), (57, s * 6.5, 62.5), 7.2, 5.4)
        parts.append(puffy(arm, t, 3))
    return join(1, *parts) + 0.7 * noise(p, 6)


def hands(p):
    parts = []
    for s in (-1, 1):
        parts += [capsule(p, (58, s * 5, 62.5), (65, -s * 1.5, 60.5 + s * 1.8), 4.0, 3.3)[0],
                  capsule(p, (60, s * 3, 65.5), (66, s * 1.2, 64), 1.8, 1.6)[0]]
    return join(1.2, *parts)


def crooked(p):
    return p + 2.2 * np.stack([0 * p[..., 0], np.sin(p[..., 0] / 23), np.sin(p[..., 0] / 17 + 1)], -1)


def stick(p):
    q = crooked(p)
    twig = capsule(p, (126, 1, 43), (137, 9, 45), 0.9, 0.5)[0]
    return join(1, capsule(q, (46, 0, 67), (174, 0, 27), 1.7, 1.25)[0], twig) + 0.5 * noise(p, 3)


def fur(p):
    result = 1e9
    angles = np.linspace(0, 2 * np.pi, 25)
    ring = [(13.2 + 1.5 * np.sin(a), 10.6 * np.cos(a), 114.2 + 13 * np.sin(a)) for a in angles]
    for a, b in zip(ring, ring[1:]):
        result = np.minimum(result, capsule(p, a, b, 3.0, 3.0)[0])
    return result + 3.0 * noise(p, 2.1) + 1.6 * noise(p, 4.5, 2)


def scarf(p):
    q = p - V(6, 0, 103.5)
    ring = np.hypot(np.hypot(q[..., 0], q[..., 1] * 1.05) - 9.5, (q[..., 2] - 0.18 * q[..., 0]) * 0.75) - 4.4
    return ring + 0.8 * np.sin(q[..., 2] * 1.5 + 0.35 * q[..., 1]) * 0.5 + 0.8 * noise(p, 5)


def legs(p):
    parts = []
    for s in (-1, 1):
        parts += [capsule(p, (0, s * 9, 54), (42, s * 20, 53), 10, 8.2)[0], capsule(p, (42, s * 20, 53), (43, s * 23, 14), 8.2, 6.6)[0]]
    return join(3, *parts) + 1.5 * noise(p, 6)


def boots(p):
    parts = []
    for s in (-1, 1):
        parts += [capsule(p, (43, s * 23, 9), (43, s * 23, 23), 7.6, 8.4)[0], capsule(p, (42, s * 23, 7), (55, s * 27, 6), 7, 5.8)[0]]
    return np.maximum(join(3, *parts), -p[..., 2])


def head_parts():
    face = lambda p: join(1.6, ellipsoid(p, (8, 0, 112.5), (8.6, 7.4, 10)), ellipsoid(p, (16.6, 0, 111.4), (1.9, 1.5, 2)), *[
        ellipsoid(p, (14.3, s * 3.6, 110.3), (2.2, 2.6, 2.0)) for s in (-1, 1)])
    # Heavy eyelids, and brows that rise in the middle.
    eyes = lambda p: np.min([capsule(p, (16.3, s * 1.9, 113.4), (15.0, s * 4.6, 113.0), 0.42, 0.34)[0] for s in (-1, 1)]
                            + [capsule(p, (16.4, s * 1.8, 116.3), (15.0, s * 5.0, 115.5), 0.45, 0.3)[0] for s in (-1, 1)], 0)
    hat = lambda p: np.maximum(ellipsoid(p, (7.6, 0, 115.5), (10.2, 9, 10)) + 0.35 * np.sin(np.arctan2(p[..., 1], p[..., 0] - 7.6) * 26), 117.4 - p[..., 2])
    head = {'Parka': surface(hood, (-20, -20, 90), (24, 20, 136), 1.3), 'Fur': surface(fur, (4, -20, 94), (24, 20, 136), 0.9),
            'Scarf': surface(scarf, (-14, -20, 92), (24, 20, 114), 1.1), 'Skin': surface(face, (-3, -10, 100), (21, 10, 125), 0.7),
            'Eyes': surface(eyes, (13, -7, 111), (19, 7, 118), 0.25), 'Hat': surface(hat, (-5, -12, 114), (20, 12, 128), 0.7)}
    return head


def figure():
    head = head_parts()
    ember = lambda p: capsule(crooked(p), (169, 0, 28.6), (174.6, 0, 26.8), 2.0, 1.6)[0] + 0.8 * noise(p, 2) + 2.2 * np.maximum(0, 170 - p[..., 0])
    return {
        'SitterLegs': {'Trousers': surface(legs, (-14, -34, 2), (56, 34, 70), 1.5), 'Boots': surface(boots, (30, -38, -3), (66, 38, 38), 1.3)},
        'SitterBody': {'Parka': surface(coat, (-28, -38, 40), (54, 38, 118), 1.3)},
        'SitterHead': {name: (points + V(30, 0, -1), normals, faces) for name, (points, normals, faces) in head.items()},
        'SitterArms': {'Parka': surface(forearms, (26, -34, 52), (68, 34, 78), 1.2), 'Mittens': surface(hands, (50, -14, 52), (74, 14, 72), 0.8)},
        'SitterPaddle': {'Paddle': surface(lambda p: paddling(p)[0], (40, -150, 30), (56, 150, 58), 0.8),
                         'Parka': surface(lambda p: paddling(p)[1] + 0.7 * noise(p, 6), (16, -36, 28), (54, 36, 54), 1.2),
                         'Mittens': surface(lambda p: np.min([ellipsoid(p, (48, s * 26, 44), (5, 5.5, 5)) for s in (-1, 1)], 0), (40, -34, 36), (56, 34, 52), 0.7)},
        'SitterStick': {'Wood': surface(stick, (40, -6, 20), (180, 14, 74), 0.7), 'Ember': surface(ember, (166, -8, 19), (180, 5, 34), 0.5)}}


# The same person standing, arms hanging, mittens at the sides. SkyDreamerCharacter.cpp swings the legs at the hips and knees,
# the arms at the shoulders and the head at the neck; each leg and arm is its own mesh, the left one at +y.
WALKER_JOINTS = dict(hip=(0, 9, 92), knee=(1, 10, 50), shoulder=(0, 21, 136), neck=(2, 0, 146))


def walker():
    def body(p):
        q = p * V(1, 0.8, 1)
        lower, t = capsule(q, (0, 0, 72), (0, 0, 118), 19.5, 17.5)
        upper, u = capsule(q, (0, 0, 118), (1, 0, 134), 17, 14.5)
        shoulders, _ = capsule(p, (0, -15, 136), (0, 15, 136), 10, 10)
        collar, _ = capsule(p, (1, 0, 137), (3, 0, 144), 11, 10)
        coat = join(5, puffy(lower, t, 4), puffy(upper, u, 2), shoulders, collar)
        return np.maximum(coat + 0.9 * noise(p, 7), 66 - p[..., 2])

    def arm(s):
        def shape(p):
            upper, t = capsule(p, (0, s * 21, 136), (1, s * 28, 111), 8.4, 7.4)
            lower, u = capsule(p, (1, s * 28, 111), (3, s * 30, 88), 7.2, 6.2)
            return join(2, puffy(upper, t, 3), puffy(lower, u, 2)) + 0.7 * noise(p, 6)
        return shape

    def thigh(s):
        return lambda p: capsule(p, (0, s * 9, 96), (1, s * 10, 50), 10.5, 8.2)[0] + 1.5 * noise(p, 6)

    def shin(s):
        return lambda p: capsule(p, (1, s * 10, 50), (0, s * 10, 16), 8.2, 6.8)[0] + 1.5 * noise(p, 6)

    def boot(s):
        return lambda p: np.maximum(join(3, capsule(p, (0, s * 10, 6), (0, s * 10, 19), 7.6, 8.4)[0],
                                        capsule(p, (1, s * 10, 6), (14, s * 11, 5), 7, 5.8)[0]), -p[..., 2])

    parts = {'WalkerBody': {'Parka': surface(body, (-26, -36, 64), (28, 36, 152), 1.3)},
             'WalkerHead': {name: (points + V(1, 0, 42), normals, faces) for name, (points, normals, faces) in head_parts().items()}}
    for side, s in (('L', 1), ('R', -1)):
        mitten = lambda p, s=s: join(1.2, ellipsoid(p, (3.5, s * 30.5, 80), (4.4, 3.6, 6.2)), capsule(p, (7, s * 29, 84), (8, s * 28.5, 80), 1.7, 1.5)[0])
        parts['WalkerArm' + side] = {'Parka': surface(arm(s), (-12, min(s * 2, s * 40), 84), (22, max(s * 2, s * 40), 148), 1.2),
                                     'Mittens': surface(mitten, (-3, min(s * 22, s * 37), 70), (13, max(s * 22, s * 37), 92), 0.7)}
        parts['WalkerThigh' + side] = {'Trousers': surface(thigh(s), (-14, s * 9 - 14, 38), (16, s * 9 + 14, 110), 1.4)}
        parts['WalkerShin' + side] = {'Trousers': surface(shin(s), (-12, s * 10 - 12, 8), (14, s * 10 + 12, 62), 1.4),
                                     'Boots': surface(boot(s), (-10, s * 10 - 11, -2), (24, s * 10 + 12, 30), 1.2)}
    return parts


# In the kayak the sitter leans back 25 degrees at the hips and sinks 44 cm, so the elbows come to the front of the chest.
def paddling(p):
    q = p - V(48, 0, 44)
    shaft = capsule(q, (0, -112, 0), (0, 112, 0), 1.7, 1.7)[0]
    blades = np.min([ellipsoid(q, (0, s * 120, 0), (1.0, 24, 9)) for s in (-1, 1)], 0)
    return np.minimum(shaft, blades), np.min([capsule(p, (26.8, s * 22, 38.4), (46.5, s * 26, 44.5), 7.0, 5.4)[0] for s in (-1, 1)], 0)


def kayak():
    def hull(p):
        x, y, z = p[..., 0], p[..., 1], p[..., 2]
        reach = np.clip(1 - (x / 235) ** 2, 1e-4, 1)
        width, depth = 31 * reach ** 0.65, np.where(z < 0, 14 * reach ** 0.45, 15 * reach ** 0.8 + 2)
        body = (np.hypot(y / width, z / depth) - 1) * np.minimum(width, depth)
        cockpit = ellipsoid(p, (-6, 0, 16), (44, 24, 14))
        return np.maximum(body, -cockpit)
    def rim(p):
        q = p - V(-6, 0, 13)
        return np.hypot(np.hypot(q[..., 0] / 44, q[..., 1] / 24) * 30 - 30, q[..., 2] - 1.5) - 2.2
    return {'Kayak': surface(hull, (-240, -34, -16), (240, 34, 20), 1.8), 'Rim': surface(rim, (-56, -30, 6), (44, 30, 20), 0.6)}


def campfire():
    rng = np.random.default_rng(3)
    rocks = []
    for i in range(12):
        a = i / 12 * 2 * np.pi + rng.uniform(-0.08, 0.08)
        size = V(*rng.uniform(11, 17, 2), rng.uniform(9, 13))
        rocks.append(((58 * np.cos(a), 58 * np.sin(a), size[2] * 0.45), size))
    stones = lambda p: np.min([ellipsoid(p, c, r) for c, r in rocks], 0) + 5 * noise(p, 11) + 2 * noise(p, 5, 3)
    ends = [(a, 34 + 6 * (i % 2)) for i, a in enumerate(np.linspace(0, 2 * np.pi, 7)[:-1] + 0.3)]
    logs = lambda p: np.min([capsule(p, (r * np.cos(a), r * np.sin(a), 5), (-7 * np.cos(a), -7 * np.sin(a), 30 + 5 * (i % 3)), 5.6, 4.2)[0]
                             for i, (a, r) in enumerate(ends)], 0) + 1.6 * noise(p, 4) + 1.0 * noise(p, 2, 1)
    return {'Stone': surface(stones, (-82, -82, -3), (82, 82, 24), 2.2), 'Charred': surface(logs, (-50, -50, -3), (50, 50, 48), 1.6)}


# Firewood: a stump to split it on, the axe that rests in it, a half of a split log, the pile it comes from and an armful to carry.
# The axe's origin is the end of its handle, where both hands hold it; a log half lies on their flat side's middle.
def firewood():
    def bark(p):
        return 0.6 * np.sin(np.arctan2(p[..., 1], p[..., 0]) * 23 + 0.05 * p[..., 2]) + 0.8 * noise(p, 4)

    def stump(p):
        body = np.maximum(np.hypot(p[..., 0], p[..., 1]) - 23 - 2.5 * smooth_roots(p), np.maximum(-p[..., 2], p[..., 2] - 46))
        return body + bark(p) * (p[..., 2] < 45.2)

    def top(p):
        return np.maximum(np.hypot(p[..., 0], p[..., 1]) - 22.5, np.abs(p[..., 2] - 45.9) - 0.5)

    def handle(p):
        return capsule(p, (0, 0, 0), (0, 0, 72), 1.9, 1.6)[0]

    def head(p):
        blade = box(p, (4, 0, 72), (9, 0.9, 5.5), soft=0.3)
        eye = box(p, (-1.5, 0, 72), (3, 2.3, 3.5), soft=0.4)
        return join(1, blade - 0.5 * np.clip((p[..., 0] - 4) / 9, 0, 1), eye)

    def half(p):
        return np.maximum(np.maximum(np.hypot(p[..., 1], p[..., 2]) - 13, -p[..., 2]), np.abs(p[..., 0]) - 19)

    def pile_log(p):
        return np.maximum(np.hypot(p[..., 1], p[..., 2] - 11.5) - 11.5, np.abs(p[..., 0]) - 48) + 0.6 * noise(p, 4)

    def log_ends(p):
        return np.maximum(np.hypot(p[..., 1], p[..., 2] - 11.5) - 11, np.abs(np.abs(p[..., 0]) - 48.3) - 0.5)

    def armful(p):
        parts = []
        for i, (y, z, turn) in enumerate(((-9, 0, 0.3), (0, 2, -0.2), (9, 0, 0.1), (-4.5, 13, 0.5), (4.5, 13, -0.4))):
            c, sn = np.cos(turn), np.sin(turn)
            qy, qz = (p[..., 1] - y) * c - (p[..., 2] - z) * sn, (p[..., 1] - y) * sn + (p[..., 2] - z) * c
            parts.append(np.maximum(np.maximum(np.hypot(qy, qz) - 7, -qz - 1.5), np.abs(p[..., 0]) - 22 + i))
        return np.min(parts, 0) + 0.4 * noise(p, 3)

    return {
        'Stump': {'StumpBark': surface(stump, (-30, -30, -1), (30, 30, 47), 1.2), 'Wood': surface(top, (-24, -24, 44.5), (24, 24, 47), 0.8)},
        'Axe': {'Wood': surface(handle, (-3, -3, -3), (3, 3, 75), 0.6), 'Iron': surface(head, (-6, -4, 65), (15, 4, 79), 0.4)},
        'LogHalf': {'Wood': surface(half, (-21, -15, -1), (21, 15, 15), 0.9)},
        'PileLog': {'StumpBark': surface(pile_log, (-51, -14, -2), (51, 14, 25), 1.2), 'Wood': surface(log_ends, (-50, -13, -1), (50, 13, 24), 0.8)},
        'Armful': {'Wood': surface(armful, (-25, -20, -10), (25, 20, 24), 0.8)}}


def smooth_roots(p):
    return np.clip(1 - p[..., 2] / 12, 0, 1) * (1 + np.sin(np.arctan2(p[..., 1], p[..., 0]) * 5))


def boulder():
    def shape(p):
        rock = ellipsoid(p, (0, 0, 18), (52, 40, 36)) + 6 * noise(p, 19) + 2.5 * noise(p, 7, 2)
        # Flat on top, where it is sat on.
        return np.maximum(rock, p[..., 2] - 46)
    return {'Stone': surface(shape, (-62, -50, -24), (62, 50, 52), 2.0)}


def cairn():
    rng = np.random.default_rng(8)
    stones, z = [], 0.0
    for size in (34, 30, 27, 23, 20, 16, 13, 10):
        r = V(size * rng.uniform(1.0, 1.25), size * rng.uniform(0.85, 1.1), size * 0.55)
        stones.append(((rng.uniform(-3, 3), rng.uniform(-3, 3), z + r[2] * 0.8), r))
        z += r[2] * 1.45
    shape = lambda p: np.min([ellipsoid(p, c, r) for c, r in stones], 0) + 3 * noise(p, 9) + 1.2 * noise(p, 4, 3)
    return {'Stone': surface(shape, (-48, -42, -4), (48, 42, z + 14), 1.8)}


def log():
    def shape(p):
        around = np.arctan2(p[..., 2] - 22, p[..., 0])
        round_ = np.hypot(p[..., 0], p[..., 2] - 22) - 23.5 + 0.9 * np.sin(around * 17 + 3 * noise(p, 30)) + 2.5 * noise(p * V(1, 0.35, 1), 7)
        branch = capsule(p, (-14, 58, 30), (-32, 66, 44), 5, 4)[0]
        return np.maximum(join(3, np.maximum(round_, np.abs(p[..., 1]) - 95), branch), p[..., 2] - 44)
    return {'Wood': surface(shape, (-40, -98, -4), (28, 98, 50), 2.0)}


def chair():
    def shape(p):
        parts = [box(p, (x, 0, 42.4 - 0.06 * (24 - x)), (4.6, 27, 1.5)) for x in (-19, -9, 1, 11, 21)]
        parts += [box(p, (-31, y, 72 - abs(y) * 0.12), (1.4, 4.7, 37), tilt=-14) for y in (-21, -10.5, 0, 10.5, 21)]
        parts += [box(p, (-36, 0, 88), (1.6, 27, 3), tilt=-14)]
        for s in (-1, 1):
            parts += [box(p, (-2, s * 32, 62), (30, 5.5, 1.5)), box(p, (22, s * 30, 30), (3.5, 2, 31)), box(p, (-24, s * 30, 30), (3.5, 2, 31)),
                      box(p, (0, s * 28.5, 38), (27, 1.4, 4))]
        return np.min(parts, 0) + 0.5 * noise(p * V(1, 1, 0.3), 3)
    return {'Wood': surface(shape, (-54, -42, -3), (38, 42, 116), 1.3)}


def cabin_chair():
    """A plain pine chair for indoors: four straight legs, a flat seat at the camp chair's height and a spindle back."""
    def shape(p):
        parts = [box(p, (0, 0, 42.4), (22, 23, 1.6), soft=0.6)]
        parts += [box(p, (x, y, 21), (1.7, 1.7, 21), soft=0.5) for x in (19, -25) for y in (-20, 20)]
        parts += [box(p, (-3, y, 14), (22, 1.0, 1.0), soft=0.4) for y in (-20, 20)] + [box(p, (19, 0, 14), (1.0, 20, 1.0), soft=0.4)]
        parts += [box(p, (-27, y, 68), (1.7, 1.7, 26), tilt=-8, soft=0.5) for y in (-20, 20)]
        parts += [box(p, (-26.5, y, 64), (0.9, 1.2, 21), tilt=-8, soft=0.4) for y in (-10, 0, 10)]
        parts += [box(p, (-30, 0, 88.5), (1.6, 22, 4), tilt=-8, soft=0.8), box(p, (-24.5, 0, 50), (1.2, 21, 1.6), tilt=-8, soft=0.5)]
        return np.min(parts, 0) + 0.25 * noise(p * V(1, 1, 0.3), 3)
    return {'Wood': surface(shape, (-38, -27, -2), (25, 27, 96), 0.9)}


def stove():
    """A small iron wood stove, its door facing +x, with the fire glowing through the door's window."""
    def iron(p):
        body = box(p, (0, 0, 44), (21, 24, 30), soft=2.5)
        top = box(p, (0, 0, 75), (23, 26, 1.6), soft=0.8)
        legs = np.min([box(p, (x * 15, y * 18, 7), (2, 2, 7), soft=0.6) for x in (-1, 1) for y in (-1, 1)], 0)
        door = box(p, (21.5, 0, 42), (1.5, 16, 17), soft=1.0)
        collar = capsule(p, (-6, 0, 76), (-6, 0, 82), 7.5, 7.5)[0]
        handle = capsule(p, (24, 12, 46), (24, 12, 38), 0.9, 0.9)[0]
        shell = join(1.5, body, top, legs, collar)
        return np.minimum(np.minimum(shell, np.maximum(door, -box(p, (22, 0, 44), (3, 11, 9), soft=0.5))), handle)
    glow = lambda p: box(p, (22, 0, 44), (0.6, 11, 9), soft=0.3)
    return {'Iron': surface(iron, (-26, -29, -1), (28, 29, 84), 1.0), 'Ember': surface(glow, (20, -13, 33), (24, 13, 55), 0.6)}


def kettle():
    """An old enamel kettle with a curved spout and a wire handle, about 25 cm tall."""
    def body(p):
        r = np.hypot(p[..., 0], p[..., 1])
        bowl = np.maximum(r - 11 + 3.5 * np.clip((p[..., 2] - 9) / 9, 0, 1) ** 2, np.abs(p[..., 2] - 8) - 8) - 0.6
        lid = capsule(p, (0, 0, 16), (0, 0, 18.5), 1.6, 1.4)[0]
        spout = capsule(p, (8, 0, 5), (17, 0, 15), 2.6, 1.1)[0]
        return join(1.2, bowl, lid, spout)
    def handle(p):
        a = np.arctan2(p[..., 2] - 17, p[..., 1])
        ring = np.hypot(np.hypot(p[..., 1], p[..., 2] - 17) - 8, p[..., 0])
        return np.where(a > 0.15, ring, 99) - 0.55
    return {'Kettle': surface(body, (-13, -13, -1), (19, 13, 21), 0.6), 'Rim': surface(handle, (-2, -10, 16), (2, 10, 27), 0.4)}


def ice_fishing():
    """The frozen bay, about 35 by 34 m with the kit's spot at the origin, and the stool, ice drill, bucket, rod, line and an Arctic char."""
    def outline(p):
        return np.maximum(np.abs(p[..., 0] + 250) - 1750, np.abs(p[..., 1]) - 1700) - 160 * noise(p * V(1, 1, 0), 520) - 60 * noise(p * V(1, 1, 0), 140, 3)

    def drift(p):
        # Swept clear around the kit, so the stool and the hole stand on bare ice.
        clear = np.clip((np.hypot(p[..., 0], p[..., 1]) - 250) / 250, 0, 1)
        return 14 * np.clip(1.5 * noise(p * V(1, 1, 0), 380, 5) + 0.1, -1, 1) * clear - 4 * (1 - clear)

    def ice(p):
        return np.maximum(outline(p), np.abs(p[..., 2] + 15) - 15)

    def snow(p):
        return np.maximum(np.maximum(outline(p) + 40, p[..., 2] - drift(p) - 1.5 * noise(p, 60, 7)), -p[..., 2] - 3)

    def water(p):
        return np.maximum(np.hypot(p[..., 0] - 110, p[..., 1]) - 11, np.abs(p[..., 2] - 0.3) - 0.3)

    def slush(p):
        r = np.hypot(p[..., 0] - 110, p[..., 1])
        return np.maximum(np.maximum(r - 21 - 2 * noise(p, 5), 11.5 - r), np.abs(p[..., 2] - 0.8) - 1.2 - 0.8 * noise(p, 4, 2))

    def stool(p):
        top = np.maximum(np.hypot(p[..., 0], p[..., 1]) - 16, np.abs(p[..., 2] - 42) - 2)
        legs = [capsule(p, (12 * np.cos(a), 12 * np.sin(a), 0), (6 * np.cos(a), 6 * np.sin(a), 41), 1.6, 1.4)[0] for a in (0.5, 2.6, 4.7)]
        return join(0.8, top, *legs)

    def auger_iron(p):
        z = p[..., 2]
        shaft = capsule(p, (0, 0, 0), (0, 0, 108), 1.1, 1.1)[0]
        a = np.arctan2(p[..., 1], p[..., 0])
        turn = np.abs(((z - a / (2 * np.pi) * 6) % 6) - 3) - 0.35
        flight = np.maximum(np.maximum(turn, np.hypot(p[..., 0], p[..., 1]) - 7), np.abs(z - 14) - 12)
        crank = join(0.5, capsule(p, (0, 0, 108), (0, 14, 108), 1.0, 1.0)[0], capsule(p, (0, 14, 108), (0, 14, 98), 1.0, 1.0)[0],
                     capsule(p, (0, 0, 104), (0, -16, 104), 1.0, 1.0)[0])
        return np.minimum(np.minimum(shaft, flight), crank)

    def auger_grips(p):
        return np.minimum(capsule(p, (0, 14, 98), (0, 14, 88), 1.8, 1.8)[0], capsule(p, (0, -16, 104), (0, -27, 104), 1.8, 1.8)[0])

    def bucket(p):
        r = np.hypot(p[..., 0], p[..., 1])
        side = 12 + 0.12 * p[..., 2]
        wall = np.maximum(np.abs(r - side) - 0.5, np.abs(p[..., 2] - 14) - 14)
        floor = np.maximum(r - side, np.abs(p[..., 2] - 0.5) - 0.5)
        return np.minimum(wall, floor)

    def handle(p):
        return capsule(p, (0, 0, 0), (13, 0, 0), 1.6, 1.4)[0]

    def blank(p):
        reel = np.maximum(np.hypot(p[..., 0] - 9, p[..., 2] + 3.5) - 3, np.abs(p[..., 1]) - 1.2)
        return np.minimum(capsule(p, (12, 0, 0), (52, 0, 0), 0.6, 0.3)[0], reel)

    def line(p):
        return capsule(p, (0, 0, 0), (0, 0, -100), 0.25, 0.25)[0]

    def char(p):
        body = ellipsoid(p, (0, 0, -15), (4.2, 2.6, 15))
        tail = np.maximum(np.maximum(np.abs(p[..., 1]) - 0.6, -(p[..., 2] + 28)), np.abs(p[..., 0]) - 1.5 - 0.7 * np.clip(-(p[..., 2] + 28), 0, 8))
        tail = np.maximum(tail, -(p[..., 2] + 36))
        fin = np.maximum(ellipsoid(p, (-4, 0, -14), (2.5, 0.5, 4)), -p[..., 0] - 6)
        return join(0.6, body, tail, fin)

    def back(p):
        return np.maximum(char(p), p[..., 0] - 0.8 + 0.4 * np.sin(p[..., 2] * 0.5))

    def belly(p):
        return np.maximum(char(p), -(p[..., 0] - 0.8 + 0.4 * np.sin(p[..., 2] * 0.5)))

    return {
        'IceSheet': {'Ice': surface(ice, (-2200, -2000, -32), (1700, 2000, 2), 25), 'Drift': surface(snow, (-2200, -2000, -6), (1700, 2000, 18), 12)},
        'IceHole': {'HoleWater': surface(water, (95, -15, -1), (125, 15, 1.5), 0.5), 'Slush': surface(slush, (85, -25, -1.5), (135, 25, 4), 0.8)},
        'Stool': {'Wood': surface(stool, (-18, -18, -1), (18, 18, 45), 0.7)},
        'Auger': {'Iron': surface(auger_iron, (-9, -18, -1), (9, 17, 110), 0.5), 'Wood': surface(auger_grips, (-3, -29, 85), (3, 17, 107), 0.5)},
        'Bucket': {'Tin': surface(bucket, (-17, -17, -1), (17, 17, 29), 0.6)},
        'Rod': {'Wood': surface(handle, (-2, -2, -2), (15, 2, 2), 0.4), 'Rim': surface(blank, (6, -2, -7), (54, 2, 1.5), 0.25)},
        'Line': {'Line': surface(line, (-1, -1, -101), (1, 1, 1), 0.2)},
        'Char': {'CharBack': surface(back, (-8, -4, -38), (6, 4, 1), 0.4), 'CharBelly': surface(belly, (-8, -4, -38), (6, 4, 1), 0.4)}}


if __name__ == '__main__':
    for name, parts in dict(**figure(), **walker(), **firewood(), Campfire=campfire(), Kayak=kayak(), Log=log(), Chair=chair(), CabinChair=cabin_chair(), Boulder=boulder(), Cairn=cairn(), Stove=stove(), Kettle=kettle(), **ice_fishing()).items():
        save(f'{sys.argv[1]}/{name}.obj', parts)
    # Sparks are 1 cm squares, 2 cm apart, that sparks.hlsl moves and sizes.
    with open(f'{sys.argv[1]}/Sparks.obj', 'w') as f:
        f.write('vn 0 1 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n')
        for i in range(48):
            f.write(''.join(f'v {i * 2 + u - 0.5} 0 {v - 0.5}\n' for u, v in ((0, 0), (1, 0), (1, 1), (0, 1))))
            f.write('f ' + ' '.join(f'{i * 4 + c}/{c}/1' for c in (1, 2, 3, 4)) + '\n')
