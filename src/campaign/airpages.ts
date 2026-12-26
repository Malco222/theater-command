// The air war as pages: rooms a general panel can draw with no screen of its own (the grand campaign).
//
// A page is a title, a headline, a note, buttons across the top, and sections of rows; each row has lines of
// words and buttons. A button's `act` is either 'open:<page id>', which opens another page, or an action for
// airAct(). The 3D game's bridge hands its page() and act() calls straight to airPage() and airAct().
//
// Pages: 'airfield' (the province selected), 'group:<id>', 'raids', 'raid:<kind>', 'raid:<kind>:<group id>',
// 'plan:<kind>:<target>:<ids joined by dots>', 'scout:<group id>', 'rebase:<group id>', and for the carriers
// 'wings:<fleet id>' (the aircraft one fleet's carriers bring) and 'search:<group id>' (the seas a group could search).
// A raid that has been flown: 'airreport:<report id>' (its report) and 'airreports' (the month's raids, each with its report).
// Actions: 'raid:<kind>:<target>:<ids joined by dots>', 'job:<group id>:<job key>', 'scout:<group id>:<target>',
// 'airbase:<group id>:<region>', 'search:<group id>:<sea>', 'aboard:<group id>:<fleet id>'.
// A carrier wing is sent ashore by 'airbase' (its 'rebase' page lists the fields on the shore where its fleet is),
// and a wing ashore goes back by 'aboard' (its page 'aboard:<group id>' lists the fleets with deck room for it).
// A carrier wing is an air group: 'group:<its id>' is its page, and the kinds 'fleet' (target: a fleet id) and
// 'harbour' (target: a province) are raids like the rest.

import { whatIf } from './look';
import type { AirFleet, AirReport, AirSide, Game } from './types';
import { AIR, airRange, airWar, carrierRules, closeRules, groupAt, hasAirfield, km, overOcean, skyWords } from './air';
import { offers } from './arsenal';
import { orderDoor } from './doorwords';
import { turnToDate } from '../core/ticket';
import { fieldCanBeLaid, isEngineer } from './engineers';
import { atWar, placeName, theName } from './game';
import { SEEN_TWO, skyWon, campaignWhy, raidKindRows, type GroupRow, type RaidKind, type RaidPlan, type RaidTarget } from './airwar';
import {
  airFerryRoutes, airGroupBases, airGroupDecks, airGroupJobs, airfieldAt, fleetView, humanUp, myAirGroups, orderAboard, orderAirBase, orderFerryOff, orderFerryTo, orderGroupJob, orderRaid,
  orderCrews, orderScout, orderSearch, previewRaid, raidCountFor, raidMenu, raidTargetsFor, searchOptionsFor, wingsOfFleet,
} from './turn';
import { FERRY, ferryOn } from './ferry';
import { cratesTip } from './cratedair';
import { FLIP, LITTLE, afterCard, type AfterCard, type FoughtAir } from './airfought';
import { band, raidFogOn } from './airfog';
import { allied } from './game';
import { shipList } from './navy';
import { homeland } from './middleeast';
import { inOrAt, townName } from './towns';
import { BOMBERS, bomberCard, bomberMark, carriesNames, countWord, flownWord, headStart, keptByName, theUnit, tourOf } from './bombers';
import { BUDGET } from './economy';
import { subjectOf } from '../battle/air/names';
import { STAFFPICK, gains, staffPick, staffPickOn, staffPicks, sureChance, topChance, type StaffPick } from './staffpick';
import type { CrewOrder } from './types';

export interface PageButton { label: string; act: string; ok: boolean; tip: string; danger?: boolean }
/** (Release 2) An air group's row may carry its role word, its short form and its earned name as its arm sets it (airwar.ts airWords). */
export interface PageRow { nat: string; title: string; lines: string[]; buttons: PageButton[]; role?: string; short?: string; called?: string }
export interface Page { id: string; title: string; headline: string; note: string; top: PageButton[]; sections: { heading: string; text: string; rows: PageRow[] }[] }
/** What came of something pressed: `open` is the page to show next, `fly` aircraft to draw leaving for their target, `report` the id of the air report just filed (its page is 'airreport:<that id>'). */
export interface AirActResult {
  ok: boolean;
  note: string;
  open?: string;
  /** from is the province the lead group is based in (a carrier wing's port), and fromX, fromY where it took off: its airfield, or its fleet at sea. */
  fly?: { from: number; fromX: number; fromY: number; x: number; y: number; nat: string; bombers: boolean; region: number };
  report?: number;
  /** A raid fought out as an air battle: its after card, written from what the campaign booked. */
  after?: AfterCard;
}

const num = (n: number): string => Math.round(n).toLocaleString('en-US');
const pct = (x: number): string => `${Math.round(x * 100)}%`;
const craft = (x: { ftr: number; bmr: number }): string => [x.ftr >= 1 ? `${num(x.ftr)} fighters` : '', x.bmr >= 1 ? `${num(x.bmr)} bombers` : ''].filter(Boolean).join(', ') || 'no aircraft fit to fly';
const KINDS: RaidKind[] = ['bomb', 'night', 'ground', 'line', 'town', 'superiority', 'strike', 'fleet', 'harbour', 'airfield', 'recon'];
const isKind = (k: string): k is RaidKind => (KINDS as string[]).includes(k);
const ids = (s: string | undefined): number[] => (s ? s.split('.').map(Number).filter((n) => Number.isFinite(n)) : []);
/** Fog on raids (airfog.ts, its switch on): a reconnaissance flight's sight lasts the month flown and the next. */
const SEEN_NOTE = `${SEEN_TWO} Its fighters, its guns and the damage to it are seen too, and remembered after.`;
const BACK: PageButton = { label: 'BACK TO THE AIRFIELD', act: 'open:airfield', ok: true, tip: '' };

/** A group's lines. On its airfield's own page the crowding is said once, in the page's head, so its rows leave it out (the UI director, build 1668). */
export function groupLines(x: GroupRow, crowd = true): string[] {
  return [
    `${craft(x)}${x.command ? `, of ${x.command}` : ''}${x.leader ? `. ${x.leader} commands` : ''}. Reaches ${num(x.range)} km. Readiness ${pct(x.ready)}.${x.pilots ? ` ${x.pilots}` : ''}${x.joined ? ` ${x.joined}` : ''}`,
    `${x.doing}.${crowd && x.crowd < 1 ? ` The airfield is crowded: only ${pct(x.crowd)} of it can fly.` : ''}`,
  ];
}

function airfieldPage(g: Game, region: number): Page | null {
  const c = airfieldAt(g, region);
  if (!c) return null;
  const up = humanUp(g);
  const rows: PageRow[] = c.rows.map((x) => ({
    nat: x.nat, title: x.name, lines: groupLines(x, false),
    ...(x.role ? { role: x.role } : {}), ...(x.short ? { short: x.short } : {}), ...(x.called ? { called: x.called } : {}),
    buttons: x.mine ? [{ label: 'ORDERS', act: `open:group:${x.id}`, ok: true, tip: 'Its standing orders, the raids it can fly, a reconnaissance, or a move to another airfield.' }] : [],
  }));
  return {
    id: 'airfield', title: c.field ? `${c.field.word.toUpperCase()} AT ${c.name.toUpperCase()}` : `NO AIRFIELD ${inOrAt(g.regions[region]).toUpperCase()}`,
    headline: !c.field ? 'No aircraft can be based here' : c.hidden ? 'What flies from here is not known' : rows.length ? `${rows.length} air group${rows.length === 1 ? '' : 's'} based here` : 'No air group is based here',
    // (What a group can do is said where one could be: a place with no airfield says only how to lay one out.)
    note: !c.field ? `${c.note} ${c.build}` : `${c.note} ${c.build} A fighter group patrols its sky, sticks with a bomber group as escort, ${closeRules(g) ? 'flies ground support for the armies, ' : ''}or rests; any group can fly one raid a month, planned from its target.`,
    top: [{ label: 'PLAN A RAID', act: 'open:raids', ok: up, tip: 'Pick the kind of raid, then the target: you see the chance of success and the losses to expect, then choose which groups fly it together.' }, reportsDoor(g)],
    sections: c.field ? [{ heading: 'THE AIR GROUPS', text: rows.length || c.hidden ? '' : `Order aircraft from ${orderDoor()}, or move a group here from another airfield.`, rows }] : [],
  };
}

