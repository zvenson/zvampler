#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later – Copyright 2026 Sven Trogus (zvenson)
"""The SAMPLER's demo kit: 15 sounds made here from scratch (no samples of anyone else) and, on pad 16, a demo song of
our own (a GROOVE demo). Writes runtime/web/firmware/sampler.seed/ – the browser puts it into the firmware's storage the
first time it starts, and the SAMPLER lays the kit onto its pads when it has no kit of its own yet.
    python3 firmware/sampler/demo/mkdemo.py
"""
import json, os, shutil, struct, wave
import numpy as np
from scipy import signal

SR = 48000
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '../../..'))
OUT = os.path.join(ROOT, 'runtime/web/firmware/sampler.seed')
rng = np.random.default_rng(92)


def t(sec): return np.arange(int(sec * SR)) / SR
def noise(sec): return rng.uniform(-1, 1, int(sec * SR))
def env(sec, decay, attack=0.001):
    x = t(sec); return np.minimum(x / attack, 1.0) * np.exp(-x / decay)
def bp(x, lo, hi, order=2): return signal.sosfilt(signal.butter(order, [lo, hi], 'band', fs=SR, output='sos'), x)
def hp(x, f, order=2): return signal.sosfilt(signal.butter(order, f, 'high', fs=SR, output='sos'), x)
def lp(x, f, order=2): return signal.sosfilt(signal.butter(order, f, 'low', fs=SR, output='sos'), x)
def sweep(f0, f1, tau, sec):            # a frequency gliding from f0 to f1 (exponentially): the phase
    x = t(sec); f = f1 + (f0 - f1) * np.exp(-x / tau); return 2 * np.pi * np.cumsum(f) / SR
def saw(freq, sec, detune=0.0):
    x = t(sec); ph = (x * freq * (1 + detune) + rng.uniform()) % 1.0; return 2 * ph - 1
def note(n): return 440.0 * 2 ** ((n - 69) / 12)
def norm(x, peak=0.89): return x * (peak / max(1e-9, np.max(np.abs(x))))
def fade(x, ms=3):
    n = int(ms * SR / 1000); x = x.copy(); r = np.linspace(1, 0, n); x[-n:] *= r if x.ndim == 1 else r[:, None]; return x


def kick():
    x = np.sin(sweep(170, 47, 0.035, 0.6)) * env(0.6, 0.32)
    click = hp(noise(0.006), 2000) * np.linspace(1, 0, int(0.006 * SR)) * 0.5
    x[:len(click)] += click
    return norm(np.tanh(1.8 * x))
def snare():
    tone = (np.sin(sweep(240, 185, 0.02, 0.35)) + 0.5 * np.sin(2 * np.pi * 330 * t(0.35))) * env(0.35, 0.06)
    nz = bp(noise(0.35), 1500, 9000) * env(0.35, 0.11)
    return norm(np.tanh(1.5 * (0.6 * tone + 1.2 * nz)))
def clap():
    x = np.zeros(int(0.4 * SR)); nz = bp(noise(0.4), 900, 4500, 3)
    for k, d in enumerate([0, 0.011, 0.022]):
        i = int(d * SR); x[i:] += nz[i:] * env(0.4 - d, 0.008)[:len(x) - i] * (0.8 if k < 2 else 1)
    i = int(0.03 * SR); x[i:] += nz[i:] * env(0.4 - 0.03, 0.12)[:len(x) - i] * 0.6
    return norm(x, 0.8)
def metal(sec, decay):                  # six square waves at odd ratios, as the classic hats do
    x = sum(np.sign(np.sin(2 * np.pi * f * t(sec))) for f in [205.3, 304.4, 369.6, 522.7, 540.0, 800.0])
    return hp(bp(x, 6000, 15000) + 0.4 * hp(noise(sec), 8000), 7000) * env(sec, decay)
def hat(): return norm(metal(0.15, 0.03), 0.5)
def openhat(): return norm(fade(metal(0.7, 0.22), 20), 0.5)
def rim():
    x = (np.sin(2 * np.pi * 1700 * t(0.08)) * 0.6 + np.sin(2 * np.pi * 480 * t(0.08))) * env(0.08, 0.012)
    return norm(np.tanh(2 * (x + hp(noise(0.08), 3000) * env(0.08, 0.004) * 0.6)), 0.75)
def tom(): return norm(np.tanh(1.3 * np.sin(sweep(150, 92, 0.06, 0.6)) * env(0.6, 0.22)))
def shaker():
    x = hp(noise(0.2), 5000, 3) * np.minimum(t(0.2) / 0.02, 1) * np.exp(-t(0.2) / 0.05); return norm(x, 0.45)
def b808():                             # C2, a long sine with a little growl
    x = np.sin(sweep(note(36) * 2, note(36), 0.015, 1.8)) * env(1.8, 0.9, 0.002)
    return norm(fade(np.tanh(2.2 * x), 30))
def bass():                             # C2, two saws through a closing low-pass
    sec = 0.9; x = saw(note(36), sec) + saw(note(36), sec, 0.006)
    cut = 180 + 2200 * np.exp(-t(sec) / 0.08); y = np.zeros_like(x); s1 = s2 = 0.0
    for i in range(len(x)):             # a two-pole low-pass that follows `cut`
        a = 1 - np.exp(-2 * np.pi * cut[i] / SR); s1 += a * (x[i] - s1); s2 += a * (s1 - s2); y[i] = s2
    return norm(fade(y * env(sec, 0.35, 0.003), 20))
