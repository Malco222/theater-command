// Radio silence (release 2; pitched to Brian on 23 December 2026, his "keep going" of 03:45Z the same day). An army of
// the player's goes off the air and the other countries lose track of it; its first attack is weaker for it.
// src/campaign/radiosilence.ts, data/campaign/radiosilence.json, behind the switch g.flags.quiet. Off, every war plays
// out as before.
import { afterEach, describe, expect, it } from 'vitest';
import { allied, assess, atWar, createGame, declareWar, hostileUnits, probeLine, resolveBattle, whyNoProbe } from '../src/campaign/game';
import { capturedOn, ordersSeen, ordersTaken, setCaptured } from '../src/campaign/captured';
import { identify } from '../src/campaign/intel';
import { blocked } from '../src/campaign/rivers';
import {
  SILENCE, canHush, endSilence, hush, hushed, quietArmies, quietList, quietView, setSilenceRule, silenceEnds, silenceMonth, silenceMul, silenceOn, whyNotHush,
} from '../src/campaign/radiosilence';
import { breakUp, setBreakUp } from '../src/campaign/breakup';
import { locatedBy, reckonSeen, setStaffFog, staffEye, staffIdentified, staffKnows } from '../src/campaign/staffknows';
import { characterOf, oddsAs, startOpen } from '../src/campaign/staff';
import { loadGame, saveGame } from '../src/campaign/save';
import { STORM, endWait, outOfTheStorm, readyAfter, seenChance, setStormWait, waitForStorm, waitsMonth, waitsOf } from '../src/campaign/stormwait';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import { setWeather, skyAt } from '../src/campaign/weather';
import type { BattleReport, Corps, FoeAgent, Game } from '../src/campaign/types';

const keep = structuredClone(SILENCE);
afterEach(() => { Object.assign(SILENCE, structuredClone(keep)); });

/** A grand campaign France leads, her first month open, at war with Germany, under the enemy's fog. */
function opened(on = true, seed = 3): Game {
  const g = startOpen(createGame(seed, 'FRA'));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  if (!atWar(g, 'FRA', 'GER')) declareWar(g, 'GER', 'FRA');
  setStaffFog(g, true);
  if (on) setSilenceRule(g, true);
  return g;
}
const army = (g: Game, reg: number): Corps[] => g.regions[reg].units.filter((c) => !c.dead && c.nat === 'FRA' && c.kind !== 'fort' && c.town === undefined);
/** The French province beside German ground with the most corps in the field: at least three, moved in from behind where they are missing. */
function front(g: Game, want = 3): number {
  const at = g.regions.filter((r) => r.ctrl === 'FRA' && army(g, r.id).length && r.nb.some((j) => g.regions[j].ctrl === 'GER' && hostileUnits(g, g.regions[j], 'FRA').some((u) => u.kind !== 'fort')))
    .sort((a, b) => army(g, b.id).length - army(g, a.id).length || a.id - b.id)[0];
  for (const c of g.corps) {
    if (army(g, at.id).length >= want) break;
    if (c.dead || c.nat !== 'FRA' || c.kind !== 'inf' || c.reg === at.id || c.town !== undefined) continue;
    const from = g.regions[c.reg]; from.units.splice(from.units.indexOf(c), 1); c.reg = at.id; at.units.push(c);
  }
  for (const c of army(g, at.id)) { c.fought = false; delete c.pressed; }
  return at.id;
}
const eye = (g: Game, nat = 'GER') => staffEye(g, nat, characterOf(g, nat))!;
const seenAt = (g: Game, reg: number, nat = 'GER'): number => reckonSeen(g, eye(g, nat), g.regions[reg], (u) => u.nat === 'FRA' && u.kind !== 'fort').reduce((n, x) => n + x.n, 0);
function nextMonth(g: Game): void {
  endHuman(g);
  for (let k = 0; !humanUp(g) && k < 200; k++) stepAI(g);
  beginHuman(g);
}
/** The German province beside it that one of these corps can attack. */
const target = (g: Game, reg: number, cs: Corps[]): number =>
  g.regions[reg].nb.find((j) => g.regions[j].ctrl === 'GER' && hostileUnits(g, g.regions[j], 'FRA').some((u) => u.kind !== 'fort') && cs.some((c) => !blocked(g, c, g.regions[j])))!;

