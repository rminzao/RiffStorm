"""Run with the local music directory. Reads the stems only, no model or regeneration."""

import argparse
from pathlib import Path

import numpy as np
import soundfile as sf

from test_charts import LEVELS, TRACKS, read
from chart import stable_harmony, lead_pitch


def verify_detector():
    # An octave harmonic alone must not trigger a chord. Two stable notes can.
    frames = np.zeros((12, 241))
    frames[:, 22], frames[:, 44] = 1., .8
    if stable_harmony(frames)[1] is not None:
        raise ValueError("O detector confundiu um harmônico com acorde.")
    frames[:6, 33] = .95
    if stable_harmony(frames)[1] is not None:
        raise ValueError("Um ruído curto virou acorde.")
    frames[6:, 33] = .90
    if stable_harmony(frames)[0] < .8:
        raise ValueError("Segunda voz estável ausente.")
    frames[:, 99] = .95
    if not 83 < lead_pitch(frames, 65) < 85:
        raise ValueError("A guitarra aguda perdeu prioridade.")


def verify_audio(source, song):
    folder = source / song
    backing = sf.info(folder / "musica.flac")
    notes = {level: read(song, level) for level in LEVELS}
    with sf.SoundFile(folder / "guitarra.flac") as isolated:
        if (backing.frames != len(isolated) or backing.samplerate != isolated.samplerate
                or isolated.samplerate != 44100):
            raise ValueError(f"{song} tem faixas incompatíveis.")
        duration = round(1000 * backing.duration)
        if abs(duration - TRACKS[song][1]) > 30:
            raise ValueError(f"{song} tem outra duração.")
        minimum = 1.
        for level, rows in notes.items():
            if max(t+d for t, lane, d in rows) >= duration:
                raise ValueError(f"{song} {level} tem sustain após o fim da música.")
        # Every note must have a signal in the first 120 ms of the isolated guitar.
        # This catches timings over silence. It cannot certify pitch or separation.
        for stamp in sorted({t for rows in notes.values() for t, lane, d in rows}):
            isolated.seek(round(stamp * isolated.samplerate / 1000))
            window = isolated.read(round(.12 * isolated.samplerate), dtype="float32")
            rms = float(np.sqrt(np.mean(window**2)))
            if not np.isfinite(rms) or rms < .003:
                raise ValueError(f"{song} sem sinal de guitarra aos {stamp} ms.")
            minimum = min(minimum, rms)
        print(f"{song} OK, {duration} ms, RMS mínimo {minimum:.5f}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    args = parser.parse_args()
    verify_detector()
    for track in TRACKS:
        verify_audio(args.source, track)
