// Follow the first wave ashore (release 2, src/campaign/secondwave.ts; built switched off on 24 December 2026 for Brian
// to choose). The fault, found by playing America through a whole war on the whole-world map: four corps landed in
// Normandy and took it, and no second force could follow them, for "Normandy has no port". Here: a second force behind
// a landing, for how long, from how far, on whose beach, the refusals and their words, the computer's own second
// force, where the rule reads, what the switch leaves alone when off, the bridge, and the C++ rows (NOT COMPILED where
// they were written).
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { addCorps, createGame, removeCorps, setWar, shipMove } from '../src/campaign/game';
import { canShip, landCorps, liftLeft, whyNotShip } from '../src/campaign/navy';
import { WAVE, beachMonths, beachOpen, beachSays, setWave, waveOn, waveSays, waveSet } from '../src/campaign/secondwave';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { shipTargets } from '../src/campaign/turn';
import { prizeOf } from '../src/campaign/towns';
import type { Corps, Game, Region } from '../src/campaign/types';

const TC = (globalThis as unknown as { TC: {
  load(text: string): unknown; view(): { secondWave: boolean }; act(a: string): { ok: boolean; note: string }; r2Ship(ids: string[]): unknown;
  seaReach(ids: number[]): { ports: number[]; beaches: number[] }; bySeaWhy(ids: number[], to: number): { why: string }; ship(ids: number[], to: number): unknown;
} }).TC;

let world: string;
beforeAll(() => { const g = startOpen(createGame(17, null)); g.flags.hist = 3; world = saveGame(g); }, 300000);

/** The whole world in its first month at stop 3, Britain seated and at war with a Germany that holds an empty Normandy; no fleet at sea to bar the way. */
function war(on: boolean): Game {
  const g = loadGame(world)!;
  if (on) setWave(g, true);
  g.human = 'UK';
  setWar(g, 'UK', 'GER');
  const n = g.byName.Normandy;
  for (const u of [...n.units, ...(n.garr ?? [])]) removeCorps(g, u);
  n.ctrl = 'GER';
  g.fleets = g.fleets.filter((f) => f.nat === 'UK');
  for (const f of g.airFleets) if (f.nat === 'GER') { f.ftr = 0; f.bmr = 0; }
  g.nations.UK.sealift = 6;
  return g;
}
function corps(g: Game, nat: string, at: Region, name: string): Corps {
  const c = addCorps(g, nat, name, 'inf', 3, at.id, {});
  c.divs = 3; c.str = 1; c.ap = c.apMax;
  return c;
}
/** The first wave ashore in Normandy from Hampshire, and a second force waiting on the quay behind it. */
function landed(on: boolean): { g: Game; to: Region; from: Region; wave: Corps; next: Corps[] } {
  const g = war(on), to = g.byName.Normandy, from = g.byName.Hampshire;
  const wave = corps(g, 'UK', from, 'First Wave');
  const res = landCorps(g, [wave], to);
  expect(res.taken).toBe(true);
  expect(to.ctrl).toBe('FRA'); // (France lives, and gets its own ground back from its ally)
  return { g, to, from, wave, next: [1, 2, 3].map((i) => corps(g, 'UK', from, `Second Wave ${i}`)) };
}

