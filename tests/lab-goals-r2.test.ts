// A goal for the research teams (src/campaign/labgoals.ts, Rules/lab-goals.ts; release 2, 25 December 2026). In wars of 24
// months at peace an idle research team was what stopped a run of quiet months most, eight months of 24.
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { goalMonths, labGoals, roadTo } from '../src/campaign/labgoals';
import { loadGame, saveGame } from '../src/campaign/save';
import { spyTeamsOf, teamsOf, techById, whyNotResearch } from '../src/campaign/tech';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Node { id: string; name: string; state: string; can: boolean; stop: boolean; why: string; text: string; tag: string; go?: string; months: number }
interface Reply { ok: boolean; why: string; note: string }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const read = (name: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${name}`, import.meta.url), 'utf8') as string;
const text = (): string => (TC().save() as { text: string }).text;
const game = (): Game => loadGame(text())!;
const act = (a: string): Reply => TC().act(a) as Reply;
const press = (id: string): Reply => TC().techStart(id) as Reply;
const nodes = (): Node[] => (TC().tech() as { nodes: Node[] }).nodes;
const card = (id: string): Node => nodes().find((n) => n.id === id)!;
const idle = (): string | undefined => (TC().view() as { todo: { t: string }[] }).todo.find((r) => /TEAMS? (IS|ARE) IDLE$/.test(r.t))?.t;
const news = (): string[] => { const g = game(); return g.headlines.filter((h) => h.turn === g.turn && h.nat === g.human && h.text.startsWith('Research complete: ')).map((h) => h.text); };
const SHIP: string[] = [];
for (const m of read('Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
/** A new war as this country, with the rows of the ship list, among them the goals; `on` false: without those. */
function start(nat: string, on = true): Game {
  TC().start({ human: nat, seed: 5, view: 'grand' });
  TC().r2Ship(SHIP);
  expect(act(`labgoalsrule:${on ? 'on' : 'off'}`).ok).toBe(true);
  return game();
}
/** A locked technology of this branch (none: any but the secret service's) with the longest road that his teams could walk. */
function far(g: Game): string {
  const done = new Set(g.nations[g.human!].tech!.done);
  return nodes().filter((n) => n.go?.startsWith('WORK TOWARD IT') && techById(n.id)!.branch !== 'intel').sort((a, b) => roadTo(done, b.id).length - roadTo(done, a.id).length)[0].id;
}
const doors = globalThis as { TC_BUILD_DOOR?: unknown; TC_HOME_FRONT?: unknown };
beforeEach(() => { doors.TC_HOME_FRONT = 1; doors.TC_BUILD_DOOR = 1; });
afterEach(() => { delete doors.TC_BUILD_DOOR; delete doors.TC_HOME_FRONT; });

describe('switched off on the Options screen', () => {
  it('changes nothing on the chart, in the war or in what a press on a locked card does', () => {
    start('SWE', false);
    expect((TC().view() as { labGoals: boolean }).labGoals).toBe(false);
    const locked = nodes().find((n) => n.state === 'locked')!, before = text();
    expect([locked.can, locked.go]).toEqual([false, undefined]);
    expect(nodes().some((n) => 'go' in n || n.tag === 'YOUR GOAL')).toBe(false);
    expect(press(locked.id).ok).toBe(false);
    expect(press(locked.id).why).toMatch(/^Needs .+ first\.$/);
    expect(text()).toBe(before);
    // (on in his game since he chose it, 25 December 2026)
    expect(SHIP).toContain('labgoalsrule');
  }, 60000);

  it('forgets the goals when it is switched off, and what is being worked on goes on', () => {
    const g = start('SWE'), id = far(g);
    expect(press(id).ok).toBe(true);
    const work = game().nations.SWE.tech!.work;
    expect(work.length).toBeGreaterThan(0);
    expect(act('labgoalsrule:off').note).toMatch(/^Research goals are off/);
    const t = game();
    expect([t.nations.SWE.tech!.goals, t.flags.labgoals, t.nations.SWE.tech!.work]).toEqual([undefined, undefined, work]);
  }, 60000);
});

describe('a goal on the research chart', () => {
  it('is set by a press on a locked card: the button says the way there, a free team begins, and the card says so', () => {
    const g = start('SWE'), id = far(g), done = new Set(g.nations.SWE.tech!.done), road = roadTo(done, id), c = card(id);
    expect(road.length).toBeGreaterThan(1);
    expect(c.state).toBe('locked');
    expect([c.can, c.go]).toEqual([true, `WORK TOWARD IT  \u00B7  ${goalMonths(g, [id]).get(id)} MONTHS`]);
    // (one team: the steps one after another, so never sooner than their months together)
    expect(teamsOf(g, 'SWE')).toBe(1);
    const said = press(id);
    expect(said.ok).toBe(true);
    const first = game().nations.SWE.tech!.work[0].id;
    expect(road).toContain(first);
    expect(said.why).toBe(`Your goal is ${c.name}, in about ${goalMonths(g, [id]).get(id)} months. A team begins with ${techById(first)!.name} and goes on by itself, step by step.`);
    const now = card(id);
    expect([now.tag, now.go, now.can]).toEqual(['YOUR GOAL', 'DROP THIS GOAL', true]);
    expect(now.text).toMatch(/^Your goal, about \d+ months from now, by way of /);
    expect(nodes().filter((n) => n.tag === 'ON THE WAY').map((n) => n.id).sort()).toEqual(road.slice(0, -1).sort());
    expect(card(first).stop).toBe(true);
    // The staff's room names it among the things that go on by themselves.
    const staff = TC().page('staff') as { sections: { heading: string; rows: { title: string; lines: string[] }[] }[] };
    const line = staff.sections[0].rows.find((r) => r.title.startsWith('Your research teams work toward'))!;
    expect(line.title).toBe(`Your research teams work toward ${c.name}`);
    expect(line.lines[0]).toMatch(/months from now\. Each free team takes the next step by itself\.$/);
    // A second press drops it, and the team goes on with its step.
    expect(press(id)).toMatchObject({ ok: true, why: `${c.name} is no goal any more. What your teams are at work on goes on.` });
    const g2 = game();
    expect([g2.nations.SWE.tech!.goals, g2.nations.SWE.tech!.work.map((w) => w.id)]).toEqual([undefined, [first]]);
  }, 60000);

  it('is walked step by step with no press of his: no idle team, the news says what comes next, and it is reached when it was said', () => {
    start('SWE');
    // (the secret service's own team is given a goal of its own branch, so that no team at all is left over)
    const g0 = game(), done = new Set(g0.nations.SWE.tech!.done);
    expect(spyTeamsOf(g0, 'SWE')).toBe(1);
    const spy = nodes().filter((n) => n.go && techById(n.id)!.branch === 'intel').sort((a, b) => roadTo(done, b.id).length - roadTo(done, a.id).length)[0].id;
    const id = nodes().filter((n) => n.go?.startsWith('WORK TOWARD IT') && techById(n.id)!.branch !== 'intel' && roadTo(done, n.id).every((x) => techById(x)!.branch !== 'intel') && roadTo(done, n.id).length === 3)[0].id;
    expect(press(id).ok).toBe(true);
    expect(press(spy).ok).toBe(true);
    const due = goalMonths(game(), [id, spy]).get(id)!, name = techById(id)!.name;
    const told: string[] = [];
    let at = 0;
    for (let k = 1; k <= due && !at; k++) {
      TC().endMonth();
      told.push(...news());
      if (game().nations.SWE.tech!.done.includes(id)) at = k;
      else expect(idle(), `month ${k}`).toBeUndefined();
    }
    // (schools and ministers quicken a team, so it may come sooner than the chart's plain months)
    expect(at).toBeGreaterThan(0);
    expect(at).toBeLessThanOrEqual(due);
    const mine = told.filter((t) => / on the way to /.test(t) || t.includes(name));
    expect(mine.some((t) => t.endsWith(`, on the way to ${name}.`) || t.endsWith(`The team goes on with ${name}.`))).toBe(true);
    expect(told.find((t) => t.startsWith(`Research complete: ${name}. `))).toMatch(/ It was a goal of yours\. A research team is free for new work\.$/);
    expect(told.filter((t) => t.endsWith('A research team is free for new work.'))).toHaveLength(1);
    expect(labGoals({ ...game() })).not.toContain(id);
    expect(idle()).toBe('A RESEARCH TEAM IS IDLE');
  }, 240000);

  it('takes one more thing while every team is busy: it is next, and the first team that is free takes it up', () => {
    start('SWE');
    const [a, b] = nodes().filter((n) => n.state === 'ready' && n.can && techById(n.id)!.branch !== 'intel').map((n) => n.id);
    expect(press(a)).toMatchObject({ ok: true, why: '' });
    const c = card(b);
    expect(c.go).toMatch(/^DO IT NEXT {2}\u00B7 {2}\d+ MONTHS$/);
    expect(c.why).toBe('');
    expect(press(b).why).toMatch(new RegExp(`^${c.name.replace(/[()]/g, '\\$&')} is next, in about \\d+ months: the first team that is free takes it up\\.$`));
    for (let k = 0; k < 12 && !game().nations.SWE.tech!.work.some((w) => w.id === b); k++) TC().endMonth();
    expect(game().nations.SWE.tech!.work.map((w) => w.id)).toContain(b);
  }, 240000);

  it('holds three at the most, and says so on the cards of the others', () => {
    start('SWE');
    const open = (): Node[] => nodes().filter((n) => n.go?.startsWith('WORK TOWARD IT'));
    for (let k = 0; k < 3; k++) expect(press(open()[0].id).ok).toBe(true);
    expect(labGoalsNow()).toHaveLength(3);
    expect(open()).toEqual([]);
    const others = nodes().filter((n) => n.state === 'locked' && n.tag !== 'YOUR GOAL');
    // (rockets and the like are for the great powers to develop, and their cards say that)
    expect([...new Set(others.map((n) => n.why.split(' ').slice(0, 4).join(' ')))].sort()).toEqual(['Only the great powers', 'Your teams have three']);
    for (const n of others) expect(n.can).toBe(false);
    expect(press(others.find((n) => n.why === 'Your teams have three goals already. Drop one first, on its card.')!.id).ok).toBe(false);
  }, 60000);

  it('goes with the step he takes the team off, and is offered for nothing that only a great power can develop', () => {
    const g = start('SWE'), id = far(g);
    press(id);
    const step = game().nations.SWE.tech!.work[0].id;
    expect((TC().techStop(step) as { ok: boolean }).ok).toBe(true);
    expect([labGoalsNow(), game().nations.SWE.tech!.work]).toEqual([[], []]);
    TC().endMonth();
    expect(game().nations.SWE.tech!.work).toEqual([]);
    const now = game();
    for (const n of nodes()) if (n.go) for (const x of roadTo(new Set(now.nations.SWE.tech!.done), n.id)) expect(whyNotResearch(now, 'SWE', x) ?? '').not.toMatch(/^Only the great powers|designs once/);
  }, 60000);

  it('is not lost in a saved war, and leaves the other teams of a great power to him', () => {
    const g = start('GER'), id = far(g);
    press(id);
    TC().load(text());
    expect(labGoalsNow()).toEqual([id]);
    expect(teamsOf(g, 'GER')).toBeGreaterThan(1);
    // Every team he has could be on the road, but never on anything that is not on it.
    const road = roadTo(new Set(g.nations.GER.tech!.done), id);
    for (const w of game().nations.GER.tech!.work) expect(road).toContain(w.id);
  }, 60000);
});

describe('a goal beside MAKE IT HAPPEN (wish.ts)', () => {
  it('a unit he asks for takes the team off a step of the road; it goes back to that step first, and the goal is reached', () => {
    TC().start({ human: 'ROM', view: 'grand', seed: 1 });
    TC().r2Ship(SHIP);
    const id = nodes().find((n) => n.name === 'Assembly lines')!.id, road = roadTo(new Set(game().nations.ROM.tech!.done), id);
    expect(road).toHaveLength(2);
    expect(press(id).ok).toBe(true);
    const work = (): string[] => game().nations.ROM.tech!.work.map((w) => w.id), aside = (): string[] => (game().nations.ROM.tech!.aside ?? []).map((w) => w.id);
    expect(work()).toEqual([road[0]]);
    const unit = (TC().raiseBoard(-1) as { units: { key: string; wish?: { act: string; under: string } }[] }).units.find((u) => u.key.split('@')[0] === 'corps:arm')!;
    expect(unit.wish!.under).toMatch(/A research team leaves Machine tools until /);
    expect(act(unit.wish!.act).ok).toBe(true);
    expect([work(), aside(), labGoalsNow()]).toEqual([['tanks'], [road[0]], [id]]);
    // Its card says whose work it waits for, offers no second goal, and the goal still counts the months it has to wait.
    expect(card(road[0])).toMatchObject({ tag: 'ON THE WAY', can: false });
    expect(card(road[0]).go).toBeUndefined();
    expect(card(road[0]).why).toMatch(/^Its team was needed for a unit you asked for\./);
    expect(press(road[0]).ok).toBe(false);
    const t = game().nations.ROM.tech!, due = goalMonths(game(), [id]).get(id)!;
    expect(due).toBeGreaterThan(t.work[0].left + t.aside![0].left);
    const seen: string[] = [];
    for (let k = 0; k < due && !game().nations.ROM.tech!.done.includes(id); k++) {
      TC().endMonth();
      const w = work()[0] ?? '';
      if (seen.at(-1) !== w) seen.push(w);
    }
    expect(game().nations.ROM.tech!.done).toContain(id);
    expect(seen.slice(0, 3)).toEqual(['tanks', road[0], id]);
  }, 240000);
});

function labGoalsNow(): string[] { return game().nations[game().human!].tech!.goals ?? []; }

describe('the 3D game', () => {
  it('reads the words of the button, tells what was done, and has the switch on its Options screen', () => {
    const at = 'Source/TheaterCommand/Campaign/';
    expect(read(`${at}CampaignSession.cpp`)).toContain('Entry->TryGetStringField(TEXT("go"), Node.Go);');
    expect(read(`${at}CampaignSession.cpp`)).toContain('Object->TryGetBoolField(TEXT("labGoals"), Out.bLabGoals);');
    expect(read(`${at}CampaignHUD.cpp`)).toContain('bStop ? FString(TEXT("STOP")) : !Node.Go.IsEmpty() ? Node.Go : FString::Printf(TEXT("RESEARCH');
    const p = read(`${at}CampaignPlayerController.cpp`);
    expect(p).toContain('Add(TEXT("labgoalsrule"), TEXT("Goals for your research teams"),');
    expect(p).toContain('|| Id == TEXT("labgoalsrule") ||');
    expect(p).toContain('Id == TEXT("labgoalsrule") ? Now.bLabGoals :');
    expect(read(`${at}CampaignOptionShelves.h`)).toContain('{ TEXT("labgoalsrule"), TEXT("war") }');
  });
});
