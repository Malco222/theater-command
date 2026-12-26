// Help for threatened colonies (release 2; the computer opponent thread's find of 25 December 2026: Japan crossed Burma
// into India while Britain's army of the Nile stood idle in Libya, since no computer country ships an army to its own
// ground overseas except Britain to Egypt). src/campaign/colonyhelp.ts, ai.ts helpColonies, data/campaign/
// colonyhelp.json, behind g.flags.colonyhelp. The gate: off, nothing is read and nothing written. On, a staff ships
// corps that fight and that it can spare to the harbour behind a front overseas that is short of men, infantry first,
// within a share of the month's ships, and nothing else. It must not fire where no enemy comes by land, where the men
// who fight there are enough, where home or the army overseas would fall under its guard, from a front that has
// nothing over its own need, from the quay of a landing, where the way is too dangerous, nor for the player's
// country. The states are set by hand on the first day's chart of the whole world; months are played, no war.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });

import { afterEach, describe, expect, it } from 'vitest';
import { COLONYHELP, colonyHelpHelp, colonyHelpOn, colonyHelpWatch, frontsOf, keptAt, keptCorps, pleasOf, setColonyHelp, spareFor, type Plea } from '../src/campaign/colonyhelp';
import { addCorps, atWar, createGame, declareWar } from '../src/campaign/game';
import { homeland } from '../src/campaign/middleeast';
import { saveGame } from '../src/campaign/save';
import { characterOf, homeGuard, startOpen } from '../src/campaign/staff';
import { staffEye } from '../src/campaign/staffknows';
import { stepAI } from '../src/campaign/turn';
import type { Corps, Game } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
type Told = Parameters<NonNullable<typeof colonyHelpWatch.tell>>[0];

let made = 0;
/** A fresh field corps of a country set down in a province, free to move. */
const put = (g: Game, nat: string, at: string, divs = 2, kind = 'inf'): Corps => {
  const c = addCorps(g, nat, `colony test ${++made}`, kind as Corps['kind'], divs, at, {});
  c.hold = false;
  return c;
};
const pleas = (g: Game, nat = 'UK'): Plea[] => pleasOf(g, nat, staffEye(g, nat, characterOf(g, nat)));
const fronts = (g: Game, nat = 'UK'): Plea[] => frontsOf(g, nat, staffEye(g, nat, characterOf(g, nat)));
const kept = (g: Game, nat = 'UK'): Set<number> => keptCorps(g, nat, staffEye(g, nat, characterOf(g, nat)));
/** One country's month, and what the rule did in it. */
const month = (g: Game, nat = 'UK'): Told[] => {
  const told: Told[] = [];
  colonyHelpWatch.tell = (e) => { told.push(e); };
  g.week = 0;
  g.phase = g.order.indexOf(nat);
  stepAI(g);
  colonyHelpWatch.tell = null;
  return told;
};
const sent = (told: Told[]): Told[] => told.filter((e) => e.what === 'sent');
const atHome = (g: Game): Corps[] => g.corps.filter((c) => c.nat === 'UK' && !c.dead && !c.hold && c.kind !== 'fort' && c.kind !== 'eng' && homeland(g.regions[c.reg], 'UK'));

/**
 * The first day's chart of the whole world, Japan at war with Britain and 'foe' of its divisions at Rangoon, which it has
 * just taken; 'home' fresh corps of two divisions in London and nobody but the garrisons in the way.
 */
const burma = (on: boolean, foe = 4, home = 4, seat: string | null = null): Game => {
  made = 0;
  const g = startOpen(createGame(3, seat)), t = g.turn;
  if (!atWar(g, 'JAP', 'UK')) declareWar(g, 'JAP', 'UK');
  g.turn = t;
  const at = g.byName.Rangoon;
  for (const u of at.units) u.dead = true;
  at.units = [];
  g.corps = g.corps.filter((c) => !c.dead);
  at.ctrl = 'JAP';
  for (let d = foe; d > 0; d -= 2) put(g, 'JAP', 'Rangoon', Math.min(2, d));
  for (let k = 0; k < home; k++) put(g, 'UK', 'London');
  if (on) expect(setColonyHelp(g, true)).toBe(true);
  return g;
};

