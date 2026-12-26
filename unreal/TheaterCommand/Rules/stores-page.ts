// (Release 2; the campaign playtest of 24 December 2026, Japan's war, notes J53, J55 and J63: the oil and then the
// supplies ran out, and the one place that said why was the hover of a gauge.) The two pages OIL and SUPPLIES: the
// month's books line by line, with a lane that brings nothing and why, what the shortage costs, and what he can do
// about it. A press on the chief's row opens its page, and DIPLOMACY has a door to each. They read the books the top
// bar shows (resources.ts `stores`) and the advice of runningdry.ts. Two kinds of order are given here: where its rule
// reads (release 2, groundstaff.ts) the air groups with nothing to fly at stand down, and those that rest go back on
// patrol, all of them or only those near the fighting; and a fleet at sea is sent into harbour, each from its own row
// (the Pacific playtest of 25 December 2026: the page's bigger saving had no amount and no press).

import { byHand } from '../../../src/campaign/depth';
import { GROUNDED } from '../../../src/campaign/grounded';
import { GOOD_NAME, laneNotCounted, type Good, type StoresView } from '../../../src/campaign/resources';
import { RES } from '../../../src/campaign/resources';
import { DRY_DOOR, dryCosts, dryFull, dryHelps, dryLasts, dryPage, dryStands, fleetsAtSea, fleetsLaidUp, onlyPc, type DryHelp, type DryState } from '../../../src/campaign/runningdry';
import type { Game } from '../../../src/campaign/types';
import { turnToDate } from '../../../src/core/ticket';
import { NOT_UP, cap, see, tenth, type PageButton, type PageRow, type RoomPage } from './page-words';

const fill = (t: string, v: Record<string, string>): string => t.replace(/\{(\w+)\}/g, (_, k: string) => v[k] ?? '');

/** The orders beside a line of advice: the place on the map, the design offices, or the air groups' orders (groundstaff.ts). */
function helpButtons(h: DryHelp): PageButton[] {
  // (A lane that a closed sea stops, the playtest of 25 December 2026: the order that puts back the air groups in
  // reach of that sea, and the door to a fleet strong enough to open it.)
  if (h.sea || h.holder) return [
    ...(h.sea ? [{ label: GROUNDED.says.seaLabel, act: `ground:sea:${h.sea.z}`, ok: true, tip: fill(GROUNDED.says.seaTip, { sea: h.holder?.sea ?? 'that sea', names: h.sea.names }) }] : []),
    ...(h.holder ? [{ label: `THE ${h.holder.name.toUpperCase()}`, act: `open:fleet:${h.holder.id}`, ok: true, tip: `Opens the fleet's own page: PATROL beside ${h.holder.sea}, under SEAS IN ITS REACH, sends it there.` }] : []),
  ];
  if (h.escort) return [{ label: `${/(Fleet|Navy)$/.test(h.escort.name) ? 'THE ' : ''}${h.escort.name.toUpperCase()}`, act: `open:fleet:${h.escort.id}`, ok: true, tip: 'Opens the fleet\'s own page: ESCORT THIS LANE, under LANES TO ESCORT, binds it to the convoys.' }];
  if (h.region >= 0) return [see(h.region)];
  if (h.research) return [{ label: 'OPEN RESEARCH', act: 'open:research', ok: true, tip: 'The design offices: put a team on it there.' }];
  if (h.ground === 'down') return [{ label: GROUNDED.says.downLabel, act: 'ground:down', ok: true, tip: GROUNDED.says.downTip }];
  if (h.ground === 'up') return [...(h.near ? [{ label: GROUNDED.says.nearLabel, act: 'ground:near', ok: true, tip: fill(GROUNDED.says.nearTip, { names: h.near }) }] : []), { label: GROUNDED.says.upLabel, act: 'ground:up', ok: true, tip: GROUNDED.says.upTip }];
  return [];
}

