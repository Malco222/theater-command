// The enemy's spies serve his general (release 2; Brian, 15 December 2026 13:54Z, "do all 3": the computer opponent
// plans like a general with what December added; piece 2 of five). src/campaign/spystaff.ts,
// data/campaign/spystaff.json, behind the switch g.flags.staffSpies. The gate: off, no agent is sent for a staff, the
// watchers are drawn as before, nobody arms partisans against the player and a prisoner at war is in danger; on, a
// staff's main effort against ground the player holds gets one agent behind its sector (the railway on his home
// ground, rifles for the partisans in ground he occupies, by his own rule and price), the service's watchers go to
// the sector, and a country does not shoot a prisoner it could trade. His own staff is told nothing of it. The 3D
// game's switch, ship row and Options row name the same thing.
import { describe, expect, it } from 'vitest';
import { SPYSTAFF, armedAgainst, armedAgainstPlaces, effortsOn, massedOn, sectorsOn, setStaffSpies, spyWatch, staffAgent, staffHelp, staffSpiesOn, staffWeighs } from '../src/campaign/spystaff';
import { INTEL, intelTick, spyRoom, watchOdds } from '../src/campaign/intel';
import { SPYOPS, opsMonth, partisansArmed, setArmsRule, setSwapRule } from '../src/campaign/spyops';
import { partisansAt } from '../src/campaign/columns';
import { cutRail, onNet, railCut } from '../src/campaign/rails';
import { allied, atWar, createGame, declareWar, relocate } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Agent, FoeAgent, Game, Region } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const LEAD = INTEL.secret.hunters.lead;

/** A grand campaign the player leads, his first month open, at war with the enemy, whose service is at work. */
function opened(me: string, foe: string, on = true, seed = 3): Game {
  const g = startOpen(createGame(seed, me));
  if (on) setStaffSpies(g, true);
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  if (!atWar(g, me, foe)) declareWar(g, foe, me);
  g.flags.spyfrom = g.turn - 24;
  // No guard of his own stands in the way, and no agent of the enemy's is on his ground yet.
  g.intel.agents = g.intel.agents.filter((a) => a.nat !== me);
  g.intel.foes = [];
  return g;
}
const clone = (g: Game): Game => loadGame(saveGame(g))!;
/** The enemy staff names a main effort against this province, this month, for a season. */
function effort(g: Game, foe: string, target: number, months = 3): void {
  g.flags[`st:eff:${foe}`] = target + 1;
  g.flags[`st:eff0:${foe}`] = target + 1;
  g.flags[`st:effAt:${foe}`] = g.turn;
  g.flags[`st:effTo:${foe}`] = g.turn + months;
  g.flags[`st:effE:${foe}`] = Object.keys(g.nations).indexOf(g.regions[target].ctrl) + 1;
}
/** The player's own side's ground within the rule's depth of the province, the province among it. */
function behind(g: Game, me: string, target: number): Set<number> {
  const out = new Set([target]);
  let ring = [target];
  for (let d = 0; d < SPYSTAFF.depth; d++) {
    const next: number[] = [];
    for (const i of ring) for (const j of g.regions[i].nb) {
      const c = g.regions[j].ctrl;
      if (!out.has(j) && c && (c === me || allied(g, c, me))) { out.add(j); next.push(j); }
    }
    ring = next;
  }
  return out;
}
/** A province of the player's home ground on the railway, beside ground the enemy holds. */
function homeFront(g: Game, me: string, foe: string, not: number[] = [], any = false): Region {
  const r = g.regions.find((x) => x.ctrl === me && (any || (x.owner === me && !x.overseas && onNet(x.id))) && !not.includes(x.id) && x.nb.some((j) => g.regions[j].ctrl === foe));
  expect(r, 'a home province on the front, on the railway').toBeDefined();
  return r!;
}
/** What the services did for their staffs while `run` ran. */
function heard<T>(run: () => T): { out: T; told: { what: string; nat: string; reg: number; kind?: string }[] } {
  const told: { what: string; nat: string; reg: number; kind?: string }[] = [];
  spyWatch.tell = (e) => told.push(e);
  try { return { out: run(), told }; } finally { spyWatch.tell = null; }
}
const staffs = (g: Game): FoeAgent[] => (g.intel.foes ?? []).filter((f) => f.kind !== 'watch');

