// What the player has promised an ally, as his own staff's presses read it (release 2; the war meetings of 25 December
// 2026, pledges.ts, read by the pages of the campaign's sixth and seventh rounds).
//
// At the table he promises troops at a place, or an attack in a month. MOVE THE ARMY orders many corps at one press, and a
// press must not break his word for him: the corps he promised stay where they stand, and an attack he promised for a
// later month is left out of the press for all. What he orders himself, one corps or one row at a time, is his own call.
//
//   boundBy      the corps that stand where he promised troops, as many as he promised, and to whom
//   unmet        the places where they have not been counted yet: no corps there is joined into another before that
//   vowOf        the attack he promised on a place, and whether it is too early for it to count
//
// Nothing here is read by a rule of the war or a computer country. With the war meetings off every answer is empty.
import { fights } from './game';
import { marchOf, staffMarch } from './marches';
import { attacksOwed, meetingOn, troopsOwed, type AttackOwed, type TroopsOwed } from './pledges';
import { holdsLine } from './round';
import type { Corps, Game } from './types';

const NONE: ReadonlyMap<number, TroopsOwed> = new Map();

/** The corps, by number, that his word keeps where they are. */
export function boundBy(g: Game): ReadonlyMap<number, TroopsOwed> {
  if (!meetingOn(g) || !g.human) return NONE;
  const out = new Map<number, TroopsOwed>();
  for (const o of troopsOwed(g).values()) {
    // (Those that stand there anyway first: told to hold, at work; then the lightest, so that the strongest are free. One he has sent away himself is not counted on.)
    const here = g.regions[o.at].units.filter((c) => !c.dead && c.nat === g.human && c.kind !== 'fort' && (marchOf(g, c) < 0 || staffMarch(g, c)));
    const still = (c: Corps): number => Number(holdsLine(g, c) || !!c.job || !!c.digs);
    here.sort((a, b) => Number(fights(b)) - Number(fights(a)) || still(b) - still(a) || a.divs * a.str - b.divs * b.str || a.id - b.id);
    for (const c of here.slice(0, o.n)) out.set(c.id, o);
  }
  return out;
}

/** The places where troops of his are promised and were not counted at a month's end yet. */
export const unmet = (g: Game): ReadonlySet<number> => new Set(meetingOn(g) ? [...troopsOwed(g).values()].filter((o) => !o.met).map((o) => o.at) : []);

/** The attack he promised on a place. `early`: thrown back this month, it would not count, and he would owe it still. */
export function vowOf(g: Game, at: number): { owed: AttackOwed; early: boolean } | null {
  const owed = meetingOn(g) ? attacksOwed(g).get(at) : undefined;
  return owed ? { owed, early: g.turn < owed.from } : null;
}

/** What a reading kept within the month turns on here: hands shaken since change it. */
export const vowKey = (g: Game): string => (!meetingOn(g) ? '' : `${[...troopsOwed(g).values()].map((o) => `${o.at}.${o.n}.${o.met ? 1 : 0}`).join()}/${[...attacksOwed(g).values()].map((o) => `${o.at}.${o.from}`).join()}`);
