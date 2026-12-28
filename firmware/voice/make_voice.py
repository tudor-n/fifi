# fifi's voice (17 Dec): formant synthesis of her name on the PC -> raw 16 kHz 16-bit mono files for the Pico.
#   cd firmware/voice && uv run -q --no-project --with numpy python make_voice.py
#   -> <name>.pcm (for the Pico: mpremote cp X.pcm :voice/X.pcm) + <name>.wav (to listen on the PC)
# Model: "f" = band-passed noise (air through the teeth); "i" (as in 'fee') = a buzzing glottal source
# (band-limited sawtooth at the voice pitch, with vibrato) through 3 resonators at the formants of /i/,
# shifted up ~20 % for a small, cute voice. A 26 mm speaker can't make anything below ~300 Hz, so the voice
# is high-passed there and soft-clipped a little for loudness.
import wave
import numpy as np

RATE = 16000
rng = np.random.default_rng(7)

# /i/ formants (adult ~300 / 2300 / 3000 Hz) x ~1.2 = small voice; bandwidths
F_I = [(380, 80), (2950, 150), (3700, 230), (4500, 300)]   # 17 Dec v2: brighter, + F4 sparkle (owner:
                                                              # 'more feminine and cute')
# lip-teeth release: F2 starts lower and glides up into /i/
F2_START = 1700
GLIDE_MS = 45


def resonate(x, freqs, bws):
    """Klatt 2-pole resonator with per-sample frequency (array) and bandwidth (scalar)."""
    y = np.zeros_like(x)
    y1 = y2 = 0.0
    T = 1.0 / RATE
    for n in range(len(x)):
        f = freqs[n]
        c = -np.exp(-2 * np.pi * bws * T)
        b = 2 * np.exp(-np.pi * bws * T) * np.cos(2 * np.pi * f * T)
        a = 1 - b - c
        v = a * x[n] + b * y1 + c * y2
        y2, y1 = y1, v
        y[n] = v
    return y


def env(n, attack, release):
    e = np.ones(n)
    a = int(RATE * attack / 1000)
    r = int(RATE * release / 1000)
    if a:
        e[:a] = np.linspace(0, 1, a) ** 1.5
    if r:
        e[-r:] *= np.linspace(1, 0, r) ** 1.2
    return e


def fric(ms, level=0.5):
    """'f': noise, band ~1.8-7 kHz (simple 2-pole band-pass via the resonator at 4.2 kHz, wide)."""
    n = int(RATE * ms / 1000)
    noise = rng.standard_normal(n)
    y = resonate(noise, np.full(n, 4200.0), 3500.0) + 0.5 * resonate(noise, np.full(n, 6200.0), 2000.0)
    y /= np.max(np.abs(y)) + 1e-9
    return y * env(n, 12, 18) * level


