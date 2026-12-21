"""Writes the snowflakes as one OBJ file, a cloud of 1 cm squares that flakes.hlsl moves and sizes: make_flakes.py <folder>"""
import os
import random
import sys

COUNT = 50000
CORNERS = ((0, 0), (1, 0), (1, 1), (0, 1))


def main(folder):
    os.makedirs(folder, exist_ok=True)
    rng = random.Random(7)
    with open(f'{folder}/Flakes.obj', 'w') as f:
        f.write('vn 0 1 0\n' + ''.join(f'vt {u} {v}\n' for u, v in CORNERS))
        for i in range(COUNT):
            x, y, z = rng.randrange(1800), rng.randrange(1800), rng.randrange(1000)
            f.write(''.join(f'v {x + u - 0.5} {y} {z + v - 0.5}\n' for u, v in CORNERS))
            f.write('f ' + ' '.join(f'{i * 4 + c}/{c}/1' for c in (1, 2, 3, 4)) + '\n')


if __name__ == '__main__':
    main(sys.argv[1])
