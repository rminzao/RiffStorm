"""Simula ou instala cinco mapas por música em uma biblioteca existente."""

import argparse
from contextlib import ExitStack
from dataclasses import dataclass
import json
import os
from pathlib import Path, PureWindowsPath
import stat
import sys
from tempfile import NamedTemporaryFile


LEVELS = {"facil": 3, "medio": 4, "dificil": 5, "especialista": 5, "insano": 5}


class ChartError(ValueError):
    """The batch cannot be applied without risking a local chart."""


@dataclass(frozen=True)
class Change:
    target: Path
    before: bytes
    after: bytes


def check_path(path: Path, *, directory=False):
    """Check each component before following it, including user-supplied roots."""
    for part in (*reversed(path.parents), path):
        try:
            info = part.lstat()
        except FileNotFoundError as error:
            raise ChartError(f"Arquivo ou pasta ausente em {part}") from error
        attrs = getattr(info, "st_file_attributes", 0)
        if stat.S_ISLNK(info.st_mode) or attrs & stat.FILE_ATTRIBUTE_REPARSE_POINT:
            raise ChartError(f"Link ou junção recusado em {part}")
        expected = stat.S_ISDIR if directory or part != path else stat.S_ISREG
        if not expected(info.st_mode):
            raise ChartError(f"Tipo de caminho inesperado em {part}")


def check_song(name: str):
    if (not name or name != name.strip() or name.endswith(".")
            or any(c in '<>:"/\\|?*' or ord(c) < 32 for c in name)
            or PureWindowsPath(name).is_reserved()):
        raise ChartError(f"Nome de pasta inválido: {name!r}")


def read_map(path: Path, width: int):
    check_path(path)
    data = path.read_bytes()
    try:
        chart = json.loads(data.decode("utf-8"))
    except (ValueError, RecursionError) as error:
        raise ChartError(f"JSON inválido em {path}: {error}") from error

    if not isinstance(chart, list) or not 0 < len(chart) < 50000:
        raise ChartError(f"Quantidade de notas inválida em {path}")

    last_time = -1
    free_at = [0] * width
    for index, row in enumerate(chart, 1):
        if (not isinstance(row, list) or len(row) not in (3, 4)
                or any(type(value) is not int for value in row)
                or len(row) == 4 and row[3] not in (1, 2)):
            raise ChartError(f"Nota ou técnica inválida em {path}, posição {index}")
        time, lane, duration = row[:3]
        if not (0 <= lane < width and 0 <= time < 900000 and 0 <= duration <= 900000 - time):
            raise ChartError(f"Botão ou tempo inválido em {path}, nota {index}")
        if time < last_time or time < free_at[lane]:
            raise ChartError(f"Colisão ou sequência fora de ordem em {path}, nota {index}")
        # Chords may share an onset across lanes. Even a tap occupies its own tick.
        last_time = time
        free_at[lane] = time + max(1, duration)
    return data, chart


def plan(source: Path, baseline: Path, library: Path, songs: list[str]) -> list[Change]:
    roots = [path.absolute() for path in (source, baseline, library)]
    for root in roots:
        check_path(root, directory=True)
    if len({root.resolve() for root in roots}) != 3:
        raise ChartError("Escolha três pastas distintas para fonte, original e biblioteca")
    changes = []
    seen = set()
    for song in songs:
        check_song(song)
        if song.casefold() in seen:
            raise ChartError(f"Faixa repetida: {song}")
        seen.add(song.casefold())
        for level, width in LEVELS.items():
            new, old, target = (root / song / f"{level}.json" for root in roots)
            new_bytes, incoming = read_map(new, width)
            _, original = read_map(old, width)
            current_bytes, current = read_map(target, width)
            if current == incoming:
                continue
            if current != original:
                raise ChartError(f"Conflito em {target}. O mapa tem alterações locais.")
            changes.append(Change(target, current_bytes, new_bytes))
    return changes


def stage_file(stack: ExitStack, target: Path, data: bytes) -> Path:
    # Same volume as target, so os.replace never falls back to a partial copy.
    with NamedTemporaryFile(dir=target.parent, prefix=".riff-", delete=False) as output:
        temp = Path(output.name)
        stack.callback(temp.unlink, missing_ok=True)
        output.write(data)
        output.flush()
        os.fsync(output.fileno())
    return temp


def require_unchanged(target: Path, expected: bytes):
    check_path(target)
    if target.read_bytes() != expected:
        raise ChartError(f"Conflito em {target}. O arquivo mudou durante a instalação.")


def apply(changes: list[Change]):
    with ExitStack() as cleanup:
        staged = []
        for change in changes:
            require_unchanged(change.target, change.before)
            staged.append((change, stage_file(cleanup, change.target, change.after)))

        installed = []
        try:
            for change, temp in staged:
                require_unchanged(change.target, change.before)
                os.replace(temp, change.target)
                installed.append(change)
        except (OSError, ChartError, KeyboardInterrupt) as error:
            failures = []
            for change in reversed(installed):
                try:
                    require_unchanged(change.target, change.after)
                    backup = stage_file(cleanup, change.target, change.before)
                    os.replace(backup, change.target)
                except (OSError, ChartError) as rollback_error:
                    failures.append(f"{change.target} ({rollback_error})")
            if failures:
                raise ChartError("Reversão incompleta em " + ", ".join(failures)) from error
            raise


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--source", required=True, type=Path, help="Pasta de mapas novos")
    parser.add_argument("--baseline", required=True, type=Path, help="Biblioteca original")
    parser.add_argument("--library", required=True, type=Path, help="Biblioteca jogável")
    parser.add_argument("--apply", action="store_true", help="Gravar após validar o lote inteiro")
    parser.add_argument("songs", nargs="+", help="Nomes das pastas de músicas a revisar")
    args = parser.parse_args(argv)
    try:
        changes = plan(args.source, args.baseline, args.library, args.songs)
        if args.apply:
            apply(changes)
    except (OSError, ChartError) as error:
        print(f"Instalação interrompida. {error}", file=sys.stderr)
        return 1
    for change in changes:
        print(change.target)
    action = "Instalação" if args.apply else "Simulação sem escrita"
    total = len(args.songs) * len(LEVELS)
    print(f"{action}. {len(changes)} de {total} mapas com mudança.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
