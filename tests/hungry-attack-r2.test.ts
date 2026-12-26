// WHERE NO LORRY FOLLOWS (the newcomer's playtest of 26 December 2026, night round, Italy by hand on the whole-world map).
// The list of attacks worth making named Wad Medani in the Sudan at 80% and said nothing of supplies; four corps took it
// and stood there unfed; ATTACK AT 2 PLACES sent them on to El Obeid, which no lorry reaches either; and in November the
// first of them laid down its arms. The row that told of it said "keep a fleet on the Red Sea", which was open, or "lift it
// off by sea", five provinces inland. The attack's own card had the sentence all along.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { fairTargets } from '../src/campaign/aims';
import { addCorps, computeSupply, declareWar, storesEnd } from '../src/campaign/game';
import { directiveOdds, govOf, takeable } from '../src/campaign/government';
import { prizesInReach } from '../src/campaign/towns';
import { seasUnbarred } from '../src/campaign/forgotten';
import { SURE, attacksNow } from '../src/campaign/goodattacks';
import { shoresNow } from '../src/campaign/goodshores';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import { unfedAdvice } from '../src/campaign/unfedwords';
import { boldest } from '../unreal/TheaterCommand/Rules/moves-around';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Page { sections: { heading: string; rows: { title: string; lines: string[]; buttons: { label: string; act: string; ok: boolean }[] }[] }[] }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const war = (): Game => loadGame((TC().save() as { text: string }).text)!;
/** Italy's army of East Africa on the Sudan's border, with one small British garrison in each place in front of it. */
function sudan(): Game {
  TC().start({ human: 'ITA', view: 'grand', seed: 4, world: true, level: 'colonel', depth: 'theatre' });
  const g = war(), at = (n: string) => g.byName[n];
  declareWar(g, 'ITA', 'UK');
  const near = (n: string): boolean => ['Kassala', 'Gedaref', 'Gallabat', 'Wad Medani', 'Tokar', 'Atbara', 'Khartoum', 'Roseires'].includes(n);
  for (const c of g.corps) if (near(g.regions[c.reg].name)) c.dead = true;
  g.corps = g.corps.filter((c) => !c.dead);
  for (const r of g.regions) { r.units = r.units.filter((c) => !c.dead); if (r.garr) r.garr = r.garr.filter((c) => !c.dead); }
  for (const n of ['Kassala', 'Gedaref', 'Gallabat']) { at(n).ctrl = 'ITA'; for (let i = 0; i < 4; i++) addCorps(g, 'ITA', `Test corps ${i + 1} of ${n}`, 'inf', 3, n, {}); }
  for (const n of ['Wad Medani', 'Tokar']) addCorps(g, 'UK', `Test guard of ${n}`, 'inf', 1, n, {});
  computeSupply(g);
  TC().load(saveGame(g));
  return war();
}

describe('an attack his supplies would not follow', () => {
  it('says so on its row, is his to call, and is left out of the press for all', () => {
    const g = sudan(), all = attacksNow(g), dry = all.find((x) => x.at === g.byName['Wad Medani'].id)!, fed = all.find((x) => x.at === g.byName.Tokar.id)!;
    expect([storesEnd(g, 'ITA', g.byName['Wad Medani']), storesEnd(g, 'ITA', g.byName.Tokar)]).toEqual([true, false]);
    expect(Math.round(dry.chance * 100)).toBeGreaterThanOrEqual(SURE * 100);
    expect(dry).toMatchObject({ hungry: true, sure: false });
    expect(fed.hungry).toBeUndefined();
    const row = (TC().page('moves') as Page).sections.find((s) => s.heading.startsWith('ATTACKS WORTH MAKING'))!.rows.find((r) => r.title.startsWith('Wad Medani'))!;
    expect(row.lines.at(-1)).toMatch(/^No supplies would reach them there: on this ground lorries carry them (?:two|three) provinces past the last railway or port, and a corps with none lays down its arms after about three months, so it is yours to call\.$/);
    // (Said in full once: the page of one Italian month had it on three rows.)
    const dryRows = (TC().page('moves') as Page).sections.find((s) => s.heading.startsWith('ATTACKS WORTH MAKING'))!.rows.filter((r) => /^No supplies would reach/.test(r.lines.at(-1)!)).map((r) => / lorries carry them /.test(r.lines.at(-1)!));
    expect(dryRows).toEqual(dryRows.map((_, i) => i === 0));
    TC().act('strike:all', -1);
    expect(war().byName['Wad Medani'].ctrl).not.toBe('ITA');
  }, 60000);
});

