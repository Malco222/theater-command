// Frontier posts (release 2; the campaign playtest's find of 24 December 2026, round two, point 1: a computer staff's
// own prepared war came to the player without a word, though his map drew the army on his border for months).
// src/campaign/frontier.ts, data/campaign/frontier.json, behind the switch g.flags.posts. The gate: off, nothing is
// written and nothing read. On, the player is warned ("An army on your frontier") when an army his own map shows
// gathers beside his border in peacetime, or stands there in strength on the first month; told once, again only when
// it has doubled and some months have passed, and told when it has gone. Judged by his own sight alone: nothing is
// read of any staff's plan.
import { afterEach, describe, expect, it } from 'vitest';
import { FRONTIER, frontierHelp, frontierMonth, frontierOn, frontierReadings, frontierStanding, frontierWatch, frontierWords, frontiersWords, setFrontier } from '../src/campaign/frontier';
import { allied, atWar, createGame, declareWar } from '../src/campaign/game';
import { SIGHT, sightOf } from '../src/campaign/intel';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
type Told = { turn: number; what: string; nat: string; corps: number; beside: number; mine: number; before: number; also: string | null };

afterEach(() => { frontierWatch.tell = null; });

/** A grand campaign the player leads, his first month open, the rule on or off. */
function opened(me: string, on = true, seed = 3): Game {
  const g = startOpen(createGame(seed, me));
  if (on) setFrontier(g, true);
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  return g;
}
const clone = (g: Game): Game => loadGame(saveGame(g))!;
const cards = (g: Game, from = 0): string[] => g.headlines.slice(from).filter((h) => h.warn === 'An army on your frontier').map((h) => h.text);
/** The posts' book set as if they had counted `seen` of a country in the months before this one, and never warned of it. */
function counted(g: Game, nat: string, seen: number[]): void {
  delete g.flags.postsAt;
  g.flags.postsFrom = g.turn - seen.length;
  (g.intel.frontier ??= {})[nat] = { seen, at: g.turn - 1 };
}
/** Finland's seat in the first month: the Soviet corps beside the border are in the player's sight from the start. */
const finland = (on = true): Game => opened('FIN', on);

describe('Frontier posts: the switch', () => {
  it('off, nothing is written and nothing is told', () => {
    const g = finland(false);
    expect(frontierOn(g)).toBe(false);
    expect(g.intel.frontier).toBeUndefined();
    expect(g.flags.postsFrom).toBeUndefined();
    expect(cards(g)).toEqual([]);
    const was = saveGame(g);
    frontierMonth(g);
    expect(saveGame(g)).toBe(was);
    expect(frontierStanding(g)).toEqual([]);
    expect(frontierHelp(g)).toMatch(/is off/);
  });

  it('on and off again: what the posts counted is forgotten', () => {
    const g = finland(false);
    expect(setFrontier(g, true)).toBe(true);
    expect(frontierHelp(g)).toMatch(/^Frontier posts is on/);
    frontierMonth(g);
    expect(g.intel.frontier).toBeDefined();
    expect(setFrontier(g, false)).toBe(true);
    expect(g.intel.frontier).toBeUndefined();
    expect(g.flags.posts).toBeUndefined();
    expect(g.flags.postsFrom).toBeUndefined();
    expect(g.flags.postsAt).toBeUndefined();
  });

  it('a month opened twice is reported once', () => {
    const g = finland();
    const was = saveGame(g);
    expect(cards(g).length).toBe(1);
    frontierMonth(g);
    expect(saveGame(g)).toBe(was);
  });

  it('only in the grand campaign', () => {
    const g = createGame(3, 'FIN');
    expect(setFrontier(g, true)).toBe(false);
    expect(frontierOn(g)).toBe(false);
  });
});

