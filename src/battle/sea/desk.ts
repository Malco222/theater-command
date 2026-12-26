// What the desk of a fleet action reads: the figures and the words that the browser's page (src/battle/ui/sea-page.ts)
// and the 3D game (Rules/battle-bridge.ts: the view's 'sea', the start's 'head', the end's 'after') both show, told from
// the player's side, in one place so that the two never differ. Everything here only reads the sim and its ticket: it
// draws no die, and nothing in the fight reads any of it.

import { diceChance } from '../core/parity';
import type { FieldResult, Side } from '../core/types';
import { RULES_CLASSES, SEA } from './numbers';
import type { SeaLosses, SeaSim } from './sim';
import { SEA_CLASSES, type SeaClass, type SeaNight, type SeaNightState, type SeaShips, type SeaSpeed, type SeaTicket, type SeaUnit } from './types';
import { andList, kindsOf, repairLines } from './words';

export const live = (u: SeaUnit): boolean => u.state !== 'gone' && u.state !== 'withdrawn';
const other = (side: Side): Side => (side === 'att' ? 'def' : 'att');
const round = (x: number, k: number): number => Math.round(x * k) / k + 0;

// ---- A piece's name, and a carrier's aircraft ------------------------------------------------------------------------

/** A carrier's aircraft when its wings are full, from the ticket: its fleet's aircraft shared over its fleet's carriers,
 *  each carrier sailing alone (as the sim counts a strike). 0 for any other ship, or a carrier with no wing aboard. */
export function aircraftOf(t: SeaTicket, u: SeaUnit): number {
  if (u.extra.cls !== 'cv') return 0;
  const f = t.place.fleets.find((x) => x.id === u.corps);
  return f && f.ships.cv > 0 ? Math.round(f.bombers / f.ships.cv) : 0;
}

/** A carrier's aircraft still able to fly, once worn; null while they are whole, or for a ship that carries none. Counted
 *  as its strike counts the bombers it flies off (sim.ts strike: its aircraft at full strength times its output over its
 *  whole weight), so the card and the dispatch never give two numbers: what the sim's wear has left of its aircraft
 *  (extra.planes, worn with every blow on its fleet) and, once the carrier itself is struck, of its deck (its hull, down
 *  to fire.damaged for a wreck). "None" only when none at all are left. */
export function aircraftLeft(t: SeaTicket, u: SeaUnit): { left: number; full: number } | null {
  const full = aircraftOf(t, u);
  if (full <= 0) return null;
  const n0 = Math.max(1, u.extra.ships0), afloat = u.extra.ships, deck = u.extra.planes ?? 1, D = SEA.fire.damaged;
  const share = afloat <= 0 ? 0 : (deck * (afloat * D + (1 - D) * u.str * n0)) / n0;
  const left = deck <= 0 || share <= 0 ? 0 : Math.max(1, Math.min(full, Math.round(full * share)));
  return left < full ? { left, full } : null;
}

/** A piece's name as every place shows it, numbered in kind, with what it has lost: "Cruiser 2", "Destroyers 4 · 3 of 4",
 *  and a carrier's aircraft once they are worn, counted as ships are: "Carrier 1 · 18 aircraft", "Carrier 1 · no aircraft".
 *  The count shows only while some ships of a piece of more than one are still afloat: a piece with none left stands
 *  bare, "Cruiser 1", "Destroyers 2", and its state says "Lost" (the UI director, 2b1f0e3), never "0 of 1". */
export const shownName = (u: SeaUnit, t?: SeaTicket): string => {
  if (u.extra.ships <= 0) return u.name;
  const air = t ? aircraftLeft(t, u) : null;
  return `${u.name}${u.extra.ships0 > 1 && u.extra.ships < u.extra.ships0 ? ` · ${u.extra.ships} of ${u.extra.ships0}` : ''}${air ? ` · ${air.left ? `${air.left} aircraft` : 'no aircraft'}` : ''}`;
};

// ---- The staff's figures ---------------------------------------------------------------------------------------------

/** The staff's chance for the attacker as the card has it, before a shot. */
export const chanceOf = (t: SeaTicket): number => diceChance(t.reckoning.odds, t.reckoning.dice, t.reckoning.even);
/** The same for one side. */
export const chanceFor = (t: SeaTicket, me: Side): number => (me === 'att' ? chanceOf(t) : 1 - chanceOf(t));

/** The card's odds moved by what each side has lost, the attacker's to the defender's, as the staff reckons them when it
 *  is asked to take over. */
export const oddsNow = (sim: SeaSim): number => (sim.ticket.reckoning.odds * (1 - sim.lostShare('att'))) / Math.max(1e-6, 1 - sim.lostShare('def'));

