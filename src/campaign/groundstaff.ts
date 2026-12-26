// Who stands a nation's quiet air groups down, and who puts them back (release 2; grounded.ts has the rule itself).
//
// A quiet group is a land group on plain patrol that has had nothing to fly at since last month: it flew no raid and no
// reconnaissance, it did not change its field, no battle of its side's was fought on land or at sea within its reach,
// and no enemy raid struck within its fighters' reach (grounded.json 'quiet'). Where the record does not reach that
// far back, ground the enemy holds within its reach keeps a group from being quiet as well. Only what its own side
// fought and the map's own colours are asked, which every seat knows, so neither the player's order nor the row that
// reminds him of it tells him anything he could not have known.
//
// A group that has had nothing to fly at is still not quiet while its patrol covers a sea one of his sea lanes crosses
// and the enemy contests that sea (lanesea.ts seasContested: closed to his ships this month, or an enemy his side knows
// of there in strength): its aircraft are part of what keeps that sea open, and the page says that they are left up.
// (The Pacific playtest of 25 December 2026: the groups the page called quiet were what held the Luzon Strait.)
//
// The player has two orders, on the OIL page: stand down every quiet group now, and put every resting group back on
// patrol. A group stood down stays down until he says otherwise; when there has been fighting within its reach since
// last month the chief's list says so, in amber the first month it names a group and as a standing job after that,
// and a third order puts back only the groups that row names (the Pacific playtest of 25 December 2026: the row stood
// ten to twelve months of twelve, "and its only press puts all five back for the sake of two"). A computer's air staff stands its quiet groups down by itself in a
// month when its oil is short, after it has based and flown the rest, and orders every group afresh the month after.
//
// Nothing here reads unless the switch is on: every function answers "nothing" first.
import { airFleetsOf, airRange, kmTo, kmToSea } from './air';
import { inCampaign } from './aircampaigns';
import { allied, atWar } from './game';
import { GROUNDED, groundedOn, restIsNew, restOrdered, standsDown } from './grounded';
import { groupHolds, seaHold, seasContested } from './lanesea';
import { RES, stores } from './resources';
import { KEEP_REPORTS, KEEP_SEA } from './save';
import { seaWhat, seaWhere } from './sea-words';
import type { AirFleet, Game } from './types';

const S = GROUNDED.says;
const num = (x: number): string => (Math.round(x * 10) / 10).toLocaleString('en-US');
const fill = (t: string, v: Record<string, string | number>): string => t.replace(/\{(\w+)\}/g, (_, k: string) => String(v[k] ?? ''));
const up = (t: string): string => t.charAt(0).toUpperCase() + t.slice(1);
const WORDS = ['no', 'one', 'two', 'three', 'four', 'five', 'six', 'seven', 'eight', 'nine', 'ten', 'eleven', 'twelve'];
const count = (n: number): string => WORDS[n] ?? String(n);
const groupsSaid = (n: number): string => `${count(n)} air group${n === 1 ? '' : 's'}`;
/** "A, B and C", and past four of them "A, B, C and 5 more". */
function named(fs: AirFleet[]): string {
  const names = fs.map((f) => f.name);
  const told = names.length > 4 ? [...names.slice(0, 3), `${names.length - 3} more`] : names;
  return told.length < 2 ? told.join('') : `${told.slice(0, -1).join(', ')} and ${told[told.length - 1]}`;
}
const aircraft = (fs: AirFleet[]): number => fs.reduce((n, f) => n + f.ftr + f.bmr, 0);
const listed = (xs: string[]): string => (xs.length < 2 ? xs.join('') : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);

/** The ground where the war is for a nation: every province an enemy of its holds, and every province beside one. */
export function hotGround(g: Game, nat: string): number[] {
  const foe = new Uint8Array(g.regions.length), at = new Map<string, boolean>();
  const war = (x: string): boolean => { let v = at.get(x); if (v === undefined) { v = !!x && x !== nat && atWar(g, x, nat); at.set(x, v); } return v; };
  for (const r of g.regions) if (war(r.ctrl)) foe[r.id] = 1;
  const out: number[] = [];
  for (const r of g.regions) if (foe[r.id] || r.nb.some((j) => foe[j])) out.push(r.id);
  return out;
}

