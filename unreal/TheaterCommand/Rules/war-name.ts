// (Release 2, row goodname; Brian, 26 December 2026: "how your actions inpacts how others treat you if you keep your
// word", "how you respond and your actions impact how other nations see you as a friend, enemy, or neutral country",
// "feel like your apart of an alliance if you want to be or go it alone", "if you start fading away you will sometimes be
// called out by your allies to help or they sometimes dont care".) WHERE YOU STAND: the page of the war table that shows
// how every country sees the player and why, what that changes, the part of the war he carries beside his allies, and his
// place among the alliances, with the ways out of it and back in. The game's side draws what stands here and nothing else
// (Campaign/WarTableLook.cpp, Standing); the reckoning is src/campaign/goodname.ts, allycalls.ts and ownroad.ts.
//
// What he has picked on the page is kept here and not in the save: until he says yes to a question nothing has happened.

import { letDown, partsOf } from '../../../src/campaign/allycalls';
import { DIPLOMACY, majorsOf } from '../../../src/campaign/diplomacy';
import { allied, atWar, bloc, fieldArmy } from '../../../src/campaign/game';
import * as N from '../../../src/campaign/goodname';
import { LEAGUE, pathOptions } from '../../../src/campaign/league';
import { askGone, faithIn, foesWith, lettersNow, monthName, promiseStands } from '../../../src/campaign/meeting';
import { leaderOf } from '../../../src/campaign/noscript';
import * as R from '../../../src/campaign/ownroad';
import { orderPath } from '../../../src/campaign/turn';
import type { Game } from '../../../src/campaign/types';
import { patronOf } from '../../../src/campaign/world';
import { turnToDate } from '../../../src/core/ticket';
import { listed } from './page-words';

export type NameTone = 'good' | 'fair' | 'bad' | 'dim';
export interface NameButton { label: string; act: string; ok: boolean; tip: string; on?: boolean }
/** One country on the ladder: how it sees him, from -100 to 100; whether that warmed (1) or cooled (-1) lately. */
export interface NameRow { nat: string; name: string; v: number; regard: N.Regard; tag: string; moved: number; act: string; on: boolean }
export interface NamePick { nat: string; name: string; v: number; regard: N.Regard; badge: string; tone: NameTone; why: { text: string; v: number }[]; meansHead: string; means: string[] }
/** His part of the alliance's war: each member's share of its army, and of its fighting. */
export interface NamePart { head: string; text: string; badge: string; tone: NameTone; note: string; bars: { nat: string; name: string; army: number; work: number; me: boolean }[] }
/** One thing he did that countries still remember: how much of it is left (1 fresh, 0 forgotten), and when it is gone. */
export interface NameDeed { when: string; text: string; fades: string; good: boolean; left: number }
export interface NameAsk { title: string; lines: string[]; yes: NameButton; no: NameButton }
export interface NamePlace { head: string; text: string; buttons: NameButton[]; ask: NameAsk | null }
export interface NamePage {
  lead: string;
  counts: { friend: number; neutral: number; enemy: number };
  tabs: NameButton[];
  rowsHead: string;
  rows: NameRow[];
  pick: NamePick | null;
  recordHead: string;
  record: NameDeed[];
  /** Under the chip "What you did": every deed still remembered, the newest first, in the ladder's place. Empty under the other chips. */
  all: NameDeed[];
  part: NamePart | null;
  place: NamePlace;
}

interface Draft { seed: number; me: string; turn: number; tab: string; pick: string; ask: string }
const blank = (seed = 0, me = '', turn = 0): Draft => ({ seed, me, turn, tab: 'main', pick: '', ask: '' });
let D: Draft = blank();
/** Forgets what was picked on the page (a new war; a test). */
export const nameReset = (): void => { D = blank(); };
/** The page's picks belong to one war and one seat. (Every campaign started from the menu has the same seed: a list, a country
 *  or an open question from the last war would have stood on the page of a new one. An older month loaded is a new sitting too.) */
function sameWar(g: Game): void {
  if (D.seed !== g.seed || D.me !== (g.human ?? '') || g.turn < D.turn) D = blank(g.seed, g.human ?? '', g.turn);
  D.turn = g.turn;
}

