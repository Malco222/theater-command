// The shore guns' eyes in the air, for both sides (release 2; the design director's ruling A, 26 November 2026 17:19Z,
// which replaces the sky part of ruling 5). Behind the shore guns' switch (fleets.ts shoreGunsOn). An invader who had
// won the sky was the only one skyOver ever named, so the holder of a coast could never have eyes in the air over it:
// a fault against one rule for every side. With the switch on:
//   in a battle    gunfire from the sea reads the battle's own reckoning of the sky (game.ts assess), worked out once
//                  there, the one the battle card's 'Air' line shows: the side it says holds the sky has eyes in the
//                  air, the other side has not, and 'Contested' gives them to neither; a landing reads the same,
//                  and its card says that same sky over the beach (it said only a sky won in the air war);
//   outside one    a shelling reads the air rules' own reading (air.ts skyHeld) against the nations shelled, the troops'
//                  nations or the holder of the town or city: the holder of a port whose fighters still come up has
//                  them when it shells the besiegers in its fields, and a sky the enemy has won denies them; where the
//                  troops shelled are of more than one nation, the sky must be held against every one of them;
//   carriers       a carrier with its aircraft aboard gives them as before, whatever the sky;
//   the card       'aircraft of its side, which hold the sky' for the holder's side as for the invader's.
// Off, none of it is read: no spotting, no gunfire, the same save.
import { describe, expect, it } from 'vitest';
import { AIR, AIRWAR, fightersOver, skyHeld, skyOver } from '../src/campaign/air';
import { SHORE, bombard, detach, gunWeight, planBombard, setShoreGuns, shoreSpot, whyNotBombard } from '../src/campaign/fleets';
import { assess, createGame, relocate, resolveBattle } from '../src/campaign/game';
import { gunfireOver } from '../src/campaign/gunfire';
import { wingShare } from '../src/campaign/carriers';
import { closedTo, planLanding, zoneOf } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { garrisonOf, joinTown } from '../src/campaign/siege';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Fleet, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const P = SHORE.spot;
type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

/** A grand campaign with Britain at the table, played until she is at war with Germany and it is her month (seed 3: September 1939). Played once, then read back from its save for each case. */
let britainText: string | null = null;
function britain(): Game {
  if (!britainText) {
    const g = startOpen(createGame(3, 'UK'));
    for (let m = 0; m < 12 && !britainText; m++) {
      let guard = 0;
      while (!humanUp(g) && guard++ < 200) stepAI(g);
      beginHuman(g);
      if (g.nations.UK.atWar.length && g.nations.GER.atWar.includes('UK')) britainText = saveGame(g);
      else endHuman(g);
    }
    if (!britainText) throw new Error('Britain never went to war');
  }
  return loadGame(britainText)!;
}
const named = (g: Game, name: string, nat: string): Fleet => g.fleets.find((f) => f.name === name && f.nat === nat)!;
const place = (g: Game, name: string): Region => g.regions.find((r) => r.name === name)!;
/** Two battleships split off a fleet, without its carriers, on patrol in sea `z` and fit. */
function squadron(g: Game, from: Fleet, z: number): Fleet {
  const sq = detach(g, from, { bb: 2 })!;
  sq.zone = z; sq.stance = 'patrol'; sq.ready = 1;
  expect(sq.ships.cv).toBe(0);
  return sq;
}
/** How many times the record of who has won the sky over one province is read while `fn` runs. */
function skyReads(g: Game, region: number, fn: () => void): number {
  const real = g.sky;
  let n = 0;
  g.sky = new Proxy(real, { get: (t, k, r) => { if (k === String(region)) n++; return Reflect.get(t, k, r); } });
  try { fn(); } finally { g.sky = real; }
  return n;
}
/** What a fleet's gunfire kept of its weight of fire for its spotting: its W over its weight by the ground's cover. */
const kept = (g: Game, W: number, f: Fleet, r: Region): number => W / (gunWeight(g, f) * (AIRWAR.ground.cover[r.terrain] ?? 1));

// ---- In a battle ----------------------------------------------------------------------------------------------------

