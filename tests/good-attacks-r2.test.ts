// ATTACKS WORTH MAKING (src/campaign/goodattacks.ts, Rules/moves-attacks.ts; the campaign's sixth round of 24 December
// 2026): the page MOVE THE ARMY lists every enemy province and besieged town the player could take this month, with its
// chance, its corps and its price, and one press orders the safe ones. No corps stands in two rows, nothing the page calls
// safe leaves ground open behind it, and an attack is ordered on the odds it has at that moment.
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { addCorps, atWar, computeSupply, hostileUnits } from '../src/campaign/game';
import { SURE, SURE_LOW, attacksNow, readAgain, type GoodAttack } from '../src/campaign/goodattacks';
import { leftEmpty } from '../src/campaign/leftempty';
import { FAIR } from '../src/campaign/openground';
import { loadGame, saveGame } from '../src/campaign/save';
import { attackOutlook, stormOutlook, whyNotStormTown } from '../src/campaign/turn';
import type { Corps, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { attacksRow, forgetOpened } from '../unreal/TheaterCommand/Rules/moves-attacks';

type Call = (...a: unknown[]) => unknown;
interface Button { label: string; act: string; ok: boolean; tip: string }
interface Row { title: string; lines: string[]; buttons: Button[] }
interface Page { headline: string; top: Button[]; sections: { heading: string; text: string; rows: Row[] }[] }
interface Did { ok: boolean; note: string; view: { todo: { k: string; t: string; tip: string }[] } }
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

/** A saved war of the picture steps, as the 3D game opens it. */
function open(name: string, change: (g: Game) => void = () => {}): Game {
  TC().load(read(`Tools/map_feel/${name}.save.json`));
  TC().r2Ship(SHIP);
  const g = game(); change(g); computeSupply(g);
  TC().load(saveGame(g)); TC().r2Ship(SHIP);
  return game();
}
const SOV = 'feel3-sov-dec1941', GER = 'feel4-ger-dec1941';
const byId = (g: Game, ids: number[]): Corps[] => ids.map((id) => g.corps.find((c) => c.id === id)!);
const attacks = (p: Page) => p.sections.find((x) => x.heading.startsWith('ATTACKS WORTH MAKING'));
const all = (p: Page): Button | undefined => p.top.find((b) => b.act === 'strike:all');
const pct = (x: number): number => Math.round(x * 100);

describe('the list of attacks worth making', () => {
  for (const name of [SOV, GER]) {
    it(`${name}: every row can be ordered as it stands, beside all the others`, () => {
      const g = open(name), list = attacksNow(g);
      expect(list.length).toBeGreaterThanOrEqual(4);
      const sent = list.flatMap((x) => x.corps);
      expect(new Set(sent).size).toBe(sent.length); // (no corps in two attacks)
      expect(new Set(list.map((x) => `${x.what}${x.at}`)).size).toBe(list.length);
      for (const x of list) {
        const r = g.regions[x.at], cs = byId(g, x.corps);
        expect(x.chance).toBeGreaterThanOrEqual(FAIR);
        if (x.what === 'attack') {
          expect(hostileUnits(g, r, g.human!).length).toBe(x.foes);
          expect(x.foes).toBeGreaterThan(0);
          for (const c of cs) { expect(r.nb).toContain(c.reg); expect(c.ap).toBeGreaterThan(0); expect(x.from).toContain(c.reg); }
          // The chance on the row is the one the attack's own card gives for the same corps.
          expect(attackOutlook(g, cs, r)!.chance).toBeCloseTo(x.chance, 6);
        } else {
          expect(whyNotStormTown(g, x.at)).toBeNull();
          for (const c of cs) expect(c.reg).toBe(x.at);
          expect(stormOutlook(g, x.at, cs)!.chance).toBeCloseTo(x.chance, 6);
        }
        expect({ ...readAgain(g, x)!, guard: x.guard }).toEqual(x); // (nothing has changed: read again, it is the same attack)
      }
    });

    it(`${name}: what it calls safe is likely, known, and leaves nothing open behind it`, () => {
      const g = open(name), list = attacksNow(g), sure = list.filter((x) => x.sure);
      expect(sure.length).toBeGreaterThanOrEqual(2);
      for (const x of sure) {
        expect(pct(x.chance)).toBeGreaterThanOrEqual(SURE * 100);
        expect(x.lo).toBeGreaterThanOrEqual(SURE_LOW);
        expect(x.report).toBe(false);
        expect(x.bare).toEqual([]);
        if (x.what === 'attack') for (const p of leftEmpty(g, g.human!, byId(g, x.corps), g.regions[x.at]).places) expect(p.stay.length).toBeGreaterThan(0);
      }
      // The safe ones stand first, and each kind the best chance first.
      expect(list.map((x) => x.sure)).toEqual([...sure.map(() => true), ...list.filter((x) => !x.sure).map(() => false)]);
      const falling = (xs: GoodAttack[]): void => { for (let i = 1; i < xs.length; i++) expect(xs[i].chance).toBeLessThanOrEqual(xs[i - 1].chance + 1e-9); };
      expect(sure.length + list.filter((x) => !x.sure).length).toBe(list.length);
      falling(sure);
    });
  }

  it('is empty at peace', () => {
    const g = open(GER);
    g.nations[g.human!].atWar = [];
    expect(attacksNow(g)).toEqual([]);
  });
});

describe('the page MOVE THE ARMY', () => {
  it('shows a row an attack with chance, corps, price and two presses, and says why one is left to him', () => {
    const g = open(SOV), list = attacksNow(g), p = page(), part = attacks(p)!, sure = list.filter((x) => x.sure);
    expect(p.headline).toMatch(new RegExp(`^${list.length} attacks look worth making\\.`));
    expect(p.sections[0]).toBe(part); // (what he would look for first stands first)
    expect(part.rows.length).toBe(Math.min(8, list.length));
    expect(all(p)!.label).toBe(`ATTACK AT ${sure.length} PLACES`);
    expect(p.top[0].act).toBe('strike:all');
    list.forEach((x, i) => {
      const row = part.rows[i], key = `strike:${x.what === 'storm' ? 's' : 'a'}${x.at}`;
      expect(row.title).toMatch(/ {2}\u00B7 {2}(about \d+%|\d+ to \d+%)$/);
      expect(row.title.startsWith('Storm ')).toBe(x.what === 'storm');
      expect(row.lines[0]).toContain(`${x.corps.length} corps`);
      expect(row.buttons.map((b) => b.act)).toEqual([key, `goto:army:${x.from[0]}`]);
      expect(row.lines.some((l) => /yours to call\.$/.test(l))).toBe(!x.sure);
    });
  });

  it('orders one attack from its row, with exactly the corps it names', () => {
    const g = open(SOV), x = attacksNow(g).find((y) => y.what === 'attack' && y.sure)!, sent = new Set(x.corps);
    const before = new Map(g.corps.map((c) => [c.id, c.ap]));
    const did = act(`strike:a${x.at}`), h = game();
    expect(did.ok).toBe(true);
    expect(did.note).toMatch(/It cost you [\d,]+ men/);
    // (Corps that did not go have their month still before them; those that went have used it.)
    for (const c of h.corps) if (!sent.has(c.id) && c.nat === h.human) expect(c.ap).toBe(before.get(c.id));
    for (const c of h.corps) if (sent.has(c.id) && !c.dead) expect(c.ap).toBeLessThan(before.get(c.id)!);
    // The page keeps what it came to for the rest of the month.
    expect(attacks(page())!.text).toContain(did.note.slice(0, 40));
  });

  it('orders every safe one at one press and leaves the rest alone', () => {
    const g = open(GER), list = attacksNow(g), sure = list.filter((x) => x.sure), rest = list.filter((x) => !x.sure);
    expect(rest.length).toBeGreaterThan(0);
    const did = act('strike:all'), h = game();
    expect(did.ok).toBe(true);
    expect(did.note).toMatch(/^\d attacks: /);
    expect(did.note).toMatch(/of your men lost, [\d,]+ of theirs\./);
    const told = (did.note.match(/^(\d) attacks/)?.[1] ?? '0'), left = did.note.match(/Not ordered at (.*?):/);
    expect(Number(told) + (left ? left[1].split(/, | and /).length : 0)).toBe(sure.length);
    for (const x of rest) for (const id of x.corps) { const a = g.corps.find((c) => c.id === id)!, b = h.corps.find((c) => c.id === id)!; expect(b.reg).toBe(a.reg); expect(b.ap).toBe(a.ap); }
  });

  it('answers a press that has gone stale in words, and orders nothing', () => {
    open(SOV);
    const before = (TC().save() as { text: string }).text, did = act('strike:a0');
    expect(did.ok).toBe(false);
    expect(did.note).toMatch(/no longer worth making/);
    expect((TC().save() as { text: string }).text).toBe(before);
  });

  it('has no such part at peace', () => {
    open(GER, (g) => { for (const n of Object.values(g.nations)) { if (n.atWar.includes(g.human!)) n.atWar = n.atWar.filter((x) => x !== g.human); } g.nations[g.human!].atWar = []; });
    const p = page();
    expect(attacks(p)).toBeUndefined();
    expect(all(p)).toBeUndefined();
  });
});

describe("the chief's list", () => {
  const row = (d: Did) => d.view.todo.find((t) => t.t === 'GROUND YOU COULD TAKE THIS MONTH');
  const view = (): Did['view'] => TC().view() as Did['view'];
  it('names the safe attacks of the month, and drops them once they are ordered', () => {
    const g = open(GER), sure = attacksNow(g).filter((x) => x.sure);
    const t = view().todo.find((x) => x.t === 'GROUND YOU COULD TAKE THIS MONTH')!;
    expect(t.k).toBe('page:moves');
    expect(t.tip).toContain('70% or better');
    expect(sure.length).toBeGreaterThan(0);
    expect(row(act('strike:all'))).toBeUndefined();
  });

  it('keeps to the month as it opened, until the war\'s switches are set: then the front is read again', () => {
    const g = open(SOV), vologda = g.regions.find((r) => r.name === 'Vologda')!;
    const said = (): string => attacksRow(g, true)!.tip;
    expect(said()).toContain('Viipuri, Vologda, Uman');
    for (let i = 0; i < 4; i++) addCorps(g, 'GER', `Test wall ${i}`, 'inf', 3, vologda.name, {});
    computeSupply(g);
    expect(attacksNow(g).some((x) => x.at === vologda.id && x.sure)).toBe(false);
    expect(said()).toContain('Vologda');
    forgetOpened();
    expect(said()).not.toContain('Vologda');
    expect(attacksRow(g, false)).toBeNull();
  });

  it('is silent where no attack is safe', () => {
    // Every corps has had its month, and every one that stood round a town is gone from it.
    const g = open(GER, (x) => { for (const c of x.corps) if (c.nat === x.human) { c.ap = 0; if (atWar(x, x.human!, x.regions[c.reg].ctrl)) { x.regions[c.reg].units = x.regions[c.reg].units.filter((u) => u !== c); } } x.corps = x.corps.filter((c) => !(c.nat === x.human && atWar(x, x.human!, x.regions[c.reg].ctrl))); });
    expect(attacksNow(g)).toEqual([]);
    expect(view().todo.some((x) => x.t === 'GROUND YOU COULD TAKE THIS MONTH')).toBe(false);
    expect(all(page())).toBeUndefined();
  });
});
