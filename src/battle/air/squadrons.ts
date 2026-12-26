// The fighters in their air force's own tactical units (the rules helper, item 19 of Brian's list of 11 December 2026:
// "I also feel like the fighter wings are too big with 100 fighters. a realistic fighter count for how many they had
// as 100 seems like a lot"). Switch 'units' (rules.ts).
//
// The campaign keeps its fighters in air groups of up to 250 (airwar.json groups.most): a Luftflotte's fighters, a
// Fighter Command group, an air division. Off the switch, each comes into the air battle as one block, drawn as one
// swarm and named as one ("German Jagdgeschwader 1, 161 aircraft"). Real air forces never fought so: a Geschwader's
// Gruppen took off from their own airfields and met the raid one after another, each of three Staffeln of about a
// dozen. On the switch, a campaign group of more than one and a half of its air force's tactical groups comes up as
// several of them (data/battle/air-units.json): each an air group of the battle in its own right, with its own name as
// its air force wrote it ("I./JG 1", "II./JG 1"; "354th Fighter Group A" and "B"; "No. 11 Group, 2nd Wing"), its own
// airfield on the board, its own fight, nerve and fuel. The campaign's count is untouched: the parts add up to the
// group, the battle hands each part's losses back to the group it came from (outcome() sums by corps), and the raid
// card is the same card. What moves is the shape of the fight: a defence that comes up as eight Gruppen can send some at
// the escort and the rest at the bombers (sim.ts deal), and they reach the raid one after another, not all at once.
//
// Each fighter group of the battle also carries its squadrons for the 3D game (the view's extra.squad): how many models
// one squadron is at the battle's scale, and their names, so it lays a Gruppe as three Staffeln of fours, not one box of
// twenty. Shown, never counted.

import data from '../../../data/battle/air-units.json';
import type { AirUnit } from './types';

export interface Tactical { group: number; sq: number; word: string; sqWord: string }
const UNITS = data as unknown as { split: number; nations: Record<string, Tactical> };

/** How a nation's air force flew its fighters into a fight: its tactical group and its squadron, in aircraft, and their words. */
export const tacticalOf = (nat: string): Tactical => UNITS.nations[nat] ?? UNITS.nations._default;

/** How many tactical groups n fighters of a nation come up as: one, unless they are more than 'split' of them. */
export function partsOf(n: number, nat: string): number {
  const T = tacticalOf(nat);
  return n >= UNITS.split * T.group ? Math.max(2, Math.round(n / T.group)) : 1;
}

/** n shared as evenly as whole aircraft allow into k parts, the larger first. */
export function evenShares(n: number, k: number): number[] {
  const base = Math.floor(n / k), more = n - base * k;
  return Array.from({ length: k }, (_, i) => base + (i < more ? 1 : 0));
}

const ROMAN = ['I', 'II', 'III', 'IV', 'V', 'VI', 'VII', 'VIII', 'IX', 'X', 'XI', 'XII'];
const roman = (k: number): string => ROMAN[k - 1] ?? String(k);
const ordinal = (k: number): string => `${k}${k % 100 >= 11 && k % 100 <= 13 ? 'th' : k % 10 === 1 ? 'st' : k % 10 === 2 ? 'nd' : k % 10 === 3 ? 'rd' : 'th'}`;
const LETTER = 'ABCDEFGHIJKL';

/** A German Geschwader's short form ("JG 1", "ZG 26", "NJG 1"), from its name in full or short; null for any other name. */
function geschwader(name: string): string | null {
  const m = /^(?:(Jagd|Zerstörer|Nachtjagd|Schlacht)geschwader|(JG|ZG|NJG|SG)) (\d+)$/.exec(name.trim());
  if (!m) return null;
  const kind = m[1] ? { Jagd: 'JG', Zerstörer: 'ZG', Nachtjagd: 'NJG', Schlacht: 'SG' }[m[1]]! : m[2];
  return `${kind} ${m[3]}`;
}

/**
 * The k-th (from 1) of a campaign group's K tactical groups, named as its air force wrote it: a Geschwader's Gruppen
 * "I./JG 1"; an American fighter group's A and B groups (flown so when a group had the aircraft, 1944-45); a group
 * already named for its air force's tactical unit, its parts by number ("No. 1 Wing RCAF (2 of 3)"); any other the
 * group's name and the part's place in it, in its air force's word ("No. 11 Group, 2nd Wing").
 */
export function partName(parent: string, nat: string, k: number, K: number): string {
  if (K <= 1) return parent;
  const G = geschwader(parent);
  if (G) return `${roman(k)}./${G}`;
  // (An American group flew as an A and a B group, never more: a bigger one is numbered, as below.)
  if (nat === 'USA' && /(Fighter|Pursuit) Group$|\b[FP]G$/.test(parent) && K === 2) return `${parent} ${LETTER[k - 1]}`;
  if (nat === 'GER') return `${roman(k)}. Gruppe, ${parent}`;
  // (A parent already named for the air force's tactical unit, 'No. 1 Wing RCAF', 'Flygflottilj F 1': never 'a wing of a
  // wing', but its parts by number.)
  const word = tacticalOf(nat).word;
  if (parent.toLowerCase().includes(word.toLowerCase())) return `${parent} (${k} of ${K})`;
  return `${parent}, ${ordinal(k)} ${word}`;
}

