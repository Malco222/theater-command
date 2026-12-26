// Line of sight (release 2; the land playtest's AI-5, AI-6, GROUND-1, GROUND-2 and GROUND-14, 15 December 2026;
// LandBattle.sight, LAND.los, src/battle/land/sight.ts).
//
// What must hold. Off: every battle is as it was before the rule to the last figure, and nothing of it is asked. On: a
// block strikes straight only at an enemy it can see past hedges, woods, houses and the rise of the ground (front to
// front, any of three lines); fire from far back only at what a block of its side sees, or its aircraft overhead; where
// every line is open its choice is targetOf's own, line for line; a man lining a hedge bank, struck straight across it,
// takes the better of his ground's cover and the bank's, from the rules' own cover table; a block on an attack order
// that cannot see its target walks on at it; the blow's height bonus reads a river's bed as the 3D game draws it; with
// hiding on, a block quiet in cover hides again; and the drill, watching, changes nothing.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { LAND, LandBattle, PRACTICE_GROUNDS, practiceTicket, sampleTicket, withTeams, type LandUnit } from '../src/battle/land';
import { GROUNDS, heightAt, type LandField, type LandPlace } from '../src/battle/land/field';
import { livePiece } from '../src/battle/land/live';
import { Sightlines, riverBeds, type Body } from '../src/battle/land/sight';
import { runOut } from '../src/battle/core';
import type { FieldTicket, Side } from '../src/battle/core/types';
import { hashString } from '../src/core/rng';

/** Whole battles on a busy machine. */
const LONG = 300_000;
// eslint-disable-next-line @typescript-eslint/no-explicit-any
type Sim = any;
type Ticket = FieldTicket<LandPlace>;
type SampleOpts = NonNullable<Parameters<typeof sampleTicket>[2]>;
const seedOf = (s: number): number => s * 7919 + 13;
const G = (g: (typeof GROUNDS)[number]): number => GROUNDS.indexOf(g);

/** A whole battle, to the last figure (as tests/battle-land-pierce.test.ts reckons it). */
const sig = (b: Sim): string => JSON.stringify({
  over: b.over, t: b.t,
  units: b.units.map((u: LandUnit) => [u.id, u.state, u.str, u.mor, u.x, u.y, u.face, u.figures, u.engaged ?? null]),
  log: b.log, events: b.events,
});
const digest = (s: string): string => hashString(s).toString(16).padStart(8, '0') + hashString(`#${s}`).toString(16).padStart(8, '0');
const line = (b: Sim): string => `${b.over!.R.toFixed(4)} ${b.over!.seconds} ${digest(sig(b))}`;

/** The switches the 3D game ships on, set by hand. */
const ship = (b: Sim): void => { b.hideOn(); b.measured = true; b.cutters = true; b.phones = true; b.patrol = true; b.escort = true; };
/** The rows on in his game (LandLive.cpp's own, and the ship list's), as the bridge passes them. */
const ON = { me: null, platoons: false, hide: true, armour: true, names: true, relief: true, rider: true, cutters: true, smoke: false, bocage: false, phones: true, bearers: false, patrol: true, captured: true, worn: true, mud: false, scars: false, wrecks: true, wet: true, blast: true, escort: true, trucks: true, mech: true, spg: true, td: true, cars: true, aa: true, light: true, pierce: false, life: false, teams: false, facing: false, stand: false, snipers: false };

/**
 * Hedges laid as a bocage over the whole field, the 3D game's shape (lines of points, the four kinds it names): a
 * line across every 120 m and along every 150 m, broken into fields' sides with a gateway's gap in each.
 */
function bocage(w = 3000, h = 2000): { hedges: { kind: string; points: [number, number][] }[]; gates: { x: number; y: number; kind: string }[] } {
  const kinds = ['hedgerow', 'hedgerow', 'bank', 'garden', 'wall'];
  const hedges: { kind: string; points: [number, number][] }[] = [], gates: { x: number; y: number; kind: string }[] = [];
  let n = 0;
  for (let y = 180; y < h - 100; y += 120) for (let x = 0; x < w; x += 150) {
    hedges.push({ kind: kinds[n++ % kinds.length], points: [[x, y + ((x / 150) % 3) * 4], [x + 60, y + 3], [x + 140, y]] });
    gates.push({ x: x + 145, y, kind: 'gate' });
  }
  for (let x = 75; x < w; x += 150) for (let y = 180; y < h - 220; y += 120) {
    hedges.push({ kind: kinds[n++ % kinds.length], points: [[x, y + 8], [x + 5, y + 60], [x, y + 112]] });
    gates.push({ x, y: y + 4, kind: 'gate' });
  }
  return { hedges, gates };
}

