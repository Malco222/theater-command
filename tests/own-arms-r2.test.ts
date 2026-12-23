// A great power's staff and its own air force's next machines (22 December 2026, from the air battles' find).
//
// A British day raid flies Lancasters once Britain has researched "Four-engined bombers", and Wellingtons until then;
// every country's fighters keep their 1941 marks until it has "Long-range fighters" (src/battle/air/doctrine.ts
// designYear, the bridge's 'designs'). A computer staff took every cheaper row of the tree first, so it reached the
// two rows in 1944 or later: Britain flew Wellingtons for nearly the whole war, in a war played from 1939 and in a
// later start alike, and nobody's fighters moved on. Now each great power's staff takes up the rows of its own list
// (data/campaign/tech.json ai.arms) as soon as their year has come: by research still, never by the date.
import { describe, expect, it } from 'vitest';
import { bomberOf, designYear, fighterOf } from '../src/battle/air/doctrine';
import { createGame } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { TECH, grantTech, hasTech, monthsFor, outOfTree, staffPick, techById, techOf, whyNotResearch } from '../src/campaign/tech';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Node { id: string; rule: string; state: string }
/** The research page the 3D game draws for a country on the first day of a grand campaign: a row's words. */
function pageRule(human: string, id: string, from = 1): string {
  TC().start({ human, from, view: 'grand', seed: 7, world: true });
  return (TC().tech() as { nodes: Node[] }).nodes.find((n) => n.id === id)!.rule;
}

/** January of a year, counting September 1939 as month 1. */
const jan = (year: number): number => (year - 1940) * 12 + 5;
const GREAT = ['GER', 'UK', 'FRA', 'ITA', 'SOV', 'USA'];
const AI = TECH.ai as { own?: number; arms?: Record<string, string[]> };

/**
 * The grand campaign on its first day, every great power with Monoplane fighters (the row the long-range fighter
 * stands on, which France, Italy and the Soviet Union begin without) and with the rows that make oil, so a staff
 * short of fuel has no call on a team for them.
 */
function fresh(seed = 3): Game {
  const g = startOpen(createGame(seed, null));
  for (const nat of GREAT) {
    grantTech(g, nat, 'monoplanes');
    for (const t of TECH.techs) if ((t as { oil?: unknown }).oil) grantTech(g, nat, t.id);
  }
  return g;
}

/** A campaign opened in a later month: every nation gets the months of research in between, chosen as its own staff would. */
function opened(turn: number, seed = 3): Game {
  const g = createGame(seed, null);
  g.turn = turn;
  return startOpen(g);
}

/** The grand campaign on its first day with a country led by the player. */
const createdFor = (human: string): Game => startOpen(createGame(3, human));

/** Runs a check with the staffs' old order (ai.own 0), and puts the weight back. */
function old<T>(f: () => T): T {
  const had = AI.own;
  AI.own = 0;
  try { return f(); } finally { AI.own = had; }
}

describe('the list', () => {
  it('names rows of the tree that give fighters or bombers their next machines, for the great powers only', () => {
    expect(AI.own).toBeGreaterThan(0);
    expect(Object.keys(AI.arms!).sort()).toEqual([...GREAT].sort());
    for (const [nat, ids] of Object.entries(AI.arms!)) {
      expect(new Set(ids).size, nat).toBe(ids.length);
      for (const id of ids) {
        const t = techById(id)!;
        expect(t, `${nat} ${id}`).toBeDefined();
        expect(['fighters', 'bombers'], `${nat} ${id}`).toContain(t.field);
      }
      // Every country's fighters wait on the same row, so every staff has it: no air force is left a mark behind for good.
      expect(ids, nat).toContain('escorts');
    }
    // The Lancaster waits on Four-engined bombers, and Britain's staff takes it before anything else of its list.
    expect(AI.arms!.UK[0]).toBe('heavybombers');
    expect(AI.arms!.USA).toContain('heavybombers');
    // The weight outbids the cheapest plain row there is (a first step in the staff's first branch), wherever the air
    // branch stands in that staff's order and wherever the row stands in its list.
    for (const [nat, ids] of Object.entries(AI.arms!)) {
      const order = TECH.ai.order[nat] ?? TECH.ai.order._default;
      ids.forEach((id, k) => {
        const t = techById(id)!;
        expect(t.tier * TECH.ai.tier + order.indexOf(t.branch) * TECH.ai.branch - (AI.own! - k), `${nat} ${id}`).toBeLessThan(TECH.ai.tier);
      });
    }
  });
});