function groupPage(g: Game, id: number): Page | null {
  const x = myAirGroups(g).find((r) => r.id === id);
  if (!x) return null;
  const up = humanUp(g);
  const jobs: PageRow[] = airGroupJobs(g, id).map((j) => ({
    nat: x.nat, title: j.label, lines: [j.forecast, j.why ?? ''].filter(Boolean),
    // (A dim button says why: the order it has now, a reason from the rules, or that it is not the player's month.)
    buttons: [{ label: j.on ? 'ITS ORDERS NOW' : 'GIVE THIS ORDER', act: `job:${id}:${j.key}`, ok: up && !j.on && !j.why, tip: j.on ? 'This is its standing order now. Give it one of the others to change it.' : j.why ?? (up ? '' : 'It is not your month.') }],
  }));
  // (The menu's own reason, only for a kind with nothing in this group's reach: where there is something it has none to give.)
  const why = (kind: RaidKind): string | null => raidMenu(g, kind)[0]?.why ?? null;
  // (A group on a standing campaign by night or by day has no raid of its own: its rows say so, and how to free it,
  // where freeing it would give that kind a target. Finding 4 of 1.5.1.)
  const held = campaignWhy(g, id);
  const raids: PageRow[] = raidKindRows(g).filter((k) => k.key !== 'recon').map((row) => {
    const k = { ...row, key: row.key as RaidKind };
    const n = raidCountFor(g, k.key, id);
    const cannot = x.flew ? 'It has flown its raid this month.' : n ? null : why(k.key) ?? (x.kind === 'ftr' && (k.key === 'night') ? 'Fighters do not fly with the night bombers.' : (held && heldWhy(g, k.key, id)) ?? 'Nothing in its reach.');
    return { nat: x.nat, title: k.label, lines: [k.blurb, cannot ?? `${n} target${n === 1 ? '' : 's'} in its reach.`], buttons: [{ label: 'PICK A TARGET', act: `open:raid:${k.key}:${id}`, ok: up && !cannot, tip: cannot ?? '' }] };
  });
  const deck = x.ship >= 0;
  const top: PageButton[] = [
    deck ? { label: 'BACK TO THE FLEET', act: `open:wings:${x.ship}`, ok: true, tip: '' } : BACK,
    { label: 'SCOUT FROM THE AIR', act: `open:scout:${id}`, ok: up && !x.scouted, tip: x.scouted ? 'It has flown its reconnaissance this month.' : raidFogOn(g) ? SEEN_TWO : 'A few aircraft photograph one province: its armies are seen whole until the month ends.' },
  ];
  if (carrierRules(g)) top.push({ label: 'SEARCH A SEA', act: `open:search:${id}`, ok: up && !x.scouted, tip: x.scouted ? 'It has flown its reconnaissance this month.' : 'A few aircraft quarter one sea for the month: enemy ships there may be reported, or identified. A fleet has to be found before it can be struck.' });
  if (!deck) top.push({ label: 'MOVE TO ANOTHER AIRFIELD', act: `open:rebase:${id}`, ok: up, tip: 'Settling in costs it some readiness for a month.' });
  // (Release 2, the crews' page behind its switch) A bomber group kept by name: its bombers and their crews' tours.
  const fleet = g.airFleets.find((f) => f.id === id);
  if (fleet && crewsShown(g, fleet)) top.push({ label: 'THE CREWS', act: `open:crews:${id}`, ok: true, tip: `Its bombers by name, the ${flownWord(fleet.nat)}s each has flown, and how near each crew is to the end of its tour.` });
  // On its way to another field by stages (release 2, ferry.ts): it can be called off, and stays where it has got to.
  if (x.way) top.push({ label: 'CALL IT OFF', act: `ferryoff:${id}`, ok: up, tip: `It stays at ${x.baseName}, the field it has reached, and is back in the fight.` });
  // A carrier wing's own order (ruling 175(b)): ashore from its fleet, or back aboard. With one place to go the button gives the order; with several it opens the list.
  const mv = x.wingMove;
  if (mv?.order === 'ashore') {
    const to = airGroupBases(g, id).filter((b) => !b.why);
    top.push({ label: 'FLY ASHORE', act: to.length === 1 ? `airbase:${id}:${to[0].region}` : `open:rebase:${id}`, ok: up && !mv.why, tip: mv.why ?? `${to.length === 1 ? `To the airfield at ${placeName(to[0].name)}. ` : ''}${mv.price}` });
  }
  if (mv?.order === 'aboard') {
    const to = airGroupDecks(g, id).filter((d) => !d.why);
    top.push({ label: 'BACK ABOARD', act: to.length === 1 ? `aboard:${id}:${to[0].fleet}` : `open:aboard:${id}`, ok: up && !mv.why, tip: mv.why ?? `${to.length === 1 ? `To ${theUnit(to[0].name)}, ${to[0].where}. ` : ''}${mv.price}` });
  }
  return {
    id: `group:${id}`, title: x.name.toUpperCase(), headline: `${craft(x)} ${deck ? 'aboard' : x.ashore >= 0 ? 'ashore at' : 'at'} ${deck ? theUnit(x.baseName) : placeName(x.baseName)}`,
    note: `${x.schools ? `${x.schools} ` : ''}${groupLines(x).join(' ')}${x.ashore >= 0 ? ` A carrier wing${x.fleetName ? ` of ${theUnit(x.fleetName)}` : ''}, ordered ashore: while it is here its carriers fight as empty carriers.` : ''}`,
    top,
    sections: [{ heading: 'STANDING ORDERS', text: 'What it does between raids.', rows: jobs }, { heading: 'RAIDS', text: 'One raid a month. A raid is flown the moment you order it, and the group is away until next month.', rows: raids }],
  };
}

function raidsPage(g: Game, region: number): Page | null {
  const menu = raidMenu(g);
  if (!menu.length) return null;
  const up = humanUp(g);
  // (The page opens from a raid's report and from YOUR FORCES too, with no airfield picked on the map to go back to.)
  const back = airfieldAt(g, region)?.field ? BACK : { label: 'BACK TO YOUR FORCES', act: 'open:forces', ok: true, tip: '' };
  return {
    id: 'raids', title: 'PLAN A RAID', headline: 'Pick the kind of raid, then its target',
    note: 'You pick the target and see the chance of success and the losses to expect. Then you choose which groups fly it, from one airfield or several: bombers that meet up lose fewer of their number, and fighters in range go with them.',
    top: [back, reportsDoor(g)],
    sections: [...(staffPickOn(g) && menu.some((k) => k.targets > 0 && k.key !== 'recon') ? [staffSection(g, staffPicks(g), up)] : []), { heading: 'KINDS OF RAID', text: '', rows: menu.map((k) => ({ nat: '', title: k.label, lines: [k.blurb, k.why ?? `${k.targets} target${k.targets === 1 ? '' : 's'} in reach this month.`], buttons: [{ label: 'PICK A TARGET', act: `open:raid:${k.key}`, ok: up && !k.why, tip: k.why ?? '' }] })) }],
  };
}

// (A card with its own name for its chance, airwar.ts FIELD_VERDICT, says the name and the figure: the name is the verdict's meaning.)
const lossLine = (p: RaidPlan): string => (p.fog && !p.fog.live ? fogLossLine(p, p.fog) : `${p.measure ? `${p.measure}: ${pct(p.success)}` : `Chance of success ${pct(p.success)}: ${p.verdict.toLowerCase()}`}. Likely losses: ${[p.bombers ? `${num(p.bomberLossN)} of ${num(p.bombers)} bombers (${pct(p.bomberLoss)})` : '', p.fighters ? `${num(p.fighterLossN)} of ${num(p.fighters)} fighters` : ''].filter(Boolean).join(', ') || 'none'}${p.foeLossN ? `, for about ${num(p.foeLossN)} enemy fighter${num(p.foeLossN) === '1' ? '' : 's'}` : ''}.`);

/** Fog on raids (airfog.ts, its switch on): out of sight the same line gives each figure as a band, low end to high. */
const fogLossLine = (p: RaidPlan, f: NonNullable<RaidPlan['fog']>): string =>
  `${p.measure ?? 'Chance of success'} ${band(f.success[0], f.success[1])}, not scouted. Likely losses: ${[p.bombers ? `${band(f.bomberLossN[0], f.bomberLossN[1], false)} of ${num(p.bombers)} bombers (${band(f.loss[0], f.loss[1])})` : '', p.fighters ? `${band(f.fighterLossN[0], f.fighterLossN[1], false)} of ${num(p.fighters)} fighters` : ''].filter(Boolean).join(', ') || 'none'}.`;

const STAFF_SAYS = 'YOUR STAFF SUGGESTS';
/** "The 352nd Fighter Group", "A, B and C", "A, B, C and 9 more groups": who flies a raid the staff suggests. */
const whoGoes = (p: RaidPlan): string => {
  const names = p.seats.filter((s) => s.picked).map((s) => subjectOf(s.name).whom), more = names.length - 3;
  const said = more > 1 ? [...names.slice(0, 3), `${more} more groups`] : names;
  return said.length < 2 ? said.join('') : `${said.slice(0, -1).join(', ')} and ${said[said.length - 1]}`;
};
/** (Release 2, staffpick.ts.) A raid the staff would fly, as a row: its button opens the raid's card with the groups it needs. */
function staffRow(g: Game, x: { target: RaidTarget; plan: RaidPlan }, up: boolean, title: string): PageRow {
  const { target: t, plan: p } = x;
  return {
    nat: t.holder, title,
    lines: [`${t.far[0].toUpperCase()}${t.far.slice(1)}. ${t.what ? `${t.what[0].toUpperCase()}${t.what.slice(1)}.` : ''}`, `With ${whoGoes(p)}: ${lossLine(p)}`, ...p.effects.slice(0, 1)],
    buttons: [{ label: 'PLAN THIS RAID', act: `open:plan:${p.kind}:${t.id}:${p.picked.join('.')}`, ok: up, tip: 'Opens the raid\'s card with these groups picked. Nothing flies until you give the order there.' }],
  };
}
/** The head of the page PLAN A RAID: the best raids of all kinds, or that none is worth its losses this month. */
function staffSection(g: Game, picks: StaffPick[], up: boolean): Page['sections'][number] {
  return {
    heading: STAFF_SAYS,
    text: picks.length ? '' : 'No raid in reach is worth its losses this month. Wait until more of your aircraft are ready, or move them nearer the enemy.',
    rows: picks.map((x) => staffRow(g, x.pick!, up, x.pick!.plan.title)),
  };
}
/** The head of one kind's targets: the one worth flying, or what the best of them comes to and, for the bombers, whether the other half of the day is better. */
function staffHead(g: Game, x: StaffPick, group: number, up: boolean): Page['sections'] {
  if (!x.best) return [];
  if (x.pick) {
    const few = x.of < 2;
    return [{ heading: STAFF_SAYS, text: few ? '' : `Of the ${x.of} targets in reach, this one wins the most for what it should cost.`, rows: [staffRow(g, x.pick, up, x.pick.target.name)] }];
  }
  const p = x.best.plan, t = x.best.target, hidden = !!p.fog && !p.fog.live, chance = hidden ? band(p.fog!.success[0], p.fog!.success[1]) : pct(p.success);
  // (A place nobody has scouted, whose chance may be good: a flight that photographs it shows it whole this month.)
  const look = hidden && gains(p) && sureChance(p) < STAFFPICK.least && topChance(p) >= STAFFPICK.least && raidTargetsFor(g, 'recon').some((r) => r.id === t.id) ? previewRaid(g, 'recon', t.id) : null;
  if (look && !look.why) return [{
    heading: STAFF_SAYS, text: `None of these is a safe choice yet. The best may be ${t.name}, and nobody has scouted it.`,
    rows: [{
      nat: t.holder, title: `Scout ${t.name} first`, lines: [`From what is known the raid's chance is ${chance}. A few aircraft photograph it: its fighters and guns are seen at once, and the raid can fly this month.`],
      buttons: [{ label: 'SEND THE FLIGHT', act: `scout:${look.picked[0]}:${t.id}`, ok: up, tip: '' }],
    }],
  }];
  const swap: RaidKind | null = x.kind === 'bomb' ? 'night' : x.kind === 'night' ? 'bomb' : null;
  const other = swap ? staffPick(g, swap, raidTargetsFor(g, swap, group), group) : null;
  // (A raid that is sure to succeed can still be no use: too few aircraft to do anything there, or more of his own lost.)
  const one = x.of < 2, sure = sureChance(p) >= STAFFPICK.least;
  // ("At Balikpapan", but against a fleet: "at Southern Expeditionary Fleet" stood here until 26 December 2026.)
  const there = x.kind === 'fleet' ? `against ${theUnit(t.name)}` : x.kind === 'strike' ? `in the ${t.name.replace(/^the /i, '')}` : g.regions[t.id]?.name === t.name ? inOrAt(g.regions[t.id]) : `at ${placeName(t.name)}`;
  const none = !gains(p) ? `${one ? 'This raid would do too little to be worth the flight' : 'None of these would do enough to be worth the flight'} this month.`
    : sure ? (one ? `This raid should cost you more aircraft than it costs the enemy, though its chance is ${chance}.` : `None of these is worth its losses this month. The surest, ${there} (${chance}), should cost you more aircraft than it costs the enemy.`)
    : one ? `This raid is not worth its losses this month: its chance is ${chance}.` : `None of these is worth its losses this month. The best chance is ${chance}, ${there}.`;
  return [{
    heading: STAFF_SAYS, text: `${none} ${other?.pick ? `${swap === 'night' ? 'By night' : 'By day'} there is a better raid:` : 'Wait until more of your aircraft are ready, or pick another kind of raid.'}`,
    rows: other?.pick ? [staffRow(g, other.pick, up, other.pick.plan.title)] : [],
  }];
}

