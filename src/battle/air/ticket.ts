// From a raid planned on the raid card to an air battle's ticket.
//
// The ticket is made from the very assessment the raid card shows (planRaid, assessAir, forecastAir): the groups
// that fly, the fighters that rise to meet them, how far each has come, the guns round the target and the radar.
// Nothing in the campaign is changed here; the raid is flown, and paid for, only when the battle hands its result
// back through launchRaid (see campaign/airfought.ts).

import { AIR, AIRWAR, UD_ROLES, airWar, udRole, assessAir, bombLaw, carrierOf, forecastAir, foundShare, fxpOf, groupAt, levelOf, shipLaw } from '../../campaign/air';
import { unitsDecide } from '../../campaign/units';
import { planRaid, shownChance, type RaidKind } from '../../campaign/airwar';
import { armedAt } from '../../campaign/atom';
import { cityDefences, lightsAt } from '../../campaign/citydefences';
import { placeName } from '../../campaign/game';
import { seatsOf } from '../../campaign/bombers';
import { fleetName } from '../../campaign/navy';
import { orderRaid } from '../../campaign/turn';
import { weatherOn } from '../../campaign/weather';
import { airfieldsOf, type FoughtAir } from '../../campaign/airfought';
import { groundFlown } from '../../campaign/strafers';
import type { AirFleet, AirMission, AirReport, BomberSeats, Game } from '../../campaign/types';
import { hashString } from '../../core/rng';
import { turnToDate } from '../../core/ticket';
import type { FieldResult, FieldTicket, ForceTicket, SideTicket } from '../core/types';
import { SKY, type Band } from './book';
import { bomberOf, designYear, fighterOf, type Role } from './doctrine';
import { bomberGuns, fighterGuns } from './guns';
import { groundOf, type AirGround } from './ground';
import { harbourFor, NEAR, withBay } from './harbours';
import { shipPlace } from './ships';
import { lampsAt } from './night';
import { cloudOf, latLonOf } from './sky';
import { troopPlace } from './troops';
import { acesOf, type AirAce } from './aces';
import { airRules } from './rules';
import { onBoard, stageOf, STAGES } from './stages';
import { adjFor } from './names';
import { airStyles, STYLES } from './styles';
import type { AirOutcome, AirPlace } from './types';

/**
 * The raids that can be fought out in the first slice (ruling of 2026-11-17 17:51Z): the player's day raids and fights
 * for the sky. A night raid is not (the design director, b384(c)): its bombers' only choices on the field were their
 * height and whether to jettison, so the staff settles it, as it settles any raid. The sim keeps what it knows of the
 * night for the day it has choices worth giving the player: since 25 December that day is behind a switch, MORE_KINDS'
 * 'night' (night.ts: which target flares to bomb on, and the corkscrew).
 */
export const FOUGHT_KINDS: RaidKind[] = ['bomb', 'superiority'];

/**
 * Strikes on ships (ruling 238): a raid on a harbour and a strike on a fleet at sea, fought out with the ships under
 * attack on the field. They are ticketed when asked for ({ ships: true }: the air recorder, tools/air-record, for the
 * set pieces the 3D game replays, and the tests), and, since 26 December 2026, for a raid of the campaign with their
 * switch on (MORE_KINDS). The air battle tester flew 772 of them first (Brian, 24 November 2026: "i want every air battle
 * playable"): fleets at sea won 293, the card 266, none without an end.
 */
export const SHIP_KINDS: RaidKind[] = ['harbour', 'fleet'];

/**
 * The raids release 2 can fight out beside those, each behind a switch that is off until the kind has passed its gate
 * (Brian, 24 November 2026: "i want every air battle playable"; "if a bomber group is bombing troops instead of a
 * factory or town and they get intercepted than i want that playable"; the design director's rulings of 22:28Z,
 * design-director/air-every-battle-1124.md). A raid on troops is the first; a night raid the second (the owner, 25
 * December 2026, night.ts); strikes on ships the third (26 December 2026). With none switched on, a raid is ticketed
 * exactly as before.
 */
export const MORE_KINDS: RaidKind[] = ['ground', 'night', 'fleet', 'harbour'];

/**
 * The biggest fleet a strike is fought out on, in ships. The fleets the wars bring out number 60 to 70; the one of some
 * 250 to 350 is Britain's escorts in the Western Approaches, strung out over an ocean and no target for one raid (and
 * more ships than the scene should be asked to draw).
 */
export const STRIKE_MOST = 100;
let asked: RaidKind[] = [];
/**
 * The switch: the kinds of MORE_KINDS that are offered. The battle bridge sets them (TC.airKinds), a cloud run or a
 * test can by TC_FLY=ground in its environment or (globalThis as any).TC_FLY = 'ground' (a comma list). Called with a
 * list, it sets the bridge's; either way it answers the kinds now on.
 */
