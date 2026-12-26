// MOVE THE ARMY, the attacks worth making (release 2, the campaign's sixth round; src/campaign/goodattacks.ts). One row for
// each, with its chance, its corps and its price; a press for each, and one at the page's head for all the sure ones. The
// page is drawn by C++ that knows none of this: buttons and sections are data, their acts come back to the bridge.

import { aimView, roadTo } from '../../../src/campaign/aims';
import { atWar, theName } from '../../../src/campaign/game';
import { GOAL_KEYS, GOAL_NAME, goalOf, goalState } from '../../../src/campaign/goals';
import { SURE, attacksNow, readAgain, type GoodAttack } from '../../../src/campaign/goodattacks';
import { lastBlow } from '../../../src/campaign/lastblow';
import { vowKey } from '../../../src/campaign/promised';
import { looking } from '../../../src/campaign/look';
import { quietArmies } from '../../../src/campaign/radiosilence';
import { alliesOf, meetingOn, monthName, strikesAt } from '../../../src/campaign/meeting';
import { NIGHT } from '../../../src/campaign/nightpresses';
import { openPledges } from '../../../src/campaign/pledges';
import { prizeOf, townName, whoseIs } from '../../../src/campaign/towns';
import { townSiege, whyNotStormTown } from '../../../src/campaign/turn';
import type { Game } from '../../../src/campaign/types';
import { endsSaid } from './moves-open';
import { NOT_UP, cap, listed, type PageButton, type PageRow, type RoomPage } from './page-words';

/** Attacks the page shows one by one; the rest are named in one line. */
const ROWS = 8;

const corpsN = (n: number): string => `${n} corps`;
const names = (s: Game, ids: number[], most = 4): string => listed([...ids.slice(0, most).map((id) => s.regions[id].name), ...(ids.length > most ? [`${ids.length - most} more`] : [])]);
const pct = (x: number): number => Math.min(99, Math.max(1, Math.round(x * 100)));
const men = (n: number): string => (Math.round(n / 100) * 100).toLocaleString('en-US');
/** "about 88%", or "62 to 90%" where the defence is partly a guess: as the attack's card has it. */
const chance = (x: GoodAttack): string => (pct(x.lo) === pct(x.hi) ? `about ${pct(x.chance)}%` : `${pct(x.lo)} to ${pct(x.hi)}%`);
/** (Brian, 25 December 2026, with his yes to the list: "I don't want it to be an automatic win if he predicts it". The rows only read the odds; the battle's own dice decide.) */
const NO_PROMISE = 'The chance is your staff\'s estimate, not a promise: every attack is a battle of its own, and some will be thrown back.';
const place = (s: Game, x: GoodAttack): string => (x.what === 'storm' ? townSiege(s, x.at)?.town ?? s.regions[x.at].name : s.regions[x.at].name);

/** What the attacks ordered from this page came to: shown on it for the rest of that month. */
let struck: { s: Game; turn: number; lines: string[] } | null = null;

/** "5 corps from Warsaw and Lublin against 3 seen there. 1 stays behind on guard." */
function whoGoes(s: Game, x: GoodAttack): string {
  const n = x.corps.length, against = x.foes ? ` against ${x.foes} ${x.what === 'storm' ? 'inside' : 'there'}` : x.what === 'storm' ? " against the town's own guard" : '';
  const go = x.what === 'storm' ? `${corpsN(n)} round the town${n === 1 ? ' goes' : ' go'} in` : `${corpsN(n)} from ${names(s, x.from)}`;
  return `${go}${against}.${x.guard ? ` ${x.guard === 1 ? 'One stays' : `${x.guard} stay`} behind.` : ''}`;
}
/** What he plays for on the map: for a province, the sentence that says so. His campaigns' own places first, then his next aim, then the roads there, the shortest first. */
export function reasons(s: Game): Map<number, string> {
  const out = new Map<number, string>(), roads: { marches: number; next: number; say: string }[] = [], me = s.human!;
  for (const k of GOAL_KEYS) {
    const goal = goalState(s, k) === 'open' ? goalOf(s, me, k) : undefined;
    for (const name of [...(goal?.hold ?? []), ...(goal?.own ?? [])]) {
      const r = s.byName[name], way = r ? roadTo(s, me, r) : null;
      // (Across the sea no road leads there: the row of its shore says it, as an attack's does. Japan's Palembang stood among the shores "to win: a harbour".)
      if (!r || (!way && (!NIGHT.planned || !r.port || !atWar(s, me, r.ctrl)))) continue;
      if (!way || way.next.id === r.id) { if (!out.has(r.id)) out.set(r.id, `Your ${GOAL_NAME[k]} asks for it.`); }
      else roads.push({ marches: way.marches, next: way.next.id, say: `The first of ${way.marches} marches on the road to ${townName(r)}, which your ${GOAL_NAME[k]} asks for.` });
    }
  }
  const aim = aimView(s, me);
  if (aim.state === 'open' && aim.place >= 0 && !out.has(aim.place)) out.set(aim.place, `The next step to your aim "${aim.title}".`);
  for (const x of roads.sort((a, b) => a.marches - b.marches)) if (!out.has(x.next)) out.set(x.next, x.say);
  return out;
}

