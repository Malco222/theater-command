// Secret operations (release 2; Brian, 9 December 2026 20:49Z "yes to add", confirmed 23:02Z: Dummy armies, Arm the
// resistance, Prisoner swaps), each behind its own switch in the campaign (spyops.ts). Off, every war plays out as before.
import { afterEach, describe, expect, it } from 'vitest';
import { createGame } from '../src/campaign/game';
import { INTEL, arrest, caughtChance, homeBase, intelTick } from '../src/campaign/intel';
import { partisansAt } from '../src/campaign/columns';
import {
  SPYOPS, armPartisans, armsOn, buildDummy, cellsOf, dummiesOf, dummyOn, facing, heldOf, opsMonth, partisansArmed, phantoms, setArmsRule,
  setDummyRule, setSwapRule, swapAgent, swapOn, whyNotArm, whyNotDummy, whyNotSwap,
} from '../src/campaign/spyops';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Agent, Game, Mission } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

const free = (seed = 7, human: string | null = 'UK'): Game => startOpen(createGame(seed, human));
const keep = structuredClone({ ops: SPYOPS, missions: INTEL.missions });
afterEach(() => {
  Object.assign(SPYOPS.dummy, structuredClone(keep.ops.dummy));
  Object.assign(SPYOPS.arms, structuredClone(keep.ops.arms));
  Object.assign(SPYOPS.swap, structuredClone(keep.ops.swap));
  Object.assign(INTEL.missions, structuredClone(keep.missions));
});
const plant = (g: Game, at: string, mission: Mission = 'watch', nat = 'UK'): Agent => {
  const a: Agent = { id: g.intel.next++, nat, name: `Test ${g.intel.next}`, xp: 0, reg: g.byName[at].id, ready: g.turn, mission, born: g.turn - 5 };
  g.intel.agents.push(a);
  return a;
};
const allOn = (g: Game): void => { setDummyRule(g, true); setArmsRule(g, true); setSwapRule(g, true); };
/** Ends the player's month and runs the computer's nations until the player is up again. */
function nextMonth(g: Game): void {
  endHuman(g);
  let guard = 0;
  while (!humanUp(g) && guard++ < 60) stepAI(g);
  beginHuman(g);
}

describe('the switches', () => {
  it('are off in a new campaign, take only in the grand campaign, and are kept with the save', () => {
    const g = free();
    expect([dummyOn(g), armsOn(g), swapOn(g)]).toEqual([false, false, false]);
    const a = plant(g, 'Ruhr');
    const before = caughtChance(g, a);
    a.armed = g.turn;
    expect(caughtChance(g, a)).toBe(before);
    allOn(g);
    expect(caughtChance(g, a)).toBeCloseTo(before + SPYOPS.arms.risk, 6);
    const back = loadGame(saveGame(g))!;
    expect([dummyOn(back), armsOn(back), swapOn(back)]).toEqual([true, true, true]);
    setSwapRule(back, false);
    expect(swapOn(back)).toBe(false);
    const old = createGame(7, 'UK');
    expect(setDummyRule(old, true)).toBe(false);
    expect(dummyOn(old)).toBe(false);
  });
});

