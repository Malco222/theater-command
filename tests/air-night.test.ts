// A night raid flown by the player (release 2, src/battle/air/night.ts, data/battle/air-night.json; the owner's "keep
// going" of 25 December 2026 to "Fly the night raid"). Behind its switch (flyKinds / TC_FLY / TC.airKinds 'night', the
// 3D game's row flyNight), off by default: with it off a night raid goes to the staff exactly as before. With it on: the
// raid card's own night when nobody gives an order, and three choices that change the result (which flares, the
// corkscrew, the height), booked back through fly().
import { afterEach, describe, expect, it } from 'vitest';
import { airAct } from '../src/campaign/airpages';
import { launchRaid, planRaid, raidTargets } from '../src/campaign/airwar';
import { createGame, setWar } from '../src/campaign/game';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import type { Game } from '../src/campaign/types';
import { Rng } from '../src/core/rng';
import { SKY } from '../src/battle/air/book';
import { NIGHT, NightBook, flareAim, flareWord, lampsAt, metres, nightLines } from '../src/battle/air/night';
import { AirSim, airBattle } from '../src/battle/air/sim';
import type { AirPlace } from '../src/battle/air/types';
import type { FieldTicket } from '../src/battle/core/types';
import { airTicket, flyKinds, foughtAir } from '../src/battle/air/ticket';
import { battleCalls } from '../unreal/TheaterCommand/Rules/battle-bridge';

type AirTicket = FieldTicket<AirPlace>;
/** The night's own book inside the battle, for the tests to look at. */
const dark = (s: AirSim): NightBook => (s as unknown as { night: NightBook }).night;

afterEach(() => { flyKinds([]); });

function war(nat = 'UK', foe = 'GER'): Game { const g = startOpen(createGame(7, nat)); setWar(g, nat, foe); return g; }
const aim = (g: Game, place: string, nat = 'UK', kind: 'night' | 'bomb' = 'night'): number => raidTargets(g, kind, nat).find((x) => planRaid(g, kind, x.id, undefined, nat).place === place)!.id;
/** Britain's night raid on Bremen: 48 bombers, night fighters up, the guns of a big port. */
function bremen(): AirTicket {
  flyKinds(['night']);
  const g = war(), { ticket, why } = airTicket(g, 'night', aim(g, 'Bremen'), undefined, 'UK');
  if (!ticket) throw new Error(why ?? 'no ticket');
  return ticket;
}
const again = (t: AirTicket, k: number): AirTicket => ({ ...t, seed: t.seed + k * 7919 });
/** Flown to the end, both sides by the computer; `each` runs before every step. */
function fly(t: AirTicket, each?: (s: AirSim) => void): AirSim {
  const s = airBattle(t, { show: false }) as AirSim;
  s.ai.att = s.ai.def = true;
  for (let i = 0; !s.over && i < 30_000; i++) { each?.(s); s.step(); }
  expect(s.over).toBeTruthy();
  return s;
}
const boxes = (s: AirSim) => s.units.filter((u) => u.side === 'att' && u.air === 'bmr');
const lost = (s: AirSim): number => s.outcome().groups.filter((r) => r.side === 'att').reduce((n, r) => n + r.lostBmr, 0);
const toTarget = (u: { x: number; y: number }): number => Math.hypot(u.x - SKY.target.x, u.y - SKY.target.y);
const mean = (xs: number[]): number => xs.reduce((a, b) => a + b, 0) / xs.length;

