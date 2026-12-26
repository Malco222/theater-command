// The last look over the campaign's screens on the joined version (26 December 2026, seven saved wars): what the red
// row of an open capital says of a country that fights on from its colonies, and the order of PROMISE A TOWN.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { describe, expect, it } from 'vitest';
import { homeAlarms } from '../src/campaign/danger';
import { seatAfter, setExile } from '../src/campaign/exile';
import { addCorps, atWar, computeSupply, createGame, declareWar } from '../src/campaign/game';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, promiseTargetsOf, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Row { title: string }
interface Section { heading: string; rows: Row[] }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; page(id: string): { sections: Section[] } } }).TC;

/** The grand campaign with `nat` in the player's hands, at his first turn. */
function begun(nat: string, seed: number): Game {
  const g = startOpen(createGame(seed, nat));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  return g;
}

describe('the red row of a capital that lies open', () => {
  it('says the government sails where the war goes on from the colonies, and that the country is out of it where it does not', () => {
    // (Italy led from Obbia, July 1945: "If Obbia falls, Italy is out of the war" stood beside a card that promised Bender Cassim.)
    const g = begun('NED', 17);
    if (!atWar(g, 'GER', 'NED')) declareWar(g, 'GER', 'NED');
    addCorps(g, 'GER', 'Test Army', 'inf', 40, 'Ruhr', {});
    computeSupply(g);
    const city = g.regions[g.nations.NED.capital].name, row = (): string => { const [a] = homeAlarms(g, 'NED'); return a.capital ?? a.lines[1]; };
    setExile(g, true);
    const next = seatAfter(g, 'NED');
    expect(next).not.toBeNull();
    expect(row()).toContain(`If ${city} falls, your government sails for ${next!.name} to fight on from there.`);
    expect(row()).not.toContain('out of the war');
    setExile(g, false);
    expect(row()).toContain(`If ${city} falls, the Netherlands is out of the war.`);
  }, 120_000);
});

describe('PROMISE A TOWN', () => {
  it('shows the towns there is a chance of first, each group in the order the cabinet reckons them', () => {
    // (Japan, January 1944: Bhamo at 99% stood under four towns with no chance yet. France of September 1939 is reckoned so too.)
    const g = begun('FRA', 7);
    TC.load(saveGame(g));
    const rows = TC.page('cabinet').sections.find((s) => s.heading === 'PROMISE A TOWN')!.rows.map((r) => r.title);
    const reckoned = promiseTargetsOf(g, 6), none = reckoned.filter((t) => t.chance < 0.005);
    expect(reckoned[0].chance).toBeLessThan(0.005);
    expect(none.length).toBeLessThan(reckoned.length);
    expect(rows.map((t) => t.split('  \u00B7  ')[0])).toEqual([...reckoned.filter((t) => t.chance >= 0.005), ...none].map((t) => t.town));
    expect(rows.slice(-none.length).every((t) => t.endsWith('no chance yet'))).toBe(true);
  }, 120_000);
});
