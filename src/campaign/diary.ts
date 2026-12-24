// The war diary (release 2).
//
// Brian, 27 November 2026 13:40Z, yes to the playtester's idea: "a war diary: once a month, one line in a period voice
// about your biggest win and worst loss". As the player's month opens, one entry is set down for the month gone:
//
// 1. Only the land battles his own corps fought in that month (not a walk-in, not an ally's fight without him).
// 2. The biggest win is the one that cost the enemy most (men lost and taken prisoner); the worst loss is the defeat
//    that cost him most men. A month without either says so; a month without any battle is a quiet one, unless
//    ground changed hands in his war all the same (a walk-in, a town guard beaten with no corps of his there): then the
//    entry says what was lost and what was taken, and never "quiet". (The campaign playtest of 22 December 2026: the
//    diary said "Quiet on every front" in months when provinces were lost.)
//    The month is the one his month card tells: from the opening of his month to the opening of the next, so the moves of
//    the countries that go before him are in the entry of the month that has just closed. (The campaign playtest of
//    24 December 2026: the entry went by the calendar, so a German attack told on Greece's card for August stood in the
//    diary's September, beside a card that said something else.)
// 3. Its words are picked from data/campaign/diary.json by a hash of the war's seed and the month: no die of the war's is
//    thrown, so the war is the one it would have been without it.
// 4. It is the player's own, and words only: no rule reads it. It is told in the month's news and kept on the diary page,
//    whose door is on the month's report.
//
// With the switch off nothing here is read and nothing is written.

import data from '../../data/campaign/diary.json';
import { hashString } from '../core/rng';
import { turnToDate } from '../core/ticket';
import { annexTold } from './annexasks';
import { manyName, placeName, theName } from './game';
import type { BattleReport, Game, Region } from './types';

export const DIARY = data as { keep: number; shown: number; round: number; win: string[]; loss: string[]; noWin: string[]; noLoss: string[]; quiet: string[]; quietGap: number; fellQuiet: string[]; lostQuiet: string[]; wonQuiet: string[]; wonAlso: string[] };

/** The switch: a grand campaign's own, off unless the release 2 ship list or the player turns it on. */
export const diaryOn = (g: Game): boolean => g.flags.diary === 1;

/** Turns the switch on or off at any time. Off forgets the diary. */
export function setDiary(g: Game, on: boolean): boolean {
  if (on) { g.flags.diary = 1; return true; }
  delete g.flags.diary;
  delete g.stories.diary;
  return true;
}

const pick = (g: Game, what: string, list: string[]): string => list[hashString(`diary:${g.seed}:${g.turn}:${what}`) % list.length];
const round = (n: number): string => Math.max(DIARY.round, Math.round(n / DIARY.round) * DIARY.round).toLocaleString('en-US');
/** A line that sets a reverse against a success before it. (The campaign playtest of 24 December 2026, second look: "Nothing to cheer about this month. Against that, El Agheila, where 7th Armoured Division was driven back.") */
const TURNS = /^(?:Against that|But)\b/;
const fill = (t: string, v: Record<string, string>): string => t.replace(/\{(\w+)\}/g, (_, k: string) => v[k] ?? '');

/**
 * Whether something `nat` did in `turn` belongs to the entry for `month`, the one that closes as his next month opens:
 * his card's month, which runs from his own turn to his next. What the countries that go before him do as the month
 * turns is the last of it, and what they did as `month` itself opened was told in the entry before. (The first entry of
 * all has none before it, and tells the whole of its month.) So nothing is told twice and nothing is left out.
 */
function within(g: Game, me: string, month: number, turn: number, nat: string): boolean {
  const at = g.order.indexOf(nat), first = at >= 0 && at < g.order.indexOf(me);
  return turn === month + 1 ? first : turn === month && (!first || !g.stories.diary?.length);
}

