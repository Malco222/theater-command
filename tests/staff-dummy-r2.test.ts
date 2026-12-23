// The enemy's dummy armies (release 2; Brian, 15 December 2026 13:54Z, "do all 3": the computer opponent plans like a
// general with what December added, "like spies, dummy armies and battle groups"; piece 3 of five).
// src/campaign/staffdummy.ts, data/campaign/staffdummy.json, behind the switch g.flags.staffDummy. The gate: off, no
// staff sets out a dummy army, spends nothing and throws no die; on, and only while the player's own Dummy armies rule
// and False reports are on, a staff at war with him sets one out by his rule and price: a feint far from its own
// blow, or a shield on a weak place he threatens. His forward posts report it as a ghost on his map and in his odds
// (spyreport.ts); he finds it out by time, sooner with an agent there, at once by an air photograph or a battle. The
// 3D game's switch, ship row and Options row name the same thing.
import { afterEach, describe, expect, it } from 'vitest';
import { STAFF_DUMMY, dummyPlan, dummyWatch, enemyDummies, enemyDummiesLive, enemyDummyHelp, enemyDummyMonth, setStaffDummy, staffDummies, staffDummyOn } from '../src/campaign/staffdummy';
import { SPYOPS, buildDummy, setDummyRule } from '../src/campaign/spyops';
import { LIES, checkLies, ghostGrade, ghostShare, ghostSource, ghostTicket, ghostsOf, liesMonth, noteFought, reportView, setLiesRule, usualDivs } from '../src/campaign/spyreport';
import { atWar, createGame, declareWar } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Agent, Corps, Game, Ghost } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const D = SPYOPS.dummy;

const keep = structuredClone(LIES);
afterEach(() => { Object.assign(LIES.plant, structuredClone(keep.plant)); });

/** A grand campaign the player leads, his first month open, at war with Germany, all three rules on. */
function opened(me: string, on = true, seed = 3): Game {
  const g = startOpen(createGame(seed, me));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  if (!atWar(g, me, 'GER')) declareWar(g, 'GER', me);
  setDummyRule(g, true);
  setLiesRule(g, true);
  if (on) setStaffDummy(g, true);
  // No agent of his is abroad for a plant to be fed to, and Germany's treasury has the price.
  g.intel.agents = g.intel.agents.filter((a) => a.nat !== me);
  g.nations.GER.pp = 40;
  // The opening month's battles in Poland are over: every sector is quiet until a test says otherwise.
  g.reports = [];
  return g;
}
const clone = (g: Game): Game => loadGame(saveGame(g))!;
const byName = (g: Game, name: string): number => {
  const r = g.regions.find((x) => x.name === name);
  expect(r, name).toBeDefined();
  return r!.id;
};
const field = (g: Game, nat: string, reg: number): Corps[] => g.regions[reg].units.filter((c) => !c.dead && c.nat === nat && c.kind !== 'fort');
/** The German staff names a main effort against this province of the player's, this month, for a season. */
function effort(g: Game, target: number, months = 3): void {
  g.flags['st:eff:GER'] = target + 1;
  g.flags['st:eff0:GER'] = target + 1;
  g.flags['st:effAt:GER'] = g.turn;
  g.flags['st:effTo:GER'] = g.turn + months;
  g.flags['st:effE:GER'] = Object.keys(g.nations).indexOf(g.regions[target].ctrl) + 1;
}
/** How many provinces lie between two. */
function steps(g: Game, from: number, to: number): number {
  const d = new Map<number, number>([[from, 0]]);
  let ring = [from];
  while (ring.length && !d.has(to)) {
    const next: number[] = [];
    for (const i of ring) for (const j of g.regions[i].nb) if (!d.has(j)) { d.set(j, d.get(i)! + 1); next.push(j); }
    ring = next;
  }
  return d.get(to) ?? -1;
}
/** What the staffs did about dummy armies while `run` ran. */
function heard<T>(run: () => T): { out: T; told: { what: string; nat: string; reg: number }[] } {
  const told: { what: string; nat: string; reg: number }[] = [];
  dummyWatch.tell = (e) => told.push(e);
  try { return { out: run(), told }; } finally { dummyWatch.tell = null; }
}
const agent = (g: Game, me: string, reg: number, name = 'Thimble'): Agent => {
  const a: Agent = { id: g.intel.next++, nat: me, name, xp: 0, reg, ready: g.turn - 1, mission: 'watch', born: g.turn - 5 };
  g.intel.agents.push(a);
  return a;
};
/** A dummy army of Germany's that has stood on his map since last month. */
function standing(g: Game, reg: number, id = 1): Ghost {
  const x: Ghost = { id, nat: 'GER', reg, corps: D.corps, divs: D.corps * usualDivs(g, 'GER'), kind: 'inf', by: 0, turn: g.turn - 1, eyes: true, dummy: g.turn + 1 };
  (g.intel.ghosts ??= []).push(x);
  g.intel.ghostNext = Math.max(g.intel.ghostNext ?? 1, id + 1);
  return x;
}

