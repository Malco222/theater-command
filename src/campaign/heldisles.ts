// The guard a taken island keeps (release 2, islekeep.ts: the switch, the find and the words). Read by a computer
// staff's ships before they take anybody from an island (ai.ts hop). It changes nothing and keeps nothing.

import { STRENGTH } from './ashore';
import { allied, atWar } from './game';
import { SIGHT } from './intel';
import { islandOf, wholeRoom } from './islands';
import { isleKeepOn } from './islekeep';
import { leavesHome, mayLeave } from './middleeast';
import { NAVY, canPass } from './navy';
import { pacificGround } from './pacific';
import { cededBy, truceFoes } from './parley';
import { descentAsks } from './staff';
import { reckonSeen, unseenAt, type StaffEye } from './staffknows';
import { STACK, type Corps, type Game, type Region } from './types';
import { beyondEurope, farOn } from './world';

const worth = (c: Corps): number => c.divs * c.str;

/** An island as a landing marks one (navy.ts landCorps): a row of the islands' table, or a province beyond Europe with no neighbour by land. */
const isle = (g: Game, r: Region): boolean => farOn(g) && (!!islandOf(g, r) || (!r.nb.length && beyondEurope(r)));

/**
 * (Peace at a price, parley.ts cededBy; the playtest of 25 December 2026: Okinawa, Formosa, Saipan and Taihoku, given up
 * for peace, stood without a soldier a year later, and the giver broke the truce and landed on three of them the same
 * day.) Ground its holder has by such a peace, from a country it still has to reckon with (the truce runs, or the two
 * are at war again): an island, or a harbour with none of its holder's own ground next door by land.
 */
const gotByPeace = (g: Game, r: Region): boolean =>
  farOn(g) && r.port && (isle(g, r) || !r.nb.some((j) => g.regions[j].ctrl === r.ctrl)) && !!cededBy(g, r);

/**
 * An island a country's side holds that was taken in this war, from an enemy the country still fights (as staff.ts
 * rearMonth reads "taken"); or ground it has by a peace at a price that its giver may come back for (gotByPeace).
 */
export const takenIsle = (g: Game, nat: string, r: Region): boolean =>
  r.seas.length > 0 && allied(g, nat, r.ctrl) && ((isle(g, r) && !!r.prev && atWar(g, nat, r.prev)) || gotByPeace(g, r));

/** Whom a country reckons with as it reckons with an enemy: those it is at war with, and those that may end a truce with it by their own declaration (parley.ts truceFoes; none with that rule off). */
const foesOf = (g: Game, nat: string): string[] => [...new Set([...g.nations[nat].atWar, ...truceFoes(g, nat)])].sort();

/**
 * The strongest wave an enemy has standing in one harbour of his, in divisions, as the asking staff reckons it: the
 * corps that fight there and are no garrison's, the strongest `cap` of them, for a wave sails from one harbour (ai.ts
 * hop). Under the fog it is what the staff has in sight there (its reports, its estimate, its count) and, where it
 * sees nothing, what it reckons of his unseen army to stand there, as it reckons a beach's defenders (ai.ts nearShore).
 */
function waveAt(g: Game, nat: string, p: Region, cap: number, eye: StaffEye | null, foes: readonly string[]): number {
  const want = (u: Corps): boolean => !u.dead && (atWar(g, u.nat, nat) || foes.includes(u.nat)) && u.kind !== 'fort' && u.kind !== 'eng' && u.kind !== 'art' && !u.stay && u.town === undefined;
  const each: number[] = [];
  if (!eye) { for (const u of p.units) if (want(u)) each.push(worth(u)); }
  else if (eye.sight[p.id] === SIGHT.none) { for (let n = unseenAt(g, eye, p.ctrl, p.id); n > 1e-9; n -= 1) each.push(Math.min(1, n)); }
  else for (const s of reckonSeen(g, eye, p, want)) for (let i = 0; i < Math.max(1, s.n); i++) each.push(s.divs / Math.max(1, s.n));
  each.sort((a, b) => b - a);
  let sum = 0;
  for (let i = 0; i < Math.min(cap, each.length); i++) sum += each[i];
  return sum;
}

/**
 * The strongest wave an enemy still fought could put ashore on an island this month, in divisions: from a harbour he
 * holds within a landing's reach of it for his ships (navy.json landing.range, the straits as they let him pass), as
 * many corps as his lift and a wave carry, and no more men than the island has room for.
 *
 * Only a harbour his ships take a landing's force from counts, as his own staff reads it (ai.ts hop): one on the
 * Pacific's ground with no enemy of his next door by land, for troops there are the army's and face their own front;
 * and from his homeland no more corps than his floor at home lets sail this month (middleeast.ts mayLeave: a
 * computer staff's own rule, which its enemy takes it at; a player sends whom he likes). So an army that guards its
 * own country, or fights on a mainland, pins nobody on an island across the water.
 */