const nm = (g: Game, nat: string, start = false): string => N.called(g, nat, start);
const bare = (g: Game, nat: string): string => (nat === 'UK' ? 'Britain' : g.nations[nat].name);
const btn = (label: string, act: string, tip = '', ok = true, on = false): NameButton => ({ label, act, ok, tip, ...(on ? { on } : {}) });
const pct = (x: number): string => `${Math.round(x * 100)}%`;
/** The largest armies first, and no more than `n` by name: "Germany, Japan, Spain and 5 more". */
const some = (g: Game, xs: string[], n: number, start = false, more = 'more'): string => {
  // (One left over is named too: a pretend Australia read "Your wars with Germany, Japan, Italy and 1 others go on.")
  const by = [...xs].sort((a, b) => (g.nations[b].armyPeak ?? 0) - (g.nations[a].armyPeak ?? 0) || (a < b ? -1 : 1)), names = by.slice(0, by.length === n + 1 ? n + 1 : n).map((x, k) => nm(g, x, start && k === 0));
  return by.length > n + 1 ? `${names.join(', ')} and ${by.length - n} ${more}` : listed(names);
};
const DEEDS = 'deeds';
const TABS: { id: string; label: string; head: string }[] = [
  { id: 'main', label: 'Who matters', head: 'THE GREAT POWERS, THE LARGEST OF YOUR ALLIES AND ENEMIES, AND WHOEVER CHANGED ITS MIND' },
  { id: 'allies', label: 'Your allies', head: 'THE COUNTRIES OF YOUR ALLIANCE' },
  { id: 'aside', label: 'Standing aside', head: 'COUNTRIES AT PEACE WITH YOU, OUTSIDE YOUR ALLIANCE' },
  { id: 'foes', label: 'At war with you', head: 'THE COUNTRIES YOU ARE AT WAR WITH' },
  // (His own record at full length: under a country with much to say of him the page had room for the newest deed only, and a
  // pretend Britain's two broken promises to the Soviet Union were out of sight on the page that judged it for them.)
  { id: DEEDS, label: 'What you did', head: 'ALL THAT THE WORLD STILL REMEMBERS OF YOU, THE NEWEST FIRST' },
];

/** Whether a country's view warmed or cooled in the last two months, by what he did. */
const moved = (g: Game, V: N.View): number => { const d = V.why.filter((x) => x.kind && x.turn! >= g.turn - 2).reduce((s, x) => s + x.v, 0); return d >= 3 ? 1 : d <= -3 ? -1 : 0; };

function rowsOf(g: Game, views: N.View[]): N.View[] {
  const big = new Set(majorsOf(g)), army = (nat: string): number => g.nations[nat].armyPeak ?? 0;
  // (Who matters: the great powers, the largest of his allies, of his enemies and of the allies he left, and the largest of those that changed their mind about him of late.)
  const top = (xs: N.View[], n: number): N.View[] => [...xs].sort((a, b) => army(b.nat) - army(a.nat) || (a.nat < b.nat ? -1 : 1)).slice(0, n);
  const few = new Set([...top(views.filter((V) => V.ally), 6), ...top(views.filter((V) => V.war), 4), ...top(views.filter((V) => g.goodname?.moved?.[V.nat] !== undefined), 6), ...top(views.filter((V) => g.goodname?.was?.[V.nat] !== undefined), 4)].map((V) => V.nat));
  const of = D.tab === 'allies' ? views.filter((V) => V.ally) : D.tab === 'aside' ? views.filter((V) => !V.ally && !V.war) : D.tab === 'foes' ? views.filter((V) => V.war)
    : views.filter((V) => big.has(V.nat) || few.has(V.nat));
  // (The warmest first: the page reads as a ladder from friends down to enemies; the larger country first among equals.)
  return of.sort((a, b) => b.v - a.v || army(b.nat) - army(a.nat) || (a.nat < b.nat ? -1 : 1));
}

