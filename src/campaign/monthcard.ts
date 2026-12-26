/**
 * The month's report on one card (Version 82). Display only: no rule reads it, and it changes no game, no save
 * and no history hash. The design director's rulings 64 and 65 set what the card holds and in what order; the art
 * director's brief (art-director/turn-report) sets its look. Three calls serve both interfaces:
 *
 *   monthMark(g)         what an interface keeps as the player's month opens, before he gives an order
 *   monthOrders(g)       what he has on order, kept again in the mark as he ends his month (mark.orders)
 *   monthCard(g, mark)   the card, when his next month opens, for everything that has happened since the mark
 *
 * So the card counts his own attacks of the month with everything the others did after it, and what was delivered
 * is told from what he had on order when he handed the month over.
 *
 * The order (ruling 64): what needs his decision first, his own war before anyone else's, bad news before good of
 * the same weight. 1 warnings that need a decision; 2 war and peace that involve him; 3 ground, cities lost, then
 * cities won, then provinces as one count a front; 4 sea and air, losses first; 5 goals and honours; 6 home;
 * 7 elsewhere; 8 letters. Within a class the larger first. Classes 1 and 2 are the red bands at the top (at most
 * two; a great power entering the war or falling always takes the first), and the pictured lead story is the first
 * row from class 3 down.
 *
 * "The larger first" (rulings 84 and 95): every item has a weight, and what is stamped LOST ranks at twice its
 * weight, so bad news leads good news until the good news is twice its size. HELD and WON count once.
 *   On the ground the weight is the men both sides lost, with his side's men cut off, and the place adds by its rank
 *   on the map: a town half a corps, a city a corps and a half, a capital more than any ordinary battle of the month,
 *   open country nothing. (Until the campaign playtest of 24 December 2026 only his own side's men counted here, while
 *   the sea and the air counted both: so a great win that cost him little could never lead. In August 1941 its Germany
 *   beat 178,546 men at Lwow, and the pictured story was "Wilno is lost".) A ring that closes weighs all the men cut off. Battles, sieges, rings and surrenders are one list; the
 *   provinces lost or won without a battle come after it, one count a front.
 *   At sea and in the air the weight is what both sides lost, ships by class and aircraft by number, and a fleet
 *   meeting a fleet is never ranked below a single ship lost alone.
 * One measure runs across the three: the cost to build what was lost, counted in men (an infantry corps is its
 * men; a ship or an aircraft is the men its cost would have raised). The pictured lead story is the heaviest item
 * of ground, sea and air together, and a light ground item (a count, or a battle that cost less than a corps) never
 * takes the picture from a fleet action or a great ship sunk. The rows keep land first, then sea and air.
 */
import airNames from '../../data/campaign/air-names.json';
import { turnToDate } from '../core/ticket';
import { staffRuns, type DeskId } from './depth';
import { CAPITAL_BESIEGED, fallWarning, withinReach } from './danger';
import { NO_LAST_MONTH, ROME_HOLDS, majorsOf, stakeDue, stakeWarning } from './diplomacy';
import { ARSENAL, workLevel, yardLevel } from './arsenal';
import { BUDGET, PRODUCTION, ledger } from './economy';
import { EVACUATED, DEFENCE, allied, atWar, collapseScore, isPluralPlace, men, monthsUnfed, placeName, theName } from './game';
import { AIRWAR, loweredOf, loweredShort, loweredSum } from './air';
import { CLASSES, NAVY, shipCount, shipList } from './navy';
import { cityOrders, worksWord } from './orders';
import { prizeOut } from './prizes';
import { besieged, garrisonOf, guardMen } from './siege';
import { AIM_NEWS } from './aims';
import { FORCE_NEWS } from './forces';
import { GOAL_KEYS, GOAL_NAME, goalOf, goalState, type GoalKey } from './goals';
import { ANNEX_NEWS } from './annexasks';
import { inOrAt, prizeOf, townName, townSize } from './towns';
import { skyOf, skyView, weatherOn, zoneOfRegion, zoneOfSea, type SkyView } from './weather';
import { menRules, raisable } from './manpower';
import { bureauCost } from './research';
import { MEN_PER_DIV, type AirReport, type Game, type Headline, type SeaSide, type ShipClass, type Ships } from './types';
import { cityDefences } from './citydefences';
import { harbourOf } from './air';
import { berthsNews } from './berthsea';
import { seaSaid, seaWhere } from './sea-words';
import { rowsWaitingOnRows, struckOnCard } from './arrivalwaits';
import { inExile } from './exile';
import { ordinal } from './armies';
import { CROSSED, foldFloods, type ReadLine } from './newsfold';
import { turnedLine } from './warpurse';
import { cededNotLost } from './parley';
import { wentHome } from './liberation';
import { SHAM_SEEN } from './spyreport';

export type CardTone = 'good' | 'bad' | 'warn' | 'plain';
/** The eight pictures both builds have (art-director/raid-card/targets). */
export type CardPicture = 'troops' | 'fieldworks' | 'town' | 'fleet' | 'factories' | 'rail-yard' | 'harbour' | 'airfield';
export interface CardFigure { n: string; label: string }
/** The battle report a row opens. */
export interface CardReport { type: 'land' | 'sea' | 'air' | 'shore'; id: number }

/** Something on order: a unit or a work, and where it will stand. */
export interface MonthOrder { id: number; what: string; unit: boolean; mark: string; label: string; plural: string; name: string; region: number; /** The work's sign ('field', 'aa'...): a field is told by it, not its label, which the airfield switch renames. */ sign?: string }

/** What an interface keeps as the player's month opens: where each list stood and who held what; and, as he ends it, what was on order. */
export interface MonthMark {
  turn: number;
  h: number; r: number; s: number; a: number; shore: number;
  /** Who held each province. */
  before: string[];
  /** The countries at war with anyone: a great power not among them that is at war a month later has entered the war. */
  warring: string[];
  orders: MonthOrder[];
  /** The enemy was within reach of his capital, or his country could give in, as the mark was taken (danger.ts): so that the card says it once. */
  reach?: boolean;
  /** Whether his country was at war as the month opened: the card says what the end of his last war, or his first, does to his industry (warpurse.ts). Absent from an older save's mark, and from a war's opening. */
  war?: boolean;
}

/**
 * A band: class 1 of the ranking, the dated warning, red; class 2 (WAR, FALLEN, FREED) brass on the dark ground, since red
 * is the warning's alone (ruling 160); and NEWS, brass too, for a line of news with a title of its own that is no war
 * and no fall (Britain stays out of Canada's war: ruling 211(b)).
 */
export interface CardBand {
  word: 'WAR' | 'WARNING' | 'FALLEN' | 'FREED' | 'NEWS';
  /** A warning's own short title ('Coast watch'). */
  title?: string;
  /** The flags, at most two. */
  nats: string[];
  /** The headline, of about eight words, and the whole line of news it was cut from. */
  head: string;
  text: string;
  week: number;
  /** The month the news is dated in, where that is not the card's own ('July'): the days after the month turned, before his own month opened. */
  month?: string;
  /** Its date as the card prints it: 'week 3', or 'as July opens' for news of the month that has just turned (see dateWords). */
  when: string;
  /** A place on the map to show: the news's own, or the capital of the country it names. */
  region?: number;
  /** FREED by his own side: the band's field and left edge take the rows' good-news green (the art director, 82.1). */
  good?: boolean;
  /**
   * A country in danger whose warning ends with the help of his home ground's first alarm (ruling 211(c)): SHOW ON MAP
   * does what a press on the tray's red row does, picking up that army and centring the town (the UI director's words, section 2).
   */
  alarm?: boolean;
  /**
   * The month of grace is spent (ruling 120): the standing warning of the months after a LAST MONTH lead, while the
   * campaign goes on. Its head is the warning's own title ('Rome holds, for now'), the label WARNING sits on a cream
   * plate in red letters and the band's bright edge turns cream (the art director's turn-report brief), so it cannot
   * be taken for the band of the months before.
   */
  spent?: boolean;
  /**
   * The sentence that says what to do, printed small where the date stands: with `spent`, 'There will be no last
   * month: hold all six.'; on the band of a country in danger (danger.ts), 'Hold Berlin, or win back home ground.'
   */
  note?: string;
  /**
   * A second line under the headline, printed in full and never cut: a band that must be read whole (ruling 133(a),
   * the country in danger: what is lost, and that the campaign ends with it). The band is as tall as the line needs.
   */
  sub?: string;
}

/** One of the six score boxes. A box with nothing to count is left out. */
export interface CardBox {
  key: 'provinces' | 'battles' | 'men' | 'sea' | 'air' | 'treasury';
  label: string;
  figure: string;
  sub: string;
  tone: CardTone;
}

/** A row of the player's fronts. The lead story is a row too, drawn large. */
export interface CardRow {
  /** Ruling 64's class: 2 for a band's item that found no band (red for a warning, else brass), 3 ground, 4 sea and air, 5 goals and honours. */
  cls: number;
  arm: 'land' | 'sea' | 'air' | null;
  picture: CardPicture | null;
  /** The sign in the disc: a key of the order signs ('inf', 'arm', 'art', 'hull', 'cv', 'ss', 'bmr', 'ftr', 'eng', 'para', 'star'), or '' for none. */
  sign: string;
  place: string;
  /** One word, or '': WON, LOST, HELD, BESIEGED, HIT, MISSED, SUNK, BLOCKED. The row's edge and its tag share the tone. */
  tag: string;
  /**
   * The word that goes with the tag and the other side's name in words, beside its flag, so that the row reads whole
   * with no picture (the UI director's words for ruling 211, section 5): "Monterrey WON from Mexico", "Guadalajara
   * LOST to Mexico", "Seattle HELD against Canada", "Pittsburgh BESIEGED by Canada", "Toronto WON against Canada".
   */
  join?: { word: string; name: string };
  tone: CardTone;
  /** The flag on the left and the flag after "against". */
  ours: string | null;
  theirs: string | null;
  /** One sentence. */
  line: string;
  /** One figure, or two for a land battle: ours first, theirs second. */
  figures: CardFigure[];
  /** The place a pin shows on the map, a province or a sea of the chart; and the battle report the row opens. */
  region?: number;
  sea?: number;
  report?: CardReport;
  week: number;
  /** The month the item is dated in, where that is not the card's own ('July'). */
  month?: string;
  /** Its date as the card prints it: 'week 3', or 'as July opens' (see dateWords). */
  when: string;
  /** For the lead story: the kind word of its tag, a headline of about eight words, one line on what follows from it, and three figures. */
  kind: string;
  head: string;
  follows: string;
  facts: CardFigure[];
  /**
   * The lead of the month a campaign's stake falls due on him (ruling 118(f); see stakeDue): no picture, the frame in
   * the warning band's red, `ours` the flag drawn large, the tag LAST MONTH on a cream plate, `line` the short line
   * under the headline in place of the two flags, `follows` the sentence under the frame, two figures, and SHOW ON
   * MAP alone. That month the card has no warning band of the same title.
   */
  stake?: boolean;
}

export interface CardHome {
  sign: string; count: number; text: string; place: string; region?: number;
  /** Next month's: drawn in grey. */
  next?: boolean;
  /** Works that are not counted (ruling 133(g)): 'Anti-aircraft guns ready', with the place and the level under it and no number before it. */
  bare?: boolean;
  /** A whole force he asked for (forces.ts), told beside the units of it that came this month. */
  force?: true;
}
export interface CardStaff { /** The whole line of news, and its short form for the card: the desk, then what it did ('Research: 2 teams set to work'). */ text: string; short: string; desk: string; sign: string; /** True while the staff still runs that desk: the button takes it back from next month. */ mayTake: boolean }
export interface CardElse { nat: string; text: string; /** The whole line of news. */ full?: string; region?: number }
export interface CardLetter { text: string; by: string; unit?: number }

export interface MonthCard {
  /** The month reported, as a turn and in words; and whose card it is. */
  turn: number;
  month: string;
  viewer: string;
  /**
   * The card that opens a campaign (ruling 123(b)): it reports no month of his, so it is headed by the moment and
   * not by a month ('As July 1943 opens': see cardHead), and its fronts line never calls the month quiet.
   */
  opening?: boolean;
  bands: CardBand[];
  boxes: CardBox[];
  lead: CardRow | null;
  /** In the rows' place when nothing was fought: 'A quiet month.', or under a band that there was no fighting on his fronts. Empty otherwise. */
  quiet: string;
  /** Every row but the lead, in order. `show` of them show at first; `count` is the fold's label ('ALL 9 BATTLES'). */
  rows: CardRow[];
  show: number;
  count: string;
  /** A line under the rows: the convoys' month. */
  foot: string;
  /** At home: what was delivered, what was researched, anything else of his own, and next month's deliveries. */
  home: CardHome[];
  /**
   * The line when men run out (ruling 133(d)(1)): the reserve cannot fill a corps of one division and the treasury
   * holds more than three months' income. The first line AT HOME, with OPEN THE ARSENAL beside it; the first month
   * and then every third while it lasts (menOutLine).
   */
  menOut?: string;
  research: string[];
  /** Other news of home, each cut to a line or two of whole words; and the same lines whole, for a hover. */
  also: string[];
  alsoFull: string[];
  /** How many of those lines, the first of them, say that a store of his is empty, or that his industry turned to war or peace: the box's first lines, before what was delivered. Absent where none is. */
  dry?: number;
  /** What his staff did. It stands: the button takes the desk back from next month. */
  staff: CardStaff[];
  elsewhere: CardElse[];
  letters: CardLetter[];
  /** Lines of the month's news that are not on the card. They are all in the newsreel. */
  more: number;
  /**
   * THE SKY (weather, rulings 127 and 143(b)): after the rows of news and before AT HOME, never a warning. Closed zones
   * where he flies or fights first, a line each; cloud on one line; then one line for the clear sky, always. Only in a
   * campaign with weather.
   */
  sky?: SkyView;
  /**
   * The telling (arrivalwaits.ts): a muted line for each of his dated arrivals that waits only for another arrival to
   * form, every month it waits; first, in the month a told row held for its place is struck, the struck line that ends
   * its muted line (`struckOnCard`, the UI director's section 11 (a)), on the strike month's own card only (her
   * section 12, A1). Absent where there is none.
   */
  waits?: string[];
  /**
   * (City defences, the switch on.) A row's label is never cut: where the browser would shorten a long one with three
   * dots, it goes on to a second line (the UI director, 27 Nov 2026 01:41Z, "Length"). Display only. Absent with the
   * switch off, so the card is as shipped.
   */
  wrap?: true;
}

