// MOVE THE ARMY, its second half (release 2; the campaign playtest of 24 December 2026, finds 1 and 10): walk into the
// enemy ground nobody is seen in, and tell the armies that have nothing worth doing to hold. The reckoning is
// src/campaign/openground.ts; the orders are the map's own (the bridge's `take`, handed in by its act, and HOLD THIS LINE).

import { atWar, theName } from '../../../src/campaign/game';
import { lastBlow } from '../../../src/campaign/lastblow';
import { foesBeside, frontNow, holdIdle, lulled, lullsBack, type Front, type OpenGoal, type OpenLeft, type RingGoal } from '../../../src/campaign/openground';
import { sightOf } from '../../../src/campaign/intel';
import { guardMen } from '../../../src/campaign/siege';
import { menWord, townSiege } from '../../../src/campaign/turn';
import type { Game } from '../../../src/campaign/types';
import { NOT_UP, cap, listed, see, type PageButton, type PageRow, type RoomPage } from './page-words';

/** Rows of each kind on the page; the rest are counted in one line. */
const ROWS = 8, LEFT_ROWS = 3;

const corps = (n: number): string => `${n} corps`;
const armies = (n: number): string => (n === 1 ? 'one army' : `${n} armies`);
const names = (s: Game, ids: number[], most = 4): string => listed([...ids.slice(0, most).map((id) => s.regions[id].name), ...(ids.length > most ? [`${ids.length - most} more`] : [])]);
const sure = (f: Front): OpenGoal[] => f.goals.filter((x) => !x.risky);

/** What the last press of MARCH INTO OPEN GROUND came to: shown on the page for the rest of that month. */
let walked: { s: Game; turn: number; lines: string[] } | null = null;

/** "2 corps from Brest walk in, 1 stays on guard there." */
function whoGoes(s: Game, x: OpenGoal): string {
  const n = x.go.length;
  const stay = !x.stay ? '' : x.keep === 'attack' ? `; ${x.stay} ${x.stay === 1 ? 'stays' : 'stay'} there, where an attack looks fair` : x.keep === 'end' ? `; ${x.stay} ${x.stay === 1 ? 'stays' : 'stay'} there, since ${s.regions[x.to].name} leads no further` : `, ${x.stay} ${x.stay === 1 ? 'stays' : 'stay'} on guard there`;
  return `${corps(n)} from ${s.regions[x.from].name} ${n === 1 ? 'walks' : 'walk'} in${stay}.`;
}
const besideIt = (x: OpenGoal): string => (!x.foes ? '' : `${x.foes === 1 ? 'One enemy corps stands' : `${x.foes} enemy corps stand`} beside it${x.risky ? `, more than twice the weight of what would walk in. The press for all of them leaves this one to you` : ''}.`);

/** "China gives up the moment it is yours, and the war with China is over." (lastblow.ts); '' for any other ground. */
export const endsSaid = (s: Game, nat: string | undefined, falls = 'it is yours'): string => (nat ? `${theName(s.nations[nat], true)} gives up the moment ${falls}, and your war with ${theName(s.nations[nat])} is over.` : '');

function goalRow(s: Game, up: boolean, x: OpenGoal): PageRow {
  const r = s.regions[x.to], beside = besideIt(x), over = endsSaid(s, x.ends), dock = x.quay ? `No supplies reach the army at ${s.regions[x.from].name}. Take this harbour first, and your ships can feed it.` : '';
  return {
    nat: r.ctrl, title: `${r.name}  \u00B7  nobody seen there`,
    lines: [...(over ? [over] : []), `${x.gates ? 'Its town has only its own guard, which opens the gates. ' : ''}${whoGoes(s, x)}`, ...(dock ? [dock] : []), ...(beside ? [beside] : [])], tones: [...(over ? ['green' as const] : []), '', ...(dock ? ['amber' as const] : []), ...(beside ? [x.risky ? 'amber' : 'muted'] : [])],
    buttons: [{ label: 'WALK IN', act: `walkin:${x.to}`, ok: up, tip: `${whoGoes(s, x)} ${over ? `${over} ` : ''}${x.risky ? 'The enemy next door is more than twice as strong, and may drive them out again. ' : ''}The same order as a right-click on ${r.name}: the province is yours as they arrive.` }, see(x.to)],
  };
}

