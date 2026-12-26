// (Release 2; Brian, 23 December 2026 03:45Z, "keep going" to five ideas, two of them these) The words and orders of:
//   UNDER THE STORM ("tell an army to wait and attack in the month a storm grounds the enemy's planes":
//   src/campaign/stormwait.ts): the attack card's button, the row of the chief's list, the armies in THE WEATHER, the
//   month's step for the attacks that went in by themselves;
//   BREAD TRAINS ("send your own food to calm an angry province or win over a hungry neutral": src/campaign/bread.ts):
//   the room, and the buttons in THE OCCUPIED LAND and on a province's own card.
// campaign-bridge.ts puts them on the screens and hands the orders on; what they say is all here.

import { bloc, placeName, theName } from '../../../src/campaign/game';
import {
  BREAD, breadBill, breadOn, byShip, feedFolk, feedLand, folkRun, hungryNeutrals, landCost, landRun, runsOf, setBread, spare, stopBread, whyNotFeedLand, type HungryRow,
} from '../../../src/campaign/bread';
import { DIPLOMACY } from '../../../src/campaign/diplomacy';
import { silenceEnds } from '../../../src/campaign/radiosilence';
import { keepsStores, stores } from '../../../src/campaign/resources';
import { angerOf, occupiedLand, occupiedRow, squeezed } from '../../../src/campaign/squeeze';
import { STORM, endWait, monthsHid, seenChance, setStormWait, stormWaitOn, stormWaitSet, stormWords, stormsHere, waitForStorm, waitOf, waitWords, waitingCorps, waitsOf, whyNotWait } from '../../../src/campaign/stormwait';
import { attackOutlook, canOrder, outlookUnderStorm } from '../../../src/campaign/turn';
import type { BattleReport, Corps, Game, Region } from '../../../src/campaign/types';
import { skyAt, weatherOn } from '../../../src/campaign/weather';
import { NOT_UP, cap, listed, money, see, tenth, type PageButton, type PageRow, type RoomPage } from './page-words';

type Outlook = NonNullable<ReturnType<typeof outlookUnderStorm>>;
type Job = { key: string; label: string; detail: string; ok: boolean; why: string };

// ---- Under the storm: the attack card ---------------------------------------------------------------------------------

/** From this chance on, the staff says an attack needs no storm. */
const SURE = 0.95;

/** `quiet`: the storm would only cost him, so the attack card leaves the row out (the text still says why). */
export interface StormRow { label: string; text: string; ok: boolean; act: string; quiet?: boolean }

/** The army of his that would wait: of the corps on the card, those that stand together with the most divisions, his own pick first. */
function together(s: Game, corps: Corps[], picked: number[]): Corps[] {
  const mine = corps.filter((c) => (c.nat === s.human || c.joint === s.human) && c.kind !== 'fort');
  const by = new Map<number, Corps[]>();
  for (const c of mine) by.set(c.reg, [...(by.get(c.reg) ?? []), c]);
  const weight = (cs: Corps[]): number => cs.reduce((n, c) => n + c.divs + (picked.includes(c.id) ? 100 : 0), 0);
  return [...by.entries()].sort((a, b) => weight(b[1]) - weight(a[1]) || a[0] - b[0])[0]?.[1] ?? [];
}

/**
 * The attack card's row WAIT FOR A STORM: which army would wait, how likely the storm is, and what the staff would give
 * the attack under it. `now` is the card's own chance, in its words; `says` turns an outlook into the same words. Null
 * with the switch or the weather off, and where the attack is not one an army could wait for.
 */