/**
 * Every target of a raid as the sections of its page (Brian, 24 November 2026: "you cant bomb germany from london").
 * The list used to stop at the twelve nearest, and from London in 1942 those were all in occupied France and
 * Belgium: no German city could be picked, though the rules have always let bombers fly at any enemy ground in
 * reach, seen or not. Now nothing in reach is left off. Targets on land that lie in more than one country have a
 * section for each country and whoever holds it: for a raid on factories and railways, by day or by night, the
 * enemy's own ground first and then the ground he holds; for every other raid the nearest country first. Inside
 * a section the nearest target is first, as it always was. One country, or targets at sea, is one list as before.
 */
function targetSections(g: Game, kind: RaidKind, all: RaidTarget[], row: (t: RaidTarget) => PageRow, none: string, word = 'TARGET'): Page['sections'] {
  if (!all.length) return [{ heading: 'TARGETS', text: none, rows: [] }];
  const by = all.every((t) => !t.sea && g.regions[t.id]) ? countrySections(g, all, (t) => t.id, (t) => t.holder, row, word, kind === 'bomb' || kind === 'night') : null;
  return by ?? [{ heading: 'TARGETS', text: '', rows: all.map(row) }];
}

/** Provinces gathered by country and whoever holds it, in the order the list first reaches each, each keeping the list's own order. */
function countryGroups<T>(g: Game, all: T[], at: (t: T) => number, holderOf: (t: T) => string): { owner: string; holder: string; list: T[] }[] {
  const groups: { owner: string; holder: string; list: T[] }[] = [];
  for (const t of all) {
    const holder = holderOf(t), owner = g.regions[at(t)].owner || holder;
    const x = groups.find((y) => y.owner === owner && y.holder === holder);
    if (x) x.list.push(t); else groups.push({ owner, holder, list: [t] });
  }
  return groups;
}

/**
 * Provinces as a section for each country and whoever holds it, in the order the list has them, each section keeping
 * the list's own order (`ownFirst`: a country held by its own nation first). Null where they all lie in one.
 */
function countrySections<T>(g: Game, all: T[], at: (t: T) => number, holderOf: (t: T) => string, row: (t: T) => PageRow, word: string, ownFirst: boolean): Page['sections'] | null {
  const groups = countryGroups(g, all, at, holderOf);
  if (groups.length < 2) return null;
  // (the sort is stable: among the enemy's own countries, and among the lands he holds, the nearest stays first)
  if (ownFirst) groups.sort((a, b) => Number(b.owner === b.holder) - Number(a.owner === a.holder));
  const name = (n: string): string => (g.nations[n]?.name ?? n).toUpperCase();
  return groups.map((x) => ({
    heading: `${x.owner === x.holder ? name(x.owner) : `${name(x.owner)}, HELD BY ${name(x.holder)}`}  \u00B7  ${x.list.length} ${word}${x.list.length === 1 ? '' : 'S'}`,
    text: '', rows: x.list.map(row),
  }));
}

/**
 * The player's own province, nearest the enemy, where an engineer corps could lay out an airfield (the rule of
 * engineers.ts) and from which enemy ground would lie within the longest reach of his aircraft (airRange, km): its
 * name, or null where there is none (finding 13 of 1.5.1; the UI director's words of 25 November 2026, 05:10Z). Only
 * the groups that could fly a raid this month are weighed, and only `group` where the page is one group's.
 */
function fieldToLay(g: Game, group: number): string | null {
  const me = g.human;
  if (!me) return null;
  const fleets = g.airFleets.filter((f) => f.nat === me && f.ftr + f.bmr > 0 && f.flew !== g.turn && f.mission === 'support' && (group < 0 || f.id === group));
  const reach = fleets.reduce((m, f) => { const R = airRange(f, g); return Math.max(m, f.bmr > 0 ? R.bmr : 0, f.ftr > 0 ? R.ftr : 0); }, 0);
  const foes = g.regions.filter((r) => atWar(g, me, r.ctrl));
  if (reach <= 0 || !foes.length) return null;
  let best = -1, near = Infinity;
  for (const r of g.regions) {
    if (r.ctrl !== me || hasAirfield(g, r.id) || !fieldCanBeLaid(g, me, r)) continue;
    let d = Infinity;
    for (const e of foes) d = Math.min(d, km(g, r.id, e.id));
    if (d < near) { near = d; best = r.id; }
  }
  return best >= 0 && near <= reach ? g.regions[best].name : null;
}

/**
 * The end of finding 13's line, by whether the player has an engineer corps (the UI director, 25 November 2026,
 * 14:06Z): one in the field, the clause; one on order in the arsenal and not yet raised, the clause and the month it
 * is due, the month the arsenal's order list gives it (15:04Z); none, but the arsenal offers him one (the arsenal's own
 * list, offers()), the clause and where to raise one; and where his nation can never raise one, no clause.
 */
function layBy(g: Game): string {
  const me = g.human!;
  if (g.corps.some((c) => c.nat === me && !c.dead && isEngineer(c))) return ': an engineer corps can lay one there.';
  const etas = g.nations[me].queue.filter((b) => b.what === 'corps' && b.kind === 'eng').map((b) => b.eta).sort((a, b) => a - b);
  // (Two or more on order, the UI director's final read of 15:42Z: how many, and the month the first is due.)
  if (etas.length > 1) return `: an engineer corps can lay one there. You have ${etas.length} on order in ${orderDoor()}, the first due ${turnToDate(etas[0]).label}.`;
  if (etas.length === 1) return `: an engineer corps can lay one there. You have one on order in ${orderDoor()}, due ${turnToDate(etas[0]).label}.`;
  if (offers(g, me).some((o) => o.key === 'corps:eng')) return `: an engineer corps can lay one there. You have none: raise one in ${orderDoor()}.`;
  return '.';
}

/** True when no kind of raid has a target in reach of any of the player's groups. */
const reachNothing = (g: Game): boolean => raidKindRows(g).every((k) => raidCountFor(g, k.key as RaidKind) === 0);

/**
 * The targets of a kind a group would have, were it taken out of its standing campaign ('Support the armies'). A
 * reading only: the saved group is never written to.
 */
function reachOnceFreed(g: Game, kind: RaidKind, id: number): number {
  const i = g.airFleets.findIndex((x) => x.id === id);
  if (i < 0) return 0;
  const f = g.airFleets[i];
  // (A copy of the group, freed, stands in its place in the list while the targets are read; the group itself is put
  // back after, untouched, so that the save is byte for byte as it was, its keys in their order.)
  const free: AirFleet = { ...f, mission: 'support', target: -1 };
  delete free.escorts; delete free.close;
  g.airFleets[i] = free;
  try {
    return whatIf(() => raidCountFor(g, kind, id));
  } finally {
    g.airFleets[i] = f;
  }
}

/** The campaign's way out (campaignWhy) for a group's page or targets page of one kind: only where freeing the group would give that kind a target. */
const heldWhy = (g: Game, kind: RaidKind, id: number): string | null => {
  const why = campaignWhy(g, id);
  return why && reachOnceFreed(g, kind, id) > 0 ? why : null;
};

function targetsPage(g: Game, kind: RaidKind, group: number): Page | null {
  const k = raidKindRows(g).find((x) => x.key === kind);
  if (!k) return null;
  const up = humanUp(g);
  const lead = group >= 0 ? [group] : undefined;
  const all = raidTargetsFor(g, kind, group);
  // (Release 2, staffpick.ts: the staff weighs the same cards, each once.)
  const plans = new Map<number, RaidPlan>();
  const head = all.length && kind !== 'recon' && staffPickOn(g) ? staffHead(g, staffPick(g, kind, all, group, plans), group, up) : [];
  const row = (t: RaidTarget): PageRow => {
    const p = plans.get(t.id) ?? previewRaid(g, kind, t.id, lead, true);
    const lines = [`${t.far[0].toUpperCase()}${t.far.slice(1)}. ${t.what ? `${t.what[0].toUpperCase()}${t.what.slice(1)}.` : ''} ${t.groups} of your groups could fly it.`];
    if (p.why) lines.push(p.why);
    // (What a flight shows is the same at every place: it is said once, over the list, where it stood in each of a hundred rows.)
    else if (kind === 'recon') lines.push(`${p.verdict}.`);
    else lines.push(`With ${staffPickOn(g) ? whoGoes(p) : p.seats.filter((s) => s.picked).map((s) => s.name).join(', ')}: ${lossLine(p)}`, ...p.effects.slice(0, 1).map((e) => e.replace(` ${skyWon()}`, '')));
    const act = kind === 'recon' ? `scout:${p.picked[0]}:${t.id}` : `open:plan:${kind}:${t.id}:${p.picked.join('.')}`;
    return { nat: t.holder, title: t.name, lines, buttons: [{ label: kind === 'recon' ? 'SEND THE FLIGHT' : 'PLAN THIS RAID', act, ok: up && !p.why, tip: p.why ?? (kind === 'recon' ? '' : 'Choose which groups fly it, and see what meeting up is worth, before you give the order.') }] };
  };
  const none = kind === 'fleet' ? 'No enemy fleet at sea has been found within reach. Search a sea from a group\'s page, or send a fleet to look: a fleet has to be found before it can be struck.' : kind === 'harbour' ? 'No enemy warships lie in a harbour within reach.' : kind === 'town' ? 'No enemy town that your armies stand round or beside is within reach of a bomber group that can still fly.' : 'Move a group to an airfield nearer the enemy, or wait until one that has flown is back.';
  // (A group held by its standing campaign is told why it has none, and how to free it: finding 4 of 1.5.1. Only
  // where freeing it would give it a target of this kind; otherwise the page says what it said before.)
  const held = !all.length && group >= 0 ? heldWhy(g, kind, group) : null;
  const sections = targetSections(g, kind, all, row, held ?? none);
  // (With nothing in reach of any group, the province a field would put the enemy in reach from: finding 13 of 1.5.1.
  // Only where no kind of raid has a target in reach of any of his groups: where his aircraft already reach the enemy
  // for another kind, the page says what it said before.)
  const lay = all.length || held || kind === 'fleet' || kind === 'harbour' || kind === 'town' || kind === 'strike' || kind === 'recon' || !reachNothing(g) ? null : fieldToLay(g, group);
  return {
    id: group >= 0 ? `raid:${kind}:${group}` : `raid:${kind}`, title: k.label.toUpperCase(),
    headline: all.length ? `${all.length} target${all.length === 1 ? '' : 's'} in reach, ${sections.length > 1 ? 'by country' : 'nearest first'}`
      : lay ? `No target is in reach. Your aircraft could reach the enemy from ${placeName(lay)} if it had an airfield${layBy(g)}` : 'No target is in reach',
    note: kind === 'recon' && raidFogOn(g) ? SEEN_NOTE : kind === 'superiority' && all.length ? `${k.blurb} ${skyWon()}` : k.blurb, top: [{ label: 'BACK', act: group >= 0 ? `open:group:${group}` : 'open:raids', ok: true, tip: '' }],
    sections: [...head, ...sections],
  };
}

