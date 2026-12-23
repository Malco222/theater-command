// Three ways to check a spy report (release 2; pitched to Brian on 11 December 2026, his "go" of 22 December 2026 02:54Z):
// prisoners talk, night patrols, neutral newspapers, each behind its own switch in the campaign (spychecks.ts). Off,
// every war plays out as before.
import { afterEach, describe, expect, it } from 'vitest';
import { assess, atWar, createGame, resolveBattle } from '../src/campaign/game';
import { blocked } from '../src/campaign/rivers';
import { inOrAt, townName } from '../src/campaign/towns';
import { SIGHT, corpsKnown, sightOf } from '../src/campaign/intel';
import { ghostsOf, reportView, setLiesRule } from '../src/campaign/spyreport';
import {
  CHECKS, checkPress, checksMonth, paperCost, papersFor, papersLive, papersOn, patrolFrom, patrolRisk, patrolsOn, patrolsOut, pressInSight, pressOf, prisonersOn, prisonersTalk, readPaper, readsPaper,
  sendPatrol, setPapersRule, setPatrolsRule, setPrisonersRule, waryMul, whyNoPaper, whyNoPatrol, whyNotNeutral,
} from '../src/campaign/spychecks';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { BattleReport, Corps, Game, Ghost, PressStory } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

const free = (seed = 7, human: string | null = 'FRA'): Game => startOpen(createGame(seed, human));
const keep = structuredClone(CHECKS);
afterEach(() => { Object.assign(CHECKS.patrol, structuredClone(keep.patrol)); Object.assign(CHECKS.papers, structuredClone(keep.papers)); });
const field = (g: Game, nat: string, reg: number): Corps[] => g.regions[reg].units.filter((c) => !c.dead && c.nat === nat && c.kind !== 'fort');
const divs = (xs: Corps[]): number => Math.round(xs.reduce((s, c) => s + c.divs, 0));
function nextMonth(g: Game): void {
  endHuman(g);
  let guard = 0;
  while (!humanUp(g) && guard++ < 60) stepAI(g);
  beginHuman(g);
}
/** A French corps beside a German province with a German army in it, and that province. */
function front(g: Game): { c: Corps; to: number } {
  for (const c of g.corps) {
    if (c.dead || c.nat !== 'FRA' || c.kind !== 'inf') continue;
    for (const j of g.regions[c.reg].nb) if (g.regions[j].ctrl === 'GER' && field(g, 'GER', j).length && !blocked(g, c, g.regions[j])) return { c, to: j };
  }
  throw new Error('no French corps beside a German army');
}
const ghost = (g: Game, reg: number, id = 900): Ghost => {
  const x: Ghost = { id, nat: 'GER', reg, corps: 2, divs: 6, kind: 'arm', by: 0, turn: g.turn, eyes: false };
  (g.intel.ghosts ??= []).push(x);
  return x;
};
/** The player's corps attack a province and carry it: they are made strong enough that they always do. */
function winAt(g: Game, c: Corps, to: number) {
  c.divs = 40; c.str = 1; c.org = 1; c.xp = 1;
  const rep = resolveBattle(g, [c], g.regions[to]);
  expect(rep.taken).toBe(true);
  return rep;
}

describe('the switches', () => {
  it('are off in a new campaign, take only in the grand campaign, and are kept with the save', () => {
    const g = free();
    expect([prisonersOn(g), patrolsOn(g), papersOn(g)]).toEqual([false, false, false]);
    expect([setPrisonersRule(g, true), setPatrolsRule(g, true), setPapersRule(g, true)]).toEqual([true, true, true]);
    const h = loadGame(saveGame(g))!;
    expect([prisonersOn(h), patrolsOn(h), papersOn(h)]).toEqual([true, true, true]);
    setPrisonersRule(g, false); setPatrolsRule(g, false); setPapersRule(g, false);
    expect([prisonersOn(g), patrolsOn(g), papersOn(g)]).toEqual([false, false, false]);
    const old = createGame(7, 'FRA');
    expect([setPrisonersRule(old, true), setPatrolsRule(old, true), setPapersRule(old, true)]).toEqual([false, false, false]);
  });
});

