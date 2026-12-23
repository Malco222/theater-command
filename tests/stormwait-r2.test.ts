// Under the storm (release 2, stormwait.ts; Brian, 23 December 2026 03:45Z, "keep going" to the idea "an army waits to
// attack until a storm grounds the enemy's planes"): the order, what hiding is worth, how it is lost, the month it goes
// in, and the computer's staffs by the same rules. Behind its own switch.
import { describe, expect, it } from 'vitest';
import { assess, createGame, hostileUnits, moveCorps, resolveBattle } from '../src/campaign/game';
import { armyRound, wantsOrder } from '../src/campaign/round';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import {
  STORM, endWait, monthsHid, outOfTheStorm, readyAfter, seenChance, setStormWait, settleWaits, stormWaitOn, stormWithin, stormWords, stormsHere, waitForStorm, waitOf, waitWords, waitsMonth, waitsOf, whyNotWait,
} from '../src/campaign/stormwait';
import { aiWaits, patience } from '../src/campaign/stormstaff';
import { beginHuman, endHuman, humanUp, outlookUnderStorm, attackOutlook, runTurnAI, stepAI } from '../src/campaign/turn';
import type { Corps, Game, Region } from '../src/campaign/types';
import { setWeather, skyAt } from '../src/campaign/weather';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

/** The French army beside a German province in the winter of 1939, as the French player has it. */
function front(seed = 5): { g: Game; army: Corps[]; from: Region; to: Region } {
  const g = startOpen(createGame(seed, 'FRA'));
  setWeather(g, true); setStormWait(g, true);
  for (let k = 0; k < 400 && !(g.turn >= 3 && humanUp(g)); k++) { if (humanUp(g)) endHuman(g); else { stepAI(g); if (humanUp(g)) beginHuman(g); } }
  for (const from of g.regions) for (const j of from.nb) {
    const to = g.regions[j], army = from.units.filter((c) => c.nat === 'FRA' && c.kind !== 'fort' && !c.town);
    if (to.ctrl === 'GER' && hostileUnits(g, to, 'FRA').length && army.length) return { g, army, from, to };
  }
  throw new Error('no front');
}
/** Turns the calendar on to a month with this sky over a province. */
function until(g: Game, reg: number, sky: string, more = 1): void {
  for (let t = g.turn + more; t < g.turn + 90; t++) { const was = g.turn; g.turn = t; if (skyAt(g, reg) === sky) return; g.turn = was; }
  throw new Error(`no ${sky} sky`);
}

describe('the switch', () => {
  it('off, no army waits and a war of computers is the war without it, to the byte', () => {
    const run = (touch: boolean): string => {
      const g = startOpen(createGame(7, null)); setWeather(g, true);
      if (touch) { setStormWait(g, true); g.waits = [{ nat: 'GER', from: 1, to: 2, since: 1, told: 1, corps: [1] }]; setStormWait(g, false); }
      while (g.turn < 6) runTurnAI(g);
      return saveGame(g);
    };
    expect(run(true)).toBe(run(false));
  });
  it('needs the weather, and is kept in a saved war', () => {
    const { g, army, to } = front();
    if (skyAt(g, to.id) === 'closed') until(g, to.id, 'clear');
    expect(waitForStorm(g, 'FRA', army, to.id)).toBeNull();
    const h = loadGame(saveGame(g))!;
    expect(h.waits).toEqual(g.waits);
    setWeather(h, false);
    expect(stormWaitOn(h)).toBe(false);
    expect(waitsOf(h, 'FRA')).toEqual([]);
    setStormWait(h, false);
    expect(saveGame(h)).not.toContain('"waits"');
  });
});

