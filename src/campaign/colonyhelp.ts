// Help for a threatened colony (release 2, behind g.flags.colonyhelp, off as shipped).
//
// The find (the computer opponent thread, 25 December 2026, watching whole computer wars on the whole-world map): no
// computer country sends an army to its own ground overseas when an enemy walks into it. The one rule that does is
// Britain's for Egypt (ai.ts reinforce, middle-east.json: Alexandria and Port Said and no other harbour); the ocean
// runs are America's, Canada's and Brazil's. Britain begins the war with half a division in all of India and never
// adds to it. In three wars of five Japan and Thailand then held five to thirty Indian provinces from 1942 on with one
// to four worn divisions, in one of them fourteen provinces with half a division, while twenty-five to thirty British
// divisions stood in Libya and Egypt with no enemy left in Africa. A British army of three corps set down in Bengal by
// hand cleared India in three to five months and went on into Burma: nothing was wrong but that nobody was sent.
//
// With this on a staff asks two plain questions a month (colonyhelp.json):
//   - Where is ground of ours overseas short of men? For each harbour it holds there, the enemy's field corps its
//     staff knows of in or next to the ground within 'reach' marches, against the men of its side standing on it.
//     His strength is counted 'cover' times over, 'back' times where he already holds ground of the country's there,
//     and the corps already on their way are counted with ours. To hold, all that stands there counts; ground he
//     has taken is won back only by corps that fight and are free to march, so there the garrisons told to stay in
//     their towns and the guns are left out. The most valuable ground is served first.
//   - What can be spared? Overseas, from an army with nobody left to fight: what stands on its ground above 'back'
//     times the enemy its staff knows of there, and above 'stay' divisions; from the ground of another front this
//     rule looks after, only what that front has over its own need; and never the force at a quay while a beach is
//     named for its landing. At home, the corps above those that cover what an enemy could really put ashore there
//     (staff.ts homeGuard) and above the record's floor where one is set (middleeast.ts mayLeave), and only while
//     its staff plans no landing across the water: a home army with a landing to make keeps its men for it.
// Then it ships them (ai.ts helpColonies): corps that fight and no others, infantry first and tanks last, by the
// sailing every staff's corps take, leg by leg where the way is long, on no way more dangerous than 'risk', only where
// the men there would then hold (staff.ts holdsAshore), with at most 'share' of the month's shipping and after the
// month's landings. They land at the harbour nearest the enemy; where he holds ground of the country's own, at the
// one nearest that ground on the average of what it is worth, so that a rich province he took from the sea far
// behind the border (Madras, in one saved war) is not left for the sake of his army at the border.
//
// And it keeps them there: a corps it has shipped is no other landing's for 'keep' months, while an enemy holds
// ground of the country's own on the front it came for or that front is short of men (`keptCorps`; ai.ts hop and
// callToQuay, staff.ts abroad), and the rule itself sends it nowhere else. In saved wars two of three corps landed
// at Bombay were shipped on to Sumatra in their first month, and three landed at Chittagong were named the landing
// force for Singapore the month they came. Nobody else is held: the men who stood there before are their staff's
// as they always were.
//
// What it leaves alone: the coast watch; the player's own country; islands nobody can walk into (an enemy is counted
// where he stands by land); and a stretch of ground with fewer than 'towns' towns in reach, which is not worth an
// army. Nothing follows the calendar or the record.
//
// (A first form of 25 December sent gun brigades with the infantry, sent nobody from an army overseas whose staff had
// named a quay for a landing, which Britain's in Egypt has in most months with no beach to go with it, counted the
// garrisons and the allies' depots as men enough to win ground back, and took corps away again from a front it had
// just made strong enough.)
//
// (A second form kept the whole ground of such a front from every landing elsewhere. One border province in an
// enemy's hands then shut every harbour of that land to the country's own landings: Egypt's and Kenya's to Britain
// while Italy held a corner of the Sudan, New Guinea's to Australia, the Philippines' to America.)
//
// What it costs (eight whole wars of 84 months with and without it, 25 December): every country with ground overseas
// uses it, Italy too, which ships an army to Libya in most wars. Britain's staff then feeds Egypt from home (ai.ts
// reinforce), and its home army, which lands in France with three corps and has two or three free to go, stays one
// short: the first landing in France came 8 and 24 months later in two wars of eight and not at all in one. Germany
// fell 1.6 months later on the average, Japan 1.7 sooner; Britain's colony ground in enemy hands fell by a third,
// India's by five sixths. A trade between Africa and France, as it was; the rule takes no side in it.
//
// Nothing here is read with the switch off, and nothing is written. With it on, the one note is the month a corps
// it shipped sailed (`ch:<corps>`), struck after 'keep' months.

import data from '../../data/campaign/colonyhelp.json';
import { allied, atWar, fights, hostileUnits } from './game';
import { foeAt, spareIn } from './sidewar';
import type { StaffEye } from './staffknows';
import { townSize, worthOf } from './towns';
import type { Corps, Game, Region } from './types';

export const COLONYHELP = data as unknown as { reach: number; depth: number; cover: number; back: number; risk: number; share: number; towns: number; fit: number; stay: number; near: number; plan: number; keep: number };

