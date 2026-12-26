// What a broken peace costs, where it was paid for in ground (release 2, src/campaign/parley.ts wordHolds and
// wordBroken; the playtest of 25 December 2026 and Brian's pick of the 26th, "End all your peace deals"): Japan gave the
// Dutch their oil ports back for peace, broke its word a year later and took them with a corps each, for a war with the
// Netherlands alone. Now everyone it gave ground to for peace is at war with it again the same day, and the game says so
// first: on the button that pays, in PEACE TALKS and on the card that asks before he declares war.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { gunzipSync } from 'node:zlib';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { CEDE, setCede } from '../src/campaign/cedepeace';
import { atWar, declareWar } from '../src/campaign/game';
import { PARLEY, parleyPay, parleyWarLine, truceBars, truceLeft, truceMonth, wordHolds } from '../src/campaign/parley';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';

interface Row { nat: string; lines: string[]; buttons: { act: string; tip: string }[] }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; save(): { text: string }; page(id: string): { sections: { heading: string; rows: Row[] }[] }; act(a: string): { ok: boolean }; warPlan(on: string): { lines: string[] } } }).TC;
let june = '';
beforeAll(() => { const g = loadGame(gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/pacific_run/saves/jap-1944-06-manchuria-falling.json.gz', import.meta.url))).toString())!; setCede(g, true); june = saveGame(g); });
/** The war of June 1944 with these paid, in this order. */
const paid = (...to: string[]): Game => { const g = loadGame(june)!; for (const y of to) expect(parleyPay(g, y).ok, y).toBe(true); return g; };
const marks = (g: Game): string[] => Object.keys(g.flags).filter((k) => k.startsWith('cede:paid:')).sort();

describe('a peace paid for in ground', () => {
  it('is kept as such while its truce runs', () => {
    const g = paid('NED', 'SOV');
    expect(marks(g)).toEqual(['cede:paid:JAP:NED', 'cede:paid:JAP:SOV']);
    expect(marks(loadGame(saveGame(g))!)).toEqual(marks(g));
    g.turn += PARLEY.truce - 1; truceMonth(g);
    expect(marks(g)).toHaveLength(2);
    g.turn += 1; truceMonth(g);
    expect(marks(g)).toEqual([]);
  });

  it('broken, brings back everyone he gave ground to, the same day', () => {
    const g = paid('NED', 'SOV');
    g.turn += 12;
    expect(wordHolds(g, 'JAP', 'NED')).toEqual(['SOV']);
    expect(wordHolds(g, 'JAP', 'SOV')).toEqual(['NED']);
    const at = g.headlines.length;
    declareWar(g, 'JAP', 'NED');
    expect(atWar(g, 'JAP', 'NED')).toBe(true);
    expect(atWar(g, 'JAP', 'SOV')).toBe(true);
    expect([truceLeft(g, 'JAP', 'NED'), truceLeft(g, 'JAP', 'SOV')]).toEqual([0, 0]);
    expect(marks(g)).toEqual([]);
    const news = g.headlines.slice(at);
    const heads = news.map((h) => h.head);
    expect(heads).toContain('The truce is broken');
    const why = news.findIndex((h) => h.text.startsWith('Japan gave the Soviet Union land for peace as it did the Netherlands.'));
    expect(why).toBeGreaterThan(news.findIndex((h) => /^Japan declares war on/.test(h.text)));
    expect(news.findIndex((h) => /^The Soviet Union declares war on Japan/.test(h.text))).toBeGreaterThan(why);
    // The war is of his making: the next price reads it so. And nobody was caught unready.
    expect(g.flags['war:JAP:SOV']).toBe(g.turn);
    expect(g.flags['sneak:SOV:JAP']).toBeUndefined();
  });

  it('Britain comes back with its dominions', () => {
    const g = paid('UK', 'NED');
    const them = ['UK', 'AUS', 'NZL', 'CAN', 'SAF'].filter((n) => g.nations[n]?.alive);
    for (const n of them) expect(atWar(g, 'JAP', n), n).toBe(false);
    g.turn += 12;
    declareWar(g, 'JAP', 'NED');
    for (const n of them) expect(atWar(g, 'JAP', n), n).toBe(true);
  });

  it('a truce that has run out is no longer his word', () => {
    const g = paid('NED', 'SOV');
    g.flags['parley:truce:JAP:SOV'] = g.turn - PARLEY.truce;
    expect(wordHolds(g, 'JAP', 'NED')).toEqual([]);
  });

  it('a peace that cost him no ground is broken at the old price, and is not brought back by another', () => {
    const g = paid('NED', 'SOV');
    delete g.flags['cede:paid:JAP:SOV'];
    expect(wordHolds(g, 'JAP', 'NED')).toEqual([]);
    expect(wordHolds(g, 'JAP', 'SOV')).toEqual([]);
    declareWar(g, 'JAP', 'NED');
    expect(atWar(g, 'JAP', 'SOV')).toBe(false);
    expect(truceBars(g, 'JAP', 'SOV')).toBe(true);
  });

  it("with the data's word at 0, or the rule off, a broken peace costs what it did", () => {
    const g = paid('NED', 'SOV');
    CEDE.word = 0;
    try { expect(wordHolds(g, 'JAP', 'NED')).toEqual([]); } finally { CEDE.word = 1; }
    setCede(g, false);
    expect(wordHolds(g, 'JAP', 'NED')).toEqual([]);
    expect(marks(g)).toEqual([]);
  });
});

describe('he is told first', () => {
  it('on the button that pays, on the truce and before he declares war', () => {
    const g = paid('NED', 'SOV');
    expect(parleyWarLine(g, 'JAP', 'NED')!.replace(/with \d+ divisions/, 'with N divisions')).toBe('You are in a truce with the Netherlands, with 24 of its 24 months left. Declaring war ends it. And no enemy signs a peace with you for 12 months after it. You gave the Soviet Union land for peace too: break your word here, and it is at war with you again the same day, with N divisions.');
    const h = paid('NED', 'SOV');
    h.turn += 12;
    TC.load(saveGame(h));
    const lines = TC.warPlan('NED').lines;
    expect(lines[1]).toContain('You gave the Soviet Union land for peace too: break your word here');
    expect(lines.filter((x) => /Soviet Union/.test(x) && /stands? with/.test(x))).toEqual([]);
    TC.load(june);
    const row = (nat: string): Row => TC.page('peace').sections.flatMap((x) => x.rows).find((r) => r.nat === nat)!;
    expect(row('NED').buttons.find((b) => b.act === 'parley:price:NED')!.tip).toContain('A truce of 24 months follows. Break it, and everyone you gave land to for peace is at war with you again.');
    expect(TC.act('parley:price:NED').ok).toBe(true);
    expect(row('NED').lines[0]).not.toMatch(/Break it/);
    expect(TC.act('parley:price:SOV').ok).toBe(true);
    expect(row('NED').lines[0]).toMatch(/Declaring war on it ends the truce\. Break it, and the Soviet Union is at war with you again too: you gave both of them land for peace\.$/);
  });
});
