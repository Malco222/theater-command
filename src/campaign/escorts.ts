// Fighters join the bombers from other airfields (the switch 'escortsjoin', release 2).
//
// A computer country's air staff weighs each day raid with the fighter groups that stand on the bombers' own airfield
// and no others (air.ts raidStaff). Its basing rules put the fighters where the threat is and the bombers in reach of
// the battles, so the two hardly ever share a field: in the last months of four saved wars (October 1942 to February
// 1943) Germany's, Britain's and the Soviet Union's raids by day on factories, airfields, lines and troops went out
// with no escort at all, Japan's with one in one raid of six. Germany's bombers met 334 Soviet fighters a raid over
// the airfields they went for and lost one in eight. A player masses his escort from every field in reach by giving
// the groups one target; the staff could not.
//
// With the switch on a computer staff weighs such a raid a second time with a few more fighter groups, from other
// fields of its own that reach the target, and flies whichever of the forecasts is better. It takes the nearest and
// strongest first, no more than 'most' for a raid, and never has more than 'share' of its fighter groups away with
// the bombers in a month: a group that flew does not rise over its own cities until its country's next month.
//
// Never for the player's own country, and never against ground he holds, his troops or his aircraft: the raids on him
// keep their own rule (dayraid.ts, the great raid by day, and the months that stop for it). Raids by night, strikes at
// sea and on harbours, and the fight for the sky are weighed as before. With the switch off nothing here is read.

import data from '../../data/campaign/escorts.json';
import { AIRWAR, airRange, cover, homeOf, kmTo, whyNotMission } from './air';
import type { AirFleet, AirMission, Game } from './types';

export const ESCORTS = data as unknown as { join: { most: number; share: number } };

/** True while the switch is on. */
export const escortsJoinSet = (g: Game): boolean => g.flags.escortsjoin === 1;

/** Sets the switch. True where it changed. */
export function setEscortsJoin(g: Game, on: boolean): boolean {
  if (escortsJoinSet(g) === on) return false;
  if (on) g.flags.escortsjoin = 1; else delete g.flags.escortsjoin;
  return true;
}

/** The switch's words on the Options screen. */
export const escortsJoinHelp = (g: Game): string => (escortsJoinSet(g)
  ? 'Fighters join the bombers from other airfields: a computer country\'s day raids take fighters from its other airfields in reach as their escort, as yours can. Never on a raid against your own ground or troops.'
  : 'A computer country\'s day raids take as their escort only the fighters on the bombers\' own airfield.');

/** True for a country whose staff may gather its escorts so: a living computer country. */
export const escortsJoinFor = (g: Game, nat: string): boolean => escortsJoinSet(g) && nat !== g.human && !!g.nations[nat]?.alive;

/** The raids by day a staff weighs with an escort. */
const BY_DAY: AirMission[] = ['bomb', 'airfield', 'ground', 'line', 'town'];

/** True for a place the player holds, stands on, or bases aircraft on: a raid there is his to meet, by his own rules. */
const his = (g: Game, t: number): boolean => {
  const me = g.human;
  if (!me) return false;
  const r = g.regions[t];
  return r.ctrl === me || r.units.some((u) => !u.dead && u.nat === me) || g.airFleets.some((f) => f.nat === me && f.ship === undefined && f.base === t && f.ftr + f.bmr > 0);
};

/**
 * The same raid with fighters from other airfields: each answer is the raid's own groups and one more of the fighter
 * groups that may join, the nearest and strongest first, up to 'most' and to what the month's share leaves. Empty with
 * the switch off, for the player's country, against him, by night, or where no other field's fighters reach.
 */
export function joinedEscorts(g: Game, nat: string, mine: AirFleet[], fit: (f: AirFleet) => boolean, fleets: AirFleet[], m: AirMission, t: number): AirFleet[][] {
  if (!escortsJoinFor(g, nat) || !BY_DAY.includes(m) || !fleets.length || his(g, t)) return [];
  const J = ESCORTS.join;
  const fighters = mine.filter((f) => f.kind === 'ftr' && f.ftr > 0);
  const away = fighters.filter((f) => f.flew === g.turn && BY_DAY.includes(f.mission)).length;
  const room = Math.min(J.most, Math.max(1, Math.floor(fighters.length * J.share)) - away - fleets.filter((f) => f.kind === 'ftr').length);
  if (room <= 0) return [];
  const fields = new Set(fleets.map(homeOf));
  const weight = (f: AirFleet): number => f.ftr * cover(kmTo(g, f, t), airRange(f, g, m).ftr);
  const more = fighters
    .filter((f) => fit(f) && !fleets.includes(f) && !fields.has(homeOf(f)) && f.ready >= AIRWAR.ai.escortReady && whyNotMission(g, f, m, t) === null)
    .map((f) => ({ f, w: weight(f) }))
    .filter((x) => x.w > 0)
    .sort((a, b) => b.w - a.w || a.f.id - b.f.id)
    .slice(0, room)
    .map((x) => x.f);
  return more.map((_, k) => [...fleets, ...more.slice(0, k + 1)]);
}