describe('dummy armies', () => {
  it('stand only on his own ground on a front, two at a time, for the price', () => {
    const g = free(7, 'FRA'); allOn(g);
    g.nations.FRA.pp = 100;
    const lorraine = g.byName.Lorraine.id, alsace = g.byName.Alsace.id;
    expect(whyNotDummy(g, 'FRA', g.byName.Saar.id)).toMatch(/not your ground/);
    expect(whyNotDummy(g, 'FRA', g.nations.FRA.capital)).toMatch(/not on a front/);
    expect(whyNotDummy(g, 'FRA', lorraine)).toBeNull();
    const pp = g.nations.FRA.pp;
    expect(buildDummy(g, 'FRA', lorraine)).not.toBeNull();
    expect(g.nations.FRA.pp).toBe(pp - SPYOPS.dummy.cost);
    expect(whyNotDummy(g, 'FRA', lorraine)).toMatch(/already stands/);
    SPYOPS.dummy.most = 1;
    expect(whyNotDummy(g, 'FRA', alsace)).toMatch(/out already/);
    SPYOPS.dummy.most = 2;
    g.nations.FRA.pp = 0;
    expect(whyNotDummy(g, 'FRA', alsace)).toMatch(/treasury/);
    g.nations.FRA.pp = 100;
    expect(buildDummy(g, 'FRA', alsace)).not.toBeNull();
    expect(dummiesOf(g, 'FRA').length).toBe(2);
  });
  it('weighs with the enemy staffs at war with him as corps standing there, and with nobody else', () => {
    const g = free(7, 'FRA'); allOn(g);
    g.nations.FRA.pp = 100;
    const lorraine = g.byName.Lorraine.id;
    buildDummy(g, 'FRA', lorraine);
    expect(phantoms(g, 'GER').get(lorraine)).toBeGreaterThan(0);
    expect(phantoms(g, 'FRA').size).toBe(0);
    setDummyRule(g, false);
    expect(phantoms(g, 'GER').size).toBe(0);
  });
  it('draws the enemy\'s reserves toward it (France, autumn 1939: Germany brings divisions up beside Lorraine)', () => {
    SPYOPS.dummy.blown = 0;
    const run = (dummy: boolean): number[] => {
      const g = free(7, 'FRA'); setDummyRule(g, true);
      g.nations.FRA.pp += 100;
      const reg = g.byName.Lorraine.id;
      if (dummy) expect(buildDummy(g, 'FRA', reg)).not.toBeNull();
      const out = [facing(g, 'FRA', reg)];
      for (let m = 0; m < 3; m++) { nextMonth(g); out.push(facing(g, 'FRA', reg)); }
      return out;
    };
    const without = run(false), withIt = run(true);
    expect(withIt[0]).toBe(without[0]);
    expect(withIt.reduce((s, x) => s + x, 0)).toBeGreaterThan(without.reduce((s, x) => s + x, 0));
  }, 300000);
  it('is seen through (more often under the eye of an enemy watcher), and packed away when its months are up', () => {
    const g = free(7, 'FRA'); allOn(g);
    g.nations.FRA.pp = 100;
    const reg = g.byName.Lorraine.id;
    buildDummy(g, 'FRA', reg);
    SPYOPS.dummy.blown = 1;
    g.turn++;
    opsMonth(g, 'FRA');
    expect(dummiesOf(g, 'FRA').length).toBe(0);
    expect(g.intel.notes.at(-1)!.text).toMatch(/seen through/);
    // (No title of its own on the news unless "The enemy checks your dummy armies" is working: staff-checks-r2.)
    expect(g.headlines.at(-1)!.text).toMatch(/seen through/);
    expect(g.headlines.at(-1)!.head).toBeUndefined();
    SPYOPS.dummy.blown = 0;
    buildDummy(g, 'FRA', reg);
    for (let m = 0; m < SPYOPS.dummy.months; m++) { g.turn++; opsMonth(g, 'FRA'); }
    expect(dummiesOf(g, 'FRA').length).toBe(0);
    expect(g.intel.notes.at(-1)!.text).toMatch(/packed away/);
  });
});

describe('arm the resistance', () => {
  /** Britain, with Germany holding Flanders (Belgian ground) for a year and a British agent at work there. */
  const occupiedFlanders = (): { g: Game; a: Agent; at: number } => {
    const g = free(7, 'UK'); allOn(g);
    g.flags.columns = 1;
    const r = g.byName.Flanders;
    r.ctrl = 'GER'; r.since = g.turn - 12;
    for (const c of [...r.units]) if (c.nat !== 'GER') c.dead = true;
    g.nations.UK.pp = 100;
    return { g, a: plant(g, 'Flanders'), at: r.id };
  };
  it('is called for by an agent in occupied ground within a bomber\'s reach, for the price, once a month', () => {
    const { g, a, at } = occupiedFlanders();
    const home = plant(g, 'London', 'guard');
    expect(whyNotArm(g, 'UK', home.id)).toMatch(/occupied ground/);
    g.flags.columns = 0;
    expect(whyNotArm(g, 'UK', a.id)).toMatch(/supply columns/);
    g.flags.columns = 1;
    expect(whyNotArm(g, 'UK', a.id)).toBeNull();
    const pp = g.nations.UK.pp;
    expect(armPartisans(g, 'UK', a.id)).toBe(true);
    expect(g.nations.UK.pp).toBe(pp - SPYOPS.arms.cost);
    expect(g.flags[`arms:${at}`]).toBe(g.turn + SPYOPS.arms.months - 1);
    expect(whyNotArm(g, 'UK', a.id)).toMatch(/already/);
  });
  it('makes the partisans stronger on the occupier\'s roads there and beside it, and exposes the agent this month and next', () => {
    const { g, a, at } = occupiedFlanders();
    const beside = g.regions[at].nb.find((j) => g.regions[j].ctrl === 'GER' && g.regions[j].owner !== 'GER')
      ?? g.regions[at].nb[0];
    const before = partisansAt(g, 'GER', at);
    const risk = caughtChance(g, a);
    armPartisans(g, 'UK', a.id);
    expect(partisansArmed(g, 'GER', at)).toBe(SPYOPS.arms.add);
    expect(partisansArmed(g, 'GER', beside)).toBe(SPYOPS.arms.near);
    expect(partisansAt(g, 'GER', at)).toBeGreaterThan(before);
    expect(caughtChance(g, a)).toBeCloseTo(risk + SPYOPS.arms.risk, 6);
    // Only against a country at war with him: the occupier's ally's lorries are not his to burn.
    expect(partisansArmed(g, 'UK', at)).toBe(0);
    // The months run out.
    g.turn += SPYOPS.arms.months;
    opsMonth(g, 'UK');
    expect(partisansArmed(g, 'GER', at)).toBe(0);
    expect(g.flags[`arms:${at}`]).toBeUndefined();
  });
});

