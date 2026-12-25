// Island countries guard their home (release 2; the Pacific thread, 25 December 2026). src/campaign/isleguard.ts and
// homeisles.ts, read by world.ts armyIdle, manpower.ts menSpare and middleeast.ts mayLeave, behind the switch
// g.flags.isleguard, on as shipped (off in these tests until one switches it on).
//
// The gate. Off, computer Japan raises nobody: four corps at home are all it has a use for, and its small island
// garrisons read as an army waiting for 81 divisions of men. On, its staff reckons a guard for the home islands by
// their harbours and by how near an enemy with troopships stands, goes on raising corps while the islands hold less,
// lets nobody sail from them below it, and pays its yards before its army. The scene is a month of a whole war between the computers, kept as it
// stood; no war is played here. What the rule does to whole wars is measured outside the suite (the ship list row
// tells the figures).
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { gunzipSync } from 'node:zlib';
import { aiProgramme } from '../src/campaign/arsenal';
import { aiProduction } from '../src/campaign/economy';
import { addCorps, createGame } from '../src/campaign/game';
import { homeIsles, isleGuard, isleShort, islesSpare, yardsFirst } from '../src/campaign/homeisles';
import { ISLEGUARD, isleGuardHelp, isleGuardOn, setIsleGuard } from '../src/campaign/isleguard';
import { menLeft, menSpare } from '../src/campaign/manpower';
import { homeFloor, leavesHome, mayLeave } from '../src/campaign/middleeast';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import type { Game } from '../src/campaign/types';
import { armyIdle } from '../src/campaign/world';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

// eslint-disable-next-line @typescript-eslint/no-explicit-any
type Any = any;
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;

/** February 1943 of a whole war between the computers (seed 2), as the month opened: Japan at war with China, Britain, America and the dominions. */
const text = gunzipSync(readFileSync('tests/pacific-war-base-full.json.gz')).toString();
const month = (on: boolean): Game => {
  const g = loadGame(text)!;
  expect(setIsleGuard(g, on)).toBe(true);
  return g;
};
const at = (g: Game, name: string) => g.regions[g.byName[name].id];
/** Whole corps of infantry set down in Japan's home provinces, a place each. */
const reinforce = (g: Game, places: string[], divs = 3): void => {
  for (const [i, name] of places.entries()) {
    const c = addCorps(g, 'JAP', `Home Corps ${i + 1}`, 'inf', divs, at(g, name).id, {});
    c.str = 1;
  }
};

describe('the switch', () => {
  it('the act turns it on and off in any month, says what it does, and leaves no marks', () => {
    TC().start({ human: 'USA', view: 'grand', seed: 3, world: true });
    expect(TC().view().isleguard).toBe(false);
    const before = TC().save().text;
    const on = TC().act('isleguardrule:on');
    expect([on.ok, on.note, TC().view().isleguard]).toEqual([true, 'Island countries guard their home: a computer-run country surrounded by sea, as Japan is, raises an army for its home islands and keeps it there, and more of it the nearer an enemy with troopships comes.', true]);
    const off = TC().act('isleguardrule:off');
    expect([off.ok, off.note, TC().view().isleguard]).toEqual([true, 'Island countries guard their home is switched off: a computer-run country beyond Europe stops raising troops once four corps stand at home, as before.', false]);
    expect(TC().save().text).toBe(before);
    TC().r2Ship(['isleguardrule']);
    expect(TC().view().isleguard).toBe(true);
  });

  it('a save keeps it, and it is refused off the grand campaign', () => {
    const g = month(true);
    expect(isleGuardOn(loadGame(saveGame(g))!)).toBe(true);
    const plain = createGame(3, null);
    expect([setIsleGuard(plain, true), isleGuardOn(plain), isleGuardHelp(plain)]).toEqual([false, false, 'Island countries guard their home is a rule of the grand campaign.']);
    expect(setIsleGuard(startOpen(createGame(3, null)), true)).toBe(true);
  });

  it('ships switched on, by the pick of 25 December: the ship list row, the Options row on its shelf, the view', () => {
    const SRC = '../unreal/TheaterCommand/Source/TheaterCommand/';
    const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
    expect(read(`${SRC}Release2Ship.cpp`)).toContain('{ TEXT("isleguard"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("isleguardrule"), true, TEXT("ON for the update after 26 December, by the owner\'s pick');
    const pc = read(`${SRC}Campaign/CampaignPlayerController.cpp`);
    expect(pc).toContain('Add(TEXT("isleguardrule"), TEXT("Island countries guard their home")');
    expect(pc).toContain('else if (Id == TEXT("isleguardrule"))');
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("isleguardrule"), TEXT("rivals") }');
    expect(read(`${SRC}Campaign/CampaignSession.cpp`)).toContain('Object->TryGetBoolField(TEXT("isleguard"), Out.bIsleGuard);');
    expect(read(`${SRC}Campaign/CampaignView.h`)).toContain('bool bIsleGuard = false;');
  });
});