export function flyKinds(kinds?: readonly string[]): RaidKind[] {
  if (kinds) { asked = MORE_KINDS.filter((k) => kinds.includes(k)); groundFlown(asked.includes('ground')); }
  const G = globalThis as { TC_FLY?: unknown; process?: { env?: Record<string, string | undefined> } };
  const forced = String(G.TC_FLY ?? G.process?.env?.TC_FLY ?? '').split(',').map((x) => x.trim());
  return MORE_KINDS.filter((k) => asked.includes(k) || forced.includes(k));
}

const clampTo = (v: number, lo: number, hi: number): number => Math.max(lo, Math.min(hi, v));

export interface AirTicketResult {
  ticket: FieldTicket<AirPlace> | null;
  why: string | null;
}

/**
 * The ticket for fighting out a raid: the same groups against the same target as `planRaid` would fly. `ids` as the
 * raid card passes them (absent: the staff's proposal). Returns why not when the raid cannot be fought.
 */
export function airTicket(g: Game, kind: RaidKind, target: number, ids?: number[], nat: string | null = g.human, opts: { ships?: boolean } = {}): AirTicketResult {
  const more = flyKinds().includes(kind);
  if (!FOUGHT_KINDS.includes(kind) && !more && !(opts.ships && SHIP_KINDS.includes(kind))) return { ticket: null, why: 'Only day raids and fights for the sky can be fought out so far: the staff settles a night raid.' };
  if (nat === null) return { ticket: null, why: 'Nobody is at the controls.' };
  // (Release 2, atom.ts; the design director's ruling of 25 November.) A raid that carries the atomic bomb is not fought
  // out until its own scene, which ends at the release point, is built and passed (the 3D air thread's flyAtom): until
  // then the staff flies it, through the same air rules.
  if ((kind === 'bomb' || kind === 'night') && armedAt(g, nat) === target) return { ticket: null, why: 'A raid that carries the atomic bomb is flown by the staff.' };
  const plan = planRaid(g, kind, target, ids, nat);
  if (plan.why) return { ticket: null, why: plan.why };
  const fleets = plan.picked.map((id) => g.airFleets.find((f) => f.id === id)!).filter(Boolean);
  const m = kind as AirMission;
  const a = assessAir(g, fleets, m, target);
  if (a.why) return { ticket: null, why: a.why };
  // A kind of release 2 is offered only where it can be opposed (the design director, 22:28Z, rule 2): enemy fighters
  // may rise, or the guns round the target are more than light. Otherwise the staff flies it, and the card says why.
  // (Until the raid card's band is built, by the fighters the assessment has rising: the 22:10Z fog ruling's to do.)
  // (By night the searchlights and the light guns every target has are opposition enough: the flares still give a choice.)
  // (And a warship always shoots back.)
  const strike = SHIP_KINDS.includes(kind);
  if (more && a.D <= 0 && a.aa <= 0 && !((m === 'night' || strike) && a.gunLoss > 0)) return { ticket: null, why: 'No enemy fighter is in reach to meet this raid, and the guns there are light: the staff flies it.' };
  // (The air battle tester, 26 December 2026: 65 of 130 targets for a fight for the sky have nobody to come up; flown, it
  // was an opening film, a black and the card, or sixteen minutes of empty sky.) The same rule for a fight for the sky.
  if (m === 'superiority' && a.D <= 0) return { ticket: null, why: 'No enemy fighter is in reach to meet yours, so there is no battle to fly: the staff flies it.' };
  const fc = forecastAir(g, a, m, target);
  const C = AIR.combat;
  const night = m === 'night';
  const L = airWar(g) ? (night ? AIRWAR.losses.night : AIRWAR.losses) : { bombers: C.bombers, power: 1 };
  // The bomber-loss law as the raid card reads it (assessAir, ruling 227): the largest share one raid can lose (a day
  // raid of the air war up to the record's worst, AIRWAR.losses.day; a night raid no more than AIRWAR.losses.most),
  // the escort counted AIRWAR.losses.escort times over by day in the air war, and the bombers' own defence of the month.
  const most = airWar(g) ? (night ? AIRWAR.losses.most : AIRWAR.losses.day) : C.maxBomberLoss;
  const escort = airWar(g) && !night ? AIRWAR.losses.escort : 1;
  // A strike on a fleet is fought over the sea it is in; a raid on a harbour over the port.
  const quarry = kind === 'fleet' ? a.ships[0] : null;
  const defNat = a.def[0]?.f.nat ?? quarry?.nat ?? g.regions[target].ctrl;

  // The board is turned so that the raid comes on from the south edge; each defending airfield keeps its true
  // bearing and distance from the target on it.
  const T: { x: number; y: number } = quarry ? g.seas[quarry.zone] : g.regions[target];
  const vec = (f: AirFleet): [number, number] => { const p = groupAt(g, f); return [(p.x - T.x) * AIR.kmPerUnit * 1000, -(p.y - T.y) * AIR.kmPerUnit * 1000]; };
  let ax = 0, ay = 0;
  for (const x of a.att) { const [vx, vy] = vec(x.f); const d = Math.hypot(vx, vy) || 1; ax += vx / d; ay += vy / d; }
  // Rotate so (ax, ay), the way the raid comes from, points south (0, -1).
  const from = Math.atan2(ay, ax) || -Math.PI / 2, turn = -Math.PI / 2 - from;
  const rot = ([x, y]: [number, number]): [number, number] => [x * Math.cos(turn) - y * Math.sin(turn), x * Math.sin(turn) + y * Math.cos(turn)];
  const clampBoard = (x: number, y: number, edge = 2_000): [number, number] => [clampTo(x, edge, SKY.w - edge), clampTo(y, edge, SKY.h - edge)];

  const when = { year: turnToDate(g.turn).year, month: turnToDate(g.turn).month };
  // A strike on ships: the campaign's law, the ships as pieces, and the stage by place (ships.ts, stages.ts).
  // (A harbour that is no stage is laid on the province's own coast, big enough for the ships that lie there: harbours.ts.)
  const haven = m === 'harbour' && !stageOf(m, g.regions[target]?.name ?? null, null) ? harbourFor(g, target, shipLaw(a, m, foundShare(g, a, nat)).have, turn) : null;
  const ships = SHIP_KINDS.includes(kind) ? shipPlace(g, a, m, target, nat, when, SKY.target, turn, haven) : null;
  const stage = ships?.stage ? STAGES[ships.stage.key] : null;
  // (The campaign's own strikes, their switch on.)
  if (more && ships && !opts.ships) {
    if (m === 'harbour' && !stage && !haven) return { ticket: null, why: 'These ships lie up a narrow river, where bombers have no room to attack them: your staff flies the raid.' };
    if (ships.pieces.length > STRIKE_MOST) return { ticket: null, why: m === 'harbour' ? 'More ships lie in this harbor than one raid can go for: your staff flies the raid.' : 'These ships are spread out over the whole sea guarding convoys, not one fleet to strike: your staff flies the raid.' };
  }
  let field = 0;
  const starts: AirPlace['starts'] = {};
  const att: ForceTicket[] = [], def: ForceTicket[] = [];
  const share = (pow: number, all: number): number => (all > 0 ? pow / all : 0);
  const Atot = a.Epow + a.B * C.bomberDefence, Dtot = a.Dpow;
  // Units decide, the fighters' own fight by day (air.ts assessAir, a.height): the field shows the height the card
  // weighed, by where each side starts, all of them airborne. A sweep starts a band above unwarned defenders, level with
  // half-warned ones, a band under warned ones. An escort starts with its bombers (band 1), its top cover already a
  // band above them (as it flew the whole way in), and the defenders 2W - 1 bands from the bombers by their warning. The card's
  // height is taken back out of the worths below, so the field's own bounce makes it (as measured for AIR.height.h)
  // and it is not counted twice.
  const H = a.height, sweep = !!H && a.B <= 0;
  const attBand = (sweep && H!.x > 0 ? 2 : 1) as Band;
  const defBand = (H ? (sweep ? (H.x < 0 ? 2 : 1) : Math.max(0, Math.min(2, Math.round(2 * H.W)))) : 1) as Band;
  // The field arms each group from the card's forecast (sim.ts arm), so it is armed from the card's forecast without
  // the height (the escort's, and over the bombers, plain): its own bounce from the starts above brings the card's
  // height back, as measured, and not twice.
  const hx = H ? Math.pow(H.h, H.x) : 1;
  const armed = H ? forecastAir(g, { ...a, Epow: a.Epow / hx, Dpow: a.Dpow * hx, bomberLoss: H.plain ?? a.bomberLoss }, m, target) : fc;
  let k = 0;
  a.att.forEach((x) => {
    const [rx] = rot(vec(x.f));
    const sx = clampTo(SKY.target.x + rx * 0.25, 20_000, 80_000);
    const ftr = Math.round(x.f.ftr * x.crowd), bmr = Math.round(x.bmr);
    // Fighters that cannot reach the target (or, at night, do not go) stay out of it, as they count for nothing in the forecast.
    if (x.esc > 0 && ftr > 0) {
      // (A group that carries bombers of its own starts with them: its top cover climbs from there.)
      const top = !!H && !sweep && udRole(k++) === 'top' && bmr <= 0;
      starts[x.f.id] = { x: sx, y: 1_000, band: top ? 2 : attBand, fuel: SKY.fuel.full * x.esc, wait: false };
      att.push(force(g, x.f, 'ftr', ftr, share(x.f.ftr * x.esc * x.crowd * (a.E > 0 ? a.Epow / a.E : 1), Atot), nat));
    }
    if (bmr > 0) {
      starts[x.f.id] = starts[x.f.id] ?? { x: sx, y: 1_000, band: 1, fuel: SKY.fuel.home, wait: false };
      att.push(force(g, x.f, 'bmr', bmr, share(bmr * C.bomberDefence, Atot), nat));
    }
  });
  // Where the raid comes on from, for a fleet's own cover: the bearing from the target to the raid's start.
  const raidAt = Object.values(starts), rax = raidAt.reduce((s, p) => s + p.x, 0) / Math.max(1, raidAt.length) - SKY.target.x;
  const ray = raidAt.reduce((s, p) => s + p.y, 0) / Math.max(1, raidAt.length) - SKY.target.y, rad = Math.hypot(rax, ray) || 1;
  for (const x of a.def) {
    const n = Math.round(x.f.ftr * x.w);
    if (n <= 0) continue;
    // A fleet's own fighters over it (the card's lookout case, campaign distance 0) stand in the air over the fleet as a
    // strike comes on, a little way out toward it, warned by the lookouts (the tactics panel's S1). A harbour raid and
    // land fighters are as before: Pearl Harbor in the month war comes is still caught on the ground (238(1)).
    if (kind === 'fleet' && x.f.ship !== undefined && x.d <= 0 && raidAt.length) {
      const ahead = STYLES.cap.ahead;
      starts[x.f.id] = { x: SKY.target.x + (rax / rad) * ahead, y: SKY.target.y + (ray / rad) * ahead, band: 1, fuel: SKY.fuel.home, wait: false, over: true };
      def.push(force(g, x.f, 'ftr', n, share(n * (a.D > 0 ? a.Dpow / a.D : 1), Dtot), defNat));
      continue;
    }
    // The campaign has already weighed how far each field is (cover) and whether radar warned it: on the board every
    // defending field stands within reach of the raid's path, at its true bearing, nearer the farther it really is.
    // On a stage, the island's own fighters rise from its fighter fields in turn, at their true bearing.
    const home = stage && x.f.ship === undefined && stage.places.includes(g.regions[x.f.base]?.name ?? '') ? stage.fields.filter((f) => f.kind === 'fighters') : [];
    const [rx, ry] = home.length ? ((p) => [p[0] - SKY.target.x, p[1] - SKY.target.y])(onBoard(ships!.stage!, home[field++ % home.length].at, SKY.target)) : rot(vec(x.f));
    const real = Math.hypot(rx, ry), d = SKY.fields.near + Math.min(SKY.fields.far - SKY.fields.near, real * SKY.fields.squeeze);
    const ux = real > 0 ? rx / real : 0, uy = real > 0 ? ry / real : 1;
    const [bx, by] = clampBoard(SKY.target.x + ux * d, SKY.target.y + uy * d);
    starts[x.f.id] = H ? { x: bx, y: by, band: defBand, fuel: SKY.fuel.home, wait: false } : { x: bx, y: by, band: (a.radar ? 1 : 0) as Band, fuel: SKY.fuel.home, wait: !a.radar };
    def.push(force(g, x.f, 'ftr', n, share(n * (a.D > 0 ? a.Dpow / a.D : 1), Dtot), defNat));
  }

  // (And where the few the assessment has rising come to no whole aircraft, nobody would come up either: the same answer.)
  if (m === 'superiority' && !def.length) return { ticket: null, why: 'No enemy fighter is in reach to meet yours, so there is no battle to fly: the staff flies it.' };

  // Warned defenders meet a sweep together, as the card counts every warned fighter up in time (Units decide): each
  // starts as far from the raid's way in as the farthest of them, along its own line from there. Otherwise a group
  // whose field lies between the raid and the target meets the sweep alone, the sweep spends its whole fight on it and
  // goes home before the rest come up, and the field's exchange runs seven times the card's (Kent and London).
  if (sweep && H!.W >= 0.5 && raidAt.length) {
    const ex = SKY.target.x + rax, ey = SKY.target.y + ray;
    const at = [...new Set(def.map((f) => starts[f.corps]))].filter((p) => p && !p.over);
    const far = Math.max(0, ...at.map((p) => Math.hypot(p.x - ex, p.y - ey)));
    for (const p of at) {
      const r = Math.hypot(p.x - ex, p.y - ey);
      if (r > 0 && r < far) [p.x, p.y] = clampBoard(ex + ((p.x - ex) * far) / r, ey + ((p.y - ey) * far) / r);
    }
  }
  // Two allies' groups of one name on a side (the air battle tester, 26 December 2026: British and Danish fighters over the
  // Home Fleet flew as two cards "1st Fighter Group") are told with their country, on the cards and in every dispatch.
  for (const forces of [att, def]) {
    const same = forces.filter((f) => forces.some((x) => x.name === f.name && x.nat !== f.nat));
    for (const f of same) f.name = [adjFor(f.name, g.nations[f.nat]?.adj ?? ''), f.name].filter(Boolean).join(' ');
  }
  const side = (n: string, forces: ForceTicket[], human: boolean): SideTicket => ({
    nat: n, adj: g.nations[n]?.adj ?? n, color: g.nations[n]?.color ?? '#888888', human, forces,
    general: null,
  });
  const models = Object.fromEntries([...new Set([nat, defNat, ...att.map((f) => f.nat), ...def.map((f) => f.nat)])].map((n) => [n, { ftr: fighterOf(n, designYear(g, n, 'fighters')), bmr: bomberOf(n, designYear(g, n, 'bombers')) }]));
  const seed = hashString(`airbattle:${g.seed}:${g.turn}:${kind}:${target}:${nat}:${(g.flags.airBattles ?? 0) + 1}`);
  // How the computer flies its side (styles.ts; the tactics panel's item 5, ruling 239): a computer defence's style, and
  // at stops 4 and 5 a computer raid's escort roles. Read from the game, never written to it.
  const styled = airStyles(g, { nat, forces: att }, { nat: defNat, forces: def }, { escort: a.Epow, defence: a.Dpow });
  // The raid's bombers one by one (campaign/bombers.ts): what each is called and its record, for the 3D game to paint
  // and for the battle to say which of them falls. A copy of each roster: the game is not written to.
  const bombers: Record<number, BomberSeats> = {};
  for (const f of att) {
    if (f.kind !== 'bmr') continue;
    const seats = seatsOf(g, a.att.find((x) => x.f.id === f.corps)!.f, f.men, seed);
    if (seats) bombers[f.corps] = seats;
  }
  // (Switch 'aces', aces.ts) Each fighter group's aces, from its record: read from the game, never written to it.
  const aces: Record<number, AirAce[]> = {};
  if (airRules().aces) for (const f of [...att, ...def]) {
    const fl = f.kind === 'bmr' ? undefined : g.airFleets.find((x) => x.id === f.corps);
    const A = fl ? acesOf(g, fl, f.nat) : [];
    if (A.length) aces[f.corps] = A;
  }
  // A raid on troops (release 2): the army under the raid, and the campaign's law for it (troops.ts). The card expects
  // the ground fire to bring down its share of the fighters that go down on them (forecastAir), so the field is told
  // how many of the raid's fighters lost are the ground fire's, and arms the defence with the rest.
  const marks = more && m === 'ground' ? troopPlace(g, a, m, target, nat, seed) : null;
  // (With the strafers' rule on, campaign/strafers.ts: the card's own ground fire, on the fighters it expects left after
  // the air fight that have the reach to strafe.)
  const fire = marks ? (armed.fire !== undefined ? armed.fire : Math.min(armed.ftrLoss, a.E * marks.law.fire)) : 0;
  // The army's own light guns, for the picture, where the card counted none round the target (a raid with no bombers).
  // (The picture is the guns' own ring where guns are built, else the light guns every target has, never both: the art
  // director's flak brief, 2c. So the scene stands the same guns as before the count named the standing ones apart.)
  const lightGuns = marks ? marks.pieces.reduce((t, p) => t + (p.what === 'aa' ? p.n : 0), 0) : 0;
  // (Bombers in a fight for the sky go for the airfields, and alone that is all they do: place.fields.)
  const fields = m !== 'superiority' || !att.some((f) => f.kind === 'bmr') ? undefined : att.some((f) => f.kind !== 'bmr') ? 'both' : 'alone';
  const place: AirPlace = {
    kind, mission: m, target, name: a.place, night, nat, radar: !!a.radar,
    I: C.intensity[m as 'bomb' | 'night' | 'superiority'] ?? 1,
    clash: airWar(g) && m !== 'superiority' ? AIRWAR.losses.clash : 1,
    law: { bombers: L.bombers, power: L.power, most, escort, guns: a.defence },
    fighters: C.fighters, escortShare: C.escortShare, bomberDefence: C.bomberDefence,
    gunLoss: a.gunLoss, flakGuns: { light: a.guns.light || a.standing || lightGuns, heavy: a.guns.heavy },
    worth: { att: a.E > 0 ? a.Epow / a.E / hx : 1, def: a.D > 0 ? (a.Dpow / a.D) * hx : 1 },
    forecast: { foe: armed.foeLoss, foeGuns: armed.foeGuns, ftr: armed.ftrLoss, bmr: armed.bmrLoss, through: a.B * (1 - a.bomberLoss), bomberLoss: a.bomberLoss, ...(marks ? { fire } : {}) },
    ...(fields ? { fields } : {}),
    chance: shownChance(kind, fc),
    // (What the raid card said, where it was the staff's guess at a defence out of sight: the after card's reckoning is held to that.)
    ...(Math.abs(plan.success - shownChance(kind, fc)) > 0.005 ? { told: plan.success } : {}),
    reckon: { k: AIRWAR.success.k, value: fc.worth - 300 * ((fc.rail ?? 0) + (fc.ruin ?? 0)), rail: fc.rail ?? 0, ruin: fc.ruin ?? 0 },
    bombs: bombLaw(g, a, m, target),
    starts,
    from: fromOf(att.map((f) => !!carrierOf(g, a.att.find((x) => x.f.id === f.corps)!.f))),
    saved: { att: AIR.pilots.away, def: AIR.pilots.home },
    ...(ships ? { ships } : {}),
    ...(marks ? { marks } : {}),
    // A night raid flown by the player (release 2, night.ts): the searchlights round the target, by the guns and the
    // levels of lights built there, and the moon, drawn from the battle's own seed.
    ...(more && night ? { dark: { lamps: lampsAt(lightsAt(g, target), a.guns.heavy), moon: Math.round((hashString(`moon:${seed}`) % 1000) / 10) / 100 } } : {}),
    // When it is fought, the aircraft each side's groups are, as the 3D game draws them (doctrine.ts), and their guns
    // that month (guns.ts).
    when,
    models,
    guns: Object.fromEntries(Object.entries(models).map(([n, k]) => [n, { ftr: fighterGuns(k.ftr, n, when), bmr: bomberGuns(k.bmr, n, when) }])),
    // The country round the target, turned as the board is (b384(j)).
    // Open water has no ground to lay, but it keeps its true north (the sun, the wind and a wake's heading can use it).
    // (And a strike of the campaign's own knows where on the earth its sea is, for the sun over it.)
    ...(quarry && more && !opts.ships ? seaPlace(T.x, T.y) : haven ? seaPlace(...haven.map) : {}),
    ...(haven ? { harbour: haven.place } : {}),
    ground: quarry ? seaGround(turn) : haven ? withBay(groundOf(g, target, haven.at, NEAR), haven) : groundOf(g, target, (x, y) => { const [rx, ry] = rot([(x - T.x) * AIR.kmPerUnit * 1000, -(y - T.y) * AIR.kmPerUnit * 1000]); return [SKY.target.x + rx, SKY.target.y + ry]; }),
    // The sky that day over the target (sky.ts): drawn from the battle's own seed, so the same battle has the same sky;
    // where the campaign keeps weather, under the sky its card priced (a.sky, ruling 127).
    cloud: cloudOf(T.x, T.y, when, seed, weatherOn(g) ? a.sky : undefined),
    ...styled,
    // Units decide: the escort flies the roles the card weighed its height by (air.ts udRole), every nation's alike
    // until the doctrine store lands (the design director 24 Nov 15:33Z).
    ...(H && !sweep ? { roles: Object.fromEntries([...new Set([nat, ...att.map((f) => f.nat)])].map((n) => [n, [...UD_ROLES] as Role[]])) } : {}),
    ...(Object.keys(bombers).length ? { bombers } : {}),
    ...(Object.keys(aces).length ? { aces } : {}),
  };
  const date = turnToDate(g.turn).label;
  // (City defences, the switch on: a harbour raid's title names the harbour as the news does, "The raid on the harbour of
  // the Cotentin", so the 3D game prints the title it is sent and its C++ does not change; off, as shipped. The UI
  // director, 26 Nov 2026 05:44Z, 3.)
  const harbour = harbourOf(m === 'harbour' && cityDefences(g) ? placeName(a.place) : a.place);
  const ticket: FieldTicket<AirPlace> = {
    domain: 'air', kind: 'field',
    seed,
    turn: g.turn, date,
    title: more && night ? `The night raid on ${placeName(a.place)}` : fields === 'alone' ? `The raid on ${airfieldsOf(a.place)}` : m === 'superiority' ? `The fight for the sky over ${placeName(a.place)}` : m === 'ground' ? `The raid on the troops at ${placeName(a.place)}` : m === 'harbour' ? `The raid on ${harbour}` : quarry ? `The strike on ${fleetName(quarry)}` : `The air battle over ${placeName(a.place)}`,
    place,
    att: side(nat, att, g.human === nat),
    def: side(defNat, def, g.human === defNat),
    reckoning: { A: Atot, D: Dtot, odds: fc.odds, dice: [1 - C.luck, 1 + C.luck], even: 1 },
    lines: a.lines,
    limit: SKY.limit,
  };
  return { ticket, why: null };
}

