// Quiet fronts keep fighting (release 2; the Pacific thread's find of 26 December 2026: in a war between the
// computers where Japan strikes south early, its staff made 24 attacks on China in 59 months and none at all in 31
// months of the 36 from April 1941, because an offensive confined to the ground its plan names attacks that ground
// and nothing else). src/campaign/quietfronts.ts and one call in ai.ts fightOn, behind g.flags.quietfronts. The gate:
// off, a computer staff pressing such an offensive weighs no attack anywhere else; on, it also makes the attacks of
// a quiet front (ai.ts localAttacks) that month, on the far side of the world, into the own country of an enemy the
// offensive does not name (never his colonies or islands), with corps that are not on hold.
// The position is that war in October 1941 (tests/quiet-fronts/japan-strikes-south-october-1941.save.gz, nobody
// playing in Asia): Japan's offensive names ground of Britain's, America's and the Dutch, and none of China's.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { createGame } from '../src/campaign/game';
import { setStop } from '../src/campaign/history';
import { quietFrontsHelp, quietFrontsOn, quietFrontsSet, quietFrontsWatch, setQuietFronts } from '../src/campaign/quietfronts';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { stepAI } from '../src/campaign/turn';
import type { BattleReport, Game } from '../src/campaign/types';
import { shoreOf } from '../src/campaign/world';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const SAVE: string = gunzipSync(readFileSync(new URL('./quiet-fronts/japan-strikes-south-october-1941.save.gz', import.meta.url))).toString();
type Told = { turn: number; nat: string; pressed: string[]; fights: number; struck: string[]; walked: string[] };
/** That war in October 1941 with nobody playing; 'on' throws the switch. */
const war = (on: boolean): Game => {
  const g = loadGame(SAVE)!;
  g.human = null;
  if (on) expect(setQuietFronts(g, true)).toBe(true);
  return g;
};
/** Plays the month out with every seat a computer's: what the rule's watch was told, and the month's battles. */
const month = (g: Game): { told: Told[]; fought: BattleReport[] } => {
  const told: Told[] = [], t = g.turn;
  quietFrontsWatch.tell = (e) => told.push(e);
  try { while (g.turn === t) stepAI(g); } finally { quietFrontsWatch.tell = null; }
  return { told, fought: g.reports.filter((b) => b.turn === t) };
};
const onChina = (fought: BattleReport[]): BattleReport[] => fought.filter((b) => b.attNat === 'JAP' && b.defNat === 'CHN');

