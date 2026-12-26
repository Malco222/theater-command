// A directive already met (government.ts progressOf, `met`): Germany of March 1941 had marched into Lille, and its list
// said "A DIRECTIVE IS DUE NEXT MONTH: Take Lille. Lille is held by Germany." (Read in the saves of the second night of
// whole campaigns, 26 December 2026.) Read through the 3D game's own doorway.
import { expect, it, vi } from 'vitest';
vi.hoisted(() => { (globalThis as Record<string, unknown>).TC_FAR = 1; });
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { govMonth, govOf, government } from '../src/campaign/government';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';

type Bridge = Record<string, (...args: unknown[]) => unknown>;
const TC = (): Bridge => (globalThis as unknown as { TC: Bridge }).TC;

it('says that the town is his, and is no longer due', () => {
  const door = TC().starts() as { level: string; depth: string; history: string };
  TC().start({ human: 'GER', view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, history: door.history, ship: [] });
  const g = loadGame((TC().save() as { text: string }).text) as Game, st = govOf(g, 'GER')!, town = g.byName['Warsaw'];
  st.dir = { id: g.turn - 1, nat: 'GER', kind: 'take', from: 'GER', region: town.id, title: 'Take Warsaw', text: 'Take Warsaw.', due: g.turn + 1, capital: 5, money: 0 } as unknown as typeof st.dir;
  const shown = (): { met: boolean; progress: string } => government(g, 'GER')!.directive!;
  const due = (): boolean => { TC().load(saveGame(g)); return (TC().view() as { todo: { t: string }[] }).todo.some((r) => /^A DIRECTIVE IS DUE/.test(r.t)); };
  expect(shown()).toMatchObject({ met: false, progress: 'Warsaw is held by Poland.' });
  expect(due()).toBe(true);
  town.ctrl = 'GER';
  expect(shown()).toMatchObject({ met: true, progress: 'Warsaw is in your hands: the directive is met as the month ends.' });
  expect(due()).toBe(false);
  govMonth(g, 'GER');
  expect(st.dir).toBeUndefined();
}, 120000);
