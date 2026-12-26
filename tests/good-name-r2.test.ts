// "Your word follows you" (release 2; Brian, 26 December 2026: "to make it feel like your apart of an alliance if you
// want to be or go it alone? and how your actions inpacts how others treat you if you keep your word", "if you start
// fading away you will sometimes be called out by your allies to help or they sometimes dont care", "how you respond and
// your actions impact how other nations see you as a friend, enemy, or neutral country"). src/campaign/goodname.ts,
// allycalls.ts and ownroad.ts behind g.flags.goodname. The gate: off, nothing is written and nobody is judged. On, one
// book of his deeds is read by every country in its own way; an ally that is pressed calls on a player who fades, one
// that is winning does not mind; and he can leave his alliance with notice or overnight, and the world knows which.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { beforeAll, describe, expect, it } from 'vitest';
import { atWar, bloc, createGame } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, orderDeclare, stepAI } from '../src/campaign/turn';
import * as M from '../src/campaign/meeting';
import * as N from '../src/campaign/goodname';
import * as R from '../src/campaign/ownroad';
import * as A from '../src/campaign/allycalls';
import type { BattleReport, Game, PledgeTerm } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { tableAct, tableRow, type TableView } from '../unreal/TheaterCommand/Rules/war-table';

const up = (g: Game): void => { for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g); beginHuman(g); };
const month = (g: Game): void => { endHuman(g); up(g); };
const clone = (g: Game): Game => loadGame(saveGame(g))!;
const press = (g: Game, a: string): TableView => tableAct(g, a, true);
const v = (g: Game, nat: string): number => N.viewOf(g, nat).v;

let italy: Game, germany: Game, britain: Game, fading: Game;
/** A seat in the grand campaign in its third month, with war meetings on, and the switch on or off. */
function seat(base: Game, on = true): Game {
  const g = clone(base);
  M.setMeeting(g, true);
  if (on) N.setGoodName(g, true);
  return g;
}
/** Battles that never were, for what an ally's staff counts: who attacked whom these months, and whether the place fell. */
function fought(g: Game, att: string, def: string, taken: boolean, n: number): void {
  for (let k = 0; k < n; k++) g.reports.push({ id: 900000 + g.reports.length, turn: g.turn, week: 1, region: 0, regionName: '', attNat: att, defNat: def, attackers: [], defenders: [], lines: [], aPower: 1, dPower: 1, odds: 1, level: 'draw', taken, attLost: 0, defLost: 0, prisoners: 0 } as unknown as BattleReport);
}
beforeAll(() => {
  const open = (nat: string): Game => { const g = startOpen(createGame(3, nat)); up(g); month(g); month(g); return g; };
  italy = open('ITA'); germany = open('GER'); britain = open('UK');
  // Italy goes to war beside Germany in November 1939 and does nothing for four months: the war is no longer young.
  fading = seat(italy);
  orderDeclare(fading, 'FRA');
  for (let k = 0; k < 4; k++) month(fading);
}, 240_000);

describe('Your word follows you: switched off', () => {
  it('nobody is judged, nothing is written, and nobody can leave', () => {
    const g = seat(italy, false);
    expect(N.nameOn(g)).toBe(false);
    N.note(g, 'broke', ['GER']);
    expect(g.goodname).toBeUndefined();
    expect(N.regardOf(g, 'GER')).toBe('neutral');
    expect([N.trustIn(g, 'GER'), N.wordAbroad(g), N.nameFaith(g, 'GER'), N.nameLoyal(g, 'GER'), N.courtMul(g, 'ITA', 'HUN'), N.nameDrift(g, 'HUN')]).toEqual([1, 1, 1, 0, 1, 0]);
    expect(N.shutsDoor(g, 'ITA', 'HUN')).toBeNull();
    expect(N.warName(g, 'FRA')).toBeNull();
    expect(A.partsOf(g)).toBeNull();
    expect(A.callMonth(g)).toBe(false);
    expect(R.alone(g)).toBe(false);
    expect(R.whyNotLeave(g)).not.toBeNull();
    expect(R.walkOut(g)).toBe('There is no alliance to leave.');
    expect(bloc(g.nations.ITA)).toBe('axis');
    expect(press(g, 'table:name').open).toBe('');
    expect(saveGame(g)).not.toContain('goodname');
  });
  it('a war with it switched on and off again is the war it was', () => {
    const g = seat(italy, false), h = seat(italy, false);
    expect(N.setGoodName(g, true)).toBe(true);
    N.note(g, 'kept', ['GER']);
    expect(N.setGoodName(g, false)).toBe(true);
    expect(saveGame(g)).toBe(saveGame(h));
    month(g); month(h);
    expect(saveGame(g)).toBe(saveGame(h));
  }, 60_000);
  it('with it on and nothing done, a month passes as it did, but for the book', () => {
    const g = seat(italy), h = seat(italy, false);
    month(g); month(h);
    const bare = (x: Game): string => { const c = clone(x); N.setGoodName(c, false); return saveGame(c); };
    expect(bare(g)).toBe(bare(h));
    expect(g.goodname?.deeds).toEqual([]);
  }, 60_000);
});

