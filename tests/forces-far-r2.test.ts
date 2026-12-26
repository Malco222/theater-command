// A whole force at one press (forces-r2.test.ts) on the whole-world map, where two wars in Asia broke its promise.
// China arms its new corps from a store of rifles: four at once were each promised the same rifles, and the last came
// seven turns late. Japan pays 500 a month for replacements in China, which was left out of every promise it was made.
import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
vi.hoisted(() => { (globalThis as { TC_FAR?: unknown }).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Card { plan: string; act: string; turns: number; ready: string; rows: { part: string; n: number }[] }
interface Board { forces?: Card[]; underWay?: { ready: string; turns: number; n: number; here: number; rows: { name: string; step: string }[] }[] }
const board = (): Board => TC().raiseBoard(-1) as Board;
const force = (plan: string): Card => board().forces!.find((f) => f.plan === plan)!;
const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
const SHIP: string[] = [];
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true' && !['wishrule', 'forcesrule'].includes(m[2])) SHIP.push(m[2]);
function start(nat: string): void {
  const door = TC().starts() as { level: string; depth: string }, ship = [...SHIP, 'wishrule', 'forcesrule'];
  TC().start({ human: nat, view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, history: 3, ship });
  TC().r2Ship(ship);
}
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; });

/** He presses the button; the months until the whole of it is there, and every day it was promised for on the way. */
function build(plan: string, most: number): { asked: Card; came: number; said: string[] } {
  const asked = force(plan), said: string[] = [];
  expect((TC().act(asked.act) as { ok: boolean }).ok).toBe(true);
  let m = 0;
  while (m < most && board().underWay!.length) { said.push(board().underWay![0].ready); TC().endMonth(); m++; }
  return { asked, came: board().underWay!.length ? -1 : m, said };
}

describe('a whole force, in the wars of Asia', () => {
  it.each(['break', 'hold'])('comes to Japan on the day promised, replacements for China paid (%s)', (plan) => {
    start('JAP');
    const { asked, came } = build(plan, 9);
    expect(came).toBe(asked.turns);
  }, 90_000);

  it('counts China\'s rifles once for all of it, and keeps one day from the press on', () => {
    start('CHN');
    const { asked, said } = build('hold', 6);
    expect(asked.rows.find((r) => r.part === 'men')).toMatchObject({ n: 2 });
    expect(asked.turns).toBeGreaterThan(8);
    expect([...new Set(said)]).toEqual([asked.ready]);
  }, 90_000);
});

describe('a port that falls with the yard half built', () => {
  it('is no step of the force any more; the next port takes its place, and the news says so', () => {
    start('CHN');
    expect((TC().act(force('sea').act) as { ok: boolean }).ok).toBe(true);
    const war = (): Game => loadGame((TC().save() as { text: string }).text)! as Game;
    const yard = war().nations.CHN.queue.find((b) => b.item === 'yard')!, town = /at (.+)$/.exec(yard.name)![1];
    const steps = (): string => JSON.stringify(board().underWay![0].rows);
    expect(steps()).toContain(`Shipyard at ${town}`);
    // (As the war of 26 December 2026 had it: Japan stands in Foochow, and the garrison is gone.)
    const s = war(), r = s.regions[yard.region];
    s.corps = s.corps.filter((c) => c.reg !== r.id);
    r.units = []; r.ctrl = 'JAP';
    TC().load(saveGame(s)); TC().r2Ship([...SHIP, 'wishrule', 'forcesrule']);
    TC().endMonth();
    expect(steps()).not.toContain(town);
    expect(steps()).toMatch(/Shipyard at |Being built in /);
    const news = war().headlines.map((h) => h.text).filter((t) => t.includes('shipyard goes up'));
    expect(news.pop()).toMatch(new RegExp(`^Toward .*: ${town} has fallen, with the one that was going up there, so the shipyard goes up in \\S+, ready `));
  }, 90_000);
});

describe('a great power with no man left in its reserve', () => {
  // (Japan, April 1943: 38,000 in the treasury, armies 65 divisions short that draw every man who comes of age. Every land
  // unit's card read "15,000 men, you have 0" and nothing more, and the forces were offered for April 1950.)
  interface Late extends Card { say: string; n: number; can: boolean; call: { label: string; terms: string; act: string } | null }
  interface Unit { key: string; needs: { k: string; ok: boolean; fix: string; terms: string; act: string; can: boolean }[]; wish?: { turns: number } }
  const late = (plan: string): Late => force(plan) as Late;
  const open = (): void => {
    TC().load(gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/pacific_run/saves/jap-1943-04-oil-is-short.json.gz', import.meta.url))).toString());
    TC().r2Ship([...SHIP, 'wishrule', 'forcesrule']);
  };
  const counts = (plan: string): Record<string, number> => Object.fromEntries(late(plan).rows.filter((r) => r.n > 0).map((r) => [r.part, r.n]));

  it('is offered what takes no men, and told why', () => {
    open();
    expect(late('break')).toMatchObject({ say: 'No men are left for new divisions, so bombers do the work.', can: true, turns: 2, ready: 'June 1943' });
    expect(counts('break')).toEqual({ bmr: 2 });
    for (const plan of ['hold', 'shore']) expect(late(plan), plan).toMatchObject({ say: 'No men are left for new divisions.', n: 0, can: false, ready: '' });
    // (The sky and the sea take none: they stand as they did.)
    expect(late('sky').turns).toBeLessThan(4);
    expect(late('sea').rows.filter((r) => r.n > 0).length).toBe(3);
    // (What he adds himself is his to add, with its true month.)
    expect((TC().act('force:set:break:tanks:1') as { ok: boolean }).ok).toBe(true);
    expect(counts('break')).toEqual({ bmr: 2, tanks: 1 });
    expect(late('break').turns).toBeGreaterThan(24);
  }, 60_000);

  it('can call the next class up early from the card of a unit and from that of a force, which then has its infantry', () => {
    open();
    const inf = (): Unit => (board() as { units?: Unit[] }).units!.find((u) => u.key.startsWith('corps:inf'))!, men = inf().needs.find((x) => x.k === 'men')!;
    expect(men).toMatchObject({ ok: false, fix: 'Call up 74,900 men early', terms: 'no more men for 6 turns', act: 'men:early', can: true });
    expect(late('hold').call).toMatchObject({ label: men.fix, terms: 'men for four new divisions \u00B7 no more men for 6 turns', act: 'men:early' });
    // (It cannot be undone, so it is asked twice.)
    expect((TC().act('men:early') as { ok: boolean }).ok).toBe(false);
    expect((TC().act('men:early') as { ok: boolean }).ok).toBe(true);
    expect(inf().needs.find((x) => x.k === 'men')!.ok).toBe(true);
    expect(late('break')).toMatchObject({ say: 'Few men are left for new divisions, so bombers help.', call: null });
    expect(counts('break')).toEqual({ men: 1, bmr: 2 });
    expect(counts('hold').men).toBe(1);
    const { asked, came } = build('break', 6);
    expect(came).toBe(asked.turns);
  }, 90_000);
});
