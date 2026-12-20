"""Generate nested difficulties from the isolated guitar. All time values on disk are ms."""
from __future__ import annotations

import argparse
from dataclasses import dataclass
import json
from pathlib import Path

import numpy as np
from scipy import ndimage, signal
import soundfile as sf

if __package__:
    from .fingering import lanes_for, chord_for
else:
    from fingering import lanes_for, chord_for

FILES = ("facil", "medio", "dificil", "especialista", "insano")
LANES = (3, 4, 5, 5, 5)
GAPS = (555, 345, 213, 148, 100)
FS, HOP = 11025, 55
FPS = FS / HOP


@dataclass
class Attack:
    ms: int
    pitch: float
    strength: float
    chord: float
    held: int
    lead: bool
    solo: bool = False
    partner: float | None = None
    fret: int | None = None


def features(path):
    x, rate = sf.read(path, dtype="float32", always_2d=True)
    if rate != 44100:
        raise ValueError("Expected 44.1 kHz guitar")
    x = signal.resample_poly(x.mean(axis=1), 1, 4)
    frames = np.lib.stride_tricks.sliding_window_view(np.pad(x, 512), 1024)[::HOP]
    short = np.hanning(256).astype("f")
    long = np.hanning(1024).astype("f")
    samples, magnitude, energy = [], [], []
    for k in range(0, len(frames), 2000):
        block = frames[k:k+2000]
        attack = block[:, 384:640]
        energy.append(np.sqrt((attack**2).mean(1)))
        samples.append(np.log1p(12*np.abs(np.fft.rfft(attack*short))[:, 2:106]))
        magnitude.append(np.abs(np.fft.rfft(block*long))[:, :241])
    v = np.vstack(samples)
    rms = np.concatenate(energy)
    # Suppress small vibrato and spectral leakage in the attack detector.
    prev = ndimage.maximum_filter1d(v, 3, axis=1)
    delta = np.maximum(0, v[3:]-prev[:-3])
    onset = np.r_[np.zeros(3), delta.mean(1)]
    onset = ndimage.gaussian_filter1d(onset, 1.15)
    spectrum = np.vstack(magnitude)
    # Sum the first partials in the guitar register. Independent peaks suggest a chord.
    bins = np.arange(8, 81)
    salience = spectrum[:, bins] + .39*spectrum[:, bins*2] + .21*spectrum[:, bins*3]
    pitch = bins[salience.argmax(1)]
    notes = 69 + 12*np.log2(pitch*FS/(1024*440))
    notes = ndimage.median_filter(notes, 7)
    return rms, onset, spectrum, notes


def midi(bin_index):
    return 69 + 12*np.log2(bin_index * FS / (1024*440))


def harmony(spectrum):
    """Return the strength and pitch of a peak independent of the main harmonic series."""
    peaks = signal.find_peaks(spectrum[:94], distance=3)[0]
    peaks = peaks[peaks >= 8]
    if len(peaks) >= 2:
        order = peaks[np.argsort(-spectrum[peaks])]
        base = order[0]
        for other in order[1:]:
            ratio = max(base, other) / min(base, other)
            if ratio < 1.18 or abs(ratio - round(ratio)) < .09:
                continue
            return float(spectrum[other]), float(midi(other))
    return 0., None


def stable_harmony(frames):
    # A chord needs a second pitch that lasts beyond the pick transient.
    # Normalize the windows separately so two strings can trade prominence.
    early, late = frames[:6].mean(0), frames[6:].mean(0)
    stable = np.minimum(early / max(early[8:].max(), 1e-9),
                        late / max(late[8:].max(), 1e-9))
    return harmony(stable)


def lead_pitch(frames, minimum):
    """Follow the top line when the isolated stem also contains a rhythm guitar."""
    spectrum = frames.mean(0)
    # Let bends and high frets extend past the general detector's three-partial limit.
    candidates = signal.find_peaks(spectrum[:144])[0]
    candidates = candidates[midi(candidates) >= minimum]
    if not len(candidates):
        return None
    strongest = candidates[spectrum[candidates].argmax()]
    if spectrum[strongest] < .27 * spectrum[8:].max():
        return None
    return float(midi(strongest))


