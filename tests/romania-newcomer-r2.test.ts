// Release 2: A SMALL COUNTRY'S WAR (the newcomer's playtest of 26 December 2026, Romania by hand from September 1939 to
// January 1942). What is pinned here:
//   - as many of the capital's army as the city needs stay in it, and the rest may walk into empty ground next door: with
//     seven divisions in Bucharest against three across the river nobody might, and the page said "nothing worth doing"
//     beside two open provinces;
//   - the troops shut in a town count when an attack thins the ring round it: four corps of five were sent on from Budapest,
//     and the five divisions inside broke out and cut off ten;
//   - the contract that was Italy's is a second share of the same oil to the player who sells it, and one notice a month
//     speaks of all his goods;
//   - the question of war says what his armies could take at once, or that they go up to the border first;
//   - help for a threatened province says who comes, and of an army that besieges a town only what the siege can spare
//     (July 1942, Belgrade besieged by Romania, the Yugoslavs before Ploiesti);
//   - the row of a besieged town of his names the attack that MOVE THE ARMY has ready against the army round it;
//   - one march ends no war where a town guard shuts the gates, and the siege that would says so.
// @ts-ignore the same
import { gunzipSync } from 'node:zlib';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it, vi } from 'vitest';

vi.hoisted(() => { (globalThis as { TC_FAR?: number }).TC_FAR = 1; });

import { aimView, layAim } from '../src/campaign/aims';
import { rowsOf, titleOf, yourGoods, yours, bargainsMonth } from '../src/campaign/bargains';
import { attacksNow } from '../src/campaign/goodattacks';
import { helpTo } from '../src/campaign/danger';
import { fights } from '../src/campaign/game';
import { guardFor, leftEmpty } from '../src/campaign/leftempty';
import { frontNow } from '../src/campaign/openground';
import { loadGame, saveGame } from '../src/campaign/save';
import { seatKeepers, seatLeftOpen } from '../src/campaign/seat';
import type { Corps, Game } from '../src/campaign/types';
import { bidsRow } from '../unreal/TheaterCommand/Rules/goods-page';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const SHIP: string[] = [];
const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const text = (name: string): string => gunzipSync(readFileSync(new URL(`./romania/${name}.save.gz`, import.meta.url))).toString() as string;
const war = (name: string): Game => loadGame(text(name))! as Game;
const at = (g: Game, name: string): number => g.regions.find((r) => r.name === name)!.id;
const his = (g: Game, name: string): Corps[] => g.corps.filter((c) => !c.dead && c.nat === 'ROM' && c.reg === at(g, name));
const divs = (cs: Corps[]): number => cs.reduce((n, c) => n + c.divs, 0);

describe("the capital's army, and empty ground next door", () => {
  it('lets the corps the city can spare walk in, and keeps the strongest at home', () => {
    const g = war('1941-03-war-on-bulgaria'), army = his(g, 'Bucharest'), front = frontNow(g);
    expect(divs(army)).toBe(7);
    // (Still true of all of them together: the city would lie open.)
    expect(seatLeftOpen(g, 'ROM', army, g.regions[at(g, 'Varna')])).not.toBeNull();
    const stay = seatKeepers(g, 'ROM', army);
    expect(stay.map((c) => c.divs)).toEqual([3]);
    expect(front.goals.map((x) => g.regions[x.to].name).sort()).toEqual(['Plovdiv', 'Varna']);
    const go = front.goals.flatMap((x) => x.go);
    expect(go.length).toBeGreaterThan(1);
    expect(go).not.toContain(stay[0].id);
  });
  it('keeps more of them the more stands near the city, and everyone where all are too few', () => {
    const g = war('1941-03-war-on-bulgaria'), army = his(g, 'Bucharest'), foe = g.corps.find((c) => !c.dead && c.nat === 'BUL' && c.reg === at(g, 'Sofia'))!;
    foe.divs = 10;
    expect(divs(seatKeepers(g, 'ROM', army))).toBeGreaterThanOrEqual(5);
    foe.divs = 40;
    expect(seatKeepers(g, 'ROM', army).length).toBe(army.filter(fights).length);
    expect(frontNow(g, undefined, true).goals.filter((x) => x.from === at(g, 'Bucharest'))).toEqual([]);
  });
});

