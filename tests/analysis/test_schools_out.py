"""Check the versioned School's Out charts with the standard library."""
import unittest

from chart_checks import ChartChecks
import schools_out as song


class Charts(ChartChecks, unittest.TestCase):
    song = song
    counts = (173, 282, 516, 788, 1030)
    duration = 210094

    def test_three_guitar_answers(self):
        notes = self.read("insano")
        for answer in song.ANSWERS:
            keys = [lane for t, lane, *_ in notes if t in answer]
            self.assertEqual(keys, [4, 2, 2, 3, 1, 0][:len(answer)])

    def test_long_holds_keep_both_strings(self):
        notes = self.read("insano")
        for stamp in (70659, 195905):
            self.assertEqual([d for t, lane, d, *_ in notes if t == stamp], [1207, 1207])


if __name__ == "__main__":
    unittest.main()
