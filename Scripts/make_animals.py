"""Shapes the reindeer and the husky as OBJ files in cm, facing +X, standing on z = 0: make_animals.py <folder>

Each animal is cut into the parts that SkyDreamerAnimal.cpp turns: the body, the neck with the head, the tail,
and every leg as an upper and a lower piece. The joints it turns them at are listed in the same order there.
Needs numpy 2.3.4, like make_camp.py.
"""
import sys

import numpy as np

from make_camp import V, capsule, ellipsoid, join, noise, save, surface


def split(shape, below, step, low, high, top, bottom):
    """One shape in two materials: bottom where below(p) is negative, top elsewhere."""
    return {top: surface(lambda p: np.maximum(shape(p), -below(p)), low, high, step),
            bottom: surface(lambda p: np.maximum(shape(p), below(p)), low, high, step)}


def legs(name, upper, lower):
    """Upper and lower pieces of each leg, left (+y) and right (-y), front and hind. The shapes are given for the left legs."""
    def mirrored(pieces, s):
        result = {}
        for material, (shape, low, high, step) in pieces.items():
            if s > 0:
                result[material] = surface(shape, low, high, step)
            else:
                result[material] = surface(lambda p, shape=shape: shape(p * V(1, -1, 1)), (low[0], -high[1], low[2]), (high[0], -low[1], high[2]), step)
        return result
    parts = {}
    for end in ('Front', 'Hind'):
        for side, s in (('L', 1), ('R', -1)):
            parts[f'{name}{end}{side}Upper'] = mirrored(upper[end], s)
            parts[f'{name}{end}{side}Lower'] = mirrored(lower[end], s)
    return parts


# Joints in cm, for the left legs (the right ones mirror them): shoulder and knee in front, hip and hock behind.
REINDEER_JOINTS = {'Neck': (52, 0, 94), 'Tail': (-66, 0, 100),
                   'FrontHip': (44, 12, 92), 'FrontKnee': (46, 12, 50), 'HindHip': (-50, 12, 92), 'HindKnee': (-58, 12, 46)}
HUSKY_JOINTS = {'Neck': (26, 0, 44), 'Tail': (-33, 0, 50),
                'FrontHip': (20, 7, 46), 'FrontKnee': (21, 7, 24), 'HindHip': (-22, 7, 46), 'HindKnee': (-27, 7, 20)}


