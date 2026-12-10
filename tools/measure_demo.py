#!/usr/bin/env python3
"""Measure pitch accuracy before/after correction on the demo files.

For each note of demo/melody.json, estimates F0 by autocorrelation on the
steady part of the note (skipping attack/release) and reports the error in
cents against the target scale note. The 'after' file is latency-shifted,
so the same time windows are used after compensating the engine latency
read from the renderer output... simpler: windows are taken from the middle
of each note, wide enough that the ~40 ms latency does not matter.
"""
import json
import os
import struct
import wave

import numpy as np


def read_wav(path):
    with wave.open(path, "rb") as w:
        sr = w.getframerate()
        n = w.getnframes()
        raw = w.readframes(n)
    x = np.array(struct.unpack("<%dh" % n, raw), dtype=np.float64) / 32768.0
    return x, sr


def estimate_f0(x, sr, fmin=120.0, fmax=700.0):
    tau_min, tau_max = int(sr / fmax), int(sr / fmin)
    best_tau, best_val = -1, -1e18
    x = x - np.mean(x)
    for tau in range(tau_min, min(tau_max, len(x) // 2)):
        v = np.dot(x[:-tau], x[tau:]) / (len(x) - tau)
        if v > best_val:
            best_val, best_tau = v, tau
    if best_tau <= 0:
        return 0.0
    # parabolic refinement
    def ac(tau):
        return np.dot(x[:-tau], x[tau:]) / (len(x) - tau)
    y0, y1, y2 = ac(best_tau - 1), ac(best_tau), ac(best_tau + 1)
    denom = y0 - 2 * y1 + y2
    shift = 0.5 * (y0 - y2) / denom if abs(denom) > 1e-12 else 0.0
    return sr / (best_tau + shift)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    demo = os.path.join(here, "..", "demo")
    with open(os.path.join(demo, "melody.json")) as f:
        meta = json.load(f)

    before, sr = read_wav(os.path.join(demo, "demo_before.wav"))
    after, _ = read_wav(os.path.join(demo, "demo_after.wav"))

    print(f"{'Note':<6}{'Cible Hz':>10}{'Avant (cents)':>16}{'Après (cents)':>16}")
    errs_before, errs_after = [], []
    names = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
    for note in meta["notes"]:
        start = int((note["start"] + 0.18) * sr)
        end = int((note["end"] - 0.12) * sr)
        f_before = estimate_f0(before[start:end], sr)
        f_after = estimate_f0(after[start:end], sr)
        target = note["targetHz"]
        cb = 1200 * np.log2(f_before / target)
        ca = 1200 * np.log2(f_after / target)
        errs_before.append(abs(cb))
        errs_after.append(abs(ca))
        name = f"{names[note['midi'] % 12]}{note['midi'] // 12 - 1}"
        print(f"{name:<6}{target:>10.1f}{cb:>+16.1f}{ca:>+16.1f}")

    mb, ma = float(np.mean(errs_before)), float(np.mean(errs_after))
    print(f"\nErreur moyenne absolue : avant {mb:.1f} cents -> après {ma:.1f} cents "
          f"(réduction x{mb / max(ma, 0.1):.1f})")
    print(f"Erreur max             : avant {max(errs_before):.1f} -> après {max(errs_after):.1f} cents")


if __name__ == "__main__":
    main()
