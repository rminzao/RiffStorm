"""Check the versioned Hit Me With Your Best Shot charts with the standard library."""
import unittest

from chart_checks import ChartChecks
import best_shot as song


class Charts(ChartChecks, unittest.TestCase):
    song = song
    counts = (183, 249, 561, 777, 974)
    duration = 171281

    def test_same_button_in_all_four_passes(self):
        for i, name in enumerate(song.LEVELS):
            notes = self.read(name)
            for phrase in song.PASSES:
                for role, stamps in enumerate(phrase):
                    expected = song.MELODY[min(i, 2)][role]
                    for t in stamps:
                        shape = {row[1] for row in notes if row[0] == t}
                        if shape:
                            self.assertIn(expected, shape, (name, t))

    def test_opening_phrase_on_smaller_layouts(self):
        for name, expected in (("facil", [0, 1, 2, 1]), ("medio", [0, 1, 3, 2])):
            rows = self.read(name)
            for phrase in song.PASSES[:3]:
                downbeats = [strums[0] for strums in phrase]
                self.assertEqual([lane for t, lane, *_ in rows if t in downbeats], expected)


if __name__ == "__main__":
    unittest.main()
