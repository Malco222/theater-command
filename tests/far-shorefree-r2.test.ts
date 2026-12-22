// Pacific landings by a country's own ships (release 2, src/campaign/pacific.ts shoreFreeOn; built on 16
// December 2026, on since Brian chose it on 22 December). The play of America that day: seated as America in March 1942, with Japan at
// war with him and two divisions on the quays of Hawaii, a player is told "There are no landing ships in these waters
// for American troops yet. The first are due in June 1942", whatever he has built. That is the Allies' landing ships
// by the record (rider b614 to ruling 234), a count by the date. With the switch on, at a stop of the history dial
// that keeps no book, the count is not read, for player and computer alike, and a landing on the Pacific's ground is
// bound as a landing anywhere else is. Here: the switch (act 'shorefreerule:on|off', the picture's field `shoreFree`,
// the ship list's road); where it reads and where it does not; that the refusal by the date is gone and every other
// refusal of a landing stands; that it keeps nothing in the campaign but its own flag; and the C++ rows that name it
// with the ship list's row shipping ON.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import pacificData from '../data/campaign/pacific.json';
import { createGame, declareWar } from '../src/campaign/game';
import { liftDates, techLift } from '../src/campaign/lift';
import { assaultStrength, whyNotLand } from '../src/campaign/navy';
import { setShoreFree, shoreFreeOn, shoreFreeSet, shoreLift, shoreLiftOpen } from '../src/campaign/pacific';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { techOf } from '../src/campaign/tech';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Game } from '../src/campaign/types';

const TC = (globalThis as unknown as { TC: {
  load(text: string): unknown; save(): { text: string }; view(): { shoreFree: boolean };
  act(a: string): { ok: boolean; note: string }; r2Ship(ids: string[]): unknown;
} }).TC;

/** A grand campaign on the whole world at the free stop, seated as America, in its first month. */
function seated(): Game {
  const g = startOpen(createGame(17, 'USA'));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  return g;
}
let america: string;
beforeAll(() => { america = saveGame(seated()); }, 300000);

/** America at war with Japan in the campaign's first month: long before the record's first landing ships (June 1942). */
function atWar(): { g: Game; force: Corps[]; wake: Game['regions'][number] } {
  const g = loadGame(america)!;
  declareWar(g, 'USA', 'JAP');
  const pearl = g.byName['Pearl Harbor'];
  const force = g.corps.filter((c) => c.nat === 'USA' && !c.dead && c.reg === pearl.id && c.kind !== 'fort').slice(0, 1);
  // (Wake is America's own on the first day: in Japan's hands, as its first month of war left it, it is an enemy shore.)
  const wake = g.byName['Wake'];
  wake.ctrl = 'JAP';
  return { g, force, wake };
}
const DATED = /^There are no landing ships in these waters for American troops yet\. The first are due in June 1942\.$/;