/**
 * A British corps at Hanover attacking Bremen (plains, on the North Sea), held by one German corps in the open; off
 * Bremen two British battleships and two German ones, the rest of the Home Fleet in harbour, so that neither side's
 * squadron is kept out of the sea by the other's. The air of the war is set by hand: every air force rated `airs` (none
 * where not named) and no air group ashore with an aircraft but those of the nations in `groups` (the carriers keep
 * their own), so the card's 'Air' line is the air edge's alone; nobody has won the sky over Bremen.
 */
function bremen(on: boolean, airs: Record<string, number>, groups: string[] = []): { g: Game; r: Region; uk: Corps; ger: Corps; ours: Fleet; theirs: Fleet; home: Fleet } {
  const g = britain();
  setShoreGuns(g, on);
  for (const n of Object.values(g.nations)) n.air = airs[n.id] ?? 0;
  for (const f of g.airFleets) if (f.ship === undefined && !groups.includes(f.nat)) { f.ftr = 0; f.bmr = 0; }
  const r = place(g, 'Bremen');
  delete g.sky[r.id];
  const nsea = zoneOf(g, 'nsea');
  expect(r.seas).toEqual([nsea]);
  const home = named(g, 'Home Fleet', 'UK');
  const ours = squadron(g, home, nsea);
  home.stance = 'port';
  const theirs = squadron(g, named(g, 'Battle Fleet', 'GER'), nsea);
  expect(closedTo(g, nsea, 'UK')).toBe(false);
  expect(closedTo(g, nsea, 'GER')).toBe(false);
  const uk = g.corps.find((c) => c.name === 'Northern Command')!;
  relocate(g, uk, place(g, 'Hanover'));
  const ger = g.corps.find((c) => c.nat === 'GER' && c.kind === 'inf' && !c.dead && !g.regions[c.reg].seas.length)!;
  relocate(g, ger, r);
  ger.dug = false; ger.org = 0.9;
  return { g, r, uk, ger, ours, theirs, home };
}
/** The battle card's 'Air' line, and what each side's squadron kept for its spotting. Both sides have troops ashore. */
function battle(s: ReturnType<typeof bremen>): { air: string; att: number; def: number; a: ReturnType<typeof assess> } {
  const a = assess(s.g, [s.uk], s.r);
  const k = (side: 'att' | 'def', f: Fleet): number => kept(s.g, a.sea![side].fleets.find((x) => x.id === f.id)!.W, f, s.r);
  return { air: a.lines.find((l) => l.label === 'Air')!.value, att: k('att', s.ours), def: k('def', s.theirs), a };
}

