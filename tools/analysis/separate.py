"""Local, sample-aligned guitar extraction. No uploads or browser credentials."""
from __future__ import annotations

import argparse
import hashlib
from fractions import Fraction
from pathlib import Path

import numpy as np
import soundfile as sf
import torch
from demucs.apply import apply_model
from demucs.htdemucs import HTDemucs
from demucs.states import load_model
from scipy.signal import resample_poly
from math import gcd

RATE = 44100
NAME = "5c90dfd2-34c22ccb.th"
URL = "https://dl.fbaipublicfiles.com/demucs/hybrid_transformer/" + NAME
DIGEST = "34c22ccb381c6f9fdbf324f04e1e2fe21aaaf293f5ded163a162697ff9a02ddd"


def model():
    cache = Path(__file__).resolve().parent / "model-cache"
    if (cache / "checkpoints" / NAME).is_file():
        torch.hub.set_dir(str(cache))
    dest = Path(torch.hub.get_dir()) / "checkpoints" / NAME
    if not dest.exists():
        dest.parent.mkdir(parents=True, exist_ok=True)
        torch.hub.download_url_to_file(URL, str(dest), hash_prefix=DIGEST)
    with dest.open("rb") as fp:
        if hashlib.file_digest(fp, "sha256").hexdigest() != DIGEST:
            raise ValueError("Modelo inválido. Confira o cache do Demucs.")
    with torch.serialization.safe_globals([HTDemucs, Fraction]):
        state = torch.load(dest, map_location="cpu", weights_only=True)
    net = load_model(state).eval()
    assert net.samplerate == RATE and "guitar" in net.sources
    return net


def read_audio(path: Path):
    info = sf.info(path)
    if not 1 <= info.duration <= 900 or info.channels not in (1, 2):
        raise ValueError("Use áudio mono ou estéreo entre 1 e 900 segundos.")
    samples, rate = sf.read(path, dtype="float32", always_2d=True)
    if rate != RATE:
        factor = gcd(rate, RATE)
        samples = resample_poly(samples, RATE // factor, rate // factor, axis=0)
    if samples.shape[1] == 1:
        samples = np.repeat(samples, 2, axis=1)
    return np.ascontiguousarray(samples)


@torch.inference_mode()
def separate(net, source: Path, out: Path, device: str):
    """Limit host RAM on long tracks. Same gain and time origin for mix and stem."""
    out.mkdir(parents=True, exist_ok=True)
    audio = read_audio(source)
    index = net.sources.index("guitar")
    mono = audio.mean(axis=1)
    mu, sigma = float(mono.mean()), float(mono.std())
    if sigma < 1e-6:
        raise ValueError("Áudio silencioso")
    span, pad = 42 * RATE, 4 * RATE
    sf.write(out / "musica.flac", audio, RATE, subtype="PCM_24")
    part = out / "guitarra.tmp.flac"
    with sf.SoundFile(part, "w", RATE, channels=2, subtype="PCM_24") as sink:
        for start in range(0, len(audio), span):
            a, b = max(0, start-pad), min(len(audio), start+span+pad)
            data = torch.from_numpy(audio[a:b].T.copy())
            data.sub_(mu).div_(sigma)
            result = apply_model(net, data[None], shifts=0, split=True, overlap=0.25,
                                 device=device, progress=False)
            stem = result[0, index, :, start-a:start-a+span].T.numpy()
            sink.write(np.ascontiguousarray(stem * sigma + mu / len(net.sources)))
            del result, stem, data
            print(source.parent.name, device, min(start+span, len(audio))*100//len(audio), "%", flush=True)
    if sf.info(part).frames != len(audio):
        raise ValueError("Duração inconsistente")
    part.replace(out / "guitarra.flac")


def device_name():
    return "cuda" if torch.cuda.is_available() else "cpu"


def run(net, source, out):
    try:
        separate(net, source, out, device_name())
    except torch.cuda.OutOfMemoryError:
        print("Memória de vídeo insuficiente. Usando CPU.", flush=True)
        net.cpu()
        torch.cuda.empty_cache()
        separate(net, source, out, "cpu")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("input", type=Path, nargs="+")
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    network = model()
    for path in args.input:
        folder = args.out / path.parent.name
        if not (folder / "guitarra.flac").exists():
            run(network, path, folder)

