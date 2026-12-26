// Release 2: goals for the countries that had nothing to win (Brian's pick of 22 December 2026 on the playtest's
// card: every country gets something to play for). 51 countries can be led on his map. Seven great powers keep the
// short and the long campaign they had; 25 countries have three goals of their own, the third being the bold
// campaign; the 19 smallest share one set, counted from what each began with. The goals were drafted from played
// wars (/mnt/project-files/playtest/campaign-dec22/goals-draft.md) and stand in data/campaign/goals.json.
//
// What is pinned here: the goals as written fit the map the 3D game starts; the six new kinds of check (a city under
// his own flag, every province he began with, divisions in the field, a league with a named country, not standing
// alone, a trade contract of his own); the bold campaign is an offer and is never a defeat; a goal the campaign's
// switches cannot offer goes out of play without a word; a war saved before these goals takes them up when it is
// loaded; and the first line of the to-do list names the next step to the player's goal.
//
// The playtest then played all 44 countries on the built goals (22 December 2026) and changed twelve countries' rows:
// the last block pins those, and that a country which falls with a campaign won is told so.
//
// Not pinned here: that an idle player cannot win a short or a long campaign (ruling 33). The first day is checked
// below; the whole war, with END MONTH alone, is the playtest's, on every one of the 44 countries.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { beforeAll, describe, expect, it } from 'vitest';
import { rowById } from '../src/campaign/bargains';
import { orderDoor } from '../src/campaign/doorwords';
import { GOALS, GOAL_KEYS, SHARED, TRADE_YEAR, adoptGoals, fieldDivisions, goalBarred, goalChecks, goalEnds, goalOf, goalState, judgeGoals, landOf, monthsSold, openGoals, type GoalCheck } from '../src/campaign/goals';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Todo { k: string; t: string; tip: string }
interface View { todo: Todo[] }
interface Card { title: string; text: string }
interface Page { headline: string; note: string; sections: { heading: string; text: string; rows: { title: string; lines: string[] }[] }[] }
const text = (): string => (TC().save() as { text: string }).text;
const game = (): Game => loadGame(text())! as Game;
const view = (): View => TC().view() as View;
const page = (): Page => TC().page('goals') as Page;

// The switches the 3D game ships ON (Release2Ship.cpp): a campaign there is started, and then these are set.
const SHIP: string[] = [];
const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

/** A campaign as the 3D game starts it on Brian's map: the wider chart, then the shipped switches. */
function start(human: string, ship: string[] = SHIP): void {
  const door = TC().starts() as { level: string; depth: string };
  TC().start({ human, view: 'grand', seed: 7, world: true, level: door.level, depth: door.depth, ship });
  TC().r2Ship(ship);
}

const GREAT = ['GER', 'UK', 'FRA', 'ITA', 'SOV', 'USA', 'POL'];
let base: Game;
let seats: string[];

/** The first day with another country in the seat: the same map, the goals opened for it. */
function seat(nat: string, before?: (g: Game) => void): Game {
  const g = structuredClone(base);
  for (const k of Object.keys(g.flags)) if (k.startsWith('goal:')) delete g.flags[k];
  g.human = nat;
  before?.(g);
  openGoals(g, nat, 1);
  return g;
}
const check = (g: Game, nat: string, key: 'short' | 'long' | 'bold', kind: GoalCheck['kind'], label?: string): GoalCheck =>
  goalChecks(g, nat, goalOf(g, nat, key)!).find((c) => c.kind === kind && (label === undefined || c.label === label))!;
const goalNews = (g: Game): string[] => g.headlines.filter((h) => h.kind === 'goal').map((h) => h.text);

beforeAll(() => {
  seats = (TC().grand(1, 7, true) as { nations: { nat: string }[] }).nations.map((n) => n.nat);
  start('SWE');
  base = game();
}, 120000);

