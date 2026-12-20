"""B01 power 3. In-memory variants of the two-bar guitar call only.

The backing track plays the same pitch at beats two and four of bar 10.
Easy normally picks only the latter, other levels only the former. Bar 11
already maps every real pick. Its optional 640 ms hold is a rehearsal-only
experiment which must be visible from the preview, never added on a miss.
"""
from dataclasses import dataclass

if __package__:
    from . import betim, betim_long
    from .duel_phrases import ASSIST, WINDOW
else:
    import betim
    import betim_long
    from duel_phrases import ASSIST, WINDOW


@dataclass(frozen=True)
class Variation:
    level: int
    stage: bool
    start: int
    base: tuple[tuple[int, int, int], ...]
    extra: tuple[int, int, int]
    preview_hold: bool

    @property
    def next_level(self):
        """Insano has a rehearsed rhythm change, no fictitious sixth level."""
        return self.level + 1 if self.level < 4 else None

    @property
    def first_attacks(self):
        return tuple(sorted(t for t, *_ in (*self.base, self.extra)
                            if t < self.start + betim.BAR))

    @property
    def decision_ms(self):
        """Latest observed miss in bar 10. Every attack is a single pick."""
        return self.first_attacks[-1] + WINDOW[self.level] + ASSIST + 1

    @property
    def margin_ms(self):
        earliest = self.start + betim.BAR - WINDOW[self.level] - ASSIST
        return earliest - self.decision_ms

    def first_complete(self, successful_stamps):
        """Use the judge's complete musical attacks, never raw button counts."""
        return set(self.first_attacks).issubset(successful_stamps)

    def apply(self, *, first_complete=False, blocked=False, inverted=False):
        """Return fresh rows for the selected level, never modify the base.

        The optional hold is already shown when the target is confirmed.
        Completion can only relax it. Blocking cancels the entire power.
        No additional challenge is stacked onto an inverted call.
        """
        rows = (betim_long if self.stage else betim).chart(self.level)
        if blocked or inverted:
            return rows
        if self.preview_hold and not first_complete:
            sustain = next(row for row in rows if row[0] == self.start + betim.BAR)
            sustain[2] = 640
        rows.append(list(self.extra))
        rows.sort()
        return rows


def variation(level, round_index, *, stage=False, preview_hold=False):
    """Plan one zero-based round on the original 3/4/5-button layout.

    The stage arrangement has a written score only, so its two new calls
    have no measured release duration. Never infer a sustain there.
    """
    arrangement = betim_long if stage else betim
    if type(level) is not int or not 0 <= level < len(arrangement.WIDTHS):
        raise ValueError("Nível esperado de 0 a 4.")
    if type(round_index) is not int or not 0 <= round_index < len(arrangement.ROUND_STARTS):
        raise ValueError("Rodada fora do arranjo.")
    if preview_hold and stage:
        raise ValueError("Sustentação experimental disponível apenas no ensaio curto.")
    start = arrangement.ROUND_STARTS[round_index] + 9 * betim.BAR
    stop = start + 2 * betim.BAR
    calls = [tuple(tuple(note) for note in arrangement.chart(index) if start <= note[0] < stop)
             for index in range(5)]
    audible = sorted({t for call in calls for t, *_ in call})
    if [t - start for t in audible] != [0, 500, 1500, 2000, 3500]:
        raise ValueError("Confira as palhetadas antes de usar a variação.")
    base = calls[level]
    promoted = calls[min(level + 1, 4)]
    if any(len(call) != 4 or any(len(row) != 3 or row[2] for row in call)
           for call in (base, promoted)):
        raise ValueError("A chamada deve ter quatro palhetadas simples.")

    # Map each pitch of the promoted phrase back to its original fret.
    # Preserving both rhythmic alternatives adds just one pick, even if
    # Normal through Insano have identical onset sets in the next chart.
    keys = {higher[1]: original[1] for original, higher in zip(base, promoted)}
    projected = {t: keys[lane] for t, lane, _ in promoted}
    original = {t: lane for t, lane, _ in base}
    if any(projected[t] != original[t] for t in projected.keys() & original.keys()):
        raise ValueError("A promoção trocaria a cor de uma nota existente.")
    first, repeat = start + 500, start + 1500
    missing = [t for t in audible if t not in original]
    if len(missing) != 1 or missing[0] not in (first, repeat):
        raise ValueError("Não há uma palhetada livre na primeira chamada.")
    t = missing[0]
    extra = (t, projected[t] if t in projected else original[first], 0)
    plan = Variation(level, stage, start, base, extra, preview_hold)
    if preview_hold and plan.margin_ms <= 0:
        raise ValueError("A defesa não fecha antes da entrada da sustentação.")
    return plan
