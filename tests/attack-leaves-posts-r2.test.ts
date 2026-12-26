// Release 2, 25 December 2026: an attack leaves the armies he posted where they are.
//
// An attack card opens on the best attack to be had: "The staff has brought in every corps the roads will carry" (Version
// 63, openingForce). Every corps that fights follows up onto the ground it wins. So a right-click with one army took a
// neighbour he had told to HOLD THIS LINE off its post, unasked, and with it the troops he had promised an ally at the war
// table. The presses of MOVE THE ARMY have left both alone since their first version; the card now does the same.
//
// 1. The staff brings in neither (turn.ts toldToStay), and says whom it left and why.
// 2. They go on his own order: picked by hand, or by "send everyone", and that offer says what it would do to them.
// 3. An army told to hold only because nothing was worth doing there (round.ts lullKey) is no post of his: it joins in.
import { describe, expect, it } from 'vitest';
import { addCorps, atWar, createGame, ensureSupply, setWar } from '../src/campaign/game';
import { council } from '../src/campaign/meeting';
import { boundBy } from '../src/campaign/promised';
import { holdArmy, lullKey, postedByHim } from '../src/campaign/round';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, openingForce, stepAI, toldToStay } from '../src/campaign/turn';
import type { Corps, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Card { ids: number[]; pickedIds: number[]; opened: string; mass: string; massIds: number[] }
const at = (g: Game, name: string): Region => g.byName[name];
/** Romania's own month at war with Yugoslavia (tests/seat-kept-r2): an enemy corps at Oltenia, his armies at Transylvania and the Banat beside it, and what else is named. */
const staged = (more: [string, string, number][] = []): Game => {
  const g = startOpen(createGame(7, 'ROM'));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  if (!atWar(g, 'ROM', 'YUG')) setWar(g, 'ROM', 'YUG');
  for (const c of [...g.corps]) if (c.nat === 'ROM' || c.nat === 'YUG') { const r = g.regions[c.reg]; c.dead = true; r.units = r.units.filter((u) => u !== c); if (r.garr) r.garr = r.garr.filter((u) => u !== c); }
  at(g, 'Oltenia').ctrl = 'YUG';
  addCorps(g, 'YUG', 'Test Army', 'inf', 3, 'Oltenia', {});
  for (const [name, where, divs] of [['4th Army', 'Transylvania', 2], ['5th Army', 'Banat', 3], ...more] as [string, string, number][]) addCorps(g, 'ROM', name, 'inf', divs, where, {});
  ensureSupply(g);
  return g;
};
const army = (g: Game, name: string): Corps => g.corps.find((c) => !c.dead && c.nat === 'ROM' && c.name === name)!;
const names = (cs: Corps[]): string[] => cs.map((c) => c.name).sort();
const card = (g: Game, picked: string[], open = true): Card => { TC.load(saveGame(g)); return TC.previewAttack(picked.map((n) => army(g, n).id), at(g, 'Oltenia').id, open) as Card; };

describe('an army told to hold its line', () => {
  it('is not brought in by the staff; one picked by hand goes', () => {
    const g = staged();
    expect(names(openingForce(g, [army(g, '4th Army')], at(g, 'Oltenia')).corps)).toEqual(['4th Army', '5th Army']);
    expect(holdArmy(g, at(g, 'Banat').id, true)).toBe(1);
    expect(postedByHim(g, army(g, '5th Army'))).toBe(true);
    expect(toldToStay(g, [army(g, '4th Army')], at(g, 'Oltenia'))).toEqual([{ c: army(g, '5th Army'), word: false }]);
    expect(openingForce(g, [army(g, '4th Army')], at(g, 'Oltenia'))).toEqual({ corps: [army(g, '4th Army')], widened: false });
    expect(names(openingForce(g, [army(g, '5th Army')], at(g, 'Oltenia')).corps)).toEqual(['4th Army', '5th Army']);
    // The order taken back, it joins in again.
    holdArmy(g, at(g, 'Banat').id, false);
    expect(names(openingForce(g, [army(g, '4th Army')], at(g, 'Oltenia')).corps)).toEqual(['4th Army', '5th Army']);
  });

  it('the card shows the picked army alone, and the offer to send everyone says whom it takes off its line', () => {
    const g = staged();
    holdArmy(g, at(g, 'Banat').id, true);
    const c = card(g, ['4th Army']);
    expect(c.ids).toEqual([army(g, '4th Army').id]);
    expect([c.pickedIds, c.opened]).toEqual([[], '']);
    expect(c.mass).toMatch(/^One more corps stands within reach\. /);
    expect(c.mass.endsWith(' That would take your army in the Banat off the line you told it to hold.')).toBe(true);
    const all = TC.previewAttack(c.massIds, at(g, 'Oltenia').id, false) as Card;
    expect([...all.ids].sort()).toEqual([army(g, '4th Army').id, army(g, '5th Army').id].sort());
    expect(all.mass).toBe('');
  });

  it('where the staff brings in others, its sentence names the army it left', () => {
    const g = staged([['3rd Army', 'Bucharest', 4]]);
    holdArmy(g, at(g, 'Banat').id, true);
    const c = card(g, ['4th Army']);
    expect([...c.ids].sort()).toEqual([army(g, '3rd Army').id, army(g, '4th Army').id].sort());
    expect(c.opened.startsWith('The staff has brought in every corps the roads will carry, except your army in the Banat, which you told to hold its line. 2 corps go in at ')).toBe(true);
    // With an enemy beside the city its army stays as well: two sentences.
    at(g, 'Ploiesti').ctrl = 'YUG';
    addCorps(g, 'YUG', 'Second Army', 'inf', 6, 'Ploiesti', {});
    addCorps(g, 'ROM', '6th Army', 'inf', 3, 'Transylvania', {});
    ensureSupply(g);
    const d = card(g, ['4th Army']);
    expect(d.opened).toMatch(/^The staff has brought in every corps the roads will carry, except your army in Bucharest: it holds your capital, .+ Your army in the Banat stays too, as you ordered\.$/);
    expect(d.mass).toMatch(/ That would take your army out of Bucharest, your capital, .+ That would also take your army in the Banat off the line you told it to hold\.$/);
    // The capital's army told to hold as well: named once, for the city's sake.
    holdArmy(g, at(g, 'Bucharest').id, true);
    const e = card(g, ['4th Army']);
    expect(e.opened).toBe(d.opened);
    expect(e.mass.match(/Bucharest/g)).toHaveLength(1);
  });

  it('a hold given only because nothing was worth doing there is no post: that army joins in as before', () => {
    const g = staged();
    holdArmy(g, at(g, 'Banat').id, true);
    g.flags[lullKey(army(g, '5th Army').id)] = (at(g, 'Banat').id + 1) * 2 + 1;
    expect(postedByHim(g, army(g, '5th Army'))).toBe(false);
    expect(names(openingForce(g, [army(g, '4th Army')], at(g, 'Oltenia')).corps)).toEqual(['4th Army', '5th Army']);
  });

  it('nor are the troops he promised an ally in that place, as many as he promised; and the offer to send everyone says so', () => {
    const g = staged();
    g.flags.warmeeting = 1;
    council(g).pledges.push({ id: council(g).next++, by: 'ROM', deal: 1, made: g.turn, first: g.turn, last: g.turn + 3, kind: 'hold', to: 'GER', at: at(g, 'Banat').id, n: 1 });
    expect([...boundBy(g).keys()]).toEqual([army(g, '5th Army').id]);
    expect(toldToStay(g, [army(g, '4th Army')], at(g, 'Oltenia'))).toEqual([{ c: army(g, '5th Army'), word: true }]);
    expect(openingForce(g, [army(g, '4th Army')], at(g, 'Oltenia')).widened).toBe(false);
    const c = card(g, ['4th Army']);
    expect(c.ids).toEqual([army(g, '4th Army').id]);
    expect(c.mass.endsWith(' That would take away the troops you promised an ally in the Banat.')).toBe(true);
    // Beside an army on its line, both in one breath.
    const h = staged([['3rd Army', 'Bucharest', 4]]);
    h.flags.warmeeting = 1;
    council(h).pledges.push({ id: council(h).next++, by: 'ROM', deal: 1, made: h.turn, first: h.turn, last: h.turn + 3, kind: 'hold', to: 'GER', at: at(h, 'Banat').id, n: 1 });
    holdArmy(h, at(h, 'Bucharest').id, true);
    expect(card(h, ['4th Army']).mass.endsWith(' That would take your army at Bucharest off the line you told it to hold. That would also take away the troops you promised an ally in the Banat.')).toBe(true);
  });

  it('asking writes nothing', () => {
    const g = staged();
    holdArmy(g, at(g, 'Banat').id, true);
    const before = saveGame(g);
    toldToStay(g, [army(g, '4th Army')], at(g, 'Oltenia'));
    openingForce(g, [army(g, '4th Army')], at(g, 'Oltenia'));
    expect(saveGame(g)).toBe(before);
  });
});
