// Two rules together (release 2): what an ally's staff says it can attack (meeting.ts, war-meeting-r2.test.ts), and "Every
// front has a commander" (sidewar.ts, side-war-r2.test.ts), which gives an army that stands apart across the sea a staff
// of its own. An attack asked of that army is weighed and prepared by that staff, not as a stretch of the main front. The
// gate: with the commanders off the staffs are the ones there were; and asking writes nothing.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });

import { afterEach, describe, expect, it } from 'vitest';
import { attackWatch, staffsOf } from '../src/campaign/ai';
import { addCorps, atWar, createGame, declareWar } from '../src/campaign/game';
import { saveGame } from '../src/campaign/save';
import { SIDE_FIRST, setSideWar, sideWarWatch } from '../src/campaign/sidewar';
import { startOpen } from '../src/campaign/staff';
import { fieldCtrl } from '../src/campaign/siege';
import * as M from '../src/campaign/meeting';
import { openPledges } from '../src/campaign/pledges';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game, PledgeTerm } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const SOUTH = ['Oslo', 'Sorlandet', 'Bergen', 'Oppland'], SIDE = `:t${SIDE_FIRST}`;
const up = (g: Game): void => { for (let k = 0; !humanUp(g) && k < 300; k++) stepAI(g); expect(humanUp(g)).toBe(true); beginHuman(g); };
/** The first day's chart, Italy the player's and in the war beside Germany. Germany holds the south of Norway with four corps; one weak Norwegian division is left, at Trondheim, and the Red Army at war with Germany stands in Finland, so Norway's north hangs together with the Russian front. */
const norway = (on: boolean): Game => {
  const g = startOpen(createGame(3, 'ITA'));
  const war = (a: string, b: string): void => { const t = g.turn; if (!atWar(g, a, b)) declareWar(g, a, b); g.turn = t; };
  war('GER', 'NOR'); war('GER', 'SOV'); war('ITA', 'NOR'); war('ITA', 'SOV');
  for (const c of g.corps) if (['NOR', 'FIN', 'POL'].includes(c.nat)) c.dead = true;
  g.corps = g.corps.filter((c) => !c.dead);
  for (const r of g.regions) { r.units = r.units.filter((u) => !u.dead); if (r.owner === 'FIN') r.ctrl = 'SOV'; else if (r.owner === 'POL') r.ctrl = 'GER'; }
  for (const x of SOUTH) { const r = g.byName[x]; r.ctrl = 'GER'; r.cap = false; for (const c of [addCorps(g, 'GER', `side ${x}`, 'inf', 3, x, {})]) c.hold = false; }
  addCorps(g, 'NOR', 'last', 'inf', 1, 'Trondheim', {});
  M.setMeeting(g, true);
  if (on) expect(setSideWar(g, true)).toBe(true);
  up(g);
  return g;
};
const north = (g: Game) => M.readingOf(g, 'GER').blows.filter((b) => b.target.owner === 'NOR');

afterEach(() => { sideWarWatch.tell = null; attackWatch.tell = null; });

describe('An ally asked about its army across the sea', () => {
  it('with the commanders off, the staffs are the ones there were, and Norway is a stretch of the main front', () => {
    const g = norway(false);
    expect(staffsOf(g, 'GER').map((s) => s.where)).toEqual(['']);
    expect(north(g).length).toBeGreaterThan(0);
    for (const b of north(g)) expect(b.where).toBe('');
  });

  it('on, the army in Norway answers by its own staff, by the strength it has there, and asking writes nothing', () => {
    const g = norway(true), before = saveGame(g), staffs = staffsOf(g, 'GER');
    expect(staffs.map((s) => s.where)).toEqual(['', SIDE]);
    const ground = staffs[1].scope!;
    expect(ground.has(g.byName['Oslo'].id)).toBe(true);
    // (Each place is one staff's business: none on the army's ground is the main staff's as well.)
    const all = M.readingOf(g, 'GER').blows;
    expect(new Set(all.map((b) => b.target.id)).size).toBe(all.length);
    for (const b of all) expect(b.where === SIDE, b.target.name).toBe(ground.has(b.target.id));
    expect(north(g).length).toBeGreaterThan(0);
    for (const b of north(g)) expect(b.where).toBe(SIDE);
    // (Its strength is weighed against what stands in front of it, not against the Red Army.)
    const own = north(g)[0], main = all.find((b) => b.where === '')!;
    expect(main).toBeDefined();
    expect(own.near).toBeGreaterThan(main.near);
    expect(saveGame(g)).toBe(before);
  });

  it("the player's own country has no such staffs: his armies are his", () => {
    const g = norway(true);
    (g as { human: string | null }).human = 'GER';
    expect(staffsOf(g, 'GER').some((s) => s.where === SIDE)).toBe(false);
  });

  it('an attack it promises there is made by that army, and its word is not broken', () => {
    const g = norway(true), to = north(g)[0].target, x: PledgeTerm = { kind: 'strike', at: to.id, enemy: fieldCtrl(g, to), by: M.soonest(g, 'GER') };
    const a = M.answer(g, 'GER', [x], []);
    expect(a.yes || a.price, a.words).toBeTruthy();
    expect(M.shake(g, 'GER', [x], a.yes ? [] : a.price ?? [])).not.toBeNull();
    const v = openPledges(g, 'GER').find((q) => q.kind === 'strike')!;
    const hit: string[] = [];
    attackWatch.tell = (e) => { if (e.nat === 'GER' && e.target && e.sent) hit.push(e.target.name); };
    for (let k = 0; k < 4 && !v.end; k++) { endHuman(g); up(g); }
    expect(hit).toContain(to.name);
    // (Its offensive is under way there, so the place may fall before the month it named: then the promise falls away.)
    expect(['kept', 'off']).toContain((g.council?.pledges ?? []).find((q) => q.id === v.id)?.end);
  });
});
