// Release 2: the attack card names the player's capital where its army is sent off (seen on Brian's Mac, 24 December
// 2026). France, June 1940, the army in Paris picked for Aube: the card read "88%" and "every corps the roads will
// carry", and that its army would follow up out of the city stood on the ticket's twelfth line, folded away behind
// SHOW ALL 12 LINES. The row under the odds, which is never folded, now says it first and in red.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { beforeEach, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: any[]) => any>;
const TC = (globalThis as unknown as { TC: Any }).TC;
const saved = readFileSync(new URL('../unreal/TheaterCommand/Tools/map_feel/capitalcard-fra-jun1940.save.json', import.meta.url), 'utf8') as string;
const at = (name: string): number => TC.find(name).region;
/** Every corps of the player's that can be ordered in that corps's province, as a click on its army takes them up. */
function inHand(name: string): number[] {
  const v = TC.view(), one = v.corps.find((c: any) => c.nat === v.human && c.name === name);
  return v.corps.filter((c: any) => c.nat === v.human && c.reg === one.reg && c.canOrder).map((c: any) => c.id);
}

describe('the army of the capital on the attack card', () => {
  beforeEach(() => { TC.load(saved); });

  it('Paris thinned below the enemy beside it: said first, by name as his capital, in red, with the guard on offer', () => {
    const row = TC.previewAttack(inHand('4th Army'), at('Aube'), true).empties;
    expect(row.red).toBe(true);
    expect(row.text.startsWith('If this attack wins, it leaves Paris, your capital, to 2 corps: 3 enemy corps stand beside it, in Champagne, and outweigh them.')).toBe(true);
    expect(row.label).toBe('LEAVE GUARDS BEHIND');
    expect(row.guard).toContain(' would stay at Paris, enough not to be outweighed by the enemy beside it.');
  });

  it('part of its army stays and holds: the row still says who leaves the city, and only then the other places', () => {
    const row = TC.previewAttack(inHand('4th Army'), at('Champagne'), true).empties;
    expect(row.red).toBe(true);
    expect(row.text.startsWith('If this attack wins, the troops you send from Paris, your capital, follow up into Champagne, while an enemy army stands in Aube, beside the city. It also leaves the Somme to Bordeaux garrison alone: ')).toBe(true);
    // Said once: the capital is not named a second time among the places left.
    expect(row.text.split('your capital').length).toBe(2);
    // What it would cost is still told of the place whose loss cuts an army off, not of the first one named.
    expect(row.text.endsWith('If the Somme then falls, your corps at Calais has no road back.')).toBe(true);
  });

  it('says nothing of the capital where its army stays at home', () => {
    for (const to of ['Aube', 'Champagne']) expect(TC.previewAttack(inHand('9th Army'), at(to), true).empties.text).not.toContain('your capital');
  });

  it('is not asked for by the pointer, and changes nothing', () => {
    const before = TC.save().text;
    expect(TC.previewAttack(inHand('4th Army'), at('Aube'), false, true).empties).toBe(null);
    TC.previewAttack(inHand('4th Army'), at('Aube'), true);
    expect(TC.save().text).toBe(before);
  });
});
