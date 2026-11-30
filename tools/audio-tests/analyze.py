# Measures the listening-test clips and the aliasing renders.
# Usage: analyze.py <docs/audio-tests> <work dir>  -> prints markdown tables
import sys, glob, os, numpy as np, soundfile as sf, pyloudnorm as pyln, scipy.signal as ss, librosa
out_dir, work = sys.argv[1], sys.argv[2]
FREQS = [1000, 2500, 4000, 6000, 8000, 11000, 15000]

def true_peak_db(x, sr):
    up = ss.resample_poly(x, 4, 1, axis=0)
    return 20 * np.log10(np.max(np.abs(up)) + 1e-12)

def pitch_track(path):
    x, sr = sf.read(path, always_2d=True)
    y = x.mean(1).astype(np.float32)
    _, v, _ = librosa.pyin(y, fmin=70, fmax=1000, sr=sr, frame_length=2048, hop_length=256)
    f = librosa.yin(y, fmin=70, fmax=1000, sr=sr, frame_length=2048, hop_length=256)[:len(v)]
    return librosa.hz_to_midi(f), v

def held_note_table():
    print()
    print("Pitch error vs the nearest equal-tempered note (A=440), tune stage only (90s R&B chain, echo/space/width off).")
    print("'Held notes' = frames where the uncorrected pitch moves < 1.5 cents per 5 ms (sustains, not slides).")
    print()
    print("| source | TUNE | all voiced frames, median | held notes, median | held notes within 5 ct |")
    print("|---|---|---|---|---|")
    for src, label in [("sung", "sung vocal (as recorded)"), ("detuned", "same vocal +40 cents")]:
        ref, vr = pitch_track(os.path.join(work, f"pitch_{src}_off.wav"))
        stable = vr & (np.abs(np.gradient(ref)) * 100 < 1.5)
        for t in ["off", "natural", "hard"]:
            m, v = pitch_track(os.path.join(work, f"pitch_{src}_{t}.wav"))
            k = min(len(m), len(stable)); c = (m[:k] - np.round(m[:k])) * 100; s = stable[:k] & v[:k]
            name = {"off": "off", "natural": "natural (speed 60, humanize 30)", "hard": "hard snap (speed 100, humanize 0)"}[t]
            print(f"| {label} | {name} | {np.median(np.abs(c[v[:k]])):.1f} ct | {np.median(np.abs(c[s])):.1f} ct | {np.mean(np.abs(c[s]) < 5) * 100:.0f}% |")

def pitch_stats(x, sr):
    m = x.mean(1) if x.ndim > 1 else x
    y = m.astype(np.float32)
    _, v, _ = librosa.pyin(y, fmin=70, fmax=1000, sr=sr, frame_length=2048)
    f0 = librosa.yin(y, fmin=70, fmax=1000, sr=sr, frame_length=2048)   # continuous estimate
    k = min(len(f0), len(v))
    mid = librosa.hz_to_midi(f0[:k][v[:k]])
    cents = (mid - np.round(mid)) * 100
    return np.median(np.abs(cents)), np.mean(np.abs(cents) < 10) * 100

print("| clip | sample peak dBFS | true peak dBTP (4x) | LUFS-I | short-term spread P95-P10 (LU) | samples at/over 0 dBFS |")
print("|---|---|---|---|---|---|")
for f in sorted(glob.glob(os.path.join(out_dir, "*.wav"))):
    x, sr = sf.read(f, always_2d=True)
    meter = pyln.Meter(sr)
    lufs = meter.integrated_loudness(x)
    st = [meter.integrated_loudness(x[i:i + 3 * sr]) for i in range(0, len(x) - 3 * sr, sr // 2)]
    st = [s for s in st if np.isfinite(s) and s > -70]
    lra = np.percentile(st, 95) - np.percentile(st, 10) if st else 0
    sp = 20 * np.log10(np.max(np.abs(x)) + 1e-12)
    clip = int(np.sum(np.abs(x) >= 0.99999))
    print(f"| {os.path.basename(f)} | {sp:.2f} | {true_peak_db(x, sr):.2f} | {lufs:.1f} | {lra:.1f} | {clip} |")

def alias_metrics(path):
    global worst_full
    worst_full = [-200]
    x, sr = sf.read(path, always_2d=True)
    m = x[:, 0]
    worst_spur, rows = -200, []
    for k, f in enumerate(FREQS):
        a = int((k * 2.0 + 0.4) * sr); seg = m[a:a + sr]
        w = np.blackman(len(seg)); X = np.abs(np.fft.rfft(seg * w)) ** 2
        fr = np.fft.rfftfreq(len(seg), 1 / sr)
        harm = np.zeros_like(fr, bool)
        for h in range(1, int(24000 // f) + 1):
            harm |= np.abs(fr - h * f) < 60
        harm |= fr < 40
        fund = X[np.abs(fr - f) < 60].sum()
        aud = (~harm) & (fr <= 20000)          # audible band only
        ratio = 10 * np.log10(X[aud].sum() / fund + 1e-30)
        spur = 10 * np.log10(X[aud].max() / X[np.abs(fr - f) < 60].max() + 1e-30)
        full = 10 * np.log10(X[~harm].max() / X[np.abs(fr - f) < 60].max() + 1e-30)
        rows.append((f, ratio, spur)); worst_spur = max(worst_spur, spur)
        worst_full[0] = max(worst_full[0], full)
    return rows, worst_spur

print()
labels = ["70s Dub", "80s Soul", "90s R&B", "2000s", "Trap"]
print("Inharmonic energy (20 Hz-20 kHz, excluding the tone's own harmonics) relative to the tone, dB:")
print()
print("| render | " + " | ".join(f"{f/1000:g} kHz" for f in FREQS) + " | worst spur <=20 kHz | worst spur full band |")
print("|---|" + "---|" * (len(FREQS) + 2))
for name, path in [("dry (reference)", "alias_dry.wav")] + \
        [(f"{labels[i]}", f"alias_era{i}.wav") for i in range(5)] + \
        [(f"{labels[i]} + DRIVE 100", f"alias_era{i}_drive100.wav") for i in range(5)]:
    rows, worst = alias_metrics(os.path.join(work, path))
    print(f"| {name} | " + " | ".join(f"{r[1]:.0f}" for r in rows) + f" | {worst:.0f} dBc | {worst_full[0]:.0f} dBc |")

held_note_table()
