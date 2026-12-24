// The word a won battle is told by (the campaign playtest, 24 December 2026, find 4), through the rules' doorway the 3D
// game plays by. 51 of the playtest's 73 wins read "Heroic victory", 40 of them where the attack card had said nine in
// ten or better: the rules' level goes by how far a battle was won, whoever was the stronger. The level stays, for the
// rules that read it; the player reads "Heroic victory" only where the attackers beat at least half as many men again as
// they brought.
import { describe, expect, it } from 'vitest';
import { createGame, relocate } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { OUTNUMBERED, shownLevel } from '../src/campaign/shownlevel';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { BattleReport, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Bridge {
  load(text: string): unknown;
  save(): { text: string };
  previewAttack(ids: number[], to: number, all?: boolean): { ids: number[] };
  attack(ids: number[], to: number): { report: BattleReport; note: string };
}
const TC = (globalThis as Record<string, unknown>).TC as Bridge;
const POMORZE = 39;
const brought = (units: { men: number }[]): number => units.reduce((n, u) => n + u.men, 0);

function playing(): Game {
  const g = startOpen(createGame(1, 'GER'));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  return g;
}
/** Germany's corps on the ground beside Pomorze go in with `ids`, or with all of them; the result as the player reads it, and as the rules keep it. */
function attack(g: Game, ids?: number[]): { report: BattleReport; note: string; kept: BattleReport } {
  TC.load(saveGame(g));
  const all = g.corps.filter((c) => c.nat === 'GER' && !c.dead).map((c) => c.id);
  const r = TC.attack(ids ?? TC.previewAttack(all, POMORZE, true).ids, POMORZE);
  const kept = loadGame(TC.save().text)!.reports.find((x) => x.id === r.report.id)!;
  return { ...r, kept };
}

describe('"Heroic victory" is kept for a win against the odds', () => {
  it('a great win by the stronger side is told as decisive, and the rules keep their own level', () => {
    const { report, note, kept } = attack(playing());
    expect(kept.level).toBe('Heroic victory');
    expect(brought(report.attackers)).toBeGreaterThan(brought(report.defenders));
    expect(report.level).toBe('Decisive victory');
    expect(note.startsWith('Decisive victory at Pomorze: ')).toBe(true);
  });

  it('a great win over more men than he brought is heroic', () => {
    const g = playing();
    // More Poles than the one German corps, with the fight gone out of them.
    const from = g.regions.find((r) => r.nb.includes(POMORZE) && r.units.some((c) => c.nat === 'GER' && c.kind === 'arm'))!;
    const tanks = from.units.find((c) => c.nat === 'GER' && c.kind === 'arm')!;
    const more = g.corps.filter((c) => c.nat === 'POL' && !c.dead && c.town === undefined && c.reg !== POMORZE).slice(0, 2);
    for (const c of more) relocate(g, c, g.regions[POMORZE]);
    for (const c of g.regions[POMORZE].units) { c.org = 0.02; c.dug = false; }
    const { report, note, kept } = attack(g, [tanks.id]);
    expect(kept.level).toBe('Heroic victory');
    expect(brought(report.defenders)).toBeGreaterThanOrEqual(OUTNUMBERED * brought(report.attackers));
    expect(report.level).toBe('Heroic victory');
    expect(note.startsWith('Heroic victory at Pomorze: ')).toBe(true);
  });

  it('two armies of a size are no long odds: the line is half as many men again', () => {
    const men = (n: number): { men: number }[] => [{ men: n }];
    // (The playtest's Somme: 25,290 Germans against 26,062 French at 10 to 1 by the rules' weighing.)
    expect(shownLevel({ level: 'Heroic victory', attackers: men(25290), defenders: men(26062) })).toBe('Decisive victory');
    expect(shownLevel({ level: 'Heroic victory', attackers: men(20000), defenders: men(29999) })).toBe('Decisive victory');
    expect(shownLevel({ level: 'Heroic victory', attackers: men(20000), defenders: men(30000) })).toBe('Heroic victory');
    // (Its Pomorze, as the computer's Germany fought it: one armoured corps through three times its number.)
    expect(shownLevel({ level: 'Heroic victory', attackers: men(29580), defenders: men(87394) })).toBe('Heroic victory');
    // (Several corps a side are counted together.)
    expect(shownLevel({ level: 'Heroic victory', attackers: [{ men: 10000 }, { men: 10000 }], defenders: [{ men: 15000 }, { men: 15000 }] })).toBe('Heroic victory');
  });

  it('touches no other level', () => {
    const men = (n: number): { men: number }[] => [{ men: n }];
    for (const level of ['Decisive victory', 'Close victory', 'Pyrrhic victory', 'Close defeat', 'Decisive defeat', 'Crushing defeat'] as const) {
      expect(shownLevel({ level, attackers: men(9), defenders: men(1) })).toBe(level);
      expect(shownLevel({ level, attackers: men(1), defenders: men(9) })).toBe(level);
    }
  });
});
