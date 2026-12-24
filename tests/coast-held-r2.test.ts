// The conquered coast is watched (release 2; the campaign playtest's find of 24 December 2026, round two, point 4:
// computer Germany kept no corps from Antwerp to Nantes, though at war with Britain). src/campaign/coastheld.ts,
// data/campaign/coastheld.json and staff.ts coastWatch, behind the switch g.flags.coastheld. The gate: off, the coast
// watch names the harbours of the homeland alone, as before. On, a staff that keeps a coast watch also watches the
// harbours it has taken on ground joined by land to its capital: as many corps as the enemy's shipping could land in a
// month of the corps it reckons in his ports across the water, and more for corps it sees there; never more than a
// share of its field corps; the harbours that face the most of his army first; none while he stands ashore, and none
// on a harbour that lies in a campaign still being fought.
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { COASTHELD, coastHeldHelp, coastHeldOn, coastHeldWatch, setCoastHeld } from '../src/campaign/coastheld';
import { atWar, createGame } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { phaseFor } from '../src/campaign/ai';
import { coastWatch, startOpen, staffPhase } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game, Region } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
type Told = { turn: number; nat: string; harbours: number; lift: number; reckoned: number; seen: number; want: number; cap: number; names: string[]; order: string[] };
const WAS = { ...COASTHELD };
/**
 * The first form of the watch, which most of these tests are written against: a standing watch for what his shipping
 * could land in a month, sized afresh each month, the harbours facing most of his army first. The numbers as shipped
 * (no standing watch, the far harbours first, a memory) have tests of their own at the end.
 */
const FIRST = { share: 0.12, least: 1, each: 1, lift: 1, seenPer: 3, corpsDivs: 3, front: 4, keep: 0, stay: 0, far: 0, lend: 0 };

beforeEach(() => { Object.assign(COASTHELD, FIRST); });
afterEach(() => { coastHeldWatch.tell = null; Object.assign(COASTHELD, WAS); });

const WEST = ['FRA', 'BEL', 'NED'];
/**
 * Britain's seat in the grand campaign, at war with Germany, after a campaign in the west that the test plays by hand:
 * the mainland of France, Belgium and Holland is Germany's to hold, with nobody else's troops left on it, and Germany
 * has expected Britain by sea since this month.
 */
function conquered(on: boolean, seed = 3): Game {
  const g = startOpen(createGame(seed, 'UK'));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  expect(atWar(g, 'UK', 'GER')).toBe(true);
  for (const r of g.regions) {
    if (!WEST.includes(r.owner) || r.overseas) continue;
    r.ctrl = 'GER';
    for (const u of r.units) if (u.nat !== 'GER') u.dead = true;
    r.units = r.units.filter((u) => !u.dead);
  }
  g.corps = g.corps.filter((c) => !c.dead);
  g.flags['st:watch:GER'] = g.turn;
  if (on) setCoastHeld(g, true);
  return g;
}
const clone = (g: Game): Game => loadGame(saveGame(g))!;
const c2r = (c: { reg: number }): number => c.reg;
const named = (g: Game): Region[] => Object.keys(coastWatch(g, 'GER')).map((n) => g.byName[n]);
/** The watch as Germany's staff sizes it, with what it told of the taken coast. */
function sized(g: Game): { watch: Record<string, number>; told: Told | null } {
  let told: Told | null = null;
  coastHeldWatch.tell = (e) => { if (e.nat === 'GER') told = e; };
  const watch = coastWatch(g, 'GER');
  coastHeldWatch.tell = null;
  return { watch, told };
}

