"""Review the measured introduction. Use --write to update its five charts."""
from review import LEVELS, WIDTHS, apply, smooth

TRACK = "Thunderstruck"
# The sixteenth-note chart starts each pair on the open B string. In the higher
# descending figure, move the hand one position at a time to keep the return easy.
HIGH = (1, 3, 1, 2, 0, 1, 0, 2, 0, 2, 0, 1, 0, 2, 0, 1,
        0, 2, 1, 2, 1, 3, 1, 2, 1, 3, 1, 2, 1, 3, 1, 2)


def intro(level):
    # Simpler charts keep the existing rhythmic anchors and outline the melody.
    if level == 0:
        return ((0, 1) * 2 + (1, 2) * 2) * 2 + (2, 1, 0, 1) * 4
    if level == 1:
        return ((0, 2) * 4 + (1, 3) * 4) * 2 + (3, 2, 1, 2, 1, 0, 1, 0) * 4
    if level < 4:
        fall = (4, 3, 2, 3, 2, 1, 2, 1, 3, 2, 3, 2, 3, 2, 3, 2)
        return ((1, 2) * 8 + (2, 3) * 8) * 2 + fall * 4
    return (0, 1, 0, 2) * 32 + HIGH * 4


def revise(notes, level):
    rows = [list(row) for row in notes]
    phrase = [row for row in rows if row[0] < 29600]
    for row, lane in zip(phrase, intro(level), strict=True):
        row[1] = lane
    # At each position change let the player release the whole grip. The last
    # attack of a group and the first of the next are ordinary picks.
    size = (0, 8, 16, 16, 32)[level]
    if size:
        for index, note in enumerate(phrase[:4*size]):
            position = index % size
            if 0 < position < size-1:
                note[3:] = [1 if position % 2 else 2]
    smooth(rows, WIDTHS[level])
    return rows


if __name__ == "__main__":
    apply(TRACK, revise)