function fight(t: Ticket, set?: (b: Sim) => void): Sim {
  const b = new LandBattle(t) as Sim;
  b.ai.att = b.ai.def = true;
  set?.(b);
  runOut(b);
  return b;
}
/** A set piece as the game starts it (the rows on in his game), the drill removed, hedges handed over, fought out. */
function piece(key: string, seed: number, opts: Record<string, unknown> = {}, hedged = true, set?: (b: Sim) => void): Sim {
  const lb = livePiece(key, seed, { ...ON, ...opts } as never);
  if (hedged) { const { hedges, gates } = bocage(lb.sim.field.w, lb.sim.field.h); lb.hedges(hedges as never, gates as never); }
  const b = lb.sim as Sim;
  b.drill = null;
  set?.(b);
  while (!b.over) b.step();
  return b;
}
const s = (ground: Parameters<typeof sampleTicket>[0], odds: number, n: number, o: SampleOpts = {}): Ticket => sampleTicket(ground, odds, { seed: seedOf(n), ...o });

// ---- Off ------------------------------------------------------------------------------------------------------------

describe('with the switch off, every battle is as before the rule', () => {
  // Each battle's result and a digest of its whole signature, from the code before the rule (f46c4c029). A later rule
  // that moves these battles on purpose pins them again, knowingly: the failing line prints the new value. Pinned again
  // 15 Dec with the land fixes joined: ODDS-10 calls a worn-out army 'spent', not 'breaks', in its messages; results,
  // times and every block's last figures are as before (checked field by field against the sight branch alone).
  // (Re-pinned 26 December 2026 for the result card's words; the ratios and the seconds as before.)
  const BEFORE: [string, string, () => Sim][] = [
    ['bare plains 1.2', '1.1080 254 eba0d5e238c93af1', () => fight(s('plains', 1.2, 1))],
    ['the shipping switches, forest', '1.0280 344 1649cded6c62c0ba', () => fight(withTeams(s('forest', 1.2, 2)), ship)],
    ['the shipping switches, hills', '1.0630 288 a2dac3502c00d69d', () => fight(withTeams(s('hills', 1.2, 1)), ship)],
    ['the shipping switches, urban', '1.1900 376 8e4cd02f8975b000', () => fight(withTeams(s('urban', 1.3, 1)), ship)],
    ['a mountain river, shipping', '1.4400 323 39721e4ef8bc04fd', () => fight(s('mountain', 1.2, 5, { river: true }), ship)],
    ['practice ground 8', '1.4900 272 965581a53e1055f8', () => fight(practiceTicket(PRACTICE_GROUNDS[8], { seed: seedOf(17) }), ship)],
    ['normandy-1944 seed 11, his rows, hedges', '1.4400 286 67b49625af4dc4cc', () => piece('normandy-1944', 11, { sight: false })],
    ['normandy-1944 seed 7, his rows, hedges, the stand kept', '1.0820 241 63979eba337373ab', () => piece('normandy-1944', 7, { sight: false, stand: true })],
    ['prokhorovka-1943 seed 5, his rows, no hedges', '1.0400 202 a9b2db514c93b48e', () => piece('prokhorovka-1943', 5, { sight: false }, false)],
  ];

  it('to the last figure, on sample tickets, a practice ground and set pieces with the game\'s hedges', () => {
    const now = BEFORE.map(([name, , make]) => `${name}: ${line(make())}`);
    expect(now).toEqual(BEFORE.map(([name, was]) => `${name}: ${was}`));
  }, LONG);

  it('nothing of the rule is asked: no line looked along, no observer, no bank, no going to ground', () => {
    const calls: string[] = [];
    const spied = (b: Sim): void => {
      for (const name of ['seenTargetOf', 'canSee', 'watched', 'mayStrike', 'suspect', 'standsTo', 'closeIn', 'bankTake', 'goToGround', 'lines']) b[name] = () => { calls.push(name); throw new Error(`${name} asked with the switch off`); };
    };
    const b = piece('normandy-1944', 3, {}, true, spied);
    expect(b.sight).toBe(false);
    expect(b.over).toBeTruthy();
    fight(withTeams(s('forest', 1.2, 4)), (x) => { ship(x); spied(x); });
    expect(calls).toEqual([]);
  }, LONG);
});

