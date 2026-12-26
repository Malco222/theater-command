// A raid on troops, in words (release 2, lane (a)'s switch: flyKinds(['ground']) / TC_FLY=ground / TC.airKinds).
// The design director, 25 November 2026 14:59Z, accepted the card's "more likely than not" list of strafers, the fire
// and the weight staying the exact expectation, and asked the UI director "for words that say the list is the likely
// one, so a strafer who never arrives isn't a broken promise". Her words of 15:04Z, to the letter, no colour on any:
//   the card: LIKELY TO GO DOWN AND STRAFE; under it, once, muted, "The fighter groups most likely to go down and strafe.
//   Which of them do is settled over the target." (as she mended it at 19:17Z: it lost "if the sky is won"); the groups a
//   row each; with none, the line for none of its cause (her marks of 19:10Z, section A, in the order she confirmed at
//   19:17Z: no fighters; else no reach; else the odds; else the fought-out line; muted, the muted line left out above it);
//   the report: "{No. 11 Group} went down and strafed." / "No fighter group went down to strafe."
// The card's list is the ids strafersExpected gives the card's own forecast (the same call); the report's names are the
// groups that really went down, the settled raid's (fly()) or the fought raid's (the battle's). With the switch off
// nothing is shown and nothing is saved (src/campaign/strafers.ts).
//
// The raid is lane (a)'s own (tests/air-troops-forecast-r2.test.ts): France on the German army in the Saar, September
// 1939. Groupement de Chasse 3 flies from Lorraine, within its reach to strafe; Groupement de Chasse 1 is moved to Namur,
// inside its fighter range but beyond its reach to strafe; Groupement de Bombardement 1 flies from Lorraine.
import { vi } from 'vitest';
vi.hoisted(() => { delete (globalThis as { TC_FLY?: string }).TC_FLY; });

import { afterEach, describe, expect, it } from 'vitest';
import { launchRaid, planRaid, raidTargets } from '../src/campaign/airwar';
import { AIR, assessAir, forecastAir, strafeCarry, strafersExpected } from '../src/campaign/air';
import { airPage } from '../src/campaign/airpages';
import { afterCard } from '../src/campaign/airfought';
import { createGame, setWar } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { STRAFE_STAYED, STRAFE_WORDS, resultFor, strafeOn, strafeWatch, strafedLine, strafedThenResult } from '../src/campaign/strafers';
import type { Game } from '../src/campaign/types';
import { AirSim, airBattle } from '../src/battle/air/sim';
import { airTicket, flyKinds, foughtAir } from '../src/battle/air/ticket';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

// eslint-disable-next-line @typescript-eslint/no-explicit-any
const TC = (globalThis as Record<string, unknown>).TC as any;

type Told = { route: 'card' | 'settled' | 'fought'; target: number; nat: string; strafers: number[]; weight?: number; cut?: number };
let heard: Told[] = [];
const WAS = AIR.combat.fighters;
afterEach(() => { flyKinds([]); strafeWatch.tell = undefined; heard = []; AIR.combat.fighters = WAS; });

const HEADING = 'LIKELY TO GO DOWN AND STRAFE';
const NOTE = 'The fighter groups most likely to go down and strafe. Which of them do is settled over the target.';
// The line for none, by its cause (the UI director, 19:10Z section A; the order, 19:17Z).
const NONE = {
  alone: 'No fighters fly with this raid.',
  reach: 'No fighter group has the range to go down and strafe there.',
  odds: 'No fighter group is likely to go down and strafe: the defenders\' fighters are stronger than yours. One you send down before it meets them still may.',
  fought: 'No fighter group is likely to go down and strafe: the air fight is likely to leave them with no fight left. One you send down before it meets the defence still may.',
};
const NOBODY = 'No fighter group went down to strafe.';
// A group that went down with under one fighter's weight on the troops (the UI director, 19:10Z A5; its forms, 19:17Z).
const LITTLE = 'went down to strafe, but had too little fight left to do any harm.';
const FOUND_LITTLE = 'The aircraft found little to hit.';
// (Under the lane, where the harm rounds to nothing: the UI director, 21:22Z, i.)
const HARM_LITTLE = 'The raids did the troops little harm.', HARM_NONE = 'The raids did the troops no harm.';
const GC1 = 9, GC3 = 10, GC2 = 36, BOMBERS = 38;
const NAME: Record<number, string> = { [GC1]: 'Groupement de Chasse 1', [GC2]: 'Groupement de Chasse 2', [GC3]: 'Groupement de Chasse 3' };

/** The Saar raid, k-th luck. 'both': the bombers, GC3 in reach and GC1 at Namur, out of it; 'far': the bombers and GC1 at Namur; 'alone': the bombers alone; 'three': GC1, GC2 and GC3 all at Lorraine with the bombers. */
function saar(k: number, groups: 'both' | 'far' | 'alone' | 'three' = 'both') {
  const g = startOpen(createGame(7, 'FRA'));
  setWar(g, 'FRA', 'GER');
  g.seed = (7 + 7919 * k) >>> 0;
  g.flags.airBattles = k;
  const target = raidTargets(g, 'ground', 'FRA').find((x) => g.regions[x.id].name === 'Saar')!.id;
  const at = (id: number, n: string): void => { g.airFleets.find((f) => f.id === id)!.base = g.regions.find((r) => r.name === n)!.id; };
  if (groups === 'three') { at(GC1, 'Lorraine'); at(GC2, 'Lorraine'); } else at(GC1, 'Namur');
  const ids = groups === 'both' ? [BOMBERS, GC3, GC1] : groups === 'far' ? [BOMBERS, GC1] : groups === 'alone' ? [BOMBERS] : [BOMBERS, GC1, GC2, GC3];
  return { g, target, ids };
}
const on = (): void => { flyKinds(['ground']); strafeWatch.tell = (x) => { heard.push(JSON.parse(JSON.stringify(x))); }; };
const names = (ids: number[]): string[] => ids.map((id) => NAME[id]);
function fight(s: AirSim): void {
  s.ai.att = true; s.ai.def = true;
  let guard = 0;
  while (!s.over && guard++ < 20_000) s.step();
  expect(s.over).toBeTruthy();
}