describe('The conquered coast is watched: the switch', () => {
  it('off, only the harbours of the homeland are named, as before', () => {
    const g = conquered(false);
    expect(coastHeldOn(g)).toBe(false);
    const { watch, told } = sized(g);
    expect(told).toBeNull();
    const harbours = Object.keys(watch).map((n) => g.byName[n]);
    expect(harbours.length).toBeGreaterThan(0);
    for (const r of harbours) expect(r.owner).toBe('GER');
    expect(coastHeldHelp(g)).toMatch(/is not watched/);
  });

  it('on, the home harbours keep their watch and taken harbours join it', () => {
    const off = conquered(false), on = conquered(true);
    expect(coastHeldHelp(on)).toMatch(/^The conquered coast is watched/);
    const home = Object.keys(coastWatch(off, 'GER'));
    const { watch, told } = sized(on);
    for (const n of home) expect(watch[n]).toBe(coastWatch(off, 'GER')[n]);
    const taken = Object.keys(watch).filter((n) => on.byName[n].owner !== 'GER');
    expect(taken.length).toBeGreaterThan(0);
    for (const n of taken) {
      const r = on.byName[n];
      expect(r.ctrl).toBe('GER');
      expect(r.port).toBeTruthy();
      expect(WEST).toContain(r.owner);
    }
    expect(told).not.toBeNull();
    expect(told!.names.sort()).toEqual(taken.sort());
  });

  it('only in the grand campaign, and off again leaves no mark', () => {
    const plain = createGame(3, 'UK');
    expect(setCoastHeld(plain, true)).toBe(false);
    const g = conquered(true);
    expect(setCoastHeld(g, false)).toBe(true);
    expect(g.flags.coastheld).toBeUndefined();
    for (const r of named(g)) expect(r.owner).toBe('GER');
  });
});