/** What a country's view of him changes, each in a sentence that is true of the rules today. */
function meansOf(g: Game, V: N.View): string[] {
  const out: string[] = [], who = nm(g, V.nat, true);
  if (V.war) {
    if (R.ownWay(g)) { const w = R.wouldLetGo(g, V.nat); out.push(w.ok ? `It would let you out of this war. ${w.why}` : `It will not let you out of this war yet. ${w.why}`); }
    else out.push('You are at war. Only a country that goes its own way can ask an enemy to let it out.');
    return out;
  }
  if (V.ally) {
    const f = faithIn(g, V.nat), loyal = N.nameLoyal(g, V.nat);
    if (f <= 0.97) out.push(`What you promise counts for ${pct(f)} with it, so it asks more of you in a bargain.`);
    else if (f >= 1.03) out.push(`What you promise counts for ${pct(f)} with it, so it asks less of you in a bargain.`);
    else out.push('It takes your promises at their face value.');
    out.push(N.paysAhead(g, V.nat) ? 'It pays ahead for an attack you promise: your word is good with it.' : 'It pays for an attack you promise when it sees it. Keep a promise, and it pays ahead.');
    if (N.trustIn(g, V.nat) < N.NAME.credit.iou) out.push('It takes no favor owed from you.');
    if (loyal >= 0.15) out.push('It stands by its own promises to you more firmly.');
    else if (loyal <= -0.15) out.push('It goes back on a promise to you more easily.');
    out.push(V.regard === 'friend' ? 'If you are hard pressed, it sends help without being asked.' : V.regard === 'enemy' ? 'It no longer calls on you, and sends you nothing unasked. It is your ally in name only.' : 'It helps you when you ask, and for a price.');
    return out;
  }
  const shut = N.shutsDoor(g, g.human!, V.nat), court = N.courtMul(g, g.human!, V.nat), drift = N.nameDrift(g, V.nat);
  if (shut) out.push('It hears no envoy of yours, and does not trade with you.');
  else if (Math.abs(court - 1) >= 0.05) out.push(`Your envoys get ${pct(court)} as far with it as another country's would.`);
  if (drift) out.push(`It drifts ${V.deeds > 0 ? 'toward' : 'away from'} your alliance a little each month, for what you did.`);
  out.push(V.regard === 'friend' ? 'It thinks twice before it starts a war with you.' : V.regard === 'enemy' ? 'It is quicker to start a war with you.' : `${who} weighs a war with you as it would with anybody.`);
  return out;
}

function pickOf(g: Game, V: N.View): NamePick {
  const badge = V.war ? 'AT WAR WITH YOU' : V.regard === 'friend' ? 'COUNTS YOU A FRIEND' : V.regard === 'enemy' ? (V.ally ? 'ALLY IN NAME ONLY' : 'SEES AN ENEMY') : V.ally ? 'A COOL ALLY' : 'NEITHER FRIEND NOR ENEMY';
  const tone: NameTone = V.war || V.regard === 'enemy' ? 'bad' : V.regard === 'friend' ? 'good' : V.ally ? 'fair' : 'dim';
  const why = V.why.filter((x) => Math.abs(x.v) >= 0.5).slice(0, 6).map((x) => ({ text: `${x.say}.`, v: Math.round(x.v) }));
  return { nat: V.nat, name: bare(g, V.nat), v: V.v, regard: V.regard, badge, tone, why, meansHead: 'WHAT THAT CHANGES', means: meansOf(g, V) };
}

