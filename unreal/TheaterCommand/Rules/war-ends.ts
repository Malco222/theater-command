// HOW A WAR ENDS: the cards, the list's rows and the page's words for the end of a campaign (release 2; the playtest of late
// wars, 26 December 2026, finds B, C, D, I and K, and the playtest of whole campaigns of that day, find 10).
//
//   the war is decided       told while three allies had given Japan notice of war, and taken back in August; told in a war
//                            without alliances after one neighbour was beaten. The rules answer both now (domination.ts
//                            `warDecided`, `allianceWar`), and `endNow` is the one reading of it that is told;
//   his own war is over      a peace of his own while other great powers fight on never had a closing word: the card, the
//                            row and the page of `ownWarOver` (finish.ts), with the victory to take;
//   the victory taken        the press answered with one line. The page counts his war now: how long, what he won, whom he
//                            beat, and the ground he began and ended with;
//   the race for the world   a rival went from a third to two thirds of the world in World Domination without a word: a card
//                            at a half and at two thirds, for him as for a rival, and a row for as long as a rival leads;
//   the world is won         the browser's card, which never came to the 3D game;
//   a country he brings down with his own order (the second round of that playtest: he storms Paris in July 1946 and
//                            France is out of the war) had no card as the month ended, where the fall of far-off Paraguay
//                            had: the cards were read from the roll as it stood when he pressed END THE MONTH. `rollRead`.
//   a war his side lost      a Japan that gave up Tokyo and bought its peace was offered "TAKE THE VICTORY: the war is won"
//                            when Germany fell (the late wars' second night, 26 December 2026). `closeSaid`: the page's words
//                            go by what the end was for his own country, won, outlived, or decided without it.
//
// What is kept in the save: 'close:own', the month the end of his own war was told; 'close:took', the month he took that
// victory; 'close:rise:<country>', how far the card of the race has told; 'close:world', the month the won world was told;
// 'close:roll', how much of the roll of the fallen was told as this month opened (absent where nothing of it is this month's).
import { allianceWar, type Decided } from '../../../src/campaign/domination';
import { warNotices, type OwnWarOver } from '../../../src/campaign/finish';
import { atWar, bloc, theName } from '../../../src/campaign/game';
import { lastAct, standings } from '../../../src/campaign/turn';
import { turnToDate } from '../../../src/core/ticket';
import type { Game } from '../../../src/campaign/types';
import { cap, listed, type PageRow } from './page-words';

export interface EndCard { nat: string; title: string; text: string; good: boolean; kicker: string; more: string; facts: { label: string; value: string }[]; region: number; ending: true }

const date = (turn: number): string => turnToDate(turn).label;
const months = (n: number): string => (n === 1 ? 'one month' : `${n} months`);
const pct = (x: number): string => `${Math.round(x * 100)}%`;
const seat = (s: Game, nat: string): number => s.nations[nat]?.capital ?? -1;

/** The end of the war between the alliances as it is told: null while it is fought, in the last act, and after the fall of one great power where nothing is scripted. */
export function endNow(s: Game): Decided | null {
  const act = lastAct(s);
  return act?.decided && !act.on && allianceWar(s, act.decided) ? act.decided : null;
}

