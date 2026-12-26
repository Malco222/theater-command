// A TOWN TO SURROUND (src/campaign/openground.ts RingGoal, Rules/moves-open.ts; the second night of whole campaigns, 26
// December 2026): Germany's armies stood on three sides of Paris for eight months, 28 divisions to the 4 corps that had
// drawn back inside, and MOVE THE ARMY said "nothing worth doing", since nobody stood in the field to attack and the town
// was not empty. The page offers the siege now, by the order a right-click on the map gives, and leaves the line guarded.
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { addCorps, allied, atWar, capture, computeSupply, fights, removeCorps } from '../src/campaign/game';
import { AIMS } from '../src/campaign/aims';
import { frontNow, holdIdle, lulled, RING, settleLulls, type RingGoal } from '../src/campaign/openground';
import { loadGame, saveGame } from '../src/campaign/save';
import { gatesAfter, marchOutlook, townSiege } from '../src/campaign/turn';
import type { Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Button { label: string; act: string; ok: boolean; tip: string }
interface Page { headline: string; top: Button[]; sections: { heading: string; text: string; rows: { title: string; lines: string[]; buttons: Button[] }[] }[] }
interface Todo { k: string; t: string; tip: string }
interface Did { ok: boolean; note: string; view: { todo: Todo[] } }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const read = (name: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${name}`, import.meta.url), 'utf8') as string;
const text = (): string => (TC().save() as { text: string }).text;
const game = (): Game => loadGame(text())!;
const page = (): Page => TC().page('moves') as Page;
const act = (what: string): Did => TC().act(what, -1) as Did;
const list = (): Todo[] => (TC().view() as Did['view']).todo;
const SHIP: string[] = [];
for (const m of read('Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const doors = globalThis as { TC_BUILD_DOOR?: unknown; TC_HOME_FRONT?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { doors.TC_HOME_FRONT = 1; doors.TC_BUILD_DOOR = 1; doors.TC_HOLD_ORDER = 1; });
afterEach(() => { delete doors.TC_BUILD_DOOR; delete doors.TC_HOME_FRONT; delete doors.TC_HOLD_ORDER; });
/** The Soviet Union, December 1941, as the 3D game opens the saved war: fourteen armies on the front. */
function open(change: (g: Game) => void = () => {}): Game {
  TC().load(read('Tools/map_feel/feel3-sov-dec1941.save.json'));
  TC().r2Ship(SHIP);
  const g = game(); change(g); computeSupply(g);
  TC().load(saveGame(g)); TC().r2Ship(SHIP);
  return game();
}
const at = (g: Game, name: string): Region => g.regions.find((r) => r.name === name)!;
const TOWN = 'Orel';
/** The enemy at a place gone from the field, with `inside` corps of a division each in the town. */
const drawnBack = (g: Game, where = TOWN, inside = 1): void => {
  const r = at(g, where), foe = r.ctrl;
  for (const c of [...r.units, ...(r.garr ?? [])]) removeCorps(g, c);
  for (let i = 0; i < inside; i++) { const c = addCorps(g, foe, `Garrison ${i + 1}`, 'inf', 1, r.id, {}); r.units = r.units.filter((u) => u !== c); (r.garr ??= []).push(c); c.town = g.turn; }
};
const ring = (g: Game, where = TOWN): RingGoal | undefined => frontNow(g).rings.find((x) => x.to === at(g, where).id);
const strength = (g: Game, ids: number[]): number => g.corps.filter((c) => ids.includes(c.id)).reduce((n, c) => n + c.divs * c.str, 0);
const rowOf = (g: Game, where = TOWN) => page().sections.flatMap((x) => x.rows).find((r) => r.buttons.some((b) => b.act === `ring:${at(g, where).id}`));

describe('a town whose army has gone inside, with nobody round it', () => {
  it('is offered on the page and on the list, and one press begins the siege', () => {
    const g = open((x) => drawnBack(x)), x = ring(g)!, to = at(g, TOWN).id, town = townSiege(g, to)!;
    expect([town.inside, town.by]).toEqual([1, null]);
    expect(x).toBeDefined();
    expect(strength(g, x.go)).toBeGreaterThanOrEqual(RING);
    expect(frontNow(g).goals.some((y) => y.to === to)).toBe(false);
    for (const id of x.go) expect(g.regions[g.corps.find((c) => c.id === id)!.reg].nb).toContain(to);
    // Every army it takes a corps from has something worth doing, so the press for the idle ones leaves it alone.
    for (const a of frontNow(g).armies.filter((y) => x.from.includes(y.reg))) expect(a.worth).not.toBeNull();

    const row = rowOf(g)!, press = row.buttons[0];
    expect(row.title).toBe(`${town.town}  \u00B7  its army is inside the town`);
    expect(row.lines[0]).toBe('One enemy corps has drawn back inside, and nobody stands in the country round it.');
    expect(row.lines[1]).toMatch(/corps from .+ closes? round the town/);
    expect([press.label, press.ok]).toEqual(['LAY SIEGE', true]);
    expect(page().headline).toContain(`${town.town} can be surrounded`);
    if (!x.risky) {
      expect(page().top.some((b) => b.label === `LAY SIEGE TO ${town.town.toUpperCase()}` && b.act === `ring:${to}`)).toBe(true);
      expect(JSON.stringify(list())).toMatch(new RegExp(`${town.town} can be surrounded|${town.town.toUpperCase()} CAN BE SURROUNDED`));
    }

    const did = act(`ring:${to}`);
    expect(did).toMatchObject({ ok: true, note: `Your army has closed round ${town.town}: the siege begins.` });
    const after = game();
    expect(townSiege(after, to)!.by).toBe('SOV');
    for (const id of x.go) expect(after.corps.find((c) => c.id === id)!.reg).toBe(to);
    // It is offered no more, neither on the page nor on the list, and a second press says so.
    expect(ring(after)).toBeUndefined();
    expect(rowOf(after)).toBeUndefined();
    expect(act(`ring:${to}`)).toMatchObject({ ok: false, note: 'Your armies cannot surround that town now.' });
  }, 60000);

  it('is the same order as a right-click on the map', () => {
    const g = open((x) => drawnBack(x)), x = ring(g)!;
    act(`ring:${x.to}`);
    const byPage = text();
    open((y) => drawnBack(y));
    TC().take(x.go, x.to);
    expect(text()).toBe(byPage);
  }, 60000);

  it('leaves a corps that can fight wherever other ground of the enemy lies beside', () => {
    const g = open((x) => drawnBack(x)), x = ring(g)!;
    act(`ring:${x.to}`);
    const after = game(), line = x.from.map((id) => after.regions[id]).filter((r) => r.nb.some((k) => k !== x.to && atWar(after, 'SOV', after.regions[k].ctrl)));
    expect(line.length).toBeGreaterThan(0);
    for (const r of line) {
      expect(r.units.some((u) => !u.dead && fights(u) && allied(after, u.nat, 'SOV')), r.name).toBe(true);
    }
  }, 60000);

  it('speaks for his next aim too, where that is the same town: one row for both', () => {
    const g = open((x) => drawnBack(x)), x = ring(g)!, to = x.to;
    Object.assign(g.flags, { 'aim:on': 1, 'aim:open': 1, 'aim:row': AIMS.ladder.find((r) => r.id === 'take')!.n, 'aim:at': to, 'aim:laid': g.turn, 'aim:by': g.turn + 6 });
    TC().load(saveGame(g)); TC().r2Ship(SHIP);
    const row = list().find((r) => /CAN BE SURROUNDED$/.test(r.t))!;
    expect(row.k).toBe('page:moves');
    expect(row.tip).toMatch(/ It is your next aim too \(the O key\)\.$/);
    expect(list().some((r) => /^NEXT AIM/.test(r.t))).toBe(false);
  }, 60000);
});

// (Milan, eleven months of Germany's war in Italy: "Left alone: the town's own guard would fight", and the storm stood at 85%.)
describe('a town that only its own guard holds, and that would not open its gates', () => {
  const HELSINKI = 'Helsinki';
  /** Nobody of the enemy at Helsinki, and so many fresh corps in Karelia beside it: beside the army there, or (`alone`) in its place. */
  const guarded = (more: number, divs = 3, alone = false): Game => open((x) => {
    drawnBack(x, HELSINKI, 0);
    // (Viipuri under his flag: its siege is over, so nobody there has a storm to wait for.)
    const next = at(x, 'Karelia');
    for (const c of [...(next.garr ?? [])]) removeCorps(x, c);
    capture(x, next, 'SOV');
    if (alone) for (const c of [...next.units]) removeCorps(x, c);
    for (let i = 0; i < more; i++) addCorps(x, 'SOV', `Fresh ${i + 1}`, 'inf', divs, next.id, {});
  });

  it('is offered with the chance of the storm made ready, and the assault can go in the month after', () => {
    const g = guarded(4), x = ring(g, HELSINKI)!, to = at(g, HELSINKI).id;
    expect(townSiege(g, to)!.inside).toBe(0);
    expect(townSiege(g, to)!.guard).toBeGreaterThan(0);
    expect(x.inside).toBe(0);
    expect(x.chance).toBeGreaterThanOrEqual(0.4);
    const row = rowOf(g, HELSINKI)!;
    expect(row.title).toBe('Helsinki  \u00B7  only its town guard holds it');
    // (What ends the war stands first, since the playtest of 26 December 2026.)
    expect(row.lines[0]).toBe('Finland gives up the moment the town falls, and your war with Finland is over.');
    expect(row.lines[1]).toMatch(/^Only its town guard holds it, about [\d,]+ men, and nobody stands in the country round it\.$/);
    expect(row.buttons[0].tip).toContain(`your chances are then about ${Math.min(95, Math.round(x.chance! * 100))}%, if nothing else changes.`);
    // One row for the town, here and on the list.
    expect(page().sections.flatMap((y) => y.rows).filter((r) => r.title.startsWith(HELSINKI)).length).toBe(1);
    expect(JSON.stringify(list())).not.toMatch(/ONLY A TOWN GUARD HOLDS HELSINKI|THE ROAD TO HELSINKI/);
    expect(act(`ring:${to}`)).toMatchObject({ ok: true, note: 'Your army stands round Helsinki, and its town guard holds out. The assault can go in next month made ready.' });
    expect(townSiege(game(), to)!.by).toBe('SOV');
  }, 60000);

  it('is his to think over where the siege would open a road to a stronger enemy who has none to him today', () => {
    // (Norway, Gothenburg and Jutland over the strait, March 1941: here Kuopio, in German hands and joined to Helsinki alone.)
    const g = guarded(4), over = at(g, 'Kuopio'), to = at(g, HELSINKI).id, army = (nat: string): number => strength(g, g.corps.filter((c) => c.nat === nat && !c.dead).map((c) => c.id));
    for (const c of [...over.units]) removeCorps(g, c);
    over.ctrl = 'GER';
    expect(ring(g, HELSINKI)!.door).toBeUndefined(); // (his own ground touches Kuopio already)
    for (const r of g.regions) if (r.id !== to) r.nb = r.nb.filter((j) => j !== over.id);
    over.nb = [to];
    while (army('GER') <= 1.5 * army('SOV')) addCorps(g, 'GER', 'More', 'inf', 9, at(g, 'Berlin').id, {});
    expect(ring(g, HELSINKI)).toMatchObject({ door: over.id, risky: true });
    while (1.5 * army('GER') > army('SOV')) addCorps(g, 'SOV', 'More', 'inf', 9, at(g, 'Moscow').id, {});
    expect(ring(g, HELSINKI)!.door).toBeUndefined();
  }, 60000);

  it('is offered to the only army beside it where the other enemy ground next door is a town his own army stands round', () => {
    // (Sweden, September 1940: Trondheim, for fourteen months, for fear of Oslo, with all of Norway's army shut up in it.)
    const g = guarded(1, 6, true), next = at(g, 'Karelia'), others = next.nb.filter((k) => k !== at(g, HELSINKI).id && atWar(g, 'SOV', g.regions[k].ctrl));
    expect(others.length).toBeGreaterThan(0);
    expect(ring(g, HELSINKI)).toBeUndefined(); // (it is all that keeps the line there)
    const h = loadGame(saveGame(g))!;
    for (const k of others) { drawnBack(h, h.regions[k].name, 1); addCorps(h, 'SOV', 'Besiegers', 'inf', 6, k, {}); }
    computeSupply(h);
    for (const k of others) expect(h.regions[k].ctrl).not.toBe('SOV');
    expect(ring(h, HELSINKI)).toMatchObject({ from: [next.id], inside: 0 });
  }, 60000);

  it('is left alone, and the page says why, where those beside it are too few', () => {
    const g = guarded(1, 1, true);
    expect(ring(g, HELSINKI)).toBeUndefined();
    expect(frontNow(g).left.find((x) => x.to === at(g, HELSINKI).id)?.why).toBe('town');
  }, 60000);
});

describe('a town that opens its gates to enough of them, and not to one corps', () => {
  /** Nobody of the enemy in Karelia, and so many fresh corps in Leningrad beside it. */
  const beside = (n: number, divs: number): Game => open((x) => {
    drawnBack(x, 'Karelia', 0);
    const from = at(x, 'Leningrad');
    for (const c of [...from.units]) removeCorps(x, c);
    for (let i = 0; i < n; i++) addCorps(x, 'SOV', `Fresh ${i + 1}`, 'inf', divs, from.id, {});
  });

  it('gets as many as it opens to, on the button', () => {
    const g = beside(5, 6), to = at(g, 'Karelia').id, go = frontNow(g).goals.find((x) => x.to === to)!.go.map((id) => g.corps.find((c) => c.id === id)!);
    expect(marchOutlook(g, go.slice(0, 1), to)!.meets).toBe('guard');
    expect(marchOutlook(g, go, to)!.meets).toBe('gates');
    expect(go.length).toBeLessThan(5);
  }, 60000);

  // (Each forecast loads a whole campaign: the page took more than a second where three towns were asked with every number of corps.)
  it('is asked once for all of them, and the answer is the one each number gives by itself', () => {
    for (const [n, divs] of [[5, 6], [5, 4], [5, 1]]) {
      const g = beside(n, divs), to = at(g, 'Karelia').id, all = at(g, 'Leningrad').units.filter((u) => u.nat === 'SOV' && fights(u));
      const first = all.findIndex((_, i) => marchOutlook(g, all.slice(0, i + 1), to)!.meets === 'gates') + 1;
      expect(gatesAfter(g, all, to), `${n} corps of ${divs}`).toBe(first);
    }
    expect(gatesAfter(beside(1, 6), [], 0)).toBe(0);
  }, 60000);

  // (Germany at Milan, September 1941: Genoa opened its gates to all five there and to no four, and one corps of them was told off for it.)
  it('and where too few could go nobody is told off for it, and the page says why', () => {
    const g = beside(5, 4), to = at(g, 'Karelia').id, all = at(g, 'Leningrad').units.filter((u) => u.nat === 'SOV' && fights(u));
    expect(marchOutlook(g, all, to)!.meets).toBe('gates');
    const f = frontNow(g);
    expect([f.goals.some((x) => x.to === to), f.rings.some((x) => x.to === to), f.left.filter((x) => x.to === to).map((x) => x.why)]).toEqual([false, false, ['town']]);
  }, 60000);
});

describe('what it leaves alone', () => {
  it('a town with too many inside for those that could go, one with an army in the field, and one under siege already', () => {
    expect(ring(open((x) => drawnBack(x, TOWN, 12)))).toBeUndefined();
    expect(ring(open())).toBeUndefined(); // (an army stands in the field: that is an attack)
    const g = open((x) => {
      drawnBack(x);
      const r = at(x, TOWN), one = x.regions[r.nb.find((j) => x.regions[j].units.some((u) => u.nat === 'SOV' && fights(u)))!].units.find((u) => u.nat === 'SOV' && fights(u))!;
      const was = x.regions[one.reg]; was.units.splice(was.units.indexOf(one), 1); one.reg = r.id; r.units.push(one);
    });
    expect(ring(g)).toBeUndefined();
  }, 60000);

  it('an army told to hold because nothing was worth doing comes back once the town beside it can be surrounded', () => {
    // Everybody at the front with nothing to do holds; then the army at a town beside one of them goes inside.
    const g = open(), idle = holdIdle(g), start = saveGame(g);
    expect(idle.map((j) => g.regions[j].name)).toEqual(['Kharkov']);
    const near = g.regions[idle[0]].nb.filter((j) => atWar(g, 'SOV', g.regions[j].ctrl) && !townSiege(g, j)?.by);
    const woken = near.map((j) => {
      const y = loadGame(start)!;
      drawnBack(y, y.regions[j].name); computeSupply(y);
      const back = settleLulls(y);
      return ring(y, y.regions[j].name)?.from.includes(idle[0]) ? { back, still: lulled(y) } : null;
    }).filter((x) => x !== null);
    expect(woken.length).toBeGreaterThan(0);
    for (const x of woken) { expect(x.back).toContain(idle[0]); expect(x.still).not.toContain(idle[0]); }
  }, 60000);
});
