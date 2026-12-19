"""Writes the wind, water and footstep sounds as WAV files: make_sounds.py <folder>"""
import math
import os
import random
import sys
import wave
from array import array
from multiprocessing import Pool

RATE = 48000


def lowpass(samples, cutoff):
    a, y = 1 - math.exp(-2 * math.pi * cutoff / RATE), 0.0
    out = []
    for x in samples:
        y += a * (x - y)
        out.append(y)
    return out


def bandpass(samples, center, q):
    """center is a number, or a function of the sample index."""
    low = band = 0.0
    out = []
    f = 2 * math.sin(math.pi * (center(0) if callable(center) else center) / RATE)
    for i, x in enumerate(samples):
        if callable(center) and i % 64 == 0:
            f = 2 * math.sin(math.pi * center(i) / RATE)
        low += f * band
        band += f * (x - low - band / q)
        out.append(band / q)
    return out


def noise(rng, seconds):
    return [rng.uniform(-1, 1) for _ in range(int(seconds * RATE))]


def drift(rng, seconds):
    """Slow random movement from 0 to 1 that repeats after the given time."""
    waves = [(k, rng.uniform(0, 2 * math.pi), 1 / k ** 0.6) for k in range(1, 8)]
    total = sum(w[2] for w in waves)
    return lambda i: 0.5 + 0.8 * sum(a * math.sin(2 * math.pi * k * i / (seconds * RATE) + p) for k, p, a in waves) / total


def loop(samples, seconds):
    """Blends the extra tail into the start, so the end runs into the beginning."""
    n = int(seconds * RATE)
    tail = len(samples) - n
    out = samples[:n]
    for i in range(tail):
        t = i / tail * math.pi / 2
        out[i] = samples[i] * math.sin(t) + samples[n + i] * math.cos(t)
    return out


def normalize(samples, peak):
    scale = peak / max(1e-9, max(abs(s) for s in samples))
    return [s * scale for s in samples]


def wind_channel(seed):
    seconds, extra = 40, 4
    shared, rng = random.Random(7), random.Random(seed)
    gust, pitch, whistle = (drift(shared, seconds) for _ in range(3))
    rumble = lowpass(lowpass(noise(rng, seconds + extra), 140), 140)
    hush = bandpass(noise(rng, seconds + extra), lambda i: 260 + 320 * pitch(i), 0.8)
    air = bandpass(noise(rng, seconds + extra), lambda i: 620 + 380 * whistle(i), 9)
    mix = []
    for i in range(len(rumble)):
        g = max(0.0, gust(i))
        mix.append(rumble[i] * (2.2 + 2.5 * g) + hush[i] * (0.15 + 0.75 * g * g) + air[i] * 0.5 * g ** 3)
    return loop(mix, seconds)


def water():
    seconds, extra = 24, 3
    rng = random.Random(21)
    bed = loop(lowpass(noise(rng, seconds + extra), 320), seconds)
    n = len(bed)
    out = [s * 0.10 for s in bed]
    t = 0.0
    while t < seconds - 0.8:
        length, size = rng.uniform(1.2, 2.4), rng.uniform(0.4, 1.0)
        splash = bandpass(noise(rng, length), lambda i: 420 + 900 * math.exp(-i / (0.5 * RATE)), 0.7)
        start = int(t * RATE)
        for i, s in enumerate(splash):
            u = i / len(splash)
            out[(start + i) % n] += s * size * math.sin(math.pi * u ** 0.55) ** 2 * 0.8
        for _ in range(rng.randint(2, 6)):
            at, pitch, life = start + int(rng.uniform(0.2, length) * RATE), rng.uniform(260, 640), rng.uniform(0.03, 0.08)
            level = size * rng.uniform(0.02, 0.07)
            for i in range(int(life * 5 * RATE)):
                s = i / RATE
                out[(at + i) % n] += level * min(1, s / 0.004) * math.exp(-s / life) * math.sin(2 * math.pi * pitch * s * (1 + 3 * s))
        t += rng.uniform(1.3, 3.0)
    return out


def snow_step(seed):
    rng = random.Random(100 + seed)
    n = int(0.42 * RATE)
    grains = [0.0] * n
    for center, spread, count in ((0.07, 0.030, 70), (0.20, 0.045, 110)):
        for _ in range(count):
            at = int(max(0.004, rng.gauss(center, spread)) * RATE)
            level, length = rng.uniform(0.2, 1) ** 2, rng.randint(40, 260)
            for i in range(min(length, n - at)):
                grains[at + i] += level * rng.uniform(-1, 1) * (1 - i / length)
    crunch = bandpass(grains, rng.uniform(1300, 1700), 0.7)
    squeak = bandpass(grains, rng.uniform(480, 620), 2.5)
    thump = lowpass([rng.uniform(-1, 1) * math.exp(-i / (0.035 * RATE)) for i in range(n)], 110)
    return [(crunch[i] + 0.5 * squeak[i] + 1.5 * thump[i]) * min(1, (n - i) / 2000) for i in range(n)]


def wood_step(seed):
    rng = random.Random(200 + seed)
    n = int(0.5 * RATE)
    out = [0.0] * n
    tune = rng.uniform(0.92, 1.08)
    for start, force in ((0.005, 1.0), (rng.uniform(0.10, 0.13), 0.45)):
        first = int(start * RATE)
        for pitch, life, level in ((92, 0.070, 1.0), (168, 0.055, 0.8), (295, 0.035, 0.45), (510, 0.020, 0.25), (870, 0.012, 0.12)):
            pitch, level = pitch * tune * rng.uniform(0.97, 1.03), level * force * rng.uniform(0.7, 1.1)
            for i in range(n - first):
                s = i / RATE
                out[first + i] += level * min(1, s / 0.002) * math.exp(-s / life) * math.sin(2 * math.pi * pitch * s)
    scuff = bandpass([rng.uniform(-1, 1) * math.exp(-i / (0.02 * RATE)) for i in range(n)], 900, 0.8)
    return [(out[i] + 0.7 * scuff[i]) * min(1, (n - i) / 2000) for i in range(n)]


def write(path, *channels):
    frames = array('h', (int(32767 * max(-1, min(1, s))) for frame in zip(*channels) for s in frame))
    with wave.open(path, 'wb') as f:
        f.setnchannels(len(channels))
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(frames.tobytes())


def main(folder):
    os.makedirs(folder, exist_ok=True)
    with Pool() as pool:
        wind = pool.map_async(wind_channel, (1, 2))
        lap = pool.apply_async(water)
        snow, wood = pool.map(snow_step, range(6)), pool.map(wood_step, range(6))
        left, right = wind.get()
        peak = max(max(map(abs, left)), max(map(abs, right)))
        write(f'{folder}/Wind.wav', [s * 0.7 / peak for s in left], [s * 0.7 / peak for s in right])
        write(f'{folder}/Water.wav', normalize(lap.get(), 0.7))
    for name, steps in (('SnowStep', snow), ('WoodStep', wood)):
        for i, step in enumerate(steps, 1):
            write(f'{folder}/{name}{i}.wav', normalize(step, 0.7))


if __name__ == '__main__':
    main(sys.argv[1])
