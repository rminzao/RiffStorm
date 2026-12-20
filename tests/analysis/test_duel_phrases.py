"""Read-only checks for selecting duel phases on an existing chart."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "charts"))
from duel_phrases import asfalto, attacks, safe_edge, whole_gestures


class Duels(unittest.TestCase):
    def test_reference_windows(self):
        result = asfalto(2, 0)
        self.assertEqual(result.bounds, (16667, 23333, 25000, 26667, 28333,
                                         31667, 35000, 38333, 41667, 43333))
        self.assertEqual(tuple(result.counts.values()), (20, 4, 4, 4, 8, 8, 8, 8, 4))
        self.assertEqual(result.cut, (25000, 25625))
        self.assertEqual(result.guard, (26667, 27292, 27917))
        self.assertEqual(result.call, (31667, 32292, 33333, 34583))
        self.assertEqual(result.reply, (35000, 35625, 36667, 37917))

    def test_two_asfalto_rounds_remain_rehearsals(self):
        for level in range(5):
            for index in range(2):
                result = asfalto(level, index)
                self.assertFalse(result.ready)
                self.assertEqual(len(result.cut), 2)
                reasons = {"preview", "third_beat"}
                if level == 0:
                    reasons.update(("riff", "guard"))
                    self.assertFalse(result.guard)
                    self.assertFalse(result.reply)
                else:
                    self.assertEqual(len(result.guard), 3)
                    self.assertEqual(len(result.call), 4)
                    self.assertEqual(len(result.reply), 4)
                self.assertEqual(set(result.blockers), reasons)

    def test_chord_is_one_attack_with_the_longest_tail(self):
        groups = attacks([[100, 1, 230], [100, 3, 60], [400, 2, 0]], 2)
        self.assertEqual(len(groups), 2)
        self.assertEqual(groups[0].lanes, (1, 3))
        self.assertFalse(safe_edge(groups, 329))
        self.assertTrue(safe_edge(groups, 330))
        # With no sustain, allow the full assisted window plus the other finger.
        chord = attacks([[300, 0, 0], [300, 2, 0]], 2)[0]
        self.assertEqual(chord.resolved(2), 520)

    def test_never_cut_a_linked_gesture(self):
        groups = attacks([[100, 0, 0], [300, 1, 0, 1], [500, 0, 0, 2], [800, 2, 0]], 2)
        for edge in (101, 300, 400, 500):
            self.assertFalse(safe_edge(groups, edge))
        self.assertTrue(safe_edge(groups, 501))
        self.assertFalse(whole_gestures(groups, (100, 300)))
        self.assertTrue(whole_gestures(groups, (100, 300, 500)))

    def test_invalid_groups_cannot_become_targets(self):
        for rows in ([[0, 0, 0], [89, 1, 0]], [[0, 1, 100], [184, 1, 0]],
                     [[0, 0, 0], [0, 0, 0]], [[0, 0, 0, 1]],
                     [[0, 0, 0], [700, 1, 0, 1]], [[0, 0, 100], [200, 1, 0, 1]],
                     [[0, 0, 0], [200, 2, 0, 1], [400, 1, 0, 2]]):
            with self.assertRaises(ValueError):
                attacks(rows, 2)


if __name__ == "__main__":
    unittest.main()
