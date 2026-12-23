// Release 2: how far stores travel by road beyond Europe (src/campaign/cutoff.ts). Italy's army in Ethiopia, which no
// ship could reach, used to be fed as far as South Africa: across the Sahara from Tripoli, or from depots that never
// ran down, and got fresh men from Italy every month through a closed sea. Now a road past the last railway carries
// stores three provinces; a depot nothing refills feeds its country's own ground and one province past the border, is
// eaten empty, and no replacements reach the troops who live on it.
import { vi, beforeAll, describe, expect, it } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });
import { CUTOFF, depotCarry, depotEaten, depotMeal, trimRoads } from '../src/campaign/cutoff';
import { atWar, byLorry, computeSupply, depotsMonth, onDepotStores, pastStores, relocate, setWar, storesEnd } from '../src/campaign/game';
import { toStores } from '../src/campaign/ai';
import { runTurnAI } from '../src/campaign/turn';
import { loadGame, saveGame } from '../src/campaign/save';
import { draftsReach } from '../src/campaign/unitcards';
import type { Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
let base: Game, text = '';
beforeAll(() => {
  TC().start({ human: 'JAP', view: 'grand', seed: 7, world: true, ship: [] });
  text = (TC().save() as { text: string }).text;
  base = loadGame(text)! as Game;
}, 180000);

/** The war of June 1940 in East Africa, laid by hand: Italy against Britain, with `held` in Italian hands. */
const war = (held: string[], human = 'JAP', g = structuredClone(base)): Game => {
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
  it('goes three provinces past a source of supply, and one past a depot nothing refills', () => {
    expect([CUTOFF.road, CUTOFF.depot]).toEqual([3, 1]);
    const a = drawn(12); trimRoads(line(12), a, [0], [], [], () => CUTOFF.road, () => false, () => []);
    expect(fedOn(a)).toBe(4);
    const b = drawn(12); trimRoads(line(12), b, [0], [0], [2], () => CUTOFF.road, () => false, () => []);
    expect(fedOn(b)).toBe(2);
  });
  it('feeds a cut-off depot\'s own country round it, then a province more; half empty no more', () => {
    const all = 10 * CUTOFF.stock;
    expect([0, all / 2 - 1, all / 2, all - 1, all].map(depotCarry)).toEqual([2, 2, 1, 1, 1]);
    const reach = (carry: number): string => { const a = drawn(12); trimRoads(line(12), a, [0], [0], [carry], () => CUTOFF.road, (r) => r.id < 5, () => []); return [...a].map((v) => (v ? 1 : 0)).join(''); };
    expect([2, 1].map(reach)).toEqual(['111111000000', '111110000000']);
  });
  it('counts nothing for the railway that runs on from the source, and a road for one that begins at the end of a road', () => {
    const track = (from: number, to: number) => (r: number): number[] => [r - 1, r + 1].filter((j) => Math.min(r, j) >= from && Math.max(r, j) <= to);
    const a = drawn(12); trimRoads(line(12), a, [0], [], [], () => CUTOFF.road, () => false, track(0, 5));
    expect(fedOn(a)).toBe(9);
    const b = drawn(12); trimRoads(line(12), b, [0], [], [], () => CUTOFF.road, () => false, track(2, 8));
    expect(fedOn(b)).toBe(4);
  });
  it('leaves ground alone where roads are not counted: Europe, and a country at home', () => {
    const a = drawn(12); trimRoads(line(12), a, [0], [], [], () => 0, () => false, () => []);
    expect(fedOn(a)).toBe(12);
  });
  it('goes two provinces inside another people\'s own country, and never further there because it came by longer roads', () => {
    expect(CUTOFF.inland).toBe(2);
    const a = drawn(12); trimRoads(line(12), a, [0], [], [], () => CUTOFF.inland, () => false, () => []);
    expect(fedOn(a)).toBe(3);
    // Two steps of colonial road, then that country's border: a third step is not taken over it.
    const b = drawn(12); trimRoads(line(12), b, [0], [], [], (r) => (r.id < 3 ? CUTOFF.road : CUTOFF.inland), () => false, () => []);
    expect(fedOn(b)).toBe(3);
    const c = drawn(12); trimRoads(line(12), c, [0], [], [], (r) => (r.id < 3 ? CUTOFF.inland : CUTOFF.road), () => false, () => []);
    expect(fedOn(c)).toBe(4);
  });
  it('fills a depot again once a road from a true source reaches it', () => {
    const far = drawn(12); far[5] = 2; trimRoads(line(12), far, [0, 5], [5], [2], () => CUTOFF.road, () => false, () => []);
    expect([...far].map((v) => (v ? 1 : 0)).join('')).toBe('111111100000');
    const near = drawn(12); near[3] = 2; trimRoads(line(12), near, [0, 3], [3], [2], () => CUTOFF.road, () => false, () => []);
    expect([...near].map((v) => (v ? 1 : 0)).join('')).toBe('111100000000');
  });
});