describe('Your word follows you: how a country sees him', () => {
  it('before anything is done: allies are friends, enemies are enemies, the rest neither', () => {
    const g = seat(italy), w = seat(britain);
    expect(N.viewOf(g, 'GER')).toMatchObject({ v: 40, regard: 'friend', ally: true, war: false });
    expect(N.viewOf(g, 'GER').why[0].say).toBe('It stands in your alliance');
    expect(N.viewOf(g, 'USA').regard).toBe('neutral');
    expect(N.viewOf(w, 'GER')).toMatchObject({ v: -60, regard: 'enemy', war: true });
    expect(N.viewOf(w, 'FRA').regard).toBe('friend');
    expect(N.trustIn(g, 'GER')).toBe(1);
  });
  it('a broken word: the one it was broken to minds most, his allies hear of it, strangers a little', () => {
    const g = seat(italy), was = { ger: v(g, 'GER'), svk: v(g, 'SVK'), usa: v(g, 'USA') };
    N.note(g, 'broke', ['GER']);
    expect(v(g, 'GER') - was.ger).toBe(-22);
    expect(v(g, 'SVK') - was.svk).toBe(-8);
    expect(v(g, 'USA') - was.usa).toBe(-4);
    expect(N.viewOf(g, 'GER').regard).toBe('neutral');
    expect(N.viewOf(g, 'GER').why.map((x) => x.say)).toContain('You broke your word to it');
    expect(N.viewOf(g, 'SVK').why.map((x) => x.say)).toContain('You broke your word to Germany');
    expect(N.trustIn(g, 'GER')).toBeCloseTo(0.78, 5);
    expect(N.wordAbroad(g)).toBeCloseTo(0.96, 5);
  });
  it('a second broken word counts nearly in full; a second kept one counts for less', () => {
    const g = seat(italy), h = seat(italy);
    N.note(g, 'broke', ['GER']); N.note(g, 'broke', ['GER']);
    expect(v(g, 'GER')).toBe(Math.round(40 - 22 - 22 * N.NAME.againBad));
    expect(N.viewOf(g, 'GER').why.map((x) => x.say)).toContain('You broke your word to it, twice');
    N.note(h, 'kept', ['GER']); N.note(h, 'kept', ['GER']);
    expect(v(h, 'GER')).toBe(Math.round(40 + 10 + 10 * N.NAME.again));
    expect(N.trustIn(h, 'GER')).toBeGreaterThan(1.1);
  });
  it('small things fade, and a betrayal never quite', () => {
    const g = seat(italy);
    N.note(g, 'broke', ['GER']);
    const broke = g.goodname!.deeds[0];
    expect(N.left(g, broke)).toBe(1);
    g.turn += 12;
    expect(N.left(g, broke)).toBeCloseTo(0.5, 5);
    g.turn += 12;
    expect(N.left(g, broke)).toBe(0);
    expect(v(g, 'GER')).toBe(40);
    const h = seat(italy);
    N.note(h, 'truceBroke', ['HUN']);
    h.turn += 200;
    expect(N.left(h, h.goodname!.deeds[0])).toBe(N.NAME.deeds.truceBroke.keep);
    expect(N.trustIn(h, 'USA')).toBeLessThan(1);
  });
  it('a country that has made up its mind keeps to it for a point or two', () => {
    const g = seat(italy);
    N.note(g, 'broke', ['GER']);
    g.turn += 4; // (18 of the 22 points are left: 22 with it, under the line of 25)
    expect(v(g, 'GER')).toBe(22);
    expect(N.viewOf(g, 'GER').regard).toBe('neutral');
    g.goodname!.seen.GER = 1;
    expect(N.viewOf(g, 'GER').regard).toBe('friend');
    g.turn -= 2;
    N.note(g, 'declined', ['GER']); N.note(g, 'refused', ['GER']);
    expect(N.viewOf(g, 'GER').regard).toBe('neutral');
  });
  it('what it moves: the price an ally asks, how firmly it stands, and a neutral that sees an enemy shuts its door', () => {
    const g = seat(italy), fair = M.faithIn(g, 'GER');
    N.note(g, 'silent', ['SVK']);
    expect(M.faithIn(g, 'GER')).toBeLessThan(fair);
    expect(N.nameLoyal(g, 'GER')).toBeLessThan(0);
    expect(N.shutsDoor(g, 'ITA', 'HUN')).toBeNull();
    N.note(g, 'struck', ['ROM']);
    expect(N.viewOf(g, 'ROM')).toMatchObject({ v: -46, regard: 'enemy' }); // (45 for the attack, and it has heard of Slovakia's call too)
    expect(N.shutsDoor(g, 'ITA', 'ROM')).toMatch(/^Romania sees you as an enemy and hears no envoy of yours\./);
    expect(N.shutsDoor(g, 'GER', 'ROM')).toBeNull();
    expect(N.courtMul(g, 'ITA', 'USA')).toBeLessThan(1);
    expect(N.courtMul(g, 'GER', 'USA')).toBe(1);
  });
  it('going to war beside an ally is remembered, and the question says so first', () => {
    const g = seat(italy);
    expect(N.warName(g, 'FRA')).toBe('Your name: Germany will count you a friend for joining its war.');
    // (The question only reads: looking at a war that would cost him his name leaves no book behind, and the save as it was.)
    const was = saveGame(g);
    expect(N.warName(g, 'YUG')).toMatch(/^Your name: You have no quarrel with Yugoslavia, and its friends will remember it longest\./);
    expect(g.goodname).toBeUndefined();
    expect(saveGame(g)).toBe(was);
    expect(orderDeclare(g, 'FRA')).toBe(true);
    expect(g.goodname!.deeds).toEqual([{ kind: 'came', turn: g.turn, to: ['GER'] }]);
    expect(v(g, 'GER')).toBe(65);
  });
  it('the book goes into the save and comes back', () => {
    const g = seat(italy);
    N.note(g, 'kept', ['GER']);
    R.giveNotice(g);
    const h = clone(g);
    expect(h.goodname).toEqual(g.goodname);
    expect(v(h, 'GER')).toBe(50);
  });
});

