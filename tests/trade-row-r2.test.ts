// The chief's list and a trading house with nothing in it (campaign-bridge.ts, bestReady): the row names the country that would
// sign and what it pays, as the page TRADE AGREEMENTS has it. It said "A country is ready to sign a trade agreement", in up to
// 6 of an Italian war's first 14 months, and which one stood only on the page.
import { describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { AIMS } from '../src/campaign/aims';
import { loadGame, saveGame } from '../src/campaign/save';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Button { act: string; ok: boolean }
interface Page { sections: { heading: string; rows: { nat: string; title: string; buttons: Button[] }[] }[] }
interface Todo { k: string; t: string; tip: string }
const TC = (globalThis as unknown as { TC: { load(t: string): unknown; save(): { text: string }; view(): { todo: Todo[] }; page(id: string): Page; act(what: string): { ok: boolean } } }).TC;
const load = (name: string): void => { TC.load(readFileSync(new URL(`../unreal/TheaterCommand/Tools/map_feel/${name}.save.json`, import.meta.url), 'utf8') as string); };
const row = (): Todo | undefined => TC.view().todo.find((t) => t.t === 'A TRADING HOUSE STANDS IDLE');
const offers = (): Page['sections'][number]['rows'] => TC.page('trade').sections.find((s) => s.heading === 'COUNTRIES YOU COULD SIGN WITH')!.rows;

describe('a trading house that stands idle', () => {
  for (const [save, country] of [['capitalcard-fra-jun1940', 'Slovakia'], ['feel3-uk-jan1946', 'France']]) {
    it(`names ${country} and its price, as the page has it, and goes once it has signed`, () => {
      load(save);
      const said = row()!, [best] = offers(), pays = Number(best.title.match(/\+([\d,]+) a month$/)![1].replace(',', ''));
      expect(said.k).toBe('page:trade');
      expect(best.title.startsWith(country)).toBe(true);
      expect(said.tip).toMatch(new RegExp(`^${country} would sign a trade agreement with you, worth about ${pays} a month, and a trading house of yours is free for it\\. Signing costs \\d+ political capital, and you have \\d+\\. Open TRADE AGREEMENTS\\.$`));
      expect(best.buttons[0].ok).toBe(true);
      expect(TC.act(best.buttons[0].act).ok).toBe(true);
      expect(row()).toBeUndefined();
    }, 60000);
  }

  // (The newcomer's night of 26 December 2026: the same step stood on the list twice for five months of a Soviet war.)
  it('speaks for his next aim too where that is one more agreement', () => {
    load('feel3-sov-may1940');
    const g = loadGame(TC.save().text)!;
    for (const k of ['aim:at', 'aim:end', 'aim:peace']) delete g.flags[k];
    Object.assign(g.flags, { 'aim:on': 1, 'aim:open': 1, 'aim:row': AIMS.ladder.find((r) => r.id === 'trade')!.n, 'aim:need': g.trade.filter((x) => x.a === 'SOV' || x.b === 'SOV').length + 1, 'aim:laid': g.turn, 'aim:by': g.turn + 6 });
    TC.load(saveGame(g));
    expect(row()!.tip).toMatch(/ Open TRADE AGREEMENTS\. One more agreement is your next aim too \(the O key\)\.$/);
    expect(TC.view().todo.some((t) => /^NEXT AIM|YOUR NEXT AIM/.test(t.t))).toBe(false);
  }, 60000);

  it('changes nothing in the war by being asked', () => {
    load('feel3-uk-jan1946');
    const was = TC.save().text;
    TC.view(); TC.view();
    expect(TC.save().text).toBe(was);
  }, 60000);
});

// (The playtest of whole campaigns, 26 December 2026: "An agreement pays nothing while its route is cut" stood for fourteen
// months of a French war, and never said whose.)
describe('a trade route that is cut', () => {
  it('names the country whose goods do not come, and what he can do about it', () => {
    load('capitalcard-fra-jun1940');
    expect(TC.act(offers()[0].buttons[0].act).ok).toBe(true);
    const g = loadGame(TC.save().text)!, d = g.trade.find((x) => x.a === 'FRA' || x.b === 'FRA')!, name = g.nations[d.a === 'FRA' ? d.b : d.a].name;
    for (const x of g.trade) x.state = x === d ? 'cut' : 'open';
    TC.load(saveGame(g));
    const said = TC.view().todo.find((t) => t.t === 'A TRADE ROUTE IS CUT')!;
    expect(said.tip).toMatch(new RegExp(`^No goods get through from (the )?${name}: the agreement pays nothing until the way is open again\\. On TRADE AGREEMENTS you can end it`));
  }, 60000);
});
