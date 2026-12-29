"""Compares the sound of K2VAST with K2000 Reborn.

    compare.py <folder of play_reborn> <folder of play_k2vast>     (needs numpy)

Each folder has some takes of each sound. No two takes of a K2000 are equal, because its LFOs and random values run on between
the notes. So the question is not "are they equal?", but "is K2VAST further from Reborn than Reborn is from itself?".
The distance is the mean difference in dB of what is heard, in third octaves and half seconds. Use 8 takes or more to judge one sound.

Setups are further on purpose: K2VAST lets them answer velocity like programs (tables 33 and 35 of Master, see respond() in
player/k2000_engine.cpp), and Reborn has the curve of the K2000's own keys. With that curve in K2VAST too, they are equal.
"""
import os, sys
from itertools import combinations
import numpy as np

RATE, SIZE, HOP = 48000, 4096, 2400
WINDOW = np.hanning(SIZE)[:, None]
BAND = np.digitize(np.fft.rfftfreq(SIZE, 1 / RATE), [20 * 2 ** (i / 3) for i in range(31)])


def energy(path):
    x = np.fromfile(path, np.float32).reshape(-1, 2)
    out = []
    for at in range(0, len(x) - SIZE, HOP):
        s = (np.abs(np.fft.rfft(x[at:at + SIZE] * WINDOW, axis=0)) ** 2).sum(1)
        out.append(np.bincount(BAND, s, 33)[1:32])
    return np.add.reduceat(np.array(out), np.arange(0, len(out), 10), axis=0)


def distance(a, b):
    top = max(a.max(), b.max())
    if top <= 0:
        return 0.0
    heard = np.maximum(a, b) > top * 1e-4
    return float(np.abs(10 * np.log10((a + top * 1e-5) / (b + top * 1e-5)))[heard].mean())


def level(a):
    return 10 * np.log10(a.sum() + 1e-12)


def takes(folder):
    d = {}
    for f in sorted(os.listdir(folder)):
        d.setdefault(f.rsplit(".", 1)[0], []).append(os.path.join(folder, f))
    return d


def main(reborn, ours):
    a, b, far = takes(reborn), takes(ours), 0
    names = sorted(set(a) & set(b), key=lambda n: (n[0], int(n[1:])))
    for n in names:
        x, y = [energy(p) for p in a[n]], [energy(p) for p in b[n]]
        own = [distance(p, q) for p, q in combinations(x, 2)] or [0.0]
        both = [distance(p, q) for p in x for q in y]
        change = np.mean([level(p) for p in y]) - np.mean([level(p) for p in x])
        wrong = np.mean(both) > np.mean(own) * 1.5 + 0.5
        far += wrong
        print(f"{n:6} Reborn to itself {np.mean(own):5.2f} dB, K2VAST to Reborn {np.mean(both):5.2f} dB, level {change:+5.2f} dB{'   <-- further' if wrong else ''}")
    print(f"{len(names)} sounds, {far} further from Reborn than Reborn from itself")
    return 1 if far else 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:3]))
