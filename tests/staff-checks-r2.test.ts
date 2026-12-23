// The enemy checks your dummy armies (release 2; Brian, 15 December 2026 13:54Z, "do all 3": the computer opponent plans
// like a general with what December added, "like spies, dummy armies and battle groups"; piece 4 of five).
// src/campaign/staffchecks.ts, data/campaign/staffchecks.json, behind the switch g.flags.staffChecks. The gate: off, a
// dummy army of the player's only draws a staff's reserves, as before, and nothing here is read. On, and only while
// his own Dummy armies rule is on, a staff at war with him reckons its attacks against the army it thinks is there, and
// checks the report: a probe (a patrol where nobody real stands), any battle there or out of there, a watcher, a
// photograph. Once bitten, no enemy staff believes another in that province for half a year. The 3D game's switch,
// ship row and Options row name the same thing.
import { describe, expect, it } from 'vitest';
import { STAFF_CHECKS, checkWatch, checksBar, checksBitten, checksHelp, checksLive, checksRepost, checksWeigh, noteDeterred, realShare, rubberSeen, setStaffChecks, staffChecksOn, staffFought, staffPhotographed, staffProbes, strongEnough, wiseFor } from '../src/campaign/staffchecks';
import { SPYOPS, buildDummy, dummiesOf, opsView, phantoms, setDummyRule, whyNotDummy } from '../src/campaign/spyops';
import { usualDivs } from '../src/campaign/spyreport';
import { DEFENCE, atWar, createGame, declareWar, hostileUnits, relocate, removeCorps } from '../src/campaign/game';
import { atkPower } from '../src/campaign/ai';
import { identify } from '../src/campaign/intel';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, DummyArmy, FoeAgent, Game } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const D = SPYOPS.dummy, P = DEFENCE.probe!;

/** A grand campaign France leads (seed 3), her first month open, at war with Germany, her Dummy armies rule on. */
function opened(on = true, me = 'FRA', seed = 3): Game {
  const g = startOpen(createGame(seed, me));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  if (!atWar(g, me, 'GER')) declareWar(g, 'GER', me);
  setDummyRule(g, true);
  if (on) setStaffChecks(g, true);
  g.nations[me].pp = 40;
  return g;
}
const clone = (g: Game): Game => loadGame(saveGame(g))!;
const byName = (g: Game, name: string): number => {
  const r = g.regions.find((x) => x.name === name);
  expect(r, name).toBeDefined();
  return r!.id;
};
/** His dummy army, set out on this province by his own rule. */
function dummyAt(g: Game, reg: number, me = 'FRA'): DummyArmy {
  const d = buildDummy(g, me, reg);
  expect(d, whyNotDummy(g, me, reg) ?? '').not.toBeNull();
  return d!;
}
/** What the staffs did about his dummy armies while `run` ran. */
function heard<T>(run: () => T): { out: T; told: string[] } {
  const told: string[] = [];
  checkWatch.tell = (e) => told.push(`${e.what}:${e.nat}:${e.reg}`);
  try { return { out: run(), told }; } finally { checkWatch.tell = null; }
}
const news = (g: Game, from = 0): string[] => g.headlines.slice(from).map((h) => h.text);
const beside = (g: Game, nat: string, reg: number): Corps[] => g.corps.filter((c) => c.nat === nat && !c.dead && c.reg >= 0 && g.regions[reg].nb.includes(c.reg));
/** One whole month: the player ends his, every computer country plays, and his next month opens. */
function month(g: Game, me = 'FRA'): void {
  endHuman(g);
  for (let k = 0; !humanUp(g) && k < 400 && g.nations[me]?.alive; k++) stepAI(g);
  if (g.nations[me]?.alive) beginHuman(g);
}