describe('Frontier posts: what they count', () => {
  it("only countries at peace with the player, by his own sight, near his ground", () => {
    const g = finland();
    const all = frontierReadings(g);
    expect(all.length).toBeGreaterThan(0);
    const sight = sightOf(g, 'FIN');
    for (const r of all) {
      expect(atWar(g, 'FIN', r.nat)).toBe(false);
      expect(allied(g, 'FIN', r.nat)).toBe(false);
      // (No more than he can see of that country within two provinces of his ground.)
      let seen = 0;
      for (const q of g.regions) {
        if (q.ctrl === 'FIN' || sight[q.id] === SIGHT.none) continue;
        const near = q.nb.some((j) => g.regions[j].ctrl === 'FIN' || g.regions[j].nb.some((k) => g.regions[k].ctrl === 'FIN'));
        if (near) seen += q.units.filter((u) => u.nat === r.nat && !u.dead && u.kind !== 'fort').length;
      }
      expect(r.corps).toBeLessThanOrEqual(seen);
      expect(r.beside).toBeLessThanOrEqual(r.corps);
      for (const id of r.places) expect(g.regions[id].nb.some((j) => g.regions[j].ctrl === 'FIN')).toBe(true);
    }
    const sov = all.find((r) => r.nat === 'SOV')!;
    expect(sov, 'the Soviet army beside Finland').toBeDefined();
    expect(sov.beside).toBeGreaterThanOrEqual(FRONTIER.stands.least);
    expect(sov.mine).toBeGreaterThanOrEqual(1);
  });

  it('a country he is at war with is not counted, nor one whose own soil is invaded', () => {
    const g = finland();
    const before = frontierReadings(g).find((r) => r.nat === 'SOV')!;
    expect(before.corps).toBeGreaterThan(0);
    const w = clone(g);
    declareWar(w, 'SOV', 'FIN');
    expect(frontierReadings(w).some((r) => r.nat === 'SOV')).toBe(false);
    // (An enemy of the Soviet Union on Soviet soil: its army is fighting for its home.)
    const h = clone(g);
    const far = h.regions.find((r) => r.owner === 'SOV' && !r.overseas && r.ctrl === 'SOV' && !r.nb.some((j) => h.regions[j].ctrl === 'FIN'))!;
    const foe = Object.keys(h.nations).find((k) => k !== 'FIN' && k !== 'SOV' && h.nations[k].alive && !allied(h, k, 'SOV') && !allied(h, k, 'FIN'))!;
    declareWar(h, foe, 'SOV');
    far.ctrl = foe;
    expect(frontierReadings(h).some((r) => r.nat === 'SOV')).toBe(false);
  });

  it('corps on ground just taken, or on the front of another war, are left out', () => {
    const g = finland();
    const sov = frontierReadings(g).find((r) => r.nat === 'SOV')!;
    // (Ground that changed hands this month: whoever stands on it is where his last campaign ended.)
    const f = clone(g);
    for (const id of sov.places) f.regions[id].since = f.turn;
    const fresh = frontierReadings(f).find((r) => r.nat === 'SOV');
    expect(fresh?.beside ?? 0).toBe(0);
    // (A third country at war with the Soviet Union holds the province next to them: they stand on that war's front.)
    const w = clone(g);
    const foe = Object.keys(w.nations).find((k) => k !== 'FIN' && k !== 'SOV' && w.nations[k].alive && !allied(w, k, 'SOV') && !allied(w, k, 'FIN'))!;
    declareWar(w, foe, 'SOV');
    let moved = 0;
    for (const id of sov.places) {
      const j = w.regions[id].nb.find((k) => w.regions[k].ctrl === 'SOV' && w.regions[k].owner === 'SOV' && !sov.places.includes(k) && !w.regions[k].nb.some((x) => w.regions[x].ctrl === 'FIN'));
      if (j === undefined) continue;
      // (Held by that enemy, but still Soviet soil elsewhere: so the test above does not hide the army; give it to a third owner.)
      w.regions[j].ctrl = foe; w.regions[j].owner = foe;
      moved++;
    }
    expect(moved).toBeGreaterThan(0);
    const front = frontierReadings(w).find((r) => r.nat === 'SOV');
    expect(front?.beside ?? 0).toBeLessThan(sov.beside);
  });
});