describe('the switch', () => {
  it('is kept with the campaign, and only the grand campaign has it', () => {
    const g = opened('FRA', false);
    expect(staffDummyOn(g)).toBe(false);
    expect(g.flags.staffDummy).toBeUndefined();
    expect(setStaffDummy(g, true)).toBe(true);
    expect(staffDummyOn(clone(g))).toBe(true);
    expect(setStaffDummy(g, false)).toBe(true);
    expect(g.flags.staffDummy).toBeUndefined();
    const small = createGame(3, 'FRA');
    expect(setStaffDummy(small, true)).toBe(false);
    expect(staffDummyOn(small)).toBe(false);
  });

  it('off, a staff sets out nothing, spends nothing and the report says nothing of it', () => {
    const g = opened('FRA', false);
    const before = saveGame(g);
    const { out, told } = heard(() => staffDummies(g, 'GER'));
    expect(out).toBeNull();
    expect(told).toEqual([]);
    expect(dummyPlan(g, 'GER')).toBeNull();
    enemyDummyMonth(g, 'FRA');
    expect(saveGame(g)).toBe(before);
    expect(enemyDummyHelp(g)).toBe('');
  });

  it('works only while his own Dummy armies rule and False reports are on too', () => {
    const g = opened('FRA');
    expect(enemyDummiesLive(g)).toBe(true);
    expect(dummyPlan(g, 'GER')).not.toBeNull();
    setDummyRule(g, false);
    expect(enemyDummiesLive(g)).toBe(false);
    expect(dummyPlan(g, 'GER')).toBeNull();
    setDummyRule(g, true);
    setLiesRule(g, false);
    expect(dummyPlan(g, 'GER')).toBeNull();
    expect(staffDummies(g, 'GER')).toBeNull();
    expect(g.nations.GER.pp).toBe(40);
  });
});