describe('in a battle, the battle\'s own sky (ruling A)', () => {
  it('the defender off its own coast, where the card says the defender holds the sky, has eyes in the air; the attacker has not', () => {
    const s = bremen(true, { GER: 2 });
    // Nobody has won it: skyOver names nobody, so before ruling A the holder could never have had them.
    expect(skyOver(s.g, s.r.id)).toBeNull();
    const b = battle(s);
    expect(b.air).toBe('Defender holds the sky');
    expect(b.def).toBeCloseTo(Math.min(1, P.base + P.ashore + P.air), 9);
    expect(b.att).toBeCloseTo(P.base + P.ashore, 9);
    // Card and result: the battle books what its own assessment said.
    const rep = resolveBattle(s.g, [s.uk], s.r);
    expect(rep.sea).toEqual({ att: Math.round(b.a.sea!.att.n * 1000) / 1000, def: Math.round(b.a.sea!.def.n * 1000) / 1000 });
  });

  it('and the reverse: where the card says the attacker holds the sky, the attacker\'s fleet has them and the defender\'s has not', () => {
    const b = battle(bremen(true, { UK: 2 }));
    expect(b.air).toBe('Attacker holds the sky');
    expect(b.att).toBeCloseTo(Math.min(1, P.base + P.ashore + P.air), 9);
    expect(b.def).toBeCloseTo(P.base + P.ashore, 9);
  });

  it('\'Contested\' gives them to neither side', () => {
    const b = battle(bremen(true, {}));
    expect(b.air).toBe('Contested');
    expect(b.att).toBeCloseTo(P.base + P.ashore, 9);
    expect(b.def).toBeCloseTo(P.base + P.ashore, 9);
    // An edge inside the card's 0.15 is contested too: a little more air on one side is not the sky.
    const close = battle(bremen(true, { UK: 5, GER: 4 }));
    expect(close.air).toBe('Contested');
    expect(close.att).toBeCloseTo(P.base + P.ashore, 9);
    expect(close.def).toBeCloseTo(P.base + P.ashore, 9);
  });

  it('a sky won in the air war is the side\'s that won it, whatever the air edge', () => {
    const s = bremen(true, { GER: 2 });
    s.g.sky[s.r.id] = { nat: 'UK', turn: s.g.turn };
    const b = battle(s);
    expect(b.air).toBe(`The ${s.g.nations.UK.adj} air force has won the sky here`);
    expect(b.att).toBeCloseTo(Math.min(1, P.base + P.ashore + P.air), 9);
    expect(b.def).toBeCloseTo(P.base + P.ashore, 9);
  });

  it('a sky held by numbers is the side\'s that holds it; a carrier with its aircraft aboard still gives them, whoever holds the sky', () => {
    /**
     * The same, with a British carrier and a battleship split off the Home Fleet, the carrier's aircraft with her, off
     * Bremen too; and two more German battleships, so that the sea stays open to both sides.
     */
    const decks = (groups: string[]): { s: ReturnType<typeof bremen>; cv: Fleet } => {
      const s = bremen(true, {}, groups);
      const cv = detach(s.g, s.home, { bb: 1, cv: 1 })!;
      cv.zone = s.ours.zone; cv.stance = 'patrol'; cv.ready = 1;
      s.theirs.ships.bb += 2;
      expect(wingShare(s.g, cv)).toBeGreaterThan(0);
      expect(closedTo(s.g, cv.zone, 'GER')).toBe(false);
      expect(closedTo(s.g, cv.zone, 'UK')).toBe(false);
      return { s, cv };
    };
    const read = ({ s, cv }: ReturnType<typeof decks>): { air: string; cv: number; ours: number; theirs: number } => {
      const a = assess(s.g, [s.uk], s.r);
      const at = (side: 'att' | 'def', f: Fleet): number => kept(s.g, a.sea![side].fleets.find((x) => x.id === f.id)!.W, f, s.r);
      return { air: a.lines.find((l) => l.label === 'Air')!.value, cv: at('att', cv), ours: at('att', s.ours), theirs: at('def', s.theirs) };
    };
    // The carrier's aircraft up, too few to hold the sky by their numbers, and nothing of Germany's: contested. The
    // carrier's aircraft spot for her own ships all the same; nobody else has eyes in the air.
    const few = read(decks([]));
    expect(few.air).toBe('Contested');
    expect(few.cv).toBeCloseTo(Math.min(1, P.base + P.ashore + P.air), 9);
    expect(few.ours).toBeCloseTo(P.base + P.ashore, 9);
    expect(few.theirs).toBeCloseTo(P.base + P.ashore, 9);
    // The Luftwaffe up over its own coast as well: Germany's side holds it by its numbers. The carrier's aircraft still
    // spot for her own ships; the squadron beside them, without a carrier, has no eyes in the air.
    const ger = read(decks(['GER']));
    expect(ger.air).toBe('The defender\'s air force holds the sky here by its numbers');
    expect(ger.cv).toBeCloseTo(Math.min(1, P.base + P.ashore + P.air), 9);
    expect(ger.ours).toBeCloseTo(P.base + P.ashore, 9);
    expect(ger.theirs).toBeCloseTo(Math.min(1, P.base + P.ashore + P.air), 9);
  });

  it('a landing reads the same: the side the card gives the sky has the eyes', () => {
    const land = (airs: Record<string, number>): { air: string; att: number; def: number } => {
      const s = bremen(true, airs);
      const port = s.g.regions.find((x) => x.ctrl === 'UK' && x.port && x.seas.includes(zoneOf(s.g, 'nsea')))!;
      relocate(s.g, s.uk, port);
      const p = planLanding(s.g, [s.uk], s.r);
      expect(p.why).toBeNull();
      const a = p.assess!;
      expect(a.sea!.landing).toBe(true);
      const k = (side: 'att' | 'def', f: Fleet): number => kept(s.g, a.sea![side].fleets.find((x) => x.id === f.id)!.W, f, s.r);
      return { air: a.lines.find((l) => l.label === 'Air')!.value, att: k('att', s.ours), def: k('def', s.theirs) };
    };
    // The landing's troops are still at sea: nobody of theirs is ashore to spot for the ships off the beach.
    const theirs = land({ GER: 2 });
    expect(theirs.air).toBe('Defender holds the sky');
    expect(theirs.att).toBeCloseTo(P.base, 9);
    expect(theirs.def).toBeCloseTo(Math.min(1, P.base + P.ashore + P.air), 9);
    const ours = land({ UK: 2 });
    expect(ours.air).toBe('Attacker holds the sky');
    expect(ours.att).toBeCloseTo(P.base + P.air, 9);
    expect(ours.def).toBeCloseTo(P.base + P.ashore, 9);
  });

  it('the landing card says the sky the guns read: nobody has won it and the British are ahead on the edge, and it says he holds it; off, as before', () => {
    const HOLD = 'You hold the sky over the beach.', NOT = 'You do not hold the sky over the beach.';
    const card = (on: boolean, airs: Record<string, number>, won = false): { lines: string[]; air: string; a: ReturnType<typeof assess>; sky: boolean; att: number } => {
      const s = bremen(on, airs);
      if (won) s.g.sky[s.r.id] = { nat: 'UK', turn: s.g.turn };
      const port = s.g.regions.find((x) => x.ctrl === 'UK' && x.port && x.seas.includes(zoneOf(s.g, 'nsea')))!;
      relocate(s.g, s.uk, port);
      const p = planLanding(s.g, [s.uk], s.r);
      expect(p.why).toBeNull();
      expect(p.defended).toBe(true);
      TC().load(saveGame(s.g));
      const out = TC().landingPlan([s.uk.id], s.r.id) as { ok: boolean; lines: string[] };
      expect(out.ok).toBe(true);
      expect(out.lines.filter((l) => l === HOLD || l === NOT).length).toBe(1);
      const a = p.assess!;
      const f = a.sea?.att.fleets.find((x) => x.id === s.ours.id);
      return { lines: out.lines, air: a.lines.find((l) => l.label === 'Air')!.value, a, sky: p.sky, att: f ? kept(s.g, f.W, s.ours, s.r) : -1 };
    };
    // Nobody has won the sky over Bremen (skyOver names nobody: the old reading said he did not hold it), and the
    // British are ahead on the air edge: the battle's 'Air' line, the guns' eyes and the card all say his side holds it.
    const ahead = card(true, { UK: 2 });
    expect(ahead.sky).toBe(false);
    expect(ahead.air).toBe('Attacker holds the sky');
    expect(ahead.a.skySide).toBe('att');
    expect(ahead.att).toBeCloseTo(P.base + P.air, 9);
    expect(ahead.lines).toContain(HOLD);
    // The Germans ahead, or the sky contested: he does not hold it, and his guns have no eyes in the air.
    for (const airs of [{ GER: 2 }, {}] as Record<string, number>[]) {
      const c = card(true, airs);
      expect(c.a.skySide).toBe(airs.GER ? 'def' : null);
      expect(c.att).toBeCloseTo(P.base, 9);
      expect(c.lines).toContain(NOT);
    }
    // Won by his side in the air war, whatever the edge: he holds it, as the card always said.
    const won = card(true, { GER: 2 }, true);
    expect(won.a.skySide).toBe('att');
    expect(won.lines).toContain(HOLD);
    // Off: no reckoning is passed on, and the card reads the sky won in the air war alone, as before.
    const off = card(false, { UK: 2 });
    expect('skySide' in off.a).toBe(false);
    expect(off.air).toBe('Attacker holds the sky');
    expect(off.lines).toContain(NOT);
    expect(card(false, { GER: 2 }, true).lines).toContain(HOLD);
  });

  it('gunfireOver takes the reading it is given and works out none of its own', () => {
    const s = bremen(true, { GER: 2 });
    const aN = new Set(['UK']), dN = new Set(['GER']);
    const at = (sky: 'att' | 'def' | null, side: 'att' | 'def', f: Fleet): number => kept(s.g, gunfireOver(s.g, aN, dN, s.r, {}, sky)![side].fleets.find((x) => x.id === f.id)!.W, f, s.r);
    expect(at('att', 'att', s.ours)).toBeCloseTo(Math.min(1, P.base + P.ashore + P.air), 9);
    expect(at('att', 'def', s.theirs)).toBeCloseTo(P.base + P.ashore, 9);
    expect(at('def', 'att', s.ours)).toBeCloseTo(P.base + P.ashore, 9);
    expect(at('def', 'def', s.theirs)).toBeCloseTo(Math.min(1, P.base + P.ashore + P.air), 9);
    expect(at(null, 'att', s.ours)).toBeCloseTo(P.base + P.ashore, 9);
    expect(at(null, 'def', s.theirs)).toBeCloseTo(P.base + P.ashore, 9);
  });
});

