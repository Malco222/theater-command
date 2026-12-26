// The intelligence report (release 2; Brian, 9 December 2026 23:04Z: "Some of it is real and some is fake. Depending on
// your spy's skills as well as the counter spy's putting fake info out there"; 10 December 13:00Z he picked "Ghosts on
// map and in odds"), behind its own switch in the campaign (spyreport.ts). Off, every war plays out as before.
import { afterEach, describe, expect, it } from 'vitest';
import { createGame, atWar, probeLine } from '../src/campaign/game';
import { blocked } from '../src/campaign/rivers';
import { identify, skillOf } from '../src/campaign/intel';
import { GRADE_PIPS, LIES, anyonesGuess, bandWords, checkLies, ciOf, ciWord, ghostShare, ghostTicket, ghostsOf, gradeOf, liesMonth, liesOn, noteFought, reportView, setLiesRule, trustOf } from '../src/campaign/spyreport';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { attackOutlook, beginHuman, chanceAfterProbe, endHuman, humanUp, stepAI, turnsOnReport, verdictOf } from '../src/campaign/turn';
import type { Agent, Corps, Game, Ghost } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

const free = (seed = 7, human: string | null = 'FRA'): Game => startOpen(createGame(seed, human));
const keep = structuredClone(LIES);
afterEach(() => {
  Object.assign(LIES.plant, structuredClone(keep.plant));
  LIES.see = [...keep.see];
  LIES.seeCi = keep.seeCi;
});
const field = (g: Game, nat: string, reg: number): Corps[] => g.regions[reg].units.filter((c) => !c.dead && c.nat === nat && c.kind !== 'fort');
/** A province of Germany's with German troops in the field there. */
const germanArmy = (g: Game): number => {
  const r = g.regions.find((x) => x.ctrl === 'GER' && field(g, 'GER', x.id).length > 0);
  expect(r).toBeTruthy();
  return r!.id;
};
const plant = (g: Game, reg: number, xp = 0, nat = 'FRA'): Agent => {
  const a: Agent = { id: g.intel.next++, nat, name: `Test ${g.intel.next}`, xp, reg, ready: g.turn, mission: 'watch', born: g.turn - 5 };
  g.intel.agents.push(a);
  return a;
};
/** A ghost fed to an agent: always fed, never seen through. */
const fooled = (g: Game, a: Agent): Ghost => {
  LIES.plant.chance = 100;
  LIES.see = [0, 0, 0];
  liesMonth(g, 'FRA');
  const x = (g.intel.ghosts ?? []).find((y) => y.by === a.id);
  expect(x).toBeTruthy();
  return x!;
};
function nextMonth(g: Game): void {
  endHuman(g);
  let guard = 0;
  while (!humanUp(g) && guard++ < 60) stepAI(g);
  beginHuman(g);
}

describe('the switch', () => {
  it('is off in a new campaign, takes only in the grand campaign, and is kept with the save', () => {
    const g = free();
    expect(liesOn(g)).toBe(false);
    expect(reportView(g, new Set())).toBeNull();
    expect(setLiesRule(g, true)).toBe(true);
    expect(liesOn(loadGame(saveGame(g))!)).toBe(true);
    setLiesRule(g, false);
    expect(liesOn(g)).toBe(false);
    const old = createGame(7, 'FRA');
    expect(setLiesRule(old, true)).toBe(false);
    expect(liesOn(old)).toBe(false);
  });
});

