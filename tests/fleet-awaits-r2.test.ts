// A fleet that waits for his order (release 2; the Pacific playtest of 24 December 2026, finds J34 and J64;
// src/campaign/forgotten.ts fleetRow).
//
// Japan's main battle fleet lay in harbour at Aomori for thirty months under one order the player had given it by hand in
// 1941: the admirals leave such a fleet to him, and no row of the chief of staff's list said that it waited. Now one does, two months on: which fleets, where and since when, with the two ways
// out. Amber while the enemy is about; never for a fleet the admirals run.
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { fleetKnown } from '../src/campaign/carriers';
import { setDesk } from '../src/campaign/depth';
import { atWar, capture, createGame, setWar } from '../src/campaign/game';
import { setFog } from '../src/campaign/intel';
import { fleetReach } from '../src/campaign/navy';
import { quietRowClass, quietRowMark, quietRowSigns } from '../src/campaign/quiet';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Fleet, Game } from '../src/campaign/types';
import { setVoyageLog } from '../src/campaign/voyage';

interface Todo { k: string; t: string; tip: string; tone?: number; sort?: string }
interface Page { title?: string }
const TC = (globalThis as Record<string, unknown>).TC as {
  load(text: string): unknown; save(): { text: string }; view(): { todo: Todo[] }; endMonth(): unknown; act(what: string): unknown; page(id: string): Page;
};
const row = (): Todo | undefined => TC.view().todo.find((r) => r.k.startsWith('page:fleet:'));

/** Germany's own month in the autumn of 1939, at war with Britain; `staff`: the admirals run the navy. */
function germany(log: boolean, staff = true): Game {
  const g = startOpen(createGame(3, 'GER'));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  setDesk(g, 'navy', staff);
  setVoyageLog(g, log);
  setFog(g, false);
  beginHuman(g);
  if (!atWar(g, 'GER', 'UK')) setWar(g, 'GER', 'UK');
  // (The Battle Fleet shells Poland's coast in the war's first month: work done, from which its wait would be counted.)
  for (const f of g.fleets) delete f.shelled;
  return g;
}
const fleet = (g: Game, name: string): Fleet => g.fleets.find((f) => f.nat === 'GER' && f.name === name)!;
/** A war with every enemy ship in harbour, so that nothing of his is seen at sea. */
const quietSeas = (g: Game): void => { for (const f of g.fleets) if (f.nat !== 'GER') f.stance = 'port'; };
/** A fleet that has lain in one harbour under his own orders for so many months, by its voyage log. */
function lain(g: Game, f: Fleet, months: number): Fleet {
  g.turn = 25;
  f.ordered = true; f.stance = 'port';
  f.voyage = Array.from({ length: months }, (_, i) => ({ t: g.turn - months + i, s: 'port' as const, z: f.zone, p: f.port! }));
  return f;
}
const load = (g: Game): void => { TC.load(saveGame(g)); };

