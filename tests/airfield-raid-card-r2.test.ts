// The airfield raid's card says what its chance weighs (the campaign playtest's find, 22 December 2026). The chance on
// every raid card is the exchange: what the raid costs the enemy, in aircraft, against the aircraft it costs the raiders.
// A field with nothing on it is shut all the same and is worth nothing by that count, so its card read "Chance of success
// 0%: very likely to fail" above "Should shut the field until its owner repairs it", and the raid, flown, shut it. The
// number and the rule stand (air.ts and damage.json are not touched); the words claim the exchange and no more, and the
// card no longer gives fighter odds where nobody can come up or no fighter goes.
import { describe, expect, it } from 'vitest';
import { airAct, airPage } from '../src/campaign/airpages';
import { airfieldsHold, assessAir, fightersOver, forecastAir } from '../src/campaign/air';
import { planRaid } from '../src/campaign/airwar';
import { fieldShut, fieldTier } from '../src/campaign/fieldstate';
import { atWar, createGame } from '../src/campaign/game';
import { startOpen } from '../src/campaign/staff';
import { setAirfieldTargets } from '../src/campaign/turn';
import type { AirFleet, Game } from '../src/campaign/types';

const WORTH = ['Very likely to be worth its losses', 'Likely to be worth its losses', 'It could go either way', 'Unlikely to be worth its losses', 'Very unlikely to be worth its losses'];
const SUCCEED = ['Very likely to succeed', 'Likely to succeed', 'It could go either way', 'Likely to fail', 'Very likely to fail'];
const MEASURE = 'Chance the raid costs the enemy more than it costs you';

/** Germany led by the player, airfields as targets on, two of her bomber groups and a fighter group on her concrete field nearest an enemy one. */
function war(): { g: Game; bombers: AirFleet[]; fighters: AirFleet } {
  const g = startOpen(createGame(3, 'GER'));
  setAirfieldTargets(g, true);
  const foe = g.regions.filter((r) => atWar(g, 'GER', r.ctrl) && airfieldsHold(g, r.id) > 0);
  const own = g.regions.filter((r) => r.ctrl === 'GER' && fieldTier(g, r.id) === 'full');
  const apart = (a: number, b: number): number => Math.hypot(g.regions[a].x - g.regions[b].x, g.regions[a].y - g.regions[b].y);
  const near = own.map((r) => ({ id: r.id, d: Math.min(...foe.map((f) => apart(r.id, f.id))) })).sort((a, b) => a.d - b.d)[0].id;
  const groups = g.airFleets.filter((f) => f.nat === 'GER' && f.ship === undefined);
  const bombers = groups.filter((x) => x.bmr > 0).slice(0, 2), fighters = groups.find((x) => x.kind === 'ftr')!;
  for (const f of [...bombers, fighters]) { f.base = near; f.ready = 1; }
  return { g, bombers, fighters };
}
/** Every enemy field the bombers can be planned against, with its plan. */
const plans = (g: Game, ids: number[]) =>
  g.regions.filter((r) => atWar(g, 'GER', r.ctrl) && airfieldsHold(g, r.id) > 0).map((r) => ({ id: r.id, p: planRaid(g, 'airfield', r.id, ids) })).filter((x) => !x.p.why);
const based = (g: Game, id: number): number => g.airFleets.filter((f) => f.base === id && f.ship === undefined && atWar(g, 'GER', f.nat)).reduce((s, f) => s + f.ftr + f.bmr, 0);

