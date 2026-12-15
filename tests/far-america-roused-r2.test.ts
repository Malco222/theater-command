// America's patience on the far side of the world (release 2, src/campaign/roused.ts; Brian's choice of 15 December
// 2026, 14:09Z: "Events on the map decide"). Played on the whole-world chart. What only the Pacific can show: Japan's
// old hold on China counts for little; at the first mark America's staff orders the Pacific Fleet and its carriers
// forward to Pearl Harbor, the move the book dates for stops 1 and 2 only, so that a harbour raid there has ships to
// find; a player who runs America's navy himself bases his own fleets; and war made on America by a Japan that stands
// outside the Axis is a war with Japan alone, which costs patience once and ends the mending, while the day Japan
// stands beside the Axis the patience is used up and America joins the Allies at the month's close.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
import far from '../data/campaign/far-world.json';
import { setDesk } from '../src/campaign/depth';
import { closeDiplomacy, monthlyDiplomacy } from '../src/campaign/diplomacy';
import { atWar, bloc, createGame, declareWar } from '../src/campaign/game';
import { setCarrierStrike, strikeHarbours, whyNotCarrierStrike } from '../src/campaign/harbourstrike';
import { inPassage } from '../src/campaign/navy';
import { ROUSED, ROUSED_FORWARD, rousedAt, rousedOn, rousedThreat, rousedView, setRoused } from '../src/campaign/roused';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Fleet, Game } from '../src/campaign/types';

const K = 'roused:USA';
function month(g: Game): void {
  endHuman(g);
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
}
/** A grand campaign on the whole world at the stop History's shape, seated as told, with America's patience on. */
function seated(nat: string): Game {
  const g = startOpen(createGame(17, nat));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  setRoused(g, true);
  setCarrierStrike(g, true);
  beginHuman(g);
  return g;
}
const fleet = (g: Game, nat: string, name: string): Fleet => g.fleets.find((f) => f.nat === nat && f.name === name)!;
const said = (g: Game, re: RegExp): number => g.headlines.filter((h) => re.test(h.text)).length;
const pearlOf = (g: Game) => g.byName['Pearl Harbor'];
/** The count set by hand to just past the first mark, as a war a year old would have it. */
const pastForward = (g: Game): void => { g.flags[K] = ROUSED.marks.forward + 6; g.flags[`${K}:at`] = 2; };

let japan: string, america: string;
beforeAll(() => { japan = saveGame(seated('JAP')); america = saveGame(seated('USA')); }, 300000);

describe('the far side: what wears America\'s patience there', () => {
  it('reads on the whole world at the free stop, and Japan\'s old hold on China counts at a tenth', () => {
    const g = loadGame(japan)!;
    expect(rousedOn(g)).toBe(true);
    expect(bloc(g.nations.JAP)).toBeNull(); // (Japan fills it before it stands beside the Axis)
    const raw = g.regions.filter((r) => r.owner === 'CHN' && r.ctrl === 'JAP').reduce((n, r) => n + (r.vp ?? 0), 0);
    expect(raw).toBeGreaterThan(0);
    expect(ROUSED.lived.JAP.CHN).toBe(0.1);
    expect(rousedThreat(g).JAP).toBeCloseTo(raw * 0.1, 5);
    // (So Japan in China alone never moves it: a tenth of that hold is far below what mends each month.)
    expect(rousedThreat(g).JAP * ROUSED.perVP).toBeLessThan(ROUSED.calm);
  });

  it('keeps the book\'s dated fleet rows for stops 1 and 2, and its own rows for the stops that keep no book', () => {
    const rows = (far as unknown as { navy: { moves: { turn: number; fleet: string; base?: string; mark?: string; stops?: number[] }[] } }).navy.moves.filter((m) => m.base === 'Pearl Harbor');
    expect(rows.filter((m) => m.mark === undefined).map((m) => [m.turn, m.fleet, m.stops])).toEqual([[9, 'Pacific Fleet', [1, 2]], [9, 'Pacific Carrier Fleet', [1, 2]]]);
    expect(rows.filter((m) => m.mark !== undefined).map((m) => [m.mark, m.fleet, m.stops])).toEqual([[ROUSED_FORWARD, 'Pacific Fleet', [3, 4, 5]], [ROUSED_FORWARD, 'Pacific Carrier Fleet', [3, 4, 5]]]);
    for (const stop of [1, 2]) {
      const g = loadGame(japan)!;
      g.flags.hist = stop;
      expect(rousedOn(g), `stop ${stop}`).toBe(false);
      expect(rousedView(g)).toBeNull();
    }
  });
});

