// Gunfire from the sea (release 2; Brian 26 November 2026 03:49Z, "battleships should be able to bombard coastal towns
// and troops near them"; the design director's rulings 3, 4 and 8(f), 04:58Z and 05:03Z). Behind the shore guns' switch
// (fleets.ts shoreGunsOn): off, nothing here is read, no field is written and no die is thrown, and every war is the war
// without it.
//
// A land battle fought in a coastal province has each side's fleets at sea on its seas behind it: their guns raise the
// side's strength as close air does (game.ts assess, beside it), the battleships' shells break the works in an attack,
// and each fleet that fires pays for it in readiness and is done for the week, as a ground-support group is. A landing
// from the sea is the same battle with a larger share for the guns off the beach, and no dated row of landing ships.
// The same for every nation and side. Every figure is in fleets.json bombard.shoreGuns.support, marked M.
//
// The forecast and the result are one reckoning: assess() works it out for every odds preview, every staff's planning
// and the battle itself, and bookGunfire() books what the battle's own assessment said.

import type { TicketLine } from '../core/ticket';
import fleetData from '../../data/campaign/fleets.json';
import { AIRWAR, carrierRules, effortBattles } from './air';
import { fleetKnown } from './carriers';
import { allied, atWar, headline } from './game';
import { coastBatteries, gunWeight, heavyShare, rawGuns, shoreGunsOn, shoreSpot, whyNotStandIn, type SHORE as ShoreFigures } from './fleets';
import { inGale } from './heavyseas';
import { SIGHT, sightOf } from './intel';
import { afloatWatch, atSea, craftOf, fleetName, inPassage, keptAfloat, seaRng, shipCount, shipList, sinkShips, type FLEETS as FleetFigures, type GunLine } from './navy';
import { dcOf } from './tech';
import type { Fleet, Game, PlanPhase, Region, Ships } from './types';

// (Read straight from the data, as fleets.ts reads it, so that nothing here depends on the order the modules are loaded in.)
const B = (fleetData as unknown as typeof FleetFigures).bombard;
const SHORE = (fleetData as unknown as { bombard: { shoreGuns: typeof ShoreFigures } }).bombard.shoreGuns;
const S = SHORE.support;
const none = (): Ships => ({ bb: 0, cv: 0, ca: 0, dd: 0, ss: 0 });
const pct = (x: number): string => `${Math.round(x * 100)}%`;
const cap = (s: string): string => s[0].toUpperCase() + s.slice(1);
const listAnd = (xs: string[]): string => (xs.length <= 1 ? xs.join('') : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);

/** One fleet's gunfire over a land battle, as the battle's assessment reckons it. */
export interface SeaGun {
  id: number;
  name: string;
  nat: string;
  /** Its weight of fire as it tells here: the weight by the spotting of its fall of shot and the cover of the ground. */
  W: number;
  /**
   * The share of its cruisers and destroyers the coast's batteries sink before its damage control (the share the dice
   * are thrown at), the same after it (the card's figure), and the readiness their fire costs a fleet with battleships.
   */
  sink: number;
  reply: number;
  wear: number;
}

/** One side's gunfire from the sea: its weight W, its term n (the share it adds to the side's strength), the share of the works it breaks, and the fleets. */
export interface SeaSide {
  W: number;
  n: number;
  /** In the attack only: what the battleships' shells take off the works, before the attack's own guns are counted with them. */
  soften: number;
  fleets: SeaGun[];
  /** Fleets of the side at sea off the province with the guns for it that do not fire, each with the reason in a sentence. */
  held: { id: number; why: string }[];
}

/** Gunfire from the sea over one land battle: each side's, and whether the attack is a landing from the sea. */
export interface Gunfire { att: SeaSide; def: SeaSide; landing: boolean }

/**
 * One side's gunfire over a land battle in province `r` (ruling 3): the fleets at sea on its seas (none in passage to a
 * new base, which is only crossing it), of the side's nations or of an ally at war with the other side, that pass the bar to shell (the raw weight of guns, ruling 1), have the
 * readiness to shell, can stand in this month (no gale over their sea, no sea the enemy holds: ruling 6) and have not
 * fired this battle-week. Each is worth its weight of fire by its spotting (ruling 5) and by the cover of the ground.
 * `sky` is true where the battle's own reckoning gives this side the sky (ruling A): its fleets' eyes in the air.
 */
