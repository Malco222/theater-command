// America arms as the war comes closer (release 2; built 24 December 2026 and SWITCHED OFF, for Brian to choose).
//
// The playtest of 24 December 2026, a war as America: its new formations came "by the army's own schedule", its
// factories turned to war work in June 1940 and March 1941, and Yorktown and three battleships went to the Atlantic in
// May 1941 and came back in January 1942, all by the calendar and whatever stood on the map. The game's rule is that
// events and units decide and never the calendar; history's record only sets how much. Where America's patience reads
// (roused.ts: the meter of 0 to 100 that events on the map wear down), this rule hangs the three on that meter and on
// the wars America is in:
//
//   1. THE ARMY'S CLOCK. America's dated army rows (the formations list and the dated expeditions) are read against
//      a clock in the place of the calendar: a row dated month d comes when the clock has reached d. History's order
//      and sizes stay; only the pace follows events. At peace the clock moves faster the more patience is used up and
//      never past the month of history's entry; at war a month every month, and faster while it is behind where a
//      country that long at war should stand.
//   2. INDUSTRY. The peace table's steps (world.json 'peace') come the month patience first reaches a mark.
//   3. THE FLEETS. The ships history sent to the Atlantic leave when patience has reached a mark and America is not
//      at war with Japan, and come back the month it is; if Japan strikes first they never leave.
//
// Every number and sentence is in data/campaign/armclock.json. The rule reads only where America's patience reads and
// only with its own switch on (the flag 'armclock'): for the player's America and the computer's alike, and at stops 1
// and 2 of the history dial the book stands. With the switch off nothing here is read or written. The game's files ask
// through armhooks.ts (a leaf), so no file of the month's order imports this one but diplomacy.ts, which calls
// `armMonth` once a month after America's patience has had its month.

import data from '../../data/campaign/armclock.json';
import type { Game } from './types';
import { atWar } from './game';
import { rousedAt, rousedOn } from './roused';
import { WORLD } from './world';
import { peaceStepTell } from './footing';
import { armHooks } from './armhooks';

type Row = [number, string];
interface Rules {
  nation: string;
  /** The clock's month at peace: `base` and `gain` times the share of patience used up. */
  peace: { base: number; gain: number };
  /** History's month of entry (the clock's ceiling at peace), the pace at war and the pace while catching up. */
  war: { entry: number; pace: number; catch: number };
  /** The marks of patience at which the peace table takes its second row, its third, and so on. */
  industry: { at: number[] };
  /** The mark of patience at which the ships leave, the foe whose war brings them back, and the dated rows it stands for. */
  fleet: { out: number; foe: string; rows: { out: Row[]; back: Row[]; after: Row[] } };
  says: Record<string, string>;
}
export const ARMCLOCK = data as unknown as Rules;
const A = ARMCLOCK, K = 'armclock';
const AT = `${K}:at`, READ = `${K}:was`, MW = `${K}:mw`, IND = `${K}:ind`, OUT = `${K}:out`, BACK = `${K}:back`;

/** The switch as it stands in this campaign. */
export const armclockSet = (g: Game): boolean => g.flags[K] === 1;
/** Switches the rule on or off in a campaign under way. Rows the clock held come at once by the calendar when it goes off. */
export function setArmclock(g: Game, on: boolean): boolean {
  if (on) g.flags[K] = 1;
  else { delete g.flags[K]; delete g.flags[IND]; }
  return armclockSet(g);
}
/** True where the rule reads: its switch on, and America's patience reading (the grand campaign, stops 3 to 5). */
export const armclockOn = (g: Game): boolean => g.flags[K] === 1 && rousedOn(g);

/** The army's clock, in months of history's list: the calendar's own month until the rule has had its first month. */
export const armClock = (g: Game): number => (g.flags[AT] ?? g.turn * 100) / 100;

/** One month of the clock from `at` (hundredths), America `mw` months at war (0 at peace). */
function step(g: Game, at: number, mw: number): number {
  if (mw > 0) {
    // (where a country this long at war should stand: history's month of entry and the months of war since)
    const due = (A.war.entry + mw) * 100;
    return Math.round(Math.min(at + A.war.catch * 100, Math.max(at + A.war.pace * 100, due)));
  }
  const pace = A.peace.base + A.peace.gain * Math.max(0, Math.min(100, rousedAt(g))) / 100;
  return Math.max(at, Math.min(A.war.entry * 100, Math.round(at + pace * 100)));
}

/**
 * The rule's month, after America's patience has had its own (diplomacy.ts): the clock moves, and the peace table
 * takes the steps whose marks the meter has reached. Nothing where the rule does not read.
 */
