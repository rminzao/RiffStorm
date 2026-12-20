"""B04 stage prototype, entirely in memory. All timestamps are absolute ms.

duel(level) ends at 144 s. coda(level) supplies the optional four-bar tie
phrase on the same clock. chart(level) joins them for musical analysis only.
The released B01 arrangement and its exporter still use betim.chart.
"""
if __package__:
    from . import betim
else:
    import betim

BPM, BEAT, BAR = betim.BPM, betim.BEAT, betim.BAR
WIDTHS = betim.WIDTHS
ROUND_MS = 16 * BAR
ROUND_STARTS = tuple(8 * BAR + i * ROUND_MS for i in range(4))
PREVIEWS = tuple((start + 7 * BAR, start + 9 * BAR) for start in ROUND_STARTS)
CODA_START = ROUND_STARTS[-1] + ROUND_MS
DURATION = CODA_START + 4 * BAR

# E A G A, then A G E E. The first three rehearsal motif indices select
# E, G and A respectively, with the base fret clamped for smaller grips.
_ROOTS = ((0, 2, 1, 2), (2, 1, 0, 0))
# Each tuple is a complete two-bar call for the 3, 4 or 5 button layout.
_LEADS = (
    ((0, 1, 2, 1), (0, 1, 3, 2), (0, 2, 4, 3)),  # Jo
    ((2, 1, 2, 0), (3, 1, 2, 0), (4, 2, 3, 0)),  # player
)


def _stage_bar(level, extension, bar):
    """Zero-based bar within round three (extension 0) or four (1)."""
    if bar < 4:
        return betim._motif(level, _ROOTS[extension][bar])
    if 9 <= bar < 13:
        # Keep call and reply identical, including the Easy pickup on four.
        first, second, third, last = _LEADS[extension][WIDTHS[level] - 3]
        if bar in (10, 12):
            return [[0, third, 0], [3 * BEAT, last, 0]]
        return [[0, first, 0], [3 * BEAT if level == 0 else BEAT, second, 0]]
    # Common arm, cut, defence, preview, continuation and result bars.
    local = betim._bar(level, ROUND_STARTS[extension + 2] // BAR + bar)
    if bar == 8 and level == 4:
        # The final preview pickup leads to an outside fret just 250 ms
        # later. Keep the middle finger of the preceding chord, whichever
        # way the attack is mirrored at the start of the next bar.
        for note in local:
            if note[0] == 1750:
                note[1] = 2
    return local


def _append_bar(rows, start, local):
    rows.extend([start + t, *note] for t, *note in sorted(local))


def duel(level):
    """Return a fresh playable chart up to the tie decision, excluding coda."""
    rows = betim.chart(level)
    for extension, start in enumerate(ROUND_STARTS[2:]):
        for bar in range(16):
            _append_bar(rows, start + bar * BAR, _stage_bar(level, extension, bar))
    return rows


def coda(level):
    """Optional tie phrase. No power, score or winner selection is simulated."""
    if type(level) is not int or not 0 <= level < len(WIDTHS):
        raise ValueError("Nível esperado de 0 a 4.")
    bars = (
        betim._motif(level, 0),
        betim._motif(level, 1),
        [[0, 2, 0], [BEAT, 1, 0], [3 * BEAT, 0, 0]],
        [[0, 0, 640], [3 * BEAT, 0, 300]],
    )
    rows = []
    for bar, local in enumerate(bars):
        _append_bar(rows, CODA_START + bar * BAR, local)
    return rows


def chart(level):
    """Full 152-second arrangement, including the four-bar outro."""
    return duel(level) + coda(level)