/** The far stronger enemy a win would put them in front of (goodattacks.ts, trap): a warning on the row, and a reason to ask him only where the ground behind them would lie open too. */
const outweighed = (s: Game, x: GoodAttack): string => `The enemy next door to ${s.regions[x.at].name} is more than twice as strong, and may drive them out again`;

/**
 * What the place is worth, and what he takes it for: "To win: Finland's capital, 2 factories and a harbour. Your long
 * campaign asks for it." Nothing for plain ground that leads nowhere. (The playtest of 24 December 2026, the list's third
 * look: Helsinki stood there for its price, with no word that it is the capital.)
 */
export function worth(s: Game, at: number, why: Map<number, string> = reasons(s)): string {
  const r = s.regions[at], p = prizeOf(s, at), over = endsSaid(s, s.human ? lastBlow(s, s.human, at) ?? undefined : undefined, 'it falls');
  if (!p) return over;
  const seat = p.capitalOf ? `${whoseIs(s.nations[p.capitalOf])} capital` : '', own = r.owner === s.human;
  const all = [seat, p.factories ? (p.factories === 1 ? 'a factory' : `${p.factories} factories`) : '', p.oil > 0 && !r.overseas ? 'an oilfield' : '', p.harbour ? (p.yard > 0 ? 'a harbour with a shipyard' : 'a harbour') : ''].filter(Boolean);
  return [
    over,
    // (Ground of an ally's goes back to that ally, and a fallen country's capital brings the country back.)
    p.frees ? `${whoseIs(s.nations[p.frees])} capital: hold it, and ${theName(s.nations[p.frees])} comes back into the war on your side.`
      : all.length ? `To win${own ? ' back' : p.kind === 'restored' ? ` back for ${theName(s.nations[p.to])}` : ''}: ${listed(all)}.` : '',
    why.get(at) ?? '',
  ].filter(Boolean).join(' ');
}
/** "about 8,300 men if it is won, 10,300 if it is thrown back"; one figure where both come to the same; '' where neither is known. */
export function costWords(x: { won: number | null; lost: number | null }): string {
  if (x.won !== null && x.lost !== null && men(x.won) === men(x.lost)) return `about ${men(x.won)} men, won or lost`;
  const won = x.won !== null ? `about ${men(x.won)} men if it is won` : '', lost = x.lost !== null ? `${won ? '' : 'about '}${men(x.lost)}${won ? '' : ' men'} if it is thrown back` : '';
  return [won, lost].filter(Boolean).join(', ');
}
const price = (x: GoodAttack): string => {
  const cost = costWords(x);
  return cost ? `Likely to cost you ${cost}.` : x.what === 'storm' ? 'Streets cost more men than open ground.' : '';
};
const whoseName = (s: Game, nat: string): string => (nat === 'UK' ? 'Britain' : theName(s.nations[nat]));
/** The attack he promised, once its month has come; '' for any other. */
const promised = (s: Game, x: GoodAttack): string => (x.vow && !x.vow.early ? `You promised ${listed(x.vow.owed.to.map((n) => whoseName(s, n)))} this attack for ${monthName(x.vow.owed.first)}.` : '');
/** A win would put them where his supplies do not follow (goodattacks.ts, hungryAt). */
const starves = (s: Game, x: GoodAttack): string => `No supplies would reach your army at ${s.regions[x.at].name}`;
/** Why the press for all of them leaves this one to him; '' where it takes it. */
function yours(s: Game, x: GoodAttack): string {
  if (x.sure) return '';
  if (x.seat) return `It takes troops out of ${s.regions[s.nations[s.human!].capital].name}, where your government sits and the enemy can land, so it is yours to call.`;
  if (x.vow?.early) return `You promised ${listed(x.vow.owed.to.map((n) => whoseName(s, n)))} this attack for ${monthName(x.vow.owed.first)}. Take the place now, and your word is kept. Be thrown back now, and you still owe it, so it is yours to call.`;
  if (x.hungry) return `${starves(s, x)}, so it is yours to call.`;
  if (x.report) return 'It turns on a report nobody has checked, so it is yours to call.';
  if (x.bare.length) return `It would leave ${names(s, x.bare)} open to the enemy behind ${x.bare.length === 1 ? 'it' : 'them'}, so it is yours to call.`;
  if (x.round.length) return `A win would leave ${names(s, x.round)} empty, and the army you beat can fall back beside ${x.round.length === 1 ? 'it' : 'them'} and walk in this month, so it is yours to call.`;
  if (x.trap?.behind.length) return `${outweighed(s, x)} with nobody left at ${names(s, x.trap.behind)} behind them, so it is yours to call.`;
  if (x.thin.length) return `It would leave ${names(s, x.thin)} no stronger than the enemy who would then stand beside ${x.thin.length === 1 ? 'it' : 'them'}, so it is yours to call.`;
  if (x.post?.length) return `Your staff would keep these troops at ${names(s, x.post)} as a guard, so it is yours to call.`;
  if (Math.round(x.chance * 100) < SURE * 100) return `Under ${Math.round(SURE * 100)}%, so it is yours to call.`;
  if (x.dear) return 'It is dear even if it is won, so it is yours to call.';
  return 'What stands there is half a guess, so it is yours to call.';
}

