"""Check the approved concert cuts without generating audio or accessing a profile."""
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "charts"))
import betim


def run(exe):
    with tempfile.TemporaryDirectory(prefix="riff-contract-") as tmp:
        songs = Path(tmp)
        first, second = songs / "Asfalto", songs / "Betim"
        first.mkdir()
        second.mkdir()
        for src in (ROOT / "assets" / "Asfalto").glob("*.json"):
            shutil.copyfile(src, first / src.name)
        (second / "faixa.json").write_text(json.dumps(betim.META), encoding="utf-8")
        for level, name in enumerate(("facil", "medio", "dificil", "especialista", "insano")):
            (second / (name + ".json")).write_text(json.dumps(betim.chart(level)), encoding="utf-8")
        subprocess.run([str(exe), str(songs)], cwd=songs, timeout=25, check=True)


if __name__ == "__main__":
    run(Path(sys.argv[1]).resolve())
