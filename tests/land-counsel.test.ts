// The opening the player's chief of staff points out (release 2, the land rule row `opening`; counsel.ts): he changes
// nothing in the battle, knows no more than the player does, and says only what the player's units can do. Whether his
// advice wins battles is played out by unreal/TheaterCommand/Tools/land_live/opening-worth.ts, which takes half an hour.
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/land-bridge';
import { withTeams } from '../src/battle/land';
import { aheadOf } from '../src/battle/land/ahead';
import { Counsel, COUNSEL, type Opening } from '../src/battle/land/counsel';
import { outlook } from '../src/battle/land/outlook';
import { LandBattle } from '../src/battle/land/sim';
import { PRACTICE_GROUNDS, practiceTicket } from '../src/battle/land/sample';
import type { LandUnit } from '../src/battle/land/units';
import type { FieldTicket, Side } from '../src/battle/core/types';
import type { LandPlace } from '../src/battle/land/field';

type Calls = Record<string, (...a: unknown[]) => any>;
const LAND_TC = (globalThis as unknown as { TC: Calls }).TC;
const live = (u: LandUnit): boolean => u.state === 'steady' || u.state === 'wavering';
const LONG = 600000;

/** A battle on a practice ground, the player's side on 'me' left to its staff, with the rules the game fights with, fought to `t`. */
function battle(ground: number, me: Side, t: number, fog = false): LandBattle {
  const seed = 41, ticket = withTeams(practiceTicket(PRACTICE_GROUNDS[ground], { seed, date: 'June 1943', nat: { att: 'USA', def: 'GER' } })) as FieldTicket<LandPlace>;
  ticket.att.human = me === 'att'; ticket.def.human = me === 'def';
  const b = new LandBattle(ticket);
  // (as the game has it: a unit he orders is his, and no longer his staff's)
  b.fog = fog; b.perUnit = true;
  b.hideOn(); b.measured = true; b.standRule = true; b.faceRule = true; b.teamsRule = true; b.pierce = true; b.sight = true; b.long = true; b.escort = true;
  for (const s of ['att', 'def'] as const) b.command({ do: 'auto', side: s, on: true }, s);
  while (!b.over && b.t < t) b.step();
  return b;
}
/** All he can think of about the battle as it stands. */
function thought(b: LandBattle, me: Side, steps = 1e6): Opening | null {
  const staff = new Counsel(me);
  for (let k = 0; staff.work(b, steps); k++) if (k > 1e5) throw new Error('he never comes to an end');
  return staff.opening;
}
/** Everything of a battle that its fight goes by, its dice too. */
const all = (b: LandBattle): string => { const seen = new Set<unknown>(); return JSON.stringify(b, (k, v) => { if (k === 'drill' || k === 'field' || k === 'ticket') return undefined; if (v instanceof Map || v instanceof Set) return [...v]; if (v && typeof v === 'object') { if (seen.has(v)) return '*'; seen.add(v); } return v; }); };