/**
 * The groups a fought raid sends, as the raid card picks them: the staff's pick and every fighter group that can go with
 * it by day, all from the nation's own airfields (the design director, b397: Bremen is flown by the RAF, not by the Home
 * Fleet's carriers). Where the staff would send only carrier groups, the bombers of the nearest airfield go in their
 * place, as the staff picks a raid's bombers. A night raid takes the staff's pick alone.
 */
export function raidGroups(g: Game, kind: RaidKind, target: number, nat: string): number[] {
  const plan = planRaid(g, kind, target, undefined, nat);
  // A strike on ships takes the carriers' own groups too: they are what carriers are for.
  const seats = plan.seats.filter((x) => (x.ship < 0 || SHIP_KINDS.includes(kind)) && !x.why);
  const land = new Set(seats.map((x) => x.id));
  let picked = plan.picked.filter((id) => land.has(id));
  if (!picked.length) {
    const lead = seats.filter((x) => x.kind !== 'ftr').sort((a, b) => a.km - b.km)[0];
    if (lead) picked = planRaid(g, kind, target, seats.filter((x) => x.kind !== 'ftr' && x.base === lead.base).map((x) => x.id), nat).picked;
  }
  if (kind === 'night') return picked;
  return [...picked, ...seats.filter((x) => x.kind === 'ftr' && !picked.includes(x.id)).map((x) => x.id)];
}

