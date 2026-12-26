// Open ground next door, and the armies that have nothing worth doing (release 2; the campaign playtest of 24 December
// 2026, finds 1 and 10).
//
// Germany, June to November 1941: 44 of 150 march orders were walks into enemy ground with nobody on it, each of them two
// presses. And of the armies the game said were WAITING, most had nothing to do: 27 of 27, 23 of 23, 19 of 30 had no
// attack of 40% or better and no open ground beside them. So this reads the front once, for the page MOVE THE ARMY
// (moves-open.ts), for the pill that counts the waiting armies (round.ts, handed `worth`), and for one row of the list:
//
//   goals    the enemy provinces nobody is seen in, each with the army that would walk in, who goes and who stays;
//   left     those the press leaves alone, and why;
//   armies   his waiting armies at the front, each with what is worth doing there, or nothing;
//   idle     those with nothing: what one press tells to hold (holdIdle), until something changes (settleLulls);
//   rings    the enemy towns with an army inside and nobody round them, and who would close the ring (26 December 2026).
//
// It reads the map as his own side sees it (sightOf, the reports on his map, the attack card's own forecast) and orders
// nothing but HOLD THIS LINE, which is the player's own book-keeping (round.ts). No rule of the war reads this file and no
// computer country asks it: only the bridge does. The book-keeping is two flags for each corps, written by his press alone:
//   lull:ID   where it was told to hold for want of anything to do (beside round.ts held:ID, and written as that is):
//             the region's id + 1, twice, and 1 more where an enemy he could see already stood next door
//   back:ID   the month it came back by itself and where, as MONTH * 100000 + the region's id + 1
//
// The dear part is the forecast of an attack, about a millisecond each. It is reckoned once for a province, not once for
// an army, and kept until the corps that could fight there change: so it is paid as the month opens, and an order costs
// again only for the provinces next to it.
import type { Corps, Game, Region } from './types';
import { chanceAgainst } from './arrived';
import { allied, atWar, ensureSupply, fights, gunsRule, hostileUnits, roomForAll, storesEnd } from './game';
import { SIGHT, sightOf } from './intel';
import { guardFor } from './leftempty';
import { lastBlow } from './lastblow';
import { boundBy, vowKey } from './promised';
import { blocked } from './rivers';
import { armyRound, atFront, holdArmy, holdsLine, lullKey, waitsToSail, wantsOrder } from './round';
import { seatKeepers, seatLeftOpen } from './seat';
import { ghostAt, ghostsOf } from './spyreport';
import { fieldCtrl } from './siege';
import { heldNow, mustHold, takenOn } from './takenheld';
import { attackOutlook, candidates, gatesAfter, marchOutlook, openingForce, reach, seatHeldBack, stormOutlook, toldToStay, townSiege, whyNotAttack } from './turn';

/** The chance from which an attack is worth asking him about: find 10's own line, a toss-up or better on the attack's card. */
export const FAIR = 0.4;
/** Enemy corps beside an army that outweigh it by this much put it in danger; the same beside open ground make walking in his own choice, not the staff's. */
export const OUTWEIGHED = 2;

/** Why an army is worth his eye: an attack of FAIR or better (`at`, with its chance), open ground it can walk into, a town it can lay siege to, or danger. */
export type Worth = { what: 'attack' | 'storm'; at: number; chance: number } | { what: 'open'; at: number } | { what: 'ring'; at: number } | { what: 'danger'; at: number };

/** Enemy ground nobody is seen in, and the army that would walk in. */
export interface OpenGoal {
  to: number;
  from: number;
  /** The corps that go, and how many of the army stay where it stands: as a guard, for an attack that looks fair, or because the ground leads no further. */
  go: number[];
  stay: number;
  keep: 'guard' | 'attack' | 'end' | '';
  /** The enemy corps he can see beside that ground (his reports counted), and whether they outweigh those that go two to one and have a fair chance of driving them out again. */
  foes: number;
  risky: boolean;
  /** The town there has a guard of its own, which opens its gates to this force. */
  gates: boolean;
  /** Its harbour is what the army that walks in needs: no supplies reach it where it stands (thirsty). */
  quay?: boolean;
  /** The enemy that gives up the moment it is his (lastblow.ts): then no want of supplies bars the way. */
  ends?: string;
}
/** Open ground the press leaves alone: the army beside it is needed where it stands (`guard`, or in the capital), no supplies would follow, the town's own guard would fight, every corps beside it goes elsewhere, or that army has no supplies and a harbour to take first (`quay`). */
export interface OpenLeft {
  to: number;
  from: number;
  why: 'guard' | 'capital' | 'seat' | 'supplies' | 'town' | 'busy' | 'quay';
  /**
   * Of a `guard`: the one corps that could take the ground if he says so all the same, and how many of the army would stay.
   * (The playtest of 25 December 2026: Kwangju, beside Pusan, lay open for 14 months of America's war. The staff would not
   * leave Pusan for it, and the page had no button for him to say otherwise.)
   */
  go?: number;
  stay?: number;
  /** As for OpenGoal. */
  ends?: string;
}
/**
 * An enemy town whose army has drawn back inside it, with nobody of the enemy in the country round it and nobody of his at
 * the gates. (The second night of whole campaigns, 26 December 2026: Germany's armies stood on every side of Paris from
 * December 1940 to August 1941, 28 divisions to the 4 corps inside, and MOVE THE ARMY said "nothing worth doing". It was no
 * attack, since nobody stood in the field, and no open ground, since somebody stood in the town. Surrounded, France sued for
 * peace in three months. Britain stood before El Alamein from January to September the same way.)
 * And a town that only its own guard holds, and which would not open its gates: Milan stood so for eleven months of Germany's
 * war in Italy, one corps' march away, with four corps idle in the rear. It is offered where the storm, made ready a month
 * later, looks fair.
 */