/** A quiet month's words, none that the last entries have used. */
function quietWords(g: Game): string {
  const late = (g.stories.diary ?? []).slice(-DIARY.quietGap);
  const fresh = DIARY.quiet.filter((q) => !late.some((e) => e.text.endsWith(q)));
  const said = pick(g, 'quiet', fresh.length ? fresh : DIARY.quiet);
  // (The campaign playtest of 24 December 2026: October 1939 read "Quiet on every front" in the month of a fleet victory
  // and of raids on London. His corps had no battle, which is all a quiet month means here; "every front" says more than
  // that. So the line that says it is kept for a month in which nothing of his was fought on land, at sea or in the air,
  // and any other quiet month takes one of the lines that speak of the corps alone. That month's pick is the same as
  // before wherever it was not that line; the quiet months after it may take other lines than they did, since no line
  // is used again while the last entries still hold it.)
  const wide = (q: string): boolean => q.includes('every front');
  if (!wide(said) || !foughtElsewhere(g)) return said;
  const rest = (fresh.length ? fresh : DIARY.quiet).filter((q) => !wide(q));
  return rest.length ? pick(g, 'quiet', rest) : said;
}

/**
 * Whether anything of his was fought in the month gone that the diary's own battles do not count: a fleet action or a
 * shore bombardment with his ships in it or on his coast, an air battle or a raid by his planes or on his ground, or a
 * fight on land by his town guards alone.
 */
function foughtElsewhere(g: Game): boolean {
  const me = g.human ?? '', month = g.turn - 1;
  const his = (turn: number, by: string, on: string, sides: { nat: string }[]): boolean => within(g, me, month, turn, by) && (by === me || on === me || sides.some((u) => u.nat === me));
  return (g.seaReports ?? []).some((r) => his(r.turn, r.attNat, r.defNat, [...r.att, ...r.def]))
    || (g.airReports ?? []).some((r) => his(r.turn, r.attNat, r.defNat, [...r.att, ...r.def]))
    || (g.shoreReports ?? []).some((r) => his(r.turn, r.nat, r.defNat, []))
    || g.reports.some((r) => !r.yielded && his(r.turn, r.attNat, r.defNat, [...r.attackers, ...r.defenders]));
}

/**
 * The countries that fell in a month in which his own corps had no battle, or null where none did. (A fall may also come
 * as the month turns, by an event of the war and in nobody's move: his card has it that month, and so has the entry, and
 * the next one does not name it again.)
 */
function fellMeanwhile(g: Game, me: string, month: number): string | null {
  const last = g.stories.diary?.[g.stories.diary.length - 1]?.text ?? '';
  const gone = [...new Set(g.passings.filter((p) => p.kind === 'fell' && p.nat !== me && !(p.how === 'annexed' && p.by === me && g.human === me && annexTold(g, me, p.turn)) && !!g.nations[p.nat] && !last.includes(g.nations[p.nat].name)
    && (p.turn === month + 1 || within(g, me, month, p.turn, p.by))).map((p) => p.nat))];
  if (!gone.length) return null;
  const names = gone.slice(0, 3).map((n) => theName(g.nations[n]));
  const fallen = names.length > 1 ? `${names.slice(0, -1).join(', ')} and ${names[names.length - 1]}` : names[0];
  return fill(pick(g, 'fellquiet', DIARY.fellQuiet), { fallen });
}

/** One of his battles, as the diary sees it: whether he won it, what it cost each side, and his corps that fought. */
interface Fought { r: BattleReport; won: boolean; ours: number; theirs: number; prisoners: number; unit: string; foe: string }

