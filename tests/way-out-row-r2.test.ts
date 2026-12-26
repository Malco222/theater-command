// The chief's list tells a losing player that an enemy would sign for a price (parley.ts wayOut, the bridge's wayOutRow;
// Peace at a price, release 2). The late wars' playtest of 26 December 2026: Japan lost Tokyo in January 1944 while six
// enemies named a price on PEACE TALKS, and the list never said a word until the country fell in March 1945; the same
// war with the price paid stood untouched to the end of 1945. Under a will of 35% nobody names a price, so the row has
// to come while there is time. Here, on the saved Japan of June 1944: nothing while the country bears the war well; one
// row, with how much will is left, once it is losing; amber and red as the prices near their end; nothing once they are
// gone, with the rule off, or where only a small enemy would sign; a row of its own for three months in the longest
// list, then a place among the standing jobs until it is urgent; and never beside an offer of peace that costs nothing.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { beforeAll, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { CEDE, setCede } from '../src/campaign/cedepeace';
import { addCorps, allied, collapseScore, placeName, removeCorps } from '../src/campaign/game';
import { parleyView, wayOut } from '../src/campaign/parley';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';

interface Todo { k: string; t: string; tip: string; tone?: number }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; page(id: string): { sections: { rows: { buttons: { label: string }[] }[] }[] } | null; view(): { todo: Todo[] } } }).TC;
let base = '';
beforeAll(() => { base = gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/pacific_run/saves/jap-1944-06-manchuria-falling.json.gz', import.meta.url))).toString(); }, 60000);

/** The saved war, with Japan's will to fight at this share: what it has lost stays as it is, what it can bear is changed. */
function at(will: number): Game {
  const g = loadGame(base)!;
  g.nations.JAP.resilience = collapseScore(g, 'JAP') / (1 - will);
  return g;
}
const out = (g: Game) => wayOut(g, parleyView(g)?.cards ?? []);
/** The chief's list as the 3D game draws it. `stood`: for how many months the row has stood already. */
function list(g: Game, stood = 0): Todo[] {
  const raw = JSON.parse(saveGame(g)) as { flags: Record<string, unknown> };
  if (stood) raw.flags.todoStood = { wayout: stood };
  TC.load(JSON.stringify(raw));
  return TC.view().todo;
}
const mine = (todo: Todo[]): Todo | undefined => todo.find((r) => r.k === 'page:peace' && /WOULD SIGN FOR A PRICE$/.test(r.t));

describe('a losing player is told that an enemy would sign for a price', () => {
  it('reads nothing while his country bears the war, and the enemies with a price once it is losing', () => {
    expect(out(at(CEDE.losing + 0.02))).toBeNull();
    const o = out(at(0.6))!;
    expect(o.cards.map((c) => c.nat)).toEqual(expect.arrayContaining(['SOV', 'USA', 'UK']));
    expect(o.cards.every((c) => !!c.cede?.deal)).toBe(true);
    expect([o.will.toFixed(2), o.tone]).toEqual(['0.60', 0]);
    expect(out(at(CEDE.closing - 0.01))!.tone).toBe(1);
    expect(out(at(CEDE.closed - 0.01))!.tone).toBe(2);
  });

  it('is gone once no enemy names a price, with the rule off, and where only small enemies would sign', () => {
    expect(out(at(CEDE.finish - 0.02))).toBeNull();
    const off = at(0.6);
    setCede(off, false);
    expect(out(off)).toBeNull();
    const g = at(0.6), cards = parleyView(g)!.cards;
    const small = cards.filter((c) => ['BEL', 'NED', 'LUX', 'DEN', 'NEP'].includes(c.nat));
    expect(small.some((c) => c.cede?.deal)).toBe(true);
    expect(wayOut(g, small)).toBeNull();
  });

  it('is one row of the list, says how much will is left and when the prices end, and its page has the price to pay', () => {
    const row = mine(list(at(0.6)))!;
    expect(row.t).toMatch(/^\d+ ENEMIES WOULD SIGN FOR A PRICE$/);
    expect(row.t.length).toBeLessThanOrEqual(34);
    expect(row.tip).toMatch(/^You are losing this war: your country's will to fight is down to 60%\. .+ will not sign a peace as things stand, but would today for a price\. Under 35% nobody names one/);
    expect(row.tone).toBeUndefined();
    expect(TC.page('peace')!.sections.some((s) => s.rows.some((r) => r.buttons.some((b) => b.label === CEDE.says.button)))).toBe(true);
    expect(mine(list(at(0.75)))).toBeUndefined();
  });

  it('keeps a row of its own for three months, then waits with the standing jobs until it is urgent', () => {
    expect(mine(list(at(0.6), 3))).toBeDefined();
    const old = list(at(0.6), 4);
    expect(mine(old)).toBeUndefined();
    expect(old.some((r) => r.tip.includes(CEDE.says.outSaid))).toBe(true);
    expect(mine(list(at(0.48), 9))?.tone).toBe(1);
    expect(mine(list(at(0.4), 9))?.tone).toBe(2);
  });

  // (The late wars' third round, 26 December 2026. Germany, May 1944, Soviet troops at Dresden: the Soviet Union would have signed for
  // Saxony, Vienna, Dresden and Lower Silesia, and that stood in the last of eight chores. Berlin fell the same month.)
  it('stands red right under the capital that can fall next month, where the enemy at its gates names a price', () => {
    const g = at(0.9), cards = parleyView(g)!.cards;
    // The enemy at the gates, alone, however well his country bears the war; one that names no price is no way out.
    const o = wayOut(g, cards, 'SOV')!;
    expect([o.gate, o.tone, o.cards.map((c) => c.nat)]).toEqual([true, 2, ['SOV']]);
    expect(wayOut(g, cards.filter((c) => c.nat !== 'SOV'), 'SOV')?.gate).toBeUndefined();
    // His capital a town on that front, the Soviet army beside it.
    const h = at(0.6), seat = h.regions.filter((r) => allied(h, r.ctrl, 'JAP') && r.nb.some((j) => h.regions[j].ctrl === 'SOV' && h.regions[j].units.some((c) => c.nat === 'SOV'))).sort((a, b) => a.units.length - b.units.length)[0];
    seat.ctrl = 'JAP'; h.nations.JAP.capital = seat.id;
    for (const c of [...seat.units, ...(seat.garr ?? [])]) removeCorps(h, c);
    const beside = seat.nb.find((j) => h.regions[j].ctrl === 'SOV')!;
    for (let k = 0; k < 6; k++) addCorps(h, 'SOV', `At the gates ${k + 1}`, 'inf', 4, beside, {});
    const todo = list(h), city = placeName(seat.name);
    expect(todo.slice(0, 2).map((r) => [r.t, r.tone])).toEqual([[`${city.toUpperCase()} CAN FALL NEXT MONTH`, 2], [`PEACE WOULD SAVE ${city.toUpperCase()}`, 2]]);
    expect(todo[1].k).toBe('page:peace');
    expect(todo[1].tip).toContain('Soviet');
    expect(mine(todo)).toBeUndefined();
  });
});
