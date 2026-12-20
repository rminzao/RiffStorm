"""Fast regression checks for the arrangements. No audio, NumPy or model required."""

from itertools import groupby
import json
from pathlib import Path
import sys
from types import SimpleNamespace
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "analysis"))
from fingering import chord_for, lanes_for

LEVELS = ("facil", "medio", "dificil", "especialista", "insano")
WIDTHS = (3, 4, 5, 5, 5)
GAPS = (555, 345, 213, 148, 100)
TRACKS = {
    "Sunshine": (399, 250019, [[117500, 169500]]),
    "NovemberRain": (48465, 536089, [[253400, 285000], [301800, 339800], [410650, 518500]]),
}


def read(song, name):
    path = ROOT / "charts" / song / (name + ".json")
    return json.loads(path.read_text(encoding="utf8"))


def attack(t, pitch, solo=False):
    return SimpleNamespace(ms=t, pitch=pitch, lead=solo, solo=solo, fret=None,
                           strength=5., chord=.91, partner=pitch+7)


class Fingering(unittest.TestCase):
    def test_repick_on_same_button(self):
        phrase = [attack(117*i, p) for i, p in enumerate([50, 62, 62, 62.3, 62.1, 72])]
        for width in (3, 4, 5):
            lanes = lanes_for(phrase, range(len(phrase)), width)
            self.assertEqual(len(set(lanes[1:-1])), 1)
            self.assertLess(lanes[0], lanes[1])
            self.assertLess(lanes[-2], lanes[-1])
            self.assertTrue(all(abs(a-b) <= 2 for a, b in zip(lanes, lanes[1:])))

    def test_no_chord_without_evidence_and_room(self):
        event = attack(1000, 60)
        self.assertEqual(chord_for(event, 4, 3, 400, 400, 900), (1, 3))
        self.assertEqual(chord_for(event, 4, 3, 400, 150, 900), (3,))
        self.assertEqual(chord_for(event, 1, 3, 400, 400, 900), (3,))
        event.solo = True
        self.assertEqual(chord_for(event, 4, 3, 400, 400, 900), (3,))
        event.solo = False
        event.partner = None
        self.assertEqual(chord_for(event, 4, 3, 400, 400, 900), (3,))


class Arrangements(unittest.TestCase):
    def test_levels_and_solo_windows(self):
        for song, (first, duration, solos) in TRACKS.items():
            self.assertEqual(read(song, "faixa")["solos"], solos)
            previous = set()
            previous_size = 0
            for level, width, gap in zip(LEVELS, WIDTHS, GAPS):
                with self.subTest(song=song, level=level):
                    notes = read(song, level)
                    self.assertGreater(len(notes), previous_size)
                    self.assertEqual(notes[0][0], first)
                    self.assertEqual({lane for t, lane, d in notes}, set(range(width)))
                    stamps = {t for t, lane, d in notes}
                    self.assertTrue(previous < stamps)
                    previous, previous_size = stamps, len(notes)

                    available = [0] * width
                    last, shape = -gap, []
                    for t, group in groupby(notes, key=lambda n: n[0]):
                        self.assertGreaterEqual(t-last, gap)
                        solo = any(a <= t < b for a, b in solos)
                        lanes = []
                        for _, lane, hold in group:
                            self.assertGreaterEqual(hold, 0)
                            self.assertGreaterEqual(t, available[lane])
                            self.assertLess(t+hold, duration)
                            available[lane] = t + hold + 85
                            lanes.append(lane)
                        self.assertLessEqual(len(lanes), 1 if solo or width < 5 else 2)
                        if len(shape) == len(lanes) == 1 and t-last < 310:
                            self.assertLessEqual(abs(lanes[0]-shape[0]), 2)
                        last, shape = t, lanes

                    for a, b in solos:
                        self.assertGreater(sum(a <= t < b for t in stamps), 10)

    def test_sunshine_repeats_and_sustained_lead(self):
        hook = [4, 4, 3, 4, 3, 2, 1, 0, 1, 0]
        for level in LEVELS:
            chart = read("Sunshine", level)
            repeated = [lane for t, lane, d in chart if 146856 <= t <= 147485]
            self.assertEqual(len(set(repeated)), 1)
            if level in ("especialista", "insano"):
                self.assertGreaterEqual(len(repeated), 2)
                for start in (399, 4639, 33758, 67067, 170882, 208446):
                    opening = [lane for t, lane, d in chart if start-110 <= t < start+3950]
                    self.assertEqual(opening[:len(hook)], hook)

    def test_november_rain_tail_is_sustained(self):
        for level in LEVELS:
            tail = [(t, d) for t, lane, d in read("NovemberRain", level) if t >= 508025]
            self.assertEqual(len(tail), 3)
            self.assertTrue(all(d >= 2000 for t, d in tail))


if __name__ == "__main__":
    unittest.main()
