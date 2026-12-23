// He has read your book (release 2; Brian, 23 December 2026 02:52Z, "keep going" on the idea as it was put to him:
// attack three times by the same road and the enemy waits there). src/campaign/foreseen.ts, data/campaign/foreseen.json,
// behind the switch g.flags.foreseen. The gate: off, nothing is written and nothing read. On, the holder of a province
// who has thrown one side's attacks back from it in `times` different months of the last `window` expects the next
// one there: his troops defend it `defence` stronger against that side, a computer staff keeps a reserve in the place,
// and the player is told, as the attacker and as the holder alike. Only battles fought for the ground are read.
import { afterEach, describe, expect, it } from 'vitest';
import { FORESEEN, attackNoted, expectedAt, expectedLine, foreseenHelp, foreseenLine, foreseenMul, foreseenOn, foreseenStaging, foreseenWatch, setForeseen } from '../src/campaign/foreseen';
import { allied, assess, atWar, createGame, declareWar } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen, staffPhase } from '../src/campaign/staff';
import { beginHuman, candidates, endHuman, humanUp, orderAttack, previewAttack, stepAI } from '../src/campaign/turn';
import type { BattleReport, Corps, Game, PlanPhase } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const WAS = { ...FORESEEN };

afterEach(() => { foreseenWatch.tell = null; Object.assign(FORESEEN, WAS); });

/** A grand campaign the player leads (seed 3), his first month open, at war with Germany, the rule on or off. */
function opened(me = 'FRA', on = true, seed = 3): Game {
  const g = startOpen(createGame(seed, me));
  if (on) setForeseen(g, true);
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  if (!atWar(g, me, 'GER')) declareWar(g, 'GER', me);
  delete g.intel.foreseen;
  return g;
}
const clone = (g: Game): Game => loadGame(saveGame(g))!;
const field = (g: Game, nat: string, reg: number): Corps[] => g.regions[reg].units.filter((c) => !c.dead && c.nat === nat && c.kind !== 'fort');
/** A province one country holds, with its field corps in it, beside ground the other holds with field corps in it. */
function frontier(g: Game, holder: string, other: string): number {
  const r = g.regions.find((x) => x.ctrl === holder && field(g, holder, x.id).length > 0 && x.nb.some((j) => g.regions[j].ctrl === other && field(g, other, j).length > 0));
  expect(r, `a province of ${holder} on the frontier of ${other}`).toBeDefined();
  return r!.id;
}
/** An attack on a province thrown back, as the battle's booking reports it (as much as the rule reads). */
const thrown = (g: Game, at: number, attNat: string, more: Partial<BattleReport> = {}): BattleReport => ({
  id: 9001, turn: g.turn, week: 1, region: at, regionName: g.regions[at].name, attNat, defNat: g.regions[at].ctrl, attackers: [], defenders: [],
  lines: [], aPower: 1, dPower: 2, odds: 0.5, level: 'Defeat', taken: false, attLost: 0, defLost: 0, prisoners: 0, ...more,
} as unknown as BattleReport);
/** Attacks thrown back in this many months running, the last of them this month. */
function months(g: Game, at: number, attNat: string, n: number): void {
  for (let k = 0; k < n; k++) { if (k) g.turn++; attackNoted(g, thrown(g, at, attNat)); }
}
const heads = (g: Game, from = 0): string[] => g.headlines.slice(from).map((h) => h.head ?? '').filter(Boolean);
const defend: PlanPhase = { posture: 'defend' } as PlanPhase;

describe('He has read your book: the switch', () => {
  it('off, nothing is written and nothing is read', () => {
    const g = opened('FRA', false), at = frontier(g, 'GER', 'FRA');
    expect(foreseenOn(g)).toBe(false);
    const before = saveGame(g);
    months(g, at, 'FRA', 3);
    g.turn -= 2;
    expect(saveGame(g)).toBe(before);
    expect(g.intel.foreseen).toBeUndefined();
    expect(foreseenMul(g, 'FRA', g.regions[at])).toBe(1);
    expect(expectedAt(g, g.regions[at], 'FRA')).toBe(false);
    expect(foreseenLine(g, at)).toBeNull();
    expect(foreseenStaging(g, 'GER', defend)).toEqual({});
    expect(foreseenHelp(g)).toMatch(/is off/);
  });

  it('switched off again, every lesson is forgotten', () => {
    const g = opened(), at = frontier(g, 'GER', 'FRA');
    months(g, at, 'FRA', 3);
    expect(expectedAt(g, g.regions[at], 'FRA')).toBe(true);
    expect(setForeseen(g, false)).toBe(true);
    expect(g.intel.foreseen).toBeUndefined();
    expect(g.flags.foreseen).toBeUndefined();
    expect(foreseenMul(g, 'FRA', g.regions[at])).toBe(1);
  });

  it('it is a rule of the grand campaign only', () => {
    const g = createGame(3, 'FRA');
    expect(setForeseen(g, true)).toBe(false);
    expect(foreseenOn(g)).toBe(false);
  });
});

