"""B01 power 3. Exercise only the in-memory score, never render audio."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "charts"))
import betim
import betim_long
from betim_variations import variation
from duel_phrases import analyse, attacks


class BetimVariations(unittest.TestCase):
    def test_thirty_calls_and_replies(self):
        for stage, score in ((False, betim), (True, betim_long)):
            for index, origin in enumerate(score.ROUND_STARTS):
                start = origin + 18000
                stop = start + 4000
                union = {r[0] for level in range(5) for r in score.chart(level)
                         if start <= r[0] < stop}
                self.assertEqual(sorted(t-start for t in union), [0, 500, 1500, 2000, 3500])
                for level, width in enumerate((3, 4, 5, 5, 5)):
                    with self.subTest(stage=stage, index=index, level=level):
                        plan = variation(level, index, stage=stage)
                        original = score.chart(level)
                        changed = plan.apply()
                        self.assertEqual(plan.start, start)
                        self.assertEqual(plan.next_level, level+1 if level < 4 else None)
                        self.assertEqual(plan.extra[0], start + (500 if level == 0 else 1500))
                        self.assertEqual(len(changed), len(original)+1)
                        self.assertEqual([r for r in changed if r[0] != plan.extra[0]], original)
                        self.assertEqual([r for r in changed if r[0] >= stop],
                                         [r for r in original if r[0] >= stop])
                        call = [r for r in changed if start <= r[0] < stop]
                        self.assertEqual(len(call), 5)
                        self.assertEqual({r[0] for r in call}, union)
                        self.assertEqual(call[1][1], call[2][1])
                        self.assertTrue(all(len(r) == 3 and 0 <= r[1] < width and r[2] == 0
                                            for r in call))
                        # The second bar has only two real picks. Completing
                        # the first cannot remove a pre-existing pick.
                        self.assertEqual(call[3:], [list(r) for r in plan.base[2:]])
                        self.assertEqual(plan.apply(first_complete=True), changed)
                        self.assertEqual(plan.apply(blocked=True), original)
                        self.assertEqual(plan.apply(inverted=True), original)
                        check = analyse(changed, level, bpm=score.BPM, round_index=index)
                        self.assertTrue(check.ready, check.blockers)
                        self.assertEqual(check.counts["call"], 5)
                        self.assertEqual(check.call, tuple(t for t, *_ in plan.base))
                        self.assertEqual(check.reply, tuple(t+4000 for t in check.call))
                        self.assertEqual(plan.margin_ms, (99, 149, 199, 239, 279)[level])
                        self.assertEqual(plan.first_attacks, (start, start+500, start+1500))

    def test_preview_sustain_is_cancelled_only_by_the_whole_first_bar(self):
        # The short track has an 870 ms picked lead on bar 11's downbeat.
        # Expose its hold *before* bar 10. The 99 ms worst-case margin on
        # Easy is not a safe reaction time for a newly appearing obligation.
        for level, window in enumerate((200, 175, 150, 130, 110)):
            for index in range(2):
                with self.subTest(level=level, index=index):
                    plan = variation(level, index, preview_hold=True)
                    second = plan.start + 2000
                    self.assertEqual(plan.decision_ms, plan.start + 1500 + window + 1)
                    self.assertLess(plan.decision_ms, second-window)
                    self.assertEqual(second-window-plan.decision_ms, plan.margin_ms)
                    without = variation(level, index).apply()
                    held = plan.apply()
                    diff = [(a, b) for a, b in zip(without, held) if a != b]
                    self.assertEqual(len(held), len(without))
                    self.assertEqual(diff, [([second, plan.base[2][1], 0],
                                             [second, plan.base[2][1], 640])])
                    for missing in plan.first_attacks:
                        # Repeated events and a future hit cannot fill the gap.
                        incomplete = [t for t in plan.first_attacks if t != missing]*2 + [second]
                        self.assertFalse(plan.first_complete(incomplete))
                        self.assertEqual(plan.apply(first_complete=plan.first_complete(incomplete)), held)
                    complete = plan.first_complete(reversed(plan.first_attacks))
                    self.assertTrue(complete)
                    self.assertEqual(plan.apply(first_complete=complete), without)
                    self.assertEqual(plan.apply(blocked=True), betim.chart(level))
                    self.assertEqual(plan.apply(inverted=True), betim.chart(level))
                    groups = attacks(held, level)
                    sustain = next(g for g in groups if g.t == second)
                    self.assertEqual(sustain.end, second+640)
                    self.assertLess(sustain.end, second+1000)
                    self.assertGreater(sustain.end-75, second+window)
                    self.assertTrue(analyse(held, level, bpm=120, round_index=index).ready)

    def test_fresh_rows_and_invalid_options(self):
        plan = variation(4, 0, preview_hold=True)
        rows = plan.apply()
        rows[0][1] = -1
        rows[-1][1] = -1
        self.assertNotEqual(rows, plan.apply())
        self.assertEqual(plan, variation(4, 0, preview_hold=True))
        self.assertEqual(plan.apply(inverted=True), betim.chart(4))
        for level in range(5):
            for index in range(4):
                with self.assertRaises(ValueError):
                    variation(level, index, stage=True, preview_hold=True)
        for bad in (-1, 5, 0.0, True, None):
            with self.assertRaises(ValueError):
                variation(bad, 0)
        for bad in (-1, 2, 3, False, "1"):
            with self.assertRaises(ValueError):
                variation(1, bad)


if __name__ == "__main__":
    unittest.main()
