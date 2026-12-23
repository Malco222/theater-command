// Measured armour and guns (release 2; Brian, 22 November 04:03Z to 04:16Z: the named tanks have real advantages from
// their measured performance against their peers, and German tanks are far weaker at the back, so hits there pay and
// raise the chance they explode). The land vehicle modeller's sheet, cut down for the rules (data/battle/armour.json,
// tools/build-armour.mjs): for each gun and each tank, the chance a hit on each face comes through at each range, the
// share of those that put her out of the fight, and how often she burns or blows up.
//
// The fight stays the rules' blocks: a tank block's blow on a tank block (and a gun's over open sights) is weighed by
// the chance its model's gun gets through the face it strikes at that range, against the field's par for that face
// (the mean of the drawn tanks' duels with one another), on top of the field's own weight for a flank or rear blow
// (LAND.aspect). So two even tanks fight as before; a Tiger's front shrugs off a Sherman's 75, and a Panther's rear does
// not. Off unless the battle is opened with it (LandBattle.measured).

import { turnToDate } from '../../core/ticket';
import data from '../../../data/battle/armour.json';
import { DRAWN, GENERIC, modelOf } from './shells';
import type { Kind } from './rules';

type Faces = { front: number[]; side: number[]; rear: number[] };
interface ArmourData {
  ranges: number[];
  models: Record<string, { kills: number; fire?: { front: number; side: number; rear: number }; explodes?: number; heat?: string; radio?: number; sure: string }>;
  duels: Record<string, Record<string, Faces & { before?: Faces }>>;
}
export const ARMOUR = data as unknown as ArmourData;

export type ArmourFace = 'front' | 'side' | 'rear';
/** The field's word for where a blow lands, as the sheet's face. */
export const faceOfAspect = (a: 'front' | 'flank' | 'rear'): ArmourFace => (a === 'flank' ? 'side' : a);

/**
 * The tank and gun models the rules weigh by: the drawn ones of the field's nations (shells.ts DRAWN), and their par,
 * the mean chance a drawn tank's hit on another drawn tank comes through and puts her out, by face, at 500 m.
 */
const DRAWN_TANKS = ['PanzerIV:short', 'PanzerIV', 'Panther', 'Matilda', 'Sherman', 'LightTank', 'T34', 'T34-85', 'CharB1', 'M13', 'Type97', '7TP', 'MediumTank'];
export const PAR: Record<ArmourFace, number> = (() => {
  const out = { front: 0, side: 0, rear: 0 };
  for (const f of ['front', 'side', 'rear'] as ArmourFace[]) {
    let sum = 0, n = 0;
    for (const s of DRAWN_TANKS) for (const t of DRAWN_TANKS) { const c = ARMOUR.duels[s]?.[t]; if (c) { sum += c[f][1] * ARMOUR.models[s].kills; n++; } }
    out[f] = n ? sum / n : 1;
  }
  return out;
})();

/**
 * The model a block fights with in the battle's month, where it is a tank or gun block the sheet knows: the drawn one
 * (shells.ts modelOf), the German Panzer IV with her short 75 until the long gun came in (March 1942), and the Japanese
 * Type 97 with her short 57 until the new turret's 47 mm came in (April 1942, first in action on Bataan).
 */
export function vehicleOf(kind: Kind, nat: string, turn: number): string | null {
  const d = turnToDate(turn);
  let m = modelOf(kind, nat, d.year);
  // (turnToDate's months count from 0.)
  if (m === 'PanzerIV' && d.year * 12 + d.month + 1 < 1942 * 12 + 3) m = 'PanzerIV:short';
  if (m === 'Type97' && d.year * 12 + d.month + 1 >= 1942 * 12 + 4 && ARMOUR.models['Type97:47']) m = 'Type97:47';
  return m && ARMOUR.models[m] && (kind !== 'arm' || ARMOUR.duels[m]) ? m : null;
}

// ---- Each army fights with its own kit (release 2, the Battle rules card's "ownkit"; ODDS-1, ODDS-2) ----------------
//
// Brian's standing rule: outcomes come from what is on the field, never the calendar or the flag. With the row on, a
// block's model is picked by its own side's kit year (its nation's research, or the kit of a battle of your own),
// never the battle's month. Each nation keeps its own real tank line (a Panther is better than an M13); where its own
// line has not stepped by that year (France's Char B1 and Italy's M13 are their only models), it fields the drawn
// table's generic model of that year (shells.ts GENERIC: the plain light tank, the plain medium from 1942), so its
// research is not lost for want of a model of its own.

/** The line an army falls back on where its own has nothing for its kit's year: the drawn table's generic line. */
export const PEER_LINE: readonly [string, number][] = GENERIC.tank;

