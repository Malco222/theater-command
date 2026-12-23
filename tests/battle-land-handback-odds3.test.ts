// ODDS-3 (the land playtest of 15 December 2026): a defeat in the field was handed back to the campaign as a win. The
// field decides its verdict from its unrounded R, then handed on R rounded to three places, and the campaign reads
// R >= 1.2 as the ground taken: a defeat held just under 1.2 by the card's lowest dice (4 infantry corps against 2 at
// the same kit: odds 1.49945, low end 1.19956) came back as 1.2, "Pyrrhic victory", the province taken. The R handed
// back is now never rounded across one of the campaign's lines (result.ts handedR).
import { describe, expect, it } from 'vitest';
import { RATIO, handedR, levelOf } from '../src/battle/core/result';
import { customLook, customSandbox, type CustomSpec } from '../unreal/TheaterCommand/Rules/custom-bridge';
import { liveTicket } from '../src/battle/land/live';
import { handBack } from '../src/battle/land/ticket';
import type { FieldResult } from '../src/battle/core/types';

const band = (r: number): number => [0.8, RATIO.carry, 2, 3].filter((x) => r >= x).length;

describe('ODDS-3: the R a played battle hands back', () => {
  it('is rounded to three places, but never across one of the campaign\'s lines', () => {
    expect(handedR(1.19956)).toBe(1.199);
    expect(handedR(1.2)).toBe(1.2);
    expect(handedR(1.20049)).toBe(1.2);
    expect(handedR(1.5655)).toBe(1.566);
    expect(handedR(1.99971)).toBe(1.999);
    expect(handedR(2)).toBe(2);
    expect(handedR(2.99951)).toBe(2.999);
    expect(handedR(0.79996)).toBe(0.799);
    expect(handedR(0.3)).toBe(0.3);
    // (every R between the field's least and most, in fine steps and at random: the same band, within a thousandth)
    const rs: number[] = [];
    for (let r = RATIO.least; r <= RATIO.most; r += 0.0000731) rs.push(r);
    for (const line of [0.8, RATIO.carry, 2, 3]) for (let i = 1; i < 2000; i++) rs.push(line - i * 1e-7, line + i * 1e-7);
    for (const r of rs) {
      const R = handedR(r);
      expect(band(R), `${r} -> ${R}`).toBe(band(r));
      expect(Math.abs(R - r)).toBeLessThanOrEqual(0.001 + 1e-12);
      expect(Math.round(R * 1000) / 1000).toBe(R);
    }
  });
});

describe('ODDS-3: a field defeat is never handed back as a win', () => {
  // The playtester's case: a battle of your own, 4 German infantry corps against 2 French, kit 3, Trained, the
  // Pomorze plains. The card's low dice land at 1.19956, so every defeat in the field is held there.
  const spec = (seed: number): CustomSpec => ({
    domain: 'land', place: 'pomorze', size: 'great', role: 'att', seed,
    me: { nat: 'GER', kit: 3, train: 1, buys: { inf: 4 } }, them: { nat: 'FRA', kit: 3, train: 1, buys: { inf: 2 } },
  });
  // His game's rows as LandLive opens them (bearers, smoke and mud off); the drawn men off for speed: the drill never
  // changes a result (the playtester's byte-for-byte check, 15 December).
  const fight = (seed: number): FieldResult => {
    const look = customLook(spec(seed)) as { ticket: any; live: any };
    expect(look.ticket).toBeTruthy();
    const L = liveTicket(structuredClone(look.ticket), { ...look.live, bearers: false, smoke: false, mud: false, blast: true, escort: true, trucks: true, mech: true } as never);
    (L.sim as { drill: unknown }).drill = null;
    for (let i = 0; !L.sim.over && i < 400000; i++) L.sim.step();
    return L.sim.over as FieldResult;
  };

  it('the card stands where the playtester found it: its lowest dice just under the line', () => {
    const look = customLook(spec(1)) as { ticket: any };
    const k = look.ticket.reckoning;
    expect(k.odds * k.dice[0]).toBeGreaterThan(1.1995);
    expect(k.odds * k.dice[0]).toBeLessThan(RATIO.carry);
  });

  it('a defeat (seed 1) comes back under 1.2, a close defeat, and the campaign does not take the province', () => {
    const over = fight(1);
    expect(over.winner).toBe('def');
    expect(over.R).toBeLessThan(RATIO.carry);
    expect(over.level).toBe('Close defeat');
    expect(levelOf(over.R, over.men.att > over.men.def)).toBe(over.level);
    const box = customSandbox(spec(1))!;
    const owner = box.target.ctrl;
    const rep = handBack(box.g, box.att, box.target, over)!;
    expect(rep).toBeTruthy();
    expect(rep.taken).toBe(false);
    expect(rep.level).toBe('Close defeat');
    expect(box.target.ctrl).toBe(owner);
  }, 120000);

  it('a field win (seed 2) still comes back a win, and the province is taken', () => {
    const over = fight(2);
    expect(over.winner).toBe('att');
    expect(over.R).toBeGreaterThanOrEqual(RATIO.carry);
    const box = customSandbox(spec(2))!;
    const rep = handBack(box.g, box.att, box.target, over)!;
    expect(rep.taken).toBe(true);
    expect(rep.level).toMatch(/victory/);
  }, 120000);
});