/** One side's chance were the rest handed to the staff now. */
export const handFor = (sim: SeaSim, me: Side): number => (me === 'att' ? sim.handChance() : 1 - sim.handChance());

/** About how many minutes on the battle clock before the nearest guns of either side reach the other: the gap closed
 *  at the speed each ship then makes, its fleet's while it keeps with it (sim.fleetSpeed), held ships closing at none
 *  (the design director: it never disagrees with the clock on screen). 0 where it cannot be told. */
export function minutesToRange(sim: SeaSim, me: Side): number {
  let best = Infinity;
  const us = sim.units.filter(live);
  const way = new Map(us.map((u) => [u.id, sim.orderOf(u.id)?.kind === 'hold' ? 0 : sim.fleetSpeed(u) ?? SEA.classes[u.extra.cls as SeaClass].speed * SEA.speeds[u.extra.speed as SeaSpeed]]));
  for (const a of us) for (const b of us) {
    if (a.side !== me || b.side === a.side) continue;
    const A = SEA.classes[a.extra.cls as SeaClass], B = SEA.classes[b.extra.cls as SeaClass];
    // (By night no gun fires before somebody has made somebody out.)
    const reach = Math.min(sim.ticket.place.night ? SEA.night.see.bb : Infinity, Math.max(a.extra.cls === 'cv' ? 0 : A.reach, b.extra.cls === 'cv' ? 0 : B.reach));
    const close = way.get(a.id)! + way.get(b.id)!;
    if (close > 0) best = Math.min(best, (Math.hypot(a.x - b.x, a.y - b.y) - reach) / close);
  }
  return Number.isFinite(best) ? Math.max(0, Math.round(best / 60)) : 0;
}

// ---- The words of the after card -------------------------------------------------------------------------------------

/** A nation's people, for "you had lost 3 destroyers and the Germans 8". */
const PEOPLE: Record<string, string> = {
  Polish: 'the Poles', Danish: 'the Danes', Swedish: 'the Swedes', Finnish: 'the Finns', Turkish: 'the Turks', Argentine: 'the Argentines',
  'New Zealand': 'the New Zealanders', Luxembourg: 'the Luxembourgers', Afghan: 'the Afghans', Enemy: 'the enemy', Your: 'you',
};
/** An adjective that is the people's own name as it stands takes no s: the British, the French, the Swiss, the Japanese. */
export const people = (adj: string): string => PEOPLE[adj] ?? (/(?:sh|ch|ese|ss)$/.test(adj) ? `the ${adj}` : `the ${adj}s`);

/** The after card's line against the staff's reckoning, for the side whose chance it was. */
export function reckoned(carried: boolean, chance: number): string {
  if (chance >= 0.995) return carried ? 'As the staff expected: they were sure of it.' : 'Worse than the staff expected: they were sure of it.';
  if (chance <= 0.005) return carried ? 'Better than the staff expected: they gave it no chance.' : 'As the staff expected: they gave it no chance.';
  const p = `they gave you about ${Math.round(chance * 100)}% to win it.`;
  // (about even is a toss-up before the first shot, so neither end of it surprises anybody)
  if (chance >= 0.4 && chance <= 0.6) return `It could have gone either way: the staff gave you about ${Math.round(chance * 100)}%.`;
  if (carried) return chance < 0.5 ? `You did better than the staff expected: ${p}` : `As the staff expected: ${p}`;
  return chance >= 0.5 ? `You did worse than the staff expected: ${p}` : `As the staff feared: ${p}`;
}

/** A level as the attacker reads it, told from a side: a defender's victory is the attacker's defeat. */
export const levelFor = (level: string, me: Side): string => (me === 'att' ? level : level.replace('victory', 'X').replace('defeat', 'victory').replace('X', 'defeat'));

/** What a side lost on the field, by kind, over its fleets: sunk, gone home burning, or home badly hurt. */
export function lostOn(t: SeaTicket, x: SeaLosses, side: Side, what: 'sunk' | 'burnt' | 'hurt'): SeaShips {
  const n: SeaShips = { bb: 0, cv: 0, ca: 0, dd: 0 };
  for (const f of t.place.fleets) if (f.side === side) for (const c of SEA_CLASSES) n[c] += x[what][f.id]?.[c] ?? 0;
  return n;
}

/** The ships of a side that went down on the field, in a line, its battleships and carriers by name where the campaign knows
 *  them: "the battlecruiser Hood and 1 cruiser", "2 battleships (Rodney and Nelson)"; "3 carriers (Akagi among them)" where it
 *  knows only some. */