function sideOf(g: Game, nats: Set<string>, enemies: Set<string>, r: Region, most: number, attack: boolean, sky: boolean): SeaSide {
  const out: SeaSide = { W: 0, n: 0, soften: 0, fleets: [], held: [] };
  const stamp = g.turn * 10 + g.week;
  const cover = AIRWAR.ground.cover[r.terrain] ?? 1;
  let heavy = 0;
  for (const f of g.fleets) {
    // (A fleet in passage to a new base is only crossing the sea it is on: it holds no sea and does nothing on its way,
    // as the shelling of the same coast refuses it, so it is not off the coast for this either [release 2, the far
    // chart; the join of the shore guns onto the Play line, 27 November 2026]. No fleet is in passage on the old chart.)
    if (!atSea(f) || inPassage(f) || !r.seas.includes(f.zone) || !shipCount(f.ships) || !g.nations[f.nat]?.alive) continue;
    const ours = nats.has(f.nat) || ([...nats].some((x) => allied(g, x, f.nat)) && [...enemies].some((e) => atWar(g, f.nat, e)));
    if (!ours || ![...enemies].some((e) => atWar(g, f.nat, e)) || rawGuns(f) < SHORE.least) continue;
    // (A fleet with the guns for it that does not fire is named, with the reason, so the card says why.)
    const why = whyNotStandIn(g, f)
      ?? (f.ready < B.minReady ? `${cap(fleetName(f))} is too worn to stand in to the coast.` : f.fired === stamp ? `${cap(fleetName(f))} has given gunfire to a battle this week already.` : null);
    if (why) { out.held.push({ id: f.id, why }); continue; }
    const W = gunWeight(g, f) * shoreSpot(g, f, r, sky).spot * cover;
    if (W <= 0) continue;
    // (Ruling 7: the one model of the coast's batteries answers it as it answers a shelling; its battleships pay in readiness.)
    const sink = coastBatteries(g, r, f.nat).sink;
    const reply = sink / dcOf(g, f.nat);
    out.fleets.push({ id: f.id, name: f.name, nat: f.nat, W, sink, reply, wear: f.ships.bb > 0 ? SHORE.batteries.bbWear * reply : 0 });
    out.W += W;
    heavy += W * heavyShare(f);
  }
  if (out.W > 0) {
    const k = Math.min(1, out.W / S.full);
    out.n = most * k;
    // (Heavy shells break works in an attack: the battleships' share of the weight that fires.)
    if (attack) out.soften = S.soften * k * (heavy / out.W);
  }
  return out;
}

/**
 * The gunfire from the sea over a land battle in province `target`, for the attack (of `att`'s nations) and the defence
 * (of `def`'s): rulings 3 and 4. Null with the shore guns off or in a province with no coast, so a battle without them is
 * worked out exactly as it always was. A landing from the sea (not an airborne one) takes the landing's larger share.
 * `sky` is the battle's own reckoning of who holds the sky over it, the side its card's 'Air' line names ('att' or
 * 'def'), or null where that line says 'Contested': worked out once in game.ts assess and never again here, so the card
 * and the result agree (the design director's ruling A, 26 November 2026 17:19Z). A landing reads it the same.
 */
export function gunfireOver(g: Game, att: Set<string>, def: Set<string>, target: Region, opts: { sea?: number; air?: boolean }, sky: 'att' | 'def' | null): Gunfire | null {
  if (!shoreGunsOn(g) || !target.seas.length) return null;
  const landing = opts.sea !== undefined && !opts.air;
  return {
    att: sideOf(g, att, def, target, landing ? S.most.landing : S.most.attack, true, sky === 'att'),
    def: sideOf(g, def, att, target, S.most.defence, false, sky === 'def'),
    landing,
  };
}

/** True where any fleet of either side fires: only then is the gunfire written into the assessment and the report. */
export const gunfireTells = (gf: Gunfire | null): gf is Gunfire => !!gf && (gf.att.fleets.length > 0 || gf.def.fleets.length > 0);

/**
 * The battle card's line (ruling 3): who fires for each side, what it adds, what the heavy shells take off the works
 * (`works`: the part of the works' cut that is the ships', after the guns' cap), what the batteries answer with, and
 * why a fleet off the coast does not fire. Null where there is nothing to say. (Plain words for now, for the UI director.)
 * The player's card names a fleet, and says why it holds its fire, only where it is of his own side or his side has
 * found it (carriers.ts fleetKnown): otherwise it is "<adjective> ships" and no more.
 */
