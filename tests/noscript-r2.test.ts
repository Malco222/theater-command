// Anything goes has no script (release 2, src/campaign/noscript.ts, sandbox.ts and sandgoals.ts; built 24 December 2026,
// on by Brian's pick that day). At the history dial's last stop a new campaign deals every country's factories, army,
// men, money and aircraft by one formula, opens with two or three wars picked by the war's seed, and nothing afterwards
// comes by the calendar. Here: the switch, and that the other four stops never see it; the level deal; the wars; what a
// save keeps; the closed gates (corps, ships, wings, generals, events, research, traits, pacts); claims and their
// treaties; goods from neutrals; goals; and the C++ rows (NOT COMPILED).
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import far from '../data/campaign/far-world.json';
import navy from '../data/campaign/navy.json';
import setup from '../data/campaign/setup-1939.json';
import { startBargains, whyNoBargain, rowsOf } from '../src/campaign/bargains';
import { PRODUCTION, canBuildYet } from '../src/campaign/economy';
import { fieldDivisions, goalOf, judgeGoals, landOf, openGoals } from '../src/campaign/goals';
import { tiedPair } from '../src/campaign/far';
import { allied, capitulate, createGame } from '../src/campaign/game';
import { SANDBOX, claimsList, dealtClaim, dealtClaims, homeWorks, leaderOf, levelArmy, mapStrength, matches, noScript, noscriptSet, scriptDraw, treatyMonths, worksAircraft } from '../src/campaign/noscript';
import { levelWorks, noscriptSays, setNoscript } from '../src/campaign/sandbox';
import { rousedMonth, rousedOn, rousedSet, rousedView, setRoused } from '../src/campaign/roused';
import { loadGame, saveGame } from '../src/campaign/save';
import { claimKeys } from '../src/campaign/noscript';
import { moment } from '../src/campaign/claims';
import { getAlong, renewClaims } from '../src/campaign/sandclaims';
import { quarrelOf } from '../src/campaign/sandgoals';
import { armFull, idleOrder, shareWants } from '../src/campaign/sandstaff';
import { startOpen } from '../src/campaign/staff';
import { monthsFor, techById } from '../src/campaign/tech';
import { runTurnAI } from '../src/campaign/turn';
import { winterMonth } from '../src/campaign/winter';
import { peaceFooting } from '../src/campaign/world';
import type { Game, ShipClass } from '../src/campaign/types';

const TC = (globalThis as unknown as { TC: { load(text: string): unknown; save(): { text: string }; view(): { noscript: boolean }; act(a: string): { ok: boolean; note: string }; start(o: Record<string, unknown>): unknown; r2Ship(ids: string[]): unknown } }).TC;

const begin = (seed: number, stop = 5, on = true, human: string | null = null): Game => { const g = startOpen(createGame(seed, human)); if (stop !== 3) g.flags.hist = stop; if (on) setNoscript(g, true); return g; };
const wars = (g: Game): string[] => Object.values(g.nations).flatMap((n) => n.atWar.filter((e) => n.id < e).map((e) => `${n.id}-${e}`)).sort();
const living = (g: Game): string[] => Object.values(g.nations).filter((n) => n.alive && !n.dormant && g.regions.some((r) => r.owner === n.id && r.ctrl === n.id && !r.overseas)).map((n) => n.id);
const bestTown = (g: Game, nat: string): number => Math.max(...g.regions.filter((r) => r.owner === nat && r.ctrl === nat && !r.overseas).map((r) => r.fac));

let level: Game;
beforeAll(() => { level = begin(3); }, 600000);

describe('the switch', () => {
  it('reads only at Anything goes: at every other stop a campaign begun with it on is the same war but for the flag', () => {
    for (const stop of [1, 2, 3, 4]) {
      const a = begin(7, stop, false), b = begin(7, stop, true);
      expect(noscriptSet(b)).toBe(true);
      expect(noScript(b), `stop ${stop}`).toBe(false);
      delete b.flags.noscript;
      expect(saveGame(b)).toBe(saveGame(a));
    }
    expect(noScript(level)).toBe(true);
  }, 600000);

  it('says in plain words what it does, and the bridge turns it on and off', () => {
    TC.load(saveGame(begin(7, 3, false)));
    const before = TC.save().text;
    expect(TC.view().noscript).toBe(false);
    expect(TC.act('noscriptrule:on')).toMatchObject({ ok: true, note: SANDBOX.says.other });
    expect(TC.view().noscript).toBe(true);
    expect(TC.act('noscriptrule:off')).toMatchObject({ ok: true, note: SANDBOX.says.off });
    expect(TC.save().text).toBe(before);
    expect(noscriptSays(level)).toBe(SANDBOX.says.on);
    for (const s of Object.values(SANDBOX.says)) expect(s).not.toMatch(/noscript|\bflag|undefined|\u2014|\u2013/);
  }, 600000);

  it('switched on later than the first month it puts the calendar away and deals nothing', () => {
    const g = begin(7, 5, false);
    const armies = g.corps.length, fought = wars(g);
    g.turn = 4;
    setNoscript(g, true);
    expect(noScript(g)).toBe(true);
    expect(g.corps.length).toBe(armies);
    expect(wars(g)).toEqual(fought);
  }, 600000);
});

