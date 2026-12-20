"""Restore the opening progression in Hit Me With Your Best Shot. Save with --write."""
from itertools import groupby
from review import LEVELS, WIDTHS, apply, smooth

TRACK = "BestShot"

# E, A, C#m and B. These timings follow the four recorded passes, including
# their additional strums. Preserve the number of strings at each existing hit.
PASSES = (
    ((1088, 1292), (1816, 2090, 2235), (2769, 3058), (3472, 3732, 4101, 4320, 4425)),
    ((4884, 5054), (5582, 5747, 5852, 5966), (6525, 6805), (7273,)),
    ((8655, 8795), (9339, 9613), (10272, 10536, 10741), (10985, 11234, 11379, 11559)),
    ((12402, 12576, 12911), (13085, 13434, 13584), (14043, 14193, 14298), (14522, 14791)),
)
MELODY = ((0, 1, 2, 1), (0, 1, 3, 2), (0, 2, 4, 3))
DOUBLES = ((0, 2), (1, 2), (1, 4), (1, 3))
TRIPLES = ((0, 1, 2), (0, 2, 3), (1, 2, 4), (0, 1, 3))


def revise(notes, level):
    roles = {t: role for phrase in PASSES for role, strums in enumerate(phrase) for t in strums}
    roles[7498] = 1
    rows = []
    for t, group in groupby(notes, key=lambda row: row[0]):
        hits = [list(row) for row in group]
        if t in roles:
            role = roles[t]
            shape = ((MELODY[min(level, 2)][role],), DOUBLES[role], TRIPLES[role])[len(hits)-1]
            for row, lane in zip(hits, shape):
                row[1] = lane
        if t in (6924, 7034) and len(hits) == 1:
            hits[0][1] = 3 if t == 6924 else 2  # descending pickup to B
        rows.extend(hits)
    smooth(rows, WIDTHS[level])
    return rows


if __name__ == "__main__":
    apply(TRACK, revise)
