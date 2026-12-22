"""Writes three spruce trees as OBJ files in cm, each with three levels of detail, and where they stand: make_trees.py <folder>"""
import json
import math
import os
import random
import sys

import fjord_terrain as terrain

# height in metres, reach of the lowest branches, lowest branch
TREES = [(12.0, 2.5, 0.7), (9.0, 2.3, 0.35), (5.0, 1.55, 0.15)]
# whorl spacing, branches per whorl, pieces along a branch, trunk sides, wider branches
DETAIL = [(0.36, 7, 4, 8, 1.0), (0.55, 6, 2, 5, 1.25), (0.9, 5, 1, 3, 1.6)]


class Mesh:
    def __init__(self):
        self.lines, self.faces, self.count = [], {'Bough': [], 'Bark': []}, 0

    def vertex(self, p, uv, n):
        size = math.hypot(*n) or 1
        # Unreal flips Y when it reads an OBJ file.
        self.lines += [f'v {p[0] * 100:.2f} {-p[1] * 100:.2f} {p[2] * 100:.2f}', f'vt {uv[0]:.4f} {uv[1]:.4f}',
                       f'vn {n[0] / size:.4f} {-n[1] / size:.4f} {n[2] / size:.4f}']
        self.count += 1
        return self.count

    def quad(self, group, a, b, c, d):
        self.faces[group] += [(a, b, c), (a, c, d)]

    def save(self, path):
        with open(path, 'w') as f:
            f.write('\n'.join(self.lines) + '\n')
            for group, faces in self.faces.items():
                f.write(f'usemtl {group}\n' + ''.join('f ' + ' '.join(f'{v}/{v}/{v}' for v in face) + '\n' for face in faces))


def bough(mesh, rng, z, azimuth, length, width, pitch, pieces):
    ox, oy = math.cos(azimuth), math.sin(azimuth)
    tx, ty = -oy, ox
    rows = []
    roll = rng.uniform(-0.2, 0.2)
    for i in range(pieces + 1):
        u = i / pieces
        out = length * u * math.cos(pitch)
        up = length * (math.sin(pitch) * u - 0.34 * u * u + 0.30 * u ** 4)
        row = []
        for side in (-1, 0, 1):
            across = side * width / 2
            lift = -abs(side) * width * 0.15 + side * roll * width / 2
            p = (ox * out + tx * across, oy * out + ty * across, z + up + lift)
            normal = (ox * 0.55 + tx * side * 0.35, oy * 0.55 + ty * side * 0.35, 0.8)
            row.append(mesh.vertex(p, (0.015 + 0.97 * u, 0.5 + side * 0.48), normal))
        # Twigs hanging under the branch, so the tree stays full when seen from the side.
        bend = rng.uniform(-0.12, 0.12) * width
        for drop, v in ((-0.04, 0.46), (0.42, 0.97)):
            p = (ox * out + tx * bend * drop * 2, oy * out + ty * bend * drop * 2, z + up - drop * width)
            row.append(mesh.vertex(p, (0.015 + 0.97 * u, v), (ox * 0.9 + tx * 0.2, oy * 0.9 + ty * 0.2, 0.25)))
        rows.append(row)
    for a, b in zip(rows, rows[1:]):
        mesh.quad('Bough', a[3], b[3], b[4], a[4])
        for k in (0, 1):
            mesh.quad('Bough', a[k], b[k], b[k + 1], a[k + 1])


