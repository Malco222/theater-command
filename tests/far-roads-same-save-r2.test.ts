// Japan's war plans (release 2, src/campaign/roads.ts), switched off, is the war it was: byte for byte.
//
// A whole-world war is started as the 3D game starts one (the bridge's own TC.start with the front door's level and
// depth for a seat, then the ship list through TC.r2Ship: the steps of /mnt/project-files/gates/gamestart.ts
// `bridgeStart`, which a test here cannot import), and played twelve months, seated Japan passing every month and with
// nobody seated. The whole save is read at the start and after every month and its fingerprint (sha256 of the save's
// text) is held against the one the same steps gave on fdfde960, the head this rule was built on, before a line of it
// was written (tests/roads-base-fdfde960.json). Twelve months end long before Japan's staff has a force to strike
// with, so the war nobody plays is also played on to its thirty-fourth month, through the strike south (month 30 on
// this seed) and four months of its landings and fronts, and its save held against the same head's.
//
// With the switch ON the rule writes nothing in those first twelve months but its own flag: this seed's staff has no
// cause to prepare in them (the muster, 22 December 2026: its press stays under its favoured road's bar, and no
// force of the plan stands before it prepares): with that flag struck the save is the same. (A seed whose staff
// prepares in 1940 differs from the month it begins: tests/far-muster-r2.test.ts.)
//
// The fixture was written by this file itself on the untouched tree (ROADS_BASE=write); it is never written in an
// ordinary run, and a run that finds none fails.
//
// The reference was retaken on 654b5391 (22 December 2026). The rule for the depots of a cut-off army (cutoff.ts,
// 88a6e39f and 4eb88cf8) has no switch and changes every whole-world war, so the old one no longer held; on 3ed28dcc,
// the last head before that rule, this test passed whole against it. The label in the fixture keeps the first head's name.
// Retaken again on 17c71d29 the same day: how far an army is fed inside China (cutoff.json `inland` and `rivers`,
// 36c28665) has no switch either. With those two at nothing (0 and an empty list) this test passed whole on that head
// against the reference before.
// And its last fingerprint, month thirty-four, on b51fad45 the same day: a landing on a far-side island leaves two marks
// (navy.ts landCorps, for staff.ts againGuard), with no switch either. With the marks struck out this test passed
// whole on that head against the reference before.
// Retaken on 4403d99f9 (24 December 2026, the mends after the campaign feel playtest). Two of them have no switch and
// change words a save keeps, and nothing else in it: the war diary's quiet months (diary.ts: fifteen sentences, and the
// month's news from abroad) and the grammar of the patience lines (bargains.ts: "its Swiss goods go to its enemies",
// not "whose Swiss goods goes"). Both wars were played on 1f1a453a8 (the joined tree d90eda932, on which this test
// passed whole) and on that head, and every month's save laid beside its fellow, field by field: seated Japan's
// differ in ten entries of stories.diary and the ten headlines that carry them, and in nothing else; the war nobody
// plays is the same to the byte through month twenty-four, and at month thirty-four differs in the text of two
// headlines (the United Kingdom's patience with Switzerland, and with Turkey), so its first twelve fingerprints stand
// as they were and only the last was taken again.
// Retaken on the third round of those mends (24 December 2026, the playtest's second look). One of them has no switch
// and changes words a save keeps, and nothing else in it: the war diary no longer says "Quiet on every front" of a
// month in which a land, sea, air or shore report of the player's own stands (diary.ts quietWords), so a Japan at war
// in China gets another quiet sentence, and the sentences after it move on with it. Both wars were played on 46dc6506b
// (on which this test passed whole) and on that round's joined tree, every month's save laid beside its fellow, field
// by field: the war nobody plays is the same to the byte in all its saves (thirty-five, to month thirty-four);
// seated Japan's are the same to the byte through month four, and from month five differ in three entries of
// stories.diary (January, February and April 1940) and the three headlines that carry them, and in nothing else. So
// only seated Japan's fingerprints five to twelve were taken again.
// Retaken on the fourth round (24 December 2026, the Pacific playtest). Two of its mends have no switch: the war cabinet
// picks a town or a head it can hope to get (government.ts, find J23: a town no corps of his has come near is passed
// over), and the chief's list remembers how many months a row of the empty ministries has stood. Both wars were played
// on e245a99cf (on which this test passed whole) and on that round's joined tree, every month's save laid beside its
// fellow, field by field: seated Japan's differ in flags.todoStood, and from month three in the town of one directive
// (Linchwan, not Ningpo: gov.dir, gov.asked, gov.log, the two headlines and the month card's line that name it), and
// in nothing else; the war nobody plays is the same to the byte. So only seated Japan's fingerprints were taken again.
// Retaken on the campaign feel's fifth round (24 December 2026, the playtester's third look, be659d26c). One of its mends
// has no switch: an order of the war cabinet to take a town remembers how many troops held it on the day it was given
// (government.ts, gov.dir.foes), so that it can be withdrawn once no attack can win. Both wars were played on that
// round's joined tree, and seated Japan's months three to seven, while such an order stood, differ from the old
// fingerprints in that one field: with "foes":0 taken out of them all thirteen saves are the same to the byte. The war
// nobody plays is the same as it was. So only seated Japan's fingerprints three to seven were taken again.
// Retaken on the mends after the playtest of the small countries (25 December 2026, 7fe2c014f). One of them has no switch
// and changes a sentence a save keeps, and nothing else in it: aircraft that leave a field bombed shut are told as "With
// the airfield at Lille knocked out, ... falls back to", where the news said "With Lille lost" of a town that stood
// (air.ts, find 21). Both wars were played on 5c8d93b5f (on which this test passed whole) and on 7008b0ce4, every month's
// save laid beside its fellow, field by field: they differ in those headlines alone (fourteen of them by month twelve, thirty-five by month thirty-four),
// seated Japan's from month eight and the war nobody plays from month nine. So only those fingerprints were taken again.
// Retaken on the plain words of the seventh round (25 December 2026, tests/plain-words-r2.test.ts). They have no switch and
// change sentences a save keeps, and nothing else in it: "took <1% more damage" is "less than 1%", a fleet is "the Home
// Fleet" but "Force H", and "Romania sells Romanian oil for Italy to Germany" is "Romanian oil to Germany". Both wars were
// played on fbd087cf1 (on which this test passed whole) and on that head with those words, the one nobody plays to
// month thirty-four, every month's save laid beside its fellow, field by field: they differ in the texts of air reports
// and headlines alone. So all the fingerprints were taken again but the one of the war nobody plays on its first day.
// Retaken on 26 December 2026 (3310ead0e, an army lifted home finds a harbour with room). It has no switch: where the
// capital is full, game.ts refuge() takes a corps on to its country's nearest harbour that has room. Both wars were
// played on bb211919c (on which this test passed whole) and on that head, every month's save laid beside its fellow,
// field by field: in June 1940 (July in the war nobody plays) III Corps (BEF), lifted from France, lies in Kent, not as the sixth corps in
// London, and nothing else differs that month; what follows, follows from there. So the fingerprints from that month on
// were taken again: seated Japan's nine to twelve, and those of the war nobody plays from ten on.
// Retaken on the words of the campaign's screens (26 December 2026, tests/screen-words-r2 and its fellows). They have no
// switch, and change sentences a save keeps, and nothing else in it. Both wars were played on 277687fa1 (on which this test
// passed whole) and on the joined tree cea80853d, and every month's save laid beside its fellow, field by field: they
// differ in the results and lines of the shore, air and land reports and in the headlines that carry them ("wore down
// Corridor Group", not "cut the organisation of Corridor Group"; "Attacking fighters up 8%", not "Attacker up 8%"; no
// line for commanders where neither side has one), and in nothing else. So every fingerprint but the first of the war
// nobody plays was taken again.
// Retaken on the join of 26 December 2026 with the update's b16999400. One change in it has no switch and changes sentences a
// save keeps, and nothing else in it: the lines of a land battle's report name green and trained men and the losses in
// plainer words (f03629e10: "Attackers with some battles behind them, defenders new to battle"). Both wars were played on
// a84a3cd39 (on which this test passed whole) and on the joined tree 3c90ef917, every month's save laid beside its fellow,
// field by field: they differ in the reports' lines alone (the first save of the war nobody plays, which has none, is the same).
// Retaken on the figures and words of the campaign's screens, second round (26 December 2026, tests/same-figures-r2). They
// have no switch, and change sentences a save keeps, and nothing else in it. Both wars were played on cdd826027 (on which
// this test passed whole), on a89685505 and on 4ab6b0d2a, and every month's save laid beside its fellow, field by field.
// From the first to the second only the lines of a land battle's report differ ("2 divisions' worth", not "2.0"); from the
// second to the third the air reports' lines ("none of their fighters can meet the raid", not "about 0"; "1 fighter shot
// down"), the headlines that carry them, a comma in the navy staff's sentence and the figure that staff keeps of it
// (flags dk:said:navy). The first save of the war nobody plays has none of them and is the same.
// Retaken on the campaign's fourth batch of mends (26 December 2026, 7af51dd03). Two changes in it have no switch and change
// sentences a save keeps, and nothing else in it: a battle's report says "2 divisions' worth", not "2.0", and an order of
// the war cabinet speaks of a chance ("gives you all but certain success"), not of odds. Both wars were played on 467be9a94
// (on which this test passed whole) and on that head, the one nobody plays to month thirty-four, every month's save laid
// beside its fellow, field by field: they differ in the reports' lines, seated Japan's order and the headlines that carry it.
// And once more on the join of that batch with the round named above (101ff9b83), whose words and one figure are the whole difference.
// Retaken on the join of 26 Dec 09:15Z (8161d553a): only the words of small raids in reports and headlines changed ("by less than 1%: too few aircraft got through"), held field by field.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { createHash } from 'node:crypto';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { existsSync, readFileSync, writeFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { loadGame, saveGame } from '../src/campaign/save';
import { passMonth, runTurnAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const sha = (text: string): string => createHash('sha256').update(text).digest('hex');
const FIXTURE = new URL('./roads-base-fdfde960.json', import.meta.url);
const WRITE = (globalThis as { process?: { env?: Record<string, string | undefined> } }).process?.env?.ROADS_BASE === 'write';
const SEED = 17, MONTHS = 12, LONG = 34;
/** The rules that ship ON in Release2Ship.cpp on fdfde960 (its CampaignRule rows with bShips true, in the file's order), copied. */
const SHIP = ['spydroprule', 'spycoverrule', 'spyradiorule', 'dummyrule', 'armsrule', 'swaprule', 'liesrule', 'nicknames', 'marked', 'taskforcerule',
  'rearguardrule', 'rearbridgesrule', 'shadowrule', 'voyagelogrule', 'seaminesrule', 'heavyseasrule', 'shadowrelayrule', 'fleetwhyrule', 'settledtownsrule',
  'secondyardrule', 'towntitlesrule', 'bombedbuildingsrule', 'townsgrowrule', 'governorsrule', 'sheltersrule', 'railtownsrule', 'evacworksrule',
  'builderssoldiersrule', 'crewrollrule', 'diaryrule', 'interceptsrule', 'bargainsrule', 'splitsalerule', 'borderwatchrule', 'surplusrule', 'vetcadresrule',
  'rushrule', 'refillrule', 'retrainrule', 'owncorpsrule', 'traitsrule', 'habitsrule', 'handdownrule', 'groupsrule', 'columns', 'logistics:lorryShift',
  'logistics:wagons', 'logistics:dumps', 'seekoncerule', 'rousedrule'];

/** The war the bridge starts, as gamestart.ts `bridgeStart` asks for it: the whole world, the door's level and depth for a seat, the ship list twice. */
function bridgeStart(human: string | null, on = false): Game {
  const o: Record<string, unknown> = { view: 'grand', human, seed: SEED, world: true, ship: SHIP.slice() };
  if (human) {
    const door = TC().starts() as { level?: string; depth?: string };
    if (door.level) o.level = door.level;
    if (door.depth) o.depth = door.depth;
  }
  TC().start(o);
  TC().r2Ship(SHIP);
  if (on) expect((TC().act('roadsrule:on') as { ok: boolean }).ok).toBe(true);
  return loadGame((TC().save() as { text: string }).text)!;
}

/** The war's fingerprints, at the start and after each month: of the save as it is, and of the save read back in and written again. */
function play(human: string | null, on = false, months = MONTHS): { raw: string[]; back: string[]; flag: boolean; g: Game } {
  const g = bridgeStart(human, on);
  const raw: string[] = [], back: string[] = [];
  let flag = true;
  const note = (): void => {
    const text = saveGame(g);
    raw.push(sha(text));
    const copy = loadGame(text)!;
    if (on) { flag = flag && copy.flags.roads === 1; delete copy.flags.roads; }
    back.push(sha(saveGame(copy)));
  };
  note();
  for (let m = 0; m < months; m++) {
    if (human) passMonth(g); else runTurnAI(g);
    note();
  }
  expect(g.turn).toBe(1 + months);
  return { raw, back, flag, g };
}

interface Base { head: string; seed: number; months: number; long: number; ship: string[]; JAP: string[]; none: string[]; noneBack: string[]; noneLong: string; struck: number }
const base = (): Base => JSON.parse(readFileSync(FIXTURE, 'utf8') as string) as Base;

// (Not a test of an ordinary run, and not listed in one: laid only when the fixture is asked for.)
if (WRITE) describe('the fixture, written on the untouched tree', () => {
  it('writes the fingerprints of the wars', () => {
    const jap = play('JAP'), none = play(null), long = play(null, false, LONG);
    expect(long.raw.slice(0, MONTHS + 1)).toEqual(none.raw);
    writeFileSync(FIXTURE, `${JSON.stringify({ head: 'fdfde960', seed: SEED, months: MONTHS, long: LONG, ship: SHIP, JAP: jap.raw, none: none.raw, noneBack: none.back, noneLong: long.raw[LONG], struck: long.g.flags['st:done:JAP:south'] ?? 0 } satisfies Base, null, 1)}\n`);
  }, 1800000);
});

if (!WRITE) describe('Japan\'s war plans, switched off, is the same save every month', () => {
  it('the fixture is there, and is of this war', () => {
    expect(existsSync(FIXTURE)).toBe(true);
    const b = base();
    expect([b.head, b.seed, b.months, b.long, b.ship]).toEqual(['fdfde960', SEED, MONTHS, LONG, SHIP]);
    expect([b.JAP.length, b.none.length, b.noneBack.length]).toEqual([MONTHS + 1, MONTHS + 1, MONTHS + 1]);
    // (Twelve months of war: no two months' saves are one save.)
    expect(new Set(b.JAP).size).toBe(MONTHS + 1);
    expect(new Set(b.none).size).toBe(MONTHS + 1);
    // (And the longer war's last save is of a war in which the strike south has fallen.)
    expect(b.struck).toBeGreaterThan(MONTHS);
    expect(b.struck).toBeLessThan(LONG);
  });

  it('seated Japan, the switch off: the same save as on fdfde960, at the start and after each of twelve months', () => {
    expect(play('JAP').raw).toEqual(base().JAP);
  }, 600000);

  it('nobody seated, the switch off: the same save as on fdfde960 after each of twelve months, and after thirty-four, the strike south fallen', () => {
    const b = base(), war = play(null, false, LONG);
    expect(war.raw.slice(0, MONTHS + 1)).toEqual(b.none);
    expect(war.g.flags['st:done:JAP:south']).toBe(b.struck);
    expect(war.raw[LONG]).toBe(b.noneLong);
  }, 900000);

  it('nobody seated, the switch ON: for twelve months the same save but for the switch\'s own flag (no road has its force yet)', () => {
    const b = base(), war = play(null, true);
    expect(war.flag).toBe(true);
    expect(war.back).toEqual(b.noneBack);
    // (And the flag is all that keeps the save itself from being the same: with it in, no month's fingerprint is the base's.)
    expect(war.raw.filter((h, i) => h === b.none[i])).toEqual([]);
  }, 600000);
});
