// What an attack would cost, in words by the player's pointer (release 2, the screen's row `odds`; outlook.ts): it
// changes nothing in the battle, says nothing it could not know, and its words come true in battles played out.
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/land-bridge';
import { withTeams } from '../src/battle/land';
import { livePiece } from '../src/battle/land/live';
import { outlook, OUTLOOK, type OutlookWord } from '../src/battle/land/outlook';
import { LandBattle } from '../src/battle/land/sim';
import { PRACTICE_GROUNDS, practiceTicket } from '../src/battle/land/sample';
import type { LandUnit } from '../src/battle/land/units';
import type { FieldTicket, Side } from '../src/battle/core/types';
import type { LandPlace } from '../src/battle/land/field';

type Calls = Record<string, (...a: unknown[]) => any>;
const LAND_TC = (globalThis as unknown as { TC: Calls }).TC;
const live = (u: LandUnit): boolean => u.state === 'steady' || u.state === 'wavering';
const RULES = { pierce: true, sight: true, longshot: true, stand: true, facing: true, teams: true, escort: true } as const;

/** A battle on a practice ground, the player's side on 'me' left to its staff, with the rules the game fights with. */
function battle(ground: number, seed: number, me: Side): LandBattle {
  const t = withTeams(practiceTicket(PRACTICE_GROUNDS[ground % PRACTICE_GROUNDS.length], { seed, date: seed % 2 ? 'June 1943' : 'July 1944', nat: seed % 2 ? { att: 'USA', def: 'GER' } : { att: 'SOV', def: 'GER' } })) as FieldTicket<LandPlace>;
  t.att.human = me === 'att'; t.def.human = me === 'def';
  const b = new LandBattle(t);
  b.hideOn(); b.measured = true; b.standRule = true; b.faceRule = true; b.teamsRule = true; b.pierce = true; b.sight = true; b.long = true; b.escort = true;
  for (const s of ['att', 'def'] as const) b.command({ do: 'auto', side: s, on: true }, s);
  return b;
}