/** What the page says at the close of the war between the alliances: `lead`, before the button's own words on the last act; `can`, what he may do; `did`, the press answered; `had`, once it is pressed. */
export interface CloseSaid { button: string; lead: string; can: string; did: string; had: string; heading: string; on: string }
const WON: CloseSaid = {
  button: 'TAKE THE VICTORY AND KEEP THE PEACE', lead: 'The war is won.', can: 'You can take the victory and leave the world as it is',
  did: 'You take the victory, and the world stays as it is.', had: 'You have taken the victory; the last act stays open to you.', heading: 'YOUR VICTORY', on: 'Taken in',
};
const STANDS: CloseSaid = {
  button: 'KEEP THE PEACE', lead: 'Your side has lost the war, but your country still stands.', can: 'Your side has lost, but your country still stands. You can keep the peace and leave the world as it is',
  did: 'You keep the peace, and the world stays as it is. Your side lost the war, and your country has outlived it.', had: 'You have kept the peace; the last act stays open to you.', heading: 'YOUR WAR, COUNTED', on: 'Closed in',
};
const APART: CloseSaid = {
  button: 'KEEP THE PEACE', lead: 'The great war is over, and your country has come through it.', can: 'You can keep the peace and leave the world as it is',
  did: 'You keep the peace, and the world stays as it is.', had: STANDS.had, heading: STANDS.heading, on: STANDS.on,
};
/** The words for his country: his side won, or nobody can say which side did; his side lost and he still stands; or the war was decided between others. */
export function closeSaid(s: Game, d: Decided | null): CloseSaid {
  const side = s.human ? bloc(s.nations[s.human]) : null;
  if (!d?.victor || side === d.victor) return WON;
  return d.beaten.some((b) => b === side) ? STANDS : APART;
}

/** The last line for a player whose country has fallen. (Find E: "The war goes on without you" stood over seventeen months of peace.) */
export function goesOn(s: Game): string {
  const winner = standings(s).winner;
  return winner ? `${cap(theName(s.nations[winner]))} has won the world.` : 'The world goes on without you.';
}

/** The end of his own war in words: how it came, and what is left to choose. */
export function ownWords(s: Game, own: OwnWarOver): { how: string; left: string } {
  const name = (id: string): string => theName(s.nations[id]);
  const fight = own.still.filter((a) => own.still.some((b) => b !== a && atWar(s, a, b)));
  const due = warNotices(s).filter((n) => own.still.includes(n.who) && own.still.includes(n.on)), on = due[0]?.on;
  const coming = on ? `${listed(due.filter((n) => n.on === on).map((n) => name(n.who)))} will be at war with ${name(on)} in ${date(due[0].due)}` : '';
  return {
    how: `${cap(listed(own.beaten.map(name)))} ${own.beaten.length === 1 ? 'is' : 'are'} beaten, and you are at peace with every great power that stands: your war is over. ${fight.length ? `${cap(listed(fight.map(name)))} fight on without you.` : `${cap(coming)}, without you.`}`,
    left: `${s.flags['close:took'] ? 'You have taken the victory: the page THE LAST ACT counts your war' : 'You can take the victory on the page THE LAST ACT'}, and you can play on as long as you like. World Domination opens there once no two great powers are at war with each other.`,
  };
}

/** The card of the month his own war is over. `said`: his campaigns and his time in the chair, as the card of a decided war says them. */
export function ownCard(s: Game, me: string, own: OwnWarOver, month: number, said: string, facts: EndCard['facts']): EndCard {
  const w = ownWords(s, own);
  return { nat: me, title: 'YOUR WAR IS OVER', kicker: `The close of your war \u00B7 ${date(month)}`, text: `${w.how} ${said}`, more: w.left, facts, region: seat(s, me), good: true, ending: true };
}

/** The steps of the race for the world that have a card of their own. */
const STEPS: [number, string][] = [[1 / 2, 'HALF THE WORLD'], [2 / 3, 'TWO THIRDS OF THE WORLD']];

