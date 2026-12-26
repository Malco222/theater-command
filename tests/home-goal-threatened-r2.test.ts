// A town of his campaign on his home ground, about to fall (the newcomer's night of 26 December 2026). A player's China lost
// Changsha, one of the three towns of its short campaign, in April 1941 without a word on its list: a third of a division stood
// in it, 2.7 Japanese ones beside it and five corps of its own next door. The list names such a town now, says that what
// stands there is less than a division, and MOVE THE ARMY has the help that can come.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it, vi } from 'vitest';
// (China is a country of the whole world's map: the bridge reads the switch as it loads.)
vi.hoisted(() => { (globalThis as { TC_FAR?: number }).TC_FAR = 1; });
import { addCorps, computeSupply } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { homeGoalThreats } from '../src/campaign/troubleabroad';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Section { heading: string; rows: { title: string; lines: string[] }[] }
const SHIP: string[] = [];
const cpp: string = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8');
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

/** China's first month, with so many divisions in Changsha and three Japanese corps of three beside it at Yochow. */
function china(inside: number): Game {
  TC().start({ human: 'CHN', from: 1, view: 'grand', seed: 7, world: true, quick: true });
  TC().r2Ship(SHIP);
  const g = loadGame((TC().save() as { text: string }).text)! as Game, town = g.byName.Changsha;
  for (const c of [...town.units]) { c.dead = true; }
  town.units = [];
  for (let left = inside, i = 1; left > 0; left -= 3, i++) addCorps(g, 'CHN', `Test corps ${i}`, 'inf', Math.min(3, left), 'Changsha', {});
  g.byName.Yochow.ctrl = 'JAP';
  for (const i of [1, 2, 3]) addCorps(g, 'JAP', `Test army ${i}`, 'inf', 3, 'Yochow', {});
  computeSupply(g);
  TC().load(saveGame(g)); TC().r2Ship(SHIP);
  return loadGame((TC().save() as { text: string }).text)! as Game;
}
const row = () => (TC().view() as { todo: { t: string; tip: string }[] }).todo.find((x) => x.t === 'CHANGSHA IS THREATENED');

describe('a town of his campaign on his home ground', () => {
  it('is on the list while the enemy beside it has a real chance of taking it, and MOVE THE ARMY has troops for it', () => {
    const g = china(0.3);
    expect(homeGoalThreats(g, 'CHN').map((x) => [x.town, x.how, x.by])).toEqual([['Changsha', 'beside', 'JAP']]);
    expect(row()?.tip).toMatch(/^Beside Changsha stand .+ at Yochow and .+\. They can attack it next month\. Changsha is a town your short campaign, .+, asks for\. You have one corps in it, less than one division in all\. (?:Nearest|Best) other help: /);
    // (The rear's corps by the staff's own press, or an army of the front by the help for a town.)
    const send = (TC().page('moves') as { sections: Section[] }).sections.filter((s) => /^(HELP FOR A TOWN|BRING THE RESERVES UP)/.test(s.heading)).flatMap((s) => s.rows);
    expect(send.some((r) => r.title.startsWith('Changsha'))).toBe(true);
  }, 60000);

  it('is not where its troops would hold it', () => {
    const g = china(24);
    expect(homeGoalThreats(g, 'CHN')).toHaveLength(1);
    expect(row()).toBeUndefined();
  }, 60000);
});