describe('the raid card: LIKELY TO GO DOWN AND STRAFE', () => {
  it('to the letter, with a list: the heading, the muted line once, the groups a row each, on the browser\'s plan, the air page and the 3D card', () => {
    on();
    const c = saar(0);
    const p = planRaid(c.g, 'ground', c.target, c.ids, 'FRA');
    expect(p.why).toBeNull();
    expect(p.strafe).toEqual({ heading: HEADING, note: NOTE, names: ['Groupement de Chasse 3'], none: '' });
    expect(STRAFE_WORDS).toEqual({
      heading: HEADING, note: NOTE, none: NONE, nobody: NOBODY, little: LITTLE,
      short: ['was too short of fuel to go down and turned for home.', 'were too short of fuel to go down and turned for home.'],
      fuel: ['went down to strafe, but ran short of fuel and turned for home before it could do any harm.', 'went down to strafe, but ran short of fuel and turned for home before they could do any harm.'],
      caught: ['went down to strafe, but was caught by enemy fighters before it could do any harm.', 'went down to strafe, but were caught by enemy fighters before they could do any harm.'],
    });
    // The air page (the rows the rules build): at the foot of the raid's forces, right under FLYING THE RAID; the muted
    // line is the section's text, each group a row with no nation (no flag, no picture, no colour).
    const page = airPage(c.g, `plan:ground:${c.target}:${p.picked.join('.')}`)!;
    const at = page.sections.findIndex((s) => s.heading === HEADING);
    expect(page.sections[at - 1].heading).toBe('FLYING THE RAID');
    expect(page.sections[at]).toEqual({ heading: HEADING, text: NOTE, rows: [{ nat: '', title: 'Groupement de Chasse 3', lines: [], buttons: [] }] });
    expect(page.sections.filter((s) => s.heading === HEADING).length).toBe(1);
    // The 3D card, through the bridge as the client asks for it. (Changed on the sky gate, the design director 16:04Z,
    // and back on her ruling of 18:14Z: loaded through the bridge the month's other moves are made, and 1. Jagddivision,
    // about 151 fighters able to meet it, faces Groupement de Chasse 3 and Groupement de Chasse 1. At 16:04Z that was
    // short of the 1.65 to 1 that won the sky, and the section was the line for none; read now on the fight the group
    // still carries after its air fight, 1 - D / E of the starting weights, it carries some, so it is named, the muted
    // line once above it, and the settled raid below sends it down.)
    TC.load(saveGame(c.g));
    const card = TC.page(`plan:ground:${c.target}:${p.picked.join('.')}`).card;
    expect(card.strafe).toEqual({ heading: HEADING, note: NOTE, names: ['Groupement de Chasse 3'], none: '' });
    // With every German fighter grounded before the load (none can rise: the sky is won) the 3D card names the group,
    // the muted line once above it: round four's list, still read through the bridge.
    const w = saar(0);
    for (const f of w.g.airFleets) if (f.nat === 'GER') f.ftr = 0;
    TC.load(saveGame(w.g));
    expect(TC.page(`plan:ground:${w.target}:${p.picked.join('.')}`).card.strafe).toEqual({ heading: HEADING, note: NOTE, names: ['Groupement de Chasse 3'], none: '' });
    // Three groups in reach: each a row, in the raid's order.
    const t = saar(0, 'three');
    const q = planRaid(t.g, 'ground', t.target, t.ids, 'FRA');
    expect(q.strafe!.names.length).toBe(3);
    expect([...q.strafe!.names].sort()).toEqual(names([GC1, GC2, GC3]));
  });

  it('with none: the line for none of its cause under the heading, in place of the muted line and the list, on the browser\'s plan, the air page and the 3D card', () => {
    on();
    // Bombers alone: no fighters; Groupement de Chasse 1 at Namur alone: no reach; the escort against 2. Jagddivision at
    // 800 (setup): the odds; the combat rate x60 (setup): the air fight is likely to leave none a fighter.
    // (The 3D card is read through the bridge, where the month's other moves are made on loading: Groupement de Chasse 1
    // goes back to Lille, out of range, so the raid there is the bombers alone, and its card says so; and 2. Jagddivision
    // is the month's again, so the third raid's 3D card is not read here.)
    const cases: [ReturnType<typeof saar>, keyof typeof NONE, keyof typeof NONE | null][] = [];
    cases.push([saar(0, 'alone'), 'alone', 'alone']);
    cases.push([saar(0, 'far'), 'reach', 'alone']);
    const many = saar(0);
    const jd = many.g.airFleets.find((f) => f.id === 3)!;
    jd.ftr = 800; jd.est.ftr = Math.max(jd.est.ftr, 800);
    cases.push([many, 'odds', null]);
    for (const [c, why, why3d] of cases) {
      const p = planRaid(c.g, 'ground', c.target, c.ids, 'FRA');
      expect(p.why).toBeNull();
      expect(p.strafe).toEqual({ heading: HEADING, note: '', names: [], none: NONE[why] });
      const page = airPage(c.g, `plan:ground:${c.target}:${p.picked.join('.')}`)!;
      expect(page.sections.find((s) => s.heading === HEADING)).toEqual({ heading: HEADING, text: NONE[why], rows: [] });
      if (!why3d) continue;
      TC.load(saveGame(c.g));
      expect(TC.page(`plan:ground:${c.target}:${p.picked.join('.')}`).card.strafe).toEqual({ heading: HEADING, note: '', names: [], none: NONE[why3d] });
    }
    // The odds: the fight each group carries is 0 (the defenders' weight above the raid's fighters').
    expect(strafeCarry(assessAir(many.g, many.g.airFleets.filter((f) => many.ids.includes(f.id)), 'ground', many.target))).toBe(0);
    // The fought-out line: Groupement de Chasse 3 has the reach and carries some of its fight, but the air fight the
    // card expects is likely to leave it no fighter.
    AIR.combat.fighters = WAS * 60;
    const hard = saar(0);
    const p = planRaid(hard.g, 'ground', hard.target, hard.ids, 'FRA');
    expect(strafeCarry(assessAir(hard.g, hard.g.airFleets.filter((f) => hard.ids.includes(f.id)), 'ground', hard.target))).toBeGreaterThan(0);
    expect(p.strafe).toEqual({ heading: HEADING, note: '', names: [], none: NONE.fought });
  });

  it('absent with the switch off, on any other kind of raid, and on a raid that is not the player\'s own', () => {
    flyKinds([]);
    expect(strafeOn()).toBe(false);
    const c = saar(0);
    const p = planRaid(c.g, 'ground', c.target, c.ids, 'FRA');
    expect(p.strafe).toBeUndefined();
    expect('strafe' in p).toBe(false);
    const page = airPage(c.g, `plan:ground:${c.target}:${p.picked.join('.')}`)!;
    expect(page.sections.some((s) => s.heading === HEADING)).toBe(false);
    TC.load(saveGame(c.g));
    const card = TC.page(`plan:ground:${c.target}:${p.picked.join('.')}`).card;
    expect(card.why).toBe('');
    expect('strafe' in card).toBe(false);
    // On: a bombing raid carries none.
    on();
    const b = saar(0);
    const t = raidTargets(b.g, 'bomb', 'FRA')[0];
    expect(planRaid(b.g, 'bomb', t.id, undefined, 'FRA').strafe).toBeUndefined();
    // On: a German raid on French troops in Alsace (2. Jagddivision moved to the Saar, with Kampfgeschwader 1) is weighed
    // with its strafers, and its forecast names one, but no card of it carries the section: the player's sight is his own.
    const e = saar(0);
    const foe = raidTargets(e.g, 'ground', 'GER').find((x) => e.g.regions[x.id].name === 'Alsace')!;
    e.g.airFleets.find((f) => f.id === 3)!.base = e.g.regions.find((r) => r.name === 'Saar')!.id;
    heard = [];
    const ep = planRaid(e.g, 'ground', foe.id, [31, 3], 'GER');
    expect(ep.why).toBeNull();
    expect(heard.filter((x) => x.route === 'card' && x.nat === 'GER').map((x) => x.strafers)).toEqual([[3]]);
    expect(ep.strafe).toBeUndefined();
  });

  it('the card\'s list is exactly the ids strafersExpected gave the card\'s own forecast, on a spread of raids and air fights', () => {
    on();
    let named = 0, none = 0;
    for (const mult of [1, 8, 26, 28, 30, 60]) {
      for (const groups of ['both', 'far', 'alone', 'three'] as const) {
        AIR.combat.fighters = WAS * mult;
        const c = saar(0, groups);
        heard = [];
        const p = planRaid(c.g, 'ground', c.target, c.ids, 'FRA');
        expect(p.why).toBeNull();
        const card = heard.filter((x) => x.route === 'card');
        expect(card.length).toBe(1);
        // The same call's ids, named as the card names its groups (the seats' names).
        expect(p.strafe!.names).toEqual(card[0].strafers.map((id) => p.seats.find((s) => s.id === id)!.name));
        // And strafersExpected itself, given the air fight the card expects, says the same.
        const a = assessAir(c.g, c.g.airFleets.filter((f) => c.ids.includes(f.id)), 'ground', c.target);
        const fc = forecastAir(c.g, a, 'ground', c.target);
        expect(strafersExpected(c.g, a, fc.ftrLoss - fc.fire!).ids).toEqual(card[0].strafers);
        // Naming none, the line of the first cause that is true (19:17Z): bombers alone; no reach (Groupement de Chasse 1
        // at Namur alone); the odds (no carry); else the air fight.
        const why = groups === 'alone' ? 'alone' : groups === 'far' ? 'reach' : strafeCarry(a) > 0 ? 'fought' : 'odds';
        expect(p.strafe!.none).toBe(card[0].strafers.length ? '' : NONE[why]);
        expect(p.strafe!.note).toBe(card[0].strafers.length ? NOTE : '');
        if (card[0].strafers.length) named++; else none++;
      }
    }
    expect(named).toBeGreaterThan(5);
    expect(none).toBeGreaterThan(5);
  });
});

