// An aircraft going down out of control that runs into a bomber of the box (switch 'crash', src/battle/air/crash.ts;
// Brian, 25 December 2026: "if a plane is spiring out of of formation and going down it can hit and take down another
// plane", "have the other planes aware and try to avoid if possible", "but have the physics be real that they can hit
// each other", "enemy planes going down can take out bombers to if they cant control it"). Off, nothing of it. On, a
// bomber is struck only where the way down really meets her and she has had no time to get clear; she is a whole
// aircraft lost on top of what the guns were owed, at the moment the two meet, and the scene is told which struck which.
import { afterEach, describe, expect, it } from 'vitest';
import { Rng } from '../src/core/rng';
import { AirSim } from '../src/battle/air/sim';
import { airRules, airRulesOff } from '../src/battle/air/rules';
import { SKY } from '../src/battle/air/book';
import { airTicket } from '../src/battle/air/ticket';
import { planRaid, raidTargets } from '../src/campaign/airwar';
import { createGame, setWar } from '../src/campaign/game';
import { startOpen } from '../src/campaign/staff';
import { apart, crashThrough, placeOf, type CrashBox, type Faller } from '../src/battle/air/crash';
import type { AirPlace } from '../src/battle/air/types';
import type { FieldTicket } from '../src/battle/core/types';

type Ticket = FieldTicket<AirPlace>;
interface Spread { bremen: (escorted: boolean, defence?: number) => { t: Ticket } }
const spread = (): Promise<Spread> => import(/* @vite-ignore */ ['..', 'tools', 'air-record', 'spread'].join('/')) as Promise<Spread>;
const fly = (t: Ticket, seed: number, on: boolean, show = false): AirSim => {
  airRulesOff();
  airRules({ crash: on });
  const s = new AirSim({ ...t, seed }, { show });
  s.ai.att = true; s.ai.def = true;
  let g = 0;
  while (!s.over && g++ < 200_000) s.step();
  return s;
};
/** Germany's first raid on the bases in Alsace, 300 bombers with their fighters, met by the French and the British. */
const alsace = (): Ticket => {
  const g = startOpen(createGame(7, 'GER'));
  for (const w of ['UK', 'FRA']) setWar(g, 'GER', w);
  const id = raidTargets(g, 'bomb', 'GER').find((x) => planRaid(g, 'bomb', x.id, undefined, 'GER').place === 'Alsace')!.id;
  const day = planRaid(g, 'bomb', id, undefined, 'GER');
  const ids = [...day.picked, ...day.seats.filter((s) => !s.why && !s.picked && s.kind === 'ftr').map((s) => s.id)];
  return airTicket(g, 'bomb', id, ids, 'GER').ticket!;
};
const lost = (s: AirSim): any[] => s.history().filter((e: any) => e.what === 'air:lost');

const BOX: CrashBox = { n: 23, engines: 4, open: 'tight', speed: SKY.speed.bmr, skill: 0.5 };
const WING: Faller = { how: 'wing', roll: 1, engines: 4, ftr: false };
/** Of so many ways down, how many struck a bomber, and how many made one break away. */
const tally = (f: Faller, box: CrashBox, n = 1500): { struck: number; clear: number } => {
  const rng = new Rng(11);
  let struck = 0, clear = 0;
  for (let k = 0; k < n; k++) {
    const m = crashThrough(rng, { ...f, roll: k % 2 ? 1 : -1 }, box);
    if (m?.struck) struck++;
    if (m?.clear.length) clear++;
  }
  return { struck: struck / n, clear: clear / n };
};

afterEach(() => airRulesOff());