describe('the player in a later seat (campaign-bridge.ts start and r2Ship)', () => {
  // (Found by sitting in Sweden's seat, 24 December 2026: the countries that move before the player had played their
  // September by history's book before the ship list switched the rule on, so the deal was laid over a month of history's
  // war, and October's news told of a siege of Warsaw raised in a war Poland was never in.)
  const seat = { human: 'SWE', view: 'grand', seed: 21, world: true, history: 5 }, first21 = seat;
  const taken = (g: Game): string[] => g.regions.filter((r) => r.owner && r.ctrl !== r.owner).map((r) => r.name);
  const sieges = (g: Game): string[] => Object.keys(g.flags).filter((k) => /^siege:/.test(k));

  it('is dealt before anybody has moved: the ship list begins an untouched campaign again', () => {
    TC.start(seat);
    const first = loadGame(TC.save().text)!;
    // (as `start` answers, Germany and the Soviet Union have been in Poland for a month)
    expect(first.phase).toBeGreaterThan(0);
    expect(taken(first)).toContain('Lodz');
    expect(TC.r2Ship(['noscriptrule'])).not.toBeNull();
    const g = loadGame(TC.save().text)!;
    expect(noScript(g)).toBe(true);
    expect(g.human).toBe('SWE');
    expect(g.flags['ns:dealt']).toBe(1);
    expect(g.flags['r2:noscriptrule']).toBe(1);
    expect(taken(g).filter((n) => ['Lodz', 'Poznan', 'Krakow', 'Lwow', 'Brest'].includes(n))).toEqual([]);
    expect(allied(g, 'GER', 'POL') || !g.nations.GER.atWar.includes('POL')).toBe(true);
    // (the wars are the seed's own, the same that a watched campaign of this seed opens with)
    const watched = begin(21);
    for (const w of wars(watched)) expect(wars(g)).toContain(w);
    // (no siege of history's September: one laid in this first month belongs to a war the seed dealt, whose attacker moves before him)
    for (const k of sieges(g)) { const r = g.regions[Number(k.split(':')[1])]; expect(wars(watched).some((w) => w.split('-').includes(r.owner)), r.name).toBe(true); }
    // (nobody carries a loss from a September that never was: every corps of Germany's and Poland's is whole, unless the
    // seed itself dealt that country a war, which its attacker opens before the player's turn comes)
    for (const c of g.corps.filter((x) => !x.dead && (x.nat === 'GER' || x.nat === 'POL') && !watched.nations[x.nat].atWar.length)) expect(c.str, c.name).toBeCloseTo(c.full ?? 1, 5);
    expect(g.nations.POL.atWar.slice().sort()).toEqual(watched.nations.POL.atWar.slice().sort());
    // (the player's goals are this campaign's own, and asked for a second time the list changes nothing)
    expect(goalOf(g, 'SWE', 'short')?.title).toBe(SANDBOX.goals.short.title);
    expect(g.byName[goalOf(g, 'SWE', 'short')!.own![0]].owner).not.toBe('SWE');
    const text = TC.save().text;
    expect(TC.r2Ship(['noscriptrule'])).toBeNull();
    expect(TC.save().text).toBe(text);
  }, 600000);

  it('leaves a campaign the player has given an order in as it stands, and one read in again is never dealt', () => {
    TC.start(seat);
    // (an order that changes the war: the names on the flags, switched the other way from how the campaign opened)
    const was = TC.save().text;
    expect(TC.act(/"nicknames":1/.test(was) ? 'nicknames:off' : 'nicknames:on').ok).toBe(true);
    expect(TC.save().text).not.toBe(was);
    TC.r2Ship(['noscriptrule']);
    let g = loadGame(TC.save().text)!;
    expect(noscriptSet(g)).toBe(true);
    expect(g.flags['ns:dealt']).toBeUndefined();
    expect(taken(g)).toContain('Lodz');
    // (a saved war of September 1939, read in by a build whose list has gained the rule: its calendar goes, its armies stay)
    const old = begin(21, 5, false, 'GER');
    const corps = old.corps.length;
    TC.load(saveGame(old));
    TC.r2Ship(['noscriptrule']);
    g = loadGame(TC.save().text)!;
    expect(noscriptSet(g)).toBe(true);
    expect(g.flags['ns:dealt']).toBeUndefined();
    expect(g.corps.length).toBe(corps);
  }, 600000);

  it('in the first seat too: nothing of the first day in history\'s book has been flown or shelled', () => {
    // (Found in Germany's seat, 24 December 2026: its month opens inside `start`, so its air force had flown history's
    // opening strikes on Poland and France, and its fleet had shelled the Westerplatte, at peace with both.)
    // (as the 3D begins it: at the depth the campaign's door offers, where his staff runs the air force from the first day)
    const door = (TC as unknown as { starts(): { level: string; depth: string } }).starts();
    // (in a campaign whose seed deals Germany no war: where it deals one, its staff flies in that war from the first day)
    const seat = { ...first21, seed: [21, 22, 23, 24, 25, 26].find((s) => begin(s).nations.GER.atWar.length === 0)! };
    TC.start({ ...seat, human: 'GER', level: door.level, depth: door.depth });
    const first = loadGame(TC.save().text)!;
    expect(first.phase).toBe(0);
    expect(first.airReports.length).toBeGreaterThan(0);
    expect(TC.r2Ship(['noscriptrule'])).not.toBeNull();
    const g = loadGame(TC.save().text)!;
    expect(noScript(g)).toBe(true);
    expect(g.phase).toBe(0);
    expect(g.nations.GER.atWar).toEqual([]);
    expect(g.airReports).toEqual([]);
    expect(g.shoreReports ?? []).toEqual([]);
    expect(g.raids ?? {}).toEqual({});
    expect(Object.keys(g.flags).filter((k) => /^shell:|^rs:/.test(k))).toEqual([]);
    for (const p of Object.values(g.airPool ?? {})) expect(p.lostFtr + p.lostBmr).toBe(0);
    // (and the world is the one a watched campaign of the seed is dealt through the same door: every army, air group, ship,
    // province and treasury, for nobody has moved in either)
    TC.start({ ...seat, human: null, level: door.level, depth: door.depth });
    TC.r2Ship(['noscriptrule']);
    const w = loadGame(TC.save().text)!;
    expect(w.flags['ns:dealt']).toBe(1);
    const land = (x: Game): string[] => x.corps.filter((c) => !c.dead).map((c) => [c.nat, c.name, c.reg, c.kind, c.divs, c.str.toFixed(4)].join(' '));
    const air = (x: Game): string[] => x.airFleets.map((f) => [f.nat, f.name, f.base, f.ftr, f.bmr].join(' '));
    const sea = (x: Game): string[] => x.fleets.map((f) => [f.nat, f.name, f.port, JSON.stringify(f.ships)].join(' '));
    const ground = (x: Game): string[] => x.regions.map((r) => [r.owner, r.ctrl, r.fac ?? 0].join(' '));
    const money = (x: Game): string[] => Object.values(x.nations).map((n) => [n.id, Math.round(n.pp), [...n.atWar].sort().join('+')].join(' '));
    expect(land(g)).toEqual(land(w));
    expect(sea(g)).toEqual(sea(w));
    expect(ground(g)).toEqual(ground(w));
    // (his own month has opened, so his own treasury and air groups have had its income and replacements: the others' are the same)
    const others = (l: string[]): string[] => l.filter((x) => !x.startsWith('GER '));
    expect(others(air(g))).toEqual(others(air(w)));
    expect(others(money(g))).toEqual(others(money(w)));
    expect(air(g).length).toBe(air(w).length);
  }, 600000);

  it('places his army first when the first day deals him a war with a country that moves before him', () => {
    // (Who is dealt a war with a country that moves before it is the seed's to say, so it is read off a watched campaign:
    // `late` is the later mover of the first such pair, `calm` a country with no war there, and no eve of one.)
    const view = (): { eve: boolean; evePlan: boolean } => TC.view() as unknown as { eve: boolean; evePlan: boolean };
    const w = begin(21), at = (n: string): number => w.order.indexOf(n);
    const [early, late] = Object.keys(w.nations).sort().flatMap((x) => w.nations[x].atWar.filter((e) => at(e) < at(x)).map((e) => [e, x]))[0];
    const calm = ['POL', ...living(w)].find((n) => w.nations[n].atWar.length === 0 && at(n) > 0)!;
    TC.start({ ...seat, human: late });
    TC.r2Ship(['noscriptrule']);
    let g = loadGame(TC.save().text)!;
    expect(g.nations[late].atWar).toContain(early);
    expect(g.flags.eve).toBe(1);
    expect(g.phase).toBe(g.order.indexOf(late));
    expect(view()).toMatchObject({ eve: true, evePlan: false });
    expect(taken(g)).toEqual([]);
    expect(g.reports.length).toBe(0);
    // (he ends the eve: the attacker and the others before him move, and his September opens)
    (TC as unknown as { endMonth(): unknown }).endMonth();
    g = loadGame(TC.save().text)!;
    expect(g.turn).toBe(1);
    expect(g.flags.eve).toBe(0);
    expect(g.phase).toBe(g.order.indexOf(late));
    expect(view().eve).toBe(false);
    TC.start({ ...seat, human: calm });
    TC.r2Ship(['noscriptrule']);
    g = loadGame(TC.save().text)!;
    expect(g.nations[calm].atWar).toEqual([]);
    expect(g.flags.eve).toBeUndefined();
    expect(view()).toMatchObject({ eve: false, evePlan: false });
  }, 600000);

  it('deals nothing on a first day somebody has moved in', () => {
    const g = begin(21, 5, false);
    g.phase = 3;
    setNoscript(g, true);
    expect(noScript(g)).toBe(true);
    expect(g.flags['ns:dealt']).toBeUndefined();
  }, 600000);
});

