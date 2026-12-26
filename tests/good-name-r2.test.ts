// "Your word follows you" (release 2; Brian, 26 December 2026: "to make it feel like your apart of an alliance if you
// want to be or go it alone? and how your actions inpacts how others treat you if you keep your word", "if you start
// fading away you will sometimes be called out by your allies to help or they sometimes dont care", "how you respond and
// your actions impact how other nations see you as a friend, enemy, or neutral country"). src/campaign/goodname.ts,
// allycalls.ts and ownroad.ts behind g.flags.goodname. The gate: off, nothing is written and nobody is judged. On, one
// book of his deeds is read by every country in its own way; an ally that is pressed calls on a player who fades, one
// that is winning does not mind; and he can leave his alliance with notice or overnight, and the world knows which.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { beforeAll, describe, expect, it, vi } from 'vitest';
import { atWar, bloc, createGame, fieldArmy, relocate } from '../src/campaign/game';
import { signPeace } from '../src/campaign/diplomacy';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { setStaffFog, staffKnows } from '../src/campaign/staffknows';
import { beginHuman, endHuman, humanUp, orderDeclare, stepAI } from '../src/campaign/turn';
import * as M from '../src/campaign/meeting';
import * as N from '../src/campaign/goodname';
import * as J from '../src/campaign/joinwar';
import * as R from '../src/campaign/ownroad';
import * as A from '../src/campaign/allycalls';
import * as Far from '../src/campaign/far';
import * as Opening from '../src/campaign/opening';
import * as Trade from '../src/campaign/trade';
import type { AllyLetter, BattleReport, Deed, Game, Pledge, PledgeTerm } from '../src/campaign/types';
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
function fought(g: Game, att: string, def: string, taken: boolean, n: number, turn = g.turn): void {
  for (let k = 0; k < n; k++) g.reports.push({ id: 900000 + g.reports.length, turn, week: 1, region: 0, regionName: '', attNat: att, defNat: def, attackers: [], defenders: [], lines: [], aPower: 1, dPower: 1, odds: 1, level: 'draw', taken, attLost: 0, defLost: 0, prisoners: 0 } as unknown as BattleReport);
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
  it('the question before a war names only countries that are not already fighting his allies', () => {
    // (A pretend Britain's card for a war on Spain named Slovakia, Hungary and Romania, all at war with its allies already.)
    const g = seat(italy);
    expect(N.warName(g, 'GRE')).toBe('Your name: You have no quarrel with Greece, and its friends will remember it longest. Turkey, Romania and Yugoslavia would see you as an enemy.');
    g.nations.YUG.atWar.push('GER'); g.nations.GER.atWar.push('YUG');
    expect(N.warName(g, 'GRE')).toBe('Your name: You have no quarrel with Greece, and its friends will remember it longest. Turkey and Romania would see you as an enemy.');
  });
  it('carrying his part of the war is said in one sentence, however long he carries it', () => {
    const g = seat(italy);
    N.note(g, 'stood');
    expect(N.viewOf(g, 'GER').why[1]).toMatchObject({ say: 'You carried your part of the war', v: 5 });
    N.note(g, 'stood');
    expect(N.viewOf(g, 'GER').why[1]).toMatchObject({ say: 'You carried your part of the war for 6 months', v: 8.5 });
    N.note(g, 'stood');
    // (Told as a thing done, like every other deed: "You have carried your part of the war for 9 months" stood on a pretend
    // Britain's page beside the badge A LIGHT SHARE, three months after it had stopped.)
    expect(N.viewOf(g, 'GER').why[1].say).toBe('You carried your part of the war for 9 months');
  });
  it('a country that changes sides has not changed its mind over his deeds, and the news does not say so', () => {
    // ("Argentina now counts you as a friend. You carry your part of the war, twice.": told the month Argentina joined the Allies.)
    const friends = (h: Game, from: number): string[] => h.headlines.slice(from).map((x) => x.text).filter((t) => t.startsWith('Romania now counts you as a friend'));
    const g = seat(italy);
    month(g);
    expect(N.viewOf(g, 'ROM')).toMatchObject({ v: 0, regard: 'neutral' });
    // Romania leans all the way to his alliance in a month in which he also kept a promise to somebody else.
    const side = clone(g), news = side.headlines.length;
    side.nations.ROM.opinion = 100;
    N.note(side, 'kept', ['BUL']);
    month(side);
    expect(N.viewOf(side, 'ROM').regard).toBe('friend');
    expect(friends(side, news)).toEqual([]);
    // What he did for Romania itself is told.
    const deed = clone(g), was = deed.headlines.length;
    N.note(deed, 'answered', ['ROM']); N.note(deed, 'kept', ['ROM']); N.note(deed, 'kept', ['ROM']);
    month(deed);
    expect(friends(deed, was)).toEqual(['Romania now counts you as a friend. You kept your word to it, twice.']);
  }, 60_000);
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
  it('the allies he walked out on stop reading his reports that same day', () => {
    // (The break-it playtest of 26 December 2026: their staffs kept his book of reports until the month turned, unless the war
    // was saved and loaded in between, so the same month played out in two ways.)
    const g = seat(italy);
    setStaffFog(g, true);
    const c = g.corps.find((x) => x.nat === 'FRA' && !x.dead)!;
    g.intel.staffKnown = {};
    g.intel.known = { [c.id]: g.turn };
    expect(staffKnows(g, 'GER', c).level).toBe('exact');
    R.walkOut(g);
    expect(staffKnows(g, 'GER', c).level).toBe('none');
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
    // (Whose it was, and what he can do about it: Poland still fights him.)
    expect(no.why).toMatch(/^You hold .+, taken from Poland\. It makes no peace with a country that keeps what it took\. Settle with Poland first\.$/);
    expect(warsaw.ctrl).toBe('GER');
  });
  it('ground he keeps for a fallen country he never fought is not what he took', () => {
    // (The break-it playtest of 26 December 2026: Britain, alone, kept Iceland, the Congo and the Dutch Indies for its beaten
    // allies and was told "It makes no peace with a country that keeps what it took", with no way to give them back.)
    const g = seat(germany);
    R.walkOut(g);
    for (const e of ['UK', 'FRA', 'POL']) g.flags[`war:GER:${e}`] = g.flags[`war:${e}:GER`] = g.turn - 8;
    g.nations.DEN.alive = false;
    for (const r of g.regions) if (r.owner === 'DEN') r.ctrl = 'GER';
    expect(R.wouldLetGo(g, 'FRA').why).toBe('It has no other war to fight, and all its army for you.');
    g.flags['war:GER:DEN'] = g.turn - 5;
    expect(R.wouldLetGo(g, 'FRA').why).toBe('You hold Zealand, taken from Denmark. It makes no peace with a country that keeps what it took.');
  });
  it('the alliance he left does not have him back for six months', () => {
    // (The same playtest: Britain gave notice, left and joined the Allies again the same day, three times in nine months.)
    const g = seat(italy);
    R.giveNotice(g);
    month(g); month(g); month(g);
    expect(R.allianceOf(g)).toBeNull();
    const no = 'You left the Axis in February 1940. Germany will not have you back before August 1940.';
    expect(R.shutOut(g, 'GER')).toBe(no);
    expect(R.shutOut(g, 'UK')).toBeNull();
    expect(press(g, 'table:name').name!.place.buttons.map((b) => [b.label, b.ok, b.tip])).toEqual([['JOIN THE AXIS', false, no], ['JOIN THE ALLIES', true, 'They would have you.']]);
    const was = g.goodname!.was!;
    for (const k of Object.keys(was)) was[k] -= N.NAME.leave.back - 1;
    expect(R.shutOut(g, 'GER')).toMatch(/^You left the Axis in /);
    for (const k of Object.keys(was)) was[k] -= 1;
    expect(R.shutOut(g, 'GER')).toBeNull();
  }, 60_000);
});