describe('the airfield raid\'s card', () => {
  it('words its chance for the exchange it weighs: never "succeed" or "fail", and the number is the forecast\'s', () => {
    const { g, bombers } = war();
    const all = plans(g, bombers.map((f) => f.id));
    expect(all.length).toBeGreaterThan(5);
    for (const { id, p } of all) {
      expect(WORTH, `${g.regions[id].name}`).toContain(p.verdict);
      expect(p.measure).toBe(MEASURE);
      const a = assessAir(g, bombers, 'airfield', id);
      expect(p.success).toBe(forecastAir(g, a, 'airfield', id).success);
      expect(p.verdict).toBe(WORTH[p.success >= 0.8 ? 0 : p.success >= 0.6 ? 1 : p.success >= 0.4 ? 2 : p.success >= 0.2 ? 3 : 4]);
    }
    // Both ends of the scale are met in this war, so the words are read at each.
    expect(all.some((x) => x.p.success >= 0.8) && all.some((x) => x.p.success < 0.2)).toBe(true);
  });

  it('an empty field nobody defends: the card says the raid should shut it and that it is not worth its losses, and the raid shuts it', () => {
    const { g, bombers } = war();
    const ids = bombers.map((f) => f.id);
    // The playtest's case: nothing based there, no fighter in reach, bombers enough through to shut it, nothing to burn.
    const hit = plans(g, ids).find((x) => based(g, x.id) === 0 && fightersOver(g, x.id, 'GER') < 1 && x.p.success < 0.2 && x.p.effects.some((e) => /^Should shut the field/.test(e)));
    expect(hit).toBeDefined();
    const { id, p } = hit!;
    expect(p.verdict).toBe('Very unlikely to be worth its losses');
    expect(p.effects.join(' ')).not.toMatch(/Fighter odds|go up to meet/);
    expect(p.effects).toContain('No fighters will come up to meet it.');
    const page = airPage(g, `plan:airfield:${id}:${ids.join('.')}`, -1)!;
    expect(page.headline).toBe(`Very unlikely to be worth its losses: ${Math.round(p.success * 100)}%`);
    expect(page.note.startsWith(`${MEASURE}: ${Math.round(p.success * 100)}%. Likely losses: `)).toBe(true);
    expect(page.note).toContain('Should shut the field until its owner repairs it.');
    expect(`${page.headline} ${page.note}`).not.toMatch(/success|succeed|fail/i);
    // The targets' page gives the same line under the target.
    const row = airPage(g, 'raid:airfield', -1)!.sections.flatMap((s) => s.rows).find((r) => r.buttons.some((b) => b.act.startsWith(`open:plan:airfield:${id}:`)))!;
    expect(row.lines.join(' ')).not.toMatch(/success|succeed|fail/i);
    // Flown, it does what the card said.
    expect(fieldShut(g, id)).toBe(false);
    const done = airAct(g, page.top.find((b) => b.label === 'FLY THE RAID')!.act)!;
    expect(done.ok).toBe(true);
    expect(fieldShut(g, id)).toBe(true);
  });

  it('gives fighter odds only where fighters go and fighters come up', () => {
    const { g, bombers } = war();
    const met = plans(g, bombers.map((f) => f.id)).find((x) => fightersOver(g, x.id, 'GER') >= 1 && x.p.meets.length > 0);
    expect(met).toBeDefined();
    expect(met!.p.fighters).toBe(0);
    expect(met!.p.effects).toContain('No fighters go with the bombers: the fighters based there go up to meet them first.');
    expect(met!.p.effects.join(' ')).not.toMatch(/Fighter odds/);
    // British bombers and the fighters with them, beside Germany's largest field in a war nobody plays: the odds are given.
    const w = startOpen(createGame(3, null));
    setAirfieldTargets(w, true);
    const main = w.airFleets.filter((x) => x.nat === 'GER' && x.ship === undefined && x.ftr + x.bmr > 0).sort((a, b) => b.ftr + b.bmr - (a.ftr + a.bmr))[0].base;
    const T = w.regions[main];
    const near = w.regions.filter((r) => r.id !== main && fieldTier(w, r.id) === 'full').sort((a, b) => Math.hypot(a.x - T.x, a.y - T.y) - Math.hypot(b.x - T.x, b.y - T.y))[0].id;
    const raf = w.airFleets.filter((f) => f.nat === 'UK' && f.ship === undefined);
    const going = [...raf.filter((f) => f.bmr > 0).slice(0, 2), raf.find((f) => f.kind === 'ftr')!];
    for (const f of going) { f.base = near; f.ready = 1; }
    const p = planRaid(w, 'airfield', main, going.map((f) => f.id), 'UK');
    expect(p.why).toBeNull();
    expect(p.fighters).toBeGreaterThan(0);
    expect(p.meets.length).toBeGreaterThan(0);
    expect(p.effects.some((e) => /^Fighter odds .* going in: the fighters based there go up to meet you first\.$/.test(e))).toBe(true);
    expect(WORTH).toContain(p.verdict);
  });

  it('a raid on shipping and one on a town claim the exchange too: neither counts what the bombs are for', () => {
    const { g, bombers } = war();
    let seen = 0;
    for (let i = 0; i < g.seas.length; i++) {
      const p = planRaid(g, 'strike', i, bombers.map((f) => f.id));
      if (p.why) continue;
      expect(WORTH).toContain(p.verdict);
      expect(p.measure).toBe(MEASURE);
      seen++;
    }
    expect(seen).toBeGreaterThan(0);
  });

  it('leaves every other raid\'s card as it was', () => {
    const { g } = war();
    let seen = 0;
    for (const kind of ['bomb', 'superiority', 'ground'] as const) {
      const page = airPage(g, `raid:${kind}`, -1)!;
      const way = page.sections.flatMap((s) => s.rows).flatMap((r) => r.buttons).find((b) => b.ok && /^open:plan:/.test(b.act));
      if (!way) continue;
      const [, , target, picked] = way.act.slice('open:'.length).split(':');
      const p = planRaid(g, kind, Number(target), picked.split('.').map(Number));
      expect(p.measure, kind).toBeUndefined();
      expect([...SUCCEED, 'No fighters will come up', 'Very likely to win the air fight', 'Likely to win the air fight', 'The air fight could go either way', 'Likely to lose the air fight', 'Very likely to lose the air fight'], kind).toContain(p.verdict);
      const plan = airPage(g, way.act.slice('open:'.length), -1)!;
      expect(plan.note.startsWith('Chance of success '), kind).toBe(true);
      seen++;
    }
    expect(seen).toBeGreaterThanOrEqual(2);
  });
});
