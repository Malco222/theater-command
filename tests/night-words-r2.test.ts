// Three sentences that sent a first-time player the wrong way (the newcomer's night of 26 December 2026): help for a town that
// has no room for one corps more, an alliance with a country the League can't take in yet, and one fleet named twice.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { layAim, aimView } from '../src/campaign/aims';
import { helpTo } from '../src/campaign/danger';
import { addCorps, computeSupply, ensureSupply, hasRoom, setWar } from '../src/campaign/game';
import { fleetsNamed } from '../src/campaign/navy';
import { loadGame } from '../src/campaign/save';
import type { Corps, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const SHIP: string[] = [];
const cpp: string = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8');
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const clear = (g: Game, r: Region): void => { const gone = new Set<Corps>([...r.units, ...(r.garr ?? [])]); for (const c of gone) c.dead = true; g.corps = g.corps.filter((c) => !gone.has(c)); r.units = []; r.garr = []; };

/** Poland with a German army at Lodz, one Polish corps at Lublin and this many in Warsaw. */
function poland(inWarsaw: number): Game {
  TC().start({ human: 'POL', from: 1, view: 'grand', seed: 7, world: true, quick: true });
  const g = loadGame((TC().save() as { text: string }).text)! as Game;
  for (const r of g.regions) if (r.ctrl === 'POL' || r.name === 'Lodz') clear(g, r);
  g.byName.Lodz.ctrl = 'GER';
  addCorps(g, 'GER', 'Test army', 'inf', 4, 'Lodz', {});
  addCorps(g, 'POL', 'Lublin corps', 'inf', 3, 'Lublin', {});
  for (let i = 1; i <= inWarsaw; i++) addCorps(g, 'POL', `Warsaw corps ${i}`, 'inf', 3, 'Warsaw', {});
  computeSupply(g);
  return g;
}

describe('words that look at what they ask for', () => {
  it('help goes to the threatened town, and to the ground beside it once the town is full', () => {
    const all = (g: Game): Uint8Array => new Uint8Array(g.regions.length).fill(2);
    const roomy = poland(0), w = roomy.byName.Warsaw.id;
    const straight = helpTo(roomy, 'POL', w, [w], all(roomy));
    expect(roomy.regions[straight!.region].name).toBe('Lublin');
    expect(straight!.to).toBe(w);
    let n = 1;
    let full = poland(n);
    while (n < 9 && hasRoom(full, full.byName.Warsaw, full.corps.find((c) => c.name === 'Lublin corps')!)) full = poland(++n);
    expect(n).toBeLessThan(9);
    const beside = helpTo(full, 'POL', w, [w], all(full));
    expect(full.regions[beside!.region].name).toBe('Lublin');
    expect(beside!.to).not.toBe(w);
    expect(full.regions[w].nb).toContain(beside!.to);
  });

  it('an alliance with a country at war waits for the end of that war', () => {
    TC().start({ human: 'SWE', from: 1, view: 'grand', seed: 7, world: true, quick: true });
    TC().r2Ship(SHIP);
    expect(TC().path('found', 'NOR')).toMatchObject({ ok: true });
    const said = (war: boolean): string => {
      const g = loadGame((TC().save() as { text: string }).text)! as Game;
      if (war) setWar(g, 'SOV', 'FIN');
      ensureSupply(g);
      delete g.flags['aim:open']; g.flags['aim:end'] = 2;
      layAim(g, 'SWE');
      const a = aimView(g, 'SWE') as unknown as Record<string, unknown>;
      expect(a.title).toMatch(/Helsinki/);
      return JSON.stringify(a);
    };
    expect(said(false)).toContain('An alliance with it would do as well: open DIPLOMACY.');
    expect(said(true)).toMatch(/An alliance with it would do as well, once its war with the Soviet Union is over: the League takes in no country that is fighting\./);
  }, 60000);

  it('a fleet hit twice is named once', () => {
    expect(fleetsNamed([{ name: 'Home Fleet' }, { name: 'Mediterranean Fleet' }, { name: 'Mediterranean Fleet' }])).toBe('the Home Fleet and the Mediterranean Fleet');
  });
});