describe('prisoners talk', () => {
  it('a battle he wins names the armies beside it, finds out the false reports there, and confirms the rest', () => {
    const g = free(); setLiesRule(g, true); setPrisonersRule(g, true);
    const { c, to } = front(g);
    const beside = g.regions[to].nb.filter((j) => j !== c.reg && g.regions[j].ctrl === 'GER' && field(g, 'GER', j).length);
    expect(beside.length).toBeGreaterThan(0);
    const x = ghost(g, beside[0]);
    expect(ghostsOf(g).length).toBe(1);
    const rep = winAt(g, c, to);
    expect(x.out?.how).toBe('prisoners');
    expect(x.out?.text).toMatch(new RegExp(`Prisoners taken ${inOrAt(g.regions[to])} say .* and no more: the further 2 armoured corps, about 6 divisions`));
    expect(ghostsOf(g)).toEqual([]);
    for (const j of beside) for (const d of field(g, 'GER', j)) expect(corpsKnown(g, d).level).toBe('exact');
    expect(rep.lines.find((l) => l.label === 'Prisoners talk')?.effect).toMatch(/One false report found out/);
    expect(g.headlines.some((h) => /Prisoners taken in .* name the armies beside it/.test(h.text))).toBe(true);
    // On the report: what an agent there says is CONFIRMED this month, and no longer the next.
    g.intel.agents.push({ id: 990, nat: 'FRA', name: 'Test', xp: 0, reg: beside[0], ready: g.turn, mission: 'watch', born: 0 });
    const line = (): string | undefined => reportView(g, new Set())!.lines.find((l) => l.reg === beside[0] && l.nat === 'GER' && l.checked !== 'FALSE')?.checked;
    expect(line()).toBe('CONFIRMED');
    g.turn++;
    checksMonth(g, 'FRA');
    expect(line()).toBe('NOT YET');
  });
  it('speaks of one corps as one, and names no corps where only a newspaper story stood beside the battle', () => {
    const g = free(); setLiesRule(g, true); setPrisonersRule(g, true);
    const { c, to } = front(g);
    const at = g.regions[to].nb.find((j) => j !== c.reg && g.regions[j].ctrl === 'GER' && field(g, 'GER', j).length)!;
    const x = ghost(g, at); x.corps = 1; x.divs = 1; x.kind = 'inf';
    winAt(g, c, to);
    expect(x.out?.text).toMatch(/ and no more: the further corps, about 1 division.* reported there was a German plant\.$/);
    // Empty ground all round, and one story of an army on it: the prisoners identify nobody.
    const h = free(); setLiesRule(h, true); setPrisonersRule(h, true); setPapersRule(h, true);
    const f = front(h);
    const beside = h.regions[f.to].nb.filter((j) => j !== f.c.reg);
    for (const j of beside) for (const d of field(h, 'GER', j)) { d.dead = true; }
    const empty = beside.find((j) => h.regions[j].ctrl === 'GER')!;
    h.intel.press = [{ id: 1, paper: 'lisbon', nat: 'GER', reg: empty, corps: 2, divs: 6, turn: h.turn }];
    // (Asked straight: in a whole battle the beaten corps would fall back beside it and be named.)
    const line = prisonersTalk(h, { taken: true, defLost: 5000, attLost: 0 } as BattleReport, h.regions[f.to], [f.c], []);
    expect(line).toMatchObject({ value: 'They say no army stands in the provinces beside this one', effect: 'A newspaper story of an army there is struck off' });
    expect(h.intel.press[0].out?.so).toBe(false);
  });
  it('says nothing after a battle lost, one too small to take prisoners, or one of another country', () => {
    const g = free(); setPrisonersRule(g, true);
    const { c, to } = front(g);
    c.divs = 0.05;
    const lost = resolveBattle(g, [c], g.regions[to]);
    expect(lost.taken).toBe(false);
    expect(lost.lines.some((l) => l.label === 'Prisoners talk')).toBe(false);
    const h = free(1, 'UK'); setPrisonersRule(h, true);
    const f = front(h);
    expect(winAt(h, f.c, f.to).lines.some((l) => l.label === 'Prisoners talk')).toBe(false);
  });
  it('told in a battle he held once his month was over, it is fresh news in the month he opens next', () => {
    const g = free(); setLiesRule(g, true); setPrisonersRule(g, true);
    const { c, to } = front(g);
    const german = field(g, 'GER', to)[0], home = c.reg;
    for (const d of field(g, 'FRA', home)) { d.divs = 30; d.str = 1; d.org = 1; }
    german.divs = 3; german.str = 1;
    g.phase = g.order.length - 1;
    const rep = resolveBattle(g, [german], g.regions[home]);
    expect(rep.taken).toBe(false);
    expect(rep.attLost).toBeGreaterThan(CHECKS.prisoners.men);
    expect(g.intel.told?.[to]?.turn).toBe(g.turn + 1);
    g.turn++; g.phase = g.order.indexOf('FRA');
    for (const d of field(g, 'GER', to)) expect(corpsKnown(g, d).level).toBe('exact');
  });
});