describe('the level deal', () => {
  it('gives every living country a town that can build tanks, an army, men, money and aircraft', () => {
    for (const nat of living(level)) {
      expect(homeWorks(level, nat), nat).toBeGreaterThanOrEqual(SANDBOX.factories.floor);
      expect(bestTown(level, nat), nat).toBeGreaterThanOrEqual(2);
      expect(fieldDivisions(level, nat), nat).toBeGreaterThanOrEqual(5);
      expect(level.flags[`mp:${nat}`], nat).toBeGreaterThan(SANDBOX.men.base);
      expect(level.nations[nat].pp, nat).toBeGreaterThanOrEqual(Math.round(SANDBOX.money.least * SANDBOX.money.spread[0]));
      expect(canBuildYet(level, nat), nat).toBe(true);
      expect(level.airFleets.filter((f) => f.nat === nat).reduce((s, f) => s + f.ftr + f.bmr, 0), nat).toBeGreaterThan(0);
    }
  });

  it('opens each treasury by the seed, so that not every country can raise its first corps in the same month', () => {
    const M = SANDBOX.money, purse = (g: Game): number[] => living(g).map((nat) => g.nations[nat].pp);
    const a = purse(level), b = purse(begin(4));
    for (const pp of [...a, ...b]) { expect(pp).toBeGreaterThanOrEqual(Math.round(M.least * M.spread[0])); expect(pp).toBeLessThanOrEqual(Math.round(M.most * M.spread[1])); }
    // (many different purses in one campaign, the same ones when the seed is the same, others under another seed)
    expect(new Set(a).size).toBeGreaterThan(15);
    expect(Math.max(...a) - Math.min(...a)).toBeGreaterThanOrEqual(0.5 * M.least * (M.spread[1] - M.spread[0]));
    expect(purse(begin(3))).toEqual(a);
    expect(b).not.toEqual(a);
  }, 600000);

  it('gives every country with a harbour small ships of its own, and cuts the great navies toward what their works could keep', () => {
    const old = begin(3, 5, false), ships = (g: Game, nat: string, c: ShipClass): number => g.fleets.filter((f) => f.nat === nat).reduce((n, f) => n + f.ships[c], 0);
    let coasts = 0;
    for (const nat of living(level)) {
      const coast = level.regions.some((r) => r.owner === nat && !r.overseas && r.port && r.seas.length > 0);
      if (coast) { coasts++; expect(ships(level, nat, 'dd'), nat).toBeGreaterThanOrEqual(Math.round(SANDBOX.fleet.dd * homeWorks(level, nat))); }
      for (const c of ['bb', 'cv', 'ca', 'dd', 'ss'] as const) {
        const was = ships(old, nat, c), now = ships(level, nat, c), could = SANDBOX.navy.own[c] * homeWorks(level, nat);
        if (was <= could) expect(now, `${nat} ${c}`).toBeGreaterThanOrEqual(was);
        else { expect(now, `${nat} ${c}`).toBeLessThanOrEqual(was); expect(now, `${nat} ${c}`).toBeGreaterThanOrEqual(Math.floor(could)); }
      }
    }
    // (Britain's destroyers were four times Germany's; its navy is still the largest, or near it.)
    expect(ships(old, 'UK', 'dd')).toBeGreaterThan(4 * ships(old, 'GER', 'dd'));
    expect(ships(level, 'UK', 'dd')).toBeLessThan(2.5 * ships(level, 'GER', 'dd'));
    for (const nat of ['UK', 'USA', 'JAP']) { expect(ships(level, nat, 'bb'), nat).toBeGreaterThan(1); expect(ships(level, nat, 'cv'), nat).toBeGreaterThan(0); }
    for (const f of level.fleets) expect(Object.values(f.ships).reduce((a, b) => a + b, 0), f.name).toBeGreaterThan(0);
    for (const w of level.airFleets.filter((x) => x.ship !== undefined)) expect(level.fleets.find((f) => f.id === w.ship)?.ships.cv ?? 0, w.name).toBeGreaterThan(0);
    expect(coasts).toBeGreaterThan(40);
    for (const f of level.fleets) if (!level.nations[f.nat].atWar.length) expect(f.stance, f.name).toBe('port');
  }, 600000);

  it('keeps the great powers ahead, by far less than history did', () => {
    const old = begin(3, 5, false);
    const ratio = (g: Game): number => fieldDivisions(g, 'SOV') / fieldDivisions(g, 'NOR');
    expect(fieldDivisions(level, 'SOV')).toBeGreaterThan(fieldDivisions(level, 'GER'));
    expect(fieldDivisions(level, 'GER')).toBeGreaterThan(fieldDivisions(level, 'POL'));
    expect(fieldDivisions(level, 'POL')).toBeGreaterThan(fieldDivisions(level, 'NOR'));
    expect(ratio(level)).toBeLessThan(ratio(old) / 2);
    for (const nat of ['SOV', 'USA', 'GER', 'UK', 'FRA', 'JAP', 'ITA']) expect(bestTown(level, nat), nat).toBeGreaterThanOrEqual(3);
  }, 600000);

  it('one formula deals the factories: it never falls as a country\'s own count grows', () => {
    let last = 0;
    for (let n = 0; n <= 130; n++) { const w = levelWorks(n); expect(w).toBeGreaterThanOrEqual(last); last = w; }
    expect(levelWorks(0)).toBe(3);
    expect(levelArmy(3, 8)).toBeGreaterThan(6);
  });

  it('a saved campaign keeps its factories, its wars and its goals', () => {
    const g = begin(3, 5, true, 'SWE'), h = loadGame(saveGame(g))!;
    expect(h.regions.map((r) => r.fac)).toEqual(g.regions.map((r) => r.fac));
    expect(wars(h)).toEqual(wars(g));
    expect(goalOf(h, 'SWE', 'short')).toEqual(goalOf(g, 'SWE', 'short'));
    expect(saveGame(h)).toBe(saveGame(g));
  }, 600000);
});