describe('the switch', () => {
  it('is kept with the campaign, and only the grand campaign has it', () => {
    const g = opened(false);
    expect(staffChecksOn(g)).toBe(false);
    expect(g.flags.staffChecks).toBeUndefined();
    expect(setStaffChecks(g, true)).toBe(true);
    expect(staffChecksOn(clone(g))).toBe(true);
    g.flags['sc:eye:4'] = 2;
    g.flags['sc:wise:67'] = 2;
    expect(setStaffChecks(g, false)).toBe(true);
    expect(Object.keys(g.flags).filter((k) => k === 'staffChecks' || k.startsWith('sc:'))).toEqual([]);
    const small = createGame(3, 'FRA');
    expect(setStaffChecks(small, true)).toBe(false);
    expect(staffChecksOn(small)).toBe(false);
  });

  it('off, a staff reckons nothing against a dummy army, checks nothing, and the save is as it was', () => {
    const g = opened(false);
    const alsace = byName(g, 'Alsace');
    const d = dummyAt(g, alsace);
    const before = saveGame(g);
    expect(checksLive(g)).toBe(false);
    expect(rubberSeen(g, 'GER').size).toBe(0);
    const { told } = heard(() => {
      staffFought(g, hostileUnits(g, g.regions[alsace], 'GER'), 'GER');
      staffPhotographed(g, 'GER', alsace);
      noteDeterred(g, 'GER', alsace);
      expect(staffProbes(g, 'GER')).toBe(0);
    });
    expect(told).toEqual([`deterred:GER:${alsace}`]);
    expect(dummiesOf(g, 'FRA')).toEqual([d]);
    expect(checksBitten(g, alsace)).toBe('');
    expect(wiseFor(g, alsace)).toBe(0);
    expect(checksBar(g, alsace)).toBeNull();
    expect(checksHelp(g)).toBe('');
    const places = [{ reg: alsace, w: 4 }];
    expect(checksWeigh(g, 'FRA', 'GER', places)).toBe(places);
    expect(checksRepost(g, 'FRA', { id: 1, nat: 'GER', reg: byName(g, 'Lorraine'), kind: 'watch', strike: g.turn }, places, new Set())).toBeNull();
    expect(saveGame(g)).toBe(before);
  });

  it('works only while his own Dummy armies rule is on, and only against a player', () => {
    const g = opened();
    const alsace = byName(g, 'Alsace');
    dummyAt(g, alsace);
    expect(checksLive(g)).toBe(true);
    expect(rubberSeen(g, 'GER').has(alsace)).toBe(true);
    setDummyRule(g, false);
    expect(checksLive(g)).toBe(false);
    expect(rubberSeen(g, 'GER').size).toBe(0);
    setDummyRule(g, true);
    g.human = null;
    expect(checksLive(g)).toBe(false);
  });
});

describe('he believes it in attack', () => {
  it('a staff at war with him sees the army the dummy is taken for; he himself, and a country at peace with him, see none', () => {
    const g = opened();
    const alsace = byName(g, 'Alsace');
    dummyAt(g, alsace);
    const seen = rubberSeen(g, 'GER');
    expect([...seen.keys()]).toEqual([alsace]);
    expect(seen.get(alsace)).toBe(phantoms(g, 'GER').get(alsace));
    expect(seen.get(alsace)!).toBeGreaterThan(0);
    expect(rubberSeen(g, 'FRA').size).toBe(0);
    expect(atWar(g, 'FRA', 'ITA')).toBe(false);
    expect(rubberSeen(g, 'ITA').size).toBe(0);
  });

  it('the odds are taken against the real defenders and the dummy army together', () => {
    const g = opened();
    const alsace = byName(g, 'Alsace');
    dummyAt(g, alsace);
    const rubber = rubberSeen(g, 'GER').get(alsace)!;
    const real = hostileUnits(g, g.regions[alsace], 'GER');
    const power = real.reduce((s, u) => s + atkPower(g, u), 0);
    expect(power).toBeGreaterThan(0);
    expect(realShare(g, real, rubber)).toBeCloseTo(power / (power + rubber), 10);
    expect(realShare(g, real, rubber)).toBeLessThan(0.6);
    // No dummy army there: the odds are what they were. Nobody real with it: all of the defence is rubber.
    expect(realShare(g, real, 0)).toBe(1);
    expect(realShare(g, [], rubber)).toBe(0);
  });

  it('an empty province with a dummy army is walked into only with the odds the staff asks against that army', () => {
    const g = opened();
    const alsace = byName(g, 'Alsace');
    dummyAt(g, alsace);
    const rubber = rubberSeen(g, 'GER').get(alsace)!;
    const corps = beside(g, 'GER', alsace).filter((c) => c.kind !== 'fort');
    const power = corps.reduce((s, c) => s + atkPower(g, c), 0);
    expect(corps.length).toBeGreaterThan(0);
    expect(strongEnough(g, corps, rubber, power / rubber)).toBe(true);
    expect(strongEnough(g, corps, rubber, power / rubber + 0.01)).toBe(false);
    expect(strongEnough(g, [], rubber, 1)).toBe(false);
  });
});

