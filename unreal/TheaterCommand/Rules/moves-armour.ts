// MOVE THE ARMY, "Tanks without new men" (the late wars' playtest of 26 December 2026). A Soviet Union played by its list
// stood still from December 1941 to 1948: the reserve was spent, 596,000 lay in the treasury, 270 of its 308 divisions
// were infantry, and nothing on any page said what money can still do for such an army. The same war with one corps a
// month sent to retrain as tanks took Berlin in September 1945. Retraining is an old order (unitcards.ts) that stands on
// each corps's own card; here the page names the corps that could begin it today, and the list's line on the spent
// reserve says that they are there. A computer great power does the same with an army on foot (staffretools.ts).

import { BUDGET } from '../../../src/campaign/economy';
import { placeName } from '../../../src/campaign/game';
import { inWords } from '../../../src/campaign/rifles';
import { strikingArmShort } from '../../../src/campaign/staffretools';
import type { Corps, Game } from '../../../src/campaign/types';
import { retrainOn, retrainTerms, whyNoRetrain } from '../../../src/campaign/unitcards';
import { NOT_UP, type RoomPage } from './page-words';

/** The corps the page names at a time. */
const ROWS = 3;
const money = (pp: number): string => Math.round(pp * BUDGET.scale).toLocaleString('en-US');
const months = (n: number): string => (n === 1 ? 'one month' : `${inWords(n)} months`);

export interface ArmourPick { c: Corps; price: number; months: number }
/** His infantry that could begin to retrain as tanks this month, the most seasoned first, while his army is short of tanks (the computer staffs' own measure). `spent`: whether his reserve has no men for a new corps. */
export function armourPicks(s: Game, spent: boolean): ArmourPick[] {
  const me = s.human;
  if (!spent || !me || !s.nations[me]?.alive || !retrainOn(s) || strikingArmShort(s, me) < 1) return [];
  const out: ArmourPick[] = [];
  for (const c of s.corps) {
    if (c.dead || c.nat !== me || c.kind !== 'inf' || c.hold || whyNoRetrain(s, c, 'arm') !== null) continue;
    const t = retrainTerms(s, c, 'arm');
    if (t) out.push({ c, price: t.price, months: t.months });
  }
  return out.sort((a, b) => b.c.xp - a.c.xp || a.c.divs - b.c.divs || a.c.id - b.c.id);
}

/** For the list's row on a spent reserve: what money can still do for the army; '' where no corps could begin. */
export function armourWords(s: Game): string {
  const all = armourPicks(s, true);
  if (!all.length) return '';
  return ` Money can still turn infantry into tanks, which takes no men: ${all.length === 1 ? 'one corps' : `${inWords(all.length)} corps`} could begin this month, from ${money(Math.min(...all.map((x) => x.price)))} (MOVE THE ARMY).`;
}

/** The section of the page. */
export function armourHalf(s: Game, up: boolean, spent: boolean): RoomPage['sections'] {
  const all = up ? armourPicks(s, spent) : [];
  if (!all.length) return [];
  let foot = 0, fast = 0;
  for (const c of s.corps) if (!c.dead && c.nat === s.human) { const k = c.retrain?.to ?? c.kind; if (k === 'arm' || k === 'mot') fast++; else if (k === 'inf' || k === 'mtn' || k === 'cav') foot++; }
  return [{
    heading: 'TANKS WITHOUT NEW MEN',
    text: `Your reserve has no men for a new corps, but money can still make the army you have stronger. You have ${fast ? `${inWords(fast)} tank and motorized corps` : 'no tank or motorized corps'} beside ${inWords(foot)} on foot. A corps that retrains is out of the war for a month or two and keeps most of its experience.`,
    rows: all.slice(0, ROWS).map(({ c, price, months: m }) => ({
      nat: c.nat, title: `${c.name}  ·  ${placeName(s.regions[c.reg].name)}`,
      lines: [`${c.divs === 1 ? 'One division' : `${inWords(c.divs).replace(/^./, (x) => x.toUpperCase())} divisions`} of infantry, far enough from the front. As tanks: ${money(price)} and ${months(m)}.`],
      tones: [''],
      buttons: [
        { label: 'RETRAIN AS TANKS', act: `retrain:${c.id}:arm`, ok: up, tip: up ? 'Paid now. The corps stays where it is until it is done, and it can be called back only this month.' : NOT_UP },
        { label: 'GO THERE', act: `goto:region:${c.reg}`, ok: true, tip: 'Looks at the place on the map.' },
      ],
    })),
  }];
}
