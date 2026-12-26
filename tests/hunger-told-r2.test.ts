// A player's corps that outrun their supplies are told of (found by playing Italy, 22 December 2026: ten corps marched
// into Africa past their depots, and all ten laid down their arms three months later with no warning, and no news of
// why). The to-do list has a row a month or two ahead, and a press on it goes to the corps; the corps' own card says how
// long it has; the month it happens the news says so, all of them in one line. A computer's small parties are no news.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { addCorps, capture, computeSupply, createGame, declareWar, handsUpIn, monthsUnfed, removeCorps, startPhase } from '../src/campaign/game';
import { govOf } from '../src/campaign/government';
import { monthCard, monthMark } from '../src/campaign/monthcard';
import { corpsMood } from '../src/campaign/morale';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Game } from '../src/campaign/types';

interface View { todo: { k: string; t: string; tip: string; tone?: number }[] }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; view(): View } }).TC;

function seated(nat: string): Game {
  const g = startOpen(createGame(17, nat));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  // (A country at peace is fed wherever it stands: supply is a matter of war.)
  declareWar(g, nat, 'UK');
  return g;
}
/** Corps of a country's set down in the middle of Africa, on ground no supplies of its reach. */
function lost(g: Game, nat: string, places: string[], org = 1): Corps[] {
  const out = places.map((name, i) => {
    const r = g.byName[name];
    for (const u of [...r.units, ...(r.garr ?? [])]) removeCorps(g, u);
    capture(g, r, nat);
    const c = addCorps(g, nat, `${i + 11}th Test Corps`, 'inf', 1, name, {});
    c.org = org;
    return c;
  });
  computeSupply(g);
  for (const c of out) expect(c.supplied, c.name).toBe(false);
  return out;
}
const row = (g: Game): View['todo'][number] | undefined => { TC.load(saveGame(g)); return TC.view().todo.find((t) => /NO SUPPLIES/.test(t.t)); };
const told = (g: Game): string[] => g.headlines.filter((h) => h.turn === g.turn && /lays? down (its|their) arms/.test(h.text)).map((h) => h.text);

