// Armies sail on to the next war (release 2, behind g.flags.nextwar, on by the owner's pick of 25 December 2026).
//
// The find (the Pacific thread's whole wars of 25 December 2026): in nineteen of twenty-four wars between the
// computers Germany and Italy were beaten before Japan was, and from that month to the war's end America's army in
// Europe stood where the last shot had left it: 7 to 21 corps, about a quarter of all it had, for up to twenty-eight
// months. The shipping that had fed it was given to the Pacific at once (world.ts oceanShares), but nothing in the
// staff's month moves an army that is already across an ocean on to another one. Meanwhile America fought Japan with
// one corps to a landing, and in one of those wars Japan still stood after seven years.
//
// With this on, for a computer-run country that ships its army across two oceans, once it has no enemy left on the
// far shore of one of them:
//   - the corps that stand idle there sail for the other ocean, to the harbours its own run puts an army down in:
//     one a month before the month's landings take the troopships, more on ships that are left over;
//   - they are two months at sea, as the corps sent round the Cape are (game.ts putToSea), and nothing is lost;
//   - corps inland are brought to the nearest harbour by rail first;
//   - ground the country itself holds over there keeps its last corps.
// It works both ways: with Japan beaten first, the army of the Pacific sails for Europe.
//
// Nothing in it follows the calendar, and nothing reads more than the staff's own army, its harbours and which of its
// enemies are beaten. The player's country ships what the player orders.
//
// With the switch off nothing here is read or written.

import data from '../../data/campaign/nextwar.json';
import { allied, atWar } from './game';
import { pacificFreed, pacificRuns } from './pacific';
import type { Corps, Game, Region } from './types';
import { beyondEurope, overseasOf } from './world';

export const NEXTWAR: { first: number; most: number; months: number; fit: number } =
  data as unknown as { first: number; most: number; months: number; fit: number };

/** The switch as set (the flag 'nextwar'; Options row "Armies sail on to the next war"). */
export const nextWarOn = (g: Game): boolean => g.flags.nextwar === 1;

/** Turns it on or off, in any month of a grand campaign; whether it now stands as asked. Off takes its one mark with it. */
export function setNextWar(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.nextwar = 1;
  else {
    delete g.flags.nextwar;
    for (const k of Object.keys(g.flags)) if (k.startsWith('nw:')) delete g.flags[k];
  }
  return nextWarOn(g) === on;
}

const SAYS = {
  on: 'Armies sail on to the next war: once a computer-run country such as America has beaten every enemy across one ocean, its armies there sail for the war across the other.',
  off: 'Armies sail on to the next war is switched off: a computer-run country\'s armies stay where their war ended, as before.',
  no: 'Armies sail on to the next war is a rule of the grand campaign on the whole world.',
};

/** What the Options row answers when it is pressed. */
export const nextWarHelp = (g: Game): string => (g.flags.open !== 1 ? SAYS.no : nextWarOn(g) ? SAYS.on : SAYS.off);

/**
 * Which of a staff's two oceans has no enemy left across it while the other has: 'atlantic' when the war in Europe is
 * won and Japan's is not, 'pacific' the other way round. Null while it has enemies on both, on neither, or fights
 * across one ocean only; for the player's country; and with the switch off.
 */
export function wonOcean(g: Game, nat: string): 'atlantic' | 'pacific' | null {
  if (!nextWarOn(g) || !overseasOf(g, nat)) return null;
  const east = g.nations[nat].atWar.some((e) => { const x = g.nations[e]; return !!x?.alive && x.capital >= 0 && !beyondEurope(x.capital); });
  if (pacificRuns(g, nat).length) return east ? null : 'atlantic';
  return east && pacificFreed(g, nat) > 0 ? 'pacific' : null;
}

/**
 * The corps that stand idle on the shore of the war that is won, those in a harbour first and the strongest first
 * within that. Never the last corps on ground the country itself holds there, one beside an enemy, or one that is
 * short of men.
 */
export function idleOver(g: Game, nat: string, won: 'atlantic' | 'pacific'): Corps[] {
  const field = (c: Corps): boolean => c.nat === nat && !c.dead && c.kind !== 'fort' && c.kind !== 'eng';
  const there = (r: Region): boolean => (won === 'atlantic' ? !beyondEurope(r) : beyondEurope(r) && (r.owner !== nat || !!r.overseas));
  const out: Corps[] = [];
  for (const r of g.regions) {
    if (!there(r) || !allied(g, nat, r.ctrl) || r.nb.some((j) => atWar(g, nat, g.regions[j].ctrl))) continue;
    const mine = r.units.filter(field).sort((a, b) => b.divs * b.str - a.divs * a.str || a.id - b.id);
    // (The weakest stays behind on ground of its own.)
    if (r.ctrl === nat) mine.pop();
    for (const c of mine) if (!c.town && c.joint === undefined && c.supplied && c.str >= NEXTWAR.fit * (c.full ?? 1)) out.push(c);
  }
  const quay = (c: Corps): number => (g.regions[c.reg].port ? 0 : 1);
  return out.sort((a, b) => quay(a) - quay(b) || b.divs * b.str - a.divs * a.str || a.id - b.id);
}

/**
 * The warning a player gets when an enemy's army of a war that is won boards ship for his own (the playtest of the
 * Pacific's three rules, 25 December 2026, finding C: Japan's player learnt it from one line deep in a long report,
 * while America's divisions in Asia went from 6 to 27 in three months). It says about how large the army over there
 * is, to the nearest five divisions, as the world's papers have it once a great war has ended, and when the first of
 * it can land. Words only.
 */
export function nextWarWarns(g: Game, nat: string, won: 'atlantic' | 'pacific', idle: Corps[]): string {
  const divs = Math.round(idle.reduce((s, c) => s + c.divs * c.str, 0) / 5) * 5;
  const from = won === 'atlantic' ? 'Europe' : 'the Pacific', to = won === 'atlantic' ? 'the Pacific' : 'Europe';
  const months = NEXTWAR.months === 2 ? 'two months' : `${NEXTWAR.months} months`;
  return `With the war in ${from} won, the ${g.nations[nat].adj} armies there are boarding ship for ${to}: ${divs >= 5 ? `about ${divs} divisions in all` : 'a few divisions in all'}. The first can land in ${months}, and more will follow each month as troopships come free.`;
}
