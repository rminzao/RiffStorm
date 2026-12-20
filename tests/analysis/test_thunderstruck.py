"""Check the versioned Thunderstruck charts with the standard library."""
import unittest

from chart_checks import ChartChecks
import thunderstruck as song


class Charts(ChartChecks, unittest.TestCase):
    song = song
    counts = (301, 475, 991, 1326, 1849)
    duration = 292883

    def test_intro_returns_to_the_open_string(self):
        for index, name in enumerate(song.LEVELS):
            intro = [row for row in self.read(name) if row[0] < 29600]
            self.assertEqual(len(intro), (32, 64, 128, 128, 256)[index])
            self.assertEqual(len({row[0] for row in intro}), len(intro))
            self.assertEqual(intro[0][0], 870)
            self.assertEqual(tuple(row[1] for row in intro), song.intro(index))
        self.assertEqual([row[0] for row in intro[:5]], [870, 981, 1092, 1203, 1314])
        self.assertEqual([row[1] for row in intro[:128]], [0, 1, 0, 2] * 32)
        for i in range(1, 255, 2):
            self.assertIn(intro[i][1]-intro[i-1][1], (1, 2))
            self.assertIn(intro[i][1]-intro[i+1][1], (1, 2))

    def test_four_optional_phrases(self):
        for level, name in enumerate(song.LEVELS):
            size = (0, 8, 16, 16, 32)[level]
            rows = self.read(name)
            marked = [(i, row[3]) for i, row in enumerate(rows) if len(row) == 4]
            self.assertEqual(marked, [(i, 1 if i % 2 else 2) for i in range(size * 4)
                                      if 0 < i % size < size - 1])

    def test_optional_technique_survives_revision(self):
        rows = self.read("insano")
        rows[1][3:], rows[2][3:] = [1], [2]
        revised = song.revise(rows, 4)
        self.assertEqual(revised[1][3:], [1])
        self.assertEqual(revised[2][3:], [2])


if __name__ == "__main__":
    unittest.main()