def chord(notes, sec, decay, cutoff, wide=True):
    l = sum(saw(note(n), sec, -0.004) for n in notes); r = sum(saw(note(n), sec, 0.004) for n in notes) if wide else l
    e = np.minimum(t(sec) / 0.01, 1) * np.exp(-t(sec) / decay)
    return np.stack([lp(l, cutoff, 3) * e, lp(r, cutoff, 3) * e], 1)
def chord_cm9(): return norm(fade(chord([48, 51, 55, 58, 62], 2.0, 0.9, 2200), 40))
def stab(): return norm(fade(chord([60, 63, 67, 70], 0.35, 0.12, 3500), 10))
def atmo():
    sec = 4.0; x = t(sec); sw = np.sin(np.pi * x / sec) ** 2
    l = 0.5 * np.sin(2 * np.pi * note(60) * x) + 0.35 * np.sin(2 * np.pi * note(67) * 1.002 * x) + 0.2 * lp(noise(sec), 900)
    r = 0.5 * np.sin(2 * np.pi * note(60) * 0.998 * x) + 0.35 * np.sin(2 * np.pi * note(67) * x) + 0.2 * lp(noise(sec), 900)
    lfo = 0.75 + 0.25 * np.sin(2 * np.pi * 0.5 * x)
    return norm(np.stack([l * sw * lfo, r * sw * (1.5 - lfo)], 1), 0.7)
def zap(): return norm(np.sin(sweep(3200, 70, 0.05, 0.35)) * env(0.35, 0.12) + 0.1 * hp(noise(0.35), 4000) * env(0.35, 0.02), 0.8)


def place(buf, x, at, gain=1.0, pan=0.0):
    i = int(at * SR)
    if x.ndim == 1: x = np.stack([x * (1 - max(pan, 0)), x * (1 + min(pan, 0))], 1)
    n = min(len(x), len(buf) - i); buf[i:i + n] += x[:n] * gain
def brk():                              # two bars of boom bap at 92 BPM, swung sixteenths – made from the kit above
    bpm = 92; q = 60 / bpm; bars = 2; buf = np.zeros((int(bars * 4 * q * SR) + SR, 2))
    s16 = lambda k: (k // 2) * q / 2 + (k % 2) * q / 4 * 1.16   # a sixteenth, the off ones late (58 % swing)
    K, S, H, OH, R, SH = kick(), snare(), hat(), openhat(), rim(), shaker()
    for bar in range(bars):
        o = bar * 4 * q
        for k in [0, 7, 10] + ([13] if bar else []): place(buf, K, o + s16(k), 0.95)
        for k in [4, 12]: place(buf, S, o + s16(k), 0.8)
        if bar: place(buf, S, o + s16(15), 0.3)
        for k in range(0, 16, 2): place(buf, H if k != 14 else OH, o + s16(k), 0.55 if k % 4 else 0.7, 0.25)
        for k in [3, 11]: place(buf, R, o + s16(k), 0.35, -0.3)
        for k in range(1, 16, 2): place(buf, SH, o + s16(k), 0.25, -0.2)
    buf = buf[:int(bars * 4 * q * SR)]
    return norm(np.tanh(1.2 * buf), 0.89)


KIT = [  # pad, file, name, maker
    (1, '01-kick.wav', 'KICK', kick), (2, '02-snare.wav', 'SNARE', snare), (3, '03-clap.wav', 'CLAP', clap),
    (4, '04-hat.wav', 'HAT', hat), (5, '05-openhat.wav', 'OPEN HAT', openhat), (6, '06-rim.wav', 'RIM', rim),
    (7, '07-tom.wav', 'TOM', tom), (8, '08-shaker.wav', 'SHAKER', shaker), (9, '09-808.wav', '808', b808),
    (10, '10-bass.wav', 'BASS', bass), (11, '11-chord.wav', 'CHORD', chord_cm9), (12, '12-stab.wav', 'STAB', stab),
    (13, '13-break-92.wav', 'BREAK 92', brk), (14, '14-atmo.wav', 'ATMO', atmo), (15, '15-zap.wav', 'ZAP', zap),
]
SONG = os.path.join(ROOT, 'runtime/web/firmware/player.seed/vibe-demos/groove-demo-124.mp3')   # our own GROOVE demo


def write(path, x):
    x = np.clip(x, -1, 1); ch = 1 if x.ndim == 1 else 2
    with wave.open(path, 'wb') as w:
        w.setnchannels(ch); w.setsampwidth(2); w.setframerate(SR); w.writeframes((x * 32767).astype('<i2').tobytes())


if __name__ == '__main__':
    os.makedirs(os.path.join(OUT, 'demo'), exist_ok=True)
    files = []
    for pad, f, name, make in KIT:
        write(os.path.join(OUT, 'demo', f), make()); files.append('demo/' + f)
    if False and os.path.exists(SONG):   # (3.11.2026, Sven: the long song on pad 16 ran on forever once hit – out of the demo kit)
        shutil.copy(SONG, os.path.join(OUT, 'demo', '16-song-124.mp3')); files.append('demo/16-song-124.mp3')
    json.dump({'version': 1, 'files': files}, open(os.path.join(OUT, 'index.json'), 'w'), indent=1)
    print(OUT, len(files), 'files', sum(os.path.getsize(os.path.join(OUT, f)) for f in files) // 1024, 'KB')