describe('He has read your book: the lesson', () => {
  it('is drawn from attacks thrown back in three different months of six, not before', () => {
    const g = opened(), at = frontier(g, 'GER', 'FRA'), r = g.regions[at];
    months(g, at, 'FRA', 2);
    expect(expectedAt(g, r, 'FRA')).toBe(false);
    expect(foreseenMul(g, 'FRA', r)).toBe(1);
    g.turn++; attackNoted(g, thrown(g, at, 'FRA'));
    expect(expectedAt(g, r, 'FRA')).toBe(true);
    expect(foreseenMul(g, 'FRA', r)).toBeCloseTo(1 + FORESEEN.defence, 9);
  });

  it('three attacks in one month are one month', () => {
    const g = opened(), at = frontier(g, 'GER', 'FRA');
    for (let k = 0; k < 3; k++) attackNoted(g, thrown(g, at, 'FRA'));
    expect(g.intel.foreseen!.hits[at]).toHaveLength(1);
    expect(expectedAt(g, g.regions[at], 'FRA')).toBe(false);
  });

  it('the months need not run on, as long as three fall within six', () => {
    const g = opened(), at = frontier(g, 'GER', 'FRA'), r = g.regions[at];
    attackNoted(g, thrown(g, at, 'FRA'));
    g.turn += 2; attackNoted(g, thrown(g, at, 'FRA'));
    g.turn += 3; attackNoted(g, thrown(g, at, 'FRA'));
    expect(expectedAt(g, r, 'FRA')).toBe(true);
    // (A month later the first of them is seven months back: the lesson lapses.)
    g.turn += 1;
    expect(expectedAt(g, r, 'FRA')).toBe(false);
    expect(foreseenMul(g, 'FRA', r)).toBe(1);
  });

  it('holds against the side that made the habit, and nobody else', () => {
    const g = opened(), at = frontier(g, 'GER', 'FRA'), r = g.regions[at];
    months(g, at, 'FRA', 3);
    const friend = Object.keys(g.nations).find((n) => n !== 'FRA' && g.nations[n].alive && allied(g, n, 'FRA') && atWar(g, n, 'GER'));
    if (friend) expect(expectedAt(g, r, friend), `${friend} fights beside France`).toBe(true);
    const other = Object.keys(g.nations).find((n) => g.nations[n].alive && !allied(g, n, 'FRA') && !allied(g, n, 'GER') && n !== 'GER')!;
    expect(expectedAt(g, r, other)).toBe(false);
    expect(foreseenMul(g, other, r)).toBe(1);
  });

  it('is not drawn from a field lost, ground given up, a breakout or a storm of the town', () => {
    const g = opened(), at = frontier(g, 'GER', 'FRA');
    for (const more of [{ siege: true }, { yielded: true }, { breakout: true }, { town: true }] as Partial<BattleReport>[]) {
      attackNoted(g, thrown(g, at, 'FRA', more));
      g.turn++;
    }
    expect(g.intel.foreseen?.hits[at]).toBeUndefined();
  });

  it('ground that changes hands forgets what its last holder had learned', () => {
    const g = opened(), at = frontier(g, 'GER', 'FRA'), r = g.regions[at];
    months(g, at, 'FRA', 3);
    expect(Object.keys(foreseenStaging(g, 'GER', defend))).toContain(r.name);
    expect(g.intel.foreseen!.kept![`GER:${at}`]).toBeDefined();
    attackNoted(g, thrown(g, at, 'FRA', { taken: true }));
    expect(g.intel.foreseen!.hits[at]).toBeUndefined();
    expect(g.intel.foreseen!.kept![`GER:${at}`]).toBeUndefined();
    expect(expectedAt(g, r, 'FRA')).toBe(false);
  });

  it('what is past its use is dropped as new attacks are noted', () => {
    const g = opened(), at = frontier(g, 'GER', 'FRA'), other = frontier(g, 'FRA', 'GER');
    attackNoted(g, thrown(g, at, 'FRA'));
    g.turn += FORESEEN.window + 1;
    attackNoted(g, thrown(g, other, 'GER'));
    expect(g.intel.foreseen!.hits[at]).toBeUndefined();
    expect(g.intel.foreseen!.hits[other]).toHaveLength(1);
  });

  it("with 'against' set to the player, only his attacks are read", () => {
    const g = opened(), mine = frontier(g, 'FRA', 'GER'), his = frontier(g, 'GER', 'FRA');
    FORESEEN.against = 'player';
    months(g, mine, 'GER', 3);
    expect(expectedAt(g, g.regions[mine], 'GER')).toBe(false);
    g.turn -= 2;
    months(g, his, 'FRA', 3);
    expect(expectedAt(g, g.regions[his], 'FRA')).toBe(true);
  });

  it('a saved war keeps its lessons', () => {
    const g = opened(), at = frontier(g, 'GER', 'FRA');
    months(g, at, 'FRA', 3);
    foreseenStaging(g, 'GER', defend);
    const back = clone(g);
    expect(back.intel.foreseen).toEqual(g.intel.foreseen);
    expect(expectedAt(back, back.regions[at], 'FRA')).toBe(true);
  });
});