function planPage(g: Game, kind: RaidKind, target: number, picked: number[]): Page | null {
  if (kind === 'recon') return null;
  const p = previewRaid(g, kind, target, picked);
  const up = humanUp(g);
  const link = (list: number[]): string => `open:plan:${kind}:${target}:${list.join('.')}`;
  const seat = (s: RaidPlan['seats'][number]): PageRow => ({
    nat: g.human ?? '', title: s.name,
    lines: [`${num(s.aircraft)} ${s.kind === 'ftr' ? 'fighters' : s.kind === 'bmr' ? 'bombers' : 'aircraft'} ${s.ship >= 0 ? 'aboard' : 'at'} ${s.ship >= 0 ? theUnit(s.baseName) : placeName(s.baseName)}. ${s.why ?? `${s.note[0].toUpperCase()}${s.note.slice(1)}.`}${s.locked ? ' It goes because it is ordered to stick with its bombers.' : ''}`],
    buttons: s.why ? [] : s.picked
      ? [{ label: 'LEAVE IT OUT', act: link(p.picked.filter((id) => id !== s.id)), ok: !s.locked, tip: s.locked ? 'Change its standing order to take it off escort.' : '' }]
      : [{ label: 'ADD IT TO THE RAID', act: link([...p.picked, s.id]), ok: true, tip: s.kind === 'ftr' ? 'It goes as escort, and leaves its patrol for the rest of the month.' : 'Bombers that meet up lose fewer of their number.' }],
  });
  const going = p.seats.filter((s) => s.picked), could = p.seats.filter((s) => !s.picked && !s.why), cannot = p.seats.filter((s) => s.why);
  return {
    id: `plan:${kind}:${target}:${p.picked.join('.')}`, title: p.title.toUpperCase(),
    // (Fog on raids: out of sight the forecast is a band, so the headline gives the band its note gives, not the high end alone.)
    headline: p.why ?? (p.fog && !p.fog.live ? `${p.measure ?? 'Chance of success'} ${band(p.fog.success[0], p.fog.success[1])}: not scouted` : `${p.verdict}: ${pct(p.success)}`),
    note: p.why ? '' : [lossLine(p), ...p.effects, p.tooFew ?? '', p.massed, p.offPatrol].filter(Boolean).join(' '),
    top: [
      { label: 'FLY THE RAID', act: `raid:${kind}:${target}:${p.picked.join('.')}`, ok: up && !p.why, tip: p.why ?? 'Flown at once. Every group that goes is away for the rest of the month.' },
      { label: 'ANOTHER TARGET', act: `open:raid:${kind}`, ok: true, tip: '' },
    ],
    sections: [
      { heading: 'FLYING THE RAID', text: going.length ? '' : 'No group is picked.', rows: going.map(seat) },
      // (Release 2, a raid on troops with the strafers' rule on, the UI director's words of 15:04Z: at the foot of the
      // raid's forces, the groups likely to go down, a row each under the muted line; or the line for none. No colour:
      // the rows carry no nation, so no flag or picture is set on them.)
      ...(p.strafe && !p.why ? [{ heading: p.strafe.heading, text: p.strafe.names.length ? p.strafe.note : p.strafe.none, rows: p.strafe.names.map((n): PageRow => ({ nat: '', title: n, lines: [], buttons: [] })) }] : []),
      { heading: 'COULD JOIN IT', text: could.length ? '' : 'No other group can reach it this month.', rows: could.map(seat) },
      // (Fog on raids: what the side knows of the target's defences, and the forecast's band.)
      ...(p.fog && !p.why ? [{ heading: 'WHAT IS KNOWN OF ITS DEFENCES', text: [p.fog.fighters, p.fog.guns, p.fog.damage, p.fog.band].filter(Boolean).join('\n'), rows: [] as PageRow[] }] : []),
      { heading: 'RISING TO MEET THEM', text: p.fog && !p.fog.live ? (p.meets.length ? 'Only the groups whose airfields are in sight are named: more may come.' : 'No enemy fighter is known for sure to be in reach. Scout it to see what is there.') : p.meets.length ? '' : 'No enemy fighters are in reach.', rows: p.meets.map((m) => ({ nat: m.nat, title: m.name, lines: [`${num(m.ftr)} fighters ${m.afloat ? 'aboard the' : 'at'} ${m.afloat ? m.baseName : placeName(m.baseName)}: about ${num(m.able)} can meet the raid.`], buttons: [] })) },
      { heading: 'THE BATTLE TICKET', text: ticketText(g, p.lines, kind === 'fleet' || kind === 'strike' ? -1 : target, false), rows: [] },
      { heading: 'CANNOT GO', text: '', rows: cannot.slice(0, 8).map(seat) },
    ].filter((s) => s.rows.length || s.text),
  };
}

function scoutPage(g: Game, id: number): Page | null {
  const x = myAirGroups(g).find((r) => r.id === id);
  if (!x) return null;
  const up = humanUp(g);
  const all = raidTargetsFor(g, 'recon', id);
  const row = (t: RaidTarget): PageRow => {
    const p = previewRaid(g, 'recon', t.id, [id]);
    return { nat: t.holder, title: t.name, lines: [`${t.far[0].toUpperCase()}${t.far.slice(1)}. ${t.what}. ${p.verdict}.`], buttons: [{ label: 'SEND THE FLIGHT', act: `scout:${id}:${t.id}`, ok: up, tip: p.effects[0] ?? '' }] };
  };
  // (every province in its reach, by country where there is more than one: targetSections)
  const sections = all.length ? targetSections(g, 'recon', all, row, '', 'PROVINCE') : [{ heading: 'PROVINCES', text: '', rows: [] as PageRow[] }];
  if (sections.length === 1) sections[0].heading = 'PROVINCES';
  return {
    id: `scout:${id}`, title: `A RECONNAISSANCE  ·  ${x.name.toUpperCase()}`, headline: all.length ? `${all.length} province${all.length === 1 ? '' : 's'} it could photograph, ${sections.length > 1 ? 'by country' : 'nearest first'}` : x.scouted ? 'It has flown its reconnaissance this month' : 'Nothing in its reach is hidden',
    note: `${raidFogOn(g) ? SEEN_NOTE : 'A few aircraft photograph one province and the ground beside it: every army there is seen whole until the month ends.'} One flight a month for each group, beside its raid, and it keeps its patrol.`,
    top: [{ label: 'BACK', act: `open:group:${id}`, ok: true, tip: '' }], sections,
  };
}

