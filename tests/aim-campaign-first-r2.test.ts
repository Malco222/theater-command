// Release 2: THE PLACE HIS CAMPAIGN ASKS FOR COMES FIRST (the newcomer's night playtest of 26 December 2026). "Take
// Khartoum" stood as Italy's next aim with Cairo beside its front and ten months left for the campaign that asks for it;
// Germany read "Take Nice" beside Warsaw, America "Take Oslo" a march from Paris, and Japan "The bulge at Hanchung" with
// four months left for Batavia.
//
// What is pinned here: a place of the short or long campaign in enemy hands comes before what the map offers where his
// army beside it has fair odds, or in the campaign's last months where a road or a crossing leads there; not the same
// one twice running; its clock ends with the campaign; "Take Warsaw", "Take back Canton", and the plain name only while
// its holder is at peace with him; and with the switch in the data off everything is as it was.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { beforeAll, describe, expect, it } from 'vitest';
import { AIMS, aimView, layAim } from '../src/campaign/aims';
import { atWar, ensureSupply, setWar } from '../src/campaign/game';
import { goalChecks, goalEndsIn, goalOf } from '../src/campaign/goals';
import { directiveOdds } from '../src/campaign/government';
import { loadGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const SHIP: string[] = [];
const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

let text = '';
beforeAll(() => {
  const door = TC().starts() as { level: string; depth: string };
  TC().start({ human: 'GER', view: 'grand', seed: 7, world: true, quick: true, level: door.level, depth: door.depth, ship: SHIP });
  TC().r2Ship(SHIP);
  text = (TC().save() as { text: string }).text;
}, 120000);

/** The province Warsaw stands on, as the campaign names it. */
const warsaw = (g: Game): number => goalChecks(g, 'GER', goalOf(g, 'GER', 'short')!).find((c) => c.place !== undefined && /Warsaw/.test(c.label))!.place!;

/** Germany in its first month, the aim after one of row `last` for `at`, with the campaign's place first or not. */
function next(last: string, first: boolean, change: (g: Game) => void = () => {}, again = false): { g: Game; a: ReturnType<typeof aimView> } {
  const g = loadGame(text)! as Game;
  ensureSupply(g);
  change(g);
  g.flags['aim:row'] = AIMS.ladder.find((r) => r.id === last)!.n;
  for (const k of ['aim:open', 'aim:at', 'aim:need', 'aim:peace']) delete g.flags[k];
  if (again) g.flags['aim:at'] = warsaw(g);
  g.flags['aim:end'] = 2;
  const was = AIMS.goal.first;
  AIMS.goal.first = first;
  try { layAim(g, 'GER'); } finally { AIMS.goal.first = was; }
  return { g, a: aimView(g, 'GER') };
}
/** An army of his at Warsaw's gate, and hardly anybody in the town. */
const atTheGate = (g: Game): void => {
  const w = g.regions[warsaw(g)], j = g.regions[w.nb.find((x) => !g.regions[x].cap)!];
  for (const c of [...j.units, ...w.units.slice(1)]) if (c.nat === 'POL') c.dead = true;
  j.units = j.units.filter((c) => !c.dead); w.units = w.units.filter((c) => !c.dead);
  j.ctrl = 'GER';
  for (const c of g.corps.filter((x) => x.nat === 'GER' && !x.dead && x.kind !== 'fort').slice(0, 14)) {
    g.regions[c.reg].units = g.regions[c.reg].units.filter((x) => x !== c);
    c.reg = j.id; c.supplied = true; j.units.push(c);
  }
};

describe('the place his campaign asks for, in reach of his army', () => {
  it('comes before the ground beside it, by the campaign\'s name, and is his aim to take', () => {
    const off = next('road', false, atTheGate), on = next('road', true, atTheGate);
    expect(directiveOdds(on.g, 'GER', warsaw(on.g))).toBeGreaterThanOrEqual(AIMS.take.odds);
    expect(off.a.id).not.toBe('goal');
    expect(on.a).toMatchObject({ id: 'goal', title: 'Take Warsaw', place: warsaw(on.g) });
    expect(on.a.text).toMatch(/^Warsaw, which your short campaign asks for, is in your hands, or an ally's, by the end of [^,]*\.$/);
  });
  it('is not named twice running, nor while the army is not there and the campaign has years', () => {
    const again = next('goal', true, atTheGate, true);
    expect(again.a.place).not.toBe(warsaw(again.g));
    // (Warsaw is his, and Paris lies behind a strong line.)
    const held = (g: Game): void => { const w = g.regions[warsaw(g)]; for (const c of w.units) c.dead = true; w.units = []; w.ctrl = 'GER'; };
    expect(next('theatre', true, held).a.title).toBe(next('theatre', false, held).a.title);
  });
});

describe('the campaign\'s last months', () => {
  it('name the place while a road leads there, and the aim ends with the campaign', () => {
    const late = (g: Game): void => { g.turn = goalEndsIn(g, 'GER', goalOf(g, 'GER', 'short')!) - 4; };
    const { g, a } = next('theatre', true, late);
    expect(a.id).toBe('goal');
    expect(['Take Warsaw', 'Take Paris']).toContain(a.title);
    expect(g.flags['aim:by']).toBe(g.turn + 4);
    expect(next('theatre', false, late).a.id).not.toBe('goal');
    // Its last month but one is too late to be told of it.
    expect(next('theatre', true, (x) => { late(x); x.turn += 4; }).a.id).not.toBe('goal');
  });
});

// (The late wars of 26 December 2026: Moscow taken, six months left to beat a Soviet Union with an eighth of its will to fight
// left, and "March on Baghdad" and "Clear Iran" for aims.)
describe('the enemy his campaign asks him to beat, in its last months', () => {
  /** Poland is his up to the Soviet border and half his army stands there; France is at war with him too. `t`: the month. */
  const east = (t: number, war = true) => (g: Game): void => {
    g.turn = t;
    if (war && !atWar(g, 'GER', 'SOV')) setWar(g, 'GER', 'SOV');
    for (const c of g.corps) if (c.nat === 'POL') c.dead = true;
    for (const r of g.regions) { r.units = r.units.filter((c) => !c.dead); if (r.ctrl === 'POL') r.ctrl = 'GER'; }
    const border = g.regions.filter((r) => r.ctrl === 'GER' && r.nb.some((j) => g.regions[j].ctrl === 'SOV'));
    g.corps.filter((x) => x.nat === 'GER' && !x.dead && x.kind !== 'fort').slice(0, 24).forEach((c, i) => {
      const to = border[i % border.length];
      g.regions[c.reg].units = g.regions[c.reg].units.filter((x) => x !== c);
      c.reg = to.id; c.supplied = true; to.units.push(c);
    });
    const paris = g.regions[goalChecks(g, 'GER', goalOf(g, 'GER', 'long')!).find((c) => /Paris/.test(c.label))!.place!];
    for (const c of paris.units) if (c.nat !== 'GER') c.dead = true;
    paris.units = paris.units.filter((c) => !c.dead); paris.ctrl = 'GER';
    g.corps.filter((x) => x.nat === 'GER' && !x.dead && x.kind !== 'fort').slice(24, 44).forEach((c) => {
      g.regions[c.reg].units = g.regions[c.reg].units.filter((x) => x !== c);
      c.reg = paris.id; c.supplied = true; paris.units.push(c);
    });
  };
  /** The aims of a few months one after another, each won: who holds what they name. */
  const run = (t: number, first: boolean, war = true): string[] => {
    const g = loadGame(text)! as Game;
    ensureSupply(g); east(t, war)(g); g.flags['goal:short'] = 1;
    const was = AIMS.goal.first, out: string[] = [];
    AIMS.goal.first = first;
    try {
      for (let i = 0; i < 4; i++) { delete g.flags['aim:open']; if (i) g.flags['aim:end'] = 1; layAim(g, 'GER'); const a = aimView(g, 'GER'); out.push(`${a.title} (${a.place >= 0 ? g.regions[a.place].ctrl : ''})`); }
    } finally { AIMS.goal.first = was; }
    return out;
  };

  it('has the next aims on its front, and not before those months, at peace with it, or in the last month of all', () => {
    const g0 = loadGame(text)! as Game, D = goalEndsIn(g0, 'GER', goalOf(g0, 'GER', 'long')!);
    const theirs = (l: string[], who: string): number => l.filter((x) => x.endsWith(`(${who})`)).length;
    const on = run(D - 5, true);
    expect(theirs(on, 'SOV')).toBe(4);
    // (It was one there and one at Rouen, in turns, and so it is while the campaign has years, and once its clock has run out.)
    for (const other of [run(D - 5, false), run(D - 30, true), run(D, true)]) expect([theirs(other, 'SOV'), theirs(other, 'FRA')]).toEqual([2, 2]);
    expect(theirs(run(D - 5, true, false), 'SOV')).toBe(0);
  });
});