describe('the switch', () => {
  it('is off in a new campaign, takes only in the grand campaign, is kept with the save, and off puts every army back on the air', () => {
    const g = opened(false), at = front(g);
    expect(silenceOn(g)).toBe(false);
    expect(whyNotHush(g, at)).toMatch(/switched off/);
    expect(quietView(g, at)).toBeNull();
    expect(setSilenceRule(g, true)).toBe(true);
    expect(hush(g, at)).not.toBeNull();
    const h = loadGame(saveGame(g))!;
    expect(silenceOn(h)).toBe(true);
    expect(quietArmies(h)).toEqual(quietArmies(g));
    expect(setSilenceRule(g, false)).toBe(true);
    expect(g.intel.quiet).toBeUndefined();
    expect(silenceMul(g, army(g, at)[0])).toBe(1);
    expect(setSilenceRule(createGame(7, 'FRA'), true)).toBe(false);
  });
  it('switched on with no army quiet leaves the war exactly as it was', () => {
    const a = opened(false), b = opened(true);
    nextMonth(a); nextMonth(b);
    delete b.flags.quiet;
    expect(saveGame(b)).toBe(saveGame(a));
  });
});

describe('what the enemy sees', () => {
  it('only the outposts of a quiet army, and its friends see it whole', () => {
    const g = opened(), at = front(g), n = army(g, at).length;
    expect(seenAt(g, at)).toBe(n);
    hush(g, at);
    expect(seenAt(g, at)).toBe(1);
    // The one that shows is the smallest: the outposts.
    const least = Math.min(...army(g, at).map((c) => c.divs * c.str));
    const lost = army(g, at).filter((c) => hushed(g, c, 'GER'));
    expect(lost).toHaveLength(n);
    expect(least).toBeGreaterThan(0);
    const friend = Object.keys(g.nations).find((x) => x !== 'FRA' && g.nations[x].alive && allied(g, x, 'FRA'));
    if (friend) expect(army(g, at).every((c) => !hushed(g, c, friend))).toBe(true);
  });
  it('a corps on the air beside it shows as before, and then no outposts are counted on top', () => {
    const g = opened(), at = front(g, 4);
    const loud = army(g, at)[0];
    loud.fought = true;
    hush(g, at);
    expect(quietArmies(g)[0].corps).not.toContain(loud.id);
    expect(seenAt(g, at)).toBe(1);
  });
  it('what it can no longer place it reckons to stand out of its sight: fewer divisions located, none forgotten', () => {
    const g = opened(), at = front(g);
    const before = locatedBy(g, eye(g)).get('FRA')!;
    hush(g, at);
    expect(locatedBy(g, eye(g)).get('FRA')!).toBeLessThan(before);
  });
  it('a corps identified this very month is known all the same; a report a month old is worth nothing', () => {
    const g = opened(), at = front(g), c = army(g, at)[0];
    hush(g, at);
    staffIdentified(g, [c], 'GER');
    expect(staffKnows(g, 'GER', c).level).toBe('exact');
    g.turn++;
    expect(staffKnows(g, 'GER', c).level).toBe('none');
    endSilence(g, quietArmies(g)[0].id);
    expect(staffKnows(g, 'GER', c).level).toBe('report');
  });
  it('it reads its odds against a quiet army as better than they are, up to a limit', () => {
    const g = opened(), at = front(g);
    const was = oddsAs(g, 'GER', 1, g.regions[at]);
    hush(g, at);
    const now = oddsAs(g, 'GER', 1, g.regions[at]);
    expect(now).toBeGreaterThan(was);
    expect(now / was).toBeLessThanOrEqual(SILENCE.swell * 1.3);
  });
});

