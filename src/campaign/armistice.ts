// The Armistice Army (release 2; the campaign playtest's find of 22 December 2026). From its birth Vichy France stood
// without a soldier at home: the armistice (game.ts capitulate) kept the French corps standing overseas and struck off
// every corps in France, those standing in the south the new government keeps among them. Any neighbour could then
// march to its capital and take the whole country without a battle. Behind its own switch (the flag 'armArmy', the act
// 'armisticearmyrule'): off, nothing here is read and every war is the war without it.
//
// On, what stands on the field decides, as it does for the Army of Africa: a French corps standing, at the fall, on
// ground the new government keeps goes over to it and holds its post. At home the terms cap it
// (data/campaign/armistice.json: so many divisions, and no tanks, motorised troops, guns or fortress crews). Nothing is
// raised from nowhere: a France beaten in the south too leaves Vichy less, or nothing. One of the corps kept at home
// stands at the new seat of government; if none does, the nearest is called to it.

import data from '../../data/campaign/armistice.json';
import type { Corps, Game, Region } from './types';

// (What a corps is moved with is handed in by game.ts, so that this file and game.ts do not import each other.)

export const ARMISTICE = data as unknown as { army: { most: number; kinds: string[]; seat: string; zone: string[] } };

/** True where the armistice keeps an army at home: the grand campaign, with the switch on. */
export const armisticeArmyOn = (g: Game): boolean => g.flags.open === 1 && g.flags.armArmy === 1;

/** Turns the rule on or off in a campaign under way. It acts only on the day of the armistice. False outside the grand campaign. */
export function setArmisticeArmy(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.armArmy = 1; else delete g.flags.armArmy;
  return true;
}

/** How many provinces off each province lies from `from`, by land; -1 where no road leads there. */
function stepsFrom(g: Game, from: number): Int16Array {
  const d = new Int16Array(g.regions.length).fill(-1);
  const q = [from];
  d[from] = 0;
  for (let i = 0; i < q.length; i++) for (const j of g.regions[q[i]].nb) if (d[j] < 0) { d[j] = d[q[i]] + 1; q.push(j); }
  return d;
}

const weight = (c: Corps): number => c.divs * c.str;

/** The ground of `nat` the new government keeps: what it still holds of the ground the terms leave it. */
const keeps = (r: Region, nat: string): boolean => r.owner === nat && r.vichy && r.ctrl === nat;

/** The province the new government sits in (game.ts capitulate seats it by the same rule), before the ground changes hands. */
function seatToBe(g: Game, nat: string): Region | undefined {
  return g.regions.find((r) => keeps(r, nat) && r.name === ARMISTICE.army.seat) ?? g.regions.find((r) => keeps(r, nat));
}

export interface ArmisticeArmy {
  /** Every corps that goes over to the new government under this rule (those overseas go over without it). */
  kept: Corps[];
  /** Those of them at home, in the provinces the terms cap: nearest the seat first. */
  home: Corps[];
}

/**
 * The corps of `nat` (France, on the day it signs the armistice) that stay under arms for the new government: those
 * standing on ground it keeps that is not a colony (the colonies' corps stay by the older rule), of the arms the
 * terms allow. At home no more than the terms' count of divisions: nearest the seat first, the stronger where two are
 * as near, whole corps only. Called before any corps is struck off or any ground changes hands.
 */
export function armisticeArmy(g: Game, nat: string): ArmisticeArmy {
  const A = ARMISTICE.army;
  const zone = new Set<number>();
  for (const nm of A.zone) { const r = g.byName[nm]; if (r) zone.add(r.id); }
  const stands = g.corps.filter((c) => c.nat === nat && !c.dead && A.kinds.includes(c.kind) && keeps(g.regions[c.reg], nat) && !g.regions[c.reg].overseas);
  const seat = seatToBe(g, nat);
  const far = seat ? stepsFrom(g, seat.id) : null;
  const off = (c: Corps): number => { const d = far ? far[c.reg] : -1; return d < 0 ? 1e6 : d; };
  const home: Corps[] = [];
  let divs = 0;
  for (const c of stands.filter((c) => zone.has(c.reg)).sort((a, b) => off(a) - off(b) || weight(b) - weight(a) || a.id - b.id)) {
    if (divs + c.divs > A.most) continue;
    divs += c.divs;
    home.push(c);
  }
  return { kept: [...home, ...stands.filter((c) => !zone.has(c.reg))], home };
}

/**
 * One corps of the army at home stands at the seat of government: if none does, the nearest that a road leads from
 * is called to it (they are in order already). `move` sets a corps down in a province (game.ts relocate). Returns the
 * corps that was called, or null where one stood there or none could come.
 */
export function guardSeat(g: Game, army: ArmisticeArmy, seat: Region, move: (c: Corps, to: Region) => void): Corps | null {
  if (army.home.some((c) => c.reg === seat.id)) return null;
  const far = stepsFrom(g, seat.id);
  const c = army.home.find((x) => far[x.reg] > 0);
  if (!c) return null;
  move(c, seat);
  return c;
}

/** The armistice's news of the army it leaves, or '' where it leaves none at home. */
export function armyNews(army: ArmisticeArmy): string {
  const n = army.home.reduce((s, c) => s + c.divs, 0);
  return n > 0 ? ` It keeps ${n} division${n === 1 ? '' : 's'} under arms at home.` : '';
}