export interface RingGoal {
  to: number;
  /** The provinces they come from, the corps that march, and how many of those armies stay on guard. */
  from: number[];
  go: number[];
  stay: number;
  /** The corps inside the town, as its own card counts them; 0 where only its guard holds it, and then the chance of the storm made ready next month. */
  inside: number;
  chance?: number;
  /** Beside the town, the ground of another enemy with a larger army than his that touches none of his side's today: the siege would open a road to it (doorOf). */
  door?: number;
  /** As for OpenGoal; and where the siege would open such a road. */
  foes: number;
  risky: boolean;
}
/** Divisions at their strength that must march for each corps inside before a siege is worth asking him about. */
export const RING = 1.5;
/** One of his armies beside the enemy that waits for an order. */
/** `foes`: the enemy corps he can see beside it. */
export interface FrontArmy { reg: number; corps: number[]; untouched: boolean; foes: number; worth: Worth | null }
export interface Front { goals: OpenGoal[]; left: OpenLeft[]; rings: RingGoal[]; armies: FrontArmy[]; worth: Set<number>; idle: number[] }

const NOTHING: Front = { goals: [], left: [], rings: [], armies: [], worth: new Set(), idle: [] };

/** Divisions at their strength, as leftempty.ts weighs who stands where: guns and engineers hold no ground alone. */
export const weight = (g: Game, cs: Corps[]): number => cs.reduce((sum, c) => sum + (gunsRule(g) && !fights(c) ? 0 : c.divs * c.str), 0);

// ---- The forecasts, kept ------------------------------------------------------------------------------------------------

let kept: { g: Game; turn: number; at: Map<string, { sig: string; v: number }> } | null = null;
/** A forecast, reckoned once and kept until its signature changes, for the month of one campaign. */
function keep(g: Game, key: string, sig: string, work: () => number): number {
  if (!kept || kept.g !== g || kept.turn !== g.turn) kept = { g, turn: g.turn, at: new Map() };
  const was = kept.at.get(key);
  if (was && was.sig === sig) return was.v;
  let v = -1;
  try { v = work(); } catch { v = -1; }
  kept.at.set(key, { sig, v });
  return v;
}
const mark = (cs: Corps[]): string => cs.map((c) => `${c.id}.${c.reg}.${Math.round(c.str * 1000)}.${Math.round(c.org * 100)}.${c.ap > 0 ? 1 : 0}.${c.dug ? Math.round((c.dugFor ?? 0) * 10) : ''}`).join();
/** The last reading of the whole front, kept while nothing it reads has changed: a picture drawn again for a click costs the sum below, a tenth of a millisecond. */
let whole: { g: Game; sum: string; front: Front } | null = null;
/** One number for all that readFront looks at: who asks for orders, every corps' place, strength and moves, who holds each province, and what he sees of it. */
function sumOf(g: Game, round: { reg: number; corps: number[]; untouched: boolean }[], seen: Uint8Array): string {
  let n = 17, m = 5;
  const add = (v: number): void => { n = (Math.imul(n, 31) + v) | 0; m = (Math.imul(m, 1000003) ^ v) | 0; };
  for (const a of round) { add(a.reg); add(a.untouched ? 1 : 0); for (const id of a.corps) add(id); }
  for (const c of g.corps) if (!c.dead) { add(c.id * 1000 + c.reg); add(Math.round(c.str * 1000)); add(Math.round(c.org * 100)); add(Math.round(c.ap * 4) * 8 + (c.supplied ? 4 : 0) + (c.fought ? 2 : 0) + (c.town === undefined ? 0 : 1)); }
  const who = new Map<string, number>();
  for (const r of g.regions) { let k = who.get(r.ctrl); if (k === undefined) who.set(r.ctrl, (k = who.size)); add(k * 4 + seen[r.id]); }
  return `${g.turn}/${n}/${m}/${wings(g)}/${g.nations[g.human!].atWar.join()}/${ghostsOf(g).map((x) => `${x.reg}.${x.corps}`).join()}/${vowKey(g)}`;
}
/** Where his aircraft are based: a group moved to another field may turn an attack. */
const wings = (g: Game): string => { let n = 0; for (const f of g.airFleets) if (f.nat === g.human) n = (n * 31 + f.base + 7) % 1000003; return `${n}`; };

/**
 * The chance the attack's card would open with for this province: everyone the roads will carry, but not the army of his
 * capital where its going would leave the city open, nor the armies he told to stay where they are (turn.ts openingForce); or
 * with his capital's army where `seat` asks.
 */
