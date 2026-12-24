// One order over the sea (release 2; the campaign playtest of 24 December 2026, find 11: "Lyon has no port: troops are
// shipped from one port to another." So march to Marseille, wait a month, ship; two orders and a month's wait per army).
// What is asked of the rules now, each through the game's own functions:
//
// 1. A right-click on a friendly place over the water is one order: the reach the 3D game asks for lists the place with
//    its months, the plan says the whole way, and the army goes by road, by ship and on by road without another order.
// 2. With no ship free it waits in harbour and says so; two months without one and the order ends, told as marches are.
// 3. A harbour lost, a wrecked harbour or an enemy sea ends it with the reason; a crossing grown dangerous halts it.
// 4. It is a move onto friendly ground and never a landing, it leaves nothing written behind, and asking changes nothing.
import { describe, expect, it } from 'vitest';
import { allied, createGame, moveCost } from '../src/campaign/game';
import { advanceMarches, farGround, forgetMarch, marchOf, marchState, orderSeaMarch, planMarch, planSeaMarch, settleMarches } from '../src/campaign/marches';
import { liftLeft, useLift } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { SEA_DANGER, seaMarchTo } from '../src/campaign/seamarch';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, orderShip, stepAI } from '../src/campaign/turn';
import type { Corps, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Bridge {
  load(text: string): unknown; save(): { text: string };
  view(): { corps: { id: number; reg: number; ap: number; marchTo: number; marchMonths: number }[] };
  reach(ids: number[]): { regions: { id: number }[]; far: number[]; standing: number[]; standingTo: number };
  marchPlan(ids: number[], to: number): { ok: boolean; now: boolean; months: number; road: number[]; line: string };
  railTip(ids: number[], to: number): { no: string };
  move(ids: number[], to: number): { moved: { id: number; path: number[] }[]; note: string };
  endMonth(): { headlines: { text: string; nat: string }[] };
}
const TC = (globalThis as Record<string, unknown>).TC as Bridge;
const ME = 'ITA';
const others = (g: Game): void => { let guard = 0; while (!humanUp(g) && guard++ < 400) stepAI(g); };
/** September 1939, Italy's player at peace with his first month before him: an army in the north, and Libya over the water. */
const START = ((): string => {
  const g = startOpen(createGame(25, ME));
  others(g);
  beginHuman(g);
  return saveGame(g);
})();
const game = (): Game => loadGame(START)!;
const at = (g: Game, name: string): number => g.byName[name].id;
const where = (g: Game, c: Corps): string => g.regions[c.reg].name;
/** A corps of his that stands inland on the mainland with a move left, and the first friendly place over the water with no harbour of its own that one order leads to. */
const inland = (g: Game): Corps => g.corps.find((c) => c.nat === ME && !c.dead && c.kind !== 'fort' && c.town === undefined && !g.regions[c.reg].port && !g.regions[c.reg].overseas && c.ap >= 4)!;
/** The player hands his month over, the others play, and his next month opens with its marches. */
function nextMonth(g: Game, before?: () => void): ReturnType<typeof advanceMarches> {
  settleMarches(g);
  endHuman(g);
  others(g);
  beginHuman(g);
  before?.();
  return advanceMarches(g);
}
const kept = (g: Game): string[] => Object.keys(g.flags).filter((k) => k.startsWith('march') || k.startsWith('hot:'));

describe('one order over the sea', () => {
  it('goes by road to a harbour, by ship, and is there in the months it was promised', () => {
    const g = game(), c = inland(g), to = at(g, 'Tripoli');
    expect(planMarch(g, c, to).ok, 'no road leads there').toBe(false);
    const before = saveGame(g), p = planSeaMarch(g, c, to);
    expect(saveGame(g) === before, 'asking changes nothing').toBe(true);
    const way = p.way!, quay = g.regions[way.quay].name, port = g.regions[way.port].name;
    expect(p.ok).toBe(true);
    expect(g.regions[way.quay].port && g.regions[way.port].port).toBe(true);
    // The harbour is the nearest by road from which ships sail to that port.
    const ground = farGround(g, c);
    for (const [id, w] of ground) if (g.regions[id].port && w.cost < ground.get(way.quay)!.cost) expect(g.regions[id].seas.join() === g.regions[way.quay].seas.join() || seaMarchTo(g, c, to, ground, { quay: id, port: way.port }) === null || seaMarchTo(g, c, to, ground, { quay: id, port: way.port })!.arrives >= way.arrives).toBe(true);
    expect(p.line).toMatch(new RegExp(`^By road to ${quay}(?: this month|, there in (?:a month|about \\d+ months)), then by ship to ${port}: about (?:a month|${p.months} months)\\.$`));
    const o = orderSeaMarch(g, c, to);
    expect(o).toMatchObject({ kept: true, why: '', words: p.line });
    expect(marchOf(g, c)).toBe(to);
    let months = 0;
    while (where(g, c) !== 'Tripoli' && months < 12) { expect(marchState(g, c)!.months).toBeGreaterThanOrEqual(1); nextMonth(g); months++; }
    expect(where(g, c)).toBe('Tripoli');
    expect(months, 'as long as it was told: this month and so many more').toBe(way.arrives);
    expect(kept(g), 'nothing is left written down').toEqual([]);
    expect(g.headlines.some((h) => h.nat === ME && h.text === `${c.name} has arrived at Tripoli.`)).toBe(true);
  }, 120000);

  it('the 3D game is offered the place, told the whole way, and gives the order with the click it has', () => {
    const g = game(), id = inland(g).id;
    TC.load(START);
    const reach = TC.reach([id]);
    // A place inland behind a port of his over the water: by road, by ship, and on by road.
    const far = new Map<number, number>();
    for (let i = 0; i < reach.far.length; i += 2) far.set(reach.far[i], reach.far[i + 1]);
    const ground = farGround(g, g.corps.find((c) => c.id === id)!);
    const over = [...far].filter(([r]) => !ground.has(r));
    expect(over.length).toBeGreaterThan(0);
    for (const [r, months] of over) expect(TC.marchPlan([id], r)).toMatchObject({ ok: true, months });
    const behind = over.find(([r]) => !g.regions[r].port)!, plan = TC.marchPlan([id], behind[0]);
    expect(plan.line).toMatch(new RegExp(`then by ship to .+, and on by road to ${g.regions[behind[0]].name}: about \\d+ months\\.`));
    expect(plan.road[plan.road.length - 1]).toBe(behind[0]);
    // The pointer's slip over such a place has the same sentence, where it said why no train goes there.
    expect(TC.railTip([id], behind[0]).no).toBe(plan.line);
    const done = TC.move([id], behind[0]);
    expect(done.note).toContain(plan.line);
    expect(done.note).toMatch(/ Any other order ends the march\.$/);
    const mine = (): { reg: number; marchTo: number; marchMonths: number } => TC.view().corps.find((c) => c.id === id)!;
    expect(mine()).toMatchObject({ marchTo: behind[0], marchMonths: plan.months - 1 });
    expect(TC.reach([id])).toMatchObject({ standingTo: behind[0] });
    for (let k = 1; k < plan.months + 1 && mine().reg !== behind[0]; k++) TC.endMonth();
    expect(mine()).toMatchObject({ reg: behind[0], marchTo: -1 });
  }, 120000);

  it('waits in harbour for a ship and says so, then halts when none has been free for two months', () => {
    const g = game(), c = inland(g), to = at(g, 'Tripoli');
    orderSeaMarch(g, c, to);
    const quay = g.flags[`marchQuay:${c.id}`] - 1, name = g.regions[quay].name, full = (): void => useLift(g, ME, liftLeft(g, ME));
    let guard = 0;
    while (c.reg !== quay && guard++ < 8) nextMonth(g);
    const first = nextMonth(g, full);
    expect(first.told.map((x) => x.note)).toEqual([`${c.name} waits at ${name} for a ship to Tripoli: all your shipping is in use this month. It keeps its orders and tries again next month.`]);
    expect(marchOf(g, c)).toBe(to);
    const then = nextMonth(g, full);
    expect(then.ended).toMatchObject([{ why: 'closed', corps: c.id, note: `${c.name} has halted at ${name} on its march to Tripoli: no ship has been free to take it for two months. It waits for orders.` }]);
    expect(kept(g)).toEqual([]);
    // And one month without a ship costs that month and no more.
    orderSeaMarch(g, c, to);
    forgetMarch(g, [c.id]);
  }, 120000);

  it('ends with the reason when its port is lost, or his ships', () => {
    const lost = game(), a = inland(lost);
    orderSeaMarch(lost, a, at(lost, 'Tripoli'));
    // (Tripoli changes hands while the corps is on the road.)
    const out = nextMonth(lost, () => { lost.regions[at(lost, 'Tripoli')].ctrl = 'UK'; });
    expect(out.ended).toMatchObject([{ why: 'closed', arrived: false }]);
    expect(kept(lost)).toEqual([]);
    const wreck = game(), b = inland(wreck), to = at(wreck, 'Tripoli');
    orderSeaMarch(wreck, b, to);
    const at2 = wreck.flags[`marchQuay:${b.id}`] - 1;
    let guard = 0;
    while (b.reg !== at2 && guard++ < 8) nextMonth(wreck);
    // (Every ship that could sail is gone: the reason is his fleet's, not the road's.)
    const none = nextMonth(wreck, () => { wreck.nations[ME].sealift = 0; });
    expect(none.ended.map((x) => x.note)).toEqual([`${b.name} has halted at ${wreck.regions[at2].name} on its march to Tripoli: you have no ships left to carry an army. It waits for orders.`]);
  }, 120000);

  it('halts in harbour when the crossing has become dangerous since the order was given, and sails where he knew it', () => {
    const g = game(), c = inland(g), to = at(g, 'Tripoli');
    orderSeaMarch(g, c, to);
    const quay = g.flags[`marchQuay:${c.id}`] - 1;
    let guard = 0;
    while (c.reg !== quay && guard++ < 8) nextMonth(g);
    // British destroyers gather off his harbour and off the coast he is bound for, one more in each sea at a time, until the
    // game's own mark for a dangerous crossing is reached; as the month opens, before anybody has given an order.
    let words = '';
    const gather = (): void => {
      g.nations[ME].atWar.push('UK'); g.nations.UK.atWar.push(ME);
      const seas = [...new Set([...g.regions[quay].seas, ...g.regions.filter((r) => r.ctrl === ME && r.port && r.overseas).flatMap((r) => r.seas)])], theirs = g.fleets.filter((f) => f.nat === 'UK').slice(0, seas.length);
      for (let k = 1; k < 200 && !words; k++) {
        theirs.forEach((f, i) => { f.zone = seas[i]; f.stance = 'patrol'; for (const s of Object.keys(f.ships) as (keyof typeof f.ships)[]) f.ships[s] = 0; f.ships.dd = k; });
        const m = seaMarchTo(g, c, to, farGround(g, c));
        if (m && m.risk >= SEA_DANGER) words = String(Math.round(m.risk * 100));
      }
    };
    const out = nextMonth(g, gather);
    expect(words, 'the case is there to be judged').not.toBe('');
    expect(out.ended).toMatchObject([{ why: 'enemy', corps: c.id }]);
    expect(out.ended[0].note).toBe(`${c.name} has halted at ${where(g, c)} on its march to Tripoli: the crossing to Tripoli has become dangerous, about ${words} in 100 of the men would be caught at sea. It waits for orders.`);
    expect(c.reg).toBe(quay);
    // Ordered now, he is told of the danger first, and it goes.
    const p = planSeaMarch(g, c, to);
    expect(p.line).toContain(`The crossing is dangerous: about ${words} in 100 of the men would be caught at sea by enemy ships and aircraft.`);
    expect(orderSeaMarch(g, c, to).moved).toBe(1);
    expect(where(g, c)).toBe('Tripoli');
  }, 120000);

  it('is never a landing: enemy and neutral shores take no such order, nor does a place a road leads to', () => {
    const g = game(), c = inland(g);
    for (const r of g.regions) {
      if (allied(g, ME, r.ctrl)) continue;
      expect(planSeaMarch(g, c, r.id).ok).toBe(false);
    }
    const near = [...farGround(g, c).keys()].find((id) => id !== c.reg)!;
    expect(planSeaMarch(g, c, near).ok).toBe(false);
    expect(moveCost(g, c, g.regions[near])).toBeGreaterThan(0);
    // An army already in harbour with its whole month before it sails at once, as BY SEA would send it.
    const p = planSeaMarch(g, c, at(g, 'Tripoli'));
    const twin = game(), d = twin.corps.find((x) => x.id === c.id)!;
    d.reg = p.way!.quay; twin.regions[c.reg].units = twin.regions[c.reg].units.filter((x) => x !== d); twin.regions[d.reg].units.push(d);
    const q = planSeaMarch(twin, d, at(twin, 'Tripoli'));
    expect(q.line).toBe(`By ship from ${where(twin, d)} to Tripoli this month.`);
    expect(q.way!.risk).toBeLessThan(SEA_DANGER);
    expect(orderSeaMarch(twin, d, at(twin, 'Tripoli'))).toMatchObject({ kept: false, moved: 1 });
    expect(where(twin, d)).toBe('Tripoli');
    expect(liftLeft(twin, ME)).toBe(twin.nations[ME].sealift - 1);
    expect(orderShip(twin, d, p.way!.quay), 'its month is spent').toBe(false);
  }, 120000);
});
