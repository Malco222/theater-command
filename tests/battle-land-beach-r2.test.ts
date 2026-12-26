// The beach landing on the land field (release 2; Brian, 2026-12-26, on the card "Build the beach landing first for your
// WW2 game's sea invasion?": "Build the beach landing first"). A place with a shore (LandPlace.shore) is fought on a
// beach: the sea along the attacker's edge, the surf, the sand rising to a dune line under the defence's guns. The
// attack begins in its landing craft, runs in, wades ashore and fights its way up the sand. The card has priced the
// landing already, and the field shares out the card's own power, so the beach is drawn and never priced again (b418):
// measured against the same armies on open country it wins no more often, and within a tenth as often. No shore on
// the place, and the field is the one it always was.
import { describe, expect, it } from 'vitest';
import { diceChance, runOut, type FieldEvent } from '../src/battle/core';
import { LAND, LandBattle, sampleTicket } from '../src/battle/land';
import { BEACH, FIELD, GROUNDS, buildField, groundAt, heightAt, type LandPlace, type Shore } from '../src/battle/land/field';

const MID: Shore = { slope: 40, tide: 0.4 };
const SEED = 7919 * 3 + 13;
const beach = (shore: Shore = MID, seed = SEED, odds = 1.25) => new LandBattle(sampleTicket('plains', odds, { seed, humanAtt: true, shore }));
/** The plain order (tests/battle-land.test.ts): every block of the attack at the enemy block nearest them. */
const plainAttack = (b: LandBattle): void => {
  const mine = b.units.filter((u) => u.side === 'att' && u.kind !== 'fort');
  const cx = mine.reduce((a, u) => a + u.x, 0) / mine.length, cy = mine.reduce((a, u) => a + u.y, 0) / mine.length;
  const foes = b.units.filter((u) => u.side === 'def');
  const near = foes.reduce((m, f) => (Math.hypot(f.x - cx, f.y - cy) < Math.hypot(m.x - cx, m.y - cy) ? f : m), foes[0]);
  expect(b.command({ do: 'attack', units: mine.map((u) => u.id), target: near.id }, 'att')).toBe(true);
};

describe('no shore, no change', () => {
  it('a place without a shore has no sea, surf or sand, no shore on its field and no block in a craft', () => {
    const b = new LandBattle(sampleTicket('plains', 1.25, { seed: SEED, humanAtt: true }));
    const codes = new Set(b.field.ground.map((k) => GROUNDS[k]));
    expect(codes.has('sea') || codes.has('surf') || codes.has('sand')).toBe(false);
    expect('shore' in b.field).toBe(false);
    expect(b.units.some((u) => u.craft)).toBe(false);
  });
  it('the grounds are appended: every code a saved field holds still means what it meant', () => {
    expect(GROUNDS.slice(0, 16)).toEqual(['open', 'field', 'woods', 'rough', 'marsh', 'water', 'road', 'bridge', 'buildings', 'rock', 'bunker', 'works', 'blown', 'suburb', 'industry', 'park']);
    expect(GROUNDS.slice(16)).toEqual(['sea', 'surf', 'sand']);
  });
});