describe('He has read your book: the battle', () => {
  it('the defence of the place is 15% stronger against him, and the ticket says so', () => {
    const g = opened(), at = frontier(g, 'GER', 'FRA'), r = g.regions[at];
    const going = candidates(g, r);
    expect(going.length).toBeGreaterThan(0);
    const before = assess(g, going, r);
    expect(before.lines.some((l) => l.label === 'Expected')).toBe(false);
    months(g, at, 'FRA', 3);
    g.turn -= 2; // (the same month's table as `before`: only the record differs)
    for (const h of g.intel.foreseen!.hits[at]) h.t -= 2;
    const after = assess(g, going, r);
    expect(after.A).toBeCloseTo(before.A, 6);
    expect(after.D / before.D).toBeCloseTo(1 + FORESEEN.defence, 6);
    expect(after.odds).toBeLessThan(before.odds);
    const line = after.lines.find((l) => l.label === 'Expected');
    expect(line?.value).toMatch(/thrown back in 3 of the last 6 months/);
    expect(line?.effect).toBe('Defence up 15%');
    expect(expectedLine(g, 'FRA', r)).toEqual(line);
  });

  it('a real attack thrown back is noted by the battle itself, and a place taken is forgotten', () => {
    const g = opened(), at = frontier(g, 'GER', 'FRA'), r = g.regions[at];
    const one = candidates(g, r).slice(0, 1);
    const view = previewAttack(g, one, r);
    expect(view).not.toBeNull();
    const rep = orderAttack(g, one, r);
    expect(rep).not.toBeNull();
    const noted = g.intel.foreseen?.hits[at] ?? [];
    if (rep!.taken || rep!.siege) expect(noted).toHaveLength(0);
    else expect(noted).toEqual([{ t: g.turn, by: 'FRA', def: 'GER' }]);
  });

  it('the player gains the same where an enemy keeps coming at a province of his', () => {
    const g = opened(), at = frontier(g, 'FRA', 'GER'), r = g.regions[at];
    months(g, at, 'GER', 3);
    expect(foreseenMul(g, 'GER', r)).toBeCloseTo(1 + FORESEEN.defence, 9);
    const from = r.nb.map((j) => g.regions[j]).find((x) => x.ctrl === 'GER' && field(g, 'GER', x.id).length > 0)!;
    const a = assess(g, field(g, 'GER', from.id), r);
    expect(a.lines.some((l) => l.label === 'Expected')).toBe(true);
  });
});