/** How far a group reaches with what it flies. */
const reachOf = (g: Game, f: AirFleet): number => { const R = airRange(f, g); return Math.max(f.ftr > 0 ? R.ftr : 0, f.bmr > 0 ? R.bmr : 0); };

/** True where ground the enemy holds, or ground beside it, lies in a group's reach. `hot`: hotGround for its nation, looked up once for all of them. */
export function enemyInReach(g: Game, f: AirFleet, hot: number[] = hotGround(g, f.nat)): boolean {
  const R = reachOf(g, f);
  return hot.some((id) => kmTo(g, f, id) <= R);
}

/** A land group with aircraft that an order of this file may touch: no carrier's wing, none on its way to another field, none flying in an air campaign. */
const landGroup = (g: Game, f: AirFleet): boolean => f.ship === undefined && f.way === undefined && f.ftr + f.bmr > 0 && !!g.regions[f.base] && !inCampaign(g, f);
/** On plain patrol: no raid, no escort, no ground support, no sea patrol. */
const plainPatrol = (f: AirFleet): boolean => f.mission === 'support' && !f.close && f.escorts === undefined;

/** What a nation's side has had to fly at since last month, looked up once for all its groups. */
export interface Lately {
  /** The first month of the record that is read: last month. */
  from: number;
  /** Where its side fought on land, each place once, the latest first. */
  battles: number[];
  /** The seas its side fought in. */
  seas: number[];
  /** The places of its side an enemy raided. */
  raids: number[];
  /** Ground where the war is (hotGround), where the record does not reach back to `from`; null where it does. */
  hot: number[] | null;
}

/**
 * The record a quiet group is judged on. Only as many reports are read as a saved game keeps (save.ts), so a war
 * played on from a save judges as the same war played through; and where those do not reach back to last month, where
 * the campaign is younger than that, or where one of the nation's wars began since, the map is asked as well (`hot`).
 */
export function lately(g: Game, nat: string): Lately {
  const from = g.turn - (GROUNDED.quiet.months - 1);
  const side = new Map<string, boolean>(), foes = new Map<string, boolean>();
  const mine = (x: string): boolean => { let v = side.get(x); if (v === undefined) { v = x === nat || (!!g.nations[x] && allied(g, x, nat)); side.set(x, v); } return v; };
  const foe = (x: string): boolean => { let v = foes.get(x); if (v === undefined) { v = !!x && x !== nat && !!g.nations[x] && atWar(g, x, nat); foes.set(x, v); } return v; };
  const ours = (a: string, d: string): boolean => (mine(a) && foe(d)) || (mine(d) && foe(a));
  const kept = <T>(xs: T[] | undefined, keep: number): T[] => (!xs ? [] : xs.length > keep ? xs.slice(-keep) : xs);
  const B = kept(g.reports, KEEP_REPORTS), A = kept(g.airReports, KEEP_SEA), W = kept(g.seaReports, KEEP_SEA);
  const reaches = (xs: { turn: number }[], keep: number): boolean => xs.length < keep || xs[0].turn < from;
  const young = (g.nations[nat]?.atWar ?? []).some((e) => Math.max(g.flags[`war:${nat}:${e}`] ?? 0, g.flags[`war:${e}:${nat}`] ?? 0) >= from);
  const whole = g.turn > GROUNDED.quiet.months && !young && reaches(B, KEEP_REPORTS) && reaches(A, KEEP_SEA) && reaches(W, KEEP_SEA);
  const once = (ids: number[]): number[] => [...new Set(ids.reverse())];
  return {
    from,
    battles: once(B.filter((r) => r.turn >= from && !!g.regions[r.region] && ours(r.attNat, r.defNat)).map((r) => r.region)),
    seas: once(W.filter((r) => r.turn >= from && !!g.seas[r.zone] && ours(r.attNat, r.defNat)).map((r) => r.zone)),
    raids: once(A.filter((r) => r.turn >= from && r.region >= 0 && !!g.regions[r.region] && foe(r.attNat) && mine(r.defNat)).map((r) => r.region)),
    hot: whole ? null : hotGround(g, nat),
  };
}