describe('The conquered coast is watched: how many, and where', () => {
  it('as many as his ships could land in a month, and more for corps seen in his ports, under the cap', () => {
    const g = conquered(true);
    const { told } = sized(g);
    const t = told!;
    expect(t.lift).toBeGreaterThan(0);
    expect(t.want).toBe(Math.min(t.cap, Math.ceil(COASTHELD.lift * t.lift) + Math.floor(t.seen / COASTHELD.seenPer)));
    expect(t.names.length).toBe(Math.min(t.want, t.harbours));
    const field = g.corps.filter((c) => c.nat === 'GER' && !c.dead && c.kind !== 'fort' && c.kind !== 'eng').length;
    expect(t.cap).toBe(Math.max(COASTHELD.least, Math.floor(COASTHELD.share * field)));
    expect(t.want).toBeLessThanOrEqual(t.cap);
  });

  it('more ships across the water, a fuller watch; no ships, none', () => {
    COASTHELD.share = 1; // (the cap out of the way)
    const g = conquered(true);
    const base = sized(g).told!;
    const more = clone(g);
    more.nations.UK.sealift += 3;
    const fuller = sized(more).told!;
    expect(fuller.lift).toBeGreaterThanOrEqual(base.lift);
    expect(fuller.want).toBeGreaterThanOrEqual(base.want);
    // (His shipping is counted only as far as he has corps in his ports to put in it.)
    expect(fuller.lift).toBeLessThanOrEqual(Math.floor(fuller.reckoned) + more.nations.FRA.sealift + more.nations.NED.sealift + more.nations.BEL.sealift + 8);
    const none = clone(g);
    for (const k of Object.keys(none.nations)) if (atWar(none, 'GER', k)) none.nations[k].sealift = 0;
    const off = sized(none);
    expect(off.told).toBeNull();
    for (const n of Object.keys(off.watch)) expect(none.byName[n].owner).toBe('GER');
  });

  it('an army in his ports draws more; ports with no army draw nothing', () => {
    COASTHELD.share = 1;
    const g = conquered(true);
    const base = sized(g).told!;
    // (Every corps of Germany's enemies gone from their ports: nothing could be put ashore.)
    const empty = clone(g);
    for (const r of empty.regions) if (r.port && atWar(empty, 'GER', r.ctrl)) { for (const u of r.units) if (u.kind !== 'fort') u.dead = true; r.units = r.units.filter((u) => !u.dead); }
    empty.corps = empty.corps.filter((c) => !c.dead);
    const bare = sized(empty).told!;
    expect(bare.lift).toBe(0);
    expect(bare.want).toBe(0);
    expect(bare.names).toEqual([]);
    expect(base.reckoned).toBeGreaterThan(bare.reckoned);
  });

  it('never more than its share of the field army', () => {
    COASTHELD.share = 0.03;
    const g = conquered(true);
    const t = sized(g).told!;
    expect(t.want).toBe(Math.min(t.cap, t.want));
    expect(t.names.length).toBeLessThanOrEqual(t.cap);
  });

  it('the harbours that face the most of his army come first', () => {
    COASTHELD.share = 1;
    const g = conquered(true);
    const t = sized(g).told!;
    // (With one corps to post it goes to the first of the full list.)
    const one = clone(g);
    COASTHELD.share = 0;
    COASTHELD.least = 1;
    const first = sized(one).told!;
    expect(first.names.length).toBe(1);
    expect(t.names[0]).toBe(first.names[0]);
    // (It stands on a sea that his fullest ports stand on: no harbour of the list faces more of his corps.)
    const foes = (r: Region): number => r.units.filter((u) => atWar(g, 'GER', u.nat) && !u.dead && u.kind !== 'fort').length;
    const facing = (name: string): number => Math.max(...g.byName[name].seas.map((z) => g.regions.filter((r) => r.port && r.seas.includes(z) && atWar(g, 'GER', r.ctrl)).reduce((s, r) => s + foes(r), 0)));
    for (const n of t.names) expect(facing(t.names[0])).toBeGreaterThanOrEqual(facing(n));
  });

  it('a harbour not joined by land to its capital is not watched by this rule', () => {
    COASTHELD.share = 1;
    const g = conquered(true);
    const isle = g.regions.find((r) => r.port && r.seas.length > 0 && r.ctrl !== 'GER' && r.owner !== 'GER' && !r.nb.some((j) => g.regions[j].ctrl === 'GER') && !WEST.includes(r.owner) && r.owner === 'NOR')!;
    expect(isle, 'a Norwegian harbour').toBeDefined();
    isle.ctrl = 'GER';
    for (const u of isle.units) u.dead = true;
    isle.units = [];
    expect(Object.keys(sized(g).watch)).not.toContain(isle.name);
  });

  it('once he is ashore the taken coast is not watched: the reserves go for him', () => {
    const g = conquered(true);
    expect(sized(g).told).not.toBeNull();
    const beach = g.regions.find((r) => r.owner === 'FRA' && !r.overseas && r.seas.length > 0 && r.ctrl === 'GER')!;
    beach.ctrl = 'UK';
    const { watch, told } = sized(g);
    expect(told).toBeNull();
    for (const n of Object.keys(watch)) expect(g.byName[n].owner).toBe('GER');
  });

  it('a harbour near ground an enemy still holds is left to the armies fighting there', () => {
    // (The first whole wars with the rule: Germany stood four or five corps on the Channel harbours behind its own
    // advance in the summer of 1940, and France fell two to four months later. COASTHELD.front.)
    COASTHELD.share = 1; COASTHELD.lift = 50; // every harbour the rule may name is named
    COASTHELD.front = 0;
    const g = conquered(true);
    expect(atWar(g, 'FRA', 'GER')).toBe(true);
    const all = named(g).filter((r) => r.owner !== 'GER');
    expect(all.length).toBeGreaterThan(6);
    // France fights on in one inland province of her own, next to a taken harbour.
    const h = all.find((r) => r.owner === 'FRA' && r.nb.some((j) => g.regions[j].owner === 'FRA' && !g.regions[j].seas.length))!;
    expect(h, 'a French harbour with an inland French neighbour').toBeDefined();
    const back = g.regions[h.nb.find((j) => g.regions[j].owner === 'FRA' && !g.regions[j].seas.length)!];
    back.ctrl = 'FRA';
    const names = (): string[] => named(g).filter((r) => r.owner !== 'GER').map((r) => r.name).sort();
    // One province's reach: exactly the harbours next to ground an enemy holds go unwatched.
    const beside = (r: Region): boolean => r.nb.some((j) => g.regions[j].ctrl !== 'GER' && atWar(g, 'GER', g.regions[j].ctrl));
    COASTHELD.front = 1;
    expect(names()).toEqual(all.filter((r) => !beside(r)).map((r) => r.name).sort());
    expect(names()).not.toContain(h.name);
    // The reach as shipped: more of them, the nearest still among them, and the far coast is watched all the same.
    COASTHELD.front = FIRST.front;
    const kept = names();
    expect(kept.length).toBeLessThan(all.filter((r) => !beside(r)).length);
    expect(kept.length).toBeGreaterThan(0);
    expect(kept).not.toContain(h.name);
    // No reach at all: every one of them is watched again, the campaign beside it or not.
    COASTHELD.front = 0;
    expect(names()).toEqual(all.map((r) => r.name).sort());
  });

  it('with a memory, a watch once set is kept for some months after the count that called for it', () => {
    COASTHELD.share = 1; COASTHELD.keep = 6;
    const g = conquered(true);
    const first = sized(g).told!;
    expect(first.want).toBeGreaterThan(1);
    expect(g.flags['st:held:GER']).toBe(first.want);
    // His army goes out of the ports but for one corps: the count alone would call for less.
    let kept = 0;
    for (const r of g.regions) if (r.port && atWar(g, 'GER', r.ctrl)) { for (const u of r.units) if (u.kind !== 'fort' && kept++ > 0) u.dead = true; r.units = r.units.filter((u) => !u.dead); }
    g.corps = g.corps.filter((c) => !c.dead);
    const fresh = clone(g);
    COASTHELD.keep = 0;
    const less = sized(fresh).told!.want;
    expect(less).toBeLessThan(first.want);
    COASTHELD.keep = 6;
    // Kept through the months of its memory, and sized afresh when they are over.
    g.turn += 5;
    expect(sized(g).told!.want).toBe(first.want);
    g.turn += 1;
    expect(sized(g).told!.want).toBe(less);
    // A larger count is taken up at once, and the months count from it.
    g.flags['st:held:GER'] = 1; g.flags['st:heldAt:GER'] = g.turn;
    if (less > 1) { expect(sized(g).told!.want).toBe(less); expect(g.flags['st:held:GER']).toBe(less); }
    // Switched off, the staff's memory goes with the rule.
    setCoastHeld(g, false);
    expect(Object.keys(g.flags).filter((k) => k.startsWith('st:held'))).toEqual([]);
  });

  it('with a lean to stay, a harbour where a corps of the watch stands keeps its place in the order', () => {
    COASTHELD.share = 1;
    const g = conquered(true);
    const t = sized(g).told!;
    expect(t.harbours).toBeGreaterThan(t.names.length);
    // A German field corps on a taken harbour the watch would not have named.
    COASTHELD.lift = 50;
    const reach = sized(g).told!.names; // (every harbour the watch may name)
    COASTHELD.lift = FIRST.lift;
    const spare = g.regions.find((r) => reach.includes(r.name) && !t.names.includes(r.name))!;
    expect(spare, 'a taken harbour within the watch\'s reach that was not named').toBeDefined();
    const corps = g.corps.find((c) => c.nat === 'GER' && !c.dead && !c.hold && c.kind === 'inf' && c.divs >= 2)!;
    g.regions[c2r(corps)].units = g.regions[c2r(corps)].units.filter((u) => u !== corps);
    corps.reg = spare.id; spare.units.push(corps);
    expect(sized(g).told!.names).not.toContain(spare.name);
    COASTHELD.stay = 99;
    expect(sized(g).told!.names[0]).toBe(spare.name);
  });

  it('with the far harbours first, those furthest by land from its own soil and nearest his ports are manned first', () => {
    COASTHELD.share = 1; COASTHELD.lift = 50;
    const g = conquered(true);
    const old = sized(g).told!.order;
    COASTHELD.far = 1;
    const t = sized(g).told!;
    expect([...t.order].sort()).toEqual([...old].sort());
    expect(t.order).not.toEqual(old);
    // Provinces from German soil over the ground joined to Berlin, and seas from Britain's nearest port.
    const soil = new Map<number, number>();
    const q = g.regions.filter((r) => r.owner === 'GER' && r.ctrl === 'GER' && !r.overseas).map((r) => r.id);
    for (const id of q) soil.set(id, 0);
    for (let i = 0; i < q.length; i++) for (const j of g.regions[q[i]].nb) if (!soil.has(j) && g.regions[j].ctrl === 'GER') { soil.set(j, soil.get(q[i])! + 1); q.push(j); }
    const sea = new Map<number, number>();
    const w: number[] = [];
    for (const r of g.regions) if (r.port && r.ctrl === 'UK') for (const z of r.seas) if (!sea.has(z)) { sea.set(z, 1); w.push(z); }
    for (let i = 0; i < w.length; i++) for (const j of g.seas[w[i]].adj) if (!sea.has(j)) { sea.set(j, sea.get(w[i])! + 1); w.push(j); }
    const need = (name: string): number => soil.get(g.byName[name].id)! / Math.min(...g.byName[name].seas.map((z) => sea.get(z) ?? 99));
    for (let i = 1; i < t.order.length; i++) expect(need(t.order[i - 1]), `${t.order[i - 1]} before ${t.order[i]}`).toBeGreaterThanOrEqual(need(t.order[i]));
    // The far end of the conquest before the harbours beside the homeland.
    expect(t.order.indexOf('Cotentin')).toBeLessThan(t.order.indexOf('Calais'));
    expect(t.order.indexOf('Brittany')).toBeLessThan(t.order.indexOf('Antwerp'));
    expect(t.order.indexOf('Calais')).toBeLessThan(t.order.indexOf('Holland'));
    // And with few corps to post they stand there, not opposite his fullest ports.
    COASTHELD.share = 0; COASTHELD.least = 2;
    expect(sized(g).told!.names).toEqual(t.order.slice(0, 2));
  });

  it('a campaign on the far side of the country does not stop the watch', () => {
    COASTHELD.share = 1; COASTHELD.lift = 50;
    const g = conquered(true);
    // (September 1939: Poland is fighting Germany in the east, and the western harbours are watched.)
    expect(g.regions.some((r) => r.ctrl === 'POL' && atWar(g, 'GER', 'POL'))).toBe(true);
    expect(named(g).filter((r) => WEST.includes(r.owner)).length).toBeGreaterThan(6);
  });
});

