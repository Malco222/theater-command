// With the far side off, the weather zones are exactly as they were before the far side's ground was given zones by
// where it lies (the Japan playtest of 15 December 2026, finding 2; weather-far-ground.test.ts has the far side on).
// Every province is matched as before, by who held it on the first day and where it lies on the old charts, and the
// sky's rows show only the old zones.
import { describe, expect, it } from 'vitest';
import { createGame } from '../src/campaign/game';
import { startOpen } from '../src/campaign/staff';
import { WEATHER, setWeather, skyView, zoneOfRegion } from '../src/campaign/weather';
import { beyondEurope, farOn, shoreOf } from '../src/campaign/world';
import type { Game } from '../src/campaign/types';

/** The zone as the rule read it before (owner clauses only), written out again here. */
function before(r: Game['regions'][number]): number {
  const who = r.first ?? r.owner, world = beyondEurope(r);
  const within = (v: number, b?: [number | null, number | null]): boolean => !b || ((b[0] === null || v >= b[0]) && (b[1] === null || v <= b[1]));
  const c = WEATHER.lands.find((l) => !l.far && l.world === world && l.nats!.includes(who) && within(r.x, l.x) && within(r.y, l.y));
  return c ? WEATHER.zones.findIndex((z) => z.key === c.zone) : -1;
}

describe('the far side off: every zone as it was', () => {
  for (const [what, make] of [['the grand campaign', () => startOpen(createGame(3, 'UK'))], ['a historical scenario', () => createGame(3, 'GER')]] as const) {
    it(`${what}: every province reads the zone it read before`, () => {
      const g = make();
      expect(farOn(g)).toBe(false);
      expect(g.regions.some((r) => shoreOf(r) === 2)).toBe(false);
      expect(g.regions.filter((r) => zoneOfRegion(g, r.id) !== before(r)).map((r) => r.name)).toEqual([]);
    });
  }

  it("the old zones keep their places in the list, and the sky's rows show only them", () => {
    const old = WEATHER.zones.filter((z) => !z.far);
    expect(WEATHER.zones.slice(0, old.length)).toEqual(old);
    const g = startOpen(createGame(3, 'UK'));
    setWeather(g, true);
    expect(skyView(g, 'UK')!.rows.map((r) => WEATHER.zones[r.zone].key)).toEqual(old.map((z) => z.key));
  });
});
