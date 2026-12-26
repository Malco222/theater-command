// The sentences of a month as a person would say them. Seven countries were played for 24 months each on 25 December
// 2026 and every kind of sentence they wrote was read once. What read badly:
//
//   "The airfield at Lorraine is bombed", "the 5 corps at Riviera", "shelled Danzig Corridor"
//   "Romania sells Romanian oil for Italy to Japan for a year."
//   "Its 1 province is part of the Soviet Union now."
//   "Sunk by escorts of the Force H.", "Home Fleet brought an enemy fleet to action"
//   "Ankara took <1% more damage and is now <1% in ruins"
//   "7 British and Dutch and Belgian corps are cut off"
//   "United Kingdom NEWS: Taken off by sea."
//   "Cut off and out of supply, 7th Division (Asahikawa) lays down…"
//
// The places are put right on the way to the screen (towns.ts placesSaid, the bridge's wellSaid); nothing here changes a rule.
import { describe, expect, it } from 'vitest';
import stories from '../data/campaign/stories.json';
import { BARGAINS, goodsTo } from '../src/campaign/bargains';
import { damageWords } from '../src/campaign/citydamage';
import { EVACUATED, atWar, createGame, declareWar, headline } from '../src/campaign/game';
import { monthCard, monthMark } from '../src/campaign/monthcard';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { citation } from '../src/campaign/stories';
import { placesSaid } from '../src/campaign/towns';
import type { Award, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const START = ((): string => {
  const g = startOpen(createGame(25, null));
  if (!atWar(g, 'GER', 'POL')) declareWar(g, 'GER', 'POL');
  return saveGame(g);
})();
const game = (): Game => loadGame(START)!;

describe('a place in a sentence', () => {
  const g = game();
  const said = (text: string): string => placesSaid(g, text);

  it('is "in" a stretch of country, "on" a coast or a lone island, and "at" a town', () => {
    expect(said('The airfield at Lorraine is bombed.')).toBe('The airfield in Lorraine is bombed.');
    expect(said('The field at Vosges is shut.')).toBe('The field in the Vosges is shut.');
    expect(said('The shelling hit the 5 corps at Riviera, and those at the Somme.')).toBe('The shelling hit the 5 corps on the Riviera, and those on the Somme.');
    expect(said('The garrison is besieged at Malta.')).toBe('The garrison is besieged on Malta.');
    expect(said('The airfield at Warsaw is bombed.')).toBe('The airfield at Warsaw is bombed.');
    expect(said('At Lorraine nothing moved.')).toBe('In Lorraine nothing moved.');
  });

  it('is left alone after a word that aims at it, inside a longer name, and once it is right', () => {
    expect(said('Your bombers strike at Lorraine.')).toBe('Your bombers strike at Lorraine.');
    expect(said("The guns at Lorraine's side")).toBe("The guns at Lorraine's side");
    expect(said('The airfield in Lorraine is bombed.')).toBe('The airfield in Lorraine is bombed.');
    const once = said('The shelling hit the 5 corps at Riviera.');
    expect(said(once)).toBe(once);
  });
});

describe("the month's report through the bridge", () => {
  interface TCWords { start(options: { human: string; seed: number }): unknown; endMonth(): { month: unknown; headlines: unknown; announce: unknown; newsreel: unknown } }
  const TC = (globalThis as unknown as { TC: TCWords }).TC;

  it('says "at" of no province named for its country, over six months of war', () => {
    TC.start({ human: 'GER', seed: 5 });
    const texts: string[] = [];
    const walk = (x: unknown): void => { if (typeof x === 'string') texts.push(x); else if (Array.isArray(x)) x.forEach(walk); else if (x && typeof x === 'object') Object.values(x).forEach(walk); };
    for (let i = 0; i < 6; i++) { const m = TC.endMonth(); walk(m.month); walk(m.headlines); walk(m.announce); walk(m.newsreel); }
    expect(texts.length).toBeGreaterThan(100);
    expect(texts.filter((t) => /(?<!strikes?) at (?:the )?(?:Lorraine|Alsace|Riviera|Vosges|Latvia|Lithuania|Estonia|Karelia|Danzig Corridor)\b(?!')/.test(t))).toEqual([]);
    expect(texts.filter((t) => /[^e] (?:Danzig Corridor|Riviera|Vosges|Midlands|Ruhr)\b/.test(t) && !/the (?:Danzig Corridor|Riviera|Vosges|Midlands|Ruhr)\b/i.test(t) && /[.]$/.test(t))).toEqual([]);
  }, 180000);
});

describe('single sentences', () => {
  it('leaves the old buyer out of a contract sold to another, so that nobody sells "Romanian oil for Italy" to Japan', () => {
    const g = loadGame(START)!, row = BARGAINS.rows.find((x) => x.id === 'rom-oil-ita')!;
    expect([goodsTo(row, g.nations.GER), goodsTo(row, g.nations.ITA)]).toEqual(['Romanian oil', 'Romanian oil for Italy']);
  });

  it('says a small share in words', () => {
    expect(damageWords('Ankara', 0.4, 0.4)).toMatch(/^Ankara took less than 1% more damage and is now less than 1% in ruins: /);
    expect(damageWords('London', 5, 5)).toMatch(/^London took 5% more damage and is now 5% in ruins: /);
  });

  it('cites a fleet with "the", and a corps, a group and Force H without', () => {
    const g = game();
    const by = (hon: string, name: string, kind: string): string => citation(g, { id: 1, hon, nat: 'UK', kind, unit: 0, name, rival: 'Afrika Korps', turn: 3, at: kind === 'fleet' ? 0 : g.regions[0].id, seen: false } as unknown as Award);
    const hon = (word: RegExp): string => stories.honours.find((h) => word.test(h.cite))!.id;
    expect(by(hon(/enemy fleet to action/), 'Home Fleet', 'fleet')).toMatch(/^The Home Fleet brought an enemy fleet to action /);
    expect(by(hon(/enemy fleet to action/), 'Force H', 'fleet')).toMatch(/^Force H brought /);
    expect(by(hon(/twenty-fifth mission/), 'Home Fleet strike wing', 'air')).toMatch(/^The first crews of the Home Fleet strike wing /);
    expect(by(hon(/twenty-fifth mission/), 'No. 2 Group', 'air')).toMatch(/^The first crews of No\. 2 Group /);
    expect(by(hon(/old score/), 'XIII Corps', 'corps')).toMatch(/^XIII Corps has settled an old score with Afrika Korps at .+\. They had met again and again\.$/);
  });

  const card = (g: Game, me: string, news: () => void): ReturnType<typeof monthCard> => { const mark = monthMark(g, me); news(); return monthCard(g, mark, me, { whole: true }); };

  it('fits a long line of news into a head without cutting it off', () => {
    const g = game(), at = g.byName.Mlawa.id;
    const c = card(g, 'GER', () => headline(g, 'battle', 'Cut off and out of supply, 7th Division (Asahikawa) lays down its arms at Mlawa.', 'GER', at, { arm: 'land', lost: 'GER' }));
    const heads = [c.lead, ...c.rows].filter(Boolean).map((r) => r!.head);
    expect(heads).toContain('7th Division lays down its arms at Mlawa');
    expect(heads.join(' ')).not.toContain('…');
  });

  it("shows a disbanded group's airfield, not a factory, and says Force H as the navy does", () => {
    const g = game(), at = g.byName.Lublin.id;
    g.regions[at].ctrl = 'GER';
    const c = card(g, 'GER', () => {
      headline(g, 'event', 'With nowhere left to fly from, Pursuit Brigade is disbanded.', 'POL', at, { arm: 'air', lost: 'POL' });
      headline(g, 'event', 'The escorts of Force H sink 2 Polish submarines in the Western Mediterranean.', 'GER', undefined, { arm: 'sea', won: 'GER', lost: 'POL' });
    });
    const rows = [c.lead, ...c.rows].filter(Boolean).map((r) => r!);
    expect(rows.find((r) => /Pursuit Brigade/.test(r.line))?.picture).toBe('airfield');
    expect(rows.map((r) => r.line)).toContain('Sunk by escorts of Force H.');
  });

  it('says who was taken off by sea and where, when that news stands as a row', () => {
    const g = game();
    const c = card(g, 'GER', () => {
      headline(g, 'war', 'Italy declares war on Germany.', 'ITA');
      headline(g, 'event', "Washington protests at Germany's conquests.", 'GER', undefined, { head: 'Washington protests' });
      headline(g, 'event', 'German troops are lifted off the beaches at Gdynia under fire.', 'GER', undefined, { head: EVACUATED });
    });
    expect(c.rows.map((r) => r.line)).toContain('German troops are lifted off the beaches at Gdynia under fire.');
  });
});