describe('The conquered coast is watched: the numbers as shipped', () => {
  beforeEach(() => { Object.assign(COASTHELD, WAS); });

  it('no standing watch: one corps for every three seen in his ports, the far harbours first, none for ports with no army', () => {
    // (The whole wars and the playtest's landings of 24 December 2026: a standing watch of five corps cost Germany
    // more than half its lead in the east, and one corps at the far end of the conquest did most of the work.)
    expect(WAS.lift).toBe(0);
    expect(WAS.far).toBeGreaterThan(0);
    expect(WAS.keep).toBeGreaterThan(0);
    const g = conquered(true);
    const t = sized(clone(g)).told!;
    expect(t.seen).toBeGreaterThanOrEqual(WAS.seenPer);
    expect(t.want).toBe(Math.min(t.cap, Math.floor(t.seen / WAS.seenPer)));
    expect(t.names).toEqual(t.order.slice(0, t.want));
    // His ports emptied of troops: nothing to count, nothing posted.
    const bare = clone(g);
    for (const r of bare.regions) {
      if (!r.port || r.ctrl !== 'UK') continue;
      for (const u of r.units) if (u.kind !== 'fort') u.dead = true;
      r.units = r.units.filter((u) => !u.dead);
    }
    bare.corps = bare.corps.filter((c) => !c.dead);
    const b = sized(bare).told;
    expect(b === null || b.want === 0).toBe(true);
    expect(named(bare).filter((r) => WEST.includes(r.owner)).length).toBe(0);
  });

  it('the watch it set is kept while the army is out of its sight, and dropped when the months are up', () => {
    const g = conquered(true);
    const first = sized(g).told!;
    expect(first.want).toBeGreaterThan(0);
    for (const r of g.regions) {
      if (!r.port || r.ctrl !== 'UK') continue;
      for (const u of r.units) if (u.kind !== 'fort') u.dead = true;
      r.units = r.units.filter((u) => !u.dead);
    }
    g.corps = g.corps.filter((c) => !c.dead);
    g.turn += WAS.keep - 1; g.flags['st:watch:GER'] = g.turn;
    expect(sized(g).told!.want).toBe(first.want);
    g.turn += 1; g.flags['st:watch:GER'] = g.turn;
    expect(sized(g).told!.want).toBe(0);
  });
});