describe('the order', () => {
  it('is for one army and an enemy province next door that enemy troops hold', () => {
    const { g, army, from, to } = front();
    if (skyAt(g, to.id) === 'closed') until(g, to.id, 'clear');
    expect(whyNotWait(g, 'FRA', army, to.id)).toBeNull();
    expect(whyNotWait(g, 'FRA', [], to.id)).toMatch(/Pick the army/);
    const far = g.regions.find((r) => r.ctrl === 'GER' && !from.nb.includes(r.id))!;
    expect(whyNotWait(g, 'FRA', army, far.id)).toMatch(/not next to your army/);
    const own = from.nb.find((j) => g.regions[j].ctrl === 'FRA')!;
    expect(whyNotWait(g, 'FRA', army, own)).toMatch(/not at war/);
    until(g, to.id, 'closed');
    expect(whyNotWait(g, 'FRA', army, to.id)).toMatch(/The storm is over .* now: attack this month/);
  });
  it('leaves the army out of the armies without orders, until it is taken back or the army marches', () => {
    const { g, army, from, to } = front();
    if (skyAt(g, to.id) === 'closed') until(g, to.id, 'clear');
    const c = army[0];
    expect(wantsOrder(g, c)).toBe(true);
    waitForStorm(g, 'FRA', army, to.id);
    expect(army.some((x) => wantsOrder(g, x))).toBe(false);
    expect(armyRound(g).some((a) => a.reg === from.id)).toBe(false);
    expect(waitWords(g, waitOf(g, c)!)).toMatch(/^Waits for a storm over/);
    expect(endWait(g, 'FRA', from.id)).toBeNull();
    expect(g.waits).toBeUndefined();
    waitForStorm(g, 'FRA', army, to.id);
    const back = from.nb.map((j) => g.regions[j]).find((r) => r.ctrl === 'FRA' && moveCorps(g, c, r));
    expect(back).toBeDefined();
    settleWaits(g, 'FRA');
    expect(waitOf(g, c)).toBeUndefined();
  });
  it('counts three armies of a country at most', () => {
    const { g, army, from, to } = front();
    if (skyAt(g, to.id) === 'closed') until(g, to.id, 'clear');
    g.waits = g.regions.filter((r) => r.id !== from.id).slice(0, STORM.most).map((r) => ({ nat: 'FRA', from: r.id, to: to.id, since: g.turn, told: g.turn, corps: [1] }));
    expect(whyNotWait(g, 'FRA', army, to.id)).toMatch(/can hide no more/);
  });
});

describe('under the storm', () => {
  it('counts only for the army that hid, more the longer it hid, and only under a closed sky', () => {
    const { g, army, to } = front();
    if (skyAt(g, to.id) === 'closed') until(g, to.id, 'clear');
    waitForStorm(g, 'FRA', army, to.id);
    const w = g.waits![0];
    until(g, to.id, 'clear');
    expect(outOfTheStorm(g, army, to)).toBe(0);
    until(g, to.id, 'closed');
    w.since = g.turn - 1;
    const one = outOfTheStorm(g, army, to), plain = assess(g, army, to, {}).odds;
    w.since = g.turn - 3;
    expect(one).toBeCloseTo(readyAfter(1));
    expect(outOfTheStorm(g, army, to)).toBe(1);
    const a = assess(g, army, to);
    expect(a.odds).toBeGreaterThan(plain);
    expect(a.lines.find((l) => l.label === 'Under the storm')!.effect).toMatch(/Attack up 10%/);
    const kept = g.waits; delete g.waits;
    const bare = assess(g, army, to);
    expect(a.odds / bare.odds).toBeCloseTo(1 + STORM.attack, 5);
    expect(a.prepared).toBeLessThanOrEqual(bare.prepared * (1 - STORM.surprise) + 1e-9);
    g.waits = kept;
  });
  it('the card can hold the storm against today without anything changing', () => {
    const { g, army, to } = front();
    if (skyAt(g, to.id) === 'closed') until(g, to.id, 'clear');
    const before = saveGame(g), now = attackOutlook(g, army, to)!, then = outlookUnderStorm(g, army, to, 3)!;
    expect(then.guess).toBeGreaterThanOrEqual(now.guess);
    expect(then.lines.some((l) => l.label === 'Under the storm')).toBe(true);
    expect(saveGame(g)).toBe(before);
    expect(stormWords(g, 'FRA', to.id)).toMatch(/storm/);
  });
  it('the surprise is gone when the enemy notices or attacks, and the hiding starts again', () => {
    const { g, army, from, to } = front();
    if (skyAt(g, to.id) === 'closed') until(g, to.id, 'clear');
    waitForStorm(g, 'FRA', army, to.id);
    const w = g.waits![0], keep = { ...STORM.seen };
    w.since = w.told = g.turn - 2;
    expect(seenChance(g, w)).toBeCloseTo(STORM.seen[skyAt(g, from.id)]);
    try {
      Object.assign(STORM.seen, { clear: 0, cloud: 0, closed: 0 }); waitsMonth(g);
      expect(w.since).toBe(g.turn - 2);
      Object.assign(STORM.seen, { clear: 1, cloud: 1, closed: 1 }); waitsMonth(g);
    } finally { Object.assign(STORM.seen, keep); }
    expect(w.since).toBe(g.turn + 1);
    expect(g.headlines.at(-1)!.text).toMatch(/The enemy has noticed your army hiding/);
    w.since = g.turn - 2;
    const foes = hostileUnits(g, to, 'FRA').filter((c) => c.kind !== 'fort');
    if (foes.length) { resolveBattle(g, foes, from); if (g.waits) expect(monthsHid(g, w)).toBe(0); }
  });
});