// ---- The lines themselves (sight.ts, pure) ---------------------------------------------------------------------------

/** A bare field 1,000 m square, 25 m cells: open, flat, at 'h' metres, the cells 'paint' gives otherwise. */
function bare(paint: (x: number, y: number) => { g?: number; h?: number } = () => ({})): LandField {
  const cell = 25, cols = 40, rows = 40, ground: number[] = [], height: number[] = [];
  for (let r = 0; r < rows; r++) for (let c = 0; c < cols; c++) { const p = paint((c + 0.5) * cell, (r + 0.5) * cell); ground.push(p.g ?? 0); height.push(p.h ?? 10); }
  return { w: 1000, h: 1000, cell, cols, rows, ground, height, zones: { att: [0, 0, 1000, 200], def: [0, 800, 1000, 1000] }, town: null } as LandField;
}
/** Two blocks of foot a company's frontage wide, facing each other across the field, 300 m middle to middle. */
const A: Body = { x: 500, y: 300, face: 0, w: 150, d: 40 }, B: Body = { x: 500, y: 600, face: Math.PI, w: 150, d: 40 };
const FOOT = LAND.los.eye.foot, TANK = LAND.los.eye.tracks;
const across = (y: number, kind = 'hedgerow', x0 = 0, x1 = 1000): { kind: string; points: [number, number][] } => ({ kind, points: [[x0, y], [x1, y]] });