describe('He has read your book: what the player is told', () => {
  it('the month his habit is one, the news says the enemy waits for him there, once', () => {
    const g = opened(), at = frontier(g, 'GER', 'FRA');
    const seen: string[] = [];
    foreseenWatch.tell = (e) => seen.push(e.what);
    months(g, at, 'FRA', 2);
    expect(heads(g).filter((h) => /waits for you/.test(h))).toHaveLength(0);
    const mark = g.headlines.length;
    g.turn++; attackNoted(g, thrown(g, at, 'FRA'));
    const told = g.headlines.slice(mark).filter((h) => /^The enemy waits for you /.test(h.head ?? ''));
    expect(told).toHaveLength(1);
    expect(told[0].text).toMatch(/^Three times since \w+ your attacks (in|at) .* have been thrown back\. The German staff has read your book/);
    expect(told[0].text).not.toMatch(/ in in | at at /);
    expect(told[0].text).toMatch(/15% stronger/);
    expect(told[0].region).toBe(at);
    // (A fourth month of it is no news.)
    g.turn++; attackNoted(g, thrown(g, at, 'FRA'));
    expect(g.headlines.slice(mark).filter((h) => /waits for you/.test(h.head ?? ''))).toHaveLength(1);
    expect(seen).toEqual(['waits']);
  });

  it('the month an enemy has made a habit of a province of his, his staff says so', () => {
    const g = opened(), at = frontier(g, 'FRA', 'GER');
    const mark = g.headlines.length;
    months(g, at, 'GER', 3);
    const told = g.headlines.slice(mark).filter((h) => /^The enemy keeps coming /.test(h.head ?? ''));
    expect(told).toHaveLength(1);
    expect(told[0].text).toMatch(/^Three times since \w+ the enemy has attacked .* and been thrown back\. Your staff has read his book/);
  });

  it('between two computer staffs nothing is told', () => {
    const g = opened('FRA'), mark = g.headlines.length;
    const r = g.regions.find((x) => x.ctrl === 'GER' && x.nb.some((j) => g.regions[j].ctrl === 'POL')) ?? g.regions.find((x) => x.ctrl === 'GER')!;
    const foe = Object.keys(g.nations).find((n) => n !== 'FRA' && g.nations[n].alive && atWar(g, n, 'GER') && !allied(g, n, 'FRA'));
    if (!foe) return; // (every enemy of Germany's stands with France in this war: nothing to show)
    months(g, r.id, foe, 3);
    expect(heads(g, mark).filter((h) => /waits for you|keeps coming/.test(h))).toHaveLength(0);
  });

  it('his attack card warns him one failed attack ahead, from his own battles alone', () => {
    const g = opened(), at = frontier(g, 'GER', 'FRA');
    expect(foreseenLine(g, at)).toBeNull();
    months(g, at, 'FRA', 1);
    expect(foreseenLine(g, at)).toBeNull();
    g.turn++; attackNoted(g, thrown(g, at, 'FRA'));
    const warn = foreseenLine(g, at)!;
    expect(warn.label).toBe('Your habit');
    expect(warn.value).toBe('Attacks here were thrown back in 2 of the last 6 months');
    expect(warn.effect).toMatch(/once more and the enemy will expect you/);
    g.turn++; attackNoted(g, thrown(g, at, 'FRA'));
    // (Once it is a habit the ticket's own line stands; where the ticket has none, this one says it.)
    expect(foreseenLine(g, at, true)).toBeNull();
    expect(foreseenLine(g, at)?.label).toBe('Expected');
    // (Never for ground of his own side.)
    expect(foreseenLine(g, frontier(g, 'FRA', 'GER'))).toBeNull();
  });
});

