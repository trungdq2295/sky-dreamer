"""Cuts the field recordings into single footsteps and seamless loops: make_sounds.py <folder>"""
import math
import os
import subprocess
import sys
import tempfile
import wave
from array import array

RATE = 48000
BLOCK = RATE // 100
RECORDINGS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../Recordings')


def load(name, channels):
    with tempfile.TemporaryDirectory() as folder:
        path = f'{folder}/out.wav'
        subprocess.run(['afconvert', '-f', 'WAVE', '-d', f'LEI16@{RATE}', '-c', str(channels),
                        f'{RECORDINGS}/{name}.mp3', path], check=True)
        with wave.open(path) as f:
            samples = array('h', f.readframes(f.getnframes()))
    return [[s / 32768 for s in samples[c::channels]] for c in range(channels)]


def highpass(samples, cutoff):
    a = math.exp(-2 * math.pi * cutoff / RATE)
    for _ in range(2):
        out, y, last = [], 0.0, 0.0
        for x in samples:
            y = a * (y + x - last)
            last = x
            out.append(y)
        samples = out
    return samples


def loudness(samples):
    return math.sqrt(sum(s * s for s in samples) / max(1, len(samples)))


def steps(samples, count, size=1):
    """The cleanest single steps: quiet at both ends and close to the usual loudness. A larger size finds longer sounds."""
    levels = [loudness(samples[i:i + BLOCK]) for i in range(0, len(samples) - BLOCK, BLOCK)]
    near = 6 * size
    smooth = [sum(levels[max(0, i - near):i + near + 1]) / len(levels[max(0, i - near):i + near + 1]) for i in range(len(levels))]
    peaks = [i for i in range(30 * size, len(smooth) - 60 * size) if smooth[i] == max(smooth[i - 20 * size:i + 20 * size + 1])]
    found = []
    for before, peak, after in zip(peaks, peaks[1:], peaks[2:]):
        start = min(range(max(before, peak - 35 * size), peak), key=lambda i: smooth[i])
        end = min(range(peak + 1, min(after, peak + 50 * size)), key=lambda i: smooth[i])
        if end - start >= 25 * size:
            found.append((start, end, smooth[peak], max(smooth[start], smooth[end]) / smooth[peak]))
    usual = sorted(f[2] for f in found)[len(found) // 2]
    found.sort(key=lambda f: f[3] + 0.5 * abs(math.log(f[2] / usual)))
    result = []
    for start, end, _, _ in found[:count]:
        cut = samples[start * BLOCK:end * BLOCK]
        rise, fall, n = int(0.015 * RATE), int(0.09 * RATE), len(cut)
        cut = [s * min(1, i / rise) * min(1, (n - i) / fall) for i, s in enumerate(cut)]
        loud = loudness(cut)
        result.append([0.045 * s / loud for s in cut])
    return result


def loop(channels, start, seconds, blend):
    """Blends what follows the loop into its beginning, so the end runs into the start."""
    n, tail, first = int(seconds * RATE), int(blend * RATE), int(start * RATE)
    out = []
    for samples in channels:
        cut = samples[first:first + n + tail]
        for i in range(tail):
            t = i / tail * math.pi / 2
            cut[i] = cut[i] * math.sin(t) + cut[n + i] * math.cos(t)
        out.append(cut[:n])
    loud = max(loudness(c) for c in out)
    return [[0.055 * s / loud for s in c] for c in out]


def calmest(samples, seconds):
    """Start of the stretch with the fewest sudden noises."""
    size = RATE // 10
    levels = [max(map(abs, samples[i:i + size])) for i in range(0, len(samples) - size, size)]
    n = int(seconds * 10)
    return min(range(0, len(levels) - n, 10), key=lambda i: max(levels[i:i + n]) / (sum(levels[i:i + n]) / n)) / 10


def write(path, channels):
    frames = array('h', (int(32767 * max(-1, min(1, s))) for frame in zip(*channels) for s in frame))
    with wave.open(path, 'wb') as f:
        f.setnchannels(len(channels))
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(frames.tobytes())


def main(folder):
    os.makedirs(folder, exist_ok=True)
    for file in os.listdir(folder):
        os.remove(os.path.join(folder, file))
    for recording, name, cutoff, size in (('snow', 'SnowStep', 120, 1), ('pier', 'WoodStep', 60, 1),
                                          ('wade', 'WaterStep', 120, 1), ('swim', 'SwimStroke', 80, 3), ('paddle', 'PaddleStroke', 90, 3)):
        for i, step in enumerate(steps(highpass(load(recording, 1)[0], cutoff), 10, size), 1):
            write(f'{folder}/{name}{i}.wav', [step])
    wind = [highpass(c, 45) for c in load('wind', 2)]
    write(f'{folder}/Wind.wav', loop(wind, calmest(wind[0], 65), 60, 5))
    water = [highpass(load('water', 1)[0], 60)]
    write(f'{folder}/Water.wav', loop(water, 0.5, 40, 4))
    fire = [highpass(load('fire', 1)[0], 60)]
    write(f'{folder}/Fire.wav', loop(fire, 20, 60, 4))
    door = highpass(load('door', 1)[0], 80)
    for name, start, end in (('DoorOpen', 0.15, 2.6), ('DoorClose', 4.4, 6.4)):
        cut = door[int(start * RATE):int(end * RATE)]
        n, rise, fall = len(cut), int(0.05 * RATE), int(0.4 * RATE)
        cut = [s * min(1, i / rise) * min(1, (n - i) / fall) for i, s in enumerate(cut)]
        write(f'{folder}/{name}.wav', [[0.08 * s / loudness(cut) for s in cut]])
    husky = highpass(load('husky', 1)[0], 90)
    for i, (start, end) in enumerate(((1.42, 2.55), (2.64, 2.88), (3.16, 3.44), (3.62, 3.91)), 1):
        cut = husky[int(start * RATE):int(end * RATE)]
        n, edge = len(cut), int(0.02 * RATE)
        cut = [s * min(1, i / edge) * min(1, (n - i) / edge) for i, s in enumerate(cut)]
        write(f'{folder}/Bark{i}.wav', [[0.1 * s / loudness(cut) for s in cut]])
    # Each axe blow is the first loud moment after a quiet second.
    chop = highpass(load('chop', 1)[0], 70)
    blows, quiet = [], 0
    for i in range(0, len(chop) - BLOCK, BLOCK):
        if max(abs(s) for s in chop[i:i + BLOCK]) > 0.5 and quiet > 100:
            blows.append(i)
            quiet = 0
        quiet += 1
    for n, at in enumerate(blows, 1):
        cut = chop[max(0, at - BLOCK * 2):at + int(0.8 * RATE)]
        size, rise, fall = len(cut), int(0.005 * RATE), int(0.3 * RATE)
        cut = [s * min(1, i / rise) * min(1, (size - i) / fall) for i, s in enumerate(cut)]
        write(f'{folder}/Chop{n}.wav', [[0.12 * s / loudness(cut) for s in cut]])
    # The tree creaks for four seconds and hits the ground at 4.5.
    fall = highpass(load('treefall', 1)[0], 40)[:int(6.5 * RATE)]
    gain = 0.09 / loudness(fall[int(4.4 * RATE):int(5 * RATE)])
    write(f'{folder}/TreeFall.wav', [[gain * s for s in fall]])
    # Six seconds of turning the hand drill, and the splashes of a fish taking the bait and going back.
    drill = highpass(load('icedrill', 1)[0], 60)[int(1.5 * RATE):int(7.5 * RATE)]
    for name, cut, level in (('IceDrill', drill, 0.06), ('FishSplash', load('fishsplash', 1)[0], 0.08), ('Plop', load('plop', 1)[0], 0.02)):
        size, fade = len(cut), int(0.05 * RATE)
        gain = level / loudness(cut)
        write(f'{folder}/{name}.wav', [[gain * s * min(1, i / fade, (size - i) / fade) for i, s in enumerate(cut)]])
    breath = [highpass(load('breath', 1)[0], 90)]
    write(f'{folder}/Breath.wav', loop(breath, calmest(breath[0], 6), 6, 0.4))


if __name__ == '__main__':
    main(sys.argv[1])
