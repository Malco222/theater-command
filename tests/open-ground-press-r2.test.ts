// MARCH INTO OPEN GROUND (src/campaign/openground.ts, Rules/moves-open.ts; the campaign playtest of 24 December 2026,
// find 1): in six months of 1941, 44 of Germany's 150 march orders were walks into ground with nobody on it, two presses
// each. One press on the page MOVE THE ARMY walks into all of it, by the order a right-click on the map gives, and leaves
// a guard where one is needed; the chief's list opens the page where two provinces or more lie open.
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { allied, addCorps, atWar, computeSupply, fights, removeCorps, storesEnd } from '../src/campaign/game';
import { AIMS } from '../src/campaign/aims';
import { holdArmy } from '../src/campaign/round';
import { frontNow, type OpenGoal } from '../src/campaign/openground';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { openGroundRow, walkIn } from '../unreal/TheaterCommand/Rules/moves-open';

type Call = (...a: unknown[]) => unknown;
interface Button { label: string; act: string; ok: boolean; tip: string }
interface Page { headline: string; top: Button[]; sections: { heading: string; text: string; rows: { title: string; lines: string[]; buttons: Button[] }[] }[] }
interface Todo { k: string; t: string; tip: string; offer?: boolean }
interface Did { ok: boolean; note: string; view: { todo: Todo[]; round: { bright: number } } }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const read = (name: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${name}`, import.meta.url), 'utf8') as string;
const game = (): Game => loadGame((TC().save() as { text: string }).text)!;
const page = (): Page => TC().page('moves') as Page;
const act = (what: string): Did => TC().act(what, -1) as Did;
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
const name = (g: Game, id: number): string => g.regions[id].name;
/** Everyone marches out of a province: its army, and the men inside its town. */
const clear = (g: Game, where: string): void => { const r = at(g, where); for (const c of [...r.units, ...(r.garr ?? [])]) removeCorps(g, c); };
const goal = (g: Game, to: string): OpenGoal | undefined => frontNow(g).goals.find((x) => name(g, x.to) === to);
/** Four provinces of the German line that his armies can walk into once nobody stands there, each from an army of its own. */
const HOLES = ['Orel', 'Sumy', 'Vologda', 'Uman'];

describe('one press walks into the open ground next door', () => {
  it('shows a row a province, and one press takes them all by the order the map gives', () => {
    const g = open((x) => { for (const n of HOLES) clear(x, n); });
    const f = frontNow(g), sure = f.goals.filter((x) => !x.risky);
    expect(sure.length).toBeGreaterThanOrEqual(4);
    for (const n of HOLES) expect(goal(g, n)).toBeDefined();
    for (const x of f.goals) {
      expect(g.regions[x.to].units.length).toBe(0);
      expect(g.regions[x.from].nb).toContain(x.to);
      expect(storesEnd(g, 'SOV', g.regions[x.to])).toBeFalsy();
      expect(x.go.length).toBeGreaterThan(0);
      expect(x.go.length).toBeLessThanOrEqual(5);
    }
    // One army a goal, and no corps sent to two of them.
    const sent = f.goals.flatMap((x) => x.go);
    expect(new Set(sent).size).toBe(sent.length);
    expect(new Set(f.goals.map((x) => x.to)).size).toBe(f.goals.length);

    const p = page(), take = p.top.find((b) => b.act === 'walkin:all')!;
    expect(take.label).toBe(`TAKE ${sure.length} OPEN PROVINCES`);
    expect(take.ok).toBe(true);
    const rows = p.sections.flatMap((x) => x.rows).filter((r) => r.buttons.some((b) => b.act.startsWith('walkin:'))); // (the reserves' part may stand above it)
    expect(rows.length).toBe(Math.min(8, f.goals.length));
    expect(rows[0].title).toMatch(/nobody seen there$/);
    expect(rows[0].lines[0]).toMatch(/corps from .* walks? in/);

    const did = act('walkin:all');
    expect(did.ok).toBe(true);
    expect(did.note).toMatch(/provinces taken: /);
    const after = game();
    for (const x of sure) {
      expect(allied(after, 'SOV', after.regions[x.to].ctrl)).toBe(true);
      for (const id of x.go) expect(after.corps.find((c) => c.id === id)!.reg).toBe(x.to);
    }
    // The page says what the press came to, and the head button has gone with the goals.
    expect(page().sections.some((x) => x.text.includes('provinces taken: '))).toBe(true);
    expect(page().sections.flatMap((x) => x.rows).some((r) => r.buttons.some((b) => b.act === `walkin:${sure[0].to}`))).toBe(false);
  }, 60000);

  it('is the same order as a right-click: one province by the page and by the map leave the same war', () => {
    const hole = 'Orel', g = open((x) => clear(x, hole));
    const x = goal(g, hole)!;
    expect(act(`walkin:${x.to}`).ok).toBe(true);
    const byPage = (TC().save() as { text: string }).text;
    open((y) => clear(y, hole));
    TC().take(x.go, x.to);
    expect((TC().save() as { text: string }).text).toBe(byPage);
  }, 60000);
});

describe('what it leaves alone', () => {
  it('ground with somebody on it, a town with a garrison, an army told to hold, a corps with no moves left', () => {
    let g = open();
    const hole = 'Orel';
    expect(goal(g, hole)).toBeUndefined(); // (an army stands there)
    g = open((x) => clear(x, hole));
    const x = goal(g, hole)!, by = frontNow(g).armies.filter((a) => g.regions[a.reg].nb.includes(x.to)).map((a) => a.reg);
    // A division inside the town: a siege, not a walk.
    g = open((y) => { const r = at(y, hole); const foe = r.ctrl; clear(y, hole); const c = addCorps(y, foe, 'A garrison', 'inf', 1, r.id, {}); r.units = r.units.filter((u) => u !== c); (r.garr ??= []).push(c); c.town = r.id; });
    expect(goal(g, hole)).toBeUndefined();
    // Every army beside it told to hold its line.
    g = open((y) => { clear(y, hole); for (const reg of by) holdArmy(y, reg, true); });
    expect(goal(g, hole)).toBeUndefined();
    // Every army beside it has spent its month.
    g = open((y) => { clear(y, hole); for (const reg of by) for (const c of y.regions[reg].units) c.ap = 0; });
    expect(goal(g, hole)).toBeUndefined();
  }, 60000);

  it('the ground the enemy outweighs two to one from next door: a button of its own, not the press for all', () => {
    // (Nine German corps stand round Kalinin, and only one corps of the army beside it is free to go.)
    const g = open((y) => clear(y, 'Kalinin'));
    const x = goal(g, 'Kalinin');
    expect(x?.risky).toBe(true);
    const p = page(), row = p.sections.flatMap((q) => q.rows).find((r) => r.buttons.some((b) => b.act === `walkin:${x!.to}`))!;
    expect(row.lines[1]).toMatch(/enemy corps stand beside it, more than twice the weight/);
    act('walkin:all');
    expect(allied(game(), 'SOV', game().regions[x!.to].ctrl)).toBe(false);
  }, 60000);
});

// (The newcomer's night of 26 December 2026: two Soviet tank corps stood round Helsinki, shut in with stores for two months.
// TAKE 1 OPEN PROVINCE sent the stronger to empty Turku, and the three divisions inside drove the other off the same month.)
describe('an army round a town leaves only those the siege can spare', () => {
  /** Two corps of his, of two divisions and one, stand round Orel with `inside` divisions in it, and one province behind it lies empty. */
  const round = (inside: number): { g: Game; big: number; small: number; hole: number } => {
    let big = -1, small = -1, hole = -1;
    const g = open((x) => {
      const r = at(x, 'Orel'), foe = r.ctrl;
      hole = r.nb.filter((j) => x.regions[j].ctrl === foe).sort((a, b) => a - b)[0];
      for (const id of new Set([r.id, ...r.nb, ...x.regions[hole].nb])) for (const c of [...x.regions[id].units, ...(x.regions[id].garr ?? [])]) if (id === r.id || id === hole || c.nat !== 'SOV' || x.regions[hole].nb.includes(id)) removeCorps(x, c);
      const g1 = addCorps(x, foe, 'A garrison', 'inf', inside, r.id, {}); r.units = r.units.filter((u) => u !== g1); (r.garr ??= []).push(g1); g1.town = x.turn - 1;
      big = addCorps(x, 'SOV', '25th Tank Corps', 'arm', 2, r.id, {}).id; small = addCorps(x, 'SOV', '7th Tank Corps', 'arm', 1, r.id, {}).id;
    });
    return { g, big, small, hole };
  };
  it('the one that those inside do not outweigh stays, and the other walks in', () => {
    const { g, big, small, hole } = round(2);
    expect(frontNow(g).goals.find((x) => x.to === hole)).toMatchObject({ from: at(g, 'Orel').id, go: [small], stay: 1 });
    act('walkin:all');
    expect(game().corps.find((c) => c.id === big)!.reg).toBe(at(g, 'Orel').id);
  }, 60000);
  it('nobody goes where it takes both to keep the enemy in, and the page says what a press all the same would do', () => {
    const { g, hole } = round(3);
    expect(frontNow(g).goals.find((x) => x.to === hole)).toBeUndefined();
    expect(frontNow(g).left.find((x) => x.to === hole)).toMatchObject({ why: 'guard', from: at(g, 'Orel').id, stay: 1 });
    const row = page().sections.flatMap((x) => x.rows).find((r) => r.title.startsWith(name(g, hole)))!;
    expect(row.lines).toEqual(['Left alone: the army round Orel is needed there, to keep the enemy shut in.', '1 corps stays round Orel, and the enemy inside could drive it off.']);
    expect(row.buttons[0].label).toBe('WALK IN ALL THE SAME');
  }, 60000);
});

// (The small countries' playtest of 25 December 2026, find 7: Turkey's three corps in Sinai, beside Suez, all walked into
// the empty desert south of it; five left Damascus, a goal, for another, and it stood open for a year.)
// (The playtest of 25 December 2026: "THE ROAD TO KWANGJU IS OPEN" for 14 months of America's war, half a division at Pusan
// beside it, and nothing on the page to press.)
describe('ground his staff leaves alone, and he need not', () => {
  /** Pskov is empty, and one corps stands at Leningrad with the enemy at two other doors. */
  const alone = (stood = -1): Game => open((x) => {
    clear(x, 'Pskov');
    const one = at(x, 'Leningrad').units.find((u) => u.nat === 'SOV' && u.kind === 'inf')!;
    for (const j of at(x, 'Pskov').nb) for (const u of [...x.regions[j].units]) if (u.nat === 'SOV' && u !== one) removeCorps(x, u);
    if (stood >= 0) {
      at(x, 'Pskov').owner = 'GER'; // (his own ground in enemy hands keeps its place on the list)
      // (nor is there an attack to be had, nor Viipuri's siege: the list of attacks speaks for the open ground too)
      for (const u of x.corps) if (u.nat === 'SOV' && u !== one) u.ap = 0;
      for (const u of [...at(x, 'Karelia').units]) if (u.nat === 'SOV') removeCorps(x, u);
    }
    if (stood > 0) (x.flags as unknown as { todoStood: Record<string, number> }).todoStood = { [`road:${at(x, 'Pskov').id}`]: stood, seats: 9, ruins: 9 };
  });
  /** His next aim is to take Pskov. */
  const aimed = (g: Game): void => {
    Object.assign(g.flags, { 'aim:on': 1, 'aim:open': 1, 'aim:row': AIMS.ladder.find((r) => r.id === 'take')!.n, 'aim:at': at(g, 'Pskov').id, 'aim:laid': g.turn, 'aim:by': g.turn + 6 });
    TC().load(saveGame(g)); TC().r2Ship(SHIP);
  };
  const rowOf = (n: string) => page().sections.flatMap((x) => x.rows).find((r) => r.title.startsWith(n))!;

  it('has a button that walks the one corps in all the same, and says what it leaves', () => {
    const g = alone(), to = at(g, 'Pskov').id, left = frontNow(g).left.find((x) => x.to === to)!, one = g.corps.find((c) => c.id === left.go)!;
    expect(left).toMatchObject({ why: 'guard', from: at(g, 'Leningrad').id, stay: 0 });
    const row = rowOf('Pskov'), press = row.buttons[0];
    expect(row.lines[0]).toBe('Left alone: the army at Leningrad is all that holds its own ground against the enemy beside it.');
    expect(row.lines[1]).toMatch(/^Leningrad then stands empty, and (the enemy corps|the \d+ enemy corps) beside it could walk in\.$/);
    expect([press.label, press.act, press.ok]).toEqual(['WALK IN ALL THE SAME', `walkin:${to}`, true]);
    expect(press.tip).toBe(`${one.name} walks in from Leningrad. ${row.lines[1]} The same order as a right-click on Pskov.`);
    // (the press for all of them leaves it to him)
    expect(frontNow(g).goals.map((x) => x.to)).not.toContain(to);
    act('walkin:all');
    expect(allied(game(), 'SOV', game().regions[to].ctrl)).toBe(false);
    expect(act(press.act).ok).toBe(true);
    expect(allied(game(), 'SOV', game().regions[to].ctrl)).toBe(true);
    expect(game().corps.find((c) => c.id === one.id)!.reg).toBe(to);
  }, 60000);

  it('where it is his next aim too, one row speaks for both', () => {
    aimed(alone(0));
    const list = (TC().view() as Did['view']).todo, road = list.find((r) => r.t === 'THE ROAD TO PSKOV IS OPEN')!;
    expect(road.tip).toMatch(/ It is your next aim too \(the O key\)\.$/);
    expect(list.some((r) => /^NEXT AIM/.test(r.t) || /next aim is/.test(r.tip))).toBe(false);
  }, 60000);

  // (The playtest of whole campaigns, 26 December 2026, find 8: 19 rows of 25 sent an army out that the page said to leave.)
  it('has no row on the list, and his own ground in enemy hands has one that says so', () => {
    const list = (): Todo[] => (TC().view() as Did['view']).todo, road = (): number => list().findIndex((r) => r.t === 'THE ROAD TO PSKOV IS OPEN');
    alone(0);
    expect(road()).toBe(-1);
    expect(list().at(-1)!.tip).not.toContain('Pskov');
    expect(rowOf('Pskov').buttons[0].label).toBe('WALK IN ALL THE SAME');
    const g = alone(0);
    at(g, 'Pskov').owner = 'SOV';
    TC().load(saveGame(g)); TC().r2Ship(SHIP);
    expect(road()).toBeGreaterThanOrEqual(0);
    expect(list()[road()].tip).toMatch(/ Your staff leaves it alone: Leningrad then stands empty, .+ MOVE THE ARMY has the march at one press all the same\. /);
  }, 60000);
});

// (The playtest of whole campaigns, 26 December 2026, find 12: "4 corps from Oslo walk in", and the capital stood empty.)
describe('his capital', () => {
  it('is not left by the last corps that can fight, and the page says why', () => {
    const g = open((x) => {
      const seat = x.regions[x.nations.SOV.capital], one = seat.units.find((u) => u.nat === 'SOV' && fights(u)) ?? x.corps.find((c) => c.nat === 'SOV' && fights(c))!;
      if (one.reg !== seat.id) { const was = x.regions[one.reg]; was.units.splice(was.units.indexOf(one), 1); one.reg = seat.id; seat.units.push(one); }
      for (const u of [...seat.units, ...(seat.garr ?? [])]) if (u !== one && u.nat === 'SOV') removeCorps(x, u);
      const next = x.regions[seat.nb.find((j) => !x.regions[j].cap)!];
      clear(x, next.name);
      for (const j of seat.nb) if (j !== next.id) for (const u of [...x.regions[j].units]) if (u.nat !== 'SOV') removeCorps(x, u);
      for (const j of next.nb) if (j !== seat.id) for (const u of [...x.regions[j].units]) if (u.nat === 'SOV') removeCorps(x, u);
    });
    const seat = g.regions[g.nations.SOV.capital], next = frontNow(g).left.filter((x) => x.from === seat.id);
    expect(next.length).toBeGreaterThan(0);
    expect(frontNow(g).goals.some((x) => x.from === seat.id)).toBe(false);
    for (const x of next) expect(['seat', 'capital', 'busy']).toContain(x.why);
    act('walkin:all');
    expect(game().regions[seat.id].units.some((u) => u.nat === 'SOV' && fights(u))).toBe(true);
  }, 60000);
});

describe('who of an army goes along', () => {
  /** Orel empty, and all the other ground beside the army that takes it and beside Orel his own, so that Orel leads nowhere and nobody threatens. `far`: one province beyond Orel left to the enemy, with nobody in it. */
  const pocket = (far: boolean): { g: Game; from: Region; read: () => OpenGoal } => {
    const first = open((g) => clear(g, 'Orel')), from = goal(first, 'Orel')!.from;
    const g = open((y) => {
      clear(y, 'Orel');
      const orel = at(y, 'Orel'), home = y.regions[from];
      const beyond = orel.nb.find((j) => !home.nb.includes(j) && j !== from && !allied(y, 'SOV', y.regions[j].ctrl))!;
      for (const j of new Set([...orel.nb, ...home.nb, ...y.regions[beyond].nb])) {
        const r = y.regions[j];
        if (j === orel.id || j === from) continue;
        if (allied(y, 'SOV', r.ctrl)) { if (orel.nb.includes(j)) clear(y, r.name); continue; } // (one army alone beside it)
        clear(y, r.name);
        if (!(far && j === beyond)) r.ctrl = 'SOV';
      }
      while (home.units.filter((c) => !c.dead).length > 4) removeCorps(y, home.units[0]);
      while (home.units.filter((c) => !c.dead).length < 4) addCorps(y, 'SOV', `Fresh ${home.units.length}`, 'inf', 2, home.id, {});
      for (const c of home.units) { c.ap = 2; c.fought = false; }
    });
    const home = g.regions[from];
    home.vp = 0; home.cap = false; home.fac = 0;
    return { g, from: home, read: () => frontNow(g, undefined, true).goals.find((x) => name(g, x.to) === 'Orel')! };
  };

  it('one corps takes ground that leads no further, and the page says why the rest stay', () => {
    const { from, read } = pocket(false), x = read();
    expect([x.from, x.go.length, x.stay, x.keep]).toEqual([from.id, 1, 3, 'end']);
    const row = page().sections.flatMap((q) => q.rows).find((r) => r.buttons.some((b) => b.act === `walkin:${x.to}`))!;
    expect(row.lines[0]).toBe(`1 corps from ${from.name} walks in; 3 stay there, since Orel leads no further.`);
  }, 60000);

  it('the whole army goes where the ground opens more of the enemy, but one corps stays in a town that counts', () => {
    const { g, from, read } = pocket(true);
    expect([read().go.length, read().stay]).toEqual([4, 0]);
    for (const mark of [{ vp: 1 }, { cap: true }, { fac: 2 }]) {
      Object.assign(from, { vp: 0, cap: false, fac: 0 }, mark);
      expect([read().go.length, read().stay, read().keep]).toEqual([3, 1, 'guard']);
    }
    // (Where another of his stands there already, nobody more is kept.)
    addCorps(g, 'SOV', 'One that stays', 'inf', 1, from.id, {}).ap = 0;
    expect(read().go.length).toBe(4);
  }, 90000);
});

describe('what came of it', () => {
  it('names what was taken, and who was there after all', () => {
    const g = open((x) => { for (const n of HOLES) clear(x, n); });
    const orel = at(g, 'Orel').id;
    const did = walkIn(g, 'all', (ids, to) => (to === orel ? { fell: false, stands: 'garrison', marched: ids.length, note: 'A garrison holds Orel against you.' } : { fell: true, stands: '', marched: ids.length, note: '' }));
    expect(did.ok).toBe(true);
    expect(did.note).toMatch(/^\d provinces taken: .*\. Somebody was there after all\. A garrison holds Orel against you\.$/);
  }, 60000);
});

describe("the chief's list", () => {
  it('opens the page where two provinces or more lie open, and keeps the old row for one', () => {
    const g = open((x) => { for (const n of HOLES) clear(x, n); });
    const n = frontNow(g).goals.length;
    expect(n).toBeGreaterThanOrEqual(2);
    const row = (TC().view() as Did['view']).todo.find((r) => r.k === 'page:moves' && !/REAR/.test(r.t))!;
    expect(row.t).toBe(`${n} PROVINCES LIE OPEN`);
    expect(row.tip).toContain('Click to open MOVE THE ARMY');
    open();
    expect((TC().view() as Did['view']).todo.some((r) => / LIE OPEN$/.test(r.t))).toBe(false);
  }, 60000);

  it('counts what the press takes and, of what it leaves to him, only his own towns and works: a standing chore while those are all', () => {
    const g = open((x) => { for (const n of HOLES) clear(x, n); }), f = frontNow(g);
    // (Britain, May 1940 to January 1942: the row stood in 16 of 21 months, in 9 of them with nothing for the button.)
    const now = openGroundRow(g, f)!, own = g.regions[f.goals[0].to];
    expect(now.cls).toBeUndefined();
    const was = own.owner;
    own.owner = g.human!;
    // (The campaign playtest of 25 December 2026, its fourth round: 14 to 19 months running for Gedaref, Tokar and Wajir,
    // three empty deserts of his own that no press would walk into.)
    const none = { ...f, goals: f.goals.map((x) => ({ ...x, risky: true })) };
    Object.assign(own, { vp: 0, fac: 0, cap: false });
    expect(openGroundRow(g, none)).toBeNull();
    own.vp = 1;
    const one = openGroundRow(g, none)!;
    expect(one).toMatchObject({ t: 'A PROVINCE LIES OPEN', cls: 'open', offer: false, said: 'a province lies open (MOVE THE ARMY)' });
    expect(one.tip).toBe(`Nobody is seen at ${own.name}, beside an army of yours that can still move. Click to open MOVE THE ARMY: your staff would not walk into it unasked, and says why.`);
    // What the press takes counts whoever's it is, and one such makes it news again.
    const mixed = openGroundRow(g, { ...none, goals: none.goals.map((x, i) => (i === 1 ? { ...x, risky: false } : x)) })!;
    expect([mixed.t, mixed.cls]).toEqual(['2 PROVINCES LIE OPEN', undefined]);
    own.owner = 'GER';
    expect(openGroundRow(g, none)).toBeNull();
    own.owner = was;
  }, 60000);

  it('takes the harbour beside an army that no supplies reach before anything else, and sends that army nowhere else', () => {
    // Britain, November 1940: three corps ashore in a province of France without a harbour, an empty one with a harbour and other empty ground beside it.
    TC().load(read('Tools/map_feel/feel3-uk-nov1940.save.json')); TC().r2Ship(SHIP);
    const g = game();
    const foes = (r: Region): Region[] => r.nb.map((k) => g.regions[k]).filter((x) => x.ctrl === 'GER' && x.nb.every((k) => g.regions[k].ctrl === 'GER' || k === r.id));
    const from = g.regions.find((r) => r.ctrl === 'GER' && r.owner === 'FRA' && !r.port && !r.nb.some((k) => g.regions[k].ctrl !== 'GER') && foes(r).some((x) => x.port) && foes(r).some((x) => !x.port))!;
    const ring = new Set([from.id, ...from.nb, ...from.nb.flatMap((k) => g.regions[k].nb)]);
    for (const id of ring) for (const c of [...g.regions[id].units, ...(g.regions[id].garr ?? [])]) removeCorps(g, c);
    from.ctrl = 'UK';
    for (const n of ['I', 'II', 'III']) addCorps(g, 'UK', `${n} Beach Corps`, 'inf', 3, from.id, {});
    computeSupply(g);
    const of = (f: ReturnType<typeof frontNow>) => ({ goals: f.goals.filter((x) => x.from === from.id), left: f.left.filter((x) => x.from === from.id) });
    for (const c of from.units) c.supplied = true;
    const fed = of(frontNow(g, undefined, true)), docks = from.nb.filter((k) => g.regions[k].port && g.regions[k].ctrl === 'GER');
    expect(fed.goals.length).toBeGreaterThan(1);
    expect(fed.goals.some((x) => x.quay)).toBe(false);
    expect(fed.left.some((x) => x.why === 'quay')).toBe(false);
    for (const c of from.units) c.supplied = false;
    const dry = frontNow(g, undefined, true), his = of(dry);
    expect(his.goals.length).toBeGreaterThan(0);
    for (const x of his.goals) { expect(docks).toContain(x.to); expect(x.quay).toBe(true); }
    expect(dry.goals[0].quay).toBe(true);
    expect(his.left.filter((x) => x.why === 'quay').length).toBeGreaterThan(0);
    for (const x of his.left) expect(['quay', 'supplies', 'town']).toContain(x.why);
  }, 60000);
});