/** What an attack that is his to call asks of him, and what it is likely to cost: for the row of a front that stands still (moves-around.ts). */
export const called = (s: Game, x: GoodAttack): string => [yours(s, x), price(x)].filter(Boolean).join(' ');

/** Corps on both sides from which a battle is worth a word of its own, and the chances between which its end is open. */
const BIG = 4, OPEN_FROM = 45, OPEN_TO = 85;
/**
 * The largest battle on the list whose end is open and that his own field command could fight (`field`: the ground has one),
 * by the enemy's corps first; or null. The generals settle them all at one press, and this is the one he would be sorry to
 * miss. (The playtest of 24 December 2026: the largest by corps alone was a walkover in 20 of 55 months of Germany's war.)
 * Every other month it is the next largest, where one stands: a battle he leaves alone was named month after month
 * (Helsinki, for the Soviet Union, in 31 of 57).
 */
export function worthFighting(all: GoodAttack[], turn: number, field: (x: GoodAttack) => boolean): { it: GoodAttack; first: boolean } | null {
  const open = (x: GoodAttack): boolean => x.what === 'attack' && x.foes > 0 && x.corps.length + x.foes >= BIG && pct(x.chance) >= OPEN_FROM && pct(x.chance) <= OPEN_TO;
  const had = all.filter(open).sort((a, b) => b.foes - a.foes || b.corps.length - a.corps.length || a.at - b.at).slice(0, 3);
  const first = had.findIndex(field), next = first >= 0 && turn % 2 ? had.findIndex((x, i) => i > first && field(x)) : -1;
  return first < 0 ? null : next < 0 ? { it: had[first], first: true } : { it: had[next], first: false };
}

/**
 * (Release 2, meeting.ts) The ally to ask along on the first attack here that is not sure and that an ally's own army could
 * join, or null. One row at most: a page of attacks is not a page of letters.
 */
