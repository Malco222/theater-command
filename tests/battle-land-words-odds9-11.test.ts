// The land playtest of 15 December 2026, three wrong words and a flag:
// ODDS-9: "Pyrrhic victory" was judged by heads. Twice the men losing 12% against the enemy's 22% is no Pyrrhic
//   victory; the field's after card (sim.ts finish) and the campaign's dispatch (game.ts resolve) now compare the shares
//   each side lost of what it brought.
// ODDS-10: every break was a 'rout', though an army worn out along its line may have every block still steady. Worn out,
//   it is 'spent' (an attack called off, a defence giving up the ground); 'rout' is kept for an army half running.
//   Billed alike: it broke (the result's broke and brokeBy as before).
// ODDS-11 (the flag part): with stretcher bearers on, the killed share and the bearers' share went by flag. One rate for
//   every army now.
import { describe, expect, it } from 'vitest';
import { customLook, customSandbox, type CustomSpec } from '../unreal/TheaterCommand/Rules/custom-bridge';
import { liveTicket, type LiveOpts } from '../src/battle/land/live';
import { LandBattle, sampleTicket } from '../src/battle/land';
import { handBack } from '../src/battle/land/ticket';
import { LAND, bearerShare, killedShare } from '../src/battle/land/rules';
import type { FieldResult } from '../src/battle/core/types';

const HIS = { cutters: true, hide: true, relief: true, rider: true, phones: true, patrol: true, trucks: true, mech: true, spg: true, td: true, cars: true, aa: true, light: true, blast: true, escort: true, worn: true, wet: true, captured: true, wrecks: true, bearers: false, smoke: false, mud: false, ownkit: true };
const side = (nat: string, kit: number, buys: Record<string, number>) => ({ nat, kit, train: 1, buys });
// The playtester's case: a battle of your own, 4 German infantry corps against 2 French, kit 3, Trained.
const FOUR = (seed: number): CustomSpec => ({ domain: 'land', place: 'pomorze', size: 'great', role: 'att', seed, me: side('GER', 3, { inf: 4 }), them: side('FRA', 3, { inf: 2 }) }) as CustomSpec;
const fight = (s: CustomSpec): FieldResult => {
  const l = customLook(s) as unknown as { ticket: Parameters<typeof liveTicket>[0]; live: Partial<LiveOpts> };
  const L = liveTicket(structuredClone(l.ticket), { ...HIS, ...l.live } as LiveOpts);
  (L.sim as unknown as { drill: null }).drill = null;
  for (let i = 0; !L.sim.over && i < 400000; i++) L.sim.step();
  return L.sim.over!;
};
const runOut = (b: LandBattle): void => { for (let i = 0; i < 1e6 && !b.over; i++) b.step(); };

describe('ODDS-9: a Pyrrhic victory by the shares lost', () => {
  it('more heads lost, but the smaller share of what it brought: a close victory, on the field and in the campaign', () => {
    for (const seed of [20, 27]) {
      const o = fight(FOUR(seed));
      expect(o.winner).toBe('att');
      expect(o.R).toBeGreaterThanOrEqual(1.2);
      expect(o.R).toBeLessThan(2);
      // (the heads: the German attack lost more men than the French defence ...)
      expect(o.men.att).toBeGreaterThan(o.men.def);
      // (... but a far smaller share of what it brought)
      expect(o.lost.att).toBeLessThan(o.lost.def * 0.7);
      expect(o.level).toBe('Close victory');
      // The campaign's dispatch says the same.
      const box = customSandbox(FOUR(seed))!;
      const rep = handBack(box.g, box.att, box.target, o)!;
      expect(rep.taken).toBe(true);
      expect(rep.level).toBe('Close victory');
    }
  }, 300_000);
});

describe('ODDS-10: an army worn out is spent, one half running is routed', () => {
  it('worn out along its line: spent, its own words, billed as a break', () => {
    const o = fight(FOUR(27));
    expect(o.how).toBe('spent');
    expect(o.broke).toBe('def');
    expect(o.brokeBy?.by).toBe('worn');
    expect(o.lines[0]).toMatch(/^The French defence gave up the ground after .+ of fighting: it had lost about \d+% of its men along the whole line, as much as a defence will pay/);
    expect(o.lines.join(' ')).not.toMatch(/rout|broke/);
    // (an attack called off)
    const d = fight(FOUR(19));
    expect([d.winner, d.how, d.broke, d.brokeBy?.by]).toEqual(['def', 'spent', 'att', 'worn']);
    expect(d.lines[0]).toMatch(/^The German attack was called off after .+ of fighting: it had lost about \d+% /);
  }, 300_000);
  it('half of it running or gone: a rout, as before', () => {
    const o = fight(FOUR(20));
    expect(o.how).toBe('rout');
    expect(o.brokeBy?.by).toBe('running');
    expect(o.lines[0]).toMatch(/^The French army broke after .+ of fighting: half of it was running or gone/);
    expect(o.lines[1]).toMatch(/^By the day's end, counting the rout, /);
  }, 300_000);
  it('the break\'s dispatch: "is spent" for an army worn out', () => {
    const b = new LandBattle(sampleTicket('plains', 1.2, { seed: 99 }));
    b.ai.att = b.ai.def = true;
    runOut(b);
    expect(b.over!.how).toBe(b.over!.brokeBy!.by === 'running' ? 'rout' : 'spent');
    const ev = b.log.find((e) => e.what === 'broken')!;
    if (b.over!.how === 'spent') expect(ev.text).toMatch(/ is spent: it has lost about \d+% of its men along the whole line/);
  }, 300_000);
});

describe('ODDS-11: with stretcher bearers on, one rate for every flag', () => {
  it('the killed share and the bearers\' share are the same for every army', () => {
    for (const nat of ['USA', 'UK', 'GER', 'SOV', 'JAP', 'ITA', 'FRA', 'POL']) {
      expect(killedShare(nat)).toBe(LAND.bearers.killed._);
      expect(bearerShare(nat)).toBe(LAND.bearers.share._);
    }
  });
});
