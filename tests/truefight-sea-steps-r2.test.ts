// The picture steps of the battles at sea seen on the campaign map (Tools/map_feel/truefight-sea.steps.txt, release 2, row
// "truefight"): the file tells the Mac's reader who fights, how the card reads and who goes down. All of it is asked of the
// rules here, on the two saved wars that lie beside the file, so a change of the rules is seen here before a Mac run is read
// against a stale file. Nothing of how it looks can be pinned here.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
const steps = read('../unreal/TheaterCommand/Tools/map_feel/truefight-sea.steps.txt').split('\n').filter((l) => l && !l.startsWith('#'));
const SHIP: string[] = [];
for (const m of read('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

/** Sends one fleet at another by the names the steps use, and tells how the card read and what came of it. */
function sent(save: string, own: string, target: string): { headline: string; can: boolean; result: any } {
  TC().load(read(`../unreal/TheaterCommand/Tools/map_feel/${save}`));
  TC().r2Ship(SHIP);
  // (the step player asks the rules for the name the same way, CampaignSession.cpp StepFind)
  const words = `fleetattack:${TC().find(own).fleet}:${TC().find(target).fleet}`;
  const card = TC().page(words);
  return { headline: card.headline, can: card.top.find((b: { label: string }) => b.label === 'SEND THEM IN').ok, result: TC().act(words) };
}
const down = (r: any): string[] => r.sunk.map((x: { nat: string; cls: string; n: number }) => `${x.nat} ${x.n} ${x.cls}`);

describe('the picture steps of battles at sea say what the rules give', () => {
  it('sends the fleets it names', () => {
    expect(steps.filter((l) => /^(load|select-unit|order-unit)\t/.test(l))).toEqual([
      'load\tfeel2-ger-may1941.save.json', 'select-unit\tBattle Fleet', 'order-unit\tHome Fleet',
      'load\tcapitalcard-fra-jun1940.save.json', 'select-unit\tAtlantic Fleet', 'order-unit\tBattle Fleet',
    ]);
    expect(steps.filter((l) => l === 'press\tSEND THEM IN')).toHaveLength(2);
  });
  it('Germany: beaten in the North Sea', () => {
    const { headline, can, result } = sent('feel2-ger-may1941.save.json', 'Battle Fleet', 'Home Fleet');
    expect([headline, can, result.outcome, result.note, down(result)]).toEqual(['Very likely to lose: 0.5 to 1, about 0% to win', true, 'fought',
      'The Home Fleet defeats the Battle Fleet in the North Sea: 1 cruiser and 3 destroyers sunk for the loss of 1 battleship, 1 cruiser and 3 destroyers.',
      ['GER 1 ca', 'GER 3 dd', 'UK 1 bb', 'UK 1 ca', 'UK 3 dd']]);
  }, 60000);
  it('France: wins in the Norwegian Sea', () => {
    const { headline, can, result } = sent('capitalcard-fra-jun1940.save.json', 'Atlantic Fleet', 'Battle Fleet');
    expect([headline, can, result.outcome, result.note, down(result)]).toEqual(['Very likely to win: 1.9 to 1, about 100% to win', true, 'fought',
      'The Atlantic Fleet and the Dover Fleet defeat the Battle Fleet in the Norwegian Sea: 1 cruiser and 4 destroyers sunk for the loss of 3 destroyers.',
      ['FRA 1 dd', 'UK 2 dd', 'GER 1 ca', 'GER 4 dd']]);
  }, 60000);
});
