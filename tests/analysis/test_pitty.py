"""Check the versioned Na Sua Estante charts with the standard library."""
import unittest

from chart_checks import ChartChecks
import pitty as song


class Charts(ChartChecks, unittest.TestCase):
    song = song
    counts = (208, 295, 823, 1008, 1227)
    duration = 222099

    def test_repeated_guitar_response(self):
        for index, name in enumerate(song.LEVELS):
            rows = self.read(name)
            base = 0 if index < 2 else 1
            for call in song.CALLS:
                for step, (a, b) in enumerate(call):
                    lanes = [lane for t, lane, *_ in rows if a <= t <= b]
                    self.assertEqual(set(lanes), {base+step})
        response = [row[:2] for row in self.read("insano") if 10371 <= row[0] <= 10591]
        self.assertEqual(response, [[10371, 1], [10486, 1], [10591, 1]])

    def test_sustained_break(self):
        break_notes = [row[:3] for row in self.read("insano") if row[0] == 111372]
        self.assertEqual(break_notes, [[111372, 1, 1167], [111372, 4, 1167]])


if __name__ == "__main__":
    unittest.main()
