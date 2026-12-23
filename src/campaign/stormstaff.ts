// Under the storm (stormwait.ts), the computer's staffs: by the player's rules and on what they know themselves, the
// defence as their own reports have it, their own weather stations' forecast and the season's odds. How fond a country
// is of waiting is drawn for each war, so it is not the same every time. Nothing with the switch off, or for the
// player's country.

import { assess, atWar, chanceOn, corpsBase, fights, hostileUnits, limitAttackers, resolveBattle } from './game';
import { stopDef } from './history';
import { oddsAs } from './staff';
import { STORM, dropWaits, inHand, readyAfter, settleWaits, stormWaitOn, stormWithin, waitDraw, waitForStorm, waitOf, waitsOf, whyNotWait } from './stormwait';
import type { Corps, Game, Region } from './types';
import { skyAt, zoneOfRegion } from './weather';
import { skyTold } from './wxstations';

/** How fond a computer country is of waiting for a storm in this war: the share of its months in which it thinks of it. */
export const patience = (g: Game, nat: string): number => STORM.ai.least + (STORM.ai.most - STORM.ai.least) * waitDraw(g, 'patience', nat);

/** The chance this staff gives an attack, by its own reading of the defence. */
function chanceAs(g: Game, nat: string, force: Corps[], target: Region, storm?: number): number {
  if (!force.length) return 0;
  const a = assess(g, force, target, storm === undefined ? {} : { storm });
  return chanceOn(oddsAs(g, nat, a.odds, target), a.dice);
}

const capitalPressed = (g: Game, nat: string): boolean => {
  const cap = g.regions[g.nations[nat].capital];
  return !!cap && [cap.id, ...cap.nb].some((j) => hostileUnits(g, g.regions[j], nat).length > 0);
};

/** The corps of its own a staff could send at a place this month: everyone next door with a move left and in order. */
const reaching = (g: Game, nat: string, target: Region): Corps[] => target.nb.flatMap((j) => g.regions[j].units)
  .filter((c) => c.nat === nat && inHand(c, nat) && c.joint === undefined && !c.hold && c.ap > 0 && c.org >= 0.35);

/** A computer staff's month, before its other orders (turn.ts stepAI): the armies that waited for this storm go in, those that have waited too long are let go, and a new one may be told to hide. */
export function aiWaits(g: Game, nat: string): void {
  if (nat === g.human || !stormWaitOn(g)) return;
  const n = g.nations[nat], A = STORM.ai;
  settleWaits(g, nat);
  if (!n?.alive || !n.atWar.length) { dropWaits(g, waitsOf(g, nat)); return; }
  for (const to of new Set(waitsOf(g, nat).map((w) => w.to))) {
    const target = g.regions[to], mine = waitsOf(g, nat).filter((w) => w.to === to);
    // (The armies that hid go in, with whoever else stands next door.)
    const force = limitAttackers(g, reaching(g, nat, target).filter((c) => (waitOf(g, c)?.to ?? to) === to), target);
    const ready = force.some(fights) && hostileUnits(g, target, nat).length > 0, storm = skyAt(g, to) === 'closed';
    const chance = ready ? chanceAs(g, nat, force, target) : 0;
    if (storm && force.some((c) => waitOf(g, c)) && chance >= A.strike) { resolveBattle(g, force, target); if (!n.alive) return; settleWaits(g, nat); continue; }
    // (Let go: the wait has been long, the enemy is at the capital, or he has thinned out here and the ordinary attack
    // no longer needs a storm. A storm that comes too early, with the army half ready, is let pass: it waits for the next.)
    if (!ready || mine.some((w) => g.turn - w.told >= A.months) || capitalPressed(g, nat) || chance >= A.sure) dropWaits(g, mine);
  }
  // (A war played by the book has its own dates for its offensives.)
  if (stopDef(g).book || waitsOf(g, nat).length || capitalPressed(g, nat)) return;
  // (Where its own weather stations tell it that a storm comes next month it hides an army now. Without them it is a
  // gamble on the season, and how often it takes one is its own temper in this war.)
  const gambles = waitDraw(g, g.turn, 'think', nat) < patience(g, nat);
  const likely = new Map<number, { p: number; told: boolean }>();
  const storm = (reg: number): { p: number; told: boolean } => {
    const z = zoneOfRegion(g, reg);
    let x = likely.get(z);
    if (!x) likely.set(z, (x = z < 0 ? { p: 0, told: false } : { p: stormWithin(g, nat, reg), told: skyTold(g, nat, z) === 'closed' }));
    return x;
  };
  let best: { armies: Corps[][]; to: number; worth: number } | null = null;
  for (const target of g.regions) {
    if (!atWar(g, nat, target.ctrl) || !hostileUnits(g, target, nat).length) continue;
    const sky = storm(target.id);
    if (!sky.told && (!gambles || sky.p < A.storm)) continue;
    const force = limitAttackers(g, reaching(g, nat, target), target);
    if (!force.some(fights)) continue;
    const now = chanceAs(g, nat, force, target);
    if (now >= A.plain) continue; // (its ordinary attack goes in without waiting)
    // The largest armies of that force hide, each in its own province; the one in its capital never does.
    const weight = (cs: Corps[]): number => cs.reduce((s, c) => s + corpsBase(g, c), 0);
    const armies = [...new Set(force.map((c) => c.reg))].filter((r) => r !== n.capital).map((r) => force.filter((c) => c.reg === r)).filter((cs) => whyNotWait(g, nat, cs, target.id) === null).sort((a, b) => weight(b) - weight(a)).slice(0, A.at);
    if (!armies.length) continue;
    const then = chanceAs(g, nat, force, target, (readyAfter(sky.told ? 1 : 2) * armies.reduce((s, cs) => s + weight(cs), 0)) / weight(force));
    if (then < A.go || then < A.gain * now) continue;
    const worth = (target.vp * 2 + (target.cap ? 8 : 0) + 1) * then * sky.p;
    if (!best || worth > best.worth) best = { armies, to: target.id, worth };
  }
  if (best) for (const army of best.armies) waitForStorm(g, nat, army, best.to);
}
