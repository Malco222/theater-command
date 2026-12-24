// Small wrong words on the month card (the campaign playtest, 24 December 2026), told from the news the game itself writes:
// 1. A country that joins his alliance, or goes to war beside him with an enemy of his, stood as a red WAR row.
// 2. "The Battle Fleet declines battle and makes for port." was stamped LOST, in red: it had lost nothing.
// 3. The League's line stopped at a comma, "The League stands by Denmark: Norway, Estonia, Lithuania, Romania", before
//    the player's own name: he was at war, and the card did not say so.
import { describe, expect, it } from 'vitest';
import { monthlyDiplomacy } from '../src/campaign/diplomacy';
import { createGame, declareWar } from '../src/campaign/game';
import { enrol } from '../src/campaign/league';
import { monthCard, monthMark, type CardRow, type MonthCard } from '../src/campaign/monthcard';
import { sail, seaBattles, zoneOf } from '../src/campaign/navy';
import { startOpen } from '../src/campaign/staff';
import type { Fleet, Game } from '../src/campaign/types';
import { worldMonth } from '../src/campaign/world';

const rowsOf = (c: MonthCard): CardRow[] => (c.lead ? [c.lead, ...c.rows] : c.rows);
const open = (human: string): Game => startOpen(createGame(3, human));
const setSide = (g: Game, nat: string, align: 'axis' | 'allies'): void => { g.nations[nat].align = align; };

describe('a country that comes in on his side is good news', () => {
  it('an ally that declares war on an enemy of his is green; the same news is red on the enemy\'s card, and so is war on a country he is at peace with', () => {
    const g = open('GER');
    setSide(g, 'ITA', 'axis'); setSide(g, 'HUN', 'axis'); setSide(g, 'ROM', 'axis');
    expect(g.nations.GER.atWar).toContain('FRA');
    expect(g.nations.GER.atWar).not.toContain('SWE');
    const german = monthMark(g, 'GER'), french = monthMark(g, 'FRA');
    // (Two bands stand at the top of the card, and the rest of the month's wars are rows.)
    declareWar(g, 'GER', 'BEL'); declareWar(g, 'GER', 'NED');
    declareWar(g, 'ITA', 'FRA'); declareWar(g, 'HUN', 'SWE'); declareWar(g, 'ROM', 'UK');
    const said = (nat: string, mark: typeof german): Record<string, string> => Object.fromEntries(rowsOf(monthCard(g, mark, nat)).filter((r) => r.tag === 'WAR').map((r) => [r.line, r.tone]));
    const his = said('GER', german), theirs = said('FRA', french);
    const all = JSON.stringify([his, theirs]);
    expect(his, all).not.toEqual({});
    for (const [line, tone] of Object.entries(his)) expect(tone, line).toBe(/^(Italy|Hungary|Romania) .*(France|United Kingdom)/.test(line) ? 'good' : 'bad');
    expect(his['Hungary declares war on Sweden.'], all).toBe('bad');
    expect(Object.values(his), all).toContain('good');
    expect(Object.values(theirs), all).not.toContain('good');
  });

  it('a country that joins his alliance is green', () => {
    const g = open('GER');
    const mark = monthMark(g, 'GER');
    declareWar(g, 'GER', 'BEL');
    declareWar(g, 'SOV', 'FIN');
    // Hungary has been won over, step by step, and takes the last one this month.
    Object.assign(g.nations.HUN, { align: 'leaning_axis', opinion: 100, home: 100 });
    monthlyDiplomacy(g);
    const row = rowsOf(monthCard(g, mark, 'GER')).find((r) => r.line === 'Hungary joins the Axis.');
    expect(row).toMatchObject({ tag: 'WAR', tone: 'good', place: 'Hungary' });
  });
});

