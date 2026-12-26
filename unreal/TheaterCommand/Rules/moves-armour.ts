// MOVE THE ARMY, "Tanks without new men" (the late wars' playtest of 26 December 2026). A Soviet Union played by its list
// stood still from December 1941 to 1948: the reserve was spent, 596,000 lay in the treasury, 270 of its 308 divisions
// were infantry, and nothing on any page said what money can still do for such an army. The same war with one corps a
// month sent to retrain as tanks took Berlin in September 1945. Retraining is an old order (unitcards.ts) that stands on
// each corps's own card; here the page names the corps that could begin it today, and the list's line on the spent
// reserve says that they are there. A computer great power does the same with an army on foot (staffretools.ts).
//
// (The third round of the same playtest: from April 1944 to January 1946 the offer stood behind one sentence near the end
// of one hover, the list named a battleship for the money, and the player who followed it won 14 and 10 provinces, against
// 32 and 41 with the infantry turned into tanks.) So the offer is one press now, armourSet: up to three corps that stand
// far from any enemy, as many as the treasury pays for. It stands on THE RESERVE OF MEN and MOVE THE ARMY, on the Tanks
// card of BUILD, and in the title of the list's row on the spent reserve.

import { BUDGET } from '../../../src/campaign/economy';
import { placeName } from '../../../src/campaign/game';
import { shortOfOil } from '../../../src/campaign/resources';
import { inWords } from '../../../src/campaign/rifles';
import { STAFF_RETOOLS, enemyWithin, strikingArmShort } from '../../../src/campaign/staffretools';
import type { Corps, Game } from '../../../src/campaign/types';
import { turnToDate } from '../../../src/core/ticket';
import { retrainOn, retrainTerms, whyNoRetrain } from '../../../src/campaign/unitcards';
import { NOT_UP, listed, type RoomPage } from './page-words';

/** The corps the page names at a time, the most one press sends, and the corps on foot to every tank and motorized one from which the offer stands (a staff's own measure is 5). */
const ROWS = 3, SET = 3, PER = 2;
const money = (pp: number): string => Math.round(pp * BUDGET.scale).toLocaleString('en-US');
const months = (n: number): string => (n === 1 ? 'one month' : `${inWords(n)} months`);

export interface ArmourPick { c: Corps; price: number; months: number; /** No enemy stands within the two provinces round it: it can go without opening a gap behind the front. */ far: boolean }
/**
 * His infantry that could begin to retrain as tanks this month, while his army is mostly on foot: those far from any enemy first, the most seasoned of them first. `spent`: whether his reserve has no men for a new corps.
 */
export function armourPicks(s: Game, spent: boolean): ArmourPick[] {
  const me = s.human;
  if (!spent || !me || !s.nations[me]?.alive || !retrainOn(s) || strikingArmShort(s, me, PER) < 1) return [];
  const out: ArmourPick[] = [];
  for (const c of s.corps) {
    if (c.dead || c.nat !== me || c.kind !== 'inf' || c.hold || whyNoRetrain(s, c, 'arm') !== null) continue;
    const t = retrainTerms(s, c, 'arm');
    if (t) out.push({ c, price: t.price, months: t.months, far: !enemyWithin(s, me, c.reg, STAFF_RETOOLS.retrain.far) });
  }
  return out.sort((a, b) => Number(b.far) - Number(a.far) || b.c.xp - a.c.xp || a.c.divs - b.c.divs || a.c.id - b.c.id);
}

/** The corps one press would send: up to three of those far from any enemy, no more than his army is short of, for the money that is free (`purse`) less what a staff keeps in hand. None while his oil runs short: a tank without fuel is worth less than the men on foot. */
export function armourSet(s: Game, spent: boolean, purse: number, all = armourPicks(s, spent)): ArmourPick[] {
  const out: ArmourPick[] = [], most = all.length && s.human && !shortOfOil(s, s.human) ? Math.min(SET, strikingArmShort(s, s.human, PER)) : 0;
  let left = purse - STAFF_RETOOLS.retrain.keep;
  for (const x of all) if (x.far && out.length < most && x.price <= left + 1e-9) { out.push(x); left -= x.price; }
  return out;
}
/** What they cost together, how long the longest takes, and the order that sends them all. */
export const setPrice = (set: ArmourPick[]): number => set.reduce((n, x) => n + x.price, 0);
export const setMonths = (set: ArmourPick[]): number => Math.max(...set.map((x) => x.months));
export const setAct = (set: ArmourPick[]): string => `retrain:${set.map((x) => x.c.id).join('+')}:arm`;
const corpsWords = (n: number): string => (n === 1 ? 'one infantry corps' : `${inWords(n)} infantry corps`);