describe('the switch', () => {
  it('is kept with the campaign, and only the grand campaign has it', () => {
    const g = opened('FRA', 'GER', false);
    expect(staffSpiesOn(g)).toBe(false);
    expect(g.flags.staffSpies).toBeUndefined();
    expect(setStaffSpies(g, true)).toBe(true);
    expect(staffSpiesOn(clone(g))).toBe(true);
    expect(setStaffSpies(g, false)).toBe(true);
    expect(g.flags.staffSpies).toBeUndefined();
    const small = createGame(3, 'FRA');
    expect(setStaffSpies(small, true)).toBe(false);
    expect(staffSpiesOn(small)).toBe(false);
  });

  it('off, a staff\'s main effort brings no agent, moves no watcher and tells the page nothing', () => {
    const g = opened('FRA', 'GER', false);
    const t = homeFront(g, 'FRA', 'GER');
    const a = homeFront(g, 'FRA', 'GER', [t.id]);
    effort(g, 'GER', t.id);
    g.intel.foes = [{ id: 901, nat: 'GER', reg: a.id, kind: 'watch', strike: g.turn - 1 }];
    const twin = clone(g);
    delete twin.flags['st:eff:GER'];
    const { told } = heard(() => { intelTick(g, 'FRA'); intelTick(twin, 'FRA'); });
    expect(told).toEqual([]);
    expect(g.intel.foes).toEqual(twin.intel.foes);
    expect(Object.keys(g.flags).filter((k) => k.startsWith('ss:') || k.startsWith('armsv:'))).toEqual([]);
    expect(spyRoom(g, 'FRA')!.staffHelp).toBeUndefined();
    expect(staffAgent(g, 'FRA', 'GER', LEAD)).toBeNull();
  });
});

