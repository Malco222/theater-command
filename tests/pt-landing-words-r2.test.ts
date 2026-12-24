// The Pacific playtest of 24 December 2026, group 2: the landing card and the words for troops cut off overseas.
// Every mend here is to words, reasons and figures shown. Nothing that decides a war is touched, and each test says so
// where it can: the rule's own answer is read beside the card's.
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { addCorps, assess, atWar, createGame, setWar } from '../src/campaign/game';
import { carrierRules } from '../src/campaign/air';
import { fleetKnown } from '../src/campaign/carriers';
import { fogOn } from '../src/campaign/intel';
import { afterCrossing, fleetPower, landCorps, landingOpts, planLanding, sail, seaHold, shipCount, surfaceShips } from '../src/campaign/navy';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import type { Corps, Fleet, Game, Region } from '../src/campaign/types';

interface Card { ok: boolean; verdict: string; tone: string; under: string; lines: string[] }
const TC = (globalThis as unknown as { TC: { load(t: string): unknown; landingPlan(ids: number[], to: number): Card } }).TC;

/**
 * Italy the player's, at war with Britain and France, a corps at Rhodes for Cyprus. Every enemy fleet lies in harbour
 * but one British fleet, at sea off Cyprus. Italy has nothing in that sea, and (with `blind`) no aircraft to search it.
 */
function offCyprus(o: { blind?: boolean } = {}): { g: Game; cs: Corps[]; to: Region; foe: Fleet; sea: number } {
  const g = startOpen(createGame(3, null));
  g.human = 'ITA';
  setWar(g, 'ITA', 'UK');
  setWar(g, 'ITA', 'FRA');
  const to = g.byName.Cyprus, sea = to.seas[0];
  for (const f of g.fleets) if (atWar(g, f.nat, 'ITA')) sail(g, f, f.home, 'port');
  for (const f of g.fleets) if (f.nat === 'ITA' && f.zone === sea) sail(g, f, f.home, 'port');
  const foe = g.fleets.filter((f) => f.nat === 'UK' && surfaceShips(f) > 0).sort((a, b) => fleetPower(g, b) - fleetPower(g, a))[0];
  foe.base = -1; foe.home = sea; foe.zone = sea; foe.stance = 'patrol';
  if (o.blind) {
    // Nothing of Italy's searches that sea, and nothing else of the enemy's is in reach of it: the one fleet is the whole question.
    g.airFleets = [];
    g.fleets = g.fleets.filter((f) => f === foe || !atWar(g, f.nat, 'ITA'));
    for (const f of g.fleets) if (f !== foe && f.stance !== 'port') sail(g, f, f.home, 'port');
  }
  const cs = [addCorps(g, 'ITA', 'Corps from the Quay', 'inf', 3, g.byName.Rhodes.id, {})];
  return { g, cs, to, foe, sea };
}
const line = (h: { lines: { label: string; value: string; effect?: string }[] }, start: string) => h.lines.find((l) => l.label.startsWith(start));

