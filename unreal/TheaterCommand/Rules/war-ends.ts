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
//   his own country falls    the card gave "Week of the war 237" and the page GOALS three lost campaigns: five years of war
//                            that had brought down nine countries ended without a word on them (that night again). The
//                            count of a taken victory is his too when he is beaten: `fallFacts`, `fallCounted`.
//   a lost war without an end a Japan led from its colonies held two provinces nobody came for, and went through nine months with
//                            nothing to do, no peace to buy and "Nothing left to win" (the same night). He can lay down his
//                            arms: `lostRow` on the list, `lostPage`, THE LAST ACT of a beaten player (laydown.ts).
//
// What is kept in the save: 'close:own', the month the end of his own war was told; 'close:took', the month he took that
// victory; 'close:rise:<country>', how far the card of the race has told; 'close:world', the month the won world was told;
// 'close:roll', how much of the roll of the fallen was told as this month opened (absent where nothing of it is this month's).
import { allianceWar, type Decided } from '../../../src/campaign/domination';
import { warNotices, type OwnWarOver } from '../../../src/campaign/finish';
import { atWar, bloc, theName } from '../../../src/campaign/game';
import { foughtOn, laidDown, lostWar, type LostWar } from '../../../src/campaign/laydown';
import { lastAct, standings } from '../../../src/campaign/turn';
import { turnToDate } from '../../../src/core/ticket';
import type { Game } from '../../../src/campaign/types';
import { cap, listed, type PageButton, type PageRow, type RoomPage } from './page-words';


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
  // (A small country in exile whose side has lost: its own end comes before the world's, until he says that he fights on.)
  const lost = lostRow(s, k);
  if (lost) return lost;
  if (act.open && !act.peace && endNow(s)) return {
    k, t: 'THE WAR IS DECIDED: CHOOSE ITS END', tone: 1,
    tip: 'The war between the alliances is over, and what follows is yours to choose: keep the peace and leave the world as it is, or turn on every nation still standing and fight for all of it. Nothing is lost by waiting: play on as you like, and choose when you are ready.',
  };
  if (act.own && !s.flags['close:took']) return { k, t: 'YOUR WAR IS OVER: TAKE THE VICTORY', tone: 1, tip: `${ownWords(s, act.own).how} The page counts your war. Nothing is lost by waiting: play on as you like.` };
  return null;
}