describe('plants', () => {
  it('a country at war feeds one to an agent in its ground, where its troops stand, as a ghost the player believes', () => {
    const g = free(); setLiesRule(g, true);
    expect(atWar(g, 'FRA', 'GER')).toBe(true);
    const reg = germanArmy(g);
    const a = plant(g, reg);
    const x = fooled(g, a);
    expect(x.nat).toBe('GER');
    expect(field(g, 'GER', x.reg).length).toBeGreaterThan(0);
    expect(x.corps).toBeGreaterThanOrEqual(1);
    expect(x.corps).toBeLessThanOrEqual(LIES.plant.most);
    expect(x.out).toBeUndefined();
    expect(ghostsOf(g).map((y) => y.id)).toContain(x.id);
    // Never more than one at a time on the same army.
    liesMonth(g, 'FRA');
    const here = ghostsOf(g).filter((y) => y.reg === x.reg && y.nat === 'GER');
    expect(here.length).toBe(1);
    // The computer's countries never see a ghost.
    expect(ghostsOf(g, 'GER')).toEqual([]);
  });
  it('an agent that sees through it notes so, and the map shows nothing', () => {
    const g = free(); setLiesRule(g, true);
    const a = plant(g, germanArmy(g));
    LIES.plant.chance = 100; LIES.see = [1, 1, 1]; LIES.seeCi = 0;
    liesMonth(g, 'FRA');
    const x = g.intel.ghosts!.find((y) => y.by === a.id)!;
    expect(x.out?.how).toBe('seen');
    expect(ghostsOf(g)).toEqual([]);
    expect(g.intel.records?.[a.id]?.saw).toBe(1);
  });
  it('a better agent and weaker counter-intelligence see through more of them', () => {
    const g = free();
    const see = (rank: number, ci: number): number => LIES.see[rank - 1] * (1 - LIES.seeCi * ci);
    expect(see(3, ciOf(g, 'GER'))).toBeGreaterThan(see(1, ciOf(g, 'GER')));
    expect(ciOf(g, 'GER')).toBeGreaterThan(ciOf(g, 'BEL') - 1e-9);
    expect(['STRONG', 'FAIR', 'WEAK']).toContain(ciWord(g, 'GER'));
  });
  it('not one die is thrown with the switch off', () => {
    const g = free();
    plant(g, germanArmy(g));
    LIES.plant.chance = 100; LIES.see = [0, 0, 0];
    const before = saveGame(g);
    liesMonth(g, 'FRA');
    checkLies(g, new Set(g.regions.map((r) => r.id)));
    noteFought(g, g.corps);
    expect(saveGame(g)).toBe(before);
  });
});

describe('checks', () => {
  it('an air photograph finds a plant out; the agent fooled is trusted less for a few months', () => {
    const g = free(); setLiesRule(g, true);
    const a = plant(g, germanArmy(g));
    const x = fooled(g, a);
    const was = trustOf(g, a, 'GER', true, false, false);
    checkLies(g, new Set([x.reg]));
    expect(x.out?.how).toBe('air');
    expect(x.out?.text).toMatch(/air photograph/i);
    expect(ghostsOf(g)).toEqual([]);
    expect(g.intel.records?.[a.id]?.wrong).toBe(1);
    expect(trustOf(g, a, 'GER', true, false, false)).toBeCloseTo(was - LIES.trust.fooled, 6);
    g.turn += LIES.plant.memory;
    expect(trustOf(g, a, 'GER', true, false, false)).toBeCloseTo(was, 6);
  });
  it('a battle with the army finds it out', () => {
    const g = free(); setLiesRule(g, true);
    const a = plant(g, germanArmy(g));
    const x = fooled(g, a);
    noteFought(g, field(g, 'GER', x.reg));
    expect(x.out?.how).toBe('battle');
    expect(x.out?.text).toMatch(/battle/i);
  });
  it('says what the plant had put beside the real corps, where as many stood there as it claimed', () => {
    // (The newcomer's playtest of 26 December 2026: "met 2 corps, 2 divisions, not the 2 corps, about 2 divisions Agent Gimlet reported there".)
    for (const how of ['battle', 'air'] as const) {
      const g = free(); setLiesRule(g, true);
      const a = plant(g, germanArmy(g)), x = fooled(g, a), n = field(g, 'GER', x.reg).length;
      x.corps = Math.max(1, Math.min(x.corps, n)); x.divs = x.corps * 3;
      if (how === 'battle') noteFought(g, field(g, 'GER', x.reg)); else checkLies(g, new Set([x.reg]));
      expect(x.out?.text).toMatch(/ and no more: the further (?:\d+ )?(?:armoured )?corps, about \d+ divisions Agent [\w ]+ reported (?:there )?w(?:as|ere) .*a German plant\.$/);
    }
  });
  it('a second agent standing there finds it out, or agrees with it and lifts its grade', () => {
    const g = free(); setLiesRule(g, true);
    const a = plant(g, germanArmy(g));
    const x = fooled(g, a);
    LIES.plant.chance = 0;
    const b = plant(g, x.reg);
    LIES.see = [0, 0, 0];
    liesMonth(g, 'FRA');
    expect(x.out).toBeUndefined();
    expect(x.agree).toBe(b.id);
    const c = plant(g, x.reg, 0);
    LIES.see = [1, 1, 1]; LIES.seeCi = 0;
    liesMonth(g, 'FRA');
    expect(x.out?.how).toBe('agent');
    expect(x.out?.text).toContain(c.name);
  });
  it('grades by the source only: rank, counter-intelligence, eyes, fresh news, a second agent', () => {
    const g = free();
    const green = plant(g, germanArmy(g), 0), old = plant(g, germanArmy(g), 1000);
    expect(skillOf(old)).toBeGreaterThan(skillOf(green));
    expect(trustOf(g, old, 'GER', true, false, false)).toBeGreaterThan(trustOf(g, green, 'GER', true, false, false));
    expect(trustOf(g, green, 'GER', true, false, false)).toBeGreaterThan(trustOf(g, green, 'GER', false, false, false));
    expect(trustOf(g, green, 'GER', true, false, false)).toBeGreaterThan(trustOf(g, green, 'GER', true, true, false));
    expect(trustOf(g, green, 'GER', true, false, true)).toBeGreaterThan(trustOf(g, green, 'GER', true, false, false));
    expect([gradeOf(0.9), gradeOf(0.6), gradeOf(0.4), gradeOf(0.1)]).toEqual(['SURE', 'LIKELY', 'POSSIBLE', 'DOUBTFUL']);
  });
});