describe('Italian East Africa on the whole world', () => {
  const south = ['Juba', 'Lodwar', 'Kisumu', 'Mwanza', 'Nairobi', 'Garissa', 'Mombasa', 'Tabora', 'Sumbawanga', 'Mbeya', 'Mzimba', 'Ndola', 'Lusaka'];
  it('feeds its army in its own colony and just past the border, and not in Nairobi or Rhodesia', () => {
    const g = war(south);
    const own = g.regions.filter((r) => r.owner === 'ITA' && r.ctrl === 'ITA' && r.overseas && r.theatre === g.byName['Addis Ababa'].theatre && g.supply.ITA[r.id] === 0).map((r) => r.name);
    expect(own).toEqual([]);
    for (const n of ['Addis Ababa', 'Bender Cassim', 'Juba', 'Lodwar', 'Garissa']) expect(fed(g, 'ITA', n), n).toBe(true);
    for (const n of ['Nairobi', 'Mombasa', 'Tabora', 'Mbeya', 'Ndola', 'Lusaka']) expect(fed(g, 'ITA', n), n).toBe(false);
  });
  it('is not fed across the Sahara', () => {
    const g = war(['Faya-Largeau', 'El Fasher', 'El Obeid', 'Malakal', 'Gambela', ...south]);
    expect(fed(g, 'ITA', 'Lusaka')).toBe(false);
    expect(fed(g, 'ITA', 'Tabora')).toBe(false);
  });
  it('eats its depots empty, gets no replacements there, and is told so when it is the player\'s', () => {
    const g = war(['Garissa'], 'ITA'), addis = g.byName['Addis Ababa'], harar = g.byName.Harar;
    const there = g.corps.filter((c) => !c.dead && c.nat === 'ITA' && c.kind === 'inf').slice(0, 3);
    there.forEach((c, i) => relocate(g, c, [addis, harar, g.byName.Garissa][i]));
    expect(there.map((c) => onDepotStores(g, c))).toEqual([true, true, true]);
    for (const c of there) expect(draftsReach(g, c), c.name).toBe(false);
    const said = g.headlines.length;
    depotsMonth(g, 'ITA');
    expect(g.headlines.slice(said).map((h) => h.text).join(' ')).toMatch(/No ship reaches .*Addis Ababa.* any more/);
    const eaten = ['Asmara', 'Gondar', 'Addis Ababa', 'Jimma', 'Harar', 'Mogadishu'].reduce((n, d) => n + (g.flags[depotEaten(g.byName[d].id)] ?? 0), 0);
    expect(eaten).toBeGreaterThan(10);
    // Every one spent: they live off their own colony's land, and nobody over the border does.
    for (const d of ['Asmara', 'Gondar', 'Addis Ababa', 'Jimma', 'Harar', 'Mogadishu']) g.flags[depotEaten(g.byName[d].id)] = 10 * CUTOFF.stock;
    computeSupply(g);
    expect([fed(g, 'ITA', 'Addis Ababa'), fed(g, 'ITA', 'Bender Cassim'), fed(g, 'ITA', 'Garissa')]).toEqual([true, true, false]);
    // Peace, or ships again, fill them.
    g.nations.ITA.atWar.length = 0;
    for (const n of Object.values(g.nations)) n.atWar = n.atWar.filter((x) => x !== 'ITA');
    computeSupply(g);
    for (let m = 0; m < 4; m++) depotsMonth(g, 'ITA');
    expect([addis, harar].map((r) => g.flags[depotEaten(r.id)])).toEqual([undefined, undefined]);
  });
  it('a computer staff brings its men back over the border before the lorries stop, and leaves them be while they run', () => {
    const g = war(['Garissa', 'Wajir', 'Marsabit']), garissa = g.byName.Garissa;
    const c = g.corps.find((x) => !x.dead && x.nat === 'ITA' && x.kind === 'inf' && x.divs <= 3)!;
    relocate(g, c, garissa); c.ap = c.apMax; c.hold = false; computeSupply(g);
    expect(toStores(g, 'ITA')).toEqual([]);
    expect(c.reg).toBe(garissa.id);
    for (const d of ['Asmara', 'Gondar', 'Addis Ababa', 'Jimma', 'Harar', 'Mogadishu']) { g.flags[depotEaten(g.byName[d].id)] = 5 * CUTOFF.stock - 5; g.flags[depotMeal(g.byName[d].id)] = 20; }
    expect(c.supplied).toBe(true);
    const back = structuredClone(g); computeSupply(back);
    expect(toStores(back, 'ITA').map((x) => x.id)).toContain(c.id);
    const now = back.corps.find((x) => x.id === c.id)!;
    expect(back.regions[now.reg].owner).toBe('ITA');
    // The player's own army is his to bring back.
    g.human = 'ITA'; computeSupply(g);
    expect(toStores(g, 'ITA')).toEqual([]);
  });
  it('with the stores spent, the men at home in the colony melt away month by month and do not lay down their arms', () => {
    const melt = (spent: boolean): number => {
      // (Whole months are played here, so the dice are wanted too: a game loaded, not a copy.)
      const g = war([], 'JAP', loadGame(text)! as Game);
      g.human = null;
      const c = g.corps.find((x) => !x.dead && x.nat === 'ITA' && x.kind === 'inf' && x.divs <= 3)!;
      relocate(g, c, g.byName.Dessie); c.str = 0.9;
      if (spent) for (const d of ['Asmara', 'Gondar', 'Addis Ababa', 'Jimma', 'Harar', 'Mogadishu']) g.flags[depotEaten(g.byName[d].id)] = 10 * CUTOFF.stock;
      computeSupply(g);
      runTurnAI(g); runTurnAI(g);
      expect(c.dead, 'still in the field').toBeFalsy();
      return c.str;
    };
    expect(melt(false)).toBeCloseTo(0.9, 5);
    expect(melt(true)).toBeLessThan(0.9 * (1 - CUTOFF.fade) + 1e-6);
  });
  it('reads the same from a save as it did before it', () => {
    const g = war(['Garissa']), kampala = g.byName.Kampala;
    depotsMonth(g, 'ITA');
    const back = loadGame(saveGame(g))! as Game;
    expect([...back.supply.ITA]).toEqual([...g.supply.ITA]);
    expect(pastStores(back, 'ITA', back.byName.Kampala)).toBe(pastStores(g, 'ITA', kampala));
    expect(back.corps.map((c) => onDepotStores(back, c))).toEqual(g.corps.map((c) => onDepotStores(g, c)));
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

describe('an invader inside China', () => {
  /** China with everything but `free` in Japan's hands and no army of either left to stand in the way. */
  const china = (free: string[] = [], human: string | null = null): Game => {
    const g = structuredClone(base); g.human = human;
    const gone = (c: { nat: string; reg: number }): boolean => c.nat === 'CHN' || free.includes(g.regions[c.reg].name);
    g.corps = g.corps.filter((c) => !gone(c));
    for (const r of g.regions) { r.units = r.units.filter((c) => !gone(c)); if (r.first === 'CHN') delete r.garr; }
    for (const r of g.regions) if (r.first === 'CHN') r.ctrl = free.includes(r.name) ? 'CHN' : 'JAP';
    computeSupply(g);
    return g;
  };
  /** The south that the railways of Hunan and Kwangsi run through, and the hills behind it. */
  const SOUTH = ['Changsha', 'Hengyang', 'Lingling', 'Chuanhsien', 'Kweilin', 'Liuchow', 'Kukong', 'Changteh', 'Enshih', 'Pengshui', 'Tsunyi', 'Tushan', 'Kweiyang', 'Pichieh', 'Chihkiang'];
  it('counts the road for an army from outside, not for China\'s own, and goes by whose country it first was', () => {
    const g = structuredClone(base), at = (n: string): Region => g.byName[n];
    expect([byLorry(at('Chungking'), 'JAP'), byLorry(at('Chungking'), 'SOV'), byLorry(at('Chungking'), 'CHN')]).toEqual([2, 2, 0]);
    expect([byLorry(at('Nairobi'), 'UK'), byLorry(at('Nairobi'), 'ITA'), byLorry(at('Paris'), 'GER')]).toEqual([3, 3, 0]);
    at('Chungking').owner = 'JAP';
    expect(byLorry(at('Chungking'), 'JAP')).toBe(2);
    expect(g.regions.filter((r) => r.first === 'SOV' && byLorry(r, 'JAP')).map((r) => r.name)).toEqual([]);
  });
  it('is fed at Ichang and Tushan, and never in the far west', () => {
    const g = china();
    for (const n of ['Peiping', 'Hankow', 'Ichang', 'Nanyang', 'Nanning', 'Tushan', 'Sian', 'Lanchow']) expect(fed(g, 'JAP', n), n).toBe(true);
    for (const n of ['Kashgar', 'Khotan', 'Yarkand', 'Tihwa', 'Hami', 'Sikang', 'Lhasa', 'Chengtu']) expect(fed(g, 'JAP', n), n).toBe(false);
  });
  it('is fed at Chungking from the south, by the railways of Hunan and Kwangsi, and not up the gorges from Hankow', () => {
    expect(fed(china(), 'JAP', 'Chungking')).toBe(true);
    const g = china(SOUTH);
    expect([fed(g, 'JAP', 'Ichang'), fed(g, 'JAP', 'Chungking')]).toEqual([true, false]);
  });
  it('is fed up the Yangtze by its steamers, as far as Ichang and while both banks are its own', () => {
    // Japan on the river alone, as on the first day: the railway from Peking to Hankow runs through Chinese ground.
    const RIVER = ['Shanghai', 'Nanking', 'Wuhu', 'Anking', 'Kiukiang', 'Hankow', 'Yochow', 'Sinyang', 'Shasi', 'Ichang'];
    const but = (held: string[]): string[] => base.regions.filter((r) => r.first === 'CHN' && !held.includes(r.name)).map((r) => r.name);
    const g = china(but([...RIVER, 'Enshih', 'Wanhsien', 'Chungking']));
    expect(RIVER.filter((n) => !fed(g, 'JAP', n))).toEqual([]);
    expect(['Enshih', 'Wanhsien', 'Chungking'].map((n) => fed(g, 'JAP', n)), 'above Ichang it is the lorries again').toEqual([true, true, false]);
    const cut = china(but(RIVER.filter((n) => n !== 'Kiukiang')));
    expect(RIVER.filter((n) => fed(cut, 'JAP', n))).toEqual(['Shanghai', 'Nanking', 'Wuhu', 'Anking']);
  });
  it('China\'s own army lives off its land wherever it stands', () => {
    const g = structuredClone(base); computeSupply(g);
    // (Yencheng is the pocket behind Japan's line in Kiangsu that no Chinese road leads to: hungry before this too.)
    expect(g.regions.filter((r) => r.first === 'CHN' && r.ctrl === 'CHN' && !g.supply.CHN[r.id]).map((r) => r.name)).toEqual(['Yencheng']);
    expect(g.corps.filter((c) => !c.dead && c.nat === 'CHN' && !c.supplied).map((c) => c.name)).toEqual(['Shantung-Kiangsu War Area (north Kiangsu)']);
    // (And nobody of Japan's stands further out than his lorries go on the first day.)
    expect(g.corps.filter((c) => !c.dead && c.nat === 'JAP' && !c.supplied).map((c) => c.name)).toEqual([]);
  });
  it('a player is told on the card before he goes there', () => {
    const g = china(['Chengtu'], 'JAP'), chengtu = g.byName.Chengtu;
    expect(storesEnd(g, 'JAP', chengtu)).toBe(true);
    expect(pastStores(g, 'JAP', chengtu), 'and nothing stops him').toBe(false);
    g.human = null;
    expect(pastStores(g, 'JAP', chengtu)).toBe(true);
  });
});
