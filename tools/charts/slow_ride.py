"""Revise Slow Ride with --write. The melodic guitar is clearer on the right."""
from itertools import groupby
from review import LEVELS, WIDTHS, apply, smooth

TRACK = "SlowRide"

# Four treble answers end on the same high E. The first starts a little lower.
ANSWERS = (
    (5193, 5438, 5697),
    (6216, 6485, 6720),
    (9279, 9493, 9778),
    (13380, 13624, 13854),
)
LOW = (3941, 4200, 4475, 4709, 7473, 7573, 7742, 8765, 9015, 12068, 12347, 13120)
# The two high E attacks below were flipped to opposite edges of the fretboard.
RETURN = (464005, 464270, 464469, 464584, 464744)


def revise(notes, level):
    base = 0 if level < 2 else 1
    changes = {t: base for t in LOW}
    changes.update({t: base + step for phrase in ANSWERS for step, t in enumerate(phrase)})
    changes[5951] = base + 1
    changes.update(zip(RETURN, (1, 2, 2, 3, 1) if level >= 2 else (0, 1, 1, 2, 1)))
    rows = []
    for t, group in groupby(notes, key=lambda row: row[0]):
        if t not in changes:
            rows.extend(list(row) for row in group)
            continue
        row = list(max(group, key=lambda note: note[2]))
        row[1] = changes[t]
        rows.append(row)
    smooth(rows, WIDTHS[level])
    return rows


if __name__ == "__main__":
    apply(TRACK, revise)