/** A nation's own tank line as the sheet tells its models apart: the Panzer IV's long 75 and the Type 97's 47 mm turret from 1942. */
function ownLine(nat: string): [string, number][] {
  const out: [string, number][] = [];
  for (const [m, from] of (DRAWN[nat] ?? GENERIC).tank) {
    if (m === 'PanzerIV') out.push(['PanzerIV:short', from], ['PanzerIV', Math.max(from, 1942)]);
    else if (m === 'Type97' && ARMOUR.models['Type97:47']) out.push(['Type97', from], ['Type97:47', Math.max(from, 1942)]);
    else out.push([m, from]);
  }
  return out;
}

/** The model of a line in that year, and its place in the line (0: the line's first). */
function lineAt(line: readonly [string, number][], year: number): { model: string; from: number; nth: number } {
  let nth = 0;
  for (let i = 0; i < line.length; i++) if (year >= line[i][1]) nth = i;
  return { model: line[nth][0], from: line[nth][1], nth };
}

/**
 * The tank an army's tank block fights as with kit of that year (ownkit): its own line's model of that year; or, where
 * its line has not stepped by then (still its first model) and the generic line has a newer one, the generic. The one
 * place this is chosen: every flag the same tank at the same kit would be lineAt(PEER_LINE, year).model alone.
 */
export function kitTankOf(nat: string, year: number): string {
  const own = lineAt(ownLine(nat), year), peer = lineAt(PEER_LINE, year);
  return own.nth === 0 && peer.from > own.from ? peer.model : own.model;
}

/**
 * An army's anti-tank gun by the year of its kit (release 2, LAND.atguns): the model the 3D game draws and the armour sheet
 * weighs. Germany's 7.5 cm and the Soviet Union's 76 mm from 1942; before then, and for every other army, the plain gun
 * (57 mm).
 */
const AT_GUNS: Record<string, [string, number][]> = { GER: [['Pak40', 1942]], SOV: [['ZiS3', 1942]] };
export function atGunOf(nat: string, year: number): string {
  let m = 'AntiTankGun';
  for (const [name, from] of AT_GUNS[nat] ?? []) if (year >= from) m = name;
  return m;
}

/** The model a block fights with by its own side's kit year (ownkit), where it is a tank or gun block the sheet knows. */
export function kitVehicleOf(kind: Kind, nat: string, year: number): string | null {
  const m = kind === 'arm' ? kitTankOf(nat, year) : modelOf(kind, nat, year);
  return m && ARMOUR.models[m] && (kind !== 'arm' || ARMOUR.duels[m]) ? m : null;
}

/**
 * The chance a hit from 'shooter' on that face of 'target' comes through at that range (metres), in the battle's month;
 * with 'own', the shooter's own kit year instead (ownkit): its gun has the hollow-charge round from the year its sheet
 * gives it on.
 */
export function through(shooter: string, target: string, face: ArmourFace, range: number, turn: number, own?: number): number | null {
  const row = ARMOUR.duels[shooter]?.[target];
  if (!row) return null;
  const heat = ARMOUR.models[shooter]?.heat;
  const d = turnToDate(turn);
  const before = heat && row.before && (own !== undefined ? own < Number(heat.slice(0, 4)) : d.year * 100 + d.month + 1 < Number(heat.slice(0, 4)) * 100 + Number(heat.slice(5, 7)));
  const c = (before ? row.before! : row)[face], R = ARMOUR.ranges;
  if (range <= R[0]) return c[0];
  for (let i = 1; i < R.length; i++) if (range <= R[i]) return c[i - 1] + ((c[i] - c[i - 1]) * (range - R[i - 1])) / (R[i] - R[i - 1]);
  return c[R.length - 1];
}

/**
 * What a blow on a tank weighs for the armour it strikes (1 at par): the chance the shooter's gun gets through that
 * face at that range and puts her out, over the field's par for the face, held within [lo, hi]. Null where either model
 * is unknown: the field's own weight stands.
 */
export function armourWeight(shooter: string, target: string, face: ArmourFace, range: number, turn: number, lo: number, hi: number, own?: number): number | null {
  const c = through(shooter, target, face, range, turn, own);
  if (c === null) return null;
  return Math.min(hi, Math.max(lo, (c * ARMOUR.models[shooter].kills) / PAR[face]));
}

/**
 * How a tank knocked out by a hit on that face ends (looks only, the drawn battle's own dice): she burns (her
 * fire_when_pierced by face), and of those that burn a share blow up (explodes_of_fires); else she is out of the fight.
 */
export function fateOf(target: string | null, face: ArmourFace, r1: number, r2: number): 'out' | 'burn' | 'blow' {
  const m = target ? ARMOUR.models[target] : undefined;
  const fire = m?.fire?.[face] ?? 0.5;
  if (r1 >= fire) return 'out';
  return r2 < (m?.explodes ?? 0.2) ? 'blow' : 'burn';
}
