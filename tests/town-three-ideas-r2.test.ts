// Three ideas for a town's buildings (release 2; Brian 9 December 2026 18:14Z, "yes to 1 and 2": each ON with its own
// Options switch; src/campaign/buildings.ts, data/campaign/buildings.json '_three').
// 1. A second builders' yard: paid once, a city or a capital puts up two buildings at a time, never two levels of one line.
// 2. Town titles: a line at its third level names the town (market town, college town...) and does a fifth more there.
// 3. Bombed buildings: a heavy raid may bring one building down a level into rubble, rebuilt at half the price and time.
// Off, nothing of any of them is read.
import { describe, expect, it } from 'vitest';
import { CIVIC, bombBuildings, buyYard, civicAI, civicLevel, civicOffers, civicSum, deliverCivic, gangsAt, orderCivic, plotsAt, plotsOf, rubbleOf, setBombed, setTitles, setYards, townTitles, whyNotCivic, whyNotYard } from '../src/campaign/buildings';
import { openDamage, setDamage } from '../src/campaign/citydamage';
import { createGame } from '../src/campaign/game';
import { cityHit } from '../src/campaign/repairs';
import { startOpen } from '../src/campaign/staff';
import { townSize } from '../src/campaign/towns';
import type { Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

const grand = (human = 'GER'): Game => startOpen(createGame(5, human));
const capital = (g: Game, nat: string): Region => g.regions[g.nations[nat].capital];
const setLevel = (g: Game, line: string, r: Region, lv: number): void => {
  g.flags['cv:any'] = 1;
  if (lv > 0) g.flags[`cv:${line}:${r.id}`] = lv; else delete g.flags[`cv:${line}:${r.id}`];
};
const villageOf = (g: Game, nat: string): Region | undefined => g.regions.find((r) => r.ctrl === nat && r.owner === nat && townSize(g, r) === 'village');

describe('three ideas for a town\'s buildings, switched off', () => {
  it('reads nothing: one gang, no titles, no rubble, offers as they were', () => {
    const g = grand();
    const b = capital(g, 'GER');
    g.flags[`cvy:${b.id}`] = 1; // a yard on the books does nothing with its switch off
    expect(gangsAt(g, b.id)).toBe(1);
    expect(whyNotYard(g, 'GER', b.id)).toMatch(/switched off/);
    setLevel(g, 'market', b, 3);
    expect(townTitles(g, b.id)).toEqual([]);
    const off = civicSum(g, 'GER').commerce;
    g.flags[`cvr:school:${b.id}`] = 1;
    expect(rubbleOf(g, 'school', b.id)).toBe(0);
    for (const o of civicOffers(g, 'GER', b.id)) {
      expect(o.repair).toBeUndefined();
      expect(o.title).toBeUndefined();
      const l = CIVIC.lines.find((x) => x.id === o.line)!;
      expect(o.cost).toBe(l.cost[o.level - 1]);
    }
    expect(civicSum(g, 'GER').commerce).toBe(off);
    expect(bombBuildings(g, b, 50)).toBe('');
  });
});

describe('a second builders\' yard', () => {
  it('lets a capital put up two buildings at once, never two levels of one line', () => {
    const g = grand();
    const n = g.nations.GER, b = capital(g, 'GER');
    n.pp = 200;
    setYards(g, true);
    expect(whyNotYard(g, 'GER', b.id)).toBeNull();
    const v = villageOf(g, 'GER');
    if (v) expect(whyNotYard(g, 'GER', v.id)).toMatch(/Only a city or a capital/);
    const before = n.pp;
    expect(buyYard(g, 'GER', b.id)).toBe(true);
    expect(n.pp).toBeCloseTo(before - CIVIC.yard.cost, 6);
    expect(gangsAt(g, b.id)).toBe(2);
    expect(whyNotYard(g, 'GER', b.id)).toMatch(/has its second builders' yard/);
    expect(orderCivic(g, 'GER', b.id, 'market')).not.toBeNull();
    // the same line again: one level at a time
    expect(whyNotCivic(g, 'GER', b, 'market')).toMatch(/already at work on the market hall: one level at a time/);
    expect(orderCivic(g, 'GER', b.id, 'school')).not.toBeNull();
    // both gangs at work
    expect(whyNotCivic(g, 'GER', b, 'hall')).toMatch(/busy with the market hall and the technical school/);
    expect(orderCivic(g, 'GER', b.id, 'hall')).toBeNull();
    // switched off again: one gang, the yard kept
    setYards(g, false);
    expect(gangsAt(g, b.id)).toBe(1);
    setYards(g, true);
    expect(gangsAt(g, b.id)).toBe(2);
  });

  it('counts the plots that the buildings going up will take', () => {
    const g = grand();
    const b = capital(g, 'GER');
    g.nations.GER.pp = 200;
    setYards(g, true);
    buyYard(g, 'GER', b.id);
    const plots = plotsOf(g, b);
    const lines = ['market', 'school', 'hall', 'camp', 'hospital', 'farm'];
    for (let i = 0; i < plots - 1; i++) setLevel(g, lines[i], b, 1);
    const last = lines.slice(plots - 1).find((l) => whyNotCivic(g, 'GER', b, l) === null)!;
    expect(last).toBeTruthy();
    expect(orderCivic(g, 'GER', b.id, last)).not.toBeNull();
    // every plot is now standing or spoken for: a further new line has nowhere to go
    const another = lines.slice(plots - 1).find((l) => l !== last && !CIVIC.lines.find((x) => x.id === l)?.ground)!;
    expect(whyNotCivic(g, 'GER', b, another)).toMatch(/Every building plot/);
  });
});

describe('town titles', () => {
  it('names a town whose line stands at its third level, and that line does a fifth more there', () => {
    const g = grand();
    const b = capital(g, 'GER');
    setLevel(g, 'market', b, 3);
    const off = civicSum(g, 'GER').commerce;
    setTitles(g, true);
    expect(townTitles(g, b.id)).toEqual([{ line: 'market', title: 'Trading city' }]);
    expect(civicSum(g, 'GER').commerce / off).toBeCloseTo(1 + CIVIC.titles.bonus, 6);
    const plot = plotsAt(g, b.id).find((p) => p.line === 'market')!;
    expect(plot.does).toMatch(/As a trading city the city has from it a fifth more\./);
    // (A capital is no town: the campaign playtest of 24 December 2026, "Berlin is now a market town". A town still is one.)
    const small = g.regions.find((r) => r.ctrl === 'GER' && townSize(g, r) === 'town')!;
    setLevel(g, 'market', small, 3);
    expect(townTitles(g, small.id)).toEqual([{ line: 'market', title: 'Market town' }]);
    expect(plotsAt(g, small.id).find((p) => p.line === 'market')!.does).toMatch(/As a market town the town has from it a fifth more\./);
    // The level that earns it says so on its offer.
    setLevel(g, 'school', b, 2);
    const school = civicOffers(g, 'GER', b.id).find((o) => o.line === 'school')!;
    expect(school.title).toBe('University city');
    expect(school.effect).toMatch(/It makes .+ a university city: the whole line does a fifth more there\./);
    // and the news when it is finished
    const order = { id: 999, what: 'civic', item: 'school', name: 'Research institute at Berlin', region: b.id, ordered: g.turn, eta: g.turn, cost: 18 } as never;
    expect(deliverCivic(g, 'GER', order)).toMatch(/is now a university city\.$/);
    expect(townTitles(g, b.id).map((x) => x.title)).toEqual(['Trading city', 'University city']);
  });
});

describe('bombed buildings', () => {
  it('a heavy raid may bring one building down a level into rubble, never the farms; rebuilt at half price and time', () => {
    const g = grand();
    const b = capital(g, 'GER');
    openDamage(g, true);
    setBombed(g, true);
    g.nations.GER.pp = 200;
    let hits = 0, tries = 0;
    for (let k = 0; k < 60; k++) {
      setLevel(g, 'market', b, 2);
      setLevel(g, 'farm', b, 3);
      for (const l of CIVIC.lines) delete g.flags[`cvr:${l.id}:${b.id}`];
      const words = bombBuildings(g, b, CIVIC.bombed.full + k);
      tries++;
      expect(civicLevel(g, 'farm', b.id)).toBe(3);
      if (!words) { expect(civicLevel(g, 'market', b.id)).toBe(2); continue; }
      hits++;
      expect(words).toMatch(/The bombs brought down the merchant quarter at .+: it stands as a market hall until it is rebuilt, at half the price\./);
      expect(civicLevel(g, 'market', b.id)).toBe(1);
      expect(rubbleOf(g, 'market', b.id)).toBe(1);
    }
    // at full weight half the raids bring one down
    expect(hits).toBeGreaterThan(tries * 0.3);
    expect(hits).toBeLessThan(tries * 0.7);
    // the rebuild: half the price, half the months
    setLevel(g, 'market', b, 1);
    g.flags[`cvr:market:${b.id}`] = 1;
    const o = civicOffers(g, 'GER', b.id).find((x) => x.line === 'market')!;
    const l = CIVIC.lines.find((x) => x.id === 'market')!;
    expect(o.repair).toBe(true);
    expect(o.cost).toBeCloseTo(l.cost[1] * CIVIC.bombed.price, 6);
    expect(o.months).toBe(Math.max(1, Math.ceil(l.months[1] * CIVIC.bombed.time)));
    const before = g.nations.GER.pp;
    const build = orderCivic(g, 'GER', b.id, 'market')!;
    expect(g.nations.GER.pp).toBeCloseTo(before - o.cost, 6);
    expect(build.eta - g.turn).toBe(o.months);
    expect(deliverCivic(g, 'GER', build)).toMatch(/The merchant quarter at .+ is rebuilt\./);
    expect(civicLevel(g, 'market', b.id)).toBe(2);
    expect(rubbleOf(g, 'market', b.id)).toBe(0);
  });

  it('a building flattened to its plot keeps the plot, in rubble', () => {
    const g = grand();
    const b = capital(g, 'GER');
    openDamage(g, true);
    setBombed(g, true);
    const plots = plotsOf(g, b);
    const lines = ['market', 'school', 'hall', 'camp', 'hospital'];
    for (let i = 0; i < plots; i++) setLevel(g, lines[i], b, 1);
    // flatten the hall
    setLevel(g, 'hall', b, 0);
    g.flags[`cvr:hall:${b.id}`] = 1;
    const plot = plotsAt(g, b.id).find((p) => p.line === 'hall')!;
    expect(plot).toMatchObject({ level: 0, rubble: 1, building: false });
    expect(plotsAt(g, b.id)).toHaveLength(plots);
    // the hall can be rebuilt on its own plot; another new line cannot have it
    g.nations.GER.pp = 200;
    expect(whyNotCivic(g, 'GER', b, 'hall')).toBeNull();
    const spare = CIVIC.lines.find((l) => !lines.slice(0, plots).includes(l.id) && !l.ground)!;
    if (spare) expect(whyNotCivic(g, 'GER', b, spare.id)).toMatch(/Every building plot/);
  });

  it('reaches the raid\'s report through the damaged-cities hit', () => {
    const g = grand();
    const b = capital(g, 'GER');
    openDamage(g, true);
    setBombed(g, true);
    let said = '';
    for (let through = 200; through < 900 && !said; through += 7) {
      setLevel(g, 'market', b, 3);
      setDamage(g, b, 0);
      const hit = cityHit(g, b, 'raid', through, 0, false);
      if (hit && /The bombs brought down/.test(hit.words)) said = hit.words;
    }
    expect(said).toMatch(/in ruins.+The bombs brought down the exchange at .+: it stands as a merchant quarter until it is rebuilt/);
  });

  it('the computer rebuilds rubble before anything new', () => {
    const g = grand('GER');
    openDamage(g, true);
    setBombed(g, true);
    const fra = g.nations.FRA, paris = capital(g, 'FRA');
    setLevel(g, 'market', paris, 1);
    g.flags[`cvr:market:${paris.id}`] = 1;
    fra.pp = 500;
    g.flags['cvb:FRA'] = 100;
    fra.queue = fra.queue.filter((x) => x.what !== 'civic');
    civicAI(g, 'FRA', 0);
    const first = fra.queue.find((x) => x.what === 'civic')!;
    expect(first).toBeTruthy();
    expect(first.region).toBe(paris.id);
    expect(first.item).toBe('market');
    expect(first.cost).toBeCloseTo(CIVIC.lines[0].cost[1] * CIVIC.bombed.price, 6);
  });
});

describe('the BUILD board and the switches (3D bridge)', () => {
  it('ships ON through the release 2 list, and offers the yard on a capital\'s board', () => {
    TC().start({ human: 'GER', view: 'grand', world: true, from: 1 });
    const v = TC().r2Ship(['secondyardrule', 'towntitlesrule', 'bombedbuildingsrule']);
    expect(v).not.toBeNull();
    expect(v).toMatchObject({ secondYard: true, townTitles: true, bombedBuildings: true });
    const b = TC().buildBoard(-1);
    const yardOf = (x: { extras: { key: string }[] }): any => x.extras.find((e) => e.key === 'yard');
    expect(yardOf(b)).toMatchObject({ has: false, says: '' });
    expect(yardOf(b).choices[0]).toMatchObject({ label: 'SECOND YARD', cost: CIVIC.yard.cost * 100 });
    expect(b.titles).toEqual([]);
    expect(b.gangs).toBe(1);
    expect(b.cards.every((c: { repair: boolean; title: string }) => c.repair === false && typeof c.title === 'string')).toBe(true);
    const r = TC().act(yardOf(b).choices[0].act, b.region);
    expect(r.ok).toBe(true);
    const after = TC().buildBoard(-1);
    expect(yardOf(after)).toMatchObject({ has: true, says: 'TWO GANGS OF BUILDERS', choices: [] });
    expect(after.gangs).toBe(2);
    // a switch turned off from OPTIONS stays off
    expect(TC().act('secondyardrule:off', -1).view.secondYard).toBe(false);
    expect(yardOf(TC().buildBoard(-1))).toBeUndefined();
    expect(TC().act('towntitlesrule:off', -1).view.townTitles).toBe(false);
    expect(TC().act('bombedbuildingsrule:off', -1).view.bombedBuildings).toBe(false);
  });
});
