// The army that holds the capital (release 2): whether the city lies open, and whether it would if troops left it.
//
// openRoad was danger.ts's (the capital warning two marches out, 22 December 2026) and is told there; it lives here so
// that turn.ts, which danger.ts reads, can ask the same question of an attack before its card opens: danger.ts gives
// it out again under its old name. seatLeftOpen is the attack card's question.
import { allied, atWar, fights, gunsRule } from './game';
import { sightOf } from './intel';
import { armyOf } from './joint';
import { seatShort, type SeaThreat } from './lastseat';
import { ghostAt } from './spyreport';
import type { Corps, Game, Region } from './types';

/**
 * The capital lies open: an enemy army two provinces from it by land that outweighs, in divisions at their strength,
 * all of his side on its road, the troops in the province between and those in the capital together. Forts march
 * nowhere and, under the guns rule, guns and engineers take no ground alone: neither is an attacker, and both defend.
 * Ground of a country at peace bars the road. Only an army the viewer can see is counted (`seen`, his sightOf): the
 * warning never tells him of one the fog hides. Of several, the one that outweighs its road by most.
 */
export interface OpenRoad {
  /** The enemy army's flag (the heaviest there), where it stands, and the province between it and the capital. */
  by: string;
  from: number;
  via: number;
  /** Its weight, and the weight of his side on its road: in the province between and in the capital. */
  foe: number;
  own: number;
  /** His side's corps in the province between (none where it is the enemy's ground). */
  barred: number;
  /** Nobody of his side stands in the capital, in the field or inside the town. */
  bare: boolean;
}

export function openRoad(g: Game, nat: string, seen: Uint8Array = sightOf(g, nat), asIf: { gone?: ReadonlySet<Corps>; notVia?: number } = {}): OpenRoad | null {
  const n = g.nations[nat];
  return n && n.capital >= 0 ? openRoadTo(g, nat, g.regions[n.capital], seen, asIf) : null;
}

/**
 * The same reading of any place his side holds, a town his campaign names as a goal (troubleabroad.ts; the campaign playtest of
 * 24 December 2026, find 7: Italians two marches from Cairo, and no word): `seat` in place of the capital.
 */
export function openRoadTo(g: Game, nat: string, seat: Region, seen: Uint8Array = sightOf(g, nat), asIf: { gone?: ReadonlySet<Corps>; notVia?: number } = {}): OpenRoad | null {
  // (The grand campaign's alone: a scripted campaign opens as history set it, the Polish army at Poznan two marches
  // from Berlin on Germany's first day, and its cards are left as they were.)
  if (g.flags.open !== 1) return null;
  const ours = (u: Corps): boolean => !u.dead && allied(g, u.nat, nat);
  const weight = (cs: Corps[]): number => cs.reduce((sum, u) => sum + u.divs * u.str, 0);
  // (`asIf.gone`: troops reckoned as having marched out of the city; `asIf.notVia`: a road through that province is not asked about.)
  const inSeat = [...seat.units, ...(seat.garr ?? [])].filter((u) => ours(u) && !asIf.gone?.has(u));
  let best: OpenRoad | null = null, most = 0;
  for (const mid of seat.nb) {
    if (mid === asIf.notVia) continue;
    const via = g.regions[mid];
    const held = allied(g, nat, via.ctrl);
    if (!held && !atWar(g, via.ctrl, nat)) continue;
    const onRoad = held ? [...via.units, ...(via.garr ?? [])].filter(ours) : [];
    const own = weight(onRoad) + weight(inSeat);
    for (const far of via.nb) {
      if (far === seat.id || seat.nb.includes(far) || !seen[far]) continue;
      const foes = g.regions[far].units.filter((u) => !u.dead && u.kind !== 'fort' && atWar(g, u.nat, nat) && (!gunsRule(g) || fights(u)));
      const foe = weight(foes);
      if (!foes.length || foe <= own) continue;
      const by = new Map<string, number>();
      for (const u of foes) by.set(armyOf(u), (by.get(armyOf(u)) ?? 0) + u.divs * u.str);
      const over = foe / (own + 0.1);
      if (best && over <= most) continue;
      most = over;
      best = { by: [...by.keys()].sort((a, b) => by.get(b)! - by.get(a)! || (a < b ? -1 : 1))[0], from: far, via: mid, foe, own, barred: onRoad.length, bare: !inSeat.length };
    }
  }
  return best;
}

