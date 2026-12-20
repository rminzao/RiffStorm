"""Worker launched by the editor. The manifest is published last."""
import argparse
import json
import os
from pathlib import Path
import traceback

from separate import model, run
from chart import generate


def main(source, destination):
    if not destination.is_dir() or any(destination.iterdir()):
        raise FileExistsError("A pasta temporária deve estar vazia.")
    artist, sep, title = source.stem.partition(" - ")
    if not sep:
        artist, title = "Minha coleção", source.stem
    try:
        run(model(), source, destination)
        generate(destination / "guitarra.flac", destination)
        manifest = {"titulo": title, "artista": artist, "audio": "musica.flac",
                    "analise": "htdemucs_6s"}
        tmp = destination / "faixa.tmp"
        tmp.write_text(json.dumps(manifest, ensure_ascii=False), encoding="utf8")
        os.replace(tmp, destination / "faixa.json")
    except Exception:
        (destination/"erro.log").write_text(traceback.format_exc(), encoding="utf8")
        raise


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    main(args.source.resolve(strict=True), args.destination.resolve(strict=True))