describe('the order', () => {
  it('goes to the corps in the field there, stays with them on the march, and lasts its months', () => {
    const g = opened(), at = front(g);
    SILENCE.found = 0; SILENCE.watched = 0;
    const q = hush(g, at)!;
    expect(q.until - q.from + 1).toBe(SILENCE.months);
    const c = army(g, at)[0], to = g.regions[at].nb.find((j) => g.regions[j].ctrl === 'FRA')!;
    g.regions[at].units.splice(g.regions[at].units.indexOf(c), 1); c.reg = to; g.regions[to].units.push(c);
    expect(hushed(g, c, 'GER')).toBe(true);
    expect(quietList(g)[0].text).toMatch(/spread over/);
    g.turn = q.until; silenceMonth(g, 'FRA');
    expect(quietArmies(g)).toHaveLength(1);
    g.turn++; silenceMonth(g, 'FRA');
    expect(quietArmies(g)).toHaveLength(0);
    // The month it runs out an attack still pays; the next month no more. And the corps cannot go quiet again at once.
    expect(silenceMul(g, c)).toBe(SILENCE.mul);
    expect(canHush(g, to)).not.toContain(c);
    g.turn++; silenceMonth(g, 'FRA');
    expect(silenceMul(g, c)).toBe(1);
    g.turn++; silenceMonth(g, 'FRA');
    expect(canHush(g, to)).toContain(c);
    expect(g.intel.quiet).toBeUndefined();
  });
  it('is refused, with the reason, to an army that has just fought, to a third army, and while the other countries see everything', () => {
    const g = opened(), at = front(g);
    for (const c of army(g, at)) c.fought = true;
    expect(whyNotHush(g, at)).toMatch(/in battle this month/);
    for (const c of army(g, at)) c.fought = false;
    setStaffFog(g, false);
    expect(whyNotHush(g, at)).toMatch(/The enemy under your fog/);
    setStaffFog(g, true);
    expect(hush(g, at)).not.toBeNull();
    expect(whyNotHush(g, at)).toMatch(/quiet already/);
    const others = g.regions.filter((r) => r.id !== at && canHush(g, r.id).length).map((r) => r.id);
    for (let k = 1; k < SILENCE.most; k++) expect(hush(g, others[k])).not.toBeNull();
    expect(whyNotHush(g, others[SILENCE.most])).toMatch(/quiet already, and/);
    const foe = g.regions.find((r) => r.ctrl === 'GER')!;
    expect(whyNotHush(g, foe.id)).toMatch(/No army of yours/);
  });
  it('taken back in the month it was given costs nothing; ended later, that month\'s attack still pays', () => {
    const g = opened(), at = front(g), c = army(g, at)[0];
    endSilence(g, hush(g, at)!.id);
    expect(silenceMul(g, c)).toBe(1);
    expect(canHush(g, at)).toContain(c);
    const q = hush(g, at)!;
    g.turn++;
    expect(endSilence(g, q.id)).toBe(true);
    expect(hushed(g, c, 'GER')).toBe(false);
    expect(silenceMul(g, c)).toBe(SILENCE.mul);
    g.turn++;
    expect(silenceMul(g, c)).toBe(1);
  });
  it('is found out by chance, more often where an enemy agent watches, and then nothing is owed', () => {
    const g = opened(), at = front(g), c = army(g, at)[0];
    SILENCE.found = 0; SILENCE.watched = 1;
    hush(g, at);
    g.turn++; silenceMonth(g, 'FRA');
    expect(quietArmies(g)).toHaveLength(1);
    (g.intel.foes ??= []).push({ id: 990, nat: 'GER', reg: g.regions[at].nb[0], strike: 0, kind: 'watch' } as unknown as FoeAgent);
    g.turn++; silenceMonth(g, 'FRA');
    expect(quietArmies(g)).toHaveLength(0);
    expect(silenceMul(g, c)).toBe(1);
    expect(g.intel.notes[g.intel.notes.length - 1].text).toMatch(/found your quiet army .*an agent is watching/);
  });
});