/** The fighting within a group's reach since last month that it could have flown over: battles on land and at sea within the reach of what it flies, raids within its fighters'. */
export function foughtInReach(g: Game, f: AirFleet, L: Lately): { battles: number[]; seas: number[]; raids: number[] } {
  const R = airRange(f, g), far = Math.max(f.ftr > 0 ? R.ftr : 0, f.bmr > 0 ? R.bmr : 0);
  return {
    battles: L.battles.filter((id) => kmTo(g, f, id) <= far),
    seas: L.seas.filter((z) => kmToSea(g, f, z) <= far),
    raids: f.ftr > 0 ? L.raids.filter((id) => kmTo(g, f, id) <= R.ftr) : [],
  };
}
const any = (x: { battles: number[]; seas: number[]; raids: number[] }): boolean => x.battles.length + x.seas.length + x.raids.length > 0;

/** True for a group that has had nothing to fly at since last month (the file's head has the whole of it, but for the sea it may cover). */
function calm(g: Game, f: AirFleet, L: Lately): boolean {
  if (!landGroup(g, f) || !plainPatrol(f)) return false;
  if ((f.flew ?? -1) >= L.from || (f.scouted ?? -1) >= L.from || f.moved >= L.from) return false;
  if (any(foughtInReach(g, f, L))) return false;
  return L.hot === null || !enemyInReach(g, f, L.hot);
}

/** A nation's groups with nothing to fly at, parted: the quiet ones, and those whose patrol covers a contested sea of its lanes (`seas`: those seas, each once). */
function parted(g: Game, nat: string, L?: Lately): { quiet: AirFleet[]; held: AirFleet[]; seas: number[] } {
  const n = g.nations[nat];
  if (!groundedOn(g) || !n?.alive || !n.atWar.length) return { quiet: [], held: [], seas: [] };
  const rec = L ?? lately(g, nat), all = airFleetsOf(g, nat).filter((f) => calm(g, f, rec));
  const out = { quiet: [] as AirFleet[], held: [] as AirFleet[], seas: [] as number[] };
  if (!all.length) return out;
  const seas = seasContested(g, nat);
  for (const f of all) {
    const over = seas.filter((z) => groupHolds(g, f, z) > 0);
    if (!over.length) { out.quiet.push(f); continue; }
    out.held.push(f);
    for (const z of over) if (!out.seas.includes(z)) out.seas.push(z);
  }
  return out;
}

/** A nation's quiet groups. None where the rule does not read, or at peace. */
export const quietGroups = (g: Game, nat: string, L?: Lately): AirFleet[] => parted(g, nat, L).quiet;

/** A nation's groups that have had nothing to fly at and are left up all the same: their patrol covers a sea of its lanes that the enemy contests. */
export const laneKeepers = (g: Game, nat: string, L?: Lately): { groups: AirFleet[]; seas: number[] } => { const p = parted(g, nat, L); return { groups: p.held, seas: p.seas }; };

/** His resting land groups that would put aircraft over this sea on patrol, the most first, and what they would add together in the closing rule's weight. */
export function restingOver(g: Game, nat: string, z: number): { groups: AirFleet[]; adds: number } {
  const all = restingGroups(g, nat).map((f) => ({ f, w: groupHolds(g, f, z) })).filter((x) => x.w > 0).sort((a, b) => b.w - a.w || a.f.id - b.f.id);
  return { groups: all.map((x) => x.f), adds: all.reduce((n, x) => n + x.w, 0) };
}

/** A nation's land groups that rest and refit. None where the rule does not read. */
export const restingGroups = (g: Game, nat: string): AirFleet[] => (groundedOn(g) ? airFleetsOf(g, nat).filter((f) => f.ship === undefined && f.ftr + f.bmr > 0 && standsDown(g, f)) : []);

