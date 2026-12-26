// Trouble away from home (release 2; the campaign playtest of 24 December 2026, find 7; src/campaign/troubleabroad.ts).
//
// Britain, April 1940: three corps thrown out of Brussels and Flanders stood at Calais at 55% of their strength, and the
// chief's list said "2 TOWNS DAMAGED, 47 TOWNS CAN BUILD". Cairo, a town its campaign asks for, had Italians two marches
// off and no word: the alarms stop at the frontier. Two rows now say it, by what his own side sees.
import { describe, expect, it } from 'vitest';
import { goalThreats } from '../src/campaign/troubleabroad';
import { addCorps, allied, atWar, createGame, setWar } from '../src/campaign/game';
import { quietRowClass, quietRowMark, quietRowSigns } from '../src/campaign/quiet';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Todo { k: string; t: string; tip: string; tone?: number }
const TC = (globalThis as Record<string, unknown>).TC as {
  load(text: string): unknown; view(): { todo: Todo[]; alarms: unknown[] };
  attack(ids: number[], to: number): unknown;
};
const at = (g: Game, name: string): Region => g.byName[name];
/** Nobody stands in a province any more (the dead are taken off the list too: a save would bring them back). */
const clear = (g: Game, r: Region): void => { const gone = new Set([...r.units, ...(r.garr ?? [])]); for (const c of gone) c.dead = true; g.corps = g.corps.filter((c) => !gone.has(c)); r.units = []; r.garr = []; };
function put(g: Game, nat: string, name: string, divs: number, where: Region): Corps {
  const c = addCorps(g, nat, name, 'inf', divs, g.nations[nat].capital, {}), from = g.regions[c.reg];
  from.units.splice(from.units.indexOf(c), 1);
  c.reg = where.id; where.units.push(c); g.supplyDirty = true;
  return c;
}
/** Britain's own month, at war with Germany and Italy. */
function britain(): Game {
  const g = startOpen(createGame(7, 'UK'));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  for (const e of ['GER', 'ITA']) if (!atWar(g, 'UK', e)) setWar(g, 'UK', e);
  return g;
}
const list = (g: Game): Todo[] => { TC.load(saveGame(g)); return TC.view().todo; };
const row = (rows: Todo[], what: RegExp): Todo | undefined => rows.find((r) => what.test(r.t));
const BACKS = /BACKS? TO THE SEA$|NO WAY BACK$/, GOAL = /(IS|ARE) THREATENED$|IS UNDER SIEGE$/;

/** Three British corps at Calais with everything round it in German hands (a German army of `foe` divisions in each province). */
function calais(str: number, ring = true, foe = 12): Game {
  const g = britain(), r = at(g, 'Calais');
  clear(g, r);
  for (const name of ['1st Test', '2nd Test', '3rd Test']) put(g, 'UK', name, 3, r).str = str;
  for (const j of r.nb) {
    const x = g.regions[j];
    if (!ring && x !== g.regions[r.nb[0]]) continue;
    clear(g, x); x.ctrl = 'GER'; put(g, 'GER', `Test ${x.name}`, foe, x);
  }
  return g;
}

