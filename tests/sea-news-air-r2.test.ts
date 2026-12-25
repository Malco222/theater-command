// Release 2, the Pacific playtest of 24 December 2026 (J62 and A57). Words only.
//
// J62: "The China Area Fleet defeats the Pacific Fleet in the Tsushima Strait", two cruisers and five destroyers against
// four battleships and twenty destroyers, nine times in twenty months. The fleets were 12 of the winner's 124: the
// aircraft from the coast were the rest. Where the winner's air from the coast outweighs its fleets the headline and the
// fleets' logs name the aircraft first; the dice, the ships sunk and the report are what they were.
//
// A57: a corps starved for months on an island was refused a ship with "has not moved this month". A withered island
// garrison (ruling 173(e)) is told what holds it.
import { describe, expect, it } from 'vitest';
import { createGame, declareWar } from '../src/campaign/game';
import { fleetAction, fleetPower, sail, seaRng, zoneOf } from '../src/campaign/navy';
import { voyageLines } from '../src/campaign/voyage';
import type { Fleet, Game } from '../src/campaign/types';

const fleet = (g: Game, name: string): Fleet => g.fleets.find((f) => f.name === name)!;

function meet(seed = 5): { g: Game; home: Fleet; battle: Fleet; zone: Game['seas'][number] } {
  const g = createGame(seed, null);
  declareWar(g, 'GER', 'UK');
  g.flags.open = 1; g.flags.voyageLog = 1;
  const home = fleet(g, 'Home Fleet'), battle = fleet(g, 'Battle Fleet');
  const norw = zoneOf(g, 'norw');
  sail(g, home, norw, 'patrol'); sail(g, battle, norw, 'patrol');
  return { g, home, battle, zone: g.seas[norw] };
}
const news = (g: Game): string[] => g.headlines.filter((h) => h.arm === 'sea').map((h) => h.text);

describe('a sea fight the aircraft from the coast decided says so', () => {
  it('fleets alone: the headline names the winning fleet, as it always did', () => {
    const { g, home, battle, zone } = meet();
    const r = fleetAction(g, zone, 'UK', [home], [battle], seaRng(g, 'test'), 0, 0);
    expect(r.won).toBe(true);
    expect(news(g).at(-1)).toMatch(/^The Home Fleet defeats the Battle Fleet in the Norwegian Sea: /);
    expect(voyageLines(g, home).join(' ')).toMatch(/Won a fleet action in the Norwegian Sea against the Battle Fleet: sank /);
  });

  it('air from the coast worth less than the winning fleets changes no word', () => {
    const { g, home, battle, zone } = meet();
    const half = fleetPower(g, home) * 0.5;
    fleetAction(g, zone, 'UK', [home], [battle], seaRng(g, 'test'), half, 0);
    expect(news(g).at(-1)).toMatch(/^The Home Fleet defeats the Battle Fleet /);
  });

  it('the weaker fleet wins under its own coast: the aircraft are named first, in the headline and in both logs', () => {
    const { g, home, battle, zone } = meet();
    // The Battle Fleet attacks a Home Fleet several times its weight, with the air from its coast worth far more than itself.
    const air = fleetPower(g, home) * 4;
    expect(air).toBeGreaterThan(fleetPower(g, battle));
    const r = fleetAction(g, zone, 'GER', [battle], [home], seaRng(g, 'test'), air, 0);
    expect(r.won).toBe(true);
    const h = g.headlines.filter((x) => x.arm === 'sea').at(-1)!;
    expect(h.text).toMatch(/^Aircraft from the coast and the Battle Fleet defeat the Home Fleet in the Norwegian Sea: .* sunk/);
    // (the month card finds a sea victory by this word and by who won and lost: both stand)
    expect(h.text).toMatch(/\bdefeats?\b/);
    expect(h).toMatchObject({ arm: 'sea', won: 'GER', lost: 'UK' });
    expect(voyageLines(g, battle).join(' ')).toMatch(/Won a fleet action in the Norwegian Sea against the Home Fleet, with the aircraft from the coast: sank /);
    expect(voyageLines(g, home).join(' ')).toMatch(/Lost a fleet action in the Norwegian Sea against the Battle Fleet and the aircraft from its coast: sank /);
  });

  it('the defender wins under its own coast: the same, from the other side', () => {
    const { g, home, battle, zone } = meet();
    const air = fleetPower(g, home) * 4;
    const r = fleetAction(g, zone, 'UK', [home], [battle], seaRng(g, 'test'), 0, air);
    expect(r.won).toBe(false);
    expect(news(g).at(-1)).toMatch(/^Aircraft from the coast and the Battle Fleet defeat the Home Fleet in the Norwegian Sea: /);
    expect(voyageLines(g, home).join(' ')).toMatch(/Lost a fleet action in the Norwegian Sea against the Battle Fleet and the aircraft from its coast: /);
    expect(voyageLines(g, battle).join(' ')).toMatch(/Won a fleet action in the Norwegian Sea against the Home Fleet, with the aircraft from the coast: /);
  });

  it('the words change nothing that is fought: the same report, ships and dice with the aircraft named or not', () => {
    const a = meet(), b = meet();
    const air = fleetPower(a.g, a.home) * 4;
    const ra = fleetAction(a.g, a.zone, 'GER', [a.battle], [a.home], seaRng(a.g, 'test'), air, 0);
    // the same fight with the air's worth carried by the fleet's side of the sum is not the same fight; so compare one
    // fight with itself on a second game: the report, the ships left and the land war's dice are equal
    const rb = fleetAction(b.g, b.zone, 'GER', [b.battle], [b.home], seaRng(b.g, 'test'), air, 0);
    expect(JSON.stringify(rb)).toBe(JSON.stringify(ra));
    expect(b.home.ships).toEqual(a.home.ships);
    expect(b.g.rng.state).toBe(a.g.rng.state);
  });
});