describe('the switch', () => {
  it('off: the staff settles a night raid, in the words it always had, and nothing in the game moves', () => {
    const g = war(), t = aim(g, 'Bremen'), before = saveGame(g);
    const r = airTicket(g, 'night', t, undefined, 'UK');
    expect(r.ticket).toBeNull();
    expect(r.why).toMatch(/the staff settles a night raid/);
    flyKinds(['ground']);
    expect(airTicket(g, 'night', t, undefined, 'UK').why).toBe(r.why);
    expect(saveGame(g)).toBe(before);
  });

  it('on: any other raid is ticketed and fought to the byte as with it off', () => {
    const g = war(), t = aim(g, 'Bremen', 'UK', 'bomb');
    const off = airTicket(g, 'bomb', t, undefined, 'UK').ticket!;
    flyKinds(['night']);
    const on = airTicket(g, 'bomb', t, undefined, 'UK').ticket!;
    expect(JSON.stringify(on)).toBe(JSON.stringify(off));
    expect(on.place).not.toHaveProperty('dark');
    const s = fly(on);
    expect(s.view()).not.toHaveProperty('night');
    expect(s.outcome()).not.toHaveProperty('night');
    // The night's orders are nothing to a raid by day.
    const d = airBattle(on, { show: false }) as AirSim;
    expect(d.command({ do: 'air:corkscrew', units: boxes(d).map((u) => u.id) } as never, 'att')).toBe(false);
    expect(d.command({ do: 'air:flares', units: boxes(d).map((u) => u.id), wait: true } as never, 'att')).toBe(false);
  });

  it('on: the ticket carries the dark, the same each time it is asked for, and survives the bridge\'s JSON', () => {
    const t = bremen();
    expect(t.title).toBe('The night raid on Bremen');
    expect(t.place.night).toBe(true);
    expect(t.place.dark!.lamps).toBeGreaterThanOrEqual(NIGHT.lights.least);
    expect(t.place.dark!.lamps).toBeLessThanOrEqual(NIGHT.lights.most);
    expect(t.place.dark!.moon).toBeGreaterThanOrEqual(0);
    expect(t.place.dark!.moon).toBeLessThanOrEqual(1);
    expect(JSON.stringify(bremen())).toBe(JSON.stringify(t));
    expect(JSON.parse(JSON.stringify(t)).place.dark).toEqual(t.place.dark);
  });

  it('asking for the ticket leaves the campaign untouched', () => {
    const g = war(), t = aim(g, 'Bremen'), before = saveGame(g);
    flyKinds(['night']);
    expect(airTicket(g, 'night', t, undefined, 'UK').ticket).toBeTruthy();
    expect(saveGame(g)).toBe(before);
  });
});

