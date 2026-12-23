// The raid planner's menu never shows a dead way in (the campaign playtest's find, 22 December 2026): "Bomb an
// airfield" stood on PLAN A RAID with a lit PICK A TARGET, and neither its targets, its plan nor its order was known to
// the pages, so the room closed. Whatever kind the menu lists, its targets open; and the airfield raid is planned and flown.
import { describe, expect, it } from 'vitest';
import { airAct, airPage } from '../src/campaign/airpages';
import { airfieldsHold } from '../src/campaign/air';
import { fieldTier } from '../src/campaign/fieldstate';
import { atWar, createGame } from '../src/campaign/game';
import { startOpen } from '../src/campaign/staff';
import { raidMenu, setAirfieldTargets } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

/** Germany led by the player, two of her bomber groups and a fighter group on her concrete airfield nearest an enemy one. */
function war(on: boolean): Game {
  const g = startOpen(createGame(3, 'GER'));
  if (on) setAirfieldTargets(g, true);
  const foe = g.regions.filter((r) => atWar(g, 'GER', r.ctrl) && airfieldsHold(g, r.id) > 0);
  const own = g.regions.filter((r) => r.ctrl === 'GER' && fieldTier(g, r.id) === 'full');
  const apart = (a: number, b: number): number => Math.hypot(g.regions[a].x - g.regions[b].x, g.regions[a].y - g.regions[b].y);
  const near = own.map((r) => ({ id: r.id, d: Math.min(...foe.map((f) => apart(r.id, f.id))) })).sort((a, b) => a.d - b.d)[0].id;
  const groups = g.airFleets.filter((f) => f.nat === 'GER' && f.ship === undefined);
  for (const f of [...groups.filter((x) => x.bmr > 0).slice(0, 2), groups.find((x) => x.kind === 'ftr')!]) { f.base = near; f.ready = 1; }
  return g;
}

describe('the raid planner\'s menu', () => {
  it('opens the targets of every kind it lists, with airfields as targets and without', () => {
    for (const on of [true, false]) {
      const g = war(on);
      const menu = raidMenu(g);
      expect(menu.some((k) => k.key === 'airfield')).toBe(on);
      for (const k of menu) expect(airPage(g, `raid:${k.key}`, -1)?.id, k.key).toBe(`raid:${k.key}`);
      expect(menu.every((k) => !/only with/i.test(k.blurb))).toBe(true);
    }
  });

  it('plans an airfield raid and flies it', () => {
    const g = war(true);
    const targets = airPage(g, 'raid:airfield', -1)!;
    const way = targets.sections.flatMap((s) => s.rows).flatMap((r) => r.buttons).find((b) => b.ok)!;
    expect(way.act).toMatch(/^open:plan:airfield:\d+:[\d.]+$/);
    const plan = airPage(g, way.act.slice('open:'.length), -1)!;
    const go = plan.top.find((b) => b.label === 'FLY THE RAID')!;
    expect(go.ok).toBe(true);
    const done = airAct(g, go.act)!;
    expect(done.ok).toBe(true);
    expect(g.airReports.find((r) => r.id === done.report)?.mission).toBe('airfield');
    expect(done.note).not.toBe('');
  });
});
