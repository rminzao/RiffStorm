"""Verify the two upper Asfalto charts against the original guitar score."""
from collections import Counter
from itertools import groupby
import json
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "charts"))
from asfalto_lead import FOLDER, build
from mapas import asfalto


def read(name):
    return json.loads((FOLDER / (name + ".json")).read_text(encoding="utf8"))


def guitar_attacks():
    # Independent transcription of the rhythm and lead slots in asfalto.py.
    times = set()
    for bar in range(41):
        if bar == 40:
            slots = [0]
        elif bar < 4:
            slots = [0, 2, 3, 4, 6, 7]
        elif bar < 12:
            slots = [0, 1, 2, 3, 5, 6, 7]
        elif 20 <= bar < 24:
            slots = [0, 2, 4, 6]
        elif 24 <= bar < 32:
            slots = range(8)
        else:
            slots = [0, 3, 4, 6]
        times.update(round((16 + 8*bar + j)*60000/288) for j in slots)
    return times


class AsfaltoLead(unittest.TestCase):
    def test_all_and_only_guitar_attacks(self):
        expected = guitar_attacks()
        self.assertEqual(len(expected), 225)
        rebuilt = build()
        for name in ("especialista", "insano"):
            rows = read(name)
            self.assertEqual(rows, rebuilt[name])
            self.assertEqual({t for t, lane, hold in rows}, expected)
            self.assertEqual({lane for t, lane, hold in rows}, set(range(5)))
            available = [0]*5
            last, shape = -90, []
            for t, group in groupby(rows, key=lambda row: row[0]):
                self.assertGreaterEqual(t-last, 90)
                keys = []
                for _, lane, hold in group:
                    self.assertGreaterEqual(t, available[lane])
                    self.assertGreaterEqual(hold, 0)
                    self.assertLess(t+hold, 73333)
                    available[lane] = t + hold + 85
                    keys.append(lane)
                self.assertLessEqual(len(keys), 3)
                if len(keys) == len(shape) == 1 and t-last < 310:
                    self.assertLessEqual(abs(keys[0]-shape[0]), 2)
                last, shape = t, keys

    def test_reverse_solo_and_support(self):
        solos = []
        for level, name in enumerate(("especialista", "insano"), start=3):
            notes = read(name)
            solo = [row for row in notes if 43333 <= row[0] < 56667]
            self.assertEqual(len(solo), 64)
            self.assertEqual(len({row[0] for row in solo}), 64)
            solos.append(solo)
            fingers = [lane for t, lane, hold in solo]
            for step in range(0, 32, 8):
                self.assertEqual(fingers[step:step+8], fingers[step+32:step+40][::-1])
            original = {(t, lane) for t, lane, hold in asfalto(level)}
            self.assertTrue(all((t, lane) in original for t, lane, hold in notes
                                if t < 43333 or t >= 56667))
            for t, lane, hold in solo[::8]:
                self.assertIn((t, lane), original)
        self.assertEqual(solos[0], solos[1])

    def test_difficulty_progression(self):
        names = ("facil", "medio", "dificil", "especialista", "insano")
        self.assertEqual([len(read(name)) for name in names], [85, 153, 212, 279, 353])
        for name, expected in (("especialista", 49), ("insano", 105)):
            groups = Counter(row[0] for row in read(name))
            self.assertEqual(sum(n > 1 for n in groups.values()), expected)


if __name__ == "__main__":
    unittest.main()