describe('the ring round a besieged town', () => {
  it('is not left to one corps where more are shut in than that', () => {
    const g = war('1941-11-round-budapest'), ring = his(g, 'Budapest'), to = g.regions[at(g, 'Transdanubia')];
    const inside = divs((g.regions[at(g, 'Budapest')].garr ?? []).filter((c) => !c.dead));
    expect(inside).toBe(5);
    const four = ring.filter((c) => c.divs === 3).concat(ring.filter((c) => c.divs === 1).slice(0, 1)), left = leftEmpty(g, 'ROM', four, to).places[0];
    expect(left).toMatchObject({ region: at(g, 'Budapest'), siege: true, inside: 5 });
    expect(left.stay.length).toBe(1);
    const plan = guardFor(g, 'ROM', ring, to, undefined)!;
    expect(plan.go.length).toBeGreaterThan(0);
    const row = attacksNow(g).find((x) => x.at === to.id)!, stays = ring.filter((c) => !row.corps.includes(c.id));
    expect(divs(stays) * 1.2).toBeGreaterThanOrEqual(inside);
  });
  it('is said on the attack\'s card, with a guard to leave', () => {
    TC().load(text('1941-11-round-budapest'));
    TC().r2Ship(SHIP);
    const g = war('1941-11-round-budapest'), ring = his(g, 'Budapest');
    const card = TC().previewAttack(ring.slice(1).map((c) => c.id), at(g, 'Transdanubia')) as { empties: { red: boolean; text: string; label: string; guard: string } };
    expect(card.empties.text).toMatch(/leaves the lines round Budapest to .+ alone: the troops shut in there outweigh it and can break out\./);
    expect(card.empties.label).toBe('LEAVE A GUARD AT BUDAPEST');
    expect(card.empties.guard).toMatch(/would stay at Budapest to keep the siege\./);
  });
  it('raises no word where those who stay are enough', () => {
    const g = war('1941-11-round-budapest'), ring = his(g, 'Budapest'), to = g.regions[at(g, 'Transdanubia')];
    for (const c of g.regions[at(g, 'Budapest')].garr ?? []) c.divs = 0.4;
    expect(leftEmpty(g, 'ROM', ring.slice(0, 4), to).places.filter((p) => p.stay.length)).toEqual([]);
  });
});

describe('oil sold in two contracts', () => {
  it('is one good and its second share to the player who sells it', () => {
    const g = war('1941-06-before-hungary'), [first, second] = rowsOf(g).filter((r) => r.seller === 'ROM' && /oil/.test(r.name));
    expect([yours(first), yours(second)]).toEqual(['your Romanian oil', 'the second share of your Romanian oil']);
    expect([yourGoods(first), yourGoods(second)]).toEqual(['your Romanian oil', 'your Romanian oil']);
    expect(titleOf(second)).toBe('Romanian oil, second share');
  });
  it('waits for his answer in one notice, not two', () => {
    TC().start({ human: 'ROM', view: 'grand', seed: 321, world: true, quick: true, ship: SHIP });
    TC().r2Ship(SHIP);
    const g = loadGame((TC().save() as { text: string }).text)! as Game, rows = rowsOf(g).filter((r) => r.seller === 'ROM');
    for (const n of [1, 2]) { g.turn += n; for (const r of rows) { const h = (g.bargains!.rows as Record<string, { buyer: string | null; until: number; round?: unknown }>)[r.id]; if (n === 1 && h) { h.buyer = null; h.until = g.turn - 1; } } bargainsMonth(g); }
    const said = g.headlines.filter((h) => h.warn === 'Bids are waiting');
    expect(said.length).toBe(1);
    expect(said[0].text).toMatch(/for your Romanian oil, and .+ for the second share of your Romanian oil\. Nothing is sold until you choose a buyer, or nobody, for each\./);
    // (And the list counts goods, not shares: "bids wait for 2 of your goods".)
    expect(bidsRow(g)?.t).toBe('BIDS WAIT FOR YOUR ROMANIAN OIL');
  });
});

describe('the question of war', () => {
  const surprise = (on: string): string => (TC().warPlan(on) as { lines: string[] }).lines.find((l) => /urprise/.test(l)) ?? '';
  it('says what his armies could take at once, or that they go up first', () => {
    TC().load(text('1941-06-before-hungary'));
    TC().r2Ship(SHIP);
    expect(surprise('HUN')).toMatch(/Next month the bonus is gone\. From where your armies stand today no attack on it looks fair: send them up to its border first/);
    expect(surprise('YUG')).toMatch(/Your armies could attack at once at Belgrade, about \d+%\. Serbia lies open to your armies\.$/);
  });
});

describe('help for a threatened province', () => {
  it('is named by who comes, and leaves a siege as many as are shut in', () => {
    const g = war('1942-07-round-belgrade'), belgrade = g.regions[at(g, 'Belgrade')], ring = his(g, 'Belgrade'), to = at(g, 'Bessarabia');
    const h = helpTo(g, 'ROM', to, [to])!;
    expect(h).toMatchObject({ region: belgrade.id, name: '3rd Army from the siege of Belgrade' });
    const stay = ring.filter((c) => !h.corps.includes(c.id)), shutIn = (belgrade.garr ?? []).filter((c) => !c.dead && fights(c));
    expect(stay.reduce((n, c) => n + c.divs * c.str, 0)).toBeGreaterThanOrEqual(divs(shutIn));
    // (With more shut in than all of them weigh nobody leaves.)
    shutIn[0].divs = 12;
    expect(helpTo(g, 'ROM', to, [to])?.region).not.toBe(belgrade.id);
  });
  it('says so on its row, with what it would change', () => {
    TC().load(text('1942-07-round-belgrade'));
    TC().r2Ship(SHIP);
    TC().act('moves:help:' + at(war('1942-07-round-belgrade'), 'Budapest')); // (Budapest's comes before it on the page)
    const page = TC().page('moves') as { sections: { heading: string; rows: { title: string; lines: string[] }[] }[] }, rows = page.sections.find((s) => /^HELP FOR/.test(s.heading))!.rows;
    const row = rows.find((r) => /^Bessarabia/.test(r.title))!;
    expect(row.lines[1]).toMatch(/^3rd Army from the siege of Belgrade can come\. With it there the enemy would have a chance of about \d+%\.$/);
    const act = TC().act('moves:help:' + at(war('1942-07-round-belgrade'), 'Bessarabia')) as { note: string };
    expect(act.note).toBe('3rd Army from the siege of Belgrade is on the road to Bessarabia, there in about 2 months.');
  });
});