describe('the beach as the field lays it', () => {
  const place = (shore: Shore): LandPlace => ({ ...sampleTicket('plains', 1.25, { seed: SEED }).place, shore });
  it('south to north in every column: the sea, the surf, the sand, the dune line, then the land', () => {
    const f = buildField(place(MID), SEED);
    for (let c = 0; c < f.cols; c++) {
      const col = Array.from({ length: f.rows }, (_, r) => GROUNDS[f.ground[r * f.cols + c]]);
      const first = (g: string): number => col.indexOf(g as (typeof GROUNDS)[number]), last = (g: string): number => col.lastIndexOf(g as (typeof GROUNDS)[number]);
      expect(first('sea')).toBe(0);
      expect(first('surf')).toBe(last('sea') + 1);
      expect(first('sand')).toBe(last('surf') + 1);
      expect(col[last('sand') + 1]).toBe('rough');
      // Nothing of the beach inland of its dunes.
      expect(col.slice(last('sand') + 1).some((g) => g === 'sea' || g === 'surf' || g === 'sand')).toBe(false);
      // The surf is BEACH.surf deep, to the cell.
      expect((last('surf') - first('surf') + 1) * f.cell).toBeGreaterThanOrEqual(BEACH.surf - f.cell);
      expect((last('surf') - first('surf') + 1) * f.cell).toBeLessThanOrEqual(BEACH.surf + f.cell);
    }
  });
  it('the water lies flat, the sand rises a metre in its slope, and the land behind stands on the dunes', () => {
    const f = buildField(place(MID), SEED), S = f.shore!;
    expect(S.slope).toBe(40);
    expect(S.line.length).toBe(FIELD.w / S.step + 1);
    for (let i = 0; i < S.line.length; i++) {
      const x = Math.min(FIELD.w - 13, Math.max(13, i * S.step)), e = S.line[i], t = S.top[i];
      expect(heightAt(f, x, e - 100)).toBe(0);
      expect(groundAt(f, x, e - BEACH.surf - 40)).toBe('sea');
      expect(groundAt(f, x, (e + t) / 2)).toBe('sand');
      // Half way up the sand, about half its rise (to a cell's worth of the slope).
      expect(Math.abs(heightAt(f, x, (e + t) / 2) - (t - e) / 2 / 40)).toBeLessThanOrEqual((f.cell / 40) * 1.5);
      expect(heightAt(f, x, t + 200)).toBeGreaterThanOrEqual((t - e) / 40);
    }
  });
  it('the tide sets the width of the sand: widest at low water, narrowest at high; the dune line stays where it is', () => {
    const wide = (tide: number): number => { const S = buildField(place({ slope: 40, tide }), SEED).shore!; return S.top.reduce((a, t, i) => a + t - S.line[i], 0) / S.top.length; };
    expect(wide(0)).toBeGreaterThan(wide(0.5));
    expect(wide(0.5)).toBeGreaterThan(wide(1));
    expect(Math.abs(wide(0) - BEACH.sand.low)).toBeLessThan(BEACH.swing);
    expect(Math.abs(wide(1) - BEACH.sand.high)).toBeLessThan(BEACH.swing);
    for (const tide of [0, 1]) for (const t of buildField(place({ slope: 40, tide }), SEED).shore!.top) expect(Math.abs(t - BEACH.dune)).toBeLessThanOrEqual(BEACH.swing);
  });
  it('the same place and seed lay the same beach; the works of a fortified coast stand above it, untouched', () => {
    expect(buildField(place(MID), SEED)).toEqual(buildField(place(MID), SEED));
    const fort = (shore?: Shore) => buildField({ ...place(MID), fort: 2, ...(shore ? { shore } : { shore: undefined }) }, SEED);
    const bunkers = (f: ReturnType<typeof buildField>): number[] => f.ground.flatMap((k, i) => (GROUNDS[k] === 'bunker' ? [i] : []));
    expect(bunkers(fort(MID)).length).toBeGreaterThan(0);
    expect(bunkers(fort(MID))).toEqual(bunkers(fort()));
  });
});

describe('the landing', () => {
  it('the attack begins in its landing craft on the sea, the defence on the land above the dunes', () => {
    const b = beach();
    const att = b.units.filter((u) => u.side === 'att'), def = b.units.filter((u) => u.side === 'def');
    expect(att.length).toBeGreaterThan(0);
    expect(att.every((u) => u.craft && u.cover === 'sea' && b.afloat(u))).toBe(true);
    expect(def.some((u) => u.craft)).toBe(false);
    expect(def.every((u) => u.y > BEACH.dune + BEACH.swing)).toBe(true);
  });
  it('a block in its craft runs in at the craft\'s pace, whatever it carries, and strikes no blow until it is off the sea', () => {
    const b = beach();
    plainAttack(b);
    const att = b.units.filter((u) => u.side === 'att');
    const y0 = new Map(att.map((u) => [u.id, [u.x, u.y] as [number, number]]));
    const ev: FieldEvent[] = [];
    for (let i = 0; i < 1e5 && b.t < 10; i++) { b.step(); ev.push(...b.view().events); }
    for (const u of att) {
      const [x, y] = y0.get(u.id)!, went = Math.hypot(u.x - x, u.y - y);
      // Ten seconds less the time it took to turn onto its way: tanks and men alike.
      expect(went).toBeGreaterThan(LAND.landing.craft * 6);
      expect(went).toBeLessThanOrEqual(LAND.landing.craft * 10 + 1);
    }
    // While every block of the attack is afloat, none of it has fired: no contact by its doing, the defence unhurt.
    const b2 = beach();
    plainAttack(b2);
    const def0 = b2.units.filter((u) => u.side === 'def').reduce((a, u) => a + u.str, 0);
    while (!b2.over && b2.units.filter((u) => u.side === 'att').every((u) => b2.afloat(u))) b2.step();
    expect(b2.t).toBeGreaterThan(15);
    expect(b2.units.filter((u) => u.side === 'def').reduce((a, u) => a + u.str, 0)).toBe(def0);
    expect(b2.units.filter((u) => u.side === 'att').every((u) => u.engaged === undefined || !b2.afloat(u))).toBe(true);
  });
  it('it comes ashore in order: the sea, the surf, the sand, and only then the land', () => {
    const b = beach();
    plainAttack(b);
    const rank: Record<string, number> = { sea: 0, surf: 1, sand: 2 };
    const seen = new Map<number, number>();
    let landed = 0;
    for (let i = 0; i < 1e5 && !b.over; i++) {
      b.step();
      for (const u of b.units) {
        if (u.side !== 'att' || u.state === 'routing' || u.state === 'gone') continue;
        const k = rank[u.cover as string] ?? 3, was = seen.get(u.id) ?? 0;
        // Never back toward the sea while it fights on (a block that breaks runs for its craft: left out above).
        expect(k).toBeGreaterThanOrEqual(Math.min(was, 2));
        if (k > was) seen.set(u.id, k);
        if (k >= 2 && was < 2) landed++;
      }
    }
    expect(landed).toBeGreaterThan(0);
    expect(b.contactAt).not.toBeNull();
  });
  it('no block of the defence ever goes out on the sea', () => {
    const b = beach(MID, SEED, 0.7);
    b.ai.att = true; b.ai.def = true;
    for (let i = 0; i < 1e5 && !b.over; i++) { b.step(); for (const u of b.units) if (u.side === 'def' && u.state !== 'gone') expect(groundAt(b.field, u.x, Math.max(5, u.y))).not.toBe('sea'); }
    expect(b.over).not.toBeNull();
  });
  it('ordered off, a landing\'s block goes back out over the sea to its craft and leaves the field', () => {
    const b = beach();
    plainAttack(b);
    while (!b.over && !b.units.some((u) => u.side === 'att' && u.cover === 'sand')) b.step();
    const u = b.units.find((x) => x.side === 'att' && x.cover === 'sand')!;
    expect(b.command({ do: 'withdraw', units: [u.id] }, 'att')).toBe(true);
    for (let i = 0; i < 1e5 && !b.over && u.state !== 'withdrawn' && u.state !== 'gone'; i++) b.step();
    expect(['withdrawn', 'gone']).toContain(u.state);
  });
  it('the same ticket and the same orders give the same landing', () => {
    const run = (): { ev: FieldEvent[]; b: LandBattle } => { const b = beach(); plainAttack(b); const ev: FieldEvent[] = []; for (let i = 0; i < 1e5 && !b.over; i++) { b.step(); ev.push(...b.view().events); } return { ev, b }; };
    const a = run(), c = run();
    expect(a.ev).toEqual(c.ev);
    expect(a.b.over).toEqual(c.b.over);
  });
});