describe('he checks it', () => {
  it('a battle at that province shows the staff what really stands there', () => {
    const g = opened();
    const alsace = byName(g, 'Alsace'), lorraine = byName(g, 'Lorraine');
    const d = dummyAt(g, alsace);
    const n0 = g.headlines.length;
    // The defenders of another province named to it: nothing. Named to an ally of his, or to a country at peace: nothing.
    const { told: none } = heard(() => {
      identify(g, hostileUnits(g, g.regions[lorraine], 'GER'), 'GER');
      identify(g, hostileUnits(g, g.regions[alsace], 'GER'), 'UK');
      identify(g, hostileUnits(g, g.regions[alsace], 'GER'), 'ITA');
      identify(g, hostileUnits(g, g.regions[alsace], 'GER'), 'GER', 'agent');
    });
    expect(none).toEqual([]);
    expect(dummiesOf(g, 'FRA')).toEqual([d]);
    const { told } = heard(() => identify(g, hostileUnits(g, g.regions[alsace], 'GER'), 'GER'));
    expect(told).toEqual([`battle:GER:${alsace}`]);
    expect(dummiesOf(g, 'FRA')).toEqual([]);
    const text = 'The enemy has seen through the dummy army in Alsace: the fighting there showed the German staff what really stands in that province. The rubber tanks are packed away. No staff of his will believe another there for 6 months.';
    expect(news(g, n0)).toEqual([text]);
    expect(g.intel.notes[g.intel.notes.length - 1]).toMatchObject({ what: 'dummy', reg: alsace, text, good: false });
  });

  it('so does an attack of his own out of that province', () => {
    const g = opened();
    const alsace = byName(g, 'Alsace');
    dummyAt(g, alsace);
    const mine = g.regions[alsace].units.find((c) => c.nat === 'FRA' && c.kind === 'inf')!;
    // (A battle names the corps that came at a country to that country: game.ts, while they still stand where they started.)
    const { told } = heard(() => identify(g, [mine], 'GER'));
    expect(told).toEqual([`battle:GER:${alsace}`]);
    expect(dummiesOf(g, 'FRA')).toEqual([]);
  });

  it('a photograph from the air finds it out', () => {
    const g = opened();
    const alsace = byName(g, 'Alsace');
    dummyAt(g, alsace);
    const n0 = g.headlines.length;
    const { told } = heard(() => {
      staffPhotographed(g, 'GER', byName(g, 'Lorraine'));
      staffPhotographed(g, 'ITA', alsace);
      staffPhotographed(g, 'FRA', alsace);
    });
    expect(told).toEqual([]);
    expect(heard(() => staffPhotographed(g, 'GER', alsace)).told).toEqual([`air:GER:${alsace}`]);
    expect(dummiesOf(g, 'FRA')).toEqual([]);
    expect(news(g, n0)).toEqual(['The enemy has seen through the dummy army in Alsace: German aircraft photographed it, and tanks that cast no shadow fool no camera. The rubber tanks are packed away. No staff of his will believe another there for 6 months.']);
    // (A title of its own, so that the month's card carries the line: monthcard.ts makes a NEWS item of it.)
    expect(g.headlines[n0].head).toBe('Your dummy army in Alsace is seen through');
  });

  it('where it stopped an attack, one corps probes that line by the probe rule and finds it out', () => {
    const g = opened();
    const alsace = byName(g, 'Alsace');
    dummyAt(g, alsace);
    // Nothing stopped: nothing probed.
    expect(staffProbes(g, 'GER')).toBe(0);
    const before = new Map(beside(g, 'GER', alsace).map((c) => [c.id, { ap: c.ap, str: c.str }]));
    const n0 = g.headlines.length;
    const { out, told } = heard(() => {
      noteDeterred(g, 'GER', alsace);
      noteDeterred(g, 'GER', alsace);
      return staffProbes(g, 'GER');
    });
    expect(out).toBe(1);
    expect(told).toEqual([`deterred:GER:${alsace}`, `probe:GER:${alsace}`]);
    expect(dummiesOf(g, 'FRA')).toEqual([]);
    // One German corps beside it paid the probe's price; the others did nothing.
    const paid = beside(g, 'GER', alsace).filter((c) => c.ap !== before.get(c.id)!.ap);
    expect(paid.length).toBe(1);
    expect(paid[0].ap).toBe(before.get(paid[0].id)!.ap - P.ap);
    expect(paid[0].str).toBeLessThan(before.get(paid[0].id)!.str);
    expect(paid[0].fought).toBe(true);
    expect(g.flags[`probed:${alsace}`]).toBe(g.turn);
    const said = news(g, n0);
    expect(said).toContain('The enemy has seen through the dummy army in Alsace: German troops probed your line there in strength and met only your real corps. The rubber tanks are packed away. No staff of his will believe another there for 6 months.');
    expect(said.some((t) => /^German troops probe your line at Alsace in strength\./.test(t))).toBe(true);
    // The month's list is spent: nothing more without a new attack stopped.
    expect(staffProbes(g, 'GER')).toBe(0);
  });

  it('a staff probes one dummy army a month and no more; the other is believed another month', () => {
    const g = opened();
    const alsace = byName(g, 'Alsace'), lorraine = byName(g, 'Lorraine');
    const one = dummyAt(g, lorraine), two = dummyAt(g, alsace);
    expect(STAFF_CHECKS.probes).toBe(1);
    const { out, told } = heard(() => {
      noteDeterred(g, 'GER', alsace);
      noteDeterred(g, 'GER', lorraine);
      return staffProbes(g, 'GER');
    });
    expect(out).toBe(1);
    expect(told).toEqual([`deterred:GER:${alsace}`, `deterred:GER:${lorraine}`, `probe:GER:${lorraine}`]);
    expect(dummiesOf(g, 'FRA')).toEqual([two]);
    expect(one.reg).toBe(lorraine);
    expect(rubberSeen(g, 'GER').has(alsace)).toBe(true);
  });

  it('where nobody real stands there a patrol goes forward instead, at the probe\'s cost in moves', () => {
    const g = opened();
    const alsace = byName(g, 'Alsace'), back = byName(g, 'Vosges');
    dummyAt(g, alsace);
    for (const u of [...g.regions[alsace].units]) { if (u.kind === 'fort') removeCorps(g, u); else relocate(g, u, g.regions[back]); }
    expect(hostileUnits(g, g.regions[alsace], 'GER')).toEqual([]);
    expect(realShare(g, [], rubberSeen(g, 'GER').get(alsace)!)).toBe(0);
    const before = new Map(beside(g, 'GER', alsace).map((c) => [c.id, { ap: c.ap, str: c.str }]));
    const n0 = g.headlines.length;
    const { out, told } = heard(() => {
      noteDeterred(g, 'GER', alsace);
      return staffProbes(g, 'GER');
    });
    expect(out).toBe(1);
    expect(told).toEqual([`deterred:GER:${alsace}`, `patrol:GER:${alsace}`]);
    expect(dummiesOf(g, 'FRA')).toEqual([]);
    const paid = beside(g, 'GER', alsace).filter((c) => c.ap !== before.get(c.id)!.ap);
    expect(paid.length).toBe(1);
    expect(paid[0].ap).toBe(before.get(paid[0].id)!.ap - P.ap);
    expect(paid[0].str).toBe(before.get(paid[0].id)!.str);
    expect(g.regions[alsace].ctrl).toBe('FRA');
    expect(news(g, n0)).toEqual(['The enemy has seen through the dummy army in Alsace: a German patrol in strength found nobody behind the rubber tanks. The rubber tanks are packed away. No staff of his will believe another there for 6 months.']);
  });

  it('a staff with no corps that can go leaves it standing', () => {
    const g = opened();
    const alsace = byName(g, 'Alsace');
    const d = dummyAt(g, alsace);
    for (const c of beside(g, 'GER', alsace)) c.ap = 0;
    const { out, told } = heard(() => {
      noteDeterred(g, 'GER', alsace);
      return staffProbes(g, 'GER');
    });
    expect(out).toBe(0);
    expect(told).toEqual([`deterred:GER:${alsace}`]);
    expect(dummiesOf(g, 'FRA')).toEqual([d]);
  });
});