describe('a second force behind a landing', () => {
  it('Normandy has no port, and with the rule on the second force goes in over the beach', () => {
    const { g, to, next } = landed(true);
    expect(to.port).toBeFalsy();
    const left = liftLeft(g, 'UK');
    expect(whyNotShip(g, next[0], to)).toBeNull();
    expect(shipTargets(g, next[0]).some((r) => r.id === to.id)).toBe(true);
    expect(shipMove(g, next[0], to)).toBe(true);
    expect(next[0].reg).toBe(to.id);
    expect(next[0].ap).toBe(0);
    expect(liftLeft(g, 'UK')).toBe(left - 1);
  });
  it('with it off the old refusal stands, word for word', () => {
    const { g, to, next } = landed(false);
    expect(whyNotShip(g, next[0], to)).toBe('Normandy has no port: troops are shipped from one port to another.');
    expect(canShip(g, next[0], to)).toBe(false);
    expect(shipTargets(g, next[0]).some((r) => r.id === to.id)).toBe(false);
    expect(beachMonths(g, 'UK', to)).toBe(0);
    expect(beachSays(g, 'UK', to)).toBe('');
  });
  it('the beach is open for the month of the landing and four more, and then says why it is shut', () => {
    const { g, to, next } = landed(true);
    const won = g.turn;
    expect(beachMonths(g, 'UK', to)).toBe(WAVE.months + 1);
    expect(beachSays(g, 'UK', to)).toContain('this month and for 4 months more');
    g.turn = won + WAVE.months;
    expect(beachOpen(g, 'UK', to)).toBe(true);
    expect(beachSays(g, 'UK', to)).toContain('until the end of this month');
    g.turn = won + WAVE.months + 1;
    expect(beachOpen(g, 'UK', to)).toBe(false);
    expect(whyNotShip(g, next[0], to)).toBe('Normandy has no port, and its beach took ships only for the 4 months after the landing.');
  });
  it('an ally\'s troops may follow over the same beach, and the enemy never', () => {
    const { g, to } = landed(true);
    expect(beachOpen(g, 'FRA', to)).toBe(true);
    expect(beachOpen(g, 'GER', to)).toBe(false);
  });
  it('a coast marched into is no beach', () => {
    const g = war(true), to = g.byName.Normandy;
    to.ctrl = 'UK';
    expect(beachOpen(g, 'UK', to)).toBe(false);
    const c = corps(g, 'UK', g.byName.Hampshire, 'Late Corps');
    expect(whyNotShip(g, c, to)).toBe('Normandy has no port: troops are shipped from one port to another.');
  });
  it('from a harbour beyond a landing\'s reach it is refused, with the reach named', () => {
    const { g, to } = landed(true);
    const far = g.byName['New York'];
    far.ctrl = 'UK';
    const c = corps(g, 'UK', far, 'Far Corps');
    expect(whyNotShip(g, c, to)).toBe('Normandy is too far to land troops over its beach from New York: troopships cross 3 seas at most to a beach.');
    expect(canShip(g, c, to)).toBe(false);
  });
  it('the place holds five corps as ever, and the shipping counts', () => {
    const { g, to, from, next } = landed(true);
    for (const c of next) expect(shipMove(g, c, to)).toBe(true);
    expect(shipMove(g, corps(g, 'UK', from, 'Fifth Corps'), to)).toBe(true);
    expect(whyNotShip(g, corps(g, 'UK', from, 'Sixth Corps'), to)).toContain('no room');
    const two = landed(true);
    two.g.nations.UK.sealift = 1;
    expect(whyNotShip(two.g, two.next[0], two.to)).toBe('All the shipping is in use this month.');
  });
});

describe('the words, and where the rule reads', () => {
  it('the province tells of its open beach, and of nothing with the rule off', () => {
    for (const on of [true, false]) {
      const { g, to } = landed(on);
      expect(prizeOf(g, to.id, 'UK')!.items.some((i) => i.key === 'beach')).toBe(on);
    }
    for (const line of [waveSays(true), waveSays(false), ...Object.values(WAVE.says)]) expect(line).not.toMatch(/—|\bdeck\b/);
  });
  it('only in the grand campaign on the whole-world chart, at the stops that keep no book', () => {
    const g = war(true);
    expect(waveOn(g)).toBe(true);
    g.flags.hist = 1; expect(waveOn(g)).toBe(false);
    g.flags.hist = 2; expect(waveOn(g)).toBe(false);
    g.flags.hist = 5; expect(waveOn(g)).toBe(true);
    g.flags.open = 0; expect(waveOn(g)).toBe(false);
  });
  it('an open beach is open still after a save', () => {
    const { g, to } = landed(true);
    expect(beachMonths(loadGame(saveGame(g))!, 'UK', g.regions[to.id])).toBe(WAVE.months + 1);
  });
});

describe('the bridge and the C++ rows', () => {
  it('BY SEA offers the beach with the rule on, and not with it off', () => {
    const { g, to, next } = landed(true);
    TC.load(saveGame(g));
    expect(TC.view().secondWave).toBe(true);
    expect(TC.seaReach([next[0].id]).ports).toContain(to.id);
    expect(TC.act('secondwaverule:off').note).toBe(waveSays(false));
    expect(TC.seaReach([next[0].id]).ports).not.toContain(to.id);
    const on = TC.act('secondwaverule:on');
    expect([on.ok, on.note]).toEqual([true, waveSays(true)]);
  });
  it('ships off, with its row in Options', () => {
    const at = (p: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${p}`, 'utf8');
    const row = at('Release2Ship.cpp').split('\n').find((l) => l.includes('TEXT("secondwave")'))!;
    expect(row).toContain('TEXT("secondwaverule"), false,');
    expect(at('Campaign/CampaignPlayerController.cpp')).toContain('Add(TEXT("secondwaverule"), TEXT("Follow the first wave ashore")');
    expect(at('Campaign/CampaignSession.cpp')).toContain('TEXT("secondWave"), Out.bSecondWave');
    expect(waveSet(war(false))).toBe(false);
  });
});