describe('mend 1: the sea behind the beach, in the fleet page\'s own terms and under the same fog', () => {
  it('calls strength strength, and names the ships behind it as the fleet page counts them', () => {
    const { g, to, foe, sea } = offCyprus();
    g.flags.nofog = 1;
    const h = seaHold(g, 'ITA', [sea], to);
    expect(h.known).toBeUndefined();
    // No line calls a weight of ships "ships": a battleship counts ten there.
    expect(h.lines.some((l) => /^Enemy ships|^Your ships and aircraft/.test(l.label))).toBe(false);
    expect(line(h, 'Strength at sea')!.effect).toContain('a battleship counts 10');
    const now = line(h, 'Enemy strength in ')!;
    expect(now.label.endsWith(' now')).toBe(true);
    expect(now.value).toBe(Math.round(h.there).toLocaleString('en-US'));
    const n = surfaceShips(foe);
    expect(now.effect).toContain(`${n} surface warship${n === 1 ? '' : 's'}`);
    expect(Math.round(h.there)).not.toBe(shipCount(foe.ships)); // (the figure that used to be called "ships" is not their number)
    const mine = line(h, 'Your strength in ')!;
    expect(mine.value).toBe(Math.round(h.own.total).toLocaleString('en-US'));
    expect(mine.effect).toContain('no warships at sea there');
  });

  it('under the fog counts only the enemy the player has found, says so, and leaves the rule its own answer', () => {
    const { g, to, foe, sea } = offCyprus({ blind: true });
    expect(carrierRules(g) && fogOn(g, 'ITA')).toBe(true);
    expect(fleetKnown(g, foe, 'ITA')).toBe('none');
    const h = seaHold(g, 'ITA', [sea], to);
    // The rule: the fleet is there, and closes the sea.
    expect(h.there).toBeCloseTo(fleetPower(g, foe), 6);
    expect(h.open).toBe(false);
    // The card: none known, as far as is known, in a sea it says is not searched.
    const now = line(h, 'Enemy strength in ')!;
    expect(now.label.endsWith(' now, as far as is known')).toBe(true);
    expect(now.value).toBe('none known');
    expect(line(h, 'Your search of ')!.value).toBe('not searched');
    // (His aircraft on the coasts are in the player's picture of a sea whole, as on the fleet page: they still count.)
    expect(h.known!.foe).toBeCloseTo(h.air, 9);
    expect(h.known!.foe).toBeLessThan(h.foe - 1);
    expect([h.known!.open, h.known!.contested]).toEqual([true, false]);
    expect(line(h, 'The sea behind the beach')!.value).toBe('stays open');
    // The same game with the fog lifted: every figure of the rule the same, and the card then counts the fleet.
    const was = { there: h.there, come: h.come, foe: h.foe, need: h.need, open: h.open, contested: h.contested };
    g.flags.nofog = 1;
    const lit = seaHold(g, 'ITA', [sea], to);
    expect({ there: lit.there, come: lit.come, foe: lit.foe, need: lit.need, open: lit.open, contested: lit.contested }).toEqual(was);
    expect(line(lit, 'Enemy strength in ')!.value).toBe(Math.round(lit.there).toLocaleString('en-US'));
    expect(line(lit, 'The sea behind the beach')!.value).toBe('can be closed');
  });

  it('the player\'s card warns by what he knows, and asking changes nothing', () => {
    // The British fleet a sea away, unseen: the crossing is open today, and the rule says he would come and close it.
    const { g, cs, to, foe, sea } = offCyprus({ blind: true });
    const beside = g.seas[sea].adj.find((z) => {
      foe.home = z; foe.zone = z;
      const p = planLanding(g, cs, to);
      return p.why === null && !!p.hold && !p.hold.open && p.hold.come > 1 && fleetKnown(g, foe, 'ITA') !== 'exact';
    });
    expect(beside).toBeDefined();
    const rule = planLanding(g, cs, to).hold!;
    const k = fleetKnown(g, foe, 'ITA');
    expect([rule.open, rule.island]).toEqual([false, true]);
    expect(rule.known!.foe).toBeLessThan(rule.foe - 1);
    const was = saveGame(g);
    TC.load(was);
    const card = TC.landingPlan(cs.map((c) => c.id), to.id);
    expect(card.ok).toBe(true);
    const text = card.lines.join('\n');
    expect(text).toContain('now, as far as is known: none known');
    expect(text).not.toMatch(/Enemy ships |Your ships and aircraft /);
    // A fleet nobody has found is not on the card at all; one only reported is there by its reported size, and said to be.
    if (k === 'none') expect(text).not.toContain('Enemy strength that could come');
    else expect(text).toContain('Enemy strength that could come, as far as is known: ' + Math.round(rule.known!.foe - rule.air).toLocaleString('en-US') + '  (one force reported and not identified, reckoned by its reported size;');
    // The warning goes by the same count as the lines under it, and never by a fleet the fleet page has not found.
    const alone = `${card.verdict} ${card.under}`.includes('can close the ');
    expect(alone).toBe(!rule.known!.open);
    if (rule.known!.open) expect(text).toContain('As far as is known the enemy cannot close the ');
    // With the fog lifted the same card counts the fleet and gives the warning.
    g.flags.nofog = 1;
    TC.load(saveGame(g));
    const lit = TC.landingPlan(cs.map((c) => c.id), to.id);
    expect(lit.lines.join('\n')).toMatch(/Enemy strength that could come: \d+ {2}\(\d+ surface warships/);
    expect(`${lit.verdict} ${lit.under}`).toContain('can close the ');
    delete g.flags.nofog;
    expect(saveGame(g)).toBe(was);
  });
});

/** Italy the player's with its battle fleet off Malta, a British guard on the island and a weak British squadron at sea beside the fleet: a defended landing from Sicily on a crossing that costs something. */
function forMalta(guard = 2): { g: Game; cs: Corps[]; to: Region } {
  const g = startOpen(createGame(3, null));
  g.human = 'ITA';
  g.flags.nofog = 1;
  setWar(g, 'ITA', 'UK');
  setWar(g, 'ITA', 'FRA');
  const to = g.byName.Malta, sea = to.seas[0];
  for (const c of g.corps) if (c.reg === to.id) { to.units.splice(to.units.indexOf(c), 1); c.dead = true; }
  g.corps = g.corps.filter((c) => !c.dead);
  addCorps(g, 'UK', 'Island Guard', 'inf', guard, to.id, {});
  for (const f of g.fleets) if (atWar(g, f.nat, 'ITA')) sail(g, f, f.home, 'port');
  const mine = g.fleets.find((k) => k.nat === 'ITA' && surfaceShips(k) > 0)!;
  mine.base = -1; mine.home = sea; mine.zone = sea; mine.stance = 'patrol';
  const foe = g.fleets.filter((f) => f.nat === 'UK' && surfaceShips(f) > 0).sort((a, b) => fleetPower(g, a) - fleetPower(g, b))[0];
  foe.base = -1; foe.home = sea; foe.zone = sea; foe.stance = 'patrol';
  const cs = [addCorps(g, 'ITA', 'Corps from the Quay', 'inf', 3, g.byName.Sicily.id, {})];
  return { g, cs, to };
}

describe('mend 2: a fought landing says its chance, what failure costs, and the odds it is fought at', () => {
  it('gives the odds of the force as the crossing leaves it: the odds the fight is then fought at', () => {
    const { g, cs, to } = forMalta();
    const p = planLanding(g, cs, to);
    expect(p.why).toBeNull();
    expect(p.defended && !p.surprise && p.risk > 0.02).toBe(true);
    const was = saveGame(g);
    TC.load(was);
    const card = TC.landingPlan(cs.map((c) => c.id), to.id);
    expect(saveGame(g)).toBe(was);
    const text = card.lines.join('\n');
    const said = Number(/at odds of ([\d.]+) to 1 once the crossing has taken its share/.exec(text)![1]);
    // The quay's odds, which the card used to print, are better than the beach's.
    expect(p.assess!.odds).toBeGreaterThan(afterOdds(g, cs, to) + 0.005);
    const r = landCorps(g, cs, to);
    expect(r.report).not.toBeNull();
    expect(Math.abs(said - r.report!.odds)).toBeLessThan(0.051);
  });

  it('always says the chance in 100 and the bill, also where the fight itself is the headline', () => {
    for (const guard of [1, 2, 4]) {
      const { g, cs, to } = forMalta(guard);
      TC.load(saveGame(g));
      const card = TC.landingPlan(cs.map((c) => c.id), to.id);
      const text = card.lines.join('\n');
      expect(text).toMatch(/about \d+ in 100 to take Malta|your staff is sure of it|your staff gives it no chance/);
      expect(text).not.toMatch(/about (0|100) in 100 to take/);
      expect(text).toMatch(/(If it is thrown back|Thrown back, as it will be): you lose about [\d,]+ men, and Malta is not taken\.|It should carry: you lose about [\d,]+ men in the fight for the beach\./);
    }
  });
});

/** The odds of a landing's fight reckoned on the corps as the crossing would leave them. */
function afterOdds(g: Game, cs: Corps[], to: Region): number {
  const p = planLanding(g, cs, to);
  return assess(g, afterCrossing(cs, p.risk), to, landingOpts(g, cs, to)).odds;
}
