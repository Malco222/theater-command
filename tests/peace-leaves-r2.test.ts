// What a peace at a price leaves the player with (release 2, src/campaign/drypeace.ts; the playtest of 25 December 2026,
// finds 5, 6 and 8): the button that pays the price says what it does to his oil and his supplies, who names no price
// any more once it is paid, and every place by name. Read on that playtest's own war: Japan's, June 1944, where paying
// the Dutch cut its oil from 40 in 100 of what it needs to 15, and paying Britain or America first left nobody else to pay.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { gunzipSync } from 'node:zlib';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { CEDE, setCede } from '../src/campaign/cedepeace';
import { afterPaying, tryOut } from '../src/campaign/drypeace';
import { parleyPay, parleyPrices } from '../src/campaign/parley';
import { needOf, stores } from '../src/campaign/resources';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';

interface Button { label: string; act: string; tip: string }
interface Row { nat: string; lines: string[]; tones: string[]; buttons: Button[] }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; save(): { text: string }; page(id: string): { sections: { rows: Row[] }[] }; act(a: string): { ok: boolean } } }).TC;
let june = '';
beforeAll(() => { const g = loadGame(gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/pacific_run/saves/jap-1944-06-manchuria-falling.json.gz', import.meta.url))).toString())!; setCede(g, true); june = saveGame(g); });
const war = (): Game => loadGame(june)!;
const share = (g: Game, good: 'oil' | 'sup'): number => { const b = stores(g, 'JAP')![good]; return Math.min(100, Math.round((100 * b.made) / b.need)); };
const said = (g: Game, y: string): NonNullable<ReturnType<typeof afterPaying>> => afterPaying(g, y, parleyPrices(g), (n) => n.join(' and '))!;
const row = (nat: string): Row => TC.page('peace').sections[0].rows.find((r) => r.nat === nat)!;
const pay = (nat: string): string => row(nat).buttons.find((b) => b.act === `parley:price:${nat}`)!.tip;

describe('the price paid in a copy', () => {
  it('the copy is the game to the byte, and nothing done to it touches the game', () => {
    const g = war(), h = tryOut(g);
    expect(saveGame(h)).toBe(june);
    expect(h.corps[5]).not.toBe(g.corps[5]);
    expect(h.regions[h.corps[5].reg].units).toContain(h.corps[5]);
    expect(h.byName.Seoul).toBe(h.regions[g.byName.Seoul.id]);
    expect(parleyPay(h, 'UK').ok).toBe(true);
    for (const y of ['SOV', 'CHN', 'USA', 'NED']) said(g, y);
    expect(saveGame(g)).toBe(june);
  });

  it('what it says of oil and supplies is what the books read once the price is paid', () => {
    for (const [y, good] of [['NED', 'oil'], ['UK', 'sup'], ['SOV', 'sup']] as const) {
      const g = war(), from = share(g, good), w = said(g, y)[good];
      expect(parleyPay(g, y).ok).toBe(true);
      const to = share(g, good);
      expect(from - to, y).toBeGreaterThanOrEqual(2 * CEDE.shift);
      expect(w, y).toBe(`${good === 'oil' ? 'Oil' : 'Supplies'}: ${from} in 100 of what your ${good === 'oil' ? 'forces need' : 'country needs'} comes in today, and ${to} in 100 after it.`);
    }
    // China asks for its own ground back: neither book moves by so much, and neither is spoken of.
    expect(said(war(), 'CHN')).toMatchObject({ oil: '', sup: '', less: [] });
  });

  it('with something in the depots it says how long they would last', () => {
    const g = war(), res = g.nations.JAP.res!;
    res.oil = needOf(g, 'JAP', 'oil') * 5; res.oilMet = 1;
    expect(said(g, 'NED').oil).toMatch(/ after it\. Your depots would then last [2-9] months\.$/);
  });

  it('it says who names no price any more, and so it is', () => {
    const g = war(), w = said(g, 'UK').others;
    expect(w).toBe('After it SOV and USA name no price any more: you would have too little left to give.');
    expect(parleyPrices(g).filter((p) => ['SOV', 'USA'].includes(p.nat)).map((p) => p.named)).toEqual([true, true]);
    parleyPay(g, 'UK');
    expect(parleyPrices(g).filter((p) => ['SOV', 'USA'].includes(p.nat)).map((p) => p.named)).toEqual([false, false]);
    // The Soviet Union paid first leaves both of them something to ask for, and not what they ask today.
    const h = war(), was = new Map(parleyPrices(h).map((p) => [p.nat, p.gives]));
    expect(said(h, 'SOV').others).toBe('UK and USA would then ask for other ground than they do today.');
    parleyPay(h, 'SOV');
    for (const p of parleyPrices(h).filter((q) => ['UK', 'USA'].includes(q.nat))) { expect(p.named, p.nat).toBe(true); expect(p.gives).not.toBe(was.get(p.nat)); }
  });

  it('says nothing where the peace moves no ground', () => {
    const g = war();
    expect(afterPaying(g, 'FRA', parleyPrices(g), (n) => n.join())).toBeNull();
  });
});

describe('PEACE TALKS', () => {
  it('a good deal less is said on the row in amber, and the button\'s words say all of it, with every place', () => {
    TC.load(june);
    const save = TC.save().text, ned = row('NED'), last = ned.lines.length - 1;
    expect(ned.lines[last]).toMatch(/^Oil: \d+ in 100 of what your forces need comes in today, and \d+ in 100 after it\.$/);
    expect([ned.tones[last], ned.tones.length]).toEqual(['amber', ned.lines.length]);
    expect(pay('NED')).toContain(ned.lines[last]);
    expect(pay('UK')).toContain('After it the Soviet Union and America name no price any more: you would have too little left to give.');
    expect(pay('SOV')).toContain('Britain and America would then ask for other ground than they do today.');
    // Twenty-five places go back to China, and the last word before the signature names them all.
    expect(pay('CHN').match(/You hand back: ([^.]*)\./)![1].split(/, | and /)).toHaveLength(25);
    for (const n of ['SOV', 'CHN', 'UK', 'USA', 'NED', 'FRA']) expect(pay(n), n).not.toMatch(/\d more|undefined|NaN|\{|  /);
    // The page is read, and nothing is written by it.
    expect(TC.save().text).toBe(save);
  });

  it('once one is paid the page reads the others afresh', () => {
    TC.load(june);
    pay('UK');
    expect(TC.act('parley:price:UK').ok).toBe(true);
    expect(row('USA').buttons.map((b) => b.act)).toEqual(['parley:ask:USA']);
    expect(row('USA').lines).toContain(CEDE.says.noGround);
    expect(pay('NED')).not.toContain('name no price any more');
  });
});