describe('Your word follows you: leaving an alliance', () => {
  it('with notice: his allies are told, he can take it back, and he leaves three months on', () => {
    const g = seat(italy);
    expect(R.whyNotLeave(g)).toBeNull();
    expect(R.leaveForecast(g)).toMatchObject({ from: 'the Axis', due: g.turn + 3, allies: ['GER', 'SVK'], with: [] });
    expect(R.giveNotice(g)).toBe('You have told your allies. You leave the Axis in February 1940, and can still change your mind.');
    expect(g.goodname!.notice).toEqual({ due: 6, from: 'axis' });
    expect(R.takeBack(g)).toBe('You stay with the Axis.');
    expect(g.goodname!.notice).toBeUndefined();
    expect(R.takeBack(g)).toBe('You have given no notice.');
    R.giveNotice(g);
    month(g); month(g);
    expect(R.allianceOf(g)).toEqual({ id: 'axis', name: 'the Axis' });
    month(g);
    expect(R.allianceOf(g)).toBeNull();
    expect(R.alone(g)).toBe(true);
    expect(g.flags.ownroad).toBe(1);
    expect(g.goodname!.deeds).toEqual([{ kind: 'left', turn: 6, to: ['GER', 'SVK'] }]);
    expect(N.viewOf(g, 'GER')).toMatchObject({ v: -12, regard: 'neutral', ally: false });
    expect(N.trustIn(g, 'USA')).toBe(1);
  }, 60_000);
  it('overnight: his old allies see an enemy, the world doubts his word, and their enemies think no less of him', () => {
    const g = seat(italy);
    expect([v(g, 'UK'), v(g, 'USA')]).toEqual([-15, -12]); // (at war with an ally of his; leaning away from his alliance)
    expect(R.walkOut(g)).toBe('You have left the Axis. Your old allies woke up to the news.');
    expect(bloc(g.nations.ITA)).toBeNull();
    expect(g.goodname!.deeds).toEqual([{ kind: 'walked', turn: g.turn, to: ['GER', 'SVK'] }]);
    expect(N.viewOf(g, 'GER')).toMatchObject({ v: -45, regard: 'enemy' });
    expect(N.trustIn(g, 'GER')).toBeCloseTo(0.55, 5);
    expect(N.viewOf(g, 'USA').why).toEqual([{ say: 'You walked out on your allies overnight', v: -10, kind: 'walked', turn: g.turn }]);
    expect(N.viewOf(g, 'UK')).toMatchObject({ v: 0, why: [] });
    expect(N.trustIn(g, 'UK')).toBeCloseTo(0.9, 5);
    // Germany will not have him back; the Allies would take him.
    expect(R.shutOut(g, 'GER')).toBe('Germany sees you as an enemy and will not have you.');
    const place = press(g, 'table:name').name!.place;
    expect(place.buttons.map((b) => [b.label, b.ok])).toEqual([['JOIN THE AXIS', false], ['JOIN THE ALLIES', true]]);
    expect(place.buttons[0].tip).toBe('Germany sees you as an enemy and will not have you.');
  });
  it('a great power takes its dominions with it, and leads a circle of its own', () => {
    const g = seat(britain);
    expect(R.followers(g)).toEqual(['CAN']);
    expect(R.leaveForecast(g)).toMatchObject({ allies: ['FRA'], with: ['CAN'], wars: ['GER'] });
    R.walkOut(g);
    expect(R.allianceOf(g)?.id).toBe('league');
    expect(g.nations.CAN.league).toBe(true);
    expect(atWar(g, 'UK', 'GER')).toBe(true);
    expect(N.viewOf(g, 'FRA').regard).toBe('enemy');
    expect(R.alone(g)).toBe(false);
    expect(R.ownWay(g)).toBe(true);
    expect(press(g, 'table:name').name!.place.text).toMatch(/^You lead .+, which you founded in November 1939\. Its members go to war with you and make peace with you\./);
  });
  it('a way out of a war is for a country that goes its own way, and no enemy lets a young war or a dominion go', () => {
    const g = seat(germany);
    expect(R.wouldLetGo(g, 'FRA')).toEqual({ ok: false, why: 'There is no war to end.' });
    R.walkOut(g);
    expect(R.wouldLetGo(g, 'FRA')).toEqual({ ok: false, why: 'This war has only begun.' });
    expect(R.wouldLetGo(g, 'CAN')).toEqual({ ok: false, why: 'It follows Britain in this, and Britain is still at war with you.' });
    for (const e of ['UK', 'FRA', 'POL']) g.flags[`war:GER:${e}`] = g.flags[`war:${e}:GER`] = g.turn - 8;
    expect(R.wouldLetGo(g, 'FRA')).toEqual({ ok: false, why: 'It has no other war to fight, and all its army for you.' });
    expect(R.askOut(g, 'FRA')).toBe('France says no. It has no other war to fight, and all its army for you.');
    expect(R.askOut(g, 'FRA')).toMatch(/^France has given its answer\. Ask again in /);
    expect(atWar(g, 'GER', 'FRA')).toBe(true);
  });
  it('nobody lets a conqueror off while he keeps what he took', () => {
    const g = seat(germany);
    R.walkOut(g);
    for (const e of ['UK', 'FRA', 'POL']) g.flags[`war:GER:${e}`] = g.flags[`war:${e}:GER`] = g.turn - 8;
    const warsaw = g.regions.find((r) => r.owner === 'POL' && r.vp > 0)!;
    for (const r of g.regions) if (r.owner === 'POL') r.ctrl = 'GER';
    const no = R.wouldLetGo(g, 'FRA');
    expect(no.ok).toBe(false);
    expect(no.why).toMatch(/^You hold .+\. It makes no peace with a country that keeps what it took\.$/);
    expect(warsaw.ctrl).toBe('GER');
  });
});

