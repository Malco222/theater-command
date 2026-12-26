// The shore his next aim names is one his own army can sail for (release 2; the playtest of whole campaigns, 26 December
// 2026: Germany's next aim was Qena, then Hurghada, for twelve months in two wars of six. Only Italy's Massawa looks at
// those beaches, with Suez in British hands and every German corps in Europe, while Alexandria lay across the water).
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as Record<string, unknown>).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { shoresFor } from '../src/campaign/aims';
import { addCorps, allied, createGame, setWar } from '../src/campaign/game';
import { crossingsOf } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

/** Germany's player in September 1939, with every enemy he can march to out of the way and ships for four corps. */
function germany(): Game {
  const g = startOpen(createGame(7, 'GER'));
  let guard = 0;
  while (!humanUp(g) && guard++ < 400) stepAI(g);
  beginHuman(g);
  for (const r of g.regions) if (['POL', 'FRA'].includes(r.ctrl) && !r.overseas) r.ctrl = 'GER';
  setWar(g, 'ITA', 'UK');
  g.nations.GER.sealift = 4;
  return g;
}
/** The harbour each shore on the list would be sailed for from. */
const quays = (g: Game): Map<string, string> => new Map(crossingsOf(g, 'GER', { every: true }).map((x) => [x.to.name, x.from.name]));
/** Italy's harbours in the Horn of Africa, joined by no friendly ground to Europe. */
const FAR = ['Massawa', 'Mogadishu', 'Bender Cassim', 'Obbia'];

describe('a landing for his next aim', () => {
  it('starts from ground his own army stands on, before a harbour of an ally on the far side of the world', () => {
    const g = germany(), from = quays(g), named = shoresFor(g, 'GER').map((r) => r.name);
    expect([...from.values()].some((n) => FAR.includes(n))).toBe(true); // (those crossings are there: Italy is at his side)
    expect(allied(g, 'GER', 'ITA')).toBe(true);
    const walk = [g.nations.GER.capital], seen = new Set(walk);
    for (let i = 0; i < walk.length; i++) for (const j of g.regions[walk[i]].nb) if (!seen.has(j) && allied(g, 'GER', g.regions[j].ctrl)) { seen.add(j); walk.push(j); }
    expect(seen.has(g.byName[from.get(named[0])!].id)).toBe(true);
    // (The British hold the seas between, so no German corps can be carried to Mogadishu, and no beach is named that only it looks at.)
    expect(named.filter((n) => FAR.includes(from.get(n)!))).toEqual([]);
  }, 120000);

  it('names the shores across from such a harbour once a corps of his own stands there', () => {
    const g = germany(), from = quays(g);
    addCorps(g, 'GER', 'Corps in Africa', 'inf', 3, g.byName.Mogadishu.id, {});
    const back = loadGame(saveGame(g))!, named = shoresFor(back, 'GER').map((r) => r.name);
    expect(named.some((n) => from.get(n) === 'Mogadishu')).toBe(true);
  }, 120000);
});