const table = { ...COLONYHELP };
afterEach(() => { colonyHelpWatch.tell = null; Object.assign(COLONYHELP, table); });

describe('Help for threatened colonies: where the help is needed', () => {
  it('a front is short where the enemy stands on lost ground beside it, and is served from the harbours behind it, the nearest to him first', () => {
    const g = burma(true), p = pleas(g)[0];
    expect(p.threat).toBeGreaterThanOrEqual(4);
    expect(p.short).toBeCloseTo(COLONYHELP.back * p.threat - p.held - p.coming, 6);
    expect(p.ports.every((r) => r.port && r.ctrl === 'UK' && p.ground.has(r.id))).toBe(true);
    const names = p.ports.map((r) => r.name);
    expect(names).toContain('Calcutta');
    expect(names.indexOf('Calcutta')).toBeLessThan(names.indexOf('Bombay'));
  });

  it('no enemy by land, no plea; and none where the men there are enough', () => {
    const quiet = burma(true);
    for (const u of quiet.byName.Rangoon.units) u.dead = true;
    quiet.corps = quiet.corps.filter((c) => !c.dead);
    quiet.byName.Rangoon.units = [];
    quiet.byName.Rangoon.ctrl = 'UK';
    expect(pleas(quiet)).toEqual([]);
    expect(month(quiet)).toEqual([]);
    const held = burma(true);
    for (let k = 0; k < 8; k++) put(held, 'UK', k % 2 ? 'Prome' : 'Akyab');
    expect(pleas(held)).toEqual([]);
    expect(month(held)).toEqual([]);
  });

  it('ground he has taken is won back by corps free to march: a garrison told to hold, guns and engineers are not counted', () => {
    const g = burma(true), before = pleas(g)[0];
    expect(before.taken).toBe(true);
    const still = put(g, 'UK', 'Akyab');
    still.hold = true;
    put(g, 'UK', 'Akyab', 2, 'art');
    put(g, 'UK', 'Akyab', 2, 'eng');
    expect(pleas(g)[0].held).toBeCloseTo(before.held, 6);
    const free = put(g, 'UK', 'Akyab');
    expect(pleas(g)[0].held).toBeCloseTo(before.held + free.divs * free.str, 6);
    // Where he has taken nothing yet, the garrison counts with the rest.
    const h = burma(true);
    h.byName.Rangoon.owner = 'JAP';
    const whole = fronts(h).find((p) => p.ground.has(h.byName.Calcutta.id))!;
    expect(whole.taken).toBe(false);
    const stays = put(h, 'UK', 'Akyab');
    stays.hold = true;
    expect(fronts(h).find((p) => p.ground.has(h.byName.Calcutta.id))!.held).toBeCloseTo(whole.held + stays.divs * stays.str, 6);
  });

  it('a front that has men enough is a front still, with nought or less wanting', () => {
    const g = burma(true);
    for (let k = 0; k < 8; k++) put(g, 'UK', k % 2 ? 'Prome' : 'Akyab');
    expect(pleas(g)).toEqual([]);
    const all = fronts(g);
    expect(all.length).toBeGreaterThan(0);
    expect(all[0].short).toBeLessThanOrEqual(0);
    expect(all[0].ground.has(g.byName.Calcutta.id)).toBe(true);
  });

  it('corps on their way there are counted', () => {
    const g = burma(true), before = pleas(g)[0], c = g.corps.find((x) => x.nat === 'UK' && x.name === 'colony test 3')!;
    c.sail = g.byName.Calcutta.id;
    const after = pleas(g)[0];
    expect(after.coming).toBeCloseTo(c.divs * c.str, 6);
    expect(after.short).toBeCloseTo(before.short - c.divs * c.str, 6);
  });
});