describe('corps that stand too far from the last railway or port', () => {
  it('are told so, and which way back is fed; not to keep a fleet on an open sea', () => {
    const g = sudan(), w = g.byName['Wad Medani'];
    for (const c of g.corps) if (c.reg === w.id) c.dead = true;
    w.units = []; w.ctrl = 'ITA';
    addCorps(g, 'ITA', 'Test column', 'inf', 1, 'Wad Medani', {});
    computeSupply(g);
    const said = unfedAdvice(g, 'ITA', [w.id], true);
    expect(said).toMatch(/^It stands too far from your last railway or port: on such ground lorries carry supplies (?:two|three) provinces past it\. March it back towards (?:Kassala|Gedaref|Gallabat)\.$/);
  }, 60000);

  // (The same war, January 1941: the Red Sea was open and Suez shut, and the row said "keep a fleet on the Red Sea".)
  it('hear of the strait that is shut, where the sea beside them is open', () => {
    const g = sudan(), m = g.regions.find((r) => r.name === 'Massawa')!;
    // (Nothing of that ground is fed, as it was that month: where a place next door were, the way back to it would be named.)
    g.supply.ITA = g.supply.ITA!.map(() => 0);
    const said = unfedAdvice(g, 'ITA', [m.id], true);
    expect(said).toMatch(/strait/);
    expect(said).not.toMatch(/keep a fleet/);
  }, 60000);
});

describe('a shore no supply ship of his could follow to', () => {
  // (The same Italians, August 1941: their last corps at Mogadishu were offered landings on Sumatra, with Suez shut behind them.)
  it('is left off the list of shores he could land on, and the page says why', () => {
    TC().start({ human: 'ITA', view: 'grand', seed: 4, world: true, level: 'colonel', depth: 'theatre' });
    const g = war(), at = (n: string) => g.byName[n], quay = at('Mogadishu'), feeds = (n: string): boolean => { const k = seasUnbarred(g, 'ITA'); return at(n).seas.some((z) => !!k[z]); };
    expect([feeds('Tripoli'), feeds('Mogadishu')]).toEqual([true, true]);
    declareWar(g, 'ITA', 'UK');
    expect([feeds('Tripoli'), feeds('Mogadishu')]).toEqual([true, false]);
    addCorps(g, 'ITA', 'Test landing corps', 'inf', 3, 'Mogadishu', {});
    for (const c of quay.units) c.ap = c.apMax;
    const list = shoresNow(g)!;
    expect(list.dry.length).toBeGreaterThan(0);
    for (const x of [...list.shores, ...list.strong, ...list.poor]) expect(g.regions[x.to].seas.some((z) => !!seasUnbarred(g, 'ITA')[z])).toBe(true);
    for (const id of list.dry) expect(list.shores.map((x) => x.to)).not.toContain(id);
  }, 60000);
});

describe('what is asked of him', () => {
  // (The same war: the war cabinet wanted Juba, and after Athens fell the next aim was "Take Khartoum"; no lorry of his goes to either.)
  it('is no place his supplies would not follow to: neither a directive of the cabinet nor an aim', () => {
    const g = sudan(), hungry = (id: number): boolean => storesEnd(g, 'ITA', g.regions[id]);
    const near = prizesInReach(g, 'ITA', 200).map((p) => p.region), dry = near.filter((id) => hungry(id) && directiveOdds(g, 'ITA', id) > 1);
    expect(dry.map((id) => g.regions[id].name)).toContain('Wad Medani');
    const asked = [...takeable(g, 'ITA', govOf(g, 'ITA')!).map((x) => x.p.region), ...fairTargets(g, 'ITA', 0.1).map((x) => x.r.id)];
    expect(asked.length).toBeGreaterThan(0);
    expect(asked.filter(hungry)).toEqual([]);
  }, 60000);
});

describe('the one press for his best attack on a front that stands still', () => {
  // (Italy, July 1942: the page's head had "ATTACK KHARTOUM, 75%", and the row under it said that no supplies would reach them there.)
  it('is never for an attack no supplies would follow', () => {
    const g = sudan();
    for (const c of g.corps) if (c.nat === 'ITA' && !c.name.endsWith('of Gedaref')) c.ap = 0;
    const all = attacksNow(g);
    expect(all.length).toBeGreaterThan(0);
    expect(all.every((x) => x.hungry && x.chance > 0.5)).toBe(true);
    expect(boldest(g)).toBeNull();
  }, 60000);
});