describe('the fleet goes forward at the first mark', () => {
  let after: string;
  beforeAll(() => {
    const g = loadGame(japan)!;
    const mf = fleet(g, 'JAP', 'Mobile Fleet');
    // Before the mark America's staff keeps its Pacific fleets on the west coast: a raid on Pearl Harbor finds no fleet.
    expect(g.flags[ROUSED_FORWARD]).toBeUndefined();
    expect(fleet(g, 'USA', 'Pacific Fleet').base).not.toBe(pearlOf(g).id);
    expect((strikeHarbours(g, mf.id, (nat) => nat === 'USA').find((x) => x.region === pearlOf(g).id)?.fleets ?? []).join(' ')).not.toMatch(/Pacific Fleet/);
    pastForward(g);
    for (let k = 0; k < 5 && (g.flags[ROUSED_FORWARD] === undefined || fleet(g, 'USA', 'Pacific Fleet').base !== pearlOf(g).id || inPassage(fleet(g, 'USA', 'Pacific Fleet')) || inPassage(fleet(g, 'USA', 'Pacific Carrier Fleet'))); k++) month(g);
    after = saveGame(g);
  }, 300000);

  it('America\'s staff orders the Pacific Fleet and its carriers to Pearl Harbor, told once each', () => {
    const g = loadGame(after)!;
    expect(g.flags[ROUSED_FORWARD]).toBeGreaterThan(0);
    expect(g.flags[`${K}:mark:forward`]).toBe(g.flags[ROUSED_FORWARD]);
    for (const name of ['Pacific Fleet', 'Pacific Carrier Fleet']) {
      const f = fleet(g, 'USA', name);
      expect(f.base, name).toBe(pearlOf(g).id);
      expect(f.port, name).toBe('Pearl Harbor');
      expect(inPassage(f), name).toBe(false);
      expect(g.flags[`moved:${ROUSED_FORWARD}:${name}`], name).toBeGreaterThanOrEqual(g.flags[ROUSED_FORWARD]);
    }
    expect(said(g, /^The Pacific Fleet is ordered forward to Pearl Harbor\.$/)).toBe(1);
    expect(said(g, /^The Pacific Fleet's carriers are ordered forward to Pearl Harbor\.$/)).toBe(1);
    expect(bloc(g.nations.USA)).toBeNull();
  });

  it('and a carrier strike on Pearl Harbor then has a fleet to find', () => {
    const g = loadGame(after)!;
    const mf = fleet(g, 'JAP', 'Mobile Fleet'), pearl = pearlOf(g);
    const h = strikeHarbours(g, mf.id, (nat) => nat === 'USA').find((x) => x.region === pearl.id)!;
    expect(h).toBeTruthy();
    expect(h.fleets.join(' ')).toMatch(/Pacific Fleet/);
    expect(h.why).toMatch(/declare war first/);
    declareWar(g, 'JAP', 'USA');
    expect(whyNotCarrierStrike(g, mf.id, pearl.id) ?? '').not.toMatch(/No enemy warships/);
  });
});

describe('a player\'s own America', () => {
  it('who runs his navy himself bases his own fleets: the mark is passed, and nothing is moved for him', () => {
    const g = loadGame(america)!;
    setDesk(g, 'navy', false);
    pastForward(g);
    month(g); month(g);
    expect(g.flags[ROUSED_FORWARD]).toBeGreaterThan(0);
    expect(fleet(g, 'USA', 'Pacific Fleet').base).not.toBe(pearlOf(g).id);
    expect(said(g, /ordered forward to Pearl Harbor/)).toBe(0);
    expect(rousedView(g)!.marks.map((m) => m.label).join(' ')).not.toMatch(/Pearl Harbor/);
  }, 300000);
});

describe('war made on America by Japan', () => {
  /** Japan, outside the Axis, declares war on an America whose patience is a third gone. */
  const struck = (): Game => {
    const g = loadGame(japan)!;
    g.flags[K] = 30; g.flags[`${K}:at`] = 2;
    declareWar(g, 'JAP', 'USA');
    return g;
  };
  it('outside the Axis is a war with Japan alone: it costs patience once, and the mending ends', () => {
    const g = struck();
    expect(atWar(g, 'JAP', 'USA')).toBe(true);
    expect(bloc(g.nations.USA)).toBeNull();
    expect(atWar(g, 'USA', 'GER')).toBe(false);
    expect(g.flags[`${K}:struck`]).toBe(g.turn);
    expect(rousedAt(g)).toBe(30 + ROUSED.struck);
    expect(g.flags[`${K}:full`]).toBeUndefined();
    const v = rousedView(g)!;
    expect(v.calm).toBe(0);
    expect(v.lines.join(' ')).toMatch(/America is at war, and its temper no longer cools\./);
    // (Once only: a second reading of the same war costs nothing more.)
    const at = rousedAt(g), wear = Object.values(rousedThreat(g)).reduce((a, b) => a + b, 0) * ROUSED.perVP;
    monthlyDiplomacy(g);
    expect(rousedAt(g)).toBeCloseTo(at + wear, 1);
    expect(g.flags[`${K}:full`]).toBeUndefined();
  });

  it('the day Japan stands beside the Axis uses it up, and America joins the Allies at the month\'s close, in true words', () => {
    const g = struck();
    g.nations.JAP.align = 'axis_cobelligerent'; // (as pacific.ts sets it the month Japan stands beside the Axis)
    monthlyDiplomacy(g);
    expect(g.flags[`${K}:full`]).toBe(g.turn);
    closeDiplomacy(g);
    expect(g.flags['event:pearl-harbor-world']).toBe(g.turn);
    expect(bloc(g.nations.USA)).toBe('allies');
    expect(atWar(g, 'USA', 'GER')).toBe(true);
    // No harbour was raided, so the news does not say one was.
    expect(said(g, /Pearl Harbor/)).toBe(0);
    // (A computer's America at war with a member of the Axis joins the Allies as the month opens, world.ts; the
    // entry's event, waiting on its patience, then brings its war with Germany at the month's close, and with Italy once Italy is in the war.)
    expect(said(g, /^The United States joins the Allies: it is at war with Japan/)).toBe(1);
    expect(said(g, /^Japan is at war with the United States, and America's patience is at an end\. America is at war with the whole Axis/)).toBe(1);
  });

  it('and where Japan did raid Pearl Harbor, the news says so', () => {
    const g = struck();
    g.nations.JAP.align = 'axis_cobelligerent'; // (as pacific.ts sets it the month Japan stands beside the Axis)
    g.flags['harbour:JAP:Pearl Harbor'] = g.turn;
    monthlyDiplomacy(g);
    closeDiplomacy(g);
    expect(bloc(g.nations.USA)).toBe('allies');
    expect(said(g, /^Japan attacks the American fleet at Pearl Harbor/)).toBe(1);
    expect(said(g, /patience is at an end/)).toBe(0);
  });
});
