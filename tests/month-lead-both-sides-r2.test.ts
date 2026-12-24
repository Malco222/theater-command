// The month card's story on the ground is weighed by what both sides lost (the campaign playtest, 24 December 2026,
// find 4), through the rules' doorway the 3D game plays by.
//
// Only the player's own men counted, so the cheaper a win the smaller its story: in August 1941 the playtest's Germany
// beat 178,546 men at Lwow, and the pictured story of the month was "Wilno is lost". At sea and in the air the weight
// was both sides' losses already.
import { describe, expect, it } from 'vitest';
import { loadGame } from '../src/campaign/save';
import type { BattleReport } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Card { lead: { stamp: string; headline: string; region: number } | null; rows: { tag: string; region: number }[] }
interface Bridge {
  start(o: object): unknown;
  save(): { text: string };
  previewAttack(ids: number[], to: number, all?: boolean): { ids: number[] };
  attack(ids: number[], to: number): { report: BattleReport | null };
  endMonth(): { month: Card };
}
const TC = (globalThis as Record<string, unknown>).TC as Bridge;

const MLAWA = 41, POMORZE = 39, LODZ = 37;
/** September 1939: one corps alone fails at Mlawa, and every other corps in reach goes in at `where`. The month's card. */
function month(where: number): { win: BattleReport; loss: BattleReport; card: Card } {
  TC.start({ view: 'grand', human: 'GER', seed: 1, world: true });
  const war = loadGame(TC.save().text)!;
  expect([war.regions[MLAWA].ctrl, war.regions[where].ctrl]).toEqual(['POL', 'POL']);
  const loss = TC.attack([4], MLAWA).report!;
  const rest = war.corps.filter((c) => c.nat === 'GER' && !c.dead && c.id !== 4).map((c) => c.id);
  const win = TC.attack(TC.previewAttack(rest, where, true).ids, where).report!;
  expect([win.taken, loss.taken]).toEqual([true, false]);
  return { win, loss, card: TC.endMonth().month };
}

describe('a battle weighs what both sides lost', () => {
  it('a great win that cost little stands before a small attack that failed', () => {
    const { win, loss, card } = month(POMORZE);
    // The win cost him less than the failure did, and the enemy more than twice what the failure cost the two sides.
    expect(win.attLost).toBeLessThan(loss.attLost);
    expect(win.defLost + win.prisoners).toBeGreaterThan(2 * (loss.attLost + loss.defLost));
    expect(card.rows.filter((r) => r.region === POMORZE || r.region === MLAWA).map((r) => r.tag)).toEqual(['WON', 'LOST']);
  });

  it('and takes the picture where it is the greatest thing of the month', () => {
    const { win, card } = month(LODZ);
    expect(win.defLost + win.prisoners).toBeGreaterThan(6 * win.attLost);
    expect(card.lead).toMatchObject({ stamp: 'WON', region: LODZ });
    expect(card.rows.some((r) => r.region === MLAWA && r.tag === 'LOST')).toBe(true);
  });
});