/** One raid's card twice from one reckoning: flown alone, and escorted; and what the escort is worth between them. */
export interface EscortPair {
  /** The bombers raidGroups sends, and no fighter group. */
  alone: { ids: number[]; ticket: FieldTicket<AirPlace> };
  /** The same bombers with every fighter group that can go with them by day (raidGroups). */
  escorted: { ids: number[]; ticket: FieldTicket<AirPlace> };
  /**
   * The escort's worth, as the difference between the two cards and nothing of its own: the staff's chance it adds,
   * and the bombers the card expects lost that it saves.
   */
  worth: { chance: number; bmr: number };
}

/**
 * The same day raid flown alone and escorted, both cards from one reckoning (the design director, b401 as re-ruled at
 * 08:48Z and 08:50Z on 22 November): one game, one month, one target, the same bombers, the card worked out by airTicket
 * for each, and the escort's worth as the difference between the two. Null where either cannot be flown, or where no
 * fighter can go with the bombers, so that there is no choice to show.
 */
export function escortPair(g: Game, kind: RaidKind, target: number, nat: string): EscortPair | null {
  if (kind === 'night' || kind === 'superiority') return null;
  const ids = raidGroups(g, kind, target, nat);
  const bombers = ids.filter((id) => (g.airFleets.find((f) => f.id === id)?.bmr ?? 0) > 0);
  if (!bombers.length || bombers.length === ids.length) return null;
  const alone = airTicket(g, kind, target, bombers, nat).ticket;
  const escorted = airTicket(g, kind, target, ids, nat).ticket;
  if (!alone || !escorted || !escorted.att.forces.some((f) => f.kind !== 'bmr')) return null;
  return {
    alone: { ids: bombers, ticket: alone },
    escorted: { ids, ticket: escorted },
    worth: { chance: escorted.place.chance - alone.place.chance, bmr: alone.place.forecast.bmr - escorted.place.forecast.bmr },
  };
}