/** The rule is in play in this campaign. */
export const colonyHelpOn = (g: Game): boolean => g.flags.open === 1 && g.flags.colonyhelp === 1;

/** The Options switch. (A corps on its way sails like any other, `sail`; the rule's one note is the month it sailed, `markSent`.) */
export function setColonyHelp(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.colonyhelp = 1; else delete g.flags.colonyhelp;
  return colonyHelpOn(g) === on;
}

/** Ground of a country's own overseas, whoever holds it now. */
const colony = (nat: string, r: Region): boolean => r.owner === nat && !!r.overseas;

/** A front on a country's ground overseas where an enemy comes by land, as its staff reads it. */
const NONE: ReadonlySet<number> = new Set();

export interface Plea {
  /** The harbours behind it, the one nearest the enemy first. */
  ports: Region[];
  /** The ground behind it that its side holds, all joined to it by land. */
  ground: Set<number>;
  /** He holds ground of the country's own there. */
  taken: boolean;
  /** His strength, the men of its side on that ground, those on their way by sea, and what is wanting (none: nought or less). */
  threat: number; held: number; coming: number; short: number;
  /** What that ground pays the country a month at its best, with what the enemy has taken in front of it. */
  stake: number;
}

/**
 * The fronts on a country's ground overseas where an enemy comes by land, short of men or not, the one with the most
 * valuable ground behind it first. The threat is the enemy on that ground or next door to it, and on the country's
 * own ground he has taken there, up to 'reach' marches beyond what is still held: what has come that far may come on,
 * and is there to be driven out. A front is all of him within 'depth' marches of his strongest army there; the men
 * its side has on the ground within those marches can come up by themselves and are what is held. A front with no
 * harbour behind it gets no help by sea and is none here, nor is one with fewer than 'towns' towns round it. 'lent' are
 * corps on hold for the staff's month alone (ai.ts `abroad`): free men.
 */
export function frontsOf(g: Game, nat: string, eye: StaffEye | null, lent: ReadonlySet<number> = NONE): Plea[] {
  const C = COLONYHELP;
  const ours = (u: Corps): boolean => !u.dead && u.kind !== 'eng' && (u.nat === nat || allied(g, nat, u.nat));
  const mine = (r: Region): boolean => colony(nat, r) && allied(g, nat, r.ctrl);
  const lost = (r: Region): boolean => colony(nat, r) && atWar(g, nat, r.ctrl);
  // The ground before what is held, and the enemy on both.
  const step = new Map<number, number>(), foe = new Map<number, number>();
  for (const r of g.regions) if (mine(r)) { foe.set(r.id, foeAt(g, nat, r, eye)); for (const j of r.nb) if (!mine(g.regions[j])) step.set(j, 1); }
  for (const [id, at] of step) {
    const r = g.regions[id];
    foe.set(id, foeAt(g, nat, r, eye));
    if (at < C.reach && lost(r)) for (const j of r.nb) if (!step.has(j) && lost(g.regions[j])) step.set(j, at + 1);
  }
  const front = [...foe].filter(([, x]) => x > 0).sort((a, b) => b[1] - a[1] || a[0] - b[0]);
  const marches = (from: number, most: number): Map<number, number> => {
    const d = new Map<number, number>([[from, 0]]);
    for (const [id, at] of d) if (at < most) for (const j of g.regions[id].nb) if (!d.has(j) && foe.has(j)) d.set(j, at + 1);
    return d;
  };
  const told = new Set<number>(), out: Plea[] = [];
  for (const [f] of front) {
    if (told.has(f)) continue;
    const d = marches(f, C.depth), his = front.filter(([id]) => d.has(id) && !told.has(id));
    for (const [id] of his) told.add(id);
    const threat = his.reduce((s, [, x]) => s + x, 0), ground = new Set<number>();
    let free = 0, tied = 0, coming = 0, stake = 0, towns = 0, taken = false;
    const gone: [number, number][] = [];
    for (const id of d.keys()) {
      const r = g.regions[id];
      if (!colony(nat, r)) continue;
      const worth = worthOf(g, r);
      stake += worth;
      if (townSize(g, r) !== 'village') towns++;
      if (!mine(r)) { taken = true; gone.push([id, 1 + worth]); continue; }
      ground.add(id);
      for (const u of r.units) if (ours(u)) { if (fights(u) && (!u.hold || lent.has(u.id))) free += u.divs * u.str; else tied += u.divs * u.str; }
    }
    const ports = [...ground].map((id) => g.regions[id]).filter((r) => r.port && r.seas.length > 0 && !hostileUnits(g, r, nat).length);
    if (towns < C.towns || !ports.length) continue;
    for (const u of g.corps) if (ours(u) && u.sail !== undefined && ground.has(u.sail) && !ground.has(u.reg)) coming += u.divs * u.str;
    // (To hold, all that stands there counts, the garrison told to stay in its town and the guns with the rest;
    // ground he has taken is won back only by corps that fight and are free to march.)
    const held = taken ? free : free + tied;
    const short = (taken ? C.back : C.cover) * threat - held - coming;
    // How far each harbour lies from him, on the average of his strength there; where he holds ground of the
    // country's own, from that ground, on the average of what it is worth: the men are sent to win it back, and a
    // rich province he has taken by sea far behind the front counts for more than his army at the border.
    const from = taken ? gone : his;
    const near = new Map(ports.map((p) => { const m = marches(p.id, 2 * C.depth); return [p.id, from.reduce((s, [id, x]) => s + x * (m.get(id) ?? 99), 0)]; }));
    out.push({ ports: ports.sort((a, b) => near.get(a.id)! - near.get(b.id)! || a.id - b.id), ground, taken, threat, held, coming, short, stake });
  }
  return out.sort((a, b) => b.stake - a.stake || b.short - a.short || a.ports[0].id - b.ports[0].id);
}

