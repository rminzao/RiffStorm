"""Check the original Betim recording for Lia's optional backstage memory.

Read-only. Production tracks and the library may live in different directories.
Times are source frames per channel, with an exclusive end. No clip is produced.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys

import numpy as np
import soundfile as sf

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "charts"))
import betim


RATE = 44100
BEGIN = 76 * RATE
RETURN = 79 * RATE + RATE // 2
END = 82 * RATE
JOIN = RETURN - BEGIN
LEVELS = ("facil", "medio", "dificil", "especialista", "insano")
# Authorized two-round render, signed PCM24 as little-endian int32, L/R interleaved.
# This identifies each role even when swapped stems still sum to the same mix.
# Re-encoding losslessly or changing FLAC tags preserves the sample identity.
REFERENCE = {
    "mix": "b1cccdb3c766b1a0036accc14c036bed1f32b7f7b92cf58791403a0b3fccae16",
    "guitarra": "c653126c0e038de4fa26d932c31bd7b73280d585f0d73b6fe47aaf4930cb6a4b",
    "baixo": "b10c4e6844e54efa5cda19ede0c23ba1b547af7659c0c1357e42f108d049f4cf",
    "bateria": "c60056d5c40b9c9daf2a9ec01642e01a142f16f5fca175bb46740aea9363d7c0",
}


def check_score(meta, charts):
    if not isinstance(meta, dict) or any(meta.get(k) != v for k, v in betim.META.items()):
        raise ValueError("Metadados incompatíveis com o ensaio de Betim.")
    if len(charts) != len(LEVELS):
        raise ValueError("Informe os cinco mapas de Betim.")
    for level, notes in enumerate(charts):
        if not isinstance(notes, list) or not all(
            isinstance(n, list) and len(n) in (3, 4) and all(type(x) is int for x in n)
            for n in notes
        ):
            raise ValueError("Formato de nota inválido em " + LEVELS[level])
        # Edits before this scene need not match the reference performance.
        tail = [n for n in notes if n[0] >= 76000 or n[0] + n[2] > 76000]
        expected = [n for n in betim.chart(level) if n[0] >= 76000]
        if tail != expected or tail[-1] != [79500, 1, 380]:
            raise ValueError("Confira os dois compassos finais e o retorno em " + LEVELS[level])


def read_tail(role, path):
    with sf.SoundFile(path) as f:
        if (f.format, f.subtype, f.channels, f.samplerate, f.frames) != (
                "FLAC", "PCM_24", 2, RATE, END):
            raise ValueError(f"{role} precisa ser FLAC estéreo PCM24 a 44.100 Hz com 82 s.")
        digest = sha256()
        # Stream the 76 s prefix, retaining only the six seconds used by the scene.
        for _ in range(BEGIN // RATE):
            digest.update(np.asarray(f.read(RATE, dtype="int32") >> 8, dtype="<i4"))
        tail = np.asarray(f.read(END - BEGIN, dtype="int32") >> 8, dtype="<i4")
        digest.update(tail)
        if digest.hexdigest() != REFERENCE[role]:
            raise ValueError(f"A pista {role} diverge da gravação de referência de Betim.")
        return tail


def rms(samples):
    return float(np.sqrt(np.mean(np.square(samples, dtype=np.float64)))) / (1 << 23)


def inspect_tail(mix, guitarra, baixo, bateria):
    """Validate decoded signed PCM24 arrays in the original 76–82 s interval."""
    for role, pcm in (("mix", mix), ("guitarra", guitarra), ("baixo", baixo), ("bateria", bateria)):
        if pcm.shape != (END - BEGIN, 2) or pcm.dtype != np.dtype("<i4"):
            raise ValueError("Recorte inválido em " + role)
        for beat in (RATE, 3 * RATE):
            if np.any(pcm[beat:beat + RATE // 2]):
                raise ValueError("Vazamento no terceiro tempo em " + role)
    if not np.array_equal(mix, guitarra + baixo + bateria):
        raise ValueError("A soma das pistas diverge da mixagem.")
    # First and last frames at rest. A switch below -60 dBFS guards against
    # an abrupt discontinuity between the silent bass and the full downstroke.
    if np.any(baixo[0]) or np.any(mix[-1]) or np.max(np.abs(mix[JOIN] - baixo[JOIN - 1])) > 8388:
        raise ValueError("Salto na junção ou nas extremidades da passagem.")
    for ms in (0, 500, 1500, 1750, 2000, 3500):
        at = RATE * ms // 1000
        if rms(baixo[at:at + RATE // 20]) < .003:
            raise ValueError(f"Baixo ausente em {76000 + ms} ms.")
    early = rms(guitarra[JOIN:JOIN + round(.012 * RATE)])
    body = rms(guitarra[JOIN + round(.048 * RATE):JOIN + round(.096 * RATE)])
    if early < .003 or body < 1.42 * early:
        raise ValueError("A guitarra não cresce no quarto tempo.")
    if rms(mix[4 * RATE:5 * RATE]) < .003:
        raise ValueError("A cauda do último acorde está ausente.")
    return {
        "baixo": [BEGIN, RETURN], "mix": [RETURN, END],
        "quadros": END - BEGIN, "hz": RATE, "retorno_ms": 3500,
        "sustentacao_ms": 380, "aumento_guitarra_db": round(20 * np.log10(body / early), 2),
    }


def verify(*, faixa, mapas, mix, guitarra, baixo, bateria):
    def load(path):
        return json.loads(Path(path).read_text(encoding="utf8"))

    check_score(load(faixa), [load(p) for p in mapas])
    return inspect_tail(read_tail("mix", mix), read_tail("guitarra", guitarra),
                        read_tail("baixo", baixo), read_tail("bateria", bateria))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--faixa", type=Path, required=True)
    parser.add_argument("--mapas", type=Path, nargs=5, metavar=LEVELS, required=True)
    for role in REFERENCE:
        parser.add_argument("--" + role, type=Path, required=True)
    try:
        result = verify(**vars(parser.parse_args()))
    except (OSError, ValueError, sf.SoundFileError) as error:
        parser.error(str(error))
    print(json.dumps(result, ensure_ascii=False))


if __name__ == "__main__":
    main()
