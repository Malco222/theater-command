// Anything goes has no script (release 2; Brian, 24 December 2026 13:01Z: "In the anything goes version, make sure the
// historical parts you keep bringing up about when countries actually attack as well as the size of their armies. Don't
// apply to that. I want that game mode to be like a sandbox where it's completely different and not tied to historical
// timelines and events.").
//
// This leaf holds the switch and what the month's dated gates read in the place of their dates. It imports types and its
// numbers alone, so any file of the rules can ask it whatever order they load in. It answers yes only in a grand campaign
// played at the last stop of the history dial (Anything goes) with the switch on: at stops 1 to 4, in the scenarios, and
// with the switch off, every gate that asks it stands as it stood, and a saved war goes on to the letter.
//
//   noScript(g)   true where nothing may be read off history's calendar or history's army lists. A dated gate asks it
//                 and opens; what stands in the date's place is that gate's own affair (forces, money, a chance).
//
// The strengths every country starts with there are dealt by sandbox.ts; every number is in data/campaign/sandbox.json.

import data from '../../data/campaign/sandbox.json';
import type { Ambition } from './history';
import { Rng, hashString } from '../core/rng';
import type { Game, Region, ShipClass } from './types';

interface Rules {
  factories: { least: number; low: number; knee: number; high: number; floor: number; city: number; town: number; next: number; steps: number[]; centreFrom: number; centreFor: number };
  army: { base: number; perFactory: number; perRoot: number; armFrom: number; arm: number; fit: number; xp: number };
  men: { base: number; perDiv: number; class: number };
  money: { least: number; most: number; spread: [number, number] };
  air: { knee: number; high: number; least: number; perFactory: number; ftr: number; peace: number };
  fleet: Record<string, number>;
  navy: { high: number; own: Record<ShipClass, number> };
  idle: { base: number; perFactory: number };
  wars: { two: number; near: number; sea: number; lean: number };
  claims: { peer: number; alone: number; treaty: number; strong: number; stubborn: number; home: number; first: number; wait: number; rest: number; stale: number; content: number; calm: number; crowd: number; each: number; player: { share: number; from: number; to: number; even: number; apart: number; spare: number; year: number } };
  goods: number;
  staff: { least: number; each: number; look: number; ships: Record<string, number>; air: Record<string, number>; yards: number[]; most: { ships: number; air: number } };
  goals: { least: number; perRoot: number; seas: number; deep: number; alone: { short: { title: string; text: string; month: number }; bold: { title: string; text: string; month: number; perMore: number } } } & Record<'short' | 'long' | 'bold', { title: string; text: string; month: number }>;
  says: { on: string; off: string; other: string };
  rival: { far: number; lift: number; tired: number; says: { on: string; off: string; other: string } };
}
export const SANDBOX = data as unknown as Rules;

const K = 'noscript';
/** The last stop of the history dial, Anything goes (history.json). */
export const ANYTHING = 5;

/** The switch as it stands in this campaign, whatever stop it is played at. */
export const noscriptSet = (g: Game): boolean => g.flags[K] === 1;
/** True where no gate may be read off history's calendar: the switch on, in a grand campaign at Anything goes. */
export const noScript = (g: Game): boolean => g.flags[K] === 1 && g.flags.open === 1 && g.flags.hist === ANYTHING;

/**
 * The month a war under way left history's script: the dial turned to Anything goes in the middle of it, or this switch
 * put on in a war that stood there already. Undefined in a campaign that had none from its first day, whose strengths
 * were dealt (sandbox.ts). The thread that tries to break the game, 26 December 2026: a player who turned the dial in
 * December 1944 found his American air force at its size of 1939 a month later, 5,768 aircraft where there had been
 * 10,548, without a word, and so did every other country.
 */
export const scriptEnded = (g: Game): number | undefined => g.flags['ns:from'];
/** Notes that month as the dial or this switch is turned; `was`: whether the war had no script before. Turned away and back within one month, nothing has changed. */
export function noteScript(g: Game, was: boolean): void {
  const now = noScript(g);
  if (was === now) return;
  if (!now) { g.flags['ns:left'] = g.turn; return; }
  if (g.turn > 1 && g.flags['ns:left'] !== g.turn) g.flags['ns:from'] = g.turn;
  delete g.flags['ns:left'];
}

/**
 * A rival's demand (sandbox.json 'rival', its own switch, the flag 'rival'): where nothing is scripted, a great power in
 * the player's hands that no neighbour is a match for is sent another great power, which demands a far province or an
 * island of his (sandclaims.ts claimOnPlayer). Read nowhere else, and never with its switch off.
 */
