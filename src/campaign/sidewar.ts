// Every front has a commander (release 2, behind g.flags.sidewar, on by Brian's pick of 25 December 2026).
//
// The find (the computer opponent thread, 25 December 2026, reading sixteen whole-world wars between the computers at
// September 1942 and the months round a landing in France). In four wars of eight computer Germany never ended its war
// in Norway: seven to nine corps, a fifth of its army, stood at Oslo, Bergen and in Oppland from 1940 to its fall
// beside two or three Norwegian brigades at Trondheim, in one of them beside an empty town. In another Britain landed
// five corps in the Cotentin with nobody in front of them and stood on the beach for five months.
//
// Why. A computer country has one staff and one plan a month (staff.ts build), and two things silence every other army:
//   - A front is all the enemy ground that hangs together (staff.ts fronts). When the Red Army takes Finland, Norway's
//     north touches it, and Germany's twenty divisions against five are weighed as a stretch of the Russian front:
//     1.07 to one, where the army in Norway alone reads eight, ten and thirty-three to one.
//   - While a general offensive is on anywhere the army attacks the ground that offensive names and nothing else
//     (ai.ts fightOn: the attacks of a quiet front are a quiet month's business). Britain's was on in India.
//
// With this on, an army that stands apart is run as an army in a theatre overseas is (ai.ts overseas, staff.ts
// theatreStaff): its own staff weighs its own front, masses, opens its own offensive, defends. An army stands apart
//   - on friendly ground of Europe's chart that no friendly ground joins to the capital, or to the country's biggest
//     army where the capital is lost, and that lies outside the theatres that have a staff already;
//   - where it touches an enemy, has 'least' divisions of its own and at least 'share' of its side's strength there: a
//     small force beside a great ally's army stays under the main staff (Britain's in France in 1940);
//   - further than 'near' marches from home over the ground the war is fought on (a neutral's is no way): nearer, it is
//     a pocket of the main front, and its relief is the main staff's business.
// It looks after its own ground and the enemy's within 'reach' marches of it, but no ground nearer to the army at home.
// In a month on the defensive it still takes the empty town and the weak point before it, as the main army does on a
// front gone quiet, without the wait for the quiet.
//
// And an army whose own war is won goes home where it is needed. No computer country of Europe ever fetched one back:
// Norway beaten, Germany's twenty divisions stood there beside Soviet Finland, the staff took that stretch for a
// beachhead short of men (staff.ts lodgment) and shipped twenty more after them while the front in Russia fell apart.
// With this on, an army overseas that touches no enemy but those the army at home fights by land is no beachhead and is
// fed no more, and while the army at home is the weaker on its own front ('need') ships bring back what the staff
// overseas can spare: all above 'cover' times the enemy it knows of beside that ground, and above 'stay' divisions.
//
// What it leaves alone: the far side of the world and the Americas (Japan's, China's and America's fronts are read
// ground by ground there already); the player's own country; what is shipped where (landings, their follow-up and the
// ways home are as they were); and the last act, where every neighbour is a front of its own. Nothing follows the
// calendar or the record, and the staff knows no more of the enemy than before.
//
// Measured (sixteen whole wars between the computers, the whole world, 84 months, seeds 1 to 8, hitback.ts and
// ownarmy.ts on): the longest run of months a German army apart, five divisions or more and twice the enemy beside it,
// attacked nothing was 3, 23, 1, 14, 9, 1, 4 and 1 without it and 4, 3, 1, 1, 0, 1, 2 and 1 with it; Norway was wholly
// taken in six wars of the seven it was entered in, and in eight of eight; three corps a war sailed home. Germany's
// last month was 55.5 and 54.6 on the average, Japan's 67.0 and 66.9, and a month costs the same to work out.
// Not cured: a force under 'least' divisions is no army under the rule.
//
// Nothing here is read with the switch off, and nothing is written.