describe('his agent behind the sector', () => {
  it('counts only a living enemy\'s efforts against ground the player holds', () => {
    const g = opened('FRA', 'GER');
    const t = homeFront(g, 'FRA', 'GER');
    expect(effortsOn(g, 'FRA', 'GER')).toEqual([]);
    effort(g, 'GER', t.id);
    expect(effortsOn(g, 'FRA', 'GER').map((e) => e.target)).toEqual([t.id]);
    // Aimed at somebody else's ground, it is no business of the service working against him.
    const other = g.regions.find((r) => r.ctrl !== 'FRA' && r.ctrl !== 'GER' && !!r.ctrl)!;
    effort(g, 'GER', other.id);
    expect(effortsOn(g, 'FRA', 'GER')).toEqual([]);
    effort(g, 'GER', t.id);
    g.flags['st:effTo:GER'] = g.turn - 1;
    expect(effortsOn(g, 'FRA', 'GER')).toEqual([]);
  });

  it('on his home ground a saboteur lands for the railway behind the target, once for each effort, and cuts it when its month comes', () => {
    const g = opened('FRA', 'GER');
    const t = homeFront(g, 'FRA', 'GER');
    effort(g, 'GER', t.id);
    const off = clone(g);
    setStaffSpies(off, false);
    const { told } = heard(() => intelTick(g, 'FRA'));
    intelTick(off, 'FRA');
    const mine = staffs(g).filter((f) => !staffs(off).some((x) => x.id === f.id && x.reg === f.reg));
    expect(staffs(g).length).toBe(staffs(off).length + 1);
    const f = staffs(g)[staffs(g).length - 1];
    expect(mine).toContain(f);
    expect(told.filter((e) => e.what === 'agent')).toEqual([{ what: 'agent', nat: 'GER', reg: f.reg, kind: 'rail' }]);
    expect(f.nat).toBe('GER');
    expect(f.kind).toBe('rail');
    expect(f.strike).toBe(g.turn + LEAD);
    expect(behind(g, 'FRA', t.id).has(f.reg)).toBe(true);
    const r = g.regions[f.reg];
    expect(r.ctrl === 'FRA' && r.owner === 'FRA' && onNet(r.id) && !railCut(g, r.id)).toBe(true);
    // One for each effort: the next month brings no second one for it.
    const n = staffs(g).length;
    expect(staffAgent(g, 'FRA', 'GER', LEAD)).toBeNull();
    expect(heard(() => intelTick(g, 'FRA')).told.filter((e) => e.what === 'agent')).toEqual([]);
    expect(staffs(g).filter((x) => x.kind === 'rail' && behind(g, 'FRA', t.id).has(x.reg)).length).toBeLessThanOrEqual(n);
    // Its month: the line is cut, and he is told whose agents the police blame.
    g.intel.foes = [f];
    g.turn = f.strike;
    const news = g.headlines.length;
    intelTick(g, 'FRA');
    expect(railCut(g, f.reg)).toBe(true);
    expect(g.headlines.slice(news).some((x) => /Saboteurs blow the railway/.test(x.text) && /German agents/.test(x.text))).toBe(true);
  });

  it('is not sent for an effort with too little time left to run, nor where every line behind the sector is already cut', () => {
    const g = opened('FRA', 'GER');
    const t = homeFront(g, 'FRA', 'GER');
    effort(g, 'GER', t.id, LEAD - 1);
    expect(staffAgent(g, 'FRA', 'GER', LEAD)).toBeNull();
    effort(g, 'GER', t.id, LEAD);
    expect(staffAgent(g, 'FRA', 'GER', LEAD)).not.toBeNull();
    for (const id of behind(g, 'FRA', t.id)) cutRail(g, id);
    expect(staffAgent(g, 'FRA', 'GER', LEAD)).toBeNull();
  });

  it('his hunters find it and his page explains it', () => {
    const g = opened('FRA', 'GER');
    const t = homeFront(g, 'FRA', 'GER');
    effort(g, 'GER', t.id);
    intelTick(g, 'FRA');
    const f = staffs(g)[staffs(g).length - 1];
    f.found = g.turn;
    const room = spyRoom(g, 'FRA')!;
    expect(room.found!.some((x) => x.id === f.id)).toBe(true);
    expect(room.staffHelp).toMatch(/warning of where the blow will fall/);
    expect(staffHelp(g)).toBe(room.staffHelp);
  });
});

