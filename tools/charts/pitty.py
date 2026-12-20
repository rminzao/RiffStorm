"""Review the opening guitar responses in Na Sua Estante. Pass --write to save."""
from itertools import groupby
from review import LEVELS, WIDTHS, apply, smooth

TRACK = "Pitty"

# The isolated guitar repeats a high D, G# and A over a lower strummed part.
# Use the same three fingers in both calls, including the D returning at 10157.
CALLS = (
    ((7937, 8461), (8800, 9329), (9488, 9878)),
    ((16912, 17480), (17785, 18338), (18613, 19476)),
)
RESPONSE = ((10157, 10591), (10741, 11908))


def revise(notes, level):
    base = 0 if level < 2 else 1
    positions = [(a, b, base+step) for call in (*CALLS, RESPONSE)
                 for step, (a, b) in enumerate(call)]
    rows = []
    for t, group in groupby(notes, key=lambda row: row[0]):
        lane = next((key for a, b, key in positions if a <= t <= b), None)
        if lane is None:
            rows.extend(list(row) for row in group)
        else:
            # The lead wins over simultaneous lower strings. Keep the full hold.
            row = list(max(group, key=lambda note: note[2]))
            row[1] = lane
            rows.append(row)
    smooth(rows, WIDTHS[level])
    return rows


if __name__ == "__main__":
    apply(TRACK, revise)