describe('The conquered coast is watched: the home watch lends', () => {
  const split = (g: Game): { home: string[]; taken: string[] } => {
    const names = Object.keys(sized(g).watch);
    return { home: names.filter((n) => g.byName[n].owner === 'GER'), taken: names.filter((n) => g.byName[n].owner !== 'GER') };
  };

  it('with nothing lent (lend 0) the taken harbours come on top of the home watch', () => {
    const g = conquered(true), off = conquered(false);
    const now = split(g), was = split(off);
    expect(now.taken.length).toBeGreaterThan(0);
    expect(now.home).toEqual(was.home);
  });

  it('lending, the home watch stands down its least harbour for each taken harbour manned, and the watch is no larger than before', () => {
    const g = conquered(true), off = conquered(false);
    const was = split(off).home;
    expect(was.length).toBeGreaterThanOrEqual(3);
    Object.assign(COASTHELD, { lift: 0, seenPer: 1 });
    const seen = sized(g).told!.seen;
    expect(seen).toBeGreaterThan(0);
    // One taken harbour: the home watch gives up the last it had named, and no other.
    Object.assign(COASTHELD, { seenPer: seen, lend: 1 });
    const one = split(g);
    expect(one.taken).toHaveLength(1);
    expect(one.home).toEqual(was.slice(0, was.length - 1));
    expect(one.home.length + one.taken.length).toBe(was.length);
    // More taken harbours than it may lend: it keeps `lend` at home, and the rest come out of the field army.
    Object.assign(COASTHELD, { lift: 1, seenPer: 3, lend: 2 });
    const many = split(g);
    expect(many.taken.length).toBeGreaterThan(was.length - 2);
    expect(many.home).toEqual(was.slice(0, 2));
  });

  it('a home watch no larger than what it must keep lends nothing', () => {
    const g = conquered(true), was = split(conquered(false)).home;
    Object.assign(COASTHELD, { lend: was.length });
    expect(split(g).home).toEqual(was);
    Object.assign(COASTHELD, { lend: was.length + 3 });
    expect(split(g).home).toEqual(was);
  });
});

