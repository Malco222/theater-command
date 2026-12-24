// Guard posts take no room (release 2, src/campaign/postroom.ts; built 24 December 2026, switched on by Brian's pick
// that day). The fault, found by playing Japan and America through whole wars on the whole-world map: a province holds
// five corps of a side, and a guard post of a few hundred men counted as one of the five. Five posts, 8,700 men in
// all, filled Palembang; Guam's post of 750 men kept a corps of two divisions off an island with room for two; a base
// command of 2,000 men kept Formosa's third division out. Here: Guam and Formosa (an island's room in men), Palembang
// (the five places of ordinary ground), the limits (five full corps still bar a sixth, the seventh post counts, a
// post built up counts again, a worn division is no post), the computer's reading of a landing wave, the sentences,
// where the rule reads, what the switch leaves alone when off, the bridge, and the C++ rows that name it (NOT
// COMPILED where they were written).
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import postroomData from '../data/campaign/postroom.json';
import { addCorps, createGame, hasRoom, men, placed, removeCorps, roomForAll, roomless, shoreRoom, whyNoRoom } from '../src/campaign/game';
import { fitWave, fits, islandOf, roomForDivision, roomLeft, roomRefusal } from '../src/campaign/islands';
import { POSTROOM, placesTaken, postSized, postroomOn, postroomSays, postroomSet, postsSay, setPostroom, takesNoRoom } from '../src/campaign/postroom';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Game, Region } from '../src/campaign/types';

const TC = (globalThis as unknown as { TC: {
  load(text: string): unknown; save(): { text: string }; view(): { postRoom: boolean };
  act(a: string): { ok: boolean; note: string }; r2Ship(ids: string[]): unknown; bySeaWhy(ids: number[], to: number): { why: string };
} }).TC;

let world: string;
beforeAll(() => { const g = startOpen(createGame(17, null)); g.flags.hist = 3; world = saveGame(g); }, 300000);

/** The whole world in its first month at stop 3 of the dial, nobody seated, the rule on or off. */
function war(on: boolean): Game {
  const g = loadGame(world)!;
  if (on) setPostroom(g, true);
  return g;
}
/** A place emptied of every corps, field and town, and held by `nat`. */
function held(g: Game, name: string, nat: string): Region {
  const r = g.byName[name];
  for (const u of [...r.units, ...(r.garr ?? [])]) removeCorps(g, u);
  r.ctrl = nat;
  return r;
}
/** A corps of infantry put down for the test: `divs` divisions at strength `str` (15,000 men a full division). */
function corps(g: Game, nat: string, name: string, at: Region, divs = 1, str = 1): Corps {
  const c = addCorps(g, nat, name, 'inf', divs, at.id, {});
  c.divs = divs; c.str = str; c.ap = c.apMax;
  return c;
}
/** A guard post: small by design, as its setup row's own ceiling keeps it. */
function post(g: Game, nat: string, name: string, at: Region, divs: number, str: number): Corps {
  const c = corps(g, nat, name, at, divs, str);
  c.full = str;
  return c;
}
/** A corps put inside the town of the place it stands at, as siege.ts joinTown leaves it. */
function intoTown(g: Game, c: Corps): Corps {
  const r = g.regions[c.reg];
  r.units.splice(r.units.indexOf(c), 1);
  (r.garr ??= []).push(c);
  c.town = g.turn;
  return c;
}
/** The five guard posts that filled Palembang in the playtest: 300 to 3,750 men, 8,700 in all. */
const FIVE = [0.02, 0.05, 0.11, 0.15, 0.25];
const posts = (g: Game, nat: string, at: Region, strs: number[]): Corps[] => strs.map((s, i) => post(g, nat, `Guard Unit ${i + 1}`, at, 1, s));
const full = (g: Game, nat: string, at: Region, n: number): Corps[] => Array.from({ length: n }, (_, i) => corps(g, nat, `Army ${i + 1}`, at, 3));

