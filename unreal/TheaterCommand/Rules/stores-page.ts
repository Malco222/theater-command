// (Release 2; the campaign playtest of 24 December 2026, Japan's war, notes J53, J55 and J63: the oil and then the
// supplies ran out, and the one place that said why was the hover of a gauge.) The two pages OIL and SUPPLIES: the
// month's books line by line, with a lane that brings nothing and why, what the shortage costs, and what he can do
// about it. A press on the chief's row opens its page, and DIPLOMACY has a door to each. They read the books the top
// bar shows (resources.ts `stores`) and the advice of runningdry.ts. One order is given here, where its rule reads
// (release 2, groundstaff.ts): the air groups with nothing to fly at stand down, or those that rest go back on patrol.

import { GROUNDED } from '../../../src/campaign/grounded';
import { GOOD_NAME, laneNotCounted, type Good, type StoresView } from '../../../src/campaign/resources';
import { DRY_DOOR, dryCosts, dryHelps, dryPage, dryStands, monthsLeft, onlyPc, type DryState } from '../../../src/campaign/runningdry';
import type { Game } from '../../../src/campaign/types';
import { cap, see, tenth, type PageRow, type RoomPage } from './page-words';

/** The page of one stock; null for a country that keeps none. */
export function storesPage(s: Game, v: StoresView | null, good: Good, state: DryState): RoomPage | null {
  if (!v || !s.human) return null;
  const b = v[good], other: Good = good === 'oil' ? 'sup' : 'oil', left = monthsLeft(b);
  const row = (title: string, line = '', tone = ''): PageRow => ({ nat: '', title, lines: line ? [line] : [], buttons: [], ...(line && tone ? { tones: [tone] } : {}) });
  const comes = b.income.filter((l) => l.bySea || l.lane !== undefined || Math.abs(l.amount) >= 0.05)
    .map((l) => row(`${l.label}  \u00B7  ${l.bySea ? 'by sea' : tenth(l.amount)}`, l.note ? cap(l.note) : '', l.lane !== undefined && l.amount < 0.05 ? 'amber' : 'muted'));
  for (const l of v.lanes) { const nc = laneNotCounted(s, l); if (nc) comes.push(row(`${cap(l.name)}  \u00B7  ${nc.value}`, nc.line, 'muted')); }
  const helps = dryHelps(s, s.human, v, good);
  const costs = dryCosts(b);
  const will = v.hungerLost >= 0.01 ? `Going short has worn away ${Math.round(v.hungerLost * 100)}% of the nation's will to fight, and a country worn down far enough asks for terms.` : '';
  return {
    id: dryPage(good), title: GOOD_NAME[good].toUpperCase(),
    headline: state === 3 ? (b.met < 0.995 ? `Run out: ${onlyPc(b.met)} of the need was met as this month opened` : 'The need is met again, with next to nothing in the depots')
      : Number.isFinite(left) ? (left < 1 ? 'The depots do not last past this month' : `Enough for ${left} month${left === 1 ? '' : 's'} at this rate`) : b.net > 0.05 ? 'The stock is growing' : 'The stock is steady',
    note: [dryStands(b, state), `The depots hold ${tenth(b.cap)} at this month's rate of use.`, costs, will].filter(Boolean).join('\n'),
    top: [{ label: DRY_DOOR[other], act: `open:${dryPage(other)}`, ok: true, tip: `The same page for ${other === 'oil' ? 'the oil' : 'the supplies'}.` }],
    sections: [
      ...(helps.length ? [{ heading: b.net < 0 || state ? 'WHAT YOU CAN DO' : 'WHAT WOULD BRING MORE', text: '', rows: helps.map((h) => ({ nat: '', title: h.gone ? 'Lost for good' : h.peace ? 'Stopped by the war' : h.drain ? 'Where it goes' : h.gain >= 0.05 ? `Up to ${tenth(h.gain)} a month` : 'More', lines: [h.text], buttons: h.region >= 0 ? [see(h.region)] : h.research ? [{ label: 'OPEN RESEARCH', act: 'open:research', ok: true, tip: 'The design offices: put a team on it there.' }] : h.ground ? [{ label: h.ground === 'down' ? GROUNDED.says.downLabel : GROUNDED.says.upLabel, act: `ground:${h.ground}`, ok: true, tip: h.ground === 'down' ? GROUNDED.says.downTip : GROUNDED.says.upTip }] : [], ...(h.gone || h.peace ? { tones: ['muted'] } : {}) })) }] : []),
      { heading: `COMES IN EACH MONTH  \u00B7  ${tenth(b.made)}`, text: '', rows: comes },
      { heading: `GOES OUT EACH MONTH  \u00B7  ${tenth(b.need)}`, text: '', rows: b.spend.filter((l) => l.amount >= 0.05).map((l) => row(`${l.label}  \u00B7  ${tenth(l.amount)}`)) },
    ],
  };
}