describe('the opening his chief of staff points out', () => {
  it('a battle he thinks about at every step is the battle he does not think about, to the last throw of the dice', () => {
    const plain = battle(1, 'def', 100), thinks = battle(1, 'def', 100), staff = new Counsel('def');
    let told = 0, last = 0;
    while (!thinks.over && thinks.t < 160) {
      plain.step(); thinks.step();
      staff.work(thinks, 250);
      if (staff.opening && staff.opening.n !== last) { told++; last = staff.opening.n; }
    }
    expect(told).toBeGreaterThan(0);
    expect(all(thinks)).toBe(all(plain));
    // (and the look does see a throw more or less)
    plain.rollAnew(1);
    expect(all(thinks)).not.toBe(all(plain));
  }, LONG);

  it('knows no more than the player: what he has not met, wherever it stands and whatever it is worth, changes nothing', () => {
    const b = battle(2, 'att', 150, true), said = thought(b, 'att')!;
    expect(said).not.toBeNull();
    const dark = b.units.filter((u) => u.side === 'def' && live(u) && (u.hid || !b.known(u)));
    expect(dark.length).toBeGreaterThan(1);
    const other = aheadOf(b);
    for (const u of other.units) {
      if (!dark.some((d) => d.id === u.id)) continue;
      u.x = b.unit(said.unit)!.x + 60 * (u.id % 3); u.y = b.unit(said.unit)!.y + 80;
      u.mor = 100; u.str *= 3;
    }
    expect(thought(other, 'att')).toEqual(said);
    // (the same enemies met would have changed his mind, or his words: the trial can tell)
    for (const u of other.units) if (dark.some((d) => d.id === u.id)) { other.seen.add(u.corps); u.hid = false; u.found = true; }
    expect(thought(other, 'att')).not.toEqual(said);
  }, LONG);

  it('is an order the rules take, for a unit that is free, at an enemy in sight, and one his pointer would not warn him of', () => {
    for (const [g, me, t] of [[0, 'att', 110], [1, 'def', 190], [2, 'att', 190], [3, 'def', 190]] as const) {
      const b = battle(g, me, t), staff = new Counsel(me);
      while (staff.work(b, 1e6)) { /* he thinks */ }
      const o = staff.opening!;
      expect(o).toMatchObject({ n: 1, t: b.t, until: b.t + COUNSEL.offered });
      const unit = b.unit(o.unit)!, target = b.unit(o.target)!;
      expect([unit.side, live(unit), unit.kind === 'art' || unit.kind === 'fort' || !!unit.team]).toEqual([me, true, false]);
      expect([target.side !== me, live(target), !!target.hid, b.known(target), !!b.ring(target)]).toEqual([true, true, false, true, false]);
      expect(COUNSEL.words).toContain(o.word);
      expect(outlook(b, [o.unit], o.target, me)!.word).toBe(o.word);
      if (o.by !== undefined) expect(b.unit(o.by)!.side).toBe(me);
      if (o.why === 'held' || o.why === 'flank') expect(o.by).toBeDefined();
      // (nothing more to think of while it is up, and once the order is given it is gone, with no other for that unit)
      expect(staff.work(b, 1e6)).toBe(false);
      expect(staff.opening).toBe(o);
      expect(b.command({ do: 'attack', units: [o.unit], target: o.target }, me)).toBe(true);
      b.step();
      staff.work(b, 0);
      expect(staff.opening).toBeNull();
      const next = thought(b, me);
      if (next) expect(next.unit).not.toBe(o.unit);
    }
  }, LONG);

  it('stands for its time, and not a moment longer; and is gone with its enemy', () => {
    const b = battle(2, 'att', 190), staff = new Counsel('att');
    while (staff.work(b, 1e6)) { /* he thinks */ }
    const o = staff.opening!, twin = aheadOf(b), beside = new Counsel('att');
    while (beside.work(twin, 1e6)) { /* the same thoughts */ }
    expect(beside.opening).toEqual(o);
    twin.unit(o.target)!.hid = true;
    beside.work(twin, 0);
    expect(beside.opening).toBeNull();
    // (his pointer is asked once a second: where it would warn him by now, the staff takes the word back)
    const good = (): boolean => COUNSEL.words.includes(outlook(b, [o.unit], o.target, 'att')?.word as never);
    let taken = false;
    while (!b.over && b.t < o.until - 0.05 && live(b.unit(o.unit)!) && live(b.unit(o.target)!) && !taken) {
      b.step();
      const was = good();
      staff.work(b, 0);
      if (!staff.opening) { expect(was).toBe(false); taken = true; }
    }
    if (!taken && !b.over && live(b.unit(o.unit)!) && live(b.unit(o.target)!)) expect(staff.opening).toBe(o);
    for (let k = 0; k < 3 && !b.over; k++) { b.step(); staff.work(b, 0); }
    expect(staff.opening).toBeNull();
  }, LONG);

  it('is the same whether he thinks in one piece or in many, and too old a thought is let go', () => {
    const b = battle(3, 'def', 150), said = thought(b, 'def');
    expect(said).not.toBeNull();
    expect(thought(b, 'def', 60)).toEqual(said);
    expect(thought(b, 'def', 7)).toEqual(said);
    // (a machine with hardly any time to spare: he says nothing rather than something out of date)
    const slow = new Counsel('def');
    for (; !b.over && b.t < 150 + COUNSEL.stale + 5; b.step()) slow.work(b, 5);
    expect(slow.opening).toBeNull();
  }, LONG);

  it('comes to an end where a battle in his head is decided, with the chase after it (row `pursue`) and without', () => {
    // (all a look can be: himself left alone and the first orders once, the best of them again; a minute each)
    const most = (COUNSEL.dice + COUNSEL.tries + COUNSEL.again * (COUNSEL.dice - 1)) * COUNSEL.ahead * 10 + 1;
    for (const chase of [false, true]) {
      const b = battle(2, 'att', 200);
      b.pursue = chase;
      let looks = 0, last = 0;
      while (!b.over && !b.aftermath && b.t < 600) {
        const staff = new Counsel('att');
        let pieces = 0;
        while (staff.work(b, 300)) if (++pieces * 300 > most + 300) throw new Error(`he is stuck at ${b.t}`);
        if (pieces) { looks++; last = b.t; }
        for (let k = 0; k < 150 && !b.over && !b.aftermath; k++) b.step();
      }
      // (and the last look did reach the break, so that this was put to the proof)
      expect(looks).toBeGreaterThan(1);
      expect(b.t - last).toBeLessThan(COUNSEL.ahead);
      expect(!!b.aftermath).toBe(chase);
    }
  }, LONG);

  it('says nothing before the battle has begun, once it is over, or with nobody near', () => {
    const early = battle(4, 'att', 0);
    expect(thought(early, 'att')).toBeNull();
    while (early.t < COUNSEL.from + 1) early.step();
    expect(new Counsel('att').work(early, 1e6)).toBe(false);
    const done = battle(4, 'att', 900);
    expect(done.over).not.toBeNull();
    expect(thought(done, 'att')).toBeNull();
  }, LONG);

  it('reaches the game as one line, and the game hears nothing where nobody commands', () => {
    LAND_TC.landStart('normandy-1944', 11, { me: 'att', setup: false, pierce: true, sight: true, longshot: true, stand: true, facing: true, teams: true, escort: true });
    expect(LAND_TC.landCounsel(60)).toEqual({ busy: false, note: '' });
    let note = '', t = 100;
    LAND_TC.landTo(t, 100000);
    for (let k = 0; !note && t < 260; k++) {
      const said = LAND_TC.landCounsel(60);
      if (said.note) note = said.note; else if (!said.busy) LAND_TC.landTo(t += 1, 100000);
    }
    expect(note).toMatch(/^1 \d+\.\d \d+\.\d \d+ \d+ (-1|\d+) (wavering|flank|held|apart|near) (good|even)$/);
    const [, from, until] = note.split(' ').map(Number);
    expect(until - from).toBeCloseTo(COUNSEL.offered, 5);
    LAND_TC.landStart('normandy-1944', 11, { pierce: true });
    LAND_TC.landTo(120, 100000);
    expect(LAND_TC.landCounsel(60)).toEqual({ busy: false, note: '' });
  }, LONG);
});
