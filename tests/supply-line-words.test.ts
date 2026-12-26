// The words of a stretched supply line on an attack's card must be true to the ground (the Japan playtest of 15
// December 2026, finding 3: a Japanese attack in China read "Stretched over 3 regions of Soviet railway"). The wide
// gauge is the Soviet Union's alone, so only its ground speaks of Soviet railway and of the track being relaid; on any
// other owner's ground that takes the long line (China's, ruling 221 L) the card names the country and its poor roads.
// China is not on main's chart, so Poland stands in for it, as in china-stop3-221.test.ts. Words only: no number moves.
import { afterEach, describe, expect, it } from 'vitest';
import { EASTERN, addCorps, assess, computeSupply, createGame, lineStrength, removeCorps, setWar } from '../src/campaign/game';
import { startOpen } from '../src/campaign/staff';
import type { Game, Region } from '../src/campaign/types';

const E = EASTERN as unknown as Record<string, unknown>;
const KEYS = ['lineOwners', 'lineStops'] as const;
const kept: Partial<Record<(typeof KEYS)[number], unknown>> = {};
for (const k of KEYS) kept[k] = E[k];
afterEach(() => { for (const k of KEYS) { if (kept[k] === undefined) delete E[k]; else E[k] = kept[k]; } });

const at = (g: Game, name: string): Region => g.byName[name];
const fresh = (g: Game): void => { g.supplyDirty = true; computeSupply(g); };
const supplyLine = (g: Game, att: ReturnType<typeof addCorps>, target: string) => assess(g, [att], at(g, target)).lines.find((l) => l.label === 'Supply line');

describe('the supply line in words', () => {
  it("on another country's ground that takes the long line: its name and its poor roads, never Soviet railway", () => {
    E.lineOwners = ['POL']; E.lineStops = [3, 4, 5];
    const g = startOpen(createGame(2, null));
    for (const r of g.regions) if (r.owner === 'POL' && !['Volhynia', 'Polesie', 'Wilno'].includes(r.name)) { r.ctrl = 'GER'; r.since = g.turn; }
    for (const c of g.corps.filter((c) => c.nat === 'POL' && g.regions[c.reg].ctrl !== 'POL')) removeCorps(g, c);
    fresh(g);
    const c = addCorps(g, 'GER', 'Spearhead', 'inf', 2, 'Lublin', {});
    fresh(g);
    expect(lineStrength(g, c).mul).toBeLessThan(1);
    const line = supplyLine(g, c, 'Volhynia')!;
    expect(line.value).toMatch(/^Stretched over \d+ provinces of poor roads and broken railway in Poland$/);
    expect(line.effect).toMatch(/until the roads and railways behind are mended$/);
    expect(`${line.value} ${line.effect}`).not.toMatch(/Soviet|relaid/);
  });

  it('on Soviet ground: the Soviet railway, as before', () => {
    const g = startOpen(createGame(2, null));
    setWar(g, 'GER', 'SOV');
    // Germany holds a deep wedge of the Soviet west, taken this month.
    const moscow = at(g, 'Moscow');
    const sov = g.regions.filter((r) => r.owner === 'SOV' && r.x < moscow.x);
    for (const r of [...sov, ...g.regions.filter((r) => r.owner === 'POL')]) { r.ctrl = 'GER'; r.since = g.turn; }
    for (const c of g.corps.filter((c) => (c.nat === 'SOV' || c.nat === 'POL') && g.regions[c.reg].ctrl === 'GER')) removeCorps(g, c);
    fresh(g);
    const deep = sov.filter((r) => r.ctrl === 'GER' && r.nb.some((j) => g.regions[j].ctrl === 'SOV')).sort((a, b) => (g.reach.GER[b.id] ?? 0) - (g.reach.GER[a.id] ?? 0))[0];
    const c = addCorps(g, 'GER', 'Spearhead', 'inf', 2, deep.id, {});
    fresh(g);
    expect(lineStrength(g, c).mul).toBeLessThan(1);
    const target = g.regions[deep.nb.find((j) => g.regions[j].ctrl === 'SOV')!];
    const line = supplyLine(g, c, target.name)!;
    expect(line.value).toMatch(/provinces of Soviet railway$/);
    expect(line.effect).toMatch(/until the track behind is relaid$/);
  });
});