describe('the odds', () => {
  it('a ghost reported with the defence is counted in the attack card, with a line on the ticket', () => {
    const g = free(1, 'FRA'); setLiesRule(g, true);
    let pair: { c: Corps; to: number } | null = null;
    for (const c of g.corps) {
      if (pair || c.dead || c.nat !== 'FRA' || c.kind === 'fort') continue;
      for (const j of g.regions[c.reg].nb) {
        if (g.regions[j].ctrl === 'GER' && field(g, 'GER', j).length && attackOutlook(g, [c], g.regions[j])) { pair = { c, to: j }; break; }
      }
    }
    expect(pair).toBeTruthy();
    const { c, to } = pair!;
    const a = plant(g, to);
    const before = attackOutlook(g, [c], g.regions[to])!;
    (g.intel.ghosts ??= []).push({ id: 1, nat: 'GER', reg: to, corps: 2, divs: 6, kind: 'arm', by: a.id, turn: g.turn, eyes: true });
    const gh = ghostShare(g, to, field(g, 'GER', to))!;
    expect(gh.share).toBeGreaterThan(0);
    expect(gh.share).toBeLessThan(1);
    const after = attackOutlook(g, [c], g.regions[to])!;
    expect(after.odds).toBeLessThan(before.odds);
    expect(after.lines.some((l) => l.label === 'Reported')).toBe(true);
    expect(ghostTicket(g, gh).value).toMatch(/2 armoured corps, about 6 divisions more here/);
    // Off again, the odds are the staff's own.
    setLiesRule(g, false);
    expect(attackOutlook(g, [c], g.regions[to])!.odds).toBeCloseTo(before.odds, 9);
  });

  // (The campaign playtest, 22 December 2026: a report nobody had checked read "no chance" at Bern; a probe made it 43%.)
  describe('a card that turns on a report nobody has checked', () => {
    /** A French corps before a German army it would beat, with a ghost of `corps` corps beside that army; every German corps there identified. */
    const scene = (corps: number) => {
      const g = free(1, 'FRA'); setLiesRule(g, true);
      const pair = g.corps.flatMap((c) => (c.dead || c.nat !== 'FRA' || c.kind !== 'inf' ? [] : g.regions[c.reg].nb.map((to) => ({ c, to }))))
        .find(({ c, to }) => g.regions[to].ctrl === 'GER' && field(g, 'GER', to).length && !blocked(g, c, g.regions[to]) && attackOutlook(g, [c], g.regions[to]))!;
      const { c, to } = pair;
      g.intel.ghosts = [];
      const theirs = field(g, 'GER', to);
      identify(g, theirs, 'FRA');
      for (const d of theirs) { delete d.dug; delete d.dugFor; }
      c.str = 1; c.org = 1; c.divs = 3;
      while (attackOutlook(g, [c], g.regions[to])!.chance < 0.8 && c.divs < 60) c.divs++;
      const clear = attackOutlook(g, [c], g.regions[to])!;
      if (corps) g.intel.ghosts.push({ id: 1, nat: 'GER', reg: to, corps, divs: corps * 12, kind: 'inf', by: 0, turn: g.turn, eyes: false });
      return { g, c, to, clear, look: attackOutlook(g, [c], g.regions[to])! };
    };

    it('gives the chance with the reported corps and without them, and passes no verdict on them', () => {
      const { look, clear } = scene(3);
      expect(look.exact).toBe(true);
      expect(look.unreported!.chance).toBeCloseTo(clear.chance, 9);
      expect(look.chance).toBeLessThan(0.3);
      expect(turnsOnReport(look)).toBe(true);
      expect(verdictOf(look)).toEqual({ band: 'even', word: 'It turns on a report not yet checked', tone: '' });
      const pct = (p: number): string => bandWords({ lo: p, hi: p });
      expect(look.lines.find((l) => l.label === 'Reported')!.effect).toContain(`Counted in these odds: ${pct(look.chance)} with them there, ${pct(clear.chance)} without them.`);
      // The bill has both ends too: a win the reported corps rule out is billed as it would be without them.
      expect(look.cost.won).toBeTruthy();
    });

    it('says nothing of it with no report, and passes its verdict as ever where the odds favour him all the same', () => {
      const { look } = scene(0);
      expect(look.unreported).toBeUndefined();
      expect(turnsOnReport(look)).toBe(false);
      const base = { ...look, chance: 0.7, unreported: { odds: 3, chance: 0.98, chanceLo: 0.98, chanceHi: 0.98 } };
      expect(turnsOnReport(base)).toBe(false);
      expect(verdictOf(base).word).toBe('The odds favour you');
      expect(verdictOf({ ...base, chance: 0, unreported: { odds: 0.8, chance: 0.18, chanceLo: 0.18, chanceHi: 0.18 } })).toEqual({ band: 'long', word: 'A long shot now, even if the report is false', tone: 'loss' });
    });

    it('calls a band that says nothing anyone\'s guess, and any other by its figures', () => {
      expect(bandWords({ lo: 0.08, hi: 0.9 })).toBe("anyone's guess");
      expect(anyonesGuess({ lo: 0, hi: 0.97 })).toBe(true);
      expect(bandWords({ lo: 0.2, hi: 0.6 })).toBe('20 to 60%');
      expect(bandWords({ lo: 0, hi: 0 })).toBe('no chance');
    });

    it('says what the chance would be after the probe, which wears the works too, and leaves the war as it was', () => {
      // France against Germany as it stands dug in: the forecast after a probe is the forecast the probe then gives.
      const { g, c, to } = scene(3);
      const theirs = field(g, 'GER', to);
      for (const d of theirs) { d.dug = true; d.dugFor = 1; }
      const before = saveGame(g);
      const then = chanceAfterProbe(g, [c], g.regions[to], c)!;
      expect(saveGame(g)).toBe(before);
      const now = attackOutlook(g, [c], g.regions[to])!.unreported!;
      expect(probeLine(g, c, g.regions[to])).toBeTruthy();
      g.intel.ghosts = [];
      const after = attackOutlook(g, [c], g.regions[to])!;
      expect(then.lo).toBeCloseTo(after.chanceLo, 9);
      expect(then.hi).toBeCloseTo(after.chanceHi, 9);
      expect(then.lo).not.toBeCloseTo(now.chanceLo, 3);
      // With no report counted there is nothing to say of it, and a line is probed once a month.
      expect(chanceAfterProbe(g, [c], g.regions[to], c)).toBeNull();
    });

    it('the 3D card says both chances, offers the probe for the report alone, and says what the probe did not find', () => {
      // Germany, September 1939: every Polish corps beside it named, and none of them dug in.
      const g = free(1, 'GER'); setLiesRule(g, true); g.intel.ghosts = [];
      const poles = (to: number): Corps[] => g.regions[to].units.filter((x) => !x.dead && x.nat === 'POL' && x.kind !== 'fort');
      const pairs = g.corps.flatMap((c) => (c.dead || c.nat !== 'GER' || c.kind !== 'inf' ? [] : g.regions[c.reg].nb.map((to) => ({ c, to }))))
        .filter(({ c, to }) => poles(to).length && !blocked(g, c, g.regions[to]));
      for (const { to } of pairs) identify(g, poles(to), 'GER');
      const tc = TC();
      expect(tc.load(saveGame(g))).toBeTruthy();
      const { c, to } = pairs.find((x) => { const p = tc.previewAttack([x.c.id], x.to); return p?.exact && p.chance >= 0.5 && !p.soften; })!;
      const clear = tc.previewAttack([c.id], to);
      expect(clear.oddsSaid).toBe('');
      g.intel.ghosts.push({ id: 1, nat: 'POL', reg: to, corps: 3, divs: 9, kind: 'inf', by: 0, turn: g.turn, eyes: false });
      expect(tc.load(saveGame(g))).toBeTruthy();
      const card = tc.previewAttack([c.id], to);
      expect(card.exact).toBe(true);
      expect(card.oddsSaid).toMatch(/ if the report is true  \u00B7  .* if it is false$/);
      expect(card.tone).toBe('');
      // (No fieldworks and every corps named: before this the row was left out, and the card named a probe it did not offer.)
      expect(card.soften.head).toBe('The defenders are not dug in.');
      expect(card.soften.probe.ok).toBe(true);
      expect(card.soften.probe.text).toContain('show whether the 3 corps reported there are real');
      const r = tc.act(`probe:${card.soften.probe.corps}:${to}:${c.id}`);
      expect(r.ok).toBe(true);
      expect(r.note).toContain('and no sign of the 3 corps reported there');
      const after = tc.previewAttack([c.id], to);
      expect(after.oddsSaid).toBe('');
      expect(after.soften.done).toContain('and no sign of the 3 corps reported there');
      expect(after.soften.done).toMatch(/Before it the staff gave .* to take the place; now /);
      expect(after.chance).toBeGreaterThan(card.chance);
      expect(after.lines.some((l: { label: string }) => l.label === 'Reported')).toBe(false);
    });

    it('the 3D card says what the staff would give after the probe, and the probe bears it out', () => {
      const g = free(1, 'GER'); setLiesRule(g, true); g.turn = 2;
      const poles = (to: number): Corps[] => g.regions[to].units.filter((x) => !x.dead && x.nat === 'POL' && x.kind !== 'fort');
      const pairs = g.corps.flatMap((c) => (c.dead || c.nat !== 'GER' || c.kind !== 'inf' ? [] : g.regions[c.reg].nb.map((to) => ({ c, to }))))
        .filter(({ c, to }) => poles(to).length && !blocked(g, c, g.regions[to]));
      for (const { to } of pairs) { identify(g, poles(to), 'GER'); for (const d of poles(to)) { d.dug = true; d.dugFor = 2; } }
      g.intel.ghosts = [...new Set(pairs.map((p) => p.to))].map((reg, i) => ({ id: i + 1, nat: 'POL', reg, corps: 1, divs: 9, kind: 'inf', by: 0, turn: g.turn, eyes: false }));
      const tc = TC();
      expect(tc.load(saveGame(g))).toBeTruthy();
      const said = (p: any): string => /If the report is false, your staff would then (?:give you (.*)|(be sure of it))\.$/.exec(p?.soften?.probe.text ?? '')?.slice(1).find(Boolean) ?? '';
      const { c, to } = pairs.find((x) => said(tc.previewAttack([x.c.id], x.to)))!;
      const card = tc.previewAttack([c.id], to);
      expect(card.soften.probe.text).toContain('show whether the 1 corps reported there is real');
      expect(tc.act(`probe:${card.soften.probe.corps}:${to}:${c.id}`).ok).toBe(true);
      const after = tc.previewAttack([c.id], to);
      expect(after.lines.some((l: { label: string }) => l.label === 'Reported')).toBe(false);
      expect(said(card)).toBe(bandWords({ lo: after.chance, hi: after.chance }));
    });
  });
});

