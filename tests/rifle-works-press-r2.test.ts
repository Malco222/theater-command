// Rifle works where they are looked for (the second night of whole campaigns, 26 December 2026). China, September 1941:
// 12,019 in the treasury, 34 corps and falling, rifles for a corps in nine turns. The list said its idle money would pay
// for a bomber wing, and the Infantry card on BUILD said how many rifles it lacked, with nothing to press. On the saved
// game of September 1942 that rifleworks.ts came from.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { beforeAll, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { rifleSitesOpen, rifleWorksNext } from '../src/campaign/arsenal';
import { rifleWorksOn } from '../src/campaign/rifleworks';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';

const TC = (globalThis as unknown as { TC: Record<string, (...a: unknown[]) => any> }).TC;
const TEXT = gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/pacific_run/saves/chn-1942-09-rich-without-rifles.json.gz', import.meta.url))).toString();
const SHIP: string[] = [];
for (const m of (readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string)
  .matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const game = (): Game => loadGame(TC.save().text)!;
interface Need { k: string; ok: boolean; fix: string; terms: string; act: string; can: boolean; under: string }
const need = (): Need => TC.raiseBoard(-1).units.find((u: { id: string }) => u.id === 'inf').needs.find((x: Need) => x.k === 'rifles');
const idle = (): { tip: string } | undefined => TC.view().todo.find((r: { t: string }) => r.t === 'MONEY LIES IDLE');

describe('China, rich and short of rifles', () => {
  let text = '';
  beforeAll(() => { TC.load(TEXT); TC.r2Ship(SHIP); text = TC.save().text; }, 60000);

  it('is told that its idle money would pay for rifle works', () => {
    TC.load(text);
    expect(rifleWorksOn(game())).toBe(true);
    // (the treasury has to grow for three months with nothing bought)
    for (let m = 0; m < 4 && !idle(); m++) TC.endMonth();
    expect(idle()!.tip).toContain('it would pay for rifle works at Chungking, and rifles are what your next corps waits for.');
  }, 120000);

  it('orders them from the Infantry card, the cheapest level first', () => {
    TC.load(text);
    const g = game(), open = rifleSitesOpen(g, 'CHN').map((r) => r.name);
    expect(open[0]).toBe('Chungking');
    const went: string[] = [];
    for (let i = 0; i <= open.length; i++) {
      const x = need();
      expect([x.ok, x.can], x.fix).toEqual([false, true]);
      went.push(`${x.fix}: ${x.terms.split(', ')[0]}`);
      expect(TC.act(x.act)).toMatchObject({ ok: true, note: expect.stringMatching(/^Rifle works are going up in .+: ready [A-Z][a-z]+ 19\d\d\.$/) });
    }
    expect(went.slice(0, open.length).map((x) => x.replace(/: [\d,]+$/, ''))).toEqual(open.map((x) => `Build rifle works at ${x}`));
    expect(went[open.length]).toMatch(/^Enlarge the rifle works at Chungking: /);
    expect(game().nations.CHN.queue.filter((b) => b.what === 'work' && b.item === 'rifles')).toHaveLength(open.length + 1);
  });

  it('says so where the purse does not hold one, and offers none without the rule', () => {
    const g = loadGame(text)!;
    g.nations.CHN.pp = 1;
    TC.load(saveGame(g));
    expect(need()).toMatchObject({ fix: 'Build rifle works at Chungking', can: false, under: 'The treasury cannot cover it.' });
    delete g.flags.rifleworks;
    expect(rifleWorksNext(g, 'CHN')).toBeNull();
    TC.load(saveGame(g));
    expect(need()).toMatchObject({ ok: false, fix: '', act: '' });
  });
});
