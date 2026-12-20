"""Run one native Betim test against the full four-round arrangement and coda."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools" / "charts"))
import betim_long


def run(exe):
    names = ("facil", "medio", "dificil", "especialista", "insano")
    with tempfile.TemporaryDirectory(prefix="betim-stage-") as tmp:
        for level, name in enumerate(names):
            rows = betim_long.chart(level)
            path = Path(tmp) / (name + ".json")
            path.write_text(json.dumps(rows), encoding="utf-8")
        subprocess.run([str(exe), "--long"], cwd=tmp, check=True, timeout=20)


if __name__ == "__main__":
    run(Path(sys.argv[1]).resolve())
