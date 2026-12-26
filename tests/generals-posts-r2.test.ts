// GENERALS (the check of every screen, 26 December 2026, find 10): Germany's first page showed 26 corps without a general,
// and each offered the same man and an officer from its ranks, 52 buttons for three men who wait. Now a corps offers one
// thing at the most, each man who waits is offered to the corps that suits him best, and one press gives them all a command.
import { beforeEach, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { suited } from '../src/campaign/commanders';
import { loadGame, saveGame } from '../src/campaign/save';
import { atWar } from '../src/campaign/game';
import type { Game } from '../src/campaign/types';

interface Vacant { corps: number; name: string; line: string; best: { id: number; name: string; level: number } | null; promote: boolean; whyPromote: string }
interface Staff { up: boolean; capital: number; promoteCost: number; commanding: number; waiting: number; fill: number; fillTip: string; poor: string; generals: { id: number; name: string; where: string; waiting: boolean; commands: boolean; may: boolean; suits: number }[]; vacant: Vacant[] }
const TC = (globalThis as unknown as { TC: { start(o: object): unknown; r2Ship(acts: string[]): unknown; save(): { text: string }; load(text: string): unknown; generals(): Staff; fillPosts(): { ok: boolean; note: string }; assign(g: number, c: number): { ok: boolean }; endMonth(): unknown; view(): { todo: { k: string; t: string }[] } } }).TC;
const game = (): Game => loadGame(TC.save().text)!;
let first = '';

describe('the generals who wait and the corps that have nobody', () => {
  beforeEach(() => { if (!first) { TC.start({ human: 'GER', view: 'grand', seed: 7, world: true, history: true }); TC.r2Ship([]); first = TC.save().text; } TC.load(first); });

  it('offers each man to one corps, and those corps stand first', () => {
    const s = TC.generals(), n = s.waiting;
    expect(n).toBeGreaterThan(1);
    expect(s.vacant.length).toBeGreaterThan(n);
    expect(s.vacant.map((c) => !!c.best)).toEqual(s.vacant.map((_, i) => i < n));
    expect(new Set(s.vacant.slice(0, n).map((c) => c.best!.id)).size).toBe(n);
    for (const x of s.generals.filter((o) => o.waiting)) {
      const his = s.vacant.find((c) => c.best?.id === x.id)!;
      expect([x.may, x.suits, x.where]).toEqual([true, his.corps, `${his.name} suits him best.`]);
    }
    for (const x of s.generals.filter((o) => !o.waiting)) expect([x.may, x.suits]).toEqual([false, -1]);
  });

  it('after them come the corps that face the enemy, then the largest', () => {
    const s = TC.generals(), g = game(), rest = s.vacant.slice(s.waiting).map((c) => g.corps.find((x) => x.id === c.corps)!);
    const facing = rest.map((c) => g.regions[c.reg].nb.some((j) => atWar(g, 'GER', g.regions[j].ctrl)));
    expect(facing).toEqual([...facing].sort((a, b) => Number(b) - Number(a)));
    for (let i = 1; i < rest.length; i++) if (facing[i] === facing[i - 1]) expect(rest[i].divs).toBeLessThanOrEqual(rest[i - 1].divs);
    for (const c of s.vacant) expect(/, at the front$/.test(c.line)).toBe(g.regions[g.corps.find((x) => x.id === c.corps)!.reg].nb.some((j) => atWar(g, 'GER', g.regions[j].ctrl)));
  });

  it('one press gives them all a command, says who took which, and the row leaves the list', () => {
    const s = TC.generals();
    expect(s.fill).toBe(s.waiting);
    expect(TC.view().todo.some((r) => r.k === 'page:command')).toBe(true);
    const done = TC.fillPosts(), after = TC.generals();
    expect(done).toMatchObject({ ok: true, note: s.fillTip });
    expect(done.note).toMatch(/^\S.* takes command of .*, .* and .* of .*\.$/);
    expect([after.waiting, after.fill, after.fillTip, after.commanding, after.vacant.length]).toEqual([0, 0, '', s.commanding + s.waiting, s.vacant.length - s.waiting]);
    for (const c of s.vacant.slice(0, s.waiting)) expect(after.generals.find((x) => x.id === c.best!.id)!.where).toContain(c.name);
    expect(TC.view().todo.some((r) => r.k === 'page:command')).toBe(false);
    expect(TC.fillPosts()).toMatchObject({ ok: false, note: 'No general who waits can take a corps this month.' });
  });

  it('a man may still be given any other corps by hand, and the rest are paired anew', () => {
    const s = TC.generals(), man = s.generals.find((x) => x.waiting)!, last = s.vacant[s.vacant.length - 1];
    expect(TC.assign(man.id, last.corps).ok).toBe(true);
    const after = TC.generals();
    expect(after.waiting).toBe(s.waiting - 1);
    expect(after.vacant.filter((c) => c.best).length).toBe(s.waiting - 1);
    expect(after.vacant.some((c) => c.corps === last.corps)).toBe(false);
  });

  it('says once why no officer can be promoted where the capital is short', () => {
    expect(TC.generals().poor).toBe('');
    const g = loadGame(first)!;
    g.nations.GER.pc = 2.4;
    TC.load(saveGame(g));
    const s = TC.generals();
    expect(s.poor).toBe('An officer promoted from the ranks costs 6 political capital, and you have 2.');
    expect(s.vacant.some((c) => c.promote)).toBe(false);
  });

  it('the pairing changes nothing by itself', () => {
    const g = game(), was = JSON.stringify(g.generals);
    const pairs = suited(g, 'GER');
    expect(new Set(pairs.map((p) => p.corps.id)).size).toBe(pairs.length);
    expect(JSON.stringify(g.generals)).toBe(was);
  });
});