function askAlong(s: Game, all: GoodAttack[]): { x: GoodAttack; nat: string } | null {
  if (!meetingOn(s)) return null;
  const open = all.filter((x) => !x.sure && x.what === 'attack');
  if (!open.length) return null;
  const who = alliesOf(s).slice(0, 3), could = new Map<string, Set<number>>();
  const can = (n: string, at: number): boolean => {
    let there = could.get(n);
    if (!there) could.set(n, (there = strikesAt(s, n, open.map((x) => x.at))));
    return there.has(at);
  };
  for (const x of open) {
    const nat = who.find((n) => can(n, x.at) && !openPledges(s, n).some((v) => v.at === x.at));
    if (nat) return { x, nat };
  }
  return null;
}

function attackRow(s: Game, up: boolean, x: GoodAttack, big: 'first' | 'next' | null, gain: string, ally: string | null = null): PageRow {
  const why = yours(s, x), word = promised(s, x), cost = price(x), next = x.prize && x.bare.length ? `It leaves ${names(s, x.bare)} open to the enemy for a month. Your staff takes that risk for ${whoseIs(s.nations[s.regions[x.at].ctrl])} capital.` : x.hungry && x.sure ? `${starves(s, x)}.` : x.trap && !x.trap.behind.length ? `${outweighed(s, x)}.` : '', storm = x.what === 'storm', from = x.from[0] ?? x.at, one = x.corps.length === 1;
  return {
    nat: s.regions[x.at].ctrl, title: `${storm ? 'Storm ' : ''}${place(s, x)}  \u00B7  ${chance(x)}`,
    lines: [...(word ? [word] : []), ...(gain ? [gain] : []), whoGoes(s, x), ...(cost ? [cost] : []), ...(big ? [`${big === 'first' ? 'The biggest' : 'A big'} battle here that could go either way. To command it yourself, open its card${x.sure ? ' before you order them all' : ''}.`] : []), ...(next ? [next] : []), ...(why ? [why] : [])],
    tones: [...(word ? ['amber'] : []), ...(gain ? [''] : []), '', ...(cost ? ['muted'] : []), ...(big ? [''] : []), ...(next ? ['amber'] : []), ...(why ? ['amber'] : [])],
    buttons: [
      { label: storm ? 'STORM IT' : 'ATTACK', act: `strike:${storm ? 's' : 'a'}${x.at}`, ok: up, tip: up ? `${whoGoes(s, x)} The battle is decided at once, as when you leave it to your generals. ${storm ? 'To see to it on the map, press PICK UP THE ARMY and choose STORM on its card.' : 'To command it yourself, press OPEN ITS CARD.'}` : NOT_UP },
      storm ? { label: 'PICK UP THE ARMY', act: `goto:army:${from}`, ok: true, tip: `Takes the army at ${s.regions[from].name} in hand on the map.` }
        : { label: 'OPEN ITS CARD', act: `goto:attack:${from}:${x.at}:${x.corps.join('.')}`, ok: up, tip: up ? `Opens the card of the attack on ${place(s, x)} with ${one ? 'this corps' : `these ${x.corps.length} corps`} on it and nobody else. There you send ${one ? 'it' : 'them'} in, fight it yourself, or call up everyone in reach.` : NOT_UP },
      ...(ally ? [{ label: `ASK ${whoseName(s, ally).toUpperCase()} TO JOIN`, act: `table:with:${ally}:${x.at}`, ok: up, tip: up ? `Opens a message to ${whoseName(s, ally)}, with ${place(s, x)} filled in. It joins only if there is something in it for its own side too.` : NOT_UP }] : []),
    ],
  };
}

/** Whom the list leaves alone, in one sentence. */
const leftOut = (s: Game): string => `Armies you told to hold${quietArmies(s).length ? ', armies you put on radio silence' : ''} and corps you sent somewhere yourself are left out.`;

export interface AttackHalf { top: PageButton[]; sections: RoomPage['sections']; head: string }