function partOf(g: Game): NamePart | null {
  const P = partsOf(g), B = g.goodname;
  if (!P) return null;
  const me = P.all[0], a = R.allianceOf(g);
  // (One whose army carries its share by holding its ground, with no blow of its own in half a year: a pretend Germany with nine
  // tenths of the Axis's fighting on its front read "A LIGHT SHARE" and "Your allies carry more of the war than you do".)
  // (And one who carries his share without a blow of his own while a word of his to an ally stands open, allycalls.ts `gap`:
  // he holds no line, and is neither blamed nor praised until the word is kept or broken.)
  const word = P.held > 0 && me.ofWork < N.NAME.part.most;
  const badge = P.excuse ? 'NOBODY ASKS MORE' : P.light ? 'FADING' : P.full ? 'PULLING YOUR WEIGHT' : word ? 'A PROMISE OPEN' : P.held ? 'HOLDING THE LINE' : P.still ? 'A QUIET WAR' : 'A LIGHT SHARE';
  const tone: NameTone = P.excuse ? 'dim' : P.light ? 'bad' : P.full ? 'good' : P.still ? 'dim' : 'fair';
  const idle = B?.idle ?? 0, steady = B?.steady ?? 0;
  // (A call that waits for his answer, and a word he gave to one, come before the staff's reckoning: the page read "your
  // allies do not mind" beside the letter of one that did. A shrug counts only while it is the last thing an ally said.)
  // (Only from allies that are still there, meeting.ts stillAlly: a pretend Japan's page read "Germany counts on your word" in
  // the month Germany was beaten.)
  const waits = [...new Set(lettersNow(g).filter((l) => l.call && !askGone(g, l)).map((l) => bare(g, l.nat)))];
  const givenTo = [...new Set((g.council?.pledges ?? []).filter((v) => v.call && v.by === g.human && promiseStands(g, v)).map((v) => v.to))], given = givenTo.map((x) => bare(g, x));
  // (An ally he let down before, allycalls.ts letDown, does not "count on" a second word: it waits to see.)
  const again = givenTo.length > 0 && givenTo.every((x) => letDown(g, x));
  const shrug = B?.shrugged !== undefined && (B.called === undefined || B.shrugged > B.called);
  // (Outside both great alliances, beside a country allied to him alone: a pretend Japan of 1942 with Manchukuo read "YOUR
  // PART IN THE WAR OF THE ALLIANCE" and "94% of your alliance's army" above "You go your own way". Its partner is named,
  // in the notes too, which read "Your allies carry more of the war than you do" and "an enemy of your alliance".)
  const mate = P.all.length === 2 ? nm(g, P.all[1].nat) : 'your allies', one = !a && P.all.length === 2 ? nm(g, P.all[1].nat, true) : null;
  // (A front without a blow of his own is about to count against him, allycalls.ts `soon`: the page says so before it turns,
  // and promises no thanks that would not come. A pretend Britain led by its staff read "PULLING YOUR WEIGHT" one month and
  // "FADING" the next, and had China's letter the month after.)
  const warn = P.soon ? ` But your army has struck no blow of its own for ${N.NAME.part.quiet - P.soon} months. After ${N.NAME.part.quiet}, ${one ? `${mate} may call on you when it is hard pressed` : 'an ally that is hard pressed may call on you'}.` : '';
  const note = waits.length ? `${listed(waits)} ${waits.length === 1 ? 'has' : 'have'} called on you. The letter lies under LETTERS AND PROMISES. No answer at all is the worst answer.`
    : given.length ? `${listed(given)} ${again ? `${given.length === 1 ? 'waits' : 'wait'} to see whether your word holds this time` : `${given.length === 1 ? 'counts' : 'count'} on your word`}. Keep it, and ${a ? 'the whole alliance' : 'every country'} hears of it.`
    : P.excuse ?? (P.light ? `${P.quiet ? `Your army has struck no blow at an enemy ${a ? 'of your alliance' : `you share with ${mate}`} for ${P.quiet} months.` : `Your part has been light for ${idle <= 1 ? 'a month' : `${idle} months`}.`} ${idle < N.NAME.calls.idle && !P.quiet ? (one ? `${one} notices after three.` : 'Allies notice after three.') : shrug ? (one ? `${one} does not mind for now: its own war goes well. That changes when it turns.` : 'Your allies do not mind for now: their own war goes well. That changes when it turns.') : one ? `${one} may call on you when it is hard pressed. While its own war goes well, it will not mind.` : 'An ally that is hard pressed may call on you. One whose war goes well will not mind.'}`
    : P.full ? (steady && !P.soon ? `Carry your share for ${N.NAME.part.after - steady === 1 ? 'one more month' : `${N.NAME.part.after - steady} more months`} and ${one ? mate : 'your allies'} will remember it.` : one ? `${one} sees that you carry your share.` : 'Your allies see that you carry your share.') + warn
    : word ? `You carry your share, though your army has struck no blow of its own for ${P.held} months. While your word to an ally stands open, nobody blames you for that, and nobody thanks you for it either.`
    : P.held ? `Your army carries its share by holding its ground, and has struck no blow of its own for ${P.held} months. Nobody blames you for that, and nobody thanks you for it either.`
    : P.still ? (a ? 'Your alliance fights little these months, and nobody counts who does more.' : `You and ${mate} fight little these months, and nobody counts who does more.`)
    // ("Yet" is for a war in which no ally has called on him: a pretend Japan read "Nobody has said anything yet" the month
    // after Germany's call.)
    : (one ? `${one} carries more of the war than you do, for its size. ${B?.called === undefined ? 'It has said nothing yet.' : 'It is not calling on you now.'}` : `Your allies carry more of the war than you do, for their size. ${B?.called === undefined ? 'Nobody has said anything yet.' : 'No ally is calling on you now.'}`) + warn);
  // (Members of his alliance that are at war with no enemy of his are in none of these figures. Where they are a large part
  // of it, the page says so: the same Japan, having joined the Axis at war with China alone, read "You field 94% of your
  // alliance's army" over two bars, its own and Manchukuo's, with Germany nowhere.)
  const out = a ? Object.keys(g.nations).filter((x) => x !== g.human && g.nations[x].alive && !g.nations[x].dormant && allied(g, g.human!, x) && !foesWith(g, x).length) : [];
  const apart = out.reduce((s, x) => s + fieldArmy(g, x), 0) >= P.all.reduce((s, x) => s + x.army, 0) * N.NAME.part.apart;
  return {
    head: (a ? `YOUR PART IN THE WAR OF ${a.name}` : `YOUR PART BESIDE ${mate}`).toUpperCase(), badge, tone, note,
    text: !a ? `You field ${pct(me.ofArmy)} of the army you and ${mate} have between you, and carry ${pct(me.ofWork)} of the fighting in the last three months.`
      : apart ? `Among the allies at war with your enemies, you field ${pct(me.ofArmy)} of the army and carry ${pct(me.ofWork)} of the fighting in the last three months. ${some(g, out, out.length === 3 ? 3 : 2, true, 'others')} ${out.length === 1 ? 'is' : 'are'} at war with none of them, and ${out.length === 1 ? 'is' : 'are'} not counted.`
      : `You field ${pct(me.ofArmy)} of your alliance's army and carry ${pct(me.ofWork)} of its fighting in the last three months.`,
    bars: P.all.slice(0, 5).map((x, k) => ({ nat: x.nat, name: bare(g, x.nat), army: x.ofArmy, work: x.ofWork, me: k === 0 })),
  };
}