export const rivalSet = (g: Game): boolean => g.flags.rival === 1;
export const rivalOn = (g: Game): boolean => g.flags.rival === 1 && noScript(g);
/** The player switches the rule: it is read from the next first day or the month's next look for his neighbour on. */
export function setRival(g: Game, on: boolean): boolean { if (on) g.flags.rival = 1; else delete g.flags.rival; return rivalSet(g); }

/** The month a year in the data is read against: this one, or a month past every year where nothing is scripted, so that no research is ahead of its time. */
export const bookTurn = (g: Game, turn: number): number => (noScript(g) ? 999 : turn);

const LEAD = (b: 'axis' | 'allies'): string => `ns:lead:${b}`;
/** Notes the country that heads one of the two alliances on the first day. */
export const noteLeader = (g: Game, b: 'axis' | 'allies', nat: string): void => { g.flags[LEAD(b)] = Object.keys(g.nations).indexOf(nat) + 1; };
/**
 * The country that leads an alliance: by the book Germany and Britain (diplomacy.json, 'leaders'). Where nothing is
 * scripted it is whoever headed it on the first day, and once that one has fallen or left it, its strongest member.
 */
export function leaderOf(g: Game, b: 'axis' | 'allies', book: Record<string, string>): string {
  // (And where the player has led his country out of it, release 2, ownroad.ts: a leader that has left leads no more.)
  const script = !noScript(g);
  if (script && g.flags.goodname !== 1) return book[b];
  const first = script ? book[b] : Object.keys(g.nations)[(g.flags[LEAD(b)] ?? 0) - 1], full = (id: string): boolean => { const n = g.nations[id]; return !!n?.alive && !n.dormant && (n.align === b || n.align === `${b}_cobelligerent`); };
  if (first && full(first)) return first;
  // (By the book a leader that has fallen is still the one the rules ask after: only one that left makes room.)
  if (script && !(first === g.human && g.nations[first]?.alive)) return first;
  return Object.keys(g.nations).filter(full).sort((x, y) => mapStrength(g, y) - mapStrength(g, x) || (x < y ? -1 : 1))[0] ?? first ?? book[b];
}

/** The factories a country holds on its own home ground. */
export function homeWorks(g: Game, nat: string): number {
  let n = 0;
  for (const r of g.regions) if (r.owner === nat && r.ctrl === nat && !r.overseas) n += r.fac;
  return n;
}

/** Notes how many factories a province was dealt more or fewer than the map's file gives it, so that a saved war finds them again. */
export function noteDealt(g: Game, r: Region, by: number): void {
  if (by) g.flags[`ns:fac:${r.id}`] = by;
}
/** On loading a save: the factories dealt on the first day stand on the map again (as arsenal.ts restoreWorks does for those built since). */
export function restoreDealt(g: Game): void {
  for (const k in g.flags) if (k.startsWith('ns:fac:')) { const r = g.regions[+k.slice(7)]; if (r) r.fac += g.flags[k]; }
}

/** The aircraft a country's works turn out this month, by the factories it holds, as a row of the production table: [month, fighters, bombers]. */
export function worksAircraft(g: Game, nat: string): [number, number, number] {
  const A = SANDBOX.air, all = homeWorks(g, nat) * A.perFactory * (g.nations[nat].atWar.length ? 1 : A.peace);
  return [g.turn, Math.round(all * A.ftr), Math.round(all * (1 - A.ftr))];
}

/** The share of its record's aircraft an air force was dealt on the first day, where the strengths were dealt level: 1 otherwise. */
export const airShare = (g: Game, nat: string): number => g.flags[`ns:air:${nat}`] ?? 1;

/** The most field corps a country out of every enemy's reach raises to stand at home. */
export const idleHome = (g: Game, nat: string): number => Math.round(SANDBOX.idle.base + SANDBOX.idle.perFactory * homeWorks(g, nat));

