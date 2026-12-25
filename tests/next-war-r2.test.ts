// Armies sail on to the next war (release 2; the Pacific thread, 25 December 2026). src/campaign/nextwar.ts, read by
// ai.ts toTheNextWar in the staff's month of sailings, behind the switch g.flags.nextwar, on as shipped (off in these tests until one switches it on).
//
// The gate. Off, the army of a war that is won stands where it ended while its country fights on across the other
// ocean. On, once a computer-run country that works two oceans has no enemy left across one of them, the corps idle
// over there put to sea for the harbours its other ocean's run fills, a few a month, and land two months later; the
// last corps on ground the country holds itself stays. The scene is a month of a whole war between the computers,
// kept as it stood, with the war on one side of the world called won. What it does to whole wars is measured outside
// the suite (the ship list row tells the figures).
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { gunzipSync } from 'node:zlib';
import { addCorps, atWar, createGame } from '../src/campaign/game';
import { NEXTWAR, idleOver, nextWarHelp, nextWarOn, nextWarWarns, setNextWar, wonOcean } from '../src/campaign/nextwar';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { runTurnAI } from '../src/campaign/turn';
import type { Corps, Game } from '../src/campaign/types';
import { beyondEurope } from '../src/campaign/world';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

// eslint-disable-next-line @typescript-eslint/no-explicit-any
type Any = any;
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;

/** February 1943 of a whole war between the computers (seed 2), as the month opened: America at war with Germany and Japan. */
const text = gunzipSync(readFileSync('tests/pacific-war-base-full.json.gz')).toString();
const at = (g: Game, name: string) => g.regions[g.byName[name].id];
const month = (on: boolean): Game => {
  const g = loadGame(text)!;
  expect(setNextWar(g, on)).toBe(true);
  return g;
};
/** Calls the war in Europe won: every enemy America has whose capital stands on the old chart is beaten, and its ground is Britain's to look after. */
const europeWon = (g: Game): Game => {
  const beaten = new Set(g.nations.USA.atWar.filter((e) => g.nations[e].capital >= 0 && !beyondEurope(g.nations[e].capital)));
  expect(beaten.has('GER')).toBe(true);
  for (const c of g.corps) if (beaten.has(c.nat)) c.dead = true;
  g.corps = g.corps.filter((c) => !c.dead);
  for (const r of g.regions) { r.units = r.units.filter((u) => !u.dead); if (r.garr) r.garr = r.garr.filter((u) => !u.dead); if (beaten.has(r.ctrl)) r.ctrl = 'UK'; }
  for (const e of beaten) g.nations[e].alive = false;
  for (const n of Object.values(g.nations)) n.atWar = n.atWar.filter((e) => !beaten.has(e));
  return g;
};
/** Whole American corps set down in a place across the Atlantic. */
const land = (g: Game, name: string, n: number): Corps[] => Array.from({ length: n }, (_, i) => {
  const c = addCorps(g, 'USA', `${name} Corps ${i + 1}`, 'inf', 3, at(g, name).id, {});
  c.str = 1; c.supplied = true; c.ap = c.apMax;
  return c;
});
const asea = (g: Game) => (g.atSea ?? []).filter((v) => v.nat === 'USA');

