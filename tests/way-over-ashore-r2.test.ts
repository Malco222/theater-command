// The way to an enemy overseas for an army that is ashore already (release 2, src/campaign/wayover.ts; the late wars' second
// night, 26 December 2026). America of July 1945 held Hokkaido with eleven corps, the Soviet Union had cut Aomori off from
// Tokyo, and MOVE THE ARMY read "Your army cannot march to Japan", "No harbour of your side has Japan's home shores in reach"
// and "from there those shores are zero seas off", over a landing its corps on Hokkaido could make that very month.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { beforeAll, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { computeSupply, fights } from '../src/campaign/game';
import { planCrossing } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game, Region } from '../src/campaign/types';
import { waysOver } from '../src/campaign/wayover';

const SAVE = '../unreal/TheaterCommand/Tools/pacific_run/saves/usa-1944-07-no-way-to-japan.json.gz';
interface Page { sections: { heading: string; text: string; rows: { title: string; lines: string[]; buttons: { label: string; act: string }[] }[] }[] }
const TC = (globalThis as unknown as { TC: { load(t: string): unknown; page(id: string): Page; act(a: string): { ok: boolean } } }).TC;
const at = (g: Game, name: string): Region => g.regions.find((r) => r.name === name)!;
let text = '';
/** That July with Hokkaido taken: three corps at Sapporo and three at Kushiro, no Japanese left on the island. `cut`: an ally holds Sendai, and no road leads from Aomori to Tokyo. */
function ashore(cut: boolean): Game {
  const g = loadGame(text)!, land = ['Sapporo', 'Kushiro'].map((n) => at(g, n));
  for (const r of [...land, ...(cut ? [at(g, 'Sendai')] : [])]) {
    for (const u of r.units) u.dead = true;
    g.corps = g.corps.filter((c) => !c.dead);
    r.units = [];
    r.ctrl = land.includes(r) ? 'USA' : 'UK';
  }
  const men = g.corps.filter((c) => c.nat === 'USA' && fights(c) && c.kind !== 'fort' && c.town === undefined && c.divs * c.str >= 1).slice(0, 6);
  men.forEach((c, i) => { const was = g.regions[c.reg], to = land[i % 2]; was.units = was.units.filter((u) => u !== c); c.reg = to.id; to.units.push(c); });
  computeSupply(g);
  return g;
}
const way = (): Page['sections'][number] => TC.page('moves').sections.find((s) => s.heading === 'THE WAY TO JAPAN')!;
beforeAll(() => { text = gunzipSync(readFileSync(new URL(SAVE, import.meta.url))).toString(); });

describe('the way to an enemy overseas, with an army ashore there', () => {
  it('says how many corps are ashore, and never that the army cannot get there', () => {
    const g = ashore(true), ways = waysOver(g);
    expect(ways[0]).toMatchObject({ foe: 'JAP', kind: 'home', ashore: 6, past: false });
    TC.load(saveGame(g));
    expect(way().text).toMatch(/^Six corps of yours are ashore already, with the sea at their backs\./);
    expect(way().text).not.toContain('cannot march');
  });

  it('a plan for a step it no longer needs says so, and names the better one', () => {
    const g = ashore(true), to = at(g, 'Aomori'), quay = g.regions.filter((r) => r.port && r.ctrl === 'USA' && !r.nb.includes(to.id)).find((r) => planCrossing(g, 'USA', r, to));
    expect(quay).toBeDefined();
    const w = waysOver(g)[0];
    expect(w).toMatchObject({ planned: true, kind: 'step', past: true, beach: to.id });
    expect(w.better).toMatchObject({ foe: 'JAP', kind: 'home' });
    TC.load(saveGame(g));
    const row = way().rows[0];
    expect(row.lines[0]).toMatch(/^Aomori is no step on the way any longer: no road leads from there to Tokyo today, and other harbou?rs of your side have Japan's home shores in reach\./);
    expect(row.title).not.toContain('a step on the way');
    expect(row.lines.join(' ')).not.toMatch(/zero seas|0 seas/);
    expect(row.buttons.map((b) => b.label)).toEqual(expect.arrayContaining([expect.stringMatching(/^PLAN FOR .+ INSTEAD$/), 'DROP THE PLAN']));
  });

  it('names a landing on the same beach that can sail sooner from elsewhere', () => {
    TC.load(saveGame(ashore(false)));
    const page = TC.page('moves'), shores = page.sections.find((s) => s.heading.startsWith('SHORES YOU COULD LAND ON'));
    for (const s of page.sections.filter((x) => x.heading.startsWith('THE WAY TO '))) for (const r of s.rows) {
      const sooner = r.lines.find((l) => l.startsWith('Sooner than that: '));
      if (!sooner) continue;
      const beach = r.buttons.find((b) => b.act.startsWith('goto:region:'))!.act.split(':')[2];
      expect(shores!.rows.some((x) => x.buttons.some((b) => b.act.endsWith(`.${beach}`)))).toBe(true);
    }
  });
});