describe('the night by itself', () => {
  it('bombing on the red flares is the average night, and the green mostly lie nearer', () => {
    const red: number[] = [], green: number[] = [];
    for (let k = 0; k < 6000; k++) { const N = new NightBook({ lamps: 10, moon: 0 }, 0, new Rng(1000 + k)); red.push(N.flares.red.aim); green.push(N.flares.green.aim); }
    expect(mean(red)).toBeGreaterThan(0.98);
    expect(mean(red)).toBeLessThan(1.02);
    expect(mean(green)).toBeGreaterThan(1.1);
    expect(flareAim(0)).toBeGreaterThan(flareAim(800));
    expect(flareAim(800)).toBeGreaterThan(flareAim(2500));
  });

  it('the red fall first, the green after them, each once', () => {
    const N = new NightBook({ lamps: 10, moon: 0 }, 0, new Rng(5)), F = NIGHT.flares;
    expect(N.drop(F.lead + 1, 1, 10)).toBeNull();
    expect(N.drop(F.lead, 1, 11)!.colour).toBe('red');
    const fell: string[] = [];
    for (let i = 0; i < F.next + 50; i++) { const f = N.drop(F.lead - 85 * i, 1, 12 + i); if (f) fell.push(`${f.colour}@${i + 1}`); }
    expect(fell).toEqual([`green@${F.next}`]);
  });

  it('searchlights move when the guns bite, not how much: one on average at every height', () => {
    for (const band of [0, 1, 2] as const) {
      const N = new NightBook({ lamps: 12, moon: 0 }, 0, new Rng(77 + band)), g = N.of(1), out: number[] = [];
      for (let i = 0; i < 400_000; i++) { N.tick(g, band, true, 0.5); out.push(N.guns(g, band)); }
      expect(mean(out)).toBeGreaterThan(0.97);
      expect(mean(out)).toBeLessThan(1.03);
    }
    // The higher, the longer before a light finds it; under thick cloud no light reaches it and the guns are the guns.
    const N = new NightBook({ lamps: 12, moon: 0 }, 0, new Rng(1));
    expect(N.wait(2)).toBeGreaterThan(N.wait(1));
    expect(N.wait(1)).toBeGreaterThan(N.wait(0));
    const half = new NightBook({ lamps: 12, moon: 0 }, 0.5, new Rng(1));
    expect(half.wait(1)).toBeCloseTo(N.wait(1) * 2, 6);
    const C = new NightBook({ lamps: 12, moon: 0 }, 0.95, new Rng(1));
    expect(C.beams).toBe(false);
    expect(C.guns(C.of(1), 1)).toBe(1);
    for (let i = 0; i < 5000; i++) expect(C.tick(C.of(1), 0, true, 0.5)).toBeNull();
  });

  it('a corkscrew slips the light within seconds, scatters the group, and has to be waited for again', () => {
    const N = new NightBook({ lamps: 24, moon: 0 }, 0, new Rng(3)), g = N.of(1), K = NIGHT.corkscrew;
    let i = 0;
    while (!g.lit && i++ < 100_000) N.tick(g, 0, true, 0.5);
    expect(g.lit).toBeTruthy();
    expect(N.fighters(g)).toBe(1);
    expect(N.screw(g)).toBe(true);
    expect(N.screw(g)).toBe(false);
    expect(N.fighters(g)).toBe(K.fighters);
    for (let t = 0; t <= K.loose; t += 0.5) N.tick(g, 0, true, 0.5);
    expect(g.lit).toBeNull();
    for (let t = 0; t < K.for; t += 0.5) N.tick(g, 0, true, 0.5);
    expect(g.screw).toBe(0);
    expect(g.scatter).toBeGreaterThan(0.9);
    expect(N.screw(g)).toBe(false);
    for (let t = 0; t < Math.max(K.rest, K.gather) + 1; t += 0.5) N.tick(g, 0, true, 0.5);
    expect(g.scatter).toBe(0);
    expect(N.screw(g)).toBe(true);
  });

  it('the lamps grow with what is built there; words are plain', () => {
    expect(lampsAt(0, 0)).toBe(NIGHT.lights.least);
    expect(lampsAt(2, 40)).toBeGreaterThan(lampsAt(1, 40));
    expect(lampsAt(9, 900)).toBe(NIGHT.lights.most);
    expect([200, 1000, 1800].map(flareWord)).toEqual(['good', 'fair', 'poor']);
    expect([12, 312, 949, 1000, 1449].map(metres)).toEqual(['50 m', '300 m', '950 m', '1.0 km', '1.4 km']);
    expect(nightLines({ bombed: [], aim: 1, round: false })).toEqual([]);
    expect(nightLines({ bombed: [{ on: 'red', n: 20, off: 400 }, { on: 'green', n: 10, off: 210 }], aim: 1.31, round: true })[0])
      .toBe('The bombs fell on the red flares, 400 m from the aiming point, and on the green flares, 200 m from the aiming point: better than a usual night (131%). The raid went round again to wait for the green.');
    // (from where most of them bombed: high up they fall wider, low down closer together, at the middle nothing is said)
    const from = (x: 0 | 1 | 2, y: 0 | 1 | 2): string => nightLines({ bombed: [{ on: 'red', n: 20, off: 1_300, from: x }, { on: 'red', n: 10, off: 1_300, from: y }], aim: 0.75, round: false })[0];
    expect(from(2, 1)).toBe('The bombs fell on the red flares, 1.3 km from the aiming point: worse than a usual night (75%). From high up, bombs fall wider.');
    expect(from(0, 2)).toContain('From low down, bombs fall closer together.');
    expect(from(1, 2)).not.toContain('From');
  });
});

