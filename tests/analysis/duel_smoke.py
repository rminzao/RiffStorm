"""Exercise SDL in a fresh game folder; never pass an installed profile to the test."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import wave

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools" / "charts"))
import betim


def run(src, root, song):
    for name in ("RiffStorm.exe", "SDL2.dll"):
        shutil.copy2(src / name, root / name)
    shutil.copytree(src / "Arte", root / "Arte")
    dest = root / "Musicas" / "Betim"
    dest.mkdir(parents=True)
    if song:
        for name in ("musica.flac", "guitarra.flac", "faixa.json", "facil.json", "medio.json",
                     "dificil.json", "especialista.json", "insano.json"):
            shutil.copy2(song / name, dest / name)
    else:
        for level, name in enumerate(("facil", "medio", "dificil", "especialista", "insano")):
            (dest / (name + ".json")).write_text(json.dumps(betim.chart(level)), encoding="utf8")
        meta = dict(titulo="Deixa o três vazio", artista="RiffStorm", audio="silencio.wav", bpm=120)
        (dest / "faixa.json").write_text(json.dumps(meta), encoding="utf8")
        with wave.open(str(dest / "silencio.wav"), "wb") as wav:
            wav.setparams((1, 2, 44100, 0, "NONE", ""))
            wav.writeframes(bytes(82 * 44100 * 2))
    result = subprocess.run([str(root / "RiffStorm.exe"), "--teste-duelo"], cwd=root, timeout=65)
    for file in ("erro-teste.txt", "teste-jogo.txt"):
        if (root / file).exists():
            print((root / file).read_text(encoding="utf8"))
    result.check_returncode()
    if not (root / "teste-jogo.txt").read_text(encoding="utf8").endswith("Duelo OK\n"):
        raise RuntimeError("Teste incompleto")
    for name in ("duelo-lista", "duelo-intro", "duelo-pausa", "duelo-defesa", "duelo-aviso",
                 "duelo-espelho", "duelo-inversao", "duelo-escolha", "duelo-final", "duelo-derrota"):
        if (root / (name + ".bmp")).stat().st_size < 1600 * 900 * 3:
            raise RuntimeError("Captura incompleta " + name)
    if (root / "perfil.json").exists() or (root / "Perfil").exists():
        raise RuntimeError("O ensaio criou um perfil")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("src", type=Path)
    parser.add_argument("--keep", type=Path)
    parser.add_argument("--song", type=Path)
    args = parser.parse_args()
    if args.keep:
        args.keep.mkdir(exist_ok=False)
        run(args.src.resolve(), args.keep.resolve(), args.song)
    else:
        with tempfile.TemporaryDirectory(prefix="riff-duel-") as tmp:
            run(args.src.resolve(), Path(tmp), args.song)