function rebasePage(g: Game, id: number): Page | null {
  const x = myAirGroups(g).find((r) => r.id === id);
  if (!x) return null;
  const up = humanUp(g);
  // A wing aboard: the airfields on the shore where its fleet is.
  if (x.ship >= 0) {
    const fields: PageRow[] = airGroupBases(g, id).slice(0, 14).map((b) => ({
      nat: g.regions[b.region].ctrl, title: b.name,
      lines: [`${b.word}: serves ${num(b.holds)} aircraft, room for ${num(b.free)} more.${b.why ? ` ${b.why}` : ''}`],
      buttons: [{ label: 'FLY ASHORE HERE', act: `airbase:${id}:${b.region}`, ok: up && !b.why, tip: b.why ?? x.wingMove?.price ?? '' }],
    }));
    return {
      id: `rebase:${id}`, title: `ASHORE  ·  ${x.name.toUpperCase()}`,
      headline: fields.length ? `${fields.length} airfield${fields.length === 1 ? '' : 's'} on the shore where its fleet is` : 'No friendly airfield is in reach of its fleet',
      note: `${x.name} is aboard ${theUnit(x.baseName)}. A wing can fly ashore to the airfield of the harbour its fleet lies in, or from sea to a friendly airfield on that sea. Ashore it is an air group like any other. ${x.wingMove?.why ?? x.wingMove?.price ?? ''}`,
      top: [{ label: 'BACK', act: `open:group:${id}`, ok: true, tip: '' }], sections: [{ heading: 'AIRFIELDS', text: '', rows: fields }],
    };
  }
  const all = airGroupBases(g, id);
  const rows: PageRow[] = all.filter((b) => !b.sea).slice(0, 14).map((b) => ({
    nat: g.regions[b.region].ctrl, title: b.name,
    lines: [`${b.word}, ${num(b.km)} km away: serves ${num(b.holds)} aircraft, room for ${num(b.free)} more.${b.free < x.aircraft ? ' It would be crowded: not all of the group could fly.' : ''}${b.why ? ` ${b.why}` : ''}`],
    buttons: [{ label: 'MOVE HERE', act: `airbase:${id}:${b.region}`, ok: up && !b.why, tip: b.why ?? 'Settling in costs it some readiness for a month.' }],
  }));
  // Across an ocean a group goes by sea (ruling 133(b)): every field it could be shipped to (finding 5 of 1.5.1: the
  // eight nearest left Britain off from the Canal Zone), country by country in the order the list of a raid's targets
  // keeps them, and within each country the fields it could be shipped to now first, then the nearest. No heading for
  // each country in 1.5.2 (tests/america-842.test.ts holds this page to its two sections): the first field of each
  // country's run names the country on its second line, as the target list's heading would, unless the field's own
  // name is the country's (the UI director, 25 November 2026, 05:45Z).
  // (Release 2's page has its own `far`, the fields by stages, below.)
  const bySea = all.filter((b) => b.sea).sort((a, b) => (a.why ? 1 : 0) - (b.why ? 1 : 0) || a.km - b.km);
  const nameOf = (n: string): string => g.nations[n]?.name ?? n;
  const over: PageRow[] = countryGroups(g, bySea, (b) => b.region, (b) => g.regions[b.region].ctrl).flatMap((c) => c.list.map((b, i) => {
    const country = c.owner === c.holder ? nameOf(c.owner) : `${nameOf(c.owner)}, held by ${g.nations[c.holder] ? theName(g.nations[c.holder]) : c.holder}`;
    return {
      nat: g.regions[b.region].ctrl, title: b.name,
      lines: [`${b.word}, ${num(b.km)} km away across the ocean: serves ${num(b.holds)} aircraft, room for ${num(b.free)} more.${b.why ? ` ${b.why}` : ''}`, ...(i === 0 && b.name !== nameOf(c.owner) ? [country] : [])],
      buttons: [{ label: 'SHIP IT HERE', act: `airbase:${id}:${b.region}`, ok: up && !b.why, tip: b.why ?? cratesTip(g, x.nat) }],
    };
  }));
  const sections = [{ heading: 'AIRFIELDS', text: '', rows }];
  // With the switch 'ferry' (release 2, ferry.ts): every other airfield of his side's or his allies', with the way there
  // by stages or crated by sea, the turns it takes and the enemy fighters known on the way. The fields across the ocean
  // are among them, so the old section by sea is not shown beside it. Off, the page is as it was.
  const far = ferryOn(g) ? farRows(g, x, rows.map((r) => r.title)) : [];
  if (far.length) sections.push({ heading: 'FARTHER, BY STAGES', text: `It flies from field to field, up to ${FERRY.perMonth} hops a month, and is out of the fight until it gets there. A closed sky holds it where it is. Where enemy fighters are known within reach of the way it can be caught, and fights.`, rows: far });
  else if (over.length) sections.push({ heading: 'ACROSS THE OCEAN, BY SEA', text: cratesTip(g, x.nat), rows: over });
  // (The Pacific playtest of 24 December 2026: "6 airfields it could move to" over 13 more offered below.) The head
  // counts the second list too, by the name of the section that carries it.
  const more = far.length ? `, and ${far.length} farther off by stages` : over.length ? `, and ${over.length} more across the ocean by sea` : '';
  return {
    id: `rebase:${id}`, title: `A NEW AIRFIELD  ·  ${x.name.toUpperCase()}`, headline: `${rows.length} airfield${rows.length === 1 ? '' : 's'} it could move to, nearest first${more}`,
    note: `${x.name} is based at ${placeName(x.baseName)}. Aircraft can be based only where there is an airfield: engineers lay new ones out, and the treasury enlarges them. A group reaches farther into enemy country from a field nearer the front.`,
    top: [{ label: 'BACK', act: `open:group:${id}`, ok: true, tip: '' }], sections,
  };
}

/** The fields a group could be sent to by stages, those it can reach soonest first (ferry.ts): every one but those it can move to this month. */
function farRows(g: Game, x: GroupRow, direct: string[]): PageRow[] {
  const up = humanUp(g);
  return airFerryRoutes(g, x.id).filter((r) => !direct.includes(r.name))
    .sort((a, b) => (a.how === 'none' ? 1 : 0) - (b.how === 'none' ? 1 : 0) || a.turns - b.turns || a.hops.length - b.hops.length || a.name.localeCompare(b.name))
    .map((r) => ({
      nat: g.regions[r.to].ctrl, title: r.name,
      lines: [r.words, ...(r.hops.length > 1 ? [`The way: ${r.hops.map((h) => `${g.regions[h.to].name} (${num(h.km)} km)`).join(', ')}.`] : r.hops.length ? [`One hop of ${num(r.hops[0].km)} km.`] : [])],
      buttons: [{ label: 'SEND IT THERE', act: `ferry:${x.id}:${r.to}`, ok: up && r.how !== 'none', tip: r.why ?? (r.how === 'sea' ? cratesTip(g, x.nat) : `It sets off at once. Settling in at ${r.name} costs it some readiness for a month.`) }],
    }));
}

/** The fleets a carrier wing ashore could go back aboard. */
function aboardPage(g: Game, id: number): Page | null {
  const x = myAirGroups(g).find((r) => r.id === id);
  if (!x || x.ashore < 0) return null;
  const up = humanUp(g);
  const rows: PageRow[] = airGroupDecks(g, id).slice(0, 14).map((d) => ({
    nat: x.nat, title: d.name,
    lines: [`${d.where[0].toUpperCase()}${d.where.slice(1)}: deck room standing empty for ${num(d.room)} ${x.kind === 'ftr' ? 'fighters' : 'strike aircraft'}.${d.why ? ` ${d.why}` : ''}`],
    buttons: [{ label: 'GO ABOARD', act: `aboard:${id}:${d.fleet}`, ok: up && !d.why, tip: d.why ?? x.wingMove?.price ?? '' }],
  }));
  return {
    id: `aboard:${id}`, title: `BACK ABOARD  ·  ${x.name.toUpperCase()}`,
    headline: rows.length ? `${rows.length} fleet${rows.length === 1 ? '' : 's'} with deck room for it` : 'No carrier has deck room standing empty for it',
    note: `${x.name} is ashore at ${placeName(x.baseName)}. It goes back aboard a fleet of its navy that has deck room standing empty, when that fleet lies in the harbour here or in the sea off this coast.`,
    top: [{ label: 'BACK', act: `open:group:${id}`, ok: true, tip: '' }], sections: [{ heading: 'FLEETS', text: '', rows }],
  };
}

/** The aircraft one fleet's carriers bring: its wings as rows, each opening as an air group. */
function wingsPage(g: Game, fleet: number): Page | null {
  const c = carrierRules(g) ? fleetView(g, fleet) : null;
  if (!c) return null;
  const up = humanUp(g), mine = c.nat === g.human;
  const carriers = c.cards.find((x) => x.cls === 'cv')?.count ?? 0;
  const rows: PageRow[] = wingsOfFleet(g, fleet).map((w) => ({
    nat: c.nat, title: w.name,
    lines: [`${num(w.aircraft)} of ${num(w.est)} ${w.kind === 'ftr' ? 'fighters' : 'strike aircraft'}. Reaches ${num(w.range)} km. Readiness ${pct(w.ready)}.`, `${w.doing}. ${w.note}`],
    buttons: mine ? [{ label: 'ORDERS', act: `open:group:${w.id}`, ok: true, tip: 'Its standing orders, the strikes it can fly, a search of a sea, or a reconnaissance.' }] : [],
  }));
  const ashore: PageRow[] = c.ashore.map((w) => ({
    nat: c.nat, title: w.name, lines: [`${num(w.aircraft)} aircraft ashore at ${placeName(w.at)}.`],
    buttons: mine ? [{ label: 'ORDERS', act: `open:group:${w.id}`, ok: true, tip: 'Its orders as an air group ashore, and the order that sends it back aboard.' }] : [],
  }));
  return {
    id: `wings:${fleet}`, title: `THE AIRCRAFT OF THE ${c.name.toUpperCase()}`,
    headline: carriers ? `${carriers} carrier${carriers === 1 ? '' : 's'}: ${num(c.aboard)} of ${num(c.deckRoom)} aircraft aboard${c.bare ? `. ${c.bare}` : ''}` : 'This fleet has no carriers',
    note: 'A carrier is a floating airfield: its fighters and strike aircraft go where the fleet goes. At sea they reach every coast of the sea the fleet is in, the ground inland of it, and the seas next to it. The fighters cover the fleet; the strike aircraft go for a fleet your side has found, ships in a harbour, or a target ashore. New aircraft come aboard only in harbour, and a carrier that is sunk takes most of its aircraft with it.',
    top: [{ label: 'PLAN A STRIKE', act: 'open:raids', ok: up && mine, tip: 'Pick the kind of raid, then the target: you see the chance of success and the losses to expect before you give the order.' }],
    sections: [
      { heading: 'THE WINGS', text: rows.length ? '' : ashore.length ? 'None aboard.' : `Carriers are built in ${orderDoor()}, in a port with a great yard.`, rows },
      ...(ashore.length ? [{ heading: 'ASHORE', text: '', rows: ashore }] : []),
    ],
  };
}

function searchPage(g: Game, id: number): Page | null {
  const x = myAirGroups(g).find((r) => r.id === id);
  if (!x || !carrierRules(g)) return null;
  const up = humanUp(g);
  const rows: PageRow[] = searchOptionsFor(g, id).slice(0, 14).map((s) => ({
    nat: '', title: s.name,
    lines: [`${s.km > 0 ? `${num(s.km)} km` : 'Its own waters'}. ${s.word}.${s.reported ? ` ${s.reported} enemy force${s.reported === 1 ? '' : 's'} reported there, not identified.` : ''}${s.searched ? ' Already searched from the air this month.' : ''}`],
    buttons: [{ label: 'SEARCH THIS SEA', act: `search:${id}:${s.zone}`, ok: up, tip: 'It adds to your search of that sea for the month: enough may report a fleet there, or identify it.' }],
  }));
  return {
    id: `search:${id}`, title: `A SEARCH AT SEA  ·  ${x.name.toUpperCase()}`, headline: rows.length ? `${rows.length} sea${rows.length === 1 ? '' : 's'} it could search, nearest first` : x.scouted ? 'It has flown its reconnaissance this month' : 'No sea is within its reach',
    note: 'A fleet has to be found before it can be struck. Your ships in a sea, your carriers in the seas next to it and your aircraft on its coasts all search it; a search flown from here adds to that for the month. A fleet is first reported (ships are there, not what), then identified. One flight a month for each group, beside its raid.',
    top: [{ label: 'BACK', act: `open:group:${id}`, ok: true, tip: '' }], sections: [{ heading: 'SEAS', text: '', rows }],
  };
}