describe('an island of the table: a guard post\'s men are not counted against its room', () => {
  it('Guam: a corps of two divisions goes in beside the post of 750 men with the rule on, and is refused with it off', () => {
    for (const on of [true, false]) {
      const g = war(on);
      const guam = held(g, 'Guam', 'USA'), pearl = g.byName['Pearl Harbor'];
      expect(islandOf(g, guam)!.room).toBe(2);
      const garrison = post(g, 'USA', 'Guam Garrison', guam, 1, 0.05);
      const two = corps(g, 'USA', 'III Corps', pearl, 2);
      expect([men(garrison), men(two)]).toEqual([750, 30000]);
      expect(takesNoRoom(g, garrison), `on ${on}`).toBe(on);
      expect(fits(g, guam, 'USA', [two]), `on ${on}`).toBe(on);
      expect(hasRoom(g, guam, two), `on ${on}`).toBe(on);
      expect(roomForAll(g, guam, [two]), `on ${on}`).toBe(on);
      expect(roomForDivision(g, guam, 'USA'), `on ${on}`).toBe(true);
      expect(roomLeft(g, guam, 'USA'), `on ${on}`).toBe(on ? 2 : 1.95);
      if (on) expect(roomRefusal(g, guam, [two])).toBeNull();
      else expect(roomRefusal(g, guam, [two])).toMatch(/^Guam has room for 2 divisions/);
      // Nobody is moved or struck either way: the post stands where it stood.
      expect(guam.units).toContain(garrison);
    }
  });

  it('Formosa: the base command of 2,000 men in the town no longer keeps the third division out', () => {
    for (const on of [true, false]) {
      const g = war(on);
      const formosa = held(g, 'Formosa', 'JAP'), home = g.byName['Tokyo'];
      expect(islandOf(g, formosa)!.room).toBe(3);
      corps(g, 'JAP', '48th Division', formosa);
      corps(g, 'JAP', '2nd Division', formosa);
      const base = intoTown(g, post(g, 'JAP', 'Formosa Base Command', formosa, 1, 0.13));
      const third = corps(g, 'JAP', '16th Division', home);
      expect(men(base)).toBe(1950);
      expect(fits(g, formosa, 'JAP', [third]), `on ${on}`).toBe(on);
      // A corps inside a town is the town's: it is never asked for the field's five places, and its room is the town's own.
      expect(takesNoRoom(g, base)).toBe(false);
      // A post going in beside three full divisions is no fourth division either.
      const guard = post(g, 'JAP', 'Guard Unit', home, 1, 0.05);
      corps(g, 'JAP', '5th Division', formosa);
      expect(fits(g, formosa, 'JAP', [guard]), `on ${on}`).toBe(on);
    }
  });
});