/** A tactical group's name cut round its number: what stands before it, the number, what stands after; null for a name with none. */
const cutAt = (name: string): [string, string, string] | null => {
  const m = /^(.* \()(\d+)( of \d+\))$/.exec(name) ?? /^((?:the )?)([IVX]+\.)(\/.+| Gruppe, .+)$/.exec(name) ?? /^(.+, )(\d+(?:st|nd|rd|th))( .+)$/.exec(name);
  return m ? [m[1], m[2], m[3]] : null;
};

/**
 * The campaign group a formation belongs to, by the name the result card's rows have: '8. Jagddivision' of 'the
 * III. Gruppe, 8. Jagddivision', 'No. 11 Group' of 'No. 11 Group, 3rd Wing'. A Geschwader's Gruppe keeps its own.
 */
export const groupOf = (whom: string): string =>
  whom.replace(/^the /, '').replace(/ \(\d+ of \d+\)$/, '').replace(/^[IVX]+\. Gruppe, /, '').replace(/, \d+(?:st|nd|rd|th) [\p{L}]+$/u, '');

/**
 * Names in one list, the parts of one campaign group under one name: 'the Groupement de Chasse 3 (1, 2 and 7 of 7)',
 * 'II. and III./JG 1', 'No. 11 Group, 1st and 3rd Wing'. (A result card wrote the same long name out five times.)
 */
export function namesInOne(names: string[]): string {
  const and = (xs: string[]): string => (xs.length <= 1 ? xs.join('') : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);
  const rows = new Map<string, { cut: [string, string, string] | null; name: string; ks: string[] }>();
  for (const name of names) {
    const cut = cutAt(name), key = cut ? `${cut[0]}#${cut[2]}` : name, row = rows.get(key);
    if (row && cut) row.ks.push(cut[1]);
    else rows.set(key, { cut, name, ks: cut ? [cut[1]] : [] });
  }
  return and([...rows.values()].map((r) => (r.cut && r.ks.length > 1 ? `${r.cut[0]}${and(r.ks)}${r.cut[2]}` : r.name)));
}

/**
 * A tactical group's squadrons, as the 3D game lays them: as many as its aircraft make squadrons of its air force's
 * size (at least one, and never more than it has models), 'of' models in each at the battle's scale (its models at the
 * start shared evenly), and their names. A Geschwader's Gruppe numbers its Staffeln on from the Gruppe before ("1./JG 1"
 * to "3./JG 1" for I./JG 1, "4./JG 1" to "6./JG 1" for II./JG 1); any other its squadrons in order, in its air force's
 * word ("2nd Squadron").
 */
export function squadOf(name: string, nat: string, n0: number, figures0: number): { of: number; aircraft: number; names: string[] } {
  const T = tacticalOf(nat);
  const k = Math.max(1, Math.min(Math.max(1, figures0), Math.round(n0 / T.sq)));
  const gr = /^([IVX]+)\.\/((?:JG|ZG|NJG|SG) \d+)$/.exec(name);
  const first = gr ? ROMAN.indexOf(gr[1]) * 3 : 0;
  const names = Array.from({ length: k }, (_, i) => (gr ? `${first + i + 1}./${gr[2]}` : `${ordinal(i + 1)} ${T.sqWord}`));
  return { of: Math.max(1, Math.ceil(Math.max(1, figures0) / k)), aircraft: T.sq, names };
}

/**
 * The battle's fighter groups, each campaign group of more than 'split' tactical groups come up as its tactical groups
 * (largest first; the bombers, and a group small enough, as they were). Each part is a copy of its group with its own id
 * (nextId), its share of the aircraft, its own name and its own drawing ('drawn'), in the group's place in the order.
 * Where each part stands is the battle's (sim.ts spreads them); nothing here draws a throw.
 */
export function splitUnits(units: AirUnit[], drawn: (n: number) => Pick<AirUnit, 'figures0' | 'figures' | 'per' | 'w' | 'd'>, nextId: () => number): { units: AirUnit[]; parts: Map<number, AirUnit[]> } {
  const out: AirUnit[] = [];
  const parts = new Map<number, AirUnit[]>();
  for (const u of units) {
    const K = u.air === 'ftr' ? partsOf(u.n0, u.nat) : 1;
    if (K <= 1) { out.push(u); continue; }
    const ns = evenShares(u.n0, K);
    const parent = u.name, base: AirUnit = { ...u };
    const group: AirUnit[] = [];
    ns.forEach((n, i) => {
      const v: AirUnit = i === 0 ? u : { ...base, id: nextId(), contacts: [], fire: [], strag: [], kit: { ...base.kit }, job: { ...base.job } };
      Object.assign(v, drawn(n), { n, n0: n, men0: n, name: partName(parent, u.nat, i + 1, K) });
      out.push(v);
      group.push(v);
    });
    parts.set(u.corps, group);
  }
  return { units: out, parts };
}