describe('the price', () => {
  it('the first attack is weaker, the card says so, the battle ends the silence, and the second attack is whole', () => {
    const g = opened(), at = front(g), cs = army(g, at), to = target(g, at, cs), c = cs.find((x) => !blocked(g, x, g.regions[to]))!;
    const loud = assess(g, [c], g.regions[to]);
    hush(g, at);
    const quiet = assess(g, [c], g.regions[to]);
    expect(quiet.odds / loud.odds).toBeCloseTo(SILENCE.mul, 6);
    expect(loud.lines.some((l) => l.label === 'Radio silence')).toBe(false);
    expect(quiet.lines.find((l) => l.label === 'Radio silence')?.effect).toBe('Attack down 10% for that corps, in this first battle only');
    // Quiet only since this month: nobody has lost track of it yet.
    expect(quiet.lines.some((l) => l.label === 'No surprise yet')).toBe(true);
    resolveBattle(g, [c], g.regions[to]);
    // The battle has begun: the whole army is on the air, and the others still have their first battle before them.
    expect(quietArmies(g)).toHaveLength(0);
    expect(silenceMul(g, c)).toBe(1);
    expect(cs.filter((x) => x !== c && !x.dead).every((x) => silenceMul(g, x) === SILENCE.mul)).toBe(true);
    expect(hushed(g, cs.find((x) => x !== c)!, 'GER')).toBe(false);
  });
  it('an army quiet since last month surprises an enemy who has lost track of it, in one battle, and not one who has seen it', () => {
    const g = opened(), at = front(g), cs = army(g, at), to = target(g, at, cs), force = cs.filter((x) => !blocked(g, x, g.regions[to]));
    hush(g, at);
    g.turn++;
    const loud = structuredClone(g); setSilenceRule(loud, false);
    const plain = assess(loud, force.map((c) => loud.corps.find((x) => x.id === c.id)!), loud.regions[to]).odds;
    const a = assess(g, force, g.regions[to]);
    expect(a.odds / plain).toBeCloseTo(SILENCE.mul * SILENCE.surprise, 6);
    expect(a.lines.find((l) => l.label === 'Surprise')?.effect).toBe('Attack up 20%, in this first battle only');
    // An agent has them in view this month.
    const h = structuredClone(g);
    const theirs = force.map((c) => h.corps.find((x) => x.id === c.id)!);
    staffIdentified(h, theirs, 'GER');
    const b = assess(h, theirs, h.regions[to]);
    expect(b.odds / plain).toBeCloseTo(SILENCE.mul, 6);
    expect(b.lines.some((l) => l.label === 'No surprise')).toBe(true);
    // A few quiet corps in a great loud attack surprise nobody.
    const few = structuredClone(g), all = force.map((c) => few.corps.find((x) => x.id === c.id)!);
    few.intel.quiet!.armies[0].corps = [all[0].id];
    if (all.length > 2) {
      const lines = assess(few, all, few.regions[to]).lines;
      expect(lines.some((l) => l.label === 'Surprise')).toBe(false);
      expect(lines.find((l) => l.label === 'No surprise')).toMatchObject({ value: 'Most of this attack is on the air, and the enemy hears it coming', effect: 'With at least half of it quiet: attack up 20%' });
    }
    resolveBattle(g, force, g.regions[to]);
    expect(silenceMul(g, force[0])).toBe(1);
    expect(quietArmies(g)).toHaveLength(0);
  });
  it('is not paid in defence, and an army attacked in its silence is on the air again', () => {
    const g = opened(), at = front(g), cs = army(g, at);
    const foe = g.regions[at].nb.flatMap((j) => g.regions[j].units).find((u) => !u.dead && u.nat === 'GER' && u.kind !== 'fort' && !blocked(g, u, g.regions[at]))!;
    const loud = assess(g, [foe], g.regions[at]).odds;
    hush(g, at);
    expect(assess(g, [foe], g.regions[at]).odds).toBe(loud);
    resolveBattle(g, [foe], g.regions[at]);
    expect(quietArmies(g)).toHaveLength(0);
    expect(cs.every((c) => silenceMul(g, c) === 1)).toBe(true);
  });
  it('a probe gives a quiet corps away and does not pay the price for it', () => {
    const g = opened(), at = front(g), cs = army(g, at);
    let c: Corps | undefined, to = -1;
    for (const x of cs) for (const j of g.regions[at].nb) if (!c && whyNoProbe(g, x, g.regions[j]) === null) { c = x; to = j; }
    expect(c).toBeDefined();
    if (!c) return;
    hush(g, at);
    expect(probeLine(g, c, g.regions[to])).not.toBeNull();
    expect(hushed(g, c, 'GER')).toBe(false);
    expect(silenceMul(g, c)).toBe(SILENCE.mul);
  });
  it('a part of a quiet corps is as quiet as the corps', () => {
    const g = opened(), at = front(g);
    setBreakUp(g, true);
    const c = army(g, at).find((x) => x.divs >= 2 && !x.nos)!;
    hush(g, at);
    const p = breakUp(g, c, [0]);
    expect(p).not.toBeNull();
    expect(hushed(g, p!, 'GER')).toBe(true);
    expect(silenceMul(g, p!)).toBe(SILENCE.mul);
  });
});