/** This half as the bridge puts it on the page: its button, its section, and its words for the page's head. */
export function attackHalf(s: Game, up: boolean, field: (x: GoodAttack) => boolean = () => false, best: GoodAttack | null = null): AttackHalf {
  const all = up ? attacksNow(s) : [];
  if (up) opened = asRead(s, all); // (what the page shows, the chief's row says: the breaking test of 26 December 2026, a march that opened an attack the row told of only after a load)
  const done = struck && struck.s === s && struck.turn === s.turn ? struck.lines : [];
  if (!all.length && !done.length) return { top: [], sections: [], head: '' };
  const sure = all.filter((x) => x.sure), n = all.length, more = all.slice(ROWS), bill = sure.reduce((sum, x) => sum + (x.won ?? 0), 0), big = worthFighting(all.slice(0, ROWS), s.turn, field), why = n ? reasons(s) : new Map<number, string>(), along = up ? askAlong(s, all.slice(0, ROWS)) : null;
  // (`best`: his own best attack on a front that has stood still for months, moves-around.ts: one press for it at the page's head.)
  const top: PageButton[] = !sure.length ? (best ? [{ label: `${best.what === 'storm' ? 'STORM' : 'ATTACK'} ${place(s, best).toUpperCase()}, ${pct(best.chance)}%`, act: `strike:${best.what === 'storm' ? 's' : 'a'}${best.at}`, ok: up, tip: `${whoGoes(s, best)} ${called(s, best)} The battle is decided at once.` }] : []) : [{
    label: sure.length === 1 ? `ATTACK ${place(s, sure[0]).toUpperCase()}` : `ATTACK AT ${sure.length} PLACES`, act: 'strike:all', ok: up,
    tip: `Orders ${sure.length === 1 ? 'the attack' : 'the attacks'} at ${listed([...sure.slice(0, 6).map((x) => place(s, x)), ...(sure.length > 6 ? [`${sure.length - 6} more`] : [])])}, ${sure.length === 1 ? '' : 'each '}${Math.round(SURE * 100)}% or better. Every corps fights once, and a guard stays where an enemy could come in behind.${bill >= 100 ? ` Likely to cost you about ${men(bill)} men${sure.length === 1 ? '' : ' in all'}.` : ''} The ${sure.length === 1 ? 'battle is' : 'battles are'} decided at once.${big?.it.sure ? ` To command the one at ${place(s, big.it)} yourself, open its card first.` : ''}`,
  }];
  return {
    top, head: n ? `${n === 1 ? 'One attack looks' : `${n} attacks look`} worth making` : '',
    sections: [{
      heading: `ATTACKS WORTH MAKING${n ? `  \u00B7  ${n}` : ''}`,
      text: [...done, n ? `Every place your armies could take this month at 40% or better. ${NO_PROMISE} Each row has corps of its own, so you can order them all. ${leftOut(s)}` : 'No other attack looks worth making this month.'].join('\n'),
      rows: [
        ...all.slice(0, ROWS).map((x) => attackRow(s, up, x, x !== big?.it ? null : big.first ? 'first' : 'next', worth(s, x.at, why), along?.x === x ? along.nat : null)),
        ...(more.length ? [{ nat: '', title: `${more.length} more`, lines: [`${listed(more.map((x) => `${place(s, x)} (${chance(x)})`))}.`], buttons: [] }] : []),
      ],
    }],
  };
}

/** What one attack came to, as the bridge's own order answers it. */
export interface Struck { note: string; won: boolean; siege: boolean; ours: number; theirs: number }

/**
 * ATTACK, for one row or for every sure one: each read again just before it goes in, since the last one may have changed
 * the front beside it, and left out where it is no longer safe.
 */