describe('the raid flown', () => {
  it('the height is a choice: high up fewer bombers fall and the bombs fall wider, low down the other way round', () => {
    const t = bremen();
    const at = (band: 0 | 1 | 2): AirSim[] => Array.from({ length: 24 }, (_, k) => {
      let told = false;
      return fly(again(t, k), (s) => { if (!told) { told = true; s.command({ do: 'air:band', units: s.units.filter((u) => u.side === 'att' && u.air === 'bmr').map((u) => u.id), band }, 'att'); } });
    });
    const [low, middle, high] = ([0, 1, 2] as const).map(at);
    const aim = (rs: AirSim[]): number => mean(rs.map((s) => s.outcome().night!.aim));
    expect(aim(high) / aim(middle)).toBeCloseTo(NIGHT.height.aim[2], 1);
    expect(aim(low) / aim(middle)).toBeCloseTo(NIGHT.height.aim[0], 1);
    expect(mean(high.map(lost))).toBeLessThan(mean(middle.map(lost)));
    expect(mean(low.map(lost))).toBeGreaterThan(mean(middle.map(lost)));
    expect(NIGHT.height.aim[1]).toBe(1); // (the raid card reckons on the middle height)
  });

  it('with no order it is the raid card\'s night: losses within a tenth of the card over 60 raids, and a usual night\'s bombing', () => {
    const t = bremen(), runs = Array.from({ length: 60 }, (_, k) => fly(again(t, k)));
    const card = t.place.forecast.bmr;
    expect(Math.abs(mean(runs.map(lost)) / card - 1)).toBeLessThan(0.1);
    expect(Math.abs(mean(runs.map((s) => s.outcome().night!.aim)) - 1)).toBeLessThan(0.1);
    // Nobody went round, nobody corkscrewed, everyone bombed on the red.
    for (const s of runs) for (const u of boxes(s)) { const g = dark(s).of(u.id); expect(g.been).toBe(false); expect(g.screw + g.rest + g.scatter).toBe(0); if (u.dropped) expect(g.on).toBe('red'); }
  }, 60_000);

  it('going round for the green costs bombers and time, and mostly bombs better', () => {
    const t = bremen(), N = 40;
    const plain = Array.from({ length: N }, (_, k) => fly(again(t, k)));
    const round = Array.from({ length: N }, (_, k) => {
      let told = false;
      return fly(again(t, k), (s) => { if (!told && dark(s).flares.red.at !== null) told = s.command({ do: 'air:flares', units: boxes(s).map((u) => u.id), wait: true } as never, 'att'); });
    });
    expect(mean(round.map(lost))).toBeGreaterThan(mean(plain.map(lost)) * 1.15);
    expect(mean(round.map((s) => s.outcome().night!.aim))).toBeGreaterThan(mean(plain.map((s) => s.outcome().night!.aim)) * 1.1);
    expect(mean(round.map((s) => s.t))).toBeGreaterThan(mean(plain.map((s) => s.t)) + 30);
    for (const s of round) expect(s.outcome().night!.told.join(' ')).toMatch(/went round again/);
  }, 60_000);

  it('corkscrewing as the night fighters close saves bombers', () => {
    const t = bremen(), N = 40;
    const plain = mean(Array.from({ length: N }, (_, k) => lost(fly(again(t, k)))));
    const screw = mean(Array.from({ length: N }, (_, k) => lost(fly(again(t, k), (s) => {
      const u = boxes(s).filter((b) => b.n > 0 && b.contacts.length && (b.dropped || toTarget(b) > SKY.flakR));
      if (u.length) s.command({ do: 'air:corkscrew', units: u.map((x) => x.id) } as never, 'att');
    }))));
    expect(screw).toBeLessThan(plain * 0.9);
    expect(screw).toBeGreaterThan(plain * 0.5);
  }, 60_000);

  it('the circle closes on itself and nobody bombs while it turns; called back in, a group turns in at once', () => {
    const t = bremen();
    let start: { x: number; y: number } | null = null, end: { x: number; y: number } | null = null, back = false, most = 0;
    fly(t, (s) => {
      const u = boxes(s)[0], g = dark(s).of(u.id);
      if (!g.wait && !g.been) s.command({ do: 'air:flares', units: [u.id], wait: true } as never, 'att');
      if (g.round && !start) start = { x: u.x, y: u.y };
      if (g.round) { most = Math.max(most, g.round.p); expect(u.dropped).toBe(0); expect(Math.abs(Math.hypot(u.x - g.round.x, u.y - g.round.y) - NIGHT.round.r)).toBeLessThan(1); }
      if (start && !end && g.been) end = { x: u.x, y: u.y };
    });
    expect(most).toBeGreaterThan(0.95);
    expect(Math.hypot(end!.x - start!.x, end!.y - start!.y)).toBeLessThan(150);
    const s = fly(t, (q) => {
      const u = boxes(q)[0], g = dark(q).of(u.id);
      if (!back && !g.wait) q.command({ do: 'air:flares', units: [u.id], wait: true } as never, 'att');
      if (!back && g.round && g.round.p > 0.3) { back = q.command({ do: 'air:flares', units: [u.id], wait: false } as never, 'att'); expect(g.round).toBeNull(); }
    });
    expect(back).toBe(true);
    expect(boxes(s)[0].dropped).toBeGreaterThan(0);
  });

  it('a group flies to the flares it bombs on, wherever they fell, and the defenders wait over them', () => {
    const t = bremen();
    let widest = 0, waited = 0;
    for (let k = 0; k < 6; k++) {
      let at: { x: number; y: number } | null = null;
      const s = fly(again(t, k), (q) => {
        const u = boxes(q)[0], M = dark(q).best(dark(q).of(u.id));
        if (at || !M) return;
        if (u.dropped) at = { x: u.x - u.lane - M.x, y: M.y - u.y };
        for (const v of q.units) {
          if (v.side !== 'def' || v.job.do !== 'patrol' || v.job.x !== SKY.target.x || v.job.y !== SKY.target.y) continue;
          const [x, y, foe] = (q as unknown as { aimAt(w: typeof v): [number, number, unknown?] }).aimAt(v);
          if (!foe) { waited++; expect([x, y]).toEqual([M.x, M.y]); }
        }
      });
      const off = dark(s).flares.red.off;
      widest = Math.max(widest, off);
      expect(at).not.toBeNull();
      // (on their line, and as far short of them as the bombs fly on: the ring's edge less the bomb run)
      expect(Math.abs(at!.x)).toBeLessThan(400);
      expect(at!.y).toBeGreaterThan(SKY.target.r - SKY.run * SKY.speed.bmr - 600);
      expect(at!.y).toBeLessThan(SKY.target.r);
    }
    expect(waited).toBeGreaterThan(0);
    expect(widest).toBeGreaterThan(500); // (one of the six fell well off the aiming point, or this shows nothing)
  }, 60_000);

  it('only the raid\'s own side gives the night\'s orders, and only to its bombers', () => {
    const s = airBattle(bremen(), { show: false }) as AirSim, ids = s.units.map((u) => u.id);
    expect(s.command({ do: 'air:corkscrew', units: ids } as never, 'def')).toBe(false);
    expect(s.command({ do: 'air:flares', units: ids, wait: true } as never, 'def')).toBe(false);
    expect(s.command({ do: 'air:flares', units: ids, wait: true } as never, 'att')).toBe(true);
    expect(s.command({ do: 'air:flares', units: ids, wait: false } as never, 'att')).toBe(true);
    expect(s.command({ do: 'air:corkscrew', units: ids } as never, 'att')).toBe(true);
  });

  it('is the same battle twice from one seed, orders and all', () => {
    const t = bremen(), run = (): string => JSON.stringify(fly(t, (s) => { if (s.t > 300 && s.t < 301) { s.command({ do: 'air:flares', units: boxes(s).map((u) => u.id), wait: true } as never, 'att'); s.command({ do: 'air:corkscrew', units: boxes(s).map((u) => u.id) } as never, 'att'); } }).outcome());
    expect(run()).toBe(run());
  });
});