// ---- A raid that has been flown: its report ---------------------------------------------------------------
//
// (Brian, 24 November 2026: "i did a fighter raid from germany and it was intercepted by the UK but it didnt't tell
// me the results of the battle.") A raid his crews fly is settled the moment it is ordered and its report is filed
// (g.airReports), but the 3D game showed him one line under the map for twelve seconds and nothing more. The report
// is now a page of its own, in the words the battles list of the browser game has always used for it.

const ours = (g: Game, nat: string): boolean => !!g.human && !!nat && (nat === g.human || allied(g, nat, g.human));

/** The side a raid's report is read from: 'att' a raid his side flew, 'def' one that fell on his side, null a raid that is neither's (not his to read). */
function raidSide(g: Game, r: AirReport): 'att' | 'def' | null {
  if (ours(g, r.attNat) || r.att.some((u) => u.nat === g.human)) return 'att';
  return ours(g, r.defNat) || r.def.some((u) => ours(g, u.nat)) ? 'def' : null;
}

/**
 * A raid that did next to nothing and cost next to nothing: what it did is worth less than two aircraft, on the scale
 * its losses are counted on, with fewer than two shot down and no more than one in twenty of its own lost (the after
 * card's own word and measure for such a raid, airfought.ts LITTLE). Such a raid is won or lost by a single aircraft,
 * so 16 bombers that stopped less than 1% of Warsaw's work read "raid succeeded".
 */
function littleDone(r: AirReport): boolean {
  if (r.mission === 'superiority' || r.worth === undefined || r.worth >= 2 || fell(r.def) >= 2) return false;
  if ((r.ships ?? []).some((x) => shipList(x.sunk) !== 'no ships')) return false;
  const sent = r.att.reduce((n, x) => n + x.ftr + x.bmr, 0);
  return fell(r.att) <= Math.max(1, LITTLE.lost * sent);
}

/**
 * How it went, as that side reads it. The rules judge a raid by what it did against what it cost (the harm done and
 * the defenders shot down, against the raiders lost), which is not whether the bombs fell: a raid can strike its
 * target and still cost more than it was worth, so a raid that did not pay is never said to have been "beaten off"
 * above a note that says where its bombs landed. One that no fighter rose to meet was no battle. Only a fight for
 * the sky is won or lost outright, on its losses; and since a sweep can win its fight and still not win the sky it
 * was flown for (it takes fighters enough left over it), the verdict says both, the fight and the sky.
 */
function raidVerdict(r: AirReport, side: 'att' | 'def'): string {
  if (r.mission === 'superiority') {
    // (No fighter came up, so there was no fight to win: half of all sweeps, and each read as a "decisive victory" with
    // no aircraft lost on either side, or as a decisive defeat to the player whose sky it was. The air tester, 26 Dec 2026.)
    if (!r.def.length) return r.sky ? (side === 'def' ? 'Sky lost without a fight' : 'Sky won without a fight') : side === 'def' ? 'No fight, and the sky held' : 'No fight, and the sky not won';
    // (The fight and the sky can disagree: a sweep can win its fight and not the sky. Then the verdict says "but",
    // so the two halves do not read as a contradiction; where they agree a comma is enough.)
    const fight = side === 'def' ? FLIP[r.level] ?? r.level : r.level;
    const good = side === 'def' ? !r.sky : r.sky;
    const agree = /victory/i.test(fight) === good;
    const skyWord = side === 'def' ? (r.sky ? 'lost' : 'held') : r.sky ? 'won' : 'not won';
    return agree ? `${fight}, sky ${skyWord}` : `${fight}, but the sky ${skyWord}`;
  }
  if (littleDone(r)) return side === 'def' ? 'Little harm done' : 'Little gained';
  if (!r.def.length) return side === 'def' ? 'Not intercepted' : 'Unopposed';
  return r.won ? (side === 'def' ? 'Raid got through' : 'Raid succeeded') : side === 'def' ? 'Raid made to pay' : 'Raid cost too much';
}

function raidTitle(g: Game, r: AirReport): string {
  if (r.mission === 'fleet') return `Air strike on the ${r.ships?.[0]?.fleet ?? 'fleet'}`;
  if (r.mission === 'harbour') return `Raid on the harbour of ${placeName(r.place)}`;
  if (r.mission === 'town') return `Bombing of the defences of ${placeName(r.region >= 0 ? townName(g.regions[r.region]) : r.place)}`;
  return r.mission === 'superiority' ? `The sky over ${placeName(r.place)}` : r.mission === 'bomb' ? `Bombing of ${placeName(r.place)}` : r.mission === 'night' ? `Night raid on ${placeName(r.place)}`
    : r.mission === 'ground' ? `Raid on the troops at ${placeName(r.place)}` : r.mission === 'line' ? `Bombing of the line at ${placeName(r.place)}` : `Air strikes, ${r.place.replace(/^the /, '')}`;
}

/** "1 fighter, 53 bombers": aircraft counted with their nouns, the singular where it is one. */
const planes = (ftr: number, bmr: number): string => ([[ftr, 'fighter'], [bmr, 'bomber']] as [number, string][]).filter(([n]) => n >= 1).map(([n, w]) => `${num(n)} ${w}${Math.round(n) === 1 ? '' : 's'}`).join(', ') || 'no aircraft';
const fell = (ss: AirSide[]): number => ss.reduce((n, x) => n + x.lostFtr + x.lostBmr, 0);
const lostWord = (n: number): string => (n >= 1 ? num(n) : 'no');
/** What brought raiders down where no fighter rose: the guns the ticket names, or nothing said where it names none. */
const toGuns = (r: AirReport): string => (r.def.length || fell(r.att) < 1 ? '' : r.lines.some((l) => l.label === "Ships' guns") ? " to the ships' guns" : r.lines.some((l) => l.label === 'Flak') ? ' to flak' : '');
/**
 * What each side lost, in a sentence or two. Never "of" a number sent: a report keeps each group's whole strength,
 * not the share of it that flew or rose (a night raid is met by a few of a group's fighters), so "lost 0 of 476"
 * would say that 476 fought. The groups and their strengths are in the rows below.
 */
const raidBill = (r: AirReport): string => `The raid lost ${lostWord(fell(r.att))} aircraft${toGuns(r)}. ${r.def.length ? `The defence lost ${fell(r.def) >= 1 ? num(fell(r.def)) : 'none'}.` : 'No fighters came up.'}`;

/** The first sentence of what a raid did, for its row in the month's list: the rest is on its report's page. */
const didFirst = (r: AirReport): string => /^.+?[a-z%)]\.(?= |$)/.exec(r.result)?.[0] ?? r.result;

/**
 * The battle ticket as these pages print it, a line for each of the rules' own. Read by a newcomer (the air tester, 26
 * December 2026, 378 reports from 79 saved wars): "no commander named against no commander named" is left out; whose
 * equipment is how much better is said beside it, where the ticket has "Attacker up 8%, Attacker up 8%, Defender up 8%"
 * in a row of their own; a chain of radar stations is called by its name only at home (British India has no Chain Home);
 * and of a raid that has been flown the ticket says who met it, not who can.
 */
function ticketText(g: Game, lines: AirReport['lines'], region: number, flown: boolean): string {
  const words = (l: AirReport['lines'][number]): string => {
    let value = l.value, effect = l.effect ?? '';
    if (l.label === 'Commanders' && !effect && value === 'no commander named against no commander named') return '';
    if (l.label === 'Equipment') {
      const kit = value.split('; '), by = effect.split(', ').map((x) => /(up|down) (\d+)%$/.exec(x));
      if (kit.length === by.length && by.every(Boolean)) return `Equipment: ${kit.map((x, i) => `${x}, ${by[i]![2]}% ${by[i]![1] === 'up' ? 'better' : 'worse'}`).join('; ')}`;
    }
    const r = g.regions[region];
    if (l.label === 'Radar' && r && !homeland(r, r.ctrl)) value = value.replace(/^(Chain Home|The Kammhuber Line) gives/, `${g.nations[r.ctrl]?.adj ?? ''} radar gives`.trim());
    if (l.label === 'Readiness') effect = effect.replace(/^A worn fleet/, 'A worn group');
    effect = effect
      .replace(/^About ([\d,]+) of the defending fighters can meet the raids$/, (_, n: string) => (n === '0' ? `${flown ? 'None' : 'Next to none'} of the defending fighters ${flown ? 'met' : 'can meet'} the raid` : `About ${n} of the defending fighters ${flown ? 'met' : 'can meet'} the raid`))
      .replace(/about ([\d,]+) fighters can meet the raid\.$/, (_, n: string) => (n === '0' ? `${flown ? 'none of them met' : 'next to none of them can meet'} the raid.` : `about ${n} fighter${n === '1' ? '' : 's'} ${flown ? 'met' : 'can meet'} the raid.`));
    return `${l.label}: ${value}${effect ? ` (${effect})` : ''}`;
  };
  return lines.map(words).filter(Boolean).join('\n');
}

/**
 * Over the rows of those who met a raid: how many of them truly did. The rows give each group's whole strength, so five
 * groups with 956 fighters stood under "rose to meet them" on a night when one of them found the bombers.
 */
function whoRose(r: AirReport): { heading: string; text: string } {
  const line = (label: string) => r.lines.find((l) => l.label === label);
  if (!r.def.length) return { heading: 'ROSE TO MEET THEM', text: 'No fighters came up.' };
  // (Bombs on an airfield with no fighter in the air: the rows are the groups hit where they stood.)
  if (line('In range to intercept')?.value === 'No enemy fighters') return { heading: 'CAUGHT ON THE GROUND', text: 'No fighters came up. These groups were hit at their airfield.' };
  const n = /^About ([\d,]+) of the defending fighters/.exec(line('Forces')?.effect ?? '')?.[1];
  const had = num(r.def.reduce((k, x) => k + x.ftr, 0)), dark = r.lines.some((l) => l.label === 'Night');
  return { heading: 'ROSE TO MEET THEM', text: n === undefined ? '' : n === '0' ? `None of the ${had} fighters in range found the raid${dark ? ' in the dark' : ''}.` : `About ${n} of the ${had} fighters in range ${dark ? 'found the raid in the dark' : 'met the raid'}.` };
}