describe('night patrols', () => {
  it('go out from the corps beside the enemy, keep its moves, and come back next month with the truth', () => {
    const g = free(); setLiesRule(g, true); setPatrolsRule(g, true);
    const { to } = front(g);
    const x = ghost(g, to), c = patrolFrom(g, to)!;
    const ap = c.ap, was = c.str;
    CHECKS.patrol.caught = { _default: 0 };
    expect(sendPatrol(g, to)).toMatchObject({ corps: c.id, reg: to, sent: g.turn });
    expect(c.ap).toBe(ap);
    expect(whyNoPatrol(g, to)).toMatch(/already/);
    checksMonth(g, 'FRA');
    expect(x.out).toBeUndefined(); // (not before next month)
    g.turn++;
    checksMonth(g, 'FRA');
    expect(patrolsOut(g)).toEqual([]);
    expect(x.out?.how).toBe('patrol');
    expect((was - c.str) * c.divs * 15000).toBeCloseTo(CHECKS.patrol.home, -1);
    for (const d of field(g, 'GER', to)) expect(corpsKnown(g, d).level).toBe('exact');
    expect(g.headlines.some((h) => /The patrol .* is back: the false report is struck off, and your map shows what really stands there\./.test(h.text))).toBe(true);
  });
  it('says it counted outside the town where his map shows troops inside, and tells of none his map does not show', () => {
    const run = (known: boolean, gone = false) => {
      const g = free(); setLiesRule(g, true); setPatrolsRule(g, true);
      CHECKS.patrol.caught = { _default: 0 };
      const { to } = front(g), r = g.regions[to], x = ghost(g, to), far = g.corps.find((c) => !c.dead && c.nat === 'GER' && c.kind === 'inf' && c.reg !== to)!;
      // A German corps goes into the town, seen on the way in or not.
      const from = g.regions[far.reg]; from.units = from.units.filter((c) => c !== far); from.garr = from.garr?.filter((c) => c !== far);
      far.reg = to; (r.garr ??= []).push(far);
      if (known) (g.intel.known ??= {})[far.id] = g.turn; else for (const c of r.garr) delete g.intel.known?.[c.id];
      expect(sightOf(g)[to]).toBe(SIGHT.full);
      expect(sendPatrol(g, to)).not.toBeNull();
      if (gone) { r.units = r.units.filter((c) => c.nat !== 'GER'); g.intel.ghosts = []; }
      g.turn++;
      checksMonth(g, 'FRA');
      return { said: x.out?.text ?? '', news: g.headlines.map((h) => h.text).filter((t) => /^The patrol .* is back/.test(t)).join(), town: townName(r) === r.name ? 'the town' : townName(r) };
    };
    const a = run(true), b = run(false), c = run(true, true), d = run(false, true);
    expect(a.said).toContain(` outside ${a.town} and no more: `);
    expect(b.said).toContain(' and no more: ');
    expect(b.said).not.toContain('outside');
    expect(c.news).toMatch(new RegExp(` is back: no army stands there outside ${c.town}\\.$`));
    expect(d.news).toMatch(/ is back: the army there has gone\.$/);
  });
  it('one that is caught brings no report and costs more men', () => {
    const g = free(); setLiesRule(g, true); setPatrolsRule(g, true);
    const { to } = front(g);
    const x = ghost(g, to), c = patrolFrom(g, to)!, was = c.str;
    CHECKS.patrol.caught = { _default: 1 };
    sendPatrol(g, to);
    g.turn++;
    checksMonth(g, 'FRA');
    expect(x.out).toBeUndefined();
    expect((was - c.str) * c.divs * 15000).toBeCloseTo(CHECKS.patrol.lost, -1);
    expect(g.headlines.some((h) => /was caught: about [\d,]+ men are lost, and there is no report/.test(h.text))).toBe(true);
  });
  it('put the enemy on his guard: his attack there is weaker this month and next, with a line on the ticket', () => {
    const g = free(); setPatrolsRule(g, true);
    const { c, to } = front(g);
    const before = assess(g, [c], g.regions[to]);
    sendPatrol(g, to);
    const after = assess(g, [c], g.regions[to]);
    expect(after.odds / before.odds).toBeCloseTo(1 - CHECKS.patrol.wary, 6);
    expect(after.lines.some((l) => l.label === 'On his guard')).toBe(true);
    expect(waryMul(g, 'GER', g.regions[to])).toBe(1);
    g.turn += 1;
    expect(waryMul(g, 'FRA', g.regions[to])).toBeCloseTo(1 - CHECKS.patrol.wary, 9);
    g.turn += 1;
    expect(waryMul(g, 'FRA', g.regions[to])).toBe(1);
    checksMonth(g, 'FRA');
    expect(g.intel.wary).toBeUndefined();
  });
  it('are harder to catch in woods and hills than in the open, and none goes where no army is or no corps stands', () => {
    const g = free(); setPatrolsRule(g, true);
    const open = g.regions.find((r) => r.terrain === 'plains')!, woods = g.regions.find((r) => r.terrain === 'forest')!;
    expect(patrolRisk(woods)).toBeLessThan(patrolRisk(open));
    const berlin = g.regions.find((r) => r.ctrl === 'GER' && field(g, 'GER', r.id).length && !r.nb.some((j) => field(g, 'FRA', j).length))!;
    expect(whyNoPatrol(g, berlin.id)).toMatch(/No fighting corps of yours/);
    expect(sendPatrol(g, berlin.id)).toBeNull();
  });
});

