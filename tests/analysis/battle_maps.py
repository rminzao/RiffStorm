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
        if exe.stem == "battle_chart_test":
            # Exercise strict loading without ever rewriting a library map.
            bad = Path(tmp) / "incomplete"
            bad.mkdir()
            (bad / "especialista.json").write_text(json.dumps(betim.chart(3)), encoding="utf8")
            (bad / "facil.json").write_text("[[1000,0,0],[1200,1,0,2]]", encoding="utf8")
            (bad / "medio.json").write_text("[[1000.5,0,0]]", encoding="utf8")
        subprocess.run([str(exe)], cwd=tmp, check=True, timeout=20)


if __name__ == "__main__":
    run(Path(sys.argv[1]).resolve())