function chanceAt(g: Game, r: Region, seat: boolean, air: string, asked: Map<string, number>): number {
  const key = `${seat ? 'c' : 'f'}${r.id}`, was = asked.get(key);
  if (was !== undefined) return was; // (two armies beside one province: one attack)
  const stay = toldToStay(g, [], r), all = stay.length ? candidates(g, r).filter((c) => !stay.some((x) => x.c === c)) : candidates(g, r);
  const v = !all.length ? -1 : keep(g, key, `${mark(all)}/${mark(r.units)}/${r.ctrl}${r.fort?.lv ?? 0}/${air}`, () => {
    const back = seatHeldBack(g, [], r);
    if (seat && !back) return -1; // (nobody was held back: the forecast without `seat` is the same one)
    const force = seat || !back ? all : all.filter((c) => !back.corps.includes(c));
    return force.length ? attackOutlook(g, openingForce(g, force, r).corps, r)?.chance ?? -1 : -1;
  });
  asked.set(key, v);
  return v;
}

// ---- What the front looks like -----------------------------------------------------------------------------------------

/** The enemy in the field in a province's neighbours, and with `own` in the province itself, as his map shows them: how many corps, and their weight. `but`: a neighbour left out of the count. */
export function foesBeside(g: Game, me: string, reg: number, seen: Uint8Array, own = false, but = -1): { n: number; weight: number } {
  const out = { n: 0, weight: 0 };
  for (const j of own ? [reg, ...g.regions[reg].nb] : g.regions[reg].nb) {
    if (j === but) continue;
    const there = foesIn(g, me, j, seen);
    out.n += there.n;
    out.weight += there.weight;
  }
  return out;
}

/** The enemy in the field in one province, as his map shows them, an army last reported there among them: the count every page and row takes. */
export function foesIn(g: Game, me: string, reg: number, seen: Uint8Array): { n: number; weight: number } {
  if (!seen[reg]) return { n: 0, weight: 0 };
  const there = g.regions[reg].units.filter((u) => !u.dead && u.kind !== 'fort' && atWar(g, u.nat, me) && (!gunsRule(g) || fights(u)));
  const out = { n: there.length, weight: weight(g, there) };
  for (const x of ghostAt(g, reg, me)?.list ?? []) if (atWar(g, x.nat, me)) { out.n += x.corps; out.weight += x.divs; }
  return out;
}

interface Beside { a: { reg: number; corps: Corps[] }; can: Corps[] }

/** The best an army could do by fighting this month: the first attack, or assault on the town it stands round, that its card gives FAIR or better. */
function fairFor(g: Game, me: string, a: { reg: number; corps: Corps[] }, air: string, asked: Map<string, number>, sworn: ReturnType<typeof boundBy>): Worth | null {
  const from = g.regions[a.reg], able = a.corps.filter((c) => c.ap > 0 && fights(c) && !sworn.has(c.id));
  if (!able.length) return null;
  for (const j of from.nb) {
    const r = g.regions[j];
    if (!hostileUnits(g, r, me).length || whyNotAttack(g, r) || !able.some((c) => !blocked(g, c, r))) continue;
    let chance = chanceAt(g, r, false, air, asked);
    if (chance < FAIR && from.id === g.nations[me].capital) chance = Math.max(chance, chanceAt(g, r, true, air, asked));
    if (chance >= FAIR) return { what: 'attack', at: j, chance };
  }
  if (atWar(g, me, from.ctrl)) {
    const chance = keep(g, `s${from.id}`, `${mark(from.units)}/${mark(from.garr ?? [])}/${air}`, () => stormOutlook(g, from.id)?.chance ?? -1);
    if (chance >= FAIR) return { what: 'storm', at: from.id, chance };
  }
  return null;
}

/** An army is in danger where the enemy he can see beside it outweighs all of his side there two to one, or where a corps of it has no supplies. */
function inDanger(g: Game, me: string, a: { reg: number; corps: Corps[] }, foes: number): boolean {
  if (a.corps.some((c) => !c.supplied)) return true;
  const r = g.regions[a.reg], ours = [...r.units, ...(r.garr ?? [])].filter((u) => !u.dead && allied(g, u.nat, me));
  return foes > OUTWEIGHED * weight(g, ours);
}

/**
 * An army no supplies reach, on ground with no harbour of its side's there or next door. (America at Rome, November 1943:
 * three corps had come ashore and were cut off. Anzio, the harbour beside them, lay empty, and TAKE 3 OPEN PROVINCES sent
 * them to Tuscany, the Marche and the Abruzzo: "Anzio: left alone, every corps at Rome that can be spared goes elsewhere".)
 */
const thirsty = (g: Game, me: string, a: { reg: number; corps: Corps[] }): boolean =>
  a.corps.some((c) => !c.supplied) && ![g.regions[a.reg], ...g.regions[a.reg].nb.map((j) => g.regions[j])].some((r) => r.port && allied(g, me, r.ctrl));

