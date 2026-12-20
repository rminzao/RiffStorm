"""Review the right-channel lead from School's Out. Save with --write."""
from itertools import groupby
from review import LEVELS, WIDTHS, apply, smooth

TRACK = "SchoolsOut"
# Three calls in the intro. The octave partial at MIDI 93 obscures the A (81).
CALLS = (
    (274, 374, 604, 813, 1147, 1262, 1566, 1761, 2060, 2220),
    (4041, 4195, 4495, 4615, 5054, 5193, 5373, 5532, 5747, 5882, 6006),
    (7912, 8097, 8251, 8421, 8541, 8800, 9015, 9379, 9768),
)
# A - G - G# - E - D#; the last repetition omits the final passing tone.
ANSWERS = (
    (2814, 2983, 3188, 3302, 3677, 3811),
    (6465, 6775, 6979, 7099, 7403, 7623),
    (10322, 10636, 10830, 10955, 11254),
)


def revise(notes, level):
    scale = ((0, 0, 1, 2, 2), (0, 1, 1, 2, 3), (0, 1, 2, 3, 4))[min(level, 2)]
    positions = {t: 2 for t in (2534, 2669, 6251, 10167)}
    shapes = (
        (2, 2, 2, 4, 2, 1, 1, 2, 2, 1),
        (2, 2, 2, 4, 2, 1, 1, 2, 2, 2, 1),
        (2, 2, 2, 4, 2, 1, 1, 2, 1),
    )
    for phrase, keys in zip(CALLS, shapes, strict=True):
        positions.update(zip(phrase, keys, strict=True))
    for phrase in ANSWERS:
        positions.update(zip(phrase, (4, 2, 2, 3, 1, 0)))
    positions[7278] = 3
    rows = []
    for t, group in groupby(notes, key=lambda row: row[0]):
        if t not in positions:
            rows.extend(list(row) for row in group)
            continue
        row = list(max(group, key=lambda note: note[2]))
        row[1] = scale[positions[t]]
        rows.append(row)
    smooth(rows, WIDTHS[level])
    return rows


if __name__ == "__main__":
    apply(TRACK, revise)