describe('the goals as written, on the map the 3D game starts', () => {
  it('give every country a player can take something to win: seven keep their two, 25 have three of their own, 19 share a set', () => {
    expect(SHIP).toContain('bargainsrule');
    expect(seats.length).toBe(51);
    const own = seats.filter((n) => GOALS[n]?.bold), shared = seats.filter((n) => SHARED.nations.includes(n));
    expect(seats.filter((n) => GOALS[n] && !GOALS[n].bold).sort()).toEqual([...GREAT].sort());
    expect(own.length).toBe(25);
    expect(shared.length).toBe(19);
    expect(SHARED.nations.filter((n) => GOALS[n])).toEqual([]);
    expect([...own, ...shared, ...GREAT].sort()).toEqual([...seats].sort());
    for (const nat of [...own, ...shared]) {
      const g = seat(nat);
      for (const key of GOAL_KEYS) {
        expect(goalOf(g, nat, key), `${nat} ${key}`).toBeDefined();
        expect(goalState(g, key), `${nat} ${key}`).toBe('open');
      }
    }
  });

  it('name cities, countries and trade contracts that are there, and each has one time limit', () => {
    expect(base.flags.bargains).toBe(1);
    for (const nat of seats.filter((n) => !GREAT.includes(n))) {
      const g = seat(nat);
      for (const key of GOAL_KEYS) {
        const goal = goalOf(g, nat, key)!, at = `${nat} ${key}`;
        expect(`${goal.title} ${goal.text} ${(goal.own ?? []).join(' ')}`, at).not.toMatch(/[{}]/);
        for (const name of [...(goal.hold ?? []), ...(goal.own ?? [])]) expect(g.byName[name], `${at}: ${name}`).toBeDefined();
        for (const id of [...(goal.beaten ?? []), ...(goal.league ?? []), ...(goal.ashore?.in ?? [])]) expect(g.nations[id], `${at}: ${id}`).toBeDefined();
        // (a trade goal names contracts this country sells: one that asked for another's sale could never be signed)
        for (const id of goal.trade ?? []) expect(rowById(g, id)?.seller, `${at}: ${id}`).toBe(nat);
        expect([goal.by, goal.until, goal.outlast].filter((x) => x !== undefined).length, at).toBe(1);
        // (a city his own flag must fly over is his on the first day in the short and the long campaign: only the bold one reaches abroad)
        if (key !== 'bold') for (const name of goal.own ?? []) expect(g.byName[name].ctrl, `${at}: ${name}`).toBe(nat);
      }
      expect(goalEnds(goalOf(g, nat, 'short')!), nat).toBeLessThanOrEqual(goalEnds(goalOf(g, nat, 'long')!));
    }
  });

  it('ask for something the player does: no goal has everything in hand on the first day', () => {
    for (const nat of seats.filter((n) => !GREAT.includes(n))) {
      const g = seat(nat);
      for (const key of GOAL_KEYS) expect(goalChecks(g, nat, goalOf(g, nat, key)!).every((c) => c.done), `${nat} ${key}`).toBe(false);
    }
  });

  it('count the shared set from what each small country began with, and the count stays where the first day put it', () => {
    const g = seat('CUB');
    const div0 = fieldDivisions(g, 'CUB'), land0 = landOf(g, 'CUB');
    const short = goalOf(g, 'CUB', 'short')!, long = goalOf(g, 'CUB', 'long')!, bold = goalOf(g, 'CUB', 'bold')!;
    expect(short.text).toBe('Every province of Cuba is still yours when 1942 opens, with one division more than you began with.');
    expect([short.all, short.div]).toEqual([true, div0 + 1]);
    expect([long.own, long.div]).toEqual([['Havana'], div0 + 2]);
    expect(bold.land).toBe(land0 + 2);
    expect(check(g, 'CUB', 'short', 'div')).toMatchObject({ done: false, have: div0, need: div0 + 1 });
    // (a division raised is a step to the goal, and never moves the goal away)
    g.corps.find((c) => c.nat === 'CUB' && !c.dead && c.kind !== 'fort')!.divs += 1;
    expect(goalOf(g, 'CUB', 'short')!.div).toBe(div0 + 1);
    expect(check(g, 'CUB', 'short', 'div').done).toBe(true);
  });
});