/**
 * The same one march farther off, where nobody at all bars the way (the campaign playtest of 25 December 2026, find 28:
 * Germans and Italians at Sidi Barrani, Mersa Matruh theirs, El Alamein empty, and Cairo besieged the month after, three
 * dice of three, without a word): an enemy army three provinces from a place his side holds, stronger than all of his side in it,
 * over two provinces with no troops of his side in them. `via` is the province next to the place.
 */
export function emptyRoadTo(g: Game, nat: string, seat: Region, seen: Uint8Array = sightOf(g, nat)): OpenRoad | null {
  if (g.flags.open !== 1) return null;
  const ours = (u: Corps): boolean => !u.dead && allied(g, u.nat, nat);
  const weight = (cs: Corps[]): number => cs.reduce((sum, u) => sum + u.divs * u.str, 0);
  const inSeat = [...seat.units, ...(seat.garr ?? [])].filter(ours), own = weight(inSeat);
  const open = (r: Region): boolean => (allied(g, nat, r.ctrl) ? ![...r.units, ...(r.garr ?? [])].some(ours) : atWar(g, r.ctrl, nat));
  // (Each province by the fewest marches from the place, over open ground only.)
  const steps = new Map<number, { n: number; via: number }>([[seat.id, { n: 0, via: -1 }]]), walk = [seat.id];
  let best: OpenRoad | null = null, most = 0;
  for (let i = 0; i < walk.length; i++) {
    const at = steps.get(walk[i])!;
    for (const j of g.regions[walk[i]].nb) {
      if (steps.has(j)) continue;
      const via = at.via < 0 ? j : at.via, r = g.regions[j];
      steps.set(j, { n: at.n + 1, via });
      if (at.n < 2) { if (open(r)) walk.push(j); continue; }
      if (!seen[j]) continue;
      const foes = r.units.filter((u) => !u.dead && u.kind !== 'fort' && atWar(g, u.nat, nat) && (!gunsRule(g) || fights(u))), foe = weight(foes);
      if (foe <= own || foe <= most) continue;
      const by = new Map<string, number>();
      for (const u of foes) by.set(armyOf(u), (by.get(armyOf(u)) ?? 0) + u.divs * u.str);
      most = foe;
      best = { by: [...by.keys()].sort((a, b) => by.get(b)! - by.get(a)! || (a < b ? -1 : 1))[0], from: j, via, foe, own, barred: 0, bare: !inSeat.length };
    }
  }
  return best;
}

/**
 * Why the capital would lie open with troops gone from it: an enemy army beside the city, one two marches off on an open
 * road, or, at the seat of a government in exile, a landing that those who stay could not throw back (lastseat.ts;
 * then `stay` is who of them would have to be left, and the others may go).
 */
export interface SeatOpen { beside?: number; road?: OpenRoad; sea?: SeaThreat; stay?: Corps[] }

/**
 * (Release 2; found 22 December 2026 while testing the warning rows: Romania, a Yugoslav corps at Oltenia and a
 * stronger one at Ploiesti, both beside Bucharest. The row named the small army at Transylvania; its attack card
 * opened with "every corps the roads will carry", the army in Bucharest among them; the attack won, both armies
 * followed up into Oltenia, and Bucharest stood empty beside the army at Ploiesti.) Whether the capital of `nat`
 * would lie open to an enemy army he can see once the corps `gone` had left it to attack `target`: another enemy army
 * stands beside the city (not at the target, which the attack itself deals with), or one two marches off then
 * outweighs its road (openRoad without them; a road through the target is the attack's own); or, for a government in
 * exile, fewer would stay than a landing there asks for (seatShort; `ask`: whom the staff may keep at
 * home). Null where it would not, where none of them stands in the capital, and outside the grand campaign, whose cards
 * are as they were.
 */