/** What he did, the newest first: each as the world tells it, with how long it will be told. */
function recordOf(g: Game, most = 6): NameDeed[] {
  if (most <= 0) return [];
  const out: NameDeed[] = [], list = g.goodname?.deeds ?? [];
  for (let i = list.length - 1; i >= 0 && out.length < most; i--) {
    const d = list[i], row = N.NAME.deeds[d.kind], to = (d.to ?? []).filter((x) => g.nations[x]);
    // (A deed done again and again, with nothing between, stands once and counts in its own words, as it does among a
    // country's reasons: a steady player's six rows read "You carried your part of the war." four times over. The row
    // keeps the date and the fading of the newest.)
    const many = (N.NAME.says[d.kind] as string[])[2];
    let n = 1;
    if (many) while (i > 0 && list[i - 1].kind === d.kind) { i--; n++; }
    const text = n > 1 ? many.replace('{M}', String(n * N.NAME.part.after)) : N.NAME.says[d.kind][1].replace('{N}', to.length ? some(g, to, 2, N.NAME.says[d.kind][1].startsWith('{N}')) : 'a friend');
    const gone = d.turn + row.months, weight = row.to || row.mates || row.world;
    out.push({
      when: turnToDate(d.turn).label, text: `${text}.`, good: weight > 0, left: N.left(g, d),
      fades: row.keep > 0 ? (g.turn >= gone ? 'Never quite forgotten.' : `Fades by ${turnToDate(gone).label}, never quite forgotten.`) : `Forgotten by ${turnToDate(gone).label}.`,
    });
  }
  return out;
}

const sideName = (b: string): string => (b === 'axis' ? 'the Axis' : b === 'allies' ? 'the Allies' : LEAGUE.name);