describe('the report', () => {
  it('lists every army in view as reported (ghosts counted in), with FALSE lines for those found out', () => {
    const g = free(); setLiesRule(g, true);
    const a = plant(g, germanArmy(g));
    const x = fooled(g, a);
    const real = field(g, 'GER', x.reg).length;
    let v = reportView(g, new Set())!;
    const line = v.lines.find((l) => l.reg === x.reg && l.nat === 'GER')!;
    expect(line.checked).toBe('NOT YET');
    expect(line.what).toMatch(new RegExp(`^${real + x.corps} corps`));
    expect(line.open).toBe(true);
    expect(v.seen).toBe(1);
    expect(v.ci.map((c) => c.nat)).toContain('GER');
    checkLies(g, new Set([x.reg]));
    v = reportView(g, new Set([x.reg]))!;
    const fake = v.lines.find((l) => l.checked === 'FALSE')!;
    expect(fake.why).toMatch(/air photograph/i);
    const now = v.lines.find((l) => l.reg === x.reg && l.nat === 'GER' && l.checked !== 'FALSE')!;
    expect(now.checked).toBe('CONFIRMED');
    expect(now.what).toMatch(new RegExp(`^${real} corps`));
    expect(v.records.find((r) => r.name === a.name)?.wrong).toBe(1);
  });
});