describe('a staff with a free team', () => {
  it('takes up its own rows once their year has come, the first of its list first, and never before', () => {
    const g = fresh();
    grantTech(g, 'UK', 'mediumbombers');
    // 1941: the rows are a year ahead of their time, and the staff keeps to its own time.
    for (const nat of GREAT) expect(AI.arms![nat], nat).not.toContain(staffPick(g, nat, jan(1942) - 1));
    // January 1942: Britain begins the heavy bomber, then the fighter; then it goes back to its navy.
    expect(staffPick(g, 'UK', jan(1942))).toBe('heavybombers');
    grantTech(g, 'UK', 'heavybombers');
    expect(staffPick(g, 'UK', jan(1942))).toBe('escorts');
    grantTech(g, 'UK', 'escorts');
    expect(AI.arms!.UK).not.toContain(staffPick(g, 'UK', jan(1942)));
    // The other five begin the fighter; America then the bomber.
    for (const nat of ['GER', 'FRA', 'ITA', 'SOV', 'USA']) expect(staffPick(g, nat, jan(1942)), nat).toBe('escorts');
    grantTech(g, 'USA', 'escorts');
    expect(staffPick(g, 'USA', jan(1942))).toBe('heavybombers');
    // Nor does a staff begin one early where its cheaper rows are done: a campaign opened in December 1941, with two
    // years of each staff's own choices behind it, finds no team on them and none of them researched.
    const dec41 = opened(jan(1942) - 1);
    for (const nat of GREAT) {
      const s = techOf(dec41, nat)!;
      for (const id of AI.arms![nat]) expect([...s.done, ...s.work.map((w) => w.id)], `${nat} ${id}`).not.toContain(id);
    }
    // Begun in its own year, the row takes its plain months.
    expect(monthsFor(techById('heavybombers')!, jan(1942))).toBe(TECH.months[3]);
  });

  it('still needs what the row needs, and a country with no list chooses as before', () => {
    const g = fresh();
    // Britain begins the war without Medium bombers, and the heavy bomber stands on them.
    expect(hasTech(g, 'UK', 'mediumbombers')).toBe(false);
    expect(staffPick(g, 'UK', jan(1942))).not.toBe('heavybombers');
    for (const nat of ['SWE', 'HUN', 'TUR', 'POL']) {
      expect(AI.arms![nat], nat).toBeUndefined();
      const now = staffPick(g, nat, jan(1942));
      expect(old(() => staffPick(g, nat, jan(1942))), nat).toBe(now);
    }
  });

  it('chose otherwise before: the weight at 0 gives the old order back', () => {
    const g = fresh();
    grantTech(g, 'UK', 'mediumbombers');
    old(() => { for (const nat of GREAT) expect(AI.arms![nat], nat).not.toContain(staffPick(g, nat, jan(1942))); });
    // What a fuel-short staff, a bombed one or the player's own advisers before a winter put first still comes first.
    const h = startOpen(createGame(3, null));
    grantTech(h, 'GER', 'winterkit');
    for (const nat of GREAT) expect(outOfTree(h, techById(AI.arms![nat][0])), nat).toBe(false);
  });
});