import data from '../../data/campaign/sidewar.json';
import { allied, atWar } from './game';
import { SIGHT } from './intel';
import { fieldCtrl } from './siege';
import { reckonSeen, unseenAt, type StaffEye } from './staffknows';
import { shoreOf } from './world';
import type { Corps, Game, Region } from './types';

export const SIDEWAR = data as unknown as { least: number; share: number; reach: number; near: number; most: number; need: number; cover: number; stay: number; risk: number };

/** The rule is in play in this campaign. */
export const sideWarOn = (g: Game): boolean => g.flags.open === 1 && g.flags.sidewar === 1 && !g.flags.dom;

/** An army with a staff of its own this month: its place among the country's (its staff's memory goes by it), and the ground it looks after, its own and the enemy's. */
export interface SideArmy {
  /** -1 for one with no enemy in touch: it has no front to weigh, and the main staff keeps it. */
  slot: number;
  ground: Set<number>;
  /** No enemy's ground touches its own. */
  idle: boolean;
  /** It has no war of its own left: every enemy it touches, if any, is one the army at home fights by land already. */
  done: boolean;
}
/** Side staffs keep their memory as a theatre's does, under numbers no theatre has. */
export const SIDE_FIRST = 90;
const anchor = (nat: string, slot: number): string => `sidewar:${nat}:${slot}`;

const NONE: SideArmy[] = [];

/** The country's side armies as its month opens; each keeps its number while it holds the place it was known by. `theatre`: the ground a theatre's staff has already. */
export function sideArmies(g: Game, nat: string, theatre: (r: Region) => boolean): SideArmy[] {
  if (!sideWarOn(g) || nat === g.human) return NONE;
  const armies = find(g, nat, theatre);
  for (let s = 0; s < SIDEWAR.most; s++) {
    const a = armies.find((x) => x.slot === s);
    if (a) {
      const at = (g.flags[anchor(nat, s)] ?? 0) - 1;
      // (Its place is where most of it stands when it is first known; lost, the army goes by where most of it stands now.)
      if (!a.ground.has(at) || !allied(g, nat, fieldCtrl(g, g.regions[at]))) g.flags[anchor(nat, s)] = middle(g, nat, a.ground) + 1;
    } else if (g.flags[anchor(nat, s)] !== undefined) forget(g, nat, s);
  }
  return armies;
}

const field = (c: Corps): boolean => !c.dead && c.kind !== 'fort' && c.kind !== 'eng';

/** The province of an army's ground where most of its own men stand. */
function middle(g: Game, nat: string, ground: Set<number>): number {
  let at = -1, most = -1;
  for (const id of [...ground].sort((a, b) => a - b)) {
    let d = 0;
    for (const c of g.regions[id].units) if (c.nat === nat && field(c)) d += c.divs * c.str;
    if (d > most) { most = d; at = id; }
  }
  return at;
}

/** A staff whose army has gone, or has joined hands with the army at home, is stood down: its memory goes with it. */
function forget(g: Game, nat: string, slot: number): void {
  delete g.flags[anchor(nat, slot)];
  const tail = `:t${SIDE_FIRST + slot}`;
  for (const k of Object.keys(g.flags)) if (k.endsWith(tail) && k.split(':')[2] === nat) delete g.flags[k];
}

/** The friendly ground, piece by piece: its provinces, the country's own field divisions and its side's on it, and the enemies whose ground it touches. */
interface Piece { ids: number[]; mine: number; side: number; foes: Set<string> }

