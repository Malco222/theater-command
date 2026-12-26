// Speed, 26 December 2026: a search by sea asks of some four hundred ports whether they would take a corps. navy.ts
// quayTakes answers it, looking up what hangs on the port alone once for all corps; whyNotQuay says why not, in words, and
// asks everything each time. Whatever is added to the one belongs in the other: here both are asked of every port, all
// corps inside one reading of the sea, as the plan for the armies over the water asks them.
import { vi } from 'vitest';
// (the saves are of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';
import { allied, hostileUnits } from '../src/campaign/game';
import { quayTakes, seaReading, sideHarbours, whyNotQuay } from '../src/campaign/navy';
import { loadGame } from '../src/campaign/save';
import type { Corps, Game } from '../src/campaign/types';

const war = (name: string): Game => loadGame(gunzipSync(readFileSync(new URL(`../unreal/TheaterCommand/Tools/pacific_run/saves/${name}.json.gz`, import.meta.url))).toString())!;

describe.each(['usa-1944-07-no-way-to-japan', 'jap-1943-08-oil-lane-shut'])('the ports that take a corps in %s', (name) => {
  const g = war(name), me = g.human!, ports = g.regions.filter((r) => r.port && r.seas.length), mine = ports.filter((r) => r.ctrl === me);

  it('are those whyNotQuay finds nothing against', () => {
    const kinds = new Set<string>(), some = g.corps.filter((c) => !c.dead && c.nat === me && !kinds.has(`${c.kind}${Math.round(c.divs * c.str)}`) && !!kinds.add(`${c.kind}${Math.round(c.divs * c.str)}`));
    let yes = 0, no = 0;
    seaReading(g, () => {
      for (const c of some) for (const from of mine.filter((_, i) => i % 9 === 0)) for (const ap of [Math.max(c.ap, c.apMax), 0]) {
        const at: Corps = { ...c, reg: from.id, ap }, takes = quayTakes(g, at);
        for (const p of ports) {
          const free = whyNotQuay(g, at, p, true) === null && !hostileUnits(g, p, me).length;
          if (takes(p) !== free) expect(`${c.name} from ${from.name} to ${p.name}: ${takes(p)}`).toBe(`${free}, ${whyNotQuay(g, at, p, true)}`);
          if (free) yes++; else no++;
        }
      }
    });
    expect(some.length).toBeGreaterThan(5);
    expect(yes).toBeGreaterThan(5000);
    expect(no).toBeGreaterThan(5000);
  }, 60_000);

  it('are those of his side, each beside the others on the same seas', () => {
    const h = sideHarbours(g, me);
    expect(h.all).toEqual(ports.filter((p) => allied(g, me, p.ctrl)));
    h.all.forEach((p, i) => { expect(h.seas[h.of[i]]).toContain(p); expect(h.seas[h.of[i]][0].seas).toEqual(p.seas); });
    expect(h.seas.reduce((n, l) => n + l.length, 0)).toBe(h.all.length);
    for (const r of g.regions) if (h.holds(r.id) !== allied(g, me, r.ctrl)) expect(r.name).toBe('');
  });
});