describe('an army abroad with nowhere to fall back to', () => {
  it('is one amber row that names the corps, the place, their strength and the way out; a press takes them in hand', () => {
    const g = calais(0.45), x = row(list(g), BACKS)!;
    expect(x).toMatchObject({ k: `siege:${at(g, 'Calais').id}`, t: '3 CORPS WITH BACKS TO THE SEA', tone: 1 });
    for (const s of ['1st Test', '2nd Test', '3rd Test', 'at Calais', 'at 45% of their strength', 'no friendly ground behind', 'BY SEA']) expect(x.tip).toContain(s);
    expect(TC.view().alarms).toEqual([]);
  });

  it('is not said of whole, unbeaten corps; but it is once they have lost a battle there', () => {
    const g = calais(1);
    expect(row(list(g), BACKS)).toBeUndefined();
    const ids = g.corps.filter((c) => c.nat === 'UK' && !c.dead && c.reg === at(g, 'Calais').id).map((c) => c.id);
    TC.attack(ids, at(g, 'Calais').nb[0]);
    const x = row(TC.view().todo, BACKS)!;
    expect(x).toBeDefined();
    expect(x.tone).toBe(1);
  });

  // (The Pacific playtest by hand of 25 December 2026, mend 6: Japan's landing force at Lingayen, detachments at their
  // full quarter of a division, stood "at 24 to 39% of their strength, with their backs to the sea" while it besieged Manila.)
  it('half strength is half of what a formation can hold: a detachment at its full quarter of a division is whole', () => {
    const g = calais(0.24);
    for (const c of g.corps) if (c.nat === 'UK' && c.reg === at(g, 'Calais').id) c.full = 0.25;
    expect(row(list(g), BACKS)).toBeUndefined();
    for (const c of g.corps) if (c.nat === 'UK' && c.reg === at(g, 'Calais').id) c.str = 0.1;
    const x = row(list(g), BACKS)!;
    expect(x.t).toBe('3 CORPS WITH BACKS TO THE SEA');
    expect(x.tip).toContain('at 40% of their strength');
  });

  it('is not said of an army that outweighs every enemy army it can see beside it, worn or beaten: it is the one attacking', () => {
    // (Nine British divisions at 45% weigh about four; one German division stands in each province round them.)
    const g = calais(0.45, true, 1);
    expect(at(g, 'Calais').nb.length).toBeLessThan(4);
    expect(row(list(g), BACKS)).toBeUndefined();
    const ids = g.corps.filter((c) => c.nat === 'UK' && !c.dead && c.reg === at(g, 'Calais').id).map((c) => c.id);
    TC.attack(ids, at(g, 'Calais').nb[0]);
    expect(row(TC.view().todo, BACKS)).toBeUndefined();
    // Outweighed, the same corps are cornered as before.
    expect(row(list(calais(0.45)), BACKS)).toBeDefined();
  });

  it('is not said where friendly land lies behind them, nor of an army at home', () => {
    expect(row(list(calais(0.45, false)), BACKS)).toBeUndefined();
    const g = britain();
    for (const c of g.corps) if (c.nat === 'UK' && !g.regions[c.reg].overseas && g.regions[c.reg].owner === 'UK') c.str = 0.3;
    expect(row(list(g), BACKS)).toBeUndefined();
  });
});

