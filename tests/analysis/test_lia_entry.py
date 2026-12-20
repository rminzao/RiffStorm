"""Lia's backstage cue. In-memory checks only, no device or media files."""
from importlib.util import find_spec
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "analysis"))
MISSING = [name for name in ("numpy", "soundfile") if find_spec(name) is None]
if not MISSING:
    import numpy as np
    import lia_entry as cue


class Passage(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if MISSING:
            raise unittest.SkipTest("Passagem de Lia exige os módulos ausentes: " + ", ".join(MISSING))

    @staticmethod
    def tracks():
        rate, at = cue.RATE, cue.JOIN
        bass = np.zeros((6 * rate, 2), dtype="<i4")
        guitar, drums = np.zeros_like(bass), np.zeros_like(bass)
        for ms in (0, 500, 1500, 1750, 2000, 3500):
            i = ms * rate // 1000
            bass[i + 1:i + rate // 20] = 80000
        guitar[at + 1:at + rate // 24] = 50000
        guitar[at + rate // 24:5 * rate] = 140000
        drums[at + 1:at + 100] = 16000
        return [bass + guitar + drums, guitar, bass, drums]

    def test_half_open_intervals(self):
        report = cue.inspect_tail(*self.tracks())
        self.assertEqual(report["baixo"], [3351600, 3505950])
        self.assertEqual(report["mix"], [3505950, 3616200])
        self.assertEqual(report["quadros"], 264600)
        self.assertEqual(report["retorno_ms"] + report["sustentacao_ms"], 3880)

    def test_origin_and_all_five_maps(self):
        charts = [cue.betim.chart(i) for i in range(5)]
        cue.check_score(cue.betim.META, charts)
        with self.assertRaisesRegex(ValueError, "Metadados"):
            cue.check_score(dict(cue.betim.META, titulo="Outra"), charts)
        with self.assertRaisesRegex(ValueError, "cinco"):
            cue.check_score(cue.betim.META, charts[:-1])
        for i, name in enumerate(cue.LEVELS):
            with self.subTest(level=name), self.assertRaisesRegex(ValueError, name):
                changed = charts.copy()
                changed[i] = charts[i][:-1] + [[79500, 1, 379]]
                cue.check_score(cue.betim.META, changed)

    def test_header_and_unrelated_pcm(self):
        with patch.object(cue.sf, "SoundFile") as reader:
            handle = reader.return_value.__enter__.return_value
            header = dict(format="FLAC", channels=2, samplerate=44100, frames=3616200, subtype="PCM_24")
            for field, bad in (("format", "WAV"), ("channels", 1), ("samplerate", 48000),
                               ("frames", 3616199), ("subtype", "PCM_16")):
                handle.configure_mock(**{**header, field: bad})
                with self.subTest(field=field), self.assertRaisesRegex(ValueError, "estéreo"):
                    cue.read_tail("baixo", "fake")
            handle.read.assert_not_called()
            handle.configure_mock(**header)
            handle.read.side_effect = lambda n, dtype: np.zeros((n, 2), dtype=dtype)
            with self.assertRaisesRegex(ValueError, "referência"):
                cue.read_tail("baixo", "fake")

    def test_both_silent_beats(self):
        for start in (cue.RATE, 3 * cue.RATE):
            for i in (start, start + cue.RATE // 2 - 1):
                tracks = self.tracks()
                tracks[1][i, 0] = 1
                tracks[3][i, 0] = -1  # Silent in the mix alone.
                with self.subTest(frame=i), self.assertRaisesRegex(ValueError, "terceiro"):
                    cue.inspect_tail(*tracks)

    def test_wrong_mix_or_bad_join(self):
        tracks = self.tracks()
        tracks[0][-2, 1] += 1
        with self.assertRaisesRegex(ValueError, "soma"):
            cue.inspect_tail(*tracks)
        for i in (0, cue.JOIN, -1):
            tracks = self.tracks()
            tracks[0][i, 1] = tracks[2][i, 1] = 16000
            with self.subTest(frame=i), self.assertRaisesRegex(ValueError, "junção"):
                cue.inspect_tail(*tracks)

    def test_lost_parts(self):
        for role, start, end, reason in (
            (2, 0, cue.RATE // 10, "Baixo"),
            (2, cue.JOIN, cue.JOIN + cue.RATE // 10, "Baixo"),
            (1, cue.JOIN + cue.RATE // 24, cue.JOIN + cue.RATE // 10, "guitarra"),
            (1, 4 * cue.RATE, 6 * cue.RATE, "cauda"),
        ):
            tracks = self.tracks()
            tracks[role][start:end] = 0
            tracks[0] = sum(tracks[1:])
            with self.subTest(reason=reason), self.assertRaisesRegex(ValueError, reason):
                cue.inspect_tail(*tracks)


if __name__ == "__main__":
    unittest.main()