describe('what an attack would cost', () => {
  it('a battle asked at every step is the battle not asked', () => {
    for (const [g, me] of [[0, 'att'], [2, 'def'], [4, 'att']] as const) {
      const plain = battle(g, 41, me), asked = battle(g, 41, me);
      let words = 0;
      for (let k = 0; !asked.over && k < 20000; k++) {
        const mine = asked.units.filter((u) => u.side === me), foes = asked.units.filter((u) => u.side !== me);
        if (outlook(asked, [mine[k % mine.length].id, mine[(k * 3 + 1) % mine.length].id], foes[k % foes.length].id, me)) words++;
        plain.step(); asked.step();
      }
      expect(words).toBeGreaterThan(200);
      expect(asked.over).toEqual(plain.over);
      const state = (b: LandBattle): unknown => b.units.map((u) => [u.id, u.x, u.y, u.str, u.mor, u.state, u.engaged]);
      expect(state(asked)).toEqual(state(plain));
      expect(asked.t).toBe(plain.t);
    }
  });

  it('says nothing where nothing honest can be said', () => {
    const L = livePiece('normandy-1944', 11, { me: 'att', ...RULES });
    const foot = L.sim.units.filter((u) => u.side === 'att' && u.kind === 'inf'), guns = L.sim.units.filter((u) => u.side === 'att' && u.kind === 'art');
    // (before the clock runs)
    expect(L.outlook([foot[0].id], L.sim.units.find((u) => u.side === 'def')!.id)).toBeNull();
    L.tick(150, 5000);
    const met = L.sim.units.find((u) => u.side === 'def' && live(u) && !u.hid && L.sim.known(u) && !L.sim.ring(u))!;
    const ask = (ids: number[], target = met.id) => outlook(L.sim, ids, target, 'att');
    const said = ask([foot[0].id])!;
    expect(said.price).toBeGreaterThan(0);
    // (guns alone fire from where they stand, and add nothing to a word on those who go; nor does an enemy's block)
    expect(ask(guns.map((u) => u.id))).toBeNull();
    expect(ask([foot[0].id, ...guns.map((u) => u.id), met.id])).toEqual(said);
    // (his own, nobody, and a battle of its own: more than he can point at one enemy)
    expect(ask([foot[0].id], foot[1].id)).toBeNull();
    expect(ask([foot[0].id], 99999)).toBeNull();
    expect(ask([])).toBeNull();
    const go = L.sim.units.filter((u) => u.side === 'att' && u.kind !== 'art').map((u) => u.id);
    expect(go.length).toBeGreaterThan(OUTLOOK.upTo);
    expect(ask(go.slice(0, OUTLOOK.upTo))).not.toBeNull();
    expect(ask(go.slice(0, OUTLOOK.upTo + 1))).toBeNull();
    // (an enemy hidden, running, gone; one of his running)
    for (const [k, v] of [['hid', true], ['state', 'routing'], ['state', 'gone']] as const) {
      const was = (met as unknown as Record<string, unknown>)[k];
      (met as unknown as Record<string, unknown>)[k] = v;
      expect(ask([foot[0].id])).toBeNull();
      (met as unknown as Record<string, unknown>)[k] = was;
    }
    foot[0].state = 'routing';
    expect(ask([foot[0].id])).toBeNull();
  });

  it('an enemy he has not met, and one hidden, are neither told of nor counted', () => {
    const L = livePiece('normandy-1944', 11, { me: 'att', fog: true, seen: [], ...RULES });
    L.tick(1, 100);
    const mine = L.sim.units.find((u) => u.side === 'att' && u.kind === 'inf')!;
    const unmet = L.sim.units.filter((u) => u.side === 'def' && !L.sim.known(u));
    expect(unmet.length).toBeGreaterThan(0);
    for (const e of unmet) expect(L.outlook([mine.id], e.id)).toBeNull();
    // (one beside the enemy he points at, hidden: the same answer as if it were not there)
    let held = 0;
    for (const ground of [0, 1, 2, 3]) {
      const b = battle(ground, 7, 'att');
      while (!b.over && b.t < 120) b.step();
      const us = b.units.filter((u) => u.side === 'att' && live(u) && u.kind === 'inf').slice(0, 1).map((u) => u.id);
      const met = b.units.filter((u) => u.side === 'def' && live(u) && !u.hid && b.known(u));
      for (const e of met) for (const other of met) {
        const all = outlook(b, us, e.id, 'att');
        if (other === e || !all) continue;
        const x = other.x;
        other.x = 1e6; const away = outlook(b, us, e.id, 'att'); other.x = x;
        if (away!.near === all.near) continue;
        other.hid = true; const hidden = outlook(b, us, e.id, 'att'); other.hid = false;
        expect(hidden).toEqual(away); held++;
      }
    }
    expect(held).toBeGreaterThan(3);
  });

  it('an enemy behind his own front costs more than the same enemy with nobody before him', () => {
    let tried = 0;
    for (const ground of [0, 1, 2, 3]) {
      const b = battle(ground, 7, 'att');
      while (!b.over && b.t < 60) b.step();
      const us = b.units.find((u) => u.side === 'att' && live(u) && u.kind === 'inf')!;
      for (const e of b.units.filter((u) => u.side === 'def')) {
        const said = outlook(b, [us.id], e.id, 'att');
        if (!said?.ahead) continue;
        // (those between him and it, sent back out of everybody's reach)
        const kept = b.units.map((o) => [o, o.x] as const);
        for (const o of b.units) if (o.side === 'def' && o !== e) o.x = 1e6;
        const alone = outlook(b, [us.id], e.id, 'att')!;
        for (const [o, x] of kept) o.x = x;
        expect(alone.ahead).toBe(0);
        expect(alone.price).toBeLessThan(said.price); tried++;
      }
    }
    expect(tried).toBeGreaterThan(5);
  });

  it('the 3D game is told in one short line', () => {
    LAND_TC.landStart('normandy-1944', 11, { me: 'att', ...RULES });
    LAND_TC.landTick(150, 5000);
    const view = LAND_TC.landTick(1, 50).views.at(-1).units as { id: number; side: string; kind?: string; known?: boolean; state: string; hid?: number; ring?: number[] }[];
    const mine = view.find((u) => u.side === 'att' && u.kind === 'inf')!, foe = view.find((u) => u.side === 'def' && u.known !== false && u.state === 'steady' && !u.hid && !u.ring)!;
    expect(LAND_TC.landOutlook([mine.id], foe.id)).toEqual({ ok: true, note: expect.stringMatching(/^(good|even|costly|dear) \d+\.\d \d+ \d+$/) });
    expect(LAND_TC.landOutlook([mine.id], mine.id)).toEqual({ ok: true, note: '' });
    LAND_TC.landEnd();
  });

  it('the words come true: what each attack gave and took in battles played out', () => {
    const came: Record<OutlookWord, { n: number; ahead: number; did: number; took: number }> = { good: { n: 0, ahead: 0, did: 0, took: 0 }, even: { n: 0, ahead: 0, did: 0, took: 0 }, costly: { n: 0, ahead: 0, did: 0, took: 0 }, dear: { n: 0, ahead: 0, did: 0, took: 0 } };
    for (let g = 0; g < PRACTICE_GROUNDS.length; g++) for (let seed = 1; seed <= 4; seed++) {
      const me: Side = (g + seed) % 2 ? 'att' : 'def';
      const b = battle(g, seed * 13 + 700, me);
      // (every blow's harm, by who struck whom)
      const harm: [number, number, number][] = [];
      const raw = b as unknown as { suffer: (t: LandUnit, dmg: number, nerve: number, from?: [LandUnit, number][], ...rest: unknown[]) => void }, suffer = raw.suffer.bind(b);
      raw.suffer = (on, dmg, nerve, from = [], ...rest) => { for (const [by, d] of from) harm.push([by.id, on.id, d]); suffer(on, dmg, nerve, from, ...rest); };
      let r = seed * 977 + g * 31; const roll = (n: number): number => { r = (r * 16807) % 2147483647; return r % n; };
      let at: { us: LandUnit[]; e: LandUnit; word: OutlookWord; from: number; met: number } | null = null;
      while (!b.over && b.t < 900) {
        if (!at && b.t > 40) {
          const foes = b.units.filter((e) => e.side !== me && live(e) && !e.hid && b.known(e)), e = foes[roll(Math.max(1, foes.length))];
          const near = e ? b.units.filter((u) => u.side === me && live(u) && u.kind !== 'art' && u.kind !== 'fort' && Math.hypot(u.x - e.x, u.y - e.y) < 1000).sort((p, q) => Math.hypot(p.x - e.x, p.y - e.y) - Math.hypot(q.x - e.x, q.y - e.y)).slice(0, 1 + roll(3)) : [];
          const said = e && near.length ? outlook(b, near.map((u) => u.id), e.id, me) : null;
          if (said) { harm.length = 0; b.command({ do: 'attack', units: near.map((u) => u.id), target: e.id }, me); at = { us: near, e, word: said.word, from: b.t, met: -1 }; }
        }
        b.step();
        if (!at) { harm.length = 0; continue; }
        if (at.met < 0 && (at.us.some((u) => u.engaged === at!.e.id) || b.t - at.from > 120)) at.met = b.t;
        if (b.over || !live(at.e) || !at.us.some(live) || (at.met >= 0 && b.t - at.met > 60)) {
          const ids = at.us.map((u) => u.id), did = harm.reduce((s, h) => s + (ids.includes(h[0]) ? h[2] : 0), 0), took = harm.reduce((s, h) => s + (ids.includes(h[1]) ? h[2] : 0), 0);
          if (at.met >= 0 && b.t - at.met >= 20 && did + took > 0.05) { const c = came[at.word]; c.n++; c.did += did; c.took += took; if (did > took) c.ahead++; }
          at = null;
        }
      }
    }
    const price = (w: OutlookWord): number => came[w].took / came[w].did, share = (w: OutlookWord): number => came[w].ahead / came[w].n;
    for (const w of ['good', 'even', 'costly', 'dear'] as const) expect(came[w].n).toBeGreaterThan(7);
    // Each word dearer than the one before it, and the last two what they say.
    expect(price('good')).toBeLessThan(price('even'));
    expect(price('even')).toBeLessThan(price('costly'));
    expect(price('costly')).toBeLessThan(price('dear'));
    expect(share('good')).toBeGreaterThan(share('costly'));
    expect(share('dear')).toBeLessThan(0.25);
    expect(price('costly')).toBeGreaterThan(1.2);
    expect(price('dear')).toBeGreaterThan(1.8);
  }, 120000);
});