describe('a campaign opened in a later year', () => {
  it('finds Britain flying Lancasters by the summer of 1943, by its research and not by the date', () => {
    // January 1942: the row's year has only come, and the raid is still the Wellington's.
    const early = opened(jan(1942));
    expect(hasTech(early, 'UK', 'heavybombers')).toBe(false);
    expect(bomberOf('UK', designYear(early, 'UK', 'bombers'))).toBe('Wellington');
    // July 1943: researched, and the Commonwealth's raids fly her.
    const g = opened(jan(1943) + 6);
    expect(hasTech(g, 'UK', 'heavybombers')).toBe(true);
    expect(bomberOf('UK', designYear(g, 'UK', 'bombers'))).toBe('Lancaster');
    // A Britain that has not researched it flies the Wellington in the same month: the date gives nothing.
    techOf(g, 'UK')!.done = techOf(g, 'UK')!.done.filter((id) => id !== 'heavybombers');
    expect(bomberOf('UK', designYear(g, 'UK', 'bombers'))).toBe('Wellington');
    // The fault as it was found: with the old order the same month has no Lancaster, and none in January 1944.
    old(() => {
      expect(hasTech(opened(jan(1943) + 6), 'UK', 'heavybombers')).toBe(false);
      expect(bomberOf('UK', designYear(opened(jan(1944)), 'UK', 'bombers'))).toBe('Wellington');
    });
  }, 120000);

  it('moves every great power\'s fighters on within the same half year, so no air force is left behind', () => {
    const before = opened(jan(1942));
    for (const nat of GREAT) expect(hasTech(before, nat, 'escorts'), nat).toBe(false);
    const g = opened(jan(1943) + 6);
    for (const nat of GREAT) expect(hasTech(g, nat, 'escorts'), nat).toBe(true);
    // Germany's newer fighter and the Soviet one are in the field; America's waits for 1944 as it always did.
    expect(fighterOf('GER', designYear(g, 'GER', 'fighters'))).toBe('Fw190');
    expect(fighterOf('SOV', designYear(g, 'SOV', 'fighters'))).toBe('Yak');
    expect(fighterOf('USA', designYear(g, 'USA', 'fighters'))).toBe('Warhawk');
    expect(fighterOf('USA', designYear(opened(jan(1944)), 'USA', 'fighters'))).toBe('Mustang');
    // With the old order nobody's fighters had moved by then.
    old(() => { const h = opened(jan(1943) + 6); for (const nat of GREAT) expect(hasTech(h, nat, 'escorts'), nat).toBe(false); });
    // A staff gives up nothing else for it: as many rows done by January 1944 as before, to within one.
    const now = opened(jan(1944)), was = old(() => opened(jan(1944)));
    for (const nat of GREAT) expect(Math.abs(techOf(now, nat)!.done.length - techOf(was, nat)!.done.length), nat).toBeLessThanOrEqual(1);
  }, 120000);
});