/** The cards of the race for the world: a country that has passed a half or two thirds of it since the last look. Notes what it told. */
export function riseCards(s: Game, me: string, month: number): EndCard[] {
  const board = standings(s), out: EndCard[] = [];
  if (!board.on || board.winner) return out;
  for (const row of board.rows) {
    const key = `close:rise:${row.nat}`, had = s.flags[key] ?? 0, now = STEPS.filter(([share]) => row.share >= share).length;
    if (now <= had) continue;
    s.flags[key] = now;
    const mine = row.nat === me, name = theName(s.nations[row.nat]), left = board.great.filter((id) => id !== row.nat);
    const others = listed([...(left.includes(me) ? ['you'] : []), ...left.filter((id) => id !== me).map((id) => theName(s.nations[id]))]);
    const rule = `It takes ${pct(board.need)}, with no other great power standing.`;
    out.push({
      nat: row.nat, title: mine ? `${STEPS[now - 1][1]} ${now > 1 ? 'ARE' : 'IS'} YOURS` : `${name.toUpperCase()} HOLDS ${STEPS[now - 1][1]}`, kicker: `World Domination \u00B7 ${date(month)}`,
      text: mine ? `You hold ${pct(row.share)} of the world. ${rule}${others ? ` ${cap(others)} still ${left.length === 1 ? 'stands' : 'stand'} against you.` : ''}`
        : `${cap(name)} holds ${pct(row.share)} of the world. ${rule}${others ? ` ${cap(others)} still ${left.length === 1 && left[0] !== me ? 'stands' : 'stand'} against it.` : ''}`,
      more: mine ? 'THE WORLD STANDINGS on your list of pages shows how everyone stands.' : 'Every province taken from it brings it down and you up. THE WORLD STANDINGS shows how everyone stands.',
      facts: [{ label: 'Of the world', value: pct(row.share) }, { label: 'It takes', value: pct(board.need) }, { label: 'Great powers left', value: String(board.great.length) }],
      region: seat(s, row.nat), good: mine, ending: true,
    });
  }
  return out;
}

/** The card of a world he has won, in the browser's words. Null while nobody has, or where another has. */
export function worldCard(s: Game, me: string): EndCard | null {
  const board = standings(s);
  if (board.winner !== me) return null;
  const at = s.flags['dom:won'] ?? s.turn, took = Math.max(1, at - board.since), fell = board.fallen.filter((r) => r.fell!.turn >= board.since), mine = fell.filter((r) => r.fell!.to === me);
  const top = board.rows[0], town = s.regions[seat(s, me)]?.name ?? s.nations[me].name;
  return {
    nat: me, title: 'THE WORLD IS YOURS', kicker: `World Domination \u00B7 ${date(at)}`,
    text: `${board.laid ? `No great power is left to fight you. You hold ${pct(top?.share ?? 1)} of the world, and the last ${board.laid === 1 ? 'country still standing has laid down its arms' : `${board.laid} countries still standing have laid down their arms`}.` : 'There is nobody left to fight.'} Every capital on the map answers to ${town}, ${months(took)} after the alliances were dissolved.`,
    more: `Of the ${board.began} countries that began the last war one is left, and it is yours. You can look at your world for as long as you like.`,
    facts: [{ label: 'The last war', value: months(took) }, { label: 'Countries you brought down', value: `${mine.length} of ${fell.length}` }, { label: 'Your army today', value: `${Math.round(top?.divisions ?? 0).toLocaleString('en-US')} divisions` }],
    region: seat(s, me), good: true, ending: true,
  };
}

/** What the battle that wins the world says beside its own result: until its card is told, as the month ends. */
export const worldLine = (s: Game): string => (s.human && s.flags['dom:won'] === s.turn && !s.flags['close:world'] && standings(s).winner === s.human ? 'The world is yours: no great power is left to fight you.' : '');

/**
 * Where the month's cards of the fallen and the freed begin on the roll: after its last entry already told. `month` is the
 * month he ends and `roll` how long the roll is as he ends it. What fell to his own orders in that month lies before `roll`.
 */
export function rollRead(s: Game, month: number, roll: number): number {
  const told = s.flags['close:roll']; // (a save from before this has no note: there only what fell to him himself is read again)
  const mine = s.passings.find((p) => p.turn === month && p.id <= roll && (told === undefined ? p.by === s.human : p.id > told));
  return mine ? mine.id - 1 : roll;
}
/** The roll is told: what of it is dated in the month now open is not told again as that month ends. */
export function rollTold(s: Game): void {
  if (s.passings.some((p) => p.turn === s.turn)) s.flags['close:roll'] = s.passings.length; else delete s.flags['close:roll'];
}