describe('the raid report: who went down', () => {
  it('the settled raid: the report\'s line is fly()\'s strafers on 50 lucks, at the edge where the card says likely and the dice differ', () => {
    on();
    // A heavier air fight than the game's (the combat rate x28): the card names Groupement de Chasse 3 as likely, and
    // over 50 lucks it is sometimes shot out of the sky before it can go down.
    AIR.combat.fighters = WAS * 28;
    const c0 = saar(0);
    expect(planRaid(c0.g, 'ground', c0.target, c0.ids, 'FRA').strafe!.names).toEqual(['Groupement de Chasse 3']);
    const seen = new Map<string, number>();
    for (let k = 0; k < 50; k++) {
      const c = saar(k);
      heard = [];
      const rep = launchRaid(c.g, 'ground', c.target, c.ids, 'FRA')!;
      const settled = heard.filter((x) => x.route === 'settled');
      expect(settled.length).toBe(1);
      expect(rep.strafed).toEqual(names(settled[0].strafers));
      const line = strafedLine(rep, 'FRA');
      // (A5, the UI director 19:10Z and 19:17Z: where the air fight left it under one fighter's weight on the troops, its
      // line says it had too little fight left to do any harm.)
      const w = settled[0].weight!;
      expect(line).toBe(!settled[0].strafers.length ? `Groupement de Chasse 1 and Groupement de Chasse 3 ${STRAFE_STAYED}` : w < 1 ? `Groupement de Chasse 3 ${LITTLE} Groupement de Chasse 1 ${STRAFE_STAYED}` : `Groupement de Chasse 3 went down and strafed. Groupement de Chasse 1 ${STRAFE_STAYED}`);
      seen.set(line, (seen.get(line) ?? 0) + 1);
      // The report kept it: read back from the save.
      expect(loadGame(saveGame(c.g))!.airReports.at(-1)!.strafed).toEqual(rep.strafed);
      // The defender reading his own troops' raid: her words do not cover it, so nothing.
      expect(strafedLine(rep, 'GER')).toBe('');
    }
    expect(seen.get(`Groupement de Chasse 3 went down and strafed. Groupement de Chasse 1 ${STRAFE_STAYED}`)).toBeGreaterThan(0);
    expect(seen.get(`Groupement de Chasse 1 and Groupement de Chasse 3 ${STRAFE_STAYED}`)).toBeGreaterThan(0);
  });

  it('several groups are joined as the report joins names; none with the reach: the group beyond it is named as not gone down, the bombers alone read nobody went down', () => {
    on();
    const two = saar(0);
    two.g.airFleets.find((f) => f.id === GC1)!.base = two.g.regions.find((r) => r.name === 'Lorraine')!.id;
    const r2 = launchRaid(two.g, 'ground', two.target, two.ids, 'FRA')!;
    expect(strafedLine(r2, 'FRA')).toBe(`${r2.strafed![0]} and ${r2.strafed![1]} went down and strafed.`);
    expect([...r2.strafed!].sort()).toEqual(names([GC1, GC3]));
    const three = saar(0, 'three');
    const r3 = launchRaid(three.g, 'ground', three.target, three.ids, 'FRA')!;
    expect(r3.strafed!.length).toBe(3);
    expect(strafedLine(r3, 'FRA')).toBe(`${r3.strafed![0]}, ${r3.strafed![1]} and ${r3.strafed![2]} went down and strafed.`);
    for (const groups of ['far', 'alone'] as const) {
      const c = saar(0, groups);
      const rep = launchRaid(c.g, 'ground', c.target, c.ids, 'FRA')!;
      expect(rep.strafed).toEqual([]);
      expect(strafedLine(rep, 'FRA')).toBe(groups === 'far' ? `Groupement de Chasse 1 ${STRAFE_STAYED}` : NOBODY);
    }
  });

  it('the fought raid: the line names the battle\'s strafers, on the after card, to the raider only', () => {
    for (const k of [0, 1]) {
      on();
      const f = saar(k);
      const sim = airBattle(airTicket(f.g, 'ground', f.target, f.ids, 'FRA').ticket!) as AirSim;
      fight(sim);
      const o = sim.outcome();
      heard = [];
      const fought = foughtAir(o);
      const rep = launchRaid(f.g, 'ground', f.target, f.ids, 'FRA', fought)!;
      const told = heard.filter((x) => x.route === 'fought');
      expect(told.length).toBe(1);
      expect([...rep.strafed!].sort()).toEqual(names([...(o.strafers ?? [])]).sort());
      const line = rep.strafed!.length ? `${rep.strafed!.join(' and ')} went down and strafed. Groupement de Chasse 1 did not go down to strafe.` : NOBODY;
      expect(strafedLine(rep, 'FRA')).toBe(line);
      // The after card: after what the bombers did and before the bill, to the side that flew it.
      const card = afterCard(f.g, rep, fought);
      expect(card.lines.filter((x) => x === line).length).toBe(1);
      expect(card.lines.indexOf(line)).toBe(1 + (fought.staff ? 1 : 0));
      // The defender reading it: nothing new.
      const def = loadGame(saveGame(f.g))!;
      def.human = 'GER';
      expect(afterCard(def, rep, fought).lines.includes(line)).toBe(false);
      // Switched off, the same battle's card says nothing of it (no report field).
      const bare = { ...rep };
      delete bare.strafed;
      expect(afterCard(f.g, bare, fought).lines.some((x) => x.includes('strafe'))).toBe(false);
    }
  });

  it('through the bridge: the 3D act\'s note carries the line whole before the report\'s own words; off, it is as before', () => {
    on();
    const c = saar(0);
    TC.load(saveGame(c.g));
    const r = TC.act(`raid:ground:${c.target}:${c.ids.join('.')}`);
    expect(r.ok).toBe(true);
    // (Changed on the sky gate, 16:04Z, and back on the ruling of 18:14Z: the group carries some of its fight there, see
    // the card above, so the report says it went down.)
    expect(r.note.startsWith('Groupement de Chasse 3 went down and strafed. ')).toBe(true);
    flyKinds([]);
    TC.load(saveGame(saar(0).g));
    const off = TC.act(`raid:ground:${c.target}:${c.ids.join('.')}`);
    expect(off.ok).toBe(true);
    expect(off.note.includes('strafe')).toBe(false);
  });

  it('nothing shown and nothing saved with the switch off; an older report without the field says nothing', () => {
    flyKinds([]);
    const c = saar(3);
    const rep = launchRaid(c.g, 'ground', c.target, c.ids, 'FRA')!;
    expect('strafed' in rep).toBe(false);
    expect(strafedLine(rep, 'FRA')).toBe('');
    expect(saveGame(c.g).includes('"strafed"')).toBe(false);
    // A report from an older save, read with the switch on: no field, no line.
    on();
    expect(strafedLine(loadGame(saveGame(c.g))!.airReports.at(-1)!, 'FRA')).toBe('');
  });
});