/** The question he is asked before anything that cannot be taken back, with what would come of it. */
function askOf(g: Game, up: boolean): NameAsk | null {
  const [what, arg] = D.ask.split('.'), no = btn('NO, STAY AS YOU ARE', 'table:name:no', 'Nothing happens.');
  const yes = (label: string): NameButton => btn(label, 'table:name:yes', up ? 'It is done today.' : 'Not in your month.', up);
  if (what === 'notice' || what === 'walk') {
    const F = R.leaveForecast(g);
    if (!F) return null;
    const walk = what === 'walk', lines: string[] = [];
    lines.push(walk ? `You are gone today. ${some(g, F.allies, 3, true)} wake${F.allies.length === 1 ? 's' : ''} up to the news.` : `Your allies are told today. You stay until ${monthName(F.due)}, and can change your mind until then.`);
    if (F.home || F.theirs) lines.push(`${F.home ? `${F.home === 1 ? 'One corps of yours' : `${F.home} corps of yours`} on allied ground ${F.home === 1 ? 'comes' : 'come'} home` : ''}${F.home && F.theirs ? ', and ' : ''}${F.theirs ? `${F.theirs === 1 ? 'one allied corps leaves' : `${F.theirs} allied corps leave`} your soil` : ''}.`.replace(/^./, (c) => c.toUpperCase()));
    if (F.back) lines.push(`${F.back === 1 ? 'One place' : `${F.back} places`} you hold for an ally ${F.back === 1 ? 'goes' : 'go'} back to it.`);
    // (With notice a favor he owes is not among what falls away: the ally calls it in while he is still there. meeting.ts allyWrites.)
    const owes = !walk && (g.council?.pledges ?? []).some((v) => !v.end && v.kind === 'favor' && v.by === g.human);
    if (F.promises) lines.push(walk ? `${F.promises === 1 ? 'Your open promise is' : `Your ${F.promises} open promises are`} broken, and counted against your word.` : owes ? `An ally you owe a favor asks you to pay it before you go, or calls the deal off.${F.promises > 1 ? ' Your other open promises fall away, and nobody blames you.' : ''}` : `${F.promises === 1 ? 'Your open promise falls' : `Your ${F.promises} open promises fall`} away, and nobody blames you.`);
    if (F.with.length) lines.push(`${some(g, F.with, 4, true)} ${F.with.length === 1 ? 'goes' : 'go'} with you. Together you found ${LEAGUE.full}, and you lead it.`);
    lines.push(F.wars.length ? `Your ${F.wars.length === 1 ? 'war' : 'wars'} with ${some(g, F.wars, 3, false, 'others')} ${F.wars.length === 1 ? 'goes' : 'go'} on. ${F.with.length ? `Outside ${F.from}` : 'Alone'}, you can ask an enemy to let you out.` : 'You are at peace, and nobody\'s war is yours any more.');
    lines.push(walk ? 'Every ally you leave remembers it for the rest of the war, and the whole world hears that you walk out on your friends.' : 'Your old allies think a little less of you for about two years. Nobody else holds it against you.');
    return { title: walk ? `Walk out of ${F.from} tonight?` : `Leave ${F.from} in ${monthName(F.due)}?`, lines, yes: yes(walk ? 'WALK OUT TONIGHT' : 'GIVE NOTICE'), no };
  }
  if (what === 'peace' && g.nations[arg]?.alive && atWar(g, g.human!, arg)) {
    const w = R.wouldLetGo(g, arg), old = Object.keys(g.goodname?.was ?? {}).filter((x) => g.nations[x]?.alive && atWar(g, x, arg));
    const lines = [w.ok ? `${nm(g, arg, true)} would agree. ${w.why}` : `${nm(g, arg, true)} would say no. ${w.why}`, 'The war between you ends the same day. Each takes home what is its own, and neither can attack the other for a while.'];
    if (old.length) lines.push(`${some(g, old, 3, true)} ${old.length === 1 ? 'fights' : 'fight'} on against it, and will hold your peace against you.`);
    return { title: `Ask ${nm(g, arg)} to let you out of the war?`, lines, yes: yes('ASK FOR PEACE'), no };
  }
  if (what === 'join') {
    const o = pathOptions(g, g.human!).find((x) => x.id === arg);
    if (!o || !o.ok) return null;
    const side = arg === 'join' ? LEAGUE.name : sideName(arg), was = Object.keys(g.goodname?.was ?? {}).filter((x) => g.nations[x]?.alive && g.turn - g.goodname!.was![x] < N.NAME.leave.again);
    const b = arg === 'join' ? 'league' : arg, turned = was.filter((x) => bloc(g.nations[x]) !== b && g.nations[x].atWar.some((e) => g.nations[e]?.alive && bloc(g.nations[e]) === b));
    const lines = [`You give your word to ${side}. Its members count you an ally from today, and its wars may become yours.`];
    if (turned.length) lines.push(`${some(g, turned, 3, true)} ${turned.length === 1 ? 'is' : 'are'} at war with it, and you left ${turned.length === 1 ? 'it' : 'them'} not long ago. To the world you turn on your old friends: it is the worst thing a country can do to its name.`);
    lines.push('You can leave again, with notice or without. Each time costs you more.');
    return { title: `Join ${side}?`, lines, yes: yes(`JOIN ${side.toUpperCase()}`), no };
  }
  return null;
}