describe('the shield', () => {
  it('goes on the weak place he threatens most, by his own rule and at his own price', () => {
    const g = opened('FRA');
    const saar = byName(g, 'Saar'), baden = byName(g, 'Baden');
    // Saar: four German divisions against eight French in the field next door. Baden: four against four.
    expect(dummyPlan(g, 'GER')).toEqual({ reg: saar, why: 'shield', kind: 'inf' });
    const { out: x, told } = heard(() => staffDummies(g, 'GER'));
    expect(told).toEqual([{ what: 'shield', nat: 'GER', reg: saar }]);
    expect(g.nations.GER.pp).toBe(40 - D.cost);
    // The staff set it out in his own month here, so his forward posts report it from his next month, for the rule's months.
    expect(x).toEqual({ id: 1, nat: 'GER', reg: saar, corps: D.corps, divs: D.corps * usualDivs(g, 'GER'), kind: 'inf', by: 0, turn: g.turn + 1, eyes: true, dummy: g.turn + D.months });
    expect(clone(g).intel.ghosts).toEqual(g.intel.ghosts);
    expect(enemyDummies(g, 'GER')).toEqual([x]);
    // It is a ghost like any other: on his map, and counted against him in the attack card's odds.
    expect(ghostsOf(g)).toEqual([x]);
    const share = ghostShare(g, saar, field(g, 'GER', saar))!;
    expect(share.divs).toBe(x!.divs);
    expect(share.share).toBeCloseTo(4 / (4 + x!.divs), 5);
    expect(ghostTicket(g, share).value).toMatch(/^Your forward posts report 3 corps, about \d+ divisions more here: \w+, not checked$/);
    expect(ghostSource(g, x!)).toEqual({ from: 'Your forward posts', how: 'seen across the line, heard on the radio' });
    // One army, one report: nothing more where one stands, and nothing where he does not outnumber it.
    expect(dummyPlan(g, 'GER')).toBeNull();
    // Baden weakened: the second goes there, and then his own rule's most are out.
    for (const c of field(g, 'GER', baden)) c.str = 0.5;
    expect(dummyPlan(g, 'GER')).toEqual({ reg: baden, why: 'shield', kind: 'inf' });
    expect(staffDummies(g, 'GER')!.reg).toBe(baden);
    expect(enemyDummies(g, 'GER').length).toBe(D.most);
    for (const r of g.regions) if (r.ctrl === 'GER') for (const c of field(g, 'GER', r.id)) c.str = 0.2;
    expect(dummyPlan(g, 'GER')).toBeNull();
  });

  it('the month he sees it first is this one where his month is still to come', () => {
    const g = opened('FRA');
    g.phase = g.order.indexOf('GER');
    expect(g.order.indexOf('FRA')).toBeGreaterThan(g.phase);
    const x = staffDummies(g, 'GER')!;
    expect(x.turn).toBe(g.turn);
    expect(x.dummy).toBe(g.turn + D.months - 1);
  });

  it('needs the price over what the treasury keeps, a war with him, real troops there and enough of his next door', () => {
    const poor = opened('FRA');
    poor.nations.GER.pp = D.cost + STAFF_DUMMY.keep - 0.5;
    expect(dummyPlan(poor, 'GER')).toBeNull();
    poor.nations.GER.pp = D.cost + STAFF_DUMMY.keep;
    expect(dummyPlan(poor, 'GER')).not.toBeNull();

    const g = opened('FRA');
    const saar = byName(g, 'Saar');
    // Never for his own country, or a country at peace with him.
    expect(dummyPlan(g, 'FRA')).toBeNull();
    expect(dummyPlan(g, 'SOV')).toBeNull();
    // His divisions next door thinned to under the rule's least: no threat worth the rubber.
    const thin = clone(g);
    for (const j of thin.regions[saar].nb) for (const c of field(thin, 'FRA', j)) c.divs = 1;
    expect(dummyPlan(thin, 'GER')).toBeNull();
    // No real army for it to stand with: a dummy army with nobody near it fools no one.
    const empty = clone(g);
    for (const c of field(empty, 'GER', saar)) c.dead = true;
    expect(dummyPlan(empty, 'GER')?.reg).not.toBe(saar);
    // Not in a war nobody plays.
    const none = startOpen(createGame(3, null));
    setStaffDummy(none, true); setDummyRule(none, true); setLiesRule(none, true);
    for (const n of ['GER', 'SOV', 'FRA', 'UK']) expect(dummyPlan(none, n)).toBeNull();
  });

  it('only on a quiet sector: not beside a place the staff has attacked this month or last', () => {
    const g = opened('FRA');
    const saar = byName(g, 'Saar'), lorraine = byName(g, 'Lorraine');
    expect(dummyPlan(g, 'GER')?.reg).toBe(saar);
    // An attack out of the Saar would show him what really stands there.
    g.reports.push({ turn: g.turn - 1, attNat: 'GER', region: lorraine } as never);
    expect(dummyPlan(g, 'GER')).toBeNull();
    g.reports[g.reports.length - 1].turn = g.turn - 2;
    expect(dummyPlan(g, 'GER')?.reg).toBe(saar);
    // His own attacks there do not make it the staff's active sector.
    g.reports.push({ turn: g.turn, attNat: 'FRA', region: saar } as never);
    expect(dummyPlan(g, 'GER')?.reg).toBe(saar);
  });

  it('the staff believes his dummy army, and answers rubber with rubber', () => {
    const g = opened('FRA');
    const baden = byName(g, 'Baden'), alsace = byName(g, 'Alsace');
    // Baden faces four French divisions with four of its own: no shield. Saar's is taken out of the reckoning.
    (g.intel.ghosts ??= []).push({ id: 9, nat: 'GER', reg: byName(g, 'Saar'), corps: 1, divs: 3, kind: 'inf', by: 0, turn: g.turn, eyes: true, dummy: g.turn + 2 });
    expect(dummyPlan(g, 'GER')).toBeNull();
    g.nations.FRA.pp = 50;
    expect(buildDummy(g, 'FRA', alsace)).not.toBeNull();
    expect(dummyPlan(g, 'GER')).toEqual({ reg: baden, why: 'shield', kind: 'inf' });
  });
});