describe('what the list says of towns', () => {
  type Row = { k: string; t: string; tip: string };
  const list = (): Row[] => (TC().view() as { todo: Row[] }).todo;
  const rows = (head: RegExp): { title: string; lines: string[] }[] => (TC().page('moves') as { sections: { heading: string; rows: { title: string; lines: string[] }[] }[] }).sections.find((s) => head.test(s.heading))?.rows ?? [];
  it('names the attack ready against the army round a besieged town of his, while it can be ordered', () => {
    TC().load(text('1942-07-round-belgrade'));
    TC().r2Ship(SHIP);
    const row = list().find((r) => /^PLOIESTI/.test(r.t))!, chance = / {2}\u00B7 {2}about (\d+)%/.exec(rows(/^ATTACKS/).find((r) => /^Ploiesti/.test(r.title))!.title)![1];
    expect(row.tip).toContain(`Three corps of yours have a chance of about ${chance}% to drive off the army round it this month: ATTACK stands on MOVE THE ARMY.`);
    expect(row.tip).not.toMatch(/Nearest|Best help|Attack the army round it/);
    // (Its corps on the road elsewhere, the row speaks of the nearest help again.)
    const g = war('1942-07-round-belgrade');
    for (const c of g.corps) if (c.nat === 'ROM' && [at(g, 'Moldavia'), at(g, 'Bessarabia')].includes(c.reg)) c.ap = 0;
    TC().load(saveGame(g));
    TC().r2Ship(SHIP);
    expect(list().find((r) => /^PLOIESTI/.test(r.t))!.tip).toContain('Attack the army round it to raise the siege.');
  });
  it('promises no end of a war by one march where a town guard would shut the gates', () => {
    TC().load(text('1942-12-before-zagreb'));
    TC().r2Ship(SHIP);
    expect(list().filter((r) => / ENDS (THE|A) WAR/.test(r.t))).toEqual([]);
    expect(rows(/^TOWNS TO SURROUND/).find((r) => /^Zagreb/.test(r.title))!.lines[0]).toBe('Yugoslavia gives up the moment the town falls, and your war with Yugoslavia is over.');
  });
});

describe('a small country whose wars are won', () => {
  const words = (): string => (TC().page('goals') as { sections: { heading: string; text: string }[] }).sections.slice(-1)[0].text;
  it('is offered the next country it could beat, as a great power is', () => {
    const g = war('1943-01-all-beaten'), hers = (id: string): number => g.nations[id].capital;
    expect(['BUL', 'HUN', 'YUG'].map((id) => [g.nations[id].alive, g.regions[hers(id)].ctrl])).toEqual([[false, 'ROM'], [false, 'ROM'], [false, 'ROM']]);
    expect(aimView(g, 'ROM')).toMatchObject({ state: 'won', title: 'Take Zagreb' });
    expect(layAim(g, 'ROM')).toBe('Beat Slovakia');
    // (Not one that asks for a thing more, and not one that has beaten nobody.)
    const more = war('1943-01-all-beaten');
    more.regions[at(more, 'Ploiesti')].ctrl = 'BUL';
    expect(layAim(more, 'ROM')).not.toBe('Beat Slovakia');
    const none = war('1943-01-all-beaten');
    for (const id of ['BUL', 'HUN', 'YUG', 'POL']) none.regions[none.nations[id].capital].ctrl = 'GER';
    expect(layAim(none, 'ROM')).not.toBe('Beat Slovakia');
  });
  it('reads that no aim fits today where nobody is left it could beat, and what its campaign still asks', () => {
    const g = war('1943-01-all-beaten');
    g.flags[`aim:no:${g.nations.SVK.capital}`] = 1;
    expect(layAim(g, 'ROM')).toBeNull();
    TC().load(saveGame(g));
    TC().r2Ship(SHIP);
    expect(words()).toMatch(/\nWon\. No other aim fits your position today; the next is set in the month one does\. Your long campaign asks only that you keep what you hold: it is decided when January 1946 opens\. Eight aims won so far\.$/);
  });
});
