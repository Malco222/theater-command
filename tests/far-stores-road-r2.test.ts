// Release 2: how far stores travel by road beyond Europe (src/campaign/cutoff.ts). Italy's army in Ethiopia, which no
// ship could reach, used to be fed as far as South Africa: across the Sahara from Tripoli, or from depots that never
// ran down. Now a road past the last railway carries stores three provinces, and a depot nothing refills feeds two.
import { vi, beforeAll, describe, expect, it } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });
import { CUTOFF, trimRoads } from '../src/campaign/cutoff';
import { atWar, computeSupply, pastStores, setWar, storesEnd } from '../src/campaign/game';
import { loadGame } from '../src/campaign/save';
import type { Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
let base: Game;
beforeAll(() => {
  TC().start({ human: 'JAP', view: 'grand', seed: 7, world: true, ship: [] });
  base = loadGame((TC().save() as { text: string }).text)! as Game;
}, 180000);

/** The war of June 1940 in East Africa, laid by hand: Italy against Britain, with `held` in Italian hands. */
const war = (held: string[], human = 'JAP'): Game => {
  const g = structuredClone(base);
  g.human = human;
  if (!atWar(g, 'ITA', 'UK')) setWar(g, 'ITA', 'UK');
  for (const n of held) g.byName[n].ctrl = 'ITA';
  computeSupply(g);
  return g;
};
const fed = (g: Game, nat: string, n: string): boolean => !!g.supply[nat][g.byName[n].id];

/** A line of provinces 0, 1, 2 ... joined end to end. */
const line = (n: number): Region[] => Array.from({ length: n }, (_, i) => ({ id: i, nb: [i - 1, i + 1].filter((j) => j >= 0 && j < n) }) as unknown as Region);
const fedOn = (ok: Uint8Array): number => ok.reduce((n, v) => n + (v ? 1 : 0), 0);

describe('how far a road carries stores', () => {
  const drawn = (n: number): Uint8Array => { const ok = new Uint8Array(n).fill(1); ok[0] = 2; return ok; };
  it('goes three provinces past a source of supply, and two past a depot nothing refills', () => {
    expect([CUTOFF.road, CUTOFF.depot]).toEqual([3, 2]);
    const a = drawn(12); trimRoads(line(12), a, [0], [], () => true, () => []);
    expect(fedOn(a)).toBe(4);
    const b = drawn(12); trimRoads(line(12), b, [0], [0], () => true, () => []);
    expect(fedOn(b)).toBe(3);
  });
  it('counts nothing for the railway that runs on from the source, and a road for one that begins at the end of a road', () => {
    const track = (from: number, to: number) => (r: number): number[] => [r - 1, r + 1].filter((j) => Math.min(r, j) >= from && Math.max(r, j) <= to);
    const a = drawn(12); trimRoads(line(12), a, [0], [], () => true, track(0, 5));
    expect(fedOn(a)).toBe(9);
    const b = drawn(12); trimRoads(line(12), b, [0], [], () => true, track(2, 8));
    expect(fedOn(b)).toBe(4);
  });
  it('leaves ground alone where roads are not counted: Europe, and a country at home', () => {
    const a = drawn(12); trimRoads(line(12), a, [0], [], () => false, () => []);
    expect(fedOn(a)).toBe(12);
  });
  it('fills a depot again once a road from a true source reaches it', () => {
    const far = drawn(12); far[5] = 2; trimRoads(line(12), far, [0, 5], [5], () => true, () => []);
    expect([...far].map((v) => (v ? 1 : 0)).join('')).toBe('111111110000');
    const near = drawn(12); near[3] = 2; trimRoads(line(12), near, [0, 3], [3], () => true, () => []);
    expect([...near].map((v) => (v ? 1 : 0)).join('')).toBe('111100000000');
  });
});

describe('Italian East Africa on the whole world', () => {
  const south = ['Juba', 'Lodwar', 'Kisumu', 'Mwanza', 'Nairobi', 'Garissa', 'Mombasa', 'Tabora', 'Sumbawanga', 'Mbeya', 'Mzimba', 'Ndola', 'Lusaka'];
  it('feeds its army beside its depots and not in Rhodesia', () => {
    const g = war(south);
    for (const n of ['Addis Ababa', 'Asmara', 'Mogadishu', 'Juba', 'Lodwar', 'Garissa']) expect(fed(g, 'ITA', n), n).toBe(true);
    for (const n of ['Tabora', 'Mbeya', 'Ndola', 'Lusaka']) expect(fed(g, 'ITA', n), n).toBe(false);
  });
  it('is not fed across the Sahara', () => {
    const g = war(['Faya-Largeau', 'El Fasher', 'El Obeid', 'Malakal', 'Gambela', ...south]);
    expect(fed(g, 'ITA', 'Lusaka')).toBe(false);
    expect(fed(g, 'ITA', 'Tabora')).toBe(false);
  });
  it('is fed over any distance the railways of a side with open ports run', () => {
    const g = war([]);
    for (const n of ['Nairobi', 'Kampala', 'Khartoum', 'Lusaka', 'Salisbury']) expect(fed(g, 'UK', n), n).toBe(true);
  });
  it('a computer staff does not march where its stores end; the player may, and is told', () => {
    const g = war([]);
    const kampala = g.byName.Kampala, garissa = g.byName.Garissa;
    expect(pastStores(g, 'ITA', kampala)).toBe(true);
    expect(pastStores(g, 'ITA', garissa)).toBe(false);
    expect(pastStores(g, 'UK', g.byName['Addis Ababa'])).toBe(false);
    g.human = 'ITA';
    expect(pastStores(g, 'ITA', kampala)).toBe(false);
    expect(storesEnd(g, 'ITA', kampala)).toBe(true);
  });
  it('bars no landing: a harbour the ships can reach is a source of its own', () => {
    const g = war([]);
    setWar(g, 'JAP', 'UK'); setWar(g, 'JAP', 'USA'); g.human = 'ITA'; computeSupply(g);
    for (const n of ['Manila', 'Rangoon', 'Singapore', 'Batavia', 'Wake', 'Guam']) expect(pastStores(g, 'JAP', g.byName[n]), n).toBe(false);
    expect(g.regions.filter((r) => /^(Kota Bharu|Lingayen|Legaspi|Kuching|Lae)$/.test(r.name) && pastStores(g, 'JAP', r)).map((r) => r.name)).toEqual([]);
  });
});