export function gunfireLine(g: Game, gf: Gunfire, works: number): TicketLine | null {
  const { att, def } = gf;
  const known = (id: number): Fleet | null => {
    const f = g.fleets.find((x) => x.id === id);
    return f && (g.human === null || allied(g, g.human, f.nat) || fleetKnown(g, f) === 'exact') ? f : null;
  };
  const held = [...att.held, ...def.held].filter((h) => known(h.id)).map((h) => h.why);
  if (!att.fleets.length && !def.fleets.length && !held.length) return null;
  const who = (s: SeaSide): string => listAnd(s.fleets.map((k) => (known(k.id) ? `${fleetName(k)} (weight ${Math.round(k.W)})` : `${g.nations[k.nat]?.adj ?? 'Enemy'} ships`)));
  const value = [att.fleets.length ? `${who(att)} for the ${gf.landing ? 'landing' : 'attack'}` : '', def.fleets.length ? `${who(def)} for the defence` : '']
    .filter(Boolean).join('; ') || 'No fleet off the coast fires';
  const sink = Math.max(0, ...[...att.fleets, ...def.fleets].map((k) => k.reply));
  const wear = Math.max(0, ...[...att.fleets, ...def.fleets].map((k) => k.wear));
  const fx = [
    att.n > 0 ? `${gf.landing ? 'Landing' : 'Attack'} up ${pct(att.n)}` : '',
    def.n > 0 ? `defence up ${pct(def.n)}` : '',
    att.n > 0 || def.n > 0 ? `in full at a weight of ${S.full}, after the spotting of the fall of shot and the cover of the ground` : '',
    works >= 0.005 ? `the battleships' shells take ${pct(works)} more off the works` : '',
    sink > 0 ? `the shore batteries are likely to sink about ${pct(sink)} of the cruisers and destroyers that stand in${wear > 0 ? `, and their fire costs a fleet with battleships about ${pct(wear)} of its readiness` : ''}` : '',
    att.fleets.length || def.fleets.length ? `each fleet that fires pays ${pct(S.ready)} of its readiness and fires once a week` : '',
    ...held,
  ].filter(Boolean);
  const effect = fx.map((t, i) => (i ? t.replace(/\.$/, '') : t[0].toUpperCase() + t.slice(1).replace(/\.$/, ''))).join('; ');
  return { label: 'Gunfire from the sea', value, effect };
}

/**
 * The landing's own line under the shore guns (ruling 4): every nation lands at 'assault' strength and the gunfire of
 * the ships off the beach raises it; and, where landing ships alone used to lift this nation's landings higher, the card
 * states the rule as it is, so he sees why the landing is weaker than it was [the UI director's words, 26 November 2026
 * 17:59Z: a card states the rule; "no longer" is a patch note].
 */
export function landingWords(g: Game, gf: Gunfire, nat: string, sea: number): string {
  const n = gf.att.n;
  const now = n > 0
    ? `Attack cut to ${pct(sea)}; the guns of the ships off the beach bring it back to ${pct(sea * (1 + n))}`
    : `Attack cut to ${pct(sea)}: no fleet with heavy guns stands off the beach to cover it`;
  const was = craftOf(g, nat);
  return was > sea ? `${now}. Landing ships alone do not raise it; only the guns off the beach do` : now;
}

/**
 * Books a land battle's gunfire from the sea to the fleets that fired, once (ruling 3, as bookCloseAir books close air):
 * each pays 'ready' of its readiness, and the batteries' wear where they answered its battleships, loses the cruisers and
 * destroyers they sink (on its own dice, so no other draw moves), is seen from the coast, and is done for the week. A side
 * whose fleets made no difference fires none. Returns each side's share for the report.
 */
export function bookGunfire(g: Game, gf: Gunfire | undefined, r: Region, foes: { att: string; def: string }): { att: number; def: number } | null {
  if (!gf) return null;
  const stamp = g.turn * 10 + g.week;
  for (const [side, foe] of [[gf.att, foes.def], [gf.def, foes.att]] as const) {
    if (!(side.n > 0)) continue;
    for (const k of side.fleets) {
      const f = g.fleets.find((x) => x.id === k.id);
      if (!f) continue;
      const kept = none();
      const sunk = k.sink > 0 ? sinkShips(f, k.sink, seaRng(g, `gunfire:${f.id}:${r.id}:${g.week}:${g.reports.length}`), ['ca', 'dd'], dcOf(g, f.nat), kept) : none();
      f.ready = Math.max(0, f.ready - S.ready - k.wear);
      f.fired = stamp;
      // (A fleet that stands in to a coast is seen from it, as one that shells it is: fleets.ts bombard.)
      if (carrierRules(g)) (f.seen ??= {})[foe] = g.turn;
      afloatWatch.tell?.({ route: 'shore', nat: f.nat, sunk, saved: kept });
      if (shipCount(sunk)) {
        const afloat = keptAfloat(f, kept, "fleet's");
        headline(g, 'battle', `The shore batteries at ${r.name} sink ${shipList(sunk)} of ${fleetName(f)}, standing in to give the battle there gunfire from the sea.${afloat ? ` ${afloat}` : ''}`, f.nat, r.id, { arm: 'sea', won: foe, lost: f.nat });
      }
    }
  }
  const round = (x: number): number => Math.round(x * 1000) / 1000;
  return { att: round(gf.att.n), def: round(gf.def.n) };
}

