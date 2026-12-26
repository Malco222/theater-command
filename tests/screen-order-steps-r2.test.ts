// The Mac's picture steps of the destroyers sent to screen another fleet (Tools/pacific_run/screen-order.steps.txt):
// every sentence that file tells the Mac's reader to look for is asked of the rules here, on the saved game that lies
// gzipped beside it, loaded as the 3D game loads it (the ship list's ON rows), so that a change of words, or a rules
// change that moves the scene, is seen here before a Mac run is read against a stale file.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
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
const steps = read(`${DIR}screen-order.steps.txt`);
const orders = steps.split('\n').filter((l) => l && !l.startsWith('#'));
const plain = (t: string): string => t.replace(/\s+/g, ' ');
const notes = plain(steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' '));
const says = (sentence: string): void => { expect(notes).toContain(plain(sentence)); };
const SHIP: string[] = [];
for (const m of read(`${SRC}Release2Ship.cpp`).matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const NAME = 'usa-1943-11-carriers-bare';
function load(): void {
  expect(orders).toContain(`load\t${NAME}.json\tdoes`);
  TC().load(gunzipSync(readFileSync(new URL(`${DIR}saves/${NAME}.json.gz`, import.meta.url))).toString());
  TC().r2Ship(SHIP);
}
const game = () => loadGame(TC().save().text)!;
interface Entry { title: string; lines: string[]; buttons: { label: string; act: string; ok: boolean }[] }
interface Page { title: string; headline: string; note: string; sections: { heading: string; text?: string; rows: Entry[] }[] }
const page = (id: number): Page => TC().page(`fleet:${id}`) as Page;
const block = (p: Page) => p.sections.find((s) => s.heading === 'DESTROYERS FOR ITS SCREEN')!;
const SENT = '13 destroyers leave the Pacific Fleet as the 1st Escort Fleet, due at Wake in December 1943. They join the Pacific Carrier Fleet the month they are in.';
const JOINED = '13 destroyers of the 1st Escort Fleet join the Pacific Carrier Fleet off the Carolines: it has 20 of the 21 its heavy ships need.';

describe('the picture steps of the destroyers sent to screen another fleet say what the rules give', () => {
  it('loads its one saved game as written: America, November 1943, the carriers with seven destroyers', () => {
    expect(orders.filter((l) => /^(start|load)\t/.test(l))).toEqual([`load\t${NAME}.json\tdoes`]);
    expect(orders).toHaveLength(11);
    says('ONE launch, 11 steps');
    load();
    const g = game();
    expect([g.human, TC().view().date, stopOf(g)]).toEqual(['USA', 'November 1943', 3]);
    says('history stop 3');
    says('America, November 1943');
    const f = (name: string) => g.fleets.find((x) => x.nat === 'USA' && x.name === name)!;
    const cv = f('Pacific Carrier Fleet');
    expect([cv.id, cv.ships.cv, cv.ships.ca, cv.ships.bb, cv.ships.dd, f('Pacific Fleet').ships.dd, f('Atlantic Fleet').ships.dd]).toEqual([40, 9, 4, 0, 7, 149, 152]);
    says('nine carriers and four cruisers of the Pacific Carrier Fleet patrol off the Carolines with seven destroyers, while the Pacific Fleet has 149 and the Atlantic Fleet 152');
    expect(orders.filter((l) => l === 'open-page\tfleet:40')).toHaveLength(2);
  });

  it('the fleet\'s page offers the destroyers of three other fleets, each in one order', () => {
    load();
    const p = page(40);
    expect([p.title, p.headline]).toEqual(['PACIFIC CARRIER FLEET', 'Patrolling the waters off the Carolines']);
    says('PACIFIC CARRIER FLEET, headed "Patrolling the waters off the Carolines"');
    const gap = '20 ships, readiness 75%. Badly short of destroyers: it has 7 destroyers where its heavy ships need 20. Another fleet can send them: DESTROYERS FOR ITS SCREEN, below.';
    expect(p.note).toContain(gap);
    says(`"${gap}"`);
    expect(p.sections.slice(0, 2).map((s) => s.heading)).toEqual(['ITS SHIPS', 'DESTROYERS FOR ITS SCREEN']);
    says('The second block on the page, after ITS SHIPS, is headed DESTROYERS FOR ITS SCREEN and has three entries');
    const rows = block(p).rows;
    expect(rows.map((r) => [r.title, r.lines, r.buttons.map((b) => [b.label, b.act, b.ok])])).toEqual([
      ['Pacific Fleet', ['149 destroyers, 59 of them needed round its own heavy ships. Patrolling the waters off the Aleutians.', 'They sail for Wake, due in December 1943, and join it the month they are in.'], [['SEND 13 DESTROYERS', 'fleetscreen:40:39', true]]],
      ['Asiatic Fleet', ['3 destroyers, 2 of them needed round its own heavy ships. Patrolling the Natuna Sea.', 'It sails for Wake, due in January 1944, and joins it the month it is in.'], [['SEND 1 DESTROYER', 'fleetscreen:40:42', true]]],
      ['Atlantic Fleet', ['152 destroyers, 14 of them needed round its own heavy ships. In harbour in Hampshire.', 'They sail for Wake, due in February 1944, and join it the month they are in.'], [['SEND 13 DESTROYERS', 'fleetscreen:40:18', true]]],
    ]);
    for (const r of rows) { says(`"${r.title}" reads "${r.lines[0]}" and "${r.lines[1]}"`); }
    says('with the button SEND 13 DESTROYERS. "Asiatic Fleet"');
    says('with the button SEND 1 DESTROYER. "Atlantic Fleet"');
    says('with a second button SEND 13 DESTROYERS');
    expect(orders).toContain('scroll-to\tSEND 13 DESTROYERS');
  });

  it('the press sends thirteen from the Pacific Fleet as a fleet of his own, and both pages say so', () => {
    load();
    expect(orders).toContain('press\tSEND 13 DESTROYERS\tdoes');
    // (the first button so named on the page is the Pacific Fleet's)
    const first = block(page(40)).rows.flatMap((r) => r.buttons).find((b) => b.label === 'SEND 13 DESTROYERS')!;
    expect(first.act).toBe('fleetscreen:40:39');
    says('(the first so named: the Pacific Fleet\'s)');
    const did = TC().act(first.act) as { ok: boolean; note: string; open: string; made: number; joined: number };
    expect([did.ok, did.open, did.made, did.joined, did.note]).toEqual([true, 'fleet:40', 52, -1, SENT]);
    says(`The note says: "${SENT}"`);
    expect(orders).toContain('open-page\tfleet:52');
    const p = page(40);
    const now = 'Badly short of destroyers: it has 7 destroyers where its heavy ships need 20. 13 more are on their way: DESTROYERS FOR ITS SCREEN, below.';
    expect(p.note).toContain(now);
    says(`its note now says "${now}"`);
    expect([block(p).text, block(p).rows]).toEqual(['13 destroyers of the 1st Escort Fleet are due at Wake in December 1943 and join it then.', []]);
    says('that block has no entry left, only the line "13 destroyers of the 1st Escort Fleet are due at Wake in December 1943 and join it then."');
    const d = page(52);
    expect(d.title).toBe('1ST ESCORT FLEET');
    const bound = '13 ships, readiness 75%. Sent to screen the Pacific Carrier Fleet: it joins the month it is in, due in December 1943. Any other order of yours ends that.';
    expect(d.note).toContain(bound);
    says(`1ST ESCORT FLEET. Its note says, among the rest: "${bound}"`);
    const g = game();
    expect([g.fleets.find((x) => x.id === 39)!.ships.dd, g.fleets.find((x) => x.id === 52)!.ships.dd, g.fleets.find((x) => x.id === 40)!.ships.dd]).toEqual([136, 13, 7]);
  });

  it('the month ends on the second press, and in December they have joined', () => {
    load();
    expect(TC().view().round.bright).toBe(3);
    says('3 armies at the front still have moves left: the first press shows the nudge');
    expect(orders.filter((l) => l.startsWith('end-month'))).toEqual(['end-month', 'end-month\t\tdoes']);
    TC().act('fleetscreen:40:39');
    const e = TC().endMonth() as { month?: { lead?: { headline?: string } }; headlines: { text: string }[] };
    expect(TC().view().date).toBe('December 1943');
    expect(e.month?.lead?.headline).toBe('The 2nd Fleet is struck from the air');
    says('December 1943, and the month\'s card, which leads "The 2nd Fleet is struck from the air"');
    expect(e.headlines.map((h) => h.text)).toContain(JOINED);
    says(`Among the month's news is the line "${JOINED}"`);
    const g = game();
    expect(g.fleets.some((x) => x.id === 52)).toBe(false);
    expect(Object.keys(g.flags).filter((k) => k.startsWith('screen'))).toEqual([]);
    expect((TC().view().todo as { t: string; tip: string }[]).some((r) => /Escort Fleet/.test(r.t + r.tip))).toBe(false);
    says('No row of the chief\'s list asks what the 1st Escort Fleet should do: it is no more');
    const p = page(40);
    const then = '34 ships, readiness 85%. Thinly screened: it has 20 destroyers where its heavy ships need 21. Another fleet can send them: DESTROYERS FOR ITS SCREEN, below.';
    expect(p.note).toContain(then);
    says(`"${then}"`);
    expect(block(p).rows.map((r) => [r.title, r.buttons.map((b) => b.label)])).toEqual([['Pacific Fleet', ['SEND 1 DESTROYER']], ['Asiatic Fleet', ['SEND 1 DESTROYER']], ['Atlantic Fleet', ['SEND 1 DESTROYER']]]);
    says('Each of the three entries now carries the button SEND 1 DESTROYER');
    expect(orders.filter((l) => l === 'close')).toHaveLength(3);
  });
});