function sunkSaid(t: SeaTicket, x: SeaLosses, side: Side): string {
  const n = lostOn(t, x, side, 'sunk');
  const kinds = SEA_CLASSES.filter((c) => n[c] > 0).map((c) => {
    const known = c !== 'bb' && c !== 'cv' ? [] : t.place.fleets.filter((f) => f.side === side).flatMap((f) => (f.hulls?.[c] ?? []).filter((h) => x.hulls?.[f.id]?.gone.includes(h.name)));
    const { one, many } = RULES_CLASSES[c], count = `${n[c]} ${n[c] === 1 ? one : many}`;
    // (more names than ships: one was abandoned, and has a line of her own)
    if (!known.length || known.length > n[c]) return count;
    return n[c] === 1 ? `the ${known[0].type ?? one} ${known[0].name}` : `${count} (${andList(known.map((h) => h.name))}${known.length < n[c] ? ' among them' : ''})`;
  });
  return andList(kinds) || 'no ship';
}

/**
 * The after card's list, in the land and air cards' shape (the UI director's review, 2): the staff's line if it was
 * handed over, who holds the sea, what went down in sight, and the ships that came home for repair. 'headline': the
 * campaign's own headline is on the card, and is the one bill of losses.
 */
export function afterLines(t: SeaTicket, r: FieldResult, me: Side, headline = false): string[] {
  const x = r.extra as unknown as SeaLosses, them = other(me);
  const count = (n: SeaShips): number => n.bb + n.cv + n.ca + n.dd;
  const mine = lostOn(t, x, me, 'sunk'), theirs = lostOn(t, x, them, 'sunk');
  const lost = (s: Side): string => sunkSaid(t, x, s);
  const staffLine = r.lines.find((l) => l.startsWith('The staff settled'));
  const noShot = !!staffLine && staffLine.endsWith('no shot had been fired.');
  const noneSunk = count(mine) + count(theirs) === 0;
  // Fought to the end, the campaign's headline is the one bill of losses (the UI director, round 2): the line says them
  // only where there is no headline, as in practice. Handed to the staff, it says what went down before, which differs.
  const lossLine = x.toDice
    ? noShot ? '' : noneSunk ? 'Before you handed it to the staff, no ship had gone down on either side.' : `Before you handed it to the staff, you had lost ${lost(me)}, ${people(t[them].adj)} ${lost(them)}.`
    : headline ? '' : noneSunk ? 'No ship went down on either side.' : `You lost ${lost(me)}, ${people(t[them].adj)} ${lost(them)}.`;
  // The ships each side took home badly hurt, every one named by its kind (b458, 3): out of the fight burning, or
  // afloat at half its hull or less, so a close victory reads as one. Handed to the staff, only those burning: the
  // staff's settlement may yet sink a ship that was afloat when it took over.
  const what = x.toDice ? 'burnt' : 'hurt';
  const repair = repairLines({ att: lostOn(t, x, 'att', what), def: lostOn(t, x, 'def', what) }, me, t[them].adj);
  // The staff's line, then the facts, then what stood before the hand-over (the UI director, sea-226 mend 6).
  return (x.toDice ? [staffLine, r.lines[0], ...repair, lossLine] : [staffLine, r.lines[0], lossLine, ...repair]).filter((l): l is string => !!l);
}

// ---- What the 3D game is told ----------------------------------------------------------------------------------------

/** Where and when an action is dressed for: its month (0 = January) and its latitude and longitude. Looks only. */
export interface FieldLook { when: { year: number; month: number }; latLon: [number, number] }

/** A night action's moon and whose radar finds the range, with how far a star shell reaches, how long it flies and burns and how far
 *  it lights, and the range at which silent ships open fire by themselves: for the scene's dark and the desk's words (place.night). */
export const nightField = (night: SeaNight) => {
  const { reach, flight, burn, r } = SEA.night.star;
  return { ...night, star: { reach, flight, burn, r }, point: SEA.night.point };
};

/** The same night as the scene's light reads it (SeaFeed.cpp, the form a convoy's night has: degrees, bearings from north): the sun
 *  well under the horizon and the moon where the rules have her. No 'vis': how far a ship is seen stays the rules' own. */
const nightLight = ({ moon }: SeaNight) => ({ sun: { up: -18 }, moon: { lit: moon.lit, up: moon.up, from: Math.round((((moon.from * 180) / Math.PI) % 360 + 360) % 360) } });