/**
 * Where a computer staff's admirals stand their fleets with guns (ruling 8(f)): the seas off the coastal battles of its
 * main effort, by its own plan (air.ts effortBattles, as its air staff reads it) and at its own sight. A fleet fits that
 * has the guns to shell and the readiness for it, and no gale over the sea. Null with the shore guns off, or with no such
 * battle: the admirals then weigh their seas exactly as they always did. (Its source is its plan's main effort, not its
 * battles this month; the step that makes a gunline of them is gunlineFrom, the one his staff's gunline calls too.)
 */
export function gunlineOf(g: Game, nat: string, ph?: PlanPhase | null): GunLine | null {
  if (!shoreGunsOn(g) || !ph) return null;
  return gunlineFrom(g, nat, effortBattles(g, nat, ph));
}

/**
 * Where the player's own staff stand his fleets with guns, the navy handed to them (ruling 8(f) for his staff, the
 * design director, 27 November 2026 04:24Z, the second option): the seas off the battles his corps are fighting on a
 * coast, read at his own sight. He makes no plan (22 November) and they make him none, nor any forecast: the battles are
 * the ones fought by his corps since his last month (foughtBattles), never one he has not yet ordered. The step that
 * makes the gunline is the computer's own (gunlineFrom); only the source differs. Null with the shore guns off, or with
 * no such battle: his admirals then weigh their seas as they always did.
 */
export function hisGunline(g: Game, nat: string): GunLine | null {
  if (!shoreGunsOn(g)) return null;
  return gunlineFrom(g, nat, foughtBattles(g, nat));
}

/**
 * The provinces where corps of `nat` are fighting (ruling 8(f) for his staff): every battle booked this month or the
 * last with a corps of that nation on either side, the attack or the defence, not one given up without a fight nor the
 * town's own guard alone; kept only while a corps of that nation still stands there to fight it, on the province itself
 * (a fortress it holds too) or a field corps of its beside it. That is the air staff's live front (air.ts raidStaff:
 * its 'fought', this month or the last, read against its 'front', the ground beside its own field corps as they stand
 * now). Every one is a battle already fought, so never one he has not yet ordered. Read-only.
 */
export function foughtBattles(g: Game, nat: string): number[] {
  const out = new Set<number>();
  for (let i = g.reports.length - 1; i >= 0 && g.reports[i].turn >= g.turn - 1; i--) {
    const b = g.reports[i];
    if (b.yielded) continue;
    if (b.attackers.some((u) => u.nat === nat && !u.guard) || b.defenders.some((u) => u.nat === nat && !u.guard)) out.add(b.region);
  }
  // (Still his corps' battle: one of his on it, or a field corps of his beside it, as raidStaff's front is built. The
  // review of 27 November 2026: a battle his corps lost and marched away from, or died after, is no battle of theirs.)
  const there = (id: number): boolean => g.corps.some((c) => c.nat === nat && !c.dead && (c.reg === id || (c.kind !== 'fort' && g.regions[id].nb.includes(c.reg))));
  return [...out].filter(there);
}

/**
 * The one step from a staff's battles to its gunline (ruling 8(f)): the coastal ones, at the staff's own sight, give the
 * seas off them; the reason weighs 'effort' among the admirals' others; a fleet fits that has the guns to shell, the
 * readiness for it, and no gale over the sea. Null with no such battle. Read-only.
 */
function gunlineFrom(g: Game, nat: string, battles: number[]): GunLine | null {
  const coast = battles.filter((id) => g.regions[id].seas.length > 0);
  if (!coast.length) return null;
  const sight = sightOf(g, nat);
  const seas = new Set<number>();
  for (const id of coast) if (sight[id] !== SIGHT.none) for (const z of g.regions[id].seas) seas.add(z);
  if (!seas.size) return null;
  return { seas, weight: S.effort, fits: (f: Fleet, z: number) => rawGuns(f) >= SHORE.least && f.ready >= B.minReady && !inGale(g, z) };
}