export function waveFeared(g: Game, nat: string, r: Region, eye: StaffEye | null): number {
  const range = NAVY.landing.range, room = wholeRoom(g, r);
  let most = 0;
  const foes = foesOf(g, nat);
  for (const e of foes) {
    const x = g.nations[e];
    if (!x?.alive || x.dormant || !(x.sealift > 0)) continue;
    const d = new Int16Array(g.seas.length).fill(-1), q: number[] = [];
    for (const z of r.seas) if (d[z] < 0) { d[z] = 1; q.push(z); }
    for (let i = 0; i < q.length; i++) {
      if (d[q[i]] >= range) continue;
      for (const j of g.seas[q[i]].adj) if (d[j] < 0 && canPass(g, j, q[i], e)) { d[j] = d[q[i]] + 1; q.push(j); }
    }
    const cap = Math.min(x.sealift, STACK, STRENGTH?.wave ?? 3);
    let spare: number | undefined;
    for (const p of g.regions) {
      if (p === r || !p.port || p.ctrl !== e || !p.seas.some((z) => d[z] > 0) || !pacificGround(g, p)) continue;
      if (p.nb.some((j) => atWar(g, e, g.regions[j].ctrl))) continue;
      const here = e !== g.human && leavesHome(g, e, p) ? Math.min(cap, (spare ??= mayLeave(g, e))) : cap;
      if (here < 1) continue;
      const w = waveAt(g, nat, p, here, eye, foes);
      if (w > most) most = w;
    }
  }
  return Math.min(most, room);
}

/**
 * The guard an island's holder keeps on it before its ships take anybody away, in divisions; 0 where nobody is kept:
 * with the switch off, on ground that is no island its side took in this war, and where no enemy could land.
 * It is the share of the strongest wave he could land at which his own staff would not: the odds a staff asks of its
 * landings against men who fight from their boats.
 */
export function guardAsked(g: Game, nat: string, r: Region, eye: StaffEye | null): number {
  if (!isleKeepOn(g) || !takenIsle(g, nat, r)) return 0;
  const D = descentAsks();
  if (!D) return 0;
  return (waveFeared(g, nat, r, eye) * NAVY.landing.assault) / D.odds;
}

/**
 * (Peace at a price, parley.ts postGuards.) How far ground a country has by such a peace stands short of the guard its
 * giver would have to stop for, in divisions, the day the peace is signed: reckoned as guardAsked reckons it, from the
 * giver's troops as they stand (the treaty's own day, when both sides' troops are counted off the ground that changes
 * hands), and whatever the switch of the islands' guard says, since the peace posts it once and no staff's ships
 * are asked. 0 on ground that is no such ground.
 */
export function peaceGuardShort(g: Game, nat: string, r: Region): number {
  const D = descentAsks();
  if (!D || !r.seas.length || !gotByPeace(g, r)) return 0;
  return Math.max(0, (waveFeared(g, nat, r, null) * NAVY.landing.assault) / D.odds - standing(g, nat, r));
}

/** Everybody of a country's side on an island, in divisions: engineers apart, and without the corps named. */
function standing(g: Game, nat: string, r: Region, but: readonly Corps[] = []): number {
  let have = 0;
  for (const u of [...r.units, ...(r.garr ?? [])]) if (!u.dead && u.kind !== 'eng' && (u.nat === nat || allied(g, nat, u.nat)) && !but.includes(u)) have += worth(u);
  return have;
}

/**
 * The islands a country holds itself that stand short of their guard, and by how many divisions: the worthiest first
 * (as a staff ranks a shore to take, ai.ts hop), then the shortest of men. None with an enemy ashore: that is a
 * battle, and the army's.
 */
export function shortIsles(g: Game, nat: string, eye: StaffEye | null): { r: Region; short: number }[] {
  const out: { r: Region; short: number }[] = [];
  if (!isleKeepOn(g)) return out;
  for (const r of g.regions) {
    if (r.ctrl !== nat || !r.port || !takenIsle(g, nat, r) || r.units.some((u) => !u.dead && atWar(g, u.nat, nat))) continue;
    const short = guardAsked(g, nat, r, eye) - standing(g, nat, r);
    if (short > 1e-9) out.push({ r, short });
  }
  const value = (r: Region): number => 2 + r.vp + r.fac + (r.cap ? 6 : 0);
  return out.sort((a, b) => value(b.r) - value(a.r) || b.short - a.short || a.r.id - b.r.id);
}

/**
 * Of the corps ready to sail from an island, those its staff's ships leave there: the fewest and weakest that, with
 * everybody else of its side on the island (the base command, a garrison, an ally's corps, a corps under repair,
 * engineers apart), make up the guard asked. Where all of them together fall short, all stay.
 */
export function keptBack(g: Game, nat: string, r: Region, ready: readonly Corps[], eye: StaffEye | null): Set<Corps> {
  const kept = new Set<Corps>();
  let left = guardAsked(g, nat, r, eye);
  if (!(left > 0)) return kept;
  left -= standing(g, nat, r, ready);
  const pool = [...ready].sort((a, b) => worth(a) - worth(b) || a.id - b.id);
  while (left > 1e-9 && pool.length) {
    let i = pool.findIndex((c) => worth(c) >= left - 1e-9);
    if (i < 0) i = pool.length - 1;
    const c = pool.splice(i, 1)[0];
    kept.add(c);
    left -= worth(c);
  }
  return kept;
}