describe('different wars every time', () => {
  it('two or three wars open each campaign, between countries that are a match, and the seed alone decides them', () => {
    const seen = new Set<string>();
    for (const seed of [1, 2, 3, 4, 5, 6]) {
      const g = begin(seed), w = wars(g);
      expect(w.length, String(w)).toBeGreaterThanOrEqual(2);
      expect(w.length, String(w)).toBeLessThanOrEqual(3);
      expect(w).not.toContain('GER-POL');
      expect(wars(begin(seed))).toEqual(w);
      for (const pair of w) { const [a, b] = pair.split('-').map((x) => mapStrength(g, x)); expect(Math.min(a, b), pair).toBeGreaterThanOrEqual(SANDBOX.wars.near * Math.max(a, b)); }
      expect(g.headlines.filter((x) => x.kind === 'war').length).toBe(w.length);
      for (const x of g.headlines) expect(x.text).not.toMatch(/undefined|NaN|\u2014/);
      seen.add(w.join());
    }
    expect(seen.size).toBeGreaterThanOrEqual(5);
  }, 600000);

  it('no alliance of September 1939 stands, and nobody\'s troops are left on foreign ground', () => {
    const w = new Set(wars(level).flatMap((x) => x.split('-')));
    for (const nat of living(level)) if (!w.has(nat)) expect(level.nations[nat].align, nat).toBe('independent');
    for (const r of level.regions) expect(r.ctrl, r.name).toBe(r.owner);
    for (const c of level.corps) if (!c.dead) expect(allied(level, c.nat, level.regions[c.reg].ctrl), c.name).toBe(true);
  });
});

describe('nothing comes by the calendar', () => {
  let played: Game, first: Set<string>;
  beforeAll(() => {
    played = loadGame(saveGame(level))!;
    first = new Set(played.corps.map((c) => `${c.nat} ${c.name}`));
    for (let m = 0; m < 6; m++) runTurnAI(played);
  }, 600000);

  it('no corps off history\'s list forms in half a year, and the armies still grow', () => {
    expect(Object.keys(played.flags).filter((k) => k.startsWith('sent:'))).toEqual([]);
    const due = ([setup, (far as any)['setup-1939']].flatMap((x: any) => [...(x.reinforcements ?? []), ...(x.formations ?? [])]) as any[]).filter((r) => r[0] > 1 && r[0] <= 7);
    expect(due.length).toBeGreaterThan(5);
    for (const r of due) expect(played.corps.some((c) => c.nat === r[1] && c.name === r[2]) && !first.has(`${r[1]} ${r[2]}`), r[2]).toBe(false);
    expect(played.corps.filter((c) => !c.dead && !first.has(`${c.nat} ${c.name}`)).length).toBeGreaterThan(20);
    for (const nat of ['GER', 'FRA', 'SOV']) expect(fieldDivisions(played, nat), nat).toBeGreaterThan(fieldDivisions(level, nat) - 1);
  });

  it('no fleet of the list forms, no event of history\'s fires, and every general is there from the first month', () => {
    const later = (navy.fleets as any[]).filter((f) => f.from > 1 && f.from <= 7);
    for (const f of later) expect(played.fleets.some((x) => x.nat === f.nat && x.name === f.name) && !level.fleets.some((x) => x.nat === f.nat && x.name === f.name), f.name).toBe(false);
    expect(Object.keys(played.flags).filter((k) => k.startsWith('event:'))).toEqual([]);
    expect(played.flags.sovietMove).toBeUndefined();
    expect(played.generals.length).toBeGreaterThan(begin(3, 5, false).generals.length);
  }, 600000);

  it('works turn out aircraft by the factories held, research waits for no year, and no peace keeps one country\'s industry down', () => {
    const [, ftr, bmr] = worksAircraft(level, 'SOV'), [, f2, b2] = worksAircraft(level, 'NOR');
    expect(ftr + bmr).toBeGreaterThan(f2 + b2);
    expect(f2 + b2).toBeGreaterThan(0);
    const t = techById('heavy') ?? techById('arm');
    if (t) expect(monthsFor(t, 999)).toBeLessThanOrEqual(monthsFor(t, 1));
    expect(peaceFooting(level, 'USA')).toBeNull();
  });
});