describe('the 3D bridge', () => {
  it('switches from Options, opens the report from the secret service, and puts ghosts on the map', () => {
    const tc = TC();
    tc.start({ human: 'FRA', view: 'grand', world: true, from: 1, seed: 7 });
    tc.r2Ship(['liesrule']);
    let v = tc.view();
    expect(v.spyLies).toBe(true);
    const off = tc.act('liesrule:off');
    expect(off.ok).toBe(true);
    expect(off.view.spyLies).toBe(false);
    expect(tc.page('spyreport', -1)?.id).toBeUndefined();
    tc.act('liesrule:on');
    v = tc.view();
    expect(v.spyLies).toBe(true);
    expect(JSON.stringify(tc.page('spies', -1))).toMatch(/INTELLIGENCE REPORT/);
    const page = tc.page('spyreport', -1);
    expect(page.id).toBe('spyreport');
    const heads = page.sections.map((x: { heading: string }) => x.heading);
    expect(heads).toContain('WHAT YOUR AGENTS FOUND');
    expect(heads).toContain('WHAT MAKES A REPORT SURE');
    expect(heads).toContain("YOUR AGENTS' RECORDS");
  });
  it('a ghost stands with the enemy army on the map, with its source, until found out', () => {
    const tc = TC();
    tc.start({ human: 'FRA', view: 'grand', world: true, from: 1, seed: 7 });
    tc.r2Ship(['liesrule']);
    tc.act('fog:off');
    // (The bridge keeps its war to itself: the plant is made on its save and the war taken up again.)
    const g = loadGame(tc.save().text)!;
    const a = plant(g, germanArmy(g));
    const x = fooled(g, a);
    tc.load(saveGame(g));
    // (Its network's other agents may be fed plants of their own the same month: this one's stand in its province.)
    const ghosts = tc.view().corps.filter((c: { reported?: string; reg: number }) => c.reported && c.reg === x.reg);
    expect(ghosts.length).toBe(x.corps);
    expect(ghosts.every((c: { reg: number; nat: string; id: number }) => c.reg === x.reg && c.nat === 'GER' && c.id < 0)).toBe(true);
    expect(ghosts[0].reported).toContain(`Agent ${a.name}`);
    // (Brian 11 Dec 2026: the calm look's one card of everything reported takes the line's parts.)
    expect(ghosts[0].reportedFrom).toBe(`Agent ${a.name}`);
    expect(ghosts[0].reportedHow).toMatch(/^(seen with own eyes|heard next door)/);
    expect(['SURE', 'LIKELY', 'POSSIBLE', 'DOUBTFUL']).toContain(ghosts[0].reportedGrade);
    expect(ghosts[0].reportedSure).toBe(GRADE_PIPS[ghosts[0].reportedGrade as keyof typeof GRADE_PIPS]);
    expect(ghosts[0].reported).toContain(ghosts[0].reportedGrade.toLowerCase());
    // On the report: the line not checked, with PHOTOGRAPH IT.
    const rows = tc.page('spyreport', -1).sections.find((x: { heading: string }) => x.heading === 'WHAT YOUR AGENTS FOUND').rows;
    const row = rows.find((r: { title: string }) => r.title.startsWith(g.regions[x.reg].name));
    expect(row.buttons[0].label).toBe('PHOTOGRAPH IT');
    expect(row.lines.join(' ')).toMatch(/How sure: [\u25CF\u25CB]{4}/);
    checkLies(g, new Set([x.reg]));
    tc.load(saveGame(g));
    expect(tc.view().corps.filter((c: { reported?: string; reg: number }) => c.reported && c.reg === x.reg)).toEqual([]);
  });
});