describe('a line of sight (sight.ts)', () => {
  it('open ground: seen; a hedge across the way between: not, for any of the three lines', () => {
    expect(new Sightlines(bare(), []).sees(A, FOOT, B, FOOT)).toBe(true);
    const L = new Sightlines(bare(), [across(450)]);
    expect(L.sees(A, FOOT, B, FOOT)).toBe(false);
    expect(L.sees(B, FOOT, A, FOOT)).toBe(false);
  });

  it('a block lining a hedge sees over it: within its own ground and LAND.hide.hedge.near of its front, not beyond', () => {
    const near = LAND.hide.hedge.near, front = A.y + A.d / 2;
    expect(new Sightlines(bare(), [across(front + near - 1)]).sees(A, FOOT, B, FOOT)).toBe(true);
    expect(new Sightlines(bare(), [across(front + near + 3)]).sees(A, FOOT, B, FOOT)).toBe(false);
    // (and the enemy's own hedge, likewise)
    expect(new Sightlines(bare(), [across(B.y - B.d / 2 - near + 1)]).sees(A, FOOT, B, FOOT)).toBe(true);
  });

  it('a wall or a garden hedge hides men from men, not tanks from tanks; a hedgerow hides both', () => {
    for (const kind of ['wall', 'garden']) {
      const L = new Sightlines(bare(), [across(450, kind)]);
      expect(L.sees(A, FOOT, B, FOOT)).toBe(false);
      expect(L.sees(A, TANK, B, TANK)).toBe(true);
    }
    expect(LAND.los.hedge.wall).toBeLessThan(TANK);
    expect(LAND.los.hedge.wall).toBeGreaterThan(FOOT);
    expect(new Sightlines(bare(), [across(450, 'hedgerow')]).sees(A, TANK, B, TANK)).toBe(false);
  });

  it('a gap in a hedge before one flank is enough: the middles\' line shut, a flank\'s open', () => {
    const gappy = [across(450, 'hedgerow', 0, 520), across(450, 'hedgerow', 600, 1000)];
    const L = new Sightlines(bare(), gappy);
    const ea = A.d / 2, eb = B.d / 2;
    expect(L.open(A.x, A.y, FOOT, ea, B.x, B.y, FOOT, eb)).toBe(false);
    expect(L.sees(A, FOOT, B, FOOT)).toBe(true);
  });

  it('woods: more than LAND.hide.forest metres of them between the two fronts shut it; less, not', () => {
    const wood = (y0: number, y1: number): LandField => bare((_x, y) => (y > y0 && y < y1 ? { g: G('woods') } : {}));
    expect(new Sightlines(wood(375, 525), []).sees(A, FOOT, B, FOOT)).toBe(false);
    expect(new Sightlines(wood(400, 475), []).sees(A, FOOT, B, FOOT)).toBe(true);
    expect(LAND.hide.forest).toBe(100);
    // (a block standing in a wood sees out of its own ground)
    const deep = bare((_x, y) => (y < 330 ? { g: G('woods') } : {}));
    expect(new Sightlines(deep, []).sees(A, FOOT, B, FOOT)).toBe(true);
  });

  it('houses: more than LAND.los.built metres shut it, suburb\'s scattered houses counting half', () => {
    const town = (g: number, y0: number, y1: number): LandField => bare((_x, y) => (y > y0 && y < y1 ? { g } : {}));
    expect(new Sightlines(town(G('buildings'), 400, 475), []).sees(A, FOOT, B, FOOT)).toBe(false);
    expect(new Sightlines(town(G('industry'), 400, 475), []).sees(A, FOOT, B, FOOT)).toBe(false);
    expect(new Sightlines(town(G('buildings'), 425, 450), []).sees(A, FOOT, B, FOOT)).toBe(true);
    expect(new Sightlines(town(G('suburb'), 400, 475), []).sees(A, FOOT, B, FOOT)).toBe(true);
    expect(new Sightlines(town(G('suburb'), 350, 525), []).sees(A, FOOT, B, FOOT)).toBe(false);
  });

  it('the ground: a rise between hides; an even slope, a hollow or a crest one stands on do not', () => {
    const rise = bare((_x, y) => (y > 425 && y < 475 ? { h: 15 } : {}));
    expect(new Sightlines(rise, []).sees(A, FOOT, B, FOOT)).toBe(false);
    expect(new Sightlines(bare((_x, y) => ({ h: 10 + y * 0.08 })), []).sees(A, FOOT, B, FOOT)).toBe(true);
    expect(new Sightlines(bare((_x, y) => ({ h: 10 - 8 * Math.exp(-(((y - 450) / 60) ** 2)) })), []).sees(A, FOOT, B, FOOT)).toBe(true);
    // a reverse slope: the block's front on the crest sees down the far side
    const crest = bare((_x, y) => ({ h: y < 320 ? 20 : 20 - (y - 320) * 0.05 }));
    expect(new Sightlines(crest, []).sees(A, FOOT, B, FOOT)).toBe(true);
  });

  it('a river\'s bed lies as the 3D game draws it: 2 m under its lowest bank within 6 cells; the open sea keeps its level', () => {
    // hills at 40 m, the rules' river at sea level less 2 (field.ts), three cells wide; a sea along the north edge
    const f = bare((x, y) => (y > 900 ? { g: G('water'), h: -2 } : x > 475 && x < 550 ? { g: G('water'), h: -2 } : { h: 40 + x / 100 }));
    const H = riverBeds(f), at = (x: number, y: number): number => H[Math.floor(y / 25) * 40 + Math.floor(x / 25)];
    // (the cell at column 20: its lowest dry cell within 6 is column 14's, 40 m and its 362.5 m east over 100)
    const low = 40 + ((20 - 6) * 25 + 12.5) / 100;
    // the river's water joins the sea: one body, not every cell of it banked, so it keeps the rules' level
    expect(at(500, 500)).toBe(-2);
    const g = bare((x) => (x > 475 && x < 550 ? { g: G('water'), h: -2 } : { h: 40 + x / 100 }));
    const R = riverBeds(g), here = R[20 * 40 + 20];
    expect(here).toBeCloseTo(low - 2, 6);
    expect(new Sightlines(g, []).heightAt(510, 510)).toBeCloseTo(low - 2, 6);
    expect(heightAt(g, 510, 510)).toBe(-2);
  });

  it('a hedge the target lines gives its cover to a blow across it; the striker\'s own hedge, or one further off, none', () => {
    const t: Body = { x: 500, y: 600, face: Math.PI, w: 150, d: 40 };
    const cover = (kind: string, y: number): string | null => new Sightlines(bare(), [across(y, kind)]).bank(500, 100, t);
    expect(cover('hedgerow', 585)).toBe('woods');
    expect(cover('bank', 585)).toBe('woods');
    expect(cover('wall', 585)).toBe('rock');
    expect(cover('garden', 585)).toBe('rough');
    expect(cover('hedgerow', 540)).toBe(null);
    expect(cover('hedgerow', 110)).toBe(null);
    for (const g of Object.values(LAND.los.bank)) expect(LAND.cover[g]).toBeLessThan(1);
  });

  it('its figures are the rules\' own where it says so', () => {
    expect(LAND.los.calm).toBe(LAND.snipers.slip.secs);
    expect(LAND.los.clear).toBe(LAND.snipers.slip.clear);
    expect(LAND.los.far).toBe(LAND.reach.art);
    expect(LAND.los.bank).toEqual({ hedgerow: 'woods', bank: 'woods', garden: 'rough', wall: 'rock' });
  });
});

