#!/usr/bin/env python3
"""Generate a synthetic formant voice singing a deliberately off-pitch melody.

The melody uses C-major notes, each sung +30..+50 cents sharp (like an
untrained singer). MeloWave Tune should pull every note back to the scale.
Output: demo/demo_before.wav plus demo/melody.json describing the targets.
"""
import json
import math
import os
import struct
import wave

import numpy as np

SR = 48000
# (midi note, seconds, cents sharp)
MELODY = [
    (60, 0.55, +42),  # C4
    (64, 0.55, +35),  # E4
    (67, 0.55, +48),  # G4
    (72, 0.80, +38),  # C5
    (69, 0.55, +45),  # A4
    (67, 0.55, +33),  # G4
    (64, 0.55, +40),  # E4
    (62, 0.55, +36),  # D4
    (60, 1.00, +44),  # C4
]
GAP = 0.08  # silence between notes, seconds

# Simple vowel "ah" formants (Hz, bandwidth, gain)
FORMANTS = [(730, 80, 1.0), (1090, 90, 0.55), (2440, 120, 0.25), (3400, 160, 0.10)]


def midi_freq(midi, cents=0.0):
    return 440.0 * 2.0 ** ((midi - 69 + cents / 100.0) / 12.0)


def formant_gain(freq):
    g = 0.0
    for fc, bw, amp in FORMANTS:
        g += amp / (1.0 + ((freq - fc) / bw) ** 2)
    return g


def sing_note(midi, dur, cents):
    n = int(dur * SR)
    t = np.arange(n) / SR
    f0 = midi_freq(midi, cents)
    # gentle vibrato (+-6 cents at 5 Hz) and a small pitch scoop at the start
    vib = 6.0 * np.sin(2 * np.pi * 5.0 * t) * np.minimum(1.0, t / 0.25)
    scoop = -18.0 * np.exp(-t / 0.06)
    inst_cents = cents + vib + scoop
    phase = np.cumsum(2 * np.pi * f0 * 2.0 ** ((inst_cents - cents) / 1200.0) / SR)
    sig = np.zeros(n)
    for h in range(1, 24):
        fh = f0 * h
        if fh > 9000:
            break
        sig += formant_gain(fh) * np.sin(h * phase + 0.3 * h) / h ** 0.35
    # breath noise, very low
    rng = np.random.default_rng(midi)
    sig += 0.012 * rng.standard_normal(n)
    # amplitude envelope: attack 60 ms, release 90 ms
    env = np.minimum(1.0, t / 0.06) * np.minimum(1.0, (dur - t) / 0.09)
    return (0.5 * sig * env).astype(np.float32)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    demo_dir = os.path.join(here, "..", "demo")
    os.makedirs(demo_dir, exist_ok=True)

    parts = []
    notes_meta = []
    cursor = 0.0
    gap = np.zeros(int(GAP * SR), dtype=np.float32)
    parts.append(np.zeros(int(0.15 * SR), dtype=np.float32))
    cursor += 0.15
    for midi, dur, cents in MELODY:
        sig = sing_note(midi, dur, cents)
        parts.append(sig)
        notes_meta.append({
            "midi": midi,
            "start": round(cursor, 3),
            "end": round(cursor + dur, 3),
            "centsSharp": cents,
            "targetHz": round(midi_freq(midi), 2),
        })
        cursor += dur
        parts.append(gap)
        cursor += GAP

    audio = np.concatenate(parts)
    audio = audio / max(1e-6, np.max(np.abs(audio))) * 0.85

    out_path = os.path.join(demo_dir, "demo_before.wav")
    with wave.open(out_path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(struct.pack("<%dh" % len(audio),
                                    *(np.clip(audio, -1, 1) * 32767).astype(np.int16)))

    with open(os.path.join(demo_dir, "melody.json"), "w") as f:
        json.dump({"sampleRate": SR, "key": "C major", "notes": notes_meta}, f, indent=2)

    print(f"Wrote {out_path} ({len(audio)/SR:.2f} s, {len(MELODY)} notes, "
          f"all +30..+50 cents sharp)")


if __name__ == "__main__":
    main()