/** The army, in divisions, a country of this many factories and home provinces opens with; what a staff takes a country's strength to be from the map alone. */
export const levelArmy = (works: number, provinces: number): number => Math.round(SANDBOX.army.base + SANDBOX.army.perFactory * works + SANDBOX.army.perRoot * Math.sqrt(provinces));
/** The strength of a country as anyone can read it off the map: the factories and provinces it holds at home. */
export function mapStrength(g: Game, nat: string): number {
  let works = 0, land = 0;
  for (const r of g.regions) if (r.owner === nat && r.ctrl === nat && !r.overseas) { works += r.fac; land++; }
  return land ? levelArmy(works, land) : 0;
}
/** True where a country and the enemies the other already has come near enough to that other's strength for a march on it. */
export function matches(g: Game, nat: string, on: string): boolean {
  let own = mapStrength(g, nat);
  const his = mapStrength(g, on);
  // (However many enemies the other has, nobody a fraction of its size joins them for a province: an empire at war is no carcass.)
  if (own < SANDBOX.claims.alone * his) return false;
  for (const e of g.nations[on].atWar) if (e !== nat && g.nations[e]?.alive) own += mapStrength(g, e);
  return own >= SANDBOX.claims.peer * his;
}
/** The months a claimant must hold what it claims before the other signs it away. */
export const treatyMonths = (g: Game, nat: string, on: string): number => (mapStrength(g, on) > SANDBOX.claims.strong * mapStrength(g, nat) ? SANDBOX.claims.stubborn : SANDBOX.claims.treaty);

// ---- Claims dealt afresh ------------------------------------------------------------------------------------
// History's list of claims (history.json 'ambitions': Hungary on Transylvania, Bulgaria on the Dobruja) is the same in
// every war. With no script each country's claim is dealt from the war's seed: a neighbour, and a province of his on
// their common border (sandclaims.ts). claims.ts reads them by its own rules: the odds, the warning, the march, the treaty.

/** A draw between 0 and 1 that depends only on the war's seed and what is being decided. */
export const scriptDraw = (g: Game, ...key: (string | number)[]): number => new Rng(hashString(`${g.seed}:ns:${key.join(':')}`)).next();

/** Whose home ground a province was on the first day: null for a colony. */
export const firstHome = (r: Region): string | null => (r.overseas ? null : r.first ?? r.owner);

/** Every pair of countries with a common border at home, by the first day's map: for each country, its neighbours and their provinces on the line. */
export function borders(g: Game): Map<string, Map<string, Region[]>> {
  const out = new Map<string, Map<string, Region[]>>();
  for (const r of g.regions) {
    const a = firstHome(r);
    if (!a) continue;
    for (const j of r.nb) {
      const q = g.regions[j], b = firstHome(q);
      if (!b || b === a) continue;
      const row = out.get(a) ?? out.set(a, new Map()).get(a)!, list = row.get(b) ?? row.set(b, []).get(b)!;
      if (!list.includes(q)) list.push(q);
    }
  }
  return out;
}

/** The harbours of other countries nearest a country's own coast, by the first day's map: those within so many seas, or the first found beyond them. */
export function shoresNear(g: Game, nat: string, far = 1, most = 12): Map<string, Region[]> {
  const seen = new Set<number>(), out = new Map<string, Region[]>();
  let edge: number[] = [];
  for (const r of g.regions) if (firstHome(r) === nat) for (const z of r.seas) if (!seen.has(z)) { seen.add(z); edge.push(z); }
  for (let k = 1; k <= most && edge.length; k++) {
    if (k >= far) {
      for (const r of g.regions) { const b = firstHome(r); if (b && b !== nat && r.port && r.seas.some((z) => seen.has(z))) (out.get(b) ?? out.set(b, []).get(b)!).push(r); }
      if (out.size) return out;
    }
    const next: number[] = [];
    for (const z of edge) for (const j of g.seas[z].adj) if (!seen.has(j)) { seen.add(j); next.push(j); }
    edge = next;
  }
  return out;
}

/** Why a country wants a province, by what stands in it. */
export const wants = (g: Game, r: Region): string => (r.oil ? 'its army runs on oil, and there are wells there' : r.fac > (g.flags[`wk:fac:${r.id}`] ?? 0) ? 'there are factories there that it wants for itself'
  : r.port ? 'it wants the harbour' : r.terrain === 'mountain' ? 'its staff wants the heights for a safer frontier' : 'it says the ground was always its own');

/**
 * A claim dealt from the seed: `wakes` is the month its country begins to look for its moment. `rival` marks a great
 * power's demand on a greater one in the player's hands (rivalOn): it is no match for him country against country, and
 * goes by the troops that stand on the far ground it names. Such a claim across the sea carries `lift`, as history's do,
 * and is `shy` in a month it would not sail: 'sea' where its admirals would not risk the crossing, 'men' where they
 * would, its notice has run, and its landing force does not stand at the harbour it sails from (sandclaims.ts
 * rivalDares, kept at the month's opening).
 */
