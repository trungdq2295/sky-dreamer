"""Builds the snowy spruce branch pictures from photographed twigs: make_bough.py <folder with Poly Haven fir_tree_01 files>

Needs numpy 2.3.4 and pillow 12.0.0. The results are kept in Art, so this only runs when the branch should change.
"""
import math
import os
import random
import sys

import numpy as np
from PIL import Image, ImageFilter

SIZE = (2048, 1024)
ART = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../Art')
# Twig boxes in the 700 pixel overview, with the point where each twig grows from.
TWIGS = [((134, 30, 298, 220), (213, 218)), ((456, 28, 658, 260), (566, 258)), ((212, 282, 450, 545), (338, 543)),
         ((444, 316, 668, 582), (552, 580)), ((378, 68, 414, 160), (391, 158))]


def clean(twig, root):
    """Removes pieces of neighbouring twigs, keeping only what connects to the root."""
    small = twig.getchannel('A').filter(ImageFilter.MaxFilter(9)).resize((twig.width // 8, twig.height // 8), Image.BOX)
    solid = np.asarray(small) > 20
    ys, xs = np.nonzero(solid)
    nearest = np.argmin((xs - root[0] / 8) ** 2 + (ys - root[1] / 8) ** 2)
    keep, queue = np.zeros_like(solid), [(ys[nearest], xs[nearest])]
    while queue:
        y, x = queue.pop()
        if 0 <= y < solid.shape[0] and 0 <= x < solid.shape[1] and solid[y, x] and not keep[y, x]:
            keep[y, x] = True
            queue += [(y + 1, x), (y - 1, x), (y, x + 1), (y, x - 1)]
    mask = Image.fromarray((keep * 255).astype('uint8')).resize(twig.size, Image.NEAREST)
    twig = twig.copy()
    twig.putalpha(Image.fromarray(np.minimum(np.asarray(twig.getchannel('A')), np.asarray(mask))))
    return twig


def main(source):
    rng = random.Random(8)
    color = Image.open(f'{source}/fir_tree_01_twig_diff.png').convert('RGB')
    color.putalpha(Image.open(f'{source}/fir_tree_01_twig_alpha.png').convert('L'))
    unit = color.width / 700
    twigs = [(color.crop([int(v * unit) for v in box]), ((root[0] - box[0]) * unit, (root[1] - box[1]) * unit)) for box, root in TWIGS]
    twigs = [(clean(twig, root), root) for twig, root in twigs]
    canvas = Image.new('RGBA', SIZE, (0, 0, 0, 0))

    def stamp(x, y, angle, length, shade):
        twig, root = rng.choice(twigs[:4]) if length > 120 else twigs[4]
        scale = length / twig.height
        c, s = math.cos(angle + math.pi / 2) / scale, math.sin(angle + math.pi / 2) / scale
        reach = int(length * 1.3)
        left, top = int(x) - reach, int(y) - reach
        dx, dy = left - x, top - y
        moved = twig.transform((2 * reach, 2 * reach), Image.AFFINE,
                               (c, s, root[0] + c * dx + s * dy, -s, c, root[1] - s * dx + c * dy), Image.BICUBIC)
        pixels = np.asarray(moved).astype(float)
        pixels[..., :3] *= shade
        moved = Image.fromarray(pixels.clip(0, 255).astype('uint8'), 'RGBA')
        box = (max(0, left), max(0, top))
        canvas.alpha_composite(moved.crop((box[0] - left, box[1] - top, 2 * reach, 2 * reach)).crop(
            (0, 0, min(2 * reach, SIZE[0] - box[0]), min(2 * reach, SIZE[1] - box[1]))), box)

    middle = SIZE[1] / 2
    stem = lambda u: (30 + u * 1860, middle + 26 * math.sin(u * 5))
    sides = []
    for i in range(15):
        u = 0.03 + 0.93 * i / 15
        for side in (-1, 1):
            reach = 470 * (1 - u) ** 0.62 * min(1, 0.45 + u * 3.2) * rng.uniform(0.66, 1.0) + 40
            sides.append((u + rng.uniform(-0.012, 0.012), side, reach, rng.uniform(0.72, 1.0)))
    for layer in (0.62, 1.0):
        for u, side, reach, lean in sides:
            x, y = stem(u)
            angle = side * lean
            for step in range(max(2, int(reach / 62))):
                along = (step + rng.random() * 0.5) * 62
                px, py = x + along * math.cos(angle), y + along * math.sin(angle)
                stamp(px, py, angle + rng.uniform(-0.35, 0.35), min(165, 110 + 0.2 * (reach - along)) * rng.uniform(0.85, 1.1),
                      layer * rng.uniform(0.8, 1.1))
        for i in range(26):
            x, y = stem(i / 26)
            stamp(x, y, rng.uniform(-0.3, 0.3), 150, layer)
    canvas = canvas.crop((0, 0, *SIZE))

    pixels = np.asarray(canvas).astype(float) / 255
    alpha = pixels[..., 3]
    blur = lambda a, r: np.asarray(Image.fromarray((a * 255).clip(0, 255).astype('uint8')).filter(ImageFilter.GaussianBlur(r))).astype(float) / 255
    noise = np.random.default_rng(3)
    cloud = sum(np.asarray(Image.fromarray((noise.random((4 * k, 8 * k)) * 255).astype('uint8')).resize(SIZE, Image.BICUBIC)).astype(float) / 255 * w
                for k, w in ((4, 0.40), (11, 0.35), (32, 0.25)))
    snow = np.clip((blur(alpha, 9) * 1.15 + (cloud - 0.5) * 2.6 - 0.80) * 5, 0, 1)
    snow = blur(snow, 2.5) * np.clip(blur(alpha, 9) * 5 - 0.5, 0, 1)
    height = blur(snow, 6) * 1.0 + blur(alpha, 2) * 0.35
    gy, gx = np.gradient(height)
    normal = np.dstack([-gx * 14, -gy * 14, np.ones_like(gx)])
    normal /= np.linalg.norm(normal, axis=2, keepdims=True)
    opacity = np.maximum(alpha, np.clip(snow * 1.4 - 0.3, 0, 1))

    # Spread the needle color outwards so no dark edge shows around it.
    rgb, weight = pixels[..., :3] * alpha[..., None], alpha
    fill = np.dstack([blur(rgb[..., c], 12) for c in range(3)]) / np.maximum(blur(weight, 12), 0.02)[..., None]
    rgb = pixels[..., :3] * alpha[..., None] + fill.clip(0, 1) * (1 - alpha[..., None])
    save = lambda a, name: Image.fromarray((a * 255).clip(0, 255).astype('uint8')).save(f'{ART}/{name}', optimize=True)
    save(np.dstack([rgb, opacity]), 'T_Bough.png')
    save(np.dstack([normal[..., 0] * 0.5 + 0.5, normal[..., 1] * 0.5 + 0.5, snow]), 'T_BoughSnow.png')


if __name__ == '__main__':
    main(sys.argv[1])