/**
 * A harbour raid's place in words (the UI director, 03:43Z): where the place's name already says harbour it stands
 * alone ("The raid on Pearl Harbor"); elsewhere "the harbour of Taranto", the place with its article where the map's
 * list gives it one: "the harbour of the Highlands" (the UI director's final read, 25 November 2026, 15:42Z).
 */
export const harbourOf = (place: string): string => (/\bHarbou?r\b/.test(place) ? place : `the harbour of ${placeName(place)}`);

/** The ground of a strike at sea: open water across the board (a stage draws its own). */
const OPEN_SEA: AirGround = { land: [], rivers: [], borders: [], target: [], terrain: 'sea', inland: false, north: [0, 1] };

/**
 * Open water on a board turned by `turn` (radians, counter-clockwise, the ticket's and a stage's own): no ground to lay,
 * but its true north, the map's north turned as the board is ([0, 1] unturned; [0, -1] turned half round, as Pearl
 * Harbor's stage is), to the millionth. The ticket's strike at sea and the recorder's set pieces (tools/air-record) both
 * lay it.
 */
export const seaGround = (turn: number): AirGround => ({ ...OPEN_SEA, north: [Math.round(-Math.sin(turn) * 1e6) / 1e6 + 0, Math.round(Math.cos(turn) * 1e6) / 1e6 + 0] });