/** The front as it stands for these armies of his (see the head of this file). */
function readFront(g: Game, me: string, list: { reg: number; corps: Corps[]; untouched: boolean }[], seen: Uint8Array): Front {
  const out: Front = { goals: [], left: [], rings: [], armies: [], worth: new Set(), idle: [] };
  const air = wings(g), asked = new Map<string, number>(), foes = new Map<number, { n: number; weight: number }>();
  const beside = (reg: number): { n: number; weight: number } => { let v = foes.get(reg); if (!v) foes.set(reg, (v = foesBeside(g, me, reg, seen))); return v; };
  ensureSupply(g);
  // (promised.ts: troops he promised at a place walk into no other, and fight only where they stand.)
  const sworn = boundBy(g);

  // The enemy provinces beside them that nobody is seen in: in full view, no army and no report of one, nobody inside the
  // town and nobody at its gates. What stands in the way of the press is noted beside each.
  const open = new Map<number, Beside[]>(), bar = new Map<number, OpenLeft['why']>(), gates = new Map<number, Beside[]>();
  const last = new Map<number, string>(), blow = (j: number): { ends?: string } => (last.get(j) ? { ends: last.get(j) } : {});
  const shut = new Map<number, { inside: number; guard: number; by: Beside[] }>(); // (towns an army or their own guard holds shut, with nobody round them: RingGoal)
  const shuts = (j: number, v: { inside: number; guard: number }, one: Beside): void => { shut.set(j, { inside: v.inside, guard: v.guard, by: [...(shut.get(j)?.by ?? []), one] }); };
  for (const a of list) for (const j of g.regions[a.reg].nb) {
    const r = g.regions[j];
    if (!atWar(g, me, r.ctrl) || seen[j] !== SIGHT.full || r.units.some((u) => !u.dead) || ghostAt(g, j, me)) continue;
    const can = a.corps.filter((c) => { const e = reach(g, c).get(j); return !!e && !e.attack && !sworn.has(c.id) && !waitsToSail(g, c); });
    if (!can.some(fights)) continue;
    const v = townSiege(g, j);
    const one: Beside = { a, can };
    if (v && !v.by && v.inside > 0 && !storesEnd(g, me, r)) shuts(j, v, one);
    if (v && (v.inside !== 0 || v.by)) continue;
    open.set(j, [...(open.get(j) ?? []), one]);
    if (!last.has(j)) last.set(j, lastBlow(g, me, j) ?? '');
    if (storesEnd(g, me, r) && !last.get(j)) bar.set(j, 'supplies');
    if (v && v.guard > 0) {
      // (Only the town's own guard: ground he walks into only where the march's own card says that it opens its gates.)
      const meets = keep(g, `t${j}.${a.reg}`, `${mark(can)}/${Math.round(v.guard * 100)}`, () => { const m = marchOutlook(g, can, j); return m?.meets === 'gates' ? 1 : 0; });
      if (meets === 1) gates.set(j, [...(gates.get(j) ?? []), one]);
      else { if (!bar.has(j)) bar.set(j, 'town'); if (bar.get(j) === 'town') shuts(j, v, one); }
    }
  }
  for (const [j, by] of gates) { open.set(j, by); if (bar.get(j) === 'town') bar.delete(j); }

  // A harbour beside an army that has no supplies comes before all else, and until it is taken that army goes nowhere else.
  const dry = new Set(list.filter((a) => thirsty(g, me, a)).map((a) => a.reg));
  const quay = (j: number): Beside | undefined => { const r = g.regions[j]; return dry.size && r.port && r.seas.length && !bar.has(j) ? open.get(j)?.find((x) => dry.has(x.a.reg)) : undefined; };
  const bound = new Set([...open.keys()].flatMap((j) => { const x = quay(j); return x ? [x.a.reg] : []; }));

  // Who of each army may go: everyone but the guard its province needs (leftempty.ts guardFor), nobody where the capital
  // would lie open, and never the last troops that keep taken ground from its own people (takenheld.ts).
  const free = new Map<number, { go: Corps[]; why: OpenLeft['why'] }>();
  const mayGo = (a: { reg: number; corps: Corps[] }): { go: Corps[]; why: OpenLeft['why'] } => {
    let v = free.get(a.reg);
    if (v) return v;
    let most: { to: number; can: Corps[] } | null = null;
    for (const [j, by] of open) for (const x of by) if (x.a.reg === a.reg && bar.get(j) === undefined && (!most || x.can.length > most.can.length)) most = { to: j, can: x.can };
    v = most ? spared(a, most.to, most.can) : { go: [], why: 'busy' };
    free.set(a.reg, v);
    return v;
  };
  /** Of the corps of an army that can walk into a place, those that may. */
  const spared = (a: { reg: number; corps: Corps[] }, to: number, can: Corps[]): { go: Corps[]; why: OpenLeft['why'] } => {
    const target = g.regions[to];
    const plan = guardFor(g, me, can, target, undefined, undefined, seen), go = plan ? plan.go : can;
    const shut = seatLeftOpen(g, me, can, target, seen);
    // (As many as the city needs stay in it, not all of them: seat.ts seatKeepers.)
    const kept = shut ? shut.stay ?? seatKeepers(g, me, can, seen) : [];
    let v: { go: Corps[]; why: OpenLeft['why'] } = { go: kept.length ? go.filter((c) => !kept.includes(c)) : go, why: shut ? 'capital' : 'guard' };
    if (v.go.length && takenOn(g)) {
      const here = g.regions[a.reg], near = [here, ...here.nb.map((j) => g.regions[j])].filter((r) => mustHold(g, r));
      if (near.length && !here.units.some((u) => !u.dead && allied(g, u.nat, me) && !v!.go.includes(u))) {
        if (v.go.length > 1) { const least = v.go.filter(fights).sort((p, q) => p.divs * p.str - q.divs * q.str)[0]; if (v.go.filter(fights).length > 1) v.go = v.go.filter((c) => c !== least); }
        else if (near.some((r) => !heldNow(g, r, { id: v.go[0].id, to }))) v.go = [];
      }
    }
    // (The small countries' playtest of 25 December 2026, find 7: five corps left Damascus, a goal, for an empty desert, and
    // it stood open for a year.) A town that counts, a capital or a place with works is never left by all: one corps stays, where there is another to go.
    const home = g.regions[a.reg], able = v.go.filter(fights);
    if (able.length > 1 && (home.vp > 0 || home.cap || (home.fac ?? 0) > 0) && ![...home.units, ...(home.garr ?? [])].some((u) => !u.dead && allied(g, u.nat, me) && !v!.go.includes(u))) {
      const least = able.sort((p, q) => p.divs * p.str - q.divs * q.str || p.id - q.id)[0];
      v.go = v.go.filter((c) => c !== least);
    }
    // (The playtest of whole campaigns, 26 December 2026, find 12: "4 corps from Oslo walk in", and Germany took the empty
    // city the same month.) His own capital's last fighting corps stays at home, whoever is or isn't near.
    if (able.length === 1 && home.id === g.nations[me].capital && ![...home.units, ...(home.garr ?? [])].some((u) => !u.dead && fights(u) && allied(g, u.nat, me) && !v!.go.includes(u))) v = { go: [], why: 'seat' };
    if (!v.go.some(fights)) v.go = [];
    return v;
  };

  // One army a goal. Ground where the enemy next door outweighs all that could walk in comes last (the press for all leaves
  // it alone, so it takes nobody from the rest); then the ground with the fewest armies beside it is given first, his own
  // before the enemy's, a capital and the works before the rest, and before all of them the place whose loss ends a war; each goal gets the strongest fighting corps still free of the army with the most of them.
  const spare = new Map<number, Corps[]>(), given = new Map<number, Corps[]>(), by = new Map<number, { reg: number; corps: Corps[] }>();
  const spareOf = (a: { reg: number; corps: Corps[] }): Corps[] => { let v = spare.get(a.reg); if (!v) spare.set(a.reg, (v = [...mayGo(a).go].sort((p, q) => q.divs * q.str - p.divs * p.str || p.id - q.id))); return v; };
  /** The fewest of these, the strongest first, that a town opens its gates to; nobody where it opens them to none. */
  const opensTo = (j: number, from: number, cs: Corps[]): Corps[] => cs.slice(0, Math.max(0, keep(g, `n${j}.${from}`, mark(cs), () => gatesAfter(g, cs, j))));
  const heavy = (j: number): boolean => beside(j).weight > OUTWEIGHED * Math.max(...open.get(j)!.map((x) => weight(g, mayGo(x.a).go.filter((c) => x.can.includes(c)))));
  const opened = new Map<number, number>(); // (how many of them a town was found to open its gates to)
  const order = [...open.keys()].filter((j) => !bar.has(j)).sort((p, q) => {
    const x = g.regions[p], y = g.regions[q];
    return Number(!!last.get(q)) - Number(!!last.get(p)) || Number(!!quay(q)) - Number(!!quay(p)) || Number(heavy(p)) - Number(heavy(q)) || open.get(p)!.length - open.get(q)!.length || Number(y.owner === me) - Number(x.owner === me) || Number(!!y.cap) - Number(!!x.cap) || (y.fac ?? 0) - (x.fac ?? 0) || p - q;
  });
  for (const j of order) {
    const wet = !!quay(j), first = wet || !!last.get(j), hands = open.get(j)!.filter((x) => first || !bound.has(x.a.reg)).map((x) => ({ x, able: spareOf(x.a).filter((c) => fights(c) && x.can.includes(c)) })).filter((h) => h.able.length)
      .sort((p, q) => (wet ? Number(dry.has(q.x.a.reg)) - Number(dry.has(p.x.a.reg)) : 0) || q.able.length - p.able.length || p.x.a.reg - q.x.a.reg);
    const held = hands.length || first ? undefined : open.get(j)!.find((x) => bound.has(x.a.reg));
    if (held) { out.left.push({ to: j, from: held.a.reg, why: 'quay' }); continue; }
    if (!hands.length) {
      const near = open.get(j)!.find((x) => !mayGo(x.a).go.length) ?? open.get(j)![0];
      const why = mayGo(near.a).go.length ? 'busy' : mayGo(near.a).why;
      const could = why === 'guard' ? near.can.filter(fights).sort((p, q) => q.divs * q.str - p.divs * p.str || p.id - q.id)[0] : undefined;
      out.left.push({ to: j, from: near.a.reg, why, ...blow(j), ...(could ? { go: could.id, stay: near.a.corps.filter((c) => c !== could && fights(c)).length } : {}) });
      continue;
    }
    // (The playtest of whole campaigns, 26 December 2026: five German corps at Milan for a year, and neither Genoa, which opened
    // its gates to all five, nor Turin was on a button: one corps was told off for Genoa, which shut its gates on that one.)
    // A town that opens its gates gets as many as they open to, or nobody.
    const told = hands.map((h) => ({ a: h.x.a, first: gates.has(j) ? opensTo(j, h.x.a.reg, h.able) : [h.able[0]] })).find((h) => h.first.length);
    if (!told) { out.left.push({ to: j, from: hands[0].x.a.reg, why: 'town', ...blow(j) }); for (const h of hands) shuts(j, { inside: 0, guard: townSiege(g, j)?.guard ?? 0 }, h.x); continue; }
    given.set(j, told.first);
    if (gates.has(j)) opened.set(j, told.first.length);
    by.set(j, told.a);
    spare.set(told.a.reg, spareOf(told.a).filter((c) => !told.first.includes(c)));
  }
  // The towns to surround: whoever is not needed to walk into open ground, less the guard each province needs, the strongest
  // first, as many as the place takes. The capital first, then by what the town is worth.
  const taken = new Set([...given.values()].flat().map((c) => c.id)), near = new Map<number, number>();
  const along = new Set([...by].filter(([j]) => beside(j).weight > OUTWEIGHED * weight(g, given.get(j)!)).map(([, a]) => a.reg));
  // (Five Norwegian corps went round Stockholm and left two provinces of the line with nobody in them; Germany walked in, and
  // Oslo fell two months on.) A siege ties an army down for months, so ground that touches other land of the enemy's keeps a
  // fighting corps all that while, whoever stands beside it today.
  const lineKept = (a: { reg: number; corps: Corps[] }, to: number, go: Corps[]): Corps[] => {
    const r = g.regions[a.reg];
    // (The second night of whole campaigns, 26 December 2026: Sweden's army beside Trondheim stood idle for fourteen months for
    // fear of Oslo next door, with the whole army of Norway shut up in it by two Swedish corps.) A town his side stands round is no
    // such land: who is in it must first break out.
    if (!r.nb.some((k) => k !== to && atWar(g, me, fieldCtrl(g, g.regions[k]))) || r.units.some((u) => !u.dead && fights(u) && allied(g, u.nat, me) && !go.includes(u))) return go;
    const least = go.filter(fights).sort((p, q) => p.divs * p.str - q.divs * q.str || p.id - q.id)[0];
    return go.filter((c) => c !== least);
  };
  // (Norway in March 1941, at war with Sweden and with Germany beyond the sea: one corps went round Gothenburg, across the
  // strait from Jutland, Germany came over the same month, and Norway had fallen by August. Without the siege it stood.)
  const army = (nat: string): number => weight(g, g.corps.filter((c) => !c.dead && c.nat === nat));
  const doorOf = (to: number): number | undefined => g.regions[to].nb.find((j) => {
    const r = g.regions[j];
    return r.ctrl !== g.regions[to].ctrl && atWar(g, me, r.ctrl) && !r.nb.some((k) => k !== to && allied(g, g.regions[k].ctrl, me)) && army(r.ctrl) > army(me);
  });
  for (const [to, x] of [...shut].sort(([p], [q]) => Number(!!g.regions[q].cap) - Number(!!g.regions[p].cap) || g.regions[q].vp - g.regions[p].vp || p - q)) {
    // (An army with a fair attack from where it stands stays for that, and one whose march into open ground would be outweighed without the rest of it goes there.)
    const go: Corps[] = [], able = x.by.filter((y) => !along.has(y.a.reg) && !fairFor(g, me, y.a, air, asked, sworn)).flatMap((y) => lineKept(y.a, to, spared(y.a, to, y.can.filter((c) => !taken.has(c.id))).go)).sort((p, q) => q.divs * q.str - p.divs * p.str || p.id - q.id);
    for (const c of able) if (roomForAll(g, g.regions[to], [...go, c])) go.push(c);
    if (!go.some(fights) || weight(g, go) < RING * (x.inside || Math.max(1, x.guard))) continue;
    const ready = x.inside ? undefined : given.has(to) ? -1 : keep(g, `r${to}`, `${mark(go)}/${Math.round(x.guard * 100)}`, () => { const m = marchOutlook(g, go, to); return m?.meets === 'guard' ? m.prepared?.chance ?? -1 : -1; });
    if (ready !== undefined && ready < FAIR) continue;
    const from = [...new Set(go.map((c) => c.reg))], foe = beside(to), door = doorOf(to);
    for (const c of go) { taken.add(c.id); near.set(c.reg, to); }
    const stay = from.reduce((sum, j) => sum + g.regions[j].units.filter((u) => !u.dead && u.kind !== 'fort' && u.nat === me && !go.includes(u)).length, 0);
    out.rings.push({ to, from, go: go.map((c) => c.id), stay, inside: x.inside, ...(ready === undefined ? {} : { chance: ready }), ...(door === undefined ? {} : { door }), foes: foe.n, risky: door !== undefined || foe.weight > OUTWEIGHED * weight(g, go) });
  }
  if (out.rings.length) for (const [reg, cs] of spare) spare.set(reg, cs.filter((c) => !taken.has(c.id)));
  // The rest of an army goes along, to the goal of its own that has the most against it, unless an attack from where it
  // stands looks fair: then only the corps that take the ground go, and the rest are left for the attack. How many a
  // place takes is asked where every march asks it (game.ts roomForAll), so an island is never offered more than it holds.
  // Nor does it go where the ground leads no further (the same find: three corps in Sinai, beside Suez, all walked into the
  // empty south of it): nobody of the enemy is seen beside it, and it opens no enemy ground that does not already lie
  // beside them or fall to the same press. One corps takes it, and the rest stand where they are of use.
  const leads = (j: number, from: number): boolean => beside(j).n > 0 || g.regions[j].nb.some((k) => k !== from && !by.has(k) && !g.regions[from].nb.includes(k) && atWar(g, me, g.regions[k].ctrl));
  const waits = new Set<number>(), ends = new Set<number>();
  for (const a of new Set(by.values())) {
    if (fairFor(g, me, a, air, asked, sworn)?.what) { if (spareOf(a).length) waits.add(a.reg); continue; }
    const mine = [...by].filter(([j, x]) => x.reg === a.reg && leads(j, a.reg)).map(([j]) => j);
    if (!mine.length) { if (spareOf(a).length) ends.add(a.reg); continue; }
    for (const c of spareOf(a)) {
      const to = mine.filter((j) => roomForAll(g, g.regions[j], [...given.get(j)!, c]) && open.get(j)!.some((x) => x.a.reg === a.reg && x.can.includes(c))).sort((p, q) => (beside(q).weight - weight(g, given.get(q)!)) - (beside(p).weight - weight(g, given.get(p)!)) || p - q)[0];
      if (to !== undefined) given.get(to)!.push(c);
    }
  }
  for (const [to, cs] of given) {
    // (A town that opens its gates to the whole army may shut them on the part of it that would go.)
    if (gates.has(to) && cs.length !== opened.get(to) && marchOutlook(g, cs, to)?.meets !== 'gates') { out.left.push({ to, from: by.get(to)!.reg, why: 'town', ...blow(to) }); given.delete(to); }
  }
  // (The playtest of 25 December 2026, its fourth round: 17 such provinces taken by hand were all still his three months on.
  // A third of them were no risk at all by the attack card's own reckoning: many corps, worn down to a tenth.)
  const drivenOut = (to: number, cs: Corps[]): boolean => { try { const c = chanceAgainst(g, { ...g.regions[to], ctrl: me }, seen, cs); return c === null || c >= FAIR; } catch { return true; } };
  for (const [to, cs] of given) {
    const from = by.get(to)!.reg, foe = beside(to), leaving = new Set([...given].filter(([j]) => by.get(j)!.reg === from).flatMap(([, x]) => x));
    const stay = g.regions[from].units.filter((u) => !u.dead && u.kind !== 'fort' && (u.nat === me || u.joint === me) && !leaving.has(u)).length;
    out.goals.push({ to, from, go: cs.map((c) => c.id), stay, keep: !stay ? '' : waits.has(from) ? 'attack' : ends.has(from) ? 'end' : 'guard', foes: foe.n, risky: foe.weight > OUTWEIGHED * weight(g, cs) && drivenOut(to, cs), gates: gates.has(to), ...(dry.has(from) && quay(to) ? { quay: true } : {}), ...blow(to) });
  }
  out.goals.sort((p, q) => Number(!!q.ends) - Number(!!p.ends) || Number(!!q.quay) - Number(!!p.quay) || Number(p.risky) - Number(q.risky) || Number(g.regions[q.to].owner === me) - Number(g.regions[p.to].owner === me) || (g.regions[q.to].fac ?? 0) - (g.regions[p.to].fac ?? 0) || p.to - q.to);
  for (const [j, why] of bar) out.left.push({ to: j, from: open.get(j)![0].a.reg, why, ...blow(j) });

  if (out.rings.length) out.left = out.left.filter((x) => x.why !== 'town' || !out.rings.some((y) => y.to === x.to));

  // What is worth doing for each: the cheap answers first, the forecast only where neither is there.
  for (const a of list) {
    const at = [...open].find(([j, x]) => !bar.has(j) && x.some((y) => y.a.reg === a.reg && y.can.some((c) => fights(c) && mayGo(a).go.includes(c))))?.[0];
    const foe = foesBeside(g, me, a.reg, seen, true), ring = near.get(a.reg);
    const worth: Worth | null = at !== undefined ? { what: 'open', at } : ring !== undefined ? { what: 'ring', at: ring } : inDanger(g, me, a, foe.weight) ? { what: 'danger', at: a.reg } : fairFor(g, me, a, air, asked, sworn);
    out.armies.push({ reg: a.reg, corps: a.corps.map((c) => c.id), untouched: a.untouched, foes: foe.n, worth });
    if (worth) out.worth.add(a.reg); else if (a.untouched) out.idle.push(a.reg);
  }
  return out;
}