function fought(g: Game, r: BattleReport, me: string): Fought | null {
  if (r.yielded) return null;
  const att = r.attackers.some((u) => u.nat === me && !u.guard), def = r.defenders.some((u) => u.nat === me && !u.guard);
  if (!att && !def) return null;
  const attWon = r.level.endsWith('victory');
  const mine = att ? r.attackers : r.defenders, theirs = att ? r.defenders : r.attackers;
  const own = mine.filter((u) => u.nat === me && !u.guard).sort((a, b) => b.divs - a.divs || b.men - a.men);
  const foeNat = theirs.reduce<{ nat: string; men: number } | null>((best, u) => (!best || u.men > best.men ? { nat: u.nat, men: u.men } : best), null)?.nat ?? (att ? r.defNat : r.attNat);
  return {
    r, won: att ? attWon : !attWon,
    ours: own.reduce((s, u) => s + u.lost, 0),
    theirs: theirs.reduce((s, u) => s + u.lost, 0) + (att && attWon ? r.prisoners : 0),
    prisoners: att && attWon ? r.prisoners : 0,
    unit: own[0]?.name ?? 'our troops',
    foe: g.nations[foeNat]?.adj ?? foeNat,
  };
}

/**
 * "Lille", "Lille and Arras", "Lille, Arras and Amiens", "Lille, Arras and 4 more provinces": the worthiest first, each
 * as it reads inside a sentence ("the Ruhr").
 */
function places(list: Region[]): string {
  const by = [...list].sort((a, b) => b.fac - a.fac || a.id - b.id).map((r) => placeName(r.name));
  if (by.length <= 1) return by[0] ?? '';
  if (by.length === 2) return `${by[0]} and ${by[1]}`;
  return by.length === 3 ? `${by[0]}, ${by[1]} and ${by[2]}` : `${by[0]}, ${by[1]} and ${by.length - 2} more provinces`;
}

/**
 * A month in which his corps fought no battle, and ground changed hands in his war all the same: what the diary says of
 * it, or null where none did. Lost: a province that was his when the month opened on it and that a country he is at war
 * with holds now. Taken: one that is his now and was held by a country he is at war with, or by one that has since
 * fallen. Only the last change of hands is kept on a province (Region.since, Region.prev), so a place lost and retaken
 * inside the month is neither. Ground handed over in peace, to an ally or by a treaty, is not the diary's.
 */
function groundMoved(g: Game, me: string, month: number): string | null {
  const foe = (nat: string | null): boolean => !!nat && nat !== me && !!g.nations[nat] && (g.nations[me]?.atWar ?? []).includes(nat);
  const lost = g.regions.filter((r) => within(g, me, month, r.since, r.ctrl) && r.prev === me && foe(r.ctrl));
  // (The campaign playtest of 24 December 2026, second look: the Soviet Union's first entry said "our flag went up over
  // Brest and Bialystok", both his from the first day. Ground handed out as the war is laid out also carries the first
  // month, and the mark of its first mover's turn (Region.since 1, 'fellP' 0). So in the war's first month only ground
  // taken in a later turn than that counts. The one country that moves first, whose own marches carry the same mark,
  // is told nothing of ground gained without a battle in that month.)
  const given = (r: Region): boolean => r.since === 1 && !g.flags[`fellP:${r.id}`];
  const gained = g.regions.filter((r) => r.since === month && !given(r) && r.ctrl === me && r.prev !== me && (foe(r.prev) || (!!r.prev && !!g.nations[r.prev] && !g.nations[r.prev].alive)));
  if (!lost.length && !gained.length) return null;
  // Whose army holds most of what was lost.
  const tally = new Map<string, number>();
  for (const r of lost) tally.set(r.ctrl, (tally.get(r.ctrl) ?? 0) + 1);
  const taker = [...tally.entries()].sort((a, b) => b[1] - a[1] || (a[0] < b[0] ? -1 : 1))[0]?.[0] ?? '';
  const v = { lost: places(lost), gained: places(gained), adj: g.nations[taker]?.adj ?? taker };
  if (!lost.length) return fill(pick(g, 'wonquiet', DIARY.wonQuiet), v);
  const first = fill(pick(g, 'lostquiet', DIARY.lostQuiet), v);
  return gained.length ? `${first} ${fill(pick(g, 'wonalso', DIARY.wonAlso), v)}` : first;
}

