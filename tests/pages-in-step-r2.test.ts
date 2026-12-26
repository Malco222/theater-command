// WHAT A LOAD CHANGED (release 2; the player who tries to break the game, 26 December 2026): every page read after a press,
// and again after a save and a load of the same moment, must say the same. Three did not. ORDER AGAIN stood after a load and
// went at the first order; a load in the middle of a month forgot what he had bought in it; and the list named a front's
// attacks and the corps that wait for ships as his month opened, while the page beside it had read them again.
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { addCorps, computeSupply } from '../src/campaign/game';
import { reservesOf } from '../src/campaign/reserves';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { attackHalf, attacksRow } from '../unreal/TheaterCommand/Rules/moves-attacks';

type Any = Record<string, (...a: unknown[]) => any>;
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; });
const tree = (name: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${name}`, import.meta.url), 'utf8') as string;
const read = (name: string): string => tree(`Tools/map_feel/${name}.save.json`);
const SHIP: string[] = [];
for (const m of tree('Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const text = (): string => TC().save().text;
const war = (): Game => loadGame(text())!;
const change = (make: (g: Game) => void): void => { const g = war(); make(g); TC().load(saveGame(g)); };
const again = (): { when: string; text: string } | null => TC().homeFront().again;
const offer = (key: string): string => TC().homeFront().raise.find((x: { key: string }) => x.key === key).act;

describe('a page says the same before and after a load', () => {
  it('ORDER AGAIN still stands after the first order of a month that was loaded', () => {
    TC().start({ human: 'GER', seed: 3, view: 'grand' });
    expect(TC().act(offer('corps:eng')).ok).toBe(true);
    TC().endMonth();
    TC().load(text());
    const stood = again()!;
    expect(stood.text).toBe('As in September 1939: 1 engineer corps.');
    expect(TC().act(offer('air:ftr')).ok).toBe(true);
    expect(again()?.text).toBe(stood.text);
    TC().load(text());
    expect(again()?.text).toBe(stood.text);
  });

  it('what was bought this month stays bought in a war loaded before it ends', () => {
    const months = (loads: boolean): string[] => {
      TC().start({ human: 'GER', seed: 5, view: 'grand' });
      change((g) => { g.nations.GER.pp = 200; });
      const told: string[] = [];
      for (let k = 0; k < 6; k++) {
        // (He builds in his towns until a quarter of what the month opened with is spent: the treasury falls, and lies idle no month.)
        const opened = war().nations.GER.pp;
        for (let n = 0; n < 40 && war().nations.GER.pp > opened * 0.75; n++) {
          const best = TC().page('home').home.towns.map((t: any) => t.best).find((b: any) => b?.ok && b.act.startsWith('civic:'));
          if (!best || !TC().act(best.act).ok) break;
        }
        if (loads) TC().load(text());
        TC().endMonth();
        told.push(TC().view().todo.find((r: any) => r.t === 'MONEY LIES IDLE')?.tip ?? '-');
      }
      return told;
    };
    const straight = months(false);
    expect(months(true)).toEqual(straight);
    expect(straight).toEqual(['-', '-', '-', '-', '-', '-']);
  });

  it('and a load alone counts nothing as bought', () => {
    TC().start({ human: 'ROM', seed: 7, view: 'grand' });
    change((g) => { g.nations.ROM.pp = 50; });
    for (let k = 0; k < 3; k++) TC().endMonth();
    const row = (): string => TC().view().todo.find((r: any) => r.t === 'MONEY LIES IDLE')?.tip;
    const said = row();
    expect(said).toMatch(/lies idle/);
    TC().load(text());
    expect(row()).toBe(said);
  });

  it('the list says what the page showed last: the front as his month opened, until the page has read it again', () => {
    TC().load(read('feel3-sov-dec1941')); TC().r2Ship(SHIP);
    const g = war(), tikhvin = g.regions.find((r) => r.name === 'Tikhvin')!, said = (): string => attacksRow(g, true)!.tip;
    expect(said()).toContain('Tikhvin');
    for (let i = 0; i < 4; i++) addCorps(g, 'GER', `Test wall ${i}`, 'inf', 3, tikhvin.name, {});
    computeSupply(g);
    expect(said()).toContain('Tikhvin');
    attackHalf(g, true);
    expect(said()).not.toContain('Tikhvin');
    expect(said()).toContain('Viipuri');
  }, 120000);

  it('who may leave a coast is asked again when a fleet of his is ordered somewhere else', () => {
    TC().load(read('feel7-usa-sep1943')); TC().r2Ship(SHIP);
    const g = war(), was = reservesOf(g)!;
    expect(reservesOf(g)).toBe(was);
    const fleet = g.fleets.find((f) => f.nat === 'USA' && f.stance !== 'port')!;
    fleet.stance = 'port';
    expect(reservesOf(g)).not.toBe(was);
  }, 120000);
});