/** What these groups burn a month on patrol, and what standing down saves of it, as the month's books count them. */
export function burnOf(g: Game, nat: string, fs: AirFleet[]): { full: number; saved: number } {
  const k = g.nations[nat]?.atWar.length ? 1 : RES.oil.need.peace, full = aircraft(fs) * RES.oil.need.air * k;
  return { full, saved: full * (1 - GROUNDED.burn) };
}

/** The player's first order: every quiet group rests and refits from now on. The groups it stood down, and what he is told. */
export function standDownQuiet(g: Game, nat: string): { groups: AirFleet[]; note: string } {
  const P = parted(g, nat), groups = P.quiet;
  for (const f of groups) { restOrdered(g, f); f.mission = 'rest'; f.target = -1; }
  // (Nothing to stand down, and some are left up for the sea they cover: said, where "every group has flown" would not be true.)
  if (!groups.length) return { groups, note: P.held.length ? fill(S.didHeld, { seas: listed(P.seas.map((z) => seaWhat(g.seas[z].name))) }) : S.didNone };
  const one = groups.length === 1;
  return {
    groups,
    note: fill(S.did, {
      groups: up(groupsSaid(groups.length)), stand: one ? 'stands' : 'stand', names: named(groups), They: one ? 'It' : 'They', burn: one ? 'burns' : 'burn',
      gain: num(burnOf(g, nat, groups).saved), fly: one ? 'flies' : 'fly', theyAre: one ? 'it is' : 'they are',
    }),
  };
}

/** The player's second order: every resting land group goes back on patrol. */
export function backOnPatrol(g: Game, nat: string): { groups: AirFleet[]; note: string } {
  const groups = restingGroups(g, nat);
  for (const f of groups) { f.mission = 'support'; f.target = -1; }
  if (!groups.length) return { groups, note: S.upNone };
  return { groups, note: fill(S.up, { groups: up(groupsSaid(groups.length)), are: groups.length === 1 ? 'is' : 'are' }) };
}

/**
 * The player's third order: only the resting groups that had fighting within their reach since last month go back on
 * patrol, and the others stay down (the Pacific playtest of 25 December 2026: "Give it one that puts back the groups
 * it names").
 */
export function backNearFight(g: Game, nat: string): { groups: AirFleet[]; note: string } {
  const groups = restingMissed(g, nat).map((x) => x.f);
  for (const f of groups) { f.mission = 'support'; f.target = -1; }
  if (!groups.length) return { groups, note: S.nearNone };
  const left = restingGroups(g, nat).length;
  return {
    groups,
    note: fill(S.nearDid, {
      groups: up(groupsSaid(groups.length)), are: groups.length === 1 ? 'is' : 'are', names: named(groups),
      rest: left ? fill(S.nearRest, { groups: up(groupsSaid(left)), stand: left === 1 ? 'stands' : 'stand' }) : S.nearAll,
    }),
  };
}

/**
 * The player's fourth order, from the row of a lane that a closed sea stops (runningdry.ts): only the resting groups
 * whose patrol covers that sea go back on patrol, and he is told how the sea then stands.
 */
export function backOverSea(g: Game, nat: string, z: number): { groups: AirFleet[]; note: string } {
  const sea = g.seas[z];
  const groups = sea ? restingOver(g, nat, z).groups : [];
  if (!sea || !groups.length) return { groups: [], note: S.seaNone };
  for (const f of groups) { f.mission = 'support'; f.target = -1; }
  const left = restingGroups(g, nat).length, one = groups.length === 1;
  return {
    groups,
    note: fill(S.seaDid, {
      groups: up(groupsSaid(groups.length)), are: one ? 'is' : 'are', sea: seaWhat(sea.name), names: named(groups),
      now: seaHold(g, z, nat).shut ? S.seaStill : S.seaOpen,
      rest: left ? ` ${fill(S.nearRest, { groups: up(groupsSaid(left)), stand: left === 1 ? 'stands' : 'stand' })}` : '',
    }),
  };
}

