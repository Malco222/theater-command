// The countries that follow another into its war are one row of the month's card for each enemy (the newcomer's playtest
// of 26 December 2026, Italy by hand, November 1940: "Canada is at war with Thailand, beside the United Kingdom." and the
// same for South Africa, Nepal, Australia and New Zealand stood in five rows, under a sixth cut short before the name of
// its enemy: "Canada, South Africa, Nepal, Australia and New Zealand are at war with..."). Display only.
import { describe, expect, it } from 'vitest';
import { createGame, declareWar, headline, setWar } from '../src/campaign/game';
import { monthCard, monthMark } from '../src/campaign/monthcard';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { attachWorld, worldMonth } from '../src/campaign/world';

const open = (human: string) => { const g = createGame(3, human); attachWorld(g); startOpen(g); g.nations.ITA.align = 'axis'; return g; };
/** What the card says of those who go to war beside another: its bands and its rows. */
const lines = (g: ReturnType<typeof open>, mark: ReturnType<typeof monthMark>, nat: string) => {
  const c = monthCard(g, mark, nat, { whole: true });
  return [...c.bands.map((b) => ({ place: '', line: b.head, text: b.text })), ...c.rows.map((r) => ({ place: r.place, line: r.line, text: r.line }))].filter((x) => / at war with .+, beside /.test(x.line));
};

describe('the countries that follow Britain into its war', () => {
  it('are one line of the card, on both sides of that war, and each keeps its own headline', () => {
    for (const nat of ['ITA', 'UK']) {
      const g = open(nat), mark = monthMark(g, nat);
      declareWar(g, 'ITA', 'UK');
      worldMonth(g);
      // (The far side's friends of Britain write the same line, far.ts; here in the names of countries this map has.)
      for (const id of ['BRA', 'MEX', 'EGY', 'IRQ']) if (g.nations[id]) {
        g.nations[id].align = 'allies';
        setWar(g, id, 'ITA');
        headline(g, 'war', `${g.nations[id].name} is at war with Italy, beside the United Kingdom.`, id);
      }
      const each = g.headlines.filter((h) => h.kind === 'war' && / is at war with Italy, beside the United Kingdom\.$/.test(h.text));
      expect(each.length, nat).toBeGreaterThan(3);
      const before = saveGame(g), said = lines(g, mark, nat);
      expect(said.length, nat).toBe(1);
      expect(said[0].line).toMatch(new RegExp(`^Canada.* and ${each.length - (said[0].line.split(',').length - 1)} more are at war with Italy, beside the United Kingdom\\.?$`));
      expect(said[0].line.length).toBeLessThanOrEqual(77);
      expect(saveGame(g)).toBe(before);
    }
  });
  it('are told once for each enemy, and never cut before the enemy is named', () => {
    const g = open('ITA'), mark = monthMark(g, 'ITA');
    declareWar(g, 'ITA', 'UK');
    declareWar(g, 'ITA', 'FRA');
    worldMonth(g);
    headline(g, 'war', 'Canada, South Africa, Nepal, Australia and New Zealand are at war with Japan, beside the United Kingdom.', 'CAN');
    const said = lines(g, mark, 'ITA');
    expect(said.filter((x) => /Italy/.test(x.line)).length).toBe(1);
    expect(said.filter((x) => /Japan/.test(x.line)).map((x) => x.line.replace(/\.$/, ''))).toEqual(['Canada and 4 more are at war with Japan, beside the United Kingdom']);
    for (const x of said) if (x.place) expect(x.place).toMatch(/^\d+ countries$/);
  });
});