export function stormRow(s: Game, corps: Corps[], picked: number[], to: number, now: string, says: (look: Outlook) => string): StormRow | null {
  const nat = s.human;
  if (!nat || !stormWaitOn(s) || !corps.length) return null;
  const army = together(s, corps, picked), target = s.regions[to];
  if (!army.length || !target.nb.includes(army[0].reg)) return null;
  const w = waitOf(s, army[0]), where = placeName(s.regions[army[0].reg].name), over = placeName(target.name);
  if (w && w.to === to) {
    return { label: 'STOP WAITING', ok: true, act: `stormwait:stop:${w.from}`, text: skyAt(s, to) === 'closed' ? `${waitWords(s, w)} It goes in as you end the month, unless you lead it yourself now.` : `Your army at ${where} waits. ${stormWords(s, nat, to)}` };
  }
  const why = whyNotWait(s, nat, army, to), act = `stormwait:order:${to}:${army.map((c) => c.id).join('.')}`;
  if (why) return { label: 'WAIT FOR A STORM', ok: false, act, text: why };
  const one = outlookUnderStorm(s, army, target, 1), full = outlookUnderStorm(s, army, target, STORM.ready.length - 1);
  const alone = army.length < corps.length;
  // (Who rules the sky over the target loses by a storm there: said, so that he doesn't wait months for a worse attack.)
  const today = full && attackOutlook(s, army, target);
  // (An army off the air whose silence ends before then has the better chance in the earlier month: radiosilence.ts.)
  const best = Math.max(one?.guess ?? 0, full?.guess ?? 0), ends = silenceEnds(s, army, STORM.ready.length - 1);
  const advice = !full || !today ? '' : today.guess >= SURE ? ' This attack needs no storm.' : best <= today.guess ? ' Here the storm costs you more than it gives: it grounds your own planes too.' : '';
  // (Where even the best storm would not carry it, the staff holds the army back that month: turn.ts stormGoesIn.)
  const odds = !one || !full ? ''
    : best < STORM.hold ? ` But${alone ? ' alone' : ''} this army would most likely fail even under it (${says(one.guess > full.guess ? one : full)}), and your staff would hold it back. Bring more troops up beside it first.`
      : ` Under it nothing flies, for either side. Hidden for a month${alone ? ', and alone,' : ''} this army would have ${says(one)} to win; hidden for ${STORM.ready.length - 1} months, ${says(full)}${ends && full.guess < one.guess ? ', because its radio silence is over by then' : ''}.${now ? ` Today's attack has ${now}.` : ''}${advice}`;
  return { label: 'WAIT FOR A STORM', ok: true, act, text: `Your army at ${where} hides and waits. ${stormWords(s, nat, to)}${odds}`, ...(advice && odds ? { quiet: true } : {}) };
}

// ---- Under the storm: the lists -----------------------------------------------------------------------------------------

/** THE WEATHER's list of his armies that wait, or null where none does. */
export function stormSection(s: Game, up: boolean): RoomPage['sections'][number] | null {
  const nat = s.human;
  if (!nat || !stormWaitOn(s)) return null;
  const mine = waitsOf(s, nat).filter((w) => waitingCorps(s, w).length);
  if (!mine.length) return null;
  return {
    heading: 'ARMIES WAITING FOR A STORM', text: 'Each hides where it stands and attacks in the month the sky closes over its target. The longer it hides unseen, the greater the surprise.',
    rows: mine.map((w): PageRow => {
      const cs = waitingCorps(s, w), here = skyAt(s, w.to) === 'closed', m = Math.min(monthsHid(s, w), STORM.ready.length - 1);
      return {
        nat, title: `${placeName(s.regions[w.from].name).toUpperCase()}  \u00B7  WAITS TO ATTACK ${placeName(s.regions[w.to].name).toUpperCase()}`,
        lines: [
          here ? `${waitWords(s, w)} It goes in as you end the month, unless you lead it yourself.` : stormWords(s, nat, w.to),
          `${cs.length} corps${m > 0 ? `, hidden for ${m === 1 ? 'a month' : `${monthsHid(s, w)} months`}${m >= STORM.ready.length - 1 ? ': as ready as it can be' : ''}` : ', hiding from this month'}.${here ? '' : ` About ${Math.max(1, Math.round(seenChance(s, w) * 100))} chances in a hundred that the enemy notices it this month.`}`,
        ],
        tones: [here ? 'green' : '', ''], meter: STORM.ready[m],
        buttons: [{ label: 'STOP WAITING', act: `stormwait:stop:${w.from}`, ok: up, tip: up ? 'It comes out of hiding and waits for your orders again.' : NOT_UP }, see(w.to)],
      };
    }),
  };
}

/** The chief's row in the month the storm is there: 'THE STORM IS OVER SEDAN'. A press takes the army in hand. */
export function stormTodo(s: Game): { k: string; t: string; tip: string } | null {
  if (!s.human || !stormWaitOn(s)) return null;
  const here = stormsHere(s, s.human).filter((w) => waitingCorps(s, w).some((c) => canOrder(s, c) && c.ap > 0));
  if (!here.length) return null;
  const w = here[0], over = placeName(s.regions[w.to].name), t = `THE STORM IS OVER ${over.toUpperCase()}`;
  const more = here.length > 1 ? ` So is the one over ${listed(here.slice(1).map((x) => placeName(s.regions[x.to].name)))}.` : '';
  return { k: `siege:${w.from}`, t: t.length <= 34 ? t : 'THE STORM YOU WAITED FOR IS HERE', tip: `The enemy's aircraft are grounded there this month, and your army at ${placeName(s.regions[w.from].name)} has waited for it.${more} Lead the attack yourself, or it goes in as you end the month. Click to select that army.` };
}

