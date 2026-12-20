"""Generate the original instrumental for Deixa o três vazio.

Only the explicit CLI/export call writes files. The synthesis runs offline and
never opens a playback device. All mixing uses [sample, stereo channel] arrays.
"""
from __future__ import annotations

import argparse
from dataclasses import dataclass
import json
from pathlib import Path

import numpy as np
from scipy import signal
import soundfile as sf

if __package__:
    from . import betim
else:
    import betim

RATE = 44100
CLOCK = betim.BAR * RATE // 1000
BARS = betim.DURATION // betim.BAR
FRAMES = (BARS+1)*CLOCK  # Leave one extra bar for the last chord and room.
STEMS = ("guitarra", "baixo", "bateria")
LEVELS = ("facil", "medio", "dificil", "especialista", "insano")
SEED = 20060401
SCALE = (40, 43, 45, 47, 50)  # E minor pentatonic
META = {
    "titulo": "Deixa o três vazio", "artista": "RiffStorm",
    "audio": "musica.flac", "bpm": betim.BPM, "duracao_ms": 82000,
    "solos": [[34000, 42000], [66000, 74000]],
}


@dataclass(frozen=True)
class Stroke:
    ms: int
    pitch: int
    length: float
    velocity: float
    chord: bool
    muted: bool
    linked: bool
    pan: float


