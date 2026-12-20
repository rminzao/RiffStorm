"""Positive B01 rehearsal checks. The score stays in memory."""
import json
from pathlib import Path
import subprocess
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
SCRIPTS = ROOT / "tools" / "charts"
sys.path.insert(0, str(SCRIPTS))
import betim
from duel_phrases import analyse, attacks


class Betim(unittest.TestCase):
    def test_all_rounds(self):
        for level in range(5):
            rows = betim.chart(level)
            for index, start in enumerate((16000, 48000)):
                with self.subTest(level=level, index=index):
                    result = analyse(rows, level, bpm=betim.BPM, round_index=index)
                    self.assertTrue(result.ready, result.blockers)
                    self.assertEqual(result.bounds[0], start)
                    self.assertEqual(result.bounds[-1], start+32000)
                    self.assertEqual(result.bounds[5]-result.bounds[4], 4000)
                    self.assertEqual(result.counts["charge"], (12, 16, 16, 20, 24)[level])
                    self.assertEqual(result.cut, (start+10000, start+10500))
                    first = 11500 if level == 0 else 12000
                    self.assertEqual(result.guard, (start+first, start+12500, start+13500))
                    second = 19500 if level == 0 else 18500
                    self.assertEqual(result.call, (start+18000, start+second,
                                                  start+20000, start+21500))
                    self.assertEqual(result.reply, tuple(t+4000 for t in result.call))
                    shape = {t: lane for t, lane, *_ in rows}
                    self.assertEqual([shape[t] for t in result.call],
                                     [shape[t] for t in result.reply])

    def test_beat_three_is_empty_even_during_holds(self):
        for level in range(5):
            rows = betim.chart(level)
            groups = attacks(rows, level)
            self.assertEqual(len(rows), (102, 123, 144, 165, 228)[level])
            self.assertEqual(len(groups), (102, 123, 123, 144, 165)[level])
            self.assertEqual({r[1] for r in rows}, set(range((3, 4, 5, 5, 5)[level])))
            self.assertEqual(groups[0].t, 2000)
            self.assertEqual(groups[-1].end, 79880)
            self.assertEqual(betim.DURATION, 80000)
            for g in groups:
                offset = g.t % betim.BAR
                self.assertTrue(offset >= 1500 or offset + max(1, g.end-g.t) <= 1000)
            for a, b in zip(groups, groups[1:]):
                if b.t-a.t < 310 and len(a.lanes) == len(b.lanes) == 1:
                    self.assertLessEqual(abs(a.lanes[0]-b.lanes[0]), 2)

    def test_sustain_spill_and_link_crossing_disable_the_attack(self):
        rows = betim.chart(2)
        last = next(row for row in rows if row[0] == 29500)
        last[2] = 510
        blocked = analyse(rows, 2, bpm=120)
        self.assertIn("crossing", blocked.blockers)
        self.assertIn("guard", blocked.blockers)
        rows = betim.chart(2)
        first_reply = next(row for row in rows if row[0] == 38000)
        first_reply[1:] = [3, 0, 1]
        blocked = analyse(rows, 2, bpm=120)
        self.assertIn("crossing", blocked.blockers)
        self.assertIn("riff", blocked.blockers)

    def test_cli_and_fresh_rows(self):
        rows = betim.chart(2)
        output = subprocess.check_output([sys.executable, "-B", str(SCRIPTS / "betim.py"), "2"])
        self.assertEqual(json.loads(output), rows)
        rows[0][0] = -500
        self.assertEqual(betim.chart(2)[0][0], 2000)
        for level in (-1, 5, True):
            with self.assertRaises(ValueError):
                betim.chart(level)


if __name__ == "__main__":
    unittest.main()