describe('the new kinds of check', () => {
  it('a city under his own flag is not won by an ally holding it; a city to hold is', () => {
    const g = seat('FIN');
    const helsinki = g.byName.Helsinki;
    expect(check(g, 'FIN', 'short', 'own', 'Helsinki').done).toBe(true);
    g.nations.FIN.league = true; g.nations.SWE.league = true; g.nations.NOR.league = true;
    helsinki.ctrl = 'SWE';
    expect(check(g, 'FIN', 'short', 'own', 'Helsinki').done).toBe(false);
    // (Sweden's bold campaign asks only that Stockholm, Oslo and Helsinki stand together: Oslo in a league partner's hands counts)
    const s = seat('SWE');
    expect(check(s, 'SWE', 'bold', 'hold', 'Oslo').done).toBe(false);
    s.nations.SWE.league = true; s.nations.NOR.league = true;
    expect(check(s, 'SWE', 'bold', 'hold', 'Oslo').done).toBe(true);
  });

  it('every province he began with: a lost one is named, taken back it counts again, and one gone before he sat down is not asked', () => {
    const g = seat('SWE');
    const lost = g.regions.find((r) => r.ctrl === 'SWE' && r.id !== g.nations.SWE.capital)!;
    expect(check(g, 'SWE', 'long', 'all')).toMatchObject({ done: true, label: 'Every province of Sweden' });
    lost.ctrl = 'GER';
    expect(check(g, 'SWE', 'long', 'all')).toMatchObject({ done: false, names: [lost.name], place: lost.id });
    lost.ctrl = 'SWE';
    expect(check(g, 'SWE', 'long', 'all').done).toBe(true);
    const late = seat('SWE', (x) => { x.regions[lost.id].ctrl = 'GER'; });
    expect(late.flags[`goal:gone:${lost.id}`]).toBe(1);
    expect(check(late, 'SWE', 'long', 'all').done).toBe(true);
  });

  it('divisions under arms are the field army: a fortress crew is not counted', () => {
    const g = seat('SWE');
    const field = g.corps.filter((c) => c.nat === 'SWE' && !c.dead && c.kind !== 'fort');
    const n = field.reduce((sum, c) => sum + c.divs, 0);
    expect(fieldDivisions(g, 'SWE')).toBe(n);
    expect(check(g, 'SWE', 'short', 'div')).toMatchObject({ done: false, have: n, need: 8, label: '8 divisions under arms' });
    g.corps.push({ ...structuredClone(field[0]), id: Math.max(...g.corps.map((c) => c.id)) + 1, kind: 'fort', divs: 3 } as Game['corps'][number]);
    expect(fieldDivisions(g, 'SWE')).toBe(n);
    field[0].divs += 8 - n;
    expect(check(g, 'SWE', 'short', 'div').done).toBe(true);
  });

  it('a league with a named country needs both in it and the partner standing; not standing alone needs any side', () => {
    const g = seat('BEL');
    expect(check(g, 'BEL', 'short', 'league')).toMatchObject({ done: false, who: 'NED', label: 'In one league with the Netherlands' });
    expect(check(g, 'BEL', 'long', 'pact')).toMatchObject({ done: false, label: 'Belgium does not stand alone' });
    g.nations.BEL.league = true;
    expect(check(g, 'BEL', 'short', 'league').done).toBe(false);
    expect(check(g, 'BEL', 'long', 'pact').done).toBe(true);
    g.nations.NED.league = true;
    expect(check(g, 'BEL', 'short', 'league').done).toBe(true);
    g.nations.NED.alive = false;
    expect(check(g, 'BEL', 'short', 'league').done).toBe(false);
    // (the Netherlands carry their article at the head of the line)
    expect(check(seat('NED'), 'NED', 'long', 'pact').label).toBe('The Netherlands does not stand alone');
  });

  it('a trade contract counts with a buyer on the day, or with a year sold in all; a month is counted once', () => {
    const a = seat('ARG');
    expect(check(a, 'ARG', 'short', 'trade')).toMatchObject({ done: false, have: 0, need: TRADE_YEAR, label: 'A contract for Argentine beef and grain' });
    a.flags['goal:sold'] = TRADE_YEAR - 1;
    expect(check(a, 'ARG', 'short', 'trade').done).toBe(false);
    a.flags['goal:sold'] = TRADE_YEAR;
    expect(check(a, 'ARG', 'short', 'trade').done).toBe(true);
    // (Sweden's ore has its buyer from the first day)
    const s = seat('SWE');
    expect(check(s, 'SWE', 'short', 'trade').done).toBe(true);
    expect(monthsSold(s)).toBe(0);
    judgeGoals(s, 'SWE'); judgeGoals(s, 'SWE');
    expect(monthsSold(s)).toBe(1);
    s.turn += 1;
    judgeGoals(s, 'SWE');
    expect(monthsSold(s)).toBe(2);
  });
});