export function strike(s: Game, which: string, hit: (x: GoodAttack) => Struck | null): { ok: boolean; note: string } {
  // (Speed, 26 December 2026.) One button reads its own place again and the attacks that would share a corps with it, not the
  // whole front; and each reading is one look at the war, as the page's is.
  const every = which === 'all', list = (at?: number): GoodAttack[] => looking(s, () => attacksNow(s, undefined, at === undefined ? null : (r) => r.id === at));
  const all = list(every ? undefined : Number(which.slice(1)));
  const goals = every ? all.filter((x) => x.sure) : all.filter((x) => `${x.what === 'storm' ? 's' : 'a'}${x.at}` === which);
  // (The playtest of whole campaigns, 26 December 2026: "No attack is 70% or better now" stood over rows of 85 to 98% that were his to call.)
  const best = [...all].sort((a, b) => b.chance - a.chance)[0];
  if (!goals.length) return { ok: false, note: every ? (best && Math.round(best.chance * 100) >= SURE * 100 ? `No attack is ${Math.round(SURE * 100)}% or better and safe enough to order for you. ${all.length === 1 ? `The one at ${place(s, best)} (${chance(best)}) is yours to call: it has a button of its own.` : `The ${all.length} on the page are yours to call, the best at ${place(s, best)} (${chance(best)}): each has a button of its own.`}` : `No attack is ${Math.round(SURE * 100)}% or better now.`) : 'That attack is no longer worth making. Look at the place on the map for what stands there now.' };
  const took: string[] = [], ring: string[] = [], held: string[] = [], left: string[] = [];
  let ours = 0, theirs = 0, only = '';
  const go = (x: GoodAttack, now: GoodAttack | null): boolean => {
    const at = place(s, x), res = now && (!every || now.sure) ? hit(now) : null;
    if (!res) return false;
    (res.siege ? ring : res.won ? took : held).push(at);
    ours += res.ours; theirs += res.theirs; only = res.note;
    return true;
  };
  let again = goals.filter((x) => !go(x, every ? readAgain(s, x) : x));
  // (An attack whose corps no longer do, since the beaten of the one before fell back there, is planned once more with all who
  // are free now, and again after each that went in: what the page calls safe after it all is ordered, and only the rest is
  // left to him.)
  for (let more = every; more && again.length;) {
    const still = again.filter((x) => !go(x, list(x.at).find((y) => y.at === x.at && y.what === x.what) ?? null));
    more = still.length < again.length;
    again = still;
  }
  left.push(...again.map((x) => place(s, x)));
  const n = took.length + ring.length + held.length;
  const lines = n === 1 && !left.length ? [only] : [
    n ? `${n === 1 ? 'One attack' : `${n} attacks`}: ${[took.length ? `${listed(took)} taken` : '', ring.length ? `${listed(ring)} surrounded` : '', held.length ? `thrown back at ${listed(held)}` : ''].filter(Boolean).join('; ')}. ${cap(`${ours.toLocaleString('en-US')} of your men lost, ${theirs.toLocaleString('en-US')} of theirs.`)}` : '',
    left.length ? `Not ordered at ${listed(left)}: the front there has changed since, so look at it again.` : '',
  ].filter(Boolean);
  const was = struck && struck.s === s && struck.turn === s.turn ? struck.lines : [];
  struck = { s, turn: s.turn, lines: [...was, ...lines] };
  return { ok: n > 0, note: lines.join(' ') };
}

/** The title of the chief's row for them. */
export const GROUND_ROW = 'GROUND YOU COULD TAKE THIS MONTH';
/** The attacks worth making as his month opened (or a war began, or the page last showed them), kept for the chief's row and the staff's note: the list is drawn after every order, and the front is read once. */
let opened: { s: Game; turn: number; wars: string; list: GoodAttack[] } | null = null;
const warsOf = (s: Game): string => `${s.nations[s.human ?? '']?.atWar.join() ?? ''}|${vowKey(s)}`;
const asRead = (s: Game, all: GoodAttack[]): NonNullable<typeof opened> => ({ s, turn: s.turn, wars: warsOf(s), list: all });
/** The switches of a war just opened are set after its first picture was drawn, and some change the odds: the front is read again. */
export const forgetOpened = (): void => { opened = null; };