describe('the way down through the box', () => {
  it('lays the box as the 3D game draws it: no two airframes within 50 feet of each other in it', () => {
    for (const open of ['tight', 'loose', 'broken'] as const) for (const engines of [2, 4]) {
      const at = Array.from({ length: 48 }, (_, k) => placeOf(k, { ...BOX, engines, open }));
      for (let i = 0; i < at.length; i++) for (let j = 0; j < i; j++) {
        const [span, long] = SKY.crash.frame[engines > 2 ? 'bmr4' : 'bmr2'], wing: [number, number, number] = [span / 2, 0, 0], body: [number, number, number] = [0, long / 2, 0];
        const d = Math.min(...[wing, body].flatMap((a) => [wing, body].map((b) => apart(at[i], a, at[j], b))));
        expect(d, `${open} ${engines} ${i} ${j}`).toBeGreaterThan(15);
      }
    }
  });

  it('measures how far one airframe is from another', () => {
    expect(apart([0, 0, 0], [5, 0, 0], [0, 0, 7], [0, 5, 0])).toBeCloseTo(7);
    expect(apart([0, 0, 0], [5, 0, 0], [12, 0, 0], [4, 0, 0])).toBeCloseTo(3);
    expect(apart([0, 0, 0], [5, 0, 0], [3, 0, 0], [0, 4, 0])).toBeCloseTo(0);
  });

  it('a bomber out of control may strike another, most fall clear, and some of those it comes at get out of its way', () => {
    const wing = tally(WING, BOX), spin = tally({ ...WING, how: 'spin' }, BOX), burn = tally({ ...WING, how: 'burn' }, BOX);
    expect(wing.struck).toBeGreaterThan(0.05);
    expect(wing.struck).toBeLessThan(0.35);
    expect(wing.clear).toBeGreaterThan(0.03);
    // (a spin is seen coming a moment longer than a wing torn off: more get clear, fewer are struck)
    expect(spin.clear).toBeGreaterThan(wing.clear);
    expect(spin.struck).toBeLessThan(wing.struck);
    expect(spin.struck).toBeGreaterThan(0.03);
    // (one on fire was mostly held clear of the others)
    expect(burn.struck).toBeLessThan(spin.struck);
    // (and one still flown down by its pilots strikes nobody)
    expect(tally({ ...WING, how: 'glide' }, BOX, 200)).toEqual({ struck: 0, clear: 0 });
  });

  it('a fighter shot down in its pass may run into the bomber it was going for', () => {
    for (const pass of ['headon', 'astern', 'quarter'] as const) {
      const f = tally({ how: 'spin', roll: 1, engines: 1, ftr: true, pass }, BOX, 3000);
      expect(f.struck, pass).toBeGreaterThan(0);
      expect(f.struck, pass).toBeLessThan(0.2);
    }
  });

  it('good crews are struck less often than new ones, an opened box less than a tight one, and one alone never by her own', () => {
    const good = tally(WING, { ...BOX, skill: 1 }, 4000), green = tally(WING, { ...BOX, skill: 0 }, 4000);
    expect(good.struck).toBeLessThan(green.struck);
    expect(tally(WING, { ...BOX, open: 'broken' }, 4000).struck).toBeLessThan(tally(WING, BOX, 4000).struck);
    expect(crashThrough(new Rng(3), WING, { ...BOX, n: 0 })).toBeNull();
  });
});

describe('in the battle', () => {
  it('off, nobody is struck by one the battle flies down, and nothing of it is told', async () => {
    const { bremen } = await spread();
    const h = lost(fly(bremen(true).t, 3, false, true));
    expect(h.length).toBeGreaterThan(5);
    expect(h.some((e) => e.extra.strikes || e.extra.clear || e.extra.foe)).toBe(false);
  });

  it('on, each bomber struck is a loss of its own, told when the two meet, by the one that struck her', async () => {
    const { bremen } = await spread();
    let struck = 0, foe = 0, clear = 0;
    const raids: [Ticket, number][] = [[bremen(true).t, 8], [bremen(false).t, 8], [alsace(), 6]];
    for (const [t, seeds] of raids) for (let seed = 1; seed <= seeds; seed++) {
      const s = fly(t, seed, true), h = lost(s), by = new Map(h.map((e) => [e.extra.fid, e]));
      for (const u of s.units.filter((x) => x.air === 'bmr')) expect(u.n).toBeGreaterThanOrEqual(0);
      for (const e of h.filter((x) => x.extra.strikes)) {
        const hers = h.filter((x) => x.extra.how === 'struck' && x.extra.with === e.extra.fid);
        expect(hers.length).toBeLessThanOrEqual(1);
        if (!hers.length) continue; // (her box had gone, or the battle was over)
        const late = (hers[0].t - e.t) * SKY.scale;
        expect(late).toBeGreaterThanOrEqual(e.extra.strikes.at - 0.11);
        expect(late).toBeLessThanOrEqual(e.extra.strikes.at + 0.35);
        expect(hers[0].unit).toBe(e.extra.strikes.box);
      }
      for (const e of h.filter((x) => x.extra.how === 'struck')) {
        const f = by.get(e.extra.with);
        expect(f, 'what struck her was lost before her').toBeTruthy();
        expect(f.extra.strikes.box).toBe(e.unit);
        expect(!!e.extra.foe).toBe(s.unit(f.unit)!.air === 'ftr');
        struck++;
        if (e.extra.foe) foe++;
      }
      for (const e of h.filter((x) => x.extra.clear)) {
        clear++;
        for (const at of e.extra.clear.at) { expect(at).toBeGreaterThan(0); expect(at).toBeLessThanOrEqual(SKY.crash.look); }
      }
    }
    expect(struck).toBeGreaterThan(5);
    expect(foe).toBeGreaterThan(0);
    expect(clear).toBeGreaterThan(5);
  }, 60_000);

  it('the two of a collision are both there to be seen going down', async () => {
    const { bremen } = await spread();
    for (let seed = 1; seed <= 24; seed++) {
      const h = lost(fly(bremen(seed % 2 === 0).t, seed, true));
      for (const e of h.filter((x) => x.extra.how === 'struck')) {
        expect(e.extra.models, `raid ${seed}, the one struck`).toBeGreaterThan(0);
        expect(h.find((x) => x.extra.fid === e.extra.with).extra.models, `raid ${seed}, the one that struck her`).toBeGreaterThan(0);
      }
    }
  }, 60_000);

  it('the battle watched and the battle not watched end the same', async () => {
    const { bremen } = await spread();
    for (const seed of [1, 2, 3]) expect(JSON.stringify(fly(bremen(true).t, seed, true, true).outcome())).toBe(JSON.stringify(fly(bremen(true).t, seed, true, false).outcome()));
  }, 60_000);
});