describe('ordinary ground: a guard post is not one of the five corps of its side', () => {
  it('Palembang holding five posts, 8,700 men in all, takes a full corps with the rule on and none with it off', () => {
    for (const on of [true, false]) {
      const g = war(on);
      const pal = held(g, 'Palembang', 'JAP'), home = g.byName['Tokyo'];
      expect(islandOf(g, pal)).toBeNull();
      const five = posts(g, 'JAP', pal, FIVE);
      expect(five.reduce((n, c) => n + men(c), 0)).toBe(8700);
      const army = corps(g, 'JAP', '16th Army', home, 3);
      expect(placed(g, pal, 'JAP').length, `on ${on}`).toBe(on ? 0 : 5);
      expect(hasRoom(g, pal, army), `on ${on}`).toBe(on);
      expect(roomForAll(g, pal, [army]), `on ${on}`).toBe(on);
      expect(roomLeft(g, pal, 'JAP'), `on ${on}`).toBe(on ? 5 : 0);
      expect(fits(g, pal, 'JAP', [army]), `on ${on}`).toBe(on);
      if (on) expect(whyNoRoom(g, army, pal)).toBeNull();
      expect(pal.units.length).toBe(5);
    }
  });

  it('five full corps still bar a sixth, while a post still goes in beside them', () => {
    for (const on of [true, false]) {
      const g = war(on);
      const pal = held(g, 'Palembang', 'JAP'), home = g.byName['Tokyo'];
      full(g, 'JAP', pal, 5);
      const sixth = corps(g, 'JAP', '25th Army', home, 3), guard = post(g, 'JAP', 'Guard Unit', home, 1, 0.05);
      expect(placed(g, pal, 'JAP').length).toBe(5);
      expect(hasRoom(g, pal, sixth), `on ${on}`).toBe(false);
      expect(fits(g, pal, 'JAP', [sixth]), `on ${on}`).toBe(false);
      expect(hasRoom(g, pal, guard), `on ${on}`).toBe(on);
      // A full corps and a post together are one corps too many all the same.
      expect(fits(g, pal, 'JAP', [guard, sixth]), `on ${on}`).toBe(false);
    }
  });

  it('no more than six posts of a side in one place take no room: the seventh counts as a corps', () => {
    const g = war(true);
    const pal = held(g, 'Palembang', 'JAP'), home = g.byName['Tokyo'];
    expect(POSTROOM.most).toBe(6);
    const seven = posts(g, 'JAP', pal, [0.02, 0.03, 0.04, 0.05, 0.06, 0.07, 0.08]);
    full(g, 'JAP', pal, 4);
    expect(seven.map((c) => takesNoRoom(g, c))).toEqual([true, true, true, true, true, true, false]);
    expect(placed(g, pal, 'JAP').length).toBe(5);
    const army = corps(g, 'JAP', '25th Army', home, 3), eighth = post(g, 'JAP', 'Guard Unit 8', home, 1, 0.05);
    expect(hasRoom(g, pal, army)).toBe(false);
    // An eighth post is a corps like the seventh, and the place is full.
    expect(hasRoom(g, pal, eighth)).toBe(false);
    // With the seventh gone there are six posts and four corps: one place is left, for a corps or for nothing smaller.
    removeCorps(g, seven[6]);
    expect(placed(g, pal, 'JAP').length).toBe(4);
    expect(hasRoom(g, pal, army)).toBe(true);
    // A landing's own count against the five leaves the posts out too, six at the most.
    expect(placesTaken(g, [...full(g, 'JAP', home, 5), eighth])).toBe(5);
    expect(placesTaken(war(false), [army, eighth])).toBe(2);
  });

  it('a post given a bigger establishment takes a place again, and nobody is moved', () => {
    const g = war(true);
    const pal = held(g, 'Palembang', 'JAP'), home = g.byName['Tokyo'];
    expect(POSTROOM.under).toBe(4000);
    const small = post(g, 'JAP', 'Guard Unit', pal, 1, 0.25);
    full(g, 'JAP', pal, 5);
    expect([men(small), takesNoRoom(g, small), placed(g, pal, 'JAP').length]).toEqual([3750, true, 5]);
    small.full = small.str = 0.6;
    expect([men(small), takesNoRoom(g, small), placed(g, pal, 'JAP').length]).toEqual([9000, false, 6]);
    // Over its five now: nobody is moved or struck off, and only a new corps is refused, a new post too.
    expect(pal.units.length).toBe(6);
    expect(pal.units.every((u) => !u.dead)).toBe(true);
    expect(hasRoom(g, pal, corps(g, 'JAP', '25th Army', home, 3))).toBe(false);
    expect(hasRoom(g, pal, post(g, 'JAP', 'Guard Unit 2', home, 1, 0.05))).toBe(true);
    // Sixty men in the hundred of its ceiling are gone: a post is still a post.
    small.full = 0.25; small.str = 0.1;
    expect([men(small), postSized(small)]).toEqual([1500, true]);
    // Engineers and fortress crews keep their own counts.
    const eng = addCorps(g, 'JAP', 'Engineers', 'eng', 1, home.id, {});
    eng.str = 0.1;
    expect([postSized(eng), takesNoRoom(g, eng)]).toEqual([false, false]);
  });
});

