// The four faults of the newcomer's playtest of 26 December 2026 in the campaign's staff notes, mended: the attack note
// points at an attack that can be won and names it, the railway note comes without an army in hand and never holds the
// later notes back, the note on goals says its last month, the raid asks for no desk, and the tip on a cut line names it.
// src/campaign/lessons.ts, data/campaign/lessons.json, Rules/moves-attacks.ts, Rules/campaign-bridge.ts.
// @ts-nocheck
import { readFileSync } from 'node:fs';
import { beforeAll, beforeEach, describe, expect, it, vi } from 'vitest';
import {
  CLOSING, LESSONS, MORE, STANDS_MOST, TIPS, WORDS_MOST, WORDS_MOST_RAID, cameIn, currentLesson, currentMore, keepCame, lessonWords, namedWords, placeThe, readNotebook, winterHere, withNames, wordCount,
} from '../src/campaign/lessons';
import { GOALS } from '../src/campaign/goals';
import { cutThroughGuns } from '../src/campaign/rails';
import { loadGame, saveGame } from '../src/campaign/save';
import { placesSaid } from '../src/campaign/towns';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

// (The BUILD door's words are lent to the notes as the rules load.)
vi.hoisted(() => { (globalThis as any).TC_BUILD_DOOR = 1; });

const TC = () => (globalThis as any).TC;
const read = (path: string): string => readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${path}`, import.meta.url), 'utf8');
const SHIP: string[] = [];
for (const m of read('Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

const TEN = LESSONS.map((l) => l.id);
const lesson = (id: string) => LESSONS.find((l) => l.id === id) ?? MORE.find((l) => l.id === id)!;
const upTo = (id: string): string[] => TEN.slice(0, TEN.indexOf(id));
const game = () => loadGame(TC().save().text)!;
const note = (m = {}) => TC().lessonNow(m).note;
const at = (reg: number): number[] => TC().view().corps.filter((c: any) => c.reg === reg && c.nat === 'GER' && c.canOrder).map((c: any) => c.id);
const name = (reg: number): string => placeThe(game().regions[reg].name);
const teach = (done: string[], tips = ['kept', 'cut']): void => { TC().notebook({ on: true, set: false, done, later: [], tips }); };
/** What a player who trusts the staff's buttons presses in a month. */
const buttons = (): void => { for (const a of ['walkin:all', 'strike:all', 'moves:send', 'postidle']) TC().act(a); };
/** FIRST COMMAND as its door opens it, kept as it stood at each month's opening. */
const saves: string[] = [];
const load = (text: string, done: string[], tips?: string[]): void => { TC().load(text); TC().r2Ship(SHIP); teach(done, tips); };
const month = (n: number, done: string[], tips?: string[]): void => load(saves[n], done, tips);

const switches = (): void => { (globalThis as any).TC_HOME_FRONT = 1; (globalThis as any).TC_BUILD_DOOR = 1; (globalThis as any).TC_HOLD_ORDER = 1; };
beforeEach(switches);
beforeAll(() => {
  switches();
  TC().start({ human: 'GER', view: 'grand', seed: 4711, world: true, level: 'cadet', depth: 'field', first: true, ship: SHIP });
  TC().r2Ship(SHIP);
  for (let k = 0; k < 6; k++) { saves.push(TC().save().text); buttons(); TC().endMonth(); }
}, 240000);

describe('the words that name a place', () => {
  it('keep to their limits with the longest names the map has, and leave no brace open', () => {
    month(0, []);
    const longest = game().regions.map((r: any) => placeThe(r.name)).sort((a: string, b: string) => wordCount(b) - wordCount(a))[0];
    expect(wordCount(longest)).toBeGreaterThanOrEqual(3);
    const names = { army: longest, target: longest, field: longest };
    for (const id of ['attack', 'rail', 'raid']) {
      const text = lessonWords(game(), lesson(id), 'unreal', '', false, names).text;
      expect(text).toContain(longest);
      expect(text).not.toMatch(/[{}\u2013\u2014!]/);
      expect(wordCount(text), id).toBeLessThanOrEqual(id === 'raid' ? WORDS_MOST_RAID : WORDS_MOST);
      // (and without names a lesson reads as it always did)
      expect(lessonWords(game(), lesson(id), 'unreal').text).toBe(namedWords(lesson(id).text, 'unreal'));
    }
    const tip = withNames(TIPS.find((t) => t.id === 'cut')!.named!, { place: longest });
    expect(tip).toMatch(/is cut: a red lamp\./);
    expect(wordCount(tip)).toBeLessThanOrEqual(WORDS_MOST);
  });

  it('the raid asks for no desk in the 3D game', () => {
    const text = namedWords(lesson('raid').text, 'unreal');
    expect(text).toMatch(/^Click your aircraft on the map: choose bombers, a raid and a target\./);
    expect(`${text} ${lesson('raid').named}`).not.toMatch(/STAFF|yourself/);
  });
});

describe('lesson 4, the attack', () => {
  it('points at an army and the ground it can win, by their names, and never at the Saar', () => {
    month(0, upTo('attack'));
    const n = note();
    expect(n).toMatchObject({ id: 'attack', due: 'foe' });
    expect(game().regions[n.region].name).not.toBe('Saar');
    expect(n.text).toContain(`Right-click ${name(n.target)} with the army from ${name(n.region)}.`);
    const card = TC().previewAttack(at(n.region), n.target, true);
    expect(card.chance).toBeGreaterThanOrEqual(0.7);
  });

  it('names what the army in hand can take, where that is worth an attack, and else the army that has one', () => {
    month(0, upTo('attack'));
    const regions = game().regions, saar = regions.find((r: any) => r.name === 'Saar').id, first = note();
    expect(note({ inHand: at(saar) })).toMatchObject({ region: first.region, target: first.target });
    const armies = new Map<number, number[]>();
    for (const c of TC().view().corps) if (c.nat === 'GER' && c.canOrder && c.reg !== first.region) armies.set(c.reg, [...(armies.get(c.reg) ?? []), c.id]);
    const others = [...armies.values()].map((inHand) => note({ inHand }));
    expect(others.some((n: any) => n.region !== first.region && n.target >= 0)).toBe(true);
  });

  it('waits while no attack is worth making, and the next lesson comes', () => {
    month(1, upTo('attack'));
    const g = game(), b = readNotebook({ on: true, done: upTo('attack') });
    expect(currentLesson(g, b, {})?.id).toBe('attack');
    expect(currentLesson(g, b, { worth: () => true })?.id).toBe('attack');
    expect(currentLesson(g, b, { worth: () => false })?.id).toBe('end');
    // One that has had its months makes way for another that is due, and is back when there is none.
    expect(currentLesson(g, b, { worth: () => true }, (id) => id === 'attack')?.id).toBe('end');
    expect(currentLesson(g, b, { worth: () => true }, () => true)?.id).toBe('attack');
  });
});

describe('lesson 8, the railway', () => {
  it('comes in October for an army of the rear that nobody has in hand, and a train can take it whole', () => {
    month(0, upTo('rail'));
    expect(note()?.id).not.toBe('rail');
    const k = [1, 2, 3, 4].find((m) => { month(m, upTo('rail')); return note()?.id === 'rail'; });
    expect(k).toBeTruthy();
    const n = note();
    expect(n).toBeTruthy();
    // (As English says the place, "The army in Bohemia", like every page: towns.ts placesSaid.)
    expect(n.text).toContain(placesSaid(game(), `The army at ${name(n.region)} is far from the front.`));
    expect(n.region).not.toBe(game().nations.GER.capital);
    const hand = at(n.region);
    // (With it in hand the note reads as before: the lit railway is where a train can take this army.)
    const held = note({ inHand: hand });
    expect(held.id).toBe('rail');
    expect(held.text).toBe(lesson('rail').text);
    expect(held.region).toBe(-1);
    // Sent up by the staff's button instead, it is on its way, and the note makes room.
    TC().act('moves:send');
    expect(note()?.region === n.region && note()?.id === 'rail').toBe(false);
  }, 60000);

  it('never holds the four later notes back: they come from the fifth month, one at a time', () => {
    const done = TEN.filter((id) => id !== 'rail'), g = game(), b = readNotebook({ on: true, done }), all = () => true;
    g.turn = 4;
    expect(currentMore(g, b, all)).toBeNull();
    g.turn = 5;
    expect(currentMore(g, b, all)?.id).toBe('goals');
    expect(currentMore(g, b, all, 5)).toBeNull();
    // All ten done, the closing note still goes first and has its month.
    expect(currentMore(g, readNotebook({ on: true, done: TEN }), all)).toBeNull();
    expect(currentMore(g, readNotebook({ on: true, done: [...TEN, CLOSING.id] }), all)?.id).toBe('goals');
  });
});

describe('a player who follows the staff\'s buttons and no note', () => {
  it('is told the last month of his short campaign in January 1940, and the note stays until he has read GOALS', () => {
    month(0, upTo('rail'));
    const seen: string[] = [];
    for (let k = 0; k < 4; k++) { note(); buttons(); TC().endMonth(); seen.push(note()?.id ?? ''); }
    expect(STANDS_MOST).toBe(2);
    expect(TC().view().date).toBe('January 1940');
    const n = note();
    expect(n).toMatchObject({ kind: 'lesson', id: 'goals', n: 1, of: 4 });
    expect(GOALS.GER.short.by).toBe(28);
    expect(n.text).toMatch(/^Your short campaign must be won by the end of December 1941\. GOALS \(O\) lists/);
    expect(TC().page('goals', -1).sections[0].text).toContain('by the end of December 1941');
    expect(seen.slice(0, 3)).not.toContain('goals');
    // (that page was its deed; the lesson that made way is back for the rest of the month)
    const after = TC().lessonNow({});
    expect(after.stamped).toEqual(['goals']);
    expect(after.note?.of ?? 10).toBe(10);
  }, 60000);

  it('sees every one of the notes in his first year, though he does what none but GOALS asks, and a save read in goes on where it stood', () => {
    // (The raid, the building, the agent and the report are never done here: a note that has had its two months makes way for the next.)
    month(5, upTo('rail').concat('card'));
    const came: string[] = [];
    for (let k = 0; k < 14; k++) {
      const id = note()?.id;
      if (id && !came.includes(id)) came.push(id);
      if (id === 'goals') { TC().page('goals', -1); const next = note()?.id; if (next && !came.includes(next)) came.push(next); }
      // (Every second month he puts the game away and comes back: his notebook is kept beside the save.)
      if (k % 2) { const book = JSON.parse(JSON.stringify(TC().notebook().book)), text = TC().save().text; TC().start({ human: 'FRA', view: 'grand', seed: 3, world: true }); TC().notebook(book); TC().load(text); TC().r2Ship(SHIP); }
      TC().endMonth();
    }
    for (const id of ['raid', 'goals', 'build', 'town', 'agent', 'report']) expect(came, came.join()).toContain(id);
    expect(came.indexOf('goals')).toBeLessThan(came.indexOf('town'));
    expect(came.indexOf('town')).toBeLessThan(came.indexOf('agent'));
    expect(came.indexOf('agent')).toBeLessThan(came.indexOf('report'));
    // What had its months and is still to be done waits in the Guide.
    const rows = TC().guide({}).groups.flatMap((x: any) => x.rows);
    expect(rows.find((r: any) => r.id === 'town').state).toBe('now');
  }, 120000);

  it('"Read the month card" lies on the cards of two months, and is done by the third for a player who clicks no line of them', () => {
    // (The newcomer's night of 26 December 2026: it lay on every card he opened, until one of its pins was clicked.)
    month(2, upTo('card'));
    const card = (): any => TC().lessonNow({ card: true });
    for (let k = 0; k < STANDS_MOST; k++) { expect(card().note?.id, `card ${k + 1}`).toBe('card'); TC().endMonth(); }
    const third = card();
    expect([third.note?.id === 'card', third.stamped]).toEqual([false, ['card']]);
    expect(card().stamped).toEqual([]);
    expect(TC().notebook().book.done).toContain('card');
  }, 60000);

  it('the notebook keeps the months of the campaign last played, and lends them to no other', () => {
    const g = game(), b = readNotebook({ on: true, came: { war: `GER:${g.flags.seat ?? 1}`, at: { raid: 1, nonsense: 2, goals: 99 } } });
    expect(b.came!.at).toEqual({ raid: 1, goals: 99 });
    expect(cameIn(g, b)).toEqual({ raid: 1 });
    keepCame(g, b, { raid: 1, town: 2 });
    expect(cameIn(g, readNotebook(JSON.parse(JSON.stringify(b))))).toEqual({ raid: 1, town: 2 });
    g.human = 'FRA';
    expect(cameIn(g, b)).toEqual({});
    expect(readNotebook({ came: 'x' })).toEqual(readNotebook({}));
  });

  it('LATER puts away the note he sees, not the lesson behind it', () => {
    month(5, TEN.filter((id) => id !== 'raid' && id !== 'rail'));
    TC().lessonAct('again:goals');
    expect(note()?.id).toBe('goals');
    TC().lessonAct('later');
    const rows = TC().guide({}).groups.flatMap((x: any) => x.rows);
    expect(rows.find((r: any) => r.id === 'goals').state).toBe('now');
    expect(note()?.id).not.toBe('goals');
    TC().endMonth();
    expect(note()?.id).not.toBe('goals');
  }, 60000);
});

describe('lesson 10, on winter', () => {
  it('comes before the notes on towns, agents and reports, and after the one on goals, once the raid has had its months', () => {
    // (Its player neither raids nor builds: the second playtest, seeds 12 and 13, where it came in September 1940.)
    const none = { raid: 0, build: 0, goals: 0, town: 0, agent: 0, report: 0 } as Record<string, number>;
    month(3, TEN.filter((id) => id !== 'raid' && id !== 'build'));
    const came: string[] = [], at: Record<string, string> = {};
    for (let k = 0; k < 10; k++) {
      const n = note();
      if (n && !(n.id in at)) { at[n.id] = TC().view().date; came.push(n.id); }
      TC().endMonth();
    }
    expect(came.every((id) => id in none), came.join()).toBe(true);
    expect(came[0], JSON.stringify(at)).toBe('raid');
    expect(came.indexOf('build')).toBeLessThan(came.indexOf('town'));
    expect(came.indexOf('goals')).toBeLessThan(came.indexOf('town'));
    expect(at.goals).toMatch(/^(January|February) 1940$/);
    expect(at.build).toMatch(/^(January|February|March) 1940$/);
  }, 90000);

  it('leaves a later note that is up already where it stands', () => {
    month(5, TEN.filter((id) => id !== 'build').concat(CLOSING.id, 'goals'));
    TC().lessonAct('again:town');
    expect(note()?.id).toBe('town');
    TC().lessonAct('later');
    expect(note()?.id).toBe('build');
  });

  it('speaks of winter from November to March, and nowhere in the south', () => {
    month(0, []);
    const g = game(), build = lesson('build'), said = (turn: number): string => { g.turn = turn; return lessonWords(g, build, 'unreal').text; };
    // (Month 1 is September 1939.)
    const winters = Array.from({ length: 12 }, (_, k) => k + 1).filter((t) => /Winter is for building: open BUILD and place one order\./.test(said(t)));
    expect(winters).toEqual([3, 4, 5, 6, 7]);
    for (const t of [1, 2, 8, 12]) expect(said(t)).toBe('An army that stands a whole month rests and mends. While it rests, open BUILD and place one order. Guns round a rail junction guard it against bombers.');
    g.turn = 12;
    expect(lessonWords(g, build, 'browser', ' under STAFF').text).toContain('While it rests, place one order in BUILD under STAFF.');
    g.turn = 5;
    expect(winterHere(g)).toBe(true);
    const south = Object.keys(g.nations).filter((n) => { g.human = n; return !winterHere(g); });
    expect(south).toEqual(expect.arrayContaining(['ARG', 'BRA']));
    for (const n of ['GER', 'FIN', 'USA', 'JAP', 'ITA']) expect(south, n).not.toContain(n);
  });
});

describe('lesson 9, the raid', () => {
  it('names an airfield with bombers that have a target, and is earned while the staff keeps the air war', () => {
    const k = [3, 4, 5].find((m) => { month(m, upTo('raid')); return note()?.id === 'raid'; });
    expect(k).toBeTruthy();
    const n = note(), s = game();
    // ("at Berlin", "in Bavaria": a town or a province, whichever they stand at that month)
    expect(['at', 'in'].some((x) => n.text.includes(`Click your bombers ${x} ${name(n.region)} on the map`))).toBe(true);
    const wings = s.airFleets.filter((f: any) => f.nat === 'GER' && f.base === n.region && f.bmr > 0);
    expect(wings.length).toBeGreaterThan(0);
    const air = () => TC().view().command.desks.find((d: any) => d.id === 'air').staff;
    expect(air()).toBe(true);
    // (more than one group can lie there, and not each has a target)
    const target = s.regions.find((r: any) => s.nations.GER.atWar.includes(r.ctrl) && wings.some((w: any) => TC().act(`raid:bomb:${r.id}:${w.id}`).ok));
    expect(target).toBeTruthy();
    expect(TC().lessonNow({}).stamped).toContain('raid');
    expect(air()).toBe(true);
  }, 60000);
});

describe('the tip on a cut line', () => {
  // (A line cut by bombers where no guns stood: stageCut cuts it, and the guns it went through are written beside it.)
  const open = (n: number, regs: number[], done: string[]): void => {
    const g = loadGame(saves[n])!;
    for (const r of regs) g.flags[`railaa:${r}`] = 1;
    load(saveGame(g), done, ['kept']);
    note();
  };
  const cut = (reg: number): void => { expect(TC().stageCut(reg, 'bombed').ok).toBe(true); };
  const mine = (n: number): number => loadGame(saves[n])!.regions.find((r: any) => r.ctrl === 'GER' && r.name === 'Hanover')!.id;

  it('names the province, and goes with any order, one given by a button too', () => {
    const reg = mine(0);
    open(0, [reg], upTo('rail'));
    cut(reg);
    const n = note();
    expect(n).toMatchObject({ kind: 'tip', id: 'cut', region: reg });
    expect(n.text.startsWith('The line through Hanover is cut: a red lamp.')).toBe(true);
    // A page opened is no order; a button that sends the rear up is one.
    TC().act('open:moves');
    expect(note()?.id).toBe('cut');
    expect(TC().act('moves:send').ok).toBe(true);
    expect(note()?.kind).not.toBe('tip');
  }, 60000);

  it('is no word on a line that was cut before he took the province', () => {
    month(0, upTo('rail'));
    const was = game(), theirs = was.regions.filter((r: any) => r.ctrl === 'POL').map((r: any) => r.id);
    open(0, theirs, upTo('rail'));
    for (const r of theirs) TC().stageCut(r, 'bombed');
    expect(note()?.kind).not.toBe('tip');
    expect(TC().act('strike:all').ok).toBe(true);
    const now = game(), taken = theirs.filter((r: number) => now.regions[r].ctrl === 'GER');
    expect(taken.some((r: number) => cutThroughGuns(now, r) === 0)).toBe(true);
    expect(note()?.kind).not.toBe('tip');
  }, 60000);

  it('CLOSE on it puts the tip away, and never the closing note', () => {
    const reg = mine(1);
    open(1, [reg], TEN);
    expect(note()?.kind).toBe('closing');
    cut(reg);
    expect(note()?.id).toBe('cut');
    expect(TC().lessonAct('close').note?.kind).toBe('closing');
    expect(TC().notebook().book.done).not.toContain(CLOSING.id);
  }, 60000);
});

describe('the 3D game\'s pointer', () => {
  const pc = read('Campaign/CampaignPlayerController.cpp'), aim = pc.slice(pc.indexOf('::AimLesson()'), pc.indexOf('::LayGroundPointer('));
  it('frames the ground and the army the note names, and no longer the staff\'s desk for the raid', () => {
    expect(read('Campaign/CampaignSession.cpp')).toContain('TryGetNumberField(TEXT("target"), Number)');
    expect(aim).toContain('return Region != LessonNote.Target;');
    expect(aim).toContain('Wing.Base == LessonNote.Region');
    expect(aim).not.toContain('Air->bStaff');
    expect(aim).toContain('LessonNote.Kind == TEXT("tip") && LessonNote.Region != INDEX_NONE');
  });
});
