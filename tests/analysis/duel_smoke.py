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


def run(src, root, song, visit=False, stem=False, bass=None):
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
        meta = dict(betim.META, audio="silencio.wav")
        (dest / "faixa.json").write_text(json.dumps(meta), encoding="utf8")
        with wave.open(str(dest / "silencio.wav"), "wb") as wav:
            wav.setparams((1, 2, 44100, 0, "NONE", ""))
            wav.writeframes(bytes(82 * 44100 * 2))
        if stem:
            shutil.copy2(dest / "silencio.wav", dest / "guitarra.wav")
    if visit:
        shutil.copytree(src / "Musicas" / "Asfalto", root / "Musicas" / "Asfalto")
    if bass:
        if not visit or not song:
            raise ValueError("O baixo requer a visita e a faixa completa de Betim.")
        production = root / "Producao" / "Betim"
        production.mkdir(parents=True)
        shutil.copy2(bass, production / "baixo.flac")
    flag = "--teste-visita" if visit else "--teste-duelo"
    result = subprocess.run([str(root / "RiffStorm.exe"), flag], cwd=root, timeout=80)
    for file in ("erro-teste.txt", "teste-jogo.txt"):
        if (root / file).exists():
            print((root / file).read_text(encoding="utf8"))
    result.check_returncode()
    expected = "Visita OK" if visit else "Duelo OK"
    if not (root / "teste-jogo.txt").read_text(encoding="utf8").strip().endswith(expected):
        raise RuntimeError("Teste incompleto")
    names = ("duelo-lista", "duelo-intro", "duelo-pausa", "duelo-defesa", "duelo-aviso",
                 "duelo-espelho", "duelo-inversao", "duelo-escolha", "duelo-final", "duelo-derrota", "duelo-eliminacao",
                 "duelo-selecao-extra", "duelo-previa-extra", "duelo-palhetada", "duelo-extra-acerto",
                 "duelo-extra-erro", "duelo-roubo-ultima", "duelo-roubo-escolha", "duelo-roubo-aviso",
                 "duelo-roubo-reembolso", "duelo-roubo-impacto", "duelo-corte-oferta",
                 "duelo-corte-pendente", "duelo-corte-reserva", "duelo-corte-primeira", "duelo-corte-falha",
                 "duelo-corte-sucesso", "duelo-corte-bloqueio", "duelo-improviso-dica",
                 "duelo-improviso-escolha", "duelo-improviso-corte", "duelo-improviso-armado",
                 "duelo-improviso-interrompido", "duelo-improviso-frase",
                 "duelo-improviso-seis", "duelo-improviso-dez",
                 "duelo-escudo-duplo", "duelo-escudo-simples", "duelo-sem-bloqueio",
                 "duelo-apos-dupla",
                 "duelo-riff-voce", "duelo-riff-jo", "duelo-riff-resposta",
                 "duelo-riff-tres", "duelo-riff-atingida", "duelo-riff-perdida", "duelo-tremor-perdido")
    if visit:
        names = tuple("visita-" + label for label in ("capitulo", "perua", "caixa", "camarim",
                      "contagem", "estatico", "quatro", "acorde-parcial", "acorde-completo",
                      "lia", "lia-estatico", "vitoria", "horario", "nina", "abertura", "acerto",
                      "bancada", "sinuca", "contrato", "aceite", "pedal", "custo-cabo", "conector", "acerto-pecas",
                      "recusa", "garagem", "coxia", "fita", "estrada", "viagem", "festival",
                      "passagem", "lia-pedal", "conflito", "montagem",
                      "revisao-lia", "favor", "baixo", "sete", "risco", "empate", "bilheteria", "portaria",
                      "programa", "bh", "intervalo", "saideira", "repetir", "comissao", "cache",
                      "sabara", "sabara-lia", "dario", "dispensar", "ouvir-dario", "encontro", "entrada", "rever", "quitar",
                      "emprestar", "guardar", "revisar-cabo", "procurar-cabo", "fita-vermelha",
                      "versoes", "versao-solo", "curta", "tomada", "tomada-falha", "solo", "solo-fim",
                      "sem-fita", "etiqueta", "separada", "substituir", "integral"))
        if bass:
            names += ("visita-ouvir-lia", "visita-baixo-lia", "visita-tres-lia", "visita-quatro-lia",
                      "visita-baixo-estatico")
    elif song or stem:
        names += tuple("duelo-corda-" + label for label in
                       ("selecao", "aviso", "quebrada", "erro", "reparada", "automatica"))
    for name in names:
        if (root / (name + ".bmp")).stat().st_size < 1600 * 900 * 3:
            raise RuntimeError("Captura incompleta " + name)
    if (root / "perfil.json").exists() or (root / "Perfil").exists():
        raise RuntimeError("O ensaio criou um perfil")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("src", type=Path)
    parser.add_argument("--keep", type=Path)
    parser.add_argument("--song", type=Path)
    parser.add_argument("--bass", type=Path)
    parser.add_argument("--visit", action="store_true")
    parser.add_argument("--stem", action="store_true")
    args = parser.parse_args()
    if args.keep:
        args.keep.mkdir(exist_ok=False)
        run(args.src.resolve(), args.keep.resolve(), args.song, args.visit, args.stem, args.bass)
    else:
        with tempfile.TemporaryDirectory(prefix="riff-duel-") as tmp:
            run(args.src.resolve(), Path(tmp), args.song, args.visit, args.stem, args.bass)
