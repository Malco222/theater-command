// Escape lines (release 2; pitched to Brian on 23 December 2026, his "keep going" of 03:45Z the same day). An agent of
// the player's in occupied ground hides his airmen shot down nearby and has them home two months later with what they
// have learned, until the police find the safe houses. src/campaign/escapelines.ts, data/campaign/escapelines.json,
// behind the switch g.flags.escape. Off, every war plays out as before.
import { afterEach, describe, expect, it } from 'vitest';
import { airPool, fly } from '../src/campaign/air';
import { crewExperience, crewsHome, muster } from '../src/campaign/bombers';
import { atWar, createGame } from '../src/campaign/game';
import { INTEL, caughtChance, intelTick } from '../src/campaign/intel';
import {
  ESCAPE, closeLine, escapeOn, escapeView, hiddenBy, lineOpen, lineRisk, lineTake, linesMonth, menWords, openLine, passesNear, pilotsDown, setEscapeRule, whyNotLine,
} from '../src/campaign/escapelines';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Agent, AirFleet, Game, HiddenMen } from '../src/campaign/types';

const keep = structuredClone({ escape: ESCAPE, missions: INTEL.missions });
afterEach(() => { Object.assign(ESCAPE, structuredClone(keep.escape)); Object.assign(INTEL.missions, structuredClone(keep.missions)); });

/** A grand campaign Britain leads, her first month open, with Rotterdam in German hands. */
function opened(on = true, seed = 7): Game {
  const g = startOpen(createGame(seed, 'UK'));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  expect(atWar(g, 'UK', 'GER')).toBe(true);
  g.byName['Rotterdam'].ctrl = 'GER';
  g.nations.UK.pp = 50;
  if (on) setEscapeRule(g, true);
  return g;
}
const plant = (g: Game, at = 'Rotterdam', xp = 0): Agent => {
  const a: Agent = { id: g.intel.next++, nat: 'UK', name: `Heron ${g.intel.next}`, xp, reg: g.byName[at].id, ready: g.turn, mission: 'watch', born: g.turn - 5 };
  g.intel.agents.push(a);
  return a;
};
const group = (g: Game): AirFleet => g.airFleets.find((f) => f.nat === 'UK' && f.ship === undefined && f.bmr > 100)!;
/** One raid by day on the Ruhr, with no escort: it loses dozens of bombers. */
const raid = (g: Game, f = group(g)) => fly(g, 'UK', 'bomb', g.byName['Ruhr'].id, [f])!;
const news = (g: Game): string[] => g.intel.notes.filter((n) => n.what === 'line').map((n) => n.text);

describe('the switch', () => {
  it('is off in a new campaign, takes only in the grand campaign, is kept with the save, and off closes the lines', () => {
    const g = opened(false), a = plant(g);
    expect(escapeOn(g)).toBe(false);
    expect(whyNotLine(g, 'UK', a.id)).toMatch(/switched off/);
    expect(openLine(g, 'UK', a.id)).toBe(false);
    expect(setEscapeRule(g, true)).toBe(true);
    expect(openLine(g, 'UK', a.id)).toBe(true);
    raid(g);
    expect(hiddenBy(g).length).toBeGreaterThan(0);
    const back = loadGame(saveGame(g))!;
    expect(escapeOn(back)).toBe(true);
    expect(hiddenBy(back)).toEqual(hiddenBy(g));
    expect(lineOpen(back, back.intel.agents.find((x) => x.id === a.id)!)).toBe(true);
    // Off: the line closes, and the men on their way still come home.
    const n = hiddenBy(g).length;
    setEscapeRule(g, false);
    expect(a.line).toBeUndefined();
    expect(escapeView(g)).toBeNull();
    g.turn += ESCAPE.months;
    linesMonth(g, 'UK');
    expect(hiddenBy(g)).toEqual([]);
    expect(g.intel.escape!.home[0] + g.intel.escape!.home[1]).toBe(n);
    expect(setEscapeRule(createGame(7, 'UK'), true)).toBe(false);
  });

  it('on with no line opened, a war plays out exactly as with it off', () => {
    const play = (on: boolean): string => {
      const g = opened(on);
      raid(g);
      for (let i = 0; i < 3; i++) { endHuman(g); for (let k = 0; !humanUp(g) && k < 200; k++) stepAI(g); beginHuman(g); }
      delete g.flags.escape;
      return saveGame(g);
    };
    expect(play(true)).toBe(play(false));
  }, 60000);
});