describe('neutral newspapers', () => {
  const reader = (seed = 7): Game => { const g = free(seed); setLiesRule(g, true); setPapersRule(g, true); g.nations.FRA.pp = 100; return g; };
  it('are read for a little money, print at once and each month, of armies at war with him out of his sight', () => {
    const g = reader();
    expect(papersLive(g)).toBe(true);
    expect(papersFor(g).map((p) => p.id)).toEqual(['stockholm', 'lisbon']);
    const pp = g.nations.FRA.pp;
    expect(readPaper(g, 'stockholm', true)).toBe(true);
    expect(g.nations.FRA.pp).toBeCloseTo(pp - CHECKS.papers.cost, 9);
    const first = pressOf(g);
    expect(first.length).toBeGreaterThanOrEqual(1);
    expect(first.length).toBeLessThanOrEqual(CHECKS.papers.stories);
    const sight = sightOf(g);
    for (const x of first) {
      expect(atWar(g, 'FRA', x.nat)).toBe(true);
      expect(sight[x.reg]).toBe(SIGHT.none);
      expect(x.corps).toBeGreaterThanOrEqual(CHECKS.papers.least);
      expect(x.divs).toBeGreaterThan(0);
    }
    // Dropped and taken up again in the month, it is not paid or printed twice.
    readPaper(g, 'stockholm', false); readPaper(g, 'stockholm', true);
    expect(pressOf(g).length).toBe(first.length);
    expect(g.nations.FRA.pp).toBeCloseTo(pp - CHECKS.papers.cost, 9);
    nextMonth(g);
    expect(readsPaper(g, 'stockholm')).toBe(true);
    expect((g.intel.press ?? []).some((x) => x.turn === g.turn)).toBe(true);
  });
  it('print about half truth and half propaganda, and nothing in a story says which', () => {
    let so = 0, all = 0;
    for (let seed = 1; seed <= 60; seed++) {
      const g = reader(seed);
      readPaper(g, 'stockholm', true); readPaper(g, 'lisbon', true);
      for (const x of pressOf(g)) {
        all++;
        if (divs(field(g, x.nat, x.reg)) >= CHECKS.papers.match * x.divs) so++;
        expect(Object.keys(x).sort()).toEqual(['corps', 'divs', 'id', 'nat', 'paper', 'reg', 'turn']);
      }
    }
    expect(all).toBeGreaterThan(200);
    expect(so / all).toBeGreaterThan(0.38);
    expect(so / all).toBeLessThan(0.62);
  });
  it('a story is stamped by what stands there once the ground is seen or told of, and an old one is dropped', () => {
    const g = reader();
    const german = g.regions.find((r) => r.ctrl === 'GER' && field(g, 'GER', r.id).length >= 2)!, empty = g.regions.find((r) => r.ctrl === 'GER' && !field(g, 'GER', r.id).length)!;
    const story = (reg: number, d: number, id: number): PressStory => ({ id, paper: 'lisbon', nat: 'GER', reg, corps: 3, divs: d, turn: g.turn });
    const yes = story(german.id, divs(field(g, 'GER', german.id)), 1), no = story(empty.id, 12, 2);
    g.intel.press = [yes, no];
    checkPress(g, [german.id, empty.id], 'air');
    expect(yes.out?.so).toBe(true);
    expect(no.out?.so).toBe(false);
    expect(no.out?.text).toMatch(/no army there: propaganda, or an army that has marched away/);
    expect(pressOf(g)).toEqual([]);
    const third = story(german.id, 6, 3);
    g.intel.press = [third];
    g.turn += CHECKS.papers.keep;
    expect(pressOf(g)).toEqual([]);
    checksMonth(g, 'FRA');
    expect(g.intel.press).toBeUndefined();
  });
  it('ground that comes into full view stamps its story by itself', () => {
    const g = reader();
    readPaper(g, 'stockholm', true);
    const x = pressOf(g)[0];
    g.intel.agents.push({ id: 991, nat: 'FRA', name: 'Test', xp: 0, reg: x.reg, ready: g.turn, mission: 'watch', born: 0 });
    pressInSight(g);
    expect(x.out).toBeTruthy();
  });
  it('stop when the country is drawn into the war or its city falls, and his own papers are never on the list', () => {
    const g = reader();
    readPaper(g, 'stockholm', true);
    g.byName.Stockholm.ctrl = 'GER';
    expect(whyNoPaper(g, 'stockholm')).toBe('Stockholm is in German hands: its papers print only what the occupier allows.');
    g.turn++;
    checksMonth(g, 'FRA');
    expect(readsPaper(g, 'stockholm')).toBe(false);
    expect(g.headlines.some((h) => /stop reading the Stockholm papers/.test(h.text))).toBe(true);
    const p = CHECKS.papers.list[1];
    expect(whyNotNeutral(g, p)).toBeNull();
    g.nations.POR.atWar.push('GER');
    expect(whyNotNeutral(g, p)).toMatch(/Portugal is at war/);
    const swe = free(7, 'SWE'); setLiesRule(swe, true); setPapersRule(swe, true);
    expect(papersFor(swe).map((q) => q.id)).toEqual(['lisbon']);
    expect(whyNoPaper(swe, 'lisbon')).toMatch(/at war with nobody/);
    g.nations.POR.atWar.length = 0;
    g.nations.FRA.pp = 0;
    expect(whyNoPaper(g, 'lisbon')).toBe(`The Lisbon papers cost ${paperCost()} a month. The treasury does not have it.`);
  });
});

