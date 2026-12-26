// Cracks first (release 2; LandBattle.cracks, LAND.cracks; the land testers' NEWCOMER2-1 and 2-3 of 26 December 2026).
// These tests hold that the rules have it off unless asked; that with it on an army near its breaking point has blocks
// that waver, that at the point its blocks run one after another before it is beaten, that the army that came to its
// point first is the one that loses, whatever happens to the other meanwhile, and that neither ALL FALL BACK nor the
// staff gives an army that is coming apart another chance.
import { describe, expect, it } from 'vitest';
import { LAND, LandBattle, PRACTICE_GROUNDS, practiceTicket } from '../src/battle/land';
import { LiveBattle } from '../src/battle/land/live';
import type { FieldEvent, FieldTicket, Side } from '../src/battle/core/types';
import type { LandPlace } from '../src/battle/land';

type T = FieldTicket<LandPlace>;
const ground = (terrain: string) => PRACTICE_GROUNDS.find((p) => p.terrain === terrain)!;
const ticket = (seed: number, human: Side | null = 'att'): T => {
  const t = practiceTicket(ground('plains'), { seed, nat: { att: 'SOV', def: 'GER' } });
  t.att.human = human === 'att'; t.def.human = human === 'def';
  return t;
};
const open = (t: T, cracks: boolean): LandBattle => {
  const b = new LiveBattle(t, null, { sight: false, cracks }).sim;
  (b as unknown as { drill: unknown }).drill = null; // (the fight alone)
  return b;
};
const other = (s: Side): Side => (s === 'att' ? 'def' : 'att');
const fight = (b: LandBattle, till: () => boolean = () => false): LandBattle => { for (let i = 0; i < 60000 && !b.over && !till(); i++) b.step(); return b; };
const shaken = (b: LandBattle, s: Side): number => { const on = b.units.filter((u) => u.side === s && u.state !== 'withdrawn'); return on.filter((u) => u.state !== 'steady').length / on.length; };
const said = (b: LandBattle, what: FieldEvent['what']): FieldEvent[] => b.log.filter((e) => e.what === what);