// ---- In the battle ----------------------------------------------------------------------------------------------------

/**
 * A plains battle laid bare (flat open ground, no river), its staffs asleep: the first foot block of each side 'gap'
 * metres apart across the middle, the rest drawn back to their own edges, far out of reach. Before the clock starts.
 */
function duel(gap = 120, sight = true, hedges: { kind: string; points: [number, number][] }[] = []): { b: Sim; a: LandUnit; d: LandUnit } {
  const b = new LandBattle(s('plains', 1.2, 3)) as Sim;
  b.ai.att = b.ai.def = false;
  b.sight = sight;
  const f = b.field as LandField;
  f.ground.fill(0); f.height.fill(10);
  delete f.dugInto; delete f.beneath;
  const foot = (side: Side): LandUnit => b.units.find((u: LandUnit) => u.side === side && u.kind === 'inf')!;
  const a = foot('att'), d = foot('def');
  let i = 0;
  for (const u of b.units as LandUnit[]) {
    if (u === a || u === d) continue;
    u.x = 100 + ((i++ * 170) % 2800); u.y = u.side === 'att' ? 40 : 1960; u.face = u.side === 'att' ? 0 : Math.PI; u.home = [u.x, u.y]; u.path = []; u.order = null;
  }
  d.x = 1500; d.y = 1000; d.face = Math.PI; d.home = [d.x, d.y];
  a.x = 1500; a.face = 0;
  for (let off = 600; off > 0; off -= 0.5) { a.y = d.y - off; if (b.gap(a, d) <= gap) break; }
  a.home = [a.x, a.y]; a.path = []; a.order = null; d.path = []; d.order = null;
  if (hedges.length) b.hedgesOn(hedges, []);
  return { b, a, d };
}

