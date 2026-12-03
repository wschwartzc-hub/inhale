#!/usr/bin/env python3
"""Dibuja los WAV de ExhaleFxCheck --wav: forma de onda L/R y espectrograma de cada efecto, en una sola imagen.

    python3 exhale/tests/fxview.py <carpeta de wav> <salida.png> [filtro]

Sirve para revisar a ojo que cada efecto haga lo que dice (ecos donde deben, cola que cae, filtro que barre...).
Necesita numpy y Pillow.
"""
import sys, wave, glob, os
import numpy as np
from PIL import Image, ImageDraw, ImageFont


def read_wav(path):
    with wave.open(path, 'rb') as w:
        ch, sw, sr, n = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
        raw = w.readframes(n)
    if sw == 3:
        b = np.frombuffer(raw, dtype=np.uint8).reshape(-1, 3)
        x = (b[:, 0].astype(np.int32) | (b[:, 1].astype(np.int32) << 8) | (b[:, 2].astype(np.int32) << 16))
        x = np.where(x >= 1 << 23, x - (1 << 24), x) / float(1 << 23)
    elif sw == 2:
        x = np.frombuffer(raw, dtype=np.int16) / 32768.0
    else:
        x = np.frombuffer(raw, dtype=np.int32) / float(1 << 31)
    return x.reshape(-1, ch).T, sr


def spectrogram(x, sr, width, height):
    nfft, hop = 1024, max(64, len(x) // width)
    frames = []
    win = np.hanning(nfft)
    for i in range(0, max(1, len(x) - nfft), hop):
        frames.append(np.abs(np.fft.rfft(x[i:i + nfft] * win)))
    if not frames:
        return np.zeros((height, width))
    S = np.array(frames).T
    S = 20 * np.log10(S + 1e-9)
    S = np.clip((S - (S.max() - 80)) / 80, 0, 1)
    # eje de frecuencia logarítmico 50 Hz .. 16 kHz
    freqs = np.fft.rfftfreq(nfft, 1 / sr)
    rows = np.geomspace(50, 16000, height)[::-1]
    idx = np.clip(np.searchsorted(freqs, rows), 0, S.shape[0] - 1)
    S = S[idx, :]
    img = np.array(Image.fromarray((S * 255).astype(np.uint8)).resize((width, height)))
    return img / 255.0


def main():
    folder, out = sys.argv[1], sys.argv[2]
    filt = sys.argv[3] if len(sys.argv) > 3 else ''
    files = sorted(f for f in glob.glob(os.path.join(folder, '*.wav')) if filt in os.path.basename(f))
    W, WH, SH, pad = 900, 70, 90, 8
    rowH = 20 + WH * 2 + SH + pad
    img = Image.new('RGB', (W + 2 * pad, rowH * len(files) + pad), (16, 18, 22))
    d = ImageDraw.Draw(img)
    for r, f in enumerate(files):
        x, sr = read_wav(f)
        y0 = pad + r * rowH
        d.text((pad, y0), os.path.basename(f) + '   %.2f s' % (x.shape[1] / sr), fill=(220, 214, 196))
        mx = np.abs(x).max() + 1e-9
        for c in range(2):
            top = y0 + 18 + c * WH
            cols = np.array_split(np.abs(x[c]), W)
            for i, col in enumerate(cols):
                a = (col.max() if len(col) else 0) / mx
                h = a * (WH / 2 - 2)
                d.line([(pad + i, top + WH / 2 - h), (pad + i, top + WH / 2 + h)], fill=(207, 201, 182))
            d.text((pad + 2, top + 2), 'LR'[c], fill=(124, 135, 144))
        spec = spectrogram(x.mean(axis=0), sr, W, SH)
        rgb = np.stack([spec * 230, spec * 200, spec * 120 + 20], axis=-1).astype(np.uint8)
        img.paste(Image.fromarray(rgb), (pad, y0 + 18 + 2 * WH))
    img.save(out)


if __name__ == '__main__':
    main()