describe('the 3D bridge', () => {
  const open = (): Record<string, Call> => {
    const tc = TC();
    tc.start({ human: 'FRA', view: 'grand', world: true, from: 1, seed: 7 });
    tc.r2Ship(['liesrule', 'prisonersrule', 'patrolsrule', 'papersrule']);
    return tc;
  };
  it('switches each from Options, and the report shows patrols and papers only while they are on', () => {
    const tc = open();
    let v = tc.view();
    expect([v.spyPrisoners, v.spyPatrols, v.spyPapers]).toEqual([true, true, true]);
    const heads = (): string[] => tc.page('spyreport', -1).sections.map((x: { heading: string }) => x.heading);
    expect(heads()).toContain('NIGHT PATROLS');
    expect(heads()).toContain('WHAT THE NEUTRAL PAPERS SAY');
    for (const k of ['prisonersrule', 'patrolsrule', 'papersrule']) expect(tc.act(`${k}:off`).ok).toBe(true);
    v = tc.view();
    expect([v.spyPrisoners, v.spyPatrols, v.spyPapers]).toEqual([false, false, false]);
    expect(v.patrolAt).toEqual([]);
    expect(heads()).not.toContain('NIGHT PATROLS');
    expect(heads()).not.toContain('WHAT THE NEUTRAL PAPERS SAY');
    expect(tc.act('spyrep:paper:stockholm:on').ok).toBe(false);
  });
  it('sends a patrol from the report and says so on the enemy army beside the front', () => {
    const tc = open();
    const at = tc.view().patrolAt.find((x: { ok: boolean }) => x.ok);
    expect(at.tip).toMatch(/come back next month/);
    const done = tc.act(`spyrep:patrol:${at.region}`);
    expect(done.ok).toBe(true);
    expect(done.note).toMatch(/sends a patrol into .* tonight\. It comes back as next month opens\./);
    expect(done.view.patrolAt.find((x: { region: number }) => x.region === at.region)).toMatchObject({ ok: false, out: true });
    const rows = tc.page('spyreport', -1).sections.find((x: { heading: string }) => x.heading === 'NIGHT PATROLS').rows;
    expect(rows[0].lines[0]).toMatch(/Out there now/);
    expect(tc.act(`spyrep:patrol:${at.region}`).ok).toBe(false);
  });
  it('reads a paper: its stories stand on the report and on the map as doubtful armies out of his sight', () => {
    const tc = open();
    const done = tc.act('spyrep:paper:stockholm:on');
    expect(done.ok).toBe(true);
    const told = done.view.corps.filter((c: { reportedFrom?: string }) => c.reportedFrom === 'The Stockholm papers');
    expect(told.length).toBeGreaterThanOrEqual(CHECKS.papers.least);
    expect(told.every((c: { id: number; reportedGrade: string; reportedSure: number }) => c.id < 0 && c.reportedGrade === 'DOUBTFUL' && c.reportedSure === 1)).toBe(true);
    const mine = new Set(told.map((c: { reg: number }) => c.reg));
    // Nothing else is drawn there: the ground is out of his sight.
    expect(done.view.corps.filter((c: { reg: number; id: number }) => mine.has(c.reg) && c.id > 0)).toEqual([]);
    expect(new Set(told.map((c: { id: number }) => c.id)).size).toBe(told.length);
    const sec = tc.page('spyreport', -1).sections.find((x: { heading: string }) => x.heading === 'WHAT THE NEUTRAL PAPERS SAY');
    expect(sec.rows[0].buttons[0].label).toBe('STOP READING THEM');
    expect(sec.rows.filter((r: { lines: string[] }) => /The Stockholm papers/.test(r.lines[0])).length).toBeGreaterThanOrEqual(1);
    expect(tc.act('spyrep:paper:stockholm:off').ok).toBe(true);
  });
});