/**
 * The front as it stands for the armies of his that wait for an order; nothing when it is not his month, and outside the
 * grand campaign. `anew` (a press that orders by it): reckoned afresh, whatever was kept.
 */
export function frontNow(g: Game, seen: Uint8Array = sightOf(g, g.human), anew = false): Front {
  if (g.flags.open !== 1 || !g.human || !g.nations[g.human]?.atWar.length) return NOTHING;
  const round = armyRound(g).filter((a) => a.front);
  if (!round.length) return NOTHING;
  const sum = sumOf(g, round, seen);
  if (anew) kept = whole = null;
  if (whole && whole.g === g && whole.sum === sum) return whole.front;
  const all = new Map(g.corps.map((c) => [c.id, c]));
  const front = readFront(g, g.human, round.map((a) => ({ reg: a.reg, corps: a.corps.map((id) => all.get(id)!), untouched: a.untouched })), seen);
  whole = { g, sum, front };
  return front;
}

// ---- Hold where nothing is worth doing -------------------------------------------------------------------------------

const backKey = (id: number): string => `back:${id}`;

/**
 * HOLD THIS LINE for every waiting army at the front that has nothing worth doing (find 10), at one press: the provinces
 * it posted. The order is the army card's own (round.ts holdArmy), with a mark beside it that says why it was given, so
 * that it ends by itself when that is no longer so (settleLulls). The armies in the rear have a press of their own.
 */