def reindeer():
    def body(p):
        torso = join(10, ellipsoid(p, (0, 0, 93), (60, 24, 27)), ellipsoid(p, (36, 0, 93), (30, 24, 29)),
                     ellipsoid(p, (-42, 0, 96), (26, 22, 25)), ellipsoid(p, (30, 0, 112), (18, 12, 10)))
        return torso + 1.2 * noise(p, 7) + 0.5 * noise(p, 2.5, 1)

    def head(p):
        neck = capsule(p, (50, 0, 98), (84, 0, 140), 15.5, 10.5)[0]
        skull = capsule(p, (86, 0, 144), (112, 0, 131), 9.5, 6.5)[0]
        muzzle = ellipsoid(p, (114, 0, 129), (9, 6.5, 6.8))
        ears = np.min([capsule(p, (86, s * 8, 151), (84, s * 16, 156), 2.8, 1.6)[0] for s in (-1, 1)], 0)
        return join(5, neck, skull, muzzle, ears) + 1.0 * noise(p, 5) + 0.4 * noise(p, 2, 1)

    def mane(p):
        return ellipsoid(p, (64, 0, 104), (17, 12, 14)) + 2.2 * noise(p * V(1, 1, 0.4), 2.5) + 1.2 * noise(p, 6, 2)

    def nose(p):
        eyes = np.min([ellipsoid(p, (101, s * 7.6, 143), (1.7, 1.2, 1.5)) for s in (-1, 1)], 0)
        return np.minimum(ellipsoid(p, (121.5, 0, 129.5), (3.4, 4.5, 3.4)), eyes)

    def antlers(p):
        result = 1e9
        for s in (-1, 1):
            beam = [(89, s * 5, 151), (76, s * 16, 170), (62, s * 26, 190), (62, s * 28, 211), (76, s * 23, 224)]
            for (a, b), (r0, r1) in zip(zip(beam, beam[1:]), ((2.6, 2.2), (2.2, 1.9), (1.9, 1.6), (1.6, 1.1))):
                result = np.minimum(result, capsule(p, a, b, r0, r1)[0])
            for a, b in (((76, s * 16, 170), (92, s * 17, 180)), ((62, s * 26, 190), (78, s * 32, 200)),
                         ((62, s * 28, 211), (56, s * 34, 224)), ((89, s * 6, 153), (104, s * 3, 162)), ((95, s * 4.4, 158), (106, s * 8, 168))):
                result = np.minimum(result, capsule(p, a, b, 1.5, 0.7)[0])
        return result + 0.25 * noise(p, 1.5)

    def tail(p):
        return ellipsoid(p, (-68, 0, 99), (6, 6, 10)) + 1.5 * noise(p, 2.5)

    def hoof(c):
        return lambda p: ellipsoid(p, c, (6.5, 5, 4.2))

    upper = {'Front': {'ReindeerCoat': (lambda p: capsule(p, (44, 12, 96), (46, 12, 50), 9.5, 5.2)[0] + 0.8 * noise(p, 5), (30, -2, 40), (60, 26, 110), 1.3)},
             'Hind': {'ReindeerCoat': (lambda p: join(4, capsule(p, (-50, 12, 98), (-44, 12, 72), 13, 8.5)[0], capsule(p, (-44, 12, 72), (-58, 12, 46), 7.5, 4.4)[0]) + 0.8 * noise(p, 5),
                                       (-70, -6, 38), (-28, 30, 114), 1.4)}}
    lower = {'Front': {'ReindeerPale': (lambda p: capsule(p, (46, 12, 50), (47, 12, 7), 4.2, 3.0)[0], (40, 6, 2), (53, 18, 56), 0.9),
                       'Hoof': (hoof((49, 12, 4.2)), (41, 5, -1), (57, 19, 10), 0.9)},
             'Hind': {'ReindeerPale': (lambda p: capsule(p, (-58, 12, 46), (-54, 12, 7), 4.0, 3.0)[0], (-64, 6, 2), (-48, 18, 52), 0.9),
                      'Hoof': (hoof((-51, 12, 4.2)), (-59, 5, -1), (-43, 19, 10), 0.9)}}
    parts = {
        'ReindeerBody': split(body, lambda p: p[..., 2] - 74 - 0.08 * p[..., 0] - 9 * noise(p, 14) - 3 * noise(p, 5, 1), 2.0, (-74, -28, 60), (70, 28, 126), 'ReindeerCoat', 'ReindeerPale'),
        'ReindeerHead': {'ReindeerCoat': surface(head, (32, -22, 80), (126, 22, 162), 1.3), 'ReindeerPale': surface(mane, (42, -17, 86), (86, 17, 125), 1.4),
                         'Eyes': surface(nose, (98, -10, 124), (126, 10, 146), 0.35), 'Antler': surface(antlers, (50, -40, 146), (110, 40, 232), 0.8)},
        'ReindeerTail': {'ReindeerPale': surface(tail, (-80, -9, 86), (-61, 9, 110), 1.0)},
    }
    parts.update(legs('Reindeer', upper, lower))
    return parts


