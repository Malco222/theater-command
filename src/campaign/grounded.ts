// Grounded aircraft burn less (release 2; the Pacific playtest of 24 December 2026, Japan's war, notes J51 and J52).
//
// In that war the oil had five months left, the aircraft burned more than all that came in, and the one lever a player
// reaches for did nothing: "I took THE AIR WAR onto my own desk and flew no raid for a month... Air groups draw the same
// oil flying or idle." An order to rest and refit was there all along (airwar.ts), and a group under it already flew no
// raid, escorted nothing, met no raid, guarded no supply column and put nothing over a sea. It burned as if it flew,
// and it was still counted over a land battle.
//
// Where this rule reads, a resting group burns the share of its oil a ship in harbour burns of its own (grounded.json
// `burn`), and is left out of that count as well: it does nothing, and it costs a quarter. What stands a nation's
// quiet groups down, the player's one order and a computer staff's habit when its oil is short, is groundstaff.ts.
//
// This file is a leaf: the switch, the table and the two questions the month's books and the air's counts ask.
import data from '../../data/campaign/grounded.json';
import type { Game } from './types';

export const GROUNDED = data as unknown as {
  burn: number;
  staff: { left: number; back: number };
  quiet: { months: number };
  says: Record<'on' | 'off' | 'rest' | 'idle' | 'busy' | 'down' | 'near' | 'did' | 'didNone' | 'up' | 'upNone' | 'downNew' | 'downLabel' | 'downTip' | 'upLabel' | 'upTip' | 'nearLabel' | 'nearTip' | 'nearDid' | 'nearRest' | 'nearAll' | 'nearNone' | 'holds' | 'busyHolds' | 'didHeld' | 'seaLabel' | 'seaTip' | 'seaDid' | 'seaOpen' | 'seaStill' | 'seaNone' | 'rowSaidOne' | 'rowSaidMany' | 'rowOne' | 'rowMany' | 'rowTip' | 'whatBattle' | 'whatBattles' | 'whatRaid' | 'whatRaids' | 'whatSea' | 'whatSeas', string>;
};

/** The switch as set (the flag 'grounded'; Options row "Grounded aircraft burn less"). */
export const groundedSet = (g: Game): boolean => g.flags.grounded === 1;

/** Sets the switch. Switched off, the marks of the computer staffs that were standing groups down go with it; the groups themselves keep the order they have. */
export function setGrounded(g: Game, on: boolean): void {
  if (on) { g.flags.grounded = 1; return; }
  delete g.flags.grounded;
  for (const k of Object.keys(g.flags)) if (k.startsWith('grounded:')) delete g.flags[k];
}

/** True where the rule reads: the switch on, in the grand campaign. */
export const groundedOn = (g: Game): boolean => groundedSet(g) && g.flags.open === 1;

/** True for an air group that rests and refits where the rule reads: it flies nothing and is counted nowhere. */
export const standsDown = (g: Game, f: { mission: string }): boolean => f.mission === 'rest' && groundedOn(g);

// ---- The rest counts from the month after the order -------------------------------------------------------------------
// (The find of the thread that tries to break the game, 26 December 2026.) A country's oil is counted as its month
// opens, from the orders its groups stand under at that moment. So a player kept every group up through his own turn,
// with all they add over his battles, and stood them down as his last act: a quarter's bill for a month they flew, at
// 45 to 85 presses a month (the Soviet Union of December 1941: oil +31.9 a month in place of +8.5). A group he orders to
// rest is therefore marked ('grounded:new:<group>'), burns in full while the mark stands, and the mark goes when his
// next month has opened and its oil is counted. It flies nothing from the moment of the order, as before. The mark is
// the player's alone: a computer staff stands its groups down once, as its own month opens, and its books are as they were.

const kNew = (id: number): string => `grounded:new:${id}`;

/** Called before one of a nation's groups is ordered to rest: a player's group that was up is marked. */
export function restOrdered(g: Game, f: { id: number; nat: string; mission: string }): void {
  if (groundedOn(g) && f.nat === g.human && f.mission !== 'rest') g.flags[kNew(f.id)] = g.turn;
}

/** True for a group that rests since an order of this month: it flies nothing, and still burns in full. */
export const restIsNew = (g: Game, f: { id: number; mission: string }): boolean => standsDown(g, f) && g.flags[kNew(f.id)] !== undefined;

/** As the player's month opens, once its oil is counted: the groups he stood down last month burn a resting group's share from now on. */
export function restRipens(g: Game, nat: string): void {
  if (nat !== g.human || !groundedSet(g)) return;
  for (const k of Object.keys(g.flags)) if (k.startsWith('grounded:new:')) delete g.flags[k]; // (a group merged or lost since leaves no mark behind)
}

/** The share of its oil an air group burns this month: all of it, or a resting group's share where the rule reads and its rest is not of this month's order. */
export const restBurn = (g: Game, f: { id: number; mission: string }): number => (standsDown(g, f) && g.flags[kNew(f.id)] === undefined ? GROUNDED.burn : 1);

export const groundedSays = (on: boolean): string => (on ? GROUNDED.says.on : GROUNDED.says.off);