describe('a goal town under threat', () => {
  /** Cairo's surroundings bare of Britain's troops but one corps in the city, and an Italian army two marches off. */
  function egypt(divs: number, where: string): Game {
    const g = britain(), cairo = at(g, 'Cairo');
    clear(g, cairo);
    for (const j of cairo.nb) if (allied(g, 'UK', g.regions[j].ctrl)) clear(g, g.regions[j]);
    put(g, 'UK', '1st Test', 1, cairo);
    const to = at(g, where);
    if (to !== cairo) { clear(g, to); to.ctrl = 'ITA'; }
    put(g, 'ITA', 'Test Army', divs, to);
    return g;
  }

  it('two marches off with the road open: amber, with who, how far, the goal and the help', () => {
    const g = egypt(12, 'Mersa Matruh'), x = row(list(g), GOAL)!;
    // (25 December 2026: Alexandria, a city of Britain's own overseas within the same army's reach, shares the row,
    // after the goal's town: troubleabroad.ts cityThreats, tests/city-overseas-r2.)
    expect(x).toMatchObject({ k: `goto:${at(g, 'Cairo').id}`, t: '2 TOWNS OF YOURS ARE THREATENED', tone: 1 });
    expect(x.tip).toMatch(/^An Italian corps( of infantry)? stands at Mersa Matruh, two marches from Cairo\. Next month it can reach the town: /);
    expect(x.tip).toContain('Cairo is a town your short campaign, Alone, asks for. You have one corps in it. ');
    expect(x.tip).toMatch(/(Nearest other help: .+|No other army of yours can come by road or rail)\. The enemy threatens Alexandria too\.$/);
    expect(TC.view().alarms).toEqual([]);
  });

  // (The playtest of 25 December 2026, find 28: Germans and Italians at Sidi Barrani, nobody on the road, and Cairo was
  // besieged the month after, three dice of three, without a word.)
  it('three marches off it is told where nobody at all stands on the road between, and only there', () => {
    const g = egypt(12, 'Sidi Barrani');
    clear(g, at(g, 'Mersa Matruh'));
    const x = row(list(g), GOAL)!;
    expect(x).toMatchObject({ k: `goto:${at(g, 'Cairo').id}`, t: 'CAIRO IS THREATENED', tone: 1 });
    expect(x.tip).toMatch(/^An Italian corps( of infantry)? stands at Sidi Barrani, three marches from Cairo, and nobody of your side stands on the road between\. It could be at the town next month\. Cairo is a town /);
    // A corps on the road bars it, however small; so does an army in the town as strong as the enemy's.
    put(g, 'UK', '2nd Test', 1, at(g, 'Mersa Matruh'));
    expect(goalThreats(g, 'UK')).toEqual([]);
    clear(g, at(g, 'Mersa Matruh'));
    expect(goalThreats(g, 'UK')).toMatchObject([{ how: 'far', by: 'ITA', from: at(g, 'Sidi Barrani').id }]);
    put(g, 'UK', '3rd Test', 11, at(g, 'Cairo'));
    expect(goalThreats(g, 'UK')).toEqual([]);
  });

  it('beside the town it is told as beside it, where the enemy has a real chance of taking it', () => {
    const g = egypt(16, 'El Alamein'), rows = list(g), x = row(rows, GOAL)!; // (cut off from its supplies there)
    // (Alexandria stands beside El Alamein too. 26 December 2026, the two lines joined: a stronger enemy beside it has
    // its own row, with how strong and what help can come, so this row leaves it out: each town is said once.)
    expect(x.t).toBe('CAIRO IS THREATENED');
    expect(x.tip).toContain('stands at El Alamein, beside Cairo, and can attack it next month.');
    expect(x.tip).not.toContain('Alexandria');
    expect(rows.filter((r) => /ALEXANDRIA/.test(r.t)).map((r) => r.t)).toEqual(['A STRONGER ENEMY BESIDE ALEXANDRIA']);
    // (The playtest of 25 December 2026, its fourth round: red for sixteen months in a row, at 0 to 3 chances in a hundred.)
    const weak = egypt(1, 'El Alamein');
    expect(goalThreats(weak, 'UK')).toMatchObject([{ how: 'beside', by: 'ITA' }]);
    // (Nobody stands in Alexandria here: even one division can take that, and it has the row to itself.)
    expect(list(weak).filter((r) => GOAL.test(r.t)).map((r) => r.t)).toEqual(['ALEXANDRIA IS THREATENED']);
  });

  it('an army that does not outweigh its road, or that he cannot see, threatens nothing on his list', () => {
    const weak = egypt(1, 'Mersa Matruh');
    put(weak, 'UK', '2nd Test', 6, at(weak, 'El Alamein'));
    expect(row(list(weak), GOAL)).toBeUndefined();
    const g = egypt(12, 'Mersa Matruh');
    expect(goalThreats(g, 'UK', new Uint8Array(g.regions.length).fill(2))).toHaveLength(1);
    expect(goalThreats(g, 'UK', new Uint8Array(g.regions.length))).toEqual([]);
  });

  it('besieged under his own flag: the sieges\' own row, red, naming the goal, and no second row', () => {
    const g = egypt(12, 'Cairo'), cairo = at(g, 'Cairo');
    const own = cairo.units.find((c) => c.nat === 'UK')!;
    cairo.units.splice(cairo.units.indexOf(own), 1);
    (cairo.garr ??= []).push(own); own.town = g.turn;
    const rows = list(g), x = row(rows, /^CAIRO IS BESIEGED$/)!;
    expect(x.tone).toBe(2);
    expect(x.tip).toContain('Cairo is a town your short campaign, Alone, asks for.');
    // (No second row for Cairo. The army round it stands beside Alexandria, whose own row that is: tests/city-overseas-r2.)
    expect(rows.filter((r) => GOAL.test(r.t)).map((r) => r.t)).toEqual(['ALEXANDRIA IS THREATENED']);
  });
});

describe('the run of quiet months stops for both, the month each first stands', () => {
  it('each has a class of its own, told once', () => {
    const names = (): boolean => false;
    const backs = { k: 'siege:1', t: '3 CORPS WITH BACKS TO THE SEA', tip: '' }, one = { k: 'siege:1', t: 'A CORPS WITH ITS BACK TO THE SEA', tip: '' };
    const goal = { k: 'goto:2', t: 'CAIRO IS THREATENED', tip: '' }, siege = { k: 'goto:2', t: 'PARIS IS UNDER SIEGE', tip: '' };
    expect([backs, one, goal, siege, { k: 'goto:2', t: '2 GOAL TOWNS ARE THREATENED', tip: '' }].map((r) => quietRowClass(r).id)).toEqual(['cornered', 'cornered', 'goal-town', 'goal-town', 'goal-town']);
    expect(quietRowSigns([backs, goal], [], names).map((s) => s.key)).toEqual(['enemy', 'enemy']);
    expect(quietRowSigns([backs, goal], [quietRowMark(backs), quietRowMark(goal)], names)).toEqual([]);
    expect(quietRowSigns([backs], [quietRowMark(one)], names)[0].why).toBe('Trouble abroad: 3 corps with backs to the sea.');
    expect(quietRowSigns([siege], [quietRowMark(goal)], names)).toHaveLength(1);
  });
});