def vowel(ms, pitch, vib=0.02, vib_hz=5.0, glide=True, breath=0.22, tilt=2.0, jitter=0.006):   # v3 tilt 2.0: less harsh
    """'ii' with a pitch contour: pitch = list of (fraction 0..1, Hz) points."""
    n = int(RATE * ms / 1000)
    t = np.arange(n) / n
    px = [p[0] for p in pitch]
    py = [p[1] for p in pitch]
    # slow random drift (jitter) so the pitch isn't machine-exact
    drift = np.interp(np.arange(n), np.linspace(0, n, 8), rng.standard_normal(8)) * jitter
    f0 = np.interp(t, px, py) * (1 + vib * np.sin(2 * np.pi * vib_hz * np.arange(n) / RATE) + drift)
    phase = 2 * np.pi * np.cumsum(f0) / RATE
    src = np.zeros(n)
    for k in range(1, 40):                     # soft glottal source: harmonics fall off as 1/k^tilt (v1: 1/k = buzzy)
        mask = (k * f0) < 7500
        if not mask.any():
            break
        src += mask * np.sin(k * phase) / k ** tilt
    src /= np.max(np.abs(src)) + 1e-9
    # breathiness: noise pulsing with each glottal cycle (air through soft vocal folds), not a steady hiss
    src += breath * rng.standard_normal(n) * (0.55 + 0.45 * np.sin(phase))
    out = np.zeros(n)
    g = int(RATE * GLIDE_MS / 1000) if glide else 0
    for i, (f, bw) in enumerate(F_I):
        fr = np.full(n, float(f))
        if i == 1 and g:
            fr[:g] = np.linspace(F2_START, f, g)
        out += resonate(src, fr, bw) * (1.0, 1.5, 0.85, 0.3)[i]   # lift F2: it carries the 'ee'
    out /= np.max(np.abs(out)) + 1e-9
    # v4 (owner: endings abrupt): longer fade on a curve, so the voice trails off instead of stopping
    r = min(int(RATE * 0.14), n // 2)
    e = env(n, 25, 0)
    e[-r:] *= np.exp(-4.0 * np.linspace(0, 1, r)) * np.linspace(1, 0, r) ** 0.5
    return out * e


def syllable(f_ms, i_ms, pitch, f_level=0.32, overlap_ms=14, **kw):
    f = fric(f_ms, f_level)
    v = vowel(i_ms, pitch, **kw)
    ov = int(RATE * overlap_ms / 1000)
    out = np.zeros(len(f) + len(v) - ov)
    out[:len(f)] += f
    out[len(f) - ov:] += v
    return out


def gap(ms):
    return np.zeros(int(RATE * ms / 1000))


def finish(x, drive=0.0, peak=0.85, lp_hz=5000):   # v3 (owner: a bit harsh): no clip, low-pass
    # high-pass ~300 Hz (one-pole, twice): the speaker can't move air below that anyway
    a = np.exp(-2 * np.pi * 300 / RATE)
    for _ in range(2):
        y = np.zeros_like(x)
        prev_x = prev_y = 0.0
        for n in range(len(x)):
            prev_y = a * (prev_y + x[n] - prev_x)
            prev_x = x[n]
            y[n] = prev_y
        x = y
    # gentle one-pole low-pass: takes the edge off the top
    b = 1 - np.exp(-2 * np.pi * lp_hz / RATE)
    y = np.zeros_like(x)
    acc = 0.0
    for n in range(len(x)):
        acc += b * (x[n] - acc)
        y[n] = acc
    x = y / (np.max(np.abs(y)) + 1e-9)
    if drive:
        x = np.tanh(drive * x) / np.tanh(drive)    # optional soft-clip (louder, but harsher)
    x = np.concatenate([gap(15), x, gap(30)])
    return (x * peak * 32767).astype("<i2")   # 0.85: the 26 mm speaker distorts near full scale


# pitch contours: (fraction of the vowel, Hz). Her normal voice ~450-600 Hz (small and bright).
WORDS = {
    # "fi-fi~": sing-song - first a little lift, second higher with a soft rise-fall lilt
    "fifi": lambda: np.concatenate([
        syllable(60, 130, [(0, 430), (0.6, 500), (1, 480)]), gap(30),
        syllable(55, 280, [(0, 540), (0.3, 620), (0.6, 600), (1, 450)])]),
    # "fifi?" - curious, rising at the end
    "fifi_q": lambda: np.concatenate([
        syllable(60, 130, [(0, 460), (1, 450)]), gap(30),
        syllable(55, 300, [(0, 440), (0.4, 500), (1, 700)])]),
    # "fifi!" - excited: quicker, higher, bouncy
    "fifi_yay": lambda: np.concatenate([
        syllable(50, 100, [(0, 560), (1, 640)]), gap(22),
        syllable(45, 230, [(0, 680), (0.25, 760), (1, 560)], vib=0.03, vib_hz=6.5)]),
    # "fiii~" - one long sing-song syllable
    "fii": lambda: syllable(70, 460, [(0, 440), (0.3, 560), (0.6, 600), (1, 440)]),
    # "fi-fi-fi!" - giggly, each one a bit higher
    "fififi": lambda: np.concatenate([           # v3: slower (owner: sounded sped up), climbs less high
        syllable(55, 125, [(0, 500), (1, 540)]), gap(50),
        syllable(55, 125, [(0, 540), (1, 580)]), gap(50),
        syllable(55, 260, [(0, 590), (0.35, 640), (1, 480)])]),
    # "fiii..." sleepy: soft, slow, sinking, extra breathy
    "fii_sleepy": lambda: syllable(90, 560, [(0, 470), (0.2, 490), (1, 330)], vib=0.012, vib_hz=4, breath=0.32),
}

# 28 Dec, the design's face sheet: "fi?" (touched while moving), "fi?!" stutter (cliff / blocked), "fifi-fi!" (arrived)
WORDS.update({
    "fi_q": lambda: syllable(55, 290, [(0, 450), (0.4, 500), (1, 710)]),
    "fi_stut": lambda: np.concatenate([
        syllable(38, 60, [(0, 600), (1, 620)], glide=False), gap(35),
        syllable(38, 60, [(0, 620), (1, 640)], glide=False), gap(35),
        syllable(45, 250, [(0, 640), (0.35, 700), (1, 860)], vib=0.03, vib_hz=8)]),
    "fifi_fi": lambda: np.concatenate([
        syllable(48, 95, [(0, 540), (1, 600)]), gap(20),
        syllable(45, 110, [(0, 640), (1, 680)]), gap(75),
        syllable(50, 290, [(0, 740), (0.25, 830), (0.6, 780), (1, 600)], vib=0.03, vib_hz=6.5)]),
})

if __name__ == "__main__":
    import sys
    names = sys.argv[1:] or list(WORDS)
    for name in names:
        pcm = finish(WORDS[name]())
        with open(name + ".pcm", "wb") as fh:
            fh.write(pcm.tobytes())
        with wave.open(name + ".wav", "wb") as w:
            w.setnchannels(1)
            w.setsampwidth(2)
            w.setframerate(RATE)
            w.writeframes(pcm.tobytes())
        print("%-11s %4d ms  %5.1f kB" % (name, len(pcm) * 1000 // RATE, len(pcm) * 2 / 1024))