/**
 * The whole field as the 3D scene reads it (SeaFeed.cpp ReadField): TC.seaStart's field, and what that leaves to the
 * ticket. The recorder (tools/sea-record) writes it at the head of a recording, and a live battle's start hands it as
 * 'look' (Battle/SEA-LIVE.md), so the two are dressed alike.
 */
export function sceneField(t: SeaTicket, s: Pick<SeaSim, 'wind' | 'windSpeed'>, P: FieldLook) {
  const sideOut = (side: Side) => ({ nat: t[side].nat, adj: t[side].adj, human: t[side].human, fleets: t.place.fleets.filter((f) => f.side === side).map((f) => ({ id: f.id, name: f.name, ships: f.ships })) });
  return {
    size: SEA.field.size, edge: SEA.field.edge, zoneName: t.place.zoneName,
    // (what TC.seaStart's field leaves to the ticket: the scene's title, date and navies; and the look's own inputs)
    title: t.title, date: t.date, when: P.when, lat: P.latLon[0], lon: P.latLon[1], att: sideOut('att'), def: sideOut('def'),
    classes: Object.fromEntries(Object.entries(SEA.classes).map(([c, k]) => [c, { len: k.len, beam: k.beam, speed: k.speed, turn: k.turn, reach: k.reach }])),
    torp: { travel: SEA.torp.travel, radius: SEA.torp.radius }, strike: { windup: SEA.strike.windup, radius: SEA.strike.radius },
    // The look's wind (L6): the battle's own bearing it blows from and its speed (SeaSim.wind, windSpeed: hashes of the seed).
    wind: { from: s.wind, speed: s.windSpeed },
    // Release 2's own water (captains mind their own side's torpedoes): on only where the battle's ticket has it on
    // (place.ownWater, which the sim itself reads), so the scene's "Friendly torpedoes" words come on for this battle
    // (SeaFeed.cpp reads field.ownWater). Off, there is no key and the field is as before. Look only.
    ...(t.place.ownWater ? { ownWater: true as const } : {}),
    // And the admiral's orders (place.admiral), for the desk's buttons, tips and warnings.
    ...(t.place.admiral ? { admiral: true as const } : {}),
    // And guns that are hit stay silent (place.gunsOut): the scene then goes by each ship's own turrets (view, extra.turrets).
    ...(t.place.gunsOut ? { gunsOut: true as const } : {}),
    ...(t.place.night ? { night: nightField(t.place.night), light: nightLight(t.place.night) } : {}),
  };
}

/** An order as the desk shows it: the sim's own (sim.ts orderOf), its point to a metre. */
export interface DeskOrder { kind: 'move' | 'attack' | 'hold' | 'leave' | 'rescue' | 'broadside'; x?: number; y?: number; target?: number; fleet?: boolean; ship?: number }
/** A carrier's strike: whether it can fly off now, the seconds till it can, and why not, in words. */
export interface DeskStrike { ready: boolean; in: number; why?: string }
/** The view's 'sea' (Battle/SEA-LIVE.md): what the desk reads beside the pieces. */
export interface SeaDesk {
  quiet: boolean;
  broken: Side | null;
  near: Record<Side, number>;
  odds: number;
  chance: number;
  minutes: number;
  orders: Record<string, DeskOrder>;
  called: Record<string, string>;
  strike: Record<string, DeskStrike>;
  /** With the admiral's orders on only (sim.ts fishOf, bearsOf): the torpedoes running at his ships, and how much of each
   *  one's guns bear on her target. */
  fish?: Record<string, { in: number; evading: boolean }>;
  bears?: Record<string, number>;
  /** By night only: what his side knows of the enemy, who holds his fire, and when a star shell can be fired (sim.ts nightOf). */
  night?: SeaNightState;
}

/** Why a carrier cannot strike now, or null where it can. */
function strikeOf(sim: SeaSim, u: SeaUnit): DeskStrike {
  const ab = u.abilities?.find((a) => a.key === 'strike');
  const left = ab ? round(Math.max(0, ab.ready), 10) : 0;
  const no = (why: string, seconds = 0): DeskStrike => ({ ready: false, in: seconds, why });
  if (u.state === 'gone') return no('She is lost.');
  if (u.state === 'withdrawn') return no('She has left the action.');
  if (sim.over) return no('The action is over.');
  if (u.state === 'routing') return no('She is breaking off.');
  if (!ab || aircraftLeft(sim.ticket, u)?.left === 0) return no('None of her aircraft can fly.');
  if (ab.winding) return no('Her aircraft are in the air.', left);
  if (left > 0) return no('Her aircraft are being armed.', left);
  return { ready: true, in: 0 };
}