// The UI director, 19:10Z A5 and 19:17Z (her readings 3 and 4): "{A} went down and strafed. {B} went down to strafe, but
// had too little fight left to do any harm."; two "{A} and {B}", three or more "{A}, {B} and {C}"; a group whose harm on
// the troops is under one fighter's weight (the game's own unit, the design director 19:09Z item 3); "The aircraft found
// little to hit." where the raid as a whole did no harm worth a figure; where the only aircraft over the troops were such
// groups, their line alone. The Saar with all three French fighter groups at Lorraine against 2. Jagddivision at a
// strength the setup sets, near the edge where each group carries almost none of its fight.
describe('the raid report: too little fight left to do any harm (A5)', () => {
  function edge(n: number, bombers = true, k = 0) {
    const c = saar(k, 'three');
    const d = c.g.airFleets.find((f) => f.id === 3)!;
    d.ftr = n; d.est.ftr = Math.max(d.est.ftr, n);
    return { ...c, ids: bombers ? c.ids : c.ids.filter((id) => id !== BOMBERS) };
  }

  it('the forms, each sentence opening with a capital', () => {
    const rep = (strafed: string[], little: string[]) => ({ mission: 'ground', attNat: 'FRA', strafed, ...(little.length ? { strafeLittle: { names: little } } : {}) });
    expect(strafedLine(rep(['the 3rd'], ['the 3rd']), 'FRA')).toBe(`The 3rd ${LITTLE}`);
    expect(strafedLine(rep(['A', 'B'], ['B']), 'FRA')).toBe(`A went down and strafed. B ${LITTLE}`);
    expect(strafedLine(rep(['A', 'B', 'C'], ['A', 'B']), 'FRA')).toBe(`C went down and strafed. A and B ${LITTLE}`);
    expect(strafedLine(rep(['A', 'B', 'C'], ['A', 'B', 'C']), 'FRA')).toBe(`A, B and C ${LITTLE}`);
    expect(strafedLine(rep(['the 3rd', 'B'], []), 'FRA')).toBe('The 3rd and B went down and strafed.');
    expect(strafedLine(rep(['A'], ['A']), 'GER')).toBe('');
  });

  it('the settled raid: who had under one fighter\'s weight on the troops, in the report\'s words and kept in the save; the result sentence for no harm', () => {
    on();
    // 646: Groupement de Chasse 3 with a fighter's weight or more, the other two with less.
    const a = edge(646);
    heard = [];
    const r1 = launchRaid(a.g, 'ground', a.target, a.ids, 'FRA')!;
    const settled = heard.find((x) => x.route === 'settled')!;
    expect(r1.strafed!.length).toBe(3);
    expect(r1.strafeLittle).toEqual({ names: names([GC1, GC2]) });
    expect(strafedLine(r1, 'FRA')).toBe(`Groupement de Chasse 3 went down and strafed. Groupement de Chasse 1 and Groupement de Chasse 2 ${LITTLE}`);
    expect(Math.round(settled.cut! * 100)).toBe(0);
    expect(r1.result).toBe(HARM_LITTLE);
    expect(resultFor(r1, 'FRA')).toBe(HARM_LITTLE);
    expect(resultFor(r1, 'GER')).toBe(HARM_LITTLE);
    expect(strafedLine(r1, 'GER')).toBe('');
    expect(loadGame(saveGame(a.g))!.airReports.at(-1)!.strafeLittle).toEqual(r1.strafeLittle);
    // 648: all three with less, the bombers' weight beside them: three names joined, and the result sentence stands.
    const b = edge(648);
    const r2 = launchRaid(b.g, 'ground', b.target, b.ids, 'FRA')!;
    expect(r2.strafeLittle).toEqual({ names: names([GC1, GC2, GC3]) });
    expect(strafedLine(r2, 'FRA')).toBe(`Groupement de Chasse 1, Groupement de Chasse 2 and Groupement de Chasse 3 ${LITTLE}`);
    expect(resultFor(r2, 'FRA')).toBe(HARM_LITTLE);
    // 648 with no bombers: they were all that reached the troops. The raider reads their line alone; the defender, whom
    // her words do not cover, the report's own sentence.
    const c = edge(648, false);
    const r3 = launchRaid(c.g, 'ground', c.target, c.ids, 'FRA')!;
    expect(r3.strafeLittle).toEqual({ names: names([GC1, GC2, GC3]), alone: true });
    expect(r3.result).toBe(HARM_LITTLE);
    expect(resultFor(r3, 'FRA')).toBe('');
    expect(resultFor(r3, 'GER')).toBe(r3.result);
    // As built (200 German fighters): every group with a fighter's weight or more, no field written.
    const d = saar(0, 'three');
    const r4 = launchRaid(d.g, 'ground', d.target, d.ids, 'FRA')!;
    expect(r4.strafed!.length).toBe(3);
    expect('strafeLittle' in r4).toBe(false);
    expect(saveGame(d.g).includes('"strafeLittle"')).toBe(false);
    expect(strafedLine(r4, 'FRA')).toBe(`${r4.strafed![0]}, ${r4.strafed![1]} and ${r4.strafed![2]} went down and strafed.`);
  });

  it('the result sentence: "The raids did the troops little harm." (or "no harm") exactly where the cut prints as 0%, with the rule on; off, as shipped', () => {
    on();
    for (const [n, mult] of [[200, 1], [0, 1], [646, 1], [200, 30]] as const) {
      AIR.combat.fighters = WAS * mult;
      const c = saar(0, 'three');
      const d = c.g.airFleets.find((f) => f.id === 3)!;
      d.ftr = n;
      heard = [];
      const rep = launchRaid(c.g, 'ground', c.target, c.ids, 'FRA')!;
      const cut = heard.find((x) => x.route === 'settled')!.cut!;
      if (Math.round(cut * 100) > 0) expect(rep.result.startsWith('The raids wore down ')).toBe(true);
      else expect(rep.result).toBe(cut > 0 ? HARM_LITTLE : HARM_NONE);
    }
    AIR.combat.fighters = WAS;
    flyKinds([]);
    const off = saar(0, 'three');
    const r = launchRaid(off.g, 'ground', off.target, off.ids, 'FRA')!;
    expect('strafeLittle' in r).toBe(false);
    expect(resultFor(r, 'FRA')).toBe(r.result);
  });

  it('the fought raid: a group whose passes counted under one fighter on the troops is told so, from the field\'s own count', () => {
    on();
    let little = 0;
    for (const k of [0, 1]) {
      const f = edge(648, true, k);
      const sim = airBattle(airTicket(f.g, 'ground', f.target, f.ids, 'FRA').ticket!) as AirSim;
      fight(sim);
      const o = sim.outcome();
      // The field's count group by group sums to its whole.
      const by = o.strafedBy!;
      expect(Object.values(by).reduce((t, x) => t + x, 0)).toBeCloseTo(o.strafed!, 9);
      const fought = foughtAir(o);
      const rep = launchRaid(f.g, 'ground', f.target, f.ids, 'FRA', fought)!;
      const few = (o.strafers ?? []).filter((id) => (by[id] ?? 0) < 1);
      little += few.length;
      expect(rep.strafeLittle?.names ?? []).toEqual(rep.strafed!.filter((x) => names(few).includes(x)));
      // The after card carries the line to the raider, after what the bombers did.
      const line = strafedLine(rep, 'FRA');
      expect(line.includes(LITTLE)).toBe(few.length > 0);
      expect(afterCard(f.g, rep, fought).lines.filter((x) => x === line).length).toBe(1);
    }
    expect(little).toBeGreaterThan(0);
  });
});

