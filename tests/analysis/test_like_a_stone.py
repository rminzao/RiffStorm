"""Standard-library regression tests for the hand-timed Like a Stone maps."""

from collections import Counter
from itertools import groupby
import json
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "charts"))
import like_a_stone as stone


def read(level):
    return json.loads((stone.CHARTS / (level + ".json")).read_text(encoding="utf8"))


class LikeAStone(unittest.TestCase):
    def test_timing_levels_and_collisions(self):
        meta = read("faixa")
        self.assertEqual(meta["solos"], [[177023, 212707]])
        previous = set()
        for i, name in enumerate(stone.LEVELS):
            with self.subTest(level=name):
                notes = read(name)
                self.assertEqual(len(notes), (151, 217, 304, 416, 427)[i])
                self.assertEqual(stone.revise(notes, i), notes)
                width = (3, 4, 5, 5, 5)[i]
                self.assertEqual(set(range(width)), {lane for t, lane, d in notes})
                stamps = Counter(t for t, lane, d in notes)
                self.assertEqual(len(stamps), (151, 217, 269, 297, 308)[i])
                self.assertEqual(min(stamps), 3542)
                self.assertTrue(previous < stamps.keys())
                previous = set(stamps)
                available = [0] * width
                last, shape = -90, []
                for t, group in groupby(notes, key=lambda n: n[0]):
                    self.assertGreaterEqual(t-last, 90)
                    lanes = []
                    for _, lane, hold in group:
                        self.assertGreaterEqual(t, available[lane])
                        self.assertGreaterEqual(hold, 0)
                        self.assertLess(t+hold, meta["duracao_ms"])
                        available[lane] = t + hold + 85
                        lanes.append(lane)
                    maximum = 1 if 177023 <= t < 212707 else (1, 1, 2, 3, 3)[i]
                    self.assertLessEqual(len(lanes), maximum)
                    if len(shape) == len(lanes) == 1 and t-last < 310:
                        self.assertLessEqual(abs(lanes[0]-shape[0]), 2)
                    last, shape = t, lanes

    def test_rising_bend_and_manual_hold(self):
        for name in stone.LEVELS:
            notes = read(name)
            rise = [(t, lane, hold) for t, lane, hold in notes if 183693 <= t <= 184904]
            self.assertEqual(rise[0][0], 183693)
            lanes = [lane for t, lane, hold in rise]
            self.assertEqual(lanes, sorted(lanes))
            if name in ("especialista", "insano"):
                self.assertEqual(rise[-1], (184904, 4, 2570))
                self.assertEqual(set(lanes), set(range(5)))
                expected = [183693, 183952, 184181, 184471, 184730, 184904]
                if name == "insano":
                    expected.insert(3, 184366)
                self.assertEqual([t for t, lane, hold in rise], expected)

    def test_two_verses_keep_the_same_fingers(self):
        self.assertEqual(len(stone.STARTS), 11)
        for name in stone.LEVELS:
            notes = read(name)
            # Leave out the optional pickup and the different endings before choruses.
            hooks = [tuple(lane for t, lane, d in notes if a <= t < a+8000 and t != 52416)
                     for a in stone.STARTS]
            self.assertEqual(len(set(hooks)), 1)
            self.assertEqual(len(hooks[0]), 6 if name == "facil" else 8)
            self.assertEqual(hooks[0][-2], hooks[0][-1])


if __name__ == "__main__":
    unittest.main()