// ---- Outside a battle -------------------------------------------------------------------------------------------------

/** Kent, a British port on the Channel besieged: its British corps inside the town, a German corps in its fields, and two British battleships (no carriers) off it. */
function kent(on: boolean): { g: Game; r: Region; sq: Fleet } {
  const g = britain();
  setShoreGuns(g, on);
  const r = place(g, 'Kent');
  expect(r.ctrl).toBe('UK');
  expect(r.port).toBe(true);
  for (const c of r.units.filter((u) => u.nat === 'UK')) { r.units.splice(r.units.indexOf(c), 1); joinTown(g, r, c); }
  expect(garrisonOf(r).some((c) => c.nat === 'UK' && c.kind !== 'fort')).toBe(true);
  const ger = g.corps.find((c) => c.nat === 'GER' && c.kind === 'inf' && !c.dead && !c.town)!;
  relocate(g, ger, r);
  expect(r.units).toContain(ger);
  ger.org = 0.9; ger.dug = false;
  const sq = squadron(g, named(g, 'Home Fleet', 'UK'), zoneOf(g, 'channel'));
  return { g, r, sq };
}

describe('outside a battle, the air rules\' reading against the nations shelled (ruling A)', () => {
  it('the holder of a port shelling the besiegers in its fields has them while its fighters come up; a sky the enemy has won denies them', () => {
    const { g, r, sq } = kent(true);
    expect(whyNotBombard(g, sq, r, 'troops', 'UK')).toBeNull();
    // Nobody has won the sky over Kent, and Fighter Command still comes up over it against Germany.
    expect(skyOver(g, r.id)).toBeNull();
    expect(fightersOver(g, r.id, 'GER')).toBeGreaterThanOrEqual(AIR.sky.least);
    expect(skyHeld(g, 'UK', r.id, 'GER')).toBe(true);
    const text = saveGame(g);
    const plan = planBombard(g, sq, r, 'troops', 'UK');
    expect(plan.spot).toEqual({ spot: Math.min(1, P.base + P.ashore + P.air), ashore: true, air: 'sky', closed: false });
    expect(plan.lines.find((l) => l.label === 'Spotting')!.value).toBe('Its side\'s troops ashore and its side\'s aircraft, which hold the sky');
    // The shelling applies what the card says.
    expect(bombard(g, sq, r, 'troops', 'UK')!.spot).toBe(plan.spot!.spot);
    // Germany has won the sky over Kent: Fighter Command's fighters are still there, but the sky is not his side's.
    const h = loadGame(text)!;
    const hr = h.regions[r.id], hsq = h.fleets.find((f) => f.id === sq.id)!;
    h.sky[r.id] = { nat: 'GER', turn: h.turn };
    expect(skyOver(h, r.id)).toBe('GER');
    expect(fightersOver(h, r.id, 'GER')).toBeGreaterThanOrEqual(AIR.sky.least);
    const lost = planBombard(h, hsq, hr, 'troops', 'UK');
    expect(lost.spot).toEqual({ spot: P.base + P.ashore, ashore: true, air: null, closed: false });
    expect(lost.lines.find((l) => l.label === 'Spotting')!.value).toBe('Its side\'s troops ashore');
    expect(lost.cut).toBeCloseTo(plan.cut * (P.base + P.ashore) / Math.min(1, P.base + P.ashore + P.air), 12);
  });

  it('with troops of more than one nation shelled, the sky must be held against every one of them', () => {
    const { g, r, sq } = kent(true);
    expect(shoreSpot(g, sq, r, ['GER']).air).toBe('sky');
    // Italy, at war with nobody, stands in for a foe the holder's fighters do not come up against: against her the sky is
    // nobody's, and with her troops among those shelled, the shelling has no eyes in the air.
    expect(fightersOver(g, r.id, 'ITA')).toBe(0);
    expect(shoreSpot(g, sq, r, ['ITA']).air).toBeNull();
    expect(shoreSpot(g, sq, r, ['GER', 'ITA']).air).toBeNull();
    // Nobody shelled, nobody to hold the sky against.
    expect(shoreSpot(g, sq, r, []).air).toBeNull();
  });

  it('a town or a city reads it against its holder; an invader\'s won sky reads the same words as the holder\'s', () => {
    const g = britain();
    setShoreGuns(g, true);
    const r = place(g, 'Hamburg');
    expect(r.ctrl).toBe('GER');
    const sq = squadron(g, named(g, 'Home Fleet', 'UK'), zoneOf(g, 'nsea'));
    // Germany's fighters come up over her own city, which is no sky of Britain's.
    expect(fightersOver(g, r.id, 'UK')).toBeGreaterThanOrEqual(AIR.sky.least);
    expect(planBombard(g, sq, r, 'city').spot!.air).toBeNull();
    // Britain has won the sky over Hamburg: it is her side's against its holder.
    g.sky[r.id] = { nat: 'UK', turn: g.turn };
    const plan = planBombard(g, sq, r, 'city');
    expect(plan.spot!.air).toBe('sky');
    expect(plan.lines.find((l) => l.label === 'Spotting')!.value).toBe('Its side\'s aircraft, which hold the sky');
  });
});