describe('He has read your book: the staff keeps a reserve', () => {
  it('the corps that stand there and two more where there is room, the number fixed the day the lesson is drawn', () => {
    const g = opened(), at = frontier(g, 'GER', 'FRA'), r = g.regions[at];
    months(g, at, 'FRA', 2);
    expect(foreseenStaging(g, 'GER', defend)).toEqual({});
    g.turn++; attackNoted(g, thrown(g, at, 'FRA'));
    const had = field(g, 'GER', at).length;
    const seen: string[] = [];
    foreseenWatch.tell = (e) => seen.push(`${e.what} ${e.want ?? ''}`.trim());
    const first = foreseenStaging(g, 'GER', defend);
    expect(first[r.name]).toBeGreaterThanOrEqual(had);
    expect(first[r.name]).toBeLessThanOrEqual(had + FORESEEN.corps);
    expect(g.intel.foreseen!.kept![`GER:${at}`]).toEqual({ want: first[r.name], had, since: g.turn });
    // (More corps come: the number does not climb after them.)
    const spare = g.corps.find((c) => c.nat === 'GER' && !c.dead && c.kind === 'inf' && c.reg !== at)!;
    g.regions[spare.reg].units = g.regions[spare.reg].units.filter((u) => u !== spare);
    spare.reg = at; r.units.push(spare);
    g.turn++;
    expect(foreseenStaging(g, 'GER', defend)[r.name]).toBe(first[r.name]);
    expect(seen).toEqual([`kept ${first[r.name]}`]);
  });

  it('a province its own blow goes out from is left to the blow, and the lesson is kept', () => {
    const g = opened(), at = frontier(g, 'GER', 'FRA'), r = g.regions[at];
    months(g, at, 'FRA', 3);
    const french = r.nb.map((j) => g.regions[j]).find((x) => x.ctrl === 'FRA')!;
    expect(foreseenStaging(g, 'GER', { posture: 'attack', enemies: ['FRA'] } as PlanPhase)).toEqual({});
    expect(foreseenStaging(g, 'GER', { posture: 'defend', targets: [french.name] } as PlanPhase)).toEqual({});
    expect(expectedAt(g, r, 'FRA')).toBe(true);
    // (An offensive against somebody else leaves this front its reserve.)
    expect(Object.keys(foreseenStaging(g, 'GER', { posture: 'attack', enemies: ['POL'] } as PlanPhase))).toContain(r.name);
  });

  it('the reserve is let go when the lesson lapses, and the player keeps no reserve by this rule', () => {
    const g = opened(), at = frontier(g, 'GER', 'FRA'), r = g.regions[at], mine = frontier(g, 'FRA', 'GER');
    months(g, at, 'FRA', 3);
    expect(Object.keys(foreseenStaging(g, 'GER', defend))).toContain(r.name);
    const seen: string[] = [];
    foreseenWatch.tell = (e) => seen.push(e.what);
    g.turn += FORESEEN.window;
    expect(foreseenStaging(g, 'GER', defend)).toEqual({});
    expect(g.intel.foreseen!.kept![`GER:${at}`]).toBeUndefined();
    expect(seen).toEqual(['let go']);
    months(g, mine, 'GER', 3);
    expect(foreseenStaging(g, 'FRA', defend)).toEqual({});
  });

  it("the staff's own plan carries it: Germany's month after the third attack keeps the place", () => {
    const g = opened(), at = frontier(g, 'GER', 'FRA'), r = g.regions[at];
    for (let m = 0; m < 3; m++) {
      attackNoted(g, thrown(g, at, 'FRA'));
      endHuman(g);
      for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
      beginHuman(g);
    }
    expect(r.ctrl).toBe('GER');
    expect(g.intel.foreseen!.kept?.[`GER:${at}`]).toBeDefined();
    const ph = staffPhase(g, 'GER');
    // (While its army is brought across for a blow of its own the plan holds nobody anywhere: the lesson stands all the same.)
    if (ph && ph.posture === 'defend') expect(ph.staging?.[r.name]).toBe(g.intel.foreseen!.kept![`GER:${at}`].want);
    expect(expectedAt(g, r, 'FRA')).toBe(true);
  }, 120_000);
});

describe('He has read your book: the 3D game', () => {
  const root = 'unreal/TheaterCommand/Source/TheaterCommand/';

  it('the act switches it, the view says so, and the war goes on', () => {
    const tc = TC();
    tc.start({ human: 'FRA', view: 'grand', seed: 3, world: true });
    expect(tc.view().foreseen).toBe(false);
    const on = tc.act('foreseenrule:on');
    expect(on.ok).toBe(true);
    expect(on.note).toMatch(/^He has read your book is on/);
    expect(tc.view().foreseen).toBe(true);
    const off = tc.act('foreseenrule:off');
    expect(off.ok).toBe(true);
    expect(off.note).toMatch(/is off/);
    expect(tc.view().foreseen).toBe(false);
  });

  it('the ship row is there and off, with its Options row, its handler and its view field', () => {
    expect(readFileSync(`${root}Release2Ship.cpp`, 'utf8')).toMatch(/\{ TEXT\("foreseen"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("foreseenrule"\), (true|false),/);
    const pc = readFileSync(`${root}Campaign/CampaignPlayerController.cpp`, 'utf8');
    expect(pc).toContain('Add(TEXT("foreseenrule"), TEXT("He has read your book")');
    expect(pc).toContain('else if (Id == TEXT("foreseenrule"))');
    expect(pc).toContain('Now.bForeseen ? TEXT("ON") : TEXT("OFF"), Now.bForeseen');
    expect(readFileSync(`${root}Campaign/CampaignView.h`, 'utf8')).toContain('bool bForeseen = false;');
    expect(readFileSync(`${root}Campaign/CampaignSession.cpp`, 'utf8')).toContain('TryGetBoolField(TEXT("foreseen"), Out.bForeseen)');
    // (A long attack card opens folded to its main lines: the warning and the defence that waits are among them, by the
    // very labels the rules write.)
    const key = /static const TCHAR\* const Key\[\] = \{([^}]*)\}/.exec(pc)?.[1] ?? '';
    expect(key).toContain('TEXT("Your habit")');
    expect(key).toContain('TEXT("Expected")');
    // (The Options words say the data's own numbers.)
    expect(pc).toMatch(/three of six months[^"]*15% stronger/);
    expect([FORESEEN.times, FORESEEN.window, FORESEEN.defence]).toEqual([3, 6, 0.15]);
  });
});
