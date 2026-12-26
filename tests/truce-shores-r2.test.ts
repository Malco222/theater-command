// Where a truce's end can hurt (release 2, Peace at a price; the replay of the mended peace, 26 December 2026, find 2:
// "8 TRUCES END IN JUNE" said when and not where, the coast watch reads only the countries he is at war with, and the
// months after the truces ran out Soviet and Australian troops stood in Etorofu and Paramushiro, where nobody was).
// src/campaign/watchnow.ts markTruceShores and truceShores, parley.ts warAgain; read by the chief's row and PEACE TALKS.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { gunzipSync } from 'node:zlib';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { setCede } from '../src/campaign/cedepeace';
import { addCorps, atWar, computeSupply, placeName } from '../src/campaign/game';
import { PARLEY, setParley, truceEnding, warAgain } from '../src/campaign/parley';
import { loadGame, saveGame } from '../src/campaign/save';
import { TRUEWATCH, setTrueWatch } from '../src/campaign/truewatch';
import type { Game, Region } from '../src/campaign/types';
import { truceShores, watchOpens } from '../src/campaign/watchnow';

interface Page { sections: { heading: string; rows: { nat: string; lines: string[]; tones: string[]; buttons: { label: string; act: string }[] }[] }[] }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; page(id: string): Page; view(): { todo: { t: string; tip: string }[] } } }).TC;
let base = '';
beforeAll(() => {
  base = gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/pacific_run/saves/jap-1944-06-manchuria-falling.json.gz', import.meta.url))).toString();
});
/** Japan in June 1944, its peace with these countries signed so long ago that `left` months of the truce are to run. */
function truce(nats: string[], left: number, cede = true): Game {
  const g = loadGame(base)!;
  setParley(g, true); setCede(g, cede);
  // (In June 1944 of this war the Soviet Union has no troopships yet; by the end of a truce it has.)
  g.nations.SOV.sealift = Math.max(1, g.nations.SOV.sealift);
  for (const n of nats) {
    g.nations.JAP.atWar = g.nations.JAP.atWar.filter((x) => x !== n);
    g.nations[n].atWar = g.nations[n].atWar.filter((x) => x !== 'JAP');
    g.flags[`parley:truce:${['JAP', n].sort().join(':')}`] = g.turn - PARLEY.truce + left;
  }
  computeSupply(g);
  return g;
}
const clear = (g: Game, r: Region): void => { for (const c of [...r.units]) { c.dead = true; g.corps.splice(g.corps.indexOf(c), 1); } r.units = []; };
/** Every shore of his but these held by two divisions, and nobody in these. */
function onlyOpen(g: Game, open: string[]): void {
  for (const r of g.regions) if (r.ctrl === 'JAP' && r.seas.length && !open.includes(r.name)) addCorps(g, 'JAP', `test garrison ${r.id}`, 'inf', 2, r.name, {});
  for (const n of open) clear(g, g.byName[n]);
}
const marks = (g: Game): string[] => Object.keys(g.flags).filter((k) => k.startsWith('ts:'));
const names = (rs: Region[] = []): string[] => rs.map((r) => placeName(r.name));