function placeOf(g: Game, up: boolean): NamePlace {
  const me = g.human!, a = R.allianceOf(g), B = g.goodname, ask = askOf(g, up);
  if (!ask) D.ask = '';
  const not = up ? '' : 'Not in your month.';
  if (a && !R.ownWay(g)) {
    const lead = a.id === 'league' ? '' : leaderOf(g, a.id, DIPLOMACY.leaders), led = lead && lead !== me && g.nations[lead]?.alive ? `, which ${nm(g, lead)} leads` : lead === me ? `, and you lead ${a.id === 'allies' ? 'them' : 'it'}` : '';
    const notice = B?.notice;
    return {
      head: 'YOUR PLACE', ask,
      text: `You stand in ${a.name}${led}. ${notice ? `You have given notice, and leave in ${monthName(notice.due)}.` : 'Your allies call on you, and notice who shows up. You can leave with fair warning, or walk out overnight: the world remembers which.'}`,
      buttons: [
        notice ? btn('TAKE IT BACK', 'table:name:stay', not || 'You stay, and nobody holds the notice against you.', up) : btn('GIVE NOTICE', 'table:name:ask:notice', `You leave in ${N.NAME.leave.notice} months, and your allies are told today.`),
        btn('WALK OUT TONIGHT', 'table:name:ask:walk', 'You are gone today, and your old allies never forget it.'),
      ],
    };
  }
  // (A dominion signs when its mother country signs: he asks the mother country.)
  const follows = (e: string): boolean => { const m = patronOf(e); return !!m && g.nations[m]?.alive === true && atWar(g, me, m); };
  const foes = g.nations[me].atWar.filter((e) => g.nations[e]?.alive && !g.nations[e].dormant && !follows(e)).sort((x, y) => (g.nations[y].armyPeak ?? 0) - (g.nations[x].armyPeak ?? 0)).slice(0, 3);
  const buttons: NameButton[] = foes.map((e) => { const w = R.wouldLetGo(g, e); return btn(`ASK ${nm(g, e).toUpperCase()} FOR PEACE`, `table:name:ask:peace.${e}`, w.why, true); });
  // (The countries allied to him alone, where he stands in no alliance: they are named beside "You go your own way".)
  const pact = a ? [] : Object.keys(g.nations).filter((x) => x !== me && g.nations[x].alive && !g.nations[x].dormant && allied(g, me, x));
  const beside = pact.length > 2 ? 'your allies' : listed(pact.map((x) => nm(g, x)));
  for (const o of pathOptions(g, me)) {
    if (o.id !== 'axis' && o.id !== 'allies' && o.id !== 'join') continue;
    if (o.id === 'join' && (o.now || a)) continue;
    buttons.push(btn(`JOIN ${(o.id === 'join' ? LEAGUE.name : sideName(o.id)).toUpperCase()}`, `table:name:ask:join.${o.id}`, o.ok ? 'They would have you.' : o.why, o.ok));
  }
  return {
    head: 'YOUR PLACE', ask, buttons,
    text: a ? `You lead ${a.name}${B?.alone ? `, which you founded in ${turnToDate(B.alone).label}` : ''}. Its members go to war with you and make peace with you. No great power drags you into a war, and none comes when you are in trouble.`
      : `${B?.alone ? `You have gone your own way since ${turnToDate(B.alone).label}` : 'You go your own way'}${beside ? `, with ${beside} beside you. No great power` : '. Nobody'} drags you into a war, and you can deal with both sides. ${beside ? 'None' : 'Nobody'} comes when you are in trouble, either.`,
  };
}

/** The country the page opens on: the largest that changed its mind about him of late; else his alliance's leader, his largest enemy, the largest there is. */
function firstPick(g: Game, shown: N.View[]): string {
  const army = (V: N.View): number => g.nations[V.nat].armyPeak ?? 0, largest = (xs: N.View[]): N.View | undefined => xs.reduce<N.View | undefined>((m, V) => (!m || army(V) > army(m) ? V : m), undefined);
  const changed = largest(shown.filter((V) => g.goodname?.moved?.[V.nat] !== undefined));
  if (changed) return changed.nat;
  const a = R.allianceOf(g), lead = a && a.id !== 'league' ? leaderOf(g, a.id, DIPLOMACY.leaders) : '';
  if (lead && shown.some((V) => V.nat === lead)) return lead;
  return (largest(shown.filter((V) => V.ally)) ?? largest(shown.filter((V) => V.war)) ?? largest(shown))?.nat ?? '';
}

