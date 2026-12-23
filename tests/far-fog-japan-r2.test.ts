// Japan's war plans under the staff's fog (release 2; Brian, 16 December 2026: computer countries "go off what they
// can see or know with spies or intel from their allies", with no "advantage vs the player" and "the same type of fog
// of war impact"). Japan's staff weighs its roads to war (roads.ts) and asks whether its landings would hold
// (readiness.ts). Until now both read the true map: every British and American corps, wherever it stood. With 'The
// enemy under your fog' on (staffknows.ts, g.flags.staffFog) they read what Japan's side sees and has reports of, and
// what it reckons of the rest from what anyone may know.
//
// Here, on the whole-world map in its first month, nobody seated:
//   - with the switch off the two read the true map as before (the old reading of "tied down elsewhere" is kept here
//     line for line as the measure, and a garrison Japan cannot see still turns its staff back);
//   - with it on, what stands where Japan cannot see no longer moves its reading: a hidden garrison made of tanks and
//     veterans, or reinforced from another hidden place, reads the same; an army moved across the world out of sight
//     reads the same;
//   - and a sighting does move it: the same garrison once Japan's side holds ground beside it, and the same corps
//     once it stands where Japan's troops can see it.
// The wars themselves are in /mnt/project-files/pacific-japan/playable-1215/fog/NOTES.md.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
import { createGame } from '../src/campaign/game';
import { SIGHT, sightOf } from '../src/campaign/intel';
import { NAVY, fleetsOf, seaPath, shipCount } from '../src/campaign/navy';
import { readyRules } from '../src/campaign/pacific';
import { weighed } from '../src/campaign/readiness';
import { ROADS, busyElsewhere, roadTerms, setRoads } from '../src/campaign/roads';
import { loadGame, saveGame } from '../src/campaign/save';
import { characterOf, ops, startOpen, type Op } from '../src/campaign/staff';
import { setStaffFog, staffEye, staffIdentified } from '../src/campaign/staffknows';
import { shoreOf } from '../src/campaign/world';
import type { Corps, Game, Region } from '../src/campaign/types';

let base: string;
beforeAll(() => { base = saveGame(startOpen(createGame(17, null))); }, 300000);
/** The whole world in its first month, Japan's war plans on, the staffs' fog on or off. */
const war = (fog: boolean): Game => { const g = loadGame(base)!; setRoads(g, true); if (fog) setStaffFog(g, true); return g; };

const put = (g: Game, c: Corps, to: Region): void => {
  const from = g.regions[c.reg];
  from.units = from.units.filter((u) => u !== c);
  c.reg = to.id;
  to.units.push(c);
};
const sees = (g: Game, r: Region): number => sightOf(g, 'JAP')[r.id];

// ---- The test of strength at a beach Japan cannot see --------------------------------------------------------

const BEACH = 'Kota Bharu';
/** A landing on the beach that leads to Singapore, by three of Japan's corps from a quay of its own in a landing's range. */
function landing(g: Game): { op: Op; beach: Region; quay: Region; wave: Corps[] } {
  const beach = g.byName[BEACH];
  const quay = g.regions.find((r) => r.port && r.seas.length > 0 && r.ctrl === 'JAP' && !!seaPath(g, 'JAP', r, beach, { max: NAVY.landing.range, surprise: true }))
    ?? (() => { const r = g.byName.Saigon; r.ctrl = 'JAP'; return r; })();
  const wave = g.corps.filter((c) => c.nat === 'JAP' && !c.dead && c.kind === 'inf' && !c.hold).sort((a, b) => b.divs * b.str - a.divs * a.str || a.id - b.id).slice(0, 3);
  for (const c of wave) put(g, c, quay);
  const south = ops('JAP').find((o) => o.id === 'south')!;
  const op: Op = { ...south, declare: ['UK'], strikes: undefined, landings: [{ corps: wave[0].name, to: [BEACH], with: wave.slice(1).map((c) => c.name) }] } as Op;
  return { op, beach, quay, wave };
}
/** The garrison of the beach: a British corps brought there from Britain's home country. */
function garrison(g: Game, beach: Region, n = 1): Corps[] {
  const out = g.corps.filter((c) => c.nat === 'UK' && !c.dead && c.kind === 'inf' && shoreOf(g.regions[c.reg]) !== shoreOf(beach)).sort((a, b) => a.id - b.id).slice(0, n);
  for (const c of out) put(g, c, beach);
  return out;
}
const strength = (g: Game, op: Op): boolean | null => weighed(g, 'JAP', readyRules(g)!, op, false).strength.Singapore;

/** Japan's side holds the ground beside the beach: its troops there can see it. */
const beside = (g: Game, beach: Region): Region => { const r = g.regions[beach.nb.find((j) => g.regions[j].ctrl !== 'UK' && g.regions[j].seas.length > 0) ?? beach.nb[0]]; r.ctrl = 'JAP'; return r; };

