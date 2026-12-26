// Release 2: a common enemy (src/campaign/commoncause.ts). A small country in the player's hands chooses its own
// path; from the month a great power of a bloc fights the same enemy, he is told that the bloc is open to him.
import { describe, expect, it } from 'vitest';
import { asksLine, causeLine, causeRow, commonCause, commonCauseMonth } from '../src/campaign/commoncause';
import { DIPLOMACY, monthlyDiplomacy } from '../src/campaign/diplomacy';
import { bloc, createGame, declareWar } from '../src/campaign/game';
import { takePath } from '../src/campaign/league';
import { startOpen } from '../src/campaign/staff';
import { humanUp, passMonth } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

const mine = (nat: string, seed = 3): Game => { const g = startOpen(createGame(seed, nat)); if (!humanUp(g)) expect(passMonth(g)).toBe(true); return g; };
const news = (g: Game): string[] => g.headlines.filter((h) => /would take .* in\./.test(h.text)).map((h) => h.text);

describe('a common enemy', () => {
  it('tells an attacked Greece, once, that the Allies would take it in, and leaves the choice to the player', () => {
    const g = mine('GRE');
    expect(commonCause(g)).toBeNull(); // at peace
    declareWar(g, 'ITA', 'UK');
    commonCauseMonth(g);
    expect(news(g)).toEqual([]);
    declareWar(g, 'ITA', 'GRE');
    expect(bloc(g.nations.GRE)).toBeNull(); // (nobody chooses for him)
    const c = commonCause(g)!;
    expect(c).toMatchObject({ bloc: 'allies', foe: 'ITA' });
    expect(c.powers).toContain('UK');
    expect(causeRow(g)).toBeNull(); // (the row waits for the month's news)
    g.turn++;
    monthlyDiplomacy(g);
    expect(news(g)).toHaveLength(1);
    expect(news(g)[0]).toContain('The Allies would take Greece in.');
    expect(news(g)[0]).toMatch(/Britain.* at war with Italy, as you are\./);
    expect(causeRow(g)).toMatchObject({ t: 'THE ALLIES WOULD TAKE YOU IN' });
    expect(causeRow(g)!.t.length).toBeLessThanOrEqual(34);
    g.turn++;
    commonCauseMonth(g);
    expect(news(g)).toHaveLength(1);
    expect(causeRow(g)).not.toBeNull();
    g.turn += 2;
    expect(causeRow(g)).toBeNull(); // old news after three months; the page still says it
    expect(commonCause(g)).not.toBeNull();
    expect(takePath(g, 'GRE', 'allies')).toBe(true);
    expect(commonCause(g)).toBeNull();
  });

  it('knows the Axis as well, and one power from several', () => {
    const g = mine('FIN');
    if (!g.nations.FIN.atWar.includes('SOV')) declareWar(g, 'SOV', 'FIN');
    expect(commonCause(g)).toBeNull(); // Germany is at peace with the Soviet Union
    declareWar(g, 'GER', 'SOV');
    const c = commonCause(g)!;
    expect(c.bloc).toBe('axis');
    expect(causeLine(g, c)).toMatch(c.powers.length > 1 ? / are at war with / : /^Germany is at war with /);
  });

  it('says nothing to a great power, nor to a country whose enemy no great power fights', () => {
    const uk = mine('UK');
    expect(uk.nations.UK.atWar.length).toBeGreaterThan(0);
    expect(commonCause(uk)).toBeNull();
    const g = mine('SWE');
    declareWar(g, 'NOR', 'SWE');
    commonCauseMonth(g);
    expect(commonCause(g)).toBeNull();
    expect(Object.keys(g.flags).filter((k) => k.startsWith('cause:'))).toEqual([]);
  });

  // (The campaign's eighth batch, 26 December 2026: a Thailand in the player's hands stood at peace through five years of a world war, and nothing told him that Japan had asked.)
  it('asks his small country in the month history asked it, once, and leaves the choice to him', () => {
    const g = mine('HUN'), pact = DIPLOMACY.events.find((e) => e.id === 'tripartite')!;
    g.turn = pact.from - 1;
    monthlyDiplomacy(g);
    expect(causeRow(g)).toBeNull();
    g.turn = pact.from;
    for (const r of g.regions) if (r.owner === 'POL' || r.owner === 'FRA') r.ctrl = 'GER'; // (the war has gone Germany's way: the pact asks for that)
    monthlyDiplomacy(g);
    const told = (): string[] => g.headlines.filter((h) => h.text.includes('to join.')).map((h) => h.text);
    expect(bloc(g.nations.HUN)).toBeNull();
    expect(told()).toEqual([expect.stringMatching(/^The Axis asks Hungary to join\. Germany.* at war with .*Britain.*\. The choice is yours: open DIPLOMACY, YOUR COUNTRY'S PATH\.$/)]);
    const row = causeRow(g)!;
    expect(row.t).toBe('THE AXIS ASKS YOU TO JOIN');
    expect(row.tip).toContain('An alliance, once joined, is not left. Open DIPLOMACY to choose, or stay out of it.');
    expect(asksLine(g)).toBe('The Axis asks you to join.');
    g.turn++;
    monthlyDiplomacy(g);
    expect(told()).toHaveLength(1);
    expect(causeRow(g)).not.toBeNull();
    expect(takePath(g, 'HUN', 'axis')).toBe(true);
    expect([causeRow(g), asksLine(g)]).toEqual([null, '']);
    // (a computer's Hungary is moved as before, and nobody is asked)
    const c = mine('SWE'); c.turn = pact.from; monthlyDiplomacy(c);
    expect(Object.keys(c.flags).some((k) => k.startsWith('asked:'))).toBe(false);
  });
});