// The UI director, 25 November 2026 21:22Z, g: "A name in its own language is bare ("Groupement de Chasse 3", "JG 26");
// an English one takes "the", "The" at the head of a sentence. That is theGroupName ... The lane's report lines take it:
// A6, A5 (strafers.ts:70, today bare: "2nd Fighter Group went down and strafed."), and j and k". Each line with an English
// name and a name in its own language, at the head of a sentence and inside a list; then from a settled raid with one
// group renamed in English (setup: its name only).
describe('the report lines name their groups by the lane\'s one rule (the UI director, 21:22Z, g)', () => {
  const rep = (strafed: string[], little: string[]) => ({ mission: 'ground', attNat: 'FRA', strafed, ...(little.length ? { strafeLittle: { names: little } } : {}) });
  it('the forms, both kinds of name, at the head of a sentence and inside a list', () => {
    expect(strafedLine(rep(['2nd Fighter Group'], []), 'FRA')).toBe('The 2nd Fighter Group went down and strafed.');
    expect(strafedLine(rep(['JG 26'], []), 'FRA')).toBe('JG 26 went down and strafed.');
    expect(strafedLine(rep(['2nd Fighter Group', 'JG 26'], []), 'FRA')).toBe('The 2nd Fighter Group and JG 26 went down and strafed.');
    expect(strafedLine(rep(['JG 26', '2nd Fighter Group', '3rd Fighter Aviation Division'], []), 'FRA')).toBe('JG 26, the 2nd Fighter Group and the 3rd Fighter Aviation Division went down and strafed.');
    expect(strafedLine(rep(['2nd Fighter Group'], ['2nd Fighter Group']), 'FRA')).toBe(`The 2nd Fighter Group ${LITTLE}`);
    expect(strafedLine(rep(['Groupement de Chasse 3'], ['Groupement de Chasse 3']), 'FRA')).toBe(`Groupement de Chasse 3 ${LITTLE}`);
    expect(strafedLine(rep(['JG 26', '2nd Fighter Group'], ['JG 26', '2nd Fighter Group']), 'FRA')).toBe(`JG 26 and the 2nd Fighter Group ${LITTLE}`);
    expect(strafedLine(rep(['Groupement de Chasse 3', '2nd Fighter Group'], ['2nd Fighter Group']), 'FRA')).toBe(`Groupement de Chasse 3 went down and strafed. The 2nd Fighter Group ${LITTLE}`);
  });
  it('a settled raid: Groupement de Chasse 1 renamed in English, the 646 edge raid (one group with a fighter\'s weight, two with less)', () => {
    on();
    const c = saar(0, 'three');
    const d = c.g.airFleets.find((f) => f.id === 3)!;
    d.ftr = 646; d.est.ftr = Math.max(d.est.ftr, 646);
    c.g.airFleets.find((f) => f.id === GC1)!.name = '1st Fighter Group';
    const r = launchRaid(c.g, 'ground', c.target, c.ids, 'FRA')!;
    expect(r.strafeLittle).toEqual({ names: ['1st Fighter Group', 'Groupement de Chasse 2'] });
    expect(strafedLine(r, 'FRA')).toBe(`Groupement de Chasse 3 went down and strafed. The 1st Fighter Group and Groupement de Chasse 2 ${LITTLE}`);
    // The report keeps the names as the groups have them: the rule is the line's.
    expect(r.strafed).toContain('1st Fighter Group');
  });
});

// The UI director, 25 November 2026 21:22Z, i: "a line that says the outcome only, true beside any report and on either
// side. Under the lane: The cut rounds to 0%: The raids did the troops little harm. ... The cut is nothing at all: The
// raids did the troops no harm. Off, the base's "The aircraft found little to hit." stands as shipped."
describe('the line where the harm rounds to nothing (the UI director, 21:22Z, i)', () => {
  const HARM_LITTLE = 'The raids did the troops little harm.', HARM_NONE = 'The raids did the troops no harm.';
  it('under the lane: little harm where the cut prints as 0%, no harm where it is nothing at all; the same sentence to both sides', () => {
    on();
    // 646 German fighters (round seven's edge raid): a cut above nothing that prints as 0%.
    const a = saar(0, 'three');
    const d = a.g.airFleets.find((f) => f.id === 3)!;
    d.ftr = 646; d.est.ftr = Math.max(d.est.ftr, 646);
    heard = [];
    const r1 = launchRaid(a.g, 'ground', a.target, a.ids, 'FRA')!;
    const cut1 = heard.find((x) => x.route === 'settled')!.cut!;
    expect(cut1).toBeGreaterThan(0);
    expect(Math.round(cut1 * 100)).toBe(0);
    expect(r1.result).toBe(HARM_LITTLE);
    expect(resultFor(r1, 'FRA')).toBe(HARM_LITTLE);
    expect(resultFor(r1, 'GER')).toBe(HARM_LITTLE);
    // Groupement de Chasse 1 alone at Namur, beyond its reach to strafe, no bombers: nothing reaches the troops.
    const b = saar(0, 'far');
    heard = [];
    const r2 = launchRaid(b.g, 'ground', b.target, [GC1], 'FRA')!;
    expect(heard.find((x) => x.route === 'settled')!.cut).toBe(0);
    expect(r2.result).toBe(HARM_NONE);
    expect(resultFor(r2, 'GER')).toBe(HARM_NONE);
    // As built (200 German fighters): the cut prints, as before.
    const c = saar(0, 'three');
    const r3 = launchRaid(c.g, 'ground', c.target, c.ids, 'FRA')!;
    expect(r3.result.startsWith('The raids wore down ')).toBe(true);
  });
  // (Rewritten at the join of the release 2 rules line and the Play line, 15 December 2026. When this test was written
  // the shipped line for a raid that cut nothing was "The aircraft found little to hit." whatever had happened.
  // Release 1.5.2 on the Play line since says which: where aircraft reached troops and cut nothing, "The raids did not
  // cut the organisation of XII Corps at the Saar." (since 26 December 2026 "did not wear down XII Corps"); "The aircraft found little to hit." is kept for a raid that
  // reached no troops. With the strafers' rule off the game prints as the Play line ships it, so the test now holds
  // that line.)
  it('off: as shipped where nothing was cut, the Play line\'s words of release 1.5.2', () => {
    flyKinds([]);
    // (Setup: the German corps at the Saar counted as no divisions, so the weight falls on nothing: troopCut is 0.)
    const b = saar(0, 'far');
    for (const c of b.g.regions[b.target].units) if (c.nat === 'GER') c.divs = 0;
    const r2 = launchRaid(b.g, 'ground', b.target, [GC1], 'FRA')!;
    expect(r2.result).toBe('The raids did not wear down XII Corps at the Saar.');
    expect(r2.result).not.toBe(FOUND_LITTLE);
  });
});

// The UI director, 25 November 2026 21:22Z, h: "Only the raider's report card prints the A5 line by itself. Every other
// reader of the raid's result keeps i's line, by the cut: the news, the raided side's report, the month card's raid row
// (monthcard.ts:784, to both sides) and the 3D raid list. So the result is never emptied, the month card never loses the
// raid, and no double space appears in the news." Round seven's alone case: the Saar, all three French fighter groups
// at Lorraine with no bombers, against 2. Jagddivision at 648 (setup), each going down with under one fighter's weight.
describe('the alone case: only the raider\'s report card prints the A5 line by itself (the UI director, 21:22Z, h)', () => {
  const HARM_LITTLE = 'The raids did the troops little harm.';
  function alone() {
    const c = saar(0, 'three');
    const d = c.g.airFleets.find((f) => f.id === 3)!;
    d.ftr = 648; d.est.ftr = Math.max(d.est.ftr, 648);
    return { ...c, ids: c.ids.filter((id) => id !== BOMBERS) };
  }
  it('the report card (the raider) the A5 line alone; the news, the defender, the month card to both sides and the raid list keep the result sentence', async () => {
    on();
    const c = alone();
    const { monthCard, monthMark } = await import('../src/campaign/monthcard');
    const { raidReplays } = await import('../src/campaign/airwar');
    const marks = { FRA: monthMark(c.g, 'FRA'), GER: monthMark(c.g, 'GER') };
    const news0 = c.g.headlines.length;
    const r = launchRaid(c.g, 'ground', c.target, c.ids, 'FRA')!;
    expect(r.strafeLittle).toEqual({ names: names([GC1, GC2, GC3]), alone: true });
    expect(r.result).toBe(HARM_LITTLE);
    // The raider's report card (ui/main.ts airReportCard: strafedThenResult, the line then resultFor): the A5 line by itself.
    expect(resultFor(r, 'FRA')).toBe('');
    expect(strafedLine(r, 'FRA')).toBe(`Groupement de Chasse 1, Groupement de Chasse 2 and Groupement de Chasse 3 ${LITTLE}`);
    // The raided side's report: the result sentence.
    expect(resultFor(r, 'GER')).toBe(HARM_LITTLE);
    // The news (both sides read it): the result sentence, and no double space.
    const news = c.g.headlines.slice(news0).map((h) => h.text).filter((t) => t.includes('raid the German troops'));
    expect(news.length).toBe(1);
    expect(news[0]).toContain(` troops at the Saar. ${HARM_LITTLE} `);
    expect(news[0].includes('  ')).toBe(false);
    // The month card's raid row, to both sides: the raid is there, the result sentence under it.
    for (const nat of ['FRA', 'GER'] as const) {
      const card = monthCard(c.g, marks[nat], nat);
      const rows = [card.lead, ...card.rows].filter((x) => x?.report?.type === 'air' && x.report.id === r.id);
      expect(rows.length, nat).toBe(1);
      expect(rows[0]!.follows, nat).toBe(HARM_LITTLE);
    }
    // The raid list (the 3D replays, as either side reads it; flownRaids, which the bridge's raidsSince reads for the 3D
    // act's note, is the player's own reading of it, so the note opens with the result sentence and the line follows).
    const { flownRaids } = await import('../src/campaign/turn');
    for (const nat of ['FRA', 'GER']) expect(raidReplays(c.g, c.g.turn, nat).find((x) => x.id === r.id)!.result).toBe(HARM_LITTLE);
    expect(flownRaids(c.g).find((x) => x.id === r.id)!.result).toBe(HARM_LITTLE);
  });
});