describe('the shores in reach when a truce ends', () => {
  it('nobody in Etorofu and Paramushiro: named for the Soviet Union in the truce\'s last months, and not before', () => {
    for (const left of [PARLEY.warn + 1, PARLEY.warn, 1]) {
      const g = truce(['SOV'], left);
      onlyOpen(g, ['Etorofu', 'Paramushiro']);
      watchOpens(g);
      const at = truceShores(g, ['SOV']);
      if (left > PARLEY.warn) { expect([at, marks(g)]).toEqual([null, []]); continue; }
      expect(names(at!.shores)).toEqual(['Etorofu', 'Paramushiro']);
      expect(at!.line).toBe('Soviet troops could come by sea: nobody holds Etorofu and Paramushiro, within their reach. Post troops there while the truce lasts.');
      // Nothing it names holds a division or more, and all of it is his.
      for (const r of at!.shores) expect([r.ctrl, r.units.filter((c) => c.kind !== 'fort').reduce((n, c) => n + c.divs * c.str, 0) < TRUEWATCH.thin], r.name).toEqual(['JAP', true]);
    }
  });

  it('a garrison put there takes the place out of the sentence at once', () => {
    const g = truce(['SOV'], 2);
    onlyOpen(g, ['Etorofu', 'Paramushiro']);
    watchOpens(g);
    expect(names(truceShores(g, ['SOV'])!.shores)).toContain('Etorofu');
    const c = addCorps(g, 'JAP', 'test garrison', 'inf', 2, 'Etorofu', {});
    expect(names(truceShores(g, ['SOV'])!.shores)).toEqual(['Paramushiro']);
    // Worn down under one division, it is named again, and not as an empty place.
    c.str = 0.3;
    expect(truceShores(g, ['SOV'])!.line).toBe('Soviet troops could come by sea: nobody holds Paramushiro, and less than one division holds Etorofu, all within their reach. Post troops there while the truce lasts.');
  });

  it('the list\'s row and PEACE TALKS say it, with a way to the first of them; a country with no troopships is not named', () => {
    const g = truce(['SOV', 'CHN'], 2);
    onlyOpen(g, ['Etorofu', 'Paramushiro']);
    g.nations.CHN.sealift = 0;
    watchOpens(g);
    expect(marks(g).every((k) => k.startsWith('ts:SOV:'))).toBe(true);
    TC.load(saveGame(g));
    const row = TC.view().todo.find((r) => /TRUCES? .*IN [A-Z]+$/.test(r.t))!;
    expect(row.tip).toContain('Their troops could come by sea: nobody holds Etorofu and Paramushiro, within their reach.');
    expect(row.tip).toMatch(/Post troops there while the truce lasts\. Click to open PEACE TALKS\.$/);
    const rows = TC.page('peace').sections.flatMap((x) => x.rows), sov = rows.find((r) => r.nat === 'SOV')!, chi = rows.find((r) => r.nat === 'CHN')!;
    expect(sov.lines[1]).toBe(truceShores(g, ['SOV'])!.line);
    expect([sov.tones, sov.buttons.map((b) => [b.label, b.act])]).toEqual([['', 'amber'], [['GO THERE', `goto:region:${truceShores(g, ['SOV'])!.shores[0].id}`]]]);
    expect([chi.lines.length, chi.buttons]).toEqual([1, []]);
  });

  it('it reads and changes nothing else: the war it asks of is a reading, no war begins, and a second asking gives the same marks', () => {
    const g = truce(['SOV'], 2);
    watchOpens(g);
    const first = marks(g), text = JSON.stringify(g.nations);
    watchOpens(g);
    expect(marks(g)).toEqual(first);
    const w = warAgain(g, ['SOV']);
    expect([atWar(w, 'JAP', 'SOV'), atWar(w, 'SOV', 'JAP'), atWar(g, 'JAP', 'SOV'), atWar(g, 'SOV', 'JAP')]).toEqual([true, true, false, false]);
    expect(w.regions).toBe(g.regions);
    expect(truceEnding(g)).toHaveLength(1);
    expect(JSON.stringify(g.nations)).toBe(text);
  });

  it('is Peace at a price\'s own: nothing with that switch off, and the same with the coast watch\'s switch on or off', () => {
    const off = truce(['SOV'], 2, false);
    watchOpens(off);
    expect([marks(off), truceShores(off, ['SOV'])]).toEqual([[], null]);
    const a = truce(['SOV'], 2), b = truce(['SOV'], 2);
    setTrueWatch(a, true); setTrueWatch(b, false);
    watchOpens(a); watchOpens(b);
    expect(marks(a)).toEqual(marks(b));
    expect(marks(a).length).toBeGreaterThan(0);
  });
});