describe('with the switches off', () => {
  it('half a year of war plays out exactly as it did (France, autumn 1939)', () => {
    const play = (on: boolean): string => {
      const g = free(11, 'FRA');
      if (on) for (const f of [setPrisonersRule, setPatrolsRule, setPapersRule]) { f(g, true); f(g, false); }
      for (let m = 0; m < 6; m++) nextMonth(g);
      return saveGame(g);
    };
    expect(play(true)).toBe(play(false));
  }, 300000);
  it('half a year with all three on, papers read and a patrol out each month, runs clean', () => {
    const g = free(7, 'FRA');
    for (const f of [setLiesRule, setPrisonersRule, setPatrolsRule, setPapersRule]) f(g, true);
    readPaper(g, 'stockholm', true); readPaper(g, 'lisbon', true);
    let sent = 0;
    for (let m = 0; m < 6; m++) {
      const to = g.regions.find((r) => whyNoPatrol(g, r.id) === null);
      if (to && sendPatrol(g, to.id)) sent++;
      nextMonth(g);
    }
    expect(sent).toBeGreaterThan(0);
    for (const x of g.intel.press ?? []) expect(x.turn).toBeGreaterThanOrEqual(g.turn - CHECKS.papers.keep);
    for (const p of patrolsOut(g)) expect(p.sent).toBe(g.turn);
    expect(saveGame(loadGame(saveGame(g))!)).toBe(saveGame(g));
  }, 300000);
});

describe('the 3D game is wired', () => {
  it('ships ON in release 2, each with its Options row and view field, and a patrol can be sent from the look at an enemy army', () => {
    const src = (f: string): string => readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${f}`, import.meta.url), 'utf8');
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp'), hud = src('Campaign/CampaignHUD.cpp');
    for (const [row, rule, field, flag] of [['prisonerstalk', 'prisonersrule', 'spyPrisoners', 'bSpyPrisoners'], ['nightpatrols', 'patrolsrule', 'spyPatrols', 'bSpyPatrols'], ['neutralpapers', 'papersrule', 'spyPapers', 'bSpyPapers']]) {
      expect(ship).toMatch(new RegExp(`\\{ TEXT\\("${row}"\\), EKind::CampaignRule, TEXT\\(""\\), TEXT\\(""\\), TEXT\\("${rule}"\\), true,`));
      expect(pc).toContain(`Add(TEXT("${rule}")`);
      expect(pc).toContain(`Id == TEXT("${rule}") ? Was.${flag}`);
      expect(cs).toContain(`TryGetBoolField(TEXT("${field}"), Out.${flag})`);
    }
    expect(cs).toContain('TryGetArrayField(TEXT("patrolAt"), PatrolRows)');
    expect(pc).toContain('View.PatrolAt.Find(LookRegion)');
    expect(hud).toContain('Controller->UnitCardOrder(FString::Printf(TEXT("spyrep:patrol:%d"), PatrolTo))');
  });
});
