# Stepped test tones for the aliasing check: 1 s per frequency, -6 dBFS, 48 kHz.
import numpy as np, soundfile as sf, sys
sr = 48000
FREQS = [1000, 2500, 4000, 6000, 8000, 11000, 15000]
seg = []
for f in FREQS:
    t = np.arange(int(1.6 * sr)) / sr
    x = 0.5 * np.sin(2 * np.pi * f * t)
    fade = np.minimum(1, np.minimum(t, t[::-1]) / 0.02)
    seg.append(x * fade); seg.append(np.zeros(int(0.4 * sr)))
y = np.concatenate(seg)
sf.write(sys.argv[1], np.stack([y, y], 1), sr, subtype='FLOAT')
