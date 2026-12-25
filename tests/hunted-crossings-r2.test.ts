// What a crossing between friendly harbours would cost, said over the harbour before the order (release 2,
// src/campaign/huntedways.ts; the Pacific playtest of 24 December 2026, A25: "Men are lost on an Atlantic crossing with
// no warning before the order ... the list of ports marks no danger ... and the ship order comes back with no words
// at all"). Words only: the offer itself, the tray's foot, every crossing and what it costs are what they were.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { addCorps, createGame, men } from '../src/campaign/game';
import { crossingShare, crossingWarn } from '../src/campaign/huntedways';
import { NAVY, crossingRisk, sailWay, seaRisk, shipCorps, whyNotShip } from '../src/campaign/navy';
import { saveGame } from '../src/campaign/save';
import { seaWhat } from '../src/campaign/sea-words';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

/** A whole-world war with a player, at his first month. */
function war(human: string): Game {
  const g = startOpen(createGame(3, human));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  return g;
}
function corps(g: Game, nat: string, name: string, at: Region, divs = 2): Corps {
  const c = addCorps(g, nat, name, 'inf', divs, at.id, {});
  c.str = 1;
  c.ap = c.apMax;
  return c;
}
const at = (g: Game, name: string): Region => g.byName[name];
/** The friendly harbours a corps is offered by sea this month, as the by-sea offer lists them. */
const offered = (g: Game, c: Corps): Region[] => g.regions.filter((r) => r.port && r.id !== c.reg && whyNotShip(g, c, r) === null);

describe('what a crossing by sea would cost, said before the order', () => {
  it('is said over every harbour whose crossing would cost men, with a sea of its own way, and over no other', () => {
    const g = war('UK');
    expect(g.nations.UK.atWar).toContain('GER');
    const home = at(g, 'Hampshire');
    const c = corps(g, 'UK', 'Test Corps', home);
    const ports = offered(g, c);
    let warned = 0, clear = 0;
    for (const r of ports) {
      const way = sailWay(g, 'UK', home, r)!;
      const share = NAVY.intercept.loss * crossingRisk(g, 'UK', way);
      expect(crossingShare(g, 'UK', home, r), r.name).toBeCloseTo(share, 12);
      const warn = crossingWarn(g, [c], r);
      if (share >= 0.005) {
        warned++;
        expect(warn, r.name).toMatch(/^The crossing runs through .+: about \d+ in 100 of the men could be lost to enemy ships and aircraft on the way\.$/);
        expect(warn, r.name).toContain(`about ${Math.max(1, Math.round(share * 100))} in 100`);
        // The seas it names are seas of that way in which the enemy is at work, the worst first.
        const hunted = way.filter((z) => seaRisk(g, z, 'UK') > 0).sort((a, b) => seaRisk(g, b, 'UK') - seaRisk(g, a, 'UK') || a - b);
        expect(hunted.length, r.name).toBeGreaterThan(0);
        expect(warn, r.name).toContain(`runs through ${seaWhat(g.seas[hunted[0]].name)}`);
        if (hunted.length > 2) expect(warn, r.name).toContain(`and ${hunted.length - 2} more hunted sea${hunted.length === 3 ? '' : 's'}:`);
      } else {
        clear++;
        expect(warn, r.name).toBe('');
      }
    }
    expect(warned, 'German submarines are at work off Britain in September 1939').toBeGreaterThan(3);
    expect(clear, 'a harbour of the same shore is reached without crossing a hunted sea').toBeGreaterThan(0);
    // Asking changes nothing.
    const before = saveGame(g);
    for (const r of ports.slice(0, 12)) crossingWarn(g, [c], r);
    expect(saveGame(g)).toBe(before);
  });

  it('gives the figure the crossing then costs: the men lost are the share that was said', () => {
    const g = war('UK');
    const home = at(g, 'Hampshire');
    const a = corps(g, 'UK', 'First Corps', home), b = corps(g, 'UK', 'Second Corps', home);
    const ports = offered(g, a);
    const far = ports.find((r) => crossingWarn(g, [a], r) !== '')!;
    const share = crossingShare(g, 'UK', home, far), had = men(a);
    expect(share).toBeGreaterThanOrEqual(0.005);
    expect(shipCorps(g, a, far)).toBe(true);
    expect((had - men(a)) / had).toBeCloseTo(share, 3);
    // And a harbour it says nothing of costs nobody.
    const near = ports.find((r) => crossingWarn(g, [b], r) === '' && whyNotShip(g, b, r) === null)!;
    const hadB = men(b);
    expect(shipCorps(g, b, near)).toBe(true);
    expect((hadB - men(b)) / hadB).toBeLessThan(0.005);
  });

  it('is nothing for a country at peace, for an empty hand, and for the harbour the corps stands in', () => {
    const g = war('USA');
    expect(g.nations.USA.atWar).toEqual([]);
    const c = corps(g, 'USA', 'Test Corps', at(g, 'New York'));
    const ports = offered(g, c);
    expect(ports.length).toBeGreaterThan(0);
    for (const r of ports.slice(0, 30)) { expect(crossingWarn(g, [c], r), r.name).toBe(''); expect(crossingShare(g, 'USA', at(g, 'New York'), r), r.name).toBe(0); }
    expect(crossingWarn(g, [], ports[0])).toBe('');
    expect(crossingWarn(g, [c], at(g, 'New York'))).toBe('');
  });

  it('is what the map asks over a harbour of the by-sea offer, and the tray\'s foot and the game are as they were', () => {
    const g = war('UK');
    const c = corps(g, 'UK', 'Test Corps', at(g, 'Hampshire'));
    TC().load(saveGame(g));
    const before = TC().save().text;
    const footBefore = TC().gateLeft([c.id]).line as string;
    const reach = TC().seaReach([c.id]);
    const ports = (reach.ports as number[]).map((id) => g.regions[id]);
    const hit = ports.find((r) => crossingWarn(g, [c], r) !== '')!, safe = ports.find((r) => crossingWarn(g, [c], r) === '')!;
    expect(TC().seaWarn([c.id], hit.id).why).toBe(crossingWarn(g, [c], hit));
    expect(TC().seaWarn([c.id], hit.id).why).toMatch(/^The crossing runs through /);
    // Nothing over a harbour reached in safety, over ground that is not his side's, over a place off the map, or for no corps.
    expect(TC().seaWarn([c.id], safe.id).why).toBe('');
    expect(TC().seaWarn([c.id], at(g, 'Hamburg').id).why).toBe('');
    expect(TC().seaWarn([c.id], -1).why).toBe('');
    expect(TC().seaWarn([], hit.id).why).toBe('');
    // The foot of the tray says of the seas what it said before (nothing): the warning is the harbour's own.
    expect(TC().gateLeft([c.id]).line).not.toMatch(/crossing runs through|hunt/);
    expect((TC().gateLeft([c.id]).line as string).startsWith(footBefore)).toBe(true);
    expect(TC().save().text).toBe(before);
  });
});