describe('Help for threatened colonies: who goes', () => {
  it('off, nobody sails; on, field corps leave England for the front', () => {
    const off = burma(false), on = burma(true);
    expect(month(off)).toEqual([]);
    const told = sent(month(on));
    expect(told.length).toBeGreaterThan(0);
    expect(told.every((e) => e.nat === 'UK')).toBe(true);
    for (const e of told) {
      const c = on.corps.find((x) => x.name === e.corps)!;
      expect(c.sail !== undefined || on.regions[c.reg].name === e.to).toBe(true);
    }
    expect(off.corps.filter((c) => c.nat === 'UK' && c.sail !== undefined && c.name.startsWith('colony test'))).toEqual([]);
  });

  it('home keeps what covers a landing: with as many corps as its guard nobody leaves it', () => {
    const g = burma(true, 4, 0), guard = homeGuard(g, 'UK');
    while (atHome(g).length < guard) put(g, 'UK', 'London');
    const names = new Set(atHome(g).map((c) => c.name));
    expect(sent(month(g)).filter((e) => names.has(e.corps!))).toEqual([]);
    const more = burma(true, 8, 0);
    while (atHome(more).length < guard + 1) put(more, 'UK', 'London');
    const home = new Set(atHome(more).map((c) => c.name));
    expect(sent(month(more)).filter((e) => home.has(e.corps!))).toHaveLength(1);
  });

  it('no more than its share of the month\'s ships, and infantry before tanks', () => {
    const g = burma(true, 12, 0);
    for (let k = 0; k < 3; k++) put(g, 'UK', 'London', 1, 'arm');
    for (let k = 0; k < 6; k++) put(g, 'UK', 'London');
    const told = sent(month(g));
    expect(told).toHaveLength(Math.max(1, Math.floor(COLONYHELP.share * g.nations.UK.sealift)));
    expect(told.every((e) => g.corps.find((c) => c.name === e.corps)!.kind === 'inf')).toBe(true);
  });

  it('nobody sails by a way more dangerous than the table allows', () => {
    const g = burma(true);
    COLONYHELP.risk = -1;
    expect(sent(month(g))).toEqual([]);
  });

  it('a corps under the table\'s strength stays, and so does one the plan holds', () => {
    const g = burma(true);
    for (const c of g.corps) if (c.nat === 'UK' && c.name.startsWith('colony test')) c.str = COLONYHELP.fit / 2;
    const h = burma(true);
    for (const c of h.corps) if (c.nat === 'UK' && c.name.startsWith('colony test')) c.hold = true;
    for (const x of [g, h]) expect(sent(month(x)).map((e) => e.corps!).filter((n) => n.startsWith('colony test'))).toEqual([]);
  });

  it('an army overseas with nobody left to fight gives what stands above its guard, and nothing beside an enemy it must cover', () => {
    const g = burma(true, 8, 0), egypt = new Set(['Alexandria', 'Cairo', 'Mersa Matruh', 'Port Said'].map((n) => g.byName[n]?.id).filter((i): i is number => i !== undefined));
    const eye = staffEye(g, 'UK', characterOf(g, 'UK')), before = spareFor(g, 'UK', eye, egypt);
    put(g, 'UK', 'Alexandria', 3);
    expect(spareFor(g, 'UK', eye, egypt)).toBeCloseTo(before + 3, 6);
    for (let k = 0; k < 4; k++) put(g, 'UK', 'Alexandria', 1);
    const told = sent(month(g));
    expect(told.some((e) => e.from === 'Alexandria')).toBe(true);
    // The same army with a strong enemy beside it keeps its men.
    const h = burma(true, 8, 0), t = h.turn;
    if (!atWar(h, 'ITA', 'UK')) declareWar(h, 'ITA', 'UK');
    h.turn = t;
    put(h, 'UK', 'Alexandria', 3);
    for (let k = 0; k < 4; k++) put(h, 'UK', 'Alexandria', 1);
    const west = h.byName['Mersa Matruh'];
    for (const u of west.units) u.dead = true;
    west.units = [];
    h.corps = h.corps.filter((c) => !c.dead);
    west.ctrl = 'ITA';
    for (let k = 0; k < 6; k++) put(h, 'ITA', 'Mersa Matruh', 2);
    expect(sent(month(h)).filter((e) => e.from === 'Alexandria')).toEqual([]);
  });

  it('corps that fight and no others: guns and engineers stay', () => {
    const g = burma(true, 12, 0);
    for (let k = 0; k < 3; k++) put(g, 'UK', 'London', 2, 'art');
    for (let k = 0; k < 3; k++) put(g, 'UK', 'London', 2, 'eng');
    for (let k = 0; k < 6; k++) put(g, 'UK', 'London');
    const told = sent(month(g));
    expect(told.length).toBeGreaterThan(0);
    expect(told.every((e) => ['inf', 'mot', 'arm', 'mech', 'cav', 'mtn'].includes(g.corps.find((c) => c.name === e.corps)!.kind))).toBe(true);
    expect(g.corps.filter((c) => c.nat === 'UK' && (c.kind === 'art' || c.kind === 'eng') && c.sail !== undefined)).toEqual([]);
  });

  it('a front gives only what it has over its own need, and a front that is short gives nothing', () => {
    // Egypt with one Italian division at its gate: what stands there above twice that goes to India, and no more.
    const egypt = (foe: number, ours: number): { g: Game; told: Told[]; front: Plea } => {
      const g = burma(true, 12, 0), t = g.turn;
      if (!atWar(g, 'ITA', 'UK')) declareWar(g, 'ITA', 'UK');
      g.turn = t;
      const west = g.byName['Mersa Matruh'];
      for (const u of west.units) u.dead = true;
      west.units = [];
      g.corps = g.corps.filter((c) => !c.dead);
      west.ctrl = 'ITA';
      for (let d = foe; d > 0; d -= 2) put(g, 'ITA', 'Mersa Matruh', Math.min(2, d));
      for (let k = 0; k < ours; k++) put(g, 'UK', 'Port Said', 1);
      const front = fronts(g).find((p) => p.ground.has(g.byName['Port Said'].id))!;
      const all = month(g);
      return { g, told: sent(all), front };
    };
    const rich = egypt(1, 30);
    expect(rich.front.short).toBeLessThan(0);
    const gave = rich.told.filter((e) => e.from === 'Port Said');
    expect(gave.length).toBeGreaterThan(0);
    expect(gave.length).toBeLessThanOrEqual(Math.floor(-rich.front.short));
    const poor = egypt(12, 8);
    expect(poor.front.short).toBeGreaterThan(0);
    expect(poor.told.filter((e) => e.from === 'Port Said')).toEqual([]);
  });

  it('a corps it ships carries the month it sailed, and no landing elsewhere may take it while its front needs it', () => {
    const g = burma(true), t = g.turn;
    const told = sent(month(g));
    expect(told.length).toBeGreaterThan(0);
    const gone = told.map((e) => g.corps.find((x) => x.name === e.corps)!);
    for (const c of gone) expect(g.flags[`ch:${c.id}`]).toBe(t);
    expect([...kept(g)].sort()).toEqual(gone.map((c) => c.id).sort());
    // (Ashore on the front's ground it is kept as it was at sea, and where it stands is no quay for a landing elsewhere.)
    const port = fronts(g)[0].ports[0], c = put(g, 'UK', port.name);
    expect(kept(g).has(c.id)).toBe(false);
    g.flags[`ch:${c.id}`] = g.turn;
    expect(kept(g).has(c.id)).toBe(true);
    expect(keptAt(g, 'UK', staffEye(g, 'UK', characterOf(g, 'UK'))).has(port.id)).toBe(true);
  });

  it('it is kept no longer than the table\'s months, nor once its front is mended; and nobody it did not ship is kept', () => {
    const g = burma(true);
    const port = fronts(g)[0].ports[0], c = put(g, 'UK', port.name), other = put(g, 'UK', port.name);
    g.flags[`ch:${c.id}`] = g.turn;
    expect([...kept(g)]).toEqual([c.id]);
    expect(kept(g).has(other.id)).toBe(false);
    // The months are over: free, and the month's tidying strikes the note.
    g.flags[`ch:${c.id}`] = g.turn - COLONYHELP.keep;
    expect(kept(g).size).toBe(0);
    month(g);
    expect(g.flags[`ch:${c.id}`]).toBeUndefined();
    // The front mended: Rangoon ours again and nobody of his in sight.
    const h = burma(true), q = fronts(h)[0].ports[0], d = put(h, 'UK', q.name);
    h.flags[`ch:${d.id}`] = h.turn;
    expect(kept(h).has(d.id)).toBe(true);
    for (const u of h.byName.Rangoon.units) u.dead = true;
    h.byName.Rangoon.units = [];
    h.corps = h.corps.filter((x) => !x.dead);
    h.byName.Rangoon.ctrl = 'UK';
    expect(kept(h).size).toBe(0);
    // And with the switch off the note, if one is left, is read by nobody.
    expect(keptCorps(burma(false), 'UK', null).size).toBe(0);
  });

  it('the player\'s own army is the player\'s to send', () => {
    const g = burma(true, 4, 4, 'UK');
    expect(month(g)).toEqual([]);
    expect(g.corps.filter((c) => c.nat === 'UK' && c.sail !== undefined)).toEqual([]);
  });

  it('the rule writes nothing of its own: with nobody to help a save differs by the switch alone', () => {
    const play = (on: boolean): Game => { const g = burma(on, 0); g.byName.Rangoon.ctrl = 'UK'; month(g); return g; };
    const off = play(false), on = play(true);
    expect(saveGame(on)).not.toBe(saveGame(off));
    delete on.flags.colonyhelp;
    expect(saveGame(on)).toBe(saveGame(off));
  });
});