describe('the beach is drawn, never priced again', () => {
  // The same armies, odds and seeds on open country are the beach's twin (as the river's, b494): the card is the same,
  // so the landing must carry the ground no more often than its twin, and within a tenth as often. Measured over 480
  // battles a side (120 seeds at each of the telling odds): the twin +1.5 points on its card, the beach 3 to 6 under
  // the twin at low and mid tide and 1 under at high.
  const TELLING = [1.1, 1.2, 1.3, 1.4];
  const bias = (shore?: Shore): number => {
    let sum = 0;
    for (const odds of TELLING) {
      let won = 0;
      for (let s = 1; s <= 40; s++) {
        const b = new LandBattle(sampleTicket('plains', odds, { seed: s * 7919 + 13, humanAtt: true, ...(shore ? { shore } : {}) }));
        b.ai.att = false; b.ai.def = true;
        plainAttack(b);
        runOut(b);
        if (b.over!.winner === 'att') won++;
      }
      sum += won / 40 - diceChance(odds, [0.8, 1.2]);
    }
    return sum / TELLING.length;
  };
  let twin = NaN;
  it('the twin on open country, for the measure', () => { twin = bias(); expect(Math.abs(twin)).toBeLessThanOrEqual(0.12); }, 300000);
  for (const [name, shore] of [['at mid tide', MID], ['at low water', { slope: 40, tide: 0 }], ['at high water', { slope: 40, tide: 1 }]] as [string, Shore][]) {
    it(`a landing ${name} wins no more often than its twin on open country, and within a tenth as often`, () => {
      expect(twin).not.toBeNaN();
      const d = bias(shore) - twin;
      expect(d).toBeLessThanOrEqual(0.03);
      expect(d).toBeGreaterThanOrEqual(-0.1);
    }, 300000);
  }
  it('a block on the beach is weighed by no height: the ground that stands over the sand is in the landing\'s price', () => {
    // Two fields the same but for the height of the land behind the dunes: the blows exchanged across the beach are the same.
    const hurtAt = (lift: number): number => {
      const b = beach(), whole = b.units.reduce((a, u) => a + u.str, 0);
      for (let i = 0; i < b.field.height.length; i++) if (!['sea', 'surf', 'sand'].includes(GROUNDS[b.field.ground[i]])) b.field.height[i] += lift;
      plainAttack(b);
      while (!b.over && b.t < 75) b.step();
      // Before any block of the attack is off the sand.
      expect(b.units.filter((u) => u.side === 'att').every((u) => ['sea', 'surf', 'sand'].includes(u.cover as string))).toBe(true);
      // (and blows have been exchanged across the sand by then)
      expect(b.units.reduce((a, u) => a + u.str, 0)).toBeLessThan(whole);
      return b.units.reduce((a, u) => a + u.str, 0);
    };
    expect(hurtAt(40)).toBeCloseTo(hurtAt(0), 9);
  });
});
