// The landing forces of the southern army of a player's Japan wait on their quays (roads.ts, seatHook.waits). The
// newcomer's night playtest of 26 December 2026: the army was ordered to gather in October 1940, and by June 1941 the
// presses SEND THEM BY SEA, SEND n CORPS UP and ATTACK AT n PLACES had marched the 5th, 16th, 18th and 48th Divisions to Tsunyi, Ankang,
// Pichieh and Pingliang, months from any harbor, while the page said "gathered" and "formed".
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own modules, as the other tests take them
import { readFileSync } from 'node:fs';
// @ts-ignore
import { gunzipSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';
import { attacksNow } from '../src/campaign/goodattacks';
import { seatHook } from '../src/campaign/musterhooks';
import { frontNow } from '../src/campaign/openground';
import { planReserves } from '../src/campaign/reserves';
import { planSea } from '../src/campaign/seareserves';
import { seatGoals, seatOrder } from '../src/campaign/roads';
import { waitsToSail } from '../src/campaign/round';
import { loadGame } from '../src/campaign/save';
import type { Corps, Game } from '../src/campaign/types';

const war = (): Game => loadGame(gunzipSync(readFileSync('unreal/TheaterCommand/Tools/pacific_run/saves/jap-1940-03-southern-army-gathered.json.gz')).toString())!;
const forces = (g: Game): Corps[] => (seatGoals(g)?.goals ?? []).flatMap((x) => (x.corps ? [x.corps] : []));
/** Every corps a press for many would give an order: sent up by road or by sea, sent to attack, sent into open ground. */
const taken = (g: Game): Set<number> => new Set([
  ...(planSea(g, planReserves(g))?.goals ?? []).flatMap((x) => x.send.map((w) => w.c.id)),
  ...(planReserves(g)?.goals ?? []).flatMap((x) => x.send.map((w) => w.c.id)),
  ...attacksNow(g).flatMap((x) => x.corps),
  ...frontNow(g, undefined, true).goals.flatMap((x) => x.go),
]);

describe('the southern army waits for its crossing', () => {
  it('no press for many takes a landing force from its quay', () => {
    const g = war(), on = forces(g).filter((c) => waitsToSail(g, c));
    expect(on.length).toBeGreaterThan(3);
    const sent = taken(g);
    expect(on.filter((c) => sent.has(c.id)).map((c) => c.name)).toEqual([]);
    const stays = planReserves(g)!.now.stays.filter((x) => x.why === 'plan').flatMap((x) => x.corps);
    expect(stays.length).toBeGreaterThan(0);
  }, 120000);

  it('without the rule the presses take them, and an order that is taken back frees them', () => {
    const g = war(), on = forces(g).filter((c) => waitsToSail(g, c)), had = seatHook.waits;
    seatHook.waits = null;
    try { const sent = taken(g); expect(on.some((c) => sent.has(c.id))).toBe(true); } finally { seatHook.waits = had; }
    expect(seatOrder(g, 'stop').ok).toBe(true);
    expect(on.some((c) => waitsToSail(g, c))).toBe(false);
  }, 120000);

  it('a force away from the sea, and one whose places are all his, waits for nothing', () => {
    const g = war(), goals = seatGoals(g)!.goals.filter((x) => x.corps && waitsToSail(g, x.corps));
    const inland = g.regions.find((r) => r.ctrl === 'JAP' && !r.seas.length)!, a = goals[0].corps!, from = a.reg;
    a.reg = inland.id;
    expect(waitsToSail(g, a)).toBe(false);
    a.reg = from;
    expect(waitsToSail(g, a)).toBe(true);
    for (const nm of goals[0].to) g.byName[nm].ctrl = 'JAP';
    expect(waitsToSail(g, a)).toBe(false);
  }, 120000);
});