/** The enemy town an army of his stands round, by name; '' where it stands on his side's ground. */
const roundTown = (s: Game, reg: number): string => (atWar(s, s.human!, s.regions[reg].ctrl) ? townSiege(s, reg)?.town ?? '' : '');

/** What he leaves behind if one corps walks into ground his staff leaves alone (OpenLeft.go), in a sentence. */
export function behindIt(s: Game, x: OpenLeft): string {
  const from = s.regions[x.from], town = roundTown(s, x.from);
  if (town) return x.stay ? `${corps(x.stay)} ${x.stay === 1 ? 'stays' : 'stay'} round ${town}, and the enemy inside could drive ${x.stay === 1 ? 'it' : 'them'} off.` : `Nobody is left round ${town} then, and the siege is raised.`;
  const foes = foesBeside(s, s.human!, x.from, sightOf(s, s.human), false, x.to).n;
  const next = !foes ? 'an enemy' : foes === 1 ? 'the enemy corps' : `the ${foes} enemy corps`;
  return x.stay ? `${corps(x.stay)} ${x.stay === 1 ? 'stays' : 'stay'} at ${from.name}, fewer than your staff would leave against ${next} beside it.` : `${from.name} then stands empty, and ${next} beside it could walk in.`;
}

function leftRow(s: Game, up: boolean, x: OpenLeft): PageRow {
  const from = s.regions[x.from].name, town = roundTown(s, x.from), one = x.go === undefined ? undefined : s.corps.find((c) => c.id === x.go), over = endsSaid(s, x.ends);
  const why = x.why === 'guard' ? town ? `Left alone: the army round ${town} is needed there, to keep the enemy shut in.` : `Left alone: the army at ${from} is all that holds its own ground against the enemy beside it.`
    : x.why === 'capital' ? `Left alone: the army at ${from} holds your capital, and the enemy could reach the city.`
      : x.why === 'seat' ? `Left alone: the army at ${from} is all that holds your capital.`
      : x.why === 'supplies' ? 'Left alone: no supplies would reach your troops there.'
        : x.why === 'town' ? "Left alone: the town's own guard would fight, and your chances look poor or nobody can be spared. March in from the map, and the card gives them first."
          : x.why === 'quay' ? `Left alone for now: no supplies reach the army at ${from}, and it takes the harbour beside it first.`
          : `Left alone: every corps at ${from} that can be spared goes elsewhere.`;
  return { nat: s.regions[x.to].ctrl, title: `${s.regions[x.to].name}  \u00B7  nobody seen there`, lines: [...(over ? [over] : []), why, ...(one ? [behindIt(s, x)] : [])], tones: [...(over ? ['green' as const] : []), 'muted', ...(one ? ['muted' as const] : [])], buttons: [...(one ? [{ label: 'WALK IN ALL THE SAME', act: `walkin:${x.to}`, ok: up, tip: up ? `${one.name} walks in from ${from}. ${over ? `${over} ` : ''}${behindIt(s, x)} The same order as a right-click on ${s.regions[x.to].name}.` : NOT_UP }] : []), see(x.to)] };
}

/** The press at the page's head that walks into every open province but the risky ones; nothing where there is none. */
const takeButton = (s: Game, up: boolean, f: Front): PageButton[] => {
  const all = sure(f), n = all.length;
  if (!n) return [];
  const go = all.reduce((sum, x) => sum + x.go.length, 0);
  return [{ label: `TAKE ${n} OPEN PROVINCE${n === 1 ? '' : 'S'}`, act: 'walkin:all', ok: up, tip: `${corps(go)} walk${go === 1 ? 's' : ''} into ${names(s, all.map((x) => x.to))}, where nobody is seen. Corps stay behind where an enemy could come into the ground they leave, and armies told to hold their line stay where they are.` }];
};

// ---- Towns to surround ----------------------------------------------------------------------------------------------
// (The second night of whole campaigns, 26 December 2026: openground.ts RingGoal says what was missing, and why.)

