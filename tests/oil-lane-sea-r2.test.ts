// The OIL page and a lane that a closed sea stops (release 2; the Pacific playtest of 25 December 2026, on the mended
// page: "resting what the page tells him to rest lets America shut the oil lane, and the page does not see it"). The
// scene is the playtester's own saved game, Japan in August 1943 (Tools/pacific_run/saves/jap-1943-08-oil-lane-shut):
// eight fleets in harbour and eleven air groups stood down as the page advised, two American fleets in the Luzon
// Strait, and the southern oil lane carrying nothing. Asked of the rules, and through the bridge as the 3D game loads it:
//   the stopped lane's row names who holds the sea, as far as his side has found them, and what opens it;
//   one order puts back only the resting groups in reach of that sea, and the lane sails again;
//   a group whose patrol covers a contested sea of his lanes is not called quiet;
//   a fleet is named only if its own attack card gives it the odds to fight the ships there (played again on 25
//   December 2026: the page weighed ships alone and said "none of your fleets", while one of them won the fight);
//   where his aircraft would do, the fleet with the best odds is named beside them, and the order says what it burns;
//   a fleet sent in from the OIL page is not asked about; it is told of once the oil can bear it at sea again.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { afterEach, beforeAll, beforeEach, describe, expect, it } from 'vitest';
import { planFleetAttack } from '../src/campaign/fleetattack';
import { fleetsWaiting } from '../src/campaign/forgotten';
import { GROUNDED, groundedOn } from '../src/campaign/grounded';
import { backOverSea, laneKeepers, quietGroups, restingGroups, restingOver, staffGrounds, standDownQuiet } from '../src/campaign/groundstaff';
import { laidUp, laidUpSweep, layUp } from '../src/campaign/laidup';
import { fleetToHold, foesFound, groupHolds, seaHold, seasContested, wouldOpen } from '../src/campaign/lanesea';
import { NAVY, fleetPower, seaSide } from '../src/campaign/navy';
import { laneSeasOf, laneShutSea, stores } from '../src/campaign/resources';
import { DRY, dryHelps, fleetsAtSea, fleetsLaidUp, laidUpRow } from '../src/campaign/runningdry';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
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
let scene = '';
beforeAll(() => { scene = gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/pacific_run/saves/jap-1943-08-oil-lane-shut.json.gz', import.meta.url))).toString(); });
const game = (): Game => loadGame(scene)!;
const strait = (g: Game): number => g.seas.find((z) => z.name === 'Luzon Strait')!.id;
const LANE = 'Stopped: the southern oil lane, 11.4 a month. The Luzon Strait is closed to the ships of Japan.';
const stopped = (g: Game) => dryHelps(g, 'JAP', stores(g, 'JAP')!, 'oil').find((h) => h.text.startsWith('Stopped: the southern oil lane'));
interface Row { k: string; t: string; tip: string; tone?: number }
interface Entry { title: string; lines: string[]; buttons: { label: string; act: string; ok: boolean; tip?: string }[] }
interface Page { headline: string; sections: { heading: string; text: string; rows: Entry[] }[] }
const page = (): Page => TC().page('oil') as Page;
const can = (): Entry[] => page().sections.find((s) => s.heading === 'WHAT YOU CAN DO')!.rows;
const list = (): Row[] => TC().view().todo as Row[];

describe('the scene', () => {
  it('is Japan in August 1943 with the rule on, eleven air groups stood down, and the southern oil lane stopped by the Luzon Strait', () => {
    const g = game(), z = strait(g);
    expect([g.human, groundedOn(g), restingGroups(g, 'JAP').length]).toEqual(['JAP', true, 11]);
    const lane = stores(g, 'JAP')!.lanes.find((l) => l.name === 'the southern oil lane')!;
    expect([lane.state, laneShutSea(g, lane.id)]).toEqual(['cut', z]);
    expect(laneSeasOf(g, 'JAP')).toContain(z);
    const h = seaHold(g, z, 'JAP');
    expect(h.shut).toBe(true);
    // (the knife's edge of the playtest: the enemy is just over twice Japan's three groups on patrol over it)
    expect(h.foe).toBeGreaterThanOrEqual(NAVY.closed.ratio * h.own);
    expect(h.foe).toBeLessThan(NAVY.closed.ratio * h.own * 1.2);
    expect(seaSide(g, z, 'JAP', false).ships).toBe(0);
  });
});

describe('the stopped lane\'s row', () => {
  it('names the fleets his side has identified in the sea, and the resting groups whose return would open it', () => {
    const g = game(), z = strait(g), h = stopped(g)!;
    const found = foesFound(g, z, 'JAP');
    expect(found.exact.map((f) => f.name)).toEqual(['Pacific Carrier Fleet', 'Asiatic Fleet']);
    expect(found.whole).toBe(true);
    // (the order's price in oil is said, and that oil is what he is short of; the fleet with the best odds against the
    // ships there is named beside the aircraft, for the battle itself)
    expect(h.text).toBe(`${LANE} The Pacific Carrier Fleet and the Asiatic Fleet of the United States hold it. 1st Air Division, 2nd Air Brigade and 4th Air Brigade stand down within reach of it: back on patrol they should open it. Flying again they burn about 1.4 more oil a month, and your oil is short. The Mobile Fleet at Guam could also fight them there: its own page gives it 4.9 to 1 against the Pacific Carrier Fleet.`);
    expect(h.sea).toEqual({ z, names: '1st Air Division, 2nd Air Brigade and 4th Air Brigade' });
    const mobile = g.fleets.find((x) => x.name === 'Mobile Fleet')!;
    expect(h.holder).toEqual({ id: mobile.id, name: 'Mobile Fleet', sea: 'the Luzon Strait' });
    // what the page says of it is what that fleet's own attack card reads
    const card = planFleetAttack(g, mobile.id, found.exact[0].id, 'JAP')!;
    expect([card.enough, card.verdict, card.odds!.mid.toFixed(1)]).toEqual([true, 'Very likely to win', '4.9']);
    expect(h.gain).toBeCloseTo(11.4, 1);
    expect(h.text).not.toMatch(/undefined|NaN|\bJAP\b|\bUSA\b/);
  });

  it('says only what his side has found: a fleet it has no word of is not named, and no fleet of his is promised against ships unseen', () => {
    const g = game(), z = strait(g);
    // (Japan's side loses every word of the two fleets: no contact, and the search of that sea finds nothing.)
    for (const k of Object.keys(g.flags)) if (/^(contact|found|sight|seen|search)/.test(k)) delete g.flags[k];
    const found = foesFound(g, z, 'JAP'), h = stopped(g)!;
    for (const f of g.fleets) if (f.zone === z && f.nat === 'USA' && !found.exact.includes(f)) expect(h.text, f.name).not.toContain(f.name);
    if (!found.whole) {
      expect(h.holder).toBeUndefined();
      expect(h.text).toMatch(found.exact.length ? /with more ships reported|hold it\.|holds it\./ : found.reported ? /Enemy ships are reported there, and none is identified yet\./ : /Your side has found no enemy ships there/);
    }
    // the cure by his own aircraft is his own knowledge, and stands either way
    expect(h.sea?.z).toBe(z);
  });

  it('with no resting group in reach, names a fleet only if its own attack card gives it the odds, and of those the best', () => {
    const g = game(), z = strait(g);
    for (const f of restingOver(g, 'JAP', z).groups) { f.ftr = 0; f.bmr = 0; }
    const hold = seaHold(g, z, 'JAP'), foe = foesFound(g, z, 'JAP').exact[0];
    const pick = fleetToHold(g, 'JAP', z, hold)!;
    expect([pick.fleet.name, pick.foe?.name, pick.odds!.toFixed(1)]).toEqual(['Mobile Fleet', 'Pacific Carrier Fleet', '4.9']);
    // a small fleet would open the sea on paper, and is not offered: its own card says it would lose there
    const small = g.fleets.find((x) => x.name === 'China Area Fleet')!;
    expect(wouldOpen(hold, fleetPower(g, small))).toBe(true);
    expect(planFleetAttack(g, small.id, foe.id, 'JAP')).toMatchObject({ enough: false, verdict: 'Very likely to lose' });
    const h = stopped(g)!;
    expect(h.text).toBe(`${LANE} The Pacific Carrier Fleet and the Asiatic Fleet of the United States hold it. The Mobile Fleet at Guam is strong enough to open it on patrol there: its own page gives it 4.9 to 1 against the Pacific Carrier Fleet, and it will have to fight.`);
    expect([h.sea, h.holder]).toEqual([undefined, { id: pick.fleet.id, name: 'Mobile Fleet', sea: 'the Luzon Strait' }]);
    // (The playtest of 25 December 2026, in this scene's terms: the 3rd Fleet's ships alone are fewer than a patrol
    // needs to offer battle to the ships there, and the page said "none of your fleets"; with the air cover its own
    // card counts it reads 1.3 to 1, very likely to win, and sent there it opened the lane.)
    const third = g.fleets.find((x) => x.name === '3rd Fleet')!;
    expect(fleetPower(g, third)).toBeLessThan(NAVY.battle.seek * seaSide(g, z, 'JAP', true).ships);
    expect(planFleetAttack(g, third.id, foe.id, 'JAP')).toMatchObject({ enough: true, verdict: 'Very likely to win' });
    pick.fleet.ready = 0;
    const next = stopped(g)!;
    expect(next.text).toBe(`${LANE} The Pacific Carrier Fleet and the Asiatic Fleet of the United States hold it. The 3rd Fleet at Mako is strong enough to open it on patrol there: its own page gives it 1.3 to 1 against the Pacific Carrier Fleet, and it will have to fight.`);
    expect(next.holder).toEqual({ id: third.id, name: '3rd Fleet', sea: 'the Luzon Strait' });
    // and with no such fleet, it says what it would take
    for (const x of g.fleets) if (x.nat === 'JAP') x.ready = 0;
    expect(stopped(g)!.text).toBe(`${LANE} The Pacific Carrier Fleet and the Asiatic Fleet of the United States hold it. None of your fleets that can reach it has the odds to fight the ships there: it opens when the enemy there is less than twice as strong as your ships and aircraft over it.`);
  });

  it('a lane stopped by anything else reads as before', () => {
    const g = game();
    const other = dryHelps(g, 'JAP', stores(g, 'JAP')!, 'oil').find((h) => h.text.startsWith('Stopped: the American trade'))!;
    expect(other.text).toMatch(/Japan is at war with the United States, which sold the cargoes\. It does not run again\.$/);
    expect([other.sea, other.holder, other.gone]).toEqual([undefined, undefined, true]);
  });
});

describe('the order that puts back the groups in reach of that sea', () => {
  it('puts back those three and no others, and the lane sails again', () => {
    const g = game(), z = strait(g);
    const did = backOverSea(g, 'JAP', z);
    expect(did.groups.map((f) => f.name)).toEqual(['1st Air Division', '2nd Air Brigade', '4th Air Brigade']);
    expect(did.note).toBe('Three air groups are back on patrol over the Luzon Strait: 1st Air Division, 2nd Air Brigade and 4th Air Brigade. It is open to your ships again as things stand. Eight air groups still stand down.');
    expect(did.groups.every((f) => f.mission === 'support')).toBe(true);
    expect(restingGroups(g, 'JAP')).toHaveLength(8);
    expect(seaHold(g, z, 'JAP').shut).toBe(false);
    const lane = stores(g, 'JAP')!.lanes.find((l) => l.name === 'the southern oil lane')!;
    // (it sails, and the raiders in the strait take their share of it: a lane that is raided, no longer one that is cut)
    expect([lane.state, laneShutSea(g, lane.id)]).toEqual(['raided', -1]);
    expect(stopped(g)).toBeUndefined();
    // asked again, or of a sea nobody rests near, it changes nothing
    expect(backOverSea(g, 'JAP', z)).toEqual({ groups: [], note: GROUNDED.says.seaNone });
    expect(backOverSea(g, 'JAP', 9999)).toEqual({ groups: [], note: GROUNDED.says.seaNone });
  });

  it('through the 3D game\'s doorway: the row\'s button, its note, and the page read again', () => {
    TC().load(scene); TC().r2Ship(SHIP);
    const z = strait(game());
    const row = can()[0];
    expect(row.title).toBe('The southern oil lane  \u00B7  up to 11.4 a month');
    expect(row.lines[0].startsWith(LANE)).toBe(true);
    const mobile = game().fleets.find((x) => x.name === 'Mobile Fleet')!.id;
    expect(row.buttons.map((b) => [b.label, b.act, b.ok])).toEqual([['BACK ON PATROL OVER THAT SEA', `ground:sea:${z}`, true], ['THE MOBILE FLEET', `open:fleet:${mobile}`, true]]);
    expect(row.buttons[0].tip).toBe('Only the air groups that stand down within reach of the Luzon Strait go back on patrol, at their full burn: 1st Air Division, 2nd Air Brigade and 4th Air Brigade. The others stay down.');
    expect(row.buttons[1].tip).toBe('Opens the fleet\'s own page: PATROL beside the Luzon Strait, under SEAS IN ITS REACH, sends it there.');
    // that fleet's own page reads the odds the entry quotes, beside its ATTACK
    type FleetPage = { sections: { heading: string; rows: { title: string; lines: string[]; buttons: { label: string }[] }[] }[] };
    const foe = (TC().page(`fleet:${mobile}`) as FleetPage).sections.find((s) => s.heading === 'ENEMY FLEETS TO ATTACK')!.rows.find((r) => r.title === 'Pacific Carrier Fleet')!;
    expect([foe.lines.at(-1), foe.buttons.map((b) => b.label)]).toEqual(['Very likely to win: 4.9 to 1.', ['ATTACK']]);
    // the red row of the list tells the cure too: it is the largest gain on the page
    const red = list().find((r) => r.t === 'THE OIL HAS RUN OUT')!;
    expect(red.tip).toMatch(/What you can do:\n\u00B7 The southern oil lane: up to [\d.]+ a month\n/);
    const did = TC().act(`ground:sea:${z}`) as { ok: boolean; note: string; open: string };
    expect([did.ok, did.open]).toEqual([true, 'oil']);
    expect(did.note).toBe('Three air groups are back on patrol over the Luzon Strait: 1st Air Division, 2nd Air Brigade and 4th Air Brigade. It is open to your ships again as things stand. Eight air groups still stand down.');
    expect(can().some((r) => r.lines[0].startsWith('Stopped: the southern oil lane'))).toBe(false);
    expect((TC().act('ground:sea:x') as { ok: boolean }).ok).toBe(false);
  });
});

describe('small words of the two pages (played on 25 December 2026)', () => {
  it('empty depots are not said to hold anything, a cost of nought is not listed, and a shortage of one in a hundred is amber', () => {
    TC().load(scene); TC().r2Ship(SHIP);
    const oil = TC().page('oil') as { note: string }, sup = TC().page('supplies') as { note: string; headline: string; sections: Page['sections'] };
    expect(oil.note.split('\n').slice(0, 2)).toEqual(['The oil depots are empty, and only 53% of what the forces need came in as this month opened: 2.9 a month comes in and 17.7 goes out.', 'Full, they would hold 760.7 at this month\'s rate of use.']);
    expect(sup.headline).toBe('Run out: 99% of the need was met as this month opened');
    expect(sup.note.split('\n').slice(1, 3)).toEqual(['Full, they would hold 228 at this month\'s rate of use.', 'What it costs you now: 1% fewer replacements reach the armies.']);
    expect(`${oil.note} ${sup.note}`).not.toMatch(/The depots hold|\b0%/);
    const rows = list();
    expect([rows.find((r) => r.k === 'page:oil')!.tone, rows.find((r) => r.k === 'page:supplies')!.tone]).toEqual([2, 1]);
    expect(rows.find((r) => r.k === 'page:supplies')!.tip).not.toMatch(/\b0%/);
    // the same order on SUPPLIES says what it burns of the thing he is shortest of
    const korea = sup.sections.find((s) => s.heading === 'WHAT YOU CAN DO')!.rows.find((r) => r.lines[0].startsWith('Stopped: the Korea lane'))!;
    expect(korea.lines[0].endsWith('1st Air Division, 2nd Air Brigade, 12th Air Brigade and 6 more stand down within reach of it: back on patrol they should open it. Flying again they burn about 3.6 more oil a month, and your oil is short.')).toBe(true);
    expect(korea.buttons.map((b) => b.label)).toEqual(['BACK ON PATROL OVER THAT SEA']);
  });

  it('with stock in the depots the page says what they hold, as before', () => {
    const g = game();
    g.nations.JAP.res!.oil = 50;
    TC().load(saveGame(g)); TC().r2Ship(SHIP);
    const note = (TC().page('oil') as { note: string }).note;
    expect(note).toMatch(/\nThe depots hold 760\.7 at this month's rate of use\./);
    expect(note).not.toContain('Full, they would hold');
  });

  // (The screens' check, 26 December 2026: "346.4 lies in the supply depots, and the stock is growing", over "The depots hold 346.4".)
  it('full depots are said to be full, not growing', () => {
    const uk = JSON.parse(readFileSync(new URL('../unreal/TheaterCommand/Tools/map_feel/feel7-far-uk-apr1942.save.json', import.meta.url), 'utf8') as string) as Game;
    uk.nations.UK.res!.sup = 400;
    TC().load(JSON.stringify(uk));
    const p = TC().page('supplies') as { headline: string; note: string };
    expect(p.headline).toBe('The depots are full');
    expect(p.note.split('\n')[0]).toBe('The supply depots are full, with 400 in them. 41.1 a month comes in and 38.6 goes out, and what is over cannot be kept.');
    expect(p.note).not.toContain('The depots hold');
    expect((TC().view() as unknown as { stores: { sup: { tip: string } } }).stores.sup.tip).toContain('The depots are full: what comes in over that cannot be kept.');
  });
});

describe('a group whose patrol covers a contested sea of his lanes is not quiet', () => {
  it('the three on patrol over the strait have had nothing to fly at, and are left up', () => {
    const g = game(), z = strait(g);
    expect(seasContested(g, 'JAP')).toContain(z);
    expect(quietGroups(g, 'JAP')).toEqual([]);
    const k = laneKeepers(g, 'JAP');
    expect(k.groups.map((f) => f.name)).toEqual(['8th Air Brigade', '11th Air Brigade', '15th Air Brigade']);
    expect(k.seas.map((x) => g.seas[x].name)).toEqual(['Luzon Strait', 'Yellow Sea']);
    for (const f of k.groups) expect(k.seas.some((x) => groupHolds(g, f, x) > 0), f.name).toBe(true);
    const said = dryHelps(g, 'JAP', stores(g, 'JAP')!, 'oil').find((h) => /left up/.test(h.text))!;
    expect(said.text).toBe('Aircraft burn 8.2 a month. Three air groups on patrol have had nothing to fly at since last month, but their patrol covers the Luzon Strait and the Yellow Sea, which your shipping lanes cross and the enemy contests: they are left up. A group you order to REST AND REFIT, on its own page, flies nothing, and from the month after burns a quarter of its oil.');
    // no order stands beside it, and the order itself stands nothing down and says why
    expect(said.ground).toBeUndefined();
    expect(standDownQuiet(g, 'JAP')).toEqual({ groups: [], note: 'Nothing was stood down: the groups with nothing to fly at cover the Luzon Strait and the Yellow Sea, which your shipping lanes cross and the enemy contests.' });
    expect(restingGroups(g, 'JAP')).toHaveLength(11);
  });

  it('with the enemy gone from those seas they are quiet again, as before', () => {
    const g = game();
    g.fleets = g.fleets.filter((f) => f.nat === 'JAP');
    expect(seasContested(g, 'JAP')).toEqual([]);
    expect(laneKeepers(g, 'JAP').groups).toEqual([]);
    expect(quietGroups(g, 'JAP').map((f) => f.name)).toEqual(['8th Air Brigade', '11th Air Brigade', '15th Air Brigade']);
  });

  it('a computer\'s air staff, short of oil, leaves them up too', () => {
    const g = game();
    g.human = 'USA';
    const before = g.airFleets.filter((f) => f.nat === 'JAP' && f.mission === 'rest').length;
    expect(staffGrounds(g, 'JAP')).toEqual([]);
    expect(g.flags['grounded:staff:JAP']).toBe(1);
    expect(g.airFleets.filter((f) => f.nat === 'JAP' && f.mission === 'rest')).toHaveLength(before);
    // and with nothing of the enemy's known in those seas, it rests them as before
    g.fleets = g.fleets.filter((f) => f.nat === 'JAP');
    expect(staffGrounds(g, 'JAP').map((f) => f.name)).toEqual(['8th Air Brigade', '11th Air Brigade', '15th Air Brigade']);
  });

  it('a resting group is asked as if it flew, and is left resting', () => {
    const g = game(), z = strait(g), f = restingOver(g, 'JAP', z).groups[0];
    expect(f.mission).toBe('rest');
    expect(groupHolds(g, f, z)).toBeGreaterThan(0);
    expect(f.mission).toBe('rest');
  });
});

describe('a fleet sent into harbour from the OIL page', () => {
  it('is marked, and the mark goes when it sails again or is handed back', () => {
    const g = game(), f = g.fleets.find((x) => x.name === '3rd Fleet')!;
    expect([f.stance, f.ordered, laidUp(g, f)]).toEqual(['port', true, false]);
    layUp(g, f.id);
    expect(laidUp(g, f)).toBe(true);
    expect(laidUp(loadGame(saveGame(g))!, f)).toBe(true);
    laidUpSweep(g);
    expect(laidUp(g, f)).toBe(true);
    f.stance = 'patrol';
    expect(laidUp(g, f)).toBe(false);
    laidUpSweep(g);
    f.stance = 'port';
    expect(laidUp(g, f)).toBe(false);
  });

  it('is not asked about by the chief\'s list while the oil is short', () => {
    const g = game();
    const all = fleetsWaiting(g, 'JAP', () => 9).map((x) => x.fleet.name);
    expect(all).toHaveLength(8);
    // (the four the OIL page listed in April, sent in from it)
    const sent = ['2nd Fleet', '3rd Fleet', '4th Fleet', 'China Area Fleet'];
    for (const f of g.fleets) if (sent.includes(f.name)) layUp(g, f.id);
    expect(fleetsWaiting(g, 'JAP', () => 9, (f) => laidUp(g, f)).map((x) => x.fleet.name)).toEqual(all.filter((n) => !sent.includes(n)));
    TC().load(scene); TC().r2Ship(SHIP);
    expect(list().find((r) => /AWAIT YOUR ORDER/.test(r.t))?.t).toBe('8 FLEETS AWAIT YOUR ORDER');
    TC().load(saveGame(g)); TC().r2Ship(SHIP);
    const row = list().find((r) => /AWAIT YOUR ORDER/.test(r.t))!;
    expect(row.t).toBe('4 FLEETS AWAIT YOUR ORDER');
    for (const n of sent) expect(row.tip, n).not.toContain(`the ${n} at`);
  });

  // (Whole campaigns, the second night, 26 December 2026: Italy's three fleets, sent in as its page advised, were asked
  // about in fourteen months of twenty-eight once the oil was no longer short, while at sea they would have emptied it.)
  it('once the oil is no longer short, only the fleets it can bear at sea are told of', () => {
    const g = game(), v = stores(g, 'JAP')!;
    const sent = ['2nd Fleet', '3rd Fleet', '4th Fleet', 'China Area Fleet'];
    for (const f of g.fleets) if (sent.includes(f.name)) layUp(g, f.id);
    const before = saveGame(g), oil = (stock: number, net: number) => ({ ...v, oil: { ...v.oil, stock, net, met: 1, months: net >= 0 ? Infinity : stock / -net } });
    // while it is short, none of them
    const short = fleetsLaidUp(g, 'JAP', v);
    expect(short.fleets.map((f) => f.name).sort()).toEqual([...sent].sort());
    expect(short.fleets.filter((f) => f.can)).toEqual([]);
    expect(laidUpRow(g, short)).toBeNull();
    // with plenty, all four
    const plenty = fleetsLaidUp(g, 'JAP', oil(5000, 5));
    expect(plenty.fleets.every((f) => f.can && f.more > 0)).toBe(true);
    const all = laidUpRow(g, plenty)!;
    expect([all.k, all.t, all.cls]).toEqual(['page:oil', '4 FLEETS CAN SAIL AGAIN', 'laidup']);
    expect(all.tip).toMatch(/^You sent them into harbour to save oil: the .+ \(August 1943\)\. At sea they burn [\d.]+ a month more, and the depots can bear that now: .+\. Click to open OIL and press SAIL AGAIN\.$/);
    // with room for the largest alone, that one, and the others are better left in
    const most = plenty.fleets[0], one = fleetsLaidUp(g, 'JAP', oil(most.more * (DRY.yearOff + 1), 0));
    expect(one.fleets.filter((f) => f.can).map((f) => f.name)).toEqual([most.name]);
    const row = laidUpRow(g, one)!;
    expect(row.t).toBe(`THE ${most.name.toUpperCase()} CAN SAIL AGAIN`);
    expect(row.tip).toContain(`they would still last ${DRY.yearOff + 1} months. The other 3 are better left in for now.`);
    // the asking changed nothing
    expect(saveGame(g)).toBe(before);
  });

  it('the page lists the fleets laid up, and one press sends one out again', () => {
    const g = game(), f = g.fleets.find((x) => x.name === '3rd Fleet')!;
    TC().load(scene); TC().r2Ship(SHIP);
    expect(page().sections.some((s) => /LAID UP/.test(s.heading))).toBe(false);
    layUp(g, f.id);
    TC().load(saveGame(g)); TC().r2Ship(SHIP);
    const up = page().sections.find((s) => s.heading === 'YOUR FLEETS LAID UP TO SAVE OIL')!;
    expect(up.rows).toHaveLength(1);
    expect(up.rows[0].title).toMatch(/^3rd Fleet .+ more at sea$/);
    expect(up.rows[0].lines[0]).toMatch(/^At .+ since August 1943\. The oil is short: it saves the most where it is\.$/);
    expect(up.rows[0].buttons.map((b) => [b.label, b.act, b.ok])).toEqual([['SAIL AGAIN', `oilsail:${f.id}`, true]]);
    const did = TC().act(`oilsail:${f.id}`) as { ok: boolean; note: string; open: string };
    expect([did.ok, did.open]).toEqual([true, 'oil']);
    expect(did.note).toBe('Your admirals sail the 3rd Fleet again from next month.');
    const after = loadGame(TC().save().text)!, x = after.fleets.find((y) => y.id === f.id)!;
    expect([x.ordered, laidUp(after, x)]).toEqual([undefined, false]);
    // a second press finds nothing to send
    expect((TC().act(`oilsail:${f.id}`) as { ok: boolean }).ok).toBe(false);
  });

  it('a fleet the admirals last sailed in May has waited since June, whatever its log says', () => {
    const g = game(), f = g.fleets.find((x) => x.name === 'Mobile Fleet')!;
    // (its voyage log has it in harbour at Guam every month since December 1942; the admirals' last order to it is of May 1943)
    expect(f.voyage!.filter((v) => v.t >= 40).every((v) => v.s === 'port' && v.p === 'Guam')).toBe(true);
    expect(f.why![0]).toBe(g.turn - 3);
    const w = fleetsWaiting(g, 'JAP', () => 9).find((x) => x.fleet.id === f.id)!;
    expect([w.months, w.since]).toEqual([2, g.turn - 2]);
    TC().load(scene); TC().r2Ship(SHIP);
    expect(list().find((r) => /AWAIT YOUR ORDER/.test(r.t))!.tip).not.toContain('since December 1942');
    // with no word of the admirals' orders kept, the log is all there is, as before
    delete f.why;
    expect(fleetsWaiting(g, 'JAP', () => 9).find((x) => x.fleet.id === f.id)!.months).toBe(8);
  });

  it('the page\'s own order marks it', () => {
    TC().load(gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/pacific_run/saves/jap-1943-04-oil-is-short.json.gz', import.meta.url))).toString());
    TC().r2Ship(SHIP);
    const before = loadGame(TC().save().text)!, f = before.fleets.find((x) => x.name === '3rd Fleet')!;
    expect(laidUp(before, f)).toBe(false);
    expect((TC().act(`oilport:${f.id}`) as { ok: boolean }).ok).toBe(true);
    const after = loadGame(TC().save().text)!;
    expect(laidUp(after, after.fleets.find((x) => x.id === f.id)!)).toBe(true);
    const sea = page().sections.find((s) => s.heading === 'YOUR FLEETS AT SEA')!;
    expect(sea.text).toBe('What each burns a month where it is. In harbour a fleet burns 25% of what it burns at sea, and does nothing there until you order it out again. Your admirals still sail the fleets you have not taken in hand: one you send in from here stays in until you order it out.');
  });
});

describe('a fleet at sea says what bringing it in would cost the lanes', () => {
  it('a fleet that holds a lane\'s sea open earns its oil, and one whose carriers struck is not called idle', () => {
    const g = game(), z = strait(g);
    // (the strait opened by the aircraft, then the Mobile Fleet sent to patrol it)
    backOverSea(g, 'JAP', z);
    const f = g.fleets.find((x) => x.name === 'Mobile Fleet')!;
    f.stance = 'patrol'; f.zone = z;
    for (const x of restingOver(g, 'JAP', z).groups) { x.mission = 'rest'; }
    const before = saveGame(g);
    const row = fleetsAtSea(g, 'JAP').find((x) => x.id === f.id)!;
    expect(row.text).toMatch(/^On patrol in the Luzon Strait, from Guam\. In harbour it would burn [\d.]+ a month, [\d.]+ less\. Your side has fought (there|no sea fight there) since last month\.( Without it your lanes would bring [\d.]+ a month less oil as things stand(: it earns its oil at sea|, so it would save [\d.]+ in all)\.)?$/);
    // the asking changed nothing
    expect(saveGame(g)).toBe(before);
    // its aircraft flew a strike this month from where it lies: said in place of "no sea fight there"
    const wing = g.airFleets.find((a) => a.ship === f.id)!;
    g.airReports.push({ ...g.airReports[g.airReports.length - 1], id: 99999, turn: g.turn, attNat: 'JAP', defNat: 'USA', att: [{ nat: 'JAP', fleet: wing.name, id: wing.id, leader: null, ftr: 0, bmr: 10, lostFtr: 0, lostBmr: 0 }] });
    f.zone = g.seas.find((s) => s.name !== 'Luzon Strait' && !g.fleets.some((x) => x.zone === s.id && x.nat !== 'JAP') && !g.seaReports.some((r) => r.zone === s.id && r.turn >= g.turn - 1))!.id;
    expect(fleetsAtSea(g, 'JAP').find((x) => x.id === f.id)!.text).toContain('Its aircraft have struck from there since last month.');
  });
});