/** For the list's row on a spent reserve: what money can still do for the army; '' where no corps could begin. */
export function armourWords(s: Game, set: ArmourPick[] = []): string {
  if (set.length) return ` Money can still turn infantry into tanks, which takes no new men: ${corpsWords(set.length)} far from the front could begin this month, for ${money(setPrice(set))}.`;
  const all = armourPicks(s, true);
  if (!all.length) return '';
  return ` Money can still turn infantry into tanks, which takes no men: ${all.length === 1 ? 'one corps' : `${inWords(all.length)} corps`} could begin this month, from ${money(Math.min(...all.map((x) => x.price)))} (MOVE THE ARMY).`;
}

/** The section of the page. `purse`: the money that is free. */
export function armourHalf(s: Game, up: boolean, spent: boolean, purse = 0): RoomPage['sections'] {
  const all = up ? armourPicks(s, spent) : [], set = armourSet(s, spent, purse, all);
  // (Those sent this month: they can still be called back, together as they went.)
  const gone = up && retrainOn(s) ? s.corps.filter((c) => !c.dead && c.nat === s.human && c.retrain?.to === 'arm' && c.retrain.from === s.turn) : [];
  if (!all.length && !gone.length) return [];
  let foot = 0, fast = 0;
  for (const c of s.corps) if (!c.dead && c.nat === s.human) { const k = c.retrain?.to ?? c.kind; if (k === 'arm' || k === 'mot') fast++; else if (k === 'inf' || k === 'mtn' || k === 'cav') foot++; }
  const at = (c: Corps): string => placeName(s.regions[c.reg].name), rest = all.filter((x) => set.length < 2 || !set.includes(x));
  return [{
    heading: 'TANKS WITHOUT NEW MEN',
    text: `${spent ? 'Your reserve has no men for a new corps, but money can still make the army you have stronger.' : 'Money can make the army you have stronger without new men.'} You have ${fast ? `${inWords(fast)} tank and motorized corps` : 'no tank or motorized corps'} beside ${inWords(foot)} on foot. A corps that retrains is out of the war for a month or two and keeps most of its experience.${all.length && shortOfOil(s, s.human!) ? ' But your oil is running short, and tanks burn it.' : ''}`,
    rows: [
      ...(gone.length ? [{
        nat: s.human!, title: gone.length === 1 ? `${gone[0].name} is becoming a tank corps` : `${inWords(gone.length).replace(/^./, (x) => x.toUpperCase())} corps are becoming tank corps`,
        lines: [`${listed(gone.map((c) => `${c.name} at ${at(c)}`))}. Ready ${turnToDate(Math.max(...gone.map((c) => c.retrain!.eta))).label}.`], tones: [''],
        buttons: [{ label: gone.length === 1 ? 'CALL IT BACK' : 'CALL THEM BACK', act: `retrain:back:${gone.map((c) => c.id).join('+')}`, ok: up, tip: 'The money comes back, and they are free to march again. Only in the month they were sent.' }],
      }] : []),
      ...(set.length > 1 ? [{
        nat: s.human!, title: `${inWords(set.length).replace(/^./, (x) => x.toUpperCase())} at once  \u00B7  ${money(setPrice(set))}`,
        lines: [`${listed(set.map(({ c }) => `${c.name} at ${at(c)}`))}: no enemy stands near any of them. As tanks in ${months(setMonths(set))}.`], tones: [''],
        buttons: [{ label: `TURN ${inWords(set.length).toUpperCase()} INTO TANKS`, act: setAct(set), ok: up, tip: up ? 'Paid now. They stay where they are until it is done, and they can be called back only this month.' : NOT_UP }],
      }] : []),
      ...rest.slice(0, ROWS).map(({ c, price, months: m, far }) => ({
        nat: c.nat, title: `${c.name}  \u00B7  ${at(c)}`,
        lines: [`${c.divs === 1 ? 'One division' : `${inWords(c.divs).replace(/^./, (x) => x.toUpperCase())} divisions`} of infantry, ${far ? 'far from any enemy' : 'behind the front, but an enemy is near'}. As tanks: ${money(price)} and ${months(m)}.`],
        tones: [''],
        buttons: [
          { label: 'RETRAIN AS TANKS', act: `retrain:${c.id}:arm`, ok: up, tip: up ? 'Paid now. The corps stays where it is until it is done, and it can be called back only this month.' : NOT_UP },
          { label: 'GO THERE', act: `goto:region:${c.reg}`, ok: true, tip: 'Looks at the place on the map.' },
        ],
      })),
    ],
  }];
}