describe('Your word follows you: allies who notice', () => {
  /** Italy at war beside Germany for four months without a battle, with Germany's own months written for it. */
  function idle(pressed: boolean): Game {
    const g = clone(fading);
    g.goodname!.idle = N.NAME.calls.idle - 1;
    g.reports = [];
    fought(g, 'GER', 'FRA', false, 12); // (Germany carries the war: twelve attacks that took nothing)
    if (pressed) { fought(g, 'FRA', 'GER', true, 6); for (const c of g.corps) if (c.nat === 'GER') c.str = Math.min(c.str, 0.1); } else fought(g, 'GER', 'FRA', true, 8);
    return g;
  }
  it('his part of the war is counted against his allies, for their size', () => {
    const g = idle(true), P = A.partsOf(g)!;
    expect(P.all.map((x) => x.nat)).toEqual(['ITA', 'GER']);
    expect(P.excuse).toBeNull();
    expect(P.light).toBe(true);
    expect(P.even).toBeLessThan(N.NAME.part.light);
    expect(A.partsOf(seat(britain))!.excuse).toBe('This war is young, and nobody counts yet.');
    const part = press(g, 'table:name').name!.part!;
    expect(part.badge).toBe('FADING');
    expect(part.bars.map((b) => [b.nat, b.me])).toEqual([['ITA', true], ['GER', false]]);
  });
  it('an ally whose war goes well does not mind, and says so once', () => {
    const g = idle(false), news = g.headlines.length;
    expect(A.tideOf(g, 'GER')).toBe(8);
    expect(A.needOf(g, 'GER')).toBeLessThan(N.NAME.calls.calm);
    expect(A.callMonth(g)).toBe(false);
    expect(g.goodname!.shrugged).toBe(g.turn);
    expect(g.headlines.slice(news).map((h) => h.text)).toEqual(['Your army has done little for 3 months, and Germany does not mind. Its own war goes well without you.']);
    expect(M.council(g).letters ?? []).toEqual([]);
    expect(A.callMonth(g)).toBe(false);
    expect(g.headlines).toHaveLength(news + 1);
    expect(g.goodname!.deeds.map((d) => d.kind)).toEqual(['came']);
  });
  it('an ally that is pressed calls on him, and each answer is remembered in its own way', () => {
    const g = idle(true);
    expect(A.tideOf(g, 'GER')).toBe(-6);
    expect(A.needOf(g, 'GER')).toBe(1);
    expect(A.callMonth(g)).toBe(true);
    const l = M.council(g).letters!.find((x) => x.call)!;
    expect(l).toMatchObject({ nat: 'GER', call: 100, turn: g.turn + 1, until: g.turn + 2 });
    expect(A.callWords(g, l)).toMatch(/^I have \d+ of France's divisions in front of me, and your army has not attacked at all\. (Send me|Attack|If your army cannot come)/);
    // No second letter while this one waits, and none for four months after.
    expect(A.callMonth(g)).toBe(false);
    // Count on me: a promise like any other.
    const yes = clone(g);
    expect(A.answerCall(yes, M.council(yes).letters!.find((x) => x.call)!, true)).toBe('You give your word. Germany counts on you.');
    expect(M.council(yes).pledges.filter((p) => p.by === 'ITA' && p.to === 'GER' && p.call === 1)).toHaveLength(1);
    expect(yes.goodname!.deeds.map((d) => d.kind)).toEqual(['came']);
    // Not now, to one in danger.
    const no = clone(g), was = v(no, 'GER');
    expect(A.answerCall(no, M.council(no).letters!.find((x) => x.call)!, false)).toBe('You say not now. Germany is in danger, and it will remember.');
    expect(no.goodname!.deeds.at(-1)).toEqual({ kind: 'refused', turn: no.turn, to: ['GER'] });
    expect(v(no, 'GER') - was).toBe(-8);
    // No answer at all is the worst.
    const mute = clone(g), had = v(mute, 'GER');
    A.callLapsed(mute, M.council(mute).letters!.find((x) => x.call)!);
    expect(mute.goodname!.deeds.at(-1)).toEqual({ kind: 'silent', turn: mute.turn, to: ['GER'] });
    expect(v(mute, 'GER') - had).toBe(-14);
    expect(mute.headlines.at(-1)!.text).toBe('Germany called on you for help, and you never answered. Other countries have heard of it.');
  });
  it('the letter comes to his table next month with its two answers, and lapses unanswered', () => {
    const g = idle(true);
    A.callMonth(g);
    g.reports = g.reports.filter((r) => r.id < 900000);
    month(g);
    expect(tableRow(g)).toMatchObject({ k: 'page:table:book', t: 'GERMANY CALLS ON YOU' });
    const book = press(g, 'table:book');
    expect(book.letters).toHaveLength(1);
    expect(book.letters[0].buttons.map((b) => b.label)).toEqual(['COUNT ON ME', 'NOT NOW']);
    expect(book.letters[0].buttons[1].tip).toBe('It is in danger, and will remember that you said no. Saying nothing at all is worse.');
    // (The page under his part says where the letter lies, not that nobody minds; and after his yes, whose word he has given.)
    g.goodname!.shrugged = g.turn - 3;
    expect(press(g, 'table:name').name!.part!.note).toBe('Germany has called on you. The letter lies under LETTERS AND PROMISES. No answer at all is the worst answer.');
    press(g, 'table:leave');
    const no = clone(g);
    expect(press(no, book.letters[0].buttons[1].act).note).toBe('You say not now. Germany is in danger, and it will remember.');
    expect(no.goodname!.deeds.at(-1)!.kind).toBe('refused');
    expect(press(no, 'table:name').name!.part!.note).not.toMatch(/do not mind/);
    const yes = clone(g);
    expect(press(yes, book.letters[0].buttons[0].act).note).toBe('You give your word. Germany counts on you.');
    expect(press(yes, 'table:name').name!.part!.note).toBe('Germany counts on your word. Keep it, and the whole alliance hears of it.');
    month(g); month(g);
    expect(g.goodname!.deeds.map((d) => d.kind)).toContain('silent');
    expect(M.council(g).letters ?? []).toEqual([]);
  }, 60_000);
});

describe('Your word follows you: what an ally risks on it', () => {
  const ask = (amt: number): PledgeTerm[] => [{ kind: 'goods', good: 'pp', amt, months: 3 }];
  const nextOf = (g: Game): PledgeTerm => M.sweeteners(g, 'GER', ask(4), []).find((x) => x.term.kind === 'strike')!.term;
  const its = (g: Game, deal: number) => M.council(g).pledges.find((v) => v.deal === deal && v.by === 'GER')!;

  it('an ally pays for an attack when it sees it, until his word is proven with it', () => {
    const g = clone(fading), next = nextOf(g);
    expect(next).toMatchObject({ kind: 'strike', next: 1 });
    expect(N.paysAhead(g, 'GER')).toBe(false);
    expect(M.paysLater(g, 'GER', ask(4), [next])).toBe(true);
    expect(M.paysLater(g, 'GER', ask(4), [{ kind: 'favor' }])).toBe(false);
    expect(M.answer(g, 'GER', ask(4), [next])).toMatchObject({ yes: true, words: 'Agreed. Your attack takes weight off me. I send it once I see you do your part.' });
    const v = its(g, M.shake(g, 'GER', ask(4), [next])!);
    expect(v).toMatchObject({ kind: 'goods', then: 1, sent: 0 });
    expect(M.pledgeWords(g, v)).toMatch(/^Sends .+ a month for 3 months, once you have done your part$/);
    // A month on, with no attack made: nothing has come, and nothing is broken yet.
    month(g);
    expect(its(g, v.deal)).toMatchObject({ then: 1, sent: 0 });
    expect(its(g, v.deal).end).toBeUndefined();
  }, 60_000);
  it('one whose word is good with it is paid ahead, as everybody is with the switch off', () => {
    const g = clone(fading);
    N.note(g, 'kept', ['GER']);
    expect(N.trustIn(g, 'GER')).toBeCloseTo(1.1, 5);
    expect(N.paysAhead(g, 'GER')).toBe(true);
    const next = nextOf(g);
    expect(M.answer(g, 'GER', ask(4), [next]).words).toBe('Agreed. Your attack takes weight off me.');
    const v = its(g, M.shake(g, 'GER', ask(4), [next])!);
    expect(v.then).toBeUndefined();
    month(g);
    expect(its(g, v.deal).sent).toBe(1);
    const off = clone(fading);
    N.setGoodName(off, false);
    expect(N.paysAhead(off, 'GER')).toBe(true);
    expect(M.paysLater(off, 'GER', ask(4), [nextOf(off)])).toBe(false);
    expect(M.favorStop(off, 'GER')).toBeNull();
  }, 60_000);
  it('he can owe one favor at a time, and one more for each promise he has kept', () => {
    const g = seat(italy);
    expect(N.credit(g)).toBe(1);
    expect(N.iouStop(g, 'SVK', [])).toBeNull();
    expect(N.iouStop(g, 'SVK', ['GER'])).toBe('You owe Germany a favor already. Pay that first: your name is good for one at a time.');
    N.note(g, 'kept', ['GER']);
    expect(N.credit(g)).toBe(2);
    expect(N.iouStop(g, 'SVK', ['GER'])).toBeNull();
    expect(N.iouStop(g, 'GER', ['GER', 'SVK'])).toBe('You owe Germany and Slovakia a favor already. Pay one of those first: your name is good for 2 at a time.');
    for (let k = 0; k < 5; k++) N.note(g, 'kept', ['GER']);
    expect(N.credit(g)).toBe(N.NAME.credit.most);
    // A broken word is heard by his other allies too: none of them takes a favor owed from him.
    const h = seat(italy);
    N.note(h, 'broke', ['SVK']);
    expect(N.trustIn(h, 'GER')).toBeCloseTo(0.92, 5);
    expect(N.iouStop(h, 'GER', [])).toBe('I have heard what your promises are worth. I take no favor owed from you now.');
    expect(N.iouStop(h, 'SVK', [])).toBe('I have heard what your promises are worth. I take no favor owed from you now.');
  });
  it('at the table: a favor owed closes the door on a second one', () => {
    const g = clone(fading);
    expect(M.favorStop(g, 'GER')).toBeNull();
    expect(M.sweeteners(g, 'GER', ask(4), []).map((x) => x.term.kind)).toContain('favor');
    expect(M.answer(g, 'GER', ask(4), [{ kind: 'favor' }])).toMatchObject({ yes: true, words: 'Agreed. I will remember it.' });
    const v = its(g, M.shake(g, 'GER', ask(4), [{ kind: 'favor' }])!);
    expect(v.then).toBeUndefined(); // (a favor is called in later: its goods come now)
    expect(M.favorStop(g, 'GER')).toBe('You owe Germany a favor already. Pay that first: your name is good for one at a time.');
    // The chip lies on his table greyed, with Germany's reason; before, it could be laid.
    const chips = (x: Game): TableView['sweet'] => { press(x, 'table:word:GER'); press(x, 'table:ask:busy'); const t = press(x, 'table:more'); press(x, 'table:more'); return t.sweet; };
    expect(chips(clone(fading)).find((b) => b.label === 'You owe it a favor')).toMatchObject({ ok: true });
    const h = clone(fading);
    N.note(h, 'broke', ['GER']);
    expect(chips(h).find((b) => b.label === 'You owe it a favor')).toMatchObject({ ok: false, act: '', tip: 'It says: "I have heard what your promises are worth. I take no favor owed from you now."' });
    const busy: PledgeTerm[] = [{ kind: 'busy', enemy: 'FRA', by: g.turn + 1 }];
    expect(M.sweeteners(g, 'GER', busy, []).map((x) => x.term.kind)).not.toContain('favor');
    expect(M.answer(g, 'GER', busy, [{ kind: 'favor' }])).toMatchObject({ yes: false, words: 'You owe Germany a favor already. Pay that first: your name is good for one at a time.' });
  });
});

describe('Your word follows you: the page WHERE YOU STAND', () => {
  it('opens in any month, with the world in three counts and a ladder from friends down to enemies', () => {
    const g = seat(britain), t = press(g, 'table:name'), n = t.name!;
    expect(t).toMatchObject({ open: 'name', kicker: 'WHERE YOU STAND  ·  NOVEMBER 1939', title: 'How the world sees Britain' });
    expect(n.counts.friend + n.counts.neutral + n.counts.enemy).toBe(N.viewers(g).length);
    expect(n.counts.enemy).toBe(1);
    expect(n.tabs.map((b) => b.label)).toEqual(['Who matters', 'Your allies', 'Standing aside', 'At war with you']);
    expect(n.rows.map((r) => r.v)).toEqual([...n.rows.map((r) => r.v)].sort((a, b) => b - a));
    expect(n.rows.find((r) => r.nat === 'FRA')).toMatchObject({ tag: 'ALLY', regard: 'friend' });
    expect(n.rows.at(-1)).toMatchObject({ nat: 'GER', tag: 'AT WAR', regard: 'enemy' });
    expect(press(g, 'table:name:pick:FRA').name!.pick).toMatchObject({ nat: 'FRA', badge: 'COUNTS YOU A FRIEND' });
    expect(n.record).toEqual([]);
    expect(n.place.buttons.map((b) => b.label)).toEqual(['GIVE NOTICE', 'WALK OUT TONIGHT']);
    expect(tableAct(g, 'table:name', false).open).toBe('name');
  });
  it('a country picked says why, and what that changes', () => {
    const g = seat(italy);
    N.note(g, 'silent', ['GER']); N.note(g, 'silent', ['GER']);
    const n = press(g, 'table:name:pick:GER').name!;
    expect(n.pick).toMatchObject({ nat: 'GER', badge: 'A COOL ALLY', tone: 'fair' });
    expect(n.pick!.why).toEqual([{ text: 'It stands in your alliance.', v: 40 }, { text: 'It called for help, and you said nothing, twice.', v: -27 }]);
    expect(n.pick!.means).toEqual(['What you promise counts for 78% with it, so it asks more of you in a bargain.', 'It pays for an attack you promise when it sees it. Keep a promise, and it pays ahead.', 'It goes back on a promise to you more easily.', 'It helps you when you ask, and for a price.']);
    const kept = seat(italy);
    N.note(kept, 'kept', ['GER']);
    expect(press(kept, 'table:name:pick:GER').name!.pick!.means).toContain('It pays ahead for an attack you promise: your word is good with it.');
    const broke = seat(italy);
    N.note(broke, 'broke', ['GER']);
    expect(press(broke, 'table:name:pick:GER').name!.pick!.means).toContain('It takes no favor owed from you.');
    expect(n.record.map((d) => [d.text, d.good, d.fades])).toEqual([['Germany called for help, and you said nothing.', false, 'Forgotten by May 1941.'], ['Germany called for help, and you said nothing.', false, 'Forgotten by May 1941.']]);
    expect(press(g, 'table:name:tab:foes').name!.rows).toEqual([]);
    expect(press(g, 'table:name:tab:allies').name!.rows.map((r) => r.nat).sort()).toEqual(['GER', 'SVK']);
  });
  it('nothing that cannot be taken back happens without a question, and the question says what comes of it', () => {
    const g = seat(britain);
    const ask = press(g, 'table:name:ask:walk').name!.place.ask!;
    expect(ask.title).toBe('Walk out of the Allies tonight?');
    expect(ask.lines[0]).toBe('You are gone today. France wakes up to the news.');
    expect(ask.lines).toContain('Canada goes with you. Together you found the League of the Unaligned, and you lead it.'.replace('the League of the Unaligned', ask.lines.find((x) => x.startsWith('Canada goes'))!.slice('Canada goes with you. Together you found '.length, -', and you lead it.'.length)));
    expect(ask.lines.at(-1)).toBe('Every ally you leave remembers it for the rest of the war, and the whole world hears that you walk out on your friends.');
    expect([ask.yes.label, ask.no.label]).toEqual(['WALK OUT TONIGHT', 'NO, STAY AS YOU ARE']);
    expect(press(g, 'table:name:no').name!.place.ask).toBeNull();
    expect(R.allianceOf(g)?.id).toBe('allies');
    // Out of his month the answer is no.
    press(g, 'table:name:ask:walk');
    expect(tableAct(g, 'table:name:yes', false)).toMatchObject({ note: 'It is not your month.', dirty: false });
    expect(R.allianceOf(g)?.id).toBe('allies');
    // Notice, then yes.
    const t = (press(g, 'table:name:ask:notice'), press(g, 'table:name:yes'));
    expect(t.dirty).toBe(true);
    expect(t.note).toBe('You have told your allies. You leave the Allies in February 1940, and can still change your mind.');
    expect(t.name!.place.buttons.map((b) => b.label)).toEqual(['TAKE IT BACK', 'WALK OUT TONIGHT']);
    expect(press(g, 'table:name:stay').note).toBe('You stay with the Allies.');
    expect(g.goodname!.notice).toBeUndefined();
  });
});

describe('Your word follows you: the 3D game', () => {
  const root = 'unreal/TheaterCommand/Source/TheaterCommand/';
  const TC = (globalThis as unknown as { TC: { start(o: object): void; act(a: string): { ok: boolean; note: string }; view(): { goodname?: boolean; pages?: { id: string; label: string }[] }; warTable(a: string): TableView } }).TC;

  it('the act switches it, the view says so, and DIPLOMACY has its door', () => {
    TC.start({ human: 'UK', view: 'grand', seed: 3, world: true });
    expect(TC.view().goodname).toBe(false);
    expect(TC.view().pages!.map((p) => p.id)).not.toContain('table:name');
    expect(TC.warTable('table:name').open).toBe('');
    const on = TC.act('goodnamerule:on');
    expect(on.ok).toBe(true);
    expect(on.note).toMatch(/^Every country remembers what you do\./);
    expect(TC.view().goodname).toBe(true);
    expect(TC.view().pages).toContainEqual({ id: 'table:name', label: 'WHERE YOU STAND' });
    expect(TC.warTable('table:name')).toMatchObject({ open: 'name', title: 'How the world sees Britain' });
    expect(TC.warTable('table:leave').open).toBe('');
    const off = TC.act('goodnamerule:off');
    expect(off.ok).toBe(true);
    expect(off.note).toMatch(/^Off: /);
    expect(TC.view().goodname).toBe(false);
  }, 60_000);

  it('the ship row is there, with its Options row, its handler, its shelf and its view field', () => {
    expect(readFileSync(`${root}Release2Ship.cpp`, 'utf8')).toMatch(/\{ TEXT\("goodname"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("goodnamerule"\), (true|false),/);
    const pc = readFileSync(`${root}Campaign/CampaignPlayerController.cpp`, 'utf8');
    expect(pc).toContain('Add(TEXT("goodnamerule"), TEXT("Your word follows you")');
    expect(pc).toMatch(/else if \(Id == TEXT\("warmeetingrule"\) \|\| Id == TEXT\("joinwarrule"\) \|\| Id == TEXT\("goodnamerule"\)\)/);
    expect(pc).toContain('Now.bGoodName ? TEXT("ON") : TEXT("OFF"), Now.bGoodName');
    expect(readFileSync(`${root}Campaign/CampaignView.h`, 'utf8')).toContain('bool bGoodName = false;');
    expect(readFileSync(`${root}Campaign/CampaignSession.cpp`, 'utf8')).toContain('TryGetBoolField(TEXT("goodname"), Out.bGoodName)');
    expect(readFileSync(`${root}Campaign/CampaignOptionShelves.h`, 'utf8')).toContain('{ TEXT("goodnamerule"), TEXT("war") }');
    const look = readFileSync(`${root}Campaign/WarTableLook.cpp`, 'utf8');
    expect(look).toContain('View.Open == "name"');
  });
});