const townOf = (s: Game, x: RingGoal): string => townSiege(s, x.to)?.town ?? s.regions[x.to].name;
const sureRings = (f: Front): RingGoal[] => f.rings.filter((x) => !x.risky);
/** "12 corps from Lille, Reims and Orleans close round the town, and 3 stay on guard." */
function whoRings(s: Game, x: RingGoal): string {
  const n = x.go.length;
  return `${corps(n)} from ${names(s, x.from)} ${n === 1 ? 'closes' : 'close'} round the town${x.stay ? `, and ${x.stay} ${x.stay === 1 ? 'stays' : 'stay'} behind on guard` : ''}.`;
}
/** What a ring does, in the words the town's own card uses once it stands. */
const RING_DOES = 'No attack is made this month: nothing more gets in, its stores run down, and from next month STORM THE TOWN shows your chances.';
const ringDoes = (x: RingGoal): string => (x.chance === undefined ? RING_DOES : `No attack is made this month. The storm can go in next month, made ready: your chances are then about ${Math.min(95, Math.round(x.chance * 100))}%, if nothing else changes.`);
const guardOf = (s: Game, x: RingGoal): string => menWord(guardMen(s, s.regions[x.to]));

function ringRow(s: Game, up: boolean, x: RingGoal): PageRow {
  const r = s.regions[x.to], town = townOf(s, x), inside = !x.inside ? `Only its town guard holds it, about ${guardOf(s, x)} men, and nobody stands in the country round it.` : `${x.inside === 1 ? 'One enemy corps has' : `${x.inside} enemy corps have`} drawn back inside, and nobody stands in the country round it.`;
  const over = endsSaid(s, lastBlow(s, s.human!, x.to) ?? undefined, 'the town falls');
  const beyond = x.door === undefined ? null : s.regions[x.door], foe = beyond ? theName(s.nations[beyond.ctrl]) : '';
  const beside = beyond ? `It touches ${beyond.name}, which ${foe} holds and which joins none of your ground today. With your army here ${foe} has a way to you. Think twice.`
    : !x.foes ? '' : `${x.foes === 1 ? 'One enemy corps stands' : `${x.foes} enemy corps stand`} next door${x.risky ? ', more than twice the weight of what would march. Think twice' : ''}.`;
  return {
    nat: r.ctrl, title: `${town}  \u00B7  ${x.inside ? 'its army is inside the town' : 'only its town guard holds it'}`,
    lines: [...(over ? [over] : []), inside, whoRings(s, x), ...(beside ? [beside] : [])], tones: [...(over ? ['green' as const] : []), '', '', ...(beside ? [x.risky ? 'amber' as const : 'muted' as const] : [])],
    buttons: [{ label: 'LAY SIEGE', act: `ring:${x.to}`, ok: up, tip: up ? `${whoRings(s, x)} ${ringDoes(x)} The same order as a right-click on ${r.name}.` : NOT_UP }, see(x.to)],
  };
}

/** The press at the page's head: LAY SIEGE TO PARIS, or to all of them; nothing where there is none, or only risky ones. */
const ringButton = (s: Game, up: boolean, f: Front): PageButton[] => {
  const all = sureRings(f), n = all.length;
  if (!n) return [];
  return [{ label: n === 1 ? `LAY SIEGE TO ${townOf(s, all[0]).toUpperCase()}` : `LAY SIEGE TO ${n} TOWNS`, act: n === 1 ? `ring:${all[0].to}` : 'ring:all', ok: up, tip: up ? `${n === 1 ? whoRings(s, all[0]) : `Your armies close round ${listed(all.map((x) => townOf(s, x)))}.`} ${n === 1 ? ringDoes(all[0]) : RING_DOES}` : NOT_UP }];
};

/** LAY SIEGE, for one town or for every sure one: the corps march in by `take`, the order a right-click on the map gives, and the siege begins as they arrive. */
export function layRing(s: Game, which: string, take: (ids: number[], to: number) => Walked): { ok: boolean; note: string } {
  const f = frontNow(s, undefined, true), all = which === 'all' ? sureRings(f) : f.rings.filter((x) => x.to === Number(which));
  if (!all.length) return { ok: false, note: which === 'all' ? 'No town beside your armies can be surrounded now.' : 'Your armies cannot surround that town now.' };
  let any = false;
  const notes = all.map((x) => { const town = townOf(s, x), res = take(x.go, x.to); any ||= res.marched > 0; return res.note || (res.marched ? `Your army stands round ${town}.` : `Nobody could reach ${town}.`); });
  return { ok: any, note: notes.join(' ') };
}

