// What the player promised an ally at the war table, and the one-press buttons of MOVE THE ARMY (src/campaign/promised.ts;
// release 2, the war meetings of 25 December 2026). A press orders many corps at once: it must not march away the troops he
// promised, nor throw an attack in a month before the one he promised it for. One row or one corps is his own call.
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { addCorps, computeSupply, hostileUnits, removeCorps } from '../src/campaign/game';
import { shoresNow } from '../src/campaign/goodshores';
import { attacksNow, type GoodAttack } from '../src/campaign/goodattacks';
import { marchOf } from '../src/campaign/marches';
import { council, monthName } from '../src/campaign/meeting';
import { frontNow } from '../src/campaign/openground';
import { boundBy, unmet, vowOf } from '../src/campaign/promised';
import { reservesOf } from '../src/campaign/reserves';
import { loadGame, saveGame } from '../src/campaign/save';
import { planJoins } from '../src/campaign/smallcorps';
import type { Corps, Game, Pledge } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Button { label: string; act: string; ok: boolean; tip: string }
interface Page { headline: string; top: Button[]; sections: { heading: string; text: string; rows: { title: string; lines: string[]; tones?: string[]; buttons: Button[] }[] }[] }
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

function open(name: string, change: (g: Game) => void = () => {}, ship = SHIP): Game {
  TC().load(read(`Tools/map_feel/${name}.save.json`));
  TC().r2Ship(ship);
  const g = game(); change(g); computeSupply(g);
  TC().load(saveGame(g)); TC().r2Ship(ship);
  return game();
}
/** His word, as the war table writes it down. */
const word = (g: Game, v: Partial<Pledge> & Pick<Pledge, 'kind' | 'to' | 'at'>, on = true): void => {
  if (on) g.flags.warmeeting = 1;
  council(g).pledges.push({ id: council(g).next++, by: g.human!, deal: 1, made: g.turn, first: g.turn, last: g.turn + 3, ...v });
};
const SOV = 'feel3-sov-dec1941';
const byId = (g: Game, id: number): Corps => g.corps.find((c) => c.id === id)!;
/** The first sure attack of the page, and the province most of it comes from. */
const first = (g: Game): { x: GoodAttack; from: number; ids: number[] } => {
  const x = attacksNow(g).find((y) => y.sure && y.what === 'attack')!;
  return { x, from: x.from[0], ids: x.corps.filter((id) => byId(g, id).reg === x.from[0]) };
};
const row = (g: Game, x: { at: number }) => page().sections.find((s) => s.heading.startsWith('ATTACKS WORTH MAKING'))!.rows.find((r) => r.buttons.some((b) => b.act === `strike:a${x.at}`));

describe('troops he promised an ally', () => {
  it('are left out of the attacks worth making, as many as he promised and no more', () => {
    const { from } = first(open(SOV)), g0 = game(), stand = g0.regions[from].units.filter((c) => !c.dead && c.nat === 'SOV' && c.kind !== 'fort');
    expect(stand.length).toBeGreaterThan(1);
    const g = open(SOV, (s) => word(s, { kind: 'hold', to: 'UK', at: from, n: stand.length }));
    const bound = boundBy(g);
    expect([...bound.keys()].sort()).toEqual(stand.map((c) => c.id).sort());
    const sent = new Set(attacksNow(g).flatMap((x) => x.corps));
    expect([...bound.keys()].some((id) => sent.has(id))).toBe(false);
    expect(act('strike:all').ok).toBe(true);
    act('moves:take'); act('moves:send');
    const h = game();
    for (const id of bound.keys()) expect([id, byId(h, id).reg, marchOf(h, byId(h, id))]).toEqual([id, from, -1]);

    const one = open(SOV, (s) => word(s, { kind: 'hold', to: 'UK', at: from, n: 1 }));
    expect(boundBy(one).size).toBe(1);
    // (The lightest of them: the strong ones stay free.)
    const id = [...boundBy(one).keys()][0], c = byId(one, id);
    expect(stand.every((x) => x.divs * x.str >= c.divs * c.str - 1e-9)).toBe(true);
  });

  it('stay in the rear too, and the page says why', () => {
    const plain = open(SOV), waiting = reservesOf(plain)!.waiting, at = waiting[0].reg, all = waiting.filter((c) => c.reg === at).map((c) => c.id);
    const n = plain.regions[at].units.filter((c) => !c.dead && c.nat === 'SOV' && c.kind !== 'fort').length;
    const g = open(SOV, (s) => word(s, { kind: 'hold', to: 'UK', at, n }));
    const stays = reservesOf(g)!.stays.filter((s) => s.why === 'promise');
    expect(stays.flatMap((s) => s.corps.map((c) => c.id))).toEqual(expect.arrayContaining(all));
    expect(page().sections.flatMap((s) => [s.text, ...s.rows.flatMap((r) => [r.title, ...r.lines])]).join('\n')).toMatch(/\d+ corps stays? where you promised an ally troops: /);
    act('moves:send');
    const h = game();
    for (const id of all) expect([byId(h, id).reg, marchOf(h, byId(h, id))]).toEqual([at, -1]);
  });

  it('are not joined into bigger corps before his ally has counted them', () => {
    const set = (v?: (s: Game) => void) => open('feel3-uk-nov1940', (s) => {
      const at = s.byName['El Alamein'];
      for (const c of [...at.units]) if (c.nat === 'UK') removeCorps(s, c);
      for (let i = 0; i < 5; i++) addCorps(s, 'UK', `Alamein ${i + 1}`, 'inf', 1, at.id, {});
      v?.(s);
    });
    const at = set().byName['El Alamein'].id;
    const joined = (g: Game): boolean => planJoins(g, reservesOf(g)).some((j) => j.region === at);
    expect(joined(game())).toBe(true);
    const ally = Object.keys(game().nations).find((n) => n !== 'UK' && game().nations[n].alive)!;
    const waits = set((s) => word(s, { kind: 'hold', to: ally, at, n: 3 }));
    expect([...unmet(waits)]).toEqual([at]);
    expect(joined(waits)).toBe(false);
    const counted = set((s) => word(s, { kind: 'hold', to: ally, at, n: 3, met: 1 }));
    expect(unmet(counted).size).toBe(0);
    expect(joined(counted)).toBe(true);
  });
});