describe('opening a line', () => {
  it('needs an agent at work in occupied ground and the money, which is paid at once and every month', () => {
    const g = opened(), a = plant(g);
    const home = plant(g, 'Kent'), foe = plant(g, 'Ruhr');
    expect(whyNotLine(g, 'UK', home.id)).toMatch(/occupied ground/);
    expect(whyNotLine(g, 'UK', foe.id)).toMatch(/occupied ground/);
    a.ready = g.turn + 1;
    expect(whyNotLine(g, 'UK', a.id)).toMatch(/not yet at work/);
    a.ready = g.turn;
    g.nations.UK.pp = 0.1;
    expect(whyNotLine(g, 'UK', a.id)).toMatch(/costs 60 a month/);
    g.nations.UK.pp = 10;
    expect(openLine(g, 'UK', a.id)).toBe(true);
    expect(g.nations.UK.pp).toBeCloseTo(10 - ESCAPE.cost, 6);
    expect(news(g)[0]).toMatch(/Dutch families hide your airmen/);
    expect(whyNotLine(g, 'UK', a.id)).toMatch(/already/);
    linesMonth(g, 'UK');
    expect(g.nations.UK.pp).toBeCloseTo(10 - 2 * ESCAPE.cost, 6);
    g.nations.UK.pp = 0;
    linesMonth(g, 'UK');
    expect(a.line).toBeUndefined();
    expect(news(g).at(-1)).toMatch(/is closed: the treasury cannot pay/);
  });

  it('closes when the agent is sent elsewhere or the ground is freed, and on order', () => {
    const g = opened(), a = plant(g);
    openLine(g, 'UK', a.id);
    a.reg = g.byName['Ruhr'].id;
    expect(lineOpen(g, a)).toBe(false);
    a.reg = g.byName['Rotterdam'].id;
    expect(lineOpen(g, a)).toBe(true);
    g.byName['Rotterdam'].ctrl = 'UK';
    expect(lineOpen(g, a)).toBe(false);
    linesMonth(g, 'UK');
    expect(a.line).toBeUndefined();
    a.line = a.reg;
    expect(closeLine(g, 'UK', a.id)).toBe(true);
    expect(closeLine(g, 'UK', a.id)).toBe(false);
  });

  it('exposes the agent, the more the more men are hidden, and less if it is a good one', () => {
    const g = opened(), a = plant(g), old = plant(g, 'Rotterdam', 1000), before = caughtChance(g, a);
    expect(openLine(g, 'UK', a.id)).toBe(true);
    expect(openLine(g, 'UK', old.id)).toBe(true);
    expect(caughtChance(g, a)).toBeCloseTo(before + ESCAPE.risk, 6);
    expect(lineRisk(g, old)).toBeLessThan(ESCAPE.risk);
    expect(lineTake(old)).toBeGreaterThan(lineTake(a));
    closeLine(g, 'UK', old.id);
    ESCAPE.take = 1;
    raid(g);
    expect(hiddenBy(g, a.id)).toHaveLength(ESCAPE.most);
    expect(lineRisk(g, a)).toBeCloseTo(ESCAPE.risk + ESCAPE.each * ESCAPE.crowd, 6);
  });
});