/** Every piece of friendly ground, and which of them is home: the capital's, or the one with the most of the army where the capital is lost (-1: none). */
function pieces(g: Game, nat: string, lord: string[]): { rows: Piece[]; home: number } {
  const N = g.regions.length, ours = (id: number): boolean => allied(g, nat, lord[id]);
  const piece = new Int16Array(N).fill(-1);
  const rows: Piece[] = [];
  for (let s = 0; s < N; s++) {
    if (piece[s] >= 0 || !ours(s)) continue;
    const row: Piece = { ids: [s], mine: 0, side: 0, foes: new Set() };
    piece[s] = rows.length;
    for (let i = 0; i < row.ids.length; i++) {
      const r = g.regions[row.ids[i]];
      for (const c of r.units) if (field(c) && allied(g, nat, c.nat)) { const d = c.divs * c.str; row.side += d; if (c.nat === nat) row.mine += d; }
      for (const j of r.nb) {
        if (atWar(g, nat, lord[j])) row.foes.add(lord[j]);
        if (piece[j] < 0 && ours(j)) { piece[j] = rows.length; row.ids.push(j); }
      }
    }
    rows.push(row);
  }
  const cap = g.nations[nat].capital;
  let home = cap >= 0 ? piece[cap] : -1;
  if (home < 0) rows.forEach((x, i) => { if (home < 0 || x.mine > rows[home].mine) home = i; });
  return { rows, home };
}

/** The enemies the army at home fights by land: those whose ground touches the piece the capital stands on. */
export function homeFaces(g: Game, nat: string): Set<string> {
  const { rows, home } = pieces(g, nat, g.regions.map((r) => fieldCtrl(g, r)));
  return home < 0 ? new Set() : rows[home].foes;
}

function find(g: Game, nat: string, theatre: (r: Region) => boolean): SideArmy[] {
  const n = g.nations[nat], S = SIDEWAR, N = g.regions.length;
  if (!n?.alive || n.dormant || !n.atWar.length || n.capital < 0) return NONE;
  const lord = g.regions.map((r) => fieldCtrl(g, r));
  const ours = (id: number): boolean => allied(g, nat, lord[id]);
  const { rows, home } = pieces(g, nat, lord);
  if (home < 0) return NONE;
  const faced = rows[home].foes;
  const over = (seeds: number[], pass: (id: number) => boolean, most: number): Int16Array => {
    const d = new Int16Array(N).fill(-1), q = [...seeds];
    for (const id of q) d[id] = 0;
    for (let i = 0; i < q.length; i++) if (d[q[i]] < most) for (const j of g.regions[q[i]].nb) if (d[j] < 0 && pass(j)) { d[j] = d[q[i]] + 1; q.push(j); }
    return d;
  };
  // A cut-off army close to home, over ground its side or its enemies hold, is a pocket of the main front.
  const close = over(rows[home].ids, (id) => ours(id) || atWar(g, nat, lord[id]), S.near);
  const found = rows
    .map((x, i) => ({ ...x, i, own: x.ids.filter((id) => shoreOf(id) === 0 && !theatre(g.regions[id])) }))
    .filter((x) => x.i !== home && x.mine >= S.least && x.mine >= S.share * x.side && x.own.length && !x.ids.some((id) => close[id] >= 0))
    .map((x) => {
      // (Its men on ground a theatre's staff has, or beyond the old chart, are no part of it.)
      let mine = 0;
      for (const id of x.own) for (const c of g.regions[id].units) if (c.nat === nat && field(c)) mine += c.divs * c.str;
      return { ...x, mine };
    })
    .filter((x) => x.mine >= S.least)
    .sort((a, b) => b.mine - a.mine || a.ids[0] - b.ids[0])
    .slice(0, S.most);
  if (!found.length) return NONE;
  // The enemy's ground each looks after: within reach of it, and nearer to it than to the army at home.
  const foe = (id: number): boolean => atWar(g, nat, lord[id]) && shoreOf(id) === 0 && !theatre(g.regions[id]);
  const main = over(rows[home].ids, foe, S.reach);
  const away = found.map((x) => over(x.own, foe, S.reach));
  const out: SideArmy[] = found.map((x, k) => {
    const ground = new Set(x.own);
    for (let id = 0; id < N; id++) {
      const d = away[k][id];
      if (d < 1 || (main[id] >= 0 && main[id] <= d)) continue;
      if (away.every((o, m) => m === k || o[id] < 0 || o[id] > d || (o[id] === d && m > k))) ground.add(id);
    }
    // (With no enemy in touch, or none but those the army at home fights already, it has no war of its own.)
    return { slot: -1, ground, idle: !x.foes.size, done: [...x.foes].every((e) => faced.has(e)) };
  });
  // Each keeps the number of the place it is known by; a new army takes the first free one.
  for (let s = 0; s < S.most; s++) {
    const at = (g.flags[anchor(nat, s)] ?? 0) - 1;
    const a = at >= 0 ? out.find((x) => x.slot < 0 && !x.idle && x.ground.has(at) && ours(at)) : undefined;
    if (a) a.slot = s;
  }
  for (const a of out) if (a.slot < 0 && !a.idle) for (let s = 0; s < S.most; s++) if (!out.some((x) => x.slot === s)) { a.slot = s; break; }
  return out.sort((a, b) => a.slot - b.slot);
}