describe('an attack he promised an ally', () => {
  it('for a later month is his own call: the press for all leaves it, and its row says why', () => {
    const { x } = first(open(SOV));
    const g = open(SOV, (s) => word(s, { kind: 'strike', to: 'UK', at: x.at, first: s.turn + 2, last: s.turn + 3 }));
    expect(vowOf(g, x.at)!.early).toBe(true);
    const now = attacksNow(g), same = now.find((y) => y.at === x.at)!;
    expect([same.sure, same.corps, same.chance]).toEqual([false, x.corps, x.chance]);
    // (The sure ones still stand first.)
    const n = now.filter((y) => y.sure).length;
    expect(n).toBeGreaterThan(0);
    expect(now.slice(0, n).every((y) => y.sure)).toBe(true);
    const said = row(g, x)!, month = monthName(g.turn + 2);
    expect(said.lines.join(' ')).toContain(`You promised Britain this attack for ${month}. Take the place now, and your word is kept. Be thrown back now, and you still owe it, so it is yours to call.`);
    act('strike:all');
    expect(hostileUnits(game(), game().regions[x.at], 'SOV').length).toBe(x.foes);
    // His own press on the row still orders it.
    open(SOV, (s) => word(s, { kind: 'strike', to: 'UK', at: x.at, first: s.turn + 2, last: s.turn + 3 }));
    expect(act(`strike:a${x.at}`).ok).toBe(true);
  });

  it('whose month has come stands first, and says so', () => {
    const list = attacksNow(open(SOV)).filter((y) => y.sure && y.what === 'attack'), x = list[list.length - 1];
    expect(list.length).toBeGreaterThan(1);
    const g = open(SOV, (s) => word(s, { kind: 'strike', to: 'UK', at: x.at, first: s.turn, last: s.turn + 1 }));
    expect(vowOf(g, x.at)!.early).toBe(false);
    expect([attacksNow(g)[0].at, attacksNow(g)[0].sure]).toEqual([x.at, true]);
    expect(row(g, x)!.lines[0]).toBe(`You promised Britain this attack for ${monthName(g.turn)}.`);
    act('strike:all');
    TC().endMonth();
    expect(council(game()).pledges[0]).toMatchObject({ end: 'kept' });
  });
});

it('with the war meetings off nothing of it is read', () => {
  // (Brian switched them on on 25 December 2026: the shipped list without their row)
  const off = SHIP.filter((id) => id !== 'warmeetingrule');
  expect(off.length).toBe(SHIP.length - 1);
  const plain = open(SOV, undefined, off), { x, from } = first(plain), was = JSON.stringify([attacksNow(plain), page(), frontNow(plain), shoresNow(plain)]);
  const g = open(SOV, (s) => { word(s, { kind: 'hold', to: 'UK', at: from, n: 5 }, false); word(s, { kind: 'strike', to: 'UK', at: x.at, first: s.turn + 2 }, false); }, off);
  expect([boundBy(g).size, unmet(g).size, vowOf(g, x.at)]).toEqual([0, 0, null]);
  expect(JSON.stringify([attacksNow(g), page(), frontNow(g), shoresNow(g)])).toBe(was);
});