describe('in the battle, with it on', () => {
  it('a block strikes the enemy it can see, and not one behind a hedge: targetOf would have', () => {
    const open = duel(120);
    expect(open.b.seenTargetOf(open.a)).toBe(open.d);
    const hid = duel(120, true, [across(940, 'hedgerow', 1300, 1700)]);
    expect(hid.b.seenTargetOf(hid.a)).toBe(null);
    expect(hid.b.targetOf(hid.a)).toBe(hid.d);
    // (ordered to attack it, or a gun told to fire on it: still not)
    hid.a.order = { kind: 'attack', x: hid.d.x, y: hid.d.y, target: hid.d.id };
    expect(hid.b.seenTargetOf(hid.a)).toBe(null);
  });

  it('where every line is open its choice is targetOf\'s own, a whole battle long, to the last figure', () => {
    // A ticket with no water on its field: the drawn heights are the rules' own there.
    // (Close fighting, LAND.los.close, laid aside: how hard a blow lands, not who it falls on.)
    const t = [1, 2, 3, 4, 5, 6].map((n) => withTeams(s('hills', 1.2, n))).find((x) => !new LandBattle(x).field.ground.some((g: number) => [G('water'), G('blown'), G('bridge')].includes(g)))!;
    const off = fight(t, (b) => { b.measured = true; b.cutters = true; b.escort = true; });
    const on = fight(t, (b) => { b.measured = true; b.cutters = true; b.escort = true; b.sight = true; b.canSee = () => true; b.watched = () => true; b.closeIn = () => 1; });
    expect(line(on)).toBe(line(off));
  }, LONG);

  it('fire from far back falls on what a block of its side sees, or what its aircraft overhead see in the open', () => {
    // (the defence's guns, 600 m behind its foot block, on the attack's foot block before it)
    const gun = (x: ReturnType<typeof duel>): LandUnit => {
      const g = x.b.units.find((u: LandUnit) => u.side === 'def' && u.kind === 'art' && !u.team)!;
      g.x = x.d.x + 200; g.y = x.d.y + 600; g.face = Math.PI; g.home = [g.x, g.y];
      return g;
    };
    const seen = duel(120), g1 = gun(seen);
    expect(seen.b.direct(g1, seen.a)).toBe(false);
    expect(seen.b.mayStrike(g1, seen.a)).toBe(true);
    // a hedge across the guns' own way, none across their foot's: still seen, by the foot
    const shielded = duel(120, true, [{ kind: 'hedgerow', points: [[1550, 1300], [1720, 1300]] }]), g2 = gun(shielded);
    expect(shielded.b.canSee(g2, shielded.a)).toBe(false);
    expect(shielded.b.canSee(shielded.d, shielded.a)).toBe(true);
    expect(shielded.b.mayStrike(g2, shielded.a)).toBe(true);
    // nobody of theirs sees it: no fire on it
    const blind = duel(120, true, [across(940, 'hedgerow', 0, 3000)]), g3 = gun(blind);
    expect(blind.b.mayStrike(g3, blind.a)).toBe(false);
    // their aircraft over the field see it in the open, never in woods
    const air = duel(120, true, [across(940, 'hedgerow', 0, 3000)]), g4 = gun(air);
    air.b.strikes.push({ side: 'def', ended: false });
    expect(air.b.mayStrike(g4, air.a)).toBe(true);
    const wood = duel(120, true, [across(940, 'hedgerow', 0, 3000)]), g5 = gun(wood);
    wood.b.strikes.push({ side: 'def', ended: false });
    (wood.b.field as LandField).ground.fill(G('woods'));
    expect(wood.b.mayStrike(g5, wood.a)).toBe(false);
  });

  it('a man lining a hedge bank, struck across it, takes the bank\'s cover from LAND.cover; struck from far back, or a tank, not', () => {
    const near = LAND.hide.hedge.near;
    // (the hedge laid just before the target's front, toward the striker: it lines it; the target stands at y 1000)
    const lined = (kind: string): { kind: string; points: [number, number][] } => across(1000 - 20 - near / 2, kind, 1300, 1700);
    // (where the attack's block stands, 120 m off: its front, and half the near before it)
    const a0 = (): number => duel(120).a.y + 20 + near / 2;
    const ground = (sight: boolean, kind: string, tank = false): number => {
      const { b, a, d } = duel(120, sight, [lined(kind)]);
      if (tank) d.kind = 'arm';
      expect(b.canSee(a, d)).toBe(true);
      return b.blow(a, d).ground;
    };
    expect(ground(false, 'hedgerow')).toBe(LAND.cover.open);
    expect(ground(true, 'hedgerow')).toBe(LAND.cover.woods);
    expect(ground(true, 'bank')).toBe(LAND.cover.woods);
    expect(ground(true, 'wall')).toBe(LAND.cover.rock);
    expect(ground(true, 'garden')).toBe(LAND.cover.rough);
    expect(ground(true, 'hedgerow', true)).toBe(LAND.cover.open);
    // the attack's foot lining a hedge toward the defence: its foot's fire across it meets the bank, its guns' from far
    // back do not
    const { b, a, d } = duel(120, true, [across(a0(), 'hedgerow', 1300, 1700)]);
    const g = b.units.find((u: LandUnit) => u.side === 'def' && u.kind === 'art' && !u.team)!;
    g.x = a.x; g.y = a.y + 1000; g.face = Math.PI;
    expect(b.blow(d, a).ground).toBe(LAND.cover.woods);
    expect(b.blow(g, a).ground).toBe(LAND.cover.open);
  });

  it('a block sent at an enemy it cannot see walks on at it; off, it stands where it would have fought', () => {
    const go = (sight: boolean): LandUnit => {
      const { b, a, d } = duel(100, sight, [across(940, 'hedgerow', 1300, 1700)]);
      a.order = { kind: 'attack', x: d.x, y: d.y, target: d.id };
      b.move(a);
      return a;
    };
    const on = go(true), off = go(false);
    expect(on.path.length).toBeGreaterThan(0);
    expect(on.speed).toBeGreaterThan(0);
    expect(off.path.length).toBe(0);
  });

  it('the blow\'s height bonus reads a river\'s bed as drawn: no "from above" on men in a mountain river from its bank', () => {
    for (const n of [5, 6, 7, 8, 9]) {
      const b0 = new LandBattle(s('mountain', 1.2, n, { river: true })) as Sim;
      const f = b0.field as LandField, H = riverBeds(f);
      let k = -1, bank = -1;
      for (let i = 0; i < f.ground.length && k < 0; i++) {
        if (f.ground[i] !== G('water') || H[i] === f.height[i]) continue;
        const c = i % f.cols, r = (i - c) / f.cols;
        for (const [dc, dr] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
          const q = (r + dr) * f.cols + c + dc;
          if (q >= 0 && q < f.ground.length && f.ground[q] === G('open') && f.height[q] - f.height[i] > LAND.height.over && f.height[q] - H[i] <= LAND.height.over) { k = i; bank = q; break; }
        }
      }
      if (k < 0) continue;
      const blowAt = (sight: boolean): number => {
        const b = new LandBattle(s('mountain', 1.2, n, { river: true })) as Sim;
        b.sight = sight;
        const u = b.units.find((x: LandUnit) => x.side === 'att' && x.kind === 'inf')!, t = b.units.find((x: LandUnit) => x.side === 'def' && x.kind === 'inf')!;
        const at = (q: number): [number, number] => [((q % f.cols) + 0.5) * f.cell, (Math.floor(q / f.cols) + 0.5) * f.cell];
        [u.x, u.y] = at(bank); [t.x, t.y] = at(k);
        b.rng = { next: () => 0.5 };
        return b.blow(u, t).dmg;
      };
      expect(blowAt(false) / blowAt(true)).toBeCloseTo(LAND.height.up, 9);
      return;
    }
    throw new Error('no mountain river with a bank to test from');
  });

  it('with hiding on, a block gone quiet in cover hides again after LAND.los.calm seconds; firing, or off, it does not', () => {
    const quiet = (sight: boolean, enemyAt: number | null): Sim => {
      const { b, a, d } = duel(enemyAt ?? 120, sight, []);
      b.hideOn();
      // the enemy drawn off out of everyone's reach, or left where it can fight
      if (enemyAt === null) { a.y = 40; a.home = [a.x, a.y]; }
      for (const u of b.units as LandUnit[]) if (u.side === 'att' && u !== a) { u.y = 40; u.home = [u.x, u.y]; }
      b.step();
      expect(d.hid).toBeUndefined();
      // woods round it once the clock has run (it walked in, as it were)
      const f = b.field as LandField;
      for (let i = 0; i < f.ground.length; i++) { const x = ((i % f.cols) + 0.5) * f.cell, y = (Math.floor(i / f.cols) + 0.5) * f.cell; if (Math.abs(x - d.x) < 110 && Math.abs(y - d.y) < 50) f.ground[i] = G('woods'); }
      return { b, d };
    };
    const run = (b: Sim, secs: number): void => { const end = b.t + secs; while (!b.over && b.t < end - 1e-9) b.step(); };
    const on = quiet(true, null);
    run(on.b, LAND.los.calm - 1);
    expect(on.d.hid).toBeUndefined();
    run(on.b, 2);
    expect(on.d.hid).toBe(true);
    expect(on.b.log.some((e: { what: string; unit?: number }) => e.what === 'land:hidden' && e.unit === on.d.id)).toBe(true);
    const off = quiet(false, null);
    run(off.b, LAND.los.calm + 5);
    expect(off.d.hid).toBeUndefined();
    const fighting = quiet(true, 120);
    run(fighting.b, LAND.los.calm + 5);
    expect(fighting.d.hid).toBeUndefined();
  });

  it('the news says of a block on the march through the woods that it is out of sight, never that it has gone to ground', () => {
    const news = (marching: boolean): string => {
      const { b, a, d } = duel(120, true, []);
      b.hideOn();
      b.ticket = { ...b.ticket, def: { ...b.ticket.def, human: true } };
      for (const u of b.units as LandUnit[]) if (u.side === 'att') { u.y = 40; u.home = [u.x, u.y]; }
      a.y = 40;
      b.step();
      const f = b.field as LandField;
      for (let i = 0; i < f.ground.length; i++) if (Math.abs((Math.floor(i / f.cols) + 0.5) * f.cell - d.y) < 150) f.ground[i] = G('woods');
      if (marching) b.send(d, { kind: 'move', x: 100, y: d.y });
      const end = b.t + LAND.los.calm + 5;
      while (!b.over && b.t < end - 1e-9) b.step();
      return b.log.find((e: { what: string; unit?: number }) => e.what === 'land:hidden' && e.unit === d.id)?.text ?? '';
    };
    expect(news(true)).toMatch(/is out of the enemy's sight in the woods\.$/);
    expect(news(false)).toMatch(/has gone to ground in the woods\.$/);
  });

  // (The land testers' SCREENS2-4, 26 December 2026: marching divisions "sprang their ambush" on nobody, again and again,
  // and for 25 seconds the fire back at each counted half.)
  it('only a block that lies in wait springs an ambush (trueambush): on the march through the woods it is never hidden, and shooting at empty cover is no ambush', () => {
    const run = (rule: boolean, marching: boolean): { hid: number; sprung: number; soft: number } => {
      const { b, a, d } = duel(120, true, []);
      b.hideOn();
      b.trueambush = rule;
      b.ticket = { ...b.ticket, def: { ...b.ticket.def, human: true } };
      for (const u of b.units as LandUnit[]) if (u.side === 'att') { u.y = 40; u.home = [u.x, u.y]; }
      a.y = 40;
      b.step();
      const f = b.field as LandField;
      for (let i = 0; i < f.ground.length; i++) if (Math.abs((Math.floor(i / f.cols) + 0.5) * f.cell - d.y) < 150) f.ground[i] = G('woods');
      if (marching) b.send(d, { kind: 'move', x: 100, y: d.y });
      const end = b.t + LAND.los.calm + 5;
      let soft = 0;
      while (!b.over && b.t < end - 1e-9) {
        // (fire laid on the cover ahead of it, whoever is there)
        if (d.hid) d.search = [d.x, d.y - 200] as never;
        b.step();
        if (d.unloc !== undefined) soft++;
      }
      const told = (what: string, is: string): number => b.log.filter((e: { what: string; unit?: number; text?: string }) => e.what === what && e.unit === d.id && (e.text ?? '').includes(is)).length;
      return { hid: told('land:hidden', ''), sprung: told('land:found', 'springs its ambush'), soft };
    };
    const was = run(false, true), now = run(true, true), lying = run(true, false);
    expect(was.sprung).toBeGreaterThan(0);
    expect(was.soft).toBeGreaterThan(0);
    expect(now).toEqual({ hid: 0, sprung: 0, soft: 0 });
    // (standing still it hides as before, and shooting at nobody it is found, with no ambush told and no soft fire back)
    expect(lying.hid).toBeGreaterThan(0);
    expect([lying.sprung, lying.soft]).toEqual([0, 0]);
  });

  it('a set piece with the game\'s hedges and every row he plays with runs to its end; the drill, watching, changes nothing', () => {
    const lb = livePiece('normandy-1944', 4, { ...ON, sight: true } as never);
    const { hedges, gates } = bocage(lb.sim.field.w, lb.sim.field.h);
    lb.hedges(hedges as never, gates as never);
    lb.to(120, 2000);
    const bare_ = livePiece('normandy-1944', 4, { ...ON, sight: true } as never);
    bare_.hedges(hedges as never, gates as never);
    (bare_.sim as Sim).drill = null;
    while ((bare_.sim as Sim).t < 120 - 1e-9 && !bare_.sim.over) bare_.sim.step();
    expect(lb.sim.sight).toBe(true);
    // (the events aside: the live battle hands its events to the 3D game as it goes)
    const fig = (b: Sim): string => digest(JSON.stringify({ t: b.t, units: JSON.parse(sig(b)).units, log: b.log }));
    expect(fig(lb.sim)).toBe(fig(bare_.sim));
    // its blocks fought (the hedges do not stop the battle), and some saw no one they could strike
    expect(lb.sim.units.some((u: LandUnit) => u.str < u.str0)).toBe(true);
  }, LONG);
});

// ---- The 3D game's side (Unreal-only files, read as text: they cannot be built here) -----------------------------------

describe("the 3D game's side", () => {
  const src = (f: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${f}`, 'utf8');
  it('one row on the Battle rules card, off there, shipped on, and passed by the bridge to the rules', () => {
    expect(src('Battle/LandLive.cpp')).toMatch(/\{ TEXT\("sight"\), TEXT\("Line of sight"\), TEXT\("[^"]+ Off: [^"]+"\), TEXT\("TheaterLandNoSight"\), false, TEXT\("TheaterLandRuleSight"\) \}/);
    expect(src('Release2Ship.cpp')).toMatch(/\{ TEXT\("sight"\), EKind::LandRule, TEXT\(""\), TEXT\(""\), TEXT\("sight"\), true, /);
    const bridge = readFileSync('unreal/TheaterCommand/Rules/land-bridge.ts', 'utf8');
    expect(bridge).toContain('sight: opts?.sight === true');
    expect(bridge).toContain('sight: o.sight === true');
    expect(livePiece('normandy-1944', 2, { me: null, sight: true }).sim.sight).toBe(true);
    expect(livePiece('normandy-1944', 2, { me: null }).sim.sight).toBe(false);
  });
});