describe('a worn division is no guard post', () => {
  it('however few its men are, a division keeps its place among the five and its men count on an island', () => {
    const g = war(true);
    const pal = held(g, 'Palembang', 'JAP'), home = g.byName['Tokyo'];
    const worn = [0.25, 0.2, 0.15, 0.1, 0.05].map((s, i) => corps(g, 'JAP', `${i + 1}th Division`, pal, 1, s));
    expect(worn.map((c) => men(c))).toEqual([3750, 3000, 2250, 1500, 750]);
    expect(worn.some((c) => postSized(c) || takesNoRoom(g, c))).toBe(false);
    expect(placed(g, pal, 'JAP').length).toBe(5);
    expect(hasRoom(g, pal, corps(g, 'JAP', '16th Army', home, 3))).toBe(false);
    // Nor is a corps whose row keeps it at half a division, worn to the size of a post: it fills again past the mark.
    const half = corps(g, 'JAP', 'Independent Mixed Brigade', home, 1, 0.1);
    half.full = 0.5;
    expect(postSized(half)).toBe(false);
    // On an island a worn division's men are counted man for man, as ever.
    const guam = held(g, 'Guam', 'USA');
    corps(g, 'USA', '1st Marine Division', guam, 1, 0.1);
    expect(roomLeft(g, guam, 'USA')).toBe(1.9);
    expect(fits(g, guam, 'USA', [corps(g, 'USA', 'III Corps', g.byName['Pearl Harbor'], 2)])).toBe(false);
  });
});

describe('every reader agrees', () => {
  it('the computer\'s landing wave: a staff sending two divisions to Guam reads the same room as the player', () => {
    for (const on of [true, false]) {
      const g = war(on);
      const guam = held(g, 'Guam', 'JAP'), home = g.byName['Tokyo'];
      post(g, 'JAP', '54th Guard Unit', guam, 1, 0.05);
      const wave = [corps(g, 'JAP', 'South Seas Detachment', home, 2), post(g, 'JAP', '5th Guard Unit', home, 1, 0.1)];
      expect(fitWave(g, guam, 'JAP', wave).map((c) => c.name), `on ${on}`).toEqual(on ? ['South Seas Detachment', '5th Guard Unit'] : ['5th Guard Unit']);
      expect(shoreRoom(g, guam, 'JAP', wave), `on ${on}`).toBe(on ? 2 : 1);
      // A plan's copies, weighed and not moved (a staff's `with`), are read the same way.
      expect(fits(g, guam, 'JAP', [wave[0]], { with: [wave[1]] }), `on ${on}`).toBe(on);
    }
  });

  it('it reads only on the whole-world map in free play at stops 3 to 5, as the switch\'s sentence says', () => {
    const g = war(true);
    const pal = held(g, 'Palembang', 'JAP');
    const five = posts(g, 'JAP', pal, FIVE);
    expect([postroomSet(g), postroomOn(g), placed(g, pal, 'JAP').length]).toEqual([true, true, 0]);
    expect(POSTROOM.stops).toEqual([3, 4, 5]);
    g.flags.hist = 1;
    expect([postroomSet(g), postroomOn(g), placed(g, pal, 'JAP').length]).toEqual([true, false, 5]);
    expect(five.some((c) => takesNoRoom(g, c))).toBe(false);
    g.flags.hist = 4;
    expect(placed(g, pal, 'JAP').length).toBe(0);
    delete g.flags.open;
    expect([postroomOn(g), placed(g, pal, 'JAP').length]).toEqual([false, 5]);
  });
});