describe('a general offensive', () => {
  /** Germany's general offensive against the player is under way, with this many of its divisions beside the province. */
  function pressed(g: Game, me: string, t: Region, divs: number): void {
    g.flags[`st:on:GER:${me}`] = g.turn;
    const door = g.regions[t.nb.find((j) => g.regions[j].ctrl === 'GER')!];
    // Nothing of Germany's stands beside his line but what is set down here.
    const rear = g.regions[g.nations.GER.capital];
    for (const c of g.corps) if (c.nat === 'GER' && !c.dead && c.town === undefined && c.reg >= 0 && c.reg !== rear.id && g.regions[c.reg].nb.some((j) => g.regions[j].ctrl === me)) relocate(g, c, rear);
    let have = 0;
    for (const c of g.corps) {
      if (have >= divs) break;
      if (c.nat !== 'GER' || c.dead || c.kind !== 'inf' || c.town !== undefined || c.reg === door.id) continue;
      relocate(g, c, door);
      if (c.town !== undefined || c.reg !== door.id) continue;
      c.divs = Math.min(c.divs, divs - have);
      have += c.divs;
    }
    expect(have, 'German divisions set down beside the province').toBe(divs);
  }

  it('the sector is the province of his that most of the enemy\'s divisions stand beside, with enough of them and an offensive under way', () => {
    const g = opened('FRA', 'GER');
    const t = homeFront(g, 'FRA', 'GER');
    pressed(g, 'FRA', t, SPYSTAFF.mass);
    const m = massedOn(g, 'FRA', 'GER');
    expect(m).not.toBeNull();
    expect(m!.divs).toBeGreaterThanOrEqual(SPYSTAFF.mass);
    expect(g.regions[m!.target].ctrl).toBe('FRA');
    expect(sectorsOn(g, 'FRA', 'GER').map((x) => [x.target, x.effort])).toEqual([[m!.target, null]]);
    // No offensive under way, no sector: troops standing on a quiet border are not a blow.
    delete g.flags['st:on:GER:FRA'];
    expect(massedOn(g, 'FRA', 'GER')).toBeNull();
    // Too few of them, no sector.
    const few = opened('FRA', 'GER');
    pressed(few, 'FRA', homeFront(few, 'FRA', 'GER'), SPYSTAFF.mass - 1);
    expect(massedOn(few, 'FRA', 'GER')).toBeNull();
    // A named effort comes first, and its own target is not listed twice.
    g.flags['st:on:GER:FRA'] = g.turn;
    effort(g, 'GER', m!.target);
    expect(sectorsOn(g, 'FRA', 'GER').length).toBe(1);
    expect(sectorsOn(g, 'FRA', 'GER')[0].effort).not.toBeNull();
  });

  it('gets an agent behind its sector, and the next no sooner than the rule\'s months later', () => {
    const g = opened('FRA', 'GER');
    const t = homeFront(g, 'FRA', 'GER');
    pressed(g, 'FRA', t, SPYSTAFF.mass + 2);
    const sector = massedOn(g, 'FRA', 'GER')!.target;
    const first = heard(() => intelTick(g, 'FRA')).told.filter((e) => e.what === 'agent');
    expect(first.length).toBe(1);
    expect(first[0].nat).toBe('GER');
    expect(first[0].kind).toBe('rail');
    expect(behind(g, 'FRA', sector).has(first[0].reg)).toBe(true);
    for (let k = 1; k < SPYSTAFF.every; k++) {
      g.turn++;
      g.intel.foes = [];
      g.flags['st:on:GER:FRA'] = g.turn;
      expect(heard(() => intelTick(g, 'FRA')).told.filter((e) => e.what === 'agent'), `month ${k}`).toEqual([]);
    }
    g.turn++;
    g.intel.foes = [];
    expect(heard(() => intelTick(g, 'FRA')).told.filter((e) => e.what === 'agent').length).toBe(1);
  });

  it('with the switch off it gets none', () => {
    const g = opened('FRA', 'GER', false);
    pressed(g, 'FRA', homeFront(g, 'FRA', 'GER'), SPYSTAFF.mass + 2);
    const twin = clone(g);
    delete twin.flags['st:on:GER:FRA'];
    expect(heard(() => { intelTick(g, 'FRA'); intelTick(twin, 'FRA'); }).told).toEqual([]);
    expect(g.intel.foes).toEqual(twin.intel.foes);
  });
});