/**
 * The desk of a fleet action for the side 'me'. Of the enemy it tells only what lies in plain sight: each piece's name
 * with the ships it has lost, never its orders nor what its carriers have left to fly. 'last': the desk as it was told
 * before; once the action is over the odds, the bars and the chance keep the figure they last showed, as the browser's
 * bar does (b476).
 */
export function seaDesk(sim: SeaSim, me: Side, last?: SeaDesk | null): SeaDesk {
  const orders: Record<string, DeskOrder> = {}, called: Record<string, string> = {}, strike: Record<string, DeskStrike> = {};
  for (const u of sim.units) {
    called[u.id] = shownName(u, u.side === me ? sim.ticket : undefined);
    if (u.side !== me) continue;
    if (u.extra.cls === 'cv') strike[u.id] = strikeOf(sim, u);
    const o = sim.over || !live(u) ? undefined : sim.orderOf(u.id);
    if (!o || o.kind === 'free') continue;
    orders[u.id] = o.kind === 'move' ? { kind: 'move', x: Math.round(o.x), y: Math.round(o.y) }
      : o.kind === 'attack' ? { kind: 'attack', target: o.target, ...(o.fleet ? { fleet: true } : {}) }
        : o.kind === 'rescue' ? { kind: 'rescue', target: o.unit, ship: o.ship } : { kind: o.kind };
  }
  const held = sim.over && last ? last : null, night = sim.nightOf(me);
  return {
    quiet: sim.quiet && !sim.over, broken: sim.brokenSide,
    near: held ? held.near : { att: round(sim.nearBreak('att'), 1000), def: round(sim.nearBreak('def'), 1000) },
    odds: held ? held.odds : round(oddsNow(sim), 1000), chance: held ? held.chance : round(handFor(sim, me), 1000),
    minutes: sim.quiet && !sim.over ? minutesToRange(sim, me) : 0,
    orders, called, strike, ...(sim.ticket.place.admiral ? { fish: sim.fishOf(me), bears: sim.bearsOf(me) } : {}), ...(night ? { night } : {}),
  };
}

/** A side of a fleet action in a line: whose, by which fleets, with how many ships. */
export interface HeadSide { nat: string; adj: string; human: boolean; fleets: string[]; ships: SeaShips }
/** What stands over the battle as it opens (Battle/SEA-LIVE.md): its title, and the staff's word before a shot. */
export interface SeaHead { title: string; date: string; zoneName: string; odds: number; chance: number; att: HeadSide; def: HeadSide }

export function seaHead(t: SeaTicket, me: Side): SeaHead {
  const side = (s: Side): HeadSide => {
    const fleets = t.place.fleets.filter((f) => f.side === s), ships: SeaShips = { bb: 0, cv: 0, ca: 0, dd: 0 };
    for (const f of fleets) for (const c of SEA_CLASSES) ships[c] += Math.round(f.ships[c]);
    return { nat: t[s].nat, adj: t[s].adj, human: s === me, fleets: fleets.map((f) => f.name), ships };
  };
  return { title: t.title, date: t.date, zoneName: t.place.zoneName, odds: round(t.reckoning.odds, 1000), chance: round(chanceFor(t, me), 1000), att: side('att'), def: side('def') };
}

/** The after card as the 3D game shows it (Battle/SEA-LIVE.md), from the player's side. */
export interface SeaAfter { won: boolean; level: string; title: string; kicker: string; lines: string[]; mine: SeaShips; theirs: SeaShips; expected: string }

/**
 * The after card of a fleet action for the side 'me', in the words of the browser's. 'told': what was booked beyond the
 * field, where it is known already (a battle of his own handed to the staff: the ships the staff's settlement cost each
 * side in all); 'kicker' stands over the title in place of the fleet action's own.
 */
export function seaAfter(t: SeaTicket, r: FieldResult, me: Side, o: { kicker?: string; told?: Record<Side, SeaShips> } = {}): SeaAfter {
  const x = r.extra as unknown as SeaLosses, them = other(me), won = r.winner === me;
  const lines = afterLines(t, r, me);
  if (o.told && x.toDice) {
    const said = (n: SeaShips): string => andList(kindsOf(n)) || 'no ship';
    lines.push(`In all you lost ${said(o.told[me])}, ${people(t[them].adj)} ${said(o.told[them])}.`);
  }
  return {
    won, level: levelFor(r.level, me), title: t.title, kicker: o.kicker ?? `Fleet action · ${t.date}`, lines,
    mine: o.told?.[me] ?? lostOn(t, x, me, 'sunk'), theirs: o.told?.[them] ?? lostOn(t, x, them, 'sunk'),
    expected: reckoned(won, chanceFor(t, me)),
  };
}