describe('Quiet fronts keep fighting: the switch', () => {
  it('is off in a new campaign, belongs to the open war, keeps nothing in the save, and the Options line changes with it', () => {
    const g = startOpen(createGame(3, null));
    expect(quietFrontsSet(g)).toBe(false);
    expect(quietFrontsOn(g)).toBe(false);
    const plain = saveGame(g), quiet = quietFrontsHelp(g);
    expect(setQuietFronts(g, true)).toBe(true);
    expect(quietFrontsSet(g)).toBe(true);
    expect(quietFrontsHelp(g)).not.toBe(quiet);
    expect(quietFrontsHelp(g) + quiet).not.toMatch(/—|flag|staff/);
    expect(setQuietFronts(g, false)).toBe(true);
    expect(saveGame(g)).toBe(plain);
    const old = createGame(3, null);
    if (old.flags.open !== 1) expect(setQuietFronts(old, true)).toBe(false);
  });

  it('is in play on the chart that reaches the far side, and not at the two stops that keep the book', () => {
    const g = war(true);
    expect(quietFrontsOn(g)).toBe(true);
    for (const stop of [1, 2]) {
      const book = war(true);
      expect(setStop(book, stop)).toBe(true);
      expect(quietFrontsSet(book)).toBe(true);
      expect(quietFrontsOn(book)).toBe(false);
    }
    for (const stop of [4, 5]) {
      const loose = war(true);
      expect(setStop(loose, stop)).toBe(true);
      expect(quietFrontsOn(loose)).toBe(true);
    }
    expect(quietFrontsOn(war(false))).toBe(false);
  });

  it('is in the ship list, on the Options shelf of the rivals, and answers its act', () => {
    const src = (f: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${f}`, 'utf8') as string;
    expect(src('Release2Ship.cpp')).toMatch(/\{ TEXT\("quietfronts"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("quietfrontsrule"\), (true|false),/);
    expect(src('Campaign/CampaignOptionShelves.h')).toContain('{ TEXT("quietfrontsrule"), TEXT("rivals") }');
    expect(src('Campaign/CampaignPlayerController.cpp').split('quietfrontsrule').length - 1).toBe(3);
    expect(src('Campaign/CampaignSession.cpp')).toContain('TryGetBoolField(TEXT("quietFronts"), Out.bQuietFronts)');
    expect(src('Campaign/CampaignView.h')).toContain('bool bQuietFronts = false;');
    TC().start({ human: 'GER', view: 'grand', seed: 3, world: true });
    expect(TC().view().quietFronts).toBe(false);
    expect(TC().act('quietfrontsrule:on').ok).toBe(true);
    expect(TC().view().quietFronts).toBe(true);
    expect(TC().act('quietfrontsrule:off').ok).toBe(true);
    expect(TC().view().quietFronts).toBe(false);
    TC().r2Ship(['quietfrontsrule']);
    expect(TC().view().quietFronts).toBe(true);
  });
});

describe('Quiet fronts keep fighting: Japan strikes south and its army in China', () => {
  it('off, the month sees no Japanese attack on China, and nobody is told of a quiet front', () => {
    const { told, fought } = month(war(false));
    expect(told).toEqual([]);
    expect(onChina(fought)).toEqual([]);
  });

  it('on, Japan\'s free corps in China strike at weak points beside the offensive, on the far side, and nobody the offensive names', () => {
    const g = war(true);
    const held = new Set(g.corps.filter((c) => c.nat === 'JAP' && !c.dead && c.hold).map((c) => c.name));
    // Most of Japan's army on China's own ground is garrison under orders to hold: the rule leaves them where they are.
    const there = g.corps.filter((c) => c.nat === 'JAP' && !c.dead && c.kind !== 'fort' && g.regions[c.reg].owner === 'CHN');
    expect(there.filter((c) => c.hold).length).toBeGreaterThan(there.length / 2);
    const { told, fought } = month(g);
    const jap = told.filter((e) => e.nat === 'JAP');
    expect(jap.length).toBeGreaterThan(0);
    const struck = new Set<string>();
    for (const e of jap) {
      expect(e.pressed.length).toBeGreaterThan(0);
      expect(e.pressed).not.toContain('CHN');
      for (const name of e.struck) struck.add(name);
    }
    expect(struck.size).toBeGreaterThan(0);
    // Each was a battle on China's own ground on the far side of the world, at the odds a quiet front asks or better.
    const fights = onChina(fought).filter((b) => struck.has(b.regionName));
    expect(fights.length).toBeGreaterThan(0);
    expect(fights.length).toBeLessThanOrEqual(2 * jap.length);
    for (const b of fights) {
      expect(shoreOf(g.regions[b.region])).toBe(2);
      // (China's own country: ground China owns that is no overseas ground.)
      expect([g.regions[b.region].owner, g.regions[b.region].overseas]).toEqual(['CHN', false]);
      expect(b.odds).toBeGreaterThanOrEqual(1.25);
      // Nobody who went was a garrison under orders to hold as the month opened.
      for (const u of b.attackers) if (!u.guard) expect(held.has(u.name)).toBe(false);
    }
    // Every staff the rule woke that month left alone whoever its offensive names, and every colony, mandate and island base.
    for (const e of told) {
      for (const b of fought.filter((x) => x.attNat === e.nat && e.struck.includes(x.regionName))) expect(e.pressed).not.toContain(b.defNat);
      for (const name of [...e.struck, ...e.walked]) expect(g.byName[name].overseas, `${e.nat} at ${name}`).toBe(false);
    }
    // The rule keeps nothing of its own: switched off again, no mark of it is left in the war.
    expect(setQuietFronts(g, false)).toBe(true);
    expect(g.flags.quietfronts).toBeUndefined();
    expect(Object.keys(g.flags).some((k) => /quietfront/i.test(k))).toBe(false);
  });

  it('with the switch thrown and taken back before a month is played, that month is the month of a war that never had it', () => {
    const plain = war(false), back = war(true);
    expect(setQuietFronts(back, false)).toBe(true);
    month(plain);
    month(back);
    expect(saveGame(back)).toBe(saveGame(plain));
  });

  it('at a stop that keeps the book the switch changes nothing: the month is the month of a war without it', () => {
    const plain = war(false), on = war(true);
    expect(setStop(plain, 2)).toBe(true);
    expect(setStop(on, 2)).toBe(true);
    const a = month(plain), b = month(on);
    expect(b.told).toEqual([]);
    expect(setQuietFronts(on, false)).toBe(true);
    expect(saveGame(on)).toBe(saveGame(plain));
    expect(a.told).toEqual([]);
  });
});
