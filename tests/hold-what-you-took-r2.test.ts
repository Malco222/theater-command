// The press that holds ground about to go back to its people (moves-held.ts, a section of MOVE THE ARMY). The night of 26
// December 2026, Japan played by the list and its presses: SHANGHAI HAS NO TROOPS NEAR stood on the list for two months of
// early 1940 and named nobody who could go; the town went, and was a year in coming back. Here, on that war of January 1940:
// the row opens the page, the page names a corps that can be there in time, one press sends it, and the town stays his.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { beforeAll, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { heldMonth, heldPlan } from '../unreal/TheaterCommand/Rules/moves-held';
import { ensureSupply, fights } from '../src/campaign/game';
import { loadGame } from '../src/campaign/save';
import { gateOf, mustHold, heldNow, takenRow, takenView } from '../src/campaign/takenheld';
import type { Game } from '../src/campaign/types';

interface Btn { label: string; act: string; ok: boolean; tip: string }
interface Page { headline: string; sections: { heading: string; text: string; rows: { title: string; lines: string[]; buttons: Btn[] }[] }[] }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; save(): { text: string }; page(id: string): Page; act(a: string): { ok: boolean; note: string }; view(): { todo: { k: string; t: string; tip: string }[] }; endMonth(): unknown } }).TC;
const SHANGHAI = 1029;
const row = () => TC.view().todo.find((r) => /NO TROOPS NEAR$/.test(r.t));
const game = (): Game => { const g = loadGame(TC.save().text)!; ensureSupply(g); return g; };
const part = () => TC.page('moves').sections.find((x) => x.heading === 'HOLD WHAT YOU TOOK');
/** Every place his army holds only by standing in it or beside it, that is held today. */
const kept = (g: Game): number[] => g.regions.filter((r) => r.ctrl === 'JAP' && mustHold(g, r) && heldNow(g, r)).map((r) => r.id);
let text = '';
beforeAll(() => { text = gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/pacific_run/saves/jap-1940-01-shanghai-bare.json.gz', import.meta.url))).toString(); }, 60000);

describe('ground about to go back for want of one corps', () => {
  it('the row says who can go and opens the page with the press', () => {
    TC.load(text);
    const g = game();
    expect(takenView(g)!.bare.map((x) => [x.r.id, x.left])).toEqual([[SHANGHAI, 1]]);
    const x = heldPlan(g);
    expect(x.map((w) => [w.holds.map((r) => r.id), w.months, w.left])).toEqual([[[SHANGHAI], 0, 1]]);
    // (It comes from a province where others stay, and is neither a tank corps nor the rest of one.)
    expect([x[0].c.kind === 'arm', x[0].c.divs * x[0].c.str >= 0.3]).toEqual([false, true]);
    expect(g.regions[x[0].c.reg].units.filter((u) => u !== x[0].c && !u.dead && fights(u)).length).toBeGreaterThan(0);
    const r = row()!;
    expect([r.k, r.t]).toEqual(['page:moves', 'SHANGHAI HAS NO TROOPS NEAR']);
    expect(r.tip).toMatch(/MOVE THE ARMY has a press that sends .+ from [A-Z][a-z]+, there this month\.$/);
    const p = part()!;
    expect(p.rows.map((y) => y.title)).toEqual(['Shanghai  \u00B7  lost when this month ends']);
    expect(p.rows[0].lines[0]).toMatch(/^.+ from [A-Z][a-z]+ can be at Shanghai this month\. /);
    expect(p.rows[0].buttons[0]).toMatchObject({ label: 'SEND IT', act: `held:send:${SHANGHAI}`, ok: true });
  });
  it('one press sends it, nothing else he took is left bare for it, and the town stays his', () => {
    TC.load(text);
    const before = kept(game()), did = TC.act(part()!.rows[0].buttons[0].act);
    expect(did.ok, did.note).toBe(true);
    expect(did.note).toMatch(/^.+ from [A-Z][a-z]+ is at Shanghai\.$/);
    expect([row(), part()]).toEqual([undefined, undefined]);
    const after = new Set(kept(game()));
    expect(before.filter((id) => !after.has(id))).toEqual([]);
    TC.endMonth();
    expect(game().regions[SHANGHAI].ctrl).toBe('JAP');
  }, 120000);
  it('without the press the town goes back, which is the rule', () => {
    TC.load(text);
    TC.endMonth();
    expect(game().regions[SHANGHAI].ctrl).toBe('CHN');
  }, 120000);
  it('goes by itself where the corps in the rear go up every month, and says nothing where nobody is needed', () => {
    const g = loadGame(text)!;
    ensureSupply(g);
    expect(heldMonth(g)).toMatchObject({ region: SHANGHAI });
    expect([takenView(g), heldPlan(g), heldMonth(g)]).toEqual([null, [], null]);
  });
});

// Nanking, March 1940, in another war played by hand: Shanghai and Wuhu beside it had gone back to China. The row was answered
// with a corps next door, as it said, and a month later a Chinese corps walked into the empty city.
describe('a town he took that lies beside enemy ground', () => {
  /** Nanking a month from going back to its people, nobody of his in it or next door, with Shanghai beside it his or China's. */
  function nanking(shanghai: 'JAP' | 'CHN'): Game {
    const g = loadGame(text)!, r = g.byName['Nanking'], far = g.byName['Tientsin'];
    for (const j of [r.id, ...r.nb]) for (const c of [...g.regions[j].units]) if (c.nat !== 'CHN') { g.regions[j].units = g.regions[j].units.filter((u) => u !== c); c.reg = far.id; far.units.push(c); }
    g.regions[SHANGHAI].ctrl = shanghai;
    for (const k of Object.keys(g.flags)) if (k.startsWith('th:')) delete g.flags[k];
    g.flags[`th:${r.id}`] = 1;
    ensureSupply(g);
    return g;
  }
  it('is held from inside, and from next door where all beside it is his', () => {
    for (const [who, gate] of [['JAP', false], ['CHN', true]] as const) {
      const g = nanking(who), r = g.byName['Nanking'], x = takenView(g)!.bare.map((b) => b.r.id);
      expect(x, who).toContain(r.id);
      expect(gateOf(g, r), who).toBe(gate);
      expect(takenRow(g)!.tip.includes('only a corps in the town itself keeps an army out'), takenRow(g)!.tip).toBe(gate);
      const to = heldPlan(g).filter((w) => w.holds.includes(r)).map((w) => w.to);
      expect(to.length, who).toBe(1);
      if (gate) expect(to).toEqual([r.id]);
    }
  });
});
