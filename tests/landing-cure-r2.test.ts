// The island playtest of 25 December 2026, find 1: "Ashore, then cut off" meant lost within a month, and the landing
// card did not say so; what keeps the force fed stood some thirty lines down ("Your strength off the Kuriles: 0 ... 111
// would keep it open"). The card now says, under its headline, how long the corps that would sail hold out on any
// shore (not only on an island of its own), the strength that keeps the sea behind the beach open, what the player
// has there, and which of his own fleets could be there this month. Words only: no rule and no staff reads them, and
// the tests say so where they can.
import { vi } from 'vitest';
// (the saves are of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { monthsUnfed } from '../src/campaign/game';
import { fleetPower, fleetReach, planLanding } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Corps, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
// (the 3D game sets these three before it loads the rules, CampaignSession.cpp)
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; flags.TC_HOLD_ORDER = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; delete flags.TC_HOLD_ORDER; });
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const DIR = '../unreal/TheaterCommand/Tools/pacific_run/';
const SRC = '../unreal/TheaterCommand/Source/TheaterCommand/';
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
const SHIP: string[] = [];
for (const m of read(`${SRC}Release2Ship.cpp`).matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
/** One of the Pacific's saved wars of America, loaded as the 3D game loads it. */
function load(name: string): Game {
  TC().load(gunzipSync(readFileSync(new URL(`${DIR}saves/${name}.json.gz`, import.meta.url))).toString());
  TC().r2Ship(SHIP);
  return loadGame(TC().save().text)!;
}
interface Card { ok: boolean; verdict: string; tone: string; under: string; underTone: string; lines: string[] }
/** The field corps at Wake (an army and its engineers in both saves), and the card of their landing at `to`. */
const atWake = (g: Game): Corps[] => g.corps.filter((c) => c.nat === 'USA' && !c.dead && c.kind !== 'fort' && c.reg === g.byName.Wake.id).slice(0, 3);
const card = (g: Game, to: string): Card => TC().landingPlan(atWake(g).map((c) => c.id), g.byName[to].id) as Card;
const STAY = 'and keep it there while the force is ashore.';

describe('the landing card says under its headline what keeps a force ashore fed', () => {
  it('a shore that is no island of its own: how long the force holds out, the strength that keeps the sea open, and that no fleet can be there', () => {
    const g = load('usa-1942-09-coast-watch');
    expect(g.byName.Aomori.nb.length).toBeGreaterThan(0);
    const c = card(g, 'Aomori');
    expect([c.ok, c.verdict, c.tone]).toEqual([true, 'Ashore, then cut off', 'red']);
    const under = c.under.split('\n');
    expect(under[0]).toBe('The force can land, but the enemy can close the Honshu Coast behind it. Cut off from its supplies, it can hold out for about three months on what it carries, this month counted: until November ends.');
    expect(under[1]).toBe('What keeps it fed: strength of 103 off Honshu, as far as is known. You have 35 there. None of your fleets can reach that sea this month.');
    // The figures are the card's own, from the line that stood far down it and still does.
    expect(c.lines.find((l) => l.includes('Your strength off Honshu: 35'))).toContain('103 would keep it open');
    expect(c.lines.find((l) => l.includes('The sea behind the beach'))).toContain('can be closed (the force ashore would be cut off from its supplies, and can hold out for about three months on what it carries)');
    // And no fleet of his reaches that sea, as the sentence says.
    const sea = g.byName.Aomori.seas;
    expect(g.fleets.filter((f) => f.nat === 'USA' && f.stance !== 'passage' && fleetReach(g, f).some((z) => sea.includes(z)) && under[0].includes(g.seas[fleetReach(g, f).find((z) => sea.includes(z))!].name)).length).toBe(0);
  }, 300000);

  it('the months are those of the corps that would sail, on any shore: a worn force is told so, and what a rest would add', () => {
    const g = load('usa-1942-09-coast-watch');
    const cs = atWake(g), to = g.byName.Aomori;
    const fresh = planLanding(g, cs, to);
    expect([fresh.hold!.island, fresh.hold!.months, fresh.hold!.rested]).toEqual([false, 3, undefined]);
    for (const c of cs) c.org = 0.5;
    const worn = planLanding(g, cs, to);
    expect(worn.hold!.months).toBeLessThan(3);
    expect(worn.hold!.months).toBe(monthsUnfed(0.5 - 0.3 * worn.risk - (worn.assess ? 0.1 + 0.08 / Math.max(worn.assess.odds, 0.25) : 0)));
    expect(worn.hold!.rested).toBe(3);
    const n = worn.hold!.months === 1 ? 'a month' : 'two months';
    expect(worn.hold!.lines.find((l) => l.label === 'The sea behind the beach')!.effect).toBe(`the force ashore would be cut off from its supplies, and can hold out for about ${n} on what it carries`);
    // Nothing of the rule's own answer moved: the same sea, as open or shut as before, the same strength needed.
    expect([worn.hold!.sea, worn.hold!.open, worn.hold!.need, worn.risk]).toEqual([fresh.hold!.sea, fresh.hold!.open, fresh.hold!.need, fresh.risk]);
    // The card says it of the worn corps, the month named and the rest offered.
    TC().load(saveGame(g));
    const c = TC().landingPlan(cs.map((x) => x.id), to.id) as Card;
    expect(c.under.split('\n')[0]).toBe(`The force can land, but the enemy can close the Honshu Coast behind it. Cut off from its supplies, it can hold out for about ${n} on what it carries, this month counted: until ${worn.hold!.months === 1 ? 'September' : 'October'} ends, or about three if it rests before it sails.`);
  }, 300000);

  it('an island of its own keeps its headline and its months, and names a fleet that could hold the sea, but none that covers the crossing itself', () => {
    const g = load('usa-1943-06-carriers-wait');
    expect(g.byName.Kwajalein.nb.length).toBe(0);
    const c = card(g, 'Kwajalein');
    expect([c.ok, c.verdict, c.tone]).toEqual([true, 'Ashore, but on its own', 'amber']);
    const under = c.under.split('\n');
    expect(under[0]).toBe('The force can take Kwajalein, but the enemy can close the Marshall Waters behind it. Cut off, it can hold out for about three months on what it carries, this month counted: until August ends.');
    expect(under[1]).toBe(`What keeps it fed: strength of 9 off the Marshalls, as far as is known. You have none there. The Pacific Fleet (worth 257) can be there this month: send it first, ${STAY}`);
    // Two fleets can reach that sea this month and each is more than the 9 alone. The Pacific Carrier Fleet is not
    // named: it is at sea off Wake Island, on the crossing itself, and is what keeps those waters open to the troopships.
    const sea = g.seas.findIndex((z) => z.name === 'Marshall Waters');
    const near = g.fleets.filter((f) => f.nat === 'USA' && f.stance !== 'passage' && fleetReach(g, f).includes(sea)).map((f) => ({ f, p: fleetPower(g, f) })).filter((x) => x.p > 9).sort((a, b) => a.p - b.p);
    expect(near.map((x) => [x.f.name, Math.round(x.p)])).toEqual([['Pacific Carrier Fleet', 47], ['Pacific Fleet', 257]]);
    const plan = planLanding(g, atWake(g), g.byName.Kwajalein);
    expect(plan.path).toContain(near[0].f.zone);
    expect(near[0].f.stance).not.toBe('port');
    expect(plan.path).not.toContain(near[1].f.zone);
  }, 300000);

  it('the fleet that covers the crossing, sent on, would leave the landing no way over: which is why it is not named', () => {
    const g = load('usa-1943-06-carriers-wait');
    const sea = g.seas.findIndex((z) => z.name === 'Marshall Waters');
    const fleet = g.fleets.find((f) => f.nat === 'USA' && f.name === 'Pacific Carrier Fleet')!;
    expect((TC().act(`fleet:${fleet.id}:${sea}:patrol`) as { ok: boolean }).ok).toBe(true);
    const after = loadGame(TC().save().text)!;
    const c = TC().landingPlan(atWake(after).map((x) => x.id), after.byName.Kwajalein.id) as Card & { why: string };
    expect(c.ok).toBe(false);
    expect(c.why).toContain('The waters off Wake Island are closed to your troopships');
  }, 300000);

  it('a fleet sent there first takes the warning away, as the sentence promised', () => {
    const g = load('usa-1943-06-carriers-wait');
    const sea = g.seas.findIndex((z) => z.name === 'Marshall Waters');
    const fleet = g.fleets.find((f) => f.nat === 'USA' && f.name === 'Pacific Fleet')!;
    const did = TC().act(`fleet:${fleet.id}:${sea}:patrol`) as { ok: boolean };
    expect(did.ok).toBe(true);
    const after = loadGame(TC().save().text)!;
    expect(after.fleets.find((f) => f.id === fleet.id)!.zone).toBe(sea);
    const c = TC().landingPlan(atWake(after).map((x) => x.id), after.byName.Kwajalein.id) as Card;
    expect([c.ok, (c as unknown as { why: string }).why]).toEqual([true, '']);
    expect(c.verdict).not.toBe('Ashore, but on its own');
    expect(c.under).not.toContain('What keeps it fed');
    expect(c.lines.find((l) => l.includes('The sea behind the beach'))).toMatch(/stays open|contested/);
  }, 300000);

  it('a second warning under another headline stays one short sentence, with the months and no list of fleets', () => {
    const bridge = read('../unreal/TheaterCommand/Rules/campaign-bridge.ts');
    expect(bridge).toContain('also: `And a force that did get ashore could be cut off: the enemy can close the ${seaBehind} behind it, and it would hold out for about ${lasts}.`');
    // (the cure is said once, with the headline it belongs to)
    expect(bridge.match(/\$\{months\}\.\$\{fed\}/g)).toHaveLength(2);
  });
});

// The replay of the mended peace, 26 December 2026, find 3: "The landing at Seoul has succeeded: the troops are ashore"
// while its town still held; the province stayed the enemy's and the corps was gone a month later.
describe('the notice once the troops are ashore', () => {
  const land = (to: string): { g: Game; r: { ok: boolean; taken: boolean; note: string } } => {
    const g = load('usa-1943-06-carriers-wait');
    const r = TC().landOn(atWake(g).map((c) => c.id), g.byName[to].id) as { ok: boolean; taken: boolean; note: string };
    return { g: loadGame(TC().save().text)!, r };
  };

  it('beside a town that still holds: under siege, and the harbour not his until it falls', () => {
    const { g, r } = land('Yokohama');
    expect(r.ok).toBe(true);
    expect(g.byName.Yokohama.ctrl).toBe('JAP');
    expect(g.corps.some((c) => c.nat === 'USA' && !c.dead && c.reg === g.byName.Yokohama.id)).toBe(true);
    expect(r.note).toMatch(/^The troops are ashore at Yokohama, but the town still holds: it is under siege, and its harbour is not yours until it falls\. [\d,]+ men were lost on the crossing\.$/);
    expect(r.note).not.toContain('succeeded');
  }, 300000);

  it('on ground that is his from the day he lands: it has succeeded, as before', () => {
    const { g, r } = land('Aomori');
    expect(r.ok).toBe(true);
    expect(g.byName.Aomori.ctrl).toBe('USA');
    expect(r.note).toMatch(/^The landing at Aomori has succeeded: the troops are ashore\. [\d,]+ men were lost on the crossing\.$/);
  }, 300000);
});