describe('whose home the sea surrounds', () => {
  it('Japan, Australia and New Zealand; no country with a neighbour by land; not Britain, which keeps a floor of its own; nobody with the switch off', () => {
    const g = month(true);
    expect(homeIsles(g, 'JAP')!.size).toBe(22);
    expect(homeIsles(g, 'JAP')!.has(at(g, 'Sapporo').id)).toBe(true);
    // (Outposts across a sea are no part of the home the guard stands in.)
    expect(homeIsles(g, 'JAP')!.has(at(g, 'Okinawa').id)).toBe(false);
    expect(homeIsles(g, 'AUS')).not.toBeNull();
    expect(homeIsles(g, 'NZL')).not.toBeNull();
    for (const nat of ['USA', 'CHN', 'SOV', 'GER', 'THA', 'UK']) expect(homeIsles(g, nat)).toBeNull();
    expect(homeIsles(month(false), 'JAP')).toBeNull();
  });

  it('never the player\'s country, and nobody who has lost the capital', () => {
    const g = month(true);
    g.human = 'JAP';
    expect([homeIsles(g, 'JAP'), isleShort(g, 'JAP'), mayLeave(g, 'JAP')]).toEqual([null, false, Infinity]);
    g.human = null;
    g.regions[g.nations.JAP.capital].ctrl = 'USA';
    expect(homeIsles(g, 'JAP')).toBeNull();
  });
});

describe('the guard it wants', () => {
  it('goes by the harbours and by the seas between its coast and the nearest enemy with troopships', () => {
    const g = month(true), G = isleGuard(g, 'JAP')!;
    const harbours = [...G.isles].filter((id) => g.regions[id].port && g.regions[id].seas.length).length;
    const full = ISLEGUARD.harbour * harbours + ISLEGUARD.capital;
    const row = (seas: number): number => ISLEGUARD.near.find((x) => seas <= x[0])![1];
    expect(G.want).toBeCloseTo(row(G.seas) * full, 6);
    // An enemy who takes an outpost next to the home coast is nearer, and the guard grows.
    expect(G.seas).toBeGreaterThan(1);
    at(g, 'Etorofu').ctrl = 'USA';
    const near = isleGuard(g, 'JAP')!;
    expect(near.seas).toBeLessThan(G.seas);
    expect(near.want).toBeGreaterThan(G.want);
    // Nobody with ships at war with it: it asks nothing.
    g.nations.JAP.atWar = ['CHN'];
    expect(isleGuard(g, 'JAP')).toBeNull();
  });
});

describe('raising it', () => {
  it('off, with nobody next door by land, four corps at home are all Japan has a use for; on, it wants its guard', () => {
    const alone = (on: boolean): Game => {
      const g = month(on);
      // (At war with America alone, across the water.)
      g.nations.JAP.atWar = ['USA'];
      for (const r of g.regions) if (r.ctrl === 'USA' && r.nb.some((j) => g.regions[j].ctrl === 'JAP')) r.ctrl = 'JAP';
      reinforce(g, ['Tokyo', 'Osaka'], 1);
      return g;
    };
    expect(armyIdle(alone(false), 'JAP')).toBe(true);
    expect([isleShort(alone(true), 'JAP'), armyIdle(alone(true), 'JAP')]).toEqual([true, false]);
  });

  it('off, a small island garrison reads as a worn-out army waiting for men; on, it is short of what it can hold and no more', () => {
    const off = month(false), on = month(true);
    expect(menSpare(off, 'JAP')).toBeLessThan(0);
    // What the corps in the field are truly short of: up to what each can hold.
    const short = on.corps.filter((c) => c.nat === 'JAP' && !c.dead).reduce((s, c) => s + Math.max(0, (c.full ?? 1) - c.str) * c.divs, 0);
    expect(menSpare(on, 'JAP')).toBeCloseTo(menLeft(on, 'JAP') - short, 6);
    expect(menSpare(on, 'JAP')).toBeGreaterThan(3);
    // (Island countries only: the armies of Europe, and Britain, are counted as they were.)
    for (const n of ['GER', 'ITA', 'SOV', 'UK', 'USA']) expect(menSpare(on, n), n).toBe(menSpare(off, n));
  });

  it('its treasury then orders corps', () => {
    const order = (g: Game): number => {
      g.nations.JAP.pp = 200;
      const before = g.nations.JAP.queue.filter((b) => b.what === 'corps').length;
      aiProduction(g, 'JAP');
      return g.nations.JAP.queue.filter((b) => b.what === 'corps').length - before;
    };
    expect(order(month(false))).toBe(0);
    const on = month(true);
    expect(order(on)).toBeGreaterThan(0);
  });
});