describe('the switch', () => {
  it('is off in a new war, and the record\'s count binds: no American landing in the Pacific before June 1942', () => {
    const { g, force, wake } = atWar();
    expect(force).toHaveLength(1);
    expect(shoreFreeSet(g)).toBe(false);
    expect(shoreFreeOn(g)).toBe(false);
    expect(shoreLift(g, 'USA', wake)).toMatchObject({ of: 0, left: 0, first: true, due: 34 });
    expect(shoreLiftOpen(g, 'USA', wake)).toBe(false);
    expect(whyNotLand(g, force, wake)).toMatch(DATED);
  });

  it('switched on at a stop that keeps no book, the count is not read and the date is gone from the refusal', () => {
    const { g, force, wake } = atWar();
    expect(setShoreFree(g, true)).toBe(true);
    expect(shoreFreeOn(g)).toBe(true);
    expect(shoreLift(g, 'USA', wake)).toBeNull();
    expect(shoreLiftOpen(g, 'USA', wake)).toBe(true);
    // Whatever else stands in the way of that landing is said as it always was: never the landing ships by the date.
    const why = whyNotLand(g, force, wake);
    if (why !== null) expect(why).not.toMatch(/landing ships/);
    for (const stop of [3, 4, 5]) { const h = loadGame(saveGame(g))!; h.flags.hist = stop; expect(shoreFreeOn(h), `stop ${stop}`).toBe(true); expect(shoreLift(h, 'USA', h.byName['Wake'])).toBeNull(); }
  });

  it('at the stops that keep the book the record\'s count binds, switch or no switch', () => {
    for (const stop of [1, 2]) {
      const { g, force, wake } = atWar();
      setShoreFree(g, true);
      g.flags.hist = stop;
      expect(shoreFreeSet(g), `stop ${stop}`).toBe(true);
      expect(shoreFreeOn(g), `stop ${stop}`).toBe(false);
      expect(shoreLift(g, 'USA', wake), `stop ${stop}`).toMatchObject({ of: 0, first: true });
      expect(whyNotLand(g, force, wake), `stop ${stop}`).toMatch(DATED);
    }
  });

  it('reads only on the chart that reaches the far side, before the grand campaign\'s last act', () => {
    const { g } = atWar();
    setShoreFree(g, true);
    const last = loadGame(saveGame(g))!; last.flags.dom = 1; expect(shoreFreeOn(last)).toBe(false);
    const old = loadGame(saveGame(g))!; delete old.flags.world; expect(shoreFreeOn(old)).toBe(false);
  });

  it("America's shipping goes by the war and not by January 1942: one more force a month from the month it is at war, once", () => {
    const g = loadGame(america)!, lift = g.nations.USA.sealift;
    setShoreFree(g, true);
    // At peace the date brings nothing by itself.
    g.turn = 29; liftDates(g, 'USA');
    expect(g.nations.USA.sealift).toBe(lift);
    // At war it comes, however early, and only once.
    const early = loadGame(america)!;
    setShoreFree(early, true);
    declareWar(early, 'USA', 'JAP');
    early.turn = 6; liftDates(early, 'USA'); liftDates(early, 'USA');
    early.turn = 29; liftDates(early, 'USA');
    expect(early.nations.USA.sealift).toBe(lift + 1);
    // With the switch off, or by the book, the record's month brings it as before.
    const dated = loadGame(america)!;
    declareWar(dated, 'USA', 'JAP');
    dated.turn = 28; liftDates(dated, 'USA');
    expect(dated.nations.USA.sealift).toBe(lift);
    dated.turn = 29; liftDates(dated, 'USA');
    expect(dated.nations.USA.sealift).toBe(lift + 1);
  });

  it('landing craft carry their troops the month they are studied, and what was held back comes when the switch goes on', () => {
    const g = loadGame(america)!, lift = g.nations.USA.sealift;
    g.turn = 12;
    techLift(g, 'USA', 'landingcraft', 1);
    expect(g.nations.USA.sealift).toBe(lift); // (held to January 1942: the switch is off)
    setShoreFree(g, true);
    liftDates(g, 'USA');
    expect(g.nations.USA.sealift).toBe(lift + 1);
    const h = loadGame(america)!;
    setShoreFree(h, true);
    h.turn = 12;
    techLift(h, 'USA', 'landingcraft', 1);
    expect(h.nations.USA.sealift).toBe(lift + 1);
  });

  it('a beach is stormed with the craft a country has studied, not with the month: anybody, on the Pacific\'s shores alone', () => {
    const g = loadGame(america)!, wake = g.byName['Wake'], brest = g.byName['Brest'];
    const at = (nat: string, to = wake): number => assaultStrength(g, nat, to);
    setShoreFree(g, true);
    g.turn = 50;
    expect([at('USA'), at('UK'), at('AUS'), at('JAP')]).toEqual([0.6, 0.6, 0.6, 0.8]);
    expect(at('USA', brest)).toBe(0.8); // (Europe's shores by the record's month, June 1943, as before)
    g.turn = 20;
    for (const nat of ['USA', 'AUS']) techOf(g, nat)!.done.push('landingcraft');
    expect([at('USA'), at('UK'), at('AUS'), at('JAP')]).toEqual([0.8, 0.6, 0.8, 0.8]);
    expect(at('USA', brest)).toBe(0.6);
    setShoreFree(g, false);
    expect([at('USA'), at('AUS'), at('JAP')]).toEqual([0.6, 0.6, 0.8]);
    g.turn = 50;
    expect([at('USA'), at('UK'), at('AUS')]).toEqual([0.8, 0.8, 0.6]);
  });

  it('keeps nothing in the campaign but its own flag: switched off again the save is the save it was', () => {
    const { g, force, wake } = atWar();
    const before = saveGame(g);
    setShoreFree(g, true);
    whyNotLand(g, force, wake);
    shoreLiftOpen(g, 'USA', wake);
    expect(Object.keys(g.flags).filter((k) => /^shore(free|lift)/.test(k))).toEqual(['shorefree']);
    expect(setShoreFree(g, false)).toBe(false);
    expect(saveGame(g)).toBe(before);
  });
});