describe('what the 3D game reads, and what the campaign books', () => {
  it('the view tells the flares, the lights and each bomber group\'s state', () => {
    // (A night the cloud leaves open to the lights.)
    const t = bremen(), s = airBattle({ ...t, place: { ...t.place, cloud: { ...t.place.cloud!, cover: 0.2 } } }) as AirSim; s.ai.att = s.ai.def = true;
    const seen = new Set<string>(), said: string[] = [];
    for (let i = 0; !s.over && i < 30_000; i++) {
      if (dark(s).flares.red.at !== null && !seen.has('asked')) { seen.add('asked'); s.command({ do: 'air:flares', units: boxes(s).map((u) => u.id), wait: true } as never, 'att'); s.command({ do: 'air:corkscrew', units: boxes(s).map((u) => u.id) } as never, 'att'); }
      s.step();
      const v = s.view() as ReturnType<AirSim['view']>;
      expect(v.night!.lamps).toBeGreaterThan(0);
      for (const f of v.night!.flares) seen.add(`flare ${f.colour}`);
      for (const u of v.units) for (const k of ['flares', 'been', 'round', 'screw', 'rest', 'lit']) if (u.extra && k in u.extra) { seen.add(k); expect(u.side).toBe('att'); }
      for (const e of v.events) { if (e.what.startsWith('air:')) seen.add(e.what); if (e.text) said.push(e.text); }
    }
    for (const k of ['flare red', 'flare green', 'flares', 'been', 'round', 'screw', 'rest', 'lit', 'air:flares', 'air:lit', 'air:unlit', 'air:round', 'air:corkscrew', 'air:bombs']) expect([...seen]).toContain(k);
    expect(said.join('\n')).toMatch(/The red flares are down, .* from the aiming point: /);
    expect(said.join('\n')).toMatch(/Night fighters are on /);
    expect(said.join('\n')).toMatch(/Searchlights have caught /);
    expect(said.join('\n')).toMatch(/bombers over the target, on the (red|green) flares\./);
    // No raw text of the grammar's own marks gets out.
    expect(said.join('\n')).not.toMatch(/[{}[\]|]/);
  });

  /** Germany's night raid on Lorraine through the bridge, with orders given on the way. */
  function lorraine() {
    const g = startOpen(createGame(7, 'GER'));
    for (const w of ['UK', 'FRA']) setWar(g, 'GER', w);
    const t = aim(g, 'Lorraine', 'GER'), ids = planRaid(g, 'night', t, undefined, 'GER').picked;
    const TC = battleCalls({ game: () => g, attack: () => null, raid: (k, tg, i, f) => airAct(g, `raid:${k}:${tg}:${i.join('.')}`, f) });
    return { g, t, ids, TC };
  }

  it('the bridge opens it, takes its orders, and the after card tells of the flares', () => {
    const { g, t, ids, TC } = lorraine();
    expect(TC.airLook('night', t, ids).ticket).toBeNull();
    expect(TC.airKinds(['night']).kinds).toEqual(['night']);
    expect(TC.airLook('night', t, ids).ticket!.place.dark!.lamps).toBeGreaterThan(0);
    const st = TC.airStart('night', t, ids)!, sky = st.sky as unknown as { place: { dark: { lamps: number } } };
    expect(sky.place.dark.lamps).toBeGreaterThan(0);
    const bmr = (st.view.units as { id: number; side: string; extra: { job?: string; flares?: string; per: number } }[]).filter((u) => u.extra.flares === 'red').map((u) => u.id);
    expect(bmr.length).toBeGreaterThan(0);
    expect(TC.battleOrder({ do: 'air:flares', units: bmr, wait: true }).ok).toBe(true);
    TC.battleSpeed(4);
    let v: any = null, turned = false;
    for (let k = 0; k < 3000 && !(v && v.over); k++) {
      v = TC.battleTick(5);
      if (!turned && v.night.flares.length) turned = TC.battleOrder({ do: 'air:corkscrew', units: bmr }).ok;
    }
    expect(turned).toBe(true);
    expect(v.over).toBeTruthy();
    const before = g.airReports.length, out: any = TC.battleEnd();
    expect(out.ok).toBe(true);
    expect(g.airReports.length).toBe(before + 1);
    expect(JSON.stringify(out.after)).toMatch(/The bombs fell on the (red|green) flares, /);
    expect(JSON.stringify(out.after)).toMatch(/went round again to wait for the green/);
  });

  it('the campaign books the field\'s own losses, and bombs that counted for more do more harm', () => {
    const { g, t, ids } = lorraine();
    flyKinds(['night']);
    const o = fly(airTicket(g, 'night', t, ids, 'GER').ticket!).outcome(), f = foughtAir(o)!;
    expect(f.night).toEqual(o.night);
    expect(o.night!.told.length).toBe(1);
    const book = (aims: number) => {
      const q = lorraine(), h = airTicket(q.g, 'night', t, ids, 'GER').ticket!;
      expect(h).toBeTruthy();
      const rep = launchRaid(q.g, 'night', t, ids, 'GER', { ...f, night: { aim: aims, told: [] } })!;
      return rep;
    };
    const usual = book(1), good = book(1.5), poor = book(0.4);
    const down = (r: typeof usual): number => r.att.reduce((n, x) => n + x.lostBmr, 0);
    expect(down(usual)).toBe(down(good));
    expect(down(usual)).toBe(down(poor));
    const at = o.groups.filter((r) => r.side === 'att').reduce((n, r) => n + r.lostBmr, 0);
    expect(down(usual)).toBe(at);
    expect(good.dropped).toBe(usual.dropped);
    expect(good.worth!).toBeGreaterThan(usual.worth!);
    expect(usual.worth!).toBeGreaterThan(poor.worth!);
  });
});
