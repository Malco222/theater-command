// The Mac's picture steps of Your own carriers wait for you (Tools/pacific_run/decks-wait.steps.txt): every sentence
// that file tells the Mac's reader to look for is asked of the rules here, on the saved game that lies gzipped beside
// it, loaded as the 3D game loads it (the ship list's ON rows, of which this rule is not one: the saved game carries
// its switch), so that a change of words, or a rules change that moves the scene, is seen here before a Mac run is
// read against a stale file.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { decksWaiting } from '../src/campaign/deckstaff';
import { DECKSWAIT, decksWaitOn } from '../src/campaign/deckswait';
import { stopOf } from '../src/campaign/history';
import { loadGame } from '../src/campaign/save';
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
const steps = read(`${DIR}decks-wait.steps.txt`);
const orders = steps.split('\n').filter((l) => l && !l.startsWith('#'));
const plain = (t: string): string => t.replace(/\s+/g, ' ');
const notes = plain(steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' '));
const says = (sentence: string): void => { expect(notes).toContain(plain(sentence)); };
const SHIP: string[] = [];
for (const m of read(`${SRC}Release2Ship.cpp`).matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const NAME = 'usa-1943-06-carriers-wait';
function load(): void {
  expect(orders).toContain(`load\t${NAME}.json\tdoes`);
  TC().load(gunzipSync(readFileSync(new URL(`${DIR}saves/${NAME}.json.gz`, import.meta.url))).toString());
  TC().r2Ship(SHIP);
}
const game = () => loadGame(TC().save().text)!;
interface Row { k: string; t: string; tip: string; tone?: number }
interface Entry { title: string; lines: string[]; buttons: { label: string; act: string }[] }
interface Page { title: string; headline: string; note: string; top: { label: string; act: string; ok: boolean }[]; sections: { heading: string; rows: Entry[] }[]; card?: Record<string, any> }
interface Month { month: { lead: { stamp: string; headline: string; line: string; figures: { value: string; label: string }[] } | null; staff: { text: string }[]; rows: { place: string; tag: string; text: string; figures: { value: string; label: string }[] }[] } }
const list = (): Row[] => TC().view().todo as Row[];
const mine = (): Row | undefined => list().find((r) => /^YOUR CARRIERS CAN STRIKE|^ENEMY CARRIERS IN REACH/.test(r.t));
const kept = () => game().fleets.find((f) => f.nat === 'USA' && f.name === 'Pacific Carrier Fleet')!;
const late = 'Navy: flew the Pacific Carrier Fleet\'s aircraft at ships off Wake Island, as you had planned no strike for them this month';

describe('the picture steps of Your own carriers wait for you say what the rules give', () => {
  it('loads its one saved game as written, with the switch on in the save and in the ship list', () => {
    expect(orders.filter((l) => /^(start|load)\t/.test(l))).toEqual([`load\t${NAME}.json\tdoes`]);
    expect(orders).toHaveLength(30);
    says('ONE launch, 30 steps');
    // (the row is on by the coordinator's choice of 26 December 2026, and the saved game carries the switch itself)
    expect(SHIP).toContain('deckswaitrule');
    says('ON in the ship list since 26 December 2026 by the coordinator\'s choice while the owner\'s card stood unanswered');
    load();
    const g = game();
    expect([g.human, TC().view().date, stopOf(g), decksWaitOn(g), TC().view().deckswait]).toEqual(['USA', 'June 1943', 3, true, true]);
    says('game of America (history stop 3, played by hand from September 1939)');
    says('America, June 1943');
    const f = kept();
    expect([f.ships.cv, f.ordered, g.seas[f.zone].name]).toEqual([5, true, 'Wake Waters']);
    says('he keeps the Pacific Carrier Fleet (5 carriers, off Wake Island) under his own orders');
    // Nothing was flown from it as this month opened.
    expect(g.airFleets.find((w) => w.ship === f.id && w.kind === 'bmr')!.flew).not.toBe(g.turn);
    says('Nothing was flown from the Pacific Carrier Fleet as the month opened');
  });

  it('June: the amber row, its tip, the card it opens, and the fleet\'s own page with both ways to fight', () => {
    load();
    const f = kept(), g = game(), wing = g.airFleets.find((w) => w.ship === f.id && w.kind === 'bmr')!, foe = g.fleets.find((x) => x.nat === 'JAP' && x.name === '4th Fleet')!;
    const plan = `plan:fleet:${foe.id}:${wing.id}`;
    const row = mine()!;
    expect([row.t, row.tone, row.k]).toEqual(['YOUR CARRIERS CAN STRIKE A FLEET', 1, `page:${plan}`]);
    says('in amber: YOUR CARRIERS CAN STRIKE A FLEET');
    expect(row.tip).toBe('The 4th Fleet is off Wake Island, in reach of the Pacific Carrier Fleet. You keep that fleet under your own orders, so its aircraft wait for you: click to open the strike\'s card, with the chance and the losses before you give the order. End the month without one and your admirals fly it for you. To hold the aircraft back, order the strike wing to rest and refit (CARRIER AIRCRAFT, ORDERS): that order stands until you change it.');
    says(`Its tip: "${row.tip}"`);
    expect(orders).toContain('press\tYOUR CARRIERS CAN STRIKE A FLEET');
    const p = TC().page(row.k.slice(5)) as Page, c = p.card!;
    expect([p.title, c.verdict, c.what, c.fly.label, c.fly.ok]).toEqual(['FLEET STRIKE: THE 4TH FLEET', 'Very likely to succeed', '3 cruisers, 5 destroyers and 7 submarines', 'FLY THE RAID', true]);
    says('the strike\'s own card opens at once, FLEET STRIKE: THE 4TH FLEET, "Very likely to succeed", against "3 cruisers, 5 destroyers and 7 submarines"');
    expect(c.effects).toBe('About 3.7 bombs and torpedoes should hit. That should sink 1 cruiser and 1 destroyer, with a chance of 75% for another destroyer. Carriers and battleships are aimed at first, and every ship hit leaves the fleet less fit for sea.');
    says(`It reads "${c.effects}" Its button FLY THE RAID is left alone this month`);
    // The fleet's own page: what its note says of the rule, and the two buttons beside the enemy fleet.
    expect(orders.filter((l) => l === `open-page\tfleet:${f.id}`)).toHaveLength(2);
    const page = TC().page(`fleet:${f.id}`) as Page;
    expect([page.title, page.headline]).toEqual(['PACIFIC CARRIER FLEET', 'Patrolling the waters off Wake Island']);
    says('the fleet\'s own page, PACIFIC CARRIER FLEET, headed "Patrolling the waters off Wake Island"');
    expect(page.note.endsWith(DECKSWAIT.says.who)).toBe(true);
    says(`Its note ends: "${DECKSWAIT.says.who}"`);
    const entry = page.sections.find((s) => s.heading === 'ENEMY FLEETS TO ATTACK')!.rows.find((r) => r.title === '4th Fleet')!;
    expect([entry.lines, entry.buttons.map((b) => [b.label, b.act])]).toEqual([['At sea, off Wake Island.', 'Very likely to win: 3.0 to 1.'], [['ATTACK', `open:fleetattack:${f.id}:${foe.id}`], ['STRIKE FROM THE AIR', `open:${plan}`]]]);
    says('ENEMY FLEETS TO ATTACK: the entry "4th Fleet" reads "At sea, off Wake Island." and "Very likely to win: 3.0 to 1.", with two buttons beside it, ATTACK and STRIKE FROM THE AIR');
    expect(orders.filter((l) => l === 'scroll-to\tSTRIKE FROM THE AIR')).toHaveLength(2);
    expect(orders).toContain('press\tATTACK');
    const attack = TC().page(`fleetattack:${f.id}:${foe.id}`) as unknown as { title: string; headline: string; top: { label: string }[]; sections: { heading: string; text?: string }[] };
    expect([attack.title, attack.headline, attack.top.map((b) => b.label)]).toEqual(['ATTACK THE 4TH FLEET?', 'Very likely to win: 3.0 to 1, about 100% to win', ['SEND THEM IN', 'CALL IT OFF']]);
    says('the card ATTACK THE 4TH FLEET?, headed "Very likely to win: 3.0 to 1, about 100% to win"');
    const fast = 'The 4th Fleet is a fast scouting force: left to your admiral at the month\'s end, it would most likely keep its distance. This order brings it to battle now.';
    expect(attack.sections.find((s) => s.heading === 'WORTH KNOWING')!.text!.startsWith(fast)).toBe(true);
    says(`Under WORTH KNOWING it begins: "${fast}" Its button SEND THEM IN is left alone`);
  });

  it('with no strike planned his admirals fly it as the month ends; in July he flies his own from the fleet\'s page; in August he holds them back, and the order stands', () => {
    load();
    expect(TC().view().round.bright).toBe(1);
    says('1 army at the front still has moves left: the first press shows the nudge');
    expect(orders.filter((l) => l.startsWith('end-month'))).toEqual(['end-month', 'end-month\t\tdoes', 'end-month', 'end-month\t\tdoes', 'end-month', 'end-month\t\tdoes']);
    const e = TC().endMonth() as Month;
    expect(TC().view().date).toBe('July 1943');
    expect(e.month.staff.map((x) => x.text)).toContain(late);
    says(`July 1943, and the month's card says who flew it: among your staff's lines "${late}"`);
    // (Which story leads this card has moved with the ship list: a British landing at Zamboanga until 25 December 2026,
    // the strike itself while only the island rows were on, and the landing again since "Grounded aircraft burn less"
    // is on with them, 26 December 2026. The strike is then an entry among the card's rows.)
    const lead = e.month.lead!;
    expect([lead.stamp, lead.headline]).toEqual(['WON', 'British troops land at Zamboanga from the sea']);
    const hit = e.month.rows.find((r) => r.place === 'The 4th Fleet')!;
    expect([hit.tag, hit.text, hit.figures.map((x) => `${x.value} ${x.label}`)]).toEqual(['HIT', '235 bombers struck the fleet at sea.', ['3 ships sunk']]);
    says('in the news the entry "The 4th Fleet", marked HIT: "235 bombers struck the fleet at sea." with "3 ships sunk"');
    says('The card leads with a British landing at Zamboanga, stamped WON');
    says('the landing again since "Grounded aircraft burn less" is on with them');
    // July: the enemy fleet is still there, and the row is back.
    expect([mine()?.t, mine()?.tone]).toEqual(['YOUR CARRIERS CAN STRIKE A FLEET', 1]);
    says('the list again shows, in amber, YOUR CARRIERS CAN STRIKE A FLEET');
    const g = game(), f = kept(), wing = g.airFleets.find((w) => w.ship === f.id && w.kind === 'bmr')!, foe = g.fleets.find((x) => x.nat === 'JAP' && x.name === '4th Fleet')!;
    const id = `plan:fleet:${foe.id}:${wing.id}`;
    const foes = (): Entry[] => (TC().page(`fleet:${f.id}`) as Page).sections.find((s) => s.heading === 'ENEMY FLEETS TO ATTACK')?.rows ?? [];
    const entry = foes().find((r) => r.title === '4th Fleet')!;
    expect([entry.lines[1], entry.buttons.map((b) => [b.label, b.act])]).toEqual(['Very likely to win: 5.6 to 1.', [['ATTACK', `open:fleetattack:${f.id}:${foe.id}`], ['STRIKE FROM THE AIR', `open:${id}`]]]);
    says('the entry "4th Fleet" now reads "Very likely to win: 5.6 to 1.", with ATTACK and STRIKE FROM THE AIR beside it');
    expect(orders).toContain('press\tSTRIKE FROM THE AIR');
    const p = TC().page(id) as Page, c = p.card!;
    expect([p.title, c.verdict, c.what, c.fly.label, c.fly.ok, c.fly.act]).toEqual(['FLEET STRIKE: THE 4TH FLEET', 'Very likely to succeed', '2 cruisers, 3 destroyers and 7 submarines', 'FLY THE RAID', true, `raid:fleet:${foe.id}:${wing.id}`]);
    says('the same card as the row opens, FLEET STRIKE: THE 4TH FLEET, "Very likely to succeed", against "2 cruisers, 3 destroyers and 7 submarines"');
    expect(c.effects).toBe('About 4.4 bombs and torpedoes should hit. That should sink 1 destroyer, with a chance of 70% for a cruiser. Carriers and battleships are aimed at first, and every ship hit leaves the fleet less fit for sea.');
    says(`It reads "${c.effects}" The button FLY THE RAID`);
    expect(orders).toContain('press\tFLY THE RAID\tdoes');
    const did = TC().act(c.fly.act) as { ok: boolean; note: string; open: string };
    expect([did.ok, did.note, /^airreport:\d+$/.test(did.open)]).toEqual([true, 'One cruiser and 1 destroyer of the 4th Fleet are sunk.', true]);
    const rep = TC().page(did.open) as Page;
    expect([plain(rep.title), rep.headline, rep.note]).toEqual(['THE RAID REPORT · WATERS OFF WAKE ISLAND', 'Air strike on the 4th Fleet: unopposed', 'July 1943. One cruiser and 1 destroyer of the 4th Fleet are sunk. The raid lost 5 aircraft. No fighters came up.']);
    says('the report opens: THE RAID REPORT · WATERS OFF WAKE ISLAND, headed "Air strike on the 4th Fleet: unopposed". It reads "July 1943. One cruiser and 1 destroyer of the 4th Fleet are sunk. The raid lost 5 aircraft. No fighters came up."');
    expect(mine()).toBeUndefined();
    says('The row of the carriers is gone from the chief\'s list: the strike is planned and flown');
    // (a wing that has flown offers no second strike this month)
    expect(foes().flatMap((r) => r.buttons.map((b) => b.label))).not.toContain('STRIKE FROM THE AIR');
    expect(TC().view().round.bright).toBe(2);
    says('2 armies at the front still have moves left: the first press shows the nudge');
    const n = TC().endMonth() as Month;
    expect(TC().view().date).toBe('August 1943');
    expect(n.month.staff.some((x) => /Pacific Carrier Fleet/.test(x.text))).toBe(false);
    says('August 1943, and no line of your staff says the admirals flew the Pacific Carrier Fleet\'s aircraft: the strike was his own');
    // August: no enemy fleet is in reach, and no row asks him about shipping. (Until 26 December 2026 his admirals
    // would have flown at the shipping in the Marshalls here. With "Grounded aircraft burn less" on, Japan's fighters
    // there are stood down, and a strike that meets none weighs under the admirals' bar, carriers.json ai.worth.)
    expect(decksWaiting(game(), 'USA')).toEqual([]);
    expect(mine()).toBeUndefined();
    expect(list().some((r) => /CARRIER/.test(r.t))).toBe(false);
    says('No row of the list speaks of the carriers now: no enemy fleet is in their reach, and shipping has no row');
    // He holds them back: the strike wing's own page, and its order to rest and refit.
    expect(orders).toContain(`open-page\tgroup:${wing.id}`);
    const group = (): Page => TC().page(`group:${wing.id}`) as Page;
    const orders0 = group().sections.find((s) => s.heading === 'STANDING ORDERS')!.rows;
    expect([group().title, group().headline]).toEqual(['PACIFIC CARRIER FLEET STRIKE WING', '368 bombers aboard the Pacific Carrier Fleet']);
    says('the strike wing\'s own page, PACIFIC CARRIER FLEET STRIKE WING, headed "368 bombers aboard the Pacific Carrier Fleet"');
    const rest = orders0.find((r) => r.title === 'Rest and refit')!;
    expect([rest.lines.join(' '), rest.buttons.map((b) => [b.label, b.act])]).toEqual(['Stands down: it regains 35% readiness a month in place of 15%. It does not fly, and does not meet raids. New aircraft come aboard only while the fleet lies in harbour. Stood down it is not counted over a battle, and from the month after the order it burns a quarter of its oil.', [['GIVE THIS ORDER', `job:${wing.id}:rest`]]]);
    says('Under STANDING ORDERS the entry "Rest and refit" reads "Stands down: it regains 35% readiness a month in place of 15%. It does not fly, and does not meet raids. New aircraft come aboard only while the fleet lies in harbour. Stood down it is not counted over a battle, and from the month after the order it burns a quarter of its oil." with the button GIVE THIS ORDER');
    // (the one button of that page with those words: the step's press finds it)
    expect(group().sections.flatMap((s) => s.rows).flatMap((r) => r.buttons).filter((b) => b.label === 'GIVE THIS ORDER')).toHaveLength(1);
    expect(orders).toContain('press\tGIVE THIS ORDER\tdoes');
    const given = TC().act(rest.buttons[0].act) as { ok: boolean; note: string; open: string };
    expect([given.ok, given.note, given.open]).toEqual([true, 'Pacific Carrier Fleet strike wing has its new orders.', `group:${wing.id}`]);
    says('The note says: "Pacific Carrier Fleet strike wing has its new orders."');
    expect(group().sections.find((s) => s.heading === 'STANDING ORDERS')!.rows.find((r) => r.title === 'Rest and refit')!.buttons.map((b) => b.label)).toEqual(['ITS ORDERS NOW']);
    expect(group().note.endsWith('Resting and refitting.')).toBe(true);
    says('"Rest and refit" is now marked ITS ORDERS NOW, and the line under the headline ends "Resting and refitting."');
    expect(TC().view().round.bright).toBe(2);
    const s = TC().endMonth() as Month;
    expect(TC().view().date).toBe('September 1943');
    expect(s.month.staff.some((x) => /Pacific Carrier Fleet/.test(x.text))).toBe(false);
    says('September 1943, and no line of your staff says the admirals flew the Pacific Carrier Fleet\'s aircraft: they were held back');
    expect(list().some((r) => /CARRIER/.test(r.t))).toBe(false);
    says('the map, with no row for the carriers');
    // A month on, the order stands.
    expect(orders).toContain(`open-page\twings:${f.id}`);
    const w = TC().page(`wings:${f.id}`) as Page;
    expect([w.title, w.headline]).toEqual(['THE AIRCRAFT OF THE PACIFIC CARRIER FLEET', '8 carriers: 608 of 624 aircraft aboard']);
    says('THE AIRCRAFT OF THE PACIFIC CARRIER FLEET, headed "8 carriers: 608 of 624 aircraft aboard"');
    const sw = w.sections.flatMap((x) => x.rows).find((r) => r.title === 'Pacific Carrier Fleet strike wing')!;
    expect(sw.lines[0]).toBe('368 of 384 strike aircraft. Reaches 450 km. Readiness 100%.');
    expect(sw.lines[1].startsWith('Stood down to rest and refit.')).toBe(true);
    says('Its strike wing reads "368 of 384 strike aircraft. Reaches 450 km. Readiness 100%." and, under it, begins "Stood down to rest and refit."');
    expect(game().airFleets.find((x) => x.id === wing.id)!.mission).toBe('rest');
  }, 900000);

  it('the Options steps open the shelf the switch stands on', () => {
    expect(orders.slice(-4)).toEqual(['press\tMENU', 'press\tOPTIONS', 'press\tTHE SEA', 'press\tBACK TO THE WAR']);
    expect(read(`${SRC}Campaign/CampaignPlayerController.cpp`)).toContain('Add(TEXT("deckswaitrule"), TEXT("Your own carriers wait for you")');
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("deckswaitrule"), TEXT("sea") }');
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("sea"), TEXT("THE SEA")');
    says('the switch "Your own carriers wait for you" reads ON');
  });
});
