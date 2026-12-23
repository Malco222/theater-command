// The four campaign orders of 23 December 2026 on the whole-world map (radio silence, escape lines, under the storm,
// bread trains). They were written and tested on the map of Europe; these are the faults that four played wars in the
// Pacific turned up (Japan twice, the United States, China), and that each order works out there at all.
import { vi, beforeAll, describe, expect, it } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { BREAD, byShip, hungerOf, hungryNeutrals, setBread, waysOpen } from '../src/campaign/bread';
import { openLine, setEscapeRule } from '../src/campaign/escapelines';
import { peopleOf } from '../src/campaign/game';
import { loadGame } from '../src/campaign/save';
import type { Agent, Game } from '../src/campaign/types';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const RULES = ['stafffogrule', 'weatherrule', 'silencerule', 'escaperule', 'stormwaitrule', 'breadrule'];
let japan = '', america = '';
beforeAll(() => {
  const start = (human: string): string => { TC().start({ human, view: 'grand', seed: 7, world: true, ship: RULES }); TC().r2Ship(RULES); return (TC().save() as { text: string }).text; };
  america = start('USA'); japan = start('JAP');
}, 240000);
const war = (text: string): Game => loadGame(text)! as Game;

describe('radio silence and the storm', () => {
  it('are offered to Japan\'s armies in China, and the order is taken', () => {
    TC().load(japan);
    const v = TC().view(), at = v.quietAt.filter((x: any) => x.ok && !x.quiet);
    expect(at.length).toBeGreaterThan(3);
    const done = TC().act(at[0].act);
    expect(done.ok).toBe(true);
    expect(done.note).toMatch(/off the air: .* corps?, until November 1939 or its first attack\.$/);
    const g = war((TC().save() as { text: string }).text);
    const army = g.corps.filter((c) => c.nat === 'JAP' && !c.dead);
    const waits = army.flatMap((c) => g.regions[c.reg].nb.filter((j) => g.regions[j].ctrl === 'CHN').map((j) => TC().previewAttack([c.id], j)?.wait)).filter(Boolean);
    expect(waits.length).toBeGreaterThan(3);
    expect(waits.some((w: any) => /of a storm over (North China and Korea|South China|Manchuria and Mongolia) within/.test(w.text))).toBe(true);
  });
});

describe('an escape line', () => {
  it('in a colony is kept by its own people, not by its ruler\'s', () => {
    const g = war(america), at = (name: string) => g.byName[name];
    for (const name of ['Manila', 'Batavia', 'Rangoon', 'Hanoi']) expect(peopleOf(g, at(name)), name).toBe('local');
    expect([peopleOf(g, at('Warsaw')), peopleOf(g, at('Nanking')), peopleOf(g, at('Bangkok'))]).toEqual(['Polish', 'Chinese', g.nations.THA.adj]);
    setEscapeRule(g, true);
    const r = at('Manila');
    r.ctrl = 'JAP'; g.nations.USA.pp = 20;
    if (!g.nations.USA.atWar.includes('JAP')) { g.nations.USA.atWar.push('JAP'); g.nations.JAP.atWar.push('USA'); }
    const a = { id: g.intel.next++, nat: 'USA', name: 'Heron', xp: 0, reg: r.id, ready: g.turn, mission: 'watch', born: g.turn } as unknown as Agent;
    g.intel.agents.push(a);
    expect(openLine(g, 'USA', a.id)).toBe(true);
    expect(JSON.stringify(g.intel)).toMatch(/at Manila: local families hide your airmen/);
  });
});

describe('bread', () => {
  it('goes to no country of the far side that feeds itself, whoever shuts its ways', () => {
    const g = war(japan); setBread(g, true);
    // Every country round them at war, and every sea shut or not: Thailand grows rice to sell, Mongolia lives off its herds.
    for (const n of Object.values(g.nations)) if (!['THA', 'MGL', 'AFG', 'TIB', 'URU', 'PAR'].includes(n.id) && !n.atWar.length) n.atWar.push('GER');
    for (const id of ['THA', 'MGL', 'AFG', 'TIB', 'URU', 'PAR']) expect(hungerOf(g, id), id).toBeLessThan(BREAD.hungry);
    expect(waysOpen(g, 'MGL').open).toBeCloseTo(BREAD.through);
    expect(hungryNeutrals(g, 'JAP').map((x) => x.nat)).not.toContain('MGL');
    // (Every country that can go hungry there has a figure of its own.)
    for (const id of ['THA', 'MGL', 'AFG', 'TIB', 'SAU', 'YEM', 'LBR', 'COL', 'URU', 'PAR']) expect(BREAD.needs[id], id).toBeDefined();
  });
  it('goes by ship over the sea and by train over land', () => {
    const g = war(japan); setBread(g, true);
    // Peiping lies on the railway from Japan's own Korea; an atoll of the Marshalls on none.
    expect(byShip(g, 'JAP', g.byName.Peiping.id)).toBe(false);
    const atoll = g.byName.Kwajalein;
    atoll.ctrl = 'USA';
    expect(byShip(g, 'USA', atoll.id)).toBe(true);
    expect(byShip(g, 'USA', 'IRL')).toBe(true);
  });
});