describe('the feint', () => {
  it('stands far from where its own blow is to fall, as armour, and never beside the blow', () => {
    const g = opened('SOV');
    const lwow = byName(g, 'Lwow'), masuria = byName(g, 'Masuria'), lublin = byName(g, 'Lublin');
    // Without a blow of its own, Germany shields Lublin, where ten Soviet divisions face under four.
    expect(dummyPlan(g, 'GER')).toEqual({ reg: lublin, why: 'shield', kind: 'inf' });
    effort(g, lwow);
    expect(steps(g, lwow, masuria)).toBeGreaterThanOrEqual(STAFF_DUMMY.away);
    expect(g.regions[lwow].nb).toContain(lublin);
    expect(dummyPlan(g, 'GER')).toEqual({ reg: masuria, why: 'feint', kind: 'arm' });
    const { out: x, told } = heard(() => staffDummies(g, 'GER'));
    expect(told).toEqual([{ what: 'feint', nat: 'GER', reg: masuria }]);
    expect(x!.kind).toBe('arm');
    // With its feint standing, nothing goes beside the target of the blow: that is where the real army gathers.
    expect(dummyPlan(g, 'GER')).toBeNull();
  });

  it('is not set where the front is too short to mislead, and the shield stays away from the blow too', () => {
    const g = opened('SOV');
    const brest = byName(g, 'Brest'), masuria = byName(g, 'Masuria'), lublin = byName(g, 'Lublin');
    effort(g, brest);
    expect(steps(g, brest, masuria)).toBeLessThan(STAFF_DUMMY.away);
    expect(g.regions[brest].nb).toContain(lublin);
    expect(dummyPlan(g, 'GER')).toBeNull();
    // A blow at Bialystok: Masuria is its door, Lublin too near for a feint but weak, so Lublin is shielded.
    const h = opened('SOV');
    effort(h, byName(h, 'Bialystok'));
    expect(dummyPlan(h, 'GER')).toEqual({ reg: lublin, why: 'shield', kind: 'inf' });
  });
});