describe('Canada, which follows Britain to war', () => {
  it('stands green on her card, though the line names her, and red on the card of the country they fight', () => {
    const g = open('UK');
    setSide(g, 'ITA', 'axis');
    const british = monthMark(g, 'UK'), italian = monthMark(g, 'ITA');
    // (Two great powers entering the war take the card's two bands, so that Canada's line is a row.)
    // (Read as the opening card since the fourth round of 24 December 2026: on any other Italy's declaration on him leads,
    // tests/month-lead-news-r2, which leaves Canada's line a band.)
    declareWar(g, 'ITA', 'UK');
    declareWar(g, 'SOV', 'FIN');
    worldMonth(g);
    const said = (nat: string, mark: typeof british): CardRow[] => rowsOf(monthCard(g, mark, nat, { whole: true, opening: true })).filter((r) => / is at war with Italy, beside the United Kingdom\.$/.test(r.line));
    expect(said('UK', british).map((r) => r.tone)).toEqual(said('UK', british).map(() => 'good'));
    expect(said('UK', british).length).toBeGreaterThan(0);
    expect(said('ITA', italian).map((r) => r.tone)).toEqual(said('ITA', italian).map(() => 'bad'));
  });
});

describe('a fleet that declines battle', () => {
  it('lost nothing: no stamp and no colour on its own side\'s card, and never the lead before a loss', () => {
    const fleet = (g: Game, name: string): Fleet => g.fleets.find((f) => f.name === name)!;
    let seen = 0;
    for (let seed = 1; seed <= 30 && !seen; seed++) {
      const g = createGame(seed, null);
      const norw = zoneOf(g, 'norw');
      expect(sail(g, fleet(g, 'Home Fleet'), norw, 'patrol')).toBe(true);
      expect(sail(g, fleet(g, 'Battle Fleet'), norw, 'patrol')).toBe(true);
      fleet(g, 'Battle Fleet').ships = { bb: 0, cv: 0, ca: 1, dd: 2, ss: 0 };
      const mark = monthMark(g, 'GER'), british = monthMark(g, 'UK');
      if (seaBattles(g, 'UK').length) continue;
      seen++;
      const row = rowsOf(monthCard(g, mark, 'GER')).find((r) => / declines battle /.test(r.line))!;
      expect(row).toMatchObject({ place: 'Norwegian Sea', tag: '', tone: 'plain', line: 'The Battle Fleet declines battle and makes for port.' });
      // To the other side the sea is won, as it was told.
      expect(rowsOf(monthCard(g, british, 'UK')).find((r) => / declines battle /.test(r.line))).toMatchObject({ tag: 'WON', tone: 'good' });
    }
    expect(seen).toBe(1);
  });
});

describe('the League goes to war', () => {
  const leagueWar = (): Game => {
    const g = open('GRE');
    for (const n of ['GRE', 'DEN', 'NOR', 'EST', 'LIT', 'ROM']) enrol(g, g.nations[n]);
    return g;
  };
  const headsOf = (card: ReturnType<typeof monthCard>): string[] => [...card.bands.map((b) => b.head), ...rowsOf(card).map((r) => r.head)];

  it('his own war is the first band, and the League\'s line for the same war gives way to it', () => {
    const g = leagueWar();
    const mark = monthMark(g, 'GRE');
    declareWar(g, 'GER', 'DEN');
    expect(g.nations.GRE.atWar).toContain('GER');
    const card = monthCard(g, mark, 'GRE');
    expect(card.bands[0]).toMatchObject({ word: 'WAR', head: 'You are at war with Germany' });
    // (One thing is said once: the League's own line stands in the war's news, not on the card beside his band.)
    expect(headsOf(card).filter((h) => h.startsWith('The League stands by '))).toEqual([]);
    expect(g.headlines.some((h) => h.text.startsWith('The League stands by Denmark: '))).toBe(true);
  });

  it('a war saved before his own line was written: the League\'s band names his country first, counts the rest, and is never cut before what it says', () => {
    const g = leagueWar();
    const mark = monthMark(g, 'GRE');
    declareWar(g, 'GER', 'DEN');
    // (Data that does not ship: the news as a war saved before 24 December 2026 keeps it, the League's line alone.)
    const own = g.headlines.findIndex((h) => h.head === 'You are at war with Germany');
    expect(own).toBeGreaterThanOrEqual(0);
    g.headlines.splice(own, 1);
    const head = headsOf(monthCard(g, mark, 'GRE')).find((h) => h.startsWith('The League stands by '))!;
    expect(head).toBe('The League stands by Denmark: Greece and 4 more are at war with Germany too');
    expect(head.length).toBeLessThanOrEqual(76);
  });
});
