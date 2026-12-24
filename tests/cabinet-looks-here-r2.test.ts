// The cabinet looks where the army is (government.ts armyRanks, unpraise, toBlame), after two playtests of 24 December
// 2026. The campaign's second look, find 10: in May 1941, with seven British corps in France, "Take Mersa Matruh", and
// "Directive carried out: Take Sidi Barrani" in the month the town was lost again. The Pacific's find J48: in August 1942
// a head wanted over a battle lost in September 1939. Played on the third round's saved war, Britain in November 1940.
import { describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { directiveOdds, GOV, govMonth, govOf, judgeDirective } from '../src/campaign/government';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Corps, Directive, Game, General, GovState, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const SAVE = readFileSync(new URL('../unreal/TheaterCommand/Tools/map_feel/feel3-uk-nov1940.save.json', import.meta.url), 'utf8') as string;
/** The saved war as the 3D game opens it. */
function war(): Game {
  TC().load(SAVE);
  return loadGame((TC().save() as { text: string }).text)!;
}
const at = (g: Game, name: string): Region => g.byName[name];
const field = (r: Region): Corps[] => r.units.filter((c) => c.nat === 'UK' && !c.dead && c.kind !== 'fort');
/** The British cabinet with nothing on its table and its next word due as the month opens. */
function ready(g: Game): GovState {
  const st = govOf(g, 'UK')!;
  delete st.dir; delete st.head; delete st.lastKind;
  st.asked = {};
  st.next = g.turn; st.headNext = 999;
  return st;
}
/** What it asks for on each of these seeds: the dice fall by the war's seed. */
function asks(g0: Game, seeds = 16): string[] {
  const text = saveGame(g0), out = new Set<string>();
  for (let seed = 1; seed <= seeds; seed++) {
    const g = loadGame(text)!;
    g.seed = seed;
    const st = ready(g);
    govMonth(g, 'UK');
    if (st.dir && st.dir.kind === 'take') out.add(st.dir.title);
  }
  return [...out].sort();
}
/** Puts the army of England ashore in France: `n` corps at Cotentin, taken from Germany `ago` months back. */
function ashore(g: Game, n: number, ago: number): Region {
  const beach = at(g, 'Cotentin');
  const home = g.corps.filter((c) => c.nat === 'UK' && !c.dead && c.kind === 'inf' && g.regions[c.reg].owner === 'UK').slice(0, n);
  expect(home).toHaveLength(n);
  for (const c of beach.units) c.dead = true;
  g.corps = g.corps.filter((c) => !c.dead);
  beach.units = [];
  for (const c of home) { g.regions[c.reg].units = g.regions[c.reg].units.filter((x) => x !== c); c.reg = beach.id; c.str = 1; beach.units.push(c); }
  beach.ctrl = 'UK'; beach.prev = 'GER'; beach.since = g.turn - ago;
  return beach;
}

describe('the cabinet asks for a town where his army is', () => {
  it('with the army in Egypt alone it asks for the town before it', () => {
    const g = war();
    expect([g.human, field(at(g, 'El Alamein')).length > 0]).toEqual(['UK', true]);
    expect(asks(g)).toEqual(['Take Mersa Matruh']);
  });

  it('with an army newly landed in France it asks for French towns only, though Mersa Matruh is still in reach', () => {
    const g = war(), before = asks(g);
    ashore(g, 8, 1);
    expect(directiveOdds(g, 'UK', at(g, 'Mersa Matruh').id)).toBeGreaterThan(1);
    const now = asks(g);
    expect(before).toEqual(['Take Mersa Matruh']);
    expect(now).toEqual(['Take Caen']);
  });

  it('a single corps on a far shore does not turn its head: it asks where the most of the army stands', () => {
    const g = war();
    ashore(g, 1, 1);
    expect(asks(g)).toEqual(['Take Mersa Matruh']);
  });

  it('changes the choice of the town and nothing else: its months and its reward are the rules\' own', () => {
    const g = war();
    ashore(g, 8, 1);
    const st = ready(g), D = GOV.directives.take;
    govMonth(g, 'UK');
    const d = st.dir as Directive, more = d.hard ? D.hard.months : 0, mul = d.hard ? D.hard.reward : 1;
    expect(Object.entries(D.months).some(([size, m]) => d.due === g.turn + (m as number) + more && d.capital === Math.round((D.capital as Record<string, number>)[size] * mul))).toBe(true);
  });
});

describe('no praise for a town in the month it was lost again', () => {
  /** Mersa Matruh asked for and taken: the month closes on it, and it is lost, or not, before the next one opens. */
  function month(lost: boolean): { news: string[]; pc: number; pp: number; trust: number } {
    const g = war(), r = at(g, 'Mersa Matruh'), st = ready(g);
    st.next = 999;
    st.dir = { id: g.turn, nat: 'UK', kind: 'take', from: 'UK', region: r.id, issued: g.turn - 1, due: g.turn + 3, capital: 3, money: 4, title: 'Take Mersa Matruh', text: 'The war cabinet wants Mersa Matruh.' } as Directive;
    const was = r.ctrl, h = g.headlines.length;
    r.ctrl = 'UK';
    judgeDirective(g, 'UK');
    expect(g.headlines[h].text).toMatch(/^Directive carried out: Take Mersa Matruh\. The war cabinet's confidence in you rises, and it votes 3 political capital and 400 for the treasury\.$/);
    const pc = g.nations.UK.pc, pp = g.nations.UK.pp;
    if (lost) r.ctrl = was;
    g.turn++;
    govMonth(g, 'UK');
    return { news: g.headlines.slice(h).filter((x) => x.region === r.id).map((x) => x.text), pc: g.nations.UK.pc - pc, pp: g.nations.UK.pp - pp, trust: Math.round(st.trust * 1e6) };
  }
  it('says that it was taken and lost, and the vote stands', () => {
    const lost = month(true), held = month(false);
    expect(lost.news).toEqual(['Mersa Matruh was taken, as the war cabinet asked, and lost again the same month. The cabinet keeps its word and votes 3 political capital and 400 for the treasury, but it has nothing to praise.']);
    expect(held.news).toEqual(["Directive carried out: Take Mersa Matruh. The war cabinet's confidence in you rises, and it votes 3 political capital and 400 for the treasury."]);
    expect([lost.pc, lost.pp]).toEqual([held.pc, held.pp]);
  });
});

describe('the head it wants is one that lost of late', () => {
  /** Two British generals with corps, and a cabinet free to ask: `months` months pass with nothing else due. */
  function asked(records: { ago: number; k: number }[], months = 8): { st: GovState; men: General[]; g: Game } {
    const g = war(), st = ready(g);
    for (const x of g.generals) if (x.nat === 'UK') delete x.rec.lost;
    const men = g.generals.filter((x) => x.nat === 'UK' && x.status === 'active' && x.corps >= 0 && !x.traits.includes('vindicated')).slice(0, records.length);
    records.forEach((r, i) => { men[i].rec.lost = Array.from({ length: r.k }, () => ({ t: g.turn - r.ago, reg: at(g, 'Mersa Matruh').id, odds: 3, att: true })); });
    st.headNext = 0; delete st.blame;
    for (let k = 0; k < months && !st.head; k++) { st.next = g.turn + 99; govMonth(g, 'UK'); if (!st.head) g.turn++; }
    return { st, men, g };
  }
  it('asks for nobody over battles a year old and more, however many', () => {
    expect(GOV.head.recent).toBe(12);
    expect(asked([{ ago: 12, k: 5 }]).st.head).toBeUndefined();
  });
  it('asks for the man of this year before the man with more defeats long ago, and names the month', () => {
    const { st, men, g } = asked([{ ago: 13, k: 5 }, { ago: 1, k: 2 }]);
    expect(st.head?.general).toBe(men[1].id);
    expect(st.head!.lost).toHaveLength(2);
    expect(st.head!.why).toMatch(/^He was thrown back from Mersa Matruh in October 1940, attacking at 3 to 1 and /);
    expect(g.headlines.some((h) => h.text.startsWith(`The war cabinet wants a head: it asks you to dismiss ${men[1].name}. He was thrown back from Mersa Matruh in October 1940`))).toBe(true);
  });
  it('a defeat of the year grows old: the same record asks for nobody twelve months on', () => {
    const { st } = asked([{ ago: 11, k: 2 }], 1), late = asked([{ ago: 11, k: 2 }], 1);
    expect(late.st.head).toEqual(st.head); // (the same war gives the same word)
    const g = war();
    ready(g);
    expect(asked([{ ago: 14, k: 2 }], 12).st.head).toBeUndefined();
  });
});

describe('a war nobody plays has no cabinet to ask anything', () => {
  it('its months leave the war as it was', () => {
    const g = war();
    g.human = null;
    for (const n of Object.values(g.nations)) delete n.gov;
    const was = saveGame(g);
    for (const id of Object.keys(g.nations)) { govMonth(g, id); judgeDirective(g, id); }
    expect(saveGame(g)).toBe(was);
  });
});