describe('judging the new goals', () => {
  it('a bold campaign that runs out while the country stands was not taken up; a fallen country has lost it', () => {
    const g = seat('SWE');
    g.turn = 77;
    const decided = judgeGoals(g, 'SWE');
    expect(decided.find((d) => d.key === 'bold')?.won).toBe(false);
    expect(goalState(g, 'bold')).toBe('lost');
    expect(goalNews(g)).toContain('Sweden\'s bold campaign was not taken up: A Nordic house.');
    expect(goalNews(g)).toContain('Sweden\'s long campaign is lost: The northern fortress.');
    const f = seat('FIN');
    f.nations.FIN.alive = false;
    judgeGoals(f, 'FIN');
    expect(goalNews(f).some((t) => /^Finland's bold campaign is lost: /.test(t))).toBe(true);
  });

  it('a trade goal in a campaign with the war sales switched off stays open, and goes out of play on its day without a word', () => {
    const g = seat('ARG', (x) => { x.flags.bargains = 0; });
    const short = goalOf(g, 'ARG', 'short')!;
    expect(goalBarred(g, 'ARG', short)).toBe(true);
    expect(goalBarred(g, 'ARG', goalOf(g, 'ARG', 'long')!)).toBe(false);
    expect(goalState(g, 'short')).toBe('open');
    g.turn = goalEnds(short) + 1;
    expect(judgeGoals(g, 'ARG').some((d) => d.key === 'short')).toBe(false);
    expect(g.flags['goal:short']).toBe(3);
    expect(goalState(g, 'short')).toBe('out');
    expect(goalNews(g).some((t) => t.includes('short campaign'))).toBe(false);
    // (switched on, the same day is a lost campaign and says so)
    const on = seat('ARG');
    on.turn = goalEnds(short) + 1;
    judgeGoals(on, 'ARG');
    expect(goalNews(on)).toContain('Argentina\'s short campaign is lost: Beef for both sides.');
  });

  it('a war saved before these goals takes them up when it is loaded, from that day; a great power\'s war is left alone', () => {
    const old = structuredClone(base);
    for (const k of Object.keys(old.flags)) if (k.startsWith('goal:')) delete old.flags[k];
    old.turn = 30;
    const g = structuredClone(old);
    adoptGoals(g, 'SWE');
    expect(g.flags['goal:div0']).toBe(fieldDivisions(g, 'SWE'));
    // (the short campaign was decided when 1942 opened: it is not offered to a war already past that day)
    expect(GOAL_KEYS.map((key) => goalState(g, key))).toEqual(['out', 'open', 'open']);
    // (taken up once: a later load counts from the same day)
    g.corps.find((c) => c.nat === 'SWE' && !c.dead && c.kind !== 'fort')!.divs += 1;
    const div0 = g.flags['goal:div0'];
    adoptGoals(g, 'SWE');
    expect(g.flags['goal:div0']).toBe(div0);
    const ger = structuredClone(old);
    adoptGoals(ger, 'GER');
    expect(Object.keys(ger.flags).filter((k) => k.startsWith('goal:'))).toEqual([]);
    // (and the 3D game's load does it)
    old.turn = 1;
    expect(TC().load(saveGame(old))).toBeTruthy();
    expect(game().flags['goal:div0']).toBe(fieldDivisions(old, 'SWE'));
    // (the three campaigns, and since release 2's next aim a fourth entry under them: the playtest of 24 December 2026, finding 1)
    expect(page().sections.length).toBe(4);
    expect(page().sections[3].heading).toMatch(/^NEXT AIM {2}\u00B7 {2}/);
  }, 120000);
});

describe('what the player is shown', () => {
  it('Sweden: the to-do list opens with the step to its goal, the objectives page has three campaigns, the briefing says where to begin', () => {
    start('SWE');
    const first = view().todo[0];
    expect(first).toMatchObject({ k: 'page:goals', t: '3 DIVISIONS SHORT OF YOUR GOAL' });
    // (The playtest of the monthly orders, 25 December 2026, find 3: Spain stood "4 DIVISIONS SHORT" for 24 months beside the
    // money his staff keeps back for the armies. So the row says when the treasury can spare the price of a corps.)
    const lacks = 'The short campaign, Ore for whoever pays: An ore contract is running and 8 divisions are under arms when 1942 opens. You have 5 of the 8.';
    expect(first.tip).toBe(`${lacks} The treasury can spare the price of an infantry corps of one division now: open ${orderDoor()} to raise it.`);
    const purse = (pp: number): string => { const x = game(); x.nations.SWE.pp = pp; expect(TC().load(saveGame(x))).toBeTruthy(); return view().todo[0].tip; };
    expect(purse(80)).toBe(`${lacks} The treasury can spare the price of an infantry corps now: open ${orderDoor()} to raise it.`);
    expect(purse(2)).toBe(`${lacks} Open ${orderDoor()} to raise more.`);
    start('SWE');
    const p = page();
    // (the fourth entry is the next aim, release 2: the playtest of 24 December 2026, finding 1)
    expect(p.sections.map((s) => s.heading)).toEqual(['THE SHORT CAMPAIGN  \u00B7  ORE FOR WHOEVER PAYS', 'THE LONG CAMPAIGN  \u00B7  THE NORTHERN FORTRESS', 'THE BOLD CAMPAIGN  \u00B7  A NORDIC HOUSE', 'NEXT AIM  \u00B7  NEW RESEARCH']);
    expect(p.sections[2].text).toContain('An offer, never a duty: nothing is lost by leaving it.');
    expect(p.sections[0].text).not.toContain('An offer');
    const cards = (TC().briefing() as { cards: Card[] }).cards.filter((c) => c.title.includes('OBJECTIVE'));
    expect(cards.length).toBe(1);
    expect(cards[0].title).toContain('ORE FOR WHOEVER PAYS');
    expect(cards[0].text).toContain('Begin with the army: you have 5 of the 8 divisions');
    expect(cards[0].text).toContain('with your two other goals');
    // (the list never nags for the bold campaign: with the short and the long one decided it has no goal line)
    const g = game();
    g.flags['goal:short'] = 1; g.flags['goal:long'] = 1;
    expect(TC().load(saveGame(g))).toBeTruthy();
    // (Since release 2's next aim, the playtest of 24 December 2026, finding 1: the row is his aim's, so that a country
    // whose campaigns are decided still has something to play for. It never speaks of the bold campaign.)
    const rows = view().todo.filter((t) => t.k === 'page:goals');
    expect(rows.map((t) => t.t)).toEqual(['NEXT AIM: NEW RESEARCH']);
    expect(rows[0].tip).not.toMatch(/bold|Nordic/i);
    expect(page().headline).toBe('2 campaigns won, 1 still to win');
  }, 120000);

  it('Belgium: the list points to the League, then to the bids, and the short campaign is won and announced', () => {
    start('BEL');
    expect(view().todo[0]).toMatchObject({ k: 'page:goals', t: 'YOUR GOAL NEEDS A LEAGUE' });
    expect(view().todo[0].tip).toContain('Open DIPLOMACY and look under YOUR COUNTRY\'S PATH: found the League with the Netherlands');
    expect((TC().path('found', 'NED') as { ok: boolean }).ok).toBe(true);
    // (no bid stands on the first day, so the list has nothing to press for the contract yet: the goal's row is gone,
    // and since release 2 his next aim stands in its place, the playtest of 24 December 2026, finding 1)
    expect(view().todo.filter((t) => t.k === 'page:goals').map((t) => t.t)).toEqual(['NEXT AIM: NEW RESEARCH']);
    TC().endMonth();
    const first = view().todo[0];
    // (since the fifth round of 24 December 2026 a press opens YOUR GOODS FOR SALE, where a buyer is chosen, and the row says what the best bid pays)
    expect(first).toMatchObject({ k: 'page:goods', t: 'YOUR GOAL: CHOOSE A BUYER' });
    expect(first.tip).toMatch(/bids? stands? for your Belgian exports, (?:the best )?at [\d,]+ a month, and nothing is sold until you choose: open YOUR GOODS FOR SALE\.$/);
    // (The objectives page says the same: "No buyer today" stood there beside it, the campaign playtest of 24 December 2026.)
    const lines = JSON.stringify(page());
    expect(lines).toMatch(/bids? stands? for your Belgian exports, (?:the best )?at [\d,]+ a month, and nothing is sold until you choose: open YOUR GOODS FOR SALE\. A contract running on the day counts, and so do 12 months sold by then\./);
    expect(lines).not.toContain('No buyer today');
    const look = TC().bargainsLook() as { rows: { id: string; seller: string; round: { bids: { nat: string; offer: number }[] } | null }[] };
    const row = look.rows.find((r) => r.seller === 'BEL' && r.round?.bids.length)!;
    const best = [...row.round!.bids].sort((a, b) => b.offer - a.offer);
    expect(best.some((b) => (TC().bargainSell(row.id, b.nat) as { ok: boolean }).ok)).toBe(true);
    expect(view().todo.some((t) => t.t === 'YOUR GOAL: CHOOSE A BUYER')).toBe(false);
    const out = TC().endMonth() as { announce: { title: string; text: string }[] };
    const won = out.announce.find((a) => a.title === 'VICTORY: BEFORE THE STORM');
    expect(won, out.announce.map((a) => a.title).join(' | ')).toBeDefined();
    expect(won!.text).toContain('The short campaign is won.');
    const g = game();
    expect(goalState(g, 'short')).toBe('won');
    expect(goalNews(g)).toContain('Belgium\'s short campaign is won: Before the storm.');
    expect(page().headline).toBe('1 campaign won, 2 still to win');
  }, 240000);

  it('Greece: with the League founded and no bid in yet, the list goes on to the long campaign\'s army', () => {
    start('GRE');
    expect(view().todo[0]).toMatchObject({ k: 'page:goals', t: 'YOUR GOAL NEEDS A LEAGUE' });
    expect((TC().path('found', 'YUG') as { ok: boolean }).ok).toBe(true);
    const g = game();
    expect(goalChecks(g, 'GRE', goalOf(g, 'GRE', 'short')!).filter((c) => !c.done).map((c) => c.kind)).toEqual(['trade']);
    const first = view().todo[0];
    expect(first).toMatchObject({ k: 'page:goals', t: '6 DIVISIONS SHORT OF YOUR GOAL' });
    expect(first.tip).toMatch(/^The long campaign, /);
  }, 120000);

  it('Argentina with the war sales off: the page says why the trade goal is out, and the list goes on to the next campaign', () => {
    start('ARG', SHIP.filter((id) => id !== 'bargainsrule'));
    expect(game().flags.bargains ?? 0).not.toBe(1);
    const short = page().sections[0];
    expect(short.heading).toContain('BEEF FOR BOTH SIDES');
    expect(short.text).toContain('Not in play while trade contracts are switched off');
    expect(page().headline).toBe('2 campaigns to win');
    expect(view().todo[0]).toMatchObject({ k: 'page:goals', t: '6 DIVISIONS SHORT OF YOUR GOAL' });
    expect(view().todo[0].tip).toMatch(/^The long campaign, /);
  }, 120000);

  it('a great power: no goal line while its war is in hand, and at peace the list names the last objective whose war is its to start', () => {
    start('GER');
    // (no goal line: since release 2 the row that opens the objectives page is his next aim's, a town of the enemy he has)
    expect(view().todo.some((t) => t.k.startsWith('goto:') || /OBJECTIVE|GOAL/.test(t.t))).toBe(false);
    expect(view().todo.filter((t) => t.k === 'page:goals').map((t) => t.t)).toEqual(['NEXT AIM: TAKE KATOWICE']);
    expect(page().sections.length).toBe(3);
    // (the playtest's Germany of 1944: Paris held, every war over, only the Soviet Union left, and the list spoke of trading houses)
    const g = game();
    g.flags['goal:short'] = 1;
    for (const n of Object.values(g.nations)) n.atWar = n.atWar.filter((x) => x !== 'GER');
    g.nations.GER.atWar = [];
    g.byName.Paris.ctrl = 'GER';
    expect(TC().load(saveGame(g))).toBeTruthy();
    // (The campaign playtest of 24 December 2026, find 8: that row stood first on Germany's list for years. With the
    // next aim on, the aim has its place: a thing he can do at peace, and no word of a war to start.)
    const aimed = view().todo[0];
    expect(aimed).toMatchObject({ k: 'page:goals', t: 'NEXT AIM: NEW RESEARCH' });
    expect(aimed.tip).not.toMatch(/war is yours to start|at peace with it/);
    // With the aims off the list names the last objective, as it did.
    expect((TC().act('nextaimrule:off') as { ok: boolean }).ok).toBe(true);
    const first = view().todo[0];
    expect(first).toMatchObject({ k: 'page:goals', t: 'LAST OBJECTIVE: THE SOVIET UNION' });
    expect(first.tip).toContain('Your last objective is the Soviet Union, and you are at peace with it. That war is yours to start: open DIPLOMACY.');
    // (neutral America is never told to march on Paris: a city an ally's flag would do for is no war of its own to start)
    start('USA');
    expect(view().todo.some((t) => t.k.startsWith('goto:') || /OBJECTIVE/.test(t.t))).toBe(false);
    // (the one row that opens the objectives page is its next aim's, release 2: never a war to start)
    expect(view().todo.filter((t) => t.k === 'page:goals').map((t) => t.t)).toEqual(['NEXT AIM: NEW RESEARCH']);
  }, 240000);

  it('a bold campaign that was not taken up gets a line of news and no card; a lost short campaign gets its card', () => {
    // (Sweden's goals are judged in 1942 and 1946: for this one test they are judged as the second month opens.)
    const swe = GOALS.SWE, kept = { short: swe.short!.until, bold: swe.bold!.until };
    try {
      swe.short!.until = 1; swe.bold!.until = 1;
      start('SWE');
      const out = TC().endMonth() as { announce: { title: string; text: string }[] };
      const titles = out.announce.map((a) => a.title);
      expect(titles).toContain('ORE FOR WHOEVER PAYS: THE CHANCE IS GONE');
      expect(titles.some((t) => t.includes('A NORDIC HOUSE'))).toBe(false);
      const g = game();
      expect([goalState(g, 'short'), goalState(g, 'long'), goalState(g, 'bold')]).toEqual(['lost', 'open', 'lost']);
      expect(goalNews(g)).toContain('Sweden\'s bold campaign was not taken up: A Nordic house.');
      const bold = page().sections[2];
      expect(bold.text).toContain('Not taken up: its time ran out.');
      // (Sweden stands: what was lost was lost to the calendar alone.)
      expect(page().sections[0].text.split('\n').at(-1)).toMatch(/^Lost: its time ran out when [A-Z][a-z]+ 19\d\d opened\.$/);
      expect(bold.text).not.toContain('An offer, never a duty');
    }
    finally { swe.short!.until = kept.short; swe.bold!.until = kept.bold; }
  }, 120000);
});

// (The screens' check, 26 December 2026: the chief's list counted the Soviet short campaign from the day Germany came, and
// the page, New Year's review and the staff's note gave history's month. A lost campaign said "its time ran out, or the
// country fell" under three ticks.)
describe('the page says when a campaign is decided in this war, and why one is lost', () => {
  const page0 = (g: Game): string => { TC().load(saveGame(g)); return page().sections[0].text.split('\n').at(-1)!; };

  it('the Soviet short campaign waits for its war, and moves with it', () => {
    start('SOV');
    const g = game();
    expect(page0(g)).toMatch(/^\d of \d done, decided after 19 months of war with Germany\.$/);
    g.nations.SOV.atWar.push('GER'); g.nations.GER.atWar.push('SOV'); g.flags['war:GER:SOV'] = 46; g.turn = 47;
    // (month 46 is June 1943: nineteen months from there)
    expect(page0(g)).toMatch(/^\d of \d done, decided when January 1945 opens \(18 months left\)\.$/);
  }, 120000);

  it('a campaign lost to the calendar names the month, and says so where all of it is done today', () => {
    start('GER');
    const g = game(), end = goalEnds(GOALS.GER.short!);
    g.flags['goal:short'] = 2; g.turn = end + 6;
    expect(page0(g)).toBe('Lost: its time ran out at the end of December 1941.');
    for (const r of g.regions) if (['Warsaw', 'Paris'].includes(r.name)) r.ctrl = 'GER';
    const now = page0(g);
    expect(page().sections[0].rows.every((r) => r.title.startsWith('\u2713'))).toBe(true);
    expect(now).toBe('Lost: its time ran out at the end of December 1941. All of it is yours today, but too late.');
  }, 120000);

  it('one that asked for an army ashore was lost the day the enemy fell without it', () => {
    const [nat, key] = Object.keys(GOALS).flatMap((n) => (['short', 'long', 'bold'] as const).filter((k) => k !== 'bold' && GOALS[n][k]?.ashore && GOALS[n][k]?.beaten?.length).map((k) => [n, k] as const))[0];
    start(nat);
    const g = game();
    g.flags[`goal:${key}`] = 2;
    for (const id of GOALS[nat][key]!.beaten!) { g.nations[id].alive = false; g.nations[id].dormant = false; }
    TC().load(saveGame(g));
    const at = page().sections.find((x) => x.text.startsWith(GOALS[nat][key]!.text))!;
    expect(at.text.split('\n').at(-1)).toBe('Lost: the enemy fell before your army was ashore.');
  }, 120000);
});

describe('after the playtest\'s wars on the built goals (22 December 2026)', () => {
  it('Finland plays for a league with Sweden and for Helsinki, and its list opens with the league', () => {
    const g = seat('FIN');
    expect(goalOf(g, 'FIN', 'short')).toMatchObject({ own: ['Helsinki'], div: 8, league: ['SWE'], until: 16 });
    expect(goalOf(g, 'FIN', 'long')).toMatchObject({ own: ['Helsinki'], div: 12, until: 76 });
    expect(goalOf(g, 'FIN', 'long')!.all).toBeUndefined();
    start('FIN');
    const first = view().todo[0];
    expect(first).toMatchObject({ k: 'page:goals', t: 'YOUR GOAL: A LEAGUE WITH SWEDEN' });
    expect(first.tip).toMatch(/^The short campaign, The forest line: /);
  }, 120000);

  it('a league alone no longer wins a house of neighbours: each asks for an army of the country\'s own as well', () => {
    for (const nat of ['SWE', 'NOR', 'DEN', 'YUG', 'COL', 'EST']) {
      const g = seat(nat), bold = goalOf(g, nat, 'bold')!;
      expect(bold.hold?.length, nat).toBeGreaterThan(1);
      expect(bold.div, nat).toBeGreaterThan(fieldDivisions(g, nat));
      expect(bold.text, nat).toContain(`with ${bold.div} divisions of your own`);
      // Every city in friendly hands on the day, and the army as it began: not won.
      for (const name of bold.hold!) g.byName[name].ctrl = nat;
      g.turn = 77;
      expect(judgeGoals(g, nat).find((d) => d.key === 'bold')?.won, nat).toBe(false);
      // The same with the army raised: won.
      const h = seat(nat);
      for (const name of bold.hold!) h.byName[name].ctrl = nat;
      h.corps.find((c) => c.nat === nat && !c.dead && c.kind !== 'fort')!.divs += bold.div!;
      h.turn = 77;
      expect(judgeGoals(h, nat).find((d) => d.key === 'bold')?.won, nat).toBe(true);
    }
  });

  it('Estonia has a bold campaign of its own inside the shared set, and the other eighteen keep the shared one', () => {
    expect(SHARED.nations).toContain('EST');
    expect(GOALS.EST).toBeUndefined();
    const g = seat('EST');
    expect(goalOf(g, 'EST', 'bold')).toMatchObject({ title: 'Three flags on the Baltic', hold: ['Estonia', 'Latvia', 'Lithuania'], div: 6, until: 76 });
    expect(goalOf(g, 'EST', 'bold')!.land).toBeUndefined();
    expect(goalOf(g, 'EST', 'short')!.title).toBe(SHARED.short!.title);
    expect(goalOf(g, 'EST', 'long')!.title).toBe(SHARED.long!.title);
    for (const nat of SHARED.nations.filter((n) => n !== 'EST' && seats.includes(n))) {
      const s = seat(nat);
      expect(goalOf(s, nat, 'bold'), nat).toMatchObject({ title: 'No longer small', land: landOf(s, nat) + 2 });
    }
  });

  it('the three Low Countries\' bold campaign is to last one month longer than their long one; Spain and Mexico look where a war of theirs was won', () => {
    for (const nat of ['BEL', 'NED', 'LUX']) {
      const g = seat(nat), long = goalOf(g, nat, 'long')!, bold = goalOf(g, nat, 'bold')!;
      expect(bold.title, nat).toBe('Outlast the spring');
      expect(bold.own, nat).toEqual(long.own);
      expect(bold.pact, nat).toBe(true);
      expect(goalEnds(bold), nat).toBe(goalEnds(long) + 1);
    }
    expect(GOALS.ESP.bold!.own).toEqual(['Madrid', 'Fez', 'Casablanca', 'Oran']);
    expect(GOALS.MEX.bold!.own).toEqual(['Mexico City', 'Guatemala City', 'San Salvador', 'Tegucigalpa', 'Managua']);
  });

  // (Poland for these two: it falls to an idle player in every war, and its goals' weeks are moved for the test's own
  // run, so that what is won does not hang on the week this seed's Poland goes down.)
  const fallOfPoland = (shortWeeks: number, longWeeks: number): { out: { fallen: string | null; announce: (Card & { kicker?: string; more?: string; good: boolean; ending?: boolean; facts?: { label: string; value: string }[] })[] }; months: number } => {
    const pol = GOALS.POL, kept = [pol.short!.outlast, pol.long!.outlast];
    try {
      pol.short!.outlast = shortWeeks; pol.long!.outlast = longWeeks;
      start('POL');
      let out = TC().endMonth() as ReturnType<typeof fallOfPoland>['out'], months = 1;
      while (!out.fallen && months < 12) { out = TC().endMonth() as typeof out; months++; }
      return { out, months };
    }
    finally { pol.short!.outlast = kept[0]; pol.long!.outlast = kept[1]; }
  };

  it('a country that falls with a campaign won is told so on one card, with how it can come back, and its page still reads', () => {
    // (the short campaign is won by coming through the first week; the long one cannot be won)
    const { out } = fallOfPoland(1, 999);
    expect(out.fallen).toBe('POL');
    const card = out.announce[0];
    expect(card.title, out.announce.map((a) => a.title).join(' | ')).toBe('WON BEFORE THE FALL');
    expect(card.text).toMatch(/^Poland fell in [A-Z][a-z]+ 19\d\d, with one campaign won: Through September \(the short campaign\)\.$/);
    expect(card.kicker).toMatch(/^Your campaigns \u00B7 [A-Z][a-z]+ 19\d\d$/);
    expect(card.more).toMatch(/^Poland can come back\. .+ and you are given it back to lead\.$|^Poland will not return\. |^The world goes on without you\.$/);
    expect(card.facts).toEqual([{ label: 'Through September', value: 'won' }, { label: 'Longer than five weeks', value: 'lost' }]);
    expect(card).toMatchObject({ good: true, ending: true });
    // (nobody else's card says Poland has fallen: the strip under the map does)
    expect(out.announce.filter((a) => /POLAND/.test(a.title))).toEqual([]);
    const p = page();
    expect(p.headline).toBe('1 campaign won');
    expect(p.note).toBe('What Poland played for, and how each campaign ended. The country has fallen. The world goes on without you.');
    // (first the war itself, counted: war-ends.ts fallCounted)
    expect(p.sections.map((s) => s.text.split('\n').at(-1))).toEqual([expect.stringMatching(/^Poland fell (to .+ )?in [A-Z][a-z]+ 19\d\d\.$/), 'Won.', 'Lost: the country fell first.']);
  }, 240000);

  // (22 December 2026: a fall with nothing won was told only by a strip under the map that leaves in twelve seconds.)
  it('a country that falls with nothing won gets no such card, but the rules\' own card of its fall, closed with how its campaigns ended', () => {
    const { out } = fallOfPoland(999, 999);
    expect(out.fallen).toBe('POL');
    expect(out.announce.some((a) => a.title === 'WON BEFORE THE FALL')).toBe(false);
    const card = out.announce[0];
    expect(card.title, out.announce.map((a) => a.title).join(' | ')).toMatch(/^POLAND (HAS FALLEN|IS ANNEXED|IS OUT OF THE WAR)$/);
    expect(card.text).toMatch(/^Poland .+ None of your campaigns was won: Through September \(lost\) and Longer than five weeks \(lost\)\.$/);
    expect(card.kicker).toMatch(/^(Eliminated|Annexed|Out of the war) \u00B7 [A-Z][a-z]+ 19\d\d$/);
    expect(card.more).toMatch(/^Poland can come back\. .+ and you are given it back to lead\.$|^Poland will not return\. |^The world goes on without you\.$/);
    expect(card.facts?.map((f) => f.label)).toEqual([expect.stringMatching(/^(Fell to|Annexed by)$/), 'You led it for', 'Home provinces']);
    expect(card).toMatchObject({ nat: 'POL', good: false, ending: true });
    // (one card of the fall, and it is the player's own)
    expect(out.announce.filter((a) => /POLAND/.test(a.title))).toHaveLength(1);
    expect(page().headline).toBe('Nothing left to win');
  }, 240000);
});