/** His resting groups that had fighting within their reach since last month, with what each missed. The map is not asked here: only what was fought. */
export function restingMissed(g: Game, nat: string, L?: Lately): { f: AirFleet; battles: number[]; seas: number[]; raids: number[] }[] {
  const down = restingGroups(g, nat);
  if (!down.length || !g.nations[nat]?.atWar.length) return [];
  const rec = L ?? lately(g, nat);
  return down.map((f) => ({ f, ...foughtInReach(g, f, rec) })).filter(any);
}

/**
 * What the OIL page says of the aircraft where the rule reads, in the place of "resting them saves nothing"
 * (runningdry.ts): the groups that stand down and what they burn, then the quiet groups and what standing them down
 * would save, or that every group on patrol has had something to fly at. `air`: what the groups that fly burn a month,
 * from the month's books. `order`: which of the two orders the page offers beside the line. `near`: the resting groups
 * with fighting in their reach, where the page offers the third order for them alone.
 */
export function groundHelps(g: Game, nat: string, air: number): { text: string; gain: number; order: 'down' | 'up'; near?: string }[] {
  if (!groundedOn(g)) return [];
  const out: { text: string; gain: number; order: 'down' | 'up'; near?: string }[] = [];
  const L = lately(g, nat), down = restingGroups(g, nat);
  if (down.length) {
    // (The groups stood down by an order of this month burn in full until the next has opened, grounded.ts: said apart.)
    const fresh = down.filter((f) => restIsNew(g, f)), old = down.filter((f) => !restIsNew(g, f));
    const near = restingMissed(g, nat, L).map((x) => x.f);
    const said = (fs: AirFleet[], words: string): string => {
      const b = burnOf(g, nat, fs), one = fs.length === 1;
      return fill(words, { groups: up(groupsSaid(fs.length)), planes: Math.round(aircraft(fs)).toLocaleString('en-US'), stand: one ? 'stands' : 'stand', burn: one ? 'burns' : 'burn', now: num(b.full - b.saved), full: num(b.full) });
    };
    out.push({
      text: [old.length ? said(old, S.down) : '', fresh.length ? said(fresh, S.downNew) : ''].filter(Boolean).join(' ')
        + (near.length ? fill(S.near, { names: named(near) }) : ''),
      gain: 0, order: 'up',
      // (some of them, not all: where every resting group missed a fight, ALL BACK ON PATROL is that order)
      ...(near.length && near.length < down.length ? { near: named(near) } : {}),
    });
  }
  const P = parted(g, nat, L), still = P.quiet;
  // (The groups left up for the sea they cover: said beside the quiet ones, or in the place of "every group has flown".)
  const kOne = P.held.length === 1, seasSaid = listed(P.seas.map((z) => seaWhat(g.seas[z].name)));
  const kept = (text: string, more: boolean): string => fill(text, {
    groups: more ? `${up(count(P.held.length))} more` : up(groupsSaid(P.held.length)), have: kOne ? 'has' : 'have', their: kOne ? 'its' : 'their', they: kOne ? 'it' : 'they', are: kOne ? 'is' : 'are',
    seas: seasSaid, air: num(air),
  });
  if (still.length) {
    const b = burnOf(g, nat, still), one = still.length === 1;
    out.push({
      text: fill(S.idle, { air: num(air), groups: up(groupsSaid(still.length)), planes: Math.round(aircraft(still)).toLocaleString('en-US'), have: one ? 'has' : 'have', their: one ? 'its' : 'their', they: one ? 'it' : 'they', gain: num(b.saved), them: one ? 'it' : 'them' })
        + (P.held.length ? kept(S.holds, true) : ''),
      gain: b.saved, order: 'down',
    });
  } else if (P.held.length && air >= 0.05) out.push({ text: kept(S.busyHolds, false), gain: 0, order: 'down' });
  else if (!down.length && air >= 0.05) out.push({ text: fill(S.busy, { air: num(air) }), gain: 0, order: 'down' });
  return out;
}