describe('its yards come first', () => {
  /** The month with Japan's yards and works empty and so much in its treasury. */
  const empty = (on: boolean, pp: number): Game => {
    const g = month(on);
    g.nations.JAP.queue = [];
    g.nations.JAP.pp = pp;
    return g;
  };
  /** What Japan's staff orders in a month (corps first, then its yards and works, as the month runs), and in the next. */
  const orders = (g: Game, months = 1): string[] => {
    for (let i = 0; i < months; i++) {
      aiProduction(g, 'JAP');
      aiProgramme(g, 'JAP');
    }
    return g.nations.JAP.queue.map((b) => (b.what === 'corps' ? 'corps' : (b as Any).item));
  };

  it('while a carrier it wants waits for the money it raises no corps, and keeps no corps\' price back from the yard', () => {
    const g = empty(true, 70);
    expect([yardsFirst(g, 'JAP'), isleShort(g, 'JAP'), armyIdle(g, 'JAP')]).toEqual([true, true, true]);
    expect(orders(g, 2)).toEqual(['ss', 'cv']);
  });

  it('with money for both it raises corps the same month, and with an enemy ashore it raises them first', () => {
    const rich = empty(true, 120);
    expect([yardsFirst(rich, 'JAP'), armyIdle(rich, 'JAP')]).toEqual([false, false]);
    expect(orders(rich)).toContain('corps');
    const landed = empty(true, 70);
    at(landed, 'Sapporo').ctrl = 'USA';
    expect([yardsFirst(landed, 'JAP'), armyIdle(landed, 'JAP')]).toEqual([false, false]);
    expect(orders(landed)[0]).toBe('corps');
  });

  it('nobody else\'s yards are asked about, and nobody\'s with the switch off', () => {
    const on = empty(true, 70);
    for (const n of ['USA', 'UK', 'GER', 'SOV']) expect(yardsFirst(on, n), n).toBe(false);
    expect(yardsFirst(empty(false, 70), 'JAP')).toBe(false);
  });
});

describe('keeping it there', () => {
  it('no corps sails from the home islands while they hold less, and what is over may go; an outpost\'s troops are free', () => {
    const off = month(false), on = month(true);
    expect([mayLeave(off, 'JAP'), leavesHome(off, 'JAP', at(off, 'Tokyo'))]).toEqual([Infinity, false]);
    expect([mayLeave(on, 'JAP'), leavesHome(on, 'JAP', at(on, 'Tokyo')), leavesHome(on, 'JAP', at(on, 'Okinawa'))]).toEqual([0, true, false]);
    reinforce(on, ['Tokyo', 'Osaka', 'Nagoya', 'Fukuoka', 'Hiroshima', 'Sendai', 'Kagoshima', 'Sapporo', 'Yokohama', 'Nagasaki', 'Niigata']);
    const G = isleGuard(on, 'JAP')!;
    expect(islesSpare(on, 'JAP')).toBeGreaterThan(0);
    expect(islesSpare(on, 'JAP')).toBeLessThanOrEqual((G.held - Math.min(G.want, G.held)) / 3 + 5);
    expect(mayLeave(on, 'JAP')).toBe(islesSpare(on, 'JAP'));
  });

  it('Britain\'s floor stands as it was, and a country with land neighbours has none', () => {
    const off = month(false), on = month(true);
    expect(mayLeave(on, 'UK')).toBe(mayLeave(off, 'UK'));
    expect(homeFloor(on, 'UK')).toBe(homeFloor(off, 'UK'));
    expect(mayLeave(on, 'USA')).toBe(Infinity);
  });
});
