// The great raid by day (release 2, the 3D game's row `flyDefend`; Rules/scramble-offer.ts): the raid the player's own
// fighters go up to meet.
//
// Left to its own reckoning a computer staff hardly ever bombs by day where the player's fighters can rise: its
// escort is only the fighters on the bombers' own airfield, the forecast says a third or a half of the bombers would
// be lost, and it comes by night instead, when next to none of his fighters go up. So no Battle of Britain and no
// Flying Fortresses by day over Germany: nothing for him to defend against. Here, only while his months may stop for
// such a raid ('dayRaid.on'), a staff at war with him sometimes makes one great raid by day of it, to bring his
// fighters up and beat them:
//
//   what it has     the bombers and the fighters it really has, fit to fly, on fields in reach that month, the escorts
//                   from any of those fields; what it sends flies nothing else that month and its losses count.
//   how strong      no more than it needs: its strongest bomber group in reach, then the nearest fighters, then further
//                   bombers, until its chance is 'fair'. Where all it has gives it less than 'least', or would cost it
//                   more than 'loss' of the bombers, it does not come.
//   where           ground of his with factories, a town, a junction or an airfield, over which at least 'risers' of his
//                   fighters go up; the best trade first, and no place twice within 'again' months.
//   how often       never within 'apart' months of the last one, by whichever country. Nothing makes it come.
//   gathering       with bombers in reach of such a place and too few escorts, but an airfield of its own from which its
//                   fighters would reach it, the staff brings fighters forward, up to 'forward' groups a month from
//                   where it can spare them, and leaves them there for 'patience' months.
//
// (His strength over the place is taken as it is, not as that staff knows it: the raid is made to be a fight, neither
// a massacre nor a walk.) With it off nothing here runs, no die is thrown and no flag is set.

import { AIRWAR, airRange, airRng, airfieldsHold, assessAir, forecastAir, homeOf, km, whyNotMission, type AirForecast } from './air';
import { allied, atWar } from './game';
import { railsAt } from './rails';
import type { AirFleet, Game } from './types';

export const DAY_RAID = {
  /** Months from one great raid on him to the next, at the least, and as many again by the luck of the draw. */
  apart: 3, luck: 2,
  /** Months before the same place is raided so again. */
  again: 9,
  /** His fighters that must go up over the place, and the raid's bombers and escorts, at the least. */
  risers: 40, bombers: 40, escorts: 40,
  /** The chance a staff is content with, the least it flies at, the most (no fight for him beyond it), and the share of the bombers it will lose. */
  fair: 0.4, least: 0.3, most: 0.65, loss: 0.3,
  /** Places each bomber group looks at, bomber groups that look, fighter groups asked for a place, and the most of either that fly together. */
  look: 12, leads: 3, asked: 5, together: 3,
  /** The most bombers in one raid: about the biggest the war saw by day over Britain and Germany before 1944. */
  stream: 500,
  /** Fighter groups brought forward in a month, the number in reach it is content with, those that stay to guard the homeland, and the months they are left there. */
  forward: 2, groups: 5, home: 3, patience: 4,
};

/** Told by the months' offers (Rules/scramble-offer.ts) for the length of one month's end. */
export const dayRaid = { on: false };

/** The mark of a great raid's own dice (air.ts fly's salt), by which the months' offers know it. */
export const GREAT = ':great';

/** The turn before which no country makes another great raid on him; and, for a country, the place its fighters gather for and until when. */
const NEXT = 'gr:next';
const gatherKey = (nat: string): string => `gr:at:${nat}`;
const untilKey = (nat: string): string => `gr:till:${nat}`;
/** For a place, the turn before which it isn't raided so again. */
const wasKey = (t: number): string => `gr:was:${t}`;

/** The turn from which another great raid on him may come. */
export const nextGreatRaid = (g: Game): number => g.flags[NEXT] ?? 0;
/** A raid by day of any kind has stopped his month: no great one for a while either. */
export function noteGreatRaid(g: Game): void {
  if (nextGreatRaid(g) <= g.turn) g.flags[NEXT] = g.turn + DAY_RAID.apart;
}

export interface GreatRaid { t: number; fleets: AirFleet[]; fc: AirForecast; risers: number }

/** What the staff's planner lends it (air.ts raidStaff). */
export interface RaidTools {
  /** A group that may still fly this month. */
  fit: (f: AirFleet) => boolean;
  /** The raid flown. */
  send: (raid: GreatRaid) => void;
  /** Fighters brought to fields in reach of a place. */
  forward: (t: number, by: { groups: number; home: number; monthly: number }) => void;
}

/** The places of his a bomber group can reach by day where enough of his fighters go up, the richest first. */
function placesFor(g: Game, f: AirFleet, me: string, rail: number): { t: number; D: number }[] {
  const worth = (id: number): number => g.regions[id].fac + g.regions[id].vp + rail * railsAt(id).length;
  const out: { t: number; D: number }[] = [];
  for (const r of g.regions) {
    if (r.ctrl !== me || !(r.fac > 0 || r.vp > 0 || railsAt(r.id).length >= 3 || airfieldsHold(g, r.id) > 0)) continue;
    if (g.turn < (g.flags[wasKey(r.id)] ?? 0) || whyNotMission(g, f, 'bomb', r.id) !== null) continue;
    const a = assessAir(g, [f], 'bomb', r.id);
    if (!a.why && a.D >= DAY_RAID.risers) out.push({ t: r.id, D: a.D });
  }
  return out.sort((a, b) => worth(b.t) - worth(a.t) || a.t - b.t).slice(0, DAY_RAID.look);
}