/** The chief's row for a town that can be surrounded, or null: named where there is one. A press opens the page. */
export function ringsRow(s: Game, f: Front): { k: string; t: string; tip: string; offer: boolean; said: string; cls: string; place?: number } | null {
  const all = sureRings(f), n = all.length;
  if (!n) return null;
  const x = all[0], town = townOf(s, x), long = `${town.toUpperCase()} CAN BE SURROUNDED`;
  return {
    k: 'page:moves', t: n === 1 ? (long.length <= 34 ? long : 'A TOWN CAN BE SURROUNDED') : `${n} TOWNS CAN BE SURROUNDED`,
    tip: `${n > 1 ? `At ${listed(all.map((y) => townOf(s, y)))} the enemy holds only the town` : x.inside ? `The enemy army at ${town} has drawn back inside the town` : `Only its town guard holds ${town}, about ${guardOf(s, x)} men`}, and nobody stands in the country round it. ${n === 1 ? `${whoRings(s, x)} ${ringDoes(x)}` : RING_DOES} A press opens MOVE THE ARMY, where one button lays siege.`.replace(/ {2,}/g, ' '),
    offer: true, cls: n === 1 ? `ring:${x.to}` : 'ring', ...(n === 1 ? { place: x.to } : {}), said: `${n === 1 ? `${town} can be surrounded` : `${n} towns can be surrounded`} (MOVE THE ARMY)`,
  };
}

/**
 * The chief's row for ground whose loss ends a war (lastblow.ts), above every other open road, or null. A press opens the
 * page, where a button walks the army in. (Japan, October 1940 to September 1941: THE ROAD TO CHENGTU IS OPEN, "one that
 * stays there goes hungry", month after month, and one corps sent there would have ended the war with China that day.)
 */
export function lastBlowRow(s: Game, f: Front, roads: () => { to: number; from: number }[]): { k: string; t: string; tip: string; said: string; place: number; stays: true } | null {
  // (Where two or three places would end it, the one he plays for next: his aim and this march are then one row.)
  const aim = s.flags['aim:open'] === 1 ? s.flags['aim:at'] : undefined, first = <T extends { to: number }>(l: T[]): T | undefined => l.find((y) => y.to === aim) ?? l[0];
  const own = first(f.goals.filter((y) => y.ends)) ?? first(f.left.filter((y) => y.ends && y.go !== undefined));
  // (An army under HOLD THIS LINE is on no button of the page: the press selects it, and the map marks the ground.)
  let x: { to: number; from: number; ends?: string } | undefined = own;
  // (The newcomer's night of 26 December 2026, Romania in December 1942: "One march ends a war ... right-click Croatia", and the town guard of Zagreb held it: a march there begins a siege.)
  const shut = (at: number): boolean => { const v = townSiege(s, at); return !!v && (v.inside !== 0 || v.guard > 0); };
  if (!x) x = first(roads().filter((y) => !shut(y.to)).flatMap((y) => { const ends = lastBlow(s, s.human!, y.to); return ends ? [{ ...y, ends }] : []; }));
  if (!x?.ends) return null;
  const r = s.regions[x.to], from = s.regions[x.from], foe = theName(s.nations[x.ends]), long = `${r.name.toUpperCase()} ENDS THE WAR WITH ${foe.toUpperCase()}`;
  return {
    k: own ? 'page:moves' : `siege:${from.id}`, t: long.length <= 34 ? long : 'ONE MARCH ENDS A WAR', place: r.id, stays: true, said: `one march to ${r.name} ends the war with ${foe}`,
    tip: `No enemy army stands at ${r.name}, beside your army at ${from.name}. ${endsSaid(s, x.ends)} ${own ? 'Click to open MOVE THE ARMY: a button there walks your troops in.' : `Click to select that army, then right-click ${r.name}.`}`,
  };
}

/** The press that tells every waiting army at the front with nothing worth doing to hold: for this page and for YOUR FORCES. */
export function idleButton(s: Game, up: boolean, f: Front = frontNow(s)): PageButton[] {
  const n = f.idle.length, one = n === 1;
  if (!n || !up) return [];
  return [{
    label: `HOLD ${n} ${one ? 'ARMY' : 'ARMIES'} WITH NOTHING TO DO`, act: 'postidle', ok: true,
    tip: `${one ? 'One army at the front has' : `${n} armies at the front have`} no attack of 40% or better, no open ground beside ${one ? 'it' : 'them'} and no danger near. ${one ? 'It holds its line and asks' : 'They hold their lines and ask'} for no more orders, until an attack from there looks fair, ground beside ${one ? 'it' : 'them'} lies open, an enemy army comes close or the front has moved on: then ${one ? 'it waits' : 'they wait'} for you again.`,
  }];
}