/**
 * The raids whose reports are the player's to read now, newest first: every raid flown by his side or against it
 * since he last ended a month. The 3D game's bridge marks the last report filed as he ends his month
 * (flags.raidsFrom), so the raids his own side flies as his month closes (an air campaign's, a standing order's,
 * the escorts that follow) are his to read with those the other nations fly after it and those he orders next month.
 * A war with no mark yet (its first month, or one saved before the mark) reads by the month: this month's raids, and
 * last month's by the nations that move after him.
 */
export function raidsToRead(g: Game): { r: AirReport; side: 'att' | 'def' }[] {
  const me = g.human;
  if (!me) return [];
  const at = g.order.indexOf(me);
  const from: number | undefined = g.flags.raidsFrom;
  const out: { r: AirReport; side: 'att' | 'def' }[] = [];
  for (const r of g.airReports) {
    if (from !== undefined ? r.id <= from : r.turn !== g.turn && !(r.turn === g.turn - 1 && g.order.indexOf(r.attNat) > at)) continue;
    const side = raidSide(g, r);
    if (side) out.push({ r, side });
  }
  return out.reverse();
}

/** The door to the month's raids and their reports: dim, and saying why, while there is none to read. */
function reportsDoor(g: Game): PageButton {
  const n = raidsToRead(g).length;
  return { label: "THE MONTH'S RAIDS", act: 'open:airreports', ok: n > 0, tip: n ? 'Every raid flown by your side or against it since you last ended a month, each with its report.' : 'No raid has been flown by your side or against it since you last ended a month.' };
}

function raidReportPage(g: Game, id: number): Page | null {
  const r = g.airReports.find((x) => x.id === id);
  const side = r ? raidSide(g, r) : null;
  if (!r || !side) return null;
  const adj = (n: string): string => g.nations[n]?.adj ?? n;
  const row = (x: AirSide): PageRow => ({
    // (the group's strength beside its name: the row is the report's, not the group's own page)
    nat: x.nat, title: `${x.fleet}  ·  ${planes(x.ftr, x.bmr)}`,
    lines: [`${x.leader ? `${x.leader} commands. ` : ''}${x.lostFtr + x.lostBmr >= 1 ? `Lost ${planes(x.lostFtr, x.lostBmr)}.` : 'No losses.'}`],
    buttons: [],
  });
  const ships: PageRow[] = (r.ships ?? []).map((x) => {
    const had = shipList(x.ships), sunk = shipList(x.sunk);
    return { nat: x.nat, title: x.fleet, lines: [`${had[0].toUpperCase()}${had.slice(1)}${x.admiral ? `. ${x.admiral} commands` : ''}. ${sunk === 'no ships' ? 'No ships lost.' : `Lost ${sunk}.`}`], buttons: [] };
  });
  // A fight for the sky: how the fighters stood at its end, against what it takes to win it, in the one set of words
  // the browser's report card reads too (air.ts skyWords, the UI director's rulings of 04:55Z to 15:42Z on 25 November):
  // the game's page and the browser's card say the same sentence of the same raid.
  const sky = skyWords(g, r);
  const unready = r.surprise ? ' Caught unready: war was declared this month, so the harbour had no warning, its fighters and guns were not manned, and the ships lay at their moorings.' : '';
  const where: PageButton[] = r.zone >= 0 ? [{ label: `GO TO ${r.place.replace(/^the /i, 'THE ').toUpperCase()}`, act: `goto:sea:${r.zone}`, ok: true, tip: 'Looks at the place on the map.' }]
    : r.region >= 0 ? [{ label: `GO TO ${placeName(r.place).toUpperCase()}`, act: `goto:region:${r.region}`, ok: true, tip: 'Looks at the place on the map.' }] : [];
  return {
    id: `airreport:${id}`, title: `THE RAID REPORT  ·  ${r.place.replace(/^the /i, '').toUpperCase()}`,
    headline: `${raidTitle(g, r)}: ${raidVerdict(r, side).toLowerCase()}`,
    note: `${turnToDate(r.turn).label}. ${[r.result, raidBill(r)].filter(Boolean).join(' ')}${sky}${unready}`,
    top: [
      reportsDoor(g),
      { label: 'PLAN A RAID', act: 'open:raids', ok: humanUp(g), tip: humanUp(g) ? '' : 'It is not your month.' },
      ...where,
    ],
    sections: [
      { heading: side === 'att' ? 'FLEW THE RAID' : 'THE RAIDERS', text: '', rows: r.att.map(row) },
      { ...whoRose(r), rows: r.def.map(row) },
      { heading: 'THE SHIPS UNDER ATTACK', text: '', rows: ships },
      { heading: 'THE BATTLE TICKET', text: ticketText(g, r.lines, r.region, true), rows: [] },
    ].filter((s) => s.rows.length || s.text),
  };
}

function raidReportsPage(g: Game): Page | null {
  const all = raidsToRead(g);
  const row = ({ r, side }: { r: AirReport; side: 'att' | 'def' }): PageRow => ({
    nat: r.attNat, title: raidTitle(g, r), lines: [`${raidVerdict(r, side)}. ${raidBill(r)}`, didFirst(r)].filter(Boolean),
    buttons: [{ label: 'READ THE REPORT', act: `open:airreport:${r.id}`, ok: true, tip: 'Who flew, who rose to meet them, what each lost, and the battle ticket.' }],
  });
  // (His own country's raids first, then his allies': the newest first in each. In a war with a busy ally his one raid
  // of the month stood among nine of hers.)
  const flownAll = all.filter((x) => x.side === 'att'), met = all.filter((x) => x.side === 'def');
  const his = (x: { r: AirReport }): boolean => x.r.att.some((u) => u.nat === g.human), flown = [...flownAll.filter(his), ...flownAll.filter((x) => !his(x))];
  const up = humanUp(g);
  return {
    id: 'airreports', title: "THE MONTH'S RAIDS",
    // (Never a bare 0: "none" reads better beside a count.)
    headline: !all.length ? 'No raid to read' : flown.length ? `${flown.length} flown by your side, ${met.length || 'none'} against it` : `None flown by your side, ${met.length} against it`,
    note: 'Every raid flown by your side, and every raid flown against it, since you last ended a month. Each has its report: who flew, who rose to meet them, and what each lost.',
    top: [{ label: 'PLAN A RAID', act: 'open:raids', ok: up, tip: up ? '' : 'It is not your month.' }],
    sections: [
      { heading: 'FLOWN BY YOUR SIDE', text: flown.length ? '' : 'None yet.', rows: flown.map(row) },
      { heading: 'FLOWN AGAINST YOUR SIDE', text: met.length ? '' : 'None yet.', rows: met.map(row) },
    ],
  };
}

// ---- The crews (release 2) ------------------------------------------------------------------------------------
//
// Brian, 27 November 2026 05:23Z, yes to the playtester's idea "bomber crews with a tour: each crew is named and
// counts missions; at 25 they go home and lift their group's morale". The rule has run since 20 November (bombers.ts:
// every land-based bomber group keeps its bombers one by one, America's tour 25 missions, Britain's 30 operations;
// a finished tour lifts the group's readiness; the player's standing order sends finished crews to the schools or on
// a war bond tour). The browser's air card has shown it since then (ui/main.ts bombersBlock); the 3D game's pages
// never did. This is that card as a page, 'crews:<group id>', opened from the group's page. It reads the records and
// changes none of them: only its one button, the standing order, is an order (airAct 'crews:<group id>:<order>').

/** The page's switch: the grand campaign's own, on by the release 2 ship list ('crewrollrule'). */
export const crewRollOn = (g: Game): boolean => g.flags.crewroll === 1;
export function setCrewRoll(g: Game, on: boolean): boolean {
  if (on) g.flags.crewroll = 1;
  else delete g.flags.crewroll;
  return true;
}

/** Whether a group of the player's has a crews' page: one kept by name, with bombers on its roll. */
function crewsShown(g: Game, f: AirFleet): boolean {
  return crewRollOn(g) && f.nat === g.human && keptByName(f) && (f.bombers?.on.length ?? 0) > 0;
}

const ORDER_WORDS: Record<CrewOrder, string> = { school: 'they train new crews', bonds: 'they go on a war bond tour', split: 'one goes to train new crews, the next on a war bond tour, and so on' };