describe('a raid that passes near the line', () => {
  it('has some of its lost crews hidden, by name, and the news says so once', () => {
    const g = opened(), a = plant(g), f = group(g);
    muster(g, f);
    for (const b of f.bombers!.on) { b[2] = 6; b[5] = 6; }
    openLine(g, 'UK', a.id);
    const r = raid(g), lost = r.att[0].lostBmr, hid = hiddenBy(g);
    expect(lost).toBeGreaterThan(20);
    expect(hid.length).toBeGreaterThan(0);
    expect(hid.length).toBeLessThan(lost / 2);
    for (const h of hid) {
      expect(h).toMatchObject({ kind: 'crew', agent: a.id, reg: a.reg, from: g.turn, due: g.turn + ESCAPE.months, fleet: f.id });
      expect(h.row![5]).toBeGreaterThanOrEqual(6);
      expect(h.name).not.toBe('');
    }
    const told = g.headlines.filter((x) => /escape line hides/.test(x.text));
    expect(told).toHaveLength(1);
    expect(told[0].text).toContain(menWords(hid));
  });

  it('over a long war hides about the share it says, and none on a raid that passes far away, over the sea or without a line', () => {
    let lost = 0, hid = 0;
    ESCAPE.most = 1000;
    for (let seed = 1; seed <= 8; seed++) {
      const g = opened(true, seed), a = plant(g);
      openLine(g, 'UK', a.id);
      lost += raid(g).att[0].lostBmr;
      hid += hiddenBy(g).length;
    }
    expect(lost).toBeGreaterThan(200);
    expect(hid / lost).toBeGreaterThan(ESCAPE.take * 0.6);
    expect(hid / lost).toBeLessThan(ESCAPE.take * 1.5);
    const g = opened(), t = g.byName['Ruhr'].id, base = group(g).base;
    expect(passesNear(g, base, t, g.byName['Rotterdam'].id)).toBe(true);
    expect(passesNear(g, base, t, g.byName['Warsaw'].id)).toBe(false);
    g.byName['Warsaw'].ctrl = 'GER';
    openLine(g, 'UK', plant(g, 'Warsaw').id);
    ESCAPE.take = 1;
    raid(g);
    expect(hiddenBy(g)).toEqual([]);
  });

  it('takes in fighter pilots too', () => {
    const g = opened(), a = plant(g);
    ESCAPE.take = 1;
    openLine(g, 'UK', a.id);
    const f = g.airFleets.find((x) => x.nat === 'UK' && x.ship === undefined && x.ftr > 100)!, carrier = g.airFleets.find((x) => x.nat === 'UK' && x.ship !== undefined && x.ftr > 0)!;
    // Six pilots down on a raid the line lies near: hidden, told once. A carrier's own are not.
    pilotsDown(g, [{ f, lost: 9 }], 6, a.reg);
    expect(hiddenBy(g).map((h) => [h.kind, h.unit, h.due])).toEqual(Array.from({ length: 6 }, () => ['pilot', f.name, g.turn + ESCAPE.months]));
    expect(g.headlines.filter((x) => /escape line hides 6 fighter pilots shot down on the raid on Rotterdam/.test(x.text))).toHaveLength(1);
    pilotsDown(g, [{ f: carrier, lost: 9 }], 6, a.reg);
    expect(hiddenBy(g)).toHaveLength(6);
    // One set down by hand comes back to the reserve, and off the list of the lost.
    g.intel.escape = { hidden: [{ id: 1, kind: 'pilot', agent: a.id, by: a.name, reg: a.reg, from: g.turn, due: g.turn, fleet: f.id, unit: f.name, name: '', over: a.reg }], next: 2, home: [0, 0], taken: [0, 0] };
    const pool = airPool(g, 'UK'), p = pool.pilots;
    pool.lostPilots = 5;
    linesMonth(g, 'UK');
    expect(pool.pilots).toBe(p + 1);
    expect(pool.lostPilots).toBe(4);
    expect(news(g).at(-1)).toBe(`Home again: one fighter pilot of ${/^No\./.test(f.name) ? '' : 'the '}${f.name}. Agent ${a.name}'s escape line has brought them out of Rotterdam.`);
  });
});