export function armMonth(g: Game): void {
  if (!armclockOn(g)) return;
  const U = g.nations[A.nation];
  if (!U || (!U.alive && !U.dormant)) return;
  // (The first month: the calendar has read the list as far as last month, and the clock starts from there.)
  const at = g.flags[AT] ?? (g.turn - 1) * 100;
  if (g.flags[READ] === undefined) g.flags[READ] = at;
  const mw = U.atWar.length ? (g.flags[MW] ?? 0) + 1 : 0;
  if (mw) g.flags[MW] = mw;
  g.flags[AT] = step(g, at, mw);
  // Industry: the table's rows by the meter's marks, never back down.
  const rows = WORLD.peace?.[A.nation];
  if (!rows) return;
  let k = g.flags[IND];
  // (where the calendar had the table when the rule began)
  if (k === undefined) { k = 0; rows.forEach((r, i) => { if (g.turn - 1 >= r[0]) k = i; }); }
  const was = k;
  // (At war the table stands where the day of war found it, and the war's own climb runs from there: world.ts.)
  while (!U.atWar.length && k < rows.length - 1 && k < A.industry.at.length && rousedAt(g) >= A.industry.at[k]) k++;
  g.flags[IND] = k;
  if (k > was && g.human === A.nation && U.alive && !U.dormant) peaceStepTell(g, A.nation, rows[was][1], rows[k][1]);
}

/**
 * For the player's list of what is still to come (the bridge's town card): null where a row's date stands; else
 * whether the row is within half a year of the clock, and in how many months it comes at the pace of war (-1 at
 * peace, where the pace is the meter's and no month can be promised).
 */
export function armArrives(g: Game, nat: string, turn: number): { soon: boolean; months: number } | null {
  if (nat !== A.nation || !armclockOn(g) || g.flags[AT] === undefined) return null;
  const at = g.flags[AT], U = g.nations[nat];
  const soon = turn * 100 > (g.flags[READ] ?? at) && turn * 100 <= at + 600;
  if (!U?.atWar.length) return { soon, months: -1 };
  let c = at, m = 0;
  for (let mw = (g.flags[MW] ?? 0) + 1; c < turn * 100 && m < 60; mw++, m++) c = step(g, c, mw);
  return { soon, months: m };
}

// 1. The army's rows.
armHooks.when = (g, nat, _i, row) => {
  if (nat !== A.nation || g.flags[AT] === undefined || !armclockOn(g)) return null;
  return g.flags[AT] < row[0] * 100 ? { hold: true } : { at: Math.min(g.turn, row[0]) };
};
armHooks.span = (g, nat) => {
  if (nat !== A.nation) return null;
  const at = g.flags[AT];
  if (at === undefined) return null;
  const read = g.flags[READ] ?? at;
  if (armclockOn(g)) { g.flags[READ] = at; return [read / 100, at / 100]; }
  // (Switched off with the clock and the calendar apart: the rows the clock held come at once, those it brought early
  // do not come twice, and from the month the two meet the calendar reads alone and nothing of the clock is kept.)
  if (read > g.turn * 100) return [g.turn, g.turn];
  delete g.flags[AT]; delete g.flags[READ]; delete g.flags[MW];
  return [read / 100, g.turn];
};
armHooks.words = (g, nat) => (nat === A.nation && g.flags[AT] !== undefined && armclockOn(g) ? A.says.schedule : null);
armHooks.card = (g, me, over) => (!armclockOn(g) ? null : over ? (me ? A.says.youOver : null) : me ? A.says.you : A.says.them);

// 2. Industry.
armHooks.peace = (g, nat, rows) => {
  const k = g.flags[IND];
  if (nat !== A.nation || k === undefined || !armclockOn(g)) return null;
  return rows[Math.min(k, rows.length - 1)][1];
};

// 3. The fleets.
const inRows = (rows: Row[], turn: number, fleet: string): boolean => rows.some((r) => r[0] === turn && r[1] === fleet);
armHooks.ships = (g, nat, turn, fleet) => {
  if (nat !== A.nation) return null;
  const R = A.fleet.rows;
  const kind = inRows(R.out, turn, fleet) ? 'out' : inRows(R.back, turn, fleet) ? 'back' : inRows(R.after, turn, fleet) ? 'after' : null;
  if (!kind) return null;
  const reads = armclockOn(g), foe = atWar(g, nat, A.fleet.foe);
  // (Rows the rule never held or moved are the calendar's: its switch off from the start, or put on after they sailed.)
  if (!reads && g.flags[OUT] === undefined) return null;
  const date = R.out[0]?.[0] ?? 0;
  let out = g.flags[OUT];
  if (reads && out === undefined && g.turn > date) {
    // (Put on after the ships' date: the calendar has sent them. Before the months of their return, war with the foe
    // brings them back; in those months the calendar finishes what it began; after them nothing is left to do.)
    const later = [...R.back, ...R.after].map((r) => r[0]);
    if (g.turn >= Math.min(...later)) { if (g.turn <= Math.max(...later)) return null; out = -1; } else out = date;
    g.flags[OUT] = out;
  } else if (reads && (out === undefined || out === 0)) {
    // (0: held past their date. -1: the foe struck first, and they never leave.)
    if (foe) out = -1;
    else if (rousedAt(g) >= A.fleet.out) out = g.turn;
    else if (g.turn >= date) out = 0;
    if (out !== undefined) g.flags[OUT] = out;
  }
  if (out !== undefined && out > 0 && g.flags[BACK] === undefined && foe && g.turn > out) g.flags[BACK] = g.turn;
  const back = g.flags[BACK];
  return kind === 'out' ? out === g.turn : kind === 'back' ? back === g.turn : back !== undefined && g.turn === back + 1;
};