def tree(seed, height, reach, lowest, spacing, around, pieces, sides, wider):
    rng, mesh = random.Random(seed), Mesh()
    rings = []
    for u in (0, 0.04, 0.5, 0.98):
        r = height * 0.0145 * (1 - u) ** 0.8 * (1.35 if u == 0 else 1) + 0.008
        rings.append([mesh.vertex((r * math.cos(a), r * math.sin(a), height * u - (0.5 if u == 0 else 0)),
                                  (2 * k / sides, height * u / 1.5), (math.cos(a), math.sin(a), 0))
                      for k in range(sides + 1) for a in (2 * math.pi * k / sides,)])
    for low, high in zip(rings, rings[1:]):
        for k in range(sides):
            mesh.quad('Bark', low[k], high[k], high[k + 1], low[k + 1])
    z, turn = lowest, 0.0
    while z < height * 0.975:
        u = z / height
        length = reach * (1 - u) ** 0.88 * min(1, 0.72 + 2.2 * u) + 0.16
        count = max(3, round(around * (1 - 0.35 * u)))
        for k in range(count):
            azimuth = turn + 2 * math.pi * (k + rng.uniform(-0.28, 0.28)) / count
            size = length * rng.uniform(0.74, 1.12)
            pitch = math.radians(-8 + 54 * u ** 1.4 + rng.uniform(-11, 11))
            bough(mesh, rng, z + rng.uniform(-0.45, 0.45) * spacing, azimuth, size, size * 0.62 * wider, pitch, pieces)
        turn += 2.4
        z += spacing * (1.15 - 0.6 * u) * height / 12 ** 0.5 / height ** 0.5
    for k in range(3):
        bough(mesh, rng, height * 0.955, 2.1 * k, height * 0.035 + 0.25, 0.16 * wider, math.radians(78), 1)
    return mesh


def forest():
    """Trees in natural groups: x, y, z in metres, turn in degrees, size, kind."""
    rng, result, taken = random.Random(11), [], set()
    tries = 0
    while len(result) < 5200 and tries < 400000:
        tries += 1
        x, y = rng.uniform(-1900, 1500), rng.uniform(-1150, 1150)
        if math.hypot(x + 395, y - 12) > 420 and rng.random() < 0.45:
            continue
        z = terrain.height(x, y)
        if not 1.9 < z < 265:
            continue
        slope = math.hypot(terrain.height(x + 3, y) - terrain.height(x - 3, y), terrain.height(x, y + 3) - terrain.height(x, y - 3)) / 6
        if slope > 0.85:
            continue
        # Keep the trail up the mountain, the cabin, the path to the pier and the view over the fjord open.
        if terrain.trail(x, y)[0] < 7:
            continue
        if math.hypot(x + 395, y - 12) < 16 or (x > -425 and abs(y) < 42 + 0.35 * (x + 425)):
            continue
        # A gap towards the Moon, so it can light the cabin.
        if -700 < x < -395 and abs(y + 25 + 0.36 * (x + 395)) < 16:
            continue
        group = terrain.noise(x / 75 + 40, y / 75 + 9) * 0.7 + terrain.noise(x / 24, y / 24) * 0.3
        if group < 0.47 + 0.16 * terrain.smoothstep(130, 265, z) + rng.uniform(-0.05, 0.10):
            continue
        cell = (int(x // 2.6), int(y // 2.6))
        if cell in taken:
            continue
        taken.add(cell)
        edge = group < 0.56
        kind = rng.choice((1, 2, 2) if edge else (0, 0, 1, 1, 2))
        size = rng.uniform(0.72, 1.25) * (1 - 0.35 * terrain.smoothstep(90, 265, z))
        result.append([round(v, 2) for v in (x, y, z - 0.15 - 0.3 * slope, rng.uniform(0, 360), size)] + [kind])
    return result


def main(folder):
    os.makedirs(folder, exist_ok=True)
    for i, (height, reach, lowest) in enumerate(TREES):
        for level, detail in enumerate(DETAIL):
            mesh = tree(50 + i, height, reach, lowest, *detail)
            mesh.save(f'{folder}/Spruce{i + 1}_{level}.obj')
            print(f'Spruce{i + 1} level {level}:', sum(map(len, mesh.faces.values())), 'triangles')
    trees = forest()
    with open(f'{folder}/forest.json', 'w') as f:
        json.dump(trees, f)
    near = sum(math.hypot(x + 395, y - 12) < 200 for x, y, *_ in trees)
    print(len(trees), 'trees,', near, 'within 200 m of the cabin')


if __name__ == '__main__':
    main(sys.argv[1])