// The UI director, 25 November 2026 21:22Z, j and k, and 21:28Z: the three sentences, one group, two "{A} and {B}" and
// three or more "{A}, {B} and {C}", every name by theGroupName; "The order of the report's lines, as the raid ran: those
// that strafed; those too short of fuel to go down; those that ran short after going down; those caught; those with too
// little fight left (the A5 line). Each cause its own sentence; a group in one only." The fought battles that make each
// line are in tests/air-troops-r2.test.ts; here the forms, from a report (smallest setup: the report's fields only).
describe('what ended a group\'s strafing short: the forms and the order (the UI director, 21:22Z j and k, 21:28Z)', () => {
  const SHORT = ['was too short of fuel to go down and turned for home.', 'were too short of fuel to go down and turned for home.'];
  const FUEL = ['went down to strafe, but ran short of fuel and turned for home before it could do any harm.', 'went down to strafe, but ran short of fuel and turned for home before they could do any harm.'];
  const CAUGHT = ['went down to strafe, but was caught by enemy fighters before it could do any harm.', 'went down to strafe, but were caught by enemy fighters before they could do any harm.'];
  type End = { short?: string[]; fuel?: string[]; caught?: string[] };
  const rep = (strafed: string[], end: End, little: string[] = []) => ({ mission: 'ground', attNat: 'FRA', strafed, strafeEnd: end, ...(little.length ? { strafeLittle: { names: little } } : {}) });
  it('her words, kept with the others', () => {
    expect(STRAFE_WORDS.short).toEqual(SHORT);
    expect(STRAFE_WORDS.fuel).toEqual(FUEL);
    expect(STRAFE_WORDS.caught).toEqual(CAUGHT);
  });
  it('one, two, three or more; a name in its own language and an English one, at the head of a sentence and inside a list', () => {
    for (const [key, W] of [['short', SHORT], ['fuel', FUEL], ['caught', CAUGHT]] as const) {
      const lead = ''; // (No line for nobody before k: the k line alone, the UI director 26 Nov 02:06Z, answer 2.)
      expect(strafedLine(rep([], { [key]: ['Groupement de Chasse 3'] }), 'FRA')).toBe(`${lead}Groupement de Chasse 3 ${W[0]}`);
      expect(strafedLine(rep([], { [key]: ['2nd Fighter Group'] }), 'FRA')).toBe(`${lead}The 2nd Fighter Group ${W[0]}`);
      expect(strafedLine(rep([], { [key]: ['2nd Fighter Group', 'JG 26'] }), 'FRA')).toBe(`${lead}The 2nd Fighter Group and JG 26 ${W[1]}`);
      expect(strafedLine(rep([], { [key]: ['JG 26', '2nd Fighter Group'] }), 'FRA')).toBe(`${lead}JG 26 and the 2nd Fighter Group ${W[1]}`);
      expect(strafedLine(rep([], { [key]: ['JG 26', 'Groupement de Chasse 3', '3rd Fighter Aviation Division'] }), 'FRA')).toBe(`${lead}JG 26, Groupement de Chasse 3 and the 3rd Fighter Aviation Division ${W[1]}`);
    }
  });
  it('in the order the raid ran, each cause its own sentence, a group in one only; the defender reads none of it', () => {
    // (A fought group of `strafed` whose strafing fuel or a catch ended is told by that cause, not as having strafed.)
    const r = rep(['A', '1st Fighter Group', 'C', 'D'], { short: ['B'], fuel: ['1st Fighter Group'], caught: ['C'] }, ['D']);
    expect(strafedLine(r, 'FRA')).toBe(`A went down and strafed. B ${SHORT[0]} The 1st Fighter Group ${FUEL[0]} C ${CAUGHT[0]} D ${LITTLE}`);
    expect(strafedLine(r, 'GER')).toBe('');
    // A caught group that never began a pass is not among `strafed`: it went down all the same, so no line for nobody.
    expect(strafedLine(rep([], { caught: ['C'] }), 'FRA')).toBe(`C ${CAUGHT[0]}`);
    expect(strafedLine(rep([], { fuel: ['C'] }), 'FRA')).toBe(`C ${FUEL[0]}`);
    // Too short of fuel to go down beside groups that did.
    expect(strafedLine(rep(['A'], { short: ['B', 'C'] }), 'FRA')).toBe(`A went down and strafed. B and C ${SHORT[1]}`);
  });
  it('the k line alone: the line for nobody only where the line would otherwise say nothing (the UI director, 26 Nov 02:06Z, answer 2)', () => {
    // "Each group that did not go down has its own line saying why, so "No fighter group went down to strafe." says it twice."
    expect(strafedLine(rep([], { short: ['Groupement de Chasse 3'] }), 'FRA')).toBe(`Groupement de Chasse 3 ${SHORT[0]}`);
    expect(strafedLine(rep([], { short: ['Groupement de Chasse 1', '3rd Fighter Group'] }), 'FRA')).toBe(`Groupement de Chasse 1 and the 3rd Fighter Group ${SHORT[1]}`);
    expect(strafedLine(rep([], { short: ['A'], caught: ['C'] }), 'FRA')).toBe(`A ${SHORT[0]} C ${CAUGHT[0]}`);
    // Nothing else to say: the line for nobody, as before (the settled raid with no group within reach says it too).
    expect(strafedLine(rep([], {}), 'FRA')).toBe(NOBODY);
    expect(strafedLine({ mission: 'ground', attNat: 'FRA', strafed: [] }, 'FRA')).toBe(NOBODY);
    for (const line of [strafedLine(rep([], { short: ['B'] }), 'FRA'), strafedLine(rep(['A'], { short: ['B'] }), 'FRA')]) expect(line.includes(NOBODY)).toBe(false);
  });
  it('the settled raid knows no fuel and no catch: none of these lines, and no field', () => {
    on();
    for (const n of [200, 646, 648]) {
      const c = saar(0, 'three');
      const d = c.g.airFleets.find((f) => f.id === 3)!;
      d.ftr = n; d.est.ftr = Math.max(d.est.ftr, n);
      const r = launchRaid(c.g, 'ground', c.target, c.ids, 'FRA')!;
      expect('strafeEnd' in r).toBe(false);
    }
    expect(saveGame(saar(0).g).includes('"strafeEnd"')).toBe(false);
  });
});