export function holdIdle(g: Game): number[] {
  const front = frontNow(g, undefined, true), idle = new Set(front.idle);
  return front.armies.filter((a) => {
    if (!idle.has(a.reg) || !holdArmy(g, a.reg, true)) return false;
    for (const c of g.regions[a.reg].units) if (holdsLine(g, c)) g.flags[lullKey(c.id)] = (a.reg + 1) * 2 + (a.foes ? 1 : 0);
    return true;
  }).map((a) => a.reg);
}

/** The provinces whose army holds because there was nothing worth doing there. */
export function lulled(g: Game): number[] {
  const out: number[] = [];
  for (const r of g.regions) if (r.units.some((c) => g.flags[lullKey(c.id)] >> 1 === r.id + 1 && holdsLine(g, c))) out.push(r.id);
  return out;
}

/**
 * As his month opens, after round.ts settleStands: an army told to hold because nothing was worth doing there waits for
 * orders again where that has changed: an attack from there looks fair, ground beside it lies open, it is in danger, or an
 * enemy he can see has come next door where none stood when he gave the order (as every order to hold ends, round.ts).
 * And where the front has moved on, so that it no longer stands beside the enemy at all, the order ends without a word.
 * Asked only of the armies under that order: a war in which he never pressed it pays nothing. Returns the provinces.
 */