/**
 * The strength of an enemy's field corps in one province as a staff reckons it, in divisions at full strength: what
 * its side can see there, and on ground out of its sight that he holds what it reckons he has there.
 */
export function foeAt(g: Game, nat: string, r: Region, eye: StaffEye | null): number {
  const his = (u: Corps): boolean => !u.dead && atWar(g, u.nat, nat) && u.kind !== 'fort' && u.kind !== 'eng';
  if (!eye) return r.units.reduce((s, u) => s + (his(u) ? u.divs * u.str : 0), 0);
  const seen = reckonSeen(g, eye, r, his).reduce((s, x) => s + x.divs, 0);
  return eye.sight[r.id] === SIGHT.none && atWar(g, r.ctrl, nat) ? seen + unseenAt(g, eye, r.ctrl, r.id) : seen;
}

/**
 * What an army overseas can spare for the front at home, in divisions at full strength: what stands on its ground above
 * 'cover' times the enemy its staff knows of there or next door, and above 'stay' divisions. (colonyhelp.ts asks the
 * same of an army with nobody left to fight, by its own table.)
 */
export function spareIn(g: Game, nat: string, eye: StaffEye | null, ground: ReadonlySet<number>, K: { stay: number; cover: number } = SIDEWAR): number {
  const near = new Set(ground);
  for (const id of ground) for (const j of g.regions[id].nb) near.add(j);
  let foe = 0, ours = 0;
  for (const id of near) foe += foeAt(g, nat, g.regions[id], eye);
  for (const id of ground) for (const u of g.regions[id].units) if (u.nat === nat && field(u)) ours += u.divs * u.str;
  return ours - Math.max(K.stay, K.cover * foe);
}

/** The Options switch. (Off, the side staffs' memory goes with it: the save keeps nothing of the rule.) */
export function setSideWar(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.sidewar = 1;
  else {
    delete g.flags.sidewar;
    for (const nat of Object.keys(g.nations)) for (let s = 0; s < SIDEWAR.most; s++) forget(g, nat, s);
  }
  return (g.flags.sidewar === 1) === on;
}

/** For measuring (the tests, whole-war tools): told of each side army as its month is run, and of the corps it sends home (`home`, posture 'home'). Nothing in the game listens. */
export const sideWarWatch: { tell: ((e: { turn: number; nat: string; army: SideArmy; posture: string; name: string; home: number }) => void) | null } = { tell: null };

/** The line the Options screen shows when the switch is thrown. */
export function sideWarHelp(g: Game): string {
  return g.flags.sidewar === 1
    ? 'Every front has a commander: a computer country\'s army across the sea fights its own war, whatever the main army is doing. Germany finishes its war in Norway and brings those troops home; an army ashore in France marches on.'
    : 'A computer country runs one offensive at a time. While it is on, its armies across the sea stand still, even in front of an empty town.';
}