describe('the month of the storm', () => {
  const ready = () => {
    const f = front(), { g, army, to } = f;
    if (skyAt(g, to.id) === 'closed') until(g, to.id, 'clear');
    waitForStorm(g, 'FRA', army, to.id);
    until(g, to.id, 'closed');
    g.waits![0].since = g.turn - 3;
    for (const c of army) { c.ap = c.apMax; c.fought = false; c.org = 1; c.str = 1; }
    return f;
  };
  it('the army goes in by itself as he ends the month, and the order is done', () => {
    const { g, army, from, to } = ready();
    // (One French corps against the West Wall has no chance, storm or not: here the wall is down and its men are few.)
    to.fort = null;
    for (const c of hostileUnits(g, to, 'FRA')) c.str = c.org = 0.05;
    expect(stormsHere(g, 'FRA')).toHaveLength(1);
    const n = g.reports.length;
    endHuman(g);
    const r = g.reports.slice(n).find((x) => x.region === to.id)!;
    expect(r.attNat).toBe('FRA');
    expect(r.lines.some((l) => l.label === 'Under the storm')).toBe(true);
    expect(g.headlines.some((h) => new RegExp('Under the storm, your army at').test(h.text))).toBe(true);
    expect(waitsOf(g, 'FRA').some((w) => w.from === from.id)).toBe(false);
    expect(army.some((c) => c.fought)).toBe(true);
  });
  it('the staff holds it back where the attack is hopeless, and it waits on', () => {
    const { g, army, to } = ready();
    for (const c of army) c.str = 0.15;
    const n = g.reports.length;
    endHuman(g);
    expect(g.reports.slice(n).some((x) => x.region === to.id && x.attNat === 'FRA')).toBe(false);
    expect(g.headlines.some((h) => /Your staff holds the army at/.test(h.text))).toBe(true);
    expect(waitsOf(g, 'FRA')).toHaveLength(1);
  });
});

describe('the computer', () => {
  it('uses it by the same rules, differently from war to war', () => {
    const p = [1, 2, 3, 4, 5].map((s) => patience(createGame(s, null), 'SOV'));
    expect(new Set(p.map((x) => x.toFixed(3))).size).toBeGreaterThan(3);
    for (const x of p) { expect(x).toBeGreaterThanOrEqual(STORM.ai.least); expect(x).toBeLessThanOrEqual(STORM.ai.most); }
  });
  it('never gives the player\'s country such an order, and hides only where an attack can follow', () => {
    const g = startOpen(createGame(1, null)); setWeather(g, true); setStormWait(g, true);
    let told = 0;
    while (g.turn < 27) {
      const had = new Set((g.waits ?? []).map((w) => `${w.nat}${w.from}`));
      stepAI(g);
      for (const w of g.waits ?? []) if (!had.has(`${w.nat}${w.from}`)) {
        told++;
        expect(g.regions[w.from].nb).toContain(w.to);
        expect(w.from).not.toBe(g.nations[w.nat].capital);
        expect(stormWithin(g, w.nat, w.to)).toBeGreaterThan(0);
      }
    }
    expect(told).toBeGreaterThan(0);
    const f = front(); f.g.waits = undefined;
    aiWaits(f.g, 'FRA');
    expect(f.g.waits).toBeUndefined();
  }, 60000);
});
