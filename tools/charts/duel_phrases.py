"""Inspect two B01 rehearsal rounds without modifying a chart or its recording.

One attack is all notes at one time. Intervals include the start, exclude the end.
Run without arguments to display why the 144 BPM Asfalto exercise cannot host
the exact 120 BPM encounter. All timestamps use the recording's millisecond clock.
"""
from dataclasses import asdict, dataclass
from itertools import combinations, groupby
import json
from pathlib import Path

LEVELS = ("facil", "medio", "dificil", "especialista", "insano")
WIDTH = (3, 4, 5, 5, 5)
# Maximum judgement time in src/rhythm/chart.h with rhythm assistance enabled.
WINDOW = (155, 130, 105, 85, 65)
ASSIST = 45
CHORD_GRACE = 70
PREVIEW = 4000
PHASES = ("charge", "arm", "cut", "guard", "preview", "call", "reply", "play", "score")
# Relative to the beginning of the round, zero-based bar boundaries.
EDGES = (0, 4, 5, 6, 7, 9, 11, 13, 15, 16)


@dataclass(frozen=True)
class Attack:
    t: int
    lanes: tuple[int, ...]
    end: int
    linked: bool = False

    def resolved(self, level):
        extra = CHORD_GRACE if len(self.lanes) > 1 else 0
        return max(self.end, self.t + WINDOW[level] + ASSIST + extra)


@dataclass(frozen=True)
class Round:
    bounds: tuple[int, ...]
    counts: dict[str, int]
    cut: tuple[int, ...]
    guard: tuple[int, ...]
    call: tuple[int, ...]
    reply: tuple[int, ...]
    blockers: tuple[str, ...]

    @property
    def ready(self):
        return not self.blockers


def attacks(rows, level):
    """Group whole chords and reject malformed or overlapping presses."""
    available = [0] * WIDTH[level]
    result = []
    grip = []
    for t, group in groupby(rows, key=lambda n: n[0]):
        if result and t-result[-1].t < 90:
            raise ValueError(f"Intervalo inválido aos {t} ms")
        keys = []
        end = t
        technique = 0
        for _, lane, hold, *kind in group:
            if kind not in ([], [0], [1], [2]) or hold < 0:
                raise ValueError(f"Nota inválida aos {t} ms")
            if not 0 <= lane < len(available) or t < available[lane]:
                raise ValueError(f"Cor indisponível aos {t} ms")
            if kind:
                technique = max(technique, kind[0])
            keys.append(lane)
            end = max(end, t + hold)
            available[lane] = t + hold + 85
        linked = bool(technique)
        if len(keys) > (1, 1, 2, 3, 3)[level] or (linked and (not result or len(keys) > 1)):
            raise ValueError(f"Grupo inválido aos {t} ms")
        if linked:
            prev = result[-1]
            if end > t or prev.end > prev.t or t-prev.t > 600 or len(prev.lanes) != 1:
                raise ValueError(f"Ligado sem palhetada válida aos {t} ms")
            if technique == 1 and keys[0] > grip[-1]:
                grip.append(keys[0])
            elif technique == 2 and len(grip) > 1 and keys[0] == grip[-2]:
                grip.pop()
            else:
                raise ValueError(f"Ligado impossível aos {t} ms")
        else:
            grip = keys.copy()
        result.append(Attack(t, tuple(sorted(keys)), end, linked))
    return result


def safe_edge(groups, edge):
    """No active sustain or linked gesture may be cut at the boundary."""
    for i, group in enumerate(groups):
        if group.t < edge < group.end:
            return False
        if group.t >= edge:
            return not (i and group.linked)
    return True


def whole_gestures(groups, selected):
    chosen = set(selected)
    return all((groups[i-1].t in chosen) == (g.t in chosen)
               for i, g in enumerate(groups) if g.linked)