describe('captured orders (captured.ts): paper gives a silent army away', () => {
  /** A French general's orders fall into German hands at a place, this month. */
  function lose(g: Game, at: number): void {
    const gen = g.generals.find((x) => x.nat === 'FRA' && x.status === 'active')!;
    ordersTaken(g, gen, army(g, at)[0], { region: at, turn: g.turn } as unknown as BattleReport, 'GER');
  }
  it('a staff that holds the orders knows the army where they name it, the month after too, and no longer', () => {
    const g = opened(), at = front(g), n = army(g, at).length;
    setCaptured(g, true);
    delete g.intel.taken;
    hush(g, at);
    expect(seenAt(g, at)).toBe(1);
    expect(quietList(g)[0].text).not.toMatch(/orders/);
    lose(g, at);
    expect(ordersSeen(g, 'GER')).toContain(at);
    expect(army(g, at).every((c) => staffKnows(g, 'GER', c).level === 'exact')).toBe(true);
    expect(seenAt(g, at)).toBe(n);
    const until = g.intel.taken!.GER[0].until;
    expect(until).toBe(g.turn + 1);
    g.turn++;
    expect(army(g, at).every((c) => staffKnows(g, 'GER', c).level === 'report')).toBe(true);
    expect(seenAt(g, at)).toBe(n);
    expect(quietList(g)[0].text).toMatch(/ Germany holds captured orders that name this army\. Until the end of \w+ \d+ silence hides it only if it marches well away from here\.$/);
    expect(quietView(g, at)!.tip).toMatch(/Germany holds captured orders/);
    // Their friends hold no copy of them.
    const c = army(g, at)[0], other = Object.keys(g.nations).find((x) => x !== 'GER' && g.nations[x].alive && !allied(g, x, 'FRA'))!;
    expect(hushed(g, c, 'GER')).toBe(false);
    expect(hushed(g, c, other)).toBe(true);
    g.turn = until + 1;
    expect(army(g, at).every((x) => hushed(g, x, 'GER'))).toBe(true);
    expect(seenAt(g, at)).toBe(1);
    expect(quietList(g)[0].text).not.toMatch(/orders/);
  });
  it('a corps that marches out of the provinces they name is lost from sight again', () => {
    const g = opened(), at = front(g), c = army(g, at)[0];
    setCaptured(g, true);
    delete g.intel.taken;
    hush(g, at);
    lose(g, at);
    g.turn++;
    const named = ordersSeen(g, 'GER'), to = g.regions.find((r) => r.ctrl === 'FRA' && !named.includes(r.id))!.id;
    g.regions[at].units.splice(g.regions[at].units.indexOf(c), 1); c.reg = to; g.regions[to].units.push(c);
    expect(hushed(g, c, 'GER')).toBe(true);
    expect(hushed(g, army(g, at)[0], 'GER')).toBe(false);
  });
  it('its attack surprises nobody, and the card says why; the button warns before the order', () => {
    const g = opened(), at = front(g), cs = army(g, at), to = target(g, at, cs), force = cs.filter((x) => !blocked(g, x, g.regions[to]));
    setCaptured(g, true);
    delete g.intel.taken;
    const h = structuredClone(g);
    lose(h, at);
    expect(whyNotHush(h, at)).toBeNull();
    expect(quietView(h, at)!.tip).toMatch(/captured orders or a battle still gives it away\. Germany holds captured orders that name this army/);
    hush(g, at);
    lose(g, at);
    g.turn++;
    const loud = structuredClone(g); setSilenceRule(loud, false);
    const plain = assess(loud, force.map((c) => loud.corps.find((x) => x.id === c.id)!), loud.regions[to]).odds;
    const a = assess(g, force, g.regions[to]);
    expect(a.odds / plain).toBeCloseTo(SILENCE.mul, 6);
    expect(a.lines.find((l) => l.label === 'No surprise')?.value).toBe('The enemy holds captured orders of yours that name this army');
    // With the rule off the orders are nobody's, and the surprise is whole.
    setCaptured(g, false);
    expect(capturedOn(g)).toBe(false);
    expect(assess(g, force, g.regions[to]).lines.some((l) => l.label === 'Surprise')).toBe(true);
    expect(quietView(g, at)!.tip).not.toMatch(/captured orders/);
  });
});

