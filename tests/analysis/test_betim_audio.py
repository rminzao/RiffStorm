"""Short synthesis checks only. Keep FLACs in memory and never open an audio device."""
from importlib.util import find_spec
from io import BytesIO
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "charts"))
import betim
MISSING = [name for name in ("numpy", "scipy", "soundfile") if find_spec(name) is None]
if not MISSING:
    import numpy as np
    import soundfile as sf
    import betim_audio as music


class Instrumental(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if MISSING:
            raise unittest.SkipTest("Síntese de Betim exige os módulos ausentes: " + ", ".join(MISSING))

    def test_event_union_and_metadata(self):
        expected = {n[0] for level in range(5) for n in betim.chart(level)}
        actual = [i*betim.BAR+note.ms for i, bar in enumerate(music.score()) for note in bar]
        self.assertEqual(actual, sorted(expected))
        self.assertEqual(len(actual), 172)
        self.assertEqual(music.META["audio"], "musica.flac")
        self.assertEqual(music.META["bpm"], betim.BPM)
        self.assertEqual(music.FRAMES, 3616200)
        self.assertEqual(music.META["duracao_ms"]*music.RATE//1000, music.FRAMES)

    def test_pick_and_silence_are_repeatable(self):
        bar = music.render_bar(8)
        self.assertTrue(np.array_equal(bar, music.render_bar(8)))
        self.assertEqual(bar.shape, (3, 88200, 2))
        self.assertFalse(np.any(bar[:, 44100:66150]))
        for event in music.score()[8]:
            i = event.ms * music.RATE // 1000
            self.assertGreater(music._rms(bar[0, i:i+4000]), .03)

    def test_stereo_question_and_answer(self):
        for index, side in ((17, 0), (19, 1), (33, 1), (35, 0)):
            guitar = music.render_bar(index)[0]
            self.assertGreater(music._rms(guitar[:, side]), 1.25*music._rms(guitar[:, 1-side]))

    def test_exact_flac_sum_and_tail(self):
        end = music.render_bar(39)
        self.assertTrue(np.any(end[0, 88200:]))
        self.assertFalse(np.any(end[:, -1, :]))
        stems = music.quantize(end)
        mix = stems.sum(axis=0, dtype=np.int32)

        def round_trip(track):
            memory = BytesIO()
            music.write_flac(memory, track)
            memory.seek(0)
            with sf.SoundFile(memory) as file:
                self.assertEqual((file.samplerate, file.channels, file.subtype),
                                 (44100, 2, "PCM_24"))
                return file.read(dtype="int32") >> 8

        recovered = round_trip(mix)
        self.assertTrue(np.array_equal(recovered, mix))
        self.assertTrue(np.array_equal(sum(round_trip(stem) for stem in stems), recovered))
        self.assertLess(np.abs(recovered).max(), 2**23-1)


if __name__ == "__main__":
    unittest.main()