def score():
    """One articulated guitar onset per union of chart timestamps, never per lane."""
    times = sorted({row[0] for level in range(5) for row in betim.chart(level)})
    principal = {}
    for t, key, *_ in betim.chart(2):
        principal.setdefault(t, key)
    phrases = [[] for _ in range(BARS)]
    for t in times:
        bar, ms = divmod(t, betim.BAR)
        role = (bar-8) % 16 if bar >= 8 else bar
        part = bar >= 8 and 9 <= role <= 12
        chord = ms in (0, 1500)
        linked = False
        muted = False
        pan = 0.
        velocity = 1. if bar >= 8 else .82
        if part:
            # The second guitarist answers from the opposite side of the room.
            # The fourth beat of bars 10 and 12 carries the Easy pickup too.
            direction = -1 if (role < 11) == (bar < 24) else 1
            pan = .73*direction
            lane = principal[t if t in principal else t-1000]
            pitch = SCALE[lane] + 24
            length = .87 if role in (10, 12) and ms == 0 else .42
            chord = False
            velocity *= .95 if ms == 1500 else 1.06
        elif role in (5, 6):
            # Cut / defence. Every marked attack is a separate picked note.
            pitch = SCALE[principal.get(t, 2)] + 12
            length = .40 if ms == 1500 else .25
            chord = False
            muted = ms != 1500
        elif bar >= 8 and role in (4, 15):
            pitch = 40 if role == 15 or ms == 0 else 47
            length = .83 if ms == 0 else .46
            if bar == BARS-1 and ms == 1500:
                length = 2.36
        else:
            root = min((0, 1, 2, 1)[role % 4], 2)
            lane = (root, root+1, root+2, root+1, 0, 0, root+1, min(root+1, 2))[ms//250]
            pitch = SCALE[lane]
            if not chord:
                pitch += 12 if bar < 24 or ms == 1750 else 24
            linked = ms in (500, 750)
            muted = ms < 500
            length = .15 if muted else .216
            velocity *= {0: 1., 250: .80, 500: .88, 750: .74, 1500: 1.1, 1750: .78}[ms]
        phrases[bar].append(Stroke(ms, pitch, length, velocity, chord, muted, linked, pan))
    return phrases


def _time(seconds):
    return np.arange(round(seconds * RATE), dtype=np.float64) / RATE


def _envelope(t, attack=.001, release=.018):
    return np.minimum(1., t / attack) * np.minimum(1., (t[-1]-t) / release)


def _filter(x, cutoff, kind="lowpass", order=2):
    sos = signal.butter(order, cutoff, btype=kind, fs=RATE, output="sos")
    return signal.sosfilt(sos, x, axis=0)


def _put(track, mono, seconds, pan=0., gain=1.):
    at = round(seconds*RATE)
    count = min(len(mono), len(track)-at)
    if count <= 0:
        return
    # Equal power panning. Keep both speakers alive on exposed lead notes.
    angle = (pan+1)*np.pi/4
    line = mono[:count]*gain
    track[at:at+count, 0] += line*np.cos(angle)
    track[at:at+count, 1] += line*np.sin(angle)


def _room(track, send):
    wet = np.zeros_like(track)
    for ms, weight in ((19, .28), (34, .22), (57, .16), (83, .11), (134, .09), (213, .06)):
        delay = round(ms*RATE/1000)
        wet[delay:] += weight*track[:-delay, ::-1]
    return track + send*_filter(wet, 4300)


def _string(rng, pitch, duration, *, muted=False, linked=False, bass=False, bend=False):
    """Plucked string modes at a bridge pickup with pitch sag and fret noise."""
    t = _time(duration)
    f = 440 * 2**((pitch-69)/12)
    pick = rng.uniform(.14, .23)
    pickup = .19 if bass else .082
    phase = t + .00016*(1 - np.exp(-t*65))
    if bend:
        phase += .00014*np.sin(2*np.pi*5.45*t)*np.minimum(t*8, 1.)
    if linked:
        phase -= .00052*(1 - np.exp(-t*78))
    wave = np.zeros_like(t)
    for h in range(1, min(25, int(10500/f))):
        mode = np.sin(np.pi*pick*h)*np.sin(np.pi*pickup*h)
        weight = mode / h**(1.7 if bass else 1.33)
        decay = (13. if muted else 1.25) + h*(1.2 if muted else .39)
        freq = f * h * (1 + .000005*(h*h-1))
        wave += weight*np.sin(2*np.pi*freq*phase + rng.uniform(-.18, .18))*np.exp(-t*decay)
    noise = _filter(rng.standard_normal(len(t)), (1700, 6900), "bandpass")
    wave += (.009 if linked else .065) * noise * np.exp(-t*185)
    return wave*_envelope(t, .003 if linked else .0007, .012 if muted else .026)


def _cabinet(clean):
    # Saturate before cabinet filtering. Oversampling limits distortion aliases.
    pre = _filter(clean, 90, "highpass")
    pre += .36*_filter(pre, (680, 1850), "bandpass")
    hot = signal.resample_poly(pre, 2, 1, axis=0)
    hot = np.tanh(6.8*hot + .08) - np.tanh(.08)
    amp = signal.resample_poly(hot, 1, 2, axis=0)
    amp = _filter(_filter(amp, 77, "highpass"), 4850, order=4)
    return amp + .27*_filter(amp, (108, 176), "bandpass")


def _guitars(index, strokes, size):
    rng = np.random.default_rng([SEED, index, 1])
    dry = np.zeros((size, 2))
    for hit in strokes:
        at = hit.ms/1000
        notes = (0, 7, 12) if hit.chord else (0,)
        for side in (-1, 1):
            # Each side has a distinct excitation, tuning and strum timing.
            delay = rng.uniform(.0002, .0026) if side < 0 else rng.uniform(.003, .006)
            for i, interval in enumerate(notes):
                pitch = hit.pitch + interval + side*.042 + rng.uniform(-.016, .016)
                sound = _string(rng, pitch, hit.length, muted=hit.muted,
                                linked=hit.linked, bend=bool(hit.pan) or hit.length > 1)
                gain = hit.velocity * (.96, .70, .50)[i]
                if hit.pan:
                    gain *= 1. if hit.pan*side > 0 else .09
                _put(dry, sound, at+delay+i*.0028, side*.82, gain)
        if hit.ms == 1500 and not hit.pan:
            # Jô rolls the volume up on four. A brief swell leaves the pick audible.
            start = round(at*RATE)
            n = round(.048*RATE)
            dry[start:start+n] *= np.linspace(.42, 1., n)[:, None]
            # Short pick scrape at the leading edge of four, after the silent beat.
            scrape = _filter(rng.standard_normal(n), (1150, 3650), "bandpass")
            _put(dry, scrape*_envelope(_time(.048), .002, .034), at,
                 -.30 if index % 2 else .30, .047)
    return _room(_cabinet(dry), .34)

def _bass(index, strokes, size):
    rng = np.random.default_rng([SEED, index, 2])
    dry = np.zeros((size, 2))
    for i, hit in enumerate(strokes):
        if hit.ms in (250, 750) and (index < 8 or index % 2 == 0):
            continue
        root = 28 + (strokes[0].pitch - 40) % 12
        pitch = root if hit.ms != 1750 else root+7
        if hit.ms == 750:
            pitch = root+12
        next_ms = strokes[i+1].ms if i+1 < len(strokes) else 2000
        duration = min(hit.length+.055, (next_ms-hit.ms)/1000-.025)
        if index == BARS-1 and hit.ms == 1500:
            duration = 2.21
        note = _string(rng, pitch, duration, bass=True)
        _put(dry, note, hit.ms/1000+.002, gain=.94 if hit.ms % 500 == 0 else .66)
    tone = _filter(np.tanh(3.25*dry), (34, 1600), "bandpass")
    return tone + .58*_filter(dry, 130)


def _drum(rng, kind):
    if kind in ("crash", "open", "hat", "count"):
        duration = {"crash": 1.35, "open": .37, "hat": .105, "count": .08}[kind]
        t = _time(duration)
        metal = _filter(rng.standard_normal(len(t)), (4700, 15300), "bandpass")
        for freq in (3117, 4291, 5394, 7417, 8351, 9513):
            metal += .10*np.sin(2*np.pi*freq*rng.uniform(.997, 1.003)*t)
        if kind == "count":
            metal = .44*metal + .77*np.sin(2*np.pi*1630*t)
        return metal*np.exp(-t*4.3/duration)*_envelope(t, .0004, .014)

    t = _time(.52)
    if kind == "kick":
        # A fast sweep into a low resonant shell plus a separate beater click.
        phase = 52*t + 2.25*(1-np.exp(-t*52))
        shell = np.sin(2*np.pi*phase)*np.exp(-t*11)
        click = _filter(rng.standard_normal(len(t)), (2000, 6200), "bandpass")
        return (shell + .53*click*np.exp(-t*178))*_envelope(t, .00065)
    if kind == "snare":
        shell = .63*np.sin(2*np.pi*(192*t+.49*(1-np.exp(-t*60))))*np.exp(-t*15)
        shell += .29*np.sin(2*np.pi*326*t)*np.exp(-t*19)
        wire = _filter(rng.standard_normal(len(t)), (950, 10500), "bandpass")
        return (shell+.82*wire*np.exp(-t*17))*_envelope(t, .0006)

    f = {"rack": 151, "mid": 117, "floor": 88}[kind]
    head = np.sin(2*np.pi*(f*t+.7*(1-np.exp(-t*42))))
    head += .26*np.sin(2*np.pi*1.58*f*t)
    return (head*np.exp(-t*10)+.23*rng.standard_normal(len(t))*np.exp(-t*92))*_envelope(t)


def _drums(index, size):
    rng = np.random.default_rng([SEED, index, 3])
    dry = np.zeros((size, 2))

    def hit(kind, at, volume, pan=0.):
        _put(dry, _drum(rng, kind), at+rng.uniform(0, .0023),
             pan, volume*rng.uniform(.94, 1.04))

    if index == 0:
        # The missing third beat is audible in the stick count too.
        for at in (0., .5, 1.5):
            hit("count", at, .56, .08)
        return _room(dry, .40)

    fill = index in (4, 7, 16, 22, 31, 32, 38)
    crash = index in (1, 5, 8, 13, 17, 19, 21, 24, 29, 33, 35, 37, 39)
    final = index == BARS-1
    hit("kick", 0., 1.26)
    if index % 4 in (0, 2) or index >= 24:
        hit("kick", .75, .89)
    if index % 4 == 1 and index > 7:
        hit("kick", .25, .76)
    hit("snare", .5, .95)
    if index > 7 and index % 2:
        hit("snare", .86, .23)
    if crash:
        hit("crash", 0., .45, -.51 if index % 3 else .57)
    for at in (0., .25, .5, .75, 1.5, 1.75):
        if (at == 0 and crash) or (at >= 1.5 and (fill or final)):
            continue
        off = at in (.25, .75, 1.75)
        hit("open" if at == .75 and index % 2 else "hat", at, .19 if off else .31, -.37)
    if fill:
        for i, kind in enumerate(("snare", "rack", "mid", "floor")):
            hit(kind, 1.5+i*.125, .84, -.39+i*.26)
    else:
        hit("snare", 1.5, 1.05)
        if index % 4 == 2 and not final:
            hit("kick", 1.75, .81)
    if final:
        hit("kick", 1.5, 1.12)
        hit("crash", 1.5, .64, .51)
    return _room(np.tanh(1.38*dry), .57)


def render_bar(index, phrases=None):
    """Render one independent bar, including the release only on the final bar."""
    if index not in range(BARS):
        raise ValueError("Compasso fora da faixa.")
    strokes = (score() if phrases is None else phrases)[index]
    size = CLOCK * (2 if index == BARS-1 else 1)
    tracks = np.array([.83*_guitars(index, strokes, size), .85*_bass(index, strokes, size),
                       1.03*_drums(index, size)], dtype=np.float32)
    # Choke the room and cymbals too. Nothing bleeds into the empty third beat.
    third, fourth = RATE, RATE*3//2
    fade = round(.021*RATE)
    tracks[:, third-fade:third] *= np.linspace(1., 0., fade)[:, None]
    tracks[:, third:fourth] = 0
    fade = round((.47 if index == BARS-1 else .012)*RATE)
    tracks[:, -fade:] *= np.linspace(1., 0., fade)[:, None]
    return tracks


def quantize(tracks):
    """Return signed 24-bit integers. All stems share the exact same master gain."""
    peak = max(float(np.abs(tracks).max()), float(np.abs(tracks.sum(axis=0)).max()))
    if not np.isfinite(peak) or peak <= 0:
        raise ValueError("Sinal inválido para masterização.")
    gain = (.91 * (2**23-1)) / peak
    return np.rint(tracks * gain).astype(np.int32)


def write_flac(path, pcm):
    # libsndfile expects PCM24 in the high bits of a signed 32-bit buffer.
    sf.write(path, pcm << 8, RATE, format="FLAC", subtype="PCM_24")


def export(folder):
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    if any(folder.iterdir()):
        raise FileExistsError("Escolha uma pasta vazia para a nova gravação.")
    phrases = score()
    audio = np.empty((len(STEMS), FRAMES, 2), dtype=np.float32)
    for bar in range(BARS):
        chunk = render_bar(bar, phrases)
        audio[:, bar*CLOCK:bar*CLOCK + chunk.shape[1]] = chunk
    tracks = quantize(audio)
    del audio
    for name, samples in zip(STEMS, tracks):
        write_flac(folder/(name+".flac"), samples)
    write_flac(folder/META["audio"], tracks.sum(axis=0, dtype=np.int32))
    del tracks
    for level, name in enumerate(LEVELS):
        (folder/(name+".json")).write_text(json.dumps(betim.chart(level), separators=(",", ":")),
                                          encoding="utf8")
    (folder/"faixa.json").write_text(json.dumps(META, ensure_ascii=False, indent=2)+"\n",
                                     encoding="utf8")

def _rms(x):
    return float(np.sqrt(np.mean(np.square(x, dtype=np.float64))))


def verify(folder):
    """Read existing exports only. Verify independent tracks, maps and transients."""
    folder = Path(folder)
    if json.loads((folder/"faixa.json").read_text(encoding="utf8")) != META:
        raise ValueError("Metadados divergentes.")
    times = set()
    for level, name in enumerate(LEVELS):
        rows = json.loads((folder/(name+".json")).read_text(encoding="utf8"))
        if rows != betim.chart(level):
            raise ValueError("Mapa divergente em " + name)
        times.update(row[0] for row in rows)
    if sorted(times) != [i*betim.BAR+h.ms for i, phrase in enumerate(score()) for h in phrase]:
        raise ValueError("O arranjo perdeu um ataque da guitarra.")
    levels = {}
    total = np.zeros((FRAMES, 2), dtype=np.int32)
    for name in (*STEMS, "musica"):
        path = folder/(name+".flac")
        with sf.SoundFile(path) as source:
            if (source.samplerate, source.channels, source.subtype, len(source)) != (
                    RATE, 2, "PCM_24", FRAMES):
                raise ValueError("Formato incompatível em " + name)
            samples = source.read(dtype="int32") >> 8
        peak = float(np.abs(samples).max()) / 2**23
        rms = _rms(samples) / 2**23
        if not 0 < rms < peak < .999:
            raise ValueError("Sem som ou com saturação digital em " + name)
        levels[name] = {"peak": round(peak, 6), "rms": round(rms, 6)}
        bars = samples[:CLOCK*BARS].reshape(BARS, CLOCK, 2)
        if np.any(bars[:, RATE:3*RATE//2]):
            raise ValueError("Vazamento no terceiro tempo em " + name)
        if name == "guitarra":
            if np.any(bars[0]):
                raise ValueError("A contagem precisa ficar livre.")
            windows = [samples[round(t*RATE/1000):round((t+95)*RATE/1000)] for t in times]
            minimum = min(_rms(window) for window in windows) / 2**23
            if minimum < .003:
                raise ValueError("Existe ataque sem presença audível de guitarra.")
            ratios = []
            for bar, side in ((17, 0), (19, 1), (33, 1), (35, 0)):
                block = bars[bar:bar+2]
                ratio = _rms(block[:, :, side]) / _rms(block[:, :, 1-side])
                if ratio < 1.25:
                    raise ValueError("A chamada e a resposta perderam a direção estéreo.")
                ratios.append(round(ratio, 3))
        if name == "musica":
            if not np.array_equal(total, samples):
                raise ValueError("A soma das pistas não recompõe a mixagem.")
            if not np.any(samples[BARS*CLOCK:]):
                raise ValueError("O último acorde perdeu sua cauda.")
        else:
            total += samples
    return {"frames": FRAMES, "stems": levels, "attacks": len(times),
            "minimum_guitar_rms": round(minimum, 6), "stereo_ratios": ratios}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path)
    parser.add_argument("--verify", action="store_true", help="read an existing export only")
    args = parser.parse_args()
    if not args.verify:
        export(args.destination)
    print(json.dumps(verify(args.destination), indent=2))
