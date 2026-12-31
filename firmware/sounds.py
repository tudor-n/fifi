# fifi sounds (17 Dec): little synth for the MAX98357A on I2S (BCLK GP6, LRC GP7, DIN GP8 since 28 Dec).
#   import sounds; sounds.play("hello")            # vol 0..1 (1 = full scale, the amp's max)
# Each sound = list of notes (f_start Hz, f_end Hz, ms, vibrato Hz); 0 Hz = a pause. Rendered to a buffer
# FIRST (MicroPython is too slow to synthesise live), then played - so playing blocks for the sound's length:
# only while she's standing still. Pitches mostly 800-3000 Hz: a 26 mm speaker is loudest there.
import math
from array import array
from machine import I2S, Pin

RATE = 16000
ATTACK_MS, RELEASE_MS = 4, 12      # soft start/end on every note: no clicks
# 29 Dec (owner: sounds missing or cut off, only the "f" of a "fi", but never at switch-on): driving leaves small things all over
# her memory, after ~50 cm the biggest free piece is only ~4 kB. The 8000 + 11200 byte blocks asked for here per sound didn't fit
# any more = silence, or the last 250 ms gone. So: the buffers are made once, at import, and the driver gets a small one.
RING = 2048                        # bytes in the driver's buffer = 64 ms
_buf = array("h", bytes(2048))     # 1024 samples
_mv = memoryview(_buf)             # slices count SAMPLES
_quiet = bytes(512)
_TAB_BITS = 8
_SINE = array("h", [int(32767 * math.sin(2 * math.pi * i / (1 << _TAB_BITS))) for i in range(1 << _TAB_BITS)])

SOUNDS = {
    # hi / waking up: quick rising chirp + a bright blip
    "hello":   [(700, 1500, 140, 0), (0, 0, 40, 0), (1800, 2100, 70, 0)],
    # docked / happy: little rising arpeggio, last note with a wiggle
    "happy":   [(1047, 1047, 90, 0), (1319, 1319, 90, 0), (1568, 1568, 90, 0), (2093, 2093, 260, 9)],
    # safety stop: two falling slides, 'uh-oh'
    "uhoh":    [(1100, 900, 160, 0), (0, 0, 50, 0), (800, 520, 300, 0)],
    # retry / thinking: rising 'hmm?'
    "hmm":     [(700, 700, 120, 0), (700, 1300, 220, 0)],
    # giggle: quick up-down chirps
    "giggle":  [(1400, 2000, 45, 0), (0, 0, 25, 0), (1500, 2100, 45, 0), (0, 0, 25, 0),
                (1600, 2200, 45, 0), (0, 0, 25, 0), (2000, 1300, 110, 0)],
    # sleepy / battery low: slow wobbly slide down
    "sleepy":  [(1200, 400, 700, 5)],
    # surprised (edge seen): sharp up-sweep
    "whoa":    [(600, 2400, 160, 0), (2400, 2200, 80, 0)],
}


_level = 256                       # the volume her display sets, for say(): 256 = 100 %


def set_level(p):
    """p = 0..100 %. (p / 100)^2: the steps sound even to the ear. Above 0 % never silent."""
    global _level
    _level = 0 if p <= 0 else max(1, (min(p, 100) ** 2 * 256 + 5000) // 10000)


def render(notes, vol=1.0):
    n_total = sum(int(RATE * ms / 1000) for _, _, ms, _ in notes)
    buf = array("h", bytes(2 * n_total))
    amp = max(0.0, min(1.0, vol))
    k = 0
    a_n = int(RATE * ATTACK_MS / 1000)
    r_n = int(RATE * RELEASE_MS / 1000)
    shift = 32 - _TAB_BITS
    for f0, f1, ms, vib in notes:
        n = int(RATE * ms / 1000)
        if f0 <= 0:
            k += n
            continue
        phase = 0
        for i in range(n):
            t = i / n
            f = f0 + (f1 - f0) * t
            if vib:
                f *= 1 + 0.03 * _SINE[(int(vib * i * (1 << _TAB_BITS) / RATE)) & ((1 << _TAB_BITS) - 1)] / 32767
            phase = (phase + int(f * 4294967296 / RATE)) & 0xFFFFFFFF
            env = 1.0
            if i < a_n:
                env = i / a_n
            elif i > n - r_n:
                env = (n - i) / r_n
            buf[k] = int(_SINE[phase >> shift] * amp * env)
            k += 1
    return buf


def _open():
    return I2S(0, sck=Pin(6), ws=Pin(7), sd=Pin(8), mode=I2S.TX, bits=16, format=I2S.MONO, rate=RATE, ibuf=RING)


def _flush(audio):
    """write() returns once the data is IN the driver's buffer, deinit() then drops it (17 Dec: endings cut off) -> push it out."""
    for _ in range((RING + 3200) // len(_quiet) + 1):
        audio.write(_quiet)


def play(name_or_notes, vol=1.0):
    """The synth: needs one big block for the whole sound, so only for tests, not after driving."""
    notes = SOUNDS[name_or_notes] if isinstance(name_or_notes, str) else name_or_notes
    buf = render(notes, vol)
    audio = _open()
    try:
        audio.write(buf)
        _flush(audio)
    finally:
        audio.deinit()


def say(name, vol=1.0):
    """Play a voice clip from flash: voice/<name>.pcm (raw 16 kHz 16-bit mono, made by voice/make_voice.py).
    vol and set_level() below full scale it (slower: done in chunks)."""
    v = int(max(0.0, vol) * 256) * _level >> 8
    if not v:
        return                      # silent: the amp stays off
                                    # (17 Dec bug: array("h", memoryview_of_bytes) copies byte-by-byte -> every byte a
    with open("voice/%s.pcm" % name, "rb") as fh:   # sample: half speed, an octave low, "muffled". Read straight into it.)
        audio = _open()
        try:
            while True:
                m = fh.readinto(_buf) // 2
                if not m:
                    break
                if v < 256:
                    for i in range(m):
                        _buf[i] = (_buf[i] * v) >> 8
                audio.write(_mv[:m])
            _flush(audio)
        finally:
            audio.deinit()
