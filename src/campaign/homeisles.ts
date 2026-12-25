// The home islands of a computer-run country and the guard they want (release 2, isleguard.ts: the switch, the find and
// the numbers). Read by the staff that raises corps (world.ts armyIdle), by its yards (arsenal.ts aiProgramme) and by the
// floor at home that every departure by sea respects (middleeast.ts mayLeave). It changes nothing.

import type { Corps, Game } from './types';
import { offers, programmeWants } from './arsenal';
import { PRODUCTION, corpsCost } from './economy';
import { allied } from './game';
import { ISLEGUARD, isleGuardOn } from './isleguard';
import { canPass } from './navy';

/**
 * The home islands of a computer-run country whose home the sea surrounds: its own ground joined by land to its
 * capital, where none of it touches another country's. Null with the switch off, for the player's country, for a
 * country that has lost its capital, for one with a neighbour by land, and for one with a guard of its own (Britain).
 */
export function homeIsles(g: Game, nat: string): Set<number> | null {
  const n = g.nations[nat];
  if (!isleGuardOn(g) || nat === g.human || ISLEGUARD.not.includes(nat) || !n?.alive || n.capital < 0) return null;
  const cap = g.regions[n.capital];
  if (cap.owner !== nat || cap.overseas || cap.ctrl !== nat) return null;
  const on = new Set([cap.id]);
  for (const id of on) for (const j of g.regions[id].nb) {
    const r = g.regions[j];
    if (r.owner !== nat) return null;
    if (!r.overseas) on.add(j);
  }
  return on;
}

/** How many seas lie between those islands and the nearest harbour an enemy with troopships could sail from (1: a sea they share); Infinity where none can come. */
function enemySeas(g: Game, nat: string, isles: Set<number>): number {
  const most = ISLEGUARD.near[ISLEGUARD.near.length - 1][0];
  let best = Infinity;
  // (Speed, the month's wait: the harbours are looked up once, not again for every enemy.)
  const harbours = g.regions.filter((r) => r.port && r.seas.length > 0);
  for (const e of [...g.nations[nat].atWar].sort()) {
    const x = g.nations[e];
    if (!x?.alive || x.dormant || !(x.sealift > 0)) continue;
    const d = new Int16Array(g.seas.length).fill(-1);
    const q: number[] = [];
    for (const id of isles) if (g.regions[id].port) for (const z of g.regions[id].seas) if (d[z] < 0) { d[z] = 1; q.push(z); }
    for (let i = 0; i < q.length; i++) {
      if (d[q[i]] >= Math.min(most, best - 1)) continue;
      for (const j of g.seas[q[i]].adj) if (d[j] < 0 && canPass(g, j, q[i], e)) { d[j] = d[q[i]] + 1; q.push(j); }
    }
    for (const r of harbours) {
      let far = Infinity;
      for (const z of r.seas) if (d[z] > 0 && d[z] < far) far = d[z];
      if (far >= best || (r.ctrl !== e && !(allied(g, e, r.ctrl) && r.units.some((u) => u.nat === e && !u.dead && u.kind !== 'fort')))) continue;
      best = far;
    }
    if (best <= 1) return best;
  }
  return best;
}

const worth = (c: Corps): number => c.divs * c.str;
const troops = (c: Corps, nat: string): boolean => c.nat === nat && !c.dead && c.kind !== 'fort' && c.kind !== 'eng';

/** What a staff's home islands ask for and what stands there, in divisions at full strength. */
export interface IsleGuard {
  isles: Set<number>;
  /** Seas between its coast and the nearest harbour of an enemy with troopships. */
  seas: number;
  /** The guard it wants. */
  want: number;
  /** The troops on the islands, those with orders to hold in place and the towns' garrisons among them. */
  held: number;
}

/** The guard of a staff's home islands this month, or null where the rule asks nothing (`homeIsles`; no enemy with ships within reach). */
export function isleGuard(g: Game, nat: string): IsleGuard | null {
  const isles = homeIsles(g, nat);
  if (!isles) return null;
  const seas = enemySeas(g, nat, isles);
  const row = ISLEGUARD.near.find((x) => seas <= x[0]);
  if (!row) return null;
  let harbours = 0, held = 0;
  for (const id of isles) {
    const r = g.regions[id];
    if (r.port && r.seas.length) harbours++;
    for (const c of [...r.units, ...(r.garr ?? [])]) if (troops(c, nat)) held += worth(c);
  }
  return { isles, seas, want: row[1] * (ISLEGUARD.harbour * harbours + ISLEGUARD.capital), held };
}

/** True while a staff's home islands hold fewer troops than their guard, with those forming there counted: it goes on raising corps (world.ts armyIdle). */
export function isleShort(g: Game, nat: string): boolean {
  const G = isleGuard(g, nat);
  if (!G) return false;
  const forming = g.nations[nat].queue.reduce((s, b) => s + (b.what === 'corps' && b.kind !== 'eng' ? b.divs ?? 0 : 0), 0);
  return G.held + forming < G.want;
}

/**
 * True while an island country's staff raises no corps because a ship or a wing it wants waits for the money, and a
 * corps bought now would keep it waiting: a country that lives by the sea pays for its fleet and its aircraft first
 * (arsenal.ts aiProgramme, which comes after the corps in the month). Never while an enemy stands on the islands.
 */
export function yardsFirst(g: Game, nat: string): boolean {
  const isles = homeIsles(g, nat);
  if (!isles) return false;
  const wants = programmeWants(g, nat);
  if (!wants.length) return false;
  const dear = offers(g, nat).reduce((m, o) => (wants.includes(o.key) && o.at >= 0 && (o.why === null || o.poor) ? Math.max(m, o.cost) : m), 0);
  if (!(dear > 0) || g.nations[nat].pp >= dear + PRODUCTION.aiReserve + corpsCost(g, nat, 'inf')) return false;
  for (const id of isles) if (g.regions[id].ctrl !== nat) return false;
  return true;
}

/** How many corps may still leave a staff's home islands by sea this month, the strongest there first: Infinity where the rule keeps nobody. */
export function islesSpare(g: Game, nat: string): number {
  const G = isleGuard(g, nat);
  if (!G) return Infinity;
  let army = 0, strongest = 0;
  for (const c of g.corps) if (troops(c, nat)) {
    army += worth(c);
    if (G.isles.has(c.reg)) strongest = Math.max(strongest, worth(c));
  }
  // (Corps on a long passage are part of the army, as in Britain's floor: middleeast.ts homeFloor.)
  for (const v of g.atSea ?? []) if (troops(v.corps, nat)) army += worth(v.corps);
  return strongest > 0 ? Math.floor(Math.max(0, G.held - Math.min(G.want, ISLEGUARD.share * army)) / strongest + 1e-6) : 0;
}
