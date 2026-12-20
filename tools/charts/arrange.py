"""Rebuild the two reviewed arrangements from local 44.1 kHz guitar stems.

Run from the repository root with
    python tools/charts/arrange.py PATH_TO_MUSICAS [Sunshine|NovemberRain]
The source folder is read only. Output is written to charts/<track>.
"""
import argparse
from dataclasses import replace
import json
from pathlib import Path
import sys

import soundfile as sf

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "analysis"))
import chart

# Timings depend on the particular recording, including lead-in and fade.
DURATIONS = {"Sunshine": 250019, "NovemberRain": 536089}

# Anchor pairs span two live bars. The last timestamp of each run marks the chorus.
RIFFS = (
    (399, 4639, 8840, 13065, 17201, 21360, 25517, 29673, 33758, 37909, 42064, 46225, 50376),
    (67067, 71223, 75449, 79619, 83790, 87930, 92096, 96231, 100390, 104602),
    (170882, 175147, 179268, 183428, 187599, 191779, 195950, 200120, 204251, 208446, 212582),
)

# Eighth-note slot, reference pitch, five-button position, priority when simplifying.
# Transposed repeats keep the same fingering. Only heard pickups are included.
HOOK = (
    (0, 62, 4, 13), (1, 62, 4, 7), (2, 60, 3, 6), (3, 62, 4, 12),
    (5, 57, 3, 8.2), (7, 56, 2, 11), (9, 55, 1, 7.5),
    (11, 50, 0, 10), (12, 53, 1, 5), (14, 50, 0, 8.8), (15, 55, 2, 3),
)

# Long high-register bends in the fade. Pick / pitch transition in ms, MIDI, hold.
# The backing guitar keeps strumming throughout these notes.
OUTRO = (
    (493454, 83, 1720), (495369, 83, 1550), (497159, 82, 1060),
    (498407, 84, 740), (499340, 83, 0), (499500, 82, 270), (499944, 81, 1330),
    (501690, 79, 1100), (502970, 78, 980), (504199, 76, 320), (504793, 82, 1420),
    (507122, 83, 680), (508025, 85, 2370), (510684, 86, 2820), (514526, 83, 2930),
)


def sunshine(events):
    """Snap the recurring riff to the actual guitar attacks in each live bar."""
    result = [e for e in events if not any(
        line[0]-110 <= e.ms < line[-1]-110 for line in RIFFS)]
    for line in RIFFS:
        for a, b in zip(line, line[1:]):
            phrase = [e for e in events if a-110 <= e.ms < b-110]
            for slot, pitch, fret, priority in HOOK:
                target = a + (b-a) * slot/16
                candidates = (e for e in phrase if abs(e.ms-target) < 110)
                pick = max(candidates, default=None,
                           key=lambda e: e.strength * (1 - .003*abs(e.ms-target)))
                if pick is None or (slot == 15 and pick.strength < 3.5):
                    continue
                result.append(replace(pick, pitch=pitch, fret=fret, strength=priority, lead=True))
    return sorted(result, key=lambda e: e.ms)


def november(events):
    """Favor the solo over strum noise. Leave the opening piano and trailing decay empty."""
    result = []
    for e in events:
        if not 48465 <= e.ms < OUTRO[0][0]-110:
            continue
        # This recording has a second guitar throughout most of the verses.
        penalty = .20 if e.solo else .55
        result.append(replace(e, strength=e.strength - penalty))
    for t, pitch, hold in OUTRO:
        result.append(chart.Attack(t, pitch, 8. if hold > 600 else 4., 0., hold, True, True))
    return result


def rebuild(source, song):
    stem = source / song / "guitarra.flac"
    duration = round(1000 * sf.info(stem).duration)
    if abs(duration - DURATIONS[song]) > 30:
        raise ValueError(f"{song} tem outra duração. Use o gerador geral ou o editor.")
    destination = ROOT / "charts" / song
    details = json.loads((destination / "faixa.json").read_text(encoding="utf8"))
    floor = 65 if song == "NovemberRain" else 55
    events, _ = chart.detect(stem, details["solos"], solo_floor=floor)
    arranged = sunshine(events) if song == "Sunshine" else november(events)
    chart.write_maps(arranged, duration, destination)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("song", choices=tuple(DURATIONS), nargs="?")
    args = parser.parse_args()
    for track in ([args.song] if args.song else DURATIONS):
        rebuild(args.source, track)
