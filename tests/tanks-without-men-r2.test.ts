// TANKS WITHOUT NEW MEN, offered where he looks (release 2; the late wars' playtest of 26 December 2026, third round: a
// Soviet Union with money, no men for new corps and a front that stood still for 21 months. The list named a battleship for
// the money, BUILD promised a tank division in 13 turns, and the infantry that could have been tanks in one stood in a
// sentence near the end of a hover). Played through the 3D game's own doorway.
import { describe, expect, it, vi } from 'vitest';
vi.hoisted(() => { const g = globalThis as Record<string, unknown>; g.TC_FAR = 1; g.TC_HOME_FRONT = 1; g.TC_BUILD_DOOR = 1; });
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { setQuick } from '../src/campaign/arsenal';
import { poolAtStart } from '../src/campaign/manpower';
import { quietRowClass } from '../src/campaign/quiet';
import { shortOfOil } from '../src/campaign/resources';
import { loadGame, saveGame } from '../src/campaign/save';
import { enemyWithin } from '../src/campaign/staffretools';
import type { Game } from '../src/campaign/types';
import { retrainTerms, whyNoRetrain } from '../src/campaign/unitcards';
import { armourPicks, armourSet, setAct, setPrice } from '../unreal/TheaterCommand/Rules/moves-armour';

/* eslint-disable @typescript-eslint/no-explicit-any */
type Bridge = Record<string, (...args: unknown[]) => any>;
const TC = (): Bridge => (globalThis as unknown as { TC: Bridge }).TC;
const load = (g: Game): void => { TC().load(saveGame(g)); };
const text = (): string => TC().save().text;
const now = (): Game => loadGame(text()) as Game;

/** Germany after a month of war, its corps rested, with tanks learned. */
const opened = ((): string => {
  const door = TC().starts();
  TC().start({ human: 'GER', view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, history: door.history, ship: [] });
  TC().endMonth();
  return text();
})();
/** That war with the reserve of men spent, this much in the treasury, an army on foot, and three corps of the line sent home to the Rhineland. */
function war(pp: number): Game {
  const s = loadGame(opened) as Game;
  setQuick(s, true);
  s.flags.retrain = 1;
  s.flags['mps:GER'] = poolAtStart(s, 'GER'); s.flags['mp:GER'] = 0;
  s.nations.GER.pp = pp;
  // (An army on foot: all but two of its tank and motorized corps are infantry.)
  for (const c of s.corps.filter((x) => x.nat === 'GER' && !x.dead && (x.kind === 'arm' || x.kind === 'mot')).slice(2)) c.kind = 'inf';
  const home = s.regions.find((r) => r.name === 'Rhineland')!; // (Berlin has Poland two provinces away)
  for (const c of s.corps.filter((x) => x.nat === 'GER' && !x.dead && x.kind === 'inf' && !x.elite && x.town === undefined && enemyWithin(s, 'GER', x.reg, 2)).slice(0, 3)) {
    s.regions[c.reg].units.splice(s.regions[c.reg].units.indexOf(c), 1);
    c.reg = home.id; c.supplied = true; home.units.push(c);
  }
  for (const c of s.corps) if (c.nat === 'GER') { c.ap = c.apMax; c.fought = undefined as never; }
  return s;
}
const row = (re: RegExp): { k: string; t: string; tip: string; sort?: string } | undefined => TC().view().todo.find((r: { t: string }) => re.test(r.t));
const OFFER = /^NO NEW MEN, BUT MONEY FOR TANKS$/, PLAIN = /^NO MEN LEFT FOR A NEW CORPS$/;
const tanksCard = (): any => TC().page('home').home.raising.units.find((u: { key: string }) => u.key.split('@')[0] === 'corps:arm');
const section = (id: string): any => TC().page(id).sections.find((x: { heading: string }) => x.heading === 'TANKS WITHOUT NEW MEN');
const offerOnBuild = (): any => tanksCard().needs.find((x: { act: string }) => /^retrain:/.test(x.act));