describe('America\'s patience (roused.ts) at Anything goes', () => {
  it('is neither counted nor shown there, and reads as it did at the stop below and with the sandbox off', () => {
    const at = (stop: number, on: boolean): Game => { const g = begin(11, stop, on, 'BRA'); setRoused(g, true); return g; };
    const sand = at(5, true);
    expect([noScript(sand), rousedSet(sand), rousedOn(sand), rousedView(sand)]).toEqual([true, true, false, null]);
    rousedMonth(sand);
    expect(Object.keys(sand.flags).filter((k) => k.startsWith('roused:'))).toEqual([]);
    for (const g of [at(5, false), at(4, true)]) {
      expect(rousedOn(g)).toBe(true);
      expect(rousedView(g)?.title).toBe('AMERICA\'S PATIENCE');
    }
    // (the screen: no room PATIENCE on the list of rooms, and no sentence of the meter on any page a seat is given)
    const rooms = (g: Game): string[] => { TC.load(saveGame(g)); return (TC.view() as unknown as { pages: { id: string }[] }).pages.map((x) => x.id); };
    expect(rooms(sand)).not.toContain('patience');
    expect(JSON.stringify((TC as unknown as { diplomacy(): unknown }).diplomacy())).not.toMatch(/patience/i);
    expect(rooms(at(4, true))).toContain('patience');
  }, 600000);
});