/** The line on the card of a province where an army of his waits, or of the one it waits to attack; null anywhere else. */
export function stormLine(s: Game, r: Region): string | null {
  if (!s.human || !stormWaitOn(s)) return null;
  const mine = waitsOf(s, s.human).filter((w) => waitingCorps(s, w).length), at = mine.find((w) => w.from === r.id), on = mine.find((w) => w.to === r.id);
  return at ? (skyAt(s, at.to) === 'closed' ? `The storm is over ${placeName(s.regions[at.to].name)}: your army here attacks this month.` : `Your army here ${waitWords(s, at).replace(/^W/, 'w')}`) : on ? `Your army at ${placeName(s.regions[on.from].name)} ${skyAt(s, r.id) === 'closed' ? 'attacks here this month: the storm has come' : 'waits for a storm over this place'}.` : null;
}

/** The attacks that went in by themselves under a storm, for the month's film: a sentence, the places, and those taken. */
export function stormStep(s: Game, reps: BattleReport[], price: (r: BattleReport) => string): { note: string; battles: number[]; taken: number[] } | null {
  const own = reps.filter((r) => r.attackers.some((u) => u.nat === s.human));
  if (!own.length) return null;
  const won = own.filter((r) => r.taken), lost = own.filter((r) => !r.taken), big = [...own].sort((a, b) => b.attLost + b.defLost - (a.attLost + a.defLost))[0];
  const said = [won.length ? `you take ${listed(won.map((r) => r.regionName))}` : '', lost.length ? `your ${lost.length > 1 ? 'armies are' : 'army is'} thrown back at ${listed(lost.map((r) => r.regionName))}` : ''].filter(Boolean).join(', and ');
  return { note: `Under the storm ${said}. At ${big.regionName} ${price(big).replace(/^I/, 'i')}`, battles: own.map((r) => r.region), taken: won.map((r) => r.region) };
}

// ---- Bread trains: the room -----------------------------------------------------------------------------------------------

export function breadRoom(s: Game): boolean {
  const nat = s.human;
  if (!nat || !s.nations[nat]?.alive || !breadOn(s)) return false;
  return !!bloc(s.nations[nat]) || runsOf(s, nat).length > 0 || occupiedLand(s, nat).length > 0;
}

const HUNGER = (h: number): string => (h >= 0.4 ? 'STARVING' : h >= 0.2 ? 'HUNGRY' : h >= BREAD.hungry ? 'SHORT OF FOOD' : 'FED AGAIN');
/** The unit he pays in: supplies from his own depots, or money where his country keeps no stores. */
const bill = (s: Game, sup: number): string => (!keepsStores(s, s.human!) ? money(sup * BREAD.price) : sup > 0 && tenth(sup) === '0' ? 'less than 0.1 supplies' : `${tenth(sup)} ${tenth(sup) === '1' ? 'supply' : 'supplies'}`);
const mine = (s: Game): 'allies' | 'axis' | null => { const b = bloc(s.nations[s.human!]); return b === 'allies' || b === 'axis' ? b : null; };

/** Where a neutral's people stand, seen from his own side: 'Its people lean to the Allies: 24 points of the 70 at which it joins.' */
function feeling(s: Game, nat: string): string {
  const b = mine(s), o = Math.round(s.nations[nat].opinion * (b === 'axis' ? 1 : -1)), side = b === 'axis' ? 'the Axis' : 'the Allies', foe = b === 'axis' ? 'the Allies' : 'the Axis';
  if (Math.abs(o) < 3) return 'Its people lean to neither side.';
  return `Its people lean to ${o > 0 ? side : foe}: ${Math.abs(o)} ${Math.abs(o) === 1 ? 'point' : 'points'} of the ${DIPLOMACY.joinAt} at which it joins.${o >= BREAD.upto ? ' Bread brings them no further: your envoys do the rest.' : ''}`;
}