describe('how he finds one out', () => {
  it('not in its first month; then by his forward posts at his own rule\'s odds, and far sooner with an agent of his near', () => {
    const run = (near: boolean): { out: number; g: Game } => {
      const g = opened('FRA');
      const saar = byName(g, 'Saar');
      if (near) agent(g, 'FRA', byName(g, 'Lorraine'));
      for (let k = 1; k <= 200; k++) standing(g, saar, k);
      enemyDummyMonth(g, 'FRA');
      return { out: g.intel.ghosts!.filter((x) => x.out).length, g };
    };
    const alone = run(false), watched = run(true);
    // 200 throws at 12% and at 50%.
    expect(alone.out).toBeGreaterThan(200 * D.blown - 15);
    expect(alone.out).toBeLessThan(200 * D.blown + 15);
    expect(watched.out).toBeGreaterThan(200 * D.watcher - 25);
    expect(watched.out).toBeLessThan(200 * D.watcher + 25);
    const a = alone.g.intel.ghosts!.find((x) => x.out)!;
    expect(a.out!.how).toBe('posts');
    expect(a.out!.text).toMatch(/^Your forward posts have seen through the German dummy army (in|at) /);
    expect(alone.g.headlines.some((h) => h.text === a.out!.text)).toBe(true);
    // (A title of its own, so that the month's card carries the line.)
    expect(alone.g.headlines.find((h) => h.text === a.out!.text)!.head).toMatch(/^The German dummy army (in|at) .+ is seen through$/);
    const w = watched.g.intel.ghosts!.find((x) => x.out)!;
    expect(w.out!.how).toBe('agent');
    expect(w.out!.text).toMatch(/^Agent Thimble, watching that ground, has seen through the German dummy army/);
    const me = watched.g.intel.agents.find((x) => x.name === 'Thimble')!;
    expect(watched.g.intel.records![me.id].saw).toBe(watched.out);
    // One set out for a month of his still to come is not looked at yet.
    const g = opened('FRA');
    for (let k = 1; k <= 200; k++) standing(g, byName(g, 'Saar'), k).turn = g.turn;
    enemyDummyMonth(g, 'FRA');
    expect(g.intel.ghosts!.some((x) => x.out)).toBe(false);
  });

  it('an air photograph or a battle there finds it out at once, in a dummy army\'s words', () => {
    const g = opened('FRA');
    const saar = byName(g, 'Saar');
    const x = standing(g, saar);
    checkLies(g, new Set([saar]));
    expect(x.out!.how).toBe('air');
    expect(x.out!.text).toMatch(/^An air photograph (in|at) .*found 1 corps, 4 divisions and no more: the further 3 corps, about \d+ divisions your forward posts reported were rubber tanks and empty tents, a German dummy army\.$/);
    expect(ghostsOf(g)).toEqual([]);
    const h = opened('FRA');
    const y = standing(h, saar);
    noteFought(h, field(h, 'GER', saar));
    expect(y.out!.how).toBe('battle');
    // ("met 1 corps, not the 3 reported" read as if the report had been too small: the dummy army is the FURTHER corps.)
    expect(y.out!.text).toMatch(/^The battle (in|at) .*met 1 corps, 4 divisions and no more: the further 3 corps, about \d+ divisions your forward posts reported there were a German dummy army\.$/);
  });

  it('it is no plant: an agent standing there does not vouch for it, and no agent is blamed for it', () => {
    const g = opened('FRA');
    const saar = byName(g, 'Saar');
    LIES.plant.chance = 0;
    const a = agent(g, 'FRA', saar);
    const x = standing(g, saar);
    x.turn = g.turn;
    liesMonth(g, 'FRA');
    expect(x.agree).toBeUndefined();
    expect(x.out).toBeUndefined();
    checkLies(g, new Set([saar]));
    expect(g.intel.fooled?.[a.id]).toBeUndefined();
    expect(g.intel.records?.[a.id]?.wrong ?? 0).toBe(0);
  });

  it('it stands its months, goes with the real army, and leaves his map with the switch off', () => {
    const g = opened('FRA');
    const saar = byName(g, 'Saar');
    const x = staffDummies(g, 'GER')!;
    expect(x.reg).toBe(saar);
    const late = clone(g);
    late.turn = x.dummy!;
    expect(ghostsOf(late).length).toBe(1);
    late.turn = x.dummy! + 1;
    expect(ghostsOf(late)).toEqual([]);
    liesMonth(late, 'FRA');
    expect(late.intel.ghosts).toBeUndefined();
    const gone = clone(g);
    for (const c of field(gone, 'GER', saar)) c.dead = true;
    expect(ghostsOf(gone)).toEqual([]);
    const off = clone(g);
    setStaffDummy(off, false);
    expect(ghostsOf(off)).toEqual([]);
    expect(ghostShare(off, saar, field(off, 'GER', saar))).toBeNull();
    setStaffDummy(off, true);
    expect(ghostsOf(off).length).toBe(1);
  });

  it('the same trick is not played twice in one place: the province rests after its dummy army', () => {
    const g = opened('FRA');
    const saar = byName(g, 'Saar');
    const x = staffDummies(g, 'GER')!;
    expect(x.reg).toBe(saar);
    expect(g.flags[`sd:r:${saar}`]).toBe(x.turn);
    // Its time up, the place is as weak as it was, but the staff leaves it alone for the rule's rest.
    g.turn = x.dummy! + 1;
    liesMonth(g, 'FRA');
    enemyDummyMonth(g, 'FRA');
    expect(ghostsOf(g)).toEqual([]);
    expect(dummyPlan(g, 'GER')).toBeNull();
    g.turn = x.dummy! + STAFF_DUMMY.rest;
    expect(dummyPlan(g, 'GER')).toBeNull();
    g.turn = x.dummy! + STAFF_DUMMY.rest + 1;
    expect(dummyPlan(g, 'GER')?.reg).toBe(saar);
    enemyDummyMonth(g, 'FRA');
    expect(g.flags[`sd:r:${saar}`]).toBeUndefined();
    // Switched off, nothing of it stays with the campaign.
    const h = opened('FRA');
    staffDummies(h, 'GER');
    setStaffDummy(h, false);
    expect(Object.keys(h.flags).filter((k) => k.startsWith('sd:') || k === 'staffDummy')).toEqual([]);
  });

  it('after one is found out the staff tries another place, not that one', () => {
    const g = opened('FRA');
    const saar = byName(g, 'Saar');
    const x = standing(g, saar);
    checkLies(g, new Set([saar]));
    expect(x.out).toBeDefined();
    expect(dummyPlan(g, 'GER')).toBeNull();
    // Two months on, the found-out report is off the books and the place is as weak as it was.
    g.turn += 2;
    liesMonth(g, 'FRA');
    expect(dummyPlan(g, 'GER')?.reg).toBe(saar);
  });
});

