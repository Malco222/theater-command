// The OIL page's mends of 25 December 2026, from the Pacific playtest of Grounded aircraft burn less (the playtester's
// Japan of April 1943, two months of oil left): the headline did not move when five air groups stood down ("name the
// month the depots run dry"), the bigger saving on the page had no press ("four fleet orders do it"), and the amber row
// of the stood-down groups came back every month ("give it one that puts back the groups it names"). Asked of the rules
// on the saved game of the rule's picture steps, loaded as the 3D game loads it.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { backNearFight, groundRow, restingMissed } from '../src/campaign/groundstaff';
import { stores } from '../src/campaign/resources';
import { dryHelps, dryLasts, dryStands, dryTurn, fleetsAtSea } from '../src/campaign/runningdry';
import { restRipens } from '../src/campaign/grounded';
import { loadGame, saveGame } from '../src/campaign/save';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
// (the 3D game sets these three before it loads the rules, CampaignSession.cpp)
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; flags.TC_HOLD_ORDER = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; delete flags.TC_HOLD_ORDER; });
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
const SHIP: string[] = [];
for (const m of read('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
function load(): void {
  TC().load(gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/pacific_run/saves/jap-1943-04-oil-is-short.json.gz', import.meta.url))).toString());
  TC().r2Ship(SHIP);
}
const game = () => loadGame(TC().save().text)!;
interface Row { k: string; t: string; tip: string; tone?: number }
interface Entry { title: string; lines: string[]; buttons: { label: string; act: string; ok: boolean; tip?: string }[] }
interface Page { headline: string; note: string; sections: { heading: string; text: string; rows: Entry[] }[] }
const page = (): Page => TC().page('oil') as Page;
const can = (): Entry[] => page().sections.find((s) => s.heading === 'WHAT YOU CAN DO')!.rows;
const fleets = (): Entry[] => page().sections.find((s) => s.heading === 'YOUR FLEETS AT SEA')?.rows ?? [];
const list = (): Row[] => TC().view().todo as Row[];

describe('the headline says how long the oil lasts to a tenth of a month, and names the month it is gone', () => {
  it('counts the reckonings the stock still covers: 2.3 months in April is gone in July', () => {
    load();
    const g = game(), b = stores(g, 'JAP')!.oil;
    expect(TC().view().date).toBe('April 1943');
    expect(b.months).toBeGreaterThan(2.25); expect(b.months).toBeLessThan(2.35);
    expect(dryLasts(b, g.turn)).toBe('Enough for 2.3 months at this rate: empty in July');
    expect(page().headline).toBe(dryLasts(b, g.turn));
    // the stock pays May and June in full and is short in July: the third reckoning from here
    expect(dryTurn(b, g.turn)).toBe(g.turn + 3);
    const at = (months: number): string => dryLasts({ ...b, months }, g.turn);
    expect(at(0.4)).toBe('The depots do not last past this month: empty in May');
    expect(at(1.04)).toBe('Enough for 1 month at this rate: empty in June');
    expect(at(2)).toBe('Enough for 2 months at this rate: empty in June');
    expect(at(2.9)).toBe('Enough for 2.9 months at this rate: empty in July');
    // another year is said with its year
    expect(at(9.2)).toBe('Enough for 9.2 months at this rate: empty in February 1944');
    // a stock that is steady or growing has no such line
    expect(at(Infinity)).toBe('');
    expect(dryTurn({ ...b, months: Infinity }, g.turn)).toBeNull();
  });

  it('the line under it counts the same way: the whole months the depots still last', () => {
    load();
    const g = game(), b = stores(g, 'JAP')!.oil;
    expect(dryStands(b, 2).startsWith('At this rate the oil depots last 2 more months: ')).toBe(true);
    expect(dryStands({ ...b, months: 1.7 }, 2).startsWith('At this rate the oil depots last 1 more month: ')).toBe(true);
    expect(dryStands({ ...b, months: 0.4 }, 2).startsWith('At this rate the oil depots do not last past this month: ')).toBe(true);
    expect(page().note.split('\n')[0]).toBe(dryStands(b, 2));
  });

  it('standing the quiet groups down moves it, where a whole number of months stood still', () => {
    load();
    expect(page().headline).toBe('Enough for 2.3 months at this rate: empty in July');
    expect(list().find((r) => r.k === 'page:oil')!.t).toBe('OIL RUNS OUT IN 2 MONTHS');
    expect((TC().act('ground:down') as { ok: boolean }).ok).toBe(true);
    // (26 December 2026, the rest counts from the month after the order: this month's oil is still taken in full)
    expect(page().headline).toBe('Enough for 2.3 months at this rate: empty in July');
    // the same depots once his next month has opened and its oil is counted
    const next = game();
    restRipens(next, 'JAP');
    TC().load(saveGame(next));
    expect(page().headline).toBe('Enough for 2.9 months at this rate: empty in July');
    // (the row's title counts whole months and stands as it stood: the page is where the saving shows)
    expect(list().find((r) => r.k === 'page:oil')!.t).toBe('OIL RUNS OUT IN 2 MONTHS');
  });
});

describe('each fleet at sea has its own order on the page', () => {
  it('what the fleets would save in harbour ranks with the other gains, and each fleet says what it is doing', () => {
    load();
    const g = game(), v = stores(g, 'JAP')!, helps = dryHelps(g, 'JAP', v, 'oil');
    const ships = helps.find((h) => h.fleets)!;
    expect([helps.indexOf(ships), ships.drain, Math.round(ships.gain * 10) / 10]).toEqual([1, undefined, 2.7]);
    const sea = fleetsAtSea(g, 'JAP');
    expect(sea.map((x) => [x.name, x.port, Math.round(x.now * 10) / 10, Math.round(x.harbour * 10) / 10, x.can])).toEqual([
      ['2nd Fleet', 'Palembang', 1.9, 0.5, true], ['3rd Fleet', 'Mako', 1.2, 0.3, true], ['4th Fleet', 'Guam', 0.8, 0.2, true], ['China Area Fleet', 'Shanghai', 0.3, 0.1, true],
    ]);
    // the one that would save the most stands first, and together they save what the entry above them says. (A fleet's
    // own figure also holds its submarines that lie at the base, which the books count with the ships in harbour.)
    const out = v.oil.spend.find((l) => l.key === 'sea')!.amount;
    // (26 December 2026: less what the lanes would lose with all of them in, so the row promises no more than he gets)
    expect(sea.reduce((n, x) => n + x.now - x.harbour, 0)).toBeCloseTo(out * 0.75, 6);
    expect(sea.reduce((n, x) => n + x.saves, 0) - ships.gain).toBeGreaterThanOrEqual(0);
    expect(sea.reduce((n, x) => n + x.saves, 0) - ships.gain).toBeLessThan(0.3);
    expect(ships.gain).toBeLessThan(out * 0.75);
    expect(sea.reduce((n, x) => n + x.now, 0)).toBeGreaterThanOrEqual(out);
    // (the playtest of the mended page, 25 December 2026: each says what his lanes would lose with it in, counted as the books count it)
    for (const x of sea) expect(x.text).toMatch(/^Escorting the southern (oil )?lane .*, from \w+\. In harbour it would burn [\d.]+ a month, [\d.]+ less\. (Without it your lanes would bring [\d.]+ a month less oil as things stand, so it would save [\d.]+ in all|As things stand that lane would lose next to nothing without it)\.$/);
    expect(sea.map((x) => x.text.replace(/^.* less\. /, ''))).toEqual([
      'Without it your lanes would bring 0.2 a month less oil as things stand, so it would save 1.3 in all.',
      'Without it your lanes would bring 0.1 a month less oil as things stand, so it would save 0.8 in all.',
      'As things stand that lane would lose next to nothing without it.',
      'As things stand that lane would lose next to nothing without it.',
    ]);
    // asking changes no fleet's order
    expect(game().fleets.filter((f) => f.nat === 'JAP' && f.stance === 'escort')).toHaveLength(4);
    const sec = page().sections.find((s) => s.heading === 'YOUR FLEETS AT SEA')!;
    expect(sec.text).toBe('What each burns a month where it is. In harbour a fleet burns 25% of what it burns at sea, and does nothing there until you order it out again. Your admirals still sail the fleets you have not taken in hand: one you send in from here stays in until you order it out.');
    expect(sec.rows.map((r) => r.buttons.map((b) => [b.label, b.act, b.ok]))).toEqual([[['INTO HARBOUR', 'oilport:30', true]], [['INTO HARBOUR', 'oilport:32', true]], [['INTO HARBOUR', 'oilport:33', true]], [['INTO HARBOUR', 'oilport:35', true]]]);
    expect(sec.rows[0].buttons[0].tip).toBe('The fleet makes for Palembang now and lies there, burning 0.5 a month, until you give it another order on its own page.');
    // a country whose navy is on an allowance, or another country's fleets, has no such rows
    expect(fleetsAtSea(g, 'XXX')).toEqual([]);
  });

  it('fleets that keep more oil from the raiders than they burn are not called a saving (Britain, September 1940: "Up to 15 a month" where 1.2 was to be had)', () => {
    const g = loadGame(gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/map_feel/whole-far-uk-sep1940.save.json.gz', import.meta.url))).toString())!;
    const row = () => dryHelps(g, 'UK', stores(g, 'UK')!, 'oil').find((h) => /^Ships at sea burn/.test(h.text))!;
    // as it stands nothing is to be had from any of them: one line under "Where it goes", and no block of fleets
    expect([row().text, row().drain, row().gain, row().fleets]).toEqual(['Ships at sea burn 17 a month, and earn it back: without them raiders would sink more oil on your lanes than they burn.', true, 0, undefined]);
    // with the escort off its lane some do save a little: the row says how many to leave, and promises the rest's saving
    g.fleets.find((f) => f.name === 'Western Approaches Fleet' && f.nat === 'UK')!.stance = 'patrol';
    expect([row().text, row().head, row().fleets]).toEqual(['Ships at sea burn 17 a month. Two of your fleets earn their oil by keeping raiders off your lanes. In harbour the other five would save 0.6 a month together.', 'Fleets into harbour', true]);
    const sea = fleetsAtSea(g, 'UK'), burnt = sea.reduce((n, x) => n + x.now - x.harbour, 0);
    expect(burnt).toBeGreaterThan(10); expect(row().gain).toBeLessThan(1);
    // the ones that would save stand first, the ones to leave where they are last
    expect(sea.map((x) => x.saves)).toEqual(sea.map((x) => x.saves).sort((x, y) => y - x));
    // and the raiders' row names the fleet that would bring the most through as the lane's escort, with the door to its page
    const raid = dryHelps(g, 'UK', stores(g, 'UK')!, 'oil').find((h) => /^Raiders sink/.test(h.text))!, guard = g.fleets.find((f) => f.id === raid.escort!.id)!;
    expect(raid.text).toMatch(/^Raiders sink \d+% of what the Atlantic lane carries, [\d.]+ a month\. With the .* Fleet as its escort [\d.]+ more would get through: ESCORT THIS LANE, on that fleet's page\.$/);
    expect([guard.nat, guard.stance === 'escort', raid.gain >= 0.3, raid.gain < 3]).toEqual(['UK', false, true, true]);
    // (the chief's row is asked at every click and leaves that search out)
    expect(dryHelps(g, 'UK', stores(g, 'UK')!, 'oil', new Map(), false).find((h) => /^Raiders sink/.test(h.text))!.text).toMatch(/ More destroyers would save part of it, and fewer enemy submarines\.$/);
    // asking changes no fleet's order
    expect(g.fleets.filter((f) => f.nat === 'UK' && f.stance === 'port')).toEqual(loadGame(gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/map_feel/whole-far-uk-sep1940.save.json.gz', import.meta.url))).toString())!.fleets.filter((f) => f.nat === 'UK' && f.stance === 'port'));
  });

  it('INTO HARBOUR is the fleet order of its own page: the fleet lies in harbour under his order, the page is read again, and the oil lasts longer', () => {
    load();
    const before = page().headline;
    const did = TC().act('oilport:30') as { ok: boolean; note: string; open: string };
    expect([did.ok, did.open]).toEqual([true, 'oil']);
    expect(did.note).toBe('The 2nd Fleet makes for harbour at Palembang and burns 1.4 a month less. It lies there until you give it another order on its own page, or hand it back to your admirals.');
    const f = game().fleets.find((x) => x.id === 30)!;
    expect([f.stance, f.ordered]).toEqual(['port', true]);
    expect(fleets().map((r) => r.title.replace(/\s+/g, ' '))).toEqual(['3rd Fleet · 1.2', '4th Fleet · 0.8', 'China Area Fleet · 0.3']);
    expect(before).toBe('Enough for 2.3 months at this rate: empty in July');
    expect(page().headline).toBe('Enough for 2.6 months at this rate: empty in July');
    // what it gives up is on the page too: the lane it escorted loses more to raiders
    expect(can().some((r) => /^Raiders sink 1[0-9]% of what the southern oil lane carries/.test(r.lines.join(' ')))).toBe(true);
    // the next two take the oil into another month
    expect((TC().act('oilport:32') as { ok: boolean }).ok).toBe(true);
    expect((TC().act('oilport:33') as { ok: boolean }).ok).toBe(true);
    expect(page().headline).toMatch(/^Enough for 3(\.\d)? months at this rate: empty in August$/);
    // with next to nothing left to save the block has gone
    expect(fleets()).toEqual([]);
    expect(can().some((r) => /^Ships at sea burn/.test(r.lines.join(' ')))).toBe(false);
  });

  it('refuses a fleet that is not his or is not there, and says so', () => {
    load();
    const none = TC().act('oilport:99999') as { ok: boolean; note: string; open: string };
    expect([none.ok, none.note, none.open]).toEqual([false, 'That order cannot be given now.', 'oil']);
    const other = game().fleets.find((x) => x.nat !== 'JAP')!;
    expect((TC().act(`oilport:${other.id}`) as { ok: boolean }).ok).toBe(false);
    expect(game().fleets.find((x) => x.id === other.id)!.stance).toBe(other.stance);
  });
});

describe('the stood-down groups that missed a fight', () => {
  it('the row is amber the month it first names a group, and a standing job once he has left them down', () => {
    load();
    TC().act('ground:down');
    TC().endMonth();
    expect(TC().view().date).toBe('May 1943');
    const g = game(), near = restingMissed(g, 'JAP').map((x) => x.f.id);
    expect(near).toHaveLength(3);
    // nobody counting, or all named for the first month running: amber
    for (const stood of [undefined, () => 1, (id: number) => (id === near[0] ? 3 : 1)]) {
      const row = groundRow(g, 'JAP', stood)!;
      expect([row.t, row.tone, row.cls]).toEqual(['3 STOOD-DOWN AIR GROUPS MISSED A FIGHT', 1, undefined]);
      expect(row.tip).not.toContain('You have left them down before.');
    }
    // all named a second month running: a standing job, which the list lets sink
    const known = groundRow(g, 'JAP', () => 2)!;
    expect([known.t, known.tone, known.cls, known.n, known.said]).toEqual(['3 STOOD-DOWN AIR GROUPS MISSED A FIGHT', undefined, 'ground', 3, '3 stood-down air groups missed a fight']);
    expect(known.tip.endsWith('You have left them down before. Click to open OIL.')).toBe(true);
    // the list asks it of the months it has counted: in May the row is new
    const row = list().find((r) => /STOOD-DOWN/.test(r.t))!;
    expect(row.tone).toBe(1);
  }, 600000);

  it('left down, the same groups do not turn the list amber a second month; a group named for the first time does', () => {
    load();
    TC().act('ground:down');
    TC().endMonth();
    const may = restingMissed(game(), 'JAP').map((x) => x.f.name).sort();
    expect(may).toEqual(['15th Air Brigade', '1st Air Brigade', '2nd Air Division']);
    TC().endMonth();
    expect(TC().view().date).toBe('June 1943');
    // three more had fighting in their reach in June: new names, so amber once more
    const june = restingMissed(game(), 'JAP').map((x) => x.f.name).sort();
    expect(june).toEqual(['14th Air Brigade', '15th Air Brigade', '1st Air Brigade', '2nd Air Division', '8th Air Brigade']);
    expect(list().find((r) => /STOOD-DOWN/.test(r.t))!.tone).toBe(1);
    TC().endMonth();
    expect(TC().view().date).toBe('July 1943');
    // July names nobody new: whatever it says of them is no amber row
    expect(list().filter((r) => /STOOD-DOWN/.test(r.t) && r.tone).length).toBe(0);
    const g = game(), still = restingMissed(g, 'JAP');
    if (still.length) expect(groundRow(g, 'JAP', () => 2)!.cls).toBe('ground');
  }, 900000);

  it('BACK ON PATROL NEAR THE FIGHTING puts back the groups the row names and leaves the others down', () => {
    load();
    TC().act('ground:down');
    TC().endMonth();
    const g = game();
    const did = backNearFight(g, 'JAP');
    expect(did.groups.map((f) => f.name).sort()).toEqual(['15th Air Brigade', '1st Air Brigade', '2nd Air Division']);
    expect(did.note).toBe('Three air groups are back on patrol: 1st Air Brigade, 2nd Air Division and 15th Air Brigade. Two air groups still stand down.');
    expect(g.airFleets.filter((f) => f.nat === 'JAP' && f.mission === 'rest').map((f) => f.name).sort()).toEqual(['14th Air Brigade', '8th Air Brigade']);
    expect(groundRow(g, 'JAP')).toBeNull();
    // pressed again there is nobody to put back, and it says so
    const again = backNearFight(g, 'JAP');
    expect([again.groups.length, again.note]).toEqual([0, 'No group that stands down has had fighting within its reach since last month.']);
    // through the bridge: the row leaves the list, and with nobody near a fight the page keeps the one order
    const up = TC().act('ground:near') as { ok: boolean; open: string };
    expect([up.ok, up.open]).toEqual([true, 'oil']);
    expect(list().some((r) => /STOOD-DOWN/.test(r.t))).toBe(false);
    expect(can().find((r) => r.buttons.some((b) => b.act === 'ground:up'))!.buttons.map((b) => b.act)).toEqual(['ground:up']);
    const none = TC().act('ground:near') as { ok: boolean; note: string };
    expect([none.ok, none.note]).toEqual([false, 'No group that stands down has had fighting within its reach since last month.']);
  }, 600000);
});