export function settleLulls(g: Game): number[] {
  const at = new Map<number, Corps[]>();
  let byId: Map<number, Corps> | null = null;
  for (const k of Object.keys(g.flags)) {
    if (k.startsWith('back:')) { if (Math.floor(g.flags[k] / 100000) !== g.turn) delete g.flags[k]; continue; }
    if (!k.startsWith('lull:')) continue;
    byId ??= new Map(g.corps.map((c) => [c.id, c]));
    const c = byId.get(Number(k.slice(5)));
    if (!c || c.dead || g.flags[k] >> 1 !== c.reg + 1 || !holdsLine(g, c)) { delete g.flags[k]; continue; }
    at.set(c.reg, [...(at.get(c.reg) ?? []), c]);
  }
  if (!at.size || !g.human || g.flags.open !== 1) return [];
  // (The playtest of round five, find 1: Lwow fell, the front moved on, and in February five tank corps still held a line in
  // Bukovina with no enemy beside them. An army the war has gone past has nothing left to wait for there: its order ends
  // and it counts among those that wait in the rear, for MOVE THE ARMY to send up.)
  for (const reg of at.keys()) if (!atFront(g, reg)) holdArmy(g, reg, false);
  const list = [...at].filter(([reg]) => atFront(g, reg)).sort((a, b) => a[0] - b[0]).map(([reg, corps]) => ({ reg, corps, untouched: true }));
  const back: number[] = [];
  for (const a of readFront(g, g.human, list, sightOf(g, g.human)).armies) {
    const cs = at.get(a.reg)!;
    if (a.worth || (a.foes && cs.some((c) => !(g.flags[lullKey(c.id)] & 1)))) {
      holdArmy(g, a.reg, false); // (it takes the mark away with the order)
      for (const c of cs) g.flags[backKey(c.id)] = g.turn * 100000 + a.reg + 1;
      back.push(a.reg);
    } else if (!a.foes) for (const c of cs) g.flags[lullKey(c.id)] = (a.reg + 1) * 2; // (they have gone: it wakes when they come again)
  }
  return back;
}

/** The armies that came back this month from holding, and still wait for an order. */
export function lullsBack(g: Game): number[] {
  const out: number[] = [];
  for (const r of g.regions) if (r.units.some((c) => g.flags[backKey(c.id)] === g.turn * 100000 + r.id + 1 && wantsOrder(g, c))) out.push(r.id);
  return out;
}