// The UI director, 26 November 2026 03:59Z, 2: "Name it. Where a group that did not go down has no cause line of its own,
// it takes a plain line after the cause lines: "{The 3rd Fighter Group} did not go down to strafe." (two: "{A} and {B} did
// not go down to strafe."). "No fighter group went down to strafe." stays only where no group has a line at all, as in
// your settled cases." The forms, from a report (smallest setup: the report's fields only); the fought battles that make
// the line are in tests/air-troops-r2.test.ts.
describe('a group that did not go down, with no cause line of its own, is named (the UI director, 26 Nov 03:59Z, 2)', () => {
  const STAYED = 'did not go down to strafe.';
  const SHORT = ['was too short of fuel to go down and turned for home.', 'were too short of fuel to go down and turned for home.'];
  const CAUGHT = ['went down to strafe, but was caught by enemy fighters before it could do any harm.', 'went down to strafe, but were caught by enemy fighters before they could do any harm.'];
  type End = { short?: string[]; fuel?: string[]; caught?: string[] };
  const rep = (strafed: string[], stayed: string[], end: End = {}, little: string[] = []) => ({ mission: 'ground', attNat: 'FRA', strafed, ...(Object.keys(end).length ? { strafeEnd: end } : {}), ...(little.length ? { strafeLittle: { names: little } } : {}), ...(stayed.length ? { strafeStayed: stayed } : {}) });
  it('her words', () => {
    expect(STRAFE_STAYED).toBe(STAYED);
  });
  it('one and two, a name in its own language bare and an English one with "The" at the head of the sentence', () => {
    expect(strafedLine(rep([], ['3rd Fighter Group']), 'FRA')).toBe(`The 3rd Fighter Group ${STAYED}`);
    expect(strafedLine(rep([], ['Groupement de Chasse 2']), 'FRA')).toBe(`Groupement de Chasse 2 ${STAYED}`);
    expect(strafedLine(rep([], ['Groupement de Chasse 1', 'Groupement de Chasse 2']), 'FRA')).toBe(`Groupement de Chasse 1 and Groupement de Chasse 2 ${STAYED}`);
    expect(strafedLine(rep([], ['2nd Fighter Group', 'JG 26']), 'FRA')).toBe(`The 2nd Fighter Group and JG 26 ${STAYED}`);
    expect(strafedLine(rep([], ['JG 26', '2nd Fighter Group']), 'FRA')).toBe(`JG 26 and the 2nd Fighter Group ${STAYED}`);
    // (Three or more, which her words imply but do not print: joined as the report joins its names.)
    expect(strafedLine(rep([], ['Groupement de Chasse 1', 'Groupement de Chasse 2', '4th Fighter Group']), 'FRA')).toBe(`Groupement de Chasse 1, Groupement de Chasse 2 and the 4th Fighter Group ${STAYED}`);
  });
  it('after the cause lines, last of all (after the A5 line too); the line for nobody never beside it; the defender reads none of it', () => {
    expect(strafedLine(rep(['A'], ['B']), 'FRA')).toBe(`A went down and strafed. B ${STAYED}`);
    expect(strafedLine(rep([], ['C'], { short: ['A', 'B'] }), 'FRA')).toBe(`A and B ${SHORT[1]} C ${STAYED}`);
    expect(strafedLine(rep(['A', 'B'], ['D', 'E'], { caught: ['C'] }, ['B']), 'FRA')).toBe(`A went down and strafed. C ${CAUGHT[0]} B ${LITTLE} D and E ${STAYED}`);
    expect(strafedLine(rep(['A'], ['B']), 'GER')).toBe('');
    expect(strafedLine(rep([], ['B']), 'FRA')).not.toContain(NOBODY);
    // No group with a line at all: the line for nobody, as before.
    expect(strafedLine(rep([], []), 'FRA')).toBe(NOBODY);
  });
  it('the settled raid names the group that did not go down, as a fought one does; with no group to name, "No fighter group went down to strafe." stands', () => {
    on();
    for (const groups of ['far', 'alone'] as const) {
      const c = saar(0, groups);
      const r = launchRaid(c.g, 'ground', c.target, c.ids, 'FRA')!;
      expect(r.strafed, groups).toEqual([]);
      expect('strafeStayed' in r, groups).toBe(groups === 'far');
      expect(strafedLine(r, 'FRA'), groups).toBe(groups === 'far' ? `Groupement de Chasse 1 ${STRAFE_STAYED}` : NOBODY);
      expect(saveGame(c.g).includes('"strafeStayed"'), groups).toBe(groups === 'far');
    }
    // Settled with a group that went down and one beyond the reach (Groupement de Chasse 1 at Namur): the group that
    // strafed is named, then the one that did not go down, as a fought raid names them.
    const c = saar(0, 'both');
    const r = launchRaid(c.g, 'ground', c.target, c.ids, 'FRA')!;
    expect('strafeStayed' in r).toBe(true);
    expect(strafedLine(r, 'FRA')).toBe(`Groupement de Chasse 3 went down and strafed. Groupement de Chasse 1 ${STRAFE_STAYED}`);
  });
});

// The UI director, 26 November 2026 05:17Z, round eight, 1: "Before the result line. The group lines stand together in
// the raid's order, the plain line last of them, and the result line closes: "Groupement de Chasse 3 went down and
// strafed. Groupement de Chasse 1 and Groupement de Chasse 2 did not go down to strafe. The raids did the troops little
// harm."" The raider's report card (ui/main.ts airReportCard, strafedThenResult) and the 3D act's note (the bridge).
describe('the group lines before the result line, which closes (the UI director, 26 Nov 05:17Z, round eight, 1)', () => {
  const rep = (strafed: string[], stayed: string[], result: string, alone = false) => ({ mission: 'ground', attNat: 'FRA', strafed, result, ...(alone ? { strafeLittle: { names: strafed, alone: true as const } } : {}), ...(stayed.length ? { strafeStayed: stayed } : {}) });
  it('her example, to the letter, on the raider\'s report card', () => {
    expect(strafedThenResult(rep(['Groupement de Chasse 3'], ['Groupement de Chasse 1', 'Groupement de Chasse 2'], HARM_LITTLE), 'FRA'))
      .toBe('Groupement de Chasse 3 went down and strafed. Groupement de Chasse 1 and Groupement de Chasse 2 did not go down to strafe. The raids did the troops little harm.');
  });
  it('the result line alone where there is no group line (the defender, the switch off, any other raid); the group lines alone where the raider\'s card leaves the result out (h)', () => {
    const r = rep(['Groupement de Chasse 3'], ['Groupement de Chasse 1'], HARM_LITTLE);
    expect(strafedThenResult(r, 'GER')).toBe(HARM_LITTLE);
    expect(strafedThenResult({ mission: 'ground', attNat: 'FRA', result: FOUND_LITTLE }, 'FRA')).toBe(FOUND_LITTLE);
    expect(strafedThenResult({ mission: 'bomb', attNat: 'FRA', result: 'The bombs fell.' }, 'FRA')).toBe('The bombs fell.');
    expect(strafedThenResult(rep(['Groupement de Chasse 3'], ['Groupement de Chasse 1'], HARM_LITTLE, true), 'FRA')).toBe(`Groupement de Chasse 3 ${LITTLE} Groupement de Chasse 1 ${STRAFE_STAYED}`);
  });
  it('from a raid flown: the report card reads the group lines, then the report\'s own result', () => {
    on();
    const c = saar(0);
    const r = launchRaid(c.g, 'ground', c.target, c.ids, 'FRA')!;
    const line = strafedLine(r, 'FRA');
    expect(line.length).toBeGreaterThan(0);
    expect(strafedThenResult(r, 'FRA')).toBe(`${line} ${r.result}`);
  });
  it('through the bridge: the 3D act\'s note opens with the group lines and closes with the report\'s own words', () => {
    on();
    const c = saar(0);
    TC.load(saveGame(c.g));
    const act = TC.act(`raid:ground:${c.target}:${c.ids.join('.')}`);
    expect(act.ok).toBe(true);
    const r = loadGame(TC.save().text)!.airReports.at(-1)!;
    expect(r.mission).toBe('ground');
    const line = strafedLine(r, 'FRA');
    expect(line.length).toBeGreaterThan(0);
    expect(act.note).toBe(`${line} ${r.result}`);
  });
});