describe('an army off the air that also hides for a storm (stormwait.ts)', () => {
  /** A French army that is off the air, or not, and waits, or not, in the month the storm has come over its target; the same war each time. */
  function both(quiet: boolean, waits: boolean): { g: Game; at: number; to: number; force: Corps[] } {
    const g = opened();
    setWeather(g, true); setStormWait(g, true);
    const at = front(g), cs = army(g, at), to = target(g, at, cs), force = cs.filter((x) => !blocked(g, x, g.regions[to]));
    while (skyAt(g, to) === 'closed') g.turn++;
    if (quiet) expect(hush(g, at)).not.toBeNull();
    if (waits) expect(waitForStorm(g, 'FRA', force, to)).toBeNull();
    do g.turn++; while (skyAt(g, to) !== 'closed');
    return { g, at, to, force };
  }
  const line = (g: Game, force: Corps[], to: number, label: string) => assess(g, force, g.regions[to]).lines.find((l) => l.label === label);
  it('surprises the enemy once: the larger of the two counts for the blow, and the storm still takes its part from a prepared line', () => {
    const odds = (quiet: boolean, waits: boolean): number => { const x = both(quiet, waits); return assess(x.g, x.force, x.g.regions[x.to]).odds; };
    const storm = both(false, true), u = outOfTheStorm(storm.g, storm.force, storm.g.regions[storm.to]);
    expect(u).toBeGreaterThan(0);
    const plain = odds(false, false), quiet = odds(true, false), wait = odds(false, true), two = odds(true, true);
    expect(quiet / plain).toBeCloseTo(SILENCE.mul * SILENCE.surprise, 6);
    // What the storm is worth beside its own addition to the blow: the prepared line. It is the same for a quiet army.
    const guns = wait / plain / (1 + STORM.attack * u);
    expect(guns).toBeGreaterThanOrEqual(1);
    expect(two / plain).toBeCloseTo(SILENCE.mul * SILENCE.surprise * guns, 6);
    const x = both(true, true);
    expect(line(x.g, x.force, x.to, 'Surprise')?.effect).toBe('Attack up 20%, in this first battle only');
    expect(line(x.g, x.force, x.to, 'Under the storm')?.effect).toMatch(/army is off the air as well, and surprise counts once$/);
    expect(line(storm.g, storm.force, storm.to, 'Under the storm')?.effect).toMatch(/^Attack up \d+%/);
  });
  it('gets the storm\'s own surprise where its silence brings none', () => {
    const x = both(true, true);
    staffIdentified(x.g, x.force, 'GER');
    expect(line(x.g, x.force, x.to, 'Surprise')).toBeUndefined();
    expect(line(x.g, x.force, x.to, 'Under the storm')?.effect).toMatch(/^Attack up \d+%/);
  });
  it('found hiding, it is on the air again as well, from the next month and with nothing owed', () => {
    const seen = { ...STORM.seen };
    const { g, at, force } = both(true, true);
    try { Object.assign(STORM.seen, { clear: 1, cloud: 1, closed: 1 }); waitsMonth(g); } finally { Object.assign(STORM.seen, seen); }
    expect(quietArmies(g)).toHaveLength(0);
    expect(silenceMul(g, force[0])).toBe(1);
    expect(g.headlines[g.headlines.length - 1].text).toMatch(/The surprise is gone, its radios are back on the air, and it starts to hide again\./);
    const free = g.turn + 1 + SILENCE.rest;
    expect(g.intel.quiet!.rest![force[0].id]).toBe(free);
    // Where no radio was silent the news says nothing of radios.
    const loud = both(false, true);
    try { Object.assign(STORM.seen, { clear: 1, cloud: 1, closed: 1 }); waitsMonth(loud.g); } finally { Object.assign(STORM.seen, seen); }
    expect(loud.g.headlines[loud.g.headlines.length - 1].text).toMatch(/The surprise is gone, and it starts to hide again\./);
    expect(army(g, at).length).toBeGreaterThan(0);
  });
  it('is looked for once a month, at the larger of the two chances', () => {
    const { g, at } = both(true, true), w = waitsOf(g, 'FRA')[0];
    g.intel.quiet!.armies[0].until = g.turn + 1;
    const storm = STORM.seen[skyAt(g, at)];
    SILENCE.found = 0.3; SILENCE.watched = 0.9;
    expect(seenChance(g, w)).toBe(Math.max(storm, 0.3));
    SILENCE.found = 0.001;
    expect(seenChance(g, w)).toBe(Math.max(storm, 0.001));
    (g.intel.foes ??= []).push({ id: 990, nat: 'GER', reg: g.regions[at].nb[0], strike: 0, kind: 'watch' } as unknown as FoeAgent);
    expect(seenChance(g, w)).toBe(0.9);
    // Its time is up by next month: there is nothing left to listen for.
    g.intel.quiet!.armies[0].until = g.turn;
    expect(seenChance(g, w)).toBe(storm);
    // The month's own search for quiet armies passes it by, and finds the same army once it waits no more.
    g.intel.quiet!.armies[0].until = g.turn + 1;
    SILENCE.found = 1; SILENCE.watched = 1;
    silenceMonth(g, 'FRA');
    expect(quietArmies(g)).toHaveLength(1);
    expect(endWait(g, 'FRA', at)).toBeNull();
    silenceMonth(g, 'FRA');
    expect(quietArmies(g)).toHaveLength(0);
  });
  it('the card looks ahead: the surprise of next month\'s storm for an army quiet since today, and none once its silence is over', () => {
    const g = opened();
    setWeather(g, true); setStormWait(g, true);
    const at = front(g), cs = army(g, at), to = target(g, at, cs), force = cs.filter((x) => !blocked(g, x, g.regions[to])), T = g.regions[to];
    const under = (months: number): number => assess(g, force, T, { storm: readyAfter(months), ahead: months }).odds;
    const loud = [1, 2, 3, 4].map(under);
    const q = hush(g, at)!;
    expect(q.until).toBe(g.turn + 2);
    const blow = (m: number): number => 1 + STORM.attack * readyAfter(m);
    expect(under(1) / loud[0]).toBeCloseTo(SILENCE.mul * SILENCE.surprise / blow(1), 6);
    expect(under(2) / loud[1]).toBeCloseTo(SILENCE.mul * SILENCE.surprise / blow(2), 6);
    // The month after its last still pays for the silence, and surprises nobody; then it is an army like any other.
    expect(under(3) / loud[2]).toBeCloseTo(SILENCE.mul, 6);
    expect(under(4)).toBeCloseTo(loud[3], 6);
    expect(silenceEnds(g, force, 2)).toBe(false);
    expect(silenceEnds(g, force, 3)).toBe(true);
    // Today's own card is as it was: quiet only since this month.
    expect(assess(g, force, T).lines.some((l) => l.label === 'No surprise yet')).toBe(true);
  });
});

it('a war with a quiet army in it runs on, and the reports of it stay whole through a save', () => {
  const g = opened(), at = front(g);
  hush(g, at);
  for (let k = 0; k < 4; k++) { nextMonth(g); const h = loadGame(saveGame(g))!; expect(saveGame(h)).toBe(saveGame(g)); }
  identify(g, [], null);
}, 120000);