def husky():
    def body(p):
        torso = join(6, ellipsoid(p, (0, 0, 45), (28, 12.5, 13)), ellipsoid(p, (18, 0, 46), (15, 13, 15.5)),
                     ellipsoid(p, (-20, 0, 46), (14, 12, 12.5)))
        return torso + 0.9 * noise(p, 4) + 0.4 * noise(p, 1.6, 1)

    def head(p):
        ruff = capsule(p, (25, 0, 44), (39, 0, 59), 11, 8.5)[0]
        skull = ellipsoid(p, (45, 0, 63), (10, 8.5, 8.2))
        muzzle = capsule(p, (51, 0, 60), (61, 0, 57.5), 4.6, 3.2)[0]
        ears = np.min([capsule(p, (42, s * 5, 69), (41, s * 6.2, 78), 3.0, 0.5)[0] for s in (-1, 1)], 0)
        return join(3, ruff, skull, muzzle, ears) + 0.7 * noise(p, 3) + 0.3 * noise(p, 1.4, 1)

    def nose(p):
        eyes = np.min([ellipsoid(p, (52.5, s * 4.2, 64.5), (1.1, 0.9, 1.0)) for s in (-1, 1)], 0)
        return np.minimum(ellipsoid(p, (62.2, 0, 58.2), (1.9, 2.3, 1.7)), eyes)

    def tail(p):
        curl = [(-33, 0, 50), (-43, 0, 60), (-41, 0, 70), (-31, 0, 72), (-24, 0, 66)]
        return np.min([capsule(p, a, b, r0, r1)[0] for (a, b), (r0, r1) in zip(zip(curl, curl[1:]), ((4.2, 5), (5, 5), (5, 4), (4, 2.6)))], 0) + 1.2 * noise(p, 2)

    upper = {'Front': {'HuskyWhite': (lambda p: capsule(p, (20, 7, 48), (21, 7, 24), 5.6, 3.4)[0] + 0.4 * noise(p, 2.5), (12, 0, 18), (30, 15, 56), 0.8)},
             'Hind': {'HuskyGrey': (lambda p: join(2.5, capsule(p, (-22, 7, 48), (-17, 7, 32), 7.5, 5)[0], capsule(p, (-17, 7, 32), (-27, 7, 20), 4.5, 3)[0]) + 0.4 * noise(p, 2.5),
                                    (-34, -2, 14), (-8, 16, 58), 0.8)}}
    lower = {'Front': {'HuskyWhite': (lambda p: join(1.5, capsule(p, (21, 7, 24), (22, 7, 4), 2.7, 2.2)[0], ellipsoid(p, (24, 7, 2.4), (3.6, 2.7, 2.4))), (16, 2, -1), (30, 12, 28), 0.7)},
             'Hind': {'HuskyWhite': (lambda p: join(1.5, capsule(p, (-27, 7, 20), (-25, 7, 4), 2.5, 2.2)[0], ellipsoid(p, (-23, 7, 2.4), (3.6, 2.7, 2.4))), (-32, 2, -1), (-18, 12, 24), 0.7)}}
    parts = {
        'HuskyBody': split(body, lambda p: p[..., 2] - 41 + 0.12 * p[..., 0] - 4 * noise(p, 9) - 1.5 * noise(p, 3, 1), 1.0, (-36, -16, 30), (36, 16, 64), 'HuskyGrey', 'HuskyWhite'),
        'HuskyHead': {**split(head, lambda p: np.minimum(p[..., 2] - 57 - 0.35 * (p[..., 0] - 40) + 3.5 * np.exp(-((p[..., 1] / 3.5) ** 2)) * (p[..., 0] > 44), 52 - p[..., 0]) - 1.5 * noise(p, 3), 0.75, (12, -14, 30), (66, 14, 80), 'HuskyGrey', 'HuskyWhite'),
                      'Eyes': surface(nose, (50, -7, 55), (65, 7, 67), 0.25)},
        'HuskyTail': split(tail, lambda p: p[..., 0] + 27 - 2 * noise(p, 2), 0.9, (-50, -7, 44), (-18, 7, 80), 'HuskyGrey', 'HuskyWhite'),
    }
    parts.update(legs('Husky', upper, lower))
    return parts


if __name__ == '__main__':
    for name, parts in dict(**reindeer(), **husky()).items():
        save(f'{sys.argv[1]}/{name}.obj', parts)
