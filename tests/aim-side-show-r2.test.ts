// The next aim and a side show (src/campaign/aims.ts, newFront; the newcomer's playtest of 26 December 2026). Germany of
// August 1941 fights the Soviet Union with nearly all it has, and six divisions stand beside Gibraltar and in Libya. "Clear Poland" was set aside for it, "the war with the United Kingdom comes first", and "Clear Latvia" a month
// later; "Clear North Africa" came next. Played on with the mend, "Clear Poland" is won and "The road to Moscow" follows.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';
import { aimView, judgeAims, layAim } from '../src/campaign/aims';
import { allied } from '../src/campaign/game';
import { loadGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const war = (): Game => loadGame(gunzipSync(readFileSync(new URL('./next-aim/ger-1941-08-side-show-in-libya.save.gz', import.meta.url))).toString())!;
/** Germany's divisions beside ground of this country, and how many provinces of its side's front that is. */
function beside(g: Game, foe: string): { divs: number; len: number } {
  let divs = 0, len = 0;
  for (const r of g.regions) {
    const here = r.units.filter((c) => c.nat === 'GER' && !c.dead && c.kind !== 'fort').reduce((n, c) => n + c.divs, 0);
    if (!allied(g, 'GER', r.ctrl) || (r.ctrl !== 'GER' && !here) || !r.nb.some((j) => g.regions[j].ctrl === foe)) continue;
    divs += here;
    len++;
  }
  return { divs, len };
}

describe('the next aim is not set aside for a side show', () => {
  it('Germany of August 1941: "Clear Poland" stays, with six divisions beside the British at Gibraltar and in Libya', () => {
    const g = war();
    expect(g.human).toBe('GER');
    expect(aimView(g, 'GER').title).toBe('Clear Poland');
    // Britain's front is long enough to count as one of a great power, and nobody has told of it yet; the Soviet one is longer and has more than three times the divisions.
    const uk = beside(g, 'UK'), sov = beside(g, 'SOV');
    expect(uk.len).toBeGreaterThanOrEqual(4);
    expect(uk.divs).toBeLessThan(20);
    expect(g.flags['aim:vs:UK']).toBeUndefined();
    expect(sov.divs).toBeGreaterThan(3 * uk.divs);
    expect(sov.len).toBeGreaterThan(uk.len);
    expect(judgeAims(g, 'GER')).toBeNull();
    expect(g.flags['aim:open']).toBe(1);
    expect(aimView(g, 'GER').title).toBe('Clear Poland');
  });

  it('it counts once his army there has grown', () => {
    const g = war();
    // (as if the corps on the Soviet border stood in Libya)
    const libya = g.regions.find((r) => r.units.some((c) => c.nat === 'GER') && r.nb.some((j) => g.regions[j].ctrl === 'UK'))!;
    for (const r of g.regions) if (r.nb.some((j) => g.regions[j].ctrl === 'SOV')) for (const c of [...r.units]) if (c.nat === 'GER' && c.kind !== 'fort') { r.units.splice(r.units.indexOf(c), 1); c.reg = libya.id; libya.units.push(c); }
    expect(judgeAims(g, 'GER')).toBeNull();
    expect(g.flags['aim:open']).toBeUndefined();
    expect(g.flags['aim:end']).toBe(4);
  });
});

describe('no road to a capital while the front gives way', () => {
  // (The same night: "The road to Moscow" was laid in September 1943, the month after five provinces fell to the Soviet
  // Union, Kiev among them.)
  // (Germany of March 1943, its front at Bryansk and Kiev: Moscow is near enough to march on.)
  const late = (): Game => loadGame(gunzipSync(readFileSync(new URL('./next-aim/ger-1943-03-british-in-normandy.save.gz', import.meta.url))).toString())!;
  /** What the next twelve aims would be, each let pass. */
  const offered = (change: (g: Game) => void): string[] => {
    const g = late(), out: string[] = [];
    change(g);
    for (let i = 0; i < 12; i++) { delete g.flags['aim:open']; layAim(g, 'GER'); out.push(aimView(g, 'GER').title); }
    return out;
  };
  it('Moscow is named where the front stands or moves on, and not after four provinces were lost in three months', () => {
    expect(offered(() => {})).toContain('The road to Moscow');
    const lose = (n: number, months: number) => (g: Game): void => { for (const r of g.regions) r.since = g.turn - 12; for (const r of g.regions.filter((x) => x.ctrl === 'SOV' && x.owner === 'SOV' && !x.cap).slice(0, n)) { r.prev = 'GER'; r.since = g.turn - months; } };
    expect(offered(lose(3, 1))).toContain('The road to Moscow');
    expect(offered(lose(5, 1))).not.toContain('The road to Moscow');
    expect(offered(lose(5, 6))).toContain('The road to Moscow');
  });
});