describe('home again', () => {
  it('a crew takes over the bomber of the greenest crew of its group and lifts the group', () => {
    const g = opened(), a = plant(g), f = group(g);
    ESCAPE.take = 1; ESCAPE.most = 1;
    muster(g, f);
    for (const b of f.bombers!.on) { b[2] = 14; b[5] = 14; }
    openLine(g, 'UK', a.id);
    raid(g);
    expect(hiddenBy(g)).toHaveLength(1);
    const h = hiddenBy(g)[0];
    for (const b of f.bombers!.on) b[5] = 8;
    f.bombers!.on[3][5] = 0; f.bombers!.on[3][4] = 0;
    f.ready = 0.5;
    g.turn++;
    linesMonth(g, 'UK');
    expect(hiddenBy(g)).toHaveLength(1);
    g.turn++;
    linesMonth(g, 'UK');
    expect(hiddenBy(g)).toEqual([]);
    expect(f.bombers!.on[3][5]).toBe(h.row![5]);
    expect(crewExperience(f.bombers!.on[3])).toBe(crewExperience(h.row!));
    expect(f.ready).toBeCloseTo(0.5 + ESCAPE.lift, 6);
    expect(g.intel.escape!.home).toEqual([1, 0]);
    expect(news(g).at(-1)).toMatch(new RegExp(`^Home again: the crew of ${h.name} \\(${h.row![5]} operations flown\\)\\. Agent .* has brought them out of Rotterdam, and the crew flies again with what it has learned\\.$`));
  });

  it('a crew whose group is gone teaches at the schools, and men in ground that is freed are home at once', () => {
    const g = opened(), a = plant(g), f = group(g);
    ESCAPE.take = 1; ESCAPE.most = 1;
    openLine(g, 'UK', a.id);
    muster(g, f);
    for (const b of f.bombers!.on) b[5] = 9;
    raid(g);
    expect(hiddenBy(g)).toHaveLength(1);
    g.airFleets.splice(g.airFleets.indexOf(f), 1);
    g.byName['Rotterdam'].ctrl = 'UK';
    const school = crewsHome(g, 'UK').school;
    linesMonth(g, 'UK');
    expect(hiddenBy(g)).toEqual([]);
    expect(crewsHome(g, 'UK').school).toBe(school + 1);
    expect(news(g).at(-1)).toMatch(/^Our side holds Rotterdam now, and the men hidden there are free: .* now teaching at the schools are back\.$/);
  });

  it('the agent caught, everyone still hidden is taken with it', () => {
    const g = opened(), a = plant(g);
    ESCAPE.take = 1;
    openLine(g, 'UK', a.id);
    raid(g);
    const n = hiddenBy(g).length;
    expect(n).toBeGreaterThan(1);
    delete g.flags['sw:double'];
    ESCAPE.risk = 5; // surely caught: caughtChance tops out at 95%
    let said = '';
    for (let k = 0; k < 6 && !said; k++) { g.seed++; intelTick(g, 'UK'); said = g.intel.notes.find((x) => /safe houses/.test(x.text))?.text ?? ''; }
    expect(said).toMatch(/is caught at Rotterdam by German counter-intelligence.*The police have the safe houses too: the crew of .* are taken prisoner\./);
    expect(hiddenBy(g)).toEqual([]);
    expect(g.intel.escape!.taken[0]).toBe(n);
    expect(g.intel.escape!.home).toEqual([0, 0]);
  });

  it('a line whose agent the enemy has turned sends nobody home: the men never arrive', () => {
    const g = opened(), a = plant(g);
    ESCAPE.take = 1;
    openLine(g, 'UK', a.id);
    raid(g);
    a.turned = g.turn; a.turnedFor = 'GER';
    // The page says nothing of it.
    expect(escapeView(g)!.lines[0].hidden.length).toBeGreaterThan(0);
    g.turn += ESCAPE.months;
    linesMonth(g, 'UK');
    expect(hiddenBy(g)).toEqual([]);
    expect(g.intel.escape!.home).toEqual([0, 0]);
    expect(news(g).at(-1)).toMatch(/^Nothing more is heard of the crew of .* They should have been here by now\.$/);
    // Nor do they where the agent has since come home, or our side has taken the ground.
    raid(g);
    expect(hiddenBy(g).length).toBeGreaterThan(0);
    linesMonth(g, 'UK');
    g.intel.agents.length = 0;
    g.byName['Rotterdam'].ctrl = 'UK';
    linesMonth(g, 'UK');
    expect(hiddenBy(g)).toEqual([]);
    expect(g.intel.escape!.home).toEqual([0, 0]);
    expect(news(g).at(-1)).toMatch(/^Our side holds Rotterdam now, but the crew of .* cannot be found\.$/);
  });

  it('pilots of one group due home together share a line on the page; crews keep their own', () => {
    const g = opened(), a = plant(g);
    openLine(g, 'UK', a.id);
    const man = (id: number, over: Partial<HiddenMen>): HiddenMen => ({ id, agent: a.id, by: a.name, reg: a.reg, fleet: 0, unit: 'No. 9 Group', kind: 'pilot', from: g.turn, due: g.turn + 2, name: '', over: 0, ...over });
    g.intel.escape ??= { hidden: [], next: 1, home: [0, 0], taken: [0, 0] };
    g.intel.escape.hidden = [man(901, {}), man(902, {}), man(903, { unit: 'No. 12 Group' }), man(904, { due: g.turn + 1 })];
    const rows = escapeView(g)!.lines[0].hidden;
    expect(rows.map((x) => [x.text, x.men])).toEqual([['A fighter pilot of No. 9 Group', 1], ['Two fighter pilots of No. 9 Group', 2], ['A fighter pilot of No. 12 Group', 1]]);
  });
});
