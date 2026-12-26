// A VOYAGE IN STAGES IS LOOKED AT TO ITS END (release 2; the game broken on purpose, 26 December 2026, find 39). A port beyond a
// month's sailing is reached by ports of his side's on the way, a month a leg. One order over the sea looked at the first leg
// alone: Japan of April 1943 was told "by ship from Tokyo to Oosthaven and on to Oslo: about 2 months", and MOVE THE ARMY named a
// landing in Scotland from there. Five corps sailed for Sumatra, from where no port lay within a month, and the order ended.
import { describe, expect, it, vi } from 'vitest';
vi.hoisted(() => { (globalThis as { TC_FAR?: number }).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { addCorps, allied, atWar } from '../src/campaign/game';
import { marchOf, orderSeaMarch, planSeaMarch } from '../src/campaign/marches';
import { sailReach, sailRisks, sailsFrom, seasBetween } from '../src/campaign/navy';
import { loadGame } from '../src/campaign/save';
import type { Corps, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const SAVE = readFileSync(new URL('../unreal/TheaterCommand/Tools/map_feel/feel7-far-uk-apr1942.save.json', import.meta.url), 'utf8') as string;
/** Britain on the whole world, April 1942, with no enemy at sea and ships enough. */
const britain = (): Game => {
  const g = loadGame(SAVE)!;
  g.fleets = g.fleets.filter((f) => !atWar(g, 'UK', f.nat)); g.airFleets = g.airFleets.filter((f) => !atWar(g, 'UK', f.nat));
  for (const n of Object.values(g.nations)) if (atWar(g, 'UK', n.id)) n.air = 0;
  g.nations.UK.sealift = 8;
  return g;
};
const corps = (g: Game, place: string): Corps => { const c = addCorps(g, 'UK', `Test Corps at ${place}`, 'inf', 1, g.byName[place].id, {}); c.ap = c.apMax; return c; };
const ports = (g: Game): Region[] => g.regions.filter((r) => r.port && r.seas.length > 0 && allied(g, 'UK', r.ctrl));

describe('an order over the sea to a port beyond a month\'s sailing', () => {
  it('is given only where every month of it ends in a port', () => {
    const g = britain(), from = g.regions[g.nations.UK.capital], reach = sailReach(g, 'UK');
    const c = corps(g, from.name);
    const far = ports(g).filter((r) => seasBetween(g, 'UK', from, r) > reach && planSeaMarch(g, c, r.id).ok);
    expect(far.length).toBeGreaterThan(5);
    for (const to of far.slice(0, 12)) {
      const way = planSeaMarch(g, c, to.id).way!;
      // Leg by leg, as the months would go: each ends in a port nearer to the last.
      let at = g.regions[way.via], legs = 1;
      while (at.id !== way.port) {
        const sails = sailsFrom(g, 'UK', at), end = g.regions[way.port], left = seasBetween(g, 'UK', at, end);
        const next = sails(end) ? end : ports(g).filter((p) => p !== at && sails(p) && seasBetween(g, 'UK', p, end) < left).sort((a, b) => seasBetween(g, 'UK', a, end) - seasBetween(g, 'UK', b, end))[0];
        expect(next, `${from.name} to ${to.name}, from ${at.name}`).toBeTruthy();
        at = next; legs++;
        expect(legs).toBeLessThan(9);
      }
      expect(way.arrives).toBeGreaterThanOrEqual(legs - 1);
      expect(way.risk).toBeGreaterThanOrEqual(sailRisks(g, 'UK', from)(g.regions[way.via]) - 1e-9);
    }
  }, 60000);

  it('is none at all where the ships would put in at a port with none beyond it', () => {
    const g = britain(), from = g.regions[g.nations.UK.capital], reach = sailReach(g, 'UK'), c = corps(g, from.name);
    const out = sailsFrom(g, 'UK', from), all = ports(g);
    // A far port with no road to it, and another on the way to it that he can put in at first but from which it is more than a month still.
    const to = all.find((r) => { const d = seasBetween(g, 'UK', from, r); return !r.nb.some((j) => allied(g, 'UK', g.regions[j].ctrl)) && d > reach + 1 && planSeaMarch(g, c, r.id).ok && all.some((p) => out(p) && seasBetween(g, 'UK', p, r) > reach && seasBetween(g, 'UK', p, r) < d); })!;
    expect(to).toBeTruthy();
    // Every port within a month of the far one is lost.
    const near = sailsFrom(g, 'UK', to);
    for (const p of all) if (p !== to && near(p)) p.port = false;
    expect(planSeaMarch(g, c, to.id).ok).toBe(false);
    expect(orderSeaMarch(g, c, to.id).kept).toBe(false);
    expect(marchOf(g, c)).toBe(-1);
  }, 60000);
});