/** The page's buttons for its head: TAKE 6 OPEN PROVINCES and HOLD 19 ARMIES WITH NOTHING TO DO, each only while it would do something. `hold`: whether the game offers HOLD THIS LINE. */
export function openTop(s: Game, up: boolean, hold = true, f: Front = frontNow(s)): PageButton[] {
  return [...ringButton(s, up, f), ...takeButton(s, up, f), ...(hold ? idleButton(s, up, f) : [])];
}

/** The page's sections: what the last press came to, the open ground, and the armies with nothing worth doing. `near`: the places a stronger enemy stands beside (arrived.ts). */
export function openSections(s: Game, up: boolean, f: Front = frontNow(s), near: ReadonlySet<number> = new Set()): RoomPage['sections'] {
  const out: RoomPage['sections'] = [];
  const line = (title: string, lines: string[]): PageRow => ({ nat: '', title, lines, buttons: [] });
  const done = walked && walked.s === s && walked.turn === s.turn ? walked.lines : [];
  const n = f.goals.length, shown = f.goals.slice(0, ROWS), left = f.left.slice(0, LEFT_ROWS), more = f.left.length - left.length;
  if (n || f.left.length || done.length) {
    out.push({
      heading: `OPEN GROUND${n ? `  \u00B7  ${n} PROVINCE${n === 1 ? '' : 'S'}` : ''}`,
      text: [...done, n ? 'Enemy ground beside your armies where nobody is seen. One army goes to each; the rest of it stays where an enemy could come in behind, or where the ground leads no further.' : done.length ? 'No more open ground this month.' : ''].filter(Boolean).join('\n'),
      rows: [
        ...shown.map((x) => goalRow(s, up, x)),
        ...(n > shown.length ? [line(`${n - shown.length} more`, [`${names(s, f.goals.slice(ROWS).map((x) => x.to), 6)}.`])] : []),
        ...left.map((x) => leftRow(s, up, x)),
        ...(more > 0 ? [line(`${more} more left alone`, [`${names(s, f.left.slice(LEFT_ROWS).map((x) => x.to), 6)}.`])] : []),
      ],
    });
  }
  if (f.rings.length) {
    out.push({
      heading: `TOWNS TO SURROUND  \u00B7  ${f.rings.length} TOWN${f.rings.length === 1 ? '' : 'S'}`,
      text: 'Enemy towns beside your armies with nobody in the country round them: their army has gone inside, or only the town guard is left. March up, and the siege begins.',
      rows: f.rings.slice(0, ROWS).map((x) => ringRow(s, up, x)),
    });
  }
  // (The second night of whole campaigns, 26 December 2026: the list had A STRONGER ENEMY BESIDE IZMIR, 92 chances in a
  // hundred to lose it, and this section said "no danger near" of the army there.)
  const far = (ids: number[]): number[] => ids.filter((j) => !near.has(j)), all = lulled(s), held = far(all), idle = far(f.idle), back = lullsBack(s), pressed = [...new Set([...all, ...f.idle])].filter((j) => near.has(j));
  if (idle.length || held.length || back.length) {
    out.push({
      heading: `NOTHING WORTH DOING${idle.length ? `  \u00B7  ${idle.length} ${idle.length === 1 ? 'ARMY' : 'ARMIES'}` : ''}`,
      text: 'No attack with a chance of 40% or better, no open ground beside them, and no danger near.',
      rows: [
        ...(idle.length ? [line(`${cap(armies(idle.length))} still ${idle.length === 1 ? 'asks' : 'ask'} for orders`, [`At ${names(s, idle, 8)}.`])] : []),
        ...(held.length ? [line(`${cap(armies(held.length))} ${held.length === 1 ? 'holds its line' : 'hold their lines'} until something changes`, [`At ${names(s, held, 8)}.`])] : []),
        ...(back.length ? [line(`${cap(armies(back.length))} came back this month`, [`At ${names(s, back, 8)}: an attack looks fair there now, ground lies open, or an enemy army has come close.`])] : []),
      ],
    });
  }
  if (pressed.length) {
    const one = pressed.length === 1;
    out.push({
      heading: `A STRONGER ENEMY BESIDE ${one ? s.regions[pressed[0]].name.toUpperCase() : `${pressed.length} ARMIES`}`, text: '',
      rows: [line(`${cap(armies(pressed.length))} may be driven out`, [`At ${names(s, pressed, 8)}. No attack from there is worth making. Dig in, bring up more troops, or fall back before the enemy comes.`])],
    });
  }
  return out;
}

