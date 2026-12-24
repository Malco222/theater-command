// The Pacific playtest of 24 December 2026, round 2, group 1: "orders by sea that say nothing, and the fleet page".
// Each mend is words shown only, read here as a player reads them on a whole-world war through the 3D game's bridge
// (TC), each sentence asserted whole:
//   1. a ship order says what was done (TC.ship's `said`, as TC.rail's): who went, who stayed and why, and a plain
//      refusal for room names who holds it, allies counted (in TC.bySeaWhy too); the order itself is given as before;
//   3. a fleet's page says how to station it elsewhere, says why no sea is offered, does not say "it waits in harbour"
//      over a head that has it at sea, and tells the navy desk's month only where it names that fleet;
//   4. a small garrison at its ceiling says it is small by design (unitcards.ts whyNoRefill);
//   5. the rebase page's head counts its second list too.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { addCorps, allied, createGame, men, placeName, placed, removeCorps } from '../src/campaign/game';
import { setDesk } from '../src/campaign/depth';
import { islandOf } from '../src/campaign/islands';
import { forgetMarch } from '../src/campaign/marches';
import { crossingRisk, sailWay, whyNotShip } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, orderShip, staffRunsDesk, stepAI } from '../src/campaign/turn';
import { setRefill, whyNoRefill } from '../src/campaign/unitcards';
import type { Corps, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
/** A whole-world war with a player, at his first month (seed 3), as tests/far-island-room-r2-live.test.ts starts one. */
function war(human: string): Game {
  const g = startOpen(createGame(3, human));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  return g;
}
/** A corps of infantry put down for the test, with its month in hand. */
function corps(g: Game, nat: string, name: string, at: Region, divs = 1, str = 1): Corps {
  const c = addCorps(g, nat, name, 'inf', divs, at.id, {});
  c.str = str;
  c.ap = c.apMax;
  return c;
}
const clear = (g: Game, r: Region): void => { for (const u of [...r.units, ...(r.garr ?? [])]) removeCorps(g, u); };
/** What the board printed, for the report: one line a sentence. */
const say = (board: string, line: string): void => { (globalThis as unknown as { process: { stderr: { write: (s: string) => void } } }).process.stderr.write(`\nLIVE ${board} | ${line}`); };
type Page = { ok: boolean; headline: string; note: string; sections: { heading: string; text: string; rows: unknown[] }[] };
const section = (p: Page, heading: string): { text: string; rows: unknown[] } => p.sections.find((x) => x.heading === heading) ?? { text: '', rows: [] };

describe('mend 1: a ship order says what was done', () => {
  it('names who went and who stayed, with who holds the room, and gives the order as it always did', () => {
    const g = war('UK');
    const from = g.byName['Hampshire'];
    const a = corps(g, 'UK', 'First (a test row)', from), b = corps(g, 'UK', 'Second (a test row)', from);
    // (A British port the two can sail to this month, on ground that is no island of the table: five corps is its room.)
    const to = g.regions.find((r) => r.port && r.ctrl === 'UK' && r.id !== from.id && !islandOf(g, r) && crossingRisk(g, 'UK', sailWay(g, 'UK', from, r) ?? []) === 0 && whyNotShip(g, a, r) === null)!;
    expect(to).toBeTruthy();
    clear(g, to);
    expect(allied(g, 'FRA', 'UK')).toBe(true);
    for (let k = 1; k <= 2; k++) corps(g, 'FRA', `French ${k} (a test row)`, to).ap = 0;
    for (let k = 1; k <= 2; k++) corps(g, 'UK', `British ${k} (a test row)`, to).ap = 0;
    expect(placed(g, to, 'UK').length).toBe(4);
    const text = saveGame(g);
    // (The same order given by the rules alone, as the bridge gave it before it spoke: the war must come out the same.)
    const twin = loadGame(text)!;
    for (const id of [a.id, b.id]) { const c = twin.corps.find((x) => x.id === id)!; if (orderShip(twin, c, to.id)) forgetMarch(twin, [c.id]); }
    TC().load(text);
    const out = TC().ship([a.id, b.id], to.id) as { moved: { id: number }[]; said: string };
    const full = `${to.name} has no room for another corps: 2 French corps and 3 of yours are there.`;
    say('ship, two sent, room for one', out.said);
    expect(out.moved.map((m) => m.id)).toEqual([a.id]);
    expect(out.said).toBe(`First (a test row) goes to ${placeName(to.name)} by sea: there this month, the whole month spent. Second (a test row) stays behind. ${full}`);
    // (All of the war but what the bridge's own load and view write whoever gives the order: the air campaigns' switch
    // with its line of news, and what the player's side has sighted.)
    const war0 = (text0: string): Record<string, unknown> => {
      const o = JSON.parse(text0) as { flags: Record<string, unknown>; headlines: { text: string }[] } & Record<string, unknown>;
      for (const k of Object.keys(o.flags)) if (/^(ac|sight:\d+)$/.test(k)) delete o.flags[k];
      o.headlines = o.headlines.filter((h) => !h.text.startsWith('Air campaigns are flown in this war'));
      return o;
    };
    const mine = war0(TC().save().text), theirs = war0(saveGame(twin));
    for (const k of new Set([...Object.keys(mine), ...Object.keys(theirs)])) expect(JSON.stringify(mine[k]), k).toBe(JSON.stringify(theirs[k]));
    // (Asked again alone: nothing moves, the reason is the whole answer, the pointer says the same, and the war is untouched.)
    const before = TC().save().text;
    const again = TC().ship([b.id], to.id) as { moved: unknown[]; said: string };
    say('ship, refused', again.said);
    expect(again.moved).toEqual([]);
    expect(again.said).toBe(full);
    expect((TC().bySeaWhy([b.id], to.id) as { why: string }).why).toBe(full);
    expect(TC().save().text).toBe(before);
  }, 600000);

  it('says what the crossing cost where the enemy hunts the seas on the way', () => {
    const g = war('UK');
    const from = g.byName['Hampshire'];
    const a = corps(g, 'UK', 'First (a test row)', from, 2);
    const risky = (r: Region): number => crossingRisk(g, 'UK', sailWay(g, 'UK', from, r) ?? []);
    const open = g.regions.filter((r) => r.port && allied(g, 'UK', r.ctrl) && r.id !== from.id && whyNotShip(g, a, r) === null);
    let to = open.find((r) => risky(r) > 0);
    if (!to) {
      // (No raider is out on any way yet: one German fleet is put to sea on the way to the first port, for the test.)
      const way = sailWay(g, 'UK', from, open[0])!;
      const f = g.fleets.find((x) => x.nat === 'GER' && x.ships.ss > 0)!;
      f.zone = way[way.length - 1]; f.stance = 'raid';
      to = open.find((r) => risky(r) > 0 && whyNotShip(g, a, r) === null);
    }
    expect(to).toBeTruthy();
    clear(g, to!);
    const was = men(a);
    TC().load(saveGame(g));
    const out = TC().ship([a.id], to!.id) as { moved: unknown[]; said: string; view: { corps: { id: number; men: number }[] } };
    const now = out.view.corps.find((c) => c.id === a.id)!.men;
    say('ship, a crossing the enemy hunts', out.said);
    expect(out.moved.length).toBe(1);
    expect(was - now).toBeGreaterThan(0);
    expect(out.said).toBe(`First (a test row) goes to ${placeName(to!.name)} by sea: there this month, the whole month spent. It lost ${(was - now).toLocaleString('en-US')} men to enemy ships and aircraft on the crossing.`);
  }, 600000);

  it('a right-click by land on a place across the water names BY SEA, or why no ship goes there', () => {
    // (The Mac's pictures, 24 December 2026: a right-click on Wake said "They cannot get there this month" and no more.)
    const g = war('UK');
    const from = g.byName['Hampshire'], a = corps(g, 'UK', 'First (a test row)', from);
    const none = (to: Region): string => (TC().approach([a.id], to.id) as { ok: boolean; none: string }).none;
    const kept = (to: Region): string => (TC().marchPlan([a.id], to.id) as { line: string }).line;
    const byLand = new Set([from.id]);
    for (const q = [from.id]; q.length;) for (const j of g.regions[q.pop()!].nb) if (!byLand.has(j)) { byLand.add(j); q.push(j); }
    // a friendly port the ships can take it to this month, across the water
    const port = g.regions.find((r) => r.port && r.ctrl === 'UK' && !byLand.has(r.id) && whyNotShip(g, a, r) === null)!;
    // Germany's shore, which it may land on or not: the sentence is the ships' own
    const shore = g.regions.find((r) => r.ctrl === 'GER' && r.seas.length && !byLand.has(r.id))!;
    const inland = g.regions.find((r) => r.ctrl === 'GER' && !r.seas.length && !byLand.has(r.id))!;
    // and a place of his own he can walk to, however far: nothing is said of ships
    const road = g.regions.find((r) => r.ctrl === 'UK' && r.id !== from.id && byLand.has(r.id) && !from.nb.includes(r.id))!;
    TC().load(saveGame(g));
    expect(none(port)).toBe(`${port.name} lies across the water. Press BY SEA on the army's card, then right-click ${port.name} again.`);
    const why = (TC().bySeaWhy([a.id], shore.id) as { why: string }).why;
    say('an enemy shore', none(shore));
    expect(none(shore)).toBe(why ? `Only ships can take this army to ${shore.name}. ${why}` : `${shore.name} lies across the water. Press BY SEA on the army's card, then right-click ${shore.name} again.`);
    expect(none(inland)).toBe(`${inland.name} lies across the water and has no coast of its own: land an army on the coast first, then march inland.`);
    expect(none(road)).toBe('');
    // a country at peace is no place to send ships: the old answer stands
    const calm = g.regions.find((r) => r.ctrl === 'SWE' && r.seas.length)!;
    expect(none(calm)).toBe('');
    // the army's month spent: next month, by sea. (Since the campaign's fifth round of 24 December 2026 the same
    // right-click IS the order, src/campaign/seamarch.ts, so the line says how it will sail and no longer how to ask.)
    a.ap = 0;
    TC().load(saveGame(g));
    expect(kept(port)).toBe(`By ship from ${from.name} to ${port.name} next month: about a month.`);
    expect(kept(road)).not.toMatch(/BY SEA/);
  });

  it('the 3D game reads the answer and shows it (C++ rows, NOT COMPILED where they were written)', () => {
    // (The update manager's read of 24 December 2026: nothing on the C++ side read `said`, so the answer was written
    // and never shown.) The session hands it to the order's caller, who shows it in the place of the one fixed line
    // "No corps could sail" and after an order that went in part.
    const dir = 'unreal/TheaterCommand/Source/TheaterCommand/Campaign/';
    expect(readFileSync(`${dir}CampaignSession.h`, 'utf8') as string).toContain('TArray<FCorpsMove> Ship(const TArray<int32>& CorpsIds, int32 RegionId, FString* OutSaid = nullptr);');
    const session = readFileSync(`${dir}CampaignSession.cpp`, 'utf8') as string;
    expect(session).toContain('TArray<FCorpsMove> FCampaignSession::Ship(const TArray<int32>& CorpsIds, int32 RegionId, FString* OutSaid)');
    expect(session).toContain('Object->TryGetStringField(TEXT("said"), *OutSaid);');
    const hand = readFileSync(`${dir}CampaignPlayerController.cpp`, 'utf8') as string;
    expect(hand).toContain('const TArray<FCorpsMove> Convoys = Session->Ship(PickedCorps, RegionId, &ShipSaid);');
    expect(hand).toContain('Notify(ShipSaid.IsEmpty() ? FString(TEXT("No corps could sail: there is no room there, or no shipping left this month.")) : ShipSaid, ShipSaid.IsEmpty() ? 5.0 : 9.0);');
    expect(hand).toContain('Notify(ShipSaid, 9.0);');
  });

  it("an island's room is said in the island's own sentence: three divisions for Kwajalein", () => {
    const g = war('JAP');
    const from = g.byName['Okinawa'], kw = g.byName['Kwajalein'];
    clear(g, kw);
    const big = corps(g, 'JAP', 'Three divisions (a test row)', from, 3);
    TC().load(saveGame(g));
    const out = TC().ship([big.id], kw.id) as { moved: unknown[]; said: string };
    say('ship, three divisions for Kwajalein', out.said);
    expect(out.moved).toEqual([]);
    expect(out.said).toBe((TC().bySeaWhy([big.id], kw.id) as { why: string }).why);
    expect(out.said).toMatch(/^Kwajalein has room for /);
  }, 600000);
});

describe('mends 3, 4 and 5: the fleet page, the small garrison and the rebase page', () => {
  let usa: Game | null = null;
  const america = (): Game => loadGame(saveGame(usa ??= war('USA')))!;

  it('3: a fleet page at peace says how to station the fleet elsewhere, and why no sea is offered', () => {
    const g = america();
    const f = g.fleets.find((x) => x.nat === 'USA' && x.stance === 'port')!;
    TC().load(saveGame(g));
    const p = TC().page(`fleet:${f.id}`) as Page;
    say('fleet page at peace, note', p.note);
    say('fleet page at peace, SEAS IN ITS REACH', section(p, 'SEAS IN ITS REACH').text);
    expect(p.note).toContain(' A fleet reaches three seas from its base, and can be given one order a month. To station it elsewhere, take it in hand on the map and press a harbour of yours.');
    expect(section(p, 'SEAS IN ITS REACH').text).toBe('The country is at peace: no fleet is sent to sea. It can still change its harbour.');
  }, 600000);

  it("3: the admirals' reason that left a fleet in harbour is not said over a fleet at sea, and another fleet's news is not told on this one's page", () => {
    const g = america();
    setDesk(g, 'navy', true);
    expect(staffRunsDesk(g, 'navy')).toBe(true);
    g.flags.fleetWhy = 1;
    const [f, other] = g.fleets.filter((x) => x.nat === 'USA');
    const why = 'Nothing in its reach is worth the risk this month, so it waits in harbour.';
    f.why = [g.turn, why]; other.why = [g.turn, why];
    delete f.ordered; delete other.ordered;
    // (The first is at sea, as a later order of the month left it; the second lies in harbour as its reason says.)
    f.stance = 'patrol'; f.zone = g.regions[f.base].seas[0];
    other.stance = 'port';
    g.headlines.push({ turn: g.turn, week: 0, kind: 'info', nat: 'USA', desk: 'navy', text: `Your admirals sent the ${f.name} into the North Pacific.` });
    TC().load(saveGame(g));
    const at = TC().page(`fleet:${f.id}`) as Page, in_ = TC().page(`fleet:${other.id}`) as Page;
    say('fleet at sea, head', at.headline); say('fleet at sea, note', at.note);
    say('fleet in harbour, head', in_.headline); say('fleet in harbour, note', in_.note);
    expect(at.headline).toMatch(/^Patrolling /);
    expect(at.note).not.toContain('waits in harbour');
    expect(at.note).toContain(`Your admirals sent the ${f.name} into the North Pacific. What you order here by hand still goes out.`);
    expect(in_.note).toContain('Your admirals: nothing in its reach is worth the risk this month, so it waits in harbour.');
    expect(in_.note).not.toContain(`Your admirals sent the ${f.name}`);
    expect(in_.note).toMatch(/^Your admirals run the navy[^.]*\. What you order here by hand still goes out\./);
  }, 600000);

  it('4: the Guam garrison, 750 men at its ceiling, says it is small by design; a whole corps says what it said', () => {
    const g = america();
    // (Replacements from the card, an Options switch of release 2: on, as the Play build has it.)
    setRefill(g, true);
    const guam = g.corps.find((c) => c.name === 'Guam garrison')!;
    const whole = corps(g, 'USA', 'Whole (a test row)', g.byName['New York']);
    say('refill, Guam garrison', `${men(guam)} men: ${whyNoRefill(g, guam)}`);
    expect(men(guam)).toBe(750);
    expect(whyNoRefill(g, guam)).toBe('It is a small garrison by design: 750 men is its full strength.');
    expect(whyNoRefill(g, whole)).toBe('It is at full strength.');
    TC().load(saveGame(g));
    expect((TC().view() as { corps: { id: number; refillWhy: string }[] }).corps.find((c) => c.id === guam.id)!.refillWhy).toBe('It is a small garrison by design: 750 men is its full strength.');
  }, 600000);

  it("5: the rebase page's head counts the fields of its second list too", () => {
    const g = america();
    TC().load(saveGame(g));
    let two = 0;
    for (const x of g.airFleets.filter((a) => a.nat === 'USA')) {
      const p = TC().page(`rebase:${x.id}`) as Page;
      // (A carrier's wing has a page of its own, ASHORE: the fields on the shore where its fleet is.)
      if (!p.ok || !/it could move to/.test(p.headline)) continue;
      const first = p.sections[0]?.rows.length ?? 0, second = p.sections[1];
      const head = `${first} airfield${first === 1 ? '' : 's'} it could move to, nearest first`;
      if (!second) { expect(p.headline).toBe(head); continue; }
      if (!two++) say('rebase page', `${x.name}: ${p.headline} (${p.sections.map((s) => `${s.heading} ${s.rows.length}`).join('; ')})`);
      expect(p.headline).toBe(`${head}, and ${second.rows.length} ${second.heading === 'FARTHER, BY STAGES' ? 'farther off by stages' : 'more across the ocean by sea'}`);
    }
    expect(two).toBeGreaterThan(0);
  }, 600000);
});