// ---- The switch off ---------------------------------------------------------------------------------------------------

describe('the switch off', () => {
  it('nothing is read: no spotting, no gunfire, the same plan and battle whoever holds the sky', () => {
    // His own port's besiegers cannot be shelled at all, as before.
    const k = kent(false);
    expect(whyNotBombard(k.g, k.sq, k.r, 'troops', 'UK')).toBe('The enemy does not hold Kent.');
    // An enemy coast: the sky over it is not read for the plan, which is the same with the sky won or not and has no
    // spotting on it; and the plan changes nothing.
    const g = britain();
    const r = place(g, 'Hamburg');
    const sq = squadron(g, named(g, 'Home Fleet', 'UK'), zoneOf(g, 'nsea'));
    let before: ReturnType<typeof planBombard> | null = null;
    expect(skyReads(g, r.id, () => { before = planBombard(g, sq, r, 'troops'); })).toBe(0);
    g.sky[r.id] = { nat: 'UK', turn: g.turn };
    const text = saveGame(g);
    const won = planBombard(g, sq, r, 'troops');
    expect('spot' in won).toBe(false);
    expect(won).toEqual(before);
    expect(saveGame(g)).toBe(text);
    // On, the same plan reads it.
    setShoreGuns(g, true);
    expect(skyReads(g, r.id, () => planBombard(g, sq, r, 'troops'))).toBeGreaterThan(0);
    // A battle on the coast: no gunfire, whoever holds the sky.
    for (const airs of [{ GER: 2 }, { UK: 2 }, {}] as Record<string, number>[]) {
      const s = bremen(false, airs);
      expect(gunfireOver(s.g, new Set(['UK']), new Set(['GER']), s.r, {}, 'att')).toBeNull();
      const a = assess(s.g, [s.uk], s.r);
      expect('sea' in a).toBe(false);
      expect(a.lines.map((l) => l.label)).not.toContain('Gunfire from the sea');
    }
  });
});