/** "a battle at Changsha", "3 raids (the last on Palembang)", "a sea fight in the East China Sea": what was missed, each kind once, the latest place named. */
function missedSaid(g: Game, x: { battles: number[]; seas: number[]; raids: number[] }): string {
  const parts: string[] = [];
  const say = (ids: number[], one: string, many: string, name: (id: number) => string): void => {
    if (ids.length) parts.push(fill(ids.length === 1 ? one : many, { n: ids.length, place: name(ids[0]) }));
  };
  say(x.battles, S.whatBattle, S.whatBattles, (id) => g.regions[id].name);
  say(x.raids, S.whatRaid, S.whatRaids, (id) => g.regions[id].name);
  say(x.seas, S.whatSea, S.whatSeas, (z) => seaWhere(g.seas[z].name));
  return parts.length < 2 ? parts.join('') : `${parts.slice(0, -1).join(', ')} and ${parts[parts.length - 1]}`;
}

/**
 * The chief's row while a group he stood down had fighting within its reach since last month; a press opens OIL. Null
 * otherwise. Amber in the first month it names a group: `stood` is the bridge's count of the months running each
 * group has been named as his month opened (left out, every group is new). Where he has seen them all named before
 * and left them down, it is a standing job like the list's others (`cls`, `n`, `said`), which the list lets sink to
 * its foot in time. (The Pacific playtest of 25 December 2026: "The amber row nags.")
 */
export function groundRow(g: Game, nat: string, stood?: (id: number) => number): { k: string; t: string; tip: string; tone?: number; cls?: string; n?: number; said?: string } | null {
  const near = restingMissed(g, nat);
  if (!near.length) return null;
  const one = near.length === 1, uniq = (xs: number[]): number[] => [...new Set(xs)];
  const all = { battles: uniq(near.flatMap((x) => x.battles)), seas: uniq(near.flatMap((x) => x.seas)), raids: uniq(near.flatMap((x) => x.raids)) };
  const fresh = !stood || near.some((x) => stood(x.f.id) <= 1), some = near.length < restingGroups(g, nat).length;
  return {
    k: 'page:oil', t: one ? S.rowOne : fill(S.rowMany, { n: near.length }),
    ...(fresh ? { tone: 1 } : { cls: 'ground', n: near.length, said: one ? S.rowSaidOne : fill(S.rowSaidMany, { n: near.length }) }),
    tip: fill(S.rowTip, {
      names: named(near.map((x) => x.f)), stand: one ? 'stands' : 'stand', their: one ? 'its' : 'their', what: missedSaid(g, all), theyFly: one ? 'it flies' : 'they fly', meet: one ? 'meets' : 'meet', them: one ? 'it' : 'them',
      press: some ? `${S.nearLabel}, which leaves the others down, or ${S.upLabel}` : S.upLabel, known: fresh ? '' : ` You have left ${one ? 'it' : 'them'} down before.`,
    }),
  };
}

/**
 * A computer's air staff in a month when its oil is short (grounded.json `staff`): after it has based its groups and
 * flown its raids, the quiet ones stand down. Its staff orders every group afresh as its next month opens (air.ts
 * airAI), so a group stands down only for as long as the oil is short and it has had nothing to fly at; a group with a
 * raid to meet or a battle in its reach since last month is not quiet, and stays up. Never the player's.
 */
export function staffGrounds(g: Game, nat: string): AirFleet[] {
  if (!groundedOn(g) || nat === g.human) return [];
  const n = g.nations[nat], key = `grounded:staff:${nat}`;
  const v = n?.alive && n.atWar.length ? stores(g, nat) : null;
  if (!v) { delete g.flags[key]; return []; }
  const b = v.oil, left = Number.isFinite(b.months) ? b.months : Infinity;
  const short = b.met < 0.995 || left <= GROUNDED.staff.left || (g.flags[key] === 1 && left <= GROUNDED.staff.back);
  if (!short) { delete g.flags[key]; return []; }
  g.flags[key] = 1;
  const out = quietGroups(g, nat);
  for (const f of out) { f.mission = 'rest'; f.target = -1; }
  return out;
}