describe('the sentences', () => {
  it('a refusal for room says that the guard post there takes none of it', () => {
    const g = war(true);
    const guam = held(g, 'Guam', 'USA'), pearl = g.byName['Pearl Harbor'];
    post(g, 'USA', 'Guam Garrison', guam, 1, 0.05);
    corps(g, 'USA', '1st Marine Division', guam);
    const two = corps(g, 'USA', 'III Corps', pearl, 2);
    const one = roomRefusal(g, guam, [two])!;
    expect(one).toMatch(/^Guam has room for 2 divisions, about 30,000 men, and .*15,000.* The guard post there, 750 men, takes no room\.$/);
    expect(one).not.toMatch(/15,750|16,000/);
    post(g, 'USA', 'Marine Barracks', guam, 1, 0.02);
    expect(roomRefusal(g, guam, [two])).toMatch(/ The 2 guard posts there, 1,050 men in all, take no room\.$/);
    expect(postsSay(g, guam, 'USA', true)).toBe('The 2 guard posts there, 1,050 men in all, take no room.');
    // Ordinary ground, the line the sea order's refusal ends with (the bridge's roomWho).
    const pal = held(g, 'Palembang', 'JAP');
    posts(g, 'JAP', pal, FIVE);
    expect(postsSay(g, pal, 'JAP')).toBe('The 5 guard posts there, 8,700 men in all, take no room.');
    // With the switch off, and where no post stands, nothing is added.
    expect(postsSay(g, g.byName['Tokyo'], 'USA')).toBe('');
    setPostroom(g, false);
    expect(postsSay(g, pal, 'JAP')).toBe('');
    expect(roomRefusal(g, guam, [two])).not.toMatch(/guard post/);
  });

  it('the sea order\'s refusal counts the five corps and ends by saying that the post takes no room', () => {
    // Japan seated, in its first month of orders.
    const g = startOpen(createGame(3, 'JAP'));
    for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
    beginHuman(g);
    setPostroom(g, true);
    const pal = held(g, 'Palembang', 'JAP'), home = g.byName['Tokyo'];
    full(g, 'JAP', pal, 5);
    post(g, 'JAP', 'Guard Unit', pal, 1, 0.05);
    const sixth = corps(g, 'JAP', '25th Army', home, 3);
    TC.load(saveGame(g));
    expect(TC.bySeaWhy([sixth.id], pal.id).why).toBe('Palembang has no room for another corps: 5 corps of yours are there. The guard post there, 750 men, takes no room.');
    TC.act('postroomrule:off');
    expect(TC.bySeaWhy([sixth.id], pal.id).why).toBe('Palembang has no room for another corps: 6 corps of yours are there.');
  });

  it('every sentence the player reads is in the data file, in plain words with its numbers written in', () => {
    const D = postroomData as unknown as { _about: Record<string, string>; says: Record<string, string> };
    expect(postroomSays(true)).toMatch(/^Guard posts take no room is on\. On the whole-world map, a guard post or a base command, a corps that never has 4,000 men even at its fullest, /);
    expect(postroomSays(true)).toContain('Up to 6 such posts in one place take no room');
    expect(postroomSays(false)).toMatch(/^Guard posts take no room is off\. /);
    expect(D._about.what).toContain('\'postroomrule:on\'');
    const all = JSON.stringify(D.says) + postroomSays(true) + postroomSays(false);
    expect(all).not.toMatch(/\u2014|\u2013|takesNoRoom|roomless|STACK|\bflag\b|undefined|NaN/);
    expect(postroomSays(true) + postroomSays(false)).not.toMatch(/[{}]/);
  });
});