describe('the switch', () => {
  it('the act turns it on and off in any month, says what it does, and leaves no marks', () => {
    TC().start({ human: 'SOV', view: 'grand', seed: 3, world: true });
    expect(TC().view().nextwar).toBe(false);
    const before = TC().save().text;
    const on = TC().act('nextwarrule:on');
    expect([on.ok, on.note, TC().view().nextwar]).toEqual([true, 'Armies sail on to the next war: once a computer-run country such as America has beaten every enemy across one ocean, its armies there sail for the war across the other.', true]);
    const off = TC().act('nextwarrule:off');
    expect([off.ok, off.note, TC().view().nextwar]).toEqual([true, 'Armies sail on to the next war is switched off: a computer-run country\'s armies stay where their war ended, as before.', false]);
    expect(TC().save().text).toBe(before);
    TC().r2Ship(['nextwarrule']);
    expect(TC().view().nextwar).toBe(true);
  });

  it('a save keeps it, switching it off clears its mark, and it is refused off the grand campaign', () => {
    const g = month(true);
    expect(nextWarOn(loadGame(saveGame(g))!)).toBe(true);
    g.flags['nw:USA'] = 41;
    setNextWar(g, false);
    expect(Object.keys(g.flags).filter((k) => k === 'nextwar' || k.startsWith('nw:'))).toEqual([]);
    const plain = createGame(3, null);
    expect([setNextWar(plain, true), nextWarOn(plain), nextWarHelp(plain)]).toEqual([false, false, 'Armies sail on to the next war is a rule of the grand campaign on the whole world.']);
    expect(setNextWar(startOpen(createGame(3, null)), true)).toBe(true);
  });

  it('ships switched on, by the pick of 25 December: the ship list row, the Options row on its shelf, the view', () => {
    const SRC = '../unreal/TheaterCommand/Source/TheaterCommand/';
    const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
    expect(read(`${SRC}Release2Ship.cpp`)).toContain('{ TEXT("nextwar"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("nextwarrule"), true, TEXT("ON for the update after 26 December, by the owner\'s pick');
    const pc = read(`${SRC}Campaign/CampaignPlayerController.cpp`);
    expect(pc).toContain('Add(TEXT("nextwarrule"), TEXT("Armies sail on to the next war")');
    expect(pc).toContain('else if (Id == TEXT("nextwarrule"))');
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("nextwarrule"), TEXT("rivals") }');
    expect(read(`${SRC}Campaign/CampaignSession.cpp`)).toContain('Object->TryGetBoolField(TEXT("nextwar"), Out.bNextWar);');
    expect(read(`${SRC}Campaign/CampaignView.h`)).toContain('bool bNextWar = false;');
  });
});

describe('which war is won', () => {
  it('neither while Germany and Japan both stand; Europe\'s once nobody is left there; none with the switch off, for the player, or for a country of one ocean', () => {
    expect(wonOcean(month(true), 'USA')).toBeNull();
    const g = europeWon(month(true));
    expect(wonOcean(g, 'USA')).toBe('atlantic');
    expect(wonOcean(g, 'UK')).toBeNull();
    expect(wonOcean(europeWon(month(false)), 'USA')).toBeNull();
    g.human = 'USA';
    expect(wonOcean(g, 'USA')).toBeNull();
  });

  it('and the other way round: with Japan beaten first it is the Pacific\'s', () => {
    const g = month(true);
    g.nations.JAP.alive = false;
    for (const n of Object.values(g.nations)) n.atWar = n.atWar.filter((e) => e !== 'JAP');
    g.nations.USA.atWar = g.nations.USA.atWar.filter((e) => !beyondEurope(g.nations[e].capital));
    expect(wonOcean(g, 'USA')).toBe('pacific');
    // Those who go are the army over the ocean, never the one at home.
    const idle = idleOver(g, 'USA', 'pacific');
    expect(idle.length).toBeGreaterThan(0);
    expect(idle.every((c) => { const r = g.regions[c.reg]; return beyondEurope(r) && (r.owner !== 'USA' || !!r.overseas); })).toBe(true);
  });
});

describe('who goes', () => {
  it('those in a harbour first, the strongest first; the last corps on America\'s own ground stays, and so does one short of men or beside an enemy', () => {
    const g = europeWon(month(true));
    const was = new Set(idleOver(g, 'USA', 'atlantic').map((c) => c.id));
    const [a, b, weak] = land(g, 'Highlands', 3), [far] = land(g, 'East Anglia', 1);
    a.divs = 2; weak.str = NEXTWAR.fit - 0.05;
    const mine = (): number[] => idleOver(g, 'USA', 'atlantic').map((c) => c.id).filter((id) => !was.has(id));
    expect(mine()).toEqual([b.id, a.id, far.id]);
    at(g, 'East Anglia').ctrl = 'USA';
    expect(mine()).toEqual([b.id, a.id]);
  });
});