describe('his watchers go to look', () => {
  it('a dummy army draws the service\'s new watcher as the army it is taken for would', () => {
    const g = opened();
    const alsace = byName(g, 'Alsace'), lorraine = byName(g, 'Lorraine');
    const places = [{ reg: lorraine, w: 4 }, { reg: alsace, w: 8 }];
    expect(checksWeigh(g, 'FRA', 'GER', places)).toBe(places);
    dummyAt(g, alsace);
    const bonus = STAFF_CHECKS.eyes * D.corps * usualDivs(g, 'FRA');
    expect(bonus).toBeGreaterThan(0);
    expect(checksWeigh(g, 'FRA', 'GER', places)).toEqual([{ reg: lorraine, w: 4 }, { reg: alsace, w: 8 + bonus }]);
    // A service at peace with him is drawn nowhere; and only his own front is weighed so.
    expect(checksWeigh(g, 'FRA', 'ITA', places)).toBe(places);
    expect(checksWeigh(g, 'UK', 'GER', places)).toBe(places);
  });

  it('one watcher already on his front moves there, once for each dummy army, and not where one already watches', () => {
    const g = opened();
    const alsace = byName(g, 'Alsace'), lorraine = byName(g, 'Lorraine'), verdun = byName(g, 'Verdun');
    const d = dummyAt(g, alsace);
    const f: FoeAgent = { id: 1, nat: 'GER', reg: verdun, kind: 'watch', strike: g.turn };
    const places = [{ reg: lorraine, w: 4 }, { reg: alsace, w: 4 }];
    // A watcher there or beside it already: nobody moves. A province that is no place for a watcher: nobody moves.
    expect(checksRepost(g, 'FRA', f, places, new Set([lorraine]))).toBeNull();
    expect(checksRepost(g, 'FRA', f, [{ reg: lorraine, w: 4 }], new Set())).toBeNull();
    expect(checksRepost(g, 'FRA', { ...f, nat: 'ITA' }, places, new Set())).toBeNull();
    expect(g.flags[`sc:eye:${d.id}`]).toBeUndefined();
    const { out, told } = heard(() => checksRepost(g, 'FRA', f, places, new Set([verdun])));
    expect(out).toBe(alsace);
    expect(told).toEqual([`eyes:GER:${alsace}`]);
    expect(g.flags[`sc:eye:${d.id}`]).toBe(g.turn);
    expect(checksRepost(g, 'FRA', { ...f, id: 2 }, places, new Set())).toBeNull();
    // The dummy army gone, its mark goes too.
    g.intel.dummies = [];
    expect(checksRepost(g, 'FRA', f, places, new Set())).toBeNull();
    expect(g.flags[`sc:eye:${d.id}`]).toBeUndefined();
  });
});