/** The page as it stands. `up`: it is his month, and he can act. */
export function namePage(g: Game, up: boolean): NamePage {
  sameWar(g);
  const views = N.viewers(g).map((n) => N.viewOf(g, n.id));
  const counts = { friend: 0, neutral: 0, enemy: 0 };
  for (const V of views) counts[V.regard]++;
  const tab = TABS.find((t) => t.id === D.tab) ?? TABS[0], all = tab.id === DEEDS;
  const shown = rowsOf(g, views);
  if (!(all ? views : shown).some((V) => V.nat === D.pick)) D.pick = firstPick(g, shown);
  const pick = views.find((V) => V.nat === D.pick), word = N.wordAbroad(g), deeds = g.goodname?.deeds.length ?? 0;
  const lead = !deeds ? 'Nobody has a reason yet to think better or worse of you than of anybody else. What you promise, and whether you keep it, is remembered.'
    : word >= 1.04 ? 'Your word is good. You have kept what you promised, and countries far away have heard of it.'
      : word <= 0.96 ? 'Your word is doubted. You have broken what you promised, and countries far away have heard of it.' : 'Countries remember what you did to them, and their friends hear of it. Small things fade in a year or two. A betrayal stays for the whole war.';
  return {
    lead, counts,
    tabs: TABS.map((t) => btn(t.label, `table:name:tab:${t.id}`, t.head[0] + t.head.slice(1).toLowerCase() + '.', true, t.id === tab.id)),
    rowsHead: all && !deeds ? 'NOTHING YET. WHAT YOU PROMISE, AND WHETHER YOU KEEP IT, IS WRITTEN DOWN HERE' : tab.head,
    rows: all ? [] : shown.map((V) => ({ nat: V.nat, name: bare(g, V.nat), v: V.v, regard: V.regard, tag: V.war ? 'AT WAR' : V.ally ? 'ALLY' : '', moved: moved(g, V), act: `table:name:pick:${V.nat}`, on: V.nat === D.pick })),
    pick: pick ? pickOf(g, pick) : null,
    // (Under "What you did" the record stands once, at full length, and not a second time under the country.)
    recordHead: 'WHAT THE WORLD REMEMBERS OF YOU', record: recordOf(g, all ? 0 : 6), all: all ? recordOf(g, deeds) : [],
    part: partOf(g),
    place: placeOf(g, up),
  };
}

/** A press on the page: what came of it in a line, and whether the war itself changed. Null where the press is not the page's. */
export function namePress(g: Game, p: string[], up: boolean): { note: string; dirty: boolean } | null {
  if (p[1] !== 'name') return null;
  sameWar(g);
  const done = (note = '', dirty = false): { note: string; dirty: boolean } => ({ note, dirty });
  switch (p[2]) {
    case undefined: return done();
    // (His record has no ladder of its own: the country he was reading stays beside it.)
    case 'tab': if (TABS.some((t) => t.id === p[3])) { D.tab = p[3]; if (p[3] !== DEEDS) D.pick = ''; } return done();
    case 'pick': if (g.nations[p[3]]) D.pick = p[3]; return done();
    case 'ask': D.ask = p[3] ?? ''; return done();
    case 'no': D.ask = ''; return done();
    case 'stay': return up ? done(R.takeBack(g), true) : done('It is not your month.');
    case 'yes': {
      if (!up) return done('It is not your month.');
      const [what, arg] = D.ask.split('.');
      D.ask = '';
      if (what === 'notice') return done(R.giveNotice(g), true);
      if (what === 'walk') return done(R.walkOut(g), true);
      if (what === 'peace' && arg) return done(R.askOut(g, arg), true);
      if (what === 'join' && (arg === 'axis' || arg === 'allies' || arg === 'join')) return orderPath(g, arg) ? done(`You have joined ${arg === 'join' ? LEAGUE.name : sideName(arg)}.`, true) : done('They will not have you today.');
      return done();
    }
  }
  return done();
}