describe('prisoner swaps', () => {
  it('an agent caught abroad is held, an enemy agent arrested is held, and one is traded for the other', () => {
    const g = free(7, 'UK'); allOn(g);
    g.flags['sw:hunt'] = 1;
    const a = plant(g, 'Berlin');
    a.xp = 5;
    INTEL.missions.watch.caught = 10; // (certain, within the cap of 0.95)
    let guard = 0;
    while (g.intel.agents.includes(a) && guard++ < 20) { g.turn++; intelTick(g, 'UK'); }
    expect(g.intel.agents.includes(a)).toBe(false);
    expect(heldOf(g, 'UK').map((h) => [h.agent.id, h.by])).toEqual([[a.id, 'GER']]);
    expect(g.intel.notes.some((n) => /held prisoner/.test(n.text))).toBe(true);
    expect(whyNotSwap(g, 'UK', a.id)).toMatch(/no German agent/);
    // His hunters arrest a German saboteur at home.
    const london = g.byName.London.id;
    (g.intel.foes ??= []).push({ id: 99, nat: 'GER', reg: london, kind: 'factory', strike: g.turn + 2, found: g.turn });
    expect(arrest(g, 'UK', 99)).toBe(true);
    expect(cellsOf(g, 'GER').length).toBe(1);
    expect(whyNotSwap(g, 'UK', a.id)).toBeNull();
    expect(swapAgent(g, 'UK', a.id)).toBe(true);
    expect(g.intel.agents.includes(a)).toBe(true);
    expect(a.xp).toBe(5);
    expect(a.reg).toBe(homeBase(g, 'UK'));
    expect(a.ready).toBe(g.turn + INTEL.agents.travel);
    expect(heldOf(g, 'UK').length).toBe(0);
    expect(cellsOf(g, 'GER').length).toBe(0);
  });
  it('at war a prisoner may be shot; at peace the agent is sent home after the term; freed where the holder falls', () => {
    const g = free(7, 'UK'); allOn(g);
    const hold = (at: string, by: string, since: number): Agent => {
      const a = plant(g, at);
      g.intel.agents.splice(g.intel.agents.indexOf(a), 1);
      (g.intel.held ??= []).push({ agent: a, by, at: a.reg, since });
      return a;
    };
    SPYOPS.swap.shot = 1;
    const shot = hold('Berlin', 'GER', g.turn);
    const term = hold('Stockholm', 'SWE', g.turn - SPYOPS.swap.sentence);
    opsMonth(g, 'UK');
    expect(heldOf(g, 'UK').some((h) => h.agent.id === shot.id)).toBe(false);
    expect(g.intel.agents.includes(shot)).toBe(false);
    expect(g.headlines.map((h) => h.text)).toContain(`Agent ${shot.name}, caught at Berlin, has been shot by the German authorities.`);
    expect(g.intel.agents.includes(term)).toBe(true);
    SPYOPS.swap.shot = 0;
    const freed = hold('Rome', 'ITA', g.turn);
    g.nations.ITA.alive = false;
    opsMonth(g, 'UK');
    expect(g.intel.agents.includes(freed)).toBe(true);
  });
  it('with the switch off, an agent caught is lost and one arrested is ended, as before', () => {
    const g = free(7, 'UK');
    g.flags['sw:hunt'] = 1;
    const a = plant(g, 'Berlin');
    INTEL.missions.watch.caught = 10;
    let guard = 0;
    while (g.intel.agents.includes(a) && guard++ < 20) { g.turn++; intelTick(g, 'UK'); }
    expect(g.intel.held).toBeUndefined();
    (g.intel.foes ??= []).push({ id: 98, nat: 'GER', reg: g.byName.London.id, kind: 'factory', strike: g.turn + 2, found: g.turn });
    arrest(g, 'UK', 98);
    expect(g.intel.cells).toBeUndefined();
  });
});

