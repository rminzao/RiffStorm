"""Pass a fresh set of five maps through the production loader and duel."""
from pathlib import Path
import json
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools" / "charts"))
import betim


def run(exe):
    names = ("facil", "medio", "dificil", "especialista", "insano")
    with tempfile.TemporaryDirectory(prefix="betim-maps-") as tmp:
        for level, name in enumerate(names):
            path = Path(tmp) / (name + ".json")
            path.write_text(json.dumps(betim.chart(level)), encoding="utf-8")
        subprocess.run([str(exe)], cwd=tmp, check=True, timeout=20)


if __name__ == "__main__":
    run(Path(sys.argv[1]).resolve())