describe('rifles for the partisans, against the player', () => {
  /** Germany, the player, holds a Polish province by conquest; Poland fights on and its service is at work. */
  function occupiedGame(on = true): { g: Game; p: Region } {
    const g = opened('GER', 'POL', on);
    setArmsRule(g, true);
    g.flags.columns = 1;
    g.flags['sw:all'] = 1;
    const p = g.regions.find((r) => r.ctrl === 'POL' && r.owner === 'POL' && r.id !== g.nations.POL.capital && r.nb.some((j) => g.regions[j].ctrl === 'GER'))!;
    expect(p, 'a Polish province on the German border').toBeDefined();
    const back = g.regions[g.nations.POL.capital];
    for (const u of [...p.units]) if (u.nat !== 'GER') relocate(g, u, back);
    p.ctrl = 'GER';
    p.since = g.turn - 24;
    g.nations.POL.pp = 20;
    // Every line on German home ground behind it is cut already, so the rifles are the only thing to send.
    for (const id of behind(g, 'GER', p.id)) if (g.regions[id].owner === 'GER') cutRail(g, id);
    effort(g, 'POL', p.id);
    return { g, p };
  }

  it('in ground he occupies the agent meets the partisans, and the rifles come by his own rule and price', () => {
    const { g, p } = occupiedGame();
    const A = SPYOPS.arms;
    const { told } = heard(() => intelTick(g, 'GER'));
    const f = staffs(g).find((x) => x.kind === 'arms');
    expect(f, 'an agent for the partisans').toBeDefined();
    expect(told.filter((e) => e.what === 'agent')).toEqual([{ what: 'agent', nat: 'POL', reg: f!.reg, kind: 'arms' }]);
    expect(f!.reg).toBe(p.id);
    expect(f!.strike).toBe(g.turn + LEAD);
    expect(armedAgainst(g, p.id)).toBe(0);
    const before = partisansAt(g, 'GER', p.id);
    // Uncovered, his page says what it is there for.
    f!.found = g.turn;
    expect(spyRoom(g, 'GER')!.found!.find((x) => x.id === f!.id)!.then).toMatch(/Rifles are dropped to the partisans/);
    delete f!.found;
    g.intel.foes = [f!];
    g.turn = f!.strike;
    const had = g.nations.POL.pp, news = g.headlines.length;
    const drop = heard(() => intelTick(g, 'GER'));
    expect(drop.told.filter((e) => e.what === 'drop')).toEqual([{ what: 'drop', nat: 'POL', reg: p.id }]);
    expect(g.nations.POL.pp).toBeLessThanOrEqual(had - A.cost);
    expect(g.flags[`armsv:${p.id}`]).toBe(g.turn + A.months - 1);
    expect(armedAgainst(g, p.id)).toBe(A.add);
    expect(partisansArmed(g, 'GER', p.id)).toBe(A.add);
    const beside = p.nb.find((j) => g.regions[j].ctrl === 'GER')!;
    expect(partisansArmed(g, 'GER', beside)).toBe(A.near);
    expect(partisansAt(g, 'GER', p.id)).toBeGreaterThan(before);
    expect(armedAgainstPlaces(g)).toEqual([{ reg: p.id, until: g.turn + A.months - 1 }]);
    expect(g.headlines.slice(news).some((x) => /Rifles are dropped by night to the Polish partisans/.test(x.text) && /Polish agents/.test(x.text))).toBe(true);
    expect(spyRoom(g, 'GER')!.staffHelp).toMatch(/Enemy rifles reached the partisans/);
    // Only his own lorries: nobody else's columns are touched by it.
    expect(partisansArmed(g, 'POL', p.id)).toBe(0);
    // Switched off, the rifles count for nothing; on again, those still out count.
    setStaffSpies(g, false);
    expect(partisansArmed(g, 'GER', p.id)).toBe(0);
    expect(partisansAt(g, 'GER', p.id)).toBe(before);
    setStaffSpies(g, true);
    expect(partisansArmed(g, 'GER', p.id)).toBe(A.add);
    // When the months are up they are forgotten.
    g.turn += A.months;
    intelTick(g, 'GER');
    expect(g.flags[`armsv:${p.id}`]).toBeUndefined();
    expect(armedAgainst(g, p.id)).toBe(0);
  });

  it('no rifles without the money, with arming the resistance switched off, or once the ground is no longer his', () => {
    for (const why of ['money', 'rule', 'ground'] as const) {
      const { g, p } = occupiedGame();
      intelTick(g, 'GER');
      const f = staffs(g).find((x) => x.kind === 'arms')!;
      expect(f, why).toBeDefined();
      g.intel.foes = [f];
      g.turn = f.strike;
      if (why === 'money') g.nations.POL.pp = SPYOPS.arms.cost - 1;
      if (why === 'rule') setArmsRule(g, false);
      if (why === 'ground') p.ctrl = 'POL';
      const had = g.nations.POL.pp;
      expect(heard(() => intelTick(g, 'GER')).told.filter((e) => e.what === 'drop'), why).toEqual([]);
      expect(g.flags[`armsv:${p.id}`], why).toBeUndefined();
      expect(g.nations.POL.pp, why).toBeGreaterThanOrEqual(had);
    }
  });

  it('with the switch off no agent is sent to the partisans', () => {
    const { g } = occupiedGame(false);
    intelTick(g, 'GER');
    expect(staffs(g).some((x) => x.kind === 'arms')).toBe(false);
  });
});