/** What a battle that brings a country down says beside its own result: "France is beaten and out of the war." Its card comes as the month ends. */
export function fallLine(s: Game, r: { region: number; turn: number; taken?: boolean }): string {
  if (!s.human || !r.taken || r.turn !== s.turn) return '';
  const fell = s.passings.find((p) => p.kind === 'fell' && p.turn === s.turn && p.by === s.human && p.capital === r.region && !s.nations[p.nat]?.alive);
  return fell ? `${cap(theName(s.nations[fell.nat]))} is beaten and out of the war.` : '';
}

/** The list's row for the end of his war, or for the race for the world: the first of them that holds, or null. */
export function endRow(s: Game): { k: string; t: string; tone: number; tip: string } | null {
  const act = lastAct(s), me = s.human;
  if (!act || !me) return null;
  const k = 'page:lastact';
  if (act.winner === me) return { k, t: 'THE WORLD IS YOURS', tone: 1, tip: 'No great power is left to fight you, and the last countries have laid down their arms. The page shows your world as it stands.' };
  if (act.on) {
    const board = standings(s), top = board.rows[0];
    if (act.winner || !top || top.nat === me || top.share < STEPS[0][0]) return null;
    const name = theName(s.nations[top.nat]);
    return { k, t: `${pct(top.share)} OF THE WORLD IS ${s.nations[top.nat].adj.toUpperCase()}`, tone: 1, tip: `${cap(name)} wins the world once it holds ${pct(board.need)} of it and no other great power stands. Every province taken from it brings it down and you up. The page shows how everyone stands.` };
  }
  if (act.open && !act.peace && endNow(s)) return {
    k, t: 'THE WAR IS DECIDED: CHOOSE ITS END', tone: 1,
    tip: 'The war between the alliances is over, and what follows is yours to choose: keep the peace and leave the world as it is, or turn on every nation still standing and fight for all of it. Nothing is lost by waiting: play on as you like, and choose when you are ready.',
  };
  if (act.own && !s.flags['close:took']) return { k, t: 'YOUR WAR IS OVER: TAKE THE VICTORY', tone: 1, tip: `${ownWords(s, act.own).how} The page counts your war. Nothing is lost by waiting: play on as you like.` };
  return null;
}

/** His war counted, on the page once he has taken the victory: how long, what he won, whom he beat, and the ground. */
export function warCounted(s: Game, me: string, won: string[], since: number): { heading: string; text: string; rows: PageRow[] } {
  const row = (title: string, line = ''): PageRow => ({ nat: '', title, lines: line ? [line] : [], buttons: [] });
  const beat = Object.values(s.nations).filter((n) => !n.alive && n.fellOn?.to === me).sort((a, b) => a.fellOn!.turn - b.fellOn!.turn);
  const began = s.regions.filter((r) => (r.first ?? r.owner) === me).length, now = s.regions.filter((r) => r.ctrl === me).length;
  const took = s.flags['dom:peace'] || s.flags['close:took'] || s.turn;
  const said = closeSaid(s, endNow(s));
  return {
    heading: said.heading, text: `${said.on} ${date(took)}.`,
    rows: [
      row(`You led ${theName(s.nations[me])} for ${months(Math.max(1, took - since + 1))}`, `From ${date(since)} to ${date(took)}.`),
      row(won.length ? `${won.length === 1 ? 'One campaign' : `${won.length} campaigns`} won` : 'No campaign won yet', won.length ? `${won.join('; ')}.` : 'GOALS shows what is still open.'),
      row(beat.length ? `${beat.length === 1 ? 'One country' : `${beat.length} countries`} fell to you` : 'No country fell to you', beat.length ? `${beat.map((n) => `${cap(theName(n))} in ${date(n.fellOn!.turn)}`).join(', ')}.` : ''),
      row(`${now} provinces under your flag today`, `${began} were yours when the war began.`),
    ],
  };
}