describe('with the switch off', () => {
  it('half a year of war plays out exactly as it did (France, autumn 1939)', () => {
    const play = (on: boolean): string => {
      const g = free(11, 'FRA');
      if (on) { setLiesRule(g, true); setLiesRule(g, false); }
      for (let m = 0; m < 6; m++) nextMonth(g);
      return saveGame(g);
    };
    expect(play(true)).toBe(play(false));
  }, 300000);
  it('half a year with it on runs clean and leaves only what it should in the save', () => {
    const g = free(7, 'FRA'); setLiesRule(g, true);
    for (let m = 0; m < 6; m++) nextMonth(g);
    for (const x of g.intel.ghosts ?? []) {
      expect(g.regions[x.reg]).toBeTruthy();
      expect(x.corps).toBeGreaterThanOrEqual(1);
    }
    expect(liesOn(loadGame(saveGame(g))!)).toBe(true);
  }, 300000);
});

describe('the 3D game is wired', () => {
  it('ships ON in release 2, with its Options row, its view field, ghost pieces and cards, and the page tones', () => {
    const src = (f: string): string => readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${f}`, import.meta.url), 'utf8');
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp');
    expect(ship).toMatch(/\{ TEXT\("falsereports"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("liesrule"\), true,/);
    expect(pc).toContain('Add(TEXT("liesrule")');
    expect(pc).toContain('Id == TEXT("liesrule")');
    expect(cs).toContain('TryGetBoolField(TEXT("spyLies"), Out.bSpyLies)');
    expect(cs).toContain('TryGetStringField(TEXT("reported"), C.ReportedBy)');
    const piece = src('Campaign/ArmyPiece.cpp');
    expect(piece).toContain('TEXT("REPORTED")');
    expect(piece).toContain('bTagReported |= Unit.bReported');
    expect(pc).toContain('Card.Reported = Unit.ReportedBy');
    const hud = src('Campaign/CampaignHUD.cpp');
    expect(hud).toContain('Entry.Tones[LineAt] == TEXT("green")');
    expect(hud).toContain('Entry.Tones[LineAt] == TEXT("red")');
  });
  it('the calm look (Brian 11 Dec 2026: "very overwhelming and cluttered") ships ON with its Options row', () => {
    const src = (f: string): string => readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${f}`, import.meta.url), 'utf8');
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp'), hud = src('Campaign/CampaignHUD.cpp');
    expect(ship).toMatch(/\{ TEXT\("calmlook"\), EKind::Variable, TEXT\("Map: a calm look at enemy armies"\), TEXT\("[^"]+"\), TEXT\("tc\.UI\.CalmLook"\), true,/);
    expect(pc).toContain('TEXT("tc.UI.CalmLook"), 0,');
    expect(pc).toContain('TEXT("TheaterCalmLook")');
    // The card of ground not his folds to a tab while an army not his is looked at; each new look folds it again.
    expect(pc).toContain('return LookNation != View.Human && Stand != TEXT("own");');
    expect(pc).toContain('bTownUntucked = false;');
    expect(hud).toContain('Controller->UntuckTown()');
    // (release 2, tc.UI.OnePanel: the fold is asked through TownFolded, the calm look's tuck or the one panel's)
    // (release 2, tc.UI.SmallCard: and the whole panel stays away while the province stands as its small card)
    expect(hud).toContain('case EasePanel: return Controller->GetRegionPanel().bVisible && !TownFolded() && !SmallCardUp();');
    expect(hud).toContain('return (Controller.IsValid() && Controller->IsTownTucked()) || TownFoldedForBoard() || TownFoldedForTips();');
    // Every corps only reported is one card, and the figures do not count it.
    expect(pc).toContain('Tray.Cards.Add(Gathered);');
    expect(pc).toContain('more reported, not checked');
    expect(hud).toContain('return MakeReportedCard(Card);');
    // The attack card's odds line and the pointer's slip give both chances where they turn on a report.
    expect(cs).toContain('TryGetStringField(TEXT("oddsSaid"), Out.OddsSaid)');
    expect(pc).toContain('FaceOff.OddsLine = FText::FromString(CampaignText::Phrases(Preview.OddsSaid));');
    expect(pc).toContain('Glance.OddsSaid + TEXT(".")');
    expect(hud).toContain('TEXT("REPORTED, NOT CHECKED")');
    expect(hud).toContain('if (ACampaignPlayerController::IsCalmLookStyle() && !Card.Reported.IsEmpty())');
    for (const f of ['reportedFrom', 'reportedHow', 'reportedGrade', 'reportedSure']) expect(cs).toContain(`TEXT("${f}")`);
  });
});