/** The page of one stock; null for a country that keeps none. `up`: it is his month, so an order can be given from it. */
export function storesPage(s: Game, v: StoresView | null, good: Good, state: DryState, up = true): RoomPage | null {
  if (!v || !s.human) return null;
  const b = v[good], other: Good = good === 'oil' ? 'sup' : 'oil';
  const row = (title: string, line = '', tone = ''): PageRow => ({ nat: '', title, lines: line ? [line] : [], buttons: [], ...(line && tone ? { tones: [tone] } : {}) });
  const comes = b.income.filter((l) => l.bySea || l.lane !== undefined || Math.abs(l.amount) >= 0.05)
    .map((l) => row(`${l.label}  \u00B7  ${l.bySea ? 'by sea' : tenth(l.amount)}`, l.note ? cap(l.note) : '', l.lane !== undefined && l.amount < 0.05 ? 'amber' : 'muted'));
  for (const l of v.lanes) { const nc = laneNotCounted(s, l); if (nc) comes.push(row(`${cap(l.name)}  \u00B7  ${nc.value}`, nc.line, 'muted')); }
  const helps = dryHelps(s, s.human, v, good);
  // (His fleets at sea, each with what it burns and its own order, under the line that says what they burn together.)
  const ships = good === 'oil' && helps.some((h) => h.fleets) ? fleetsAtSea(s, s.human) : [];
  // (Whole campaigns, the second night: the fleets he sent in from here, each with the way out again.)
  const laid = good === 'oil' ? fleetsLaidUp(s, s.human, v).fleets : [], staff = !byHand(s, s.human, 'navy');
  const share = `${Math.round(RES.oil.need.port * 100)}%`;
  const costs = dryCosts(b);
  const will = v.hungerLost >= 0.01 ? `Going short has worn away ${Math.round(v.hungerLost * 100)}% of the nation's will to fight, and a country worn down far enough asks for terms.` : '';
  return {
    id: dryPage(good), title: GOOD_NAME[good].toUpperCase(),
    headline: state === 3 ? (b.met < 0.995 ? `Run out: ${onlyPc(b.met)} of the need was met as this month opened` : 'The need is met again, with next to nothing in the depots')
      : dryLasts(b, s.turn) || (dryFull(b) ? 'The depots are full' : b.net > 0.05 ? 'The stock is growing' : 'The stock is steady'),
    // (Played on 25 December 2026: "The depots hold 760.7" right after "The oil depots are empty" read as if 760.7 lay in them.)
    note: [dryStands(b, state), dryFull(b) ? '' : b.stock < 0.05 ? `Full, they would hold ${tenth(b.cap)} at this month's rate of use.` : `The depots hold ${tenth(b.cap)} at this month's rate of use.`, costs, will].filter(Boolean).join('\n'),
    top: [{ label: DRY_DOOR[other], act: `open:${dryPage(other)}`, ok: true, tip: `The same page for ${other === 'oil' ? 'the oil' : 'the supplies'}.` }],
    sections: [
      ...(helps.length ? [{
        heading: b.net < 0 || state ? 'WHAT YOU CAN DO' : 'WHAT WOULD BRING MORE', text: '',
        rows: helps.map((h) => ({
          nat: '', title: h.gone ? 'Lost for good' : h.peace ? 'Stopped by the war' : h.drain ? h.head ?? 'Where it goes' : h.gain >= 0.05 ? `${h.head ? `${h.head}  \u00B7  up` : 'Up'} to ${tenth(h.gain)} a month` : h.head ?? 'More',
          lines: [h.fleets && ships.length ? `${h.text} Each fleet at sea has its own order below.` : h.text], buttons: helpButtons(h), ...(h.gone || h.peace ? { tones: ['muted'] } : {}),
        })),
      }] : []),
      ...(ships.length ? [{
        // (The playtest of 25 December 2026, on the mended page: "the admirals eat the saving". With four fleets in,
        // the desk sailed others the next month. Said where his admirals run the navy.)
        heading: 'YOUR FLEETS AT SEA', text: `What each burns a month where it is. In harbour a fleet burns ${share} of what it burns at sea, and does nothing there until you order it out again.${byHand(s, s.human, 'navy') ? '' : ' Your admirals still sail the fleets you have not taken in hand: one you send in from here stays in until you order it out.'}`,
        rows: ships.map((x): PageRow => ({
          nat: '', title: `${x.name}  \u00B7  ${tenth(x.now)}`, lines: [x.text],
          buttons: x.can ? [{ label: 'INTO HARBOUR', act: `oilport:${x.id}`, ok: up, tip: up ? `The fleet makes for ${x.port} now and lies there, burning ${tenth(x.harbour)} a month, until you give it another order on its own page.` : NOT_UP }] : [],
        })),
      }] : []),
      ...(laid.length ? [{
        heading: 'YOUR FLEETS LAID UP TO SAVE OIL', text: `You sent them into harbour from this page, and they lie there until you send them out.${staff ? ' SAIL AGAIN hands a fleet back to your admirals, who sail it from next month.' : ' SAIL AGAIN sends a fleet back to the sea it kept.'}`,
        rows: laid.map((x): PageRow => ({
          nat: '', title: `${x.name}  \u00B7  ${tenth(x.more)} more at sea`,
          lines: [`At ${x.port} since ${turnToDate(x.since).label}. ${x.can ? 'The depots can bear it at sea again.' : state ? 'The oil is short: it saves the most where it is.' : 'At sea it would bring the shortage back within a year.'}`],
          buttons: [{ label: 'SAIL AGAIN', act: `oilsail:${x.id}`, ok: up, tip: up ? (staff ? 'Your admirals sail it again from next month, with the rest of the navy.' : 'It puts to sea now, to the sea it kept before.') : NOT_UP }],
          ...(x.can ? {} : { tones: ['muted'] }),
        })),
      }] : []),
      { heading: `COMES IN EACH MONTH  \u00B7  ${tenth(b.made)}`, text: '', rows: comes },
      { heading: `GOES OUT EACH MONTH  \u00B7  ${tenth(b.need)}`, text: '', rows: b.spend.filter((l) => l.amount >= 0.05).map((l) => row(`${l.label}  \u00B7  ${tenth(l.amount)}`)) },
    ],
  };
}