def detect(path, solos=(), solo_floor=55):
    rms, raw, spec, pitch = features(path)
    floor = max(1e-5, float(np.percentile(rms, 78)))
    norm = raw/(ndimage.uniform_filter1d(raw, 197)+.008)
    # A new fret can be audible without a pick attack (legato).
    centers = np.arange(14, len(pitch)-14)
    change = np.zeros_like(raw)
    change[centers] = np.minimum(1., abs(pitch[centers+6]-pitch[centers-6])/5)
    score = norm + .75*change
    peaks, _ = signal.find_peaks(score, height=1.45, prominence=.65, distance=14)
    valid = []
    for i in peaks:
        ms = int(round(i*1000/FPS))
        if i+26 >= len(pitch) or rms[i:i+18].mean() < floor*.105:
            continue
        note = float(np.median(pitch[i+4:i+16]))
        frames = spec[i+4:i+16]
        solo = any(a <= ms < b for a, b in solos)
        if solo:
            note = lead_pitch(frames, solo_floor)
            if note is None:
                continue
            # Vibrato and the backing track create onset peaks under sustained bends.
            # Keep a real repick or a rising partial, even on the same fret.
            k = round(440 * 2**((note-69)/12) * 1024 / FS)
            before = spec[max(i-15, 0):max(i-3, 1), k-1:k+2].mean(0).max()
            after = frames[:, k-1:k+2].mean(0).max()
            if norm[i] < 2.05 and before >= .78 * after:
                continue
            chord, partner = 0., None
        else:
            chord, partner = stable_harmony(frames)
        # Explicit lead sections use monophonic fingering, even with rhythm guitar behind them.
        lead = solo or (chord < .30 and note >= 55)
        hold = rms[i+12:i+250]
        quiet = np.where(ndimage.uniform_filter1d(hold, 10) < max(.085*floor, .19*hold[:9].mean()))[0]
        held = round((12+(quiet[0] if len(quiet) else len(hold)))*1000/FPS)
        value = float(score[i] + .55*min(1.5, rms[i:i+14].mean()/floor))
        valid.append(Attack(ms, note, value, chord, held, lead, solo, partner))
    if len(valid) < 2:
        raise ValueError("Não encontrei guitarra suficiente para sugerir notas.")
    return valid, round(len(rms)*1000/FPS)


def choose(events):
    # Start with the strongest gestures. Every level keeps their original timestamps.
    rank = sorted(range(len(events)), key=lambda k: -events[k].strength)
    kept = set()
    for gap, threshold in zip(GAPS, (2.85, 2.55, 2.30, 2.04, 1.72)):
        blocked = np.zeros(events[-1].ms + gap + 1, bool)
        def mark(i):
            t = events[i].ms
            blocked[max(t-gap+1, 0):t+gap] = True
        for i in kept:
            mark(i)
        for i in rank:
            if not blocked[events[i].ms] and events[i].strength >= threshold:
                mark(i)
                kept.add(i)
        yield sorted(kept)


def map_level(events, keep, duration, level):
    chart = []
    lanes = lanes_for(events, keep, LANES[level])
    last_t, last_chord = -2000, -5000
    for pos, i in enumerate(keep):
        e = events[i]
        t = e.ms
        gap = events[keep[pos+1]].ms-t if pos+1 < len(keep) else duration-t
        shape = chord_for(e, level, lanes[pos], t-last_t, gap, t-last_chord)
        if len(shape) > 1:
            last_chord = t
        # A held string should follow the actual decay, not fill every empty space.
        stop = min(gap-115, e.held-40, duration-t-120)
        if i+1 < len(events) and events[i+1].strength > 2.6:
            stop = min(stop, events[i+1].ms-t-55)
        held = int(stop) if stop >= (355, 310, 260, 220, 190)[level] else 0
        chart.extend([t, l, held] for l in shape)
        last_t = t
    return chart


def intro_thunder(level, chart):
    """Anchors measured on the supplied studio recording, after gapless decoding."""
    anchors = [870, 2644, 4448, 6241, 8030, 9839, 11648, 13432, 15240, 17029,
               18823, 20618, 22421, 24209, 26003, 27807, 29597]
    hand = [4, 3, 2, 3, 2, 1, 2, 1, 2, 1, 2, 1, 2, 1, 2, 1]
    notes = []
    for step in range(0, 256, [8, 4, 2, 2, 1][level]):
        t = int(round(np.interp(step, np.arange(17)*16, anchors)))
        if level == 4 and step % 2 == 0:
            lane = 0
        elif step < 128:
            lane = 1 + (step//32)%2 + 2*((step//(4 if level < 2 else 2))%2)
        else:
            lane = hand[(step//2)%16]
        if level == 0:
            lane = [0, 1, 2, 1, 0, 2, 1, 2][(step//8)%8]
        elif level == 1:
            lane -= 1
        notes.append([t, lane, 0])
    return notes + [n for n in chart if n[0] >= notes[-1][0]+GAPS[level]]


def generate(stem: Path, dest: Path, solos=(), intro=False):
    events, duration = detect(stem, solos)
    write_maps(events, duration, dest, intro)


def write_maps(events, duration, dest, intro=False):
    dest.mkdir(parents=True, exist_ok=True)
    counts = []
    for level, keep in enumerate(choose(events)):
        chart = map_level(events, keep, duration, level)
        if intro:
            chart = intro_thunder(level, chart)
        if not chart:
            raise ValueError("Mapa vazio. Confira a pista de guitarra.")
        (dest/(FILES[level]+".json")).write_text(json.dumps(chart, separators=(",", ":")), encoding="utf8")
        counts.append(len(chart))
    print(dest.name, counts, flush=True)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("folders", type=Path, nargs="+")
    ap.add_argument("--out", required=True, type=Path)
    args = ap.parse_args()
    for folder in args.folders:
        meta = args.out / folder.name / "faixa.json"
        details = json.loads(meta.read_text(encoding="utf8"))
        generate(folder/"guitarra.flac", meta.parent, details.get("solos", []),
                 intro=folder.name == "Thunderstruck")