describe('Frontier posts: what he is told', () => {
  it('on the first month, an army that stands on his border at three to one', () => {
    const told: Told[] = [];
    frontierWatch.tell = (e) => told.push(e);
    const g = finland();
    const mine = cards(g);
    expect(mine.length).toBe(1);
    expect(mine[0]).toMatch(/^The Soviet Union keeps an army on your frontier\. Your posts count \w+ of its corps on the border itself at /);
    expect(mine[0]).toMatch(/You have \w+ corps on that frontier\. The Soviet Union is at peace with you, and your staff cannot say what this army is for\./);
    expect(mine[0]).toMatch(/Man the frontier you share with it\.$/);
    expect(told.map((e) => [e.what, e.nat])).toEqual([['stands', 'SOV']]);
    expect(told[0].beside).toBeGreaterThanOrEqual(FRONTIER.stands.odds * Math.max(1, told[0].mine));
    // The card is a warning addressed to him, about that country, pinned to his own ground.
    const h = g.headlines.find((x) => x.warn === 'An army on your frontier')!;
    expect(h.nat).toBe('FIN');
    expect(h.about).toBe('SOV');
    expect(g.regions[h.region!].ctrl).toBe('FIN');
    expect(frontierStanding(g)).toEqual([{ nat: 'SOV', corps: told[0].corps, since: g.turn }]);
  });

  it('on the first month, several such armies come on one card, never one each', () => {
    const told: Told[] = [];
    const g = finland(false);
    const [one, other] = ['EST', 'SWE'];
    // (Estonia and Sweden set strong armies beside his border too, and every corps of his own is away.)
    for (const r of g.regions) r.units = r.units.filter((u) => u.nat !== 'FIN' || u.kind === 'fort');
    g.corps = g.corps.filter((u) => u.nat !== 'FIN' || u.kind === 'fort');
    const pattern = g.corps.find((u) => u.nat === 'SOV' && !u.dead && u.kind !== 'fort')!;
    const beside = (nat: string) => g.regions.find((r) => r.ctrl === nat && r.nb.some((j) => g.regions[j].ctrl === 'FIN'));
    const swe = beside(other)!, from = g.regions.find((r) => r.ctrl === 'SOV' && r.nb.some((j) => g.regions[j].ctrl === 'FIN' && g.regions[j].nb.some((k) => g.regions[k].ctrl !== 'FIN' || k !== r.id)))!;
    // (No Estonian ground touches Finland: Estonia is given one Soviet province beside it, with its army.)
    from.ctrl = from.owner = one;
    from.units = [];
    let id = 95_000;
    for (const [nat, at, n] of [[other, swe, 4], [one, from, 5]] as const) for (let k = 0; k < n; k++) { const c = { ...pattern, id: id++, nat, region: at.id }; g.corps.push(c); at.units.push(c); }
    setFrontier(g, true);
    frontierWatch.tell = (e) => told.push(e);
    const begun = g.headlines.length;
    frontierMonth(g);
    expect(told.every((e) => e.what === 'stands')).toBe(true);
    expect(told.map((e) => e.nat)).toEqual(expect.arrayContaining([one, other]));
    expect(cards(g, begun)).toEqual([]);
    const said = g.headlines.slice(begun).filter((h) => h.warn);
    expect(said.map((h) => h.warn)).toEqual(['Armies on your frontiers']);
    expect(said[0].text).toMatch(/^\w+ neighbours keep more corps on your border than you have there: /);
    expect(said[0].text).toMatch(/Estonia \(\w+ corps at /);
    expect(said[0].text).toMatch(/Sweden \(\w+ corps at /);
    expect(said[0].nat).toBe('FIN');
    expect(g.regions[said[0].region!].ctrl).toBe('FIN');
    // Each stands in the book by itself, so each has its row on the list and is told of again when it grows.
    expect(frontierStanding(g).map((x) => x.nat)).toEqual(told.map((e) => e.nat).sort());
    // With more than three, the others stand by name alone.
    const many = [...frontierReadings(g)].filter((r) => told.some((e) => e.nat === r.nat));
    const four = frontiersWords(g, [...many, { ...many[0], nat: 'NOR', beside: 1 }, { ...many[0], nat: 'LAT', beside: 1 }]);
    expect(four).toMatch(/ So do? /);
    expect(four.length).toBeLessThan(620);
  });

  it('no card on the first month for an army that does not outnumber him so', () => {
    const g = finland(false);
    const sov = frontierReadings(g).find((r) => r.nat === 'SOV')!;
    // (As many corps of his own on that frontier as the army beside it.)
    const at = g.regions.find((r) => r.ctrl === 'FIN' && r.nb.some((j) => g.regions[j].ctrl === 'SOV') && r.units.some((u) => u.nat === 'FIN' && !u.dead && u.kind !== 'fort'))!;
    const one = at.units.find((u) => u.nat === 'FIN' && !u.dead && u.kind !== 'fort')!;
    for (let k = 0; k < sov.beside; k++) { const c = { ...one, id: 90_000 + k }; g.corps.push(c); at.units.push(c); }
    setFrontier(g, true);
    frontierMonth(g);
    expect(cards(g)).toEqual([]);
    // (The count is kept all the same, for the months to come.)
    expect(g.intel.frontier!.SOV.seen).toEqual([sov.corps]);
  });

  it('an army that has come up since the posts last counted: told once, with what they counted before', () => {
    const told: Told[] = [];
    const g = finland(false);
    setFrontier(g, true);
    const sov = frontierReadings(g).find((r) => r.nat === 'SOV')!;
    expect(sov.corps).toBeGreaterThanOrEqual(FRONTIER.gathers.least);
    counted(g, 'SOV', [1, 1, 1]);
    frontierWatch.tell = (e) => told.push(e);
    const from = g.headlines.length;
    frontierMonth(g);
    const mine = cards(g, from);
    expect(mine.length).toBe(1);
    expect(mine[0]).toMatch(/^The Soviet Union is bringing an army up to your frontier\. Your posts count \w+ of its corps within two marches of your ground/);
    expect(mine[0]).toMatch(/Last month they counted one\./);
    expect(told.map((e) => [e.what, e.nat, e.before])).toEqual([['gathers', 'SOV', 1]]);
    // Next month the same army stands there: nothing more is said.
    g.turn++;
    frontierMonth(g);
    expect(cards(g, from).length).toBe(1);
    expect(g.intel.frontier!.SOV.told).toBe(sov.corps);
  });

  it('an army that was always there is no news: it has to grow', () => {
    const g = finland(false);
    setFrontier(g, true);
    const sov = frontierReadings(g).find((r) => r.nat === 'SOV')!;
    counted(g, 'SOV', [sov.corps, sov.corps, sov.corps]);
    frontierMonth(g);
    expect(cards(g)).toEqual([]);
    // (Nor one that grew by a corps.)
    counted(g, 'SOV', [sov.corps - 1, sov.corps - 1]);
    frontierMonth(g);
    expect(cards(g)).toEqual([]);
  });

  it('told again only when the army has doubled, and not within the rest', () => {
    const g = finland(false);
    setFrontier(g, true);
    const sov = frontierReadings(g).find((r) => r.nat === 'SOV')!;
    const book = (told: number, since: number): void => { delete g.flags.postsAt; g.flags.postsFrom = g.turn - 8; (g.intel.frontier ??= {}).SOV = { seen: [1, 1, 1], at: g.turn - 1, told, since }; };
    // (Warned of more than half of this long ago: not again.)
    book(Math.floor(sov.corps / FRONTIER.gathers.again) + 1, g.turn - 12);
    frontierMonth(g);
    expect(cards(g)).toEqual([]);
    // (Warned of half of this last month: the rest holds the second card back.)
    book(Math.floor(sov.corps / FRONTIER.gathers.again), g.turn - 1);
    frontierMonth(g);
    expect(cards(g)).toEqual([]);
    // (Warned of half of this long enough ago: told again.)
    book(Math.floor(sov.corps / FRONTIER.gathers.again), g.turn - FRONTIER.gathers.rest);
    frontierMonth(g);
    expect(cards(g).length).toBe(1);
  });

  it('when the army has gone he is told in a line of news, and may be warned afresh', () => {
    const told: Told[] = [];
    const g = finland();
    const was = g.intel.frontier!.SOV.told!;
    expect(was).toBeGreaterThan(0);
    // (The army leaves: all but one of its corps beside the border are gone.)
    let left = 0;
    for (const q of g.regions) if (q.ctrl === 'SOV') for (const u of q.units) if (u.nat === 'SOV' && !u.dead && u.kind !== 'fort' && left++ > 0) u.dead = true;
    frontierWatch.tell = (e) => told.push(e);
    g.turn++;
    const from = g.headlines.length;
    frontierMonth(g);
    expect(told.map((e) => [e.what, e.nat, e.before])).toEqual([['thins', 'SOV', was]]);
    expect(g.headlines.slice(from).some((h) => /^The Soviet Union has drawn its army back from your frontier: your posts count \w+ corps where they counted \w+\.$/.test(h.text) && h.warn === undefined)).toBe(true);
    expect(frontierStanding(g)).toEqual([]);
    expect(g.intel.frontier!.SOV?.told).toBeUndefined();
  });

  it("the chances rule's own warning of that country stands for this one", () => {
    const g = finland(false);
    setFrontier(g, true);
    counted(g, 'SOV', [1, 1, 1]);
    g.flags['opn:me:SOV:FIN'] = 1;
    frontierMonth(g);
    expect(cards(g)).toEqual([]);
    expect(g.intel.frontier!.SOV.told).toBeGreaterThan(0);
  });

  it('the card names a third country the same army stands as near to, and allies of the gatherer on his border', () => {
    const g = finland(false);
    const sov = frontierReadings(g).find((r) => r.nat === 'SOV')!;
    const words = frontierWords(g, { ...sov, also: 'EST', alsoCorps: sov.corps, friends: [] }, { corps: 1, ago: 2 });
    expect(words).toMatch(/Two months ago they counted one\./);
    expect(words).toMatch(/The same army stands as near to Estonia\./);
    const major = frontierWords(g, { ...sov, also: 'GER', alsoCorps: sov.corps, friends: [] }, null);
    expect(major).toMatch(/The same army stands as near to Germany, and may be meant for the larger neighbour\./);
    const friends = frontierWords(g, { ...sov, also: null, alsoCorps: 0, friends: ['HUN', 'ROM'] }, { corps: 0, ago: 1 });
    expect(friends).toMatch(/Last month they counted none\./);
    expect(friends).toMatch(/Its allies Hungary and Romania border you too\./);
  });

  it('the book goes into the save and comes back', () => {
    const g = finland();
    const back = clone(g);
    expect(back.intel.frontier).toEqual(g.intel.frontier);
    expect(frontierOn(back)).toBe(true);
    expect(frontierStanding(back)).toEqual(frontierStanding(g));
  });
});

describe('Frontier posts: a whole war', () => {
  it("the Soviet player is warned of Germany's army months before it attacks, and never from its plan", () => {
    const tc = TC();
    const cpp = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', 'utf8');
    const acts: string[] = [];
    for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') acts.push(m[2]);
    if (!acts.includes('postsrule')) acts.push('postsrule');
    const door = tc.starts();
    const told: Told[] = [];
    frontierWatch.tell = (e) => told.push(e);
    tc.start({ human: 'SOV', view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, history: door.history, ship: acts });
    tc.r2Ship(acts);
    expect(tc.view().posts).toBe(true);
    let war = 0;
    for (let m = 0; m < 30 && !war; m++) {
      const g = loadGame(tc.save().text)!;
      if (atWar(g, 'SOV', 'GER')) { war = g.turn; break; }
      tc.endMonth();
    }
    expect(war, 'Germany attacks within thirty months').toBeGreaterThan(0);
    const card = told.filter((e) => e.nat === 'GER' && e.what === 'gathers' && e.turn < war);
    expect(card.length).toBeGreaterThan(0);
    const last = card[card.length - 1];
    // (Warned at least two months ahead, of an army larger than his own on that frontier, most of which came up since.)
    expect(war - last.turn).toBeGreaterThanOrEqual(2);
    expect(last.corps).toBeGreaterThan(last.mine);
    expect(last.corps).toBeGreaterThanOrEqual(2 * Math.max(1, last.before));
    expect(last.beside).toBeGreaterThanOrEqual(1);
  }, 300_000);
});

describe('Frontier posts: the 3D game', () => {
  const root = 'unreal/TheaterCommand/Source/TheaterCommand/';

  it('the act switches it, the view says so, and the war goes on', () => {
    const tc = TC();
    tc.start({ human: 'FIN', view: 'grand', seed: 3, world: true });
    expect(tc.view().posts).toBe(false);
    const on = tc.act('postsrule:on');
    expect(on.ok).toBe(true);
    expect(on.note).toMatch(/^Frontier posts is on/);
    expect(tc.view().posts).toBe(true);
    const off = tc.act('postsrule:off');
    expect(off.ok).toBe(true);
    expect(off.note).toMatch(/is off/);
    expect(tc.view().posts).toBe(false);
  });

  it('the ship row is there, with its Options row, its handler, its shelf and its view field', () => {
    expect(readFileSync(`${root}Release2Ship.cpp`, 'utf8')).toMatch(/\{ TEXT\("posts"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("postsrule"\), (true|false),/);
    const pc = readFileSync(`${root}Campaign/CampaignPlayerController.cpp`, 'utf8');
    expect(pc).toContain('Add(TEXT("postsrule"), TEXT("Frontier posts")');
    expect(pc).toContain('else if (Id == TEXT("postsrule"))');
    expect(pc).toContain('Now.bPosts ? TEXT("ON") : TEXT("OFF"), Now.bPosts');
    expect(readFileSync(`${root}Campaign/CampaignView.h`, 'utf8')).toContain('bool bPosts = false;');
    expect(readFileSync(`${root}Campaign/CampaignSession.cpp`, 'utf8')).toContain('TryGetBoolField(TEXT("posts"), Out.bPosts)');
    expect(readFileSync(`${root}Campaign/CampaignOptionShelves.h`, 'utf8')).toContain('{ TEXT("postsrule"), TEXT("rivals") }');
  });
});
