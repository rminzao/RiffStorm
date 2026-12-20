"""B04 stage prototype and tie phrase. No chart or audio files are created."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "charts"))
import betim
import betim_long as stage
from duel_phrases import analyse, attacks


STARTS = (16000, 48000, 80000, 112000)
WIDTHS = (3, 4, 5, 5, 5)
CALLS = (
    ((0, 1, 2, 0), (0, 2, 3, 1), (1, 3, 4, 2)),
    ((2, 1, 0, 2), (3, 1, 0, 2), (3, 1, 0, 2)),
    ((0, 1, 2, 1), (0, 1, 3, 2), (0, 2, 4, 3)),
    ((2, 1, 2, 0), (3, 1, 2, 0), (4, 2, 3, 0)),
)


def physical(lane, stamp, width, mask):
    for index, start in enumerate(STARTS):
        if mask & (1 << index) and start + 18000 <= stamp < start + 22000:
            return width - 1 - lane
    return lane


class LongBetim(unittest.TestCase):
    def test_rehearsal_is_an_exact_prefix(self):
        self.assertEqual((stage.BPM, stage.BEAT, stage.BAR), (120, 500, 2000))
        self.assertEqual(stage.ROUND_STARTS, STARTS)
        self.assertEqual(stage.PREVIEWS, ((30000, 34000), (62000, 66000),
                                         (94000, 98000), (126000, 130000)))
        self.assertEqual(stage.CODA_START, 144000)
        self.assertEqual(stage.DURATION, (8 + 4*16 + 4) * 2000)
        for level in range(5):
            with self.subTest(level=level):
                rows = stage.chart(level)
                self.assertEqual([r for r in rows if r[0] < 80000], betim.chart(level))
                self.assertEqual([r for r in rows if r[0] < 144000], stage.duel(level))
                self.assertEqual([r for r in rows if r[0] >= 144000], stage.coda(level))
                self.assertEqual(rows, sorted(rows))

    def test_twenty_rounds(self):
        for level, width in enumerate(WIDTHS):
            rows = stage.duel(level)
            by_time = {g.t: g for g in attacks(rows, level)}
            charge = [0, 500, 1500]
            if level >= 1:
                charge.append(250)
            if level >= 3:
                charge.append(750)
            if level == 4:
                charge.append(1750)
            for index, start in enumerate(STARTS):
                with self.subTest(level=level, round=index+1):
                    plan = analyse(rows, level, bpm=120, round_index=index)
                    self.assertTrue(plan.ready, plan.blockers)
                    self.assertEqual(plan.bounds[0], start)
                    self.assertEqual(plan.bounds[-1], start+32000)
                    self.assertEqual(plan.bounds[4:6], stage.PREVIEWS[index])
                    self.assertEqual(plan.bounds[5]-plan.bounds[4], 4000)
                    self.assertEqual(plan.counts["charge"], (12, 16, 16, 20, 24)[level])
                    slots = [start + bar*2000 + t for bar in range(4) for t in sorted(charge)]
                    self.assertEqual([t for t in by_time if start <= t < start+8000], slots)
                    if index >= 2 and level > 0:
                        roots = ((0, 2, 1, 2), (2, 1, 0, 0))[index-2]
                        for bar, root in enumerate(roots):
                            pickup = by_time[start + bar*2000 + 250]
                            self.assertEqual(pickup.lanes, (min(root, width-3)+1,))
                    self.assertEqual(plan.cut, (start+10000, start+10500))
                    self.assertEqual(plan.guard, (start+(12000 if level else 11500),
                                                  start+12500, start+13500))
                    self.assertEqual(plan.call, (start+18000, start+(18500 if level else 19500),
                                                 start+20000, start+21500))
                    self.assertEqual(plan.reply, tuple(t+4000 for t in plan.call))
                    for phrase in (plan.call, plan.reply):
                        shape = tuple(by_time[t].lanes for t in phrase)
                        self.assertEqual(shape, tuple((key,) for key in CALLS[index][width-3]))
                        self.assertTrue(all(by_time[t].end == t and not by_time[t].linked
                                            for t in phrase))
                    # Include the assisted late window, chord grace and the
                    # first millisecond at which a missed head is published.
                    for times, limit in ((slots, 8000), (plan.guard, 14000),
                                         (plan.call[:2 if level else 1], 19000),
                                         (plan.reply, 26000)):
                        self.assertLess(max(by_time[t].resolved(level)+1 for t in times), start+limit)

    def test_counts_chords_links_and_third_beat(self):
        union = set()
        for level, width in enumerate(WIDTHS):
            with self.subTest(level=level):
                rows = stage.chart(level)
                groups = attacks(rows, level)
                self.assertEqual(len(rows), (195, 234, 273, 312, 429)[level])
                self.assertEqual(len(groups), (195, 234, 234, 273, 312)[level])
                self.assertEqual({r[1] for r in rows}, set(range(width)))
                self.assertEqual(max(len(g.lanes) for g in groups), (1, 1, 2, 2, 3)[level])
                self.assertEqual(sum(len(g.lanes) > 1 for g in groups), (0, 0, 39, 39, 78)[level])
                self.assertEqual(sum(g.linked for g in groups), (0, 0, 0, 78, 78)[level])
                for g in groups:
                    offset = g.t % 2000
                    end = offset + max(1, g.end-g.t)
                    self.assertTrue(offset >= 1500 or end <= 1000, g)
                    self.assertLessEqual(end, 2000)
                    union.add(g.t)
        self.assertEqual(len(union), 325)
        cuts = (0, 80000, 112000, 144000, 152000)
        self.assertEqual([sum(a <= t < b for t in union)
                          for a, b in zip(cuts, cuts[1:])], [172, 68, 68, 17])

    def test_every_inversion_combination(self):
        for level, width in enumerate(WIDTHS):
            rows = stage.chart(level)
            groups = attacks(rows, level)
            for mask in range(16):
                with self.subTest(level=level, mask=mask):
                    free = [0] * width
                    for stamp, lane, hold, *_ in rows:
                        key = physical(lane, stamp, width, mask)
                        self.assertGreaterEqual(stamp, free[key], (stamp, key))
                        free[key] = stamp + hold + 85
                    for a, b in zip(groups, groups[1:]):
                        self.assertGreaterEqual(b.t-a.t, 90)
                        if b.t-a.t < 310 and len(a.lanes) == len(b.lanes) == 1:
                            first = physical(a.lanes[0], a.t, width, mask)
                            last = physical(b.lanes[0], b.t, width, mask)
                            self.assertLessEqual(abs(last-first), 2, (a.t, b.t))

    def test_coda_is_separate_and_closes_before_end(self):
        for level in range(5):
            with self.subTest(level=level):
                duel = attacks(stage.duel(level), level)
                self.assertEqual(duel[-1].end, 143880)
                self.assertLess(max(g.resolved(level)+1 for g in duel), 144000)
                rows = stage.coda(level)
                groups = attacks(rows, level)
                self.assertEqual(groups[0].t, 144000)
                self.assertEqual(len(groups), (11, 13, 13, 15, 17)[level])
                self.assertEqual([[t-144000, *note] for t, *note in rows if t < 148000],
                                 [[t-16000, *note] for t, *note in betim.chart(level)
                                  if 16000 <= t < 20000])
                self.assertEqual(rows[-5:], [[148000, 2, 0], [148500, 1, 0], [149500, 0, 0],
                                             [150000, 0, 640], [151500, 0, 300]])
                self.assertEqual(stage.DURATION-groups[-1].end, 200)
                self.assertLess(max(g.resolved(level)+1 for g in groups), stage.DURATION)

    def test_fresh_deterministic_rows(self):
        for make in (stage.chart, stage.duel, stage.coda):
            for level in range(5):
                first, second = make(level), make(level)
                self.assertEqual(first, second)
                for row in first:
                    row[1] = -1
                self.assertEqual(make(level), second)
                self.assertTrue(all(r[1] >= 0 for r in second))
            for invalid in (-1, 5, True, 1.0, "0", None):
                with self.assertRaises(ValueError):
                    make(invalid)


if __name__ == "__main__":
    unittest.main()