describe('eyes on the sector', () => {
  it('the service\'s own draw sends a watcher to the target four times in five, and the list is the old one without an effort', () => {
    const g = opened('FRA', 'GER');
    const t = homeFront(g, 'FRA', 'GER');
    const places = [{ reg: 9001, w: 5 }, { reg: t.id, w: 2 }, { reg: 9002, w: 3 }];
    expect(staffWeighs(g, 'FRA', 'GER', places, 1)).toBe(places);
    effort(g, 'GER', t.id);
    const out = staffWeighs(g, 'FRA', 'GER', places, 1);
    const share = SPYSTAFF.eyes.share;
    expect(out.find((p) => p.reg === t.id)!.w).toBeCloseTo(8 * share / (1 - share), 6);
    expect(out.filter((p) => p.reg !== t.id)).toEqual(places.filter((p) => p.reg !== t.id));
    // An ally's service watches for the same blow.
    const ally = Object.keys(g.nations).find((k) => k !== 'GER' && g.nations[k].alive && allied(g, k, 'GER'));
    if (ally) {
      if (!atWar(g, 'FRA', ally)) declareWar(g, ally, 'FRA');
      expect(staffWeighs(g, 'FRA', ally, places, 1).find((p) => p.reg === t.id)!.w).toBeGreaterThan(2);
    }
    // Not on the list, nothing changes; too late to be of use, nothing changes.
    const none = [{ reg: 9001, w: 5 }, { reg: 9002, w: 3 }];
    expect(staffWeighs(g, 'FRA', 'GER', none, 1)).toBe(none);
    g.flags['st:effTo:GER'] = g.turn;
    expect(staffWeighs(g, 'FRA', 'GER', places, 1)).toBe(places);
    setStaffSpies(g, false);
    effort(g, 'GER', t.id);
    expect(staffWeighs(g, 'FRA', 'GER', places, 1)).toBe(places);
  });

  it('the player\'s own staff is told nothing: where his hunter looks is the same with the switch on or off', () => {
    const g = opened('FRA', 'GER');
    const t = homeFront(g, 'FRA', 'GER');
    effort(g, 'GER', t.id);
    const off = clone(g);
    setStaffSpies(off, false);
    expect([...watchOdds(g, 'FRA')]).toEqual([...watchOdds(off, 'FRA')]);
  });

  it('one watcher already on his front moves to the sector when the effort is named, once', () => {
    // (The Soviet line through Poland is long enough for three places on it; a watcher sits on any ground he holds.)
    const g = opened('SOV', 'GER');
    const t = homeFront(g, 'SOV', 'GER', [], true);
    const a = homeFront(g, 'SOV', 'GER', [t.id], true);
    const b = homeFront(g, 'SOV', 'GER', [t.id, a.id], true);
    effort(g, 'GER', t.id);
    const two = (): FoeAgent[] => [{ id: 901, nat: 'GER', reg: a.id, kind: 'watch', strike: g.turn - 1, found: g.turn - 1 }, { id: 902, nat: 'GER', reg: b.id, kind: 'watch', strike: g.turn - 1 }];
    g.intel.foes = two();
    const off = clone(g);
    setStaffSpies(off, false);
    off.intel.foes = two();
    const { told } = heard(() => intelTick(g, 'SOV'));
    intelTick(off, 'SOV');
    expect(told.filter((e) => e.what === 'eyes')).toEqual([{ what: 'eyes', nat: 'GER', reg: t.id }]);
    const w1 = g.intel.foes!.find((f) => f.id === 901)!, w2 = g.intel.foes!.find((f) => f.id === 902)!;
    expect(w1.reg).toBe(t.id);
    expect(w1.strike).toBe(g.turn + INTEL.secret.watchers.ready);
    // The hunters had it and have lost it: it slipped away.
    expect(w1.found).toBeUndefined();
    expect(w2.reg).toBe(b.id);
    expect(off.intel.foes!.find((f) => f.id === 901)!.reg).toBe(a.id);
    expect(off.intel.foes!.find((f) => f.id === 902)!.reg).toBe(b.id);
    // Nobody is moved twice for one effort, and none where a watcher already sits on the target.
    expect(heard(() => intelTick(g, 'SOV')).told.filter((e) => e.what === 'eyes')).toEqual([]);
    expect(g.intel.foes!.find((f) => f.id === 902)!.reg).toBe(b.id);
  });
});