/** An airfield of its side from which a country's fighters would reach a place. */
const withinReach = (g: Game, nat: string, fighters: AirFleet[], t: number): boolean => {
  const far = Math.max(0, ...fighters.map((f) => airRange(f, g).ftr));
  return g.regions.some((r) => (r.ctrl === nat || allied(g, r.ctrl, nat)) && airfieldsHold(g, r.id) > 0 && km(g, r.id, t) <= far);
};

/** Every way to take one to 'most' of a few groups. */
function handfuls(of: AirFleet[], most: number): AirFleet[][] {
  const out: AirFleet[][] = [[]];
  for (const f of of) for (const h of [...out]) if (h.length < most) out.push([...h, f]);
  return out.slice(1);
}

/** The raid the staff would make this month, or null; 'short' is the place it has the bombers for and not the escorts. */
export function planGreatRaid(g: Game, nat: string, mine: AirFleet[], fit: (f: AirFleet) => boolean): { raid: GreatRaid | null; short: number } {
  const me = g.human, K = DAY_RAID, R = AIRWAR.ai.raids;
  if (!me) return { raid: null, short: -1 };
  const bombers = mine.filter((f) => fit(f) && f.kind !== 'ftr' && f.bmr >= 1 && f.ready >= R.ready).sort((a, b) => b.bmr - a.bmr || a.id - b.id);
  const fighters = mine.filter((f) => fit(f) && f.kind === 'ftr' && f.ftr > 0 && f.ready >= AIRWAR.ai.escortReady);
  const leads: AirFleet[] = [];
  for (const f of bombers) if (leads.length < K.leads && f.bmr >= K.bombers && !leads.some((x) => homeOf(x) === homeOf(f))) leads.push(f);
  let best: (GreatRaid & { v: number }) | null = null, short = -1, shortBy = 0;
  const seen = new Set<number>();
  for (const lead of leads) for (const { t, D } of placesFor(g, lead, me, R.rail)) {
    if (seen.has(t)) continue;
    seen.add(t);
    const near = (f: AirFleet): boolean => whyNotMission(g, f, 'bomb', t) === null;
    const escorts = fighters.filter(near).map((f) => ({ f, e: assessAir(g, [lead, f], 'bomb', t).E })).filter((x) => x.e > 0).sort((a, b) => b.e - a.e || a.f.id - b.f.id).slice(0, K.asked).map((x) => x.f);
    const more = bombers.filter((f) => f !== lead && near(f)).slice(0, K.together - 1);
    // Every force it could send there: up to 'together' bomber groups, and up to 'together' of the fighter groups.
    let sent: GreatRaid | null = null, size = Infinity, E = 0;
    for (const guard of handfuls(escorts, K.together)) for (let b = 0; b <= more.length; b++) {
      const fleets = [lead, ...more.slice(0, b), ...guard];
      if (b > 0 && fleets.reduce((s, f) => s + (f.kind === 'ftr' ? 0 : f.bmr), 0) > K.stream) break;
      const a = assessAir(g, fleets, 'bomb', t);
      E = Math.max(E, a.E);
      if (a.why || a.E < K.escorts) continue;
      const fc = forecastAir(g, a, 'bomb', t);
      if (fc.bomberLoss > K.loss || fc.success < K.least || fc.success > K.most) continue;
      // (Of the forces with a fair chance the smallest; where none has it, the one that comes nearest.)
      const n = fleets.reduce((s, f) => s + f.ftr + f.bmr, 0) + (fc.success < K.fair ? 1e4 * (1 + K.fair - fc.success) : 0);
      if (n < size) { size = n; sent = { t, fleets, fc, risers: a.D }; }
    }
    if (sent) {
      const v = sent.fc.worth + sent.fc.foeLoss - sent.fc.ftrLoss - sent.fc.bmrLoss;
      if (!best || v > best.v) best = { ...sent, v };
    } else if (D > shortBy && E < D * 1.5 && withinReach(g, nat, fighters, t)) { short = t; shortBy = D; }
  }
  return { raid: best, short };
}

/**
 * A staff's great raid by day on the player, before its other raids are weighed. The answer is the place its fighters
 * are gathered for, which the basing rules leave in reach of it (-1: none).
 */
export function greatRaid(g: Game, nat: string, mine: AirFleet[], T: RaidTools): number {
  const me = g.human, K = DAY_RAID;
  if (!dayRaid.on || !me || nat === me || !atWar(g, nat, me)) return -1;
  const at = g.flags[gatherKey(nat)] !== undefined && g.turn <= (g.flags[untilKey(nat)] ?? 0) && g.regions[g.flags[gatherKey(nat)]]?.ctrl === me ? g.flags[gatherKey(nat)] : -1;
  const next = nextGreatRaid(g);
  // (The month before the next may come the fighters gather already.)
  if (g.turn < next - 1) return at;
  const { raid, short } = planGreatRaid(g, nat, mine, T.fit);
  if (raid && g.turn >= next) {
    T.send(raid);
    g.flags[wasKey(raid.t)] = g.turn + K.again;
    g.flags[NEXT] = g.turn + K.apart + Math.floor(airRng(g, `great:${nat}`).range(0, K.luck + 1));
    return at;
  }
  if (raid || short < 0) return at;
  if (at < 0) { g.flags[gatherKey(nat)] = short; g.flags[untilKey(nat)] = g.turn + K.patience; }
  const to = at < 0 ? short : at;
  T.forward(to, { groups: K.groups, home: K.home, monthly: K.forward });
  return to;
}
