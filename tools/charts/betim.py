"""Deixa o três vazio — original B01 rehearsal grid, 120 BPM in 4/4.

chart(level) returns fresh rows [time_ms, button, hold_ms, optional_technique].
The CLI prints one JSON array to stdout. No music or chart files are written.
"""
import argparse
import json

BPM = 120
BEAT = 60000 // BPM
BAR = 4 * BEAT
ROUND_STARTS = (8 * BAR, 24 * BAR)
DURATION = 40 * BAR
WIDTHS = (3, 4, 5, 5, 5)
META = {
    "titulo": "Deixa o três vazio", "artista": "RiffStorm",
    "audio": "musica.flac", "bpm": BPM, "duracao_ms": 82000,
    "solos": [[34000, 42000], [66000, 74000]],
}


def _motif(level, bar):
    """Three palm-muted attacks, space on beat three and a reply on four."""
    base = min((0, 1, 2, 1)[bar % 4], WIDTHS[level]-3)
    reply = base+1
    rows = [[0, base, 0]]
    if level >= 2:
        rows.append([0, base+2, 0])
    if level == 4:
        rows.append([0, (base+4) % 5, 0])
    if level >= 1:
        rows.append([250, base+1, 0])
    if level >= 3:
        # A fresh pick on the offbeat anchors a complete hammer/pull pair.
        rows.extend(([500, base+2, 0, 1], [750, base+1, 0, 2]))
    else:
        rows.append([500, base+2, 0])
    rows.append([1500, reply, 0 if level == 4 else 260])
    if level == 4:
        rows.extend(([1500, base+2, 0], [1750, min(base+1, 2), 0]))
    return rows


def _defence(level, second_bar):
    # Easy borrows the last beat of the preceding bar for its first guard note.
    if not second_bar:
        return [[0, 0, 0], [500, 1, 0]] + ([[1500, 2, 0]] if level == 0 else [])
    end = [[500, 1, 0], [1500, 0, 0]]
    return end if level == 0 else [[0, 2, 0]] + end


def _riff(level, second_bar, round_index):
    # Four attacks over two bars. Both bands get the very same response.
    shapes = ((0, 1, 2, 0), (0, 2, 3, 1), (1, 3, 4, 2))
    notes = shapes[min(level, 2)]
    if round_index:
        notes = tuple(WIDTHS[level]-1-key for key in notes)
    if second_bar:
        return [[0, notes[2], 0], [1500, notes[3], 0]]
    return [[0, notes[0], 0], [1500 if level == 0 else 500, notes[1], 0]]


def _bar(level, index):
    if index < 8:
        if index == 0:
            return []  # Four-count before the first playable downbeat.
        if index in (5, 6):
            return _defence(level, index == 6)
        return _motif(level, index)

    round_index, within = divmod(index-8, 16)
    bar = within + 1
    if bar in (6, 7):
        return _defence(level, bar == 7)
    if 10 <= bar <= 13:
        return _riff(level, bar in (11, 13), round_index)
    if bar in (5, 16):
        # A gap for choosing the power or reading the score, then the pickup.
        return [[0, 0, 640], [1500, 1, 380]]
    return _motif(level, within)


def chart(level):
    if type(level) is not int or not 0 <= level < len(WIDTHS):
        raise ValueError("Nível esperado de 0 a 4.")
    rows = []
    for index in range(DURATION // BAR):
        for offset, *parts in sorted(_bar(level, index)):
            rows.append([index*BAR + offset, *parts])
    return rows


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("level", type=int, choices=range(len(WIDTHS)))
    args = parser.parse_args()
    print(json.dumps(chart(args.level), separators=(",", ":")))