describe('the test of strength at a beach Japan cannot see', () => {
  it('the ground: the beach is out of Japan\'s sight, and the staff\'s eye is null with the switch off, with the fog lifted, and for a player\'s Japan', () => {
    const g = war(true), L = landing(g);
    expect(sees(g, L.beach)).toBe(SIGHT.none);
    expect(staffEye(g, 'JAP', characterOf(g, 'JAP'))).not.toBeNull();
    expect(staffEye(war(false), 'JAP', 'bold')).toBeNull();
    const lifted = war(true); lifted.flags.nofog = 1;
    expect(staffEye(lifted, 'JAP', 'bold')).toBeNull();
    const seated = war(true); seated.human = 'JAP';
    expect(staffEye(seated, 'JAP', 'bold')).toBeNull();
  });

  it('switch off: the staff reads the true map as before, and a garrison it cannot see turns it back', () => {
    const g = war(false), L = landing(g);
    expect(strength(g, L.op)).toBe(true);
    garrison(g, L.beach, 6);
    expect(strength(g, L.op)).toBe(false);
  });

  it('switch on: the same hidden garrison, whatever it is made of, does not change what the staff reads', () => {
    const g = war(true), L = landing(g);
    const read = (): string => JSON.stringify(weighed(g, 'JAP', readyRules(g)!, L.op, false));
    const before = read();
    expect(strength(g, L.op)).toBe(true);
    const G = garrison(g, L.beach, 6);
    expect(sees(g, L.beach)).toBe(SIGHT.none);
    expect(read()).toBe(before);
    for (const c of G) { c.kind = 'arm'; c.xp = 1; c.org = 1; }
    expect(read()).toBe(before);
    // (Lift the fog, and the staff sees what the player now sees: the garrison turns it back.)
    g.flags.nofog = 1;
    expect(strength(g, L.op)).toBe(false);
  });

  it('switch on: once Japan\'s side holds ground beside the beach, the garrison is seen and turns the staff back', () => {
    const empty = war(true), E = landing(empty);
    beside(empty, E.beach);
    expect(sees(empty, E.beach)).toBe(SIGHT.full);
    expect(strength(empty, E.op)).toBe(true);
    const g = war(true), L = landing(g);
    const G = garrison(g, L.beach, 6);
    expect(strength(g, L.op)).toBe(true);
    beside(g, L.beach);
    expect(strength(g, L.op)).toBe(false);
    // (A report of each corps, as a battle or a photograph gives one, does not make the staff think less of them.)
    staffIdentified(g, G, 'JAP');
    expect(strength(g, L.op)).toBe(false);
  });
});

// ---- Tied down elsewhere ---------------------------------------------------------------------------------------

/** The reading of "tied down elsewhere" as it stood before the staffs' fog, kept here line for line as the measure. */
function trueMapBusy(g: Game, watcher: string, target: string): number {
  const B = ROADS.busy, T = g.nations[target], W = g.nations[watcher];
  if (!T?.alive || T.dormant || !W || W.capital < 0) return 0;
  const foes = T.atWar.filter((e) => e !== watcher && !!g.nations[e]?.alive);
  const war = foes.length ? 1 : 0;
  const fought = foes.some((e) => Math.max(T.lastFight[e] ?? -99, g.nations[e].lastFight[target] ?? -99) >= g.turn - B.months) ? 1 : 0;
  const homeSide = T.capital >= 0 ? shoreOf(T.capital) : -1;
  const home = g.regions.some((r) => r.owner === target && shoreOf(r) === homeSide && foes.includes(r.ctrl)) ? 1 : 0;
  const side = shoreOf(W.capital);
  let army = 0, near = 0, ships = 0, shipsNear = 0;
  for (const c of g.corps) { if (c.nat !== target || c.dead || c.kind === 'fort') continue; const w = c.divs * c.str; army += w; if (shoreOf(c.reg) === side) near += w; }
  for (const f of g.fleets) { if (f.nat !== target) continue; const n = shipCount(f.ships); ships += n; if (shoreOf(f.base) === side) shipsNear += n; }
  const off = (all: number, here: number): number | null => (all > 0 ? 1 - here / all : null);
  const parts = [off(army, near), off(ships, shipsNear)].filter((x): x is number => x !== null);
  const away = parts.length ? parts.reduce((a, b) => a + b, 0) / parts.length : 0;
  return Math.max(0, Math.min(1, B.war * war + B.fought * fought + B.home * home + B.away * away));
}
/** Britain's army at home, the six largest corps of it. */
const homeArmy = (g: Game): Corps[] => g.corps.filter((c) => c.nat === 'UK' && !c.dead && c.kind !== 'fort' && shoreOf(g.regions[c.reg]) === shoreOf(g.nations.UK.capital)).sort((a, b) => b.divs * b.str - a.divs * a.str || a.id - b.id).slice(0, 6);
/** Britain's fleets leave for a harbour on Japan's side of the world. */
const fleetsEast = (g: Game, to: Region): void => { for (const f of fleetsOf(g, 'UK')) f.base = to.id; };
const WHO = ['UK', 'USA', 'SOV', 'FRA', 'CHN', 'NED', 'GER'];