describe("The conquered coast is watched: the staff's month", () => {
  it('the corps of the home harbour stood down goes to the taken harbour itself', () => {
    const g = conquered(false);
    const month = (): void => {
      endHuman(g);
      for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
      beginHuman(g);
      g.flags['st:watch:GER'] = g.turn;
    };
    // (Germany's campaign in Poland is fought by its plan of 1939; its staff's own months, and its coast watch, come after.)
    for (let m = 0; m < 10 && !phaseFor(g, 'GER')?.watch; m++) month();
    expect(phaseFor(g, 'GER')?.watch?.length).toBeGreaterThan(2);
    setCoastHeld(g, true);
    Object.assign(COASTHELD, { far: 1, keep: 6, stay: 2, lend: 2 });
    const lent: string[] = [];
    const watch = coastWatch(g, 'GER', lent);
    expect(lent).toHaveLength(1);
    const to = Object.keys(watch).map((n) => g.byName[n]).filter((r) => r.owner !== 'GER');
    expect(to.length).toBeGreaterThan(0);
    for (const r of to) expect(r.units.some((u) => u.nat === 'GER' && !u.dead)).toBe(false);
    // Its watchman: the corps that stands there, or one of the field army stood there for the test.
    const from = g.byName[lent[0]];
    const fit = (c: { nat: string; dead?: boolean; kind: string; hold?: boolean; divs: number }): boolean => c.nat === 'GER' && !c.dead && c.kind === 'inf' && !c.hold && c.divs >= 2;
    let man = from.units.find(fit);
    if (!man) {
      man = g.corps.find((c) => fit(c) && !(g.regions[c.reg].name in watch))!;
      g.regions[man.reg].units = g.regions[man.reg].units.filter((u) => u !== man);
      man.reg = from.id; from.units.push(man);
    }
    expect(man).toBeTruthy();
    man.ap = man.apMax;
    const id = man.id;
    month();
    const now = g.corps.find((c) => c.id === id)!;
    expect(to.map((r) => r.name), `${now.name} stands in ${g.regions[now.reg].name}`).toContain(g.regions[now.reg].name);
  }, 240_000);


  it("Germany's plan names the taken harbours and its corps go there", () => {
    const g = conquered(true);
    const want = sized(g).told!.names;
    expect(want.length).toBeGreaterThan(0);
    const there = (): number => want.filter((n) => g.byName[n].units.some((u) => u.nat === 'GER' && !u.dead && u.kind !== 'fort' && u.divs >= 2)).length;
    const before = there();
    for (let m = 0; m < 2; m++) {
      endHuman(g);
      for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
      beginHuman(g);
      g.flags['st:watch:GER'] = g.turn;
    }
    const ph = staffPhase(g, 'GER');
    const kept = sized(g).told;
    if (kept && ph?.watch) for (const n of kept.names) expect(ph.watch).toContain(n);
    expect(there()).toBeGreaterThan(before);
  }, 240_000);
});

