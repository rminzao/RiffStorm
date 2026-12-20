"""Compare the optional C++ call with fresh short and stage Python scores."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools" / "charts"))
import betim
import betim_long
from betim_variations import variation


def write(folder, name, rows):
    folder.mkdir(exist_ok=True)
    (folder / (name + ".json")).write_text(json.dumps(rows), encoding="utf-8")


def run(exe):
    names = ("facil", "medio", "dificil", "especialista", "insano")
    with tempfile.TemporaryDirectory(prefix="betim-variation-") as tmp:
        for stage, score in ((False, betim), (True, betim_long)):
            root = Path(tmp) / ("stage" if stage else "short")
            root.mkdir()
            for level, name in enumerate(names):
                write(root, name, score.chart(level))
            for index in range(len(score.ROUND_STARTS)):
                folder = root / str(index)
                times = []
                for level, name in enumerate(names):
                    plan = variation(level, index, stage=stage)
                    write(folder, name, plan.apply())
                    times.append([plan.decision_ms, plan.margin_ms])
                    if not stage:
                        held = variation(level, index, preview_hold=True)
                        write(folder / "preview", name, held.apply())
                        write(folder / "cancelled", name, held.apply(first_complete=True))
                write(folder, "timing", times)
        subprocess.run([str(exe)], cwd=tmp, check=True, timeout=20)


if __name__ == "__main__":
    run(Path(sys.argv[1]).resolve())
