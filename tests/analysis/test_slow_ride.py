"""Check the versioned Slow Ride charts with the standard library."""
import unittest

from chart_checks import ChartChecks
import slow_ride as song


class Charts(ChartChecks, unittest.TestCase):
    song = song
    counts = (290, 543, 1241, 1823, 2329)
    duration = 494630

    def test_opening_answers(self):
        for i, name in enumerate(song.LEVELS):
            rows = self.read(name)
            for answer in song.ANSWERS:
                keys = [lane for t, lane, *_ in rows if t in answer]
                self.assertEqual(keys, sorted(set(keys)))
                self.assertEqual(keys[-1], 2 if i < 2 else 3)
                if i == 4:
                    self.assertEqual(keys, [1, 2, 3])

    def test_repeated_note_in_coda(self):
        for name in ("especialista", "insano"):
            notes = self.read(name)
            self.assertEqual([lane for t, lane, *_ in notes if t in (464270, 464469)], [2, 2])
        self.assertEqual([d for t, lane, d, *_ in notes if t == 274232], [853])


if __name__ == "__main__":
    unittest.main()