describe('once bitten', () => {
  it('no dummy army can be set out where the enemy saw through one, for six months', () => {
    const g = opened();
    const alsace = byName(g, 'Alsace'), lorraine = byName(g, 'Lorraine');
    dummyAt(g, alsace);
    staffPhotographed(g, 'GER', alsace);
    expect(STAFF_CHECKS.wise).toBe(6);
    expect(g.flags[`sc:wise:${alsace}`]).toBe(g.turn);
    expect(wiseFor(g, alsace)).toBe(6);
    expect(whyNotDummy(g, 'FRA', alsace)).toBe('The enemy found out a dummy army in Alsace too lately: no staff of his will believe another there for 6 more months.');
    expect(buildDummy(g, 'FRA', alsace)).toBeNull();
    expect(opsView(g, 'FRA', alsace).dummy!.why).toMatch(/too lately/);
    // The province beside it is another matter.
    expect(whyNotDummy(g, 'FRA', lorraine)).toBeNull();
    g.turn += 5;
    expect(wiseFor(g, alsace)).toBe(1);
    expect(checksBar(g, alsace)).toBe('The enemy found out a dummy army in Alsace too lately: no staff of his will believe another there for another month.');
    g.turn += 1;
    expect(wiseFor(g, alsace)).toBe(0);
    expect(whyNotDummy(g, 'FRA', alsace)).toBeNull();
    // The next one found out sweeps the mark whose time is up.
    dummyAt(g, lorraine);
    staffPhotographed(g, 'GER', lorraine);
    expect(g.flags[`sc:wise:${alsace}`]).toBeUndefined();
    expect(g.flags[`sc:wise:${lorraine}`]).toBe(g.turn);
  });

  it('the rule\'s own monthly chance counts too, and the page says so', () => {
    const g = opened();
    const alsace = byName(g, 'Alsace');
    expect(checksBitten(g, alsace)).toBe(' No staff of his will believe another there for 6 months.');
    expect(wiseFor(g, alsace)).toBe(6);
    expect(opsView(g, 'FRA', alsace).dummy!.text).toMatch(/A staff that wants that ground checks first: a probe or a patrol, a watcher sent there, a photograph from the air, or a battle there finds the dummy army out, and then none is believed in that province for 6 months\.$/);
    setStaffChecks(g, false);
    expect(opsView(g, 'FRA', alsace).dummy!.text).toMatch(/At most 2 at a time\.$/);
    expect(whyNotDummy(g, 'FRA', alsace)).toBeNull();
  });
});