describe('a player is told of corps past their supplies', () => {
  it('a fresh corps has three months, and is on the list from its second', () => {
    const g = seated('ITA');
    expect(row(g)).toBeUndefined();
    const [c] = lost(g, 'ITA', ['Stanleyville']);
    expect(handsUpIn(g, c)).toBe(3);
    expect(row(g), 'three months off is no alarm').toBeUndefined();
    expect(corpsMood(g, c).restLine).toBe('Cut off from supply: it gets no rest and loses men, and it lays down its arms within 3 months unless supplies reach it or it marches back to them.');
    c.org = 0.6;
    expect(row(g)).toEqual({
      k: `goto:${c.reg}`, tone: 1, t: 'A CORPS HAS NO SUPPLIES',
      tip: '11th Test Corps at Stanleyville will lay down its arms when next month ends (October). It stands too far from your last railway or port: on such ground lorries carry supplies three provinces past it. March it back to ground your supplies reach.',
    });
    c.org = 0.3;
    expect(row(g)).toMatchObject({ tone: 2, tip: expect.stringContaining('when this month ends') });
    expect(corpsMood(g, c).restLine).toContain('it lays down its arms when this month ends unless');
  });

  it('several are one row, the ones that go first are named, and a press goes to them', () => {
    const g = seated('ITA');
    const cs = lost(g, 'ITA', ['Stanleyville', 'Khartoum', 'Mombasa'], 0.3);
    cs[0].org = 0.7;
    const r = row(g)!;
    expect(r).toMatchObject({ t: '3 CORPS HAVE NO SUPPLIES', tone: 2 });
    expect([`goto:${cs[1].reg}`, `goto:${cs[2].reg}`]).toContain(r.k);
    expect(r.tip).toMatch(/^1[23]th Test Corps at (Khartoum|Mombasa) and 1[23]th Test Corps at (Khartoum|Mombasa) will lay down their arms when this month ends \(\w+\), and another corps a month later\. Mombasa lies too far from your last railway or port: .+ March them back to ground your supplies reach\. Enemy ground cuts the road to the others: take Kassala, or march them back as well\.$/);
  });

  // (The Soviet Union by hand, 26 December 2026: "A DIRECTIVE IS DUE NEXT MONTH" stood over 19 corps cut off on the Baltic.)
  it('three corps or more stand before a directive that falls due in the same month, one does not', () => {
    const order = (places: string[]): string[] => {
      const g = seated('ITA');
      lost(g, 'ITA', places, 0.6);
      govOf(g, 'ITA')!.dir = { id: g.turn, nat: 'ITA', kind: 'take', from: 'ITA', region: g.byName.Cairo.id, title: 'Take Cairo', text: 'Take Cairo.', due: g.turn + 2, capital: 5, money: 0 } as never;
      g.turn++;
      row(g);
      return TC.view().todo.filter((t) => t.tone === 1 || /DUE NEXT MONTH$/.test(t.t)).map((t) => t.t).filter((t) => /NO SUPPLIES|DIRECTIVE/.test(t));
    };
    expect(order(['Stanleyville', 'Khartoum', 'Mombasa'])).toEqual(['3 CORPS HAVE NO SUPPLIES', 'A DIRECTIVE IS DUE NEXT MONTH']);
    expect(order(['Stanleyville'])).toEqual(['A DIRECTIVE IS DUE NEXT MONTH', 'A CORPS HAS NO SUPPLIES']);
  }, 60000);

  it('what the row says is what the month does, and the news tells it in one line', () => {
    const g = seated('ITA');
    const cs = lost(g, 'ITA', ['Stanleyville', 'Khartoum', 'Mombasa'], 0.3);
    cs[0].org = 0.7;
    const soon = cs.filter((c) => handsUpIn(g, c) === 1);
    expect(soon).toHaveLength(2);
    const mark = monthMark(g, 'ITA');
    g.turn++;
    startPhase(g, 'ITA');
    expect(cs.map((c) => !!c.dead || !g.corps.includes(c))).toEqual([false, true, true]);
    const lines = told(g);
    expect(lines).toHaveLength(1);
    expect(lines[0]).toMatch(/^Cut off and out of supply, 2 of your corps lay down their arms: 1[23]th Test Corps at (Khartoum|Mombasa), 1[23]th Test Corps at (Khartoum|Mombasa), [\d,]+ men\.$/);
    // The month's card has them as one row, with the men lost beside it.
    const card = JSON.stringify(monthCard(g, mark, 'ITA'));
    expect(card).toContain('2 of your corps lay down their arms.');
    expect(card).toContain('men lost');
    expect(handsUpIn(g, cs[0])).toBe(monthsUnfed(cs[0].org));
    expect(handsUpIn(g, cs[0])).toBe(1);
  });

  it('one alone is told by name; a computer country\'s small corps is still no news', () => {
    const g = seated('ITA');
    lost(g, 'ITA', ['Stanleyville'], 0.2);
    lost(g, 'JAP', ['Khartoum'], 0.2);
    g.turn++;
    startPhase(g, 'ITA');
    startPhase(g, 'JAP');
    expect(told(g)).toEqual(['Cut off and out of supply, 11th Test Corps lays down its arms at Stanleyville.']);
  });

  it('many are cut to three names and a count', () => {
    const g = seated('ITA');
    const places = ['Stanleyville', 'Khartoum', 'Mombasa', 'Nairobi', 'Salisbury'].filter((n) => g.byName[n]);
    const cs = lost(g, 'ITA', places, 0.2);
    expect(cs).toHaveLength(5);
    g.turn++;
    startPhase(g, 'ITA');
    expect(told(g)[0]).toMatch(/5 of your corps lay down their arms: ([^,]+, ){2}[^,]+ and 2 more, [\d,]+ men\.$/);
  });
});