/** Those of the fronts on a country's ground overseas that are short of men (`frontsOf`), the most valuable first. */
export const pleasOf = (g: Game, nat: string, eye: StaffEye | null, lent: ReadonlySet<number> = NONE): Plea[] => frontsOf(g, nat, eye, lent).filter((p) => p.short > 0);

/** The note a corps this rule has shipped carries: the month it sailed. (Written only with the switch on.) */
const sentKey = (c: Corps): string => `ch:${c.id}`;
export function markSent(g: Game, c: Corps): void { g.flags[sentKey(c)] = g.turn; }
const brought = (g: Game, c: Corps): boolean => { const t = g.flags[sentKey(c)]; return t !== undefined && g.turn - t < COLONYHELP.keep; };
/** A month's tidying: the notes of a country's corps that are older than 'keep' months, or dead, are struck. */
export function forgetSent(g: Game, nat: string): void {
  for (const c of g.corps) if (c.nat === nat && g.flags[sentKey(c)] !== undefined && (c.dead || !brought(g, c))) delete g.flags[sentKey(c)];
}

/**
 * The corps this rule shipped that the front they came for still needs: those of the last 'keep' months, on their
 * way by sea or standing on the ground of a front where an enemy holds ground of the country's own or that is short
 * of men. No landing elsewhere takes them (ai.ts hop and callToQuay, staff.ts abroad) and this rule sends them
 * nowhere else. Every other corps on that ground is its staff's as it always was: a first form kept the whole
 * ground of such a front from every landing, and with one border province of the Sudan in Italian hands no harbour
 * from Alexandria to Mombasa was a quay for Britain's army of the Nile; nor was Port Moresby for Australia's while
 * Japan held Lae.
 */
export function keptCorps(g: Game, nat: string, eye: StaffEye | null, lent: ReadonlySet<number> = NONE): Set<number> {
  const mine = g.corps.filter((c) => c.nat === nat && !c.dead && brought(g, c));
  if (!mine.length) return new Set();
  const needy = frontsOf(g, nat, eye, lent).filter((p) => p.taken || p.short > 0);
  return new Set(mine.filter((c) => c.sail !== undefined || needy.some((p) => p.ground.has(c.reg))).map((c) => c.id));
}

/** Where those corps stand: no quay for a landing elsewhere while they do (staff.ts abroad). */
export function keptAt(g: Game, nat: string, eye: StaffEye | null): Set<number> {
  const kept = keptCorps(g, nat, eye);
  return new Set(g.corps.filter((c) => kept.has(c.id)).map((c) => c.reg));
}

/**
 * What a country's army overseas can spare for another front, in divisions at full strength: what stands on its
 * ground above 'back' times the enemy field corps its staff knows of there or next door, and above 'stay' divisions.
 */
export const spareFor = (g: Game, nat: string, eye: StaffEye | null, ground: ReadonlySet<number>): number =>
  spareIn(g, nat, eye, ground, { stay: COLONYHELP.stay, cover: COLONYHELP.back });

/**
 * The ground an army overseas outside every theatre stands on: what its side holds within 'near' marches of a corps,
 * by land.
 */
export function groundAbout(g: Game, nat: string, from: number): Set<number> {
  const d = new Map<number, number>([[from, 0]]);
  for (const [id, at] of d) if (at < COLONYHELP.near) for (const j of g.regions[id].nb) if (!d.has(j) && allied(g, nat, g.regions[j].ctrl)) d.set(j, at + 1);
  return new Set(d.keys());
}

/** For measuring (the tests, whole-war tools): told of each corps sent, of each brought to a harbour to sail next, and why one fit to go stayed. */
export const colonyHelpWatch: { tell: ((e: { turn: number; nat: string; what: 'sent' | 'rail' | 'why'; to: string; from?: string; corps?: string; plea: Plea; why?: string }) => void) | null } = { tell: null };

/** The line the Options screen shows when the switch is thrown. */
export function colonyHelpHelp(g: Game): string {
  return colonyHelpOn(g)
    ? 'Help for threatened colonies: a computer country whose ground overseas is attacked by land ships there the fighting corps an army overseas with nobody left to fight can spare, and corps from home while it plans no landing of its own.'
    : 'A computer country leaves its ground overseas to the troops that already stand there. Only Britain sends an army, and only to Egypt.';
}
