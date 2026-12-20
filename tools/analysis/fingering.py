"""Translate measured pitches into a playable contour on a three-to-five button pad."""

from statistics import quantiles

# All higher difficulties use five buttons, indexed L2 L1 R1 R2 X.
MIN_CHORD_GAP = (0, 0, 370, 275, 220)
MIN_CHORD_INTERVAL = (0, 0, 1050, 780, 480)
MIN_HARMONY = (0, 0, .72, .64, .56)


def register(events):
    """Keep a stable scale for each register. A new note must not move a repeated riff."""
    # Outliers in isolated stems (a bass leak or a high partial) are poor range limits.
    values = [e.pitch for e in events]
    if not values:
        return 60., 7.
    if len(values) < 10:
        lo, hi = min(values), max(values)
    else:
        cuts = quantiles(values, n=20, method="inclusive")
        lo, hi = cuts[0], cuts[-1]
    return .5 * (lo + hi), max(7., hi - lo)


def movement(previous, current, start, end, width):
    """Cost of a single move; equal pitches stay put even on rapid retriggers."""
    interval = current.pitch - previous.pitch
    dt = current.ms - previous.ms
    step = end - start
    distance = abs(step)
    if abs(interval) < .70 and previous.solo == current.solo:
        return 0. if step == 0 else float("inf")
    if dt < 310 and distance > 2:
        return float("inf")
    penalty = 0.
    if abs(interval) >= .70:
        if step == 0:
            penalty = .92
        elif interval * step < 0:
            penalty = 5.
    if dt < 480:
        penalty += .31 * max(0, distance - 1)**2
        # Allow a little extra time for alternating R2 and the face button.
        if width == 5 and {start, end} == {3, 4} and dt < 165:
            penalty += .15
    return penalty


def lanes_for(events, keep, width):
    """Minimize position error + effort across the complete selected phrase (Viterbi)."""
    scales = {solo: register([e for e in events if e.solo == solo]) for solo in (False, True)}
    costs = [0.] * width
    paths = []
    previous = None
    for i in keep:
        current = events[i]
        center, span = scales[current.solo]
        target = max(0., min(1., .5 + (current.pitch - center) / span)) * (width - 1)
        if current.fret is not None:
            # A reviewed phrase can pin the same contour on every repeat.
            target = round(current.fret * (width - 1) / 4)
        transitions = []
        for end in range(width):
            bias = (target - end)**2 * (8. if current.fret is not None else 1.)
            if previous is None:
                transitions.append((bias, 0))
            else:
                best, start = min(
                    (cost + movement(previous, current, start, end, width), start)
                    for start, cost in enumerate(costs)
                )
                transitions.append((best + bias, start))
        paths.append([start for _, start in transitions])
        costs = [cost for cost, _ in transitions]
        previous = current
    last = min(range(width), key=costs.__getitem__)
    sequence = []
    for parents in reversed(paths):
        sequence.append(last)
        last = parents[last]
    return sequence[::-1]


def chord_for(attack, level, lane, gap_before, gap_after, since_chord):
    """Use both hands and retain the melody button. Solos and fast runs stay single."""
    if (level < 2 or attack.lead or attack.solo or attack.partner is None
            or attack.chord < MIN_HARMONY[level] or attack.strength < 3.
            or min(gap_before, gap_after) < MIN_CHORD_GAP[level]
            or since_chord < MIN_CHORD_INTERVAL[level]):
        return (lane,)
    # Require separation between independently measured pitches to avoid vibrato.
    if abs(attack.pitch - attack.partner) < 3.:
        return (lane,)
    # Pair the same shape consistently, with one key in each hand.
    companion = (2, 3, 0, 1, 1)[lane]
    return tuple(sorted((lane, companion)))