function crewsPage(g: Game, id: number): Page | null {
  const f = g.airFleets.find((x) => x.id === id);
  if (!f || !crewsShown(g, f)) return null;
  // (The Mac's stills, 27 Nov: the crews nearest the end of their tour first. A veteran bomber with a new crew is not one.)
  const R = f.bombers!, rows = bomberCard(g, f).sort((x, y) => y.crew - x.crew || y.missions - x.missions || y.kills - x.kills || x.name.localeCompare(y.name)), shown = rows.slice(0, 12);
  const tour = tourOf(f.nat), word = flownWord(f.nat), words = `${word}s`, named = carriesNames(f.nat);
  const shot = (k: number): string => (k === 1 ? 'a fighter shot down' : `${num(k)} fighters shot down`);
  // An American bomber goes by its name; any other by its marking, with the word its crew calls it by where it has one.
  // (One that is only numbered is "No. 7", not "7, No. 7".)
  const called = (m: { name: string; mark: string }): string => (m.mark && m.mark !== m.name && m.name !== `No. ${m.mark}` ? `${m.mark}, ${m.name}` : m.name);
  const bombers: PageRow[] = shown.map((r) => {
    const toGo = tour - r.crew;
    return {
      nat: f.nat, title: called(r) || 'No name yet',
      // (The UI director, 16:12Z 27 Nov: a second line that only says the crew's count again is cut. It is there for a
      // bomber that has flown more than its crew, a veteran with a new crew, or for what its gunners have shot down.)
      lines: [
        `${r.grade} crew: ${num(r.crew)} of their ${tour}${toGo > 0 && toGo <= 5 ? `, ${toGo === 1 ? 'one' : num(toGo)} to go` : ''}.`,
        r.missions !== r.crew ? `The bomber has flown ${num(r.missions)} ${r.missions === 1 ? word : words}${r.kills ? `, with ${shot(r.kills)}` : ''}.`
          : r.kills ? `${shot(r.kills).replace(/^a/, 'A')}.` : '',
      ].filter(Boolean),
      buttons: [],
    };
  });
  // The crews gone home and the bombers lost, the latest first. In running text a bomber goes by its name alone.
  const roll = R.roll.slice(-6).reverse().map((x) => {
    const name = bomberMark(g, f, x.b, x.t).name;
    const what = x.how === 'home'
      ? `${name ? `${name}'s crew` : "A bomber's crew"} went home after ${tour} ${words}${x.b[3] ? `, with ${shot(x.b[3])}` : ''}`
      : `${name || 'A bomber'} was lost with ${num(x.b[2])} ${x.b[2] === 1 ? word : words} flown${x.b[3] ? ` and ${shot(x.b[3])}` : ''}`;
    return `${turnToDate(x.t).label}: ${what}.`;
  });
  // The player's standing order for crews who finish (read only: a page never makes the nation's book).
  const C = g.stories.crews?.[f.nat], now: CrewOrder = C?.order ?? 'split', up = humanUp(g);
  const head = headStart(g, f.nat), tours = C?.bonds.length ?? 0;
  const crews = (k: number): string => `${countWord(k, true)} ${k === 1 ? 'crew is' : 'crews are'}`;
  const state = [
    C?.school ? `${crews(C.school)} at the schools${head ? `: new crews arrive with ${head === 1 ? `${/^[aeiou]/.test(word) ? 'an' : 'a'} ${word}'s` : `${head} ${words}'`} experience` : ''}.` : '',
    tours ? `${crews(tours)} on a war bond tour: ${Math.round(BOMBERS.bonds.pp * tours * BUDGET.scale).toLocaleString('en-US')} a month into the treasury.` : '',
  ].filter(Boolean).join(' ');
  const opt = (how: CrewOrder, label: string, what: string): PageButton => ({
    label, act: `crews:${id}:${how}`, ok: up && now !== how,
    tip: now === how ? 'This is your standing order now.' : up ? what : 'It is not your month.',
  });
  const order: PageRow = {
    nat: f.nat, title: `Crews go home after ${tour} ${words}`,
    lines: [`The group's readiness rises each time. Then ${ORDER_WORDS[now]}.`, state].filter(Boolean),
    buttons: [
      opt('school', 'TRAIN NEW CREWS', `Every new crew arrives with experience before its first ${word}, and fighters bring down fewer of a group so trained. Their own bomber flies on with a new crew.`),
      opt('bonds', 'WAR BOND TOUR', `They fly their bomber home, and bring money into the treasury every month for ${BOMBERS.bonds.months[0]} to ${BOMBERS.bonds.months[1]} months. A new aircraft takes its place.`),
      opt('split', 'BOTH IN TURN', 'One crew to the schools, the next on a war bond tour, and so on.'),
    ],
  };
  // (The Mac's stills, 27 Nov: the headline is set large, and its third part was cut off; kept short.)
  const lost = R.gone ? `${num(R.gone)} lost` : 'none lost';
  return {
    id: `crews:${id}`, title: `THE CREWS  ·  ${f.name.toUpperCase()}`,
    headline: `${num(R.on.length)} bomber${R.on.length === 1 ? '' : 's'} · ${R.home ? `${num(R.home)} crew${R.home === 1 ? '' : 's'} gone home` : 'no crew home yet'} · ${lost}`,
    note: `Every bomber of the group is known by ${named ? 'its name' : 'its marking'}, with the ${words} it has flown and the aircraft its gunners have shot down. A crew that finishes its tour of ${tour} ${words} goes home, and the group's readiness rises.`,
    top: [{ label: 'BACK TO THE GROUP', act: `open:group:${id}`, ok: true, tip: '' }],
    sections: [
      // (The Mac's stills, 27 Nov: the page's one order stands first, where it is seen without scrolling.)
      { heading: 'WHEN A TOUR IS OVER', text: '', rows: [order] },
      { heading: 'THE CREWS NEAREST HOME FIRST', text: rows.length > shown.length ? `The ${num(shown.length)} nearest home, of ${num(rows.length)}.` : '', rows: bombers },
      { heading: 'HOME AND LOST', text: roll.length ? roll.join('\n') : 'No crew has finished its tour yet, and no bomber with a name has been lost.', rows: [] },
    ],
  };
}

/** One of the air war's pages, or null if the id is not one of them (or the game is not a grand campaign). region is the province selected on the map. */
export function airPage(g: Game, id: string, region = -1): Page | null {
  if (!airWar(g) || !g.human) return null;
  const part = id.split(':');
  if (id === 'airfield') return airfieldPage(g, region);
  if (id === 'raids') return raidsPage(g, region);
  if (part[0] === 'group') return groupPage(g, Number(part[1]));
  if (part[0] === 'raid' && isKind(part[1])) return targetsPage(g, part[1], part[2] === undefined ? -1 : Number(part[2]));
  if (part[0] === 'plan' && isKind(part[1])) return planPage(g, part[1], Number(part[2]), ids(part[3]));
  if (part[0] === 'scout') return scoutPage(g, Number(part[1]));
  if (part[0] === 'rebase') return rebasePage(g, Number(part[1]));
  if (part[0] === 'aboard') return aboardPage(g, Number(part[1]));
  if (part[0] === 'wings') return wingsPage(g, Number(part[1]));
  if (part[0] === 'search') return searchPage(g, Number(part[1]));
  if (id === 'airreports') return raidReportsPage(g);
  if (part[0] === 'airreport') return raidReportPage(g, Number(part[1]));
  if (part[0] === 'crews') return crewsPage(g, Number(part[1]));
  return null;
}

/** Something pressed on one of those pages. Null if the action is not one of the air war's. */
export function airAct(g: Game, action: string, fought?: FoughtAir): AirActResult | null {
  if (!airWar(g) || !g.human) return null;
  const part = action.split(':');
  if (part[0] === 'raid' && isKind(part[1]) && part.length >= 4) {
    const kind = part[1], target = Number(part[2]), list = ids(part[3]);
    const first = g.airFleets.find((f) => f.id === list[0]);
    const from = first ? groupAt(g, first) : null;
    const h0 = g.headlines.length;
    // A raid fought out as an air battle (src/battle/air) is paid with what the battle reports, inside the dice's run.
    const rep = orderRaid(g, kind, target, list, fought);
    if (!rep) return { ok: false, note: previewRaid(g, kind, target, list).why ?? 'That raid cannot be flown now.' };
    // A strike at sea is drawn to the sea it was fought over, a raid on land to its province.
    const p = rep.zone >= 0 ? g.seas[rep.zone] : g.regions[target];
    return {
      ok: true, note: g.headlines.slice(h0).map((h) => h.text).join(' '), open: first?.ship !== undefined ? `wings:${first.ship}` : 'airfield', report: rep.id,
      fly: first && from ? { from: first.base, fromX: from.x, fromY: from.y, x: p.x, y: p.y, nat: first.nat, bombers: rep.att.some((s) => s.bmr > 0), region: rep.zone >= 0 ? -1 : target } : undefined,
      ...(fought ? { after: afterCard(g, rep, fought) } : {}),
    };
  }
  if (part[0] === 'crews' && part.length >= 3 && (part[2] === 'school' || part[2] === 'bonds' || part[2] === 'split')) {
    // (Release 2, the crews' page) The standing order for crews who finish their tour (bombers.ts setCrewOrder).
    const f = g.airFleets.find((x) => x.id === Number(part[1]));
    const ok = !!f && crewsShown(g, f) && orderCrews(g, part[2]);
    return { ok, note: ok ? `Crews who finish their tour: ${ORDER_WORDS[part[2]]}.` : 'That order cannot be given now.', open: `crews:${part[1]}` };
  }
  if (part[0] === 'search') {
    const r = orderSearch(g, Number(part[1]), Number(part[2]));
    return { ok: r.ok, note: r.text, open: `group:${part[1]}` };
  }
  if (part[0] === 'job') {
    const id = Number(part[1]), key = part.slice(2).join(':');
    const ok = orderGroupJob(g, id, key);
    return { ok, note: ok ? `${g.airFleets.find((f) => f.id === id)?.name ?? 'The group'} has its new orders.` : 'That order cannot be given now.', open: `group:${id}` };
  }
  if (part[0] === 'scout') {
    const r = orderScout(g, Number(part[1]), Number(part[2]));
    return { ok: r.ok, note: r.text, open: `group:${part[1]}` };
  }
  if (part[0] === 'airbase') {
    const wing = g.airFleets.find((f) => f.id === Number(part[1]) && f.ship !== undefined);
    const grp = g.airFleets.find((f) => f.id === Number(part[1])), to = g.regions[Number(part[2])];
    const sea = !!grp && !!to && overOcean(g, grp, to);
    const ok = orderAirBase(g, Number(part[1]), Number(part[2]));
    const where = to ? placeName(to.name) : 'its new airfield';
    return { ok, note: ok ? (wing ? `The ${wing.name} flies ashore to ${where}.` : sea ? `The group is shipped across the ocean to ${where}.` : `The group moves to ${where}.`) : wing ? 'It cannot fly ashore there now.' : sea ? 'It cannot be shipped there now.' : 'It cannot move there now.', open: `group:${part[1]}` };
  }
  // By stages to a far field, and calling that off (release 2, ferry.ts; never offered with the switch off).
  if (part[0] === 'ferry' && ferryOn(g)) {
    const route = orderFerryTo(g, Number(part[1]), Number(part[2]));
    const f = g.airFleets.find((y) => y.id === Number(part[1]));
    const where = g.regions[Number(part[2])]?.name ?? 'that airfield';
    return { ok: !!route, note: route ? (f?.way ? `${f.name} sets off for ${where}: ${route.words}` : `${f?.name ?? 'The group'} reaches ${where}.`) : 'There is no way there now.', open: `group:${part[1]}` };
  }
  if (part[0] === 'ferryoff' && ferryOn(g)) {
    const ok = orderFerryOff(g, Number(part[1]));
    return { ok, note: ok ? 'Called off: it stays at the field it has reached.' : 'It is not on its way anywhere.', open: `group:${part[1]}` };
  }
  if (part[0] === 'aboard') {
    const id = Number(part[1]), fleet = g.fleets.find((c) => c.id === Number(part[2]));
    const name = g.airFleets.find((f) => f.id === id)?.name ?? 'The wing';
    const ok = orderAboard(g, id, Number(part[2]));
    // Where the fleet had raised a wing of this kind meanwhile the two are one again, and the page is the fleet's.
    return { ok, note: ok ? `${theUnit(name).replace(/^the /, 'The ')} is back aboard ${fleet ? theUnit(fleet.name) : 'its fleet'}.` : 'It cannot go aboard there now.', open: ok && !g.airFleets.some((f) => f.id === id) ? `wings:${part[2]}` : `group:${id}` };
  }
  return null;
}
