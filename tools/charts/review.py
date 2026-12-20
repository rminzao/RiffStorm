"""Utilities for reviewing existing hand-timed arrangements without replacing audio."""
from itertools import groupby
import json
from pathlib import Path
import sys
from types import SimpleNamespace

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "analysis"))
from fingering import lanes_for

LEVELS = ("facil", "medio", "dificil", "especialista", "insano")
WIDTHS = (3, 4, 5, 5, 5)


def smooth(rows, width):
    """Use the shared movement limits on fast chains. Keep every chord and hold."""
    run = []

    def finish():
        if any(abs(a[1]-b[1]) > 2 for a, b in zip(run, run[1:])):
            anchors = [SimpleNamespace(ms=t, pitch=lane*4, solo=False,
                                       fret=lane*4/(width-1)) for t, lane, *_ in run]
            for row, lane in zip(run, lanes_for(anchors, range(len(run)), width)):
                row[1] = lane
        run.clear()

    for t, notes in groupby(rows, key=lambda row: row[0]):
        group = list(notes)
        if len(group) > 1 or (run and t-run[-1][0] >= 310):
            finish()
        if len(group) == 1:
            run.append(group[0])
    finish()


def apply(track, revise):
    for level, name in enumerate(LEVELS):
        path = ROOT / "charts" / track / (name + ".json")
        old = json.loads(path.read_text(encoding="utf8"))
        new = revise(old, level)
        old_groups = {t: list(g) for t, g in groupby(old, key=lambda row: row[0])}
        new_groups = {t: list(g) for t, g in groupby(new, key=lambda row: row[0])}
        if old_groups.keys() != new_groups.keys():
            raise ValueError("Um ataque manual foi removido ou adicionado.")
        count = sum(old_groups[t] != new_groups[t] for t in old_groups)
        print(name, count, "mudanças")
        if count and "--write" in sys.argv[1:]:
            path.write_text(json.dumps(new, separators=(",", ":")), encoding="utf8")