def paired(groups, call, reply, beat, easy, origin):
    """Choose four common rhythmic positions. Preserve unmarked music in both bars."""
    def offsets(section, start):
        return {round((g.t-start)/beat*8): g.t for g in section}

    left, right = offsets(call, origin), offsets(reply, origin + 8*beat)
    common = sorted(left.keys() & right.keys())
    target = (0, 24 if easy else 8, 32, 56)
    best = None
    for slots in combinations(common, 4):
        if slots[0] != 0 or slots[-1] != 56 or any(16 <= s % 32 < 24 for s in slots):
            continue
        a, b = tuple(left[s] for s in slots), tuple(right[s] for s in slots)
        if a[0] != origin or abs(a[-1] - origin - 7*beat) > 1.1:
            continue
        if any(abs(v-u-8*beat) > 1.1 for u, v in zip(a, b)):
            continue
        # Only improve the match if every marked gesture stays together.
        cost = sum(abs(i-j) for i, j in zip(slots, target))
        if best is not None and cost >= best[0]:
            continue
        if whole_gestures(groups, a) and whole_gestures(groups, b):
            best = cost, a, b
    return best[1:] if best else ((), ())


def analyse(rows, level, *, bpm, count_in=0, round_index=0):
    """Use eight playable warm-up bars after any metronome count-in."""
    if bpm <= 0 or not 0 <= level < len(LEVELS) or round_index < 0:
        raise ValueError("Parâmetros de duelo inválidos")
    groups = attacks(rows, level)
    beat = 60000 / bpm
    start = count_in + 4 * (8 + 16 * round_index)

    def time(bar, quarter=0):
        return round((start + bar*4 + quarter) * beat)

    bounds = tuple(time(i) for i in EDGES)
    sections = {name: [g for g in groups if a <= g.t < b]
                for name, a, b in zip(PHASES, bounds, bounds[1:])}
    counts = {name: len(section) for name, section in sections.items()}
    blockers = []
    if any(not safe_edge(groups, edge) for edge in bounds):
        blockers.append("crossing")
    if not all(counts.values()):
        blockers.append("incomplete")
    if time(9) - time(7) < PREVIEW:
        blockers.append("preview")
    easy = level == 0
    # On Easy the fourth beat of bar six starts a two-bar guard, after the cut.
    guard_start = time(5, 3) if easy else time(6)
    cuts = [g for g in sections["cut"] if g.resolved(level) <= guard_start]
    cut = next(((a.t, b.t) for a, b in combinations(cuts, 2)
                if whole_gestures(groups, (a.t, b.t))), ())
    if not cut:
        blockers.append("cut")
    candidates = [g for g in groups if guard_start <= g.t < time(7)
                  and not time(6, 2) <= g.t < time(6, 3)
                  and g.resolved(level) <= time(7)]
    guard = next(((a.t, b.t, c.t) for a, b, c in combinations(candidates, 3)
                  if a.t == guard_start and c.t == time(6, 3)
                  and whole_gestures(groups, (a.t, b.t, c.t))), ())
    if not guard:
        blockers.append("guard")
    rest_bars = (5, 6, 9, 10, 11, 12) if easy else (6, 9, 10, 11, 12)
    if any(g.t < time(i, 3) and max(g.end, g.t+1) > time(i, 2)
           for i in rest_bars for g in groups):
        blockers.append("third_beat")
    call, reply = paired(groups, sections["call"], sections["reply"], beat, easy, time(9))
    if not call:
        blockers.append("riff")
    return Round(bounds, counts, cut, guard, call, reply, tuple(blockers))


def asfalto(level, round_index):
    folder = Path(__file__).resolve().parents[2] / "assets" / "Asfalto"
    rows = json.loads((folder / (LEVELS[level]+".json")).read_text(encoding="utf8"))
    return analyse(rows, level, bpm=144, count_in=8, round_index=round_index)


if __name__ == "__main__":
    for level, name in enumerate(LEVELS):
        for index in range(2):
            result = asfalto(level, index)
            print(name, index+1, json.dumps(asdict(result)))