describe('a fleet kept under his own orders, in harbour with none to carry out', () => {
  for (const log of [true, false]) it(`ordered into harbour by hand it is told two months on, ${log ? 'by its voyage log' : 'by the list\'s own count where no log is kept'}`, () => {
    const g = germany(log), id = fleet(g, 'Battle Fleet').id;
    load(g);
    TC.act(`fleet:${id}:${fleet(g, 'Battle Fleet').home}:port`);
    expect(row(), 'the month of the order').toBeUndefined();
    TC.endMonth();
    expect(row(), 'one month on').toBeUndefined();
    TC.endMonth();
    const x = row()!;
    expect(x, 'two months on').toBeDefined();
    expect(x.k).toBe(`page:fleet:${id}`);
    expect(x.t).toBe('THE BATTLE FLEET AWAITS YOUR ORDER');
    expect(x.tip).toContain('this fleet lies in harbour: the Battle Fleet at Wilhelmshaven (');
    expect(x.tip).toContain('two months)');
    expect(x.tip).toContain('Your admirals leave it to you. Give it an order, or press HAND BACK TO YOUR ADMIRALS on its page and they sail it again from next month.');
    // The count is kept with the war, so a war saved and opened again says the same.
    TC.load(TC.save().text);
    expect(row()).toEqual(x);
    // The page the press opens is there, and handed back the fleet is his admirals' business again.
    expect(JSON.stringify(TC.page(`fleet:${id}`))).toContain('HAND BACK TO YOUR ADMIRALS');
    TC.act(`fleetstaff:${id}`);
    expect(row()).toBeUndefined();
  }, 60000);

  it('is never said of a fleet the admirals run, nor of one with something to do, nor in peace', () => {
    const g = germany(true), f = lain(g, fleet(g, 'Battle Fleet'), 6);
    load(g); expect(row()).toBeDefined();
    delete f.ordered; load(g); expect(row(), 'the admirals\' own').toBeUndefined();
    f.ordered = true; f.stance = 'patrol'; load(g); expect(row(), 'at sea').toBeUndefined();
    f.stance = 'port'; f.shelled = g.turn - 1; load(g); expect(row(), 'it shelled a coast last month').toBeUndefined();
    delete f.shelled; f.ready = 0.1; load(g); expect(row(), 'under repair').toBeUndefined();
    f.ready = 1;
    for (const id of [...g.nations.GER.atWar]) { g.nations.GER.atWar = g.nations.GER.atWar.filter((x) => x !== id); g.nations[id].atWar = g.nations[id].atWar.filter((x) => x !== 'GER'); }
    load(g); expect(row(), 'at peace').toBeUndefined();
  });

  it('with no enemy about it is a plain standing job; with his ships in a sea it can reach, or a coast just lost, amber', () => {
    const g = germany(true), f = lain(g, fleet(g, 'Battle Fleet'), 19);
    quietSeas(g); load(g);
    expect(row()!.tone ?? 0).toBe(0);
    expect(row()!.tip).not.toMatch(/Enemy ships|has just taken/);
    expect(row()!.tip).toContain('the Battle Fleet at Wilhelmshaven (19 months or more)');
    // (A log that shows it at sea before that tells the month it came in.)
    f.voyage!.unshift({ t: 5, s: 'patrol', z: f.zone, p: f.port! }); load(g);
    expect(row()!.tip).toContain('the Battle Fleet at Wilhelmshaven (since February 1940, 19 months)');
    const home = g.fleets.find((x) => x.nat === 'UK' && x.name === 'Home Fleet')!;
    home.stance = 'patrol'; home.zone = f.zone; load(g);
    expect(row()!.tone).toBe(1);
    expect(row()!.tip).toMatch(/Enemy ships have been seen (in|on|off) .+, within its reach\./);
    // A place of his with a coast in enemy hands since last month does it too.
    home.stance = 'port';
    const coast = g.regions.find((r) => r.ctrl === 'GER' && r.seas.length > 0 && r.id !== f.home && r.name !== 'Berlin' && r.id !== g.byName[f.port!]?.id)!;
    capture(g, coast, 'UK'); load(g);
    expect(row()!.tone).toBe(1);
    expect(row()!.tip).toContain('The enemy has just taken ');
  });

  it('several are one row, the largest first; without admirals the tip offers no handing back', () => {
    const g = germany(true, false), mine = g.fleets.filter((f) => f.nat === 'GER' && f.ready > 0.5 && Object.values(f.ships).some((n) => n > 0));
    for (const f of mine) lain(g, f, 4);
    load(g);
    const x = row()!;
    expect(x.t).toBe(`${mine.length} FLEETS AWAIT YOUR ORDER`);
    for (const f of mine.slice(0, 2)) expect(x.tip).toContain(`the ${f.name} at ${f.port}`);
    expect(x.tip).not.toContain('HAND BACK');
    expect(x.tip).toContain('Give each an order.');
  });
});

describe('under fog', () => {
  it('ships his side has not seen leave the row plain', () => {
    const g = germany(true), f = lain(g, fleet(g, 'Battle Fleet'), 4), home = g.fleets.find((x) => x.nat === 'UK' && x.name === 'Home Fleet')!;
    quietSeas(g); setFog(g, true);
    home.stance = 'patrol';
    const dark = fleetReach(g, f).find((z) => { home.zone = z; return fleetKnown(g, home, 'GER') === 'none'; });
    expect(dark, 'a sea in its reach where nobody of his sees them').toBeDefined();
    home.zone = dark!; load(g);
    expect(row()!.tone ?? 0).toBe(0);
    setFog(g, false); load(g);
    expect(row()!.tone).toBe(1);
  });
});

describe('the run of quiet months', () => {
  it('stops the month the row turns amber, once, and never for the plain one', () => {
    const near = { k: 'page:fleet:28', t: 'COMBINED FLEET AWAITS YOUR ORDER', tip: '', sort: 'near' }, idle = { ...near, sort: undefined };
    const names = (): boolean => false;
    expect(quietRowClass(near).id).toBe('fleet-near');
    expect(quietRowClass(idle).id).toBe('fleet-idle');
    expect(quietRowSigns([idle], [], names)).toEqual([]);
    expect(quietRowSigns([near], [quietRowMark(idle)], names)).toEqual([{ key: 'list', why: 'A fleet under your own orders lies idle in harbour while the enemy is about.' }]);
    expect(quietRowSigns([near], [quietRowMark(near)], names)).toEqual([]);
  });
});