describe('the research page of the 3D game', () => {
  it('says which aircraft the row brings to the player\'s own squadrons, and nothing where it brings none', () => {
    // Britain: the Lancaster waits on Four-engined bombers. Its Spitfire does not wait on Long-range fighters.
    expect(pageRule('UK', 'heavybombers')).toBe('Bombers that get through do 8% more damage. Your bomber squadrons fly the Lancaster in place of the Wellington once this is researched.');
    expect(pageRule('UK', 'escorts')).toBe('Fighters fight 8% harder.');
    // The fighters of Germany, the Soviet Union and Italy; America's Mustang also waits for its own year.
    expect(pageRule('GER', 'escorts')).toBe('Fighters fight 8% harder. Your fighter squadrons fly the Fw 190 in place of the Bf 109 once this is researched.');
    expect(pageRule('SOV', 'escorts')).toBe('Fighters fight 8% harder. Your fighter squadrons fly the Yak once this is researched.');
    expect(pageRule('ITA', 'escorts')).toBe('Fighters fight 8% harder. Your fighter squadrons fly the C.202 once this is researched.');
    expect(pageRule('USA', 'escorts')).toBe('Fighters fight 8% harder. Your fighter squadrons fly the Mustang in place of the P-40 once this is researched, from 1944 at the earliest.');
    // America's and Germany's bombers are the same machines with or without the row, and no other row names an aircraft.
    for (const nat of ['USA', 'GER']) expect(pageRule(nat, 'heavybombers'), nat).toBe('Bombers that get through do 8% more damage.');
    expect(pageRule('UK', 'mediumbombers')).toBe('Bombers that get through do 8% more damage.');
    expect(pageRule('GER', 'jets')).toBe('Fighters fight 8% harder.');
  }, 120000);

  it('says it as a fact once the row is researched', () => {
    // A campaign opened in January 1944: both staffs have had the rows since 1943.
    expect(pageRule('UK', 'heavybombers', jan(1944))).toBe('Bombers that get through do 8% more damage. Your bomber squadrons fly the Lancaster in place of the Wellington.');
    expect(pageRule('USA', 'escorts', jan(1944))).toBe('Fighters fight 8% harder. Your fighter squadrons fly the Mustang in place of the P-40.');
    // July 1943: America has the row, and the Mustang still waits for its year.
    expect(pageRule('USA', 'escorts', jan(1943) + 6)).toBe('Fighters fight 8% harder. From 1944 your fighter squadrons fly the Mustang in place of the P-40.');
  }, 120000);

  it('tells a dominion whose research brings the machine, since it cannot research the row itself', () => {
    // (The playtest, 22 December 2026: Canada still flew the Wellington in September 1943 beside a Britain whose
    // player never took the row. That is the rule, rider b542: the dominions have the four-engined bomber on British
    // designs once Britain has it. So the page must not promise Canada a research of its own.)
    expect(pageRule('CAN', 'heavybombers')).toBe('Bombers that get through do 8% more damage. Your bomber squadrons fly the Lancaster in place of the Wellington once the United Kingdom has researched this.');
    expect(whyNotResearch(createdFor('CAN'), 'CAN', 'heavybombers')).toMatch(/British designs once the United Kingdom has/);
    // Canada's fighters are her own research, and the Spitfire flies with or without the row: nothing is added.
    expect(pageRule('CAN', 'escorts')).toBe('Fighters fight 8% harder.');
    // January 1944: Britain's staff has had the row since 1943, Canada has it with her, and the page says it as a fact.
    expect(pageRule('CAN', 'heavybombers', jan(1944))).toBe('Bombers that get through do 8% more damage. Your bomber squadrons fly the Lancaster in place of the Wellington.');
    // The rule the sentence tells of: a dominion flies the Lancaster in the month Britain has her, and not before.
    const g = opened(jan(1943) + 6);
    expect(hasTech(g, 'CAN', 'heavybombers')).toBe(true);
    expect(bomberOf('CAN', designYear(g, 'CAN', 'bombers'))).toBe('Lancaster');
    const none = opened(jan(1942));
    expect(hasTech(none, 'UK', 'heavybombers')).toBe(false);
    expect(hasTech(none, 'CAN', 'heavybombers')).toBe(false);
    expect(bomberOf('CAN', designYear(none, 'CAN', 'bombers'))).toBe('Wellington');
  }, 120000);

  it('names the same aircraft the battle draws: the words are read from the functions that pick the models', () => {
    for (const nat of GREAT) {
      const words = pageRule(nat, 'escorts');
      const was = fighterOf(nat, 1941), later = [1943, 1944, 1945].map((y) => fighterOf(nat, y)).find((m) => m !== was);
      expect(/squadrons fly/.test(words), nat).toBe(!!later && !later.includes(':'));
    }
    expect(/Lancaster/.test(pageRule('UK', 'heavybombers'))).toBe(bomberOf('UK', 1942) === 'Lancaster' && bomberOf('UK', 1941) === 'Wellington');
  }, 120000);
});

describe('the month report names the aircraft a finished research brings (the playtest, 22 December 2026)', () => {
  /** Britain's player in January 1942, one research a month from done; his month ended, and the report's research rows. */
  function reportAfter(id: string): { text: string; tip: string }[] {
    TC().start({ human: 'UK', from: jan(1942), view: 'grand', seed: 7, world: true });
    const g = loadGame((TC().save() as { text: string }).text)!;
    const mine = techOf(g, 'UK')!;
    mine.done = mine.done.filter((d) => d !== id);
    mine.work = [{ id, left: 1, of: 6 }];
    TC().load(saveGame(g));
    const told = TC().endMonth() as { month: { home?: { text: string; tip: string }[] } | null };
    return (told.month?.home ?? []).filter((l) => l.text.startsWith('Research complete'));
  }

  it('Four-engined bombers: the Lancaster by name, and the research page\'s sentence as the row\'s tip', () => {
    expect(reportAfter('heavybombers')).toEqual([{ ...{ text: 'Research complete: Four-engined bombers (Lancaster)', tip: 'Your bomber squadrons fly the Lancaster in place of the Wellington.' } }].map((x) => expect.objectContaining(x)));
  });

  it('a research that brings no aircraft reads as it always did', () => {
    expect(reportAfter('sonar').map((r) => [r.text, r.tip])).toEqual([[`Research complete: ${techById('sonar')!.name}`, '']]);
  });
});