describe('Your word follows you: a peace of his own inside an alliance', () => {
  // (The break-it playtest of 26 December 2026: Britain, in the Allies, bought its peace with Japan while America, Australia,
  // New Zealand and China fought on. Nothing was written, and all of them went on counting it a friend.)
  it('the allies it leaves fighting that enemy remember it, wherever the peace was signed', () => {
    const g = seat(britain);
    expect(R.leftFighting(g, 'GER')).toEqual(['FRA']); // (Canada signs when Britain signs, and holds nothing against it)
    expect(R.peaceName(g, 'GER')).toBe('Your name: France fights on against Germany, and will remember that you made your own peace.');
    month(g);
    expect(g.goodname!.foes).toEqual(['GER']);
    expect(v(g, 'FRA')).toBe(40);
    const news = g.headlines.length;
    expect(signPeace(g, 'UK', 'GER')).toBe(true);
    month(g);
    expect(g.goodname!.deeds).toEqual([{ kind: 'sidePeace', turn: g.turn, to: ['FRA'] }]);
    expect(g.goodname!.foes).toBeUndefined();
    expect(N.viewOf(g, 'FRA')).toMatchObject({ v: 18, regard: 'neutral', ally: true });
    expect(N.viewOf(g, 'FRA').why[1]).toMatchObject({ say: 'You made peace with its enemy and left it to fight on', v: -22, kind: 'sidePeace' });
    expect(N.trustIn(g, 'FRA')).toBeCloseTo(0.78, 5);
    expect(g.headlines.slice(news).map((h) => h.text)).toContain('France fights on against Germany without you. Your peace with Germany was yours alone, and your allies will remember it.');
    // (Counted once.)
    month(g);
    expect(g.goodname!.deeds.map((d) => d.kind)).toEqual(['sidePeace']);
  }, 60_000);
  it('a peace signed in a war older than the book is counted by the mark the peace talks leave', () => {
    // (The break-it playtest, the same night: Britain, May 1942, in a war saved before this rule came on, bought its peace with
    // Japan before any month had closed. The book had no list of his enemies yet, and nothing was written.)
    const g = seat(britain);
    expect(g.goodname?.foes).toBeUndefined();
    expect(signPeace(g, 'UK', 'GER')).toBe(true);
    g.flags['parley:truce:GER:UK'] = g.turn;
    month(g);
    expect(g.goodname!.deeds).toEqual([{ kind: 'sidePeace', turn: g.turn, to: ['FRA'] }]);
    // (Counted once, and a truce of an older month is nobody's news.)
    month(g);
    month(g);
    expect(g.goodname!.deeds.map((d) => d.kind)).toEqual(['sidePeace']);
    const old = seat(britain);
    signPeace(old, 'UK', 'GER');
    old.flags['parley:truce:GER:UK'] = old.turn - 3;
    month(old);
    expect(old.goodname!.deeds).toEqual([]);
  }, 60_000);
  it('nobody minds a peace that leaves no ally fighting, and a country that went its own way answers for itself', () => {
    const g = seat(britain);
    month(g);
    signPeace(g, 'FRA', 'GER');
    expect(R.peaceName(g, 'GER')).toBeNull();
    signPeace(g, 'UK', 'GER');
    month(g);
    expect(g.goodname!.deeds).toEqual([]);
    const own = seat(britain);
    R.walkOut(own);
    expect(R.peaceName(own, 'GER')).toBeNull();
  }, 60_000);
  it('an ally he asked into that war remembers it longest, and the peace page says so before he signs', () => {
    // (The same playtest, the worst form of it: Britain asked the Soviet Union into its war with Japan for a favor, and bought
    // its own peace from Japan the month Moscow declared. Nothing was written and Moscow's view of it did not change.)
    const g = seat(germany);
    J.setJoin(g, true);
    const war: Pledge = { id: 99, by: 'ITA', to: 'GER', kind: 'war', enemy: 'FRA', deal: 99, made: g.turn, first: g.turn, last: g.turn + 2 };
    expect(J.goesToWar(g, war)).toBe(true);
    expect(g.goodname!.brought).toEqual({ 'ITA:FRA': g.turn, 'ITA:UK': g.turn });
    expect(R.leftFighting(g, 'FRA')).toEqual(['ITA']);
    expect(R.peaceName(g, 'FRA')).toBe('Your name: Italy went to war with France because you asked, and would not forget that you left it there.');
    month(g);
    expect(v(g, 'ITA')).toBe(40);
    const news = g.headlines.length;
    expect(signPeace(g, 'GER', 'FRA')).toBe(true);
    month(g);
    expect(g.goodname!.deeds).toEqual([{ kind: 'leftIn', turn: g.turn, to: ['ITA'] }]);
    expect(N.viewOf(g, 'ITA')).toMatchObject({ v: -10, regard: 'neutral', ally: true });
    expect(N.viewOf(g, 'ITA').why[0]).toMatchObject({ say: 'You asked it into your war, and then made your own peace', v: -50, kind: 'leftIn' });
    expect(N.trustIn(g, 'ITA')).toBeCloseTo(0.5, 5);
    expect(g.headlines.slice(news).map((h) => [h.head, h.text])).toContainEqual(['You left Italy in your war', 'Italy went to war with France because you asked, and fights it without you now. It will not forget it.']);
    // (The war with Britain that it entered for him is still his own, and still remembered as such.)
    expect(g.goodname!.brought).toEqual({ 'ITA:UK': g.turn - 2 });
    // (A peace of his own costs him more with an ally he brought in than with one that was at war already.)
    expect(N.NAME.deeds.leftIn.to).toBeLessThan(N.NAME.deeds.sidePeace.to);
    expect(N.NAME.deeds.leftIn.months).toBeGreaterThan(N.NAME.deeds.sidePeace.months);
  }, 60_000);
  it('a country that has fallen made no peace of its own', () => {
    const g = seat(britain);
    month(g);
    expect(g.goodname!.foes).toEqual(['GER']);
    const news = g.headlines.length;
    g.nations.UK.alive = false; g.nations.UK.atWar = []; g.nations.GER.atWar = g.nations.GER.atWar.filter((x) => x !== 'UK');
    R.roadMonth(g);
    expect(g.goodname!.deeds).toEqual([]);
    expect(g.goodname!.foes).toBeUndefined();
    expect(g.headlines.slice(news).some((h) => /fights? on against/.test(h.text))).toBe(false);
  });
  it('switched off, nothing is said and nothing is written', () => {
    const g = seat(britain, false);
    expect([R.peaceName(g, 'GER'), R.leftFighting(g, 'GER')]).toEqual([null, []]);
    month(g);
    signPeace(g, 'UK', 'GER');
    month(g);
    expect(saveGame(g)).not.toContain('goodname');
  }, 60_000);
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
    // (The enemy in his own country excuses him: on its mainland, or on an island that counts for its will to fight. A pretend
    // Japan was excused from every call for thirty months because New Zealand held Marcus Island.)
    const lost = (name: string): string | null => { const h = clone(g), r = h.byName[name]; expect([r.owner, r.overseas], name).toEqual(['ITA', false]); r.ctrl = 'FRA'; return A.partsOf(h)!.excuse; };
    expect([g.byName.Sardinia.nb.length, g.byName.Sardinia.vp]).toEqual([0, 0]);
    expect(lost('Sardinia')).toBeNull();
    // (Nor an outpost worth one point: another pretend Japan, 150 corps in the field, was excused for two years because
    // Australia held Iwo Jima. A large island is his country.)
    const isle = (vp: number): string | null => { const h = clone(g); h.byName.Sardinia.vp = vp; h.byName.Sardinia.ctrl = 'FRA'; return A.partsOf(h)!.excuse; };
    expect([isle(1), isle(2)]).toEqual([null, 'The enemy stands in your own country, and nobody asks more of you.']);
    expect(lost('Sicily')).toBe('The enemy stands in your own country, and nobody asks more of you.');
    expect(lost('Piedmont')).toBe('The enemy stands in your own country, and nobody asks more of you.');
    const part = press(g, 'table:name').name!.part!;
    expect(part.badge).toBe('FADING');
    expect(part.bars.map((b) => [b.nat, b.me])).toEqual([['ITA', true], ['GER', false]]);
  });
  it('outside both alliances, beside a country allied to him alone, the page names it and speaks of no alliance', () => {
    // (A pretend Japan of 1942, in no alliance, with Manchukuo beside it: "YOUR PART IN THE WAR OF THE ALLIANCE", "94% of
    // your alliance's army" and "It stands in your alliance" stood beside "You go your own way". Here Italy is tied to
    // Germany as a client is to its patron on the far side of the world, far.ts.)
    const g = clone(fading), tie = vi.spyOn(Far, 'tiedPair').mockImplementation((_g, a, b) => [a, b].sort().join() === 'GER,ITA');
    try {
      g.nations.ITA.align = 'independent';
      expect([bloc(g.nations.ITA), R.allianceOf(g), M.alliesOf(g)]).toEqual([null, null, ['GER']]);
      const n = press(g, 'table:name').name!;
      expect(n.part!.head).toBe('YOUR PART BESIDE GERMANY');
      expect(n.part!.text).toMatch(/^You field \d+% of the army you and Germany have between you, and carry \d+% of the fighting in the last three months\.$/);
      expect(n.place.text).toBe('You go your own way, with Germany beside you. No great power drags you into a war, and you can deal with both sides. None comes when you are in trouble, either.');
      expect(N.viewOf(g, 'GER').why[0].say).toBe('It is your ally');
      // (The notes under the bars name that one country too, and no alliance: "Your allies carry more of the war than you
      // do" and "an enemy of your alliance" stood there.)
      const note = (x: Game): string => press(x, 'table:name').name!.part!.note;
      // (Four months without a blow of his own: the warning names that country as well.)
      expect(note(g)).toBe('Germany carries more of the war than you do, for its size. It has said nothing yet. But your army has struck no blow of its own for 4 months. After 6, Germany may call on you when it is hard pressed.');
      // ("Yet" is for a war in which nobody has called on him: a pretend Japan read "Nobody has said anything yet" the month
      // after Germany's call.)
      const once = clone(g);
      once.goodname!.called = once.turn - 20;
      expect(note(once)).toBe('Germany carries more of the war than you do, for its size. It is not calling on you now. But your army has struck no blow of its own for 4 months. After 6, Germany may call on you when it is hard pressed.');
      once.nations.ITA.align = 'axis';
      expect(note(once)).toMatch(/^Your allies carry more of the war than you do, for their size\. No ally is calling on you now\./);
      const f = idle(true);
      f.nations.ITA.align = 'independent';
      // (The first month reads as one month: "light for 1 months" stood there until the month closed.)
      delete f.goodname!.idle;
      expect(note(f)).toBe('Your part has been light for a month. Germany notices after three.');
      f.goodname!.idle = 1;
      expect(note(f)).toBe('Your part has been light for a month. Germany notices after three.');
      f.goodname!.idle = 5;
      expect(note(f)).toBe('Your part has been light for 5 months. Germany may call on you when it is hard pressed. While its own war goes well, it will not mind.');
      f.goodname!.shrugged = f.turn;
      expect(note(f)).toBe('Your part has been light for 5 months. Germany does not mind for now: its own war goes well. That changes when it turns.');
    } finally { tie.mockRestore(); }
  });
  it('an ally that stands by a hard-pressed player sends only what a road or a sea lane can carry to him', () => {
    // (A pretend Norway, 26 December 2026: "The Soviet Union stands by you: it sends you 1,500 in money a month for 3
    // months, and asks nothing for it." Nothing came, and two months later "no road or sea lane is open. Its promise falls
    // away".)
    const g = idle(true), real = Trade.tradeRoute;
    const spies = [
      vi.spyOn(Opening, 'friendNeed').mockImplementation((_h, nat) => (nat === 'ITA' ? 0.9 : 0)),
      vi.spyOn(M, 'threatsTo').mockImplementation(() => []),
      vi.spyOn(N, 'regardOf').mockImplementation(() => 'friend'),
    ];
    try {
      const stood = (h: Game): string[] => h.headlines.filter((x) => x.head === 'Germany stands by you').map((x) => x.text);
      const shut = clone(g), way = vi.spyOn(Trade, 'tradeRoute').mockImplementation((h, a, b, ctx) => (a === 'GER' && b === 'ITA' ? { way: 'none', seas: [], lost: 0, keeps: 0 } : real(h, a, b, ctx)));
      try { A.callMonth(shut); } finally { way.mockRestore(); }
      expect([stood(shut), shut.goodname!.helped, M.openPledges(shut, 'GER')]).toEqual([[], undefined, []]);
      const open = clone(g);
      A.callMonth(open);
      expect(stood(open)).toHaveLength(1);
      expect(stood(open)[0]).toMatch(/^Germany sends you .* a month for 3 months, and asks nothing for it\./);
      expect(open.goodname!.helped).toBe(open.turn);
      expect(M.openPledges(open, 'GER')).toMatchObject([{ kind: 'goods', to: 'ITA', met: 1 }]);
      // Nor does an ally he wronged of late send him gifts, friend though it still counts him. (A pretend Germany read
      // "You broke your word to Japan", and the month after "Japan stands by you ... You kept your word to it, twice.")
      const sent = (deed: Deed): number => {
        const h = clone(g);
        h.goodname!.deeds.push(deed);
        A.callMonth(h);
        return stood(h).length;
      };
      const now = g.turn, sore = N.NAME.help.sore;
      expect(sore).toBe(8);
      expect([sent({ kind: 'broke', turn: now - 1, to: ['GER'] }), sent({ kind: 'silent', turn: now - sore + 1, to: ['GER'] }), sent({ kind: 'refused', turn: now, to: ['GER'] })]).toEqual([0, 0, 0]);
      // (A word broken long ago, a polite no, a word kept, and a word broken to somebody else change nothing.)
      expect([sent({ kind: 'broke', turn: now - sore, to: ['GER'] }), sent({ kind: 'declined', turn: now, to: ['GER'] }), sent({ kind: 'kept', turn: now, to: ['GER'] }), sent({ kind: 'broke', turn: now, to: ['FRA'] })]).toEqual([1, 1, 1, 1]);
    } finally { for (const x of spies) x.mockRestore(); }
  });
  it('where large members of his alliance are at war with none of his enemies, the page says they are not counted', () => {
    // (The same Japan, having joined the Axis at war with China alone, read "You field 94% of your alliance's army" over two
    // bars, its own and Manchukuo's, with Germany nowhere. Here Hungary joins the Axis at peace with France.)
    const g = clone(fading), plain = /^You field \d+% of your alliance's army and carry \d+% of its fighting in the last three months\.$/;
    expect(press(g, 'table:name').name!.part!.text).toMatch(plain);
    g.nations.HUN.align = 'axis';
    const counted = fieldArmy(g, 'ITA') + fieldArmy(g, 'GER'), own = fieldArmy(g, 'HUN');
    expect([M.alliesOf(g), M.foesWith(g, 'HUN'), own > 0, own < counted * N.NAME.part.apart]).toEqual([['GER'], [], true, true]);
    expect(press(g, 'table:name').name!.part!.text).toMatch(plain); // (a small one changes nothing)
    for (const c of g.corps) if (c.nat === 'HUN') c.divs *= Math.ceil(counted / own);
    const part = press(g, 'table:name').name!.part!;
    expect(part.text).toMatch(/^Among the allies at war with your enemies, you field \d+% of the army and carry \d+% of the fighting in the last three months\. Hungary and Slovakia are at war with none of them, and are not counted\.$/); // (Slovakia, Germany's client, was at peace with France all along)
    expect(part.bars.map((b) => b.nat)).toEqual(['ITA', 'GER']);
  });
  it('holding still is fading, whatever the enemy does to him, and one blow of his own ends it', () => {
    // (A pretend Britain gave no order for thirty months and was never called out: the enemy's attacks on it, and its sea
    // battles, counted as its fighting, and it was even told that it carried its part.)
    const g = clone(fading);
    g.reports = [];
    fought(g, 'GER', 'FRA', false, 12);
    fought(g, 'FRA', 'ITA', false, 20); // (France attacks him every week, and he holds)
    expect(A.partsOf(g)).toMatchObject({ light: false, full: true, quiet: 0 }); // (four months into his war nobody counts the quiet yet)
    for (const k of Object.keys(g.flags)) if (k.startsWith('war:') && k.includes('ITA')) g.flags[k] = g.turn - 8;
    expect(A.partsOf(g)).toMatchObject({ light: true, full: false, quiet: 8 });
    expect(A.partsOf(g)!.all[0].ofWork).toBeLessThan(N.NAME.part.most);
    // (Unless most of the alliance's war is on his front: a pretend Germany that gave no order was "fading" with nine tenths of
    // the Axis's fighting on its hands, and Italy called it out.)
    const front = clone(g);
    fought(front, 'FRA', 'ITA', false, 60);
    expect(A.partsOf(front)!.all[0].ofWork).toBeGreaterThan(N.NAME.part.most);
    // (He is not blamed for it, and not thanked either: that takes a blow of his own.)
    expect(A.partsOf(front)).toMatchObject({ light: false, full: false, quiet: 0, held: 8 });
    const holds = press(front, 'table:name').name!.part!;
    expect([holds.badge, holds.tone, holds.note]).toEqual(['HOLDING THE LINE', 'fair', 'Your army carries its share by holding its ground, and has struck no blow of its own for 8 months. Nobody blames you for that, and nobody thanks you for it either.']);
    const blow = clone(g);
    fought(blow, 'ITA', 'FRA', false, 1, blow.turn - 2);
    expect(A.partsOf(blow)).toMatchObject({ light: false, full: true, quiet: 0 });
    // (A promise he has open is his part too.)
    const word = clone(g);
    M.council(word).pledges.push({ id: 99, by: 'ITA', to: 'GER', kind: 'lend', deal: 99, made: word.turn, first: word.turn + 3, last: word.turn + 6, at: 9, n: 2, size: 200 } as Pledge);
    expect(A.partsOf(word)!.quiet).toBe(0);
    // (It keeps him from blame, and earns him no praise: a pretend Britain, twenty months without a blow of its own, read
    // "PULLING YOUR WEIGHT" for as long as its unkept promise to China stood.)
    expect(A.partsOf(word)).toMatchObject({ light: false, full: false, held: 8 });
    const open = press(word, 'table:name').name!.part!;
    expect([open.badge, open.tone, open.note]).toEqual(['A PROMISE OPEN', 'fair', 'You carry your share, though your army has struck no blow of its own for 8 months. While your word to an ally stands open, nobody blames you for that, and nobody thanks you for it either.']);
    // (A favor he owes, to be named later, is not: nor is saying yes on the day it is called in. A pretend Italy that owed
    // Germany a favor counted as carrying two attacks' worth of the war for up to a year, and could not fade meanwhile.)
    const owes = clone(g), was = A.partsOf(g)!;
    M.council(owes).pledges.push({ id: 98, by: 'ITA', to: 'GER', kind: 'favor', deal: 98, made: owes.turn - 2, first: owes.turn - 2, last: owes.turn + 10 } as Pledge);
    expect(A.partsOf(owes)).toMatchObject({ light: true, quiet: 8, blow: was.blow });
    expect(A.partsOf(owes)!.all[0].work).toBe(was.all[0].work);
    Object.assign(M.council(owes).pledges.at(-1)!, { end: 'kept', ended: owes.turn });
    expect(A.partsOf(owes)).toMatchObject({ light: true, quiet: 8, blow: was.blow });
    expect(A.partsOf(owes)!.all[0].work).toBe(was.all[0].work);
    const part = press(g, 'table:name').name!.part!;
    expect([part.badge, part.note]).toEqual(['FADING', 'Your army has struck no blow at an enemy of your alliance for 8 months. An ally that is hard pressed may call on you. One whose war goes well will not mind.']);
    // (The page warns him before it turns, and promises no thanks that would not come: a pretend Britain led by its staff read
    // "PULLING YOUR WEIGHT" and "Carry your share for one more month and your allies will remember it" in its fifth month
    // without a blow of its own, "FADING" in the sixth, and had China's letter in the seventh.)
    const since = (w: Game, months: number): void => { for (const k of Object.keys(w.flags)) if (k.startsWith('war:') && k.includes('ITA')) w.flags[k] = w.turn - months; };
    const near = clone(g);
    since(near, 5);
    expect(A.partsOf(near)).toMatchObject({ light: false, full: true, quiet: 0, soon: 1 });
    N.nameBook(near).steady = 2;
    const warned = press(near, 'table:name').name!.part!;
    expect([warned.badge, warned.note]).toEqual(['PULLING YOUR WEIGHT', 'Your allies see that you carry your share. But your army has struck no blow of its own for 5 months. After 6, an ally that is hard pressed may call on you.']);
    since(near, 4);
    expect(A.partsOf(near)!.soon).toBe(2);
    since(near, 3); // (a young war: nobody counts yet)
    expect(A.partsOf(near)!.soon).toBe(0);
    // (No warning where nothing is about to turn: most of the alliance's war is on his front, or a word of his stands open.)
    const most = clone(front), given = clone(word);
    since(most, 5); since(given, 5);
    expect([A.partsOf(most)!.soon, A.partsOf(given)!.soon]).toEqual([0, 0]);
  });
  it('nobody carries his part by doing nothing, and his own dominions do not count their mother country', () => {
    // (A pretend America was told every three months that it carried its part of a war in which nobody fought.)
    const g = clone(fading);
    g.reports = []; g.airReports = []; g.seaReports = [];
    for (const c of g.corps) if (c.nat === 'FRA' || c.nat === 'UK') c.str = 0.001; // (no enemy stands against him or against Germany)
    expect(A.partsOf(g)).toMatchObject({ even: 1, light: false, full: false, still: true });
    const part = press(g, 'table:name').name!.part!;
    expect([part.badge, part.note]).toEqual(['A QUIET WAR', 'Your alliance fights little these months, and nobody counts who does more.']);
    // (And nobody fades in it, however long it lasts: a pretend America was "fading" for the last eight months of a war it had won.)
    g.turn += 8;
    expect(A.partsOf(g)).toMatchObject({ light: false, quiet: 0, still: true });
    expect(press(g, 'table:name').name!.part!.badge).toBe('A QUIET WAR');
    // (A pretend Britain that left the Allies and led the League, with four fifths of its army, was told that Canada did not mind.)
    const own = seat(britain);
    R.walkOut(own);
    for (const c of own.corps) if (c.nat === 'CAN' && !c.dead) { c.divs = 8; c.str = 1; }
    own.turn += 6;
    // (However hard it fights: the same pretend Britain was credited with "carrying its part" by the dominions it led.)
    fought(own, 'UK', 'GER', true, 6);
    expect(M.alliesOf(own)).toEqual(['CAN']);
    expect(A.partsOf(own)!.even).toBeGreaterThan(N.NAME.part.full);
    expect(A.partsOf(own)).toMatchObject({ light: false, full: false, excuse: 'Your allies follow where you lead, and nobody counts your part.' });
    expect(press(own, 'table:name').name!.part!.badge).toBe('NOBODY ASKS MORE');
  });
  it('an ally asks for troops only where the roads bring them in two months', () => {
    // (China asked a pretend Britain for two corps at Kanchow in two months, ten months' march from the nearest of them.)
    const g = idle(true);
    expect(A.callMonth(g)).toBe(true);
    expect(M.council(g).letters!.find((x) => x.call)!.asks).toEqual([{ kind: 'lend', at: 9, n: 2, by: g.turn + 3 }]);
    // His army in Africa: Germany asks for an attack where it stands.
    const far = idle(true);
    for (const c of [...far.corps]) if (c.nat === 'ITA' && !c.dead && c.kind !== 'fort') relocate(far, c, far.byName.Tripoli);
    expect(A.callMonth(far)).toBe(true);
    const l = M.council(far).letters!.find((x) => x.call)!;
    expect(l.asks).toEqual([{ kind: 'strike', at: far.byName.Mareth.id, enemy: 'FRA', by: far.turn + 2 }]);
    expect(A.callWords(far, l)).toMatch(/^I have \d+ of France's divisions in front of me, and your army has not attacked at all\. Attack Mareth in May\.$/);
  });
  it('a shore his army cannot reach by land is a landing, and the letter says so', () => {
    const g = idle(true);
    const l = { id: 9, nat: 'GER', turn: g.turn + 1, until: g.turn + 2, asks: [{ kind: 'strike', at: g.byName.Normandy.id, enemy: 'FRA', by: g.turn + 3 }], gives: [], call: 100 } as AllyLetter;
    expect(A.callWords(g, l)).toMatch(/ Attack Normandy in June\.$/);
    g.flags.secondfront = 1; g.flags.open = 1;
    expect(M.landingsOn(g)).toBe(true);
    expect(A.callWords(g, l)).toMatch(/ Land at Normandy in June\.$/);
  });
  it('an ally he broke his word to says so when it calls again, and takes his next yes for what it is worth', () => {
    // (A pretend Britain led by its staff broke three promises to China in a year. Each new letter, and each "China counts on
    // you", read as if nothing had happened.)
    const g = idle(true), plain = clone(g);
    N.note(g, 'broke', ['GER']);
    expect([A.callMonth(g), A.callMonth(plain)]).toEqual([true, true]);
    const l = M.council(g).letters!.find((x) => x.call)!, p = M.council(plain).letters!.find((x) => x.call)!;
    expect(A.callWords(plain, p)).toMatch(/^I /);
    expect(A.callWords(g, l)).toBe(`You have let me down before. ${A.callWords(plain, p)}`);
    // (A word he has kept to it since makes that good: a pretend America broke one promise to China, sent the money of the
    // next, and would have read "let me down" for two years more.)
    const mended = clone(g);
    N.note(mended, 'answered', ['GER']);
    expect([A.letDown(g, 'GER'), A.letDown(mended, 'GER'), A.letDown(plain, 'GER')]).toEqual([true, false, false]);
    expect(A.callWords(mended, M.council(mended).letters!.find((x) => x.call)!)).toBe(A.callWords(plain, p));
    expect(M.answerLetter(plain, p.id, true)).toBe('You give your word. Germany counts on you.');
    expect(M.answerLetter(g, l.id, true)).toBe('You give your word again. Germany will believe it when it sees your army.');
    expect(M.council(g).pledges.at(-1)).toMatchObject({ by: 'ITA', to: 'GER', call: 1 });
  });
  it('a country at war with the one he went to war beside thinks no better of him for it', () => {
    // (A pretend Yugoslavia went to war with Hungary beside the Soviet Union, and Germany, at war with Moscow, thought 2
    // better of Yugoslavia for it: "You went to war for the Soviet Union" stood among its reasons, in green.)
    const g = seat(italy), was = { FRA: v(g, 'FRA'), SWE: v(g, 'SWE') };
    N.note(g, 'came', ['GER']);
    expect([atWar(g, 'FRA', 'GER'), atWar(g, 'ITA', 'FRA'), atWar(g, 'SWE', 'GER')]).toEqual([true, false, false]);
    expect(v(g, 'FRA')).toBe(was.FRA);
    expect(N.viewOf(g, 'FRA').why.some((x) => x.kind === 'came')).toBe(false);
    expect(v(g, 'SWE')).toBeGreaterThan(was.SWE);
    expect(N.viewOf(g, 'SWE').why.some((x) => x.kind === 'came')).toBe(true);
  });
  it('a word he kept is news, as a broken one always was', () => {
    // (A pretend Britain took Prome when China called, and read nothing of it. One that never came read "You broke your word
    // to China" three times.)
    const said = (x: Game): string[] => x.headlines.filter((h) => h.head === 'You kept your word to Germany').map((h) => h.text);
    const g = clone(fading), B = M.council(g), r = g.regions.find((x) => x.ctrl === 'FRA' && x.nb.some((n) => g.regions[n].ctrl === 'ITA'))!;
    const strike: Pledge = { id: B.next++, by: 'ITA', to: 'GER', kind: 'strike', deal: B.next++, made: g.turn, first: g.turn, last: g.turn + 1, at: r.id, enemy: 'FRA' };
    const off = clone(g);
    B.pledges.push(strike);
    fought(g, 'ITA', 'FRA', false, 1);
    g.reports.at(-1)!.region = r.id;
    M.judge(g);
    expect(strike.end).toBe('kept');
    expect(g.goodname!.deeds.at(-1)).toMatchObject({ kind: 'kept', to: ['GER'] });
    expect(said(g)).toEqual([`Germany waited for your attack on ${M.at(g, r.id)}, and it came. It will ask less of you next time.`]);
    // (His answer to a call, kept: troops brought to an ally's side.)
    const home = g.regions.find((x) => x.ctrl === 'GER' && x.nb.some((n) => g.regions[n].ctrl === 'FRA'))!;
    const lend: Pledge = { id: B.next++, by: 'ITA', to: 'GER', kind: 'lend', deal: B.next++, made: g.turn, first: g.turn, last: g.turn, at: home.id, n: 1, call: 1 };
    B.pledges.push(lend);
    relocate(g, g.corps.find((c) => c.nat === 'ITA' && !c.dead && c.kind !== 'fort')!, home);
    M.judge(g);
    expect(lend.end).toBe('kept');
    expect(g.goodname!.deeds.at(-1)).toMatchObject({ kind: 'answered', to: ['GER'] });
    expect(said(g)[1]).toBe(`Germany waited at ${M.at(g, home.id)} for 1 corps of yours, and it came. It had called for help. The whole alliance hears of it.`);
    // (A favor called in, and paid by the promise he gave for it: a pretend America that sent the Soviet Union its money read
    // "It will ask less of you next time".)
    B.pledges.push({ id: B.next++, by: 'ITA', to: 'GER', kind: 'favor', deal: B.next++, made: g.turn - 3, first: g.turn - 3, last: g.turn + 9, end: 'kept', ended: g.turn });
    const pays: Pledge = { ...strike, id: B.next++, end: undefined, ended: undefined };
    B.pledges.push(pays);
    M.judge(g);
    expect(pays.end).toBe('kept');
    expect(said(g)[2]).toBe(`Germany waited for your attack on ${M.at(g, r.id)}, and it came. The favor you owed it is paid.`);
    // (With the switch off the war meetings are as they were: his kept word is in the book, and in no paper.)
    N.setGoodName(off, false);
    const same: Pledge = { ...strike, end: undefined, ended: undefined };
    M.council(off).pledges.push(same);
    fought(off, 'ITA', 'FRA', false, 1);
    off.reports.at(-1)!.region = r.id;
    M.judge(off);
    expect(same.end).toBe('kept');
    expect(M.mineTo(off, 'GER')).toEqual([1, 0]);
    expect(said(off)).toEqual([]);
  });
  it('troops promised for a war that has ended are due no more', () => {
    // (A pretend America of 1945 gave Australia its word for two corps at Parkes while Japan stood in New South Wales. Japan
    // was beaten two months later, and the month after that America read "You broke your word to Australia".)
    const g = clone(fading);
    const home = g.regions.find((x) => x.ctrl === 'GER' && x.nb.some((n) => g.regions[n].ctrl === 'FRA'))!;
    const word = (x: Game, extra: Partial<Pledge> = {}): Pledge => {
      const C = M.council(x), v: Pledge = { id: C.next++, by: 'ITA', to: 'GER', kind: 'lend', deal: C.next++, made: x.turn - 2, first: x.turn, last: x.turn, at: home.id, n: 2, call: 1, late: 1, ...extra };
      C.pledges.push(v);
      return v;
    };
    const peace = (x: Game): void => { for (const n of Object.values(x.nations)) n.atWar = n.id === 'GER' ? [] : n.atWar.filter((e) => e !== 'GER'); };
    // (While the war lasts, a word not kept is a word broken, as it was.)
    const war = clone(g), late = word(war);
    expect(M.troopsMoot(war, late)).toBe(false);
    expect(M.promiseStands(war, late)).toBe(true);
    M.judge(war);
    expect(late.end).toBe('broken');
    // (The last enemy the two shared is gone: the book shows the promise as fallen away at once, with nothing to count, and
    // his page no longer says that Germany counts on his word.)
    const over = clone(g), due = word(over);
    expect(press(over, 'table:name').name!.part!.note).toBe('Germany counts on your word. Keep it, and the whole alliance hears of it.');
    press(over, 'table:leave');
    peace(over);
    expect(M.stillAlly(over, 'GER')).toBe(true);
    expect(M.troopsMoot(over, due)).toBe(true);
    expect(M.promiseStands(over, due)).toBe(false);
    expect(press(over, 'table:book').promises.find((x) => x.id === due.id)).toMatchObject({ head: 'YOU TO GERMANY', badge: 'FELL AWAY', tone: 'dim', why: 'You have no enemy in common any more.' });
    expect(press(over, 'table:name').name!.part?.note ?? '').not.toMatch(/counts on your word/);
    press(over, 'table:leave');
    const deeds = over.goodname!.deeds.length, news = over.headlines.length;
    M.judge(over);
    expect(due.end).toBe('off');
    expect(over.goodname!.deeds).toHaveLength(deeds);
    expect(M.mineTo(over, 'GER')).toEqual(M.mineTo(g, 'GER'));
    expect(over.headlines.slice(news).map((h) => [h.text, h.head])).toContainEqual([`You and Germany have no enemy in common any more. Germany does not hold your promise of troops at ${M.at(over, home.id)} against you, and it falls away.`, 'Your promise to Germany falls away']);
    // (And the book goes on saying why for as long as it shows the row.)
    expect(press(over, 'table:book').promises.find((x) => x.id === due.id)).toMatchObject({ badge: 'FELL AWAY', why: 'You have no enemy in common any more.' });
    press(over, 'table:leave');
    // (Troops that had come before the war ended are a word kept.)
    const came = clone(g), kept = word(came, { met: 1, late: undefined });
    peace(came);
    expect(M.promiseStands(came, kept)).toBe(true);
    M.judge(came);
    expect(kept.end).toBe('kept');
    expect(came.goodname!.deeds.at(-1)).toMatchObject({ kind: 'answered', to: ['GER'] });
    // (And an ally's troops still due to him: they are due no more, and it has not broken its word.)
    const theirs = clone(g), C = M.council(theirs), mine = theirs.regions.find((x) => x.ctrl === 'ITA' && x.owner === 'ITA')!;
    const its: Pledge = { id: C.next++, by: 'GER', to: 'ITA', kind: 'lend', deal: C.next++, made: theirs.turn - 2, first: theirs.turn, last: theirs.turn, at: mine.id, n: 2 };
    C.pledges.push(its);
    peace(theirs);
    const faith = M.faithIn(theirs, 'GER'), told = theirs.headlines.length;
    M.judge(theirs);
    expect(its.end).toBe('off');
    expect(M.faithIn(theirs, 'GER')).toBe(faith);
    expect(theirs.headlines.slice(told).map((h) => h.text)).toContain(`You and Germany have no enemy in common any more. Its promise of troops at ${M.at(theirs, mine.id)} falls away.`);
  });
  it('an ally does not call for troops at a place the enemy already stands on', () => {
    // (A pretend Hungary: Germany called it to Leningrad with the Soviet army inside the province, and the letter was
    // overtaken on the day it came.)
    const g = idle(true), first = clone(g);
    expect(A.callMonth(first)).toBe(true);
    const ask = M.council(first).letters!.find((x) => x.call)!.asks[0];
    expect(ask.kind).toBe('lend');
    relocate(g, g.corps.find((c) => c.nat === 'FRA' && !c.dead && c.kind !== 'fort')!, g.regions[ask.at!]);
    expect(g.regions[ask.at!].ctrl).toBe('GER');
    A.callMonth(g);
    const now = M.council(g).letters?.find((x) => x.call)?.asks[0];
    expect(now?.kind === 'lend' && now.at === ask.at).toBe(false);
    for (const l of M.council(g).letters ?? []) expect(M.askGone(g, l)).toBeNull();
  });
  it('a call the war has overtaken says so, can only be put away, and is taken back without a stain on him', () => {
    // (A pretend Hungary: "Attack Bessarabia in August." The Soviet Union took the ground between, the same letter read "Land
    // at Bessarabia in August" a month on, and unanswered it cost Hungary 13 with Germany.)
    const g = idle(true);
    for (const c of [...g.corps]) if (c.nat === 'ITA' && !c.dead && c.kind !== 'fort') relocate(g, c, g.byName.Tripoli);
    expect(A.callMonth(g)).toBe(true);
    const l = M.council(g).letters!.find((x) => x.call)!;
    expect(l.asks[0]).toMatchObject({ kind: 'strike', at: g.byName.Mareth.id });
    expect(M.askGone(g, l)).toBeNull();
    // (His word for it would be marked as an attack by land, which falls away without blame where the whole line is driven
    // from the place, tests/war-meeting-r2; a landing he promises has no such mark, and neither has an ally's word.)
    expect([M.write(g, 'ITA', 'GER', 900, l.asks[0]).reach, M.write(g, 'ITA', 'GER', 901, { kind: 'strike', at: g.byName.Normandy.id, enemy: 'FRA', by: g.turn + 2 }).reach, M.write(g, 'GER', 'ITA', 902, l.asks[0]).reach]).toEqual([1, undefined, undefined]);
    expect(press(g, 'table:book').letters[0].buttons.map((b) => b.label)).toEqual(['COUNT ON ME', 'NOT NOW']);
    expect(tableRow(g)!.t).toBe('GERMANY CALLS ON YOU');
    // His army is no longer before Mareth, as if it had been driven from the border.
    for (const c of [...g.corps]) if (c.nat === 'ITA' && !c.dead && c.kind !== 'fort') relocate(g, c, g.byName.Sicily);
    const words = 'I asked for your attack on Mareth. The war has moved on, and your army can no longer come at it. Forget what I asked.';
    expect(M.askGone(g, l)).toBe(words);
    expect(M.letterWords(g, l)).toBe(words);
    expect(press(g, 'table:book').letters[0]).toMatchObject({ text: words, buttons: [{ label: 'PUT IT AWAY', tip: 'It takes the letter back. Nothing is held against you.' }] });
    expect(tableRow(g)).toMatchObject({ t: 'GERMANY WRITES TO YOU', tip: `"${words}" A press opens the letter.` });
    expect(press(g, 'table:name').name!.part!.note).not.toMatch(/has called on you/);
    // (Overtaken before he could read it, between the month's close and his turn: as his month opens the call asks at once
    // for what no moving front overtakes, and the month's news says what the letter says now. Of six attacks and landings
    // that allies asked great powers for in one night's pretend wars, four read "Forget what I asked" on the day they came.)
    {
      const opens = clone(g), L = opens.council!.letters![0];
      expect(L.turn).toBe(opens.turn + 1);
      opens.turn++;
      // (Nothing of his that is of use to it: Germany takes the letter back on the day it comes, as it would as the month
      // closes, and the news says so in the letter's place. It lay on his table for a month with one button, and his list
      // of things to do said "GERMANY WRITES TO YOU".)
      const taken = `Germany wrote to you, and the war overtook its letter before it reached you: "${words}"`;
      const bare = clone(opens);
      const none = vi.spyOn(M, 'wantsOfYou').mockImplementation(() => [{ ...l.asks[0] }]);
      try { M.lettersArrive(bare); } finally { none.mockRestore(); }
      expect(bare.council!.letters).toBeUndefined();
      expect(bare.headlines.filter((x) => x.nat === 'GER').at(-1)).toMatchObject({ head: 'Germany takes back its letter', text: taken });
      expect(bare.headlines.some((x) => x.head === 'A letter from Germany')).toBe(false);
      // (No call made: Germany may write again at once, and then asks for what no moving front overtakes.)
      expect(bare.goodname).toMatchObject({ back: 1, called: bare.turn - N.NAME.calls.gap });
      expect([tableRow(bare), bare.council!.pledges.filter((x) => x.by === 'ITA'), bare.goodname!.deeds.length]).toEqual([null, [], g.goodname!.deeds.length]);
      const once = saveGame(bare);
      M.lettersArrive(bare);
      expect(saveGame(bare)).toBe(once);
      const wants = vi.spyOn(M, 'wantsOfYou').mockImplementation(() => [{ ...l.asks[0] }, { kind: 'goods', good: 'pp', amt: 2, months: 3 }]);
      // (Nor where the enemy has entered his own country since: nobody asks more of him then, and the call is taken back
      // whatever it asks. A pretend Romania's was reworded for money on the day the Soviet army crossed its border.)
      const invaded = clone(opens);
      invaded.regions.find((r) => r.owner === 'ITA' && !r.overseas && r.nb.length > 0)!.ctrl = 'FRA';
      expect(A.homeInvaded(invaded, 'ITA')).toBe(true);
      try { M.lettersArrive(invaded); M.lettersArrive(opens); } finally { wants.mockRestore(); }
      expect(invaded.council!.letters).toBeUndefined();
      expect(invaded.headlines.filter((x) => x.nat === 'GER').at(-1)).toMatchObject({ head: 'Germany takes back its letter', text: taken });
      expect(L).toMatchObject({ id: l.id, call: l.call, until: l.until, asks: [{ kind: 'goods', good: 'pp', amt: 2 }] });
      expect(M.askGone(opens, L)).toBeNull();
      expect(M.letterWords(opens, L)).toMatch(/If your army cannot come, send me 200 in money a month for 3 months\.$/);
      const h = opens.headlines.filter((x) => x.head === 'A letter from Germany').at(-1)!;
      expect(h.text).toBe(`Germany writes to you: "${M.letterWords(opens, L)}" Answer it under DIPLOMACY.`);
      expect(h.region).toBeUndefined();
      expect(press(opens, 'table:book').letters[0].buttons.map((b) => b.label)).toEqual(['COUNT ON ME', 'NOT NOW']);
      expect(tableRow(opens)!.t).toBe('GERMANY CALLS ON YOU');
    }
    // Put away, whatever he presses: no promise, no deed.
    const deeds = g.goodname!.deeds.length;
    for (const yes of [true, false]) {
      const away = clone(g);
      expect(M.answerLetter(away, l.id, yes)).toBe('Germany takes its letter back. Nothing is held against you.');
      expect([away.council!.letters, away.council!.pledges.filter((x) => x.by === 'ITA'), away.goodname!.deeds.length]).toEqual([undefined, [], deeds]);
      // (And it is no call made: Germany may write again at once, and then asks for what no moving front overtakes.)
      expect([away.goodname!.called, away.goodname!.back]).toEqual([away.turn - N.NAME.calls.gap, 1]);
      // (Say Germany would have an attack of him or his money, the attack first.)
      const wants = vi.spyOn(M, 'wantsOfYou').mockImplementation(() => [{ ...l.asks[0] }, { kind: 'goods', good: 'pp', amt: 2, months: 3 }]);
      try {
        expect(A.callMonth(away)).toBe(true);
        expect(away.council!.letters![0]).toMatchObject({ nat: 'GER', asks: [{ kind: 'goods', good: 'pp', amt: 2 }] });
        expect(away.goodname!.back).toBeUndefined();
      } finally { wants.mockRestore(); }
      // (A small country's money is worth less to it than a letter: after a call the war overtook it asks for that all
      // the same, where it had asked for troops again. A pretend Romania read "Forget what I asked" from Germany two
      // months running, of an attack on Volhynia and then of troops at Warsaw.)
      const again = clone(g);
      M.answerLetter(again, l.id, yes);
      const little = vi.spyOn(M, 'wantsOfYou').mockImplementation((_g, _nat, least) => (least ? [{ ...l.asks[0] }, { kind: 'goods', good: 'pp', amt: 1, months: 3 }] : [{ ...l.asks[0] }]));
      try {
        expect(A.callMonth(again)).toBe(true);
        expect(again.council!.letters![0]).toMatchObject({ nat: 'GER', call: expect.any(Number), asks: [{ kind: 'goods', good: 'pp', amt: 1 }] });
        expect(M.letterWords(again, again.council!.letters![0])).toMatch(/If your army cannot come, send me 100 in money a month for 3 months\.$/);
      } finally { little.mockRestore(); }
      // (A first call is as before: an attack or troops before money that is worth no letter.)
      const first = clone(g);
      first.council!.letters = undefined; delete first.goodname!.called;
      const plain = vi.spyOn(M, 'wantsOfYou').mockImplementation((_g, _nat, least) => (least ? [{ kind: 'goods', good: 'pp', amt: 1, months: 3 }] : [{ ...l.asks[0] }]));
      try {
        expect(A.callMonth(first)).toBe(true);
        expect(first.council!.letters![0].asks[0].kind).not.toBe('goods');
      } finally { plain.mockRestore(); }
    }
    // Left lying: as the month closes Germany takes it back, where it would have "waited for his answer".
    const was = v(g, 'GER'), news = g.headlines.length;
    g.reports = g.reports.filter((r) => r.id < 900000);
    month(g);
    expect(g.headlines.slice(news).map((h) => [h.text, h.head])).toContainEqual([`Germany takes back its letter to you: "${words}"`, 'Germany takes back its letter']);
    expect((g.council!.letters ?? []).filter((x) => x.id === l.id)).toEqual([]);
    expect(g.goodname!.deeds.map((d) => d.kind)).not.toContain('silent');
    expect(v(g, 'GER')).toBeGreaterThanOrEqual(was);
    // (A place a friend has taken in the meantime, and one he took himself: the first is off, the second is his to claim.)
    const taken = idle(true);
    for (const c of [...taken.corps]) if (c.nat === 'ITA' && !c.dead && c.kind !== 'fort') relocate(taken, c, taken.byName.Tripoli);
    A.callMonth(taken);
    const t = M.council(taken).letters!.find((x) => x.call)!;
    for (const c of [...taken.regions[t.asks[0].at!].units]) relocate(taken, c, taken.byName.Paris);
    taken.regions[t.asks[0].at!].ctrl = 'GER';
    expect(M.askGone(taken, t)).toBe('I asked for your attack on Mareth. It is in friendly hands now. Forget what I asked.');
    taken.regions[t.asks[0].at!].ctrl = 'ITA';
    expect(M.askGone(taken, t)).toBeNull();
  }, 60_000);
  it('a place that falls before his troops can come is held against nobody, and he is told', () => {
    // (A pretend Italy gave its word for two corps at Uman, Uman fell the next month, and the promise vanished without a word.)
    const g = idle(true);
    A.callMonth(g);
    A.answerCall(g, M.council(g).letters!.find((x) => x.call)!, true);
    const p = M.council(g).pledges.find((x) => x.by === 'ITA' && x.call === 1)!, news = g.headlines.length;
    g.reports = g.reports.filter((r) => r.id < 900000);
    g.regions[p.at!].ctrl = 'FRA';
    month(g);
    expect(g.headlines.slice(news).map((h) => [h.text, h.head])).toContainEqual(['The Saar fell before your troops could stand there. Germany does not hold it against you, and your promise falls away.', 'The Saar fell before you came']);
    expect(M.council(g).pledges.filter((x) => x.by === 'ITA').map((x) => x.end)).toEqual(['off']);
    expect(g.goodname!.deeds.map((d) => d.kind)).toEqual(['came']);
  }, 60_000);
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
  it('his last blow is remembered past what a saved war keeps of its fights', () => {
    const g = idle(false), blow = g.turn - 1;
    fought(g, 'ITA', 'FRA', false, 1, blow);
    expect(A.partsOf(g)!.blow).toBe(blow);
    A.callMonth(g);
    expect(g.goodname!.blow).toBe(blow);
    // Nine months on, and the attack has dropped off the list: his months are still counted from it, through a save too.
    g.reports = g.reports.filter((r) => r.attNat !== 'ITA');
    g.turn += 9;
    const later = loadGame(saveGame(g))!;
    expect(A.partsOf(later)).toMatchObject({ blow, quiet: 10, light: true });
    expect(press(later, 'table:name').name!.part!.note).toMatch(/^Your army has struck no blow at an enemy of your alliance for 10 months\. /);
    // (Without the book's note they would be counted from the war's first day.)
    delete later.goodname!.blow;
    expect(A.partsOf(later)!.quiet).toBeGreaterThan(10);
  });
  it('an ally that is pressed calls on him, and each answer is remembered in its own way', () => {
    const g = idle(true);
    expect(A.tideOf(g, 'GER')).toBe(-6);
    expect(A.needOf(g, 'GER')).toBe(1);
    expect(A.callMonth(g)).toBe(true);
    const l = M.council(g).letters!.find((x) => x.call)!;
    expect(l).toMatchObject({ nat: 'GER', call: 100, turn: g.turn + 1, until: g.turn + 2 });
    expect(A.callWords(g, l)).toMatch(/^I have \d+ of France's divisions in front of me, and your army has not attacked at all\. (Send me|Attack|If your army cannot come)/);
    // How long he has been quiet, as far as the fights that are kept can say. (A saved war keeps its last two hundred.)
    const said = (x: Game): string => /your army has not attacked ([^.]+)\./.exec(A.callWords(x, l))![1];
    const lately = clone(g);
    fought(lately, 'ITA', 'FRA', false, 1, g.turn - 3);
    expect(said(lately)).toBe(`since ${M.monthName(g.turn - 3)}`);
    // (Two years on, so that there is a year to look back over.)
    const longAgo = clone(g);
    longAgo.turn += 24;
    fought(longAgo, 'ITA', 'FRA', false, 1, longAgo.turn - 14);
    expect(said(longAgo)).toBe('in more than a year');
    // (A list that was cut: other countries' fights of the last nine months fill it, and his war is older than they reach.)
    const cut = clone(g);
    cut.turn += 24;
    cut.reports = [];
    fought(cut, 'GER', 'FRA', false, 200, cut.turn - 9);
    fought(cut, 'FRA', 'GER', true, 6);
    // (The book knows of no blow of his either: the months are counted from the war's first day, as his page counts them. A
    // pretend Greece read "for 13 months" on its page and "in 8 months" in Britain's letter.)
    expect(said(cut)).toBe('in more than a year');
    const young = clone(cut);
    for (const k of Object.keys(young.flags)) if (/^war:(ITA:(FRA|UK)|(FRA|UK):ITA)$/.test(k)) young.flags[k] = young.turn - 11;
    expect(said(young)).toBe('in 11 months');
    expect(A.partsOf(young)!.quiet).toBe(11);
    // (Fifty older ones before them, as in a long sitting: the letter reads as it will once the war is saved and opened again,
    // where it said "at all" until then.)
    const sitting = clone(cut);
    sitting.reports = [];
    fought(sitting, 'GER', 'FRA', false, 50, 1);
    fought(sitting, 'GER', 'FRA', false, 200, sitting.turn - 9);
    fought(sitting, 'FRA', 'GER', true, 6);
    expect(said(sitting)).toBe('in more than a year');
    expect(said(loadGame(saveGame(sitting))!)).toBe('in more than a year');
    // (His last blow lies before them, and the book remembers its month: a pretend Britain's letter read "in more than a
    // year" in the sitting it came in, and "in 9 months" once the war had been saved and opened again.)
    const kept = clone(cut);
    kept.goodname!.blow = kept.turn - 15;
    expect(said(kept)).toBe('in more than a year');
    kept.goodname!.blow = kept.turn - 10;
    expect(said(kept)).toBe(`since ${M.monthName(kept.turn - 10)}`);
    kept.goodname!.blow = kept.turn - 5;
    expect(said(kept)).toBe('in 9 months');
    cut.flags['war:ITA:FRA'] = cut.flags['war:FRA:ITA'] = cut.turn - 4;
    expect(said(cut)).toBe('at all');
    // No second letter while this one waits, and none for four months after.
    expect(A.callMonth(g)).toBe(false);
    // (Switched off with the call on his table, the letter goes with the book: in a pretend Britain's war it stayed, and lapsed
    // two months on into "China called on you for help, and you never answered. Other countries have heard of it.")
    const off = clone(g);
    expect(N.setGoodName(off, false)).toBe(true);
    expect([off.goodname, off.council?.letters]).toEqual([undefined, undefined]);
    expect(tableRow(off)).toBeNull();
    // (And one left in a war where the switch is off, by whatever road, goes at the month's close without a word.)
    const stale = clone(g);
    delete stale.flags.goodname; delete stale.goodname;
    stale.turn = l.until;
    M.judge(stale);
    expect([stale.goodname, stale.council?.letters?.filter((x) => x.call) ?? []]).toEqual([undefined, []]);
    expect(stale.headlines.filter((h) => /waited for your answer|takes back its letter/.test(h.head ?? ''))).toEqual([]);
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
    // (Money, which no month's fighting overtakes: the Saar it first names is fought over within the month, and a call for
    // troops there is taken back.)
    M.council(g).letters!.find((x) => x.call)!.asks = [{ kind: 'goods', good: 'pp', amt: 2, months: 3 }];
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
    // (An ally he let down before does not count on his second word. A pretend Britain's page read "China counts on your
    // word" under the third promise to China in a year, two of them broken.)
    const twice = clone(g);
    N.note(twice, 'broke', ['GER']);
    press(twice, 'table:book');
    expect(press(twice, book.letters[0].buttons[0].act).note).toBe('You give your word again. Germany will believe it when it sees your army.');
    expect(press(twice, 'table:name').name!.part!.note).toBe('Germany waits to see whether your word holds this time. Keep it, and the whole alliance hears of it.');
    // (Countries fall between a month's close and his own month. A pretend Japan of 1943: Germany wrote as a month closed and
    // was beaten before Japan's turn came. Its call lay in the box, a yes made the page read "Germany counts on your word",
    // and no answer would have gone into his book as a call he never answered. A fallen writer's letter is nobody's to
    // answer; a word already given to it falls away, and shows so at once.)
    const fallen = clone(g);
    fallen.nations.GER.alive = false;
    expect(M.lettersNow(fallen)).toEqual([]);
    expect(tableRow(fallen)?.t ?? '').not.toMatch(/GERMANY/);
    expect(press(fallen, 'table:book').letters).toEqual([]);
    expect(press(fallen, 'table:name').name!.part?.note ?? '').not.toMatch(/called on you/);
    expect(press(fallen, book.letters[0].buttons[0].act).note).toBe('The letter from Germany needs no answer any more. Nothing is held against you.');
    expect(M.council(fallen).letters ?? []).toEqual([]);
    expect(M.council(fallen).pledges.filter((x) => x.call)).toEqual([]);
    const gave = clone(yes);
    expect(press(gave, 'table:book').promises[0]).toMatchObject({ head: 'YOU TO GERMANY', badge: '0 OF 3' });
    expect(press(gave, 'table:book').promises[0].buttons.map((b) => b.label)).toEqual(['Stop the money']);
    gave.nations.GER.alive = false;
    expect(press(gave, 'table:book').promises[0]).toMatchObject({ head: 'YOU TO GERMANY', badge: 'FELL AWAY', tone: 'dim', buttons: [], why: 'Germany has fallen.' });
    expect(press(gave, 'table:name').name!.part?.note ?? '').not.toMatch(/counts on your word/);
    const unread = clone(g);
    unread.nations.GER.alive = false;
    const deeds = unread.goodname!.deeds.length;
    M.judge(unread);
    expect(M.council(unread).letters ?? []).toEqual([]);
    expect(unread.goodname!.deeds).toHaveLength(deeds);
    expect(unread.goodname!.back).toBeUndefined();
    // (Fallen before its letter reached him, as his month opens: the letter never lies on his table, and the news that
    // announced it says so. A pretend Mexico read "France writes to you: "I am hard pressed, and your army has not attacked
    // at all." Answer it under DIPLOMACY" in the month Germany fell, and found nothing under DIPLOMACY to answer.)
    const told = (h: Game): string[] => h.headlines.filter((x) => x.head === 'A letter from Germany').map((x) => x.text);
    expect(told(g)).toHaveLength(1);
    expect(told(g)[0]).toMatch(/^Germany writes to you: ".*" Answer it under DIPLOMACY\.$/);
    expect(M.council(g).letters![0].turn).toBe(g.turn);
    // (A letter that stands is worded by the day's map, and as his month opens the news says what the letter says that day:
    // Italy's call counted "18 of Britain's divisions in front of me" in a pretend Thailand's news and 22 in the letter.
    // Here the letter was written for the Saar and asks for money.)
    const fresh = clone(g);
    M.lettersArrive(fresh);
    expect(told(fresh)).toEqual([`Germany writes to you: "${M.letterWords(fresh, M.council(fresh).letters![0])}" Answer it under DIPLOMACY.`]);
    expect(told(fresh)[0]).toMatch(/send me 200 in money a month for 3 months\./);
    expect(told(g)[0]).not.toBe(told(fresh)[0]);
    expect(M.council(fresh).letters).toEqual(M.council(g).letters);
    const came = clone(g);
    came.nations.GER.alive = false;
    M.lettersArrive(came);
    expect([came.council!.letters, told(came), came.goodname!.back, came.goodname!.deeds.length]).toEqual([undefined, ['Germany wrote to you before it fell. Its letter needs no answer.'], undefined, deeds]);
    // (And a call from an ally that shares no enemy with him any longer: its war is over, and so is what it asked.)
    const peace = clone(g);
    expect(M.letterStands(peace, M.council(peace).letters![0])).toBe(true);
    for (const n of Object.values(peace.nations)) n.atWar = n.id === 'GER' ? [] : n.atWar.filter((x) => x !== 'GER');
    expect(M.stillAlly(peace, 'GER')).toBe(true);
    expect(M.letterStands(peace, M.council(peace).letters![0])).toBe(false);
    expect(press(peace, 'table:book').letters).toEqual([]);
    M.lettersArrive(peace);
    expect([peace.council!.letters, told(peace), peace.goodname!.back, peace.goodname!.deeds.length]).toEqual([undefined, ['Germany wrote to you for help. You have no enemy in common any more. Its letter needs no answer.'], undefined, deeds]);
    // (And a call is taken back once the enemy stands in his own country: nobody asks more of him then, as his page says. A
    // pretend Germany that gave no orders read "NOBODY ASKS MORE" beside Italy's call, written the month before the Soviet
    // army crossed its border, and the news a month later said that it had never answered.)
    const invaded = clone(g);
    expect(A.homeInvaded(invaded, 'ITA')).toBe(false);
    invaded.regions.find((r) => r.owner === 'ITA' && !r.overseas && r.nb.length > 0)!.ctrl = 'FRA';
    expect(A.homeInvaded(invaded, 'ITA')).toBe(true);
    const sorry = 'The enemy stands in your own country now. Forget what I asked.';
    expect(M.askGone(invaded, M.council(invaded).letters![0])).toBe(sorry);
    expect(tableRow(invaded)).toMatchObject({ t: 'GERMANY WRITES TO YOU', tip: `"${sorry}" A press opens the letter.` });
    const put = press(invaded, 'table:book').letters[0];
    expect([put.text, put.buttons.map((b) => b.label)]).toEqual([sorry, ['PUT IT AWAY']]);
    expect(press(invaded, 'table:name').name!.part!.note).toBe('The enemy stands in your own country, and nobody asks more of you.');
    const before = invaded.headlines.length;
    M.judge(invaded);
    expect(M.council(invaded).letters ?? []).toEqual([]);
    expect(invaded.goodname!.deeds.map((d) => d.kind)).not.toContain('silent');
    expect(invaded.headlines.slice(before).map((h) => [h.text, h.head])).toContainEqual([`Germany takes back its letter to you: "${sorry}"`, 'Germany takes back its letter']);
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
  it('once he has given notice: no ally takes a favor from him, the one he owes is settled before he goes, and nobody writes the night before', () => {
    // (The leavers' wars of 26 December 2026. A pretend America gave notice, bought the Soviet Union's attack on Dairen for
    // a favor the month after and left: the favor fell away with the alliance. A pretend Britain owed one for an attack
    // already made, gave notice, heard nothing for three months and left with it wiped out. And the Soviet Union's
    // "land at Naples" stood in the same month's news as America's leaving.)
    const g = clone(fading);
    expect(M.leavingIn(g)).toBeNull();
    expect(M.answer(g, 'GER', ask(4), [{ kind: 'favor' }]).yes).toBe(true);
    R.giveNotice(g);
    const due = g.goodname!.notice!.due, when = M.monthName(due), no = `You leave us in ${when}. I take no favor owed from you now.`;
    expect(M.leavingIn(g)).toBe(due);
    expect(M.favorStop(g, 'GER')).toBe(no);
    expect(M.answer(g, 'GER', ask(4), [{ kind: 'favor' }])).toMatchObject({ yes: false, words: no });
    expect(M.sweeteners(g, 'GER', ask(4), []).map((x) => x.term.kind)).not.toContain('favor');
    // (Nor "that place is next", an attack for a month he is gone, or pay for later. Money now is money.)
    const next = nextOf(clone(fading)), word = (x: Game): number => M.weigh(x, 'GER', ask(4), [next]).gets.filter((w) => w.t.startsWith('Your word')).length;
    expect([word(clone(fading)), word(g)]).toEqual([1, 0]);
    expect(M.answer(clone(fading), 'GER', ask(4), [next]).yes).toBe(true);
    expect(M.answer(g, 'GER', ask(4), [next])).toMatchObject({ yes: false, words: expect.stringMatching(new RegExp(`^(No\\. )?You leave us in ${when}\\. What you promise for later is worth nothing to me\\.`)) });
    const pay: PledgeTerm = { kind: 'goods', good: 'pp', amt: 2, months: 3 }, money = (x: Game): number => M.weigh(x, 'GER', ask(4), [pay]).gets[0].v;
    expect(money(g)).toBe(money(clone(fading)));
    R.takeBack(g);
    expect(M.favorStop(g, 'GER')).toBeNull();
    // Nor does it promise him anything for the month he goes or later: the promise would fall away with the alliance.
    R.giveNotice(g);
    const busy = (by: number): PledgeTerm[] => [{ kind: 'busy', enemy: 'FRA', by }];
    expect(M.answer(g, 'GER', busy(due - 1)).words).not.toMatch(/^You leave us/);
    expect(M.answer(g, 'GER', busy(due))).toMatchObject({ yes: false, words: `You leave us in ${when}. I promise you nothing for that month.` });
    expect(M.answer(g, 'GER', busy(due + 1))).toMatchObject({ yes: false, words: `You leave us in ${when}. I promise you nothing for after that.` });
    // A favor he owes Germany, with nine months to run: Germany lets it wait, until he gives notice.
    const owes = (x: Game): Game => {
      x.nations.ITA.pp = 100;
      M.council(x).pledges.push({ id: 900, by: 'ITA', to: 'GER', kind: 'favor', deal: 901, made: x.turn - 3, first: x.turn - 3, last: x.turn + 9 });
      return x;
    };
    const dueOf = (x: Game): AllyLetter | undefined => x.council!.letters?.find((l) => l.due);
    const stays = owes(clone(fading));
    M.judge(stays);
    expect(dueOf(stays)?.asks[0].kind).not.toBe('goods');
    // (And for as many months as he has left: two closes of a month lie between this one and his going.)
    const goes = owes(clone(fading));
    R.giveNotice(goes);
    M.judge(goes);
    expect(dueOf(goes)).toMatchObject({ nat: 'GER', asks: [{ kind: 'goods', months: 2 }], due: 1 });
    expect(M.letterWords(goes, dueOf(goes)!)).toMatch(new RegExp(`^You leave us in ${M.monthName(goes.goodname!.notice!.due)}, and you still owe me a favor\\. Send me .+ a month for 2 months\\.$`));
    const soon = owes(clone(fading));
    R.giveNotice(soon);
    soon.goodname!.notice!.due = soon.turn + 2;
    M.judge(soon);
    expect(dueOf(soon)).toMatchObject({ asks: [{ kind: 'goods', months: 1 }] });
    expect(M.letterWords(soon, dueOf(soon)!)).toMatch(/and you still owe me a favor\. Send me [^.]+ this month\.$/);
    expect(M.answerLetter(soon, dueOf(soon)!.id, true)).toBe('You agree. Germany counts on you.');
    expect(M.pledgeWords(soon, M.council(soon).pledges.find((v) => v.by === 'ITA' && v.kind === 'goods')!)).toMatch(/^Send [^.]+ for one month$/);
    // The night before he goes nobody writes at all.
    const last = owes(clone(fading));
    R.giveNotice(last);
    last.goodname!.notice!.due = last.turn + 1;
    M.judge(last);
    expect(last.council!.letters).toBeUndefined();
    // (Switched off there is no notice, and nothing of this.)
    const off = owes(clone(fading));
    N.setGoodName(off, false);
    expect([M.leavingIn(off), M.favorStop(off, 'GER')]).toEqual([null, null]);
  }, 60_000);
  it('a bargain for a favor, and then notice: what the ally has not begun it takes back, what it has begun it calls in at once', () => {
    // (The same wars. The way round the closed door: shake hands on the favor first, give notice the same day.)
    const dealt = (): { g: Game; deal: number } => { const g = clone(fading); g.nations.ITA.pp = 100; return { g, deal: M.shake(g, 'GER', ask(4), [{ kind: 'favor' }])! }; };
    const favor = (g: Game): Pledge => M.council(g).pledges.find((v) => v.kind === 'favor' && v.by === 'ITA')!;
    // Without notice Germany's first month of money goes as the month closes, and the favor stands.
    const plain = dealt();
    M.judge(plain.g);
    expect([its(plain.g, plain.deal).sent, its(plain.g, plain.deal).end, favor(plain.g).end]).toEqual([1, undefined, undefined]);
    // Notice the same month: nothing has gone yet, and nothing goes. Germany takes its promise back, and the favor with it.
    const same = dealt(), had = same.g.nations.ITA.pp;
    R.giveNotice(same.g);
    const when = M.monthName(same.g.goodname!.notice!.due), why = `You leave in ${when}, and a favor from you could never be called in.`;
    M.judge(same.g);
    expect(its(same.g, same.deal)).toMatchObject({ end: 'off', sent: 0, why });
    expect(favor(same.g)).toMatchObject({ end: 'off', why });
    expect(same.g.nations.ITA.pp).toBeLessThanOrEqual(had);
    expect(same.g.headlines.filter((e) => e.head === 'Your deal with Germany is off').map((e) => e.text)).toEqual([
      `Germany takes back its promise of 400 in money a month. It gave it for a favor, and you leave your allies in ${when}: a favor from you could never be called in. The favor falls away with it.`]);
    expect(same.g.council!.letters).toBeUndefined();
    // Notice a month later: one month's money has come. Germany sends the rest as it said, and calls the favor in now, for
    // no more in all than it sends him: 1,200 over three months, so no more than 600 a month over the two he has left.
    const later = dealt();
    M.judge(later.g);
    later.g.turn++;
    R.giveNotice(later.g);
    M.judge(later.g);
    expect([its(later.g, later.deal).sent, its(later.g, later.deal).end, favor(later.g).end]).toEqual([2, undefined, undefined]);
    const l = later.g.council!.letters!.find((x) => x.due)!;
    expect(l).toMatchObject({ nat: 'GER', asks: [{ kind: 'goods', months: 2 }] });
    expect(l.asks[0].amt! * 2).toBeLessThanOrEqual(12);
    // (Without notice it would have waited for all three months of its own money first.)
    const waits = dealt();
    M.judge(waits.g);
    waits.g.turn++;
    M.judge(waits.g);
    expect(waits.g.council!.letters?.some((x) => x.due) ?? false).toBe(false);
  }, 60_000);
  it('money sent ahead for an attack, and then notice: the ally holds the rest back until it sees the attack', () => {
    // (The same door from the other side: one whose word is good is paid ahead, and a promise is judged as a month closes,
    // so an attack due in the month he leaves could never be held against him. Three months' money for nothing.)
    const dealt = (): { g: Game; deal: number } => { const g = clone(fading); N.note(g, 'kept', ['GER']); return { g, deal: M.shake(g, 'GER', ask(4), [nextOf(g)])! }; };
    const a = dealt(), b = dealt();
    for (const x of [a, b]) { expect(its(x.g, x.deal).then).toBeUndefined(); M.judge(x.g); x.g.turn++; expect(its(x.g, x.deal).sent).toBe(1); }
    R.giveNotice(a.g);
    const when = M.monthName(a.g.goodname!.notice!.due), news = a.g.headlines.length;
    M.judge(a.g); M.judge(b.g);
    expect(its(b.g, b.deal)).toMatchObject({ sent: 2 });
    expect(its(a.g, a.deal)).toMatchObject({ sent: 1, then: 1 });
    expect(its(a.g, a.deal).end).toBeUndefined();
    expect(a.g.headlines.slice(news).filter((h) => h.head === 'Germany holds back what it sends you').map((h) => h.text)).toEqual([
      `Germany holds back the rest of the 400 in money a month it promised you. It was for something you promised to do, and you leave your allies in ${when}, before that is due. It sends it once it sees you do it.`]);
    expect(M.pledgeWords(a.g, its(a.g, a.deal))).toMatch(/, once you have done your part$/);
    // (Said once: the month after, the money simply waits.)
    const said = a.g.headlines.length;
    a.g.turn++;
    M.judge(a.g);
    expect(a.g.headlines.slice(said).some((h) => h.head === 'Germany holds back what it sends you')).toBe(false);
    // And a new bargain while his notice runs: an attack he could still be held to counts, and is paid for when it is seen;
    // one due the month before he leaves is judged the month he is gone, and counts for nothing.
    const c = clone(fading);
    N.note(c, 'kept', ['GER']);
    const next = nextOf(c), strike = (by: number): PledgeTerm[] => [{ kind: 'strike', at: next.at, enemy: next.enemy, by }];
    expect(M.paysLater(c, 'GER', ask(4), strike(c.turn + 1))).toBe(false);
    R.giveNotice(c);
    expect(M.paysLater(c, 'GER', ask(4), strike(c.turn + 1))).toBe(true);
    const worth = (by: number): number => M.weigh(c, 'GER', ask(4), strike(by)).sum;
    expect(worth(c.turn + 1)).toBeGreaterThan(worth(c.turn + 2));
    expect(M.answer(c, 'GER', ask(4), strike(c.turn + 2)).words).toMatch(new RegExp(`You leave us in ${M.monthName(c.goodname!.notice!.due)}\\. What you promise for later is worth nothing to me\\.`));
  }, 60_000);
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
    expect(n.tabs.map((b) => b.label)).toEqual(['Who matters', 'Your allies', 'Standing aside', 'At war with you', 'What you did']);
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
  it('"What you did" lists every deed still remembered in the ladder\'s place, and keeps the country he was reading', () => {
    // (A pretend Britain's page had room for the newest deed only under the Soviet Union's long card: its two broken
    // promises to that country were out of sight on the page that judged it for them.)
    const g = seat(italy);
    for (let k = 0; k < 4; k++) { N.note(g, 'kept', ['GER']); g.turn++; }
    N.note(g, 'broke', ['SVK']); g.turn++;
    for (let k = 0; k < 3; k++) { N.note(g, 'silent', ['GER']); g.turn++; }
    const page = press(g, 'table:name:pick:GER').name!;
    // (Under a country, the newest six; the page draws as many of them as it has room for.)
    expect([page.record.length, page.all.length, page.rows.length > 0]).toEqual([6, 0, true]);
    const n = press(g, 'table:name:tab:deeds').name!;
    expect(n.tabs.filter((b) => b.on).map((b) => b.label)).toEqual(['What you did']);
    expect(n.rowsHead).toBe('ALL THAT THE WORLD STILL REMEMBERS OF YOU, THE NEWEST FIRST');
    expect([n.rows.length, n.record.length, n.all.length]).toEqual([0, 0, 8]);
    expect(n.all.map((d) => d.text)).toEqual([...Array(3).fill('Germany called for help, and you said nothing.'), 'You broke your word to Slovakia.', ...Array(4).fill('You kept your word to Germany.')]);
    expect(n.all.map((d) => d.good)).toEqual([false, false, false, false, true, true, true, true]);
    expect(n.all.every((d) => d.left > 0 && d.left <= 1 && /^(Forgotten by|Fades by|Never quite)/.test(d.fades))).toBe(true);
    // (The country he was reading stays beside it, also one that "Who matters" does not list; another chip brings the ladder back.)
    expect(n.pick!.nat).toBe('GER');
    press(g, 'table:name:tab:allies'); press(g, 'table:name:pick:SVK');
    expect(press(g, 'table:name:tab:deeds').name!.pick!.nat).toBe('SVK');
    const back = press(g, 'table:name:tab:main').name!;
    expect([back.all.length, back.record.length, back.rows.length > 0]).toEqual([0, 6, true]);
    // (A deed done again and again with nothing between stands once, with the newest's date and fading: a steady player's
    // rows read "You carried your part of the war." four times over, and the six under a country showed nothing else.)
    const s = seat(italy), one = seat(italy);
    for (let k = 0; k < 3; k++) { N.note(s, 'stood'); s.turn += 3; }
    N.note(s, 'kept', ['GER']); s.turn++;
    N.note(s, 'stood'); s.turn++;
    const rows = press(s, 'table:name:tab:deeds').name!.all;
    expect(rows.map((d) => d.text)).toEqual(['You carried your part of the war.', 'You kept your word to Germany.', 'You carried your part of the war for 9 months.']);
    one.turn += 6; N.note(one, 'stood'); one.turn = s.turn;
    expect(rows[2]).toEqual({ ...press(one, 'table:name:tab:deeds').name!.all[0], text: 'You carried your part of the war for 9 months.' });
    expect(press(s, 'table:name:tab:main').name!.record.map((d) => d.text)).toEqual(rows.map((d) => d.text));
    // (Nothing done yet: the page says so in the list's head, and draws no list.)
    const fresh = seat(britain), none = press(fresh, 'table:name:tab:deeds').name!;
    expect([none.rowsHead, none.all, none.rows, none.pick !== null]).toEqual(['NOTHING YET. WHAT YOU PROMISE, AND WHETHER YOU KEEP IT, IS WRITTEN DOWN HERE', [], [], true]);
    // (Reading it writes nothing into the war.)
    const before = JSON.stringify(fresh.goodname ?? null);
    press(fresh, 'table:name:tab:deeds');
    expect(JSON.stringify(fresh.goodname ?? null)).toBe(before);
  });
  it('what he picked on the page stays with that war and that seat', () => {
    // (Every campaign started from the menu has the same seed. A pretend Germany's page, then a new war as Britain in the same
    // sitting: the new page opened on Italy with no reasons under it, and an open question would have stood there too.)
    const g = seat(britain);
    press(g, 'table:name:tab:deeds');
    expect(press(g, 'table:name:ask:walk').name!.place.ask).not.toBeNull();
    expect(press(g, 'table:name').name!.rowsHead).toMatch(/^NOTHING YET/);
    const other = seat(italy), page = press(other, 'table:name').name!;
    expect([page.place.ask, page.rowsHead, page.pick?.nat]).toEqual([null, 'THE GREAT POWERS, THE LARGEST OF YOUR ALLIES AND ENEMIES, AND WHOEVER CHANGED ITS MIND', 'GER']);
    // (The table's own draft too: the book he left open as Britain does not lie open on Italy's table, and what he was
    // writing to France is not half-written there.)
    expect(press(g, 'table:book').open).toBe('book');
    expect(press(other, 'table:see').open).toBeFalsy();
    expect(press(g, 'table:word:FRA').open).toBe('word');
    expect(press(other, 'table:see').open).toBeFalsy();
    // (An older month of the same war, loaded: a new sitting as well.)
    const later = seat(britain);
    month(later);
    press(later, 'table:name:tab:foes');
    expect(press(later, 'table:name').name!.rowsHead).toBe('THE COUNTRIES YOU ARE AT WAR WITH');
    expect(press(g, 'table:name').name!.rowsHead).toMatch(/^THE GREAT POWERS/);
    // (The same war a month on keeps what he picked.)
    press(g, 'table:name:tab:foes');
    month(g);
    expect(press(g, 'table:name').name!.rowsHead).toBe('THE COUNTRIES YOU ARE AT WAR WITH');
  });
  it('nothing that cannot be taken back happens without a question, and the question says what comes of it', () => {
    const g = seat(britain);
    // (The Allies are many: he leads them, not "it".)
    expect(press(g, 'table:name').name!.place.text).toMatch(/^You stand in the Allies, and you lead them\. /);
    const ask = press(g, 'table:name:ask:walk').name!.place.ask!;
    expect(ask.title).toBe('Walk out of the Allies tonight?');
    // (Canada goes with him, so he is not alone: the card says what frees him to ask for peace.)
    expect(ask.lines.filter((x) => x.includes('let you out'))).toEqual(['Your war with Germany goes on. Outside the Allies, you can ask an enemy to let you out.']);
    expect(ask.lines[0]).toBe('You are gone today. France wakes up to the news.');
    // (Four wars are four names: a pretend Australia read "Your wars with Germany, Japan, Italy and 1 others go on.")
    const wars = (n: number): string => {
      const h = clone(g);
      for (const e of ['ITA', 'HUN', 'SVK', 'ROM'].slice(0, n - 1)) { if (!h.nations.UK.atWar.includes(e)) h.nations.UK.atWar.push(e); if (!h.nations[e].atWar.includes('UK')) h.nations[e].atWar.push('UK'); }
      press(h, 'table:name');
      return press(h, 'table:name:ask:walk').name!.place.ask!.lines.find((x) => x.includes('let you out'))!;
    };
    expect(wars(3)).toMatch(/^Your wars with \w+, \w+ and \w+ go on\. /);
    expect(wars(4)).toMatch(/^Your wars with \w+, \w+, \w+ and [A-Z]\w+ go on\. /);
    expect(wars(5)).toMatch(/^Your wars with \w+, \w+, \w+ and 2 others go on\. /);
    expect(ask.lines).toContain('Canada goes with you. Together you found the League of the Unaligned, and you lead it.'.replace('the League of the Unaligned', ask.lines.find((x) => x.startsWith('Canada goes'))!.slice('Canada goes with you. Together you found '.length, -', and you lead it.'.length)));
    expect(ask.lines.at(-1)).toBe('Every ally you leave remembers it for the rest of the war, and the whole world hears that you walk out on your friends.');
    expect([ask.yes.label, ask.no.label]).toEqual(['WALK OUT TONIGHT', 'NO, STAY AS YOU ARE']);
    expect(press(g, 'table:name:no').name!.place.ask).toBeNull();
    expect(R.allianceOf(g)?.id).toBe('allies');
    // Out of his month the answer is no.
    press(g, 'table:name:ask:walk');
    expect(tableAct(g, 'table:name:yes', false)).toMatchObject({ note: 'It is not your month.', dirty: false });
    expect(R.allianceOf(g)?.id).toBe('allies');
    // The notice card: his open promises fall away, but a favor he owes is asked back first, and the card says so.
    const lines = (x: Game): string[] => press(x, 'table:name:ask:notice').name!.place.ask!.lines.filter((l) => /promise|favor/.test(l));
    const two = clone(g), owing = clone(g), both = clone(g), ally = M.alliesOf(g)[0];
    const debt: Pledge = { id: 900, by: 'UK', to: ally, kind: 'favor', deal: 901, made: g.turn, first: g.turn, last: g.turn + 12 };
    const word: Pledge = { id: 902, by: 'UK', to: ally, kind: 'goods', good: 'pp', amt: 1, months: 3, sent: 0, deal: 903, made: g.turn, first: g.turn, last: g.turn + 4 };
    M.council(two).pledges.push({ ...word }, { ...word, id: 904, deal: 905 });
    M.council(owing).pledges.push({ ...debt });
    M.council(both).pledges.push({ ...debt }, { ...word });
    expect(lines(clone(g))).toEqual([]);
    expect(lines(two)).toEqual(['Your 2 open promises fall away, and nobody blames you.']);
    expect(lines(owing)).toEqual(['An ally you owe a favor asks you to pay it before you go, or calls the deal off.']);
    expect(lines(both)).toEqual(['An ally you owe a favor asks you to pay it before you go, or calls the deal off. Your other open promises fall away, and nobody blames you.']);
    expect(press(owing, 'table:name:ask:walk').name!.place.ask!.lines).toContain('Your open promise is broken, and counted against your word.');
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
