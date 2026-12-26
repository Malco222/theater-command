// GENERALS WITHOUT A COMMAND (the night playtest of 26 December 2026, find 11): "3 GENERALS AWAIT A COMMAND" stood on
// Italy's list for twenty months beside 41 corps with nobody. The row opens a page with one button for all of them.
// Rules/commands-page.ts.
import { beforeAll, describe, expect, it } from 'vitest';
import { corpsOf, newGeneral, relieve, vacant, waiting } from '../src/campaign/commanders';
import { NIGHT } from '../src/campaign/nightpresses';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import { quietRowClass } from '../src/campaign/quiet';
import { commandsPage, seatsFor } from '../unreal/TheaterCommand/Rules/commands-page';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Btn = { label: string; act: string; ok: boolean; tip: string };
type Pg = { id: string; headline: string; top: Btn[]; sections: { rows: { title: string; lines: string[]; buttons: Btn[] }[] }[] };
const TC = (globalThis as unknown as { TC: {
  start(o: object): unknown; save(): { text: string }; load(text: string): unknown;
  page(id: string): Pg | null; act(a: string): { ok: boolean; note: string; open: string }; endMonth(): unknown; view(): { todo: { k: string; t: string; tip: string }[] };
} }).TC;

const war = (): Game => loadGame(TC.save().text)!;

describe('GENERALS WITHOUT A COMMAND', () => {
  let g: Game;
  beforeAll(() => {
    TC.start({ human: 'ITA', seed: 21, level: 'colonel', depth: 'theatre' });
    g = war();
    for (const x of waiting(g, 'ITA')) x.status = 'killed' as never;
    relieve(g, g.generals.find((y) => y.nat === 'ITA' && y.corps >= 0)!);
    newGeneral(g, 'ITA', 'Test Uno', { level: 2, skills: { offense: 3, defense: 1, logistics: 0, leadership: 2 }, traits: ['panzer_leader'] });
    newGeneral(g, 'ITA', 'Test Due', { level: 1 });
    TC.load(saveGame(g));
    g = war();
  });

  it('the list has one row for them, and it opens the page', () => {
    const row = TC.view().todo.find((x) => x.k === 'page:command')!;
    expect(row.t).toBe('3 GENERALS AWAIT A COMMAND');
    expect(row.tip).toContain('One button gives each of them a corps.');
    expect(quietRowClass({ k: row.k, t: row.t, tip: row.tip }).id).toBe('generals');
  });

  it('the page names a corps of its own for each, and what the man brings', () => {
    const p = TC.page('command')!;
    expect(p.headline).toMatch(/^3 generals wait, and \d+ corps have nobody\.$/);
    expect(p.top.map((b) => b.label)).toEqual(['GIVE EACH A COMMAND', 'GIVE THEM COMMANDS EVERY MONTH', 'ALL YOUR GENERALS']);
    const rows = p.sections[0].rows;
    expect(rows).toHaveLength(3);
    expect(new Set(rows.map((r) => r.buttons[0].act.split(':')[3])).size).toBe(3);
    const uno = rows.find((r) => r.title.includes('Test Uno'))!;
    expect(uno.lines[1]).toContain('With him the corps attacks 6% harder, defends 2% better and tires 12% less in battle.');
    // (a man of the fast troops takes fast troops where a corps of them is free)
    const seat = seatsFor(g).find((x) => x.gen.name === 'Test Uno')!;
    if (vacant(g, 'ITA').some((c) => ['arm', 'mot'].includes(c.kind) && g.supply.ITA[c.reg])) expect(['arm', 'mot']).toContain(seat.corps.kind);
  });

  it('with the page taken out (data/campaign/nightpresses.json) the row opens GENERALS, as before', () => {
    NIGHT.generals = false;
    try {
      TC.load(saveGame(g));
      const row = TC.view().todo.find((x) => x.t === '3 GENERALS AWAIT A COMMAND')!;
      expect([row.k, row.tip.endsWith('Open GENERALS.')]).toEqual(['generals', true]);
    } finally { NIGHT.generals = true; TC.load(saveGame(g)); }
  });

  it('looking changes nothing', () => {
    const before = TC.save().text;
    commandsPage(g, true);
    TC.page('command');
    expect(TC.save().text).toBe(before);
    expect(saveGame(g)).toBe(saveGame(war()));
  });

  it('a general is not sent to a corps that is cut off while another is free', () => {
    for (const x of seatsFor(g)) expect(g.supply.ITA[x.corps.reg]).toBeTruthy();
  });

  it('one button gives one of them his corps, and the other gives the rest theirs and closes the page', () => {
    const one = TC.page('command')!.sections[0].rows[0].buttons[0];
    const r = TC.act(one.act);
    expect(r.ok).toBe(true);
    expect(r.open).toBe('');
    expect(r.note).toMatch(/ takes over .+ (at|in) .+\.$/);
    g = war();
    const gen = g.generals.find((x) => x.id === Number(one.act.split(':')[2]))!;
    expect(corpsOf(g, gen)!.id).toBe(Number(one.act.split(':')[3]));
    const serving = g.generals.filter((x) => x.nat === 'ITA' && x.corps >= 0).map((x) => [x.id, x.corps]);
    const all = TC.act('command:all');
    expect(all.ok).toBe(true);
    expect(all.open).toBe('close');
    g = war();
    expect(waiting(g, 'ITA')).toHaveLength(0);
    for (const [id, c] of serving) expect(g.generals.find((x) => x.id === id)!.corps).toBe(c);
    expect(TC.page('command')).toEqual({ ok: false });
    expect(TC.view().todo.some((x) => x.k === 'page:command')).toBe(false);
    expect(TC.act('command:all').ok).toBe(false);
  });

  // (The Soviet Union by hand, 26 December 2026: the row stood on the list in 39 months of 74.)
  it('said once for every month, every new general gets his corps as the month opens, until it is taken back on YOUR STAFF', () => {
    const add = (name: string): void => { g = war(); newGeneral(g, 'ITA', name, { level: 1 }); TC.load(saveGame(g)); };
    add('Test Tre');
    const r = TC.act('command:keep:1');
    expect(r).toMatchObject({ ok: true, open: 'close' });
    expect(r.note).toMatch(/^From now on every new general gets a corps as each month opens\. .*Test Tre takes over .+\.$/);
    expect(waiting(war(), 'ITA')).toHaveLength(0);
    add('Test Quattro');
    expect(TC.page('command')!.top.map((b) => b.label)).toEqual(['ALL YOUR GENERALS']);
    TC.endMonth();
    g = war();
    expect(waiting(g, 'ITA')).toHaveLength(0);
    expect(g.headlines.filter((h) => h.turn === g.turn && /Test Quattro takes over /.test(h.text))).toHaveLength(1);
    expect(TC.view().todo.some((x) => x.k === 'page:command')).toBe(false);
    expect(TC.act('command:keep:0').ok).toBe(true);
    add('Test Cinque');
    TC.endMonth();
    expect(waiting(war(), 'ITA').some((x) => x.name === 'Test Cinque')).toBe(true);
  }, 120000);
});