describe('the corps one press turns into tanks', () => {
  it('stand far from any enemy, by the rule and at the price of each corps\'s own card, and leave something in the treasury', () => {
    const s = war(400), all = armourPicks(s, true), set = armourSet(s, true, 400);
    expect(set.length).toBe(3);
    for (const x of set) {
      expect(x.c.kind).toBe('inf');
      expect(enemyWithin(s, 'GER', x.c.reg, 2)).toBe(false);
      expect(whyNoRetrain(s, x.c, 'arm')).toBeNull();
      expect(x.price).toBe(retrainTerms(s, x.c, 'arm')!.price);
    }
    // (Those near the enemy come after all the others, and the press never takes them.)
    expect(all.map((x) => Number(x.far))).toEqual(all.map((x) => Number(x.far)).sort((a, b) => b - a));
    // (For the money of one it is one, and with less than its price and what is kept back it is none.)
    const one = set[0].price;
    expect(armourSet(s, true, one + 8).map((x) => x.c.id)).toEqual([set[0].c.id]);
    expect(armourSet(s, true, one + 7)).toEqual([]);
    expect(armourSet(s, false, 400)).toEqual([]); // (with men for a new corps there is no such offer)
  }, 60000);

  it('are not offered while his oil runs short, nor once one corps in three has engines', () => {
    const s = war(400);
    expect(shortOfOil(s, 'GER')).toBe(false);
    const res = (s.nations.GER as unknown as { res: { oilMet: number } }).res;
    res.oilMet = 0.5;
    expect(shortOfOil(s, 'GER')).toBe(true);
    expect(armourSet(s, true, 400)).toEqual([]);
    res.oilMet = 1;
    const foot = s.corps.filter((c) => c.nat === 'GER' && !c.dead && c.kind === 'inf');
    for (const c of foot.slice(0, Math.ceil(foot.length / 2))) c.kind = 'arm';
    expect(armourSet(s, true, 400)).toEqual([]);
  }, 60000);
});

describe('where he meets the offer', () => {
  it('in the title of the list\'s row, which opens a page with the press on top', () => {
    load(war(400));
    const r = row(OFFER)!, g = now(), set = armourSet(g, true, g.nations.GER.pp);
    expect(row(PLAIN)).toBeUndefined();
    expect(r.k).toBe('page:men');
    expect(quietRowClass({ ...r, sort: 'old' }).id).toBe('men-old');
    expect(r.tip).toMatch(/ Money can still turn infantry into tanks, which takes no new men: three infantry corps far from the front could begin this month, for [\d,]+\. /);
    expect(r.tip).toContain(Math.round(setPrice(set) * 100).toLocaleString('en-US'));
    expect(r.tip).toMatch(/ Click to open THE RESERVE OF MEN, where one press does it\.$/);
    const page = TC().page('men');
    expect(page.sections[0].heading).toBe('TANKS WITHOUT NEW MEN');
    expect(page.sections[0].rows[0].buttons.map((b: any) => [b.label, b.act, b.ok])).toEqual([['TURN THREE INTO TANKS', setAct(set), true]]);
    // (The three that the press takes are not listed a second time, one by one.)
    const ids = set.map((x) => `retrain:${x.c.id}:arm`);
    expect(page.sections[0].rows.slice(1).flatMap((x: any) => x.buttons.map((b: any) => b.act)).some((a: string) => ids.includes(a))).toBe(false);
  }, 60000);

  it('and with money for no tanks the row is as it was', () => {
    load(war(20));
    expect(row(OFFER)).toBeUndefined();
    expect(row(PLAIN)?.tip ?? '').toMatch(/ Click to open THE RESERVE OF MEN\.$/);
    expect(offerOnBuild()).toBeUndefined();
  }, 60000);

  it('on the Tanks card of BUILD, only while the men are what is missing', () => {
    const s = war(400);
    load(s);
    const x = offerOnBuild();
    expect([x.ok, x.can, x.text, x.fix]).toEqual([true, true, 'Three of your infantry corps can become tanks', 'Turn them into tanks']);
    expect(x.terms).toMatch(/^[\d,]+, \d turns?$/);
    expect(x.act).toBe(setAct(armourSet(s, true, 400)));
    s.flags['mp:GER'] = poolAtStart(s, 'GER') / 2;
    load(s);
    expect(offerOnBuild()).toBeUndefined();
  }, 60000);

  it('and MONEY LIES IDLE names it before anything else the money would buy', () => {
    const s = war(900);
    // (The treasury has grown for four months, and half a year's income and more lies in it.)
    (s.flags as Record<string, unknown>).todoStood = { idle: 4, 'idle:at': 80000, 'idle:rich': 4, 'idle:told': 4 };
    load(s);
    const r = row(/^MONEY LIES IDLE$/);
    expect(r?.k).toBe('page:men');
    expect(r!.tip).toMatch(/^[\d,]+ lies idle(?:, the income of .+, and the treasury still grows)?: it would pay for tanks for (?:one|two|three) of your infantry corps far from the front, which takes no new men/);
    expect(r!.tip).toMatch(/Open THE RESERVE OF MEN to spend it\.$/);
  }, 60000);
});