/** The entry for the month before 'g.turn', from his battles in it. Null where nobody plays. */
export function diaryEntry(g: Game): string | null {
  const me = g.human;
  if (!me) return null;
  const month = g.turn - 1;
  const all = g.reports.filter((r) => within(g, me, month, r.turn, r.attNat)).map((r) => fought(g, r, me)).filter((x): x is Fought => !!x);
  const head = `${turnToDate(month).label}.`;
  // (The campaign playtest of 24 December 2026, second look, find 6: "The news of the month is the fall of Estonia, Latvia
  // and Lithuania", in the diary of the country that took them.) Ground he took by a word to his cabinet (annexasks.ts)
  // is told first and as his own act, and whatever else the month brought comes after it.
  const entered = annexTold(g, me, month);
  if (entered && !all.length) return `${head} ${entered} ${groundMoved(g, me, month) ?? fellMeanwhile(g, me, month) ?? 'For our own corps, no battle.'}`;
  if (!all.length) return `${head} ${groundMoved(g, me, month) ?? fellMeanwhile(g, me, month) ?? quietWords(g)}`;
  const win = all.filter((x) => x.won).sort((a, b) => b.theirs - a.theirs || a.r.id - b.r.id)[0];
  const loss = all.filter((x) => !x.won).sort((a, b) => b.ours - a.ours || a.r.id - b.r.id)[0];
  const words = (x: Fought): Record<string, string> => ({ place: x.r.regionName, unit: x.unit, adj: x.foe, theirs: round(x.theirs), ours: round(x.ours), prisoners: round(x.prisoners) });
  // (A line that names a number is used only where that number comes to at least one 'round': a win with no prisoners
  // is not told by the words that count them, nor a fight that cost almost nothing by the words that count the cost.)
  const fit = (x: Fought, list: string[]): string[] => {
    const left = list.filter((t) => (['theirs', 'ours', 'prisoners'] as const).every((k) => !t.includes(`{${k}}`) || x[k] >= DIARY.round / 2));
    return left.length ? left : list;
  };
  const winText = win ? fill(pick(g, 'win', fit(win, DIARY.win)), words(win)) : pick(g, 'nowin', DIARY.noWin);
  // (After a month without a win there is nothing to set the loss against: a line that opens by turning is not used.)
  const lossText = loss ? fill(pick(g, 'loss', fit(loss, win ? DIARY.loss : DIARY.loss.filter((t) => !TURNS.test(t)))).replace('{unit} was ', manyName(loss.unit) ? '{unit} were ' : '{unit} was '), words(loss)) : pick(g, 'noloss', DIARY.noLoss);
  return `${head} ${entered ? `${entered} ` : ''}${winText} ${lossText}`;
}

/** The player's month opens: the month gone is set down, and told in the news. */
export function diaryMonth(g: Game, nat: string, tell: (text: string, region?: number) => void): void {
  // (Turn 1 opens on the war's first days: there is no month before it to set down, and what those days brought is told
  // with September's, as the first month card tells it.)
  if (!diaryOn(g) || nat !== g.human || g.turn <= 1) return;
  const book = (g.stories.diary ??= []);
  if (book.some((e) => e.t === g.turn - 1)) return;
  const text = diaryEntry(g);
  if (!text) return;
  book.push({ t: g.turn - 1, text });
  if (book.length > DIARY.keep) book.splice(0, book.length - DIARY.keep);
  // (The campaign playtest of 22 December 2026: the month's report gives a line of news by its first sentence, and the
  // entry's first sentence is its month, so the report's row read "From the war diary: September 1940." and no more.
  // The month goes in front of the colon, and the row's sentence is the entry's news. The diary's page keeps the entry
  // as it was written, its month at its head.)
  const head = `${turnToDate(g.turn - 1).label}.`;
  tell(text.startsWith(`${head} `) ? `From the war diary, ${head.slice(0, -1)}: ${text.slice(head.length + 1)}` : `From the war diary: ${text}`);
}

/** The diary page's entries, the latest first. */
export const diaryEntries = (g: Game): { t: number; text: string }[] => (diaryOn(g) ? (g.stories.diary ?? []).slice(-DIARY.shown).reverse() : []);