describe('the report and the map', () => {
  it('the intelligence report gives it a line from his forward posts, graded as a sighting, and stamps it FALSE once found out', () => {
    const g = opened('FRA');
    const saar = byName(g, 'Saar');
    const x = standing(g, saar);
    const v = reportView(g, new Set())!;
    const line = v.lines.find((l) => l.reg === saar && l.nat === 'GER')!;
    expect(line.source).toBe('Your forward posts · seen across the line, heard on the radio');
    expect(line.what).toBe(`4 corps, ${4 + x.divs} divisions`);
    expect(line.checked).toBe('NOT YET');
    expect(line.open).toBe(true);
    expect(line.grade).toBe(ghostGrade(g, x));
    expect(v.seen).toBe(1);
    checkLies(g, new Set([saar]));
    const f = reportView(g, new Set([saar]))!.lines.find((l) => l.checked === 'FALSE')!;
    expect(f.source).toBe('Your forward posts · seen across the line, heard on the radio');
    expect(f.why).toMatch(/a German dummy army\.$/);
    expect(enemyDummyHelp(g)).toMatch(/^An enemy staff sets out dummy armies as you can/);
  });

  it('the 3D map tags its corps as reported by his forward posts, and the report page explains the rule', () => {
    TC().start({ view: 'grand', human: 'FRA', seed: 3 });
    TC().r2Ship(['dummyrule', 'liesrule', 'enemydummyrule']);
    const g = loadGame(TC().save().text)!;
    if (!atWar(g, 'FRA', 'GER')) declareWar(g, 'GER', 'FRA');
    const saar = byName(g, 'Saar');
    const x = standing(g, saar);
    x.turn = g.turn;
    TC().load(saveGame(g));
    const v = TC().view();
    const tagged = (v.corps as { id: number; reg: number; reported?: string; reportedFrom?: string; reportedHow?: string }[]).filter((c) => c.id < 0 && c.reg === saar);
    expect(tagged.length).toBe(D.corps);
    expect(tagged[0].reportedFrom).toBe('Your forward posts');
    expect(tagged[0].reportedHow).toBe('seen across the line, heard on the radio');
    expect(tagged[0].reported).toMatch(/^Your forward posts · (sure|likely|possible|doubtful)$/);
    const page = TC().page('spyreport') as { sections: { heading: string; text: string }[] } | null;
    expect(page!.sections.some((s) => s.heading === "THE ENEMY'S DUMMY ARMIES" && /rubber tanks/.test(s.text))).toBe(true);
  });
});

describe('the 3D game: the ship list and Options', () => {
  it('ships on once; Options turns it off, and the ship list leaves it off', () => {
    TC().start({ view: 'grand', human: 'UK', seed: 3 });
    const v = TC().r2Ship(['enemydummyrule']);
    expect(v.staffDummies).toBe(true);
    const off = TC().act('enemydummyrule:off');
    expect(off.ok).toBe(true);
    expect(off.note).toMatch(/only you set out dummy armies/);
    expect(off.view.staffDummies).toBe(false);
    expect(TC().r2Ship(['enemydummyrule'])).toBeNull();
    const on = TC().act('enemydummyrule:on');
    expect(on.ok).toBe(true);
    expect(on.note).toMatch(/^The enemy's dummy armies are on/);
    expect(on.view.staffDummies).toBe(true);
  });

  it('the Options row, the view field and the ship list name the same switch', () => {
    const src = (p: string): string => (readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string);
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp'), vh = src('Campaign/CampaignView.h');
    expect(ship).toMatch(/\{ TEXT\("staffdummies"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("enemydummyrule"\), true,/);
    expect(pc).toContain('Add(TEXT("enemydummyrule"), TEXT("The enemy\'s dummy armies")');
    expect(pc).toContain('Now.bStaffDummies ? TEXT("ON") : TEXT("OFF"), Now.bStaffDummies');
    expect(pc).toContain('else if (Id == TEXT("enemydummyrule"))');
    expect(cs).toContain('TryGetBoolField(TEXT("staffDummies"), Out.bStaffDummies)');
    expect(vh).toContain('bool bStaffDummies = false;');
  });
});
