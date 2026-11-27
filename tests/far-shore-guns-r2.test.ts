// The shore guns and the staff keeping to fleets with an order on the far chart (release 2; the join of the shore guns
// onto the Play line, 27 November 2026). The far chart brings stances, staffs and paths the shore guns were not built
// with: a fleet in passage to a new base, the Pacific's hops, the book's dated base moves for a player's fleets, the
// plan's strike flown as he declares war. Each is read here with the switches on as the rest of the Play line reads it.
// Off, nothing here is read (the identity kit holds the whole save to that, month by month).
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });

import { beforeAll, describe, expect, it } from 'vitest';
import { plannedStrike } from '../src/campaign/carriers';
import { setDesk } from '../src/campaign/depth';
import { handOver } from '../src/campaign/desks';
import { setShoreGuns, shoreAI, whyNotBombard } from '../src/campaign/fleets';
import { assess, atWar, createGame, declareWar, relocate, resolveBattle } from '../src/campaign/game';
import { gunfireOver } from '../src/campaign/gunfire';
import { setHeavySeas } from '../src/campaign/heavyseas';
import { forwardBase } from '../src/campaign/harbourstrike';
import { setStop } from '../src/campaign/history';
import { NAVY, atSea, fleetReach, inPassage, keptByHand, keptByOrder, namedCrossingSeas, navalUpkeep, orderedTo, passageWhy, rebase, sail, seaPath, setStaffKeepsOrders, staffLeaves, zoneOf } from '../src/campaign/navy';
import { hopAims } from '../src/campaign/pacific';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { makeTask, releaseTask, setTaskForce } from '../src/campaign/taskforce';
import { beginHuman, humanUp, orderFleet, orderRebase, orderTaskForce, stepAI } from '../src/campaign/turn';
import type { Corps, Fleet, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Page = { sections: { heading: string; rows: { lines: string[] }[] }[] } | null;
const TC = (): { load: (t: string) => unknown; page: (id: string) => Page } => (globalThis as unknown as { TC: { load: (t: string) => unknown; page: (id: string) => Page } }).TC;
/** The fleet page's THE STAFF'S PLAN row as the 3D shows it, read from the war's save. */
const planRow = (g: Game, f: Fleet): string[] | undefined => {
  TC().load(saveGame(g));
  return TC().page(`fleet:${f.id}`)?.sections.find((x) => x.heading === "THE STAFF'S PLAN")?.rows[0]?.lines;
};

/** Japan at the table on the far chart, at war with China from the start (seed 3: September 1939), in its month. */
let japanText = '';
beforeAll(() => {
  const g = startOpen(createGame(3, 'JAP'));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  japanText = saveGame(g);
}, 120_000);
const japan = (): Game => loadGame(japanText)!;
const named = (g: Game, nat: string, name: string): Fleet => g.fleets.find((f) => f.nat === nat && f.name === name)!;

describe('a fleet in passage gives no gunfire from the sea (the shore guns, ruling 3, on the far chart)', () => {
  /**
   * The Combined Fleet ordered to move its base to Canton, beyond a month's steaming: it is in passage on a sea off the
   * Chinese coast, and a Japanese corps attacks a coastal province of China's on that sea. `passage` false: the same
   * fleet on patrol on that sea instead, the control.
   */
  function battle(passage: boolean): { g: Game; f: Fleet; r: Region; jap: Corps } {
    const g = japan();
    setShoreGuns(g, true);
    setHeavySeas(g, false);
    const f = named(g, 'JAP', 'Combined Fleet');
    expect(orderRebase(g, f.id, g.byName['Canton'].id)).toBe(true);
    expect(inPassage(f)).toBe(true);
    if (!passage) { f.stance = 'patrol'; delete f.passage; }
    const r = g.regions.find((x) => x.seas.includes(f.zone) && atWar(g, 'JAP', x.ctrl) && x.nb.some((j) => g.regions[j].ctrl === 'JAP'))!;
    expect(r).toBeDefined();
    const from = r.nb.map((j) => g.regions[j]).find((x) => x.ctrl === 'JAP')!;
    const jap = g.corps.find((c) => c.nat === 'JAP' && !c.dead && c.kind === 'inf')!;
    relocate(g, jap, from);
    jap.org = 0.9;
    const foe = g.corps.find((c) => c.nat === r.ctrl && !c.dead && c.kind === 'inf');
    if (foe) relocate(g, foe, r);
    f.ready = 1;
    delete f.fired;
    return { g, f, r, jap };
  }

  it('on patrol on that sea it fires for the attack (the control)', () => {
    const { g, f, r, jap } = battle(false);
    const gf = gunfireOver(g, new Set(['JAP']), new Set([r.ctrl]), r, {}, null)!;
    expect(gf.att.fleets.map((k) => k.id)).toContain(f.id);
    expect(assess(g, [jap], r).lines.find((l) => l.label === 'Gunfire from the sea')?.value).toMatch(/Combined Fleet/);
  });

  it('in passage it is only crossing: it neither fires nor is named on the card, and the battle books nothing from it', () => {
    const { g, f, r, jap } = battle(true);
    // (Refused every other order on its way, as the shelling of that same coast is.)
    expect(whyNotBombard(g, f, r, 'troops')).toBe(passageWhy(g, f));
    const gf = gunfireOver(g, new Set(['JAP']), new Set([r.ctrl]), r, {}, null)!;
    expect(gf.att.fleets.map((k) => k.id)).not.toContain(f.id);
    expect(gf.att.held.map((k) => k.id)).not.toContain(f.id);
    expect(assess(g, [jap], r).lines.find((l) => l.label === 'Gunfire from the sea')?.value ?? '').not.toMatch(/Combined Fleet/);
    resolveBattle(g, [jap], r);
    expect(f.fired).toBeUndefined();
    expect(f.ready).toBe(1);
    expect(inPassage(f)).toBe(true);
  });
});

describe('the staff shells the beach of a Pacific hop it has named, as it shells its named crossing (ruling 8(d))', () => {
  /**
   * The far side at stop 1, August 1942 (month 36), Japan at war with the Allies and holding Guadalcanal with a corps on
   * it in the open; America's Pacific Fleet on patrol, fit, on the sea off the beach on the way from Samoa. `how`: how
   * America's staff names the crossing from Samoa to Guadalcanal: a Pacific hop (pacific.ts, st:hop and st:hopQ), the
   * second front's crossing (ai.ts takeAim, st:aim and st:quay), or none.
   */
  function solomons(how: 'hop' | 'aim' | 'none'): { g: Game; f: Fleet; gu: Region; beach: number } {
    const g = startOpen(createGame(3, null));
    setStop(g, 1, true);
    g.turn = 36;
    for (const e of ['USA', 'UK', 'NED', 'AUS', 'NZL']) if (!atWar(g, 'JAP', e)) declareWar(g, 'JAP', e);
    g.turn = 36;
    setShoreGuns(g, true);
    setHeavySeas(g, false);
    const gu = g.byName['Guadalcanal'], samoa = g.byName['Samoa'];
    gu.ctrl = 'JAP';
    g.byName['Guam'].ctrl = 'JAP';
    for (const k of Object.keys(g.flags)) if (k.startsWith('st:aim') || k.startsWith('st:quay') || k.startsWith('st:hop')) delete g.flags[k];
    if (how === 'hop') { g.flags['st:hop:USA:0'] = gu.id + 1; g.flags['st:hopQ:USA:0'] = samoa.id + 1; }
    if (how === 'aim') { g.flags['st:aim:USA'] = gu.id + 1; g.flags['st:quay:USA'] = samoa.id + 1; }
    const path = seaPath(g, 'USA', samoa, gu, { max: NAVY.landing.range, surprise: true })!;
    expect(path).not.toBeNull();
    const beach = path[path.length - 1];
    const c = g.corps.find((x) => x.nat === 'JAP' && !x.dead && x.kind === 'inf')!;
    relocate(g, c, gu);
    c.org = 0.9; c.dug = false;
    const f = named(g, 'USA', 'Pacific Fleet');
    for (const x of g.fleets) if (x.nat !== 'USA' && x.zone === beach) { x.zone = x.home; x.stance = 'port'; }
    f.base = g.byName['Pearl Harbor'].id; f.port = 'Pearl Harbor';
    f.zone = beach; f.station = beach; f.stance = 'patrol'; f.ready = 1;
    delete f.shelled;
    f.ships.bb = Math.max(f.ships.bb, 4);
    return { g, f, gu, beach };
  }
  const shelled = (g: Game): string[] => {
    const from = g.shoreReports.length;
    shoreAI(g, 'USA');
    return g.shoreReports.slice(from).filter((x) => x.nat === 'USA').map((x) => `${g.regions[x.region].name}:${x.what}`);
  };

  it('its named crossing\'s beach is shelled before the landing; with no crossing named nothing is (the controls)', () => {
    const aim = solomons('aim');
    expect(whyNotBombard(aim.g, aim.f, aim.gu, 'troops', 'USA')).toBeNull();
    expect(shelled(aim.g)).toEqual(['Guadalcanal:troops']);
    expect(shelled(solomons('none').g)).toEqual([]);
  });

  it('a hop named to the same beach is a named crossing for the guns as it is for the fleets held ready off it', () => {
    const { g, gu, beach } = solomons('hop');
    expect(hopAims(g, 'USA').map((a) => a.to.id)).toEqual([gu.id]);
    // (Ruling 8(e) already reads the hop as a named job: its beach's sea is among the staff's named crossing seas.)
    expect(namedCrossingSeas(g, 'USA').has(beach)).toBe(true);
    expect(shelled(g)).toEqual(['Guadalcanal:troops']);
  });
});

describe('the book\'s base moves wait for a task force of his after the hand-over (staffKeepsOrders, ruling 8 and item 5)', () => {
  /**
   * Britain at the table on the far side at stop 1 (the book's dated rows: far-world.json moves the China Fleet to
   * Mombasa in month 33), its China Fleet sent by his order to patrol the Natuna Sea and made a task force; the switch
   * on or off.
   */
  let ukText = '';
  function britain(on: boolean): { g: Game; cf: Fleet; singapore: number } {
    if (!ukText) {
      const g = startOpen(createGame(3, 'UK'));
      setStop(g, 1, true);
      for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
      beginHuman(g);
      ukText = saveGame(g);
    }
    const g = loadGame(ukText)!;
    setStaffKeepsOrders(g, on);
    setTaskForce(g, true);
    const cf = named(g, 'UK', 'China Fleet');
    const natuna = zoneOf(g, 'natuna');
    expect(fleetReach(g, cf)).toContain(natuna);
    expect(orderFleet(g, cf.id, natuna, 'patrol')).toBe(true);
    expect(makeTask(g, cf)).toBe(true);
    return { g, cf, singapore: cf.base };
  }
  const mombasa = (g: Game): number => g.byName['Mombasa'].id;

  it('handed over before the row\'s month: with the switch on it waits, and is made once he releases the task force', () => {
    for (const on of [false, true]) {
      const { g, cf, singapore } = britain(on);
      expect(handOver(g, 'navy', true)).toBe(true);
      // (Handing the navy over clears his orders; a task force stays his with the switch on: item 5.)
      expect([keptByHand(g, cf), keptByOrder(g, cf)]).toEqual([false, on]);
      g.turn = 33;
      const news = g.headlines.length;
      navalUpkeep(g, 'UK');
      if (!on) {
        // (Off, as the Play line has it: the book's row moves the fleet that is not kept by hand.)
        expect(cf.base).toBe(mombasa(g));
        expect(planRow(g, cf)).toBeUndefined();
        continue;
      }
      expect([cf.base, cf.stance, cf.task?.zone]).toEqual([singapore, 'patrol', zoneOf(g, 'natuna')]);
      expect(cf.planBase?.base).toBe('Mombasa');
      expect(g.headlines.slice(news).map((h) => h.text)).toContain(`After the raid on Ceylon the China Fleet withdraws to Kilindini, by the staff's plan. The China Fleet is a task force under your standing order, so it stays at ${g.regions[singapore].name}: release the task force and it goes to Mombasa, or move its base there yourself.`);
      // (His fleet page says it as the news does: release the task force, not hand it back, which he cannot do now
      // that the hand-over has cleared his order [the review of the Play-line head, 27 November 2026].)
      expect(planRow(g, cf)?.[1]).toBe("It is a task force under your standing order: release the task force and it goes there with your admirals' next month.");
      // Released, it is the admirals' again, and the move that waited is made the next month.
      expect(releaseTask(g, cf)).toBe(true);
      g.turn = 34;
      navalUpkeep(g, 'UK');
      expect([cf.base, cf.stance, cf.planBase]).toEqual([mombasa(g), 'port', undefined]);
    }
  });

  it('a move that waited while the navy was his: made after the hand-over off, still waiting on the task force on', () => {
    for (const on of [false, true]) {
      const { g, cf, singapore } = britain(on);
      g.turn = 33;
      navalUpkeep(g, 'UK');
      expect(cf.planBase?.base).toBe('Mombasa');
      expect(handOver(g, 'navy', true)).toBe(true);
      g.turn = 34;
      navalUpkeep(g, 'UK');
      if (on) {
        expect([cf.base, cf.stance, cf.planBase?.base]).toEqual([singapore, 'patrol', 'Mombasa']);
        expect(cf.task).toBeDefined();
      } else expect(cf.base).toBe(mombasa(g));
    }
  });

  it('no book row, strike\'s way home or gathering moves it: orderedTo refuses it as it refuses a fleet kept by hand', () => {
    const { g, cf, singapore } = britain(true);
    expect(handOver(g, 'navy', true)).toBe(true);
    expect(orderedTo(g, cf, { base: 'Mombasa', port: 'Kilindini', home: 'zanzibar', words: 'The China Fleet moves its base' })).toBe(false);
    expect(orderedTo(g, cf, { base: 'Mombasa', port: 'Kilindini', home: 'zanzibar', words: 'The China Fleet moves its base' }, undefined, true)).toBe(false);
    expect([cf.base, cf.stance]).toEqual([singapore, 'patrol']);
  });

  it('nor does the staff send it out for a month at sea while it refits in harbour (the peace-month cruise)', () => {
    for (const on of [false, true]) {
      const { g, cf } = britain(on);
      // (The cruise is the free stops' own month at sea: from stop 3 on, where the book does not keep the dates.)
      expect(setStop(g, 3, true)).toBe(true);
      // (Worn, the task force comes in to refit (taskforce.ts taskForcesMonth), its standing job kept.)
      expect(sail(g, cf, cf.home, 'port')).toBe(true);
      expect(cf.task).toBeDefined();
      expect(handOver(g, 'navy', true)).toBe(true);
      // (A cruise for a month of peace with Japan: Britain is at war with Germany, not with Japan, and its staff runs
      // the navy, so the month counts as peace for it; its chance 1.)
      expect(atWar(g, 'UK', 'JAP')).toBe(false);
      cf.cruise = ['natuna', 1, 'JAP'];
      navalUpkeep(g, 'UK');
      expect([atSea(cf), cf.cruised !== undefined]).toEqual([!on, !on]);
    }
  });
});

describe('the plan\'s carrier strike leaves a task force of his (staffKeepsOrders, ruling B)', () => {
  /**
   * Japan with its navy under the admirals (seed 3, September 1939), its Mobile Fleet moved to the base from which its
   * aircraft reach Pearl Harbor, America's Pacific fleets at anchor there and the two at war (as Play's own
   * far-plan-strike-kept-r2 sets it, at the first month). He sends the Mobile Fleet out on patrol in its own sea by his
   * own order and, `task`, makes it a task force; then he takes the navy back and hands it afresh to the admirals, which
   * clears his orders and keeps the task force's (desks.ts handOver).
   */
  function striking(on: boolean, task: boolean): { g: Game; mf: Fleet } {
    const g = japan();
    beginHuman(g);
    expect(setDesk(g, 'navy', true)).toBe(true);
    setTaskForce(g, true);
    setStaffKeepsOrders(g, on);
    const mf = named(g, 'JAP', 'Mobile Fleet'), pearl = g.byName['Pearl Harbor'];
    const fb = forwardBase(g, mf, pearl)!;
    expect(fb).toBeTruthy();
    expect(rebase(g, mf, fb, true)).toBe(true);
    if (!atWar(g, 'JAP', 'USA')) declareWar(g, 'JAP', 'USA');
    const sea = g.seas.findIndex((z) => z.key === 'hawaii');
    for (const f of g.fleets.filter((x) => x.nat === 'USA' && (x.name === 'Pacific Fleet' || x.name === 'Pacific Carrier Fleet'))) {
      f.base = pearl.id; f.port = 'Pearl Harbor'; f.home = sea; f.zone = sea; f.station = sea; f.stance = 'port';
      delete f.passage;
    }
    expect(orderFleet(g, mf.id, mf.home, 'patrol')).toBe(true);
    if (task) expect(orderTaskForce(g, mf.id)).toBe(true);
    expect(setDesk(g, 'navy', false)).toBe(true);
    expect(handOver(g, 'navy', true)).toBe(true);
    expect([keptByHand(g, mf), staffLeaves(g, mf)]).toEqual([false, on && task]);
    return { g, mf };
  }
  const HOME = { base: 'Hiroshima', port: 'Kure', home: 'inland', words: 'The carrier striking force comes home to Kure' };
  const struck = (g: Game, f: Fleet): boolean => g.airFleets.some((w) => w.ship === f.id && w.mission === 'harbour' && w.target === g.byName['Pearl Harbor'].id && w.flew === g.turn);

  it('off, or a fleet with no standing order of his: the plan flies its strike wing at the harbour (the controls)', () => {
    for (const [on, task] of [[false, true], [true, false]] as const) {
      const { g, mf } = striking(on, task);
      expect(plannedStrike(g, 'JAP', 'Mobile Fleet', 'Pearl Harbor', HOME)).toBe(true);
      expect(struck(g, mf)).toBe(true);
    }
  });

  it('on, a task force of his after the hand-over is his: its wing is not flown, it is not moved, and he is told', () => {
    const { g, mf } = striking(true, true);
    const was = { zone: mf.zone, stance: mf.stance, base: mf.base, task: mf.task };
    const news = g.headlines.length;
    expect(plannedStrike(g, 'JAP', 'Mobile Fleet', 'Pearl Harbor', HOME)).toBe(false);
    expect(struck(g, mf)).toBe(false);
    expect({ zone: mf.zone, stance: mf.stance, base: mf.base, task: mf.task }).toEqual(was);
    expect(g.airFleets.filter((w) => w.ship === mf.id).every((w) => w.flew !== g.turn)).toBe(true);
    expect(g.headlines.slice(news).map((h) => h.text)).toEqual(['The staff\'s plan has the Mobile Fleet strike Pearl Harbor from the air as war comes. It is a task force under your standing order, so the plan\'s strike is not flown.']);
  });
});