export function seatLeftOpen(g: Game, nat: string, gone: Corps[], target: Region, seen: Uint8Array = sightOf(g, nat), ask: readonly Corps[] = gone): SeatOpen | null {
  const cap = g.nations[nat]?.capital ?? -1;
  if (g.flags.open !== 1 || cap < 0 || target.id === cap) return null;
  const left = gone.filter((c) => c.reg === cap);
  if (!left.length) return null;
  const threat = (u: Corps): boolean => !u.dead && u.kind !== 'fort' && atWar(g, u.nat, nat) && (!gunsRule(g) || fights(u));
  const beside = g.regions[cap].nb.find((j) => j !== target.id && !!seen[j] && g.regions[j].units.some(threat));
  if (beside !== undefined) return { beside };
  const road = openRoad(g, nat, seen, { gone: new Set(left), notVia: target.id });
  return road ? { road } : seatShort(g, nat, left, seen, ask.filter((c) => c.reg === cap));
}

/** Marches from the capital within which an enemy army counts against it: fifteen saved months showed that the army behind the one next door takes a city too (the newcomer's night of 26 December 2026). */
const NEAR_SEAT = 3;
/** The share of what stands so near that must stay in the city. In those months no capital fell to less than four times the troops in it; half as many as the enemy keeps well clear of that. */
const SEAT_SHARE = 0.5;

/**
 * Who of these must stay in the capital where seatLeftOpen says that it would lie open without them, for corps that only
 * walk into empty ground next door: the strongest first, until those in the city weigh half of all the enemy he can see or
 * has reports of within three marches of it. Everyone, where all of them together are too few.
 *
 * (The newcomer's playtest of 26 December 2026: Romania at war with Bulgaria, seven divisions in Bucharest, three in all
 * across the river. Nobody might leave the capital, so MOVE THE ARMY said "nothing worth doing" month after month, while
 * Varna and Plovdiv lay empty next door. Three of the seven sent there by hand, and Bulgaria gave up the month after.)
 */
export function seatKeepers(g: Game, nat: string, from: readonly Corps[], seen: Uint8Array = sightOf(g, nat)): Corps[] {
  const cap = g.nations[nat]?.capital ?? -1, there = from.filter((c) => c.reg === cap && fights(c));
  if (cap < 0 || !there.length) return [];
  const weight = (cs: readonly Corps[]): number => cs.reduce((sum, u) => sum + (gunsRule(g) && !fights(u) ? 0 : u.divs * u.str), 0);
  const steps = new Map<number, number>([[cap, 0]]), walk = [cap];
  let foe = 0;
  for (let i = 0; i < walk.length; i++) {
    const n = steps.get(walk[i])!;
    if (n === NEAR_SEAT) continue;
    for (const j of g.regions[walk[i]].nb) {
      const r = g.regions[j];
      if (steps.has(j) || !(allied(g, nat, r.ctrl) || atWar(g, r.ctrl, nat))) continue;
      steps.set(j, n + 1);
      walk.push(j);
      if (!seen[j]) continue;
      foe += weight(r.units.filter((u) => !u.dead && u.kind !== 'fort' && atWar(g, u.nat, nat)));
      for (const x of ghostAt(g, j, nat)?.list ?? []) if (atWar(g, x.nat, nat)) foe += x.divs;
    }
  }
  const seat = g.regions[cap], out: Corps[] = [];
  let left = weight([...seat.units, ...(seat.garr ?? [])].filter((u) => !u.dead && allied(g, u.nat, nat) && !from.includes(u)));
  for (const c of [...there].sort((a, b) => b.divs * b.str - a.divs * a.str || a.id - b.id)) {
    if (out.length && left >= foe * SEAT_SHARE) break;
    out.push(c);
    left += c.divs * c.str;
  }
  return out;
}