/** Where a sea lies on the earth, to a hundredth of a degree. */
function seaPlace(x: number, y: number): { lat: number; lon: number } {
  const [lat, lon] = latLonOf(x, y);
  return { lat: Math.round(lat * 100) / 100 + 0, lon: Math.round(lon * 100) / 100 + 0 };
}

/** Where a raid's groups fly from, by whether each comes off a carrier. */
function fromOf(decks: boolean[]): 'land' | 'sea' | 'both' {
  return decks.length && decks.every(Boolean) ? 'sea' : decks.some(Boolean) ? 'both' : 'land';
}

function force(g: Game, f: AirFleet, kind: 'ftr' | 'bmr', n: number, share: number, lead: string): ForceTicket {
  // Experience: the leader's level, or under Units decide the group's own, read as a level (#2 form Part 2 section 1).
  const level = unitsDecide(g) ? levelOf(fxpOf(g, f)) : f.leader ? f.leader.level : 0;
  return {
    corps: f.id, name: f.name, nat: f.nat, kind, divs: 0, men: n,
    str: 1, org: f.ready, xp: level / 3, share,
    // (An ally's group, for the words alone: its own country's, not its side's.)
    ...(f.nat !== lead && g.nations[f.nat]?.adj ? { adj: g.nations[f.nat].adj } : {}),
  };
}

