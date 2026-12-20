"""Regression checks for the versioned arrangements. No local audio required."""
from itertools import groupby
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "charts"))



def read(song, name):
    path = ROOT / "charts" / song.TRACK / (name + ".json")
    return json.loads(path.read_text(encoding="utf8"))


class ChartChecks:
    """Mix with unittest.TestCase and set song, counts and duration."""

    def read(self, name):
        return read(self.song, name)

    def test_levels(self):
        previous = set()
        song = self.song
        for i, name in enumerate(song.LEVELS):
            with self.subTest(level=name):
                rows = self.read(name)
                width = (3, 4, 5, 5, 5)[i]
                self.assertEqual(len(rows), self.counts[i])
                self.assertEqual(song.revise(rows, i), rows)
                self.assertEqual({row[1] for row in rows}, set(range(width)))
                stamps = {row[0] for row in rows}
                self.assertTrue(previous < stamps)
                previous = stamps
                last, shape = -90, []
                ends = [0] * width
                for t, notes in groupby(rows, key=lambda row: row[0]):
                    self.assertGreaterEqual(t-last, 90)
                    lanes = []
                    for _, lane, duration, *kind in notes:
                        self.assertIn(kind, ([], [1], [2]))
                        self.assertGreaterEqual(duration, 0)
                        self.assertGreaterEqual(t, ends[lane])
                        self.assertLess(t+duration, self.duration)
                        ends[lane] = t + duration + 85
                        lanes.append(lane)
                    self.assertLessEqual(len(lanes), (1, 1, 2, 3, 3)[i])
                    if len(shape) == len(lanes) == 1 and t-last < 310:
                        self.assertLessEqual(abs(lanes[0]-shape[0]), 2)
                    last, shape = t, lanes