describe('in a played war', () => {
  // France, seed 3: in her sixth month Germany's opening blow in the west goes in, Alsace among its targets.
  const sixth = (() => {
    let kept: string | null = null;
    return (): Game => {
      if (!kept) {
        const g = startOpen(createGame(3, 'FRA'));
        setDummyRule(g, true);
        for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
        beginHuman(g);
        while (g.turn < 6) month(g);
        g.nations.FRA.pp = Math.max(g.nations.FRA.pp, 20);
        kept = saveGame(g);
      }
      return loadGame(kept)!;
    };
  })();
  const struck = (g: Game, from: number): number[] => g.reports.slice(from).filter((r) => r.attNat === 'GER').map((r) => r.region);

  it('off, Germany attacks Alsace through his dummy army as if it were not there', () => {
    const g = sixth();
    const alsace = byName(g, 'Alsace');
    expect(g.turn).toBe(6);
    dummyAt(g, alsace);
    const r0 = g.reports.length;
    const { told } = heard(() => month(g));
    expect(told).toEqual([]);
    expect(struck(g, r0)).toContain(alsace);
  }, 120000);

  it('on, the attack on Alsace is not made that month: he probes, finds it out, and the province is his to try next month', () => {
    const g = sixth();
    const alsace = byName(g, 'Alsace');
    dummyAt(g, alsace);
    setStaffChecks(g, true);
    const r0 = g.reports.length, n0 = g.headlines.length;
    const { told } = heard(() => month(g));
    expect(told).toEqual([`deterred:GER:${alsace}`, `probe:GER:${alsace}`]);
    expect(struck(g, r0)).not.toContain(alsace);
    expect(struck(g, r0).length).toBeGreaterThan(0);
    expect(g.regions[alsace].ctrl).toBe('FRA');
    expect(dummiesOf(g, 'FRA')).toEqual([]);
    expect(news(g, n0)).toContain('The enemy has seen through the dummy army in Alsace: German troops probed your line there in strength and met only your real corps. The rubber tanks are packed away. No staff of his will believe another there for 6 months.');
    // He cannot set another there next month and hold the German staff off again.
    expect(whyNotDummy(g, 'FRA', alsace)).toMatch(/too lately: no staff of his will believe another there for 6 more months\.$/);
    const r1 = g.reports.length;
    month(g);
    expect(struck(g, r1)).toContain(alsace);
  }, 120000);
});

describe('the 3D game: the ship list and Options', () => {
  it('ships on once; Options turns it off, and the ship list leaves it off', () => {
    TC().start({ view: 'grand', human: 'UK', seed: 3 });
    const v = TC().r2Ship(['dummyrule', 'dummycheckrule']);
    expect(v.staffChecks).toBe(true);
    const off = TC().act('dummycheckrule:off');
    expect(off.ok).toBe(true);
    expect(off.note).toMatch(/^The enemy checks your dummy armies is off: a dummy army draws his reserves/);
    expect(off.view.staffChecks).toBe(false);
    expect(TC().r2Ship(['dummycheckrule'])).toBeNull();
    const on = TC().act('dummycheckrule:on');
    expect(on.ok).toBe(true);
    expect(on.note).toMatch(/^The enemy checks your dummy armies: while a staff believes one/);
    expect(on.note).toMatch(/none is believed there for six months\.$/);
    expect(on.view.staffChecks).toBe(true);
  });

  it('says so when his Dummy armies rule is off', () => {
    TC().start({ view: 'grand', human: 'UK', seed: 3 });
    const on = TC().act('dummycheckrule:on');
    expect(on.ok).toBe(true);
    expect(on.note).toMatch(/ It works only while Dummy armies is switched on too\.$/);
  });

  it('the Options row, the view field and the ship list name the same switch', () => {
    const src = (p: string): string => (readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string);
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp'), vh = src('Campaign/CampaignView.h');
    expect(ship).toMatch(/\{ TEXT\("staffchecks"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("dummycheckrule"\), true,/);
    expect(ship).not.toContain('PROOF_AND_COUNTS');
    expect(pc).toContain('Add(TEXT("dummycheckrule"), TEXT("The enemy checks your dummy armies")');
    expect(pc).toContain('Now.bStaffChecks ? TEXT("ON") : TEXT("OFF"), Now.bStaffChecks');
    expect(pc).toContain('else if (Id == TEXT("dummycheckrule"))');
    expect(cs).toContain('TryGetBoolField(TEXT("staffChecks"), Out.bStaffChecks)');
    expect(vh).toContain('bool bStaffChecks = false;');
  });
});
