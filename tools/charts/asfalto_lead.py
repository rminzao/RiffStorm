"""Render just the two upper Asfalto charts. Pass --write to save them.

The original composition and lower difficulty charts remain read-only.
"""
from itertools import groupby
import json
from pathlib import Path
import sys

from mapas import asfalto

FOLDER = Path(__file__).resolve().parents[2] / "assets" / "Asfalto"
BPM = 144
# Asfalto's lead is an octave above the opening melody. Keep the lower
# button of each former opening dyad (1, 1, 0, 1) and its D resolution (1).
# Five buttons cannot express every semitone, so use the full ascent to each
# peak, then come down to the same position for the last two notes.
PHRASES = (
    (1, 2, 3, 4, 3, 2, 1, 1),  # E G A B A G E D
    (1, 2, 3, 4, 3, 2, 1, 1),  # D F# G A G F# E D
    (0, 1, 2, 4, 3, 2, 1, 1),  # C E G B A G E D
    (1, 2, 3, 4, 3, 2, 1, 1),  # D F# A D C B E D
)


def solo():
    positions = {}
    for bar in range(24, 32):
        phrase = PHRASES[bar % 4]
        if bar >= 28:
            phrase = phrase[::-1]
        for step, lane in enumerate(phrase):
            stamp = round((8 + bar*4 + step/2) * 60000 / BPM)
            positions[stamp] = lane
    return positions


def groups(level):
    return {t: list(notes) for t, notes in groupby(asfalto(level), key=lambda n: n[0])}


def build():
    # Expert already contains every guitar attack from the score. Keep the
    # original support voicings, dropping only the bass and snare subdivisions.
    guitar = groups(3)
    layered = groups(4)
    lead = solo()
    expert, insane = [], []
    for stamp, notes in guitar.items():
        # Extra drum hits used to cut otherwise valid notes short on Insano.
        hold = notes[0][2]
        if stamp in lead:
            expert.append([stamp, lead[stamp], hold])
            insane.append([stamp, lead[stamp], hold])
        else:
            expert.extend(notes)
            insane.extend([stamp, lane, hold] for _, lane, _ in layered[stamp])
    return {"especialista": expert, "insano": insane}


if __name__ == "__main__":
    for name, rows in build().items():
        path = FOLDER / (name + ".json")
        print(name, len(rows), "notas", len({row[0] for row in rows}), "ataques")
        if "--write" in sys.argv[1:] and rows != json.loads(path.read_text(encoding="utf8")):
            path.write_text(json.dumps(rows, separators=(",", ":")), encoding="utf8")
