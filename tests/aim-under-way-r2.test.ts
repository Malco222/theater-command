// Release 2: AN AIM HE IS CARRYING OUT IS NOT TAKEN BACK (the newcomer's playtest of 26 December 2026, find 1: "an aim is
// taken back just as the player carries it out", seven aims of seven). Germany's "March on Warsaw" was set aside in five
// wars of five, "the war with France comes first", while his army lay round Warsaw, and Warsaw's fall three months later
// brought no word; "The road to Paris was not taken up" with Paris under siege for two months.
//
// What is pinned here, through the doorway the 3D game uses, on a war built from the first day: with his army in the
// province the aim names, a new great front, a danger at home and the end of its months all leave it standing, and the
// month it is won the aim on the new front follows; with his army gone from there, each of them ends it as before.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { AIM_NEWS, aimView } from '../src/campaign/aims';
import { allied, atWar, setWar } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Corps, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const game = (): Game => loadGame((TC().save() as { text: string }).text)! as Game;
const aimNews = (g: Game): string[] => g.headlines.filter((h) => h.text.includes(AIM_NEWS)).map((h) => h.text);
const SHIP: string[] = [];
const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
/** The war as changed by the test, taken up again through the doorway: the aim is judged and the next one laid there. */
const through = (g: Game): Game => { TC().load(saveGame(g)); TC().r2Ship(SHIP); return game(); };
const move = (g: Game, c: Corps, to: Region): void => { const from = g.regions[c.reg]; from.units = from.units.filter((x) => x !== c); c.reg = to.id; to.units.push(c); };
function hand(g: Game, nat: string, r: Region): void {
  for (const c of g.corps) if (c.reg === r.id && !allied(g, c.nat, nat)) c.dead = true;
  r.units = r.units.filter((c) => !c.dead);
  if (r.garr) r.garr = r.garr.filter((c) => !c.dead);
  r.ctrl = nat;
}
const ME = 'GER';
const field = (g: Game): Corps[] => g.corps.filter((c) => !c.dead && c.nat === ME && c.kind !== 'fort');
const warsaw = (g: Game): Region => g.regions.find((r) => r.name === 'Warsaw')!;
/** September 1939 with Katowice taken, so that the aim is Warsaw; `inside` corps of his stand in Warsaw's province, all the rest on the border of France. */
function war(inside: number): Game {
  const door = TC().starts() as { level: string; depth: string };
  TC().start({ human: ME, view: 'grand', seed: 7, world: true, level: door.level, depth: door.depth, ship: SHIP });
  TC().r2Ship(SHIP);
  let g = game();
  hand(g, ME, g.regions[g.flags['aim:at']]);
  g = through(g);
  expect(aimView(g, ME).title).toBe('March on Warsaw');
  const west = g.regions.find((r) => allied(g, ME, r.ctrl) && r.owner === ME && r.nb.some((j) => g.regions[j].ctrl === 'FRA'))!;
  field(g).forEach((c, i) => move(g, c, i < inside ? warsaw(g) : west));
  return g;
}
/** The whole of France's border his front, all at once: a front with a great power that was not there when the aim was laid. */
function west(g: Game): Game {
  if (!atWar(g, ME, 'FRA')) setWar(g, ME, 'FRA');
  return through(g);
}

describe('an aim he is carrying out', () => {
  it('stands when a great front opens elsewhere, and once it is won the aim on that front follows', () => {
    let g = west(war(2));
    expect(aimView(g, ME)).toMatchObject({ title: 'March on Warsaw', state: 'open' });
    expect(aimNews(g).filter((t) => /set aside/.test(t))).toEqual([]);
    expect(g.flags['aim:vs:FRA']).toBeUndefined();
    hand(g, ME, warsaw(g));
    g = through(g);
    const news = aimNews(g).slice(-2);
    expect(news[0]).toBe('Germany\'s next aim is won: March on Warsaw.');
    expect(news[1]).not.toMatch(/Clear Poland/);
    const at = g.regions[g.flags['aim:at']];
    expect([at.name, at.ctrl]).toEqual([at.name, 'FRA']);
  }, 120000);

  it('with nobody of his there, the new front comes first, as before', () => {
    const g = west(war(0));
    expect(aimNews(g)).toContain('Germany\'s next aim "March on Warsaw" is set aside: the war with France comes first.');
    expect(aimView(g, ME).title).not.toBe('March on Warsaw');
  }, 120000);

  // (The same playtest's night round: Italy in Salonika, two marches from Athens, lost the aim "Athens" to the war with
  // Britain, of which the aim itself had said that it comes with the war on Greece.)
  it('stands while his army is on the road there, where the great power came in because of that war', () => {
    const on = (since: number): Game => {
      const g = war(0), taken = g.regions.find((r) => r.ctrl === ME && r.owner === 'POL')!;
      for (const c of field(g).slice(0, 2)) move(g, c, taken);
      if (!atWar(g, ME, 'FRA')) setWar(g, ME, 'FRA');
      // (The war with Poland stood when the game opened: it has no month of its own.)
      for (const k of ['war:GER:FRA', 'war:FRA:GER']) delete g.flags[k];
      g.flags['war:FRA:GER'] = since;
      return through(g);
    };
    const g = on(1);
    expect(aimView(g, ME)).toMatchObject({ title: 'March on Warsaw', state: 'open' });
    expect(aimNews(g).filter((t) => /set aside/.test(t))).toEqual([]);
    // A great power that comes in later, for reasons of its own, still comes first.
    expect(aimNews(on(4))).toContain('Germany\'s next aim "March on Warsaw" is set aside: the war with France comes first.');
  }, 120000);

  it('its months do not run out on his army in the field; with nobody there they do', () => {
    for (const inside of [2, 0]) {
      let g = war(inside);
      if (!inside) for (const c of field(g)) move(g, c, g.regions[g.nations[ME].capital]);
      const last = g.flags['aim:by'];
      g.turn = last + 1;
      for (const id of g.nations[ME].atWar) if (id !== 'POL') g.flags[`aim:vs:${id}`] = 1;
      g = through(g);
      if (inside) {
        expect(aimView(g, ME)).toMatchObject({ title: 'March on Warsaw', state: 'open', by: g.turn, left: 1 });
        expect(aimNews(g).filter((t) => /not taken up/.test(t))).toEqual([]);
      } else expect(aimNews(g)).toContain('Germany\'s next aim was not taken up: March on Warsaw.');
    }
  }, 120000);

  // (The same Italy again: the last month of "Athens" ran out with its army a march from the town.)
  it('nor on his army next door to the town, for three months more', () => {
    const g0 = war(0), last = g0.flags['aim:by'], beside = warsaw(g0).nb.map((j) => g0.regions[j]).find((r) => r.owner === 'POL')!;
    const at = (turn: number): Game => {
      const g = war(0);
      for (const c of field(g)) move(g, c, g.regions[g.nations[ME].capital]);
      hand(g, ME, g.regions[beside.id]);
      move(g, field(g)[0], g.regions[beside.id]);
      for (const id of g.nations[ME].atWar) if (id !== 'POL') g.flags[`aim:vs:${id}`] = 1;
      g.turn = turn;
      return through(g);
    };
    expect(aimView(at(last + 1), ME)).toMatchObject({ title: 'March on Warsaw', state: 'open', left: 1 });
    expect(aimView(at(last + 3), ME)).toMatchObject({ title: 'March on Warsaw', state: 'open', left: 1 });
    expect(aimNews(at(last + 4))).toContain('Germany\'s next aim was not taken up: March on Warsaw.');
  }, 120000);
});
