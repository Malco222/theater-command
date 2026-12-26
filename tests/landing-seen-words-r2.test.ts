// (Release 2, tc.Map.TrueFightLanding.) A landing the player sends in is seen on the campaign map before its result is told, and
// how hard it was fought is read from the answer's own words (ShareLost and HoldLanding in CampaignPlayerController.cpp): "It
// cost you 4,200 men, 12% of those sent in, against 3,100 (9%) of theirs.", and no price where nobody stood and fought. The
// rules' own answer is asked here, so that a change of its wording is noticed.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { addCorps, createGame, setWar } from '../src/campaign/game';
import { sail, surfaceShips } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import type { Corps, Game } from '../src/campaign/types';

interface Answer { ok: boolean; taken: boolean; note: string; moved: { id: number }[] }
interface Card { ok: boolean; verdict: string }
const TC = (globalThis as unknown as { TC: { load(t: string): unknown; save(): { text: string }; landingPlan(ids: number[], to: number): Card; landOn(ids: number[], to: number): Answer } }).TC;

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

describe('the picture steps of a landing (Tools/map_feel/truefight-landing.steps.txt)', () => {
  const HERE = '../unreal/TheaterCommand/Tools/map_feel/';
  const steps = readFileSync(new URL(`${HERE}truefight-landing.steps.txt`, import.meta.url), 'utf8') as string;
  const lines = steps.split('\n').filter((l) => l && !l.startsWith('#'));
  /** Those who go, as the step takes them in hand, and what the card and the answer say. */
  const sent = (corps: string, to: string): { card: Card; answer: Answer; met: string[] } => {
    TC.load(readFileSync(new URL(`${HERE}feel3-uk-nov1940.save.json`, import.meta.url), 'utf8') as string);
    const g = loadGame(TC.save().text) as Game, first = g.corps.find((c: Corps) => c.name === corps && c.nat === 'UK' && !c.dead);
    const ids = g.corps.filter((c: Corps) => c.nat === 'UK' && !c.dead && c.reg === first?.reg).map((c: Corps) => c.id), beach = g.byName[to];
    return { card: TC.landingPlan(ids, beach.id), answer: TC.landOn(ids, beach.id), met: beach.units.filter((c: Corps) => !c.dead).map((c: Corps) => c.nat) };
  };
  it('are the two this asks the rules about', () => {
    expect(lines.filter((l) => /^(load|select-unit|order-province)\t/.test(l))).toEqual(['load\tfeel3-uk-nov1940.save.json', 'select-unit\tNorth Western Expeditionary Force', 'order-province\tSchleswig-Holstein', 'select-unit\tAlexandria garrison', 'order-province\tBenghazi']);
    expect(lines.filter((l) => l === 'press\tSEND THEM IN')).toHaveLength(2);
  });
  it('one is thrown back by the army that stands there', () => {
    const { card, answer, met } = sent('North Western Expeditionary Force', 'Schleswig-Holstein');
    expect([card.ok, card.verdict, met, answer.ok, answer.taken]).toEqual([true, 'This landing will fail', ['GER'], true, false]);
    expect(steps).toContain(`"${card.verdict}"`);
  }, 60000);
  it('and one finds an empty beach', () => {
    const { card, answer, met } = sent('Alexandria garrison', 'Benghazi');
    expect([card.ok, card.verdict, met, answer.ok, answer.taken]).toEqual([true, 'The coast is undefended', [], true, true]);
    expect(steps).toContain(`"${card.verdict}"`);
  }, 60000);
});