const num = (n: number): string => Math.round(n).toLocaleString('en-US');
const cap = (s: string): string => s.charAt(0).toUpperCase() + s.slice(1);
const plural = (n: number, one: string, many = `${one}s`): string => `${n} ${n === 1 ? one : many}`;
const WORDS = ['No', 'One', 'Two', 'Three', 'Four', 'Five', 'Six', 'Seven', 'Eight', 'Nine', 'Ten'];
const count = (n: number): string => WORDS[n] ?? String(n);
/** The first sentence of a line of news, without its full stop. */
// (A full stop after an abbreviation or an initial ends no sentence: "No. 1 Bomber Group bombs Hamburg." The Playtester, Version 82.1.
// Nor does a German ordinal at the head of a name, "2. Fliegerdivision bombs Rotterdam": the third playtester, 84.3.1. It is
// taken for one at the head of the line, after "the" or in a bracket, or wherever the word after it is one that follows
// a number in the air forces' names (ruling 220's ladders: Fliegerdivision, Jagddivision, Dywizjon...), so "3. Fliegerdivision
// and 1. Jagddivision strike..." holds together and "reduced to 2. The army..." still ends there.)
const ABBR = /(?:^|[\s(])(?:Nos?|St|Mt|Ft|Gen|Lt|Col|Maj|Capt|Adm|Dr|Mr|Mrs)\.$|(?:^|[\s.(])[A-Z]\.$|(?:^|\b[Tt]he |\()\d{1,2}\.$/;
const reEsc = (s: string): string => s.replace(/[.*+?^${}()|[\]\\]/g, '\\$&');
const ORDINAL_WORDS = [...new Set(Object.values((airNames as unknown as { ladders: Record<string, { form: { ftr: string; bmr: string } }[]> }).ladders)
  .flat().flatMap((r) => [r.form.ftr, r.form.bmr]).map((f) => /^\{n\}\. (\S+)/.exec(f)?.[1]).filter((w): w is string => !!w))];
const ORDINAL_NEXT = new RegExp(`^ (?:${ORDINAL_WORDS.map(reEsc).join('|')})(?=[\\s,.;:)]|$)`);
const first = (text: string): string => {
  const stop = /[.!?](?=\s|$)/g;
  for (let m = stop.exec(text); m; m = stop.exec(text)) {
    const head = text.slice(0, m.index + 1);
    const ordinal = /\b\d{1,2}\.$/.test(head) && ORDINAL_NEXT.test(text.slice(m.index + 1));
    if (m[0] !== '.' || !(ABBR.test(head) || ordinal)) return head.replace(/[.!]$/, '');
  }
  return text.replace(/[.!]$/, '');
};
/** A line cut to a length a row can carry: at a colon or a comma if one falls in the last third, else at a word. */
const brief = (text: string, max: number): string => {
  if (text.length <= max) return text;
  const cut = text.slice(0, max + 1);
  const stop = Math.max(cut.lastIndexOf(': '), cut.lastIndexOf(', '), cut.lastIndexOf('; '));
  if (stop >= max * 0.6) return cut.slice(0, stop);
  return `${cut.slice(0, Math.max(cut.lastIndexOf(' '), max * 0.6))}…`;
};
/**
 * A head made of a line of news too long for it (24 months of Japan, read on 25 December 2026: "Cut off and out of
 * supply, 7th Division (Asahikawa) lays down…"): what stands in brackets goes first, then the clause that says how it
 * came about, which the line under the head has; it is cut only where that is still too long.
 */
const headOf = (text: string, max: number): string => {
  const steps = [(t: string): string => t.replace(/ \([^()]*\)/g, '').replace(/ men to enemy ships and aircraft on the crossing to /, ' men on the crossing to '), (t: string): string => cap(t.replace(/^(?:Cut off|Starved out|With nowhere|With [^,]+? (?:lost|knocked out))[^,]*, /, ''))];
  return brief(steps.reduce((t, step) => (t.length <= max ? t : step(t)), text), max);
};
/** A row's one sentence, kept to the room the row has: whole where it fits, else cut at a clause or a word. */
const sentence = (text: string, max: number): string => {
  if (text.length <= max) return text;
  const cut = brief(text.replace(/\.$/, ''), max - 1);
  return /[….]$/.test(cut) ? cut : `${cut}.`;
};
/**
 * A line for one of the foot boxes, kept to the room its lines have (the boxes are set in a typewriter face, so a
 * line's room is a count of letters). No word is cut and no name is cut in half: the whole sentence where it
 * wraps into the lines it has, else whole words, backing off from the middle of a name and from a word that
 * leads nowhere. A cut shows itself: it ends after a whole word with "…", never with a full stop where the
 * sentence did not end (the art director's rider of 2026-11-16).
 */
const linesAt = (text: string, per: number): number => { let n = 1, at = 0; for (const w of text.split(' ')) { if (at && at + 1 + w.length > per) { n++; at = w.length; } else at += (at ? 1 : 0) + w.length; } return n; };
const LITTLE = /^(a|an|the|of|at|in|on|to|with|for|from|by|and|or|but|its|their|his|is|are|was|were|be|been|has|have|had|can|could|will|would|may|must|not|no|it|they|he|we|that|which|as|if|so|than|then|when|while|before|after|until|because|about|out|up|off|into|over|under|near|round|against|between|who|whose)$/i;
export const wholeWords = (text: string, per: number, lines = 2): string => {
  const t = text.replace(/\s+/g, ' ').trim().replace(/[.]$/, '');
  const fits = (s: string): boolean => linesAt(s, per) <= lines;
  if (fits(`${t}.`)) return `${t}.`;
  const all = t.split(' ');
  const kept = [...all];
  const capital = (w: string | undefined): boolean => !!w && /^[A-Z0-9]/.test(w);
  const said = (): string => `${kept.join(' ').replace(/[,;:]$/, '')}…`;
  const back = (): void => { while (kept.length > 1 && (!fits(said()) || LITTLE.test(kept[kept.length - 1]) || (capital(kept[kept.length - 1]) && capital(all[kept.length])))) kept.pop(); };
  back();
  // ("Between" needs both its places: a line that has room for one of them ends before the word.)
  const pair = kept.lastIndexOf('between');
  if (pair > 0 && !kept.slice(pair).includes('and')) { kept.length = pair; back(); }
  return said();
};
/**
 * A cut that still says what the line had to say. A line that leads in with a colon has its point after it: the
 * cut keeps the whole of the first clause after the last colon, or the line is not cut. Any other keeps most of
 * its sentence, or it is not shown cut.
 */
const keepsPoint = (whole: string, cut: string): boolean => {
  const kept = cut.replace(/…$/, '');
  const colon = whole.lastIndexOf(': ');
  if (colon >= 0) { const end = whole.slice(colon + 2).search(/[,;] /); return end >= 0 && kept.length >= colon + 2 + end; }
  const all = whole.split(' ').length, n = kept.split(' ').length;
  return n >= 5 && n >= Math.ceil(all * 0.6);
};
/**
 * Fits lines of news into a foot box (the art director's rider of 2026-11-16, in place of "two lines, then cut").
 * Each is given whole while the box's lines last. One that will not fit is cut, the last first, and the box ends
 * there; but a line that loses its point when cut is not cut: it stays in the newsreel and the next is tried in
 * its place. Returns what is shown, each with its place in the list it came from.
 */
export function fitFoot(items: string[], per: number, lines: number, most: number, shorts: (string | undefined)[] = []): { text: string; at: number }[] {
  const out: { text: string; at: number }[] = [];
  let left = lines;
  for (let i = 0; i < items.length && out.length < most && left > 0; i++) {
    const whole = `${items[i].replace(/\s+/g, ' ').trim().replace(/[.]$/, '')}.`;
    const need = linesAt(whole, per);
    // (Nor does it take the whole box where another line waits and its short form leaves room for it.)
    const crowds = !!shorts[i] && need === left && i + 1 < items.length && linesAt(shorts[i]!, per) < left;
    if (need <= left && !crowds) { out.push({ text: whole, at: i }); left -= need; continue; }
    // (A line with a short form of its own, as the UI director words it, gives that where the whole will not fit.)
    const short = shorts[i];
    if (short && linesAt(short, per) <= left) { out.push({ text: short, at: i }); left -= linesAt(short, per); continue; }
    // (Where a line has a short form, it is never shown cut: the UI director, 25 November 2026, 15:04Z.)
    if (short) continue;
    const cut = wholeWords(whole, per, left);
    if (keepsPoint(whole, cut)) { out.push({ text: cut, at: i }); left = 0; }
  }
  return out;
}
/** A line of news that an air command, or a new group of one, forms (air.ts airUpkeep and growCommands). */
const AIR_FORMS = /^.+ forms in [^,]+(?:, a new group of .+)?\.$/;
/** The room the foot boxes have, in letters to a line: at home beside a sign and from the box's edge, elsewhere, and what a staff line may run to in all. */
const FOOT_ROOM = { home: 30, homeWide: 35, elsewhere: 36, staff: 44 };
const DESK_WORD: Record<string, string> = { research: 'Research', build: 'Build', towns: 'Towns', diplomacy: 'Diplomacy', spies: 'Spies', air: 'Air', navy: 'Navy' };
/** "Hamburg's", "Calais'". */
const of = (place: string): string => (/s$/i.test(place) ? `${place}'` : `${place}'s`);
/**
 * What a desk did, as the card says it: the desk, then the deed, in about forty letters and never a cut name. `all`
 * is the letters the line may run to in all; Infinity for a card whose lines wrap (the 3D game's), where the first
 * way of saying it is always taken and nothing is cut.
 */
export function staffShort(desk: string, text: string, all: number = FOOT_ROOM.staff): string {
  const word = DESK_WORD[desk] ?? `${desk.charAt(0).toUpperCase()}${desk.slice(1)}`;
  const room = all - word.length - 2;
  const said = first(text).replace(/^Your (advisers|staff|air staff|admirals|envoys|ministers|secret service|engineers|generals) /, '');
  // The first way of saying it that fits; the last is always short.
  const fit = (...tries: string[]): string => { const t = tries.find((x) => x.length <= room) ?? tries[tries.length - 1]; return `${word}: ${t.length <= room ? t : wholeWords(t, room, 1).replace(/\.$/, '')}`; };
  const teams = /^put (a|\d+) research teams? to work on (.+)$/.exec(said);
  if (teams) { const n = teams[1] === 'a' ? 1 : Number(teams[1]); return n === 1 ? fit(`1 team on ${teams[2].replace(/ \(\d+ months?\)/g, '')}`, '1 team set to work') : fit(`${n} teams set to work`); }
  const ordered = /^ordered (.+)$/.exec(said);
  if (ordered) {
    // ("X at P, Y at Q and Z at R": a piece without its place belongs to the one before.)
    const items = ordered[1].split(/, | and /).reduce<string[]>((xs, p) => { if (xs.length && !/ at /.test(p)) xs[xs.length - 1] += ` and ${p}`; else xs.push(p); return xs; }, []);
    const at = items[0].lastIndexOf(' at ');
    const what = (at < 0 ? items[0] : items[0].slice(0, at)).replace(/^the /, ''), where = at < 0 ? '' : items[0].slice(at + 4);
    const more = items.length - 1;
    return more ? fit(`${what}, ${where} and ${more} more`, `${what} and ${more} more`, `${items.length} orders placed`) : fit(where ? `${what}, ${where}` : what, what, '1 order placed');
  }
  // (Release 2, staffsells.ts; the replay of the campaign playtest of 24 December 2026, find 4: "sold your Greek exports for
  // a year, half to Canada and 1 more", with the second buyer and the sum lost.) A sale of his ministers': what it brings first.
  const SALE = /sold (your .+?|the .+?)(?: to ([^,]+?))? for a year(?:, half to (.+?) and half to (.+?))?, for ([\d,]+) a month(?: \([^)]*\))?/g;
  const sales = [...text.matchAll(SALE)], brings = sales.reduce((n, x) => n + Number(x[5].replace(/,/g, '')), 0).toLocaleString('en-US');
  const goods = sales.length > 1 ? 'your goods' : sales[0]?.[1] ?? '';
  // (The third look of that playtest: whose patience a sale costs stood only in the line's hover. A word of it is on the card.)
  const cross = [...new Set([...text.matchAll(/ a month \((?:the )?([^)]*?) loses? patience with you for it\)/g)].map((x) => x[1]))].join(' and ').replace(/United Kingdom/, 'Britain').replace(/United States/, 'America').replace(/ and the /g, ' and '), many = cross.split(/ and |, /).length;
  const angers = cross ? `; ${cross} ${many > 1 ? 'lose' : 'loses'} patience` : '', angry = many > 1 ? `${many} powers angered` : `${cross} angered`;
  // (Release 2, staffspends.ts: "spent 4,200: an infantry corps at Bucharest and two market halls. 3,100 kept back.")
  const paid = /^spent ([\d,]+)(?:: (.+)| in your towns)$/.exec(said);
  if (paid) {
    const kept = /([\d,]+) kept back\./.exec(text)?.[1], on = paid[2] ?? 'your towns';
    return fit(`${paid[1]} spent on ${on}${kept ? `; ${kept} kept back` : ''}${sales.length ? `; ${goods} sold for ${brings} a month${angers}` : ''}`, ...(angers ? [`${paid[1]} spent; goods sold for ${brings}; ${angry}`, `${paid[1]} spent; goods sold; ${angry}`] : []), `${paid[1]} spent on ${on}`, `${paid[1]} spent${kept ? `, ${kept} kept back` : ''}`, `${paid[1]} spent`);
  }
  if (sales.length) {
    if (angers) return fit(`${goods} sold for ${brings} a month${sales.length === 1 && sales[0][2] ? `, to ${sales[0][2]}` : ''}${angers}`, `goods sold for ${brings} a month${angers}`, `goods sold for ${brings}; ${angry}`, `goods sold; ${angry}`, `goods sold for ${brings} a month`);
    const [, , one, a, b] = sales[0], more = said.replace(SALE, '').split(/, | and /).filter((x) => x.trim()).length;
    return fit(`${goods} sold for ${brings} a month${sales.length > 1 ? '' : one ? `, to ${one}` : `, half to ${a} and half to ${b}`}${more ? `; and ${more} more` : ''}`, `goods sold for ${brings} a month`, 'goods sold');
  }
  const raids = /^flew (a|\d+) raids?: (.+)$/.exec(said);
  if (raids) {
    const n = raids[1] === 'a' ? 1 : Number(raids[1]);
    const cost = Number(/It cost (\d+) aircraft/.exec(text)?.[1] ?? 0);
    if (n > 1) return cost ? fit(`${n} raids, ${cost} aircraft lost`, `${n} raids flown`) : fit(`${n} raids flown`);
    const on = /^the (.+?) at (.+)$/.exec(raids[2]);
    const thing = on ? (/^ships/.test(on[1]) ? 'harbour' : on[1]) : '';
    return on ? fit(`a raid on ${of(on[2])} ${thing}`, `a raid on ${on[2]}`, 'a raid flown') : fit(`a raid on ${raids[2]}`, 'a raid flown');
  }
  const nearer = /^courted (.+?), which has moved a step towards us$/.exec(said);
  if (nearer) return fit(`${nearer[1]} moves a step towards us`, `${nearer[1]} moves a step nearer`, `courted ${nearer[1]}`, 'a country moves a step nearer');
  // Anything else: the first thing it did, and how many more. (A fleet sent to a sea is said the short way.)
  const deeds = said.split(/ and (?=[a-z])/).map((d) => d.replace(/^sent (the .+?) into (the .+)$/, '$1 to $2'));
  return deeds.length > 1 ? fit(`${deeds[0]} and ${deeds.length - 1} more`, deeds[0]) : fit(deeds[0]);
}
/** Other names a line of news gives a country. */
const ALSO_CALLED: Record<string, RegExp> = { UK: /\bBritain\b/, USA: /\bAmerica\b/, SOV: /\bRussia\b/ };

/** The room a band's head has, in letters. */
const BAND_ROOM = 76;
/** The room a row has for its sentence, in letters: less beside two figures. */
const ROW_ROOM = { one: 54, two: 44 };
/** "A", "A and B", "A, B and C". */
const listOf = (xs: string[]): string => (xs.length <= 1 ? xs.join('') : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);
/** A list cut to the room a band's sentence leaves it, before the verb is added: "A, B and 3 more", never a sentence with its verb cut off. */
const listIn = (xs: string[], room: number): string => {
  if (listOf(xs).length <= room) return listOf(xs);
  for (let k = xs.length - 1; k > 1; k--) { const s = `${xs.slice(0, k).join(', ')} and ${xs.length - k} more`; if (s.length <= room) return s; }
  return `${xs[0]} and ${xs.length - 1} more`;
};
/** A country's name as it reads after the first word of a sentence: "The Dominican Republic" becomes "the Dominican Republic". */
const midName = (s: string): string => s.replace(/^The /, 'the ');
const CLASS_WORD = /\b(?:sinks?|torpedoes) (\d+) ([A-Z][a-z]+) (submarines?|destroyers?|cruisers?|battleships?|carriers?|ships?|transports?)/;
/** A fleet's name as it reads in a sentence. */
const the = (name: string): string => (/^the /i.test(name) ? name.replace(/^The /, 'the ') : /^Force [A-Z]$/.test(name) ? name : `the ${name}`);
/** "A Polish", "An Italian". */
const an = (adj: string): string => `${/^[AEIOU]/i.test(adj) ? 'An' : 'A'} ${adj}`;
const SIGNS = new Set(['inf', 'arm', 'mot', 'cav', 'mtn', 'art', 'eng']);
const DESK_SIGN: Record<string, string> = { research: 'star', build: 'inf', diplomacy: 'star', spies: 'star', air: 'ftr', navy: 'hull' };
/** The news of a town building handed over (buildings.ts deliverCivic): what, where, finished or rebuilt, and the town's new title if it earned one. */
const CIVIC_NEWS = /^The (.+) at (.+) (?:is|are) (finished|rebuilt)\.( .+ is now an? .+\.)?$/;

/**
 * The sign of a build order in the staff's box (the art director's review of 82.1): the soldier is for infantry corps
 * only, so an order that opens with guns, a factory, a fort or another arm takes the star.
 */
function buildSign(text: string): string {
  const what = /(?:ordered|spent [\d,]+:) (.+?)(?: at |, | and |\.|$)/.exec(text)?.[1] ?? '';
  if (/anti-aircraft/i.test(what)) return 'aa';
  // (City defences: searchlights have no sign of their own yet, and take the star as any other work.)
  if (/searchlights/i.test(what)) return 'star';
  return /corps/i.test(what) && !/armou?red|panzer|tank|artillery|engineer|mountain|airborne|parachute|marine|cavalry|mechani[sz]ed|motori[sz]ed/i.test(what) ? 'inf' : 'star';
}

/** What the player has on order. An interface keeps it in the mark as he ends his month. */
export function monthOrders(g: Game, viewer: string | null = g.human): MonthOrder[] {
  if (!viewer || !g.nations[viewer]) return [];
  return cityOrders(g, viewer).filter((c) => !c.spied).flatMap((c) => c.lines.map((l) => ({ id: l.id, what: l.what, unit: l.unit, mark: l.mark, label: l.label, plural: l.plural, name: l.name, region: l.stands, sign: l.sign })));
}

/** What an interface keeps as the player's month opens. */
export function monthMark(g: Game, viewer: string | null = g.human): MonthMark {
  return {
    turn: g.turn,
    h: g.headlines.length, r: g.reports.length, s: g.seaReports.length, a: g.airReports.length, shore: g.shoreReports.length,
    before: g.regions.map((r) => r.ctrl),
    warring: Object.values(g.nations).filter((n) => n.alive && n.atWar.length > 0).map((n) => n.id),
    orders: monthOrders(g, viewer),
    ...(withinReach(g, viewer) ? { reach: true } : {}),
    ...(viewer && g.nations[viewer] ? { war: g.nations[viewer].atWar.length > 0 } : {}),
  };
}

/**
 * The mark for the first month of a war played from its opening. Everything since the game began is that month's
 * news, and the world was at peace before it: so the card for September 1939 carries the declarations that opened
 * the war, though they were made before the player's first month came round. Both interfaces take this mark while
 * the game is in its first month, and monthMark from the second.
 */
export function openingMark(g: Game, viewer: string | null = g.human): MonthMark {
  // (A country that opens at war has turned to war work before its first month: nothing is said of it.)
  const m = monthMark(g, viewer);
  return { ...m, h: 0, r: 0, s: 0, a: 0, shore: 0, warring: [], war: m.war ? undefined : m.war };
}
/** The mark as a month opens, whichever month it is. */
export const markFor = (g: Game, viewer: string | null = g.human): MonthMark => (g.turn === 1 ? openingMark(g, viewer) : monthMark(g, viewer));

/** The one measure across land, sea and air (ruling 95): the cost to build what was lost, counted in men. */
const CORPS_MEN = PRODUCTION.builds.inf.divs * MEN_PER_DIV;
const MEN_A_COST = CORPS_MEN / PRODUCTION.builds.inf.cost;
const shipMen = (c: ShipClass): number => (ARSENAL.ships[c].cost / ARSENAL.ships[c].count) * MEN_A_COST;
const shipsWeight = (s: Ships): number => CLASSES.reduce((t, c) => t + shipMen(c) * s[c], 0);
const greatShips = (s: Ships): boolean => s.bb + s.cv > 0;
/** The same from a line of news, which names the class in a word. */
const wordClass = (word: string): ShipClass => (/^battleship/.test(word) ? 'bb' : /^carrier/.test(word) ? 'cv' : /^cruiser/.test(word) ? 'ca' : /^submarine/.test(word) ? 'ss' : 'dd');
const PLANE_MEN = ((ARSENAL.air.ftr.cost / ARSENAL.air.ftr.count + ARSENAL.air.bmr.cost / ARSENAL.air.bmr.count) / 2) * MEN_A_COST;
/** What a place adds to the fight for it, by its rank on the map. A capital adds more than any ordinary battle of the month, and never less than this. */
const PLACE_MEN: Record<string, number> = { capital: 3 * CORPS_MEN, city: 1.5 * CORPS_MEN, town: 0.5 * CORPS_MEN };
/** A besieged town holds "at a cost" where the fight outside it cost half a corps, or more men than are shut in. */
const HEAVY_MEN = 0.5 * CORPS_MEN;
/** A province lost or won without a battle, in a front's count; and news that names no men and no ship. */
const PROVINCE_MEN = 1000, NEWS_MEN = 500, SHELLED_MEN = 2000;
/** The ground's three parts: the fighting in one list, the provinces counted a front, other news. */
const GROUND_FIGHTING = 0, GROUND_PROVINCES = 1, GROUND_NEWS = 2;
/**
 * What the month came to on the ground, in men like every weight here. (The campaign playtest of 24 December 2026, find 2:
 * "the front page tells the wrong story, the lead goes to the bloodiest single fight". A row weighed only the men of its
 * own fight, so Rouen and Cherbourg occupied stood under "Four German submarines sunk", and of twenty months with a
 * landing two led.) A row that tells a province adds this where the province is his side's as the card is made and was
 * not as his month opened, or the reverse; a fight whose ground changed hands again inside the month adds nothing.
 *   province  half a corps, what a town adds to the fight for it. Sized on Rouen and Cherbourg: two provinces occupied
 *             without a battle (47,000 with the count's own 2,000) stand above four submarines sunk (7,500), and a
 *             province lost cheaply (twice its weight, as all that is LOST) above a small attack thrown back.
 *   city      half a corps more, and a capital a corps and a half more: the same steps as the place's own rank. Kept
 *             this small for round one's case: a city lost (45,000, twice as LOST) must not take the picture back from
 *             a win that beat 178,546 men (Lwow over "Wilno is lost", tests/month-lead-both-sides-r2).
 *   harbour   half a corps more for a port he took from the sea, or lost: his ships' way in, or the enemy's.
 *   ashore    a corps more for a landing that still stands ashore as the card is made, his own or the enemy's on him.
 *             Sized on the twenty landing months of the two British wars: with its province (67,500, and 90,000 with a
 *             harbour) a landing stands above sixteen submarines sunk (30,000) and above a fleet action that sank no
 *             great ship (45,000 and its ships); a fleet action lost with a battleship gone (165,000) still leads it.
 *   front     two corps more for such a landing where it opens a front: no ground of an enemy lay within NEW_FRONT.marches
 *             of it as the month opened, and the land there is no small island. (The newcomer's night of 26 December 2026:
 *             the British came ashore in Brittany in January 1943, Paris fell to them in March, and Germany's card was led
 *             by "Bryansk is taken and held".) A city lost in a hard fight (465,000 with its doubling) still leads it.
 */
const OUTCOME_MEN = { province: 0.5 * CORPS_MEN, city: 0.5 * CORPS_MEN, capital: 1.5 * CORPS_MEN, harbour: 0.5 * CORPS_MEN, ashore: CORPS_MEN, front: 2 * CORPS_MEN };
/** What makes a landing a new front: no enemy as near as this by land as the month opened, and at least so many provinces there. */
const NEW_FRONT = { marches: 6, land: 12 };
/** From this many provinces gone one way on one front in a month (net of what went back), the front's own story leads the ground. */
const FRONT_PROVINCES = 4;
/**
 * Ground that changed hands is one front's while this many marches or fewer lie between one province and the next.
 * (The late wars' second night, 26 December 2026: land joins Rotterdam to Emilia and Gascony to Ethiopia, so "The front
 * moves forward from Rotterdam to Emilia" led a month of Holland and Italy. In the saved wars measured the provinces of
 * one front lie one to four marches from the next, and those of two fronts six and more.)
 */
const FRONT_MARCHES = 4;
/** The ground of `group` (provinces of one stretch of land, `reach`) by the fronts it lies on, each with the provinces FRONT_MARCHES or fewer from it. */
function stretches(g: Game, group: number[], reach: Set<number>): { group: number[]; reach: Set<number> }[] {
  const out: { group: number[]; reach: Set<number> }[] = [], left = new Set(group);
  for (const start of group) {
    if (!left.delete(start)) continue;
    const mine = [start], near = new Set<number>([start]);
    for (let k = 0; k < mine.length; k++) {
      const seen = new Set<number>([mine[k]]);
      for (let edge = [mine[k]], step = 0; step < FRONT_MARCHES && edge.length; step++) {
        const next: number[] = [];
        for (const i of edge) for (const b of g.regions[i].nb) if (reach.has(b) && !seen.has(b)) { seen.add(b); near.add(b); next.push(b); if (left.delete(b)) mine.push(b); }
        edge = next;
      }
    }
    out.push({ group: group.filter((i) => mine.includes(i)), reach: near });
  }
  return out;
}
/** The ground's own first part: a whole front's story stands before the single fights it is made of. */
const GROUND_FRONT = -1;
/** The day his own country is free stands after a front's story and before the single fights, where it does not lead. */
const GROUND_HOME = -0.5;
/**
 * News that is no battle, in men like every weight here. (The Pacific playtest's review of 24 December 2026, ask 6: the
 * Soviet Union declared war on Japan under the picture "The Mobile Fleet is struck from the air", Norway capitulated under
 * "Australian troops land at Palawan from the sea", and a long campaign was lost under a raid on the fleet. Such news had
 * no weight at all, so it stood in a band or a brass row whatever the month was.) It leads where it weighs more than the
 * lead the fighting gives. Not doubled as LOST is: it is his news or it is not.
 *   great  twelve corps: war declared on him by a great power, or on an ally of his that is one; a great power fallen, of
 *          his side or against it; a campaign of his own won or lost, or the world; his peace with a great power; his own country
 *          free again and his government home. Sized to
 *          stand above a city lost in a hard fight, the most a single province comes to (45,000 and the town's 67,500 and
 *          about 120,000 men, twice as LOST: 465,000), and above three carriers sunk in a raid (221,000, the Soviet month).
 *   small  four corps: a great power's war on a small ally; a small country fallen; any other peace of his side's. Above a
 *          landing (90,000), a raid, submarines sunk, and a city lost with nobody in it (137,000, twice as LOST); under a
 *          city lost in a fight (270,000 and up), so Luxembourg's fall does not cover Sedan's.
 * Three things are never covered by it, whatever they weigh: a capital lost, a front of his that gives way (GROUND_FRONT,
 * lost), and a fleet action lost with a battleship or a carrier. A stake that falls due leads as before (ruling 118(f)).
 */
const STORY_MEN = { great: 12 * CORPS_MEN, small: 4 * CORPS_MEN };
/** The share of a country's production, in percent, that a month's raids must stop to head the card again when raids have fallen in the months before. */
const RAID_LEADS = 1;
/**
 * What a raid on works came to, as the card's story tells it. (A month was headed "Hong Kong is bombed", and under it stood
 * "The bombing stopped less than 1% of Hong Kong's output for a month: less than 0.1% of British production. Hong Kong took
 * 1% more damage and is now 4% in ruins: its factories and its pay are down by as much until it is repaired.") A raid that
 * stopped less than RAID_LEADS of a country's production, wrecked nothing and cut no line is told in one plain sentence; the
 * report keeps its figures. Any other keeps the report's own words.
 */
const RAID_SMALL = /^The bombing (?:did not stop any of .+? output|stopped (?:less than )?([\d.]+)% of .+? output for a month: (?:less than 0\.1|0\.\d)% of .+? production)\.(?: .+? took .+? more damage and is now (?:less than 1|(\d+))% in ruins: its factories and its pay are down by as much until it is repaired\.)?$/;
export function raidStory(result: string): string {
  const m = RAID_SMALL.exec(result.trim());
  if (!m) return result;
  const lost = Number(m[1] ?? 0), ruins = Number(m[2] ?? 0);
  return `${lost < 10 ? 'Little harm was done: its factories work on almost as before.' : `Its factories lose ${Math.round(lost)}% of their output for a month.`}${ruins >= 10 ? ` ${ruins}% of the city lies in ruins.` : ''}`;
}
/** The rules' news of a campaign goal decided (goals.ts judgeGoals): not an aim's, and not a bold campaign never taken up. */
const CAMPAIGN_DECIDED = /'s? (short|long|bold) campaign is (won|lost): (.+)\.$/, PEACE_HEAD = /^Peace between .+ and .+$/;
/** How many honours have a row each; the rest are one row that counts them. */
const HONOUR_ROWS = 3;
/** From so many places bombed for their factories in a month, the raids on his side's factories are one row that names them. */
const RAIDED_ROWS = 3;
/** A far fight for a sky in which nobody lost a machine: no news of the month's elsewhere (in a Soviet war of 1942 it took a line in four months of eight). The newsreel keeps it. */
const NOBODY_MET = /: (?:0 \S+(?: \S+)? aircraft destroyed, 0 aircraft lost|nobody lost an aircraft)\./;
/** News that tells how a province changed hands with no battle report: the first of these a province has is its one row (starved out, gates opened, a landing, a drop, a fall told by name, a siege laid). */
const TOLD_BY_NEWS = [/^Starved out after a siege of .+ surrenders to /, / opens its gates to .+ troops without a fight\.$/, / troops land at .+ from the sea\.$/, / airborne troops take .+ from the air\.$/, / falls to .+ forces\.$/, / troops close round [^:]+: .+ is under siege\b/];
const NEWS_GATES = 1, NEWS_LANDING = 2, NEWS_AIRBORNE = 3, NEWS_SIEGE_LAID = 5;
/**
 * News of a province that changed hands with no battle, which tells how and not that it did: bridges taken intact or
 * blown, the railway torn up, and the lines of ground its people took back (takenheld.ts). It is part of the place's one
 * row (the Pacific playtest of 24 December 2026, J5: "Nanchang LOST: The bridges over the Yangtze were taken intact."
 * and "Nanchang LOST: Japanese troops tear up the railway at Nanchang as they fall back.", two rows in the taker's words
 * for one province he lost).
 */
const BRIDGES_TAKEN = /^(.+?) troops seize the bridges over (?:the )?(.+?) at .+ before they can be blown\.$/, BRIDGES_BLOWN = /^.+? troops blow the bridges over (?:the )?(.+?) at .+ as .+ forces reach the river\.$/;
/**
 * His own home ground given back to him (exile.ts handedBack and homeComing). (The campaign playtest of 25 December 2026,
 * find 5: the Soviet Union freed Holland for the Netherlands in 1944, and the month's card led with "The front moves
 * forward from Friesland to Rotterdam: five provinces taken". It is no conquest: the news tells who freed it.)
 */
const GIVEN_BACK = /^(.+) drove the enemy out of (.+) and hands (?:it|them) back to you\.$/, HOME_AGAIN = /^(.+ (?:is|are) free again)\. (The .+ government comes home from .+\.)$/;
/** The month's news that his own country is free, in its parts, and who gave him what: null in any other month. */
export function homeFreed(hs: Headline[], me: string): { head: string; line: string; given: string[]; region?: number } | null {
  const his = hs.filter((h) => h.kind === 'event' && h.nat === me), at = his.find((h) => HOME_AGAIN.test(h.text)), m = at && HOME_AGAIN.exec(at.text);
  return m ? { head: m[1], line: m[2], given: his.filter((h) => GIVEN_BACK.test(h.text)).map((h) => h.text), region: at.region } : null;
}
/** His home country falls and his government sails (exile.ts sailAway), or the port it sat in falls and it moves on. */
const HOME_LOST = /^(.+ (?:is|are) lost), but the war is not\. (.+)$/, SEAT_LOST = /^(.+ is lost)\. (The .+ government moves to .+)$/;
/** The month's news that his own country has fallen and fights on from the colonies, or that its seat there fell too: null in any other month. */
export function homeLost(hs: Headline[], me: string): { head: string; line: string; home: boolean; region?: number } | null {
  for (const h of hs) {
    if (h.kind !== 'fall' || h.nat !== me) continue;
    const m = HOME_LOST.exec(h.text) ?? SEAT_LOST.exec(h.text);
    if (m) return { head: m[1], line: m[2], home: HOME_LOST.test(h.text), region: h.region };
  }
  return null;
}
const RAILS_TORN = / troops tear up the railway at .+ as they fall back\.$/, TAKEN_BACK = / take(?:s)? back [^:]+: none of your troops /;
const NTH = ['first', 'second', 'third', 'fourth', 'fifth', 'sixth', 'seventh', 'eighth'];

interface Ranked {
  row: CardRow; sub: number; weight: number;
  /** A fight for a place: its rank on the map, added to the weight when the month's battles are all known. */
  place?: string;
  /** A fleet meeting a fleet, a single ship lost alone, and whether a battleship or a carrier went down in it. */
  fleet?: boolean; alone?: boolean; great?: boolean;
  /** A ring that closes on a corps or more of his side's: never under the fold (ruling 106). */
  ring?: boolean;
  /**
   * The player's own probe of a line (game.ts, "... probes the line at ..."): a routine order of his, told as a row and
   * never as the pictured lead story (the campaign playtest, 22 December 2026: Turkey's monthly probe at Sofia was the
   * lead of 64 month cards in a row, with no other row on them).
   */
  probe?: boolean;
  /** A siege laid, and the losses of the two sides in it: told with the town's own fight if that came the same month. */ laid?: { region: number; ours: number; theirs: number; first: CardFigure };
  /**
   * A battle report's row, for "one row a town" (the campaign playtest of 24 December 2026, find 2e): the province, and
   * how the fight went for him. T he took the place, F his attack was thrown back, H he held it, L he lost it; S he laid
   * a siege, B his town was besieged, R his relief or sally raised a siege, r it was thrown back, E theirs broke his
   * siege, e theirs was thrown back. With the men both sides lost, whose attack it was, and whether it was for the town.
   */
  fight?: { region: number; code: string; ours: number; theirs: number; foe: string; town: boolean; turn: number };
  /** A fight in the air, for "one row a place and kind": what tells one kind at one place from another, his side of it, how it ended for him, and its figures. */
  flew?: { key: string; att: boolean; good: boolean; hit: boolean; report: AirReport; what: string; bmr: number; down: number; ours: number; theirs: number; flown: number; sunk: number };
  /** Ships a line of news names as sunk: one row a sea, a class and a side of it too. */
  sank?: { key: string; n: number; one: string; good: boolean };
  /** What the ground's outcome added to the weight (OUTCOME_MEN): a count of provinces that carries it is no light item. */
  moved?: number;
  /** His attack thrown back, or a siege lifted, and the enemy it was against: never the lead where that front went four provinces the other way. */
  failed?: string; lifted?: string;
  /** A fleet action he lost with a battleship or a carrier of his side's gone: no news of war and peace leads over it (STORY_MEN). */
  gone?: boolean;
  /** News that one of his own campaigns is won or lost, or the world is: it can lead the card (STORY_MEN). */
  decided?: { key: GoalKey | null; won: boolean; title: string; text: string };
  /** Declarations of war far from him, folded into one row: it keeps its class's brass and stands after his own battles. */
  far?: boolean;
}

/**
 * A text cut for a small card at the end of a sentence, and never at the point of a figure: Britain's newsreel of
 * August 1944 closed on "The bombing stopped 2% of Paris's output for a month: 0." (0.4% of German production).
 */
export function toSentence(text: string, most: number): string {
  if (text.length <= most) return text;
  let end = 0;
  for (const m of text.slice(0, most + 1).matchAll(/(?<!\bSt)\.(?= )/g)) end = m.index + 1;
  return end ? text.slice(0, end) : `${text.slice(0, most)}...`;
}

/**
 * An item's date in the card's words (the design director's ruling 102, on a June card that said "July, week 4").
 * In the card's own month it is the week. News of the month that has just turned is another country's move, made
 * before the player's own month opens: its week counts that country's month, not his calendar, so the card says only
 * "as July opens". Both builds print this and nothing else for a date.
 */
export const dateWords = (x: { week: number; month?: string }): string => (x.month ? `as ${x.month} opens` : `week ${x.week}`);

/**
 * Whether a card told from this mark is the one that opens a campaign: the mark was taken in the month now opening,
 * so no month of the player's has passed. (A war played from its first month has no such card: its first card
 * tells September 1939.) Both interfaces ask this and pass the answer to monthCard.
 */
export const opensCampaign = (g: Game, mark: MonthMark): boolean => g.turn > 1 && mark.turn === g.turn;

/** What stands on an opening card where another would say the month was quiet: there is no month yet to be quiet. */
export const NOT_YET_FOUGHT = 'Nothing has been fought on your fronts yet.';

/**
 * A card's head in three parts. Every card is headed by the month it reports ('July 1943'); the card that opens a
 * campaign by the moment ('As July 1943 opens'), the month in the title's own colour and the two small words dimmer.
 */
export const cardHead = (card: { month: string; opening?: boolean }): { before: string; month: string; after: string } =>
  (card.opening ? { before: 'As', month: card.month, after: 'opens' } : { before: '', month: card.month, after: '' });

/**
 * The card for everything that has happened since the mark was taken. `opening` marks the card that opens a campaign
 * (see opensCampaign). `whole` is for a card whose rows and boxes wrap and grow (the 3D game's: its UI director's
 * review of build 1628, "no sentence is cut with three dots"): a row's sentence, a desk's line and a foot box's lines
 * are given whole, and a foot box holds as many lines of news as it has lines.
 */
export function monthCard(g: Game, mark: MonthMark, viewer: string | null = g.human, opts: { opening?: boolean; whole?: boolean } = {}): MonthCard {
  const me = viewer ?? '';
  const N = g.nations[me];
  const card: MonthCard = {
    turn: mark.turn, month: turnToDate(mark.turn).label, viewer: me, ...(opts.opening ? { opening: true } : {}), bands: [], boxes: [], lead: null, quiet: '', rows: [], show: 7, count: '', foot: '',
    home: [], research: [], also: [], alsoFull: [], staff: [], elsewhere: [], letters: [], more: 0, ...(cityDefences(g) ? { wrap: true as const } : {}),
  };
  if (!N) { card.quiet = opts.opening ? NOT_YET_FOUGHT : 'A quiet month.'; return card; }
  const mine = (nat?: string | null): boolean => nat === me;
  // (A line of news may name a country that is not in this game: it is nobody's ally and nobody's enemy.)
  const side = (nat?: string | null): boolean => !!nat && !!g.nations[nat] && (nat === me || allied(g, nat, me));
  const foe = (nat?: string | null): boolean => !!nat && !!g.nations[nat] && atWar(g, nat, me);
  // (The playtest of 24 December 2026, find 6: news of one kind from three countries or more is one line, newsfold.ts.)
  const hs: ReadLine[] = foldFloods(g, g.headlines.slice(mark.h), true);
  const used = new Set<Headline>();
  // (The telling's struck lines, arrivalwaits.ts `struckOnCard`: the card's own from the start, first among the home
  // lines with the waiting lines (section 6), so that no other part of the card takes one and none is counted in
  // "more". The UI director's section 11 (a), 06:56Z, 27 November 2026. Only the strike month's own card shows one; an
  // older struck line, on a card that counts from the start of its month, is claimed without a word: her section 12, A1.)
  const { own: struck, older: struckBefore } = struckOnCard(g, hs, me, mark.turn);
  for (const h of [...struck, ...struckBefore]) used.add(h);
  // The card tells everything since the mark, so its last items are dated in the month that has just opened: the
  // moves of those who go before him. Such an item names its month, or "week 1" under June's title reads as June's.
  const dated = (turn: number): { month?: string } => (turn !== mark.turn ? { month: turnToDate(turn).label.split(' ')[0] } : {});
  // The roll's own entries since the mark. A fall's is the one that says who took the country; and the line that
  // tells a liberation is the roll's line for it: the same week, at the country's capital.
  const roll = g.passings.filter((p) => p.turn >= mark.turn);
  const fellOf = (h: Headline) => { const ps = roll.filter((p) => p.kind === 'fell' && p.nat === h.nat); return ps.find((p) => p.turn === h.turn && p.week === h.week) ?? ps[ps.length - 1]; };
  const freedOf = (h: Headline) => (h.kind === 'event' && h.nat ? roll.find((p) => p.kind === 'freed' && p.nat === h.nat && p.turn === h.turn && p.week === h.week && p.capital === h.region) : undefined);
  /** A country freed that touches his war: its line is a band's, never a row's. */
  const freedBand = (h: Headline) => { const p = freedOf(h); return p && (mine(h.nat) || side(h.nat) || foe(h.nat) || side(p.by) || foe(p.by)) ? p : undefined; };
  const lands = g.reports.slice(mark.r);
  const seas = g.seaReports.slice(mark.s);
  const airs = g.airReports.slice(mark.a);
  const shores = g.shoreReports.slice(mark.shore);
  const ranked: Ranked[] = [];
  const blank = (): CardRow => ({ cls: 3, arm: null, picture: null, sign: '', place: '', tag: '', tone: 'plain', ours: null, theirs: null, line: '', figures: [], week: 1, when: '', kind: '', head: '', follows: '', facts: [] });
  // (City defences, the switch on: one card names a place one way, as the news does. A place's label and its headline
  // take the news's article, "The Valdai is taken", "The sky over the Riviera is yours", and a plural place takes a
  // plural verb by the game's one plural list, "The Midlands are bombed". The UI director, 27 Nov 2026 01:41Z, 5, 7
  // and 8. A name with its own "The" stays as it is ("The Pas"), and a place with no article is bare ("Bremen"). The
  // line under the label and the sentence under the picture are as shipped. Off, every word as shipped.)
  const named = cityDefences(g);
  /** A place at the head of a label or a headline, and inside one: "The Ruhr", "the Ruhr"; off, the bare name. */
  const theAt = (name: string): string => (named ? placeName(name, true) : name);
  const theIn = (name: string): string => (named ? placeName(name) : name);
  /** The verb that goes with a place: "is" or "are", "holds" or "hold"; off, always the first. */
  const be = (name: string, one = 'is', many = 'are'): string => (named && isPluralPlace(name) ? many : one);
  /** The bare name a row's label was made from, where the label took the article: the staff's lines match by it. */
  const bareOf = new Map<CardRow, string>();
  const label = (row: CardRow, name: string, said: string): void => { row.place = said; if (said !== name) bareOf.set(row, name); };

  // ---- What the month came to on the ground (the campaign playtest of 24 December 2026, find 2) ---------------
  // Read from the mark and the game as the card is made, so a place that changed hands twice counts by where it ended.
  /** A province that is his side's now and was not as his month opened: 1. The reverse: -1. Neither, or the mark does not know it: 0. */
  const movedOf = (i: number): number => {
    const was = mark.before[i], now = g.regions[i]?.ctrl;
    if (was === undefined || now === undefined || was === now) return 0;
    return side(now) && !side(was) ? 1 : side(was) && !side(now) ? -1 : 0;
  };
  // The month's landings from the sea, as navy.ts tells them: whose, and whether they got ashore.
  const landings = new Map<number, { nat: string; ashore: boolean }>();
  // And the news that tells how a province changed hands where no battle report does (TOLD_BY_NEWS): one row a province,
  // the first kind of the list it has, and that province is in no count of "provinces occupied".
  const newsOf = new Map<number, { h: Headline; kind: number; kinds: number[]; all: Headline[] }>();
  for (const h of hs) {
    if (h.arm !== 'land' || h.region === undefined || h.warn || (h.kind !== 'battle' && h.kind !== 'event')) continue;
    if (h.nat && / troops land at .+ from the sea\.$| landing at .+ is thrown back into the sea\.$/.test(h.text)) landings.set(h.region, { nat: h.nat, ashore: h.won === h.nat });
    const kind = TOLD_BY_NEWS.findIndex((re) => re.test(h.text));
    if (kind < 0 || freedBand(h)) continue;
    const at = newsOf.get(h.region);
    if (!at) newsOf.set(h.region, { h, kind, kinds: [kind], all: [h] });
    else { at.all.push(h); at.kinds.push(kind); if (kind < at.kind) { at.h = h; at.kind = kind; } }
  }
  /** A landing that still stands ashore there as the card is made: his side's 1, an enemy's on ground that was his side's -1, else 0. */
  const ashoreOf = (i: number): number => {
    const l = landings.get(i), reg = g.regions[i];
    if (!l || !l.ashore || !reg) return 0;
    if (side(l.nat)) return reg.ctrl === l.nat || reg.units.some((c) => c.nat === l.nat && !c.dead) ? 1 : 0;
    return foe(l.nat) && reg.ctrl === l.nat && side(mark.before[i]) ? -1 : 0;
  };
  /** A landing that opened a front there (NEW_FRONT), as ashoreOf counts it: his side's 1, an enemy's -1, else 0. */
  const frontOf = (i: number): number => {
    const shore = ashoreOf(i);
    if (!shore) return 0;
    const seen = new Set<number>([i]);
    for (let edge = [i], step = 0; step < NEW_FRONT.marches && edge.length; step++) {
      const next: number[] = [];
      for (const j of edge) for (const b of g.regions[j].nb) if (!seen.has(b)) { seen.add(b); next.push(b); if (shore < 0 && foe(mark.before[b])) return 0; }
      edge = next;
    }
    // (His own landing is on the enemy's ground: a front is new there where no troops of his side stood on that land.)
    if (shore > 0 && [...seen].some((j) => j !== i && side(mark.before[j]))) return 0;
    return seen.size >= NEW_FRONT.land ? shore : 0;
  };
  /** What a province's outcome adds to the row that tells it (OUTCOME_MEN). */
  const outcomeMen = (i: number): number => {
    const reg = g.regions[i], way = movedOf(i), shore = ashoreOf(i);
    if (!reg || (!way && !shore)) return 0;
    const size = reg.cap ? 'capital' : townSize(g, reg);
    const ground = way ? OUTCOME_MEN.province + (size === 'capital' ? OUTCOME_MEN.capital : size === 'city' ? OUTCOME_MEN.city : 0) : 0;
    const harbour = way && reg.port && (way < 0 || !!landings.get(i)?.ashore) ? OUTCOME_MEN.harbour : 0;
    return ground + harbour + (shore ? OUTCOME_MEN.ashore : 0) + (frontOf(i) ? OUTCOME_MEN.front : 0);
  };
  /** The men his fights cost in each province, both sides: a front's story weighs them. `met`: a battle was fought there, not only ground given up. */
  const menAt = new Map<number, { ours: number; theirs: number; turn: number; week: number; met: boolean }>();

  // ---- 3. Ground: the battles his own troops fought --------------------------------------------------------
  let battlesWon = 0, battlesLost = 0, menOurs = 0, menTheirs = 0;
  /**
   * The men shut in a town of his side's that is besieged and holds, as the card is made (rulings 104 and 105): the
   * corps in the town and its guard, which is what a storm would take. They are what he stands to lose, and are in no
   * count of the lost. Nothing where no siege stands there.
   */
  const shutIn = (reg: Game['regions'][number] | undefined): { men: number; corps: number } => {
    if (!reg || !side(reg.ctrl) || !besieged(g, reg)) return { men: 0, corps: 0 };
    const inside = garrisonOf(reg);
    return { men: inside.reduce((n, c) => n + men(c), 0) + guardMen(g, reg), corps: inside.length };
  };
  /** The line beneath the picture for a town of his that is besieged and holds: the price first where it was heavy. */
  const shutWords = (place: string, lost: number, shut: { men: number; corps: number }): string => {
    const corps = shut.corps ? `${plural(shut.corps, 'corps', 'corps')} ${shut.corps === 1 ? 'is' : 'are'} shut in` : '';
    if (lost >= HEAVY_MEN || lost > shut.men) return `${place} holds, at a cost of ${num(lost)} men. ${corps ? `${corps}.` : 'Only its guard is inside.'}`;
    // (The art director's words of 16 November for a town with no corps inside.)
    return `${corps ? `${corps} at ${place}.` : `${place} is held by its guard alone.`} The province is yours while the town holds.`;
  };
  const besiegedTowns = new Set<number>();
  const fought = new Set<number>();
  /** The campaign of his still open that names a place among the towns to hold: "Your long campaign asks for it.", or ''. (The Pacific playtest, J41: Saipan, one of four, fell with no word that it mattered.) */
  const goalWords = (reg: Game['regions'][number] | undefined): string => {
    const key = !reg ? undefined : GOAL_KEYS.find((k) => { const goal = goalState(g, k) === 'open' ? goalOf(g, me, k) : undefined; return !!goal && [...(goal.hold ?? []), ...(goal.own ?? [])].some((name) => g.byName[name]?.id === reg.id); });
    return key ? `Your ${GOAL_NAME[key]} asks for it.` : '';
  };
  /** What a place is worth to him, said as it is won or lost, and the campaign that asks for it; '' where it has neither. */
  const worthOf = (reg: Game['regions'][number] | undefined, gone: boolean): string => [prizeWords(reg, gone), goalWords(reg)].filter(Boolean).join(' ');
  /** The seat of a government, factories, oil or a harbour; '' where it has none. */
  const prizeWords = (reg: Game['regions'][number] | undefined, gone: boolean): string => {
    const prize = reg ? prizeOf(g, reg.id, me) : null;
    if (!prize) return '';
    if (prize.capitalOf && prize.capitalOf !== me) {
      // (Moscow fell to Germany in January 1945, the late wars of 26 December 2026: the card said whose seat it was, and
      // not that the war went on, or how much was left to do.)
      const N = g.nations[prize.capitalOf], left = 1 - collapseScore(g, N.id) / N.resilience;
      const on = N.alive && atWar(g, me, N.id) && left > 0 ? ` It fights on, with about ${Math.max(1, Math.round(left * 100))}% of its will to fight left.` : '';
      return gone ? '' : `The seat of ${theName(N)}'s government is in your hands.${on}`;
    }
    if (prize.factories > 0) {
      // (The campaign playtest of 24 December 2026, second look: "Its 1 factory is lost to you". One is not counted.)
      const its = prize.factories === 1 ? 'Its factory' : `Its ${plural(prize.factories, 'factory', 'factories')}`;
      return gone ? `${its} ${prize.factories === 1 ? 'is' : 'are'} lost to you.` : `${its} now ${prize.factories === 1 ? 'works' : 'work'} for you.`;
    }
    // (A field on colony ground gives nothing at home, to owner or conqueror: resources.ts fieldOverseas.)
    if (prize.oil > 0 && !reg!.overseas) return gone ? 'Its oil is lost to you.' : 'Its oil now flows to your depots.';
    if (prize.harbour) {
      // (The campaign playtest of 24 December 2026, the landings: "Its harbour is open to your ships." stood over
      // Cherbourg, wrecked as it fell, while no ship could use it. A harbour that is out says so, and for how long.)
      const out = gone || !reg ? 0 : prizeOut(g, reg, 'harbour');
      return gone ? 'Its harbour is closed to your ships.' : out > 0 ? `Its harbour is wrecked: no ship can use it for ${out === 1 ? 'a month' : `${out} months`}.` : 'Its harbour is open to your ships.';
    }
    return '';
  };
  /**
   * What his attack that was thrown back did to their works, by the battle report's own two figures (game.ts writes them
   * together: the months it took off, and the months left). (The Pacific playtest of 24 December 2026, J26, Singapore:
   * the report said "the attack took a month off the defenders' works, and they stand at 1.5 of 3 months", and the lead
   * said "The attack gained no ground, and their works still stand". It says now what the report says.)
   */
  const worksWords = (worn = 0, left = 0): string => {
    if (!worn) return 'The attack gained no ground.';
    if (left < 0.05) return 'The attack gained no ground, but nothing is left of their works.';
    return `The attack gained no ground, but it took ${worn >= 0.95 && worn < 1.05 ? 'a month' : `${worn} months`} off their works: they stand at ${left} of ${DEFENCE.entrench.months} months.`;
  };
  for (const r of lands) {
    const att = mine(r.attNat) || r.attackers.some((u) => mine(u.nat));
    const def = !att && (mine(r.defNat) || r.defenders.some((u) => mine(u.nat)));
    if (!att && !def) continue;
    fought.add(r.region);
    const reg = g.regions[r.region];
    const size = reg ? townSize(g, reg) : 'village';
    const city = size === 'capital' || size === 'city';
    const forTown = !!(r.town || r.siege || r.gates || r.relief || r.sally);
    const place = forTown && reg ? townName(reg) : r.regionName;
    const us = att ? r.attackers : r.defenders;
    // (The defender's loss is his dead and wounded and the men taken prisoner.)
    const oursLost = att ? r.attLost : r.defLost + r.prisoners, theirsLost = att ? r.defLost + r.prisoners : r.attLost;
    const corps = us.filter((u) => !u.guard).length;
    // A siege laid is the field won and the town still to take: good news for the besieger, a warning to the besieged.
    const good = r.siege ? att : att ? r.taken : !r.taken;
    // A siege laid on his town that holds is neither a battle won nor a battle lost (ruling 104): the score's small
    // line says a town is besieged, while the siege stands.
    // (A town that fell after the siege was laid, with no fight of its own, did not hold: its guard was broken from
    // the air or it opened its gates, and the province has changed hands as the card is made. That row is LOST, or
    // WON for the besieger, and the field battle is counted.)
    const fellSince = !!r.siege && !r.yielded && !!reg && (def ? !side(reg.ctrl) : side(reg.ctrl));
    const laidOnHim = !!r.siege && def && !r.yielded && !fellSince;
    const shut = laidOnHim ? shutIn(reg) : { men: 0, corps: 0 };
    if (laidOnHim && shut.men > 0) besiegedTowns.add(r.region);
    if (!r.yielded && !laidOnHim) { if (good) battlesWon++; else battlesLost++; }
    menOurs += oursLost; menTheirs += theirsLost;
    const lead = [...us].filter((u) => !u.guard).sort((a, b) => b.men - a.men)[0];
    const row = blank();
    row.arm = 'land';
    const at = theAt(place), inside = theIn(place), is = be(place);
    label(row, place, at);
    row.week = r.week;
    Object.assign(row, dated(r.turn));
    row.region = r.region;
    row.report = { type: 'land', id: r.id };
    row.ours = me;
    row.theirs = att ? r.defNat : r.attNat;
    row.sign = forTown || (r.taken && city) ? 'art' : lead && SIGNS.has(lead.kind) ? lead.kind : 'inf';
    row.picture = forTown || (r.taken && city) ? 'town' : def ? 'fieldworks' : 'troops';
    row.kind = forTown ? 'SIEGE' : 'BATTLE';
    row.figures = [{ n: num(oursLost), label: 'lost' }, { n: num(theirsLost), label: 'theirs' }];
    row.facts = [corps ? { n: plural(corps, 'corps', 'corps'), label: att ? 'went in' : good ? 'held the line' : 'fought' } : { n: 'The guard', label: 'stood alone' }, { n: num(oursLost), label: 'men lost' }, { n: num(theirsLost), label: 'of theirs' }];
    const worth = (gone: boolean): string => worthOf(reg, gone);
    if (r.yielded) {
      row.tag = att ? 'WON' : 'LOST'; row.tone = att ? 'good' : 'bad';
      row.line = att ? 'Taken without a fight.' : 'Given up under orders.';
      row.head = att ? `${at} ${is} taken without a fight` : `${at} ${is} given up`;
      row.follows = worth(!att) || (att ? 'The enemy fell back before the attack.' : 'Your troops fell back before the attack.');
    } else if (r.siege && fellSince) {
      row.tag = att ? 'WON' : 'LOST'; row.tone = att ? 'good' : 'bad';
      row.line = att ? 'The field was won, and the town fell after it.' : 'The field was lost, and the town fell after it.';
      row.head = att ? `${at} ${is} taken` : `${at} ${is} lost`;
      // (Beneath the lead's picture the truth of it comes first, then what the town was worth: the art director's review of 82.1.)
      row.follows = `${row.line} ${worth(!att) || (att ? 'The front moves forward.' : 'The front falls back.')}`;
      if (!att && corps) row.facts[0] = { n: plural(corps, 'corps', 'corps'), label: 'fought outside' };
    } else if (r.siege) {
      // (His town besieged and holding: BESIEGED, amber, "Pittsburgh BESIEGED by Canada. Canadian troops close round the town.")
      row.tag = att ? 'WON' : 'BESIEGED'; row.tone = att ? 'good' : 'warn';
      row.line = att ? 'The field is won. The town is besieged.' : shut.men > 0 ? `${g.nations[r.attNat]?.adj ?? 'Enemy'} troops close round the town.` : 'The field is lost. The town holds out.';
      row.head = att ? `${at} ${is} under siege` : `${at} ${is} besieged`;
      row.follows = att ? 'The province falls only when the town is taken.' : shut.men > 0 ? shutWords(place, oursLost, shut) : 'The province is yours for as long as the town holds.';
      // The words are true to what they count: the corps that lost the field outside did not hold the line, and the
      // men shut in are not lost. Three boxes: the men shut in, the men lost (shown even at none), and theirs.
      if (!att) {
        row.facts = [shut.men > 0 ? { n: num(shut.men), label: 'men shut in' } : { n: plural(corps, 'corps', 'corps'), label: 'fought outside' }, { n: num(oursLost), label: 'men lost' }, { n: num(theirsLost), label: 'of theirs' }];
        if (shut.men > 0) row.figures = [{ n: num(shut.men), label: 'shut in' }];
      }
    } else if (r.relief || r.sally) {
      row.tag = good ? 'WON' : 'LOST'; row.tone = good ? 'good' : 'bad';
      row.line = r.relief ? (r.taken ? (att ? 'The siege is raised.' : 'Their relief broke your siege.') : (att ? 'The relief was thrown back.' : 'Their relief was thrown back.')) : (r.taken ? (att ? 'The garrison broke the ring.' : 'The garrison broke your ring.') : (att ? 'The sally was thrown back.' : 'Their sally was thrown back.'));
      row.head = r.taken ? `The siege of ${inside} is raised` : `The siege of ${inside} holds`;
      row.follows = r.taken ? (att ? 'The town is free of its besiegers.' : 'The ring round the town is broken.') : (att ? 'The town is still cut off.' : 'The ring round the town stands.');
    } else if (r.fellBack && (r.fellBack === 'att') === att && (att ? !r.taken : r.taken)) {
      // His general's ALL FALL BACK (release 1.5): called off on the field, the army kept to fight another day.
      row.tag = 'LOST'; row.tone = 'bad';
      row.line = 'Your army fell back to fight another day.';
      row.head = att ? `The attack on ${place} is called off` : `${place} is given up`;
      row.follows = att ? 'The attack gained no ground, and the army got away.' : worth(true) || 'The front falls back.';
    } else if (att) {
      row.tag = r.taken ? 'WON' : 'LOST'; row.tone = r.taken ? 'good' : 'bad';
      row.line = r.taken
        ? (r.gates ? 'The town opened its gates.' : forTown ? `${count(corps)} corps stormed the town.` : r.prisoners >= 1000 ? `${count(corps)} corps took it, with ${num(r.prisoners)} prisoners.` : `${count(corps)} corps took the province.`)
        : (forTown ? 'Your assault on the town was thrown back.' : 'Your attack was thrown back.');
      row.head = r.taken ? `${at} ${is} taken` : `The attack on ${inside} is thrown back`;
      row.follows = r.taken ? worth(false) || (r.prisoners > 0 ? `${num(r.prisoners)} prisoners were taken.` : 'The front moves forward.') : worksWords(r.worn, r.works);
    } else {
      row.tag = r.taken ? 'LOST' : 'HELD'; row.tone = r.taken ? 'bad' : 'good';
      row.line = r.taken
        ? (r.gates ? 'The town opened its gates to them.' : forTown ? 'The town fell to assault.' : r.prisoners >= 1000 ? `The line broke: ${num(r.prisoners)} men taken prisoner.` : 'The line broke and the province is lost.')
        : (forTown ? 'An assault on the town was thrown back.' : `${an(g.nations[r.attNat]?.adj ?? 'enemy')} attack was thrown back.`);
      row.head = r.taken ? `${at} ${is} lost` : `${at} ${be(place, 'holds', 'hold')}`;
      row.follows = r.taken ? worth(true) || 'The front falls back.' : 'The line holds where it stood.';
    }
    // A battle fought on the beach is told as the landing it was (the campaign playtest, 24 December 2026, find 2a: the
    // battle's row took the place of the news "troops land at ... from the sea", and nothing on the card said the
    // province was won from the sea). Only the plain fight for the province: a town's fight keeps its own words.
    const beach = landings.get(r.region);
    if (beach && beach.nat === r.attNat && beach.ashore === r.taken && !r.yielded && !r.siege && !r.relief && !r.sally && !forTown && !r.fellBack) {
      const adj = g.nations[r.attNat]?.adj ?? 'enemy';
      if (att && r.taken) { row.line = r.prisoners >= 1000 ? `${count(corps)} corps landed from the sea and took it, with ${num(r.prisoners)} prisoners.` : `${count(corps)} corps landed from the sea and took it.`; row.head = `${at} ${is} taken from the sea`; }
      else if (att) { row.line = 'The landing was thrown back into the sea.'; row.head = `The landing at ${inside} is thrown back`; row.follows = 'The landing gained no ground.'; }
      else if (r.taken) { row.line = r.prisoners >= 1000 ? `${an(adj)} landing broke the line: ${num(r.prisoners)} men taken prisoner.` : `${an(adj)} landing broke the line.`; row.head = `${at} ${is} lost to a landing from the sea`; }
      else { row.line = 'Their landing was thrown back into the sea.'; row.head = `The ${adj} landing at ${inside} is thrown back`; }
    }
    // What it weighs: the men both sides lost, and the place by its rank (a capital is a capital in the month it falls).
    // (The campaign playtest, 24 December 2026: it weighed his side's men alone, so the cheaper a win the smaller its
    // story. Now the ground is weighed as the sea and the air are, and a loss still ranks at twice its weight.)
    // (A siege laid on his town weighs its men shut in too, once, in the month it is laid: ruling 104(c).)
    let weight = oursLost + theirsLost + shut.men;
    let oursAll = oursLost, theirsAll = theirsLost;
    // One story, one row: a siege laid and the town's own fight in the same month are told as the town's fight,
    // with the losses of both.
    const before = forTown && !r.siege ? ranked.findIndex((x) => x.laid?.region === r.region) : -1;
    if (before >= 0) {
      const laid = ranked.splice(before, 1)[0].laid!;
      const o = oursLost + laid.ours, t = theirsLost + laid.theirs;
      // (Besieged and still holding after an assault: the men shut in weigh here, once, and take the first box.)
      const still = def && !r.taken ? shutIn(reg) : { men: 0, corps: 0 };
      weight += laid.ours + laid.theirs + still.men;
      oursAll = o; theirsAll = t;
      row.figures = [{ n: num(o), label: 'lost' }, { n: num(t), label: 'theirs' }];
      row.facts = [still.men > 0 ? { n: num(still.men), label: 'men shut in' } : corps ? row.facts[0] : laid.first, { n: num(o), label: 'men lost' }, { n: num(t), label: 'of theirs' }];
      if (still.men > 0) row.follows = shutWords(place, o, still);
    }
    // His own capital besieged and holding: the sentence under the picture says what hangs on it (ruling 133(a), point 4).
    if (reg && reg.id === N?.capital && mine(reg.ctrl) && besieged(g, reg) && row.follows && !row.follows.includes(CAPITAL_BESIEGED)) row.follows = `${row.follows} ${CAPITAL_BESIEGED}`;
    // The word after the tag: by for a siege on him, from and to where no battle was fought, against for a battle.
    if (row.theirs && g.nations[row.theirs]) row.join = { word: row.tag === 'BESIEGED' ? 'by' : r.yielded ? (att ? 'from' : 'to') : 'against', name: theName(g.nations[row.theirs]) };
    // How the fight went for him, for the town's one row (below): what a siege laid and a town's own fight cost together is the town fight's.
    const code = r.yielded ? (att ? 'T' : 'L') : r.siege ? (fellSince ? (att ? 'T' : 'L') : att ? 'S' : 'B') : r.relief || r.sally ? (att ? (r.taken ? 'R' : 'r') : r.taken ? 'E' : 'e') : att ? (r.taken ? 'T' : 'F') : r.taken ? 'L' : 'H';
    const other = att ? r.defNat : r.attNat;
    const tally = menAt.get(r.region) ?? { ours: 0, theirs: 0, met: false };
    menAt.set(r.region, { ours: tally.ours + oursLost, theirs: tally.theirs + theirsLost, turn: r.turn, week: r.week, met: tally.met || !r.yielded });
    ranked.push({ row, sub: GROUND_FIGHTING, weight, place: reg?.cap ? 'capital' : size, ...(r.siege ? { laid: { region: r.region, ours: oursLost, theirs: theirsLost, first: row.facts[0] } } : {}),
      fight: { region: r.region, code, ours: oursAll, theirs: theirsAll, foe: other, town: forTown, turn: r.turn },
      ...(code === 'F' ? { failed: other } : code === 'R' || code === 'E' ? { lifted: other } : {}) });
  }

  // ---- One row a town, with its end state (the campaign playtest of 24 December 2026, find 2e) -----------------
  // "Kiev BESIEGED" stood above "Kiev WON: The siege is raised" on one card, in no order of time, and "The attack on
  // Orel is thrown back" led a month in which the second attack took Orel. Where a province has several battle reports
  // in the month they are one row: the last fight's, which is how it ended, with a sentence that says what came before,
  // the men of them all, and the place's rank counted once. The reports are in the order they were fought.
  const towns = new Map<number, Ranked[]>();
  for (const x of ranked) if (x.fight) { const at = towns.get(x.fight.region); if (at) at.push(x); else towns.set(x.fight.region, [x]); }
  towns.forEach((xs) => {
    if (xs.length < 2) return;
    const last = xs[xs.length - 1], row = last.row, f = last.fight!;
    const codes = xs.map((x) => x.fight!.code).join(''), prev = codes.slice(0, -1), end = f.code, n = xs.length;
    const only = (c: string): boolean => prev.split('').every((p) => p === c), has = (c: string): boolean => prev.indexOf(c) >= 0;
    // (Whose it was when the first of them was fought: he defended it, or he attacked it.)
    const hisFirst = 'HLBRr'.indexOf(codes.charAt(0)) >= 0;
    const at = row.place, bare = bareOf.get(row) ?? at, inside = theIn(bare), is = be(bare);
    const nth = NTH[n - 1] ?? `${n}th`, it = f.town ? 'the town' : 'the province';
    // (Each sentence is kept to the room a row has beside two figures, ROW_ROOM: the head says the rest where the row leads.)
    const adj = xs.every((x) => x.fight!.foe === f.foe) ? `${g.nations[f.foe]?.adj ?? ''} `.replace(/^ $/, '') : '';
    let head = '', line = '', tag = '';
    if (end === 'T' && only('F')) { head = `${at} ${is} taken at the ${nth} attempt`; line = `The ${nth} attack took ${it}.`; }
    else if (end === 'T' && has('L') && hisFirst) { head = `${at} ${is} lost and retaken`; line = 'Lost earlier in the month and taken back.'; tag = 'HELD'; }
    else if (end === 'L' && only('H')) { head = `${at} ${is} lost at the ${nth} attack`; line = `The ${nth} attack ${f.town ? 'took the town' : 'broke the line'}.`; }
    else if (end === 'L' && has('T') && !hisFirst) { head = `${at} ${is} taken and lost again`; line = 'Taken earlier in the month and lost again.'; }
    else if (end === 'H' && only('H')) { head = `${at} ${be(bare, 'holds', 'hold')} against ${count(n).toLowerCase()} attacks`; line = `${count(n)} ${adj}attacks were thrown back.`; }
    else if (end === 'H' && has('T') && !hisFirst && !has('L')) {
      const took = codes.lastIndexOf('T'), k = codes.length - 1 - took, tries = took + 1, how = tries > 1 && codes.slice(0, took).split('').every((c) => c === 'F') ? `at the ${NTH[tries - 1] ?? `${tries}th`} attempt` : 'this month';
      head = `${at} ${is} taken ${how === 'this month' ? 'and held' : `${how}, and held`}`; line = how === 'this month' ? `Taken, and held against ${k === 1 ? 'a counter-attack' : k === 2 ? 'two counter-attacks' : 'all counter-attacks'}.` : `Taken ${how}, and then held.`; tag = 'WON';
    }
    else if (end === 'H' && has('L') && has('T') && hisFirst) { head = `${at} ${is} lost and retaken`; line = 'Lost, retaken and held within the month.'; }
    else if (end === 'F' && only('F')) { head = `${count(n)} attacks on ${inside} are thrown back`; line = `${count(n)} attacks were thrown back.`; }
    else if (end === 'F' && has('L') && !has('T') && hisFirst) { head = `${at} ${is} lost, and the counter-attack fails`; line = 'The counter-attack was thrown back.'; }
    else if (end === 'B' && has('R')) { head = `${at} ${is} besieged again`; line = 'The siege was raised, and laid again.'; }
    else if (end === 'R' && has('B')) line = 'Besieged and relieved within the month.';
    else if (end === 'R' && only('r')) { head = `The siege of ${inside} is raised at the ${nth} attempt`; line = `The ${nth} relief raised the siege.`; }
    else {
      // Any other month of a town: how it ended in the last fight's own words, then what came before, in its order.
      const said: Record<string, [string, string]> = { T: [`${it} taken`, `${it} taken`], F: ['your attack thrown back', 'of your attacks thrown back'], H: ['an attack on it thrown back', 'attacks on it thrown back'], L: [`${it} lost`, `${it} lost`],
        S: ['the town besieged by your troops', 'the town besieged by your troops'], B: ['the town besieged', 'the town besieged'], R: ['the siege raised', 'the siege raised'], r: ['your relief thrown back', 'of your reliefs thrown back'], E: ['your siege broken', 'your siege broken'], e: ['their relief thrown back', 'of their reliefs thrown back'] };
      const parts: string[] = [];
      for (let i = 0; i < prev.length; i++) {
        let k = 1;
        while (i + 1 < prev.length && prev.charAt(i + 1) === prev.charAt(i)) { k++; i++; }
        const words = said[prev.charAt(i)] ?? ['a fight', 'fights'];
        parts.push(k === 1 || words[0] === words[1] ? words[0] : `${count(k).toLowerCase()} ${words[1]}`);
      }
      line = `${row.line} Earlier this month: ${listOf(parts)}.`;
    }
    for (const x of xs) if (x !== last) ranked.splice(ranked.indexOf(x), 1);
    const o = xs.reduce((t, x) => t + x.fight!.ours, 0), t = xs.reduce((sum, x) => sum + x.fight!.theirs, 0);
    // What the one row weighs: the men of all its fights, once. Where the town's month ended LOST, the fights he lost in
    // it still count twice (rulings 84 and 95) and the ones he won once, as they did in rows of their own; a defeat
    // made good inside the month is no longer bad news, and counts once.
    const men = xs.reduce((sum, x) => sum + x.weight, 0), lostMen = xs.reduce((sum, x) => sum + (x.row.tag === 'LOST' ? x.weight : 0), 0);
    last.fight = { ...f, ours: o, theirs: t };
    if (head) row.head = head;
    row.line = line;
    if (tag) { row.tag = tag; row.tone = 'good'; }
    last.weight = row.tag === 'LOST' ? (men + lostMen) / 2 : men;
    // (A town besieged shows its men shut in; every other row of several fights shows what they all cost.)
    if (end !== 'B' && end !== 'S') { row.figures = [{ n: num(o), label: 'lost' }, { n: num(t), label: 'theirs' }]; row.facts = [row.facts[0], { n: num(o), label: 'men lost' }, { n: num(t), label: 'of theirs' }]; }
  });
  // A fight weighs by where its ground ended (OUTCOME_MEN); and a row whose province changed hands again after its last
  // battle, with no battle of his, says so: the game keeps the month and the holder before (Region.since, Region.prev).
  for (const x of ranked) {
    const f = x.fight, reg = f ? g.regions[f.region] : undefined;
    if (!f || !reg) continue;
    x.moved = outcomeMen(f.region);
    x.weight += x.moved;
    if (reg.since < f.turn || side(reg.ctrl) === side(reg.prev)) continue;
    // (Its head, its tag and the lead's sentence say how it ended too. Seen on the Mac, 25 December 2026: "Petsamo holds. The
    // line holds where it stood." led the month in which Petsamo was starved out after the assault, with a province lost beside it.)
    const row = x.row, now = side(reg.ctrl), is = be(bareOf.get(row) ?? row.place);
    const ends = (tag: string, head: string, line: string): void => { row.tag = tag; row.tone = now ? 'good' : 'bad'; row.head = `${row.place} ${is} ${head}`; row.line = `${row.line} ${line}`; row.follows = row.line; };
    if (f.code === 'T' && !now) ends('LOST', 'taken and lost again', 'It was lost again before the month was out.');
    else if (f.code === 'H' && !now) ends('LOST', 'lost', 'It was lost later in the month, without a battle.');
    else if (f.code === 'L' && now) ends('HELD', 'lost and retaken', 'It was taken back before the month was out.');
    else if (f.code === 'F' && now) ends('WON', 'taken', 'It was taken later in the month, without a battle.');
  }

  // Provinces that changed hands without a battle of his: one count a front (below the front's own story, where there is one).
  // (And every province that changed hands between him and one enemy, fought for or not: that story.)
  const givenBack = hs.filter((h) => h.kind === 'event' && mine(h.nat) && GIVEN_BACK.test(h.text)), homeAgain = hs.find((h) => h.kind === 'event' && mine(h.nat) && HOME_AGAIN.test(h.text));
  /** His home ground that came back to him from whoever freed it: one row of its own tells it, and no front and no count does. */
  const freed = new Set<number>();
  const wonFrom: Record<string, number[]> = {}, lostTo: Record<string, number[]> = {};
  const tookFrom: Record<string, number[]> = {}, goneTo: Record<string, number[]> = {};
  let provWon = 0, provLost = 0;
  g.regions.forEach((r, i) => {
    const was = mark.before[i];
    if (was === undefined || was === r.ctrl) return;
    // (Peace at a price, parley.ts: ground given or handed back for a peace was not lost at a front. The peace's own news tells it.)
    if (cededNotLost(g, r)) return;
    // (Nor was an ally's own ground that he kept for it and that went home with its freed government: that country's card tells it.)
    if (was === me && wentHome(g, me, r)) return;
    // (A province whose news tells how it changed hands, a landing or a town that opened its gates, has that row: it is in no count beside it.)
    // (Belgium, of the Allies, May 1944: the ground his allies free is his from that day, with the enemy as its last holder.
    // In the month his government comes home it is freed ground all the same, where no troops of his own marched in.)
    if (r.ctrl === me && (givenBack.length || homeAgain) && r.owner === me && !r.overseas && !fought.has(i) && r.since >= mark.turn && !!r.prev && r.prev !== me
      && (!atWar(g, me, r.prev) || (!!homeAgain && !r.units.some((u) => !u.dead && u.nat === me)))) { provWon++; freed.add(i); return; }
    if (r.ctrl === me) { provWon++; if (!allied(g, was, me)) { (tookFrom[was] ??= []).push(i); if (!fought.has(i) && !newsOf.has(i)) (wonFrom[was] ??= []).push(i); } }
    else if (was === me) { provLost++; if (!allied(g, r.ctrl, me)) { (goneTo[r.ctrl] ??= []).push(i); if (!fought.has(i) && !newsOf.has(i)) (lostTo[r.ctrl] ??= []).push(i); } }
  });

  // ---- One lead for a whole front (the campaign playtest of 24 December 2026, find 2b and 2c) ------------------
  // In August 1943 its Soviet Union stormed Trieste, Polotsk and Konigsberg and took Pskov and Courland, and the lead
  // was "The attack on Latvia is thrown back"; in July 1941 six provinces were lost with Minsk and Riga, and the lead
  // was "The siege of Kaunas is raised". Where FRONT_PROVINCES provinces or more went one way against one enemy on one
  // front in the month, net of what went back, the front's own story is a row before its single fights and leads the
  // ground. A front is the card's own: one enemy, as "provinces as one count a front" has it; and of that enemy's
  // provinces those joined by land that his side or that enemy holds, so Normandy and Libya are two fronts against one
  // enemy and the line from Leningrad to Odessa is one.
  const fronts: { nat: string; reach: Set<number>; won: number; lost: number }[] = [];
  /** The provinces a front's own row tells: they are in no count of "provinces occupied" beside it. */
  const inFront = new Set<number>();
  for (const nat of [...new Set([...Object.keys(tookFrom), ...Object.keys(goneTo)])]) {
    const other = g.nations[nat], won = tookFrom[nat] ?? [], gone = goneTo[nat] ?? [], both = [...won, ...gone];
    if (!other || both.length < FRONT_PROVINCES) continue;
    // (A country beaten in the month gives up its ground everywhere at once: that is one story, and no front moved.)
    const over = !other.alive && (other.fellOn?.turn ?? -1) >= mark.turn && won.length - gone.length >= FRONT_PROVINCES;
    const seen = new Set<number>(), parts: { group: number[]; reach: Set<number> }[] = [];
    for (const start of both) {
      if (seen.has(start)) continue;
      const reach = new Set<number>([start]), walk = [start];
      for (let k = 0; k < walk.length; k++) for (const b of g.regions[walk[k]]?.nb ?? []) { const c = g.regions[b]?.ctrl; if (!reach.has(b) && (c === nat || side(c))) { reach.add(b); walk.push(b); } }
      const group = both.filter((i) => reach.has(i));
      for (const i of group) seen.add(i);
      parts.push(...(over ? [{ group, reach }] : stretches(g, group, reach)));
    }
    if (over) parts.splice(0, parts.length, { group: both, reach: new Set(parts.flatMap((p) => [...p.reach])) });
    for (const { group, reach } of parts) {
      const up = won.filter((i) => group.includes(i)), down = gone.filter((i) => group.includes(i));
      fronts.push({ nat, reach, won: up.length, lost: down.length });
      if (Math.abs(up.length - down.length) < FRONT_PROVINCES) continue;
      const gain = up.length > down.length, ids = gain ? up : down, back = gain ? down : up, R = g.regions;
      // Its two ends are the two provinces farthest apart, the northern first where it runs north to south, else the western.
      let a = ids[0], b = ids[1], span = -1;
      for (const p of ids) for (const q of ids) { const dx = R[p].x - R[q].x, dy = R[p].y - R[q].y; if (p < q && dx * dx + dy * dy > span) { span = dx * dx + dy * dy; a = p; b = q; } }
      if (Math.abs(R[a].y - R[b].y) >= Math.abs(R[a].x - R[b].x) ? R[a].y > R[b].y : R[a].x > R[b].x) { const swap = a; a = b; b = swap; }
      // A capital or a city is named for its town, as the news of its fall is; its largest places are those, the ends apart.
      const big = (i: number): number => (R[i].cap ? 2 : townSize(g, R[i]) === 'city' || townSize(g, R[i]) === 'capital' ? 1 : 0);
      const nameOf = (i: number): string => theIn(big(i) ? townName(R[i]) : R[i].name);
      const byRank = (list: number[]): number[] => [...list].sort((p, q) => big(q) - big(p) || R[q].vp - R[p].vp || p - q);
      const among = byRank(ids.filter((i) => i !== a && i !== b && big(i) > 0)).slice(0, 2).map(nameOf);
      const some = (list: number[]): string => { const names = byRank(list).map(nameOf); return names.length > 4 ? `${names.slice(0, 3).join(', ')} and ${names.length - 3} more` : listOf(names); };
      const n = ids.length, cost = group.reduce((sum, i) => sum + (menAt.get(i)?.ours ?? 0), 0);
      // (How many of them nobody fought him for: the row says it, since the count that said "No battle was fought" is not beside it.)
      const walked = ids.filter((i) => !menAt.get(i)?.met).length;
      for (const i of group) inFront.add(i);
      const row = blank();
      row.arm = 'land'; row.sign = 'inf'; row.picture = gain ? 'troops' : 'fieldworks';
      row.place = `The ${other.adj} front`;
      row.tag = gain ? 'WON' : 'LOST'; row.tone = gain ? 'good' : 'bad';
      row.ours = me; row.theirs = nat;
      row.join = { word: 'against', name: theName(other) };
      row.kind = 'THE FRONT';
      // (Britain's card of August 1944, Japan beaten: "The front moves forward from Kushiro to Kagoshima: 19 provinces taken".)
      const most = over ? byRank(ids.filter((i) => big(i) > 0)).slice(0, 2).map(nameOf) : among;
      row.head = `${over ? `${cap(theName(other))} ${other.fellOn?.how === 'annexed' ? 'is no more' : 'lays down its arms'}: ${count(n).toLowerCase()} provinces pass to you` : `The front ${gain ? 'moves forward' : 'gives way'} from ${nameOf(a)} to ${nameOf(b)}: ${count(n).toLowerCase()} provinces ${gain ? 'taken' : 'lost'}`}${most.length ? `, ${listOf(most)} among them` : ''}`;
      row.line = `${count(n)} provinces ${gain ? 'taken' : 'lost'}${walked === n ? ' without a battle' : walked ? `, ${count(walked).toLowerCase()} of them without a battle` : ''}${back.length ? `; ${count(back.length).toLowerCase()} ${gain ? 'lost' : 'taken'}` : ''}.`;
      row.follows = `${gain ? 'Taken' : 'Lost'}: ${some(ids)}.${back.length ? ` ${gain ? 'Lost' : 'Taken'} on the same front: ${some(back)}.` : ''}`;
      row.figures = [{ n: String(n), label: 'provinces' }];
      row.facts = [{ n: String(n), label: gain ? 'provinces taken' : 'provinces lost' }, ...(back.length ? [{ n: String(back.length), label: gain ? 'lost' : 'taken' }] : []), ...(cost > 0 ? [{ n: num(cost), label: 'men lost' }] : [])];
      row.region = byRank(ids)[0];
      // (Its date is its last fight's: "as July opens" where the front moved in the days after the month turned. Where
      // nobody fought, the month the last of its provinces changed hands, which the game keeps: Region.since.)
      // (The provinces a beaten country gives up keep the date they had: Britain's card of August 1944, Japan out of the
      // war, was led by "THE FRONT, AS FEBRUARY OPENS". Nothing on a month's card is older than its month.)
      const latest = ids.map((i) => menAt.get(i)).reduce<{ turn: number; week: number } | undefined>((best, x) => (x && (!best || x.turn > best.turn || (x.turn === best.turn && x.week > best.week)) ? x : best), undefined);
      if (latest) { row.week = latest.week; Object.assign(row, dated(latest.turn)); }
      else Object.assign(row, dated(Math.max(mark.turn, ...ids.map((i) => R[i].since))));
      // It weighs what its provinces came to and what the fights for them cost both sides: so it stands against the sea and the air as any row does.
      const moved = ids.reduce((sum, i) => sum + outcomeMen(i), 0);
      ranked.push({ row, sub: GROUND_FRONT, weight: moved + group.reduce((sum, i) => sum + (menAt.get(i)?.ours ?? 0) + (menAt.get(i)?.theirs ?? 0), 0), moved });
    }
  }

  // ---- One row a place that changed hands without a battle (the Pacific playtest of 24 December 2026, J5 and J27) ----
  // Nanchang, lost with nobody in it, was three rows, two in the taker's words; and Canton, his port and the supply base
  // of seven corps, was "The Chinese front LOST: No battle was fought.", which named no place. Such a province is one row
  // in his own voice: how it went, what became of its bridges and its railway, and what it was worth to him. A city, a
  // town a campaign of his asks for, and a province with news of its own have a row each; the others stay one count a
  // front, as ruling 64 has it, and the count names them.
  /** The news that is part of a place's one row, by province. */
  const besideOf = new Map<number, Headline[]>();
  /** Where any battle was fought or troops of his laid down their arms: nobody can say there that no corps of his stood in it. */
  const stoodAt = new Set<number>(lands.map((r) => r.region));
  for (const h of hs) {
    if (h.arm !== 'land' || h.region === undefined || h.warn || (h.kind !== 'battle' && h.kind !== 'event')) continue;
    const was = mark.before[h.region], now = g.regions[h.region]?.ctrl;
    const part = [BRIDGES_TAKEN, BRIDGES_BLOWN, RAILS_TORN, TAKEN_BACK].some((re) => re.test(h.text));
    if (!part && mine(h.lost)) stoodAt.add(h.region);
    if (part && was !== undefined && was !== now && (was === me || now === me) && !fought.has(h.region)) { const at = besideOf.get(h.region); if (at) at.push(h); else besideOf.set(h.region, [h]); }
  }
  /** What the news beside a place adds to its row: whose troops have the bridges, and that the railway is torn up. */
  const besideWords = (i: number): string => {
    const out: string[] = [], hb = besideOf.get(i) ?? [];
    const rivers = (re: RegExp, at: number): string[] => [...new Set(hb.map((h) => re.exec(h.text)?.[at]).filter((x): x is string => !!x))];
    const taken = rivers(BRIDGES_TAKEN, 2), blown = rivers(BRIDGES_BLOWN, 1), captor = hb.find((h) => BRIDGES_TAKEN.test(h.text))?.won;
    const whose = `${mine(captor) ? 'your' : captor && g.nations[captor] ? g.nations[captor].adj : 'enemy'} troops`, open = (t: string): string => t.charAt(0).toUpperCase() + t.slice(1);
    // (The night playtest of 26 December 2026: "British troops took the Awash bridges intact. The Blue Nile and Awash bridges were
    // blown first.": two crossings of one river, one taken and one blown, read as a contradiction.)
    const both = taken.filter((x) => blown.includes(x)), whole = taken.filter((x) => !both.includes(x)), gone = blown.filter((x) => !both.includes(x));
    if (whole.length) out.push(`${open(whose)} took the ${listOf(whole)} bridges intact.`);
    if (gone.length) out.push(`The ${listOf(gone)} bridges were blown first.`);
    if (both.length) out.push(`Some of the ${listOf(both)} bridges were blown first; ${whose} took the others intact.`);
    if (hb.some((h) => RAILS_TORN.test(h.text))) out.push('The railway there was torn up first.');
    return out.join(' ');
  };
  // His cabinet's yes (annexasks.ts): the news of it is one line, "Our troops entered Estonia, Latvia and Lithuania.", and
  // it was three rows, "The Latvian front WON: No battle was fought.". It is one row, in the words of his own order.
  const marchedIn = new Set<number>();
  for (const h of hs) {
    if (h.kind !== 'event' || !mine(h.nat) || !h.text.startsWith(ANNEX_NEWS)) continue;
    const what = first(h.text).slice(ANNEX_NEWS.length), ids: number[] = [];
    for (const [nat, every] of Object.entries(wonFrom)) for (const i of every) if (what.indexOf(theName(g.nations[nat])) >= 0 || what.indexOf(g.regions[i].name) >= 0) ids.push(i);
    if (!ids.length) continue;
    for (const i of ids) marchedIn.add(i);
    const row = blank();
    row.arm = 'land'; row.sign = 'inf'; row.picture = 'troops'; row.kind = 'GROUND';
    row.place = cap(what); row.tag = 'WON'; row.tone = 'good'; row.ours = me;
    row.week = h.week; Object.assign(row, dated(h.turn));
    row.figures = [{ n: String(ids.length), label: ids.length === 1 ? 'province' : 'provinces' }];
    row.facts = row.figures;
    row.line = 'Your troops marched in on your order to the cabinet. No shot was fired.';
    row.head = `Your troops march into ${what}`;
    row.region = [...ids].sort((a, b) => g.regions[b].vp - g.regions[a].vp || a - b)[0];
    used.add(h);
    const moved = ids.reduce((sum, i) => sum + outcomeMen(i), 0);
    ranked.push({ row, sub: GROUND_PROVINCES, weight: ids.length * PROVINCE_MEN + moved, moved });
  }
  // His own country's ground, freed by another power and handed back: one row, in the words of its news. Where his
  // government comes home with it, that is the news, and it can lead the card (newsLead).
  let home: Ranked | undefined;
  if (freed.size) {
    const ids = [...freed].sort((a, b) => g.regions[b].vp - g.regions[a].vp || a - b), by = [...new Set(ids.map((i) => g.regions[i].prev!))].filter((x) => !!g.nations[x] && !atWar(g, me, x));
    const left = g.regions.filter((r) => r.owner === me && !r.overseas && r.ctrl !== me).length, back = homeAgain && HOME_AGAIN.exec(homeAgain.text), news = homeAgain ?? givenBack[0];
    const row = blank();
    row.arm = 'land'; row.sign = 'inf'; row.picture = 'town'; row.kind = 'LIBERATION';
    row.place = back ? theName(N, true) : ids.length === 1 ? theAt(g.regions[ids[0]].name) : 'Home ground';
    row.tag = 'FREED'; row.tone = 'good'; row.ours = me; row.theirs = by[0] ?? null;
    if (by.length) row.join = { word: 'by', name: listOf(by.map((x) => theName(g.nations[x]))) };
    row.week = news.week; Object.assign(row, dated(news.turn));
    row.figures = [{ n: String(ids.length), label: ids.length === 1 ? 'province' : 'provinces' }];
    const given = givenBack.map((h) => h.text).join(' ');
    row.line = back ? back[2] : given;
    row.head = back ? back[1] : `${cap(listOf(by.map((x) => theName(g.nations[x]))))} ${by.length > 1 ? 'hand' : 'hands'} ${ids.length === 1 ? theIn(g.regions[ids[0]].name) : `${count(ids.length).toLowerCase()} provinces`} back to you`;
    const rest = left ? `${count(left)} ${left === 1 ? 'province' : 'provinces'} of your home country ${left === 1 ? 'is' : 'are'} still in other hands.` : back ? '' : 'All of your home country is in your hands.';
    row.follows = [...(back ? [back[2], given] : []), rest].filter(Boolean).join(' ');
    row.facts = [{ n: String(ids.length), label: `${ids.length === 1 ? 'province' : 'provinces'} ${by.length ? 'handed back' : 'freed'}` }, ...(left ? [{ n: String(left), label: 'still to free' }] : [])];
    row.region = back ? homeAgain!.region : ids[0];
    for (const h of [...givenBack, ...(homeAgain ? [homeAgain] : [])]) used.add(h);
    const moved = ids.reduce((sum, i) => sum + outcomeMen(i), 0), x: Ranked = { row, sub: back ? GROUND_HOME : GROUND_PROVINCES, weight: ids.length * PROVINCE_MEN + moved, moved };
    ranked.push(x);
    if (back) home = x;
  }
  /** How a province changed hands with no battle of his: an enemy's by marching in, a country's he is at peace with by some other way. */
  const howWent = (i: number, gain: boolean, nat: string): string => {
    const back = (besideOf.get(i) ?? []).find((h) => TAKEN_BACK.test(h.text));
    if (back) return `${first(back.text)}.`;
    if (g.nations[nat]?.alive && !atWar(g, me, nat)) return gain ? 'It passed to you without a battle.' : `It passed to ${theName(g.nations[nat])} without a battle.`;
    return gain ? 'Taken without a battle.' : stoodAt.has(i) ? 'Lost without a battle.' : 'Lost without a battle: no corps of yours stood there.';
  };
  const cityAt = (i: number): boolean => ['capital', 'city'].includes(townSize(g, g.regions[i]));
  const sole = new Set<number>();
  for (const [gain, by] of [[true, wonFrom], [false, lostTo]] as const) {
    for (const [nat, every] of Object.entries(by)) {
      const other = g.nations[nat];
      // (Of the provinces a front's own row tells, only one with news of its own or that a campaign asks for has a row beside it.)
      const alone = every.filter((i) => !marchedIn.has(i) && !sole.has(i) && (besideOf.has(i) || !!goalWords(g.regions[i]) || (!inFront.has(i) && cityAt(i))));
      for (let k = 0; k <= alone.length; k++) {
        // (A province alone in its count, once those have their rows, is told as they are: its name says more than its front's.)
        const rest = k < alone.length ? [] : every.filter((j) => !marchedIn.has(j) && !inFront.has(j) && !sole.has(j));
        const i = k < alone.length ? alone[k] : rest.length === 1 ? rest[0] : -1;
        if (i < 0 || sole.has(i)) continue;
        sole.add(i);
        const reg = g.regions[i], one = reg.name, city = cityAt(i);
        // (Ground its people took back is one line of news for several places: those it names are in this row and its figure.)
        const back = (besideOf.get(i) ?? []).find((h) => TAKEN_BACK.test(h.text));
        const others = back ? every.filter((j) => j !== i && !sole.has(j) && !besideOf.has(j) && back.text.slice(0, back.text.indexOf(':')).indexOf(g.regions[j].name) >= 0) : [];
        for (const j of others) sole.add(j);
        const n = 1 + others.length;
        const row = blank();
        row.arm = 'land'; row.sign = 'inf'; row.picture = city ? 'town' : 'troops';
        label(row, one, theAt(one));
        row.tag = gain ? 'WON' : 'LOST'; row.tone = gain ? 'good' : 'bad';
        row.ours = me; row.theirs = other ? nat : null;
        if (other) row.join = { word: gain ? 'from' : 'to', name: theName(other) };
        row.line = [howWent(i, gain, nat), besideWords(i), others.length ? '' : worthOf(reg, !gain)].filter(Boolean).join(' ');
        row.figures = [{ n: String(n), label: n === 1 ? 'province' : 'provinces' }];
        row.facts = row.figures;
        row.region = i;
        row.kind = 'GROUND';
        // (The campaign playtest of 24 December 2026, find 2a: a count of provinces may lead the month, and over the
        // picture "1 province lost to Italy" named no place. One province is named: "Sidi Barrani is lost to Italy".)
        row.head = gain ? `${theAt(one)} ${be(one)} occupied` : `${theAt(one)} ${be(one)} lost${other ? ` to ${theName(other)}` : ''}`;
        const told = besideOf.get(i)?.[0];
        if (told) { row.week = told.week; Object.assign(row, dated(told.turn)); }
        const moved = [i, ...others].reduce((sum, j) => sum + outcomeMen(j), 0);
        // (Ruling 64: cities lost, then cities won, then provinces. A city stands among the fights by its weight.)
        ranked.push({ row, sub: city ? GROUND_FIGHTING : GROUND_PROVINCES, weight: n * PROVINCE_MEN + moved, moved });
      }
    }
  }
  for (const [gain, by] of [[true, wonFrom], [false, lostTo]] as const) {
    for (const [nat, every] of Object.entries(by)) {
      // (A province a front's own row tells, or that has a row of its own, is not counted again under it.)
      const ids = every.filter((i) => !inFront.has(i) && !sole.has(i) && !marchedIn.has(i));
      if (!ids.length) continue;
      const other = g.nations[nat];
      const best = [...ids].sort((a, b) => g.regions[b].vp - g.regions[a].vp || a - b)[0];
      const row = blank();
      row.arm = 'land';
      row.sign = 'inf';
      row.picture = 'troops';
      row.place = `The ${other?.adj ?? 'open'} front`;
      row.tag = gain ? 'WON' : 'LOST'; row.tone = gain ? 'good' : 'bad';
      row.ours = me; row.theirs = other ? nat : null;
      // (The Pacific playtest, J27: "The Chinese front LOST: No battle was fought." named no place. The count names its provinces, the largest first.)
      const names = [...ids].sort((a, b) => g.regions[b].vp - g.regions[a].vp || a - b).map((i) => theIn(g.regions[i].name));
      row.line = `${other?.alive && !atWar(g, me, nat) ? 'Without a battle' : gain ? 'Taken without a battle' : 'Lost without a battle'}: ${names.length > 4 ? `${names.slice(0, 3).join(', ')} and ${names.length - 3} more` : listOf(names)}.`;
      if (other) row.join = { word: gain ? 'from' : 'to', name: theName(other) };
      row.figures = [{ n: String(ids.length), label: ids.length === 1 ? 'province' : 'provinces' }];
      row.region = best;
      row.kind = 'GROUND';
      row.head = gain ? `${plural(ids.length, 'province')} occupied${other ? ` from ${theName(other)}` : ''}` : `${plural(ids.length, 'province')} lost${other ? ` to ${theName(other)}` : ''}`;
      row.follows = `The largest is ${g.regions[best].name}.`;
      row.facts = row.figures;
      // (What the month came to, OUTCOME_MEN: the provinces are his now, or the enemy's, though nobody fought for them.)
      const moved = ids.reduce((sum, i) => sum + outcomeMen(i), 0);
      ranked.push({ row, sub: GROUND_PROVINCES, weight: ids.length * PROVINCE_MEN + moved, moved });
    }
  }

  // ---- 4. Sea and air ---------------------------------------------------------------------------------------
  let sunk = 0, shipsLost = 0, shotDown = 0, planesLost = 0;
  // (The Mac's night of 24 December 2026: November 1941's weather page said nothing flies over Russia, and November's own
  // card had German bombers over Vladimir and Gorky, "AIR RAID, WEEK 1". They had flown as December opened, under
  // December's sky.) A fight at sea, a raid and a shelling are dated as a battle on land is, so a lead says "AS DECEMBER
  // OPENS". A row prints no date, and most rows of a month are the new month's first days: only a raid on a place whose
  // sky was closed all the month he played says when it came, since that month nothing could have flown there.
  const raidDated = (row: CardRow, r: AirReport): void => {
    Object.assign(row, dated(r.turn));
    const zone = r.region >= 0 ? zoneOfRegion(g, r.region) : zoneOfSea(g, r.zone);
    if (!row.month || !weatherOn(g) || skyOf(g, zone, mark.turn) !== 'closed') return;
    // (at the end of its first sentence: "The bombs fell wide as December opened. The line still runs.")
    row.line = row.line.replace(/\bSt\. /.test(row.line) ? /\.$/ : /\.(?= |$)/, ` as ${row.month} opened.`);
  };
  const sumShips = (sides: SeaSide[], key: 'ships' | 'sunk'): Ships => { const t: Ships = { bb: 0, cv: 0, ca: 0, dd: 0, ss: 0 }; for (const s of sides) for (const c of CLASSES) t[c] += s[key][c]; return t; };
  const classWord = (s: Ships): string => { const kinds = CLASSES.filter((c) => s[c] > 0); const n = shipCount(s); return kinds.length === 1 ? (n === 1 ? NAVY.classes[kinds[0]].one : NAVY.classes[kinds[0]].many) : n === 1 ? 'ship' : 'ships'; };
  const seaPairs: [string, string][] = [];
  for (const r of seas) {
    const att = r.att.some((u) => mine(u.nat)), def = !att && r.def.some((u) => mine(u.nat));
    seaPairs.push([r.attNat, r.defNat]);
    if (!att && !def) continue;
    const us = att ? r.att : r.def, them = att ? r.def : r.att;
    const good = att ? r.won : !r.won;
    const theirSunk = sumShips(them, 'sunk'), ourSunk = sumShips(us, 'sunk');
    sunk += shipCount(theirSunk); shipsLost += shipCount(ourSunk);
    const carriers = [...us, ...them].some((s) => s.ships.cv > 0);
    const ourFleet = us.find((u) => mine(u.nat))?.fleet ?? us[0].fleet, theirFleet = them[0]?.fleet ?? 'enemy fleet';
    const row = blank();
    row.cls = 4; row.arm = 'sea';
    row.sign = carriers ? 'cv' : 'hull';
    row.picture = 'fleet';
    row.place = r.zoneName;
    if (g.seas[r.zone]) row.sea = r.zone;
    row.report = { type: 'sea', id: r.id };
    row.ours = me; row.theirs = them[0]?.nat ?? null;
    row.tag = good ? 'WON' : 'LOST'; row.tone = good ? 'good' : 'bad';
    if (row.theirs && g.nations[row.theirs]) row.join = { word: 'against', name: theName(g.nations[row.theirs]) };
    row.line = good ? `${cap(the(ourFleet))} beat ${the(theirFleet)}.` : `${cap(the(theirFleet))} beat ${the(ourFleet)}.`;
    row.figures = good && shipCount(theirSunk) ? [{ n: String(shipCount(theirSunk)), label: `${classWord(theirSunk)} sunk` }] : shipCount(ourSunk) ? [{ n: String(shipCount(ourSunk)), label: `${classWord(ourSunk)} lost` }] : shipCount(theirSunk) ? [{ n: String(shipCount(theirSunk)), label: `${classWord(theirSunk)} sunk` }] : [];
    row.kind = 'FLEET ACTION';
    // (The newcomer's playtest, 26 December 2026: "Defeat in the Baltic Sea: 1 cruiser, 3 destroyers and 1 submarine
    // sunk for the loss of 2 destroyers and 1 submarine". Who left the sea first lost it; the ships may say otherwise.)
    row.head = `${good ? 'Victory' : shipsWeight(theirSunk) > shipsWeight(ourSunk) ? 'Driven back' : 'Defeat'} ${seaWhere(r.zoneName.replace(/^the /i, ''))}`;
    row.follows = shipCount(theirSunk) || shipCount(ourSunk) ? `${cap(shipCount(theirSunk) ? shipList(theirSunk) : 'no enemy ship')} sunk${shipCount(ourSunk) ? ` for the loss of ${shipList(ourSunk)}` : ', and no ship of yours lost'}.` : 'Neither side lost a ship.';
    row.facts = [{ n: String(shipCount(sumShips(us, 'ships'))), label: 'ships engaged' }, { n: String(shipCount(ourSunk)), label: 'lost' }, { n: String(shipCount(theirSunk)), label: 'of theirs sunk' }];
    Object.assign(row, dated(r.turn));
    // (A fleet action is never a light thing: it starts at a corps, and the ships sunk add their cost.)
    ranked.push({ row, sub: 0, weight: CORPS_MEN + shipsWeight(theirSunk) + shipsWeight(ourSunk), fleet: true, great: true, ...(!good && greatShips(ourSunk) ? { gone: true } : {}) });
  }
  const airAt = new Set<number>();
  const airAtSea: string[] = [];
  for (const r of airs) {
    if (r.region >= 0) airAt.add(r.region); else airAtSea.push(r.attNat);
    if (r.mission === 'support' || r.mission === 'rest') continue;
    const att = mine(r.attNat) || r.att.some((u) => mine(u.nat));
    const def = !att && (mine(r.defNat) || r.def.some((u) => mine(u.nat)) || (r.region >= 0 && g.regions[r.region]?.ctrl === me));
    if (!att && !def) continue;
    const lostOf = (xs: AirReport['att']): number => xs.reduce((t, u) => t + u.lostFtr + u.lostBmr, 0);
    const attLost = lostOf(r.att), defLost = lostOf(r.def);
    const ourLost = att ? attLost : defLost, theirLost = att ? defLost : attLost;
    shotDown += theirLost; planesLost += ourLost;
    const bombers = r.att.reduce((t, u) => t + u.bmr, 0), flown = r.att.reduce((t, u) => t + u.bmr + u.ftr, 0);
    const shipsHit = r.ships ? sumShips(r.ships, 'sunk') : null;
    if (shipsHit && shipCount(shipsHit)) { if (att) sunk += shipCount(shipsHit); else shipsLost += shipCount(shipsHit); }
    const row = blank();
    row.cls = 4; row.arm = 'air';
    row.report = { type: 'air', id: r.id };
    if (r.region >= 0) row.region = r.region; else if (g.seas[r.zone]) row.sea = r.zone;
    row.ours = me; row.theirs = att ? r.defNat || null : r.attNat;
    const sky = r.mission === 'superiority';
    const good = att ? r.won : !r.won;
    row.tone = good ? 'good' : 'bad';
    row.kind = sky ? 'THE SKY' : 'AIR RAID';
    const town = r.region >= 0 && g.regions[r.region] ? townName(g.regions[r.region]) : r.place;
    const what = bombers ? `${num(bombers)} bombers` : `${num(flown)} aircraft`;
    if (sky) {
      row.sign = 'ftr'; row.picture = 'airfield';
      row.place = `The sky over ${theIn(r.place)}`;
      row.tag = good ? 'WON' : 'LOST';
      row.line = good ? 'Your fighters hold the sky there.' : 'Their fighters hold the sky there.';
      row.head = good ? `The sky over ${theIn(r.place)} is yours` : `The sky over ${theIn(r.place)} is lost`;
    } else {
      row.sign = 'bmr';
      row.tag = att ? (r.won ? 'HIT' : 'MISSED') : r.won ? 'HIT' : 'HELD';
      // (City defences, the switch on: a harbour, the factories and the troops' ground are named as the news names
      // them, one form for a harbour everywhere: "The harbour of the Cotentin", "The raid on the Ruhr fails"; off, as
      // shipped. The UI director, 26 Nov 2026 21:26Z, 4. A town and a rail yard take the article too, "The raid on the
      // Azores fails", "The Canary Islands rail yard" (27 Nov 01:41Z, 7). A fleet and shipping are as they were.
      // (A Soviet war of 25 December 2026, read beside what the air staff said of the same month: a raid on the airfield at
      // Bryansk was told as "250 bombers hit its factories", one that broke up fieldworks as "cut the railway there" at a
      // rail yard, and a raid on a province with no factory, which goes for its railway, as one on its factories. Each is
      // now told as what it was: the airfield, the fieldworks, and the rail yard with the line cut or still running.)
      const field = `airfield at ${placeName(r.place)}`, works = `fieldworks at ${placeName(r.place)}`;
      const rails = (r.mission === 'bomb' || r.mission === 'night') && (/^The (?:railway through|bombs fell on the rail yards of) /.test(r.result) || (r.region >= 0 && g.regions[r.region]?.fac === 0 && /^No bombers /.test(r.result)));
      const cut = /^The railway through .+ is cut/.test(r.result);
      const [pic, place, hit, miss]: [CardPicture, string, string, string] =
        rails ? ['rail-yard', `${theAt(town)} rail yard`, cut ? `${what} cut the railway there.` : `${what} bombed the rail yard. The line still runs.`, 'The bombs fell wide. The line still runs.']
        : r.mission === 'line' ? ['fieldworks', placeName(r.place, true), `${what} broke up the fieldworks there.`, 'The raid on the fieldworks was beaten off.']
        : r.mission === 'airfield' ? ['airfield', placeName(r.place, true), `${what} hit the airfield there.`, 'The raid on the airfield was beaten off.']
        : r.mission === 'harbour' ? ['harbour', named ? cap(harbourOf(placeName(r.place))) : /\bHarbou?r$/.test(r.place) ? r.place : `${r.place} harbour`, `${what} struck the ships in harbour.`, 'The raid on the harbour was beaten off.']
        : r.mission === 'fleet' ? ['fleet', cap(the(r.ships?.[0]?.fleet ?? r.place)), `${what} struck the fleet at sea.`, 'The strike on the fleet was beaten off.']
        : r.mission === 'strike' ? ['fleet', cap(r.place.replace(/^the /i, '')), `${what} struck the shipping there.`, 'The strike on the shipping was beaten off.']
        : r.mission === 'ground' ? ['troops', named ? placeName(r.place, true) : r.place, `${what} struck the troops there.`, 'The raid on the troops was beaten off.']
        : r.mission === 'town' ? ['town', theAt(town), `${what} broke down its defences.`, 'The raid on its defences was beaten off.']
        : ['factories', named ? placeName(r.place, true) : r.place, `${what} hit its factories${r.mission === 'night' ? ' by night' : ''}.`, 'The bombers were beaten off.'];
      row.picture = pic; row.place = place;
      row.line = r.won ? (att ? hit : hit.replace(/^([\d,]+) (bombers|aircraft)/, 'Their $2')) : miss;
      // (The same look: a raid stamped HIT with 69 of its 225 bombers lost read as a success. Where a raid that hit cost
      // his side a larger share of its bombers than a staff will bear, the staff's own figure for planning a raid
      // (airwar.json ai.raids.loss), the line says the price.)
      const down = r.att.reduce((t, u) => t + u.lostBmr, 0);
      if (att && r.won && bombers > 0 && down / bombers > AIRWAR.ai.raids.loss) row.line += ` The price was high: ${num(down)} of them did not come back.`;
      const low = place.replace(/^The /, 'the ');
      // The same place inside a sentence. A name that carries its own "The" keeps it: "The raid on The Pas fails".
      const said = pic === 'fieldworks' || pic === 'airfield' ? placeName(r.place) : !named ? place : pic === 'harbour' ? harbourOf(placeName(r.place)) : pic === 'troops' || pic === 'factories' ? placeName(r.place)
        : pic === 'rail-yard' ? `${placeName(town)} rail yard` : pic === 'town' ? placeName(town) : place;
      // The verb goes with the place where the place is what was bombed: "The Midlands are bombed". A harbour or a rail
      // yard is one thing, whatever its place: "The harbour of the Midlands is bombed".
      const one = pic === 'town' ? !isPluralPlace(town) : pic === 'troops' || pic === 'factories' ? !isPluralPlace(r.place) : true;
      const is = named && !one ? 'are' : 'is', beats = named && !one ? 'beat' : 'beats';
      // Shipping is where the sea is, by the sea words: "Shipping off the Azores", "the strike on shipping in the North Sea".
      const shipAt = g.seas[r.zone] ? seaWhere(g.seas[r.zone].name) : `in ${low}`;
      row.head = r.mission === 'fleet' || r.mission === 'strike'
        ? (r.won ? `${r.mission === 'fleet' ? place : `Shipping ${shipAt}`} is struck from the air` : att ? `The strike on ${r.mission === 'fleet' ? low : `shipping ${shipAt}`} fails` : `The strike on ${r.mission === 'fleet' ? low : `shipping ${shipAt}`} is beaten off`)
        : pic === 'fieldworks' || pic === 'airfield' ? (r.won ? `The ${pic === 'airfield' ? field : works} ${pic === 'airfield' ? 'is' : 'are'} bombed` : `The raid on the ${pic === 'airfield' ? field : works} ${att ? 'fails' : 'is beaten off'}`)
        : r.won ? `${place} ${is} bombed` : att ? `The raid on ${said} fails` : `${place} ${beats} off the raid`;
      // (The Pacific playtest, J54: "The strike on the Pacific Fleet fails" over "Two destroyers of the Pacific Fleet are sunk".)
      if (!r.won && shipsHit && shipCount(shipsHit)) row.head = att ? row.head.replace(/ fails$/, ' falls short') : row.head.replace(/ is beaten off$/, ' is beaten off at a price');
    }
    row.follows = raidStory(r.result);
    const sunkHere = shipsHit ? shipCount(shipsHit) : 0;
    row.figures = sunkHere ? [{ n: String(sunkHere), label: `${classWord(shipsHit!)} ${att ? 'sunk' : 'lost'}` }]
      : att ? (ourLost ? [{ n: num(ourLost), label: r.att.every((u) => !u.lostFtr) ? (ourLost === 1 ? 'bomber lost' : 'bombers lost') : 'aircraft lost' }] : theirLost ? [{ n: num(theirLost), label: 'shot down' }] : [])
      : theirLost ? [{ n: num(theirLost), label: 'shot down' }] : ourLost ? [{ n: num(ourLost), label: ourLost === 1 ? 'fighter lost' : 'fighters lost' }] : [];
    row.facts = [{ n: num(flown), label: att ? 'aircraft flew' : 'aircraft came' }, { n: num(ourLost), label: 'lost' }, { n: num(theirLost), label: 'of theirs shot down' }];
    // (What his bombers did, or theirs, as the row of several raids says it below: the line's own words without the number that came.)
    const did = sky ? '' : row.picture === 'rail-yard' ? (/ cut the railway /.test(row.line) ? 'cut the railway there' : 'bombed the rail yard there') : r.mission === 'line' ? 'broke up the fieldworks there' : r.mission === 'airfield' ? 'hit the airfield there' : r.mission === 'harbour' ? 'struck the ships in harbour' : r.mission === 'fleet' ? 'struck the fleet at sea' : r.mission === 'strike' ? 'struck the shipping there'
      : r.mission === 'ground' ? 'struck the troops there' : r.mission === 'town' ? 'broke down its defences' : 'hit its factories';
    raidDated(row, r);
    ranked.push({ row, sub: 0, weight: (flown / 20 + ourLost + theirLost) * PLANE_MEN + (shipsHit ? shipsWeight(shipsHit) : 0), great: !!shipsHit && greatShips(shipsHit),
      flew: { key: sky ? `sky|${row.place}` : `${att ? 'a' : 'd'}|${row.picture}|${row.place}`, att, good, hit: r.won, report: r, what: did, bmr: bombers, down: r.att.reduce((t, u) => t + u.lostBmr, 0), ours: ourLost, theirs: theirLost, flown, sunk: sunkHere } });
  }
  // ---- One row a place and kind in the air (the Pacific playtest's review of 24 December 2026) ------------------------
  // December 1941's card had "Stalino HIT: Their bombers hit its factories by night." twice, and other months "The sky
  // over Kharkov" LOST and WON on two rows. The fights of one kind at one place are one row, as a town's battles are: how
  // it stands after the last of them, both results in its line, and the figures of them all.
  const skies = new Map<string, Ranked[]>();
  for (const x of ranked) if (x.flew) { const at = skies.get(x.flew.key); if (at) at.push(x); else skies.set(x.flew.key, [x]); }
  skies.forEach((xs) => {
    if (xs.length < 2) return;
    const fs = xs.map((x) => x.flew!), n = xs.length, hits = fs.filter((f) => f.hit), sky = !fs[0].what, att = fs[0].att;
    // (The row that stays: the last fight for a sky, since it says who holds it; of the raids, the last that hit.)
    const last = sky || !hits.length ? xs[n - 1] : [...xs].reverse().find((x) => x.flew!.hit)!;
    const row = last.row, sum = (of: (f: (typeof fs)[number]) => number): number => fs.reduce((t, f) => t + of(f), 0);
    const ours = sum((f) => f.ours), theirs = sum((f) => f.theirs), sunkAll = sum((f) => f.sunk), many = count(n).toLowerCase();
    if (sky) {
      const won = fs.filter((f) => f.good).length, whose = last.flew!.good ? 'Your' : 'Their';
      row.line = won === n || won === 0 ? `${whose} fighters won ${n === 2 ? 'both' : `all ${many}`} fights and hold the sky there.`
        : last.flew!.good ? 'Lost at first and won back in the month: your fighters hold the sky there.' : 'Won at first and lost again in the month: their fighters hold the sky there.';
    } else {
      const what = hits.length ? `${last.flew!.what}${hits.every((f) => f.report.mission === 'night') ? ' by night' : ''}` : '', off = n - hits.length;
      row.line = !hits.length ? `${count(n)} raids were beaten off.` : !off ? (att ? `${count(n)} raids ${what}.` : `Their bombers ${what} in ${many} raids.`)
        : `${count(hits.length)} of ${att ? '' : 'their '}${many} raids ${what}; ${off === 1 ? 'the other was' : `the other ${count(off).toLowerCase()} were`} beaten off.`;
      const down = sum((f) => (f.hit ? f.down : 0)), sent = sum((f) => (f.hit ? f.bmr : 0));
      if (att && hits.length && sent > 0 && down / sent > AIRWAR.ai.raids.loss) row.line += ` The price was high: ${num(down)} bombers did not come back.`;
      if (hits.length === n) row.head = row.head.replace(/ bombed$/, ` bombed ${n === 2 ? 'twice' : `${many} times`}`);
    }
    // (It keeps the date of the fight it opens the report of; and the sky closed all his month is said of several raids as of one.)
    if (!sky) raidDated(row, last.flew!.report);
    // The figures added up, by the rule each row's own figure goes by.
    const fighters = fs.every((f) => f.report.att.every((u) => !u.lostFtr));
    const kinds = row.figures[0] && sunkAll ? (last.flew!.sunk === sunkAll ? row.figures[0].label : `ships ${att ? 'sunk' : 'lost'}`) : '';
    row.figures = sunkAll ? [{ n: String(sunkAll), label: kinds }]
      : (att && !sky) || (sky && ours) ? (ours ? [{ n: num(ours), label: !sky && fighters ? (ours === 1 ? 'bomber lost' : 'bombers lost') : 'aircraft lost' }] : theirs ? [{ n: num(theirs), label: 'shot down' }] : [])
      : theirs ? [{ n: num(theirs), label: 'shot down' }] : ours ? [{ n: num(ours), label: ours === 1 ? 'fighter lost' : 'fighters lost' }] : [];
    row.facts = [{ n: num(sum((f) => f.flown)), label: att ? 'aircraft flew' : 'aircraft came' }, { n: num(ours), label: 'lost' }, { n: num(theirs), label: 'of theirs shot down' }];
    // What the one row weighs, as a town's does: all of them once, and where it stands LOST the ones that went against him twice.
    const men = xs.reduce((t, x) => t + x.weight, 0), badMen = xs.reduce((t, x) => t + (x.row.tone === 'bad' ? x.weight : 0), 0);
    last.weight = row.tone === 'bad' ? (men + badMen) / 2 : men;
    last.great = xs.some((x) => x.great);
    for (const x of xs) if (x !== last) ranked.splice(ranked.indexOf(x), 1);
  });
  const shelled = new Set<number>(), shelledBy = new Map<string, { x: Ranked; times: number; lost: number }>();
  for (const r of shores) {
    shelled.add(r.region);
    const att = mine(r.nat), def = !att && (mine(r.defNat) || g.regions[r.region]?.ctrl === me);
    if (!att && !def) continue;
    const lost = shipCount(r.sunk);
    if (att) shipsLost += lost; else sunk += lost;
    const row = blank();
    row.cls = 4; row.arm = 'sea';
    row.sign = 'hull'; row.picture = 'harbour';
    label(row, r.place, theAt(r.place));
    row.region = r.region;
    row.report = { type: 'shore', id: r.id };
    row.ours = me; row.theirs = att ? r.defNat || null : r.nat;
    row.tag = 'HIT'; row.tone = att ? 'good' : 'bad';
    const target = r.what === 'troops' ? 'the troops ashore' : r.what === 'city' ? 'the city' : 'the defences of the town';
    const did = `${cap(the(r.fleet))} shelled ${target}`;
    row.line = `${did}.`;
    row.figures = lost ? [{ n: String(lost), label: `${classWord(r.sunk)} ${att ? 'lost' : 'sunk'}` }]
      : r.what === 'troops' ? [{ n: String(r.divs), label: r.divs === 1 ? 'division hit' : 'divisions hit' }]
      : r.what === 'city' ? [{ n: `${Math.round(r.output * 100)}%`, label: 'output stopped' }]
      : [{ n: `${Math.round(r.works ?? 0)}%`, label: 'of its works' }];
    row.kind = 'SHELLED FROM THE SEA';
    row.head = `${theAt(r.place)} ${be(r.place)} shelled from the sea`;
    row.follows = r.result;
    row.facts = [{ n: String(shipCount(r.ships)), label: 'ships stood in' }, ...row.figures];
    Object.assign(row, dated(r.turn));
    const x: Ranked = { row, sub: 0, weight: SHELLED_MEN + shipsWeight(r.sunk), great: greatShips(r.sunk) };
    // (The same fleet at the same place twice in a month is one row: "The Battle Fleet shelled the troops ashore." stood on
    // two rows of one card. The newcomer's playtest, 26 December 2026. The day that cost ships keeps its figures.)
    const key = `${r.region}|${r.nat}|${did}`, had = shelledBy.get(key);
    if (!had) { shelledBy.set(key, { x, times: 1, lost }); ranked.push(x); continue; }
    if (lost > had.lost) { Object.assign(had.x.row, row); had.lost = lost; }
    had.x.weight = Math.max(had.x.weight, x.weight);
    had.x.great ||= x.great;
    had.times++;
    had.x.row.line = `${did} ${had.times === 2 ? 'twice' : `${count(had.times).toLowerCase()} times`}.`;
  }

  // News of fighting that no battle report tells: bridges blown, a landing, a ship torpedoed, an army cut off.
  // (His ring that closes on the enemy is his news too: an enemy army cut off on ground that touches his own.)
  const hisRing = (h: Headline): boolean => h.region !== undefined && foe(h.lost) && /^The ring closes at /.test(h.text) && (g.regions[h.region]?.nb ?? []).some((n) => g.regions[n]?.ctrl === me);
  const involves = (h: Headline): boolean => mine(h.nat) || mine(h.won) || mine(h.lost) || (h.region !== undefined && (g.regions[h.region]?.ctrl === me || mark.before[h.region] === me)) || hisRing(h);
  // A siege of his side's town raised with no battle (its besiegers gone, or guns left alone falling back): one row,
  // HELD against the besieger, whose line is the head alone (ruling 211(f); the UI director's words of 17 November).
  const RAISED = /^The siege of .+? is raised\b|\. The siege is raised\.$/;
  // (The words game.ts gives a probe the player ordered.)
  const PROBE = / probes the line at /;
  const raisedNews = (h: Headline): boolean => h.arm === 'land' && h.region !== undefined && side(g.regions[h.region]?.ctrl) && RAISED.test(h.text);
  const raisedBy = new Map<number, string>();
  for (const h of hs) if (raisedNews(h) && foe(h.lost) && !raisedBy.has(h.region!)) raisedBy.set(h.region!, h.lost!);
  const raisedAt = new Set<number>();
  for (const h of hs) {
    if (!h.arm || h.warn || (h.kind !== 'battle' && h.kind !== 'event')) continue;
    if (!involves(h) || freedBand(h)) continue;
    const raised = raisedNews(h);
    if (raised && raisedAt.has(h.region!)) { used.add(h); continue; }
    // One story, one row: the battle report tells it better.
    const told = h.arm === 'land' ? h.region !== undefined && fought.has(h.region)
      : h.arm === 'air' ? (h.region !== undefined ? airAt.has(h.region) || shelled.has(h.region) : airAtSea.includes(h.nat ?? '') || airs.some((r) => r.zone >= 0))
      // (At sea only the fleet action's own line: a submarine sunk by escorts the same month is another story.)
      : (h.region !== undefined && shelled.has(h.region)) || (h.won !== undefined && h.lost !== undefined && /\bdefeats?\b/.test(h.text) && seaPairs.some(([a, b]) => (a === h.won && b === h.lost) || (a === h.lost && b === h.won)));
    if (told) { used.add(h); continue; }
    // One row a town (find 2e): of the news that tells how a province changed hands, one line stands for it, the one
    // that says how it ended ("Petsamo opens its gates" and not also "troops close round Petsamo").
    const story = h.arm === 'land' && h.region !== undefined ? newsOf.get(h.region) : undefined;
    const own = !!story && story.h === h;
    if (story && !own && story.all.indexOf(h) >= 0) { used.add(h); continue; }
    // (J5: and the news of its bridges and its railway is in that row, or in the row of a province nobody fought him for.)
    if (h.arm === 'land' && h.region !== undefined && (besideOf.get(h.region)?.indexOf(h) ?? -1) >= 0) { used.add(h); continue; }
    const good = side(h.won) || (h.won === undefined && foe(h.lost)), bad = !good && (side(h.lost) || (h.lost === undefined && foe(h.won)));
    const bridges = /\bbridges?\b/.test(h.text);
    // His side's fleet that would not fight and made for port (navy.ts, fleetattack.ts) lost no ship and no battle: the
    // row says so with no stamp and in no colour. (The campaign playtest, 24 December 2026: it was stamped LOST, in red.)
    const slipped = bad && h.arm === 'sea' && / declines? battle /.test(h.text);
    // Corps hit on their way over the sea came through, and the harbour they went to is no less his. (The newcomer's night of
    // 26 December 2026, America: "San Francisco LOST", in red, over 1,504 men lost on the crossing there.)
    const crossed = h.arm === 'sea' && h.region !== undefined && CROSSED.test(h.text);
    const row = blank();
    row.cls = h.arm === 'land' ? 3 : 4; row.arm = h.arm;
    row.week = h.week;
    Object.assign(row, dated(h.turn));
    if (h.region !== undefined) row.region = h.region;
    // (News from the sea names its sea, as the sea words say it: "in the North Sea", "off the Azores", "in Hudson Bay".
    // The row's place takes the sea's map name, and the line is the shorter for it. Anything else "in the X" as before.)
    const seaAt = h.region === undefined ? seaSaid(h.text, g.seas.map((z) => z.name)) : null;
    const where = h.region === undefined && !seaAt ? / in (the [A-Z][A-Za-z' -]*?)(?= and |[.,:]|$)/.exec(h.text) : null;
    row.place = h.region !== undefined ? g.regions[h.region].name : seaAt ? g.seas[seaAt.i].name : where ? cap(where[1].replace(/^the /, '')) : h.arm === 'sea' ? 'At sea' : 'In the air';
    // (A province, or a place the news names "in the X": with the switch on it keeps the news's article, "The Ardennes".
    // A sea, "At sea" and "In the air" are as they were.)
    if (crossed) row.place = 'At sea';
    const bare = row.place, land = !crossed && (h.region !== undefined || (!seaAt && !!where));
    if (land) label(row, bare, theAt(bare));
    // (A sea has a place on the chart: the row's pin goes there.)
    const zone = seaAt ? seaAt.i : where ? g.seas.findIndex((z) => z.name.replace(/^the /i, '') === where[1].replace(/^the /i, '')) : -1;
    if (zone >= 0) row.sea = zone;
    row.sign = h.arm === 'land' ? (bridges ? 'eng' : /airborne/.test(h.text) ? 'para' : 'inf') : h.arm === 'sea' ? (/submarine|torpedo|convoy|shipping/i.test(h.text) ? 'ss' : 'hull') : 'bmr';
    row.picture = h.arm === 'land' ? (bridges || /\b(town|city|garrison|siege)\b/.test(h.text) ? 'town' : 'troops') : h.arm === 'sea' ? 'fleet' : / is disbanded\.$/.test(h.text) ? 'airfield' : h.region !== undefined ? 'factories' : 'fleet';
    const sinking = h.arm !== 'land' && /\b(sinks?|sunk|torpedoes|scuttled)\b/.test(h.text);
    // Bridges blown in his path block him; blown by his own men they are his doing.
    const blocked = bridges && /\bblow\b/.test(h.text) && !mine(h.nat);
    row.tag = blocked ? 'BLOCKED' : crossed && bad ? 'HIT' : sinking && (good || bad) ? 'SUNK' : good ? 'WON' : bad && !slipped ? 'LOST' : '';
    row.tone = blocked ? 'warn' : good ? 'good' : bad && !slipped ? 'bad' : 'plain';
    // (The Pacific playtest's America war: "Australian troops land at Palawan from the sea", "United States against Australia". A friend is not the other side.)
    const other = [h.won, h.lost, h.nat].find((x) => x !== undefined && !side(x) && !!g.nations[x]);
    row.ours = me; row.theirs = other ?? null;
    // (An ally's corps says whose it is: "British XI Armoured Corps loses 1,484 men ...".)
    const text = crossed && h.nat && !mine(h.nat) ? `${g.nations[h.nat]?.adj ?? ''} ${/^[A-Z][a-z-]+ corps lose /.test(h.text) ? h.text[0].toLowerCase() + h.text.slice(1) : h.text}`.trim() : h.text;
    const said = first(seaAt ? text.replace(seaAt.said, '') : where ? text.replace(where[0], '') : text);
    const river = bridges ? /bridges over (the [A-Z][A-Za-z' -]*?)(?= at | between | as | before |[.,]|$)/.exec(h.text) : null;
    const ships = sinking ? CLASS_WORD.exec(h.text) : null;
    // A heavy ship torpedoed out of its fleet: one ship, named by its class.
    const torpedoed = sinking && !ships ? /\btorpedoes and sinks an? (battleship|carrier|cruiser|destroyer|submarine) of (the [^:.]+?) (?:in|off) [^:.]+:/.exec(h.text) : null;
    // A row says it in one short sentence; the whole line of news is in the newsreel.
    // (The Pacific playtest of 24 December 2026, J5: "Yenki LOST: The bridges over the Tumen were taken intact." is a loss
    // told in the taker's words, on a client's ground too: it says who took them.)
    row.line = river ? (/\bseize\b/.test(h.text) ? (bad ? `${g.nations[h.nat ?? '']?.adj ?? 'Enemy'} troops took the bridges over ${river[1]} intact.` : `The bridges over ${river[1]} were taken intact.`) : /\bblow\b/.test(h.text) ? `The bridges over ${river[1]} are blown.` : `${said}.`) : `${said}.`;
    row.kind = h.arm === 'land' ? 'ON LAND' : h.arm === 'sea' ? 'AT SEA' : 'IN THE AIR';
    row.head = ships ? `${cap(count(Number(ships[1])).toLowerCase())} ${ships[2]} ${ships[3]} sunk` : headOf(said, 64);
    if (ships) row.figures = [{ n: ships[1], label: `${ships[3]} ${good ? 'sunk' : 'lost'}` }];
    const boats = !!torpedoed && mine(h.won); // (his own submarines' work, navy.ts torpedoes)
    if (torpedoed) { row.line = `${boats ? 'Your submarines torpedoed' : 'Torpedoed:'} a ${torpedoed[1]} of ${torpedoed[2]}.`; row.head = boats ? `Your submarines sink a ${torpedoed[1]}` : `A ${torpedoed[1]} is torpedoed and sunk`; row.figures = [{ n: '1', label: `${torpedoed[1]} ${good ? 'sunk' : 'lost'}` }]; }
    // An army cut off: the row carries the men as its figure.
    const ring = /^The ring closes at [^:]+: (.+?), ([\d,]+) men, (?:is|are) cut off/.exec(h.text);
    if (ring) {
      const force = /^(\S+) .*?\b(corps|army|armies|divisions?)$/i.exec(ring[1]);
      const who = force ? `${force[1]} ${force[2]}` : ring[1];
      row.line = `The ring closes: ${who} ${/^(1|one|a|an) /i.test(who) ? 'is' : 'are'} cut off.`;
      row.figures = [{ n: ring[2], label: 'men cut off' }];
      // (As the lead story it is told whole: where, who, and how many.)
      // (City defences, the switch on: "in" with the article for a province, "at" for a place named for its town, by the
      // game's one helper inOrAt, as the navy's shelling line: "The ring closes in the Ardennes", "The ring closes at
      // Stalingrad". The UI director, 27 Nov 2026 05:53Z. Off, as shipped.)
      row.head = named && h.region !== undefined ? `The ring closes ${inOrAt(g.regions[h.region])}` : `The ring closes at ${land ? theIn(bare) : row.place}`;
      row.follows = `${cap(ring[1])} ${/^(1|one|a|an) /i.test(ring[1]) ? 'is' : 'are'} cut off from all supply.`;
      row.facts = row.figures;
      // (The newcomer's night of 26 December 2026: America landed in Gascony with nobody there, as her staff advised, and the card led
      // with "The ring closes in Gascony". Nobody had closed one: the shore has no harbour, and Bordeaux next door has.)
      const r = h.region !== undefined ? g.regions[h.region] : undefined, came = r ? landings.get(r.id) : undefined;
      if (r && mine(h.lost) && !r.port && came?.ashore && mine(came.nat)) {
        const docks = r.nb.map((j) => g.regions[j]).filter((x) => x.port && atWar(g, me, x.ctrl)).slice(0, 3).map((x) => x.name), one = /^(1|one|a|an) /i.test(ring[1]);
        const till = turnToDate(g.turn + monthsUnfed(Math.min(1, ...r.units.filter((c) => mine(c.nat) && !c.dead && !c.supplied && c.kind !== 'fort').map((c) => c.org))) - 1).label.split(' ')[0];
        row.tag = 'ASHORE'; row.tone = 'warn';
        row.line = `${cap(who)} ${one ? 'stands' : 'stand'} ashore with no harbour: no supplies come in.`;
        row.figures = row.facts = [{ n: ring[2], label: 'men ashore' }];
        row.head = `Ashore ${named ? inOrAt(r) : `at ${row.place}`}, with no harbour`;
        row.follows = `What the men carry lasts until about the end of ${till}.${docks.length ? ` ${docks.length > 1 ? `${docks.slice(0, -1).join(', ')} or ${docks[docks.length - 1]}` : docks[0]} beside them has the harbour they need.` : ''}`;
      }
    }
    // (And in its sentence, what came before: the siege it ended, the landing that began it, the siege a landing laid.)
    // (The Pacific playtest, J45: one unopposed landing at Davao was four rows, the last step first. The rules write its
    // lines from the inside out, the gates before the landing, so the steps are put in the order they were taken.)
    if (own && story!.kinds.length > 1) {
      const step = (k: number): boolean => story!.kinds.indexOf(k) >= 0;
      if (step(NEWS_LANDING) || step(NEWS_AIRBORNE)) {
        const who = story!.all.find((x, k) => story!.kinds[k] === NEWS_LANDING || story!.kinds[k] === NEWS_AIRBORNE)!, adj = who.nat && g.nations[who.nat] ? g.nations[who.nat].adj : 'Enemy';
        const came = step(NEWS_LANDING) ? 'landed from the sea' : 'came down from the air', ring = step(NEWS_SIEGE_LAID) ? ' and closed round the town' : '';
        const fell = story!.kind === 0 ? 'was starved out' : step(NEWS_GATES) ? 'opened its gates without a fight' : '';
        row.line = `${mine(who.nat) ? 'Your' : adj} troops ${came}${ring}${fell ? (ring ? `, which ${fell}` : `, and the town ${fell}`) : ring ? '' : ' and took it'}.`;
        if (good || bad) row.head = good ? `${row.place} ${be(bare)} taken ${step(NEWS_LANDING) ? 'from the sea' : 'from the air'}` : `${row.place} ${be(bare)} lost to a landing ${step(NEWS_LANDING) ? 'from the sea' : 'from the air'}`;
      }
      else if (story!.kind === NEWS_GATES && step(NEWS_SIEGE_LAID)) row.line = `Besieged this month, ${row.line}`;
    }
    // (And what the news of its bridges and its railway adds, and what the place was worth to him.)
    if (own && movedOf(h.region!)) {
      const more = besideWords(h.region!), worth = worthOf(g.regions[h.region!], movedOf(h.region!) < 0);
      if (more) row.line = `${row.line} ${more}`;
      if (worth) row.follows = `${row.line} ${worth}`;
    }
    if (raised && !fought.has(h.region!)) {
      raisedAt.add(h.region!);
      const town = townName(g.regions[h.region!]), by = raisedBy.get(h.region!);
      Object.assign(row, { tag: 'HELD', tone: 'good', picture: 'town', line: `The siege of ${town} is raised.`, head: `The siege of ${theIn(town)} is raised`, theirs: by ?? null });
      if (by) row.join = { word: 'against', name: theName(g.nations[by]) };
    }
    // A siege laid on a town of his side's with no battle in the field (the Playtester's 84.2.6 find): BESIEGED by
    // the besieger, amber, as the battle's own row says it ("Cleveland BESIEGED by Canada. Canadian troops close round
    // the town."), never a nameless LOST while the town holds.
    const laid = h.arm === 'land' && h.region !== undefined && / troops close round [^:]+: .+ is under siege\b/.test(h.text);
    if (laid && bad && h.won && g.nations[h.won]) {
      Object.assign(row, { tag: 'BESIEGED', tone: 'warn', picture: 'town', line: `${g.nations[h.won].adj} troops close round the town.`, head: `${row.place} ${be(bare)} besieged`, theirs: h.won });
    }
    // (The enemy's main effort at its end, staff.ts effortOver: "Tula LOST: Germany's spring offensive towards Tula is over."
    // stood on the Soviet card of August 1942, where Tula had fallen in May and nothing was lost. What it came to is the news.)
    const effort = h.arm === 'land' ? /^(.+ offensive towards .+?) is over\. (?:It took (.+?),|The line held)/.exec(h.text) : null;
    if (effort) {
      const line = `${effort[1]} is over: ${effort[2] ? `it took ${effort[2]}` : 'the line held'}`;
      Object.assign(row, { tag: effort[2] ? 'OVER' : 'HELD', tone: effort[2] ? 'plain' : 'good', line: `${line}.`, head: brief(line, 64) });
    }
    // (A row on land that names the other side says it by name, with the tag's own word.)
    if (h.arm === 'land' && !row.join && row.theirs && g.nations[row.theirs] && (row.tag === 'WON' || row.tag === 'LOST' || row.tag === 'BESIEGED')) {
      row.join = { word: row.tag === 'BESIEGED' ? 'by' : 'against', name: theName(g.nations[row.theirs]) };
    }
    const escorts = /^The escorts of (?:the )?(.+?) sinks? /.exec(h.text);
    if (escorts && ships) row.line = `Sunk by escorts of ${the(escorts[1])}.`;
    const arms = /^Cut off and out of supply, (.+?) lays? down (?:its|their) arms(?: at ([^:.]+))?(?:: (?:.+?, )?([\d,]+) men)?\./.exec(h.text);
    if (arms) { row.line = `${cap(arms[1])} ${/^\d+ of your corps$/.test(arms[1]) ? 'lay down their' : 'lays down its'} arms${arms[2] ? ` at ${arms[2]}` : ''}.`; if (arms[3]) row.figures = [{ n: arms[3], label: side(h.lost) || mine(h.nat) ? 'men lost' : 'prisoners' }]; }
    used.add(h);
    // What it weighs: the men of a ring or of an army that lays down its arms; the ships a line of news names.
    const menNamed = Number((ring?.[2] ?? arms?.[3] ?? '0').replace(/,/g, ''));
    const sunkWord = ships?.[3] ?? torpedoed?.[1] ?? '', sunkCount = ships ? Number(ships[1]) : torpedoed ? 1 : 0;
    // (The score at sea counts what the rows say: a ship a line of news names is in it too.)
    if (good) sunk += sunkCount; else if (bad) shipsLost += sunkCount;
    // (What the month came to, OUTCOME_MEN: the row that tells a province's change of hands weighs it, and a landing
    // that still stands ashore; and it stands among the fights, by its weight, not after the counts.)
    const moved = own ? outcomeMen(h.region!) : 0;
    const weight = (h.arm === 'land' ? menNamed || (bad ? 0 : NEWS_MEN) : sunkCount ? sunkCount * shipMen(wordClass(sunkWord)) : NEWS_MEN) + moved;
    ranked.push({ row, sub: h.arm === 'land' ? (menNamed || bad || moved ? GROUND_FIGHTING : GROUND_NEWS) : 0, weight, alone: sunkCount > 0, great: /^(battleship|carrier)/.test(sunkWord), ...(sunkCount && (good || bad) ? { sank: { key: `${row.place}|${wordClass(sunkWord)}|${good}`, n: sunkCount, one: NAVY.classes[wordClass(sunkWord)].one, good } } : {}), ...(ring && bad && menNamed >= CORPS_MEN ? { ring: true } : {}), ...(h.arm === 'land' && PROBE.test(h.text) ? { probe: true } : {}),
      ...(moved ? { moved } : {}), ...(raised && raisedAt.has(h.region!) && raisedBy.get(h.region!) ? { lifted: raisedBy.get(h.region!) } : {}) });
  }

  // (And one row a sea for ships of one class: "Black Sea SUNK: Romanian aircraft sink 1 Soviet submarine." and "Black Sea
  // SUNK: German aircraft sink 1 Soviet submarine." are one row with both lines in it, and the ships added.)
  const seasSank = new Map<string, Ranked[]>();
  for (const x of ranked) if (x.sank) { const at = seasSank.get(x.sank.key); if (at) at.push(x); else seasSank.set(x.sank.key, [x]); }
  seasSank.forEach((xs) => {
    if (xs.length < 2) return;
    const keep = xs.reduce((a, b) => (b.weight > a.weight ? b : a)), n = xs.reduce((t, x) => t + x.sank!.n, 0), many = NAVY.classes[wordClass(keep.sank!.one)].many;
    const lines = [...new Set(xs.map((x) => x.row.line))];
    keep.row.line = `${lines.slice(0, 2).join(' ')}${lines.length > 2 ? ` ${count(lines.length - 2)} more ${lines.length === 3 ? 'sinking' : 'sinkings'} there.` : ''}`;
    keep.row.figures = [{ n: String(n), label: `${many} ${keep.sank!.good ? 'sunk' : 'lost'}` }];
    keep.row.head = `${count(n)} ${many} ${keep.sank!.good ? 'sunk' : 'lost'}`;
    keep.weight = xs.reduce((t, x) => t + x.weight, 0);
    for (const x of xs) if (x !== keep) ranked.splice(ranked.indexOf(x), 1);
  });

  // ---- 5. Goals and honours ---------------------------------------------------------------------------------
  // (The campaign playtest of 24 December 2026: six honours rows of nineteen on one card, June 1940. Three have a row
  // each, in the order they were earned; from five the rest are one row that counts them, and the Newsreel has them all.
  // A fourth keeps its own row: a row that counted one would save none.)
  const honours = hs.filter((h) => h.kind === 'honour' && mine(h.nat));
  const folded = honours.length > HONOUR_ROWS + 1 ? honours.slice(HONOUR_ROWS) : [];
  for (const h of hs) {
    if (h.kind !== 'goal' && !(h.kind === 'honour' && mine(h.nat))) continue;
    if (folded.indexOf(h) >= 0) { used.add(h); continue; }
    const row = blank();
    row.cls = 5;
    row.sign = 'star';
    row.week = h.week;
    Object.assign(row, dated(h.turn));
    row.place = h.kind === 'goal' ? 'Campaign goal' : 'Honour';
    row.tone = 'good';
    row.ours = me;
    row.line = `${first(h.text)}.`;
    row.kind = h.kind === 'goal' ? 'CAMPAIGN GOAL' : 'HONOUR';
    row.head = first(h.text);
    if (h.region !== undefined) row.region = h.region;
    used.add(h);
    // (A campaign lost is no good news: "The United States' long campaign is lost" stood in the colour of a win.)
    const end = h.kind === 'goal' && mine(h.nat) ? CAMPAIGN_DECIDED.exec(h.text) : null, world = h.kind === 'goal' && mine(h.nat) && g.flags['dom:won'] === h.turn && !end && h.text.indexOf(AIM_NEWS) < 0;
    if (end?.[2] === 'lost') row.tone = 'bad';
    ranked.push({ row, sub: h.kind === 'goal' ? 0 : 1, weight: 0, ...(end ? { decided: { key: end[1] as GoalKey, won: end[2] === 'won', title: end[3], text: h.text } } : world ? { decided: { key: null, won: true, title: '', text: h.text } } : {}) });
  }
  if (folded.length) {
    const row = blank();
    row.cls = 5; row.sign = 'star'; row.place = 'Honours'; row.tone = 'good'; row.ours = me; row.kind = 'HONOUR';
    row.week = folded[0].week;
    Object.assign(row, dated(folded[0].turn));
    row.head = `${count(folded.length)} more honours were earned this month`;
    row.line = `${row.head}: they are in the Newsreel.`;
    ranked.push({ row, sub: 2, weight: 0 });
  }

  // ---- 1 and 2. The red bands -------------------------------------------------------------------------------
  const majors = new Set(majorsOf(g));
  const banded: { band: CardBand; rank: number; h: Headline; onHim?: boolean; good?: boolean; place?: string }[] = [];
  /** Whether a line names a country, by its name or by another the news gives it; and the countries a line names, in its order. */
  const nameAt = (id: string, text: string): number => {
    const n = g.nations[id];
    if (!n) return -1;
    const a = text.search(new RegExp(`\\b${n.name.replace(/[.*+?^${}()|[\]\\]/g, '\\$&')}\\b`)), b = ALSO_CALLED[id] ? text.search(ALSO_CALLED[id]) : -1;
    return a < 0 ? b : b < 0 ? a : Math.min(a, b);
  };
  const namedIn = (text: string): string[] => Object.keys(g.nations).map((id) => ({ id, at: nameAt(id, text) })).filter((x) => x.at >= 0).sort((a, b) => a.at - b.at).map((x) => x.id);
  /**
   * A country of his side's that goes to war with an enemy of his, or joins his alliance: good news. (The campaign
   * playtest, 24 December 2026: "Hungary joins the Axis." stood on Germany's card as a red WAR row.) An ally that makes
   * war on somebody he is at peace with is not, nor is any war made on his side, nor a line that says he goes to war himself.
   */
  const beside = (h: Headline): boolean => {
    if (h.kind !== 'war' || !h.nat || mine(h.nat) || !side(h.nat)) return false;
    const on = /^(.*?)\bwar (?:on|with) (.+)$/.exec(first(h.text));
    return on ? nameAt(me, on[1]) < 0 && namedIn(on[2]).some(foe) : /\bjoins the (?:Axis|Allies|League)\b/.test(h.text);
  };
  // A great power entering the war: at peace when the month opened and at war now. The first line of news that
  // names it is its band. (One already at war that declares another is war and peace like anyone's: his band only
  // where it touches his own war.)
  const entered = new Set([...majors].filter((m) => !!g.nations[m]?.alive && g.nations[m].atWar.length > 0 && !mark.warring.includes(m)));
  // (Release 2, exile.ts: his own country lost while he fights on from the colonies. Nothing the month brought is
  // nearer to him, so it takes the first band, before a great power that enters the war.)
  const away = inExile(g, me);
  hs.forEach((h) => {
    const warn = !!h.warn && mine(h.nat);
    const enters = h.kind === 'war' ? [...entered].filter((m) => m === h.nat || nameAt(m, h.text) >= 0) : [];
    for (const m of enters) entered.delete(m);
    const great = enters.length > 0 || (h.kind === 'fall' && !!h.nat && majors.has(h.nat));
    // (A fall is FALLEN whatever else the month did to the country, under the flag of whoever took it; FREED is the
    // liberation's own line.)
    const lib = warn ? undefined : freedBand(h);
    const p = h.kind === 'fall' ? fellOf(h) : lib;
    const touches = !!lib || ((h.kind === 'war' || h.kind === 'fall') && (mine(h.nat) || side(h.nat) || foe(h.nat) || (!!p && (side(p.by) || foe(p.by)))));
    // (News with a title of its own that is no war and no fall is a band where it names his country or is news of
    // a country in his war: the brass band, below the red ones.)
    // ("Taken off by sea" stood on the cards of a Dutch war twenty times, 25 December 2026: the ships of one country go on
    // fetching its troops month after month. Told of another country once, it is no news again for half a year; his own always is.)
    if (h.head === EVACUATED && !mine(h.nat) && g.headlines.some((x) => x.head === EVACUATED && x.nat === h.nat && x.turn < h.turn && x.turn >= h.turn - 6)) return;
    // (Read month by month, 25 December 2026: "The German dummy army at Kaluga is seen through" headed the card in eight of a
    // Soviet war's twelve months, and in six and seven of a German and a Japanese war's fourteen. The first in half a year
    // is a band; the next ones are a line at home, below.)
    if (h.kind === 'info' && SHAM_SEEN.test(h.head ?? '') && g.headlines.slice(0, g.headlines.indexOf(h)).some((x) => SHAM_SEEN.test(x.head ?? '') && x.turn >= h.turn - 6)) return;
    const news = !warn && !lib && !!h.head && h.kind !== 'war' && h.kind !== 'fall' && (mine(h.nat) || side(h.nat) || foe(h.nat) || nameAt(me, h.text) >= 0);
    if (!warn && !great && !touches && !news) return;
    const word: CardBand['word'] = warn ? 'WARNING' : news ? 'NEWS' : h.kind === 'war' ? 'WAR' : lib ? 'FREED' : 'FALLEN';
    // For him the news is the declaration on him: where a line of news says more than one thing, the sentence
    // that names war on his country is the headline, under the flags of those who declare it.
    const said = h.kind === 'war' && !warn ? (h.text.match(/[^.!?]+/g) ?? []).map((s) => s.trim()).find((s) => { const at = s.search(/\bwar on\b/); return at >= 0 && nameAt(me, s.slice(at)) >= 0; }) : undefined;
    const declarers = said ? namedIn(said.slice(0, said.search(/\bdeclares? war\b|\bwar on\b/))).filter((x) => x !== me) : [];
    // (The flags are those of the headline: who did it, and a great power the headline names as entering the war.)
    // (News with a title of its own is headed by it: "Britain stands by Canada", ruling 211(b).)
    const head = h.head ?? said ?? first(h.text);
    // (A warning flies the flag of the country its news is about, Italy's for "Rome wavers": the art director's rule.)
    const nats = warn ? [h.about && g.nations[h.about] ? h.about : me] : declarers.length ? declarers.slice(0, 2) : [...new Set([h.nat, ...enters.filter((m) => nameAt(m, head) >= 0), p?.by])].filter((x): x is string => !!x && !!g.nations[x] && x !== 'none').slice(0, 2);
    banded.push({ band: { word, title: warn ? h.warn : undefined, nats, head, text: h.text, week: h.week, when: '', ...dated(h.turn), region: h.region, ...(lib && (mine(h.nat) || side(lib.by)) ? { good: true } : {}) }, rank: away && h.kind === 'fall' && mine(h.nat) ? -1 : great ? 0 : warn ? 1 : news ? 3 : 2, h, onHim: !!said, good: (!!lib && (mine(h.nat) || side(lib.by))) || beside(h) });
    used.add(h);
  });
  // A seat's stake speaks for itself (rulings 121(c) and 123(a)). Its band is made from the stake as it stands when
  // he reads the card, never from a month's news: so the card that opens a campaign carries it before any month's
  // events have run, and a place lost since the news was written is on the band. Its small line names the next
  // moment the test is made ('as September opens' on the card read as August opens), not the date of the news.
  const stake = stakeWarning(g, me);
  if (stake) {
    for (const b of banded.filter((x) => x.band.word === 'WARNING' && (x.band.title === 'Rome wavers' || x.band.title === ROME_HOLDS))) banded.splice(banded.indexOf(b), 1);
    const h: Headline = { turn: g.turn, week: 1, text: stake.text, kind: 'event', nat: stake.nat, region: stake.region, warn: stake.title, about: stake.about };
    banded.push({ band: { word: 'WARNING', title: stake.title, nats: [g.nations[stake.about] ? stake.about : me], head: first(stake.text), text: stake.text, week: 1, when: '', month: stake.tested, region: stake.region }, rank: 1, h });
  }
  // The country in danger (rulings 117(d) and 133(a)): no campaign ends on him without a red band at least a month
  // before. His own country able to give in next month is the first band of the card, whatever else the month
  // brought; the enemy within reach of his capital is a band once, the month it becomes true (the mark keeps whether
  // it was so when his last month opened). Like a stake's band it is made from the position as he reads the card
  // (danger.ts), and its small line says what would stop it. In the last month of a siege it is the lead instead.
  const fall = fallWarning(g, me, !opts.opening && !!mark.reach);
  const due = stakeDue(g, me);
  if (fall && (fall.level !== 'last' || due)) {
    const h: Headline = { turn: g.turn, week: 1, text: fall.text, kind: 'event', nat: fall.nat, region: fall.region, warn: fall.title, about: fall.nat };
    banded.push({ band: { word: 'WARNING', title: fall.title, nats: [fall.nat], head: fall.head, text: fall.text, sub: fall.sub, week: 1, when: '', region: fall.region, note: fall.note, ...(fall.alarm?.help && fall.nat === me ? { alarm: true } : {}) }, rank: fall.level === 'reach' ? 1 : -1, h });
  }
  // One story, one band. A country's fall is told once, by the line that says the country fell (the capital's own
  // fall is the same news); and a country that declares war on several in a month does so in one band.
  for (const nat of new Set(banded.filter((b) => b.h.kind === 'fall' && b.h.nat).map((b) => b.h.nat!))) {
    const same = banded.filter((b) => b.h.kind === 'fall' && b.h.nat === nat);
    const keep = [...same].reverse().find((b) => b.h.region === undefined) ?? same[same.length - 1];
    for (const b of same) if (b !== keep) banded.splice(banded.indexOf(b), 1);
  }
  // A country freed and fallen in the same month is one story too: the later news stands.
  for (const nat of new Set(banded.filter((b) => b.band.word === 'FREED' && b.h.nat).map((b) => b.h.nat!))) {
    const both = banded.filter((b) => (b.band.word === 'FREED' || b.band.word === 'FALLEN') && b.h.nat === nat);
    const keep = both.reduce((a, b) => (hs.indexOf(b.h) > hs.indexOf(a.h) ? b : a));
    for (const b of both) if (b !== keep) banded.splice(banded.indexOf(b), 1);
  }
  // (A peace is written under each country that signs it, with one title: "Peace between Japan and China" stood in both
  // bands of one card. His own country's is the one that stays.)
  for (const b of banded.filter((x) => x.band.word === 'NEWS' && PEACE_HEAD.test(x.band.head))) {
    const same = banded.filter((x) => x.band.word === 'NEWS' && x.band.head === b.band.head), keep = same.find((x) => mine(x.h.nat)) ?? same[0];
    for (const x of same) if (x !== keep) banded.splice(banded.indexOf(x), 1);
  }
  const DECLARES = /^(.+?) declares war on (.+)$/;
  for (const b of [...banded]) {
    const m = b.h.kind === 'war' ? DECLARES.exec(b.band.head) : null;
    if (!m || !banded.includes(b)) continue;
    const more = banded.filter((x) => x !== b && x.h.kind === 'war' && x.h.nat === b.h.nat && DECLARES.exec(x.band.head)?.[1] === m[1]);
    // (Its other declarations of the month belong to the same band, though they would have had none of their own.)
    const echo = hs.filter((h) => !used.has(h) && h.kind === 'war' && h.nat === b.h.nat && DECLARES.exec(first(h.text))?.[1] === m[1]);
    if (!more.length && !echo.length) continue;
    for (const h of echo) used.add(h);
    // (His own country is named first, and the band takes the highest place any of them had.)
    const on = [...new Set([m[2], ...more.map((x) => DECLARES.exec(x.band.head)![2]), ...echo.map((h) => DECLARES.exec(first(h.text))![2])])];
    const own = on.findIndex((x) => x.includes(N.name));
    if (own > 0) on.unshift(...on.splice(own, 1));
    b.band.head = `${m[1]} declares war on ${listIn(on, BAND_ROOM - `${m[1]} declares war on `.length)}`;
    b.rank = Math.min(b.rank, ...more.map((x) => x.rank));
    // (One enemy of his among them is enough: the country has come in beside him.)
    if (more.some((x) => x.good) || echo.some(beside)) b.good = true;
    b.band.text = [...[b, ...more].map((x) => x.band.text), ...echo.map((h) => h.text)].join(' ');
    b.band.nats = [...new Set([...b.band.nats, ...more.flatMap((x) => x.band.nats)])].slice(0, 2);
    for (const x of more) banded.splice(banded.indexOf(x), 1);
  }
  // Several countries that declare war on him in a month do so in one band, under their flags.
  const onHim = banded.filter((b) => b.h.kind === 'war' && !mine(b.h.nat) && DECLARES.exec(b.band.head)?.[2].replace(/^the /, '') === N.name);
  if (onHim.length > 1) {
    const [keep, ...rest] = onHim;
    const at = ` declare war on ${theName(N)}`;
    keep.band.head = `${listIn(onHim.map((b, i) => (i ? midName(DECLARES.exec(b.band.head)![1]) : DECLARES.exec(b.band.head)![1])), BAND_ROOM - at.length)}${at}`;
    keep.band.nats = onHim.map((b) => b.h.nat!).slice(0, 2);
    keep.band.text = onHim.map((b) => b.band.text).join(' ');
    keep.rank = Math.min(...onHim.map((b) => b.rank));
    for (const b of rest) banded.splice(banded.indexOf(b), 1);
  }
  // The League's line names every member that goes to war, his own country where the list has it: he is named first, and
  // the list is shortened to a count, never cut at a comma. (The campaign playtest, 24 December 2026: "The League stands
  // by Denmark: Norway, Estonia, Lithuania, Romania" stopped before "and Greece are at war with Germany too", so the
  // player was at war and the card did not say so.)
  const LEAGUE = /^(The League stands by .+?: )(.+) (?:is|are) at war with (.+) too$/;
  // (The same playtest's other half, game.ts declareWar: his own part in the League's war is news of its own, headed "You
  // are at war with Germany" and giving the reason. Where that band stands, the League's line for the same war gives way
  // to it: the month has two bands, and they must not say one thing twice.)
  const OWN_WAR = /^You are at war with (.+)$/;
  for (const own of banded.filter((x) => mine(x.h.nat) && OWN_WAR.test(x.band.head))) {
    const foe = OWN_WAR.exec(own.band.head)![1];
    for (const b of banded.filter((x) => LEAGUE.exec(x.band.head)?.[3] === foe)) banded.splice(banded.indexOf(b), 1);
  }
  for (const b of banded) {
    const m = LEAGUE.exec(b.band.head);
    if (!m || b.band.head.length <= BAND_ROOM) continue;
    const all = m[2].split(/, | and /), own = all.indexOf(N.name);
    if (own > 0) all.unshift(...all.splice(own, 1));
    const verb = all.length > 1 ? 'are' : 'is';
    const said = (tail: string): string => `${m[1]}${listIn(all, BAND_ROOM - m[1].length - tail.length)}${tail}`;
    const full = said(` ${verb} at war with ${m[3]} too`);
    b.band.head = full.length <= BAND_ROOM ? full : said(` ${verb} at war too`);
  }
  // The dominions follow their mother country into each of her wars in the same month (world.ts worldMonth), and so do
  // the far side's friends of a great power (far.ts, and the Pacific's line, which names several at once): one line for
  // each enemy, as the far declarations below are one. (The newcomer's playtest of 26 December 2026, Italy by hand:
  // "Canada is at war with Thailand, beside the United Kingdom." and the same for South Africa, Nepal, Australia and New
  // Zealand filled five of the card's rows in November 1940, under a sixth that was cut before it named Japan.)
  const FOLLOWS = /^(.+) (?:is|are) at war with (.+), beside (.+)$/;
  const follow = new Map<string, typeof banded>();
  for (const b of banded) {
    const m = b.h.kind === 'war' ? FOLLOWS.exec(b.band.head) : null;
    if (m) follow.set(`${m[2]}|${m[3]}`, [...(follow.get(`${m[2]}|${m[3]}`) ?? []), b]);
  }
  follow.forEach((bs) => {
    const [keep, ...rest] = bs, [, , enemy, lead] = FOLLOWS.exec(keep.band.head)!;
    const who = [...new Set(bs.flatMap((b) => FOLLOWS.exec(b.band.head)![1].split(/, | and /)))].map((x, i) => (i ? midName(x) : x));
    if (who.length < 2) return;
    const tail = ` are at war with ${enemy}, beside ${lead}`;
    keep.band.head = `${listIn(who, BAND_ROOM - tail.length)}${tail}`;
    keep.band.text = `${listOf(who)}${tail}.`;
    keep.rank = Math.min(...bs.map((b) => b.rank));
    keep.place = `${who.length} countries`;
    for (const b of rest) banded.splice(banded.indexOf(b), 1);
  });
  for (const b of banded) {
    b.band.head = brief(b.band.head, BAND_ROOM);
    // A declaration or a fall has a place to show too: the capital of the first country it names that is not his
    // own; and of an invasion, the country invaded.
    if (b.band.region !== undefined || b.band.word === 'WARNING') continue;
    const struck = /\b(?:invades?|attacks?) /.exec(b.band.head);
    const who = [...(struck ? namedIn(b.band.head.slice(struck.index)) : []), ...namedIn(b.band.head), ...b.band.nats].find((x) => x !== me && !!g.nations[x]);
    const seat = who ? g.nations[who].capital : -1;
    if (g.regions[seat]) b.band.region = seat;
  }
  // The warning of the months after a stake's last month is headed by its own title, and says on its face what to do.
  for (const b of banded) {
    if (b.band.word !== 'WARNING' || b.band.title !== ROME_HOLDS) continue;
    const short = b.band.text.split(/(?<=\.) /).find((s) => s.startsWith(NO_LAST_MONTH));
    Object.assign(b.band, { head: ROME_HOLDS, spent: true }, short ? { note: short } : {});
  }
  // The month a stake falls due the warning is the lead story, and is not said twice (ruling 118(f)).
  if (due) for (const b of banded.filter((x) => x.band.word === 'WARNING' && x.band.title === due.title)) banded.splice(banded.indexOf(b), 1);
  // (Of the same rank: war declared on him, then his own doing, then the rest.)
  // (A war he is drawn into by the League is war on him, though the news of it is told as his own.)
  const nearness = (b: (typeof banded)[number]): number => (b.onHim || OWN_WAR.test(b.band.head) || (!mine(b.h.nat) && nameAt(me, b.band.head) >= 0) ? 0 : mine(b.h.nat) ? 1 : 2);
  banded.sort((a, b) => a.rank - b.rank || nearness(a) - nearness(b));
  // Far declarations fold (the campaign playtest of 24 December 2026, find 2d: on the Soviet card of March 1942 eight
  // rows "Panama declares war on Germany", "Costa Rica declares war on Germany"... stood before his own battles). A
  // declaration of war by a country that is no great power, not on him or on his side and not by an enemy of his, whose
  // war touches no province and no sea of his, takes no band and no row above his battles: those on one enemy are one
  // row, which keeps the brass of its class and stands after his own fighting. A great power that enters the war keeps
  // its band, as ruling 64 has it; so does every war that touches him. A war touches a province of his where the
  // country that declares it holds ground next to his; it touches a sea of his where that country and the one it
  // declares on both have a coast on a sea his own coast is on (Britain holds a coast on the Caribbean, as Panama
  // does, but Germany has none there: Panama's war on Germany is far from Britain too).
  let nearHim: { border: Set<string>; seas: Set<number>; coast: Map<string, Set<number>> } | null = null;
  const touchesHim = (nat: string, on: string[]): boolean => {
    if (!nearHim) {
      const border = new Set<string>(), seas = new Set<number>(), coast = new Map<string, Set<number>>();
      for (const r of g.regions) {
        if (r.ctrl === me) { for (const z of r.seas) seas.add(z); for (const n of r.nb) if (g.regions[n]) border.add(g.regions[n].ctrl); }
        const at = coast.get(r.ctrl) ?? new Set<number>();
        for (const z of r.seas) at.add(z);
        coast.set(r.ctrl, at);
      }
      nearHim = { border, seas, coast };
    }
    const near = nearHim, own = near.coast.get(nat);
    if (near.border.has(nat)) return true;
    return !!own && on.some((t) => { const theirs = near.coast.get(t); return !!theirs && [...own].some((z) => near.seas.has(z) && theirs.has(z)); });
  };
  const farOnes = banded.filter((b) => b.band.word === 'WAR' && b.rank === 2 && !b.onHim && !!b.h.nat && !!g.nations[b.h.nat] && !mine(b.h.nat) && !foe(b.h.nat) && !majors.has(b.h.nat)
    && nameAt(me, b.band.text) < 0 && DECLARES.test(b.band.head) && !namedIn(DECLARES.exec(b.band.head)![2]).some((x) => mine(x) || side(x)) && !touchesHim(b.h.nat, namedIn(DECLARES.exec(b.band.head)![2])));
  if (farOnes.length) {
    for (const b of farOnes) banded.splice(banded.indexOf(b), 1);
    const onWhom = new Map<string, typeof farOnes>();
    for (const b of farOnes) { const on = DECLARES.exec(b.band.head)![2], at = onWhom.get(on); if (at) at.push(b); else onWhom.set(on, [b]); }
    onWhom.forEach((bs, on) => {
      const top = bs[0].band, target = namedIn(on)[0];
      const row = blank();
      row.cls = 2; row.tag = 'WAR'; row.kind = 'WAR';
      row.week = top.week;
      if (top.month) row.month = top.month;
      row.tone = bs.every((b) => b.good) ? 'good' : 'bad';
      row.ours = top.nats[0] ?? null;
      if (top.region !== undefined) row.region = top.region;
      if (bs.length === 1) { row.place = g.nations[top.nats[0] ?? '']?.name ?? 'War'; row.theirs = top.nats[1] ?? null; row.head = top.head; row.line = `${top.head}.`; }
      else {
        // ("Eight more countries" where a band or a row of the card already tells a declaration on the same enemy.)
        const again = !!target && banded.some((x) => { const at = x.h.kind === 'war' ? x.band.head.search(/\bwar (?:on|with)\b/) : -1; return at >= 0 && nameAt(target, x.band.head.slice(at)) >= 0; });
        const names = bs.map((b, i) => { const who = DECLARES.exec(b.band.head)![1]; return i ? midName(who) : who; });
        row.place = `${bs.length} countries`;
        row.theirs = target ?? null;
        row.head = `${count(bs.length)} ${again ? 'more ' : ''}countries declare war on ${on}`;
        row.line = `${row.head}: ${names.length > 4 ? `${names.slice(0, 3).join(', ')} and ${names.length - 3} more` : listOf(names)}.`;
      }
      ranked.push({ row, sub: 0, weight: 0, far: true });
    });
  }
  // ---- News that can lead the card (STORY_MEN) ---------------------------------------------------------------
  /** The month's greatest news that is no battle, as a lead: what happened, and what it means for him now. Null where it brought none. */
  function newsLead(): { men: number; row: CardRow; band?: (typeof banded)[number]; goal?: Ranked } | null {
    type Story = { men: number; row: CardRow; band?: (typeof banded)[number]; goal?: Ranked };
    const out: Story[] = [], powers = majorsOf(g), names = (ids: string[]): string => listOf(ids.map((x) => theName(g.nations[x])));
    /** The great powers at war with him as he reads the card, but `not` one the sentence before has told. */
    const against = (not?: string): string[] => powers.filter((x) => x !== not && !mine(x) && !!g.nations[x]?.alive && foe(x));
    const still = (not?: string): string => { const xs = against(not); return !xs.length ? (N.atWar.length ? 'No great power is at war with you now.' : 'You are at war with nobody.') : xs.length === 1 ? `${cap(theName(g.nations[xs[0]]))} is the one great power still at war with you.` : `Still at war with you: ${names(xs)}.`; };
    const lead = (b: (typeof banded)[number] | null, men: number, x: Partial<CardRow>, goal?: Ranked): void => {
      const row: CardRow = { ...blank(), cls: 2, ours: me, ...(b ? { week: b.band.week, head: b.band.head, line: `${b.band.head}.`, ...(b.band.month ? { month: b.band.month } : {}), ...(b.band.region !== undefined ? { region: b.band.region } : {}) } : {}), ...x };
      out.push({ men, row, ...(b ? { band: b } : {}), ...(goal ? { goal } : {}) });
    };
    const declared = (a: string, on: string): boolean => (g.flags[`war:${a}:${on}`] ?? -1) >= mark.turn && atWar(g, a, on);
    // His own campaigns, and the world. (The long one before the bold and the short, a win before a loss.)
    const ends = ranked.filter((x) => x.decided).sort((a, b) => Number(b.decided!.key === null) - Number(a.decided!.key === null) || Number(b.decided!.won) - Number(a.decided!.won) || ['long', 'bold', 'short'].indexOf(a.decided!.key!) - ['long', 'bold', 'short'].indexOf(b.decided!.key!));
    if (ends.length) {
      const x = ends[0], d = x.decided!, tone: CardTone = d.won ? 'good' : 'bad';
      const open = GOAL_KEYS.filter((k) => k !== d.key && !!goalOf(g, me, k) && goalState(g, k) === 'open').map((k) => `your ${GOAL_NAME[k]} (${goalOf(g, me, k)!.title})`);
      lead(null, STORY_MEN.great, { week: x.row.week, ...(x.row.month ? { month: x.row.month } : {}), tag: d.won ? 'WON' : 'LOST', tone, place: 'Campaign goal', kind: d.key ? 'YOUR CAMPAIGN' : 'THE WORLD', picture: 'troops', region: N.capital,
        head: d.key ? `Your ${GOAL_NAME[d.key]} is ${d.won ? 'won' : 'lost'}: ${d.title}` : first(d.text), line: `${first(d.text)}.`,
        follows: d.key ? `${open.length ? `Still open: ${listOf(open)}.` : 'No campaign of yours is still open.'}${N.atWar.length ? ' The war goes on.' : ''}` : d.text.slice(first(d.text).length + 1).trim() || d.text,
        facts: GOAL_KEYS.filter((k) => !!goalOf(g, me, k) && goalState(g, k) !== 'open').map((k) => ({ n: goalState(g, k) === 'won' ? 'Won' : 'Lost', label: GOAL_NAME[k] })) }, x);
    }
    // His own country free again, and his government home from the colonies (exile.ts): the day he has fought for.
    if (home) lead(null, STORY_MEN.great, { ...home.row, cls: 2 }, home);
    for (const b of banded) {
      if (b.band.word === 'WAR') {
        // A great power that declared war on him since the mark, or on an ally of his, as the band tells it.
        const tells = (m: string): boolean => b.h.nat === m || b.band.nats.includes(m) || nameAt(m, b.band.head) >= 0;
        const on = powers.find((m) => !mine(m) && !!g.nations[m]?.alive && declared(m, me) && tells(m));
        const by = on ?? powers.find((m) => !side(m) && !!g.nations[m]?.alive && tells(m) && !mine(b.h.nat) && Object.keys(g.nations).some((x) => !mine(x) && side(x) && declared(m, x) && nameAt(x, b.band.text) >= 0));
        if (!by) continue;
        const M = g.nations[by], them = theName(M);
        const near = g.regions.filter((r) => r.ctrl === me && r.nb.some((n) => g.regions[n]?.ctrl === by)).sort((p, q) => q.vp - p.vp || p.id - q.id), rest = against(by);
        // ("Britain and France stand by Greece. Its ground borders 23 of your provinces": whose? The name, where the headline has more countries than one beside his.)
        const its = namedIn(b.band.head).filter((x) => x !== me && x !== by).length ? `The ground of ${them}` : 'Its ground';
        const border = near.length ? `${its} borders ${near.length === 1 ? theIn(near[0].name) : `${count(near.length).toLowerCase()} of your provinces: ${near.length > 4 ? `${near.slice(0, 3).map((r) => theIn(r.name)).join(', ')} and ${near.length - 3} more` : listOf(near.map((r) => theIn(r.name)))}`}.` : `${its} borders none of yours: it can come at you only by sea, by air or across another country.`;
        if (on) {
          lead(b, STORY_MEN.great, { tag: 'WAR', tone: 'bad', place: M.name, theirs: by, kind: 'DECLARATION OF WAR', picture: 'troops', join: { word: 'against', name: them },
            follows: `${border}${rest.length ? ` You are at war with ${names(rest)} too.` : ''}`,
            facts: [{ n: String(near.length), label: near.length === 1 ? 'province of yours on its border' : 'provinces of yours on its border' }, { n: String(rest.length + 1), label: rest.length ? 'great powers at war with you' : 'great power at war with you' }] });
        } else {
          const hit = Object.keys(g.nations).filter((x) => !mine(x) && side(x) && declared(by, x) && nameAt(x, b.band.text) >= 0);
          lead(b, hit.some((x) => majors.has(x)) ? STORY_MEN.great : STORY_MEN.small, { tag: 'WAR', tone: 'bad', place: M.name, ours: by, theirs: hit[0], kind: 'DECLARATION OF WAR', picture: 'troops', join: { word: 'against', name: theName(g.nations[hit[0]]) },
            follows: `${cap(names(hit))} ${hit.length > 1 ? 'are' : 'is'} on your side. ${foe(by) ? `${cap(them)} is at war with you too. ${near.length ? border : ''}`.trim() : `You are still at peace with ${them}.`}`,
            facts: [{ n: String(against().length), label: against().length === 1 ? 'great power at war with you' : 'great powers at war with you' }] });
        }
      } else if (b.band.word === 'FALLEN') {
        // An ally that gives in, or an enemy: a country of his side's by its alliance, one his enemy took, or one his side did.
        const nat = b.h.nat, p = fellOf(b.h);
        if (!nat || mine(nat) || !g.nations[nat] || !p || p.how === 'annexed') continue;
        const fought = (x: string): boolean => g.flags[`war:${x}:${nat}`] !== undefined || g.flags[`war:${nat}:${x}`] !== undefined;
        const enemy = mine(p.by) || side(p.by) || fought(me), ally = !enemy && (side(nat) || foe(p.by));
        if (!enemy && !ally) continue;
        const F = g.nations[nat], idle = g.corps.filter((c) => c.nat === me && !c.dead && g.regions[c.reg]?.owner === nat).length;
        const friends = powers.filter((x) => !mine(x) && x !== nat && side(x) && !!g.nations[x]?.alive);
        lead(b, majors.has(nat) ? STORY_MEN.great : STORY_MEN.small, { tag: 'FALLEN', tone: enemy ? 'good' : 'bad', place: F.name, ours: nat, kind: 'CAPITULATION', picture: 'town',
          follows: enemy ? `${still(nat)}${idle ? ` ${plural(idle, 'corps', 'corps')} of yours ${idle === 1 ? 'stands' : 'stand'} on ${F.adj} ground, free for another front.` : ''}`
            : `${cap(theName(F))} fights beside you no more. ${friends.length ? `Of the great powers, ${names(friends)} ${friends.length === 1 ? 'is' : 'are'} still on your side.` : 'No great power is on your side now.'}`,
          facts: [...(p.provinces > 0 ? [{ n: String(p.provinces), label: p.provinces === 1 ? 'home province given up' : 'home provinces given up' }] : []), { n: String(against(nat).length), label: against(nat).length === 1 ? 'great power at war with you' : 'great powers at war with you' }] });
      } else if (b.band.word === 'NEWS' && PEACE_HEAD.test(b.band.head) && b.h.nat && (mine(b.h.nat) || side(b.h.nat))) {
        const with_ = namedIn(b.band.head).filter((x) => x !== b.h.nat), other = with_[0];
        lead(b, mine(b.h.nat) && with_.some((x) => majors.has(x)) ? STORY_MEN.great : STORY_MEN.small, { tag: 'PEACE', tone: 'plain', place: 'Peace', ours: b.h.nat, kind: 'PEACE', picture: 'town',
          follows: `${b.band.text}${mine(b.h.nat) ? ` ${still(other)}` : ''}`, facts: [] });
      }
    }
    // (The heaviest; and of the same weight the first in this order: his own campaign, then the bands as they rank.)
    return out.reduce<Story | null>((best, x) => (!best || x.men > best.men ? x : best), null);
  }

  // ---- The order, the lead and the fold ---------------------------------------------------------------------
  // The place adds by its rank, and a capital more than any ordinary battle of the month.
  const placed = ranked.filter((x) => x.place !== undefined);
  const ordinary = Math.max(0, ...placed.filter((x) => x.place !== 'capital').map((x) => x.weight + (PLACE_MEN[x.place!] ?? 0)));
  for (const x of placed) x.weight += x.place === 'capital' ? Math.max(PLACE_MEN.capital, ordinary + 1) : PLACE_MEN[x.place!] ?? 0;
  // (Rulings 84 and 95: what is stamped LOST ranks at twice its weight, the larger rank first, and at equal ranks the loss first.)
  const lost = (x: Ranked): boolean => x.row.tag === 'LOST' || (x.row.cls === 4 && x.row.tone === 'bad');
  const rank = (x: Ranked): number => x.weight * (lost(x) ? 2 : 1);
  // A fleet meeting a fleet is never ranked below a single ship lost alone.
  const alone = Math.max(0, ...ranked.filter((x) => x.alone).map(rank));
  const order = (x: Ranked): number => (x.fleet ? Math.max(rank(x), alone + 1) : rank(x));
  // (A row of far declarations keeps class 2's brass and stands after his own fighting, before the goals and honours.)
  const klass = (x: Ranked): number => (x.far ? 4.5 : x.row.cls);
  const inOrder = (): Ranked[] => ranked.sort((a, b) => klass(a) - klass(b) || a.sub - b.sub || order(b) - order(a) || Number(lost(b)) - Number(lost(a)));
  inOrder();
  // The lead story is the heaviest of ground, sea and air together; a light ground item never takes the picture
  // from a fleet action or a great ship sunk.
  // (The campaign playtest of 24 December 2026, find 2: on the ground the heaviest is now a whole front's story where
  // there is one, else the heaviest row of all the ground, a count of provinces or a landing among them, since each
  // weighs what the month came to; before, the first battle led however small, and a count or a landing never could.
  // An attack thrown back never leads where that front took FRONT_PROVINCES provinces or more in the month, nor a siege
  // lifted where it lost as many: the row stays, and the next heaviest leads.)
  // (Nor where he won two of his month's battles for every one that went against him, and a win of half that weight can
  // lead instead: "The attack on Polish Silesia is thrown back" headed a month in which he had won three of four. The
  // newcomer's playtest, 26 December 2026.)
  const fightsNow = ranked.filter((x) => x.fight), wonNow = fightsNow.filter((x) => x.row.tone === 'good').length, goodMonth = wonNow >= 2 && wonNow >= 2 * (fightsNow.length - wonNow);
  const offLead = (x: Ranked): boolean => {
    if (x.failed !== undefined && goodMonth && ground.some((y) => y.row.tone === 'good' && y.weight * 2 >= x.weight)) return true;
    const nat = x.failed ?? x.lifted;
    return nat !== undefined && x.row.region !== undefined && fronts.some((f) => f.nat === nat && f.reach.has(x.row.region!) && (x.failed !== undefined ? f.won : f.lost) >= FRONT_PROVINCES);
  };
  const ground = ranked.filter((x) => x.row.cls === 3 && x.row.picture !== null && !x.probe);
  const leads = ground.some((x) => !offLead(x)) ? ground.filter((x) => !offLead(x)) : ground;
  const topG = leads.find((x) => x.sub === GROUND_FRONT) ?? leads.reduce<Ranked | undefined>((best, x) => (!best || order(x) > order(best) ? x : best), undefined);
  // (Three German wars read month by month, 25 December 2026: 27 of 43 cards were headed by one raid on Hamburg, Paris or
  // the Ruhr, and 0.1% of German production was what it had stopped. The first such raid leads; while they go on month
  // after month any other news with a picture goes before them, and they lead only a month that has nothing else. Raids
  // that stop RAID_LEADS or more of a country's production in the month, wreck a factory, or cost what a division does
  // (some hundred aircraft), lead by their weight as before.)
  const smallRaid = (x: Ranked): boolean => {
    if (!x.flew || x.row.picture !== 'factories' || x.weight >= MEN_PER_DIV) return false;
    const { att, report } = x.flew, worked = (y: AirReport): boolean => (y.mission === 'bomb' || y.mission === 'night') && (g.regions[y.region]?.fac ?? 0) > 0 && mine(att ? y.attNat : y.defNat);
    const now = airs.filter(worked), stopped = now.reduce((n, y) => n + Number(/ output for a month: [^\d]*([\d.]+)% of /.exec(y.result)?.[1] ?? 0), 0);
    return stopped < RAID_LEADS && !now.some((y) => / factory was wrecked /.test(y.result)) && g.airReports.some((y) => y.turn < report.turn && y.turn >= report.turn - 3 && worked(y));
  };
  // (Seven wars of 24 months, the evening of the same day: "Riviera is shelled from the sea" headed nine of Germany's
  // cards, five of them in six months, and "Adana is shelled from the sea" five of Turkey's. The first such day leads;
  // what was done at that place by that side in the three months before is a row, as those raids are.)
  /** The months before this one, the last first, in which that side did the same at that place: 1 the month before. */
  const before = (x: Ranked): number[] => {
    let ago: number[] = [];
    if (x.flew) {
      const r = x.flew.report, his = mine(r.attNat), work = (y: AirReport): string => (y.mission === 'night' ? 'bomb' : y.mission);
      ago = g.airReports.filter((y) => y.region === r.region && y.zone === r.zone && work(y) === work(r) && mine(y.attNat) === his).map((y) => r.turn - y.turn);
    } else {
      const shot = x.row.report, r = shot?.type === 'shore' ? shores.find((y) => y.id === shot.id) : undefined;
      if (r) ago = g.shoreReports.filter((y) => y.region === r.region && mine(y.nat) === mine(r.nat)).map((y) => r.turn - y.turn);
      // (A ring that is broken month after month: "The siege of Saratov is raised" headed five cards of seven in a German war
      // of the late wars, 26 December 2026.)
      const ring = shot?.type === 'land' ? lands.find((y) => y.id === shot.id) : undefined;
      if (ring?.relief && ring.taken) ago = g.reports.filter((y) => y.region === ring.region && y.relief && y.taken && side(y.attNat) === side(ring.attNat)).map((y) => ring.turn - y.turn);
    }
    return [...new Set(ago.filter((n) => n > 0))].sort((a, b) => a - b);
  };
  // (Raids on factories are judged by what they stop, above.)
  const old = (x: Ranked): boolean => smallRaid(x) || (x.row.picture !== 'factories' && !x.great && x.weight < MEN_PER_DIV && before(x)[0] <= 3);
  const air = ranked.filter((x) => x.row.cls === 4 && x.row.picture !== null);
  // (Where every raid is an old one, the place told of least leads: "Lyon is bombed again" headed 5 cards of 18. The
  // newcomer's playtest, 26 December 2026.)
  const topS = air.find((x) => !old(x)) ?? air.reduce<Ranked | undefined>((least, x) => (!least || before(x).length < before(least).length ? x : least), undefined);
  // (A count of provinces was always light. With what the ground came to in its weight it is light as a battle is: under a corps.)
  const light = (x: Ranked): boolean => x.weight < CORPS_MEN;
  const best = topG && topS ? (!old(topS) && ((topS.great && light(topG)) || order(topS) > order(topG)) ? topS : topG) : topG ?? topS;
  card.lead = best?.row ?? null;
  // (A landing that opens a front says so where it leads: the row alone told of one shore more.)
  const newFront = best?.row.region !== undefined && best.moved ? frontOf(best.row.region) : 0;
  if (newFront) best!.row.follows = `${best!.row.follows || best!.row.line} ${newFront < 0 ? `It opens a new front: as the month began no enemy stood within ${count(NEW_FRONT.marches).toLowerCase()} marches of it.` : 'It opens a new front.'}`;
  // (Where such a day leads all the same, its head says that it is not the first: "Riviera is shelled from the sea, the third month running".)
  const ago = best && / (?:shelled from the sea|bombed|struck from the air|raised)$/.test(best.row.head) ? before(best) : [];
  if (best && ago[0] <= 3) {
    const gap = ago.findIndex((n, i) => n !== i + 1), running = 1 + (gap < 0 ? ago.length : gap);
    // (A head keeps to one line of 64 letters: a long name says "again" for either.)
    const more = [...(running > 2 && running <= NTH.length ? [`, the ${NTH[running - 1]} month running`] : []), ' again'];
    best.row.head += more.find((words) => best.row.head.length + words.length <= 64) ?? '';
  }
  // News that is no battle leads where it weighs more (STORY_MEN), and is then said there and in no band and no row.
  // (Not on the card that opens a campaign, and not where a stake or a siege in its last month takes the lead below.)
  const told = opts.opening || due || fall?.level === 'last' && fall.frame ? null : newsLead();
  // (A capital lost is one of his side's that went this month: an attack of his on Warsaw thrown back is stamped LOST too.)
  const capitalGone = (i: number | undefined): boolean => i !== undefined && !!g.regions[i]?.cap && side(mark.before[i]) && !side(g.regions[i].ctrl);
  const never = (x: Ranked): boolean => !!x.gone || (x.row.cls === 3 && (capitalGone(x.row.region) || (x.sub === GROUND_FRONT && lost(x))));
  if (told && !ranked.some(never) && (!best || old(best) || told.men > order(best))) {
    card.lead = told.row;
    if (told.band) banded.splice(banded.indexOf(told.band), 1);
    if (told.goal) ranked.splice(ranked.indexOf(told.goal), 1);
    ranked.push({ row: told.row, sub: -1, weight: 0 });
  }
  // ---- The raids on his side's factories, one row ------------------------------------------------------------
  // (Two German wars of 25 December 2026, 14 months each: "Their bombers hit its factories by night." stood on two to
  // six of a card's seven rows, 62 times in all, and a siege or an ally's landing lay under the fold.) From three places
  // on they are one row that names the heaviest first and opens the heaviest's report. The raid that leads keeps the
  // lead. What his own bombers did stays a row a target where he ordered each; where his air staff flies them he ordered
  // none, and they are one row too (another German war of that day: his staff's raids on London, Yorkshire, Lancashire
  // and the Midlands took up to five of the seven rows in eleven months of fifteen).
  // The raids on troops, airfields and fieldworks go by the same rule: a Soviet card of June 1942 had five rows of each
  // of the first two, one of December 1941 four of the last.
  for (const att of [false, true]) for (const [on, did] of [['factories', 'hit factories in'], ['troops', 'struck the troops in'], ['airfield', 'hit the airfields at'], ['fieldworks', 'broke up the fieldworks at']] as const) {
    if (att && !staffRuns(g, me, 'air')) continue;
    const bombed = ranked.filter((x) => x.flew?.what && x.flew.att === att && x.row.picture === on && x.row !== card.lead);
    if (bombed.length < RAIDED_ROWS) continue;
    const hit = bombed.filter((x) => x.flew!.hit), off = bombed.filter((x) => !x.flew!.hit), keep = hit[0] ?? bombed[0], row = keep.row;
    const at = (xs: Ranked[], most: number): string => { const names = xs.map((x) => placeName(x.flew!.report.place)); return names.length > most ? `${names.slice(0, most - 1).join(', ')} and ${names.length - most + 1} more` : listOf(names); };
    const sum = (of: (f: NonNullable<Ranked['flew']>) => number): number => bombed.reduce((t, x) => t + of(x.flew!), 0);
    const theirs = sum((f) => f.theirs), ours = sum((f) => f.ours), whose = att ? 'Your' : 'Their', plane = bombed.every((x) => x.flew!.report.att.every((u) => !u.lostFtr)) ? 'bomber' : 'aircraft';
    // (Raids that all fell in the new month's first days say so together, as each did on a row of its own.)
    const months = new Set(hit.map((x) => / as (\w+) opened\.(?: |$)/.exec(x.row.line)?.[1])), opened = months.size === 1 && !months.has(undefined) ? ` as ${[...months][0]} opened` : '';
    row.head = hit.length ? `${att ? 'Your bombers' : 'Bombers'} ${did} ${at(hit, 4)}` : `${att ? 'Your' : 'The'} bombers are beaten off over ${at(off, 4)}`;
    row.place = `${count(bombed.length)} ${card.lead?.kind === 'AIR RAID' && card.lead.picture === on && card.lead.tone === (att ? 'good' : 'bad') ? 'more ' : ''}provinces`;
    row.line = hit.length ? `${whose} bombers ${did} ${at(hit, 4)}${hit.every((x) => x.flew!.report.mission === 'night') ? ' by night' : ''}${opened}.${off.length ? ` They were beaten off over ${at(off, 3)}.` : ''}` : `${att ? 'Your' : 'The'} bombers were beaten off over ${at(off, 4)}.`;
    // (The price of his own raids is said as on a row of one raid, and what they shot down where they lost nobody.)
    const down = sum((f) => f.down), sent = sum((f) => f.bmr), shot = { n: num(theirs), label: 'shot down' };
    if (att && sent > 0 && down / sent > AIRWAR.ai.raids.loss) row.line += ` The price was high: ${num(down)} bombers did not come back.`;
    const lostHere = { n: num(ours), label: att ? (plane === 'bomber' ? `bomber${ours === 1 ? '' : 's'} lost` : 'aircraft lost') : ours === 1 ? 'fighter lost' : 'fighters lost' };
    row.figures = att ? (ours ? [lostHere] : theirs ? [shot] : []) : theirs ? [shot] : ours ? [lostHere] : [];
    row.facts = [{ n: num(sum((f) => f.flown)), label: att ? 'aircraft flew' : 'aircraft came' }, { n: num(ours), label: 'lost' }, { n: num(theirs), label: 'of theirs shot down' }];
    // (Raids on two countries carry neither's flag: "Lyon, Krakow and Warsaw" stood under "against France" alone.)
    if (bombed.some((x) => x.row.theirs !== row.theirs)) { row.theirs = null; delete row.join; }
    for (const x of bombed) if (x !== keep) ranked.splice(ranked.indexOf(x), 1);
  }
  card.bands = banded.slice(0, 2).map((b) => b.band);
  // An item that finds no band keeps its class's colour (red for a warning, brass for the rest) and sits above the first
  // battle row.
  for (const b of banded.slice(2)) {
    const row = blank();
    row.cls = 2;
    row.week = b.band.week;
    row.place = b.place ? b.place : b.band.word === 'WARNING' ? b.band.title ?? 'Warning' : g.nations[b.band.nats[0] ?? '']?.name ?? cap(b.band.word.toLowerCase());
    row.tag = b.band.word;
    row.tone = b.good ? 'good' : b.band.word === 'NEWS' ? 'plain' : 'bad';
    if (b.band.month) row.month = b.band.month;
    row.ours = b.band.nats[0] ?? null;
    row.theirs = b.band.nats[1] ?? null;
    // ("Taken off by sea." alone says neither who nor where: a British war of 25 December 2026.)
    row.line = b.band.head === EVACUATED ? first(b.band.text).replace(/\.?$/, '.') : `${b.band.head}.`;
    row.kind = b.band.word;
    row.head = b.band.head;
    if (b.band.region !== undefined) row.region = b.band.region;
    ranked.push({ row, sub: b.rank, weight: 0 });
  }
  inOrder();
  const all = ranked.map((x) => x.row);
  const fighting = all.filter((r) => r.cls === 3 || r.cls === 4);
  // The month a stake falls due it leads, whatever was fought (ruling 118(f)), and the battle that would have led is
  // the first of the rows.
  if (due) {
    card.lead = { ...blank(), cls: 2, stake: true, tag: 'LAST MONTH', tone: 'bad', ours: due.nat, place: g.nations[due.nat]?.name ?? '', kind: 'THE STAKE', month: due.month,
      head: due.head, line: due.sub, follows: due.sentence, facts: due.figures, ...(due.region !== undefined ? { region: due.region } : {}) };
  } else if (fall?.level === 'last' && fall.frame) {
    // The month the siege of his capital runs out leads in the same frame (ruling 133(a), point 3).
    card.lead = { ...blank(), cls: 2, stake: true, tag: 'LAST MONTH', tone: 'bad', ours: fall.nat, place: g.nations[fall.nat]?.name ?? '', kind: 'THE CAPITAL', month: fall.frame.month,
      head: fall.frame.head, line: fall.frame.sub, follows: fall.frame.sentence, facts: fall.frame.figures, region: fall.region };
  }
  // (Ships in harbour, berthsea.ts: where a fleet based in the raided harbour was on its month at sea, the raid's own
  // story says so after what was sunk, and the line is not said a second time at the foot. As a line of small news it
  // was lost among a dozen others the month of a great raid: the Mac's pictures of 24 December 2026.)
  if (card.lead && card.lead.report?.type === 'air' && card.lead.picture === 'harbour' && card.lead.region !== undefined) {
    const away = berthsNews(hs, me, card.lead.region).filter((h) => !used.has(h));
    if (away.length) { card.lead.follows = [card.lead.follows, ...away.map((h) => h.text)].filter(Boolean).join(' '); for (const h of away) used.add(h); }
  }
  card.rows = all.filter((r) => r !== card.lead);
  // (Seven rows; six beside the lead story; and a second band takes the room of one more.)
  card.show = (card.lead ? 6 : 7) - (card.bands.length > 1 ? 1 : 0);
  // A ring that closes on a corps or more of his is never under the fold (ruling 106): it takes the last row that
  // shows, and the lightest item that is no such ring becomes the first under the fold. That may be a row of war and
  // peace that found no band (the ring is the weightier news: b444, on seed 31's French May 1940 under ruling 227),
  // so the rows keep their classes' order above the fold and below it. Never a warning: a dated warning needs his
  // decision (ruling 64's first class), and a ring that finds nothing else to take stays where it falls.
  const rings = new Set(ranked.filter((x) => x.ring).map((x) => x.row));
  for (let i = card.show; i < card.rows.length; i++) {
    if (!rings.has(card.rows[i])) continue;
    let out = -1;
    for (let j = card.show - 1; j >= 0 && out < 0; j--) if (!rings.has(card.rows[j]) && card.rows[j].tag !== 'WARNING') out = j;
    if (out < 0) break;
    const ring = card.rows.splice(i, 1)[0], gone = card.rows.splice(out, 1)[0];
    card.rows.splice(card.show - 1, 0, ring);
    card.rows.splice(card.show, 0, gone);
  }
  // (A long word under the figure takes its width from the sentence beside it.)
  if (!opts.whole) for (const r of card.rows) r.line = sentence(r.line, r.figures.length > 1 ? ROW_ROOM.two : ROW_ROOM.one - Math.max(0, (r.figures[0]?.label.length ?? 0) - 14));
  card.quiet = fighting.length ? '' : opts.opening ? NOT_YET_FOUGHT : card.bands.length || all.some((r) => r.cls === 2) ? 'There was no fighting on your fronts this month.' : 'A quiet month.';
  if (card.rows.length > card.show) card.count = `ALL ${all.length} REPORTS`;

  // ---- The score --------------------------------------------------------------------------------------------
  const tone = (good: number, bad: number): CardTone => (good > bad ? 'good' : bad > good ? 'bad' : 'plain');
  const words = (n: number, w: string): string => (n ? `${n} ${w}` : `none ${w}`);
  if (provWon || provLost) card.boxes.push({ key: 'provinces', label: 'PROVINCES', figure: `${provWon - provLost > 0 ? '+' : provWon - provLost < 0 ? '−' : ''}${Math.abs(provWon - provLost)}`, sub: `${words(provWon, 'won')} · ${words(provLost, 'lost')}`, tone: tone(provWon, provLost) });
  // (A town of his besieged and holding is in neither number: the small line adds it. The art director's words.)
  const sieged = besiegedTowns.size ? ` · ${plural(besiegedTowns.size, 'town')} besieged` : '';
  if (battlesWon || battlesLost || sieged) card.boxes.push({ key: 'battles', label: 'BATTLES', figure: `${battlesWon} – ${battlesLost}`, sub: `${battlesWon || battlesLost ? `${battlesWon} won · ${battlesLost} lost` : 'none fought'}${sieged}`, tone: tone(battlesWon, battlesLost) });
  if (menOurs || menTheirs) card.boxes.push({ key: 'men', label: 'MEN LOST', figure: num(menOurs), sub: `theirs: ${num(menTheirs)}`, tone: menOurs > menTheirs ? 'bad' : 'plain' });
  if (sunk || shipsLost) card.boxes.push({ key: 'sea', label: 'AT SEA', figure: `${sunk} – ${shipsLost}`, sub: `${sunk} sunk · ${shipsLost} lost`, tone: tone(sunk, shipsLost) });
  if (shotDown || planesLost) card.boxes.push({ key: 'air', label: 'IN THE AIR', figure: `${num(shotDown)} – ${num(planesLost)}`, sub: `${num(shotDown)} shot down · ${num(planesLost)} lost`, tone: tone(shotDown, planesLost) });
  {
    // What the month leaves him after upkeep, as his books show it, and what is in hand. (Not the change in the
    // treasury: what he spent on his own orders is no loss.)
    const L = ledger(g, me);
    const net = Math.round(L.net * BUDGET.scale), hand = L.treasury < 0 ? Math.round(-L.treasury * BUDGET.scale) : Math.floor(L.treasury * BUDGET.scale + 1e-6);
    card.boxes.push({ key: 'treasury', label: 'TREASURY', figure: `${net > 0 ? '+' : net < 0 ? '−' : ''}${Math.abs(net).toLocaleString('en-US')}`, sub: L.treasury < 0 ? `${hand.toLocaleString('en-US')} in debt` : `${hand.toLocaleString('en-US')} in hand`, tone: net > 0 ? 'good' : net < 0 ? 'bad' : 'plain' });
  }

  // ---- 6. Home ----------------------------------------------------------------------------------------------
  const still = new Set(N.queue.map((b) => b.id));
  const group = (list: CardHome[], sign: string, text: string, region: number, next: boolean): void => {
    const place = g.regions[region] ? townName(g.regions[region]) : '';
    const at = list.find((x) => x.sign === sign && x.text === text && x.place === place && !!x.next === next);
    if (at) at.count++; else list.push({ sign, count: 1, text, place, region, ...(next ? { next: true } : {}) });
  };
  const done: CardHome[] = [], coming: CardHome[] = [];
  // (Release 2; the campaign playtest of 22 December 2026: the home box read "1 commerce building finished" beside the
  // news line "The market hall at New York is finished.", the same building twice and once without its name.) A town
  // building is told once, by its own name: as a delivery, "Market hall finished" with its town, and the line of news is
  // not said again. Where the news also gives the town its title ("New York is now a market town."), the news tells it
  // whole and the delivery is left out.
  const civicNews = new Map<string, { h: Headline; verb: string; title: boolean }>();
  for (const h of hs) {
    if (h.kind !== 'info' || !mine(h.nat)) continue;
    const m = CIVIC_NEWS.exec(h.text);
    if (m) civicNews.set(`${m[1].toLowerCase()}|${m[2]}`, { h, verb: m[3], title: !!m[4] });
  }
  const raised = new Set<string>(); // the corps the box says are ready, by name
  for (const o of mark.orders) {
    if (still.has(o.id)) continue;
    if (o.what === 'civic') {
      const r = g.regions[o.region];
      if (!r || r.ctrl !== me) continue;
      const town = townName(r), cut = o.name.lastIndexOf(' at ');
      const what = cut > 0 ? o.name.slice(0, cut) : o.name;
      const told = civicNews.get(`${what.toLowerCase()}|${town}`);
      if (told?.title) continue;
      if (told) used.add(told.h);
      const text = `${what} ${told?.verb ?? 'finished'}`;
      if (!done.some((x) => x.bare && x.text === text && x.place === town)) done.push({ sign: o.mark, count: 1, text, place: town, region: o.region, bare: true });
      continue;
    }
    // A corps stands where it formed, which is the capital if its own place was full or lost; a work is lost with its province.
    const c = o.what === 'corps' ? g.corps.filter((x) => x.nat === me && !x.dead && x.name === o.name).sort((x, y) => y.id - x.id)[0] : undefined;
    if (o.what === 'corps' ? !c : g.regions[o.region]?.ctrl !== me) continue;
    // Guns, airfields and works are not counted: one order is a level of them at a place (ruling 133(g): never
    // '1 anti-aircraft guns finished'). The line says what is ready, and the place and its level stand under it.
    const item = o.what === 'work' ? (o.sign === 'aa' || o.label === 'anti-aircraft guns' ? 'aa' : o.sign === 'field' ? 'field' : o.sign === 'lights' ? 'lights' : o.sign === 'rifles' ? 'rifles' : null) : null;
    if (!o.unit && (item || o.what === 'fort')) {
      const level = item ? workLevel(g, item, o.region) : 0;
      const town = g.regions[o.region] ? townName(g.regions[o.region]) : '';
      const text = `${cap(worksWord(o))} ${item === 'aa' || item === 'lights' ? 'ready' : 'finished'}`, place = level > 0 ? `${town}, level ${level}` : town;
      if (!done.some((x) => x.bare && x.text === text && x.place === place)) done.push({ sign: o.mark, count: 1, text, place, region: o.region, bare: true });
      continue;
    }
    if (c) raised.add(c.name);
    group(done, o.mark, o.unit ? `${o.label}|${o.plural}|ready` : `${o.label}|${o.plural}|finished`, c ? c.reg : o.region, false);
  }
  // (Release 2, forces.ts.) A force that is whole with this month's units stands first: the line of news is not said again.
  for (const h of hs) {
    const m = h.kind === 'info' && mine(h.nat) ? FORCE_NEWS.exec(h.text) : null, r = m && h.region !== undefined ? g.regions[h.region] : undefined;
    if (!m) continue;
    used.add(h);
    done.unshift({ sign: 'star', count: 1, text: `${cap(m[1])} ready`, place: r ? townName(r) : '', ...(r ? { region: r.id } : {}), bare: true, force: true });
  }
  for (const c of cityOrders(g, me)) {
    if (c.spied) continue;
    for (const l of c.lines) if (l.unit && (l.months === 1 || l.waits)) group(coming, l.mark, `${l.label}|${l.plural}|${l.waits ? 'ready, no room at home' : 'next month'}`, l.stands, true);
  }
  card.home = [...done, ...coming].map((x) => { if (x.bare) return x; const [one, many, tail] = x.text.split('|'); return { ...x, text: `${x.count === 1 ? one : many} ${tail}` }; });
  // Weather (ruling 143(b)): THE SKY, this month's and next month's chances, and last month's grounded groups.
  const sky = skyView(g, me);
  if (sky) card.sky = sky;
  // The line when men run out (ruling 133(d)(1)).
  const menOut = menOutLine(g, me);
  if (menOut && menOutDue(g, me)) card.menOut = menOut;
  // (A struck line first, in the place of the muted line it ends; the rows still waiting after it.)
  const waits = [...struck.map((h) => h.text), ...rowsWaitingOnRows(g, me)];
  if (waits.length) card.waits = waits;
  // (The Pacific playtest's review of 24 December 2026: "The oil has run out." came one month late, as the third line of
  // the box, under a lorry strafed and a division landed, and in the months after it the box said nothing of it. The
  // rules' line of news falls in the first month that less than 99.5% of the need came in (resources.ts), a month after
  // the store stood at nothing. The card reads the store itself: the line stands in every month it is empty, first of all.)
  const dry = opts.opening ? [] : dryStores(g, me);
  // (The campaign playtest of 24 December 2026, third round, find 9: France fell, Italy's income went from 1,310 to 780 a
  // month, and only the money page said why.) The month his last war ends, or his first begins, says what his industry does.
  const turned = opts.opening || mark.war === undefined ? '' : turnedLine(g, me, mark.war);
  if (turned) dry.push({ text: turned, full: turned, short: mark.war ? 'Your industry slows to peacetime work.' : 'Your industry goes to war work.', news: /(?!)/ });
  const news: ReadLine[] = [];
  for (const h of hs) {
    if (used.has(h) || !mine(h.nat)) continue;
    if (h.kind === 'letter') continue;
    if (h.desk) { card.staff.push({ text: h.text, short: staffShort(h.desk, h.text, opts.whole ? Infinity : FOOT_ROOM.staff), desk: h.desk, sign: h.desk === 'build' || h.desk === 'towns' ? buildSign(h.text) : DESK_SIGN[h.desk] ?? 'star', mayTake: staffRuns(g, me, h.desk as DeskId) }); used.add(h); continue; }
    const m = /^Research complete: ([^.]+)\./.exec(h.text);
    if (m) { card.research.push(m[1]); used.add(h); continue; }
    // The convoys' month is a line under the rows.
    if (h.kind === 'info' && h.arm === 'sea' && !card.foot) { card.foot = h.text; used.add(h); continue; }
    // (A work already said among the deliveries, 'Anti-aircraft guns ready' with its place and level, is not said a
    // second time as a line of news.)
    const built = h.kind === 'info' ? /^The (anti-aircraft guns|airfields|searchlights) at (.+) are (?:in place|ready): level \d+\.$/.exec(h.text) : null;
    // (The headline gives a place its article, "at the Ruhr": the delivery row has the bare name.)
    if (built && card.home.some((x) => x.bare && x.region !== undefined && g.regions[x.region]?.name === built[2].replace(/^the /, '') && x.text.toLowerCase().startsWith(built[1]))) { used.add(h); continue; }
    // (A quiet month in Sweden said "1 infantry corps ready, Gothenburg" and under it "XI Corps has finished forming at
    // Stockholm and is ready for orders", the same corps: it had marched on to where he sends the new ones. The plain
    // sentence is not said a second time; one that tells more, of the veterans in it or of a place that was full, is.)
    const formedAt = h.kind === 'info' ? /^(.+) has finished forming at [^,]+ and is ready for orders\.$/.exec(h.text) : null;
    if (formedAt && raised.has(formedAt[1])) { used.add(h); continue; }
    // (An empty store is told by its own line, below: the rules' news of it is not said twice.)
    if (h.kind === 'info' && dry.some((d) => d.news.test(h.text))) { used.add(h); continue; }
    if (h.kind === 'info') news.push(h);
  }
  // The other news of home, in the lines the box has left. The three foot boxes share one height: three items of
  // two lines beside a lead story, five on a quieter card. What was delivered comes first and takes its lines;
  // each line of news is then given whole while lines last (fitFoot).
  const slots = card.lead ? 3 : 5;
  const goodLines = (x: { count: number; text: string; place?: string }): number => (x.text.length + (x.place ? 0.86 * x.place.length + 1 : 0) > 28 ? 2 : 1);
  const signed = card.home.length + card.research.length;
  const taken = card.home.reduce((n, x) => n + goodLines(x), 0) + card.research.reduce((n, t) => n + linesAt(`Research complete: ${t}.`, FOOT_ROOM.home), 0);
  // A march that halts wants his orders and comes first; armies that arrive at one place are one line; and where
  // the town held, the staff speaks of the battle there and not of its loss.
  // (By the bare name a label was made from: with the switch on a label may read "The Valdai", and the staff's line is
  // matched as shipped.)
  const held = new Set(ranked.filter((x) => x.row.tag === 'HELD' || x.row.tag === 'BESIEGED').map((x) => bareOf.get(x.row) ?? x.row.place));
  const said: { text: string; full: string; hs: Headline[]; short?: string }[] = [];
  // (Several commands' establishments lowered in a month are one line, summed from their own lines, which the reports
  // keep; with one, its own line. The UI director, 25 November 2026, 05:45Z. It is the foot's first line, ahead of
  // the air commands that form: the UI director, 14:06Z.)
  const lowered = news.filter((x) => loweredOf(x.text));
  const sum = loweredSum(lowered.map((x) => x.text));
  if (sum) said.push({ text: sum.text, full: sum.text, hs: lowered, short: sum.short });
  // (One command's own line has its short form too, "Luftflotte 1 cut back: 200 aircraft struck off": 15:04Z.)
  else for (const h of lowered) said.push({ text: first(h.text), full: h.text, hs: [h], short: loweredShort(h.text) ?? undefined });
  // (An army's corps that halt together are one line since 24 December 2026, marches.ts: "X and 4 more corps have halted at ... on their march to ...".)
  for (const h of news.filter((x) => / ha(?:s|ve) halted at .+ on (?:its|their) march to /.test(x.text))) said.push({ text: first(h.text), full: h.text, hs: [h] });
  // (Dummy armies found out that got no band: one line, by the news' own title.)
  const shams = news.filter((x) => SHAM_SEEN.test(x.head ?? ''));
  if (shams.length) said.push({ text: shams.length === 1 ? shams[0].head! : `${count(shams.length)} dummy armies are seen through, ${listOf(shams.map((x) => SHAM_SEEN.exec(x.head!)![1]))}`, full: shams.map((x) => x.text).join(' '), hs: shams });
  const arrivals = new Map<string, Headline[]>();
  for (const h of news) { const m = /^(.+) has arrived at (.+)\.$/.exec(h.text); if (m) arrivals.set(m[2], [...(arrivals.get(m[2]) ?? []), h]); }
  for (const h of news) {
    if (said.some((s) => s.hs.includes(h))) continue;
    const m = /^(.+) has arrived at (.+)\.$/.exec(h.text);
    const same = m ? arrivals.get(m[2])! : [];
    if (m && same.length > 1) { said.push({ text: `${m[1]} and ${same.length - 1} more corps have arrived at ${m[2]}`, full: same.map((x) => x.text).join(' '), hs: same }); continue; }
    const lost = /^Your staff on the loss of ([^:]+):/.exec(h.text);
    const fixed = lost && held.has(lost[1].replace(/^the /, '')) ? h.text.replace(`the loss of ${lost[1]}`, `the battle at ${lost[1]}`) : h.text;
    // (A directive is said as its chip says it: who set it, and its title.)
    const dir = /^A directive from ([^:]+): /.exec(h.text), title = dir ? N.gov?.dir?.title : undefined;
    said.push({ text: dir && title ? `A directive from ${dir[1]}: ${title}` : first(fixed), full: h.all ?? fixed, hs: [h] });
  }
  const fit = (): { text: string; at: number }[] => fitFoot(said.map((s) => s.text), opts.whole ? Infinity : signed ? FOOT_ROOM.home : FOOT_ROOM.homeWide, slots * 2 - taken - dry.length, Math.min(3, slots - signed - dry.length), said.map((s) => s.short));
  let fitted = signed + dry.length < slots ? fit() : [];
  // (The air commands that form in a month, where their lines do not all fit, are one line: "4 air commands formed",
  // given as the UI director words it, with no full stop. The UI director, 25 November 2026, 14:06Z. A line the card
  // would show cut counts as not fitting: where a summed form exists, a cut line is never shown, 15:04Z.)
  const forms = said.filter((s) => s.hs.length === 1 && AIR_FORMS.test(s.hs[0].text));
  let formed: string | null = null;
  if (forms.length > 1 && forms.some((s) => !fitted.some((f) => said[f.at] === s && !f.text.endsWith('…')))) {
    formed = `${forms.length} air commands formed`;
    said.splice(said.indexOf(forms[0]), 1, { text: formed, full: forms.map((s) => s.full).join(' '), hs: forms.flatMap((s) => s.hs) });
    for (const s of forms.slice(1)) said.splice(said.indexOf(s), 1);
    fitted = fit();
  }
  for (const d of dry) { card.also.push(opts.whole ? d.text : d.short); card.alsoFull.push(d.full); }
  if (dry.length) card.dry = dry.length;
  for (const f of fitted) {
    card.also.push(formed !== null && f.text === `${formed}.` ? formed : f.text); card.alsoFull.push(said[f.at].full);
    for (const h of said[f.at].hs) used.add(h);
  }

  // ---- 7. Elsewhere: a flag and one line a war, the greatest event first -------------------------------------
  const weight: Record<Headline['kind'], number> = { war: 0, fall: 1, battle: 2, event: 3, info: 9, goal: 9, honour: 9, letter: 9 };
  // (News with a line of its own for this card stands before a battle's line for its country: sheet 25, box 5.)
  const newsRank = (h: Headline): number => (h.card ? weight.fall + 0.5 : weight[h.kind]);
  const seenNat = new Set<string>();
  const abroad: ReadLine[] = [];
  // (Of the same kind of news: the war on land before the sea and the air, and a city's news before a field's.)
  const armRank = (h: Headline): number => (h.arm === 'air' ? 2 : h.arm === 'sea' ? 1 : 0);
  const cityRank = (h: Headline): number => { const r = h.region !== undefined ? g.regions[h.region] : undefined; const s = r ? townSize(g, r) : ''; return s === 'capital' ? 0 : s === 'city' ? 1 : 2; };
  for (const h of [...hs].filter((x) => !used.has(x) && !!x.nat && !!g.nations[x.nat] && !mine(x.nat) && weight[x.kind] < 9 && !x.warn && !NOBODY_MET.test(x.text)).sort((a, b) => newsRank(a) - newsRank(b) || armRank(a) - armRank(b) || cityRank(a) - cityRank(b) || Number(foe(b.nat) || side(b.nat)) - Number(foe(a.nat) || side(a.nat)))) {
    if (seenNat.has(h.nat!)) continue;
    seenNat.add(h.nat!);
    abroad.push(h);
  }
  // (Each whole while the box's lines last; one that will not fit is cut, or stays in the newsreel: fitFoot.)
  for (const f of fitFoot(abroad.map((h) => h.card ?? first(h.text)), opts.whole ? Infinity : FOOT_ROOM.elsewhere, slots * 2, slots)) {
    const h = abroad[f.at];
    card.elsewhere.push({ nat: h.nat!, text: f.text, full: h.all ?? h.text, ...(h.region !== undefined ? { region: h.region } : {}) });
    used.add(h);
  }

  // ---- 8. Letters -------------------------------------------------------------------------------------------
  for (const h of hs) if (h.kind === 'letter') { card.letters.push({ text: h.text, by: h.by ?? 'A soldier', ...(h.unit !== undefined ? { unit: h.unit } : {}) }); used.add(h); }
  card.more = hs.filter((h) => !used.has(h)).length;
  for (const x of [...card.bands, ...card.rows, ...(card.lead ? [card.lead] : [])]) x.when = dateWords(x);
  return card;
}

// ---- The line when a store is empty -----------------------------------------------------------------------------
/**
 * His stores of oil and supplies that stand at nothing, as AT HOME says them first: what came in this month for what was
 * needed, and on a hover what that does and where to look. The store itself is read and not the news of it, which the
 * rules write once and only from the month that less than 99.5% of the need came in: in June 1943 Japan's tanks were dry
 * with 99.6% of the need still met, and nothing was said. A store no country keeps (N.res) is never empty.
 */
function dryStores(g: Game, me: string): { text: string; short: string; full: string; news: RegExp }[] {
  const st = g.nations[me]?.res;
  if (!st) return [];
  const out: { text: string; short: string; full: string; news: RegExp }[] = [];
  // (Under the whole need, or it is no shortage: a country that needs nothing keeps nothing.)
  if (st.oil <= 1e-9 && st.oilMet < 1) {
    const some = st.oilMet < 0.995;
    out.push({ short: 'The oil has run out.', news: /^The oil has run out\./,
      text: some ? `The oil has run out: only ${Math.round(st.oilMet * 100)}% of what the forces need came in this month.` : 'The oil has run out: from now on the forces have only what comes in each month.',
      full: `${some ? `The oil has run out. Only ${Math.round(st.oilMet * 100)}% of what the forces need came in this month: tanks, aircraft and ships are short of fuel.` : 'The oil has run out. This month brought in as good as all the forces need, but no store is left: when less comes in, tanks, aircraft and ships are short of fuel.'} Click OIL at the top of the screen to see where it comes from and what is stopping it.` });
  }
  if (st.sup <= 1e-9 && st.supMet < 1) {
    const some = st.supMet < 0.995;
    out.push({ short: 'The depots are empty.', news: /^The depots are empty\./,
      text: some ? `The depots are empty: only ${Math.round(st.supMet * 100)}% of the supplies the nation needs came in this month.` : 'The depots are empty: from now on the nation has only the supplies that come in each month.',
      full: `${some ? `The depots are empty. Only ${Math.round(st.supMet * 100)}% of the supplies the nation needs came in this month: the armies fight weaker, fewer replacements go out and factories stand idle.` : 'The depots are empty. This month brought in as good as all the supplies the nation needs, but no store is left: when less comes in, the armies fight weaker and factories stand idle.'} Click SUPPLIES at the top of the screen to see why.` });
  }
  return out;
}

// ---- The line when men run out (ruling 133(d)(1), `fl-men-out`) -------------------------------------------------

/** What money alone still buys, by the rules: everything in the arsenal that takes no men from the reserve. */
export function moneyBuys(g: Game, nat: string): string[] {
  const n = g.nations[nat];
  const out = ['anti-aircraft guns', 'fortifications', 'factories', 'airfields', 'aircraft'];
  if (g.regions.some((r) => r.owner === nat && r.ctrl === nat && yardLevel(g, r) > 0)) out.push('warships');
  if (n && bureauCost(n) !== null) out.push('research teams');
  return out;
}

/**
 * The line when men run out (ruling 133(d)(1)): "The reserve of men is empty and 153,343 lies unspent. Money alone
 * still buys: anti-aircraft guns, fortifications, factories, airfields, aircraft, warships and design teams." Null
 * while the reserve can still fill a corps of one division, or the treasury holds no more than three months' income.
 * The grand campaign only. Words: it changes nothing.
 */
export function menOutLine(g: Game, nat: string): string | null {
  const n = g.nations[nat];
  if (!n?.alive || !menRules(g) || raisable(g, nat, 1) >= 1) return null;
  const L = ledger(g, nat);
  if (L.gross <= 0 || L.treasury <= 3 * L.gross) return null;
  const buys = moneyBuys(g, nat);
  const list = buys.length > 1 ? `${buys.slice(0, -1).join(', ')} and ${buys[buys.length - 1]}` : buys[0];
  return `The reserve of men is empty and ${Math.floor(L.treasury * BUDGET.scale + 1e-6).toLocaleString('en-US')} lies unspent. Money alone still buys: ${list}.`;
}

/** The line is said the first month the men are out and then every third (the month card marks it seen: cardSeen). */
const menOutDue = (g: Game, nat: string): boolean => { const from = g.flags[`menout:${nat}`]; return from === undefined || (g.turn - from) % 3 === 0; };

/**
 * The page has shown the player this month's card: marks what is said once or in turn, so that both games say it
 * alike. THE SKY's tip (ruling 143(g)) and the line when men run out (133(d)(1)). Never called in a war nobody plays.
 */
export function cardSeen(g: Game, card: MonthCard): void {
  if (card.sky?.tip) g.flags['wx:tip'] = g.turn;
  const me = card.viewer;
  if (!me) return;
  const key = `menout:${me}`;
  if (!menOutLine(g, me)) delete g.flags[key];
  else if (card.menOut && g.flags[key] === undefined) g.flags[key] = g.turn;
}