/** How a lost war stands, in words: where he leads it from, what is left, and who stands against him with nobody beside him. */
function lostWords(s: Game, w: LostWar): string {
  const me = s.nations[s.human!], seat = s.regions[me.capital]?.name ?? 'its colonies', name = theName(me);
  const home = w.home ? `${w.homeAll - w.home} of the ${w.homeAll} provinces of your home ground are` : 'all of your home ground is';
  return `You lead ${name} from ${seat}, ${home} in enemy hands, and ${w.held === 1 ? 'one province is' : `${w.held} provinces are`} left under your flag. ${cap(listed(w.foes.map((id) => theName(s.nations[id]))))} ${w.foes.length === 1 ? 'fights' : 'fight'} against you, and no great power fights beside you.${w.still >= 6 ? ` No ground has been won or lost for ${months(w.still)}.` : ''}`;
}
/** The list's row for it: gone for a year once he has said that he fights on. */
function lostRow(s: Game, k: string): { k: string; t: string; tone: number; tip: string } | null {
  const w = lostWar(s);
  if (!w || (!laidDown(s) && foughtOn(s))) return null;
  if (laidDown(s)) return { k, t: 'YOU LAY DOWN YOUR ARMS THIS MONTH', tone: 1, tip: 'The war ends for you as this month ends. Until then you can take your word back on the page THE LAST ACT.' };
  return { k, t: 'YOUR COUNTRY IS IN ENEMY HANDS', tone: 1, tip: `${lostWords(s, w)} You can lay down your arms on the page THE LAST ACT and see your war counted, or fight on for as long as you like.` };
}
/** THE LAST ACT of a player whose war is lost: how it stands, his war counted so far, and the two ways on. Null everywhere else. `asked`: he has pressed once; `up`: the month is his to act in. */
export function lostPage(s: Game, asked: boolean, up: boolean): RoomPage | null {
  const w = lostWar(s), me = s.human;
  if (!w || !me) return null;
  const said = laidDown(s), name = theName(s.nations[me]);
  const on: PageButton = { label: said ? 'NO, WE FIGHT ON' : 'FIGHT ON', act: 'dom:lay:no', ok: up, tip: said ? 'Takes your word back: nothing has been signed yet.' : 'The war goes on, and the list says no more of this for a year. The page stays open to you.' };
  const top: (PageButton & { danger?: boolean })[] = said ? [on]
    : asked ? [{ label: 'YES, LAY THEM DOWN', act: 'dom:lay:yes', ok: up, tip: `${cap(name)} leaves the war as this month ends, and your part in it is over. You can take it back until then.`, danger: true }, on]
      : [{ label: 'LAY DOWN YOUR ARMS', act: 'dom:lay', ok: up, tip: `${cap(name)} gives up, and the war ends for you. You are asked once more.`, danger: true }, on];
  return {
    id: 'lastact', title: 'THE LAST ACT', headline: said ? 'You lay down your arms' : 'Your country is in enemy hands',
    note: `${lostWords(s, w)} ${said ? `${cap(name)} lays down its arms to ${theName(s.nations[w.to])} as this month ends. You can take your word back until then.` : 'You can lay down your arms and see how your war is counted, or fight on for as long as you like.'}`,
    top, sections: [{ heading: 'YOUR WAR SO FAR', text: '', rows: [...ledRows(s, me, { ...warLost(s, me), end: s.turn }), { nat: '', title: `${w.held === 1 ? 'One province' : `${w.held} provinces`} under your flag today`, lines: [`${w.began} were yours when the war began.`], buttons: [] }] }],
  };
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

/** The war of a player whose country has fallen, from the roll: the first and last month he led it, whom it fell to, and whom it had brought down itself, each once. */
function warLost(s: Game, me: string): { since: number; end: number; to: string; beat: { nat: string; turn: number }[] } {
  const last = [...s.passings].reverse().find((p) => p.kind === 'fell' && p.nat === me);
  const beat = new Map<string, number>();
  for (const p of s.passings) if (p.kind === 'fell' && p.by === me && p.nat !== me && s.nations[p.nat]) { beat.delete(p.nat); beat.set(p.nat, p.turn); }
  return { since: s.flags.seat ?? 1, end: last?.turn ?? s.nations[me]?.fellOn?.turn ?? s.turn, to: last?.by ?? s.nations[me]?.fellOn?.to ?? '', beat: [...beat].map(([nat, turn]) => ({ nat, turn })) };
}

/** The figures under the card of his own country's fall: whom it fell to, how long he led it, and whom it had beaten (its home provinces where it beat nobody). `facts` are the roll's own, told of every other country. */
export function fallFacts(s: Game, me: string, facts: EndCard['facts']): EndCard['facts'] {
  const w = warLost(s, me);
  return [...facts.slice(0, 1), { label: 'You led it for', value: months(Math.max(1, w.end - w.since + 1)) }, ...(w.beat.length ? [{ label: w.beat.length === 1 ? 'Country it brought down' : 'Countries it brought down', value: String(w.beat.length) }] : facts.slice(1, 2))];
}

/** That war in two rows: how long he led it, and what it brought down. */
function ledRows(s: Game, me: string, w: ReturnType<typeof warLost>): PageRow[] {
  const row = (title: string, line = ''): PageRow => ({ nat: '', title, lines: line ? [line] : [], buttons: [] });
  const name = theName(s.nations[me]), free = w.beat.filter((b) => s.nations[b.nat].alive);
  return [
    row(`You led ${name} for ${months(Math.max(1, w.end - w.since + 1))}`, `From ${date(w.since)} to ${date(w.end)}.`),
    row(w.beat.length ? `${w.beat.length === 1 ? 'One country' : `${w.beat.length} countries`} fell to you` : 'No country fell to you',
      w.beat.length ? `${w.beat.map((b) => `${cap(theName(s.nations[b.nat]))} in ${date(b.turn)}`).join(', ')}.${free.length ? ` ${cap(listed(free.map((b) => theName(s.nations[b.nat]))))} ${free.length === 1 ? 'is' : 'are'} free again.` : ''}` : ''),
  ];
}

/** The same war counted at the head of the page GOALS, which is the one page a beaten player still has. */
export function fallCounted(s: Game, me: string): { heading: string; text: string; rows: PageRow[] } {
  const w = warLost(s, me), name = theName(s.nations[me]);
  return { heading: 'YOUR WAR, COUNTED', text: s.nations[w.to] ? `${cap(name)} fell to ${theName(s.nations[w.to])} in ${date(w.end)}.` : `${cap(name)} fell in ${date(w.end)}.`, rows: ledRows(s, me, w) };
}