/** What a fought raid hands back to the rules (launchRaid's `fought`): each campaign group's losses, and the bombs dropped. */
export function foughtAir(o: AirOutcome): FoughtAir {
  const lost: FoughtAir['lost'] = {}, flew: NonNullable<FoughtAir['flew']> = {};
  for (const gr of o.groups) {
    const row = (lost[gr.id] ??= { ftr: 0, bmr: 0, back: 0 });
    row.ftr += gr.lostFtr; row.bmr += gr.lostBmr; row.back += gr.back;
    const up = (flew[gr.id] ??= { ftr: 0, bmr: 0 });
    up.ftr += gr.flewFtr; up.bmr += gr.flewBmr;
  }
  // The bombers the battle knew by name: which of them fell, and what their gunners shot down.
  const fell: NonNullable<FoughtAir['fell']> = {}, shot: NonNullable<FoughtAir['shot']> = {};
  // And every group's gunners' kills, whether its bombers were known by name or not (ruling 227).
  const guns: NonNullable<FoughtAir['guns']> = {};
  for (const gr of o.groups) {
    if (gr.fell) fell[gr.id] = [...(fell[gr.id] ?? []), ...gr.fell];
    if (gr.shot) shot[gr.id] = [...(shot[gr.id] ?? []), ...gr.shot];
    if (gr.guns) guns[gr.id] = (guns[gr.id] ?? 0) + gr.guns;
  }
  return {
    lost, dropped: o.dropped, jettisoned: o.jettisoned, lostBefore: o.lostBefore, lostAfter: o.lostAfter, flew, chance: o.chance, ...(o.told !== undefined ? { told: o.told } : {}),
    ...(o.strafed !== undefined ? { strafed: o.strafed } : {}),
    ...(o.strafers ? { strafers: [...o.strafers], strafeFire: o.strafeFire ?? 0, ...(o.strafedBy ? { strafedBy: { ...o.strafedBy } } : {}), ...(o.strafeEnd ? { strafeEnd: { ...o.strafeEnd } } : {}) } : {}),
    ...(o.gaveUp ? { gaveUp: o.gaveUp } : {}), ...(o.sunk ? { sunk: o.sunk } : {}), ...(o.hulls ? { hulls: o.hulls } : {}), ...(o.struck !== undefined ? { struck: o.struck } : {}), ...(o.kept ? { kept: o.kept } : {}), ...(o.throws ? { throws: o.throws } : {}), ...(o.staff ? { staff: o.staff } : {}), ...(o.rolls ? { rolls: o.rolls } : {}),
    ...(Object.keys(fell).length ? { fell, shot } : {}), ...(Object.keys(guns).length ? { guns } : {}),
    ...(o.day ? { day: { aim: o.day.aim, told: [...o.day.told] } } : {}),
    ...(o.night ? { night: { aim: o.night.aim, told: [...o.night.told] } } : {}),
    ...(o.aces ? { aces: { seen: o.aces.seen.map((a) => ({ ...a })), told: [...o.aces.told] } } : {}),
  };
}

/**
 * Hands a fought raid back: the rules' own raid order (orderRaid), paid with what the battle reports (campaign/airfought.ts),
 * whether it was fought to the end or handed to the staff part way.
 */
export function airHandBack(g: Game, kind: RaidKind, target: number, ids: number[], result: FieldResult): AirReport | null {
  const out = result.extra?.air as AirOutcome | undefined;
  return orderRaid(g, kind, target, ids, out ? foughtAir(out) : undefined);
}
