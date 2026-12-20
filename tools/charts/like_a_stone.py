"""Revise fingers on the hand-timed Like a Stone arrangement, keeping all picked times.

Preview with python -B tools/charts/like_a_stone.py
To verify the recorded rise and apply the revision, add --stem PATH_TO_GUITARRA_FLAC --write.
"""
import argparse
from collections import Counter
import json
from pathlib import Path

CHARTS = Path(__file__).resolve().parents[2] / "charts" / "LikeAStone"
LEVELS = ("facil", "medio", "dificil", "especialista", "insano")
WIDTHS = (3, 4, 5, 5, 5)

# The live beat shifts between verses. Reuse the hand-marked downbeats and look up
# positions in each phrase without quantizing the actual notes.
STARTS = (3542, 12502, 21506, 30426, 39341, 48225, 92634, 101539, 110459, 119339, 128249)
OFFSETS = (0, 850, 2230, 3090, 4460, 5330, 6700, 7560, 8130, 8390)
RIFF = {
    3: (1, 0, 2, 0, 1, 1, 2, 2, 2, 1),
    4: (1, 0, 2, 0, 2, 1, 3, 3, 3, 2),
    5: (2, 1, 3, 0, 3, 2, 4, 4, 4, 3),
}

# Estimated MIDI pitch of the moving guitar line, not necessarily the loudest
# partial. At 183952 the other guitar still rings around 81.
RISE = ((183693, 63), (183952, 64), (184181, 69), (184366, 72),
        (184471, 74), (184730, 77), (184904, 79))

# Positions in the five-button arrangement. Smaller layouts keep the contour.
# The two middle positions each cover two close steps of the continuous bend.
SOLO = {
    177023: 0, 177272: 1, 178809: 1, 179507: 2, 179732: 2,
    179946: 3, 181642: 4, 182445: 4, 183049: 2,
    183693: 0, 183952: 1, 184181: 2, 184366: 2, 184471: 3, 184730: 3, 184904: 4,
    187698: 4, 188309: 4, 188475: 4, 188726: 2, 189040: 2,
    190427: 3, 190712: 3, 191854: 3, 192722: 4, 193216: 4,
    # Repeated high answering figure. Repicked notes stay under the same finger.
    194857: 4, 195386: 4, 195650: 4, 195895: 3, 196160: 3,
    197356: 2, 197551: 4, 198140: 3, 198415: 3, 198693: 2, 199048: 2,
    199901: 4, 200355: 3, 200631: 3, 200918: 2, 201165: 2,
    201811: 2, 202011: 4, 202585: 3, 202850: 3, 203078: 2,
}

# Hard plays the acoustic bridge as single strums where Expert plays chords.
# Keep the pickup close to the next strum instead of wrapping 4 back to 0.
BRIDGE = {218434: 3, 230880: 3, 231728: 3, 238298: 3, 239655: 3, 240508: 3}


def fingering(level):
    width = WIDTHS[level]
    changes = {t: (pos * (width-1) + 2) // 4 for t, pos in SOLO.items()}
    if level == 2:
        changes.update(BRIDGE)
    if level == 4:
        changes[52416] = 4  # pickup above the D at 52695
    return changes


def revise(notes, level):
    changes = fingering(level)
    counts = Counter(t for t, lane, hold in notes)
    shape = RIFF[WIDTHS[level]]
    for start in STARTS:
        for offset, lane in zip(OFFSETS, shape):
            nearest = min(counts, key=lambda t: abs(t-start-offset))
            if abs(nearest-start-offset) <= 120:
                changes[nearest] = lane
    return [[t, changes.get(t, lane) if counts[t] == 1 else lane, hold]
            for t, lane, hold in notes]


def measure_rise(stem):
    """Read only the short solo excerpt. Never analyze the mixed soundtrack."""
    import numpy as np
    import soundfile as sf

    start = RISE[0][0]
    with sf.SoundFile(stem) as source:
        if source.samplerate != 44100 or abs(len(source)/44100 - 301.697) > .03:
            raise ValueError("A gravação tem outra duração ou taxa de amostragem.")
        source.seek(round(start * 44.1))
        samples = source.read(round((RISE[-1][0]-start+130) * 44.1),
                              dtype="float32", always_2d=True).mean(axis=1)
    freqs = np.fft.rfftfreq(16384, 1/44100)
    measured = []
    for t, expected in RISE:
        i = round((t-start+10) * 44.1)
        frame = samples[i:i+4096]
        power = abs(np.fft.rfft(frame * np.hanning(4096), 16384))
        center = 440 * 2**((expected-69)/12)
        window = np.flatnonzero(abs(freqs-center) <= center * .065)
        peak = window[power[window].argmax()]
        if (peak in (window[0], window[-1]) or power[peak] <= .23 * power.max()):
            raise ValueError(f"Sem confirmação do solo em {t} ms.")
        measured.append(float(69 + 12*np.log2(freqs[peak]/440)))
    if any(b <= a for a, b in zip(measured, measured[1:])):
        raise ValueError("A subida não confere com a gravação.")
    return measured


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stem", type=Path)
    parser.add_argument("--write", action="store_true")
    args = parser.parse_args()
    if args.stem:
        print("Subida em MIDI", *(round(v, 2) for v in measure_rise(args.stem)))
    elif args.write:
        parser.error("Use --stem para conferir o recorte de guitarra antes de gravar.")
    for level, name in enumerate(LEVELS):
        path = CHARTS / (name + ".json")
        old = json.loads(path.read_text(encoding="utf8"))
        new = revise(old, level)
        print(name, sum(a != b for a, b in zip(old, new)), "mudanças de botão")
        if args.write and old != new:
            path.write_text(json.dumps(new, separators=(",", ":")), encoding="utf8")


if __name__ == "__main__":
    main()
