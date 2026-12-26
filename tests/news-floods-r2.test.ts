// One line for a flood of news (the campaign playtest of 24 December 2026, find 6): in October 1940 Germany read twenty
// lines "Your patience with Argentina is half gone" and twenty "Argentina mans its frontier", one a country. Three
// countries or more with the same news in a month are one line that counts them; one or two keep their own sentences.
// The war's own list, which a save keeps, is not touched.
import { describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { BARGAINS, bargainsMonth } from '../src/campaign/bargains';
import { foldFloods } from '../src/campaign/newsfold';
import { loadGame, saveGame } from '../src/campaign/save';
import { watchMonth } from '../src/campaign/watch';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface End { headlines: { kind: string; text: string; nat: string | null }[]; events: { text: string }[]; month: { home: { text: string; tip: string }[]; elsewhere: { text: string; tip: string }[] } | null }
const game = (): Game => loadGame((TC().save() as { text: string }).text)! as Game;
const SHIP: string[] = [];
const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
function start(human: string): void {
  const door = TC().starts() as { level: string; depth: string };
  TC().start({ human, view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, ship: SHIP });
  TC().r2Ship(SHIP);
}
const SELL = /^.+ is selling .+ for a year\. Click the brass letter over .+ to make your offer this month\.$/;
const HALF = /^Your patience with .+ is half gone: .+ go(es)? to your enemies\.$/;
const LOST = /^Germany has lost patience with .+: .+ go(es)? to its enemies\.$/;
const OLD = /^.+ has bought .+ from the old stocks of .+, to arrive in .+\. (Your army on its border did not go unnoticed|It is arming against you with what it can get)\.$/;
const WATCH = /^.+ mans its frontier: a watch is kept on every road in\.$/;
/** The month's own lines of one kind, as the war keeps them. */
const kept = (g: Game, re: RegExp): string[] => g.headlines.filter((h) => h.turn === g.turn && re.test(h.text)).map((h) => h.text);

describe('a flood of one-line news is one line', () => {
  it('the sales of the war\'s first autumn, then the patience and the watches, through the player\'s own months', () => {
    start('GER');
    const e = TC().endMonth() as End;
    const sales = kept(game(), SELL);
    expect(sales.length).toBeGreaterThan(4); // (the war keeps every line)
    expect(e.headlines.filter((h) => SELL.test(h.text))).toEqual([]);
    const sale = e.headlines.filter((h) => / are selling their goods for a year: /.test(h.text));
    expect(sale.length).toBe(1);
    expect(sale[0].text).toMatch(new RegExp(`^[A-Z][a-z-]+ neutral countries are selling their goods for a year: [^.]+ and ${sales.length - 3} more\\. Click the brass letter over a capital on the map to make an offer there this month\\.$`));
    expect(sale[0].nat).toBe('GER');
    // The month card says it once at home, and its hover names every country.
    const home = e.month!.home.filter((x) => /selling/.test(x.text));
    expect(home.length).toBe(1);
    expect(home[0].tip.split(':')[1].split(/, | and /).length).toBe(sales.length);
    // (With Quick building's money at home, three small countries buy old fighters in the same month: one line too, so
    // that the season's sales keep their place on the card.)
    const armed = game().headlines.filter((h) => h.nat === 'GER' && OLD.test(h.text)); // (bought in the month that closed)
    expect(armed.length).toBeGreaterThanOrEqual(3);
    expect(e.headlines.filter((h) => OLD.test(h.text))).toEqual([]);
    expect(e.headlines.filter((h) => /old arms abroad/.test(h.text)).map((h) => h.text)).toEqual([expect.stringMatching(/^[A-Z][a-z-]+ neutral countries have bought old arms abroad, because your armies stand on their borders: .+ and .+\.$/)]);

    TC().endMonth();
    // Every seller that feeds an enemy comes to the half of Germany's patience in one month.
    let g = game();
    const half = BARGAINS.patience.half, feeds = Object.keys(g.bargains!.patience).filter((k) => k.startsWith('GER:'));
    expect(feeds.length).toBeGreaterThan(3);
    for (const k of feeds) g.bargains!.patience[k] = half + 1;
    expect(TC().load(saveGame(g))).toBeTruthy();
    const m = TC().endMonth() as End;
    g = game();
    const losing = kept(g, HALF), watches = kept(g, WATCH);
    expect(losing.length).toBeGreaterThan(3);
    expect(watches.length).toBeGreaterThan(3);
    const one = m.headlines.filter((h) => /patience/.test(h.text) && h.nat === 'GER');
    expect(one.length).toBe(1);
    expect(one[0].text).toMatch(/^Your patience with [a-z-]+ neutral countries is half gone, because they sell to your enemies: .+ (and|more)\b.*\.$/);
    const men = m.headlines.filter((h) => /frontier/.test(h.text));
    expect(men.length).toBe(1);
    expect(men[0].text).toMatch(/^[A-Z][a-z-]+ neutral countries man their frontiers and keep a watch on every road in: .+\.$/);
    expect(m.month!.elsewhere.filter((x) => /frontier/.test(x.text)).length).toBeLessThanOrEqual(1);
    expect(m.events.filter((x) => /frontier/.test(x.text)).length).toBeLessThanOrEqual(1);

    // And the month their patience is gone.
    for (const k of Object.keys(g.bargains!.patience)) if (k.startsWith('GER:')) g.bargains!.patience[k] = 1;
    expect(TC().load(saveGame(g))).toBeTruthy();
    const z = TC().endMonth() as End;
    expect(kept(game(), LOST).length).toBeGreaterThan(3);
    const gone = z.headlines.filter((h) => /lost patience/.test(h.text));
    expect(gone.length).toBe(1);
    expect(gone[0].text).toMatch(/^Germany has lost patience with [a-z-]+ neutral countries, because they sell to its enemies: .+\.$/);
  }, 240000);

  it('leaves one or two as they are, and the lines that come in are not changed', () => {
    start('GER');
    TC().endMonth(); TC().endMonth();
    const g = game();
    const feeds = Object.keys(g.bargains!.patience).filter((k) => k.startsWith('GER:')).slice(0, 2);
    g.turn++;
    for (const k of Object.keys(g.bargains!.patience)) g.bargains!.patience[k] = 100;
    for (const k of feeds) g.bargains!.patience[k] = BARGAINS.patience.half + 1;
    const at = g.headlines.length;
    bargainsMonth(g);
    watchMonth(g);
    const lines = g.headlines.slice(at), was = JSON.stringify(lines);
    expect(lines.filter((h) => HALF.test(h.text)).length).toBe(2);
    const read = foldFloods(g, lines);
    expect(read.filter((h) => HALF.test(h.text)).map((h) => h.text)).toEqual(lines.filter((h) => HALF.test(h.text)).map((h) => h.text));
    expect(JSON.stringify(lines)).toBe(was);
    // With no flood in it the list is the very list that came in.
    const two = lines.filter((h) => HALF.test(h.text));
    expect(foldFloods(g, two)).toBe(two);
  }, 240000);

  it('folds the lines of a war saved before the goods took their own verb ("goes" for all, ", whose")', () => {
    start('GER');
    const g = game();
    // (Data that does not ship: the sentences as bargains.ts wrote them until 24 December 2026, which a saved war keeps.)
    const names = ['Sweden', 'Spain', 'Turkey', 'Brazil'];
    const line = (text: string): (typeof g.headlines)[number] => ({ turn: g.turn, week: g.week, kind: 'info', nat: 'GER', text });
    const half = names.map((n) => line(`Your patience with ${n} is half gone: its ${n === 'Sweden' ? 'Swedish iron ore' : 'exports'} goes to your enemies.`));
    const gone = names.map((n) => line(`Germany has lost patience with ${n}, whose exports goes to its enemies.`));
    const read = foldFloods(g, [...half, ...gone]);
    expect(read.map((h) => h.text)).toEqual([
      // (named first: the country whose goods have a name of their own, then by what their ground is worth)
      'Your patience with four neutral countries is half gone, because they sell to your enemies: Sweden, Brazil, Spain and Turkey.',
      'Germany has lost patience with four neutral countries, because they sell to its enemies: Brazil, Spain, Sweden and Turkey.',
    ]);
  });

  it('tells one line for the air units that lose the same airfield, and only his own on the strip of the month', () => {
    // (The late wars of 26 December 2026: eight of the strip's twelve lines were other countries' air groups on the move.)
    start('SOV');
    const g = game(), MOVES = / (falls?) back to airfields in /;
    const paris = g.regions.findIndex((r) => r.name === 'Paris');
    expect(g.regions[paris].ctrl).toBe('FRA');
    const of = (nat: string, n: number): typeof g.airFleets => g.airFleets.filter((f) => f.nat === nat).slice(0, n);
    expect([of('GER', 3).length, of('SOV', 1).length]).toEqual([3, 1]);
    for (const f of [...of('GER', 3), ...of('SOV', 1)]) f.base = paris;
    expect(TC().load(saveGame(g))).toBeTruthy();
    const m = TC().endMonth() as End;
    const read = (nat: string): string[] => m.headlines.filter((h) => h.nat === nat && MOVES.test(h.text)).map((h) => h.text);
    expect(read('GER')).toHaveLength(1);
    expect(read('GER')[0]).toMatch(/^With Paris lost, three air units fall back to airfields in .+\.$/);
    expect(read('SOV')).toHaveLength(1);
    expect(read('SOV')[0]).toMatch(/^With Paris lost, .+ falls back to airfields in .+\.$/);
    expect(m.events.filter((x) => MOVES.test(x.text)).map((x) => x.text)).toEqual(read('SOV'));
    // (the war's own list keeps a line for each)
    expect(game().headlines.filter((h) => h.nat === 'GER' && MOVES.test(h.text))).toHaveLength(3);
  }, 240000);
});
