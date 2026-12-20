"""Regression checks for reviewed chart phrases. No audio or pitch inference."""

from itertools import groupby, pairwise
import json
from pathlib import Path
import unittest


CHARTS = Path(__file__).resolve().parents[2] / "charts"
LEVELS = ("facil", "medio", "dificil", "especialista", "insano")


def read(song, level):
    return json.loads((CHARTS / song / f"{level}.json").read_text(encoding="utf8"))


class SoloPhrases(unittest.TestCase):
    def test_sunshine_turn_returns_to_its_anchor(self):
        # The 105 ms descent is a control for the disputed pick later on.
        # Expert omits the upper turn. Neither fingering needs a fixed lane.
        for level in ("especialista", "insano"):
            with self.subTest(level=level):
                lane = {row[0]: row[1] for row in read("Sunshine", level)}
                self.assertTrue({125699, 125919} <= lane.keys(), "Missing turn anchor")
                self.assertEqual(lane[125699], lane[125919], "Return to the same fret")
                if level == "insano":
                    self.assertIn(125814, lane, "Upper turn missing")
                    self.assertGreater(lane[125814], lane[125919], "Lost descending answer")

    def test_sunshine_shared_release(self):
        # A held pick and a split pick are both valid. Do not require or
        # prohibit the unresolved second articulation at 147969 ms.
        release = None
        for level in LEVELS:
            with self.subTest(level=level):
                notes = read("Sunshine", level)
                lane = {row[0]: row[1] for row in notes}
                self.assertTrue({146856, 147864} <= lane.keys(), "Repeated attack missing")
                self.assertEqual(lane[146856], lane[147864], "Repeated pitch changed button")
                last = [row for row in notes if 147864 <= row[0] < 148542][-1]
                self.assertGreater(last[2], 0, "Final hold became a tap")
                if release is None:
                    release = last[0] + last[2]
                self.assertEqual(last[0] + last[2], release, "Hand releases out of phrase")

    def test_stone_repeated_answers(self):
        # Higher levels add repicks. Removing those reveals three statements
        # of one descending figure. Easy plays only its sustained high starts.
        phrases = ((197551, 199048), (199901, 201165), (202011, 203078))
        for level in LEVELS:
            notes = read("LikeAStone", level)
            reference = None
            for start, end in phrases:
                with self.subTest(level=level, start=start):
                    rows = [row for row in notes if start <= row[0] <= end]
                    self.assertTrue(rows, "Missing answer")
                    self.assertEqual(rows[0][0], start, "Answer entered off its cue")
                    self.assertGreater(rows[0][2], 0, "High pickup lost its sustain")
                    shape = tuple(lane for lane, _ in groupby(row[1] for row in rows))
                    if level != "facil":
                        self.assertEqual(rows[-1][0], end, "Resolution moved off its cue")
                        self.assertGreater(rows[-1][2], 0, "Resolution lost its sustain")
                        self.assertGreater(shape[0], shape[-1], "No descending answer")
                        self.assertTrue(all(a > b for a, b in pairwise(shape)), "Artificial rise")
                    if reference is None:
                        reference = shape
                    self.assertEqual(shape, reference, "Repeated phrase changed fingers")


if __name__ == "__main__":
    unittest.main()