function folkRow(s: Game, x: HungryRow, up: boolean): PageRow {
  const T = s.nations[x.nat], others = x.others.map((n) => theName(s.nations[n]));
  const sunk = x.way === 'sea' && x.lost >= 0.05 ? ` About ${Math.round(x.lost * 100)}% of it is sunk on the way.` : '';
  const runs = x.run ? s.turn - x.run.since : 0;
  const lines = [
    `Without the food it buys abroad it goes ${Math.round(x.hunger * 100)}% short. ${feeling(s, x.nat)}`,
    x.run
      ? x.run.why === 'short' ? 'None of your bread left last month: your own armies needed the supplies.'
        : x.run.why === 'way' ? 'None of your bread arrived last month: no way was open.'
          : `You feed it for ${bill(s, x.cost)} a month${runs > 0 ? `, ${runs === 1 ? 'since last month' : `for ${runs} months now`}` : ''}.${sunk}`
      : x.why && x.way === 'none' ? '' : `Bread costs ${bill(s, x.cost)} a month, by ${x.way === 'sea' ? 'sea' : 'land'}, and wins its people over by about ${tenth(x.pull)} ${tenth(x.pull) === '1' ? 'point' : 'points'} a month.${sunk}`,
    others.length ? `${cap(listed(others))} ${others.length > 1 ? 'feed' : 'feeds'} it too.` : '',
  ];
  return {
    nat: x.nat, title: `${T.name.toUpperCase()}  \u00B7  ${HUNGER(x.hunger)}`, lines: lines.filter(Boolean), meter: Math.min(1, x.hunger),
    tones: [x.hunger >= 0.4 ? 'red' : x.hunger >= 0.2 ? 'amber' : '', x.run?.why ? 'amber' : x.run ? 'green' : ''],
    buttons: [x.run ? { label: 'STOP THE BREAD', act: `bread:stop:folk:${x.nat}`, ok: up, tip: up ? 'What the bread won fades slowly by itself.' : NOT_UP }
      : { label: 'SEND BREAD', act: `bread:folk:${x.nat}`, ok: up && !x.why, tip: !up ? NOT_UP : x.why ?? `${bill(s, x.cost)} a month until you stop it. Your own armies come first.` },
    ...(T.capital >= 0 ? [see(T.capital)] : [])],
  };
}

function landRow(s: Game, r: Region, up: boolean): PageRow {
  const run = landRun(s, r), x = occupiedRow(s, r), why = run ? null : whyNotFeedLand(s, s.human!, r.id);
  return {
    nat: r.owner, title: `${placeName(r.name).toUpperCase()}  \u00B7  ${x.word}`, meter: x.anger / 100,
    lines: [run ? run.why === 'short' ? 'None of your bread left last month: your own armies needed the supplies.' : run.why === 'way' ? 'None of your bread arrived last month: no way was open.' : `You feed it for ${bill(s, landCost(s, r))} a month. ${x.anger > 0 ? 'The anger dies down faster, and fewer' : 'Fewer of its people'} join the partisans.`
      : `Bread costs ${bill(s, landCost(s, r))} a month.${squeezed(s, r) ? ' You are taking more from it now: bread ends that.' : x.anger <= 0 ? ' Its people are quiet: it would only thin out the partisans on its roads.' : ''}`],
    tones: [run?.why ? 'amber' : run ? 'green' : ''],
    buttons: [run ? { label: 'STOP THE BREAD', act: `bread:stop:land:${r.id}`, ok: up, tip: up ? 'The anger dies down slowly by itself, as it did.' : NOT_UP }
      : { label: 'SEND BREAD', act: `bread:land:${r.id}`, ok: up && !why, tip: !up ? NOT_UP : why ?? 'Every month until its people are quiet, or until you stop it.' }, see(r.id)],
  };
}

/** How many provinces the room lists at most. */
const LISTED = 6;