describe('The conquered coast is watched: the 3D game', () => {
  const root = 'unreal/TheaterCommand/Source/TheaterCommand/';

  it('the act switches it, the view says so, and the war goes on', () => {
    const tc = TC();
    tc.start({ human: 'UK', view: 'grand', seed: 3, world: true });
    expect(tc.view().coastheld).toBe(false);
    const on = tc.act('coastheldrule:on');
    expect(on.ok).toBe(true);
    expect(on.note).toMatch(/^The conquered coast is watched/);
    expect(tc.view().coastheld).toBe(true);
    const off = tc.act('coastheldrule:off');
    expect(off.ok).toBe(true);
    expect(off.note).toMatch(/is not watched/);
    expect(tc.view().coastheld).toBe(false);
  });

  it('the ship row is there, with its Options row, its handler, its shelf and its view field', () => {
    expect(readFileSync(`${root}Release2Ship.cpp`, 'utf8')).toMatch(/\{ TEXT\("coastheld"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("coastheldrule"\), (true|false),/);
    const pc = readFileSync(`${root}Campaign/CampaignPlayerController.cpp`, 'utf8');
    expect(pc).toContain('Add(TEXT("coastheldrule"), TEXT("The conquered coast is watched")');
    expect(pc).toContain('else if (Id == TEXT("coastheldrule"))');
    expect(pc).toContain('Now.bCoastHeld ? TEXT("ON") : TEXT("OFF"), Now.bCoastHeld');
    expect(readFileSync(`${root}Campaign/CampaignView.h`, 'utf8')).toContain('bool bCoastHeld = false;');
    expect(readFileSync(`${root}Campaign/CampaignSession.cpp`, 'utf8')).toContain('TryGetBoolField(TEXT("coastheld"), Out.bCoastHeld)');
    expect(readFileSync(`${root}Campaign/CampaignOptionShelves.h`, 'utf8')).toContain('{ TEXT("coastheldrule"), TEXT("rivals") }');
  });
});
