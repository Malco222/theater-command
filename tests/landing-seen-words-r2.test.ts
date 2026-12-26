// (Release 2, tc.Map.TrueFightLanding.) A landing the player sends in is seen on the campaign map before its result is told, and
// how hard it was fought is read from the answer's own words (ShareLost and HoldLanding in CampaignPlayerController.cpp): "It
// cost you 4,200 men, 12% of those sent in, against 3,100 (9%) of theirs.", and no price where nobody stood and fought. The
// rules' own answer is asked here, so that a change of its wording is noticed.
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { addCorps, createGame, setWar } from '../src/campaign/game';
import { sail, surfaceShips } from '../src/campaign/navy';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';

interface Answer { ok: boolean; taken: boolean; note: string; moved: { id: number }[] }
const TC = (globalThis as unknown as { TC: { load(t: string): unknown; landOn(ids: number[], to: number): Answer } }).TC;

/** Italy goes at Cyprus from Rhodes, with so many corps against so many of Britain's. */
function landing(seed: number, ours: number, theirs: number): Answer {
  const g = startOpen(createGame(seed, null));
  g.human = 'ITA';
  setWar(g, 'ITA', 'UK');
  const from = g.byName.Rhodes, to = g.byName.Cyprus, sea = to.seas[0];
  for (const f of g.fleets) if (f.nat !== 'ITA') sail(g, f, f.home, 'port');
  const own = g.fleets.filter((f) => f.nat === 'ITA').sort((a, b) => surfaceShips(b) - surfaceShips(a));
  for (const f of own.slice(0, 2)) sail(g, f, sea, 'patrol');
  for (const c of g.corps) if (c.reg === to.id) c.dead = true;
  g.corps = g.corps.filter((c) => !c.dead);
  const ids = Array.from({ length: ours }, (_, k) => addCorps(g, 'ITA', `${k + 1}st Test Corps`, 'inf', 3, from.id, {}).id);
  for (let k = 0; k < theirs; k++) addCorps(g, 'UK', `${k + 1}st Guard Corps`, 'inf', 3, to.id, {});
  TC.load(saveGame(g));
  return TC.landOn(ids, to.id);
}

describe('what a landing cost, as the map reads it from the answer', () => {
  const PRICE = /It cost you [\d,]+ men, (\d+)% of those sent in, against [\d,]+\u00A0\((\d+)%\) of theirs\./;
  const all: Answer[] = [];
  for (let seed = 1; seed <= 6; seed++) for (const [ours, theirs] of [[8, 1], [1, 3], [2, 0]]) all.push(landing(seed, ours, theirs));
  const fought = all.filter((a) => a.ok && a.note.includes('It cost you '));

  it('lands at all, wins some and loses some', () => {
    expect(all.filter((a) => a.ok).length).toBeGreaterThan(8);
    expect(all.some((a) => a.ok && a.taken)).toBe(true);
    expect(all.some((a) => a.ok && !a.taken)).toBe(true);
  });
  it('names the price in the words the map looks for', () => {
    expect(fought.length).toBeGreaterThan(4);
    for (const a of fought) expect(a.note).toMatch(PRICE);
  });
  it('is only thrown back where it was fought', () => {
    for (const a of all) if (a.ok && !a.taken) expect(a.note).toContain('It cost you ');
  });
  it('looks for those very words', () => {
    const code = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignPlayerController.cpp', import.meta.url), 'utf8');
    for (const words of ['Find(TEXT("It cost you ")', 'ShareLost(Result.Note, TEXT(" men, ")', 'ShareLost(Result.Note, TEXT(" against ")']) expect(code).toContain(words);
  });
});