describe('Help for threatened colonies: the switch', () => {
  it('only a campaign of free play has it', () => {
    const g = createGame(3, null);
    delete g.flags.open;
    expect(setColonyHelp(g, true)).toBe(false);
    expect(g.flags.colonyhelp).toBeUndefined();
    const o = startOpen(createGame(3, null));
    expect(setColonyHelp(o, true)).toBe(true);
    expect(colonyHelpOn(o)).toBe(true);
    expect(colonyHelpHelp(o)).toMatch(/^Help for threatened colonies/);
    expect(setColonyHelp(o, false)).toBe(true);
    expect('colonyhelp' in o.flags).toBe(false);
    expect(colonyHelpHelp(o)).toMatch(/Only Britain sends an army/);
  });

  it('the act switches it, the view says so, and the war goes on', () => {
    const tc = TC();
    tc.start({ human: 'UK', view: 'grand', seed: 3, world: true });
    expect(tc.view().colonyhelp).toBe(false);
    const on = tc.act('colonyhelprule:on');
    expect(on.ok).toBe(true);
    expect(tc.view().colonyhelp).toBe(true);
    expect(tc.act('colonyhelprule:off').ok).toBe(true);
    expect(tc.view().colonyhelp).toBe(false);
  });

  it('the ship row is there, with its Options row, its handler, its shelf and its view field', () => {
    const root = 'unreal/TheaterCommand/Source/TheaterCommand/';
    expect(readFileSync(`${root}Release2Ship.cpp`, 'utf8')).toMatch(/\{ TEXT\("colonyhelp"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("colonyhelprule"\), (true|false),/);
    const pc = readFileSync(`${root}Campaign/CampaignPlayerController.cpp`, 'utf8');
    expect(pc).toContain('Add(TEXT("colonyhelprule"), TEXT("Help for threatened colonies")');
    expect(pc).toContain('else if (Id == TEXT("colonyhelprule"))');
    expect(pc).toContain('Now.bColonyHelp ? TEXT("ON") : TEXT("OFF"), Now.bColonyHelp');
    expect(readFileSync(`${root}Campaign/CampaignView.h`, 'utf8')).toContain('bool bColonyHelp = false;');
    expect(readFileSync(`${root}Campaign/CampaignSession.cpp`, 'utf8')).toContain('TryGetBoolField(TEXT("colonyhelp"), Out.bColonyHelp)');
    expect(readFileSync(`${root}Campaign/CampaignOptionShelves.h`, 'utf8')).toContain('{ TEXT("colonyhelprule"), TEXT("rivals") }');
    expect(readFileSync('unreal/TheaterCommand/Rules/campaign-bridge.ts', 'utf8')).toContain('colonyhelprule: (s) => setColonyHelp(s, true),');
  });
});