describe('the press', () => {
  it('sends them all, says so, shows them under ON ORDER, and can be taken back in the same month', () => {
    const s = war(400);
    load(s);
    const set = armourSet(s, true, 400), ids = set.map((x) => x.c.id), before = now().nations.GER.pp;
    const going = TC().page('home').home.orders.length;
    const did = TC().act(setAct(set));
    expect(did.ok).toBe(true);
    expect(did.note).toMatch(/^.+, .+ and .+ retrain as tanks, ready by [A-Z][a-z]+ \d{4}\.$/);
    let g = now();
    expect(ids.map((id) => g.corps.find((c) => c.id === id)!.retrain?.to)).toEqual(['arm', 'arm', 'arm']);
    expect(before - g.nations.GER.pp).toBeCloseTo(setPrice(set), 6);
    const home = TC().page('home').home, mine = home.orders.filter((o: any) => o.unit === 'arm' && /^retrain:back:/.test(o.act));
    expect(home.orders.length - going).toBe(3);
    expect(mine.map((o: any) => [Number(o.act.split(':')[2]), o.cancel, o.share]).sort((a: any, b: any) => a[0] - b[0])).toEqual([...ids].sort((a, b) => a - b).map((id) => [id, true, 0]));
    expect(mine.every((o: any) => o.id < -1)).toBe(true);
    expect(TC().view().treasury.retraining).toBe(3);
    expect(TC().view().treasury.orders.length + 3 + home.counts.going - home.counts.going).toBe(home.orders.length);
    const first = section('men').rows[0];
    expect([first.title, first.buttons[0].label]).toEqual(['Three corps are becoming tank corps', 'CALL THEM BACK']);
    expect(TC().act(first.buttons[0].act).note).toMatch(/ are back from retraining; the money is returned\.$/);
    g = now();
    expect([g.nations.GER.pp, g.corps.some((c) => c.nat === 'GER' && c.retrain)]).toEqual([before, false]);
    expect(TC().view().treasury.retraining).toBeUndefined();
  }, 60000);

  it('takes those that still can where one of them has marched since, and refuses with the reason where none can', () => {
    const s = war(400), set = armourSet(s, true, 400);
    s.corps.find((c) => c.id === set[1].c.id)!.ap = 0;
    load(s);
    const did = TC().act(setAct(set));
    expect(did.ok).toBe(true);
    expect(did.note).toContain(`${set[0].c.name} and ${set[2].c.name} retrain`);
    expect(TC().act(`retrain:${set[1].c.id}+${set[0].c.id}:arm`)).toMatchObject({ ok: false, note: 'It has marched this month already. Retraining starts on a quiet month.' });
  }, 60000);
});