export type DealtClaim = Ambition & { wakes: number; rival?: boolean; shy?: 'sea' | 'men' };
/** The flags a country's claim is kept in: the province, whose it was, the how-manieth claim it is, the month it wakes, and for a rival's demand its way there (1 by land, 2 by sea) and, by sea, how it stood to the crossing at the month's opening (`dare`: 1 its admirals dare it, 2 they dare it and its notice has run with no landing force at its harbour, none where they dare not) and the harbour its staff gathers that force at (`quay`). */
export const claimKeys = (nat: string): Record<'at' | 'on' | 'nth' | 'wakes' | 'rival' | 'dare' | 'quay', string> => ({ at: `ns:cl:${nat}`, on: `ns:co:${nat}`, nth: `ns:ck:${nat}`, wakes: `ns:cw:${nat}`, rival: `ns:cr:${nat}`, dare: `ns:cd:${nat}`, quay: `ns:cq:${nat}` });

/** The claim a country holds this month where nothing is scripted, or undefined. sandclaims.ts deals them, on the first day and again as each is settled. */
export function dealtClaim(g: Game, nat: string): DealtClaim | undefined {
  const k = claimKeys(nat), r = g.regions[g.flags[k.at] ?? -1], on = Object.keys(g.nations)[(g.flags[k.on] ?? 0) - 1];
  if (!r || !on) return undefined;
  // (A rival's demand reads as one only with its switch on: with it off the claim is an ordinary one that no gate lets through.)
  const way = rivalOn(g) ? g.flags[k.rival] : undefined;
  return { id: `ns-${nat}-${on}-${g.flags[k.nth] ?? 0}`, nat, on, ground: [r.name], name: r.name, why: wants(g, r), wakes: g.flags[k.wakes] ?? 0, ...(way ? { rival: true } : {}), ...(way === 2 ? { lift: SANDBOX.rival.lift, ...(g.flags[k.dare] === 1 ? {} : { shy: g.flags[k.dare] === 2 ? 'men' as const : 'sea' as const }) } : {}) };
}
/**
 * (A rival's demand.) The harbour at home a great power gathers a landing's force at this month: it has warned the
 * player that it may sail for ground of his, its admirals dare the crossing from that harbour, and it is at peace.
 * sandclaims.ts rivalDares keeps the harbour month by month; the staff's plan names it a staging place and its army
 * fills it (staff.ts build, ai.ts mainCampaign), as a staff that picks its own war across the sea gathers before it declares.
 * Null with that rule's switch off.
 */
export function rivalMuster(g: Game, nat: string): Region | null {
  if (!rivalOn(g) || nat === g.human) return null;
  const c = dealtClaim(g, nat);
  if (!c || !c.rival || !c.lift || c.on !== g.human || g.flags[`amb:${c.id}`] === undefined || g.flags[`amb:go:${c.id}`] !== undefined || g.nations[nat]?.atWar.length) return null;
  const quay = g.regions[(g.flags[claimKeys(nat).quay] ?? 0) - 1];
  return quay && quay.ctrl === nat ? quay : null;
}
/**
 * True where a country may not begin a war of its own choosing with the player's, where nothing is scripted (ownwars.ts
 * and the chances of opening.ts ask; a war dealt on the first day, a neighbour's demand and a friend's call are not
 * such wars). In the campaign's first 'year' months the one neighbour's demand is all that comes for him: the owner
 * picked "in about two games of three a neighbor demands your land in the first year", warned first, and that guarding
 * the border can make it back down, so in the third game nobody comes that year. Later: not while that country's own
 * demand stands on his ground (its card says it does not march while the frontier is held), nor while any neighbour
 * presses one on him or within 'apart' months of a war for one (one neighbour at a time, claims.ts anotherOnPlayer).
 * (The playtester's Bulgaria of 24 December 2026: Romania's demand for Plovdiv in month 5, and in month 7 its own war
 * for the factories of Sofia.)
 */
export function playerSpared(g: Game, nat: string, x: string): boolean {
  if (!g.human || x !== g.human || !noScript(g)) return false;
  const P = SANDBOX.claims.player;
  if (g.turn < P.year || g.turn - (g.flags['ns:onme'] ?? -999) < P.apart) return true;
  return dealtClaims(g).some((c) => c.on === x && g.flags[`amb:go:${c.id}`] === undefined && (g.flags[`amb:${c.id}`] !== undefined || (c.nat === nat && g.flags[`amb:ask:${c.id}`] !== undefined)));
}
/** Every claim of this war where nothing is scripted. */
export const dealtClaims = (g: Game): DealtClaim[] => Object.keys(g.nations).sort().map((nat) => dealtClaim(g, nat)).filter((c): c is DealtClaim => !!c);
/** The claims that stand in this war: history's list, or the ones dealt where nothing is scripted. */
export const claimsList = (g: Game, record: Ambition[]): Ambition[] => (noScript(g) ? dealtClaims(g) : record);