describe('claims, trade and goals', () => {
  it('deals each country with a neighbour one claim on that neighbour\'s ground, by the seed', () => {
    const list = dealtClaims(level);
    expect(claimsList(level, [])).toEqual(list);
    expect(claimsList(begin(3, 5, false), [])).toEqual([]);
    expect(new Set(list.map((c) => c.nat)).size).toBe(list.length);
    for (const c of list) { const r = level.byName[c.ground[0]]; expect(r.owner, c.id).toBe(c.on); expect(r.nb.some((j) => level.regions[j].owner === c.nat), c.id).toBe(true); expect(matches(level, c.nat, c.on), c.id).toBe(true); }
    expect(dealtClaims(begin(4)).map((c) => c.id)).not.toEqual(list.map((c) => c.id));
  }, 600000);

  it('no more than a few countries want something of the same country at one time, on the first day and as claims are renewed', () => {
    const most = (g: Game): number => { const on = new Map<string, number>(); for (const c of dealtClaims(g)) on.set(c.on, (on.get(c.on) ?? 0) + 1); return Math.max(0, ...on.values()); };
    const each = SANDBOX.claims.each;
    for (const seed of [3, 4, 21, 22]) {
      const g = seed === 3 ? loadGame(saveGame(level))! : begin(seed);
      expect(dealtClaims(g).length, String(seed)).toBeGreaterThan(20);
      expect(most(g), String(seed)).toBeLessThanOrEqual(each);
      // (three years of claims put away and found again, with nobody at war: every claim goes stale in its turn)
      for (const n of Object.values(g.nations)) n.atWar = [];
      for (let t = 2; t <= 37; t++) { g.turn = t; renewClaims(g); expect(most(g), `${seed} month ${t}`).toBeLessThanOrEqual(each); }
    }
  }, 600000);

  it('which neighbours get along is the campaign\'s own: in half of them a country leaves its one neighbour in peace for good', () => {
    // (Yemen beside Saudi Arabia: Britain at Aden is far beyond it. The draw is the campaign's, so a later look finds the same.)
    let claims = 0, quiet = 0;
    for (let seed = 1; seed <= 8; seed++) {
      const g = begin(seed), calm = getAlong(g, 'YEM', 'SAU'), c = dealtClaim(g, 'YEM');
      expect(getAlong(g, 'SAU', 'YEM'), String(seed)).toBe(calm);
      if (c) { claims++; expect(c.on, String(seed)).toBe('SAU'); expect(calm, String(seed)).toBe(false); }
      // (nobody holds a claim on a country it gets along with, on the first day or after three years of looking round)
      for (const d of dealtClaims(g)) expect(getAlong(g, d.nat, d.on), `${seed} ${d.id}`).toBe(false);
      for (const n of Object.values(g.nations)) n.atWar = [];
      for (let t = 2; t <= 40; t++) { g.turn = t; renewClaims(g); }
      for (const d of dealtClaims(g)) expect(getAlong(g, d.nat, d.on), `${seed} ${d.id}`).toBe(false);
      if (!calm) continue;
      quiet++;
      expect(c, String(seed)).toBeUndefined();
      expect(dealtClaim(g, 'YEM'), String(seed)).toBeUndefined();
    }
    expect(claims).toBeGreaterThan(0);
    expect(quiet).toBeGreaterThan(0);
    expect(SANDBOX.claims.calm).toBeGreaterThan(0);
    expect(SANDBOX.claims.calm).toBeLessThan(1);
  }, 600000);

  it('nobody marches on a country far beyond its strength alone, and the strong do not sign their ground away in a month', () => {
    const g = begin(5);
    g.nations.GER.atWar = [];
    expect(matches(g, 'POL', 'GER')).toBe(false);
    g.nations.GER.atWar = ['SOV'];
    expect(matches(g, 'POL', 'GER')).toBe(true);
    // (However many enemies it has, a country a third of its size does not join them.)
    expect(matches(g, 'SUI', 'GER')).toBe(false);
    expect(treatyMonths(g, 'SUI', 'GER')).toBe(SANDBOX.claims.stubborn);
    expect(treatyMonths(g, 'GER', 'SUI')).toBe(SANDBOX.claims.treaty);
  }, 600000);

  it('a claim that is settled, lost to somebody else or stale for a year gives way to another, and one that is being fought for does not', () => {
    const g = begin(6), C = SANDBOX.claims, free = dealtClaims(g).filter((c) => !g.nations[c.nat].atWar.length);
    expect(free.length).toBeGreaterThan(20);
    for (const c of free) expect(c.wakes, c.id).toBeGreaterThanOrEqual(1 + C.first);
    const before = JSON.stringify(dealtClaims(g));
    renewClaims(g);
    expect(JSON.stringify(dealtClaims(g))).toBe(before);
    // (The ground of the first goes to somebody else, the second is settled by treaty, the third is being fought for.)
    const [a, b, c] = free;
    g.byName[a.ground[0]].ctrl = a.nat;
    g.flags[`amb:go:${b.id}`] = 2; g.flags[`amb:done:${b.id}`] = 5;
    g.flags[`amb:go:${c.id}`] = 2; g.nations[c.nat].atWar = [c.on]; g.nations[c.on].atWar = [c.nat];
    g.turn = 6;
    renewClaims(g);
    for (const x of [a, b]) {
      const now = dealtClaim(g, x.nat);
      expect(now?.id, x.id).not.toBe(x.id);
      if (now) expect(now.wakes, x.id).toBeGreaterThanOrEqual(6 + C.rest);
    }
    expect(dealtClaim(g, c.nat)?.id).toBe(c.id);
    expect(g.flags[`amb:go:${b.id}`]).toBeUndefined();
    // A year and more of peace without a moment: everyone still waiting looks elsewhere, and a save finds the same claims.
    g.turn = 1 + C.first + C.wait + C.stale;
    renewClaims(g);
    const again = dealtClaims(g);
    expect(again.filter((x) => free.some((y) => y.id === x.id && y.id !== c.id && !g.nations[y.nat].atWar.length))).toEqual([]);
    for (const x of again) if (x.id !== c.id && !g.nations[x.nat].atWar.length) expect(matches(g, x.nat, x.on), x.id).toBe(true);
    expect(dealtClaims(loadGame(saveGame(g))!).map((x) => x.id)).toEqual(again.map((x) => x.id));
  }, 600000);

  it('bides its month although the other is at war already, and nobody joins a crowd', () => {
    let tried = 0;
    for (const seed of [21, 22, 24]) {
      const g = begin(seed);
      for (const c of dealtClaims(g)) {
        const k = claimKeys(c.nat), foes = g.nations[c.on].atWar.length;
        if (!foes || foes > SANDBOX.claims.crowd) continue;
        expect(moment(g, c), c.id).toBeNull();
        g.flags[k.wakes] = g.turn;
        const now = dealtClaim(g, c.nat)!;
        if (!moment(g, now)) continue;
        tried++;
        const more = living(g).filter((id) => id !== c.nat && id !== c.on && !g.nations[c.on].atWar.includes(id)).slice(0, SANDBOX.claims.crowd);
        g.nations[c.on].atWar.push(...more);
        expect(moment(g, now), c.id).toBeNull();
        g.nations[c.on].atWar.splice(-more.length);
      }
    }
    expect(tried).toBeGreaterThan(0);
  }, 600000);

  it('no Vichy, no pact over Poland, no client states and no peace of Moscow', () => {
    const g = begin(7), plain = begin(7, 3, false);
    expect(tiedPair(plain, 'MAN', 'JAP')).toBe(true);
    expect(tiedPair(g, 'MAN', 'JAP')).toBe(false);
    for (const [who, by] of [['FRA', 'ITA'], ['POL', 'GER']]) {
      g.nations[who].atWar = [by]; g.nations[by].atWar = [who];
      capitulate(g, who, by);
      expect(g.nations[who].alive, who).toBe(false);
    }
    expect(g.nations.VIC?.alive ?? false).toBe(false);
    expect(g.regions.filter((r) => r.owner === 'POL' && r.ctrl === 'SOV')).toEqual([]);
    g.nations.SOV.atWar = ['FIN']; g.nations.FIN.atWar = ['SOV'];
    winterMonth(g);
    expect(g.flags['wnt:on']).toBeUndefined();
  }, 600000);

  it('a country at war buys no more from neutrals than its factories can work up', () => {
    const g = begin(3);
    if (!g.bargains) startBargains(g);
    g.flags.bargains = 1;
    const buyer = 'BEL', rows = rowsOf(g).filter((r) => r.seller !== buyer && !r.gives.base);
    for (const row of rows) g.bargains!.rows[row.id] = { buyer, price: 0, since: 1, until: 12, way: 'sea', seas: [], lost: 0, share: 1 };
    g.nations[buyer].atWar = ['NED'];
    const said = rows.map((r) => whyNoBargain(g, r, buyer)).filter(Boolean);
    expect(said.some((s) => /factories can use no more goods/.test(s!))).toBe(true);
  }, 600000);

  it('deals every country three goals of this war\'s own, none of them history\'s', () => {
    for (const nat of ['GER', 'POL', 'NOR', 'JAP', 'UK', 'CUB', 'LUX']) {
      const g = begin(6, 5, true, nat);
      const [s, l, b] = (['short', 'long', 'bold'] as const).map((k) => goalOf(g, nat, k)!);
      for (const x of [s, l, b]) { expect(x.text, nat).not.toMatch(/history|History|undefined|\{|\u2014/); expect(x.title.length).toBeGreaterThan(5); }
      expect(l.land, nat).toBeGreaterThan(landOf(g, nat));
      // (a country with a rival plays for his ground and to beat him; one with none, to stay whole and be worth leaving alone)
      if (quarrelOf(g, nat)) { expect(g.byName[s.own![0]].owner, nat).not.toBe(nat); expect(b.beaten![0], nat).not.toBe(nat); }
      else { expect(s.all, nat).toBe(true); expect(b.div, nat).toBeGreaterThan(0); }
      openGoals(g, nat, 1);
      expect(goalOf(g, nat, 'short')).toEqual(s);
    }
  }, 600000);
});

describe('a neighbour for the player (sandclaims.ts claimOnPlayer)', () => {
  const keys = (g: Game): string[] => Object.keys(g.flags).filter((k) => /^ns:c[lokw]:/.test(k)).sort().map((k) => `${k}=${g.flags[k]}`);
  const onMe = (g: Game, me: string): string[] => dealtClaims(g).filter((c) => c.on === me).map((c) => c.nat);
  const P = SANDBOX.claims.player;

  it('comes in three campaigns of four, by the seed (the owner\'s pick, "in most games"); in the others a seat\'s claims are the watched campaign\'s own', () => {
    expect(P.share).toBe(0.75);
    const drawn = Array.from({ length: 200 }, (_, i) => scriptDraw({ seed: i + 1 } as Game, 'onplayer') < P.share).filter(Boolean).length;
    expect(drawn).toBeGreaterThan(130);
    expect(drawn).toBeLessThan(170);
    const was = P.share;
    P.share = 0;
    try { for (const nat of ['BOL', 'GRE', 'SWE']) expect(keys(begin(3, 5, true, nat)), nat).toEqual(keys(level)); } finally { P.share = was; }
  }, 600000);

  it('switched on, one country beside him that is a match holds a claim on his ground and wakes within the first months', () => {
    const was = P.share;
    P.share = 1;
    try {
      let turned = 0, hastened = 0, ready = 0;
      for (const [nat, seed] of [['BOL', 3], ['GRE', 3], ['SWE', 4], ['PER', 4], ['TUR', 21], ['HUN', 22], ['COL', 22], ['NOR', 21], ['ROM', 26]] as const) {
        const w = begin(seed), g = begin(seed, 5, true, nat);
        // (the one country whose claim is not the watched campaign's own: nobody where the first day deals him a war, or nobody fits)
        const who = [...new Set(keys(g).filter((k) => !keys(w).includes(k)).map((k) => k.split(/[:=]/)[2]))];
        expect(who.length, nat).toBeLessThanOrEqual(1);
        if (g.nations[nat].atWar.length) expect(who, nat).toEqual([]);
        if (!who.length) continue;
        const c = dealtClaim(g, who[0])!, old = dealtClaim(w, who[0]);
        expect(c.on, nat).toBe(nat);
        expect(c.wakes, nat).toBeGreaterThanOrEqual(P.from);
        expect(c.wakes, nat).toBeLessThanOrEqual(P.to);
        expect(g.byName[c.ground[0]].owner, nat).toBe(nat);
        expect(!!g.byName[c.ground[0]].cap, nat).toBe(false);
        expect(g.byName[c.ground[0]].nb.some((j) => g.regions[j].owner === c.nat), nat).toBe(true);
        expect(matches(g, c.nat, nat), nat).toBe(true);
        expect(mapStrength(g, c.nat) * P.even, nat).toBeLessThanOrEqual(mapStrength(g, nat));
        expect(['GER', 'UK', 'FRA', 'ITA', 'SOV', 'USA', 'JAP'], nat).not.toContain(c.nat);
        if (old?.on === nat) { hastened++; expect(c.ground, nat).toEqual(old.ground); expect(c.wakes, nat).toBeLessThan(old.wakes); } else turned++;
        // (one whose moment would have come as the armies stand is sent before one that would only wait)
        const now = (x: typeof c): boolean => moment(g, { ...x, wakes: 0 } as typeof c) !== null;
        if (now(c)) ready++;
        else for (const d of dealtClaims(g)) if (d.on === nat && mapStrength(g, d.nat) * P.even <= mapStrength(g, nat) && !['GER', 'UK', 'FRA', 'ITA', 'SOV', 'USA', 'JAP'].includes(d.nat)) expect(now(d), `${nat} ${d.id}`).toBe(false);
        // (the same seat and seed deal the same neighbour, and the player's own goals name whom they named)
        expect(keys(begin(seed, 5, true, nat)), nat).toEqual(keys(g));
        P.share = 0;
        const plain = begin(seed, 5, true, nat);
        P.share = 1;
        for (const k of ['short', 'long', 'bold'] as const) expect(goalOf(g, nat, k), nat).toEqual(goalOf(plain, nat, k));
      }
      expect(turned + hastened).toBeGreaterThanOrEqual(5);
      expect(turned).toBeGreaterThan(0);
      expect(ready).toBeGreaterThan(0);
    } finally { P.share = was; }
  }, 600000);
});

describe('a country with nobody to quarrel with (sandgoals.ts)', () => {
  it('plays to keep every province and to raise an army, and those goals stay its own whatever comes later', () => {
    // (the first countries of a watched campaign that find no quarrel: no claim, no war, no shore within reach)
    const lone = living(level).filter((nat) => quarrelOf(level, nat) === null).slice(0, 2);
    expect(lone.length).toBeGreaterThan(0);
    for (const nat of lone) {
      const g = begin(3, 5, true, nat);
      expect(g.flags[`ns:qf:${nat}`], nat).toBe(-1);
      const [s, l, b] = (['short', 'long', 'bold'] as const).map((k) => goalOf(g, nat, k)!);
      for (const x of [s, l, b]) { expect(x, nat).toBeDefined(); expect(x.text, nat).not.toMatch(/history|History|undefined|\{|\u2014/); expect(x.title.length).toBeGreaterThan(5); }
      expect(s).toMatchObject({ all: true, until: SANDBOX.goals.alone.short.month });
      expect(b.div, nat).toBeGreaterThan(fieldDivisions(g, nat));
      expect(b.text, nat).toContain(`${b.div} divisions`);
      expect(b.own, nat).toEqual([g.regions[g.nations[nat].capital].name]);
      expect(l.land, nat).toBeGreaterThan(landOf(g, nat));
      // (a neighbour's war on it, a claim of its own found later and a save change none of the three)
      const other = living(g).find((x) => x !== nat)!;
      g.flags[`war:${other}:${nat}`] = 1;
      g.turn = 14; renewClaims(g);
      expect(quarrelOf(g, nat), nat).toBeNull();
      const again = loadGame(saveGame(g))!;
      for (const k of ['short', 'long', 'bold'] as const) { expect(goalOf(g, nat, k), nat).toEqual(k === 'short' ? s : k === 'long' ? l : b); expect(goalOf(again, nat, k), nat).toEqual(goalOf(g, nat, k)); }
      // (whole when 1942 opens: the first is won; a province gone that day: it is lost)
      g.turn = SANDBOX.goals.alone.short.month + 1;
      const lost = loadGame(saveGame(g))!;
      expect(judgeGoals(g, nat).find((x) => x.key === 'short')?.won, nat).toBe(true);
      const mine = lost.regions.filter((r) => r.owner === nat && r.ctrl === nat);
      (mine.find((r) => !r.cap) ?? mine[0]).ctrl = other;
      expect(judgeGoals(lost, nat).find((x) => x.key === 'short')?.won, nat).toBe(false);
    }
  }, 600000);
});

describe('a staff builds with its idle money (sandstaff.ts)', () => {
  const rich = (stop: number, human: string | null = null): Game => { const g = begin(3, stop, true, human); for (const id of living(g)) g.nations[id].pp = PRODUCTION.aiBank[1]; return g; };
  it('at Anything goes a country at peace orders works, ships and aircraft each in turn, one a month', () => {
    const g = rich(5), at = 'USA';
    const got: string[] = [];
    for (let m = 0; m < 3; m++) {
      const n = g.nations[at], had = n.queue.length;
      n.pp = PRODUCTION.aiBank[1];
      idleOrder(g, at);
      expect(n.queue.length, `month ${m + 1}`).toBe(had + 1);
      got.push(n.queue[had].what);
      g.turn++;
    }
    expect(got.sort()).toEqual(['air', 'ship', 'work']);
  }, 600000);
  it('wants first the ship it has least of for its share, and one of a kind at a time', () => {
    const g = rich(5), wants = shareWants(g, 'GER', 'ships');
    expect(wants[0]).toBe('ship:cv');
    g.nations.GER.queue.push({ id: 99001, what: 'ship', item: 'cv', name: 'x', region: g.nations.GER.capital, ordered: 1, eta: 9, cost: 1 });
    expect(shareWants(g, 'GER', 'ships')).not.toContain('ship:cv');
  }, 600000);
  it('buys no more aircraft or ships than its factories at home can keep up', () => {
    // (Before: Liberia's three factories had 2,700 aircraft in September 1946.)
    const g = rich(5), at = 'GER', most = SANDBOX.staff.most, works = homeWorks(g, at);
    const wings = g.airFleets.filter((f) => f.nat === at && f.ship === undefined), fleets = g.fleets.filter((f) => f.nat === at);
    const hold = (aircraft: number, ships: number): void => {
      wings.forEach((f, i) => { f.ftr = i ? 0 : aircraft; f.bmr = 0; });
      fleets.forEach((f, i) => { for (const k of Object.keys(f.ships)) f.ships[k as 'dd'] = 0; if (!i) f.ships.dd = ships; });
    };
    const bought = (): string[] => {
      const n = g.nations[at];
      n.queue = [];
      for (let m = 0; m < 6; m++) { n.pp = PRODUCTION.aiBank[1]; idleOrder(g, at); g.turn++; }
      return [...new Set(n.queue.map((q) => q.what).filter((w) => w !== 'work'))].sort();
    };
    const air = SANDBOX.air.least + most.air * works, sea = most.ships * works;
    hold(air - 1, sea - 1);
    expect([armFull(g, at, 'air'), armFull(g, at, 'ships')]).toEqual([false, false]);
    expect(bought()).toEqual(['air', 'ship']);
    hold(air, sea);
    expect([armFull(g, at, 'air'), armFull(g, at, 'ships')]).toEqual([true, true]);
    expect(bought()).toEqual([]);
    // (Shot down or sunk, they are bought again.)
    hold(0, 0);
    expect(bought()).toEqual(['air', 'ship']);
  }, 600000);
  it('orders nothing for the player, at another stop, or with an empty treasury', () => {
    const queued = (g: Game, id: string): number => { const had = g.nations[id].queue.length; idleOrder(g, id); return g.nations[id].queue.length - had; };
    expect(queued(rich(5, 'USA'), 'USA')).toBe(0);
    expect(queued(rich(4), 'USA')).toBe(0);
    const g = rich(5); g.nations.USA.pp = PRODUCTION.aiReserve;
    expect(queued(g, 'USA')).toBe(0);
  }, 600000);
});

describe('who leads the two sides (noscript.ts leaderOf)', () => {
  const book = { axis: 'GER', allies: 'UK' };
  it('is whoever headed the first day\'s first war, and after its fall the strongest of that side; at every other stop the book\'s own', () => {
    let differ = 0;
    for (const seed of [21, 22, 23, 24]) {
      const g = begin(seed);
      for (const side of ['axis', 'allies'] as const) {
        const first = leaderOf(g, side, book), N = g.nations[first];
        expect(N.align, `${seed} ${side}`).toBe(side);
        expect(N.atWar.length, `${seed} ${side}`).toBeGreaterThan(0);
        if (first !== book[side]) differ++;
        const other = living(g).find((id) => id !== first && !g.nations[id].atWar.length)!;
        g.nations[other].align = side;
        expect(leaderOf(g, side, book)).toBe(first);
        N.alive = false;
        expect(leaderOf(g, side, book)).toBe(Object.keys(g.nations).filter((id) => g.nations[id].alive && !g.nations[id].dormant && g.nations[id].align === side).sort((x, y) => mapStrength(g, y) - mapStrength(g, x))[0]);
        N.alive = true;
      }
    }
    expect(differ).toBeGreaterThan(3);
    expect(leaderOf(begin(21, 3), 'axis', book)).toBe('GER');
    expect(leaderOf(begin(21, 5, false), 'allies', book)).toBe('UK');
  }, 600000);
});

describe('the C++ rows', () => {
  it('the Options row, the picture\'s field and the ship list name the same switch, and it ships ON by Brian\'s pick', () => {
    const src = (p: string): string => (readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string);
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp'), cv = src('Campaign/CampaignView.h'), sh = src('Campaign/CampaignOptionShelves.h');
    expect(ship).toMatch(/\{ TEXT\("noscript"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("noscriptrule"\), true, TEXT\("Anything goes has no script .*the C\+\+ rows NOT COMPILED.*"\), false \},/);
    expect(ship.match(/TEXT\("noscriptrule"\)/g)!.length).toBe(1);
    expect(pc).toContain('Add(TEXT("noscriptrule"), TEXT("Anything goes has no script")');
    expect(pc).toContain('Now.bNoScript ? TEXT("ON") : TEXT("OFF"), Now.bNoScript);');
    expect(pc).toContain('Id == TEXT("noscriptrule") ? Now.bNoScript');
    expect(pc).toContain('|| Id == TEXT("noscriptrule")');
    expect(cs).toContain('TryGetBoolField(TEXT("noscript"), Out.bNoScript)');
    expect(cv).toContain('bool bNoScript = false;');
    expect(sh).toContain('{ TEXT("noscriptrule"), TEXT("rivals") }');
  });
});