describe('the month they sail', () => {
  it('off, nobody puts to sea; on, up to three do, for a harbour of the Pacific\'s run, two months on the way, and the world is told once', () => {
    const play = (on: boolean): Game => { const g = europeWon(month(on)); land(g, 'Highlands', 2); land(g, 'Wales', 2); runTurnAI(g); return g; };
    const off = play(false), g = play(true);
    expect(asea(off)).toEqual([]);
    const gone = asea(g);
    expect(gone.length).toBeGreaterThan(0);
    expect(gone.length).toBeLessThanOrEqual(NEXTWAR.most);
    for (const v of gone) {
      expect(beyondEurope(g.regions[v.to])).toBe(true);
      expect(beyondEurope(g.regions[v.from])).toBe(false);
      expect(v.corps.divs * v.corps.str).toBeGreaterThan(0);
    }
    const said = (x: Game): number => x.headlines.filter((h) => h.text === 'With the war in Europe won, American armies there board ship for the Pacific.').length;
    expect([said(off), said(g)]).toEqual([0, 1]);
    const ids = gone.map((v) => v.corps.id);
    for (let i = 0; i < NEXTWAR.months; i++) runTurnAI(g);
    // They have landed, off hold and in the field again, on the Pacific's side; and nobody was lost on the way.
    const ashore = g.corps.filter((c) => ids.includes(c.id));
    expect(ashore.length + asea(g).filter((v) => ids.includes(v.corps.id)).length).toBe(ids.length);
    expect(ashore.length).toBeGreaterThan(0);
    expect(ashore.every((c) => beyondEurope(g.regions[c.reg]))).toBe(true);
    expect(said(g)).toBeLessThanOrEqual(1);
  });

  // (The playtest of the three rules, 25 December 2026, finding C: Japan's player learnt it from one line deep in a long
  // report, on no card, list or alarm, while America's divisions in Asia went from 6 to 27 in three months.)
  it('a player at war with America gets a warning of his own, with about how many divisions and when; any other player, and a war with no player, gets none', () => {
    const play = (human: string | null): Game => { const g = europeWon(month(true)); g.human = human; land(g, 'Highlands', 2); land(g, 'Wales', 2); runTurnAI(g); return g; };
    const warns = (x: Game) => x.headlines.filter((h) => h.warn === 'An army is on its way');
    const jap = play('JAP');
    expect(atWar(jap, 'USA', 'JAP')).toBe(true);
    expect(asea(jap).length).toBeGreaterThan(0);
    const w = warns(jap);
    expect(w.length).toBe(1);
    expect(w[0].nat).toBe('JAP');
    expect(w[0].about).toBe('USA');
    expect(w[0].kind).toBe('event');
    const m = /^With the war in Europe won, the American armies there are boarding ship for the Pacific: about (\d+) divisions in all\. The first can land in two months, and more will follow each month as troopships come free\.$/.exec(w[0].text);
    expect(m).not.toBeNull();
    // (To the nearest five, and the twelve divisions set down in Britain are among them.)
    expect(Number(m![1]) % 5).toBe(0);
    expect(Number(m![1])).toBeGreaterThanOrEqual(10);
    // The world's line is told as before, beside it; and the warning comes once, with the first to sail.
    expect(jap.headlines.filter((h) => h.text === 'With the war in Europe won, American armies there board ship for the Pacific.').length).toBe(1);
    for (let i = 0; i < 2; i++) runTurnAI(jap);
    expect(warns(jap).length).toBe(1);
    // A player at peace with America, and a war the computer plays on every seat.
    const swe = play('SWE');
    expect(atWar(swe, 'USA', 'SWE')).toBe(false);
    expect(asea(swe).length).toBeGreaterThan(0);
    expect(warns(swe)).toEqual([]);
    expect(warns(play(null))).toEqual([]);
  });

  it('the warning\'s words: a small army is "a few divisions", and it works the other way round', () => {
    const g = month(true);
    const corps = (divs: number): Corps[] => [{ divs, str: 1 } as Corps];
    expect(nextWarWarns(g, 'USA', 'atlantic', corps(2))).toBe('With the war in Europe won, the American armies there are boarding ship for the Pacific: a few divisions in all. The first can land in two months, and more will follow each month as troopships come free.');
    expect(nextWarWarns(g, 'USA', 'pacific', [...corps(12), ...corps(11)])).toBe('With the war in the Pacific won, the American armies there are boarding ship for Europe: about 25 divisions in all. The first can land in two months, and more will follow each month as troopships come free.');
  });
});
