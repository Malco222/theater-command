// Small corps made into bigger ones on MOVE THE ARMY (src/campaign/smallcorps.ts, Rules/moves-join.ts; the small countries'
// playtest of 25 December 2026, find 11). A province holds five corps of any size, and a small country raises corps of one
// division: Turkey's front at Suez was five corps with six divisions, with nine more behind it and no place for them.
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { divisionsOf } from '../src/campaign/armies';
import { appoint, generalOf, newGeneral } from '../src/campaign/commanders';
import { addCorps, assess, atWar, computeSupply, men, removeCorps } from '../src/campaign/game';
import { farGround, orderMarch } from '../src/campaign/marches';
import { reservesOf } from '../src/campaign/reserves';
import { loadGame, saveGame } from '../src/campaign/save';
import { joinsAmong, planJoins } from '../src/campaign/smallcorps';
import type { Corps, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Button { label: string; act: string; ok: boolean; tip: string }
interface Page { headline: string; top: Button[]; sections: { heading: string; text: string; rows: { title: string; lines: string[]; buttons: Button[] }[] }[] }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const read = (name: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${name}`, import.meta.url), 'utf8') as string;
const game = (): Game => loadGame((TC().save() as { text: string }).text)!;
const page = (): Page => TC().page('moves') as Page;
const act = (what: string): { ok: boolean; note: string } => { const d = TC().act(what, -1) as { ok: boolean; note: string }; return { ok: d.ok, note: d.note }; };
const SHIP: string[] = [];
for (const m of read('Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const doors = globalThis as { TC_BUILD_DOOR?: unknown; TC_HOME_FRONT?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { doors.TC_HOME_FRONT = 1; doors.TC_BUILD_DOOR = 1; doors.TC_HOLD_ORDER = 1; });
afterEach(() => { delete doors.TC_BUILD_DOOR; delete doors.TC_HOME_FRONT; delete doors.TC_HOLD_ORDER; });

const FRONT = 'El Alamein', REAR = 'Cairo';
const mine = (g: Game, at: string): Corps[] => g.byName[at].units.filter((c) => !c.dead && c.nat === 'UK');
const row = (p: Page) => p.sections.find((x) => x.heading === 'JOIN SMALL CORPS INTO BIGGER ONES');
/** Britain, November 1940, its one front full: `front` corps of one division each stand at El Alamein, and `rear` at Cairo with nowhere to go. */
function open(front: number, rear: number, change: (g: Game) => void = () => {}): Game {
  TC().load(read('Tools/map_feel/feel3-uk-nov1940.save.json'));
  TC().r2Ship(SHIP);
  const g = game();
  // (Nobody else of his in Africa, whom the road would bring to the same front.)
  for (const c of [...g.corps]) if (c.nat === 'UK' && farGround(g, c).has(g.byName[FRONT].id) || c.nat === 'UK' && g.regions[c.reg].name === FRONT) removeCorps(g, c);
  for (const [at, n] of [[FRONT, front], [REAR, rear]] as const) for (let i = 0; i < n; i++) addCorps(g, 'UK', `${at} ${i + 1}`, 'inf', 1, g.byName[at].id, {});
  change(g); computeSupply(g);
  TC().load(saveGame(g)); TC().r2Ship(SHIP);
  return game();
}

describe('a front full of small corps', () => {
  it('is offered as a press, says what it opens, and loses no man and no division', () => {
    const g = open(5, 3), p = page(), sec = row(p)!;
    expect(sec.rows.map((r) => r.title)).toEqual([`${FRONT}  \u00B7  5 corps into 2`, `${REAR}  \u00B7  3 corps into 1`]);
    expect(sec.rows[0].lines[0]).toBe('5 corps of yours hold it, with only 5 divisions between them. Joined they are 2, and 3 more corps have room beside them.');
    expect(sec.rows[1].lines[0]).toBe('3 corps wait here with 3 divisions between them. Joined they are one, and need 2 places less at the front.');
    expect(sec.rows[0].buttons.map((b) => [b.label, b.act])).toEqual([['MAKE 5 INTO 2', `moves:join:${g.byName[FRONT].id}`], ['GO THERE', `goto:region:${g.byName[FRONT].id}`]]);
    const head = p.top.find((b) => b.act === 'moves:join')!;
    expect([head.label, head.ok]).toEqual(['JOIN SMALL CORPS AT 2 PLACES', true]);
    expect(head.tip).toContain('opens 3 places at the front');

    const all = (x: Game): { men: number; divs: string[] } => { const cs = [...mine(x, FRONT), ...mine(x, REAR)]; return { men: cs.reduce((n, c) => n + men(c), 0), divs: cs.flatMap((c) => divisionsOf(x, c).map((d) => d.name)).sort() }; };
    const was = all(g), did = act('moves:join'), now = game();
    expect(did).toEqual({ ok: true, note: `8 corps at ${FRONT} and ${REAR} are now 3, with every division still there. 3 places are open at the front for the corps that wait.` });
    expect([mine(now, FRONT).map((c) => c.divs), mine(now, REAR).map((c) => c.divs)]).toEqual([[3, 2], [3]]);
    expect(all(now).divs).toEqual(was.divs);
    expect(Math.abs(all(now).men - was.men)).toBeLessThan(10);
    expect(now.headlines.some((h) => h.text === `At ${FRONT} 5 corps are now 2, with the same 5 divisions.`)).toBe(true);
    // Those that waited have their place now, and the press has nothing left to do.
    expect(row(page())).toBeUndefined();
    expect(act('moves:join')).toEqual({ ok: false, note: 'No small corps can be joined there now.' });
    expect(act('moves:send').ok).toBe(true);
    expect(mine(game(), FRONT).map((c) => c.divs).sort()).toEqual([2, 3, 3]);
  });

  it('fights no better and no worse for being joined: only the places it opens are won', () => {
    const chances = (x: Game): number[] => {
      const at = x.byName[FRONT], foes = at.nb.map((j) => x.regions[j]).filter((r) => atWar(x, 'UK', r.ctrl) && r.units.some((c) => c.kind !== 'fort'));
      expect(foes.length).toBeGreaterThan(0);
      return foes.flatMap((r) => [assess(x, r.units.filter((c) => c.kind !== 'fort'), at).odds, assess(x, mine(x, FRONT), r).odds]);
    };
    const was = chances(open(5, 3));
    act('moves:join');
    chances(game()).forEach((c, i) => expect(Math.abs(c / was[i] - 1)).toBeLessThan(0.03));
  });

  it('can be joined at one place alone', () => {
    const g = open(5, 3);
    expect(act(`moves:join:${g.byName[FRONT].id}`).ok).toBe(true);
    expect([mine(game(), FRONT).length, mine(game(), REAR).length]).toEqual([2, 3]);
  });

  it('is left alone while the front has a place for everybody who waits', () => {
    open(3, 2);
    expect(row(page())).toBeUndefined();
    expect(act('moves:join').ok).toBe(false);
  });
});

describe('who is joined with whom', () => {
  const of = (g: Game): string[][] => joinsAmong(g, mine(g, FRONT)).map((j) => j.map((c) => c.name));
  const at = (g: Game, i: number): Corps => g.corps.find((c) => c.name === `${FRONT} ${i}`)!;

  it('only corps of one arm, and never more divisions than that arm is raised with', () => {
    const g = open(5, 3, (x) => { at(x, 1).kind = 'mot'; at(x, 2).divs = 3; });
    expect(of(g)).toEqual([[`${FRONT} 3`, `${FRONT} 4`, `${FRONT} 5`]]);
  });

  it('no garrison small by design, no volunteers, no half of a broken-up corps, and nobody on the march', () => {
    const g = open(5, 3, (x) => {
      at(x, 1).full = 0.25; at(x, 1).str = 0.25; at(x, 2).part = 1; at(x, 3).elite = 'guards';
      const c = at(x, 4), far = [...farGround(x, c)].sort((a, b) => b[1].cost - a[1].cost)[0][0];
      c.ap = 0;
      expect(orderMarch(x, c, far)).toMatchObject({ kept: true, moved: 0 });
    });
    expect(of(g)).toEqual([]);
  });

  it('a corps with a name of its own takes others in and is never the one that ends; the better general commands', () => {
    const g = open(5, 3, (x) => {
      at(x, 4).nick = 'The Desert Foxes';
      appoint(x, newGeneral(x, 'UK', 'A plain man', { level: 1 }), at(x, 4));
      appoint(x, newGeneral(x, 'UK', 'An old fox', { level: 4 }), at(x, 1));
    });
    const joins = joinsAmong(g, mine(g, FRONT));
    expect(joins[0][0].nick).toBe('The Desert Foxes');
    const best = Math.max(...joins[0].map((c) => generalOf(g, c)?.level ?? 0));
    act('moves:join');
    const kept = game().corps.find((c) => c.nick === 'The Desert Foxes')!;
    expect(kept.divs).toBe(3);
    expect(generalOf(game(), kept)?.level).toBe(best);
  });

  it('nobody for a country the computer leads: the reading is the player\'s own', () => {
    const g = open(5, 3);
    g.human = null;
    expect(planJoins(g, reservesOf(g))).toEqual([]);
  });
});
