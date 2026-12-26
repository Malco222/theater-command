// A shore he could land on once a fleet of his holds the sea behind it, and the button that sends it (release 2, the night
// playtest of 26 December 2026; src/campaign/seafirst.ts, Rules/moves-shores.ts). America, July 1945: a landing at Kushiro had
// 73%, a fleet worth 521 lay two seas off, and MOVE THE ARMY said that whatever he landed there would "most likely be thrown
// back or cut off". What it takes stood on the landing's card, which opens only over an army in hand.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore the same
import { gunzipSync } from 'node:zlib';
import { beforeEach, describe, expect, it, vi } from 'vitest';
vi.hoisted(() => { (globalThis as { TC_FAR?: number }).TC_FAR = 1; });
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { ensureSupply } from '../src/campaign/game';
import { shoresNow } from '../src/campaign/goodshores';
import { atSea, fleetPower, fleetReach } from '../src/campaign/navy';
import { NIGHT } from '../src/campaign/nightpresses';
import { loadGame, saveGame } from '../src/campaign/save';
import { onceHeld } from '../src/campaign/seafirst';
import type { Fleet, Game } from '../src/campaign/types';

interface Row { title: string; lines: string[]; buttons: { label: string; act: string; ok: boolean; tip: string }[] }
interface Page { headline: string; sections: { heading: string; text: string; rows: Row[] }[] }
const TC = (): any => (globalThis as any).TC;
const at = (g: Game, n: string): number => g.regions.find((r) => r.name === n)!.id;
const war = gunzipSync(readFileSync('unreal/TheaterCommand/Tools/pacific_run/saves/usa-1943-11-carriers-bare.json.gz')).toString();

/** November 1943: two corps at Adak, one of the enemy's on Karafuto across the Sea of Okhotsk, and the Pacific Fleet in harbour at Attu. */
let g: Game, fleet: Fleet;
beforeEach(() => {
  g = loadGame(war)!;
  fleet = g.fleets.find((f) => f.nat === 'USA' && f.name === 'Pacific Fleet')!;
  fleet.base = at(g, 'Attu'); fleet.home = fleet.zone = g.regions[fleet.base].seas[0]; fleet.stance = 'port';
  ensureSupply(g);
});
const shores = (): { heading: string; text: string; rows: Row[] } => (TC().page('moves') as Page).sections.find((s) => s.heading.startsWith('SHORES YOU COULD LAND ON'))!;

describe('the fleet that has to go first', () => {
  it('is named with what the landing comes to once it lies there', () => {
    const p = shoresNow(g)!, was = p.poor.find((x) => x.to === at(g, 'Karafuto'))!;
    expect([was.sea, was.chance > 0.4]).toEqual(['shut', true]);
    expect(fleetReach(g, fleet)).toContain(g.seas.findIndex((z) => z.name === 'Sea of Okhotsk'));
    const before = saveGame(g), [o] = onceHeld(g, p);
    expect([o.shore.to, o.fleets, Math.round(o.worth)]).toEqual([at(g, 'Karafuto'), [fleet.id], Math.round(fleetPower(g, fleet))]);
    expect(['open', 'contested']).toContain(o.shore.sea);
    expect(o.shore.after).not.toBe('lost');
    // (Asked with the fleet there, and put back: nothing of the war has moved.)
    expect(saveGame(g)).toBe(before);
    expect(p.poor.some((x) => x.to === o.shore.to)).toBe(false);
  });

  it('goes at one press, and the landing is on the list the same month', () => {
    TC().load(saveGame(g));
    const row = shores().rows.find((r) => r.title.startsWith('Karafuto'))!, sea = g.seas.findIndex((z) => z.name === 'Sea of Okhotsk');
    expect(row.title).toMatch(/^Karafuto {2}· {2}\d+( to \d+)?%, once your fleet holds the sea$/);
    expect(row.lines.join(' ')).toMatch(/Today the enemy could close the Sea of Okhotsk behind them, and no supply ship would come\..*The Pacific Fleet, worth \d+, can be there this month\. It would keep that sea open, if it stays while your men are ashore\./);
    const send = row.buttons[0];
    expect([send.label, send.act, send.ok]).toEqual(['SEND THE FLEET FIRST', `moves:fleet:${sea}:${at(g, 'Karafuto')}:${fleet.id}`, true]);
    expect(TC().act(send.act).note).toBe('The Pacific Fleet is on patrol in the Sea of Okhotsk now. Karafuto stands on the list of shores. Keep the fleet there while your men are ashore.');
    const now = loadGame(TC().save().text)!, f = now.fleets.find((x) => x.id === fleet.id)!;
    expect([atSea(f), f.zone, f.stance, f.ordered]).toEqual([true, sea, 'patrol', true]);
    const then = shores().rows.find((r) => r.title.startsWith('Karafuto'))!;
    expect([then.title.includes('once your fleet'), then.buttons[0].label]).toEqual([false, 'LAND 2 CORPS']);
  });

  it('is not promised where no fleet in reach could keep the sea open', () => {
    fleet.ships = { ...fleet.ships, bb: 0, cv: 0, ca: 1, dd: 2 };
    TC().load(saveGame(g));
    const s = shores();
    expect(s.rows.some((r) => r.title.startsWith('Karafuto'))).toBe(false);
    expect(s.text).toMatch(/Not listed( either)?: Karafuto\. Your men could take the beach, but the enemy's ships could close the sea behind them, and you have no fleet in reach that could keep it open\./);
  });

  it('has no row with that taken out (data/campaign/nightpresses.json): the shore stands among those not listed', () => {
    NIGHT.fleetfirst = false;
    try {
      TC().load(saveGame(g));
      const s = shores();
      expect(s.rows.some((r) => r.title.startsWith('Karafuto'))).toBe(false);
      expect(s.text).toMatch(/Not listed( either)?: [^.]*Karafuto/);
    } finally { NIGHT.fleetfirst = true; }
  });

  it('is told that a beach is lost, with the chance', () => {
    const to = g.regions[at(g, 'Karafuto')];
    for (const c of g.corps) if (!c.dead && c.reg === at(g, 'Adak') && c.nat === 'USA') c.str = 0.3;
    ensureSupply(g);
    TC().load(saveGame(g));
    expect(shores().text).toMatch(new RegExp(`Not listed( either)?: .*${to.name}.*What you could land there today would most likely be thrown back`));
  });
});