describe('switched off, nothing changes', () => {
  it('the save has no new field either way, and with the switch off every corps counts as it always did', () => {
    const g = loadGame(world)!;
    expect(saveGame(g)).toBe(world);
    expect(postroomSet(g)).toBe(false);
    setPostroom(g, true);
    const on = JSON.parse(saveGame(g)), was = JSON.parse(world);
    expect(on.flags.postroom).toBe(1);
    delete on.flags.postroom;
    expect(on).toEqual(was);
    setPostroom(g, false);
    expect(saveGame(g)).toBe(world);
    // Off: no corps anywhere takes no room, and every place's count of a side's corps is the old count.
    const off = loadGame(world)!;
    expect(off.corps.some((c) => takesNoRoom(off, c))).toBe(false);
    for (const r of off.regions) for (const u of r.units) if (u.kind !== 'fort') expect(roomless(off, u), `${r.name} ${u.name}`).toBe(false);
    // On, in the world as it starts: the guard posts of the first month are found, and none of them is in a town.
    const first = war(true);
    const free = first.corps.filter((c) => takesNoRoom(first, c));
    expect(free.length).toBeGreaterThan(0);
    expect(free.every((c) => men(c) < 4000 && (c.full ?? 1) * c.divs * 15000 < 4000 && c.town === undefined && c.kind !== 'eng' && c.kind !== 'fort')).toBe(true);
  });
});

describe('the bridge', () => {
  it('act postroomrule:on and :off switch it in any month, and say what it does in plain words', () => {
    TC.load(world);
    const before = TC.save().text;
    expect(TC.view().postRoom).toBe(false);
    const on = TC.act('postroomrule:on');
    expect(on).toMatchObject({ ok: true, note: postroomSays(true) });
    expect(TC.view().postRoom).toBe(true);
    expect(postroomSet(loadGame(TC.save().text)!)).toBe(true);
    const off = TC.act('postroomrule:off');
    expect(off).toMatchObject({ ok: true, note: postroomSays(false) });
    expect(TC.view().postRoom).toBe(false);
    expect(TC.save().text).toBe(before);
    for (const note of [on.note, off.note]) expect(note).not.toMatch(/postroom|\bflag|\b(USA|JAP)\b|undefined|NaN|\u2014/);
  });

  it('the ship list\'s road switches it on for a new war only when its row is turned on', () => {
    TC.load(world);
    TC.r2Ship(['postroomrule']);
    expect(TC.view().postRoom).toBe(true);
    TC.load(world);
    TC.r2Ship(['berthsrule']);
    expect(TC.view().postRoom).toBe(false);
  });
});

describe('the C++ rows', () => {
  it('the Options row, the picture\'s field and the ship list name the same switch, and it ships ON by Brian\'s pick', () => {
    const src = (p: string): string => (readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string);
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp'), cv = src('Campaign/CampaignView.h'), sh = src('Campaign/CampaignOptionShelves.h');
    expect(ship).toMatch(/\{ TEXT\("postroom"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("postroomrule"\), true, TEXT\("Guard posts take no room \(postroom\.ts, built 24 Dec 2026\): ON since 24 Dec 2026, Brian's pick on a card.*NOT COMPILED[^"]*"\), false \},/);
    expect(pc).toContain('Add(TEXT("postroomrule"), TEXT("Guard posts take no room")');
    expect(pc).toContain('Now.bPostRoom ? TEXT("ON") : TEXT("OFF"), Now.bPostRoom);');
    expect(pc).toContain('Id == TEXT("postroomrule") ? Now.bPostRoom');
    expect(pc).toContain('|| Id == TEXT("postroomrule")');
    expect(cs).toContain('TryGetBoolField(TEXT("postRoom"), Out.bPostRoom)');
    expect(cv).toContain('bool bPostRoom = false;');
    expect(sh).toContain('{ TEXT("postroomrule"), TEXT("armies") },');
    // The Options row gives the same numbers as the table.
    const row = pc.slice(pc.indexOf('Add(TEXT("postroomrule")'), pc.indexOf('Now.bPostRoom ? TEXT("ON")'));
    expect(row).toContain(`never has ${POSTROOM.under.toLocaleString('en-US')} men`);
    expect(row).not.toMatch(/\u2014|\u2013/);
  });
});