/** The attacks worth making as his month opened that can still be ordered as they were: their corps are where they were, with their month before them, and the place is still the enemy's. `own`: those on armies round towns of his own instead. */
function stillOpen(s: Game, own = false): GoodAttack[] {
  // (A war begun or ended this month is another front: read again. The playtest of 24 December 2026: the month he declared war had no row.)
  if (!opened || opened.s !== s || opened.turn !== s.turn || opened.wars !== warsOf(s)) opened = asRead(s, attacksNow(s));
  if (!opened.list.length) return [];
  const all = new Map(s.corps.map((c) => [c.id, c]));
  return opened.list.filter((x) => (s.regions[x.at].ctrl === s.human) === own && x.corps.every((id) => { const c = all.get(id); return !!c && !c.dead && x.from.includes(c.reg) && (x.what === 'storm' || c.ap > 0); }) && (x.what === 'attack' || !whyNotStormTown(s, x.at)));
}

/**
 * The attack on the army round a besieged town of his that stood on the page as his month opened, while it can still be ordered as
 * it was: the row of that siege names it. (The newcomer's night of 26 December 2026, Romania in August 1942: "PLOIESTI IS
 * BESIEGED ... Nearest help: the army in Transylvania ... a chance of about 57%", and nowhere on the list that MOVE THE ARMY had six
 * corps for it, at 85%: ground that is his in name was left out of what his armies could take.)
 */
export const reliefOf = (s: Game, up: boolean, region: number): GoodAttack | null => (!up || s.flags.open !== 1 || !s.human ? null : stillOpen(s, true).find((x) => x.at === region && x.what === 'attack') ?? null);

/** The besieged towns that row names, each with a safe storm to order this month: YOU BESIEGE leaves them to it (Germany in December 1941: the same three towns in both rows). */
export const stormsNamed = (s: Game, up: boolean): Set<number> => new Set(!up || s.flags.open !== 1 || !s.human ? [] : stillOpen(s).filter((x) => x.sure && x.what === 'storm').map((x) => x.at));

/** The least chance of an attack that a beginner is shown where the front has no sure one. */
const SHOWN = 0.6;
/**
 * The attack the staff's note on attacking points at: a sure one, or else one of SHOWN or better, and by an army in hand
 * (`hand`: the provinces it stands in) before any other. Null where the front has none, and the note waits. (The newcomer's
 * playtest of 26 December 2026: it pointed at the first army beside any enemy, on the Saar, where Lorraine stood at no
 * chance at all, while Poznan and Lodz stood at 86 to 89%.)
 */
export function attackToShow(s: Game, up: boolean, hand: ReadonlySet<number> = new Set()): { army: number; at: number } | null {
  if (!up || s.flags.open !== 1 || !s.human) return null;
  const good = stillOpen(s).filter((x) => x.what === 'attack' && (x.sure || x.chance >= SHOWN)), sure = good.filter((x) => x.sure);
  const of = sure.length ? sure : good, x = of.find((y) => y.from.some((id) => hand.has(id))) ?? of[0];
  return x ? { army: x.from.find((id) => hand.has(id)) ?? x.from[0], at: x.at } : null;
}

/**
 * The chief's row while an attack of SURE or better that stood on the page as his month opened can still be ordered as it
 * was: its corps are where they were, with their month before them, and the place is still the enemy's. It names the places
 * and gives no number, since each attack he orders may open another. Null outside his month (`up`). `open`: what the list
 * would else say in a row of its own of enemy ground nobody holds, which stands on the same page.
 */
export function attacksRow(s: Game, up: boolean, open = ''): { k: string; t: string; tip: string; offer: boolean; said: string } | null {
  if (!up || s.flags.open !== 1 || !s.human) return null;
  const still = stillOpen(s).filter((x) => x.sure);
  if (!still.length) return null;
  const where = still.map((x) => place(s, x)), shown = listed([...where.slice(0, 3), ...(where.length > 3 ? [`${where.length - 3} more place${where.length === 4 ? '' : 's'}`] : [])]);
  return {
    k: 'page:moves', t: GROUND_ROW,
    tip: `Your staff gives your armies ${Math.round(SURE * 100)}% or better at ${shown}.${open ? ` ${open}` : ''} Click to open MOVE THE ARMY, where every attack worth making stands with its chance, its corps and its price, and one button orders the safe ones.`,
    offer: true, said: `there is ground you could take at ${shown} (MOVE THE ARMY)`,
  };
}