describe('the bridge', () => {
  it('act shorefreerule:on and :off switch it in any month, and say what it does in plain words', () => {
    TC.load(america);
    const before = TC.save().text;
    expect(TC.view().shoreFree).toBe(false);
    const on = TC.act('shorefreerule:on');
    expect(on).toMatchObject({ ok: true, note: 'Pacific landings by your own ships is on: a landing on an enemy shore in the Pacific is limited by the shipping your country has, the troopships you have bought and landing craft included, as it is everywhere else in the world. History\'s count of the Allies\' landing ships there is not read. At the history dial\'s stops By the book and Close to history that count still binds.' });
    expect(TC.view().shoreFree).toBe(true);
    expect(shoreFreeSet(loadGame(TC.save().text)!)).toBe(true);
    const off = TC.act('shorefreerule:off');
    expect(off).toMatchObject({ ok: true, note: 'Pacific landings by your own ships is off: the Allies put no more troops ashore on an enemy coast in the Pacific than history\'s landing ships carried: none before June 1942, and a few divisions each half-year to the end of 1943.' });
    expect(TC.view().shoreFree).toBe(false);
    expect(TC.save().text).toBe(before);
    for (const note of [on.note, off.note]) expect(note).not.toMatch(/shorefree|shoreLift|\bflag|\b(USA|JAP)\b|undefined|NaN/);
  });

  it('the ship list\'s road switches it on for a new war when its row is turned on', () => {
    TC.load(america);
    TC.r2Ship(['shorefreerule']);
    expect(TC.view().shoreFree).toBe(true);
    TC.load(america);
    TC.r2Ship(['rousedrule']);
    expect(TC.view().shoreFree).toBe(false);
  });
});

describe('the words and the C++ rows', () => {
  it('both sentences are in the data file, and its own description names the switch', () => {
    const P = pacificData as unknown as { _about: string; says: Record<string, string>; lift: { until: number; by: Record<string, [number, number][]> } };
    expect(P.says.shoreFreeOn).toMatch(/^Pacific landings by your own ships is on: /);
    expect(P.says.shoreFreeOff).toMatch(/^Pacific landings by your own ships is off: /);
    expect(P._about).toContain('\'shorefreerule:on\'');
    // (The sentences name the record's own first month and last: June 1942 is turn 34, the end of 1943 turn 52.)
    expect(P.lift.by.USA[0][0]).toBe(34);
    expect(P.lift.until).toBe(52);
  });

  it('the Options row, the picture\'s field and the ship list name the same switch, and it ships ON', () => {
    const src = (p: string): string => (readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string);
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp'), cv = src('Campaign/CampaignView.h');
    expect(ship).toMatch(/\{ TEXT\("shorefree"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("shorefreerule"\), true, TEXT\("Pacific landings by your own ships [^\n]*Brian's choice 22 Dec 2026[^\n]*"\), false \},/);
    expect(pc).toContain('Add(TEXT("shorefreerule"), TEXT("Pacific landings by your own ships")');
    expect(pc).toContain('Now.bShoreFree ? TEXT("ON") : TEXT("OFF"), Now.bShoreFree);');
    expect(pc).toContain('Id == TEXT("shorefreerule") ? Now.bShoreFree');
    expect(pc).toContain('|| Id == TEXT("shorefreerule")');
    expect(cs).toContain('TryGetBoolField(TEXT("shoreFree"), Out.bShoreFree)');
    expect(cv).toContain('bool bShoreFree = false;');
  });
});