describe('cracks first', () => {
  it('is off unless asked, and off no army is said to crack', () => {
    const b = fight(open(ticket(3), false));
    expect(b.cracks).toBe(false);
    expect(b.over).not.toBeNull();
    expect(said(b, 'land:cracks')).toHaveLength(0);
  }, 60_000);

  it('a beaten army comes apart block by block before the end, and the same army is beaten', () => {
    let same = 0, broke = 0;
    for (const seed of [3, 5, 8, 13, 21, 34]) {
      const was = fight(open(ticket(seed), false)), b = open(ticket(seed), true);
      let begun = -1;
      fight(b, () => { if (begun < 0 && (b.comingApart('att') || b.comingApart('def'))) begun = b.t; return false; });
      expect(b.over).not.toBeNull();
      if (b.over!.winner === was.over!.winner) same++;
      if (b.over!.how !== 'rout' && b.over!.how !== 'spent') continue;
      broke++;
      const lost = b.over!.broke!;
      expect(begun).toBeGreaterThan(0);
      // (it takes its time, but is no second battle)
      expect(b.over!.seconds - begun).toBeLessThanOrEqual(LAND.cracks.last + 1);
      expect(shaken(b, lost)).toBeGreaterThan(0);
      // It was said to crack once, after the first blow between the lines and before it broke.
      const cracks = said(b, 'land:cracks');
      if (cracks.length) {
        expect(cracks).toHaveLength(1);
        expect(cracks[0].side).toBe(lost);
        expect(cracks[0].t).toBeGreaterThanOrEqual((b.contactAt ?? 0) + LAND.cracks.clash - 0.2);
        expect(said(b, 'routing').some((e) => e.side === lost && e.t >= cracks[0].t)).toBe(true);
      }
    }
    expect(broke).toBeGreaterThanOrEqual(4);
    expect(same).toBeGreaterThanOrEqual(5);
  }, 120_000);

  it('near its point some of an army wavers, and it steadies again where it is let be', () => {
    const b = open(ticket(5), true);
    fight(b, () => b.contactAt !== null && b.t > b.contactAt + 30);
    const s: Side = 'def', d = b as unknown as { fray(s: Side, left: LandBattle['units'], near: number): void; units: LandBattle['units'] };
    const mine = b.units.filter((u) => u.side === s && u.kind !== 'fort' && u.kind !== 'art');
    for (const u of mine) { u.met = true; u.still = 0; u.mor = u.mor0; u.state = 'steady'; }
    d.fray(s, mine, LAND.cracks.fray[0] - 0.01);
    expect(mine.every((u) => u.mor === u.mor0)).toBe(true);
    d.fray(s, mine, LAND.cracks.fray[0]);
    const low = mine.filter((u) => u.mor < LAND.nerve.waver);
    expect(low).toHaveLength(1);
    // (not again at the same mark)
    d.fray(s, mine, LAND.cracks.fray[0] + 0.01);
    expect(mine.filter((u) => u.mor < LAND.nerve.waver)).toHaveLength(1);
    // (above the nerve at which a block runs)
    expect(low[0].mor).toBeGreaterThan(LAND.nerve.rout);
  }, 60_000);

  it('an army that comes apart is beaten: no order to fall back, and the staff only end it', () => {
    for (const human of ['att', 'def'] as Side[]) for (const seed of [3, 5, 8, 13, 21]) {
      const b = open(ticket(seed, human), true);
      fight(b, () => b.comingApart(human));
      if (b.over || !b.comingApart(human)) continue;
      expect(b.fallBackWhy(human)).toMatch(/too late/);
      // The other army holds until this one is gone.
      expect(b.breaking(other(human))).toBeLessThan(1);
      expect(b.breaking(human)).toBe(1);
      b.toDice();
      expect(b.over!.broke).toBe(human);
      return;
    }
    throw new Error('no army of the player came apart in ten battles');
  }, 120_000);

  it('the result tells how it came apart and how near the winner was, and the battle itself never does', () => {
    const lose = (s: Side, human: Side | null, ran: number, theirs: number): { b: LandBattle; line: string; near: string } => {
      const b = open(ticket(5, human), true);
      fight(b, () => b.contactAt !== null && b.t > b.contactAt + 30);
      const d = b as unknown as { crack: object; breaks(s: Side, left: LandBattle['units']): void; brink(s: Side): { bar: number } };
      b.ticket.place.region = 1; // (a place of the campaign, whose armies go by their country)
      b.ticket.att.adj = 'Soviet'; b.ticket.def.adj = 'German';
      const brink = d.brink.bind(b);
      d.brink = (o) => ({ ...brink(o), ...(o === s ? {} : { bar: theirs }) });
      d.crack = { side: s, from: 0, begun: true, every: 1, next: 0, going: [] };
      b.units.filter((u) => u.side === s).forEach((u, k) => { u.state = k < ran ? 'routing' : 'steady'; if (k < ran) u.power0 *= 0.01; });
      d.breaks(s, b.units.filter((u) => u.side === s && u.state === 'steady'));
      return { b, line: b.over!.lines[0], near: b.over!.lines.find((l) => /close/.test(l) && /break/.test(l)) ?? '' };
    };
    const mine = lose('att', 'att', 3, 0.87), all = mine.b.units.filter((u) => u.side === 'att').length;
    expect(mine.b.over!.how).toBe('spent');
    expect(mine.line).toMatch(new RegExp(`^Your army came apart .+ of fighting: 3 of its ${all} units ran, and the attack was called off\\.$`));
    expect(mine.near).toBe('Nobody knew how close the German army was to breaking.');
    const told = said(mine.b, 'broken');
    expect(told.map((e) => e.text)).toEqual([`Your army has come apart: 3 of its ${all} units have run.`]);
    expect(JSON.stringify(told)).not.toContain('0.87'); // (the enemy's bar is his own secret until the day is over)
    const theirs = lose('def', 'att', 3, 0.87);
    expect(theirs.line).toMatch(/^The German army came apart .+ units ran, and it gave up the ground\.$/);
    expect(theirs.near).toBe('Your own army was close to breaking too.');
    // One unit running is no army coming apart; a winner well off is not called close; and nobody's battle is nobody's news.
    expect(lose('att', 'att', 1, 0.5).line).toMatch(/^Your attack was called off/);
    expect(lose('att', 'att', 3, 0.5).near).toBe('');
    expect(lose('att', null, 3, 0.87).near).toBe('');
  }, 120_000);
});