// The UI director, 26 November 2026 05:17Z, round eight, 2: "Yes, under the lane's switch. A settled raid names the groups
// that did not go down, as a fought one does, so the same raid reads the same either way. N8 would read "... Groupement de
// Chasse 3 went down and strafed. Groupement de Chasse 1 did not go down to strafe." Off, as shipped."
describe('a settled raid names the groups that did not go down, as a fought one does (the UI director, 26 Nov 05:17Z, round eight, 2)', () => {
  it('N8: settled, Groupement de Chasse 3 strafes and Groupement de Chasse 1 (at Namur, beyond the reach) is named; kept in the save', () => {
    on();
    const c = saar(0, 'both');
    const r = launchRaid(c.g, 'ground', c.target, c.ids, 'FRA')!;
    expect(heard.filter((x) => x.route === 'settled').length).toBe(1);
    expect(r.strafed).toEqual(names([GC3]));
    expect(r.strafeStayed).toEqual(names([GC1]));
    expect(strafedLine(r, 'FRA')).toBe(`Groupement de Chasse 3 went down and strafed. Groupement de Chasse 1 ${STRAFE_STAYED}`);
    expect(loadGame(saveGame(c.g))!.airReports.at(-1)!.strafeStayed).toEqual(names([GC1]));
    // The defender reads none of it; the bombers' group is never named.
    expect(strafedLine(r, 'GER')).toBe('');
    expect(strafedLine(r, 'FRA').includes('Bombardement')).toBe(false);
  });
  it('the same raid reads the same settled and fought out, where the same groups go down', () => {
    let same = 0;
    for (const k of [0, 1]) {
      on();
      const s = saar(k, 'both');
      const settled = launchRaid(s.g, 'ground', s.target, s.ids, 'FRA')!;
      const f = saar(k, 'both');
      const sim = airBattle(airTicket(f.g, 'ground', f.target, f.ids, 'FRA').ticket!) as AirSim;
      fight(sim);
      const fought = launchRaid(f.g, 'ground', f.target, f.ids, 'FRA', foughtAir(sim.outcome()))!;
      if (JSON.stringify(settled.strafed) !== JSON.stringify(fought.strafed) || settled.strafeLittle || fought.strafeLittle || fought.strafeEnd) continue;
      expect(strafedLine(settled, 'FRA'), `${k}`).toBe(strafedLine(fought, 'FRA'));
      expect(settled.strafeStayed, `${k}`).toEqual(fought.strafeStayed);
      same++;
    }
    expect(same).toBeGreaterThan(0);
  });
  it('off: a settled raid writes no such field and says nothing, as shipped', () => {
    flyKinds([]);
    const c = saar(0, 'both');
    const r = launchRaid(c.g, 'ground', c.target, c.ids, 'FRA')!;
    expect('strafeStayed' in r).toBe(false);
    expect(strafedLine(r, 'FRA')).toBe('');
    expect(saveGame(c.g).includes('"strafeStayed"')).toBe(false);
  });
});

// The UI director, 26 November 2026 05:17Z, round eight, 4: "One form for both, the named one: "Groupement de Chasse 1,
// Groupement de Chasse 2 and Groupement de Chasse 3 did not go down to strafe." "No fighter group went down to strafe."
// only where there is no group to name."
describe('one form for both, the named one (the UI director, 26 Nov 05:17Z, round eight, 4)', () => {
  it('her example: settled, the defence too strong for any group to go down, all three named in the raid\'s order', () => {
    on();
    const c = saar(0, 'three');
    const d = c.g.airFleets.find((f) => f.id === 3)!;
    d.ftr = 5000; d.est.ftr = Math.max(d.est.ftr, 5000);
    const r = launchRaid(c.g, 'ground', c.target, c.ids, 'FRA')!;
    expect(r.strafed).toEqual([]);
    expect(strafedLine(r, 'FRA')).toBe(`Groupement de Chasse 1, Groupement de Chasse 2 and Groupement de Chasse 3 ${STRAFE_STAYED}`);
    expect(strafedLine(r, 'FRA').includes(NOBODY)).toBe(false);
  });
  it('none went down, one group to name: the named form, settled and fought alike', () => {
    on();
    const s = saar(0, 'far');
    const settled = launchRaid(s.g, 'ground', s.target, s.ids, 'FRA')!;
    const f = saar(0, 'far');
    const sim = airBattle(airTicket(f.g, 'ground', f.target, f.ids, 'FRA').ticket!) as AirSim;
    fight(sim);
    const fought = launchRaid(f.g, 'ground', f.target, f.ids, 'FRA', foughtAir(sim.outcome()))!;
    for (const r of [settled, fought]) {
      expect(r.strafed).toEqual([]);
      expect(strafedLine(r, 'FRA')).toBe(`Groupement de Chasse 1 ${STRAFE_STAYED}`);
    }
  });
  it('"No fighter group went down to strafe." only where there is no group to name: the bombers alone, settled and fought', () => {
    on();
    const s = saar(0, 'alone');
    const settled = launchRaid(s.g, 'ground', s.target, s.ids, 'FRA')!;
    const f = saar(0, 'alone');
    const sim = airBattle(airTicket(f.g, 'ground', f.target, f.ids, 'FRA').ticket!) as AirSim;
    fight(sim);
    const fought = launchRaid(f.g, 'ground', f.target, f.ids, 'FRA', foughtAir(sim.outcome()))!;
    for (const r of [settled, fought]) {
      expect('strafeStayed' in r).toBe(false);
      expect(strafedLine(r, 'FRA')).toBe(NOBODY);
    }
  });
});

// The UI director, 26 November 2026 05:17Z, round eight, 3: "Right. The raider's card leaves the result line out only while
// the lines above it already say the raid did no harm: every group that could have done harm has a line saying it did
// none, as here. If any other group or any bombs did harm, the result line stays. Every other reader keeps it (h)." As
// built; here both halves on one raid (the Saar at the edge, settled: 532 German fighters with Groupement de Chasse 1 at
// Namur, 646 with all three at Lorraine), now with a group named as not gone down.
describe('the result line left out only where the lines above already say no harm (the UI director, 26 Nov 05:17Z, round eight, 3)', () => {
  function edge(bombers: boolean, namur: boolean, n = 648) {
    const c = saar(0, 'three');
    const d = c.g.airFleets.find((f) => f.id === 3)!;
    d.ftr = n; d.est.ftr = Math.max(d.est.ftr, n);
    if (namur) c.g.airFleets.find((f) => f.id === GC1)!.base = c.g.regions.find((r) => r.name === 'Namur')!.id;
    return { ...c, ids: bombers ? c.ids : c.ids.filter((id) => id !== BOMBERS) };
  }
  it('left out: no bombers, every group that went down with too little fight left, one more that did not go down', () => {
    on();
    const c = edge(false, true, 532);
    const r = launchRaid(c.g, 'ground', c.target, c.ids, 'FRA')!;
    expect(r.strafeLittle).toEqual({ names: names([GC2, GC3]), alone: true });
    expect(r.strafeStayed).toEqual(names([GC1]));
    expect(r.result).toBe(HARM_LITTLE);
    expect(resultFor(r, 'FRA')).toBe('');
    expect(strafedThenResult(r, 'FRA')).toBe(`Groupement de Chasse 2 and Groupement de Chasse 3 ${LITTLE} Groupement de Chasse 1 ${STRAFE_STAYED}`);
    // Every other reader keeps it: the defender, and the raid list the 3D note reads.
    expect(resultFor(r, 'GER')).toBe(HARM_LITTLE);
    expect(strafedThenResult(r, 'GER')).toBe(HARM_LITTLE);
  });
  it('kept: the bombs beside them', () => {
    on();
    const c = edge(true, true, 532);
    const r = launchRaid(c.g, 'ground', c.target, c.ids, 'FRA')!;
    expect(r.strafeLittle?.alone).toBeUndefined();
    expect(r.strafeLittle?.names.length).toBeGreaterThan(0);
    expect(resultFor(r, 'FRA')).toBe(r.result);
    expect(strafedThenResult(r, 'FRA').endsWith(` ${r.result}`)).toBe(true);
  });
  it('kept: another group that did harm beside them', () => {
    on();
    const c = edge(false, false, 646);
    const r = launchRaid(c.g, 'ground', c.target, c.ids, 'FRA')!;
    expect(r.strafeLittle).toEqual({ names: names([GC1, GC2]) });
    expect(r.strafed).toContain(NAME[GC3]);
    expect(resultFor(r, 'FRA')).toBe(r.result);
    expect(strafedThenResult(r, 'FRA')).toBe(`Groupement de Chasse 3 went down and strafed. Groupement de Chasse 1 and Groupement de Chasse 2 ${LITTLE} ${r.result}`);
  });
});
