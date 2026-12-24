// The war question shows the landing (the campaign playtest of 24 December 2026, find 13): an army pointed at a neutral's
// shore it cannot walk to brings up "Declare war on Norway?", and what a landing there would be was in the rules and on
// no screen. landingPlan now gives it as `shore`, a heading and two sentences, and the 3D game sets it over the question.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { beforeAll, describe, expect, it } from 'vitest';
import { loadGame } from '../src/campaign/save';
import { sightOf } from '../src/campaign/intel';

type Any = Record<string, (...a: unknown[]) => any>;
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
// The switches the 3D game ships ON (Release2Ship.cpp).
const SHIP: string[] = [];
const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const start = (human: string): void => { TC().start({ human, view: 'grand', seed: 1, world: false }); TC().r2Ship(SHIP); };
const game = () => loadGame(TC().save().text)!;
const at = (name: string): number => game().byName[name].id;
const hand = (nat: string, where: string): number[] => TC().view().corps.filter((c: any) => c.nat === nat && c.reg === at(where) && !c.town && c.kind !== 'fort').map((c: any) => c.id);
beforeAll(async () => { await import('../unreal/TheaterCommand/Rules/campaign-bridge'); });

describe('a landing pointed at a neutral', () => {
  it('says how many could be carried to Oslo, and what is seen there, before war is declared', () => {
    start('GER');
    const oslo = at('Oslo'), ids = hand('GER', 'Konigsberg').slice(0, 1);
    const before = TC().save().text;
    expect(TC().landingPlan(ids, oslo).shore).toBe('A LANDING AT OSLO\nIf you declare war, your ships can carry the corps in your hand there this month. You cannot see what stands there.');
    const other = game().regions.find((r) => r.ctrl === 'GER' && !r.port && !r.seas.length && hand('GER', r.name).length > 0)!;
    expect(TC().landingPlan(hand('GER', other.name).slice(0, 1), oslo).shore).toBe('A LANDING AT OSLO\nEven at war with Norway, the army in your hand could not land there this month. A landing force has to embark at a port. You cannot see what stands there.');
    expect(TC().save().text).toBe(before);
    // Declared in earnest, the shore's own card takes over and the look is gone.
    TC().declare('NOR');
    expect(TC().landingPlan(ids, oslo).shore).toBeUndefined();
    expect(TC().landingPlan(ids, oslo).ok).toBe(true);
  }, 60_000);

  it('counts only what his map shows him, and is silent where he could walk or there is no coast', () => {
    start('GER');
    const g = game(), sight = sightOf(g), dark = new Set<number>();
    const from = g.regions.find((r) => r.ctrl === 'GER' && !r.port && r.nb.some((j) => g.regions[j].ctrl === 'BEL') && hand('GER', r.name).length > 0)!;
    const ids = hand('GER', from.name).slice(0, 1), seen = new Set(TC().view().corps.map((c: any) => c.id));
    for (const r of g.regions) {
      if (!['NOR', 'DEN', 'SWE', 'EST'].includes(r.ctrl)) continue;
      const said = TC().landingPlan(hand('GER', 'Konigsberg').slice(0, 1), r.id).shore as string;
      if (!r.seas.length) { expect(said).toBe(''); continue; }
      const shown = g.corps.filter((c) => !c.dead && c.reg === r.id && seen.has(c.id)).length;
      if (sight[r.id] === 0) { dark.add(r.id); expect(said).toMatch(/You cannot see what stands there\.$/); }
      else if (!shown) expect(said).toMatch(/You can see no army there\.$/);
      else expect(said).toMatch(/You can see (?:\d+ \w+ corps|a fort|\d+ forts|\d+ \w+ corps and (?:a fort|\d+ forts)) there\.$/);
    }
    expect(dark.size).toBeGreaterThan(0);
    // Belgium's coast from the Rhine: no port, but a road.
    for (const r of g.regions) if (r.ctrl === 'BEL') expect(TC().landingPlan(ids, r.id).shore).toBe('');
  }, 60_000);

  it('says how many of the hand the shipping left will take', () => {
    start('ITA');
    for (let i = 0; i < 4; i++) TC().endMonth();
    const ids = hand('ITA', 'Tobruk');
    const to = at('Salonika');
    expect(ids.length).toBe(2);
    expect(TC().landingPlan(ids, to).shore).toMatch(/^A LANDING AT SALONIKA\nIf you declare war, your ships can carry both corps in your hand there this month\. /);
    // Two corps sail elsewhere first: of Italy's three corps' worth of shipping one is left.
    let sent = 0;
    for (const c of TC().view().corps) {
      if (sent === 2 || c.nat !== 'ITA' || c.town || c.kind !== 'inf' || ids.includes(c.id) || !game().regions[c.reg].port) continue;
      const port = TC().seaReach([c.id]).ports[0];
      if (port !== undefined) sent += TC().ship([c.id], port).moved.length;
    }
    expect(sent).toBe(2);
    expect(TC().landingPlan(ids, to).shore).toMatch(/^A LANDING AT SALONIKA\nIf you declare war, your ships can carry 1 of the 2 corps in your hand there this month\. There is shipping for only 1 more corps this month\. /);
  }, 60_000);
});