describe('the 3D bridge', () => {
  it('switches each from Options, and the secret service shows them', () => {
    const tc = TC();
    tc.start({ human: 'FRA', view: 'grand', world: true, from: 1, seed: 7 });
    tc.r2Ship(['dummyrule', 'armsrule', 'swaprule']);
    let v = tc.view();
    expect([v.opsDummy, v.opsArms, v.opsSwap]).toEqual([true, true, true]);
    expect(v.opsDummyCost).toBeGreaterThan(0);
    const off = tc.act('dummyrule:off');
    expect(off.ok).toBe(true);
    expect(off.view.opsDummy).toBe(false);
    tc.act('dummyrule:on');
    v = tc.view();
    expect(v.opsDummy).toBe(true);
    const page = JSON.stringify(tc.page('spies', 0));
    expect(page).toMatch(/DUMMY ARMIES/);
    // Picked on the map: a province of his on the front.
    const at = free(7, 'FRA').byName.Lorraine.id;
    expect(JSON.stringify(tc.page('spies', at))).toMatch(/DUMMY ARMY (IN|AT) LORRAINE/);
    const set = tc.act('spy:dummy', at);
    expect(set.ok).toBe(true);
    const after = tc.page('spies', at);
    expect(JSON.stringify(after)).toMatch(/Dummy army (in|at) Lorraine/);
    // (The Mac: set out in September, packed away at the end of November: "this month and two more", not "three more months".)
    expect(JSON.stringify(after)).toMatch(/Stands this month and two more\./);
    // A section with rows stands above the agents.
    const heads = after.sections.map((x: { heading: string }) => x.heading);
    expect(heads.indexOf('DUMMY ARMIES')).toBeLessThan(heads.indexOf('YOUR AGENTS'));
  });
});

describe('with every switch off', () => {
  it('half a year of war plays out exactly as it did (France, autumn 1939)', () => {
    const play = (on: boolean): string => {
      const g = free(11, 'FRA');
      if (on) { allOn(g); setDummyRule(g, false); setArmsRule(g, false); setSwapRule(g, false); }
      g.flags.columns = 1;
      for (let m = 0; m < 6; m++) nextMonth(g);
      return saveGame(g);
    };
    expect(play(true)).toBe(play(false));
  }, 300000);
});

describe('the 3D game is wired for all three', () => {
  it('ships each ON in release 2, with its Options row and its view field', () => {
    const src = (f: string): string => readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${f}`, import.meta.url), 'utf8');
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp');
    // (The Mac's pictures: taking up the army on a front province must give the secret service that province.)
    // (PageRegion's rule stands in RegionOfPage since 25 December 2026, so that the rules' own thread can ask it too)
    expect(src('Campaign/CampaignPlayerController.h')).toContain('Id == TEXT("spies") ? Army : Selected;');
    expect(src('Campaign/CampaignPlayerController.h')).toContain('return RegionOfPage(Id, RaiseDesk.City, SelectedRegion, ArmyRegion);');
    expect(pc).toContain('Session->Act(Action, PageRegion(Page.Id)');
    // (The Mac: what a button on an open room did is said over the room, not under its card.)
    const hud = src('Campaign/CampaignHUD.cpp');
    expect(hud).toContain('bool NoticeOverRoom() const');
    expect(hud).toContain('NoticeOverRoom() ? EVisibility::HitTestInvisible : EVisibility::Collapsed');
    expect(hud).toContain('!Controller->GetNewsreel().bOn && !NoticeOverRoom() ?');
    for (const [row, id, field, flag] of [['dummyarmies', 'dummyrule', 'opsDummy', 'bOpsDummy'], ['armresistance', 'armsrule', 'opsArms', 'bOpsArms'], ['prisonerswaps', 'swaprule', 'opsSwap', 'bOpsSwap']]) {
      expect(ship).toMatch(new RegExp(`\\{ TEXT\\("${row}"\\), EKind::CampaignRule, TEXT\\(""\\), TEXT\\(""\\), TEXT\\("${id}"\\), true,`));
      expect(pc).toContain(`Add(TEXT("${id}")`);
      expect(pc).toContain(`Id == TEXT("${id}")`);
      expect(cs).toContain(`TryGetBoolField(TEXT("${field}"), Out.${flag})`);
    }
  });
});