describe('tied down elsewhere', () => {
  it('switch off: it is the true-map reading as before, for every country, and it follows an army and a navy wherever they go', () => {
    const g = war(false);
    for (const t of WHO) expect(busyElsewhere(g, 'JAP', t), t).toBe(trueMapBusy(g, 'JAP', t));
    const was = busyElsewhere(g, 'JAP', 'UK');
    const far = g.byName[BEACH];
    for (const c of homeArmy(g)) put(g, c, far);
    const army = busyElsewhere(g, 'JAP', 'UK');
    expect(army).toBeLessThan(was);
    fleetsEast(g, g.byName.Singapore);
    expect(busyElsewhere(g, 'JAP', 'UK')).toBeLessThan(army);
    expect(busyElsewhere(g, 'JAP', 'UK')).toBe(trueMapBusy(g, 'JAP', 'UK'));
    // (And the staff's month reads it so: the two readings of the roads are this function's.)
    const T = roadTerms(g, 'JAP');
    expect(T.britainBusy).toBe(trueMapBusy(g, 'JAP', 'UK'));
    expect(T.americaBusy).toBe(trueMapBusy(g, 'JAP', 'USA'));
  });

  it('switch on: an army moved across the world out of Japan\'s sight, and a navy moved with it, change nothing the staff reads', () => {
    const g = war(true);
    const before = JSON.stringify(roadTerms(g, 'JAP'));
    const far = g.byName[BEACH];
    expect(sees(g, far)).toBe(SIGHT.none);
    const A = homeArmy(g);
    for (const c of A) expect(sees(g, g.regions[c.reg])).toBe(SIGHT.none);
    const truth = trueMapBusy(g, 'JAP', 'UK');
    for (const c of A) put(g, c, far);
    fleetsEast(g, g.byName.Singapore);
    // (The true map did change, and by a good deal: the staff no longer reads it.)
    expect(trueMapBusy(g, 'JAP', 'UK')).toBeLessThan(truth - 0.05);
    expect(JSON.stringify(roadTerms(g, 'JAP'))).toBe(before);
    for (const c of A) { c.kind = 'arm'; c.xp = 1; }
    expect(JSON.stringify(roadTerms(g, 'JAP'))).toBe(before);
  });

  it('switch on: the same army where Japan\'s troops can see it is read, and Britain is the less tied down for it', () => {
    const g = war(true);
    const was = busyElsewhere(g, 'JAP', 'UK');
    const seen = g.byName['Hong Kong'];
    expect(sees(g, seen)).toBe(SIGHT.full);
    for (const c of homeArmy(g)) put(g, c, seen);
    expect(busyElsewhere(g, 'JAP', 'UK')).toBeLessThan(was - 0.005);
  });

  it('switch on: what anyone may know is still read (a war, ground lost at home), and the reading stays between 0 and 1', () => {
    const g = war(true);
    for (const t of WHO) { const x = busyElsewhere(g, 'JAP', t); expect(x, t).toBeGreaterThanOrEqual(0); expect(x, t).toBeLessThanOrEqual(1); }
    // (America at peace has no other war to be tied down in: nothing of where its army and ships lie is counted.)
    expect(g.nations.USA.atWar.length).toBe(0);
    expect(busyElsewhere(g, 'JAP', 'USA')).toBe(0);
    // (Britain at war with Germany: the war itself is public, whatever of its army Japan can see.)
    expect(g.nations.UK.atWar).toContain('GER');
    const quiet = busyElsewhere(g, 'JAP', 'UK');
    expect(quiet).toBeGreaterThanOrEqual(ROADS.busy.war);
    const home = g.regions.find((r) => r.owner === 'UK' && !r.overseas && r.id !== g.nations.UK.capital)!;
    home.ctrl = 'GER';
    expect(busyElsewhere(g, 'JAP', 'UK')).toBeGreaterThanOrEqual(quiet + ROADS.busy.home - 0.1);
    // (The fog lifted for all, the staff reads the true map again.)
    g.flags.nofog = 1;
    expect(busyElsewhere(g, 'JAP', 'UK')).toBe(trueMapBusy(g, 'JAP', 'UK'));
  });
});