/** BREAD TRAINS: the hungry neutrals he could win over, and the provinces he occupies whose people are angry, with SEND BREAD for each. */
export function breadPage(s: Game, up: boolean): RoomPage | null {
  const nat = s.human;
  if (!nat || !breadRoom(s)) return null;
  const side = mine(s), runs = runsOf(s, nat);
  // (Those he feeds first, then those he can feed, the hungriest first.)
  const folk = (side ? hungryNeutrals(s, nat) : []).sort((a, b) => (a.run ? 0 : a.why ? 2 : 1) - (b.run ? 0 : b.why ? 2 : 1));
  const land = occupiedLand(s, nat).filter((r) => landRun(s, r) || whyNotFeedLand(s, nat, r.id) === null)
    .sort((a, b) => (landRun(s, b) ? 1 : 0) - (landRun(s, a) ? 1 : 0) || angerOf(s, b) - angerOf(s, a) || a.id - b.id);
  const sections: RoomPage['sections'] = [];
  if (side) {
    sections.push({
      heading: 'HUNGRY NEUTRALS', text: folk.length ? `The war has shut the ways their food came in by. Bread makes them friends of ${side === 'axis' ? 'the Axis' : 'the Allies'}. It does not make them join: your envoys do that.` : 'No neutral country goes hungry now. That changes when the war shuts the seas and borders their food comes in by.',
      rows: folk.map((x) => folkRow(s, x, up)),
    });
  }
  if (land.length) {
    const more = land.length - LISTED;
    sections.push({ heading: 'THE LAND YOU OCCUPY', text: `Bread calms an angry province faster than time does, and thins out the partisans on its roads.${more > 0 ? ` The ${LISTED} angriest are listed. A province's own card has the same order.` : ''}`, rows: land.slice(0, LISTED).map((r) => landRow(s, r, up)) });
  }
  // (What his depots hold, and what they gain or lose a month with the bread paid: the bread itself stands outside the month's books.)
  const cost = breadBill(s, nat), sup = keepsStores(s, nat) ? stores(s, nat)?.sup : undefined, gain = sup ? sup.net - cost : 0;
  return {
    id: 'bread', title: 'BREAD TRAINS',
    headline: runs.length ? `You send bread to ${listed(runs.map((b) => (b.nat ? theName(s.nations[b.nat]) : placeName(s.regions[b.reg!].name))))}` : folk.length ? `${folk.length === 1 ? 'One neutral country goes' : `${folk.length} neutral countries go`} hungry` : 'No bread trains of yours run',
    note: `${runs.length ? `The bread costs ${bill(s, cost)} a month. ` : ''}${sup ? `Your depots hold ${bill(s, sup.stock)} and ${gain >= 0 ? 'gain' : 'lose'} ${tenth(Math.abs(gain))} a month${runs.length ? ', bread counted' : ''}. ` : ''}Your own armies always eat first.`,
    top: [], sections,
  };
}

// ---- The buttons in the other rooms and on a province's own card -------------------------------------------------------------

/** SEND BREAD or STOP THE BREAD on a province's row in THE OCCUPIED LAND; none where its people are quiet. */
export function breadButton(s: Game, reg: number, up: boolean): PageButton[] {
  if (!s.human || !breadOn(s)) return [];
  const r = s.regions[reg];
  if (landRun(s, r)) return [{ label: 'STOP THE BREAD', act: `bread:stop:land:${reg}`, ok: up, tip: up ? 'The anger dies down slowly by itself, as it did.' : NOT_UP }];
  const why = whyNotFeedLand(s, s.human, reg);
  return why ? [] : [{ label: 'SEND BREAD', act: `bread:land:${reg}`, ok: up, tip: up ? `${bill(s, landCost(s, r))} a month from your own depots. The anger dies down faster.${squeezed(s, r) ? ' It ends the taking.' : ''}` : NOT_UP }];
}
/** What a fed province's row says of it, or ''. */
export const breadSaid = (s: Game, reg: number): string => { const run = breadOn(s) ? landRun(s, s.regions[reg]) : undefined; return !run ? '' : run.why ? 'None of your bread got there last month.' : `Your bread feeds it, for ${bill(s, landCost(s, s.regions[reg]))} a month.`; };

/** The orders on a province's own card: bread for its angry people, and the order to wait for a storm taken back. */
export function stormBreadJobs(s: Game, r: Region, up: boolean): Job[] {
  const out: Job[] = [], nat = s.human;
  if (!nat) return out;
  if (breadOn(s) && r.ctrl === nat) {
    if (landRun(s, r)) out.push({ key: 'nobread', label: 'Stop the bread', detail: `It costs ${bill(s, landCost(s, r))} a month.`, ok: up, why: up ? '' : NOT_UP });
    else if (whyNotFeedLand(s, nat, r.id) === null) out.push({ key: 'bread', label: `Send bread \u00B7 ${bill(s, landCost(s, r))} a month`, detail: `From your own depots, after your armies have eaten. The anger here dies down faster, and fewer join the partisans.${squeezed(s, r) ? ' You stop taking more from it.' : ''}`, ok: up, why: up ? '' : NOT_UP });
  }
  if (stormWaitOn(s) && waitsOf(s, nat).some((w) => w.from === r.id && waitingCorps(s, w).length)) out.push({ key: 'nowait', label: 'Stop waiting for a storm', detail: 'The army comes out of hiding and waits for your orders again.', ok: up, why: up ? '' : NOT_UP });
  return out;
}

/** The line on a hungry neutral's own province card, its capital only: that it goes hungry, and who feeds it. */
export function hungerLine(s: Game, r: Region): string | null {
  if (!s.human || !breadOn(s) || !mine(s) || s.nations[r.ctrl]?.capital !== r.id || r.ctrl === s.human) return null;
  const x = hungryNeutrals(s, s.human).find((h) => h.nat === r.ctrl);
  if (!x) return null;
  const by = [...(x.run ? ['you'] : []), ...x.others.map((n) => theName(s.nations[n]))];
  return `The people go hungry: the war has shut off food they bought abroad.${by.length ? ` Bread comes from ${listed(by)}.` : ''}`;
}

// ---- The orders ------------------------------------------------------------------------------------------------------------

/** 'stormwait:order:<to>:<ids>', 'stormwait:stop:<from>', 'bread:land:<reg>', 'bread:folk:<nat>', 'bread:stop:land|folk:<which>'. Null where the act is not one of these. */
export function stormBreadAct(s: Game, part: string[], up: boolean): { ok: boolean; note: string } | null {
  const nat = s.human;
  if (part[0] === 'stormwait') {
    if (!nat || !up) return { ok: false, note: NOT_UP };
    if (part[1] === 'stop') {
      const from = Number(part[2]), why = endWait(s, nat, from);
      return { ok: why === null, note: why ?? `Your army at ${placeName(s.regions[from].name)} no longer waits for a storm. It waits for your orders again.` };
    }
    if (part[1] !== 'order') return null;
    const to = Number(part[2]), ids = (part[3] ?? '').split('.').map(Number), corps = s.corps.filter((c) => ids.includes(c.id) && !c.dead);
    const why = waitForStorm(s, nat, corps, to);
    return { ok: why === null, note: why ?? `Your army at ${placeName(s.regions[corps[0].reg].name)} hides and waits for a storm over ${placeName(s.regions[to].name)}. ${stormWords(s, nat, to)} When it comes, the army attacks that month.` };
  }
  if (part[0] === 'bread') {
    if (!nat || !up) return { ok: false, note: NOT_UP };
    const land = part[1] === 'land' || part[2] === 'land', which = part[1] === 'stop' ? part[3] : part[2], reg = Number(which);
    if (land ? !s.regions[reg] : !s.nations[which]) return { ok: false, note: 'That cannot be done now.' };
    const place = land ? placeName(s.regions[reg].name) : theName(s.nations[which]);
    if (part[1] === 'stop') {
      const why = stopBread(s, nat, land ? reg : which);
      return { ok: why === null, note: why ?? `Your bread for ${place} stops.` };
    }
    if (part[1] !== 'land' && part[1] !== 'folk') return null;
    const why = land ? feedLand(s, nat, reg) : feedFolk(s, nat, which);
    if (why) return { ok: false, note: why };
    const cost = land ? landCost(s, s.regions[reg]) : hungryNeutrals(s, nat).find((x) => x.nat === which)?.cost ?? 0;
    return { ok: true, note: `Bread ${byShip(s, nat, land ? reg : which) ? 'ships' : 'trains'} go to ${place} every month, for ${bill(s, cost)}. The first arrives as this month ends.${cost > spare(s, nat) ? ' You cannot spare that much now: none leaves until you can.' : ''}` };
  }
  return null;
}

// ---- The switches -----------------------------------------------------------------------------------------------------------

/** The two Options rows: 'stormwaitrule', 'breadrule'. Null for any other id. */
export function stormBreadRule(s: Game, id: string, on: boolean): { ok: boolean; note: string } | null {
  if (id === 'stormwaitrule') {
    if (s.flags.open !== 1) return { ok: false, note: 'Attacking under a storm belongs to the grand campaign.' };
    setStormWait(s, on);
    return { ok: stormWaitSet(s) === on, note: stormWaitSet(s) ? `Attacking under a storm is on: an army can hide and wait for the month when no aircraft fly.${weatherOn(s) ? '' : ' It works only with the weather on.'}` : 'Attacking under a storm is off: no army waits for one.' };
  }
  if (id === 'breadrule') {
    const ok = setBread(s, on);
    return { ok, note: breadOn(s) ? 'Bread trains are on: your own supplies can feed an angry province or a hungry neutral.' : 'Bread trains are off: nobody sends any, and no neutral goes hungry.' };
  }
  return null;
}
export { breadOn, folkRun, stormWaitSet };