/** This half as moves-page.ts puts it on the page after the reserves: its buttons, its sections, and its words for the page's head. */
export function openHalf(s: Game, up: boolean, hold = true, near: ReadonlySet<number> = new Set()): { top: PageButton[]; sections: RoomPage['sections']; head: string } {
  if (!s.human || !s.nations[s.human]?.alive) return { top: [], sections: [], head: '' };
  const f = frontNow(s), n = worthTelling(s, f).length || f.goals.length, rings = sureRings(f);
  const ring = !rings.length ? '' : rings.length === 1 ? `${townOf(s, rings[0])} can be surrounded` : `${rings.length} towns can be surrounded`;
  return { top: openTop(s, up, hold, f), sections: openSections(s, up, f, near), head: [ring, n ? `${n === 1 ? 'One province lies' : `${n} provinces lie`} open` : ''].filter(Boolean).join('. ') };
}

/** What the bridge's `take` answers, as far as this needs it: whether the place fell, what still holds it, how many marched, and its sentence. */
export interface Walked { fell: boolean; stands: string; marched: number; note: string }

/**
 * MARCH INTO OPEN GROUND, for every sure goal or for one province, also one the staff leaves alone (leftRow): each army sent by `take`, the order a right-click on
 * the map gives. What came of it is the answer's sentence, and stays on the page for the month.
 */
export function walkIn(s: Game, which: string, take: (ids: number[], to: number) => Walked): { ok: boolean; note: string } {
  const f = frontNow(s, undefined, true), at = Number(which), against = f.left.filter((x) => x.to === at && x.go !== undefined).map((x) => ({ to: x.to, go: [x.go!] }));
  const goals: { to: number; go: number[] }[] = which === 'all' ? sure(f) : [...f.goals.filter((x) => x.to === at), ...against];
  if (!goals.length) return { ok: false, note: which === 'all' ? 'No ground beside your armies lies open now.' : 'That ground does not lie open to your armies now.' };
  const won: number[] = [], met: string[] = [], not: number[] = [];
  for (const x of goals) {
    const res = take(x.go, x.to);
    if (res.fell) won.push(x.to); else if (res.marched) met.push(res.note || `Your army has marched up to ${s.regions[x.to].name}.`); else not.push(x.to);
  }
  const lines = [
    won.length ? `${won.length === 1 ? 'One province' : `${won.length} provinces`} taken: ${names(s, won, 8)}.` : '',
    ...met.map((t) => `Somebody was there after all. ${t}`),
    not.length ? `Nobody could get into ${names(s, not, 8)} any more.` : '',
  ].filter(Boolean);
  const was = walked && walked.s === s && walked.turn === s.turn ? walked.lines : [];
  walked = { s, turn: s.turn, lines: [...was, ...lines] };
  return { ok: won.length + met.length > 0, note: lines.join(' ') };
}

/** HOLD ... WITH NOTHING TO DO: the order given, and what it means. */
export function holdTheIdle(s: Game): { ok: boolean; note: string } {
  const n = holdIdle(s).length, one = n === 1;
  return {
    ok: n > 0,
    note: !n ? 'No army at the front is waiting with nothing to do.'
      : `${cap(armies(n))} ${one ? 'holds its line' : 'hold their lines'} now and ${one ? 'asks' : 'ask'} for no more orders. ${one ? 'It comes' : 'Each comes'} back by itself when an attack from there looks fair, ground beside it lies open, an enemy army comes close or the front has moved on.`,
  };
}

