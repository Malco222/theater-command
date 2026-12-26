// Luck like real battles, the campaign's side (release 2; Brian, 22 December 2026: "Yes, like real battles"; the land
// playtest's ODDS-6 to ODDS-8). The switch, the run of luck a town is stormed on, the one draw a field ticket carries,
// and what the draw makes of a beaten army's bill. The numbers and their reasons are in data/campaign/realluck.json; the
// arithmetic the field reads too is in src/battle/land/realluck.ts.
//
// The draw is keyed on the field ticket's own seed and attempt (spreadDraw), never on g.rng, so laying it moves no other
// battle's luck. It is the same draw whether he fights the battle, hands it over half way or lets the staff have it.
import { spreadDraw } from './spread';
import { REALLUCK, meetingOf, middles, pointAt } from '../battle/land/realluck';
import type { FieldTicket, Side, SpreadReckoning } from '../battle/core/types';
import type { LandPlace } from '../battle/land/field';
import type { Game } from './types';

/** True in a grand campaign with luck like real battles on (the campaign's switch, Options realluckrule), and in a battle of your own fought with it. */
export const realLuckOn = (g: Game): boolean => g.flags.open === 1 && g.flags.realLuck === 1;
/** Switches it, in any month: answers whether it is on. */
export function setRealLuck(g: Game, on: boolean): boolean {
  if (on) g.flags.realLuck = 1;
  else delete g.flags.realLuck;
  return realLuckOn(g);
}

/** The run of luck a town is stormed on (data town: the middle road between the old run and the record's). */
export const townLuck = (): [number, number] => [REALLUCK.town.dice[0], REALLUCK.town.dice[1]];

/**
 * What a field ticket carries under the switch: each army's own breaking point, the middles they were drawn about, and
 * the level the enemy's bar is shown against, which is his middle at the odds the player was shown: never the draw, nor
 * the true odds where his staff only guessed them.
 */
export function realLuckFor(t: FieldTicket<LandPlace>): SpreadReckoning {
  const k = t.reckoning, { u } = spreadDraw(t.seed, t.attempt);
  const mid = middles(k.odds, k.dice, meetingOf(t));
  return {
    W: { att: pointAt(u.att, mid.att), def: pointAt(u.def, mid.def) },
    shown: k.seen === undefined ? { ...mid } : middles(k.seen, k.dice, t.place.terrain),
    real: { mid },
  };
}

/**
 * How far each side's bill, were it beaten, stands from the usual one: its breaking point against its middle, over what
 * that comes to on average ('fought': for an army beaten on the field; else over every draw), so the bills vary as the
 * record's do and their average stays where it was.
 */
export function billSpread(seed: number, attempt: number, fought: boolean): Record<Side, number> {
  const { u } = spreadDraw(seed, attempt);
  const usual = Math.exp((REALLUCK.sigma * REALLUCK.sigma) / 2), of = (s: Side): number => pointAt(u[s], REALLUCK.middle.level) / REALLUCK.middle.level / (fought ? REALLUCK.bill.fought[s] : usual);
  return { att: of('att'), def: of('def') };
}