describe('prisoners', () => {
  const agent = (g: Game): Agent => ({ id: 77, nat: 'UK', name: 'Thimble', xp: 3, reg: g.nations.GER.capital, ready: 0, mission: 'watch', born: 0 } as Agent);
  function held(on: boolean, cell: boolean): Game {
    const g = opened('UK', 'GER', on);
    setSwapRule(g, true);
    g.intel.held = [{ agent: agent(g), by: 'GER', at: g.nations.GER.capital, since: g.turn }];
    g.intel.cells = cell ? [{ id: 5, nat: 'GER', reg: g.nations.UK.capital, since: g.turn }] : [];
    return g;
  }
  const years = (g: Game, n = 120): void => { for (let k = 0; k < n; k++) { g.turn++; opsMonth(g, 'UK'); } };

  it('a country does not shoot a prisoner it could trade, and says once that it would trade', () => {
    const g = held(true, true);
    const news = g.headlines.length;
    const { told } = heard(() => years(g));
    expect(g.intel.held!.length).toBe(1);
    expect(told).toEqual([{ what: 'offer', nat: 'GER', reg: g.nations.GER.capital }]);
    const said = g.headlines.slice(news).filter((x) => /would trade Agent Thimble/.test(x.text));
    expect(said.length).toBe(1);
    expect(said[0].text).toMatch(/^Germany lets it be known/);
    expect(g.intel.held![0].asked).toBeDefined();
    expect(clone(g).intel.held![0].asked).toBe(g.intel.held![0].asked);
  });

  it('with nothing to trade, or with the switch off, the prisoner is in danger as before', () => {
    const none = held(true, false);
    years(none);
    expect(none.intel.held!.length).toBe(0);
    const off = held(false, true);
    const { told } = heard(() => years(off));
    expect(off.intel.held!.length).toBe(0);
    expect(told).toEqual([]);
  });
});

describe('the 3D game: the ship list and Options', () => {
  it('ships on once; Options turns it off, and the ship list leaves it off', () => {
    TC().start({ view: 'grand', human: 'UK', seed: 3 });
    const v = TC().r2Ship(['spystaffrule']);
    expect(v.staffSpies).toBe(true);
    const off = TC().act('spystaffrule:off');
    expect(off.ok).toBe(true);
    expect(off.note).toMatch(/work apart from his general again/);
    expect(off.view.staffSpies).toBe(false);
    expect(TC().r2Ship(['spystaffrule'])).toBeNull();
    const on = TC().act('spystaffrule:on');
    expect(on.ok).toBe(true);
    expect(on.note).toMatch(/serve his general/);
    expect(on.view.staffSpies).toBe(true);
  });

  it('the Options row, the view field and the ship list name the same switch', () => {
    const src = (p: string): string => (readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string);
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp'), vh = src('Campaign/CampaignView.h');
    expect(ship).toMatch(/\{ TEXT\("staffspies"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("spystaffrule"\), true,/);
    expect(pc).toContain('Add(TEXT("spystaffrule"), TEXT("The enemy\'s spies serve his general")');
    expect(pc).toContain('Now.bStaffSpies ? TEXT("ON") : TEXT("OFF"), Now.bStaffSpies');
    expect(pc).toContain('else if (Id == TEXT("spystaffrule"))');
    expect(cs).toContain('TryGetBoolField(TEXT("staffSpies"), Out.bStaffSpies)');
    expect(vh).toContain('bool bStaffSpies = false;');
  });
});