/**
 * The same order given once for every month (the playtest of 25 December 2026: of the chores of a month at the front this is the
 * one the staff left over, 19 months of 24 as China and 17 as the Soviet Union). As each month opens, after the marches and
 * the corps sent up, it does what the button would do then; the armies come back by themselves as they do from the button.
 */
export const holdKept = (g: Game): boolean => g.flags[`holdk:${g.human}`] === 1;
/** What that order does as his month opens: the provinces whose armies it told to hold. */
export const holdMonth = (g: Game): number[] => (g.human && holdKept(g) ? holdIdle(g) : []);
/** Its row under EVERY MONTH. */
export function everyMonthHold(g: Game, me: string, up: boolean): PageRow {
  const on = holdKept(g);
  return {
    nat: me, title: on ? 'Armies at the front with nothing to do hold their lines by themselves' : 'Armies at the front with nothing to do wait for your order',
    lines: [on ? 'As each month opens they are told to hold. Each comes back when an attack from there looks fair, ground beside it lies open or an enemy army comes close.' : `You can say it once: then they are told to hold as each month opens, as HOLD ... WITH NOTHING TO DO does.`],
    buttons: [on ? { label: 'STOP HOLDING THEM', act: 'moves:hold:0', ok: up, tip: up ? 'Takes the order back: from next month such armies wait for you. Those that hold now go on holding until something changes.' : NOT_UP }
      : { label: 'HOLD THEM EVERY MONTH', act: 'moves:hold:1', ok: up, tip: up ? 'Tells those with nothing to do now to hold their lines, and from now on the ones that have nothing to do as each month opens, without another press.' : NOT_UP }],
  };
}
/** A press on that row's button. */
export function keepHolding(g: Game, on: boolean): { ok: boolean; note: string } {
  if (!on) { delete g.flags[`holdk:${g.human}`]; return { ok: true, note: 'From next month armies with nothing to do wait for your order.' }; }
  g.flags[`holdk:${g.human}`] = 1;
  const now = holdTheIdle(g);
  return { ok: true, note: `From now on armies at the front with nothing to do hold their lines as each month opens.${now.ok ? ` ${now.note}` : ''}` };
}

/** Of the ground that lies open, what the list and the page's headline count: what one press takes, and his own towns and works among the rest. */
function worthTelling(s: Game, f: Front): OpenGoal[] {
  return f.goals.filter((x) => { const r = s.regions[x.to]; return !x.risky || (r.owner === s.human && (r.vp > 0 || r.cap || (r.fac ?? 0) > 0)); });
}

/**
 * The chief's row where two provinces or more lie open: click to open the page. Null otherwise, and the row for one stands
 * as it was. It counts what one press takes, and beside that only his own towns and works among the ground the press leaves
 * to him. (The campaign playtest of 25 December 2026: the row stood 19, 14 and 16 months running in three British wars, for
 * Gedaref, Tokar and Wajir, his own desert with a dozen Italian corps next door, where a press on it took nothing.) `cls`:
 * the press would take none of them. Then it is a standing job like the others, and shares their row on a long list.
 */
export function openGroundRow(s: Game, f: Front): { k: string; t: string; tip: string; offer: boolean; said: string; cls?: string } | null {
  if (f.goals.length < 2) return null;
  const go = sure(f).length, own = (x: OpenGoal): boolean => s.regions[x.to].owner === s.human;
  const told = worthTelling(s, f), n = told.length, one = n === 1;
  if (!n) return null;
  return {
    k: 'page:moves', t: one ? 'A PROVINCE LIES OPEN' : `${n} PROVINCES LIE OPEN`,
    tip: `Nobody is seen at ${names(s, told.map((x) => x.to))}, beside ${one ? 'an army of yours that can still move' : 'armies of yours that can still move'}. Click to open MOVE THE ARMY: ${go > 1 ? 'one button there walks them in, and leaves a guard where an enemy could come in behind' : go ? 'a button there walks an army in, and leaves a guard where an enemy could come in behind' : `your staff would ${one ? 'not walk into it' : 'walk into none of them'} unasked, and says why`}.`,
    // (An offer, unless some of it is his own ground in enemy hands: winning that back is the cure, not an adventure.)
    offer: !told.some(own), said: `${one ? 'a province lies' : `${n} provinces lie`} open (MOVE THE ARMY)`, ...(go ? {} : { cls: 'open' }),
  };
}
