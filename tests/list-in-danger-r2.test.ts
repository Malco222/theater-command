// The chief of staff's list follows the war (campaign-bridge.ts todoFold, seatsRow, menRow, buildings.ts civicReach),
// after the Pacific playtest of 24 December 2026. J61: with Manchuria gone and supplies three months from empty the list
// led with "THE ROAD TO JEHOL IS OPEN". J57: 59,000 in the treasury and no men, and "NOTHING IS ON ORDER". J40: the BUILD
// board lit while men were "Short". A2: "231 TOWNS CAN BUILD" with money for one. A26: four ministries empty, unsaid.
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { civicOffers, civicReach, civicReady } from '../src/campaign/buildings';
import { addCorps, capture, computeSupply, handsUpIn, removeCorps } from '../src/campaign/game';
import { appoint, government } from '../src/campaign/government';
import { manpower, menLeft } from '../src/campaign/manpower';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import { ledger } from '../src/campaign/economy';
import { planKeeps, townsWorth, worthPlan } from '../src/campaign/townworth';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Todo { k: string; t: string; tip: string; tone?: number }
interface View { todo: Todo[]; alarms: unknown[] }
interface Raise { key: string; group: string; label: string; note: string; ok: boolean; why: string }
interface Board { tiles: { k: string; sub: string }[]; raise: Raise[]; counts: { ready: number } }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const read = (name: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${name}`, import.meta.url), 'utf8') as string;
const game = (): Game => loadGame((TC().save() as { text: string }).text)!;
const view = (): View => TC().view() as View;
const names = (): string[] => view().todo.map((r) => r.t);
const row = (re: RegExp): Todo | undefined => view().todo.find((r) => re.test(r.t));
const board = (): Board => (TC().page('home') as { home: Board }).home;
const SHIP: string[] = [];
for (const m of read('Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const doors = globalThis as { TC_BUILD_DOOR?: unknown; TC_HOME_FRONT?: unknown };
beforeEach(() => { doors.TC_HOME_FRONT = 1; doors.TC_BUILD_DOOR = 1; });
afterEach(() => { delete doors.TC_BUILD_DOOR; delete doors.TC_HOME_FRONT; });
/** One of the campaign's saved wars, as the 3D game opens it, changed in one thing where a test asks. */
function open(name: string, change?: (g: Game) => void): void {
  TC().load(read(`Tools/map_feel/${name}.save.json`));
  TC().r2Ship(SHIP);
  if (change) { const g = game(); change(g); TC().load(saveGame(g)); TC().r2Ship(SHIP); }
}
/** His reserves sent to the front at one press, MOVE THE ARMY: their row is off the list, and the others have its place. */
const reservesUp = (): void => { expect((TC().act('moves:send') as { ok: boolean }).ok).toBe(true); expect(row(/WAIT IN THE REAR/)).toBeUndefined(); };
/** Leaves so many divisions' worth of men in his reserve (manpower.ts menLeft): the rest are in uniform. */
function reserve(g: Game, divs: number): void {
  g.flags[`mp:${g.human}`] = divs;
  expect(menLeft(g, g.human!)).toBe(divs);
}
const OFFER = /^(GROUND YOU COULD TAKE|THE ROAD TO|ONLY A TOWN GUARD|NO ARMY BARS|ENEMY GROUND|NEXT AIM)|^YOU CAN PAY FOR|RESEARCH TEAMS?|TRADING HOUSE/;

describe('what only offers him something waits while the house burns', () => {
  it('the Soviet Union in December 1941, with four alarms: the generals and the damaged towns first', () => {
    open('feel3-sov-dec1941');
    expect(view().alarms).toHaveLength(4);
    // (Find 1 of the third playtest of 24 December 2026: 23 corps wait in the rear and the front has room for 22. That is a
    // row of its own. The treasury holds less than the staff keeps in hand, so no town asks for a building: find 48 of
    // the playtest of 25 December.)
    // (Viipuri, which he besieges, is taken by a safe storm: the last row names it, and YOU BESIEGE no more, 26 December 2026.)
    // (Petrozavodsk's damage costs 1 a month and its repair 50: the row counts the towns worth repairing, repairs.ts REPAIR_BACK.)
    expect(names()).toEqual(['2 GENERALS AWAIT A COMMAND', '22 CORPS WAIT IN THE REAR', '2 TOWNS DAMAGED', 'NEXT AIM: FREE THE SOVIET UNION', 'GROUND YOU COULD TAKE THIS MONTH']);
    expect(view().todo.slice(3).every((r) => r.tone === undefined)).toBe(true);
    // (The sixth round of the same day: one row speaks for the attacks worth making and for the open road to Kuopio.)
    expect(row(/^GROUND YOU COULD TAKE/)!.tip).toMatch(/70% or better at Viipuri, Uman and Tikhvin\. Nothing holds Kuopio, .* Click to open MOVE THE ARMY/);
    // With the reserves on their way the list is what it was.
    reservesUp();
    expect(names()).toEqual(['2 GENERALS AWAIT A COMMAND', '2 TOWNS DAMAGED', '4 MINISTRIES STAND EMPTY', 'NEXT AIM: FREE THE SOVIET UNION', 'GROUND YOU COULD TAKE THIS MONTH']);
  }, 120000);

  it('its damaged towns: the row names loss, price and pay-back, and the one press leaves the town that pays next to nothing', () => {
    open('feel3-sov-dec1941');
    expect(row(/TOWNS DAMAGED/)!.tip).toMatch(/^Moscow \(10%\) and Kharkov \(8%\): they pay [\d,]+ a month less until repaired\. One press on DAMAGED TOWNS repairs them all for ([\d,]+), done at once and earned back in 4 months\./);
    const page = TC().page('repairs') as { top: { label: string; tip: string }[]; sections: { rows: { title: string; lines: string[] }[] }[] };
    const price = / for ([\d,]+), done at once/.exec(row(/TOWNS DAMAGED/)!.tip)![1];
    expect(page.top[0].label).toBe(`REPAIR ALL WORTH ITS PRICE \u00B7 ${price}`);
    expect(page.top[0].tip).toMatch(/^Repairs 2 towns, .* It leaves one town whose damage costs next to nothing: that repair would cost 50\.$/);
    const far = page.sections[0].rows.find((x) => x.title.startsWith('Petrozavodsk'))!;
    expect(far.lines[0]).toMatch(/At that price it takes about 7 years to pay for itself\.$/);
    expect((TC().act('repair:all') as { note: string }).note).toBe('Repaired: Moscow and Kharkov.');
    expect(row(/DAMAGED/)).toBeUndefined();
  }, 120000);

  it('Britain in November 1940: a quiet home and no red row leave the order as it was; a corps that starves turns it', () => {
    open('feel3-uk-nov1940');
    const calm = names();
    expect(view().alarms).toHaveLength(0);
    expect(calm).toEqual(['CAIRO IS THREATENED', 'NEXT AIM: CLEAR NORTH AFRICA', '2 RESEARCH TEAMS ARE IDLE', '4 TOWNS DAMAGED', 'YOU CAN PAY FOR 6 BUILDINGS']);
    // A British corps in the middle of Germany that lays down its arms this month: the list has a red row.
    open('feel3-uk-nov1940', (g) => {
      const r = g.regions.find((x) => x.ctrl === 'GER' && x.owner === 'GER' && !x.cap && !x.port && !x.seas.length && x.nb.length > 1 && x.nb.every((j) => g.regions[j].ctrl === 'GER'))!;
      for (const u of [...r.units, ...(r.garr ?? [])]) removeCorps(g, u);
      capture(g, r, 'UK');
      const c = addCorps(g, 'UK', '91st Test Corps', 'inf', 1, r.name, {});
      c.org = 0.2; c.ap = 0;
      computeSupply(g);
      expect(handsUpIn(g, c)).toBe(1);
    });
    const list = view().todo, first = list.findIndex((r) => OFFER.test(r.t));
    expect(list[0]).toMatchObject({ t: 'A CORPS HAS NO SUPPLIES', tone: 2 });
    expect(list.some((r) => r.t === '4 TOWNS DAMAGED')).toBe(true);
    expect(first).toBeGreaterThan(list.findIndex((r) => r.t === '4 TOWNS DAMAGED'));
    expect(list.slice(first).every((r) => (OFFER.test(r.t) || / CHORES WAIT$/.test(r.t)) && r.tone === undefined), names().join(' | ')).toBe(true);
  }, 120000);
});

describe('the towns he can pay for', () => {
  it('counts the buildings his staff would order with what it can spare, and the hover names the best of them', () => {
    open('feel3-sov-dec1941');
    reservesUp();
    const g = game(), reach = civicReach(g, 'SOV');
    const least = g.regions.filter((r) => r.ctrl === 'SOV').map((r) => civicOffers(g, 'SOV', r.id).filter((o) => o.why === null).map((o) => o.cost)).filter((l) => l.length).map((l) => Math.min(...l)).sort((a, b) => a - b);
    let left = g.nations.SOV.pp, pays = 0;
    while (pays < least.length && least[pays] <= left) left -= least[pays++];
    expect(reach).toEqual({ ready: 54, pays: 5 });
    expect([least.length, pays, civicReady(g, 'SOV')]).toEqual([54, 5, 54]);
    // (Find 5 of the campaign playtest of 24 December 2026: only towns with a building worth its price count, 33 of the 54,
    // and the treasury pays for 3. The board's own count of what can be built is as it was. And find 48 of 25 December: the
    // staff keeps 3,000 in hand, so with 2,473 its plan says to wait, and the row does not send him there.)
    const worth = townsWorth(g, 'SOV', { farms: 0, men: false });
    expect([worth.best.length, worth.small, worth.pays, planKeeps(g, 'SOV')]).toEqual([33, 21, 3, 30]);
    expect(row(/^YOU CAN PAY FOR/)).toBeUndefined();
    open('feel3-sov-dec1941', (x) => { x.nations.SOV.pp = 60; });
    reservesUp();
    const rich = game(), plan = worthPlan(rich, 'SOV', townsWorth(rich, 'SOV', { farms: 0, men: false }).all, 30, ledger(rich, 'SOV').net).list;
    const said = row(/^YOU CAN PAY FOR/)!;
    expect(plan).toHaveLength(4);
    expect(said.t).toBe('YOU CAN PAY FOR 4 BUILDINGS');
    expect(said.tip).toBe('The treasury holds 6,000. With about two months of upkeep and orders kept in hand, as your staff keeps them, it pays this month for 4 buildings worth their price. Best first: market hall at Gorky (price back in 16 months), market hall at Stalino (price back in 16 months) and market hall at Kharkov (price back in 17 months). Open BUILD: the staff\'s plan there orders them at one press. Your staff can see to this every month: say so once on YOUR STAFF.');
    expect(board().tiles.find((t) => t.k === 'towns')!.sub).toMatch(/^33 worth building in( {2}\u00B7 {2}[1-9]\d* building)?$/); // ("0 building" is left out)
  }, 120000);

  it('with money for all of them the row counts every town but the two the enemy stands beside, and with none it is gone', () => {
    open('feel3-sov-dec1941', (g) => { g.nations.SOV.pp = 60000; });
    reservesUp();
    // (Two of the 33 are passed over since the playtest of the monthly orders, 25 December 2026: the enemy is too close to them.)
    const rich = game(), near = worthPlan(rich, 'SOV', townsWorth(rich, 'SOV', { farms: 0, men: false }).all, 30, ledger(rich, 'SOV').net).near;
    expect(near).toEqual(['Kursk', 'Leningrad']);
    expect(row(/^YOU CAN PAY FOR/)).toMatchObject({ t: 'YOU CAN PAY FOR 32 BUILDINGS' });
    expect(row(/^YOU CAN PAY FOR/)!.tip).toMatch(/^The treasury holds 6,000,000\. With about two months of upkeep and orders kept in hand, as your staff keeps them, it pays this month for 32 buildings worth their price, in 31 towns\. Best first: /);
    open('feel3-sov-dec1941', (g) => { g.nations.SOV.pp = 0; });
    expect(row(/^YOU CAN PAY FOR/)).toBeUndefined();
    expect(row(/ON ORDER/)).toBeUndefined();
  }, 120000);
});

describe('a full treasury and no men', () => {
  const broke = (g: Game): void => { g.nations.SOV.queue = []; g.nations.SOV.pp = 60000; reserve(g, 0.2); };
  it('one plain row says that money buys no men and what brings them back, and asks for no orders', () => {
    open('feel3-sov-dec1941', broke);
    expect(manpower(game(), 'SOV')!.word).toBe('Spent');
    const list = view().todo, said = list.find((r) => r.t === 'NO MEN LEFT FOR A NEW CORPS' || r.t === 'NO NEW MEN, BUT MONEY FOR TANKS') ?? list.find((r) => / CHORES WAIT$/.test(r.t));
    expect(list.some((r) => /NOTHING IS ON ORDER/.test(r.t) || /nothing is on order/.test(r.tip))).toBe(false);
    expect(said, names().join(' | ')).toBeDefined();
    expect(said!.tone).toBeUndefined();
    if (said!.t === 'NO NEW MEN, BUT MONEY FOR TANKS') {
      // (Since 26 December 2026 the row's title says what the money can still do, where a press does it: tanks-without-men-r2.)
      expect(said!.k).toBe('page:men');
      expect(said!.tip).toMatch(/^The treasury holds 6,000,000, but money buys no men and the reserve is spent\. Money can still turn infantry into tanks, which takes no new men: (?:one|two|three) infantry corps far from the front could begin this month, for [\d,]+\. .+ Aircraft, ships, works and town buildings take none\. Click to open THE RESERVE OF MEN, where one press does it\.$/);
    } else if (said!.t === 'NO MEN LEFT FOR A NEW CORPS') {
      expect(said!.k).toBe('page:men');
      expect(said!.tip).toMatch(/^The treasury holds 6,000,000, but money buys no men and the reserve is spent\. .+ Aircraft, ships, works and town buildings take none\.(?: Money can still turn infantry into tanks, which takes no men: \d+ corps could begin this month, from [\d,]+ \(MOVE THE ARMY\)\.)? Click to open THE RESERVE OF MEN\.$/);
    } else expect(said!.tip).toContain('the reserve has no men left for a new corps (THE RESERVE OF MEN)');
  }, 120000);

  it('with the men back, "nothing is on order" stands as it did', () => {
    open('feel3-sov-dec1941', (g) => { broke(g); reserve(g, 40); });
    const all = view().todo.map((r) => `${r.t} ${r.tip}`).join(' ');
    expect(all).toMatch(/NOTHING IS ON ORDER|nothing is on order/);
    expect(all).not.toMatch(/NO MEN LEFT|no men left/);
  }, 120000);

  it('the BUILD board says what a corps takes of the men left while they are short, and why one cannot be raised', () => {
    open('feel3-sov-dec1941', (g) => { g.nations.SOV.pp = 60000; reserve(g, 5); });
    const g = game(), men = manpower(g, 'SOV')!;
    expect(['Short', 'Spent']).toContain(men.word);
    const left = (Math.round(men.men / 1000) * 1000).toLocaleString('en-US');
    const corps = board().raise.filter((r) => r.key.startsWith('corps:')), can = corps.filter((r) => r.ok), not = corps.filter((r) => !r.ok);
    expect(can.length).toBeGreaterThan(0);
    for (const r of can) expect(r.note).toMatch(new RegExp(`^Takes [\\d,]+ of the ${left} men left\\. `));
    for (const r of not) expect(r.why, r.label).not.toBe('');
    open('feel3-sov-dec1941', broke);
    for (const r of board().raise.filter((x) => x.key.startsWith('corps:'))) { expect(r.ok).toBe(false); expect(r.why, r.label).not.toBe(''); }
    expect(board().raise.some((r) => r.key.startsWith('corps:') && /^The reserve /.test(r.why))).toBe(true);
    // Men in plenty: the card is as it was.
    open('feel3-sov-may1940');
    expect(manpower(game(), 'SOV')!.word).toBe('Ample');
    expect(board().raise.some((r) => /men left\./.test(r.note))).toBe(false);
  }, 120000);
});

describe('the ministries that stand empty', () => {
  it('one row counts them, opens the cabinet, and goes as they are filled or the political capital is spent', () => {
    // (Two Norwegian divisions stand beside Oslo and nobody is in it: that warning takes the row's place on a full list.)
    open('feel2-ger-may1941');
    expect(row(/MINISTR/)).toBeUndefined();
    expect(row(/STRONGER ENEMY/)).toMatchObject({ t: 'A STRONGER ENEMY BESIDE OSLO' });
    // (And British bombers came three times to Prague, which has a row of its own since 26 December 2026.)
    const calm = (g: Game): void => { for (const c of [...g.byName.Oppland.units]) removeCorps(g, c); g.airReports = []; };
    open('feel2-ger-may1941', calm);
    expect(row(/STRONGER ENEMY/)).toBeUndefined();
    const said = row(/MINISTR/)!;
    expect(said).toMatchObject({ k: 'page:cabinet', t: '4 MINISTRIES STAND EMPTY' });
    expect(said.tone).toBeUndefined();
    expect(said.tip).toMatch(/^Chief of the General Staff, .+: these offices have only a caretaker, who changes nothing\. A minister costs \d+ political capital and you hold \d+, enough for .+\. Open THE CABINET and choose under MINISTERS\.$/);
    open('feel2-ger-may1941', (g) => { calm(g); g.nations.GER.pc = 0; });
    expect(row(/MINISTR/)).toBeUndefined();
    open('feel2-ger-may1941', (g) => {
      calm(g);
      g.nations.GER.pc = 60;
      const seats = government(g)!.seats;
      for (const s of seats.slice(1)) expect(appoint(g, 'GER', s.id, s.options.find((o) => o.id !== 'caretaker' && o.why === null)!.id)).toBeTruthy();
    });
    expect(row(/MINISTR/)).toMatchObject({ t: 'A MINISTRY STANDS EMPTY' });
  }, 120000);
});
