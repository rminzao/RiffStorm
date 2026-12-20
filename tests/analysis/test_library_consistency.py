"""Compare attack times and longest holds without playing or changing any song."""

import argparse
from dataclasses import dataclass
from itertools import groupby, pairwise
import json
from pathlib import Path, PureWindowsPath
import sys


LEVELS = ("facil", "medio", "dificil", "especialista", "insano")


@dataclass
class Summary:
    timeline: dict[int, int]
    jumps: int
    markers: int


def summarize(notes: list) -> Summary:
    if not isinstance(notes, list) or not notes:
        raise ValueError("Mapa sem notas")
    for row in notes:
        if (not isinstance(row, list) or len(row) not in (3, 4)
                or any(type(value) is not int for value in row)
                or len(row) == 4 and row[3] not in (0, 1, 2)):
            raise ValueError("Linha de mapa inválida")
    markers = sum(len(row) == 4 and row[3] in (1, 2) for row in notes)
    timeline = {}
    singles = []
    for stamp, group in groupby(sorted(notes), key=lambda row: row[0]):
        attack = list(group)
        timeline[stamp] = max(row[2] for row in attack)
        singles.append((stamp, attack[0][1] if len(attack) == 1 else None))
    # Match chart_checks.py. A chord interrupts the chain of single attacks.
    jumps = sum(t2 - t1 < 310 and a is not None and b is not None and abs(a - b) > 2
                for (t1, a), (t2, b) in pairwise(singles))
    return Summary(timeline, jumps, markers)


def read(root: Path, relative: Path) -> Summary:
    file = root / relative
    if not file.resolve().is_relative_to(root.resolve()):
        raise ValueError(f"Mapa fora da biblioteca em {file}")
    try:
        return summarize(json.loads(file.read_text(encoding="utf-8")))
    except (ValueError, RecursionError) as error:
        raise ValueError(f"{file} — {error}") from error


def difference(before: Summary, after: Summary) -> str:
    for stamp in sorted(before.timeline.keys() | after.timeline.keys()):
        if stamp not in before.timeline:
            return f"ataque acrescentado em {stamp} ms"
        if stamp not in after.timeline:
            return f"ataque removido em {stamp} ms"
        old, new = before.timeline[stamp], after.timeline[stamp]
        if old != new:
            return f"duração máxima em {stamp} ms mudou de {old} para {new} ms"
    return ""


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--baseline", type=Path, required=True, help="Biblioteca original")
    parser.add_argument("--library", type=Path, required=True, help="Biblioteca revisada")
    parser.add_argument("songs", nargs="+", help="Nomes das pastas a comparar")
    args = parser.parse_args(argv)
    failed = 0
    checked = 0
    for song in args.songs:
        if (not song or song in (".", "..") or PureWindowsPath(song).name != song
                or ":" in song or song.endswith((" ", "."))):
            parser.error(f"Nome de pasta inválido: {song!r}")
        for level in LEVELS:
            relative = Path(song, level + ".json")
            try:
                before = read(args.baseline, relative)
                after = read(args.library, relative)
                issue = difference(before, after)
                print(f"{relative} | ataques {len(before.timeline)} -> {len(after.timeline)}"
                      f" | saltos {before.jumps} -> {after.jumps}"
                      f" | marcadores {before.markers} -> {after.markers}")
            except (OSError, ValueError) as error:
                issue = str(error)
            if issue:
                print(f"{relative} — {issue}", file=sys.stderr)
                failed += 1
            checked += 1
    print(f"{checked} mapas comparados, {failed} falhas.")
    return int(failed > 0)


if __name__ == "__main__":
    sys.exit(main())
