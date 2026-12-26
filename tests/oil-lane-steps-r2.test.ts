// The Mac's picture steps of the OIL page and a lane that a closed sea stops (Tools/pacific_run/oil-lane.steps.txt):
// every sentence that file tells the Mac's reader to look for is asked of the rules here, on the saved game that lies
// gzipped beside it, loaded as the 3D game loads it (the ship list's ON rows; the saved game carries the switch of
// "Grounded aircraft burn less" in itself, so the scene reads the same whether that row ships on or off), so that a
// change of words, or a rules change that moves the scene, is seen here before a Mac run is read against a stale file.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { groundedOn } from '../src/campaign/grounded';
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
const steps = read(`${DIR}oil-lane.steps.txt`);
const orders = steps.split('\n').filter((l) => l && !l.startsWith('#'));
const plain = (t: string): string => t.replace(/\s+/g, ' ');
const notes = plain(steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' '));
const says = (sentence: string): void => { expect(notes).toContain(plain(sentence)); };
const SHIP: string[] = [];
for (const m of read(`${SRC}Release2Ship.cpp`).matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const NAME = 'jap-1943-08-oil-lane-shut';
function load(): void {
  expect(orders).toContain(`load\t${NAME}.json\tdoes`);
  TC().load(gunzipSync(readFileSync(new URL(`${DIR}saves/${NAME}.json.gz`, import.meta.url))).toString());
  TC().r2Ship(SHIP);
}
const game = () => loadGame(TC().save().text)!;
interface Row { k: string; t: string; tip: string; tone?: number }
interface Entry { title: string; lines: string[]; buttons: { label: string; act: string }[] }
interface Page { title: string; headline: string; sections: { heading: string; rows: Entry[] }[] }
const list = (): Row[] => TC().view().todo as Row[];
const page = (): Page => TC().page('oil') as Page;
const can = (): Entry[] => page().sections.find((s) => s.heading === 'WHAT YOU CAN DO')!.rows;
const comes = (): { heading: string; lane: [string, string] } => {
  const s = page().sections.find((x) => x.heading.startsWith('COMES IN'))!;
  const r = s.rows.find((x) => x.title.startsWith('The southern oil lane'))!;
  return { heading: plain(s.heading), lane: [plain(r.title), r.lines.join(' ')] };
};
const resting = (): number => game().airFleets.filter((f) => f.nat === 'JAP' && f.mission === 'rest').length;
const STOPPED = 'Stopped: the southern oil lane, 11.4 a month. The Luzon Strait is closed to the ships of Japan. The Pacific Carrier Fleet and the Asiatic Fleet of the United States hold it. 1st Air Division, 2nd Air Brigade and 4th Air Brigade stand down within reach of it: back on patrol they should open it. Flying again they burn about 1.4 more oil a month, and your oil is short. The Mobile Fleet at Guam could also fight them there: its own page gives it 4.9 to 1 against the Pacific Carrier Fleet.';
const DID = 'Three air groups are back on patrol over the Luzon Strait: 1st Air Division, 2nd Air Brigade and 4th Air Brigade. It is open to your ships again as things stand. Eight air groups still stand down.';

describe('the picture steps of the oil lane that a closed sea stops say what the rules give', () => {
  it('loads its one saved game as written, with the switch of the air groups\' rest on in the save', () => {
    expect(orders.filter((l) => /^(start|load)\t/.test(l))).toEqual([`load\t${NAME}.json\tdoes`]);
    expect(orders).toHaveLength(9);
    says('ONE launch, 9 steps');
    load();
    const g = game();
    expect([g.human, TC().view().date, stopOf(g), groundedOn(g), TC().view().grounded, resting()]).toEqual(['JAP', 'August 1943', 3, true, true, 11]);
    says('history stop 3');
    says('Japan, August 1943');
    says('eleven air groups stood down');
    const row = list().find((r) => r.k === 'page:oil')!;
    expect([row.t, row.tone]).toEqual(['THE OIL HAS RUN OUT', 2]);
    says('In the chief\'s list, in red: THE OIL HAS RUN OUT');
    expect(orders.filter((l) => l === 'press\tTHE OIL HAS RUN OUT')).toHaveLength(2);
  });

  it('the page names the sea that stops the lane, who holds it and the groups that would open it, with the order beside it', () => {
    load();
    expect(page().headline).toBe('Run out: only 53% of the need was met as this month opened');
    says('headed "Run out: only 53% of the need was met as this month opened"');
    const rows = can();
    expect([plain(rows[0].title), rows[0].lines.join(' '), rows[0].buttons.map((b) => [b.label, b.act.replace(/\d+$/, '')])]).toEqual(['The southern oil lane \u00B7 up to 11.4 a month', STOPPED, [['BACK ON PATROL OVER THAT SEA', 'ground:sea:'], ['THE MOBILE FLEET', 'open:fleet:']]]);
    says(`the first entry is titled "The southern oil lane \u00B7 up to 11.4 a month" and reads: "${STOPPED}"`);
    says('Beside it the buttons BACK ON PATROL OVER THAT SEA and THE MOBILE FLEET');
    expect((TC().page('oil') as unknown as { note: string }).note.split('\n')[1]).toBe('Full, they would hold 760.7 at this month\'s rate of use.');
    says('Under the headline, its second line: "Full, they would hold 760.7 at this month\'s rate of use."');
    const kept = 'Aircraft burn 8.2 a month. Three air groups on patrol have had nothing to fly at since last month, but their patrol covers the Luzon Strait and the Yellow Sea, which your shipping lanes cross and the enemy contests: they are left up. A group you order to REST AND REFIT, on its own page, flies nothing, and from the month after burns a quarter of its oil.';
    const up = rows.find((r) => r.lines.join(' ').startsWith('Aircraft burn'))!;
    expect([up.title, up.lines.join(' ').trim(), up.buttons]).toEqual(['Where it goes', kept, []]);
    says(`an entry "Where it goes" reads: "${kept}"`);
    expect(comes()).toEqual({ heading: 'COMES IN EACH MONTH · 2.9', lane: ['The southern oil lane · 0', 'The Luzon Strait is closed to the ships of Japan.'] });
    says('Under COMES IN EACH MONTH · 2.9 the line "The southern oil lane · 0" reads "The Luzon Strait is closed to the ships of Japan."');
  });

  it('the order puts back only the groups in reach of that sea, and the lane sails again', () => {
    load();
    expect(orders).toContain('press\tBACK ON PATROL OVER THAT SEA\tdoes');
    const act = can()[0].buttons[0].act;
    const did = TC().act(act) as { ok: boolean; note: string; open: string };
    expect([did.ok, did.open, did.note]).toEqual([true, 'oil', DID]);
    says(`The note says: "${DID}"`);
    expect(resting()).toBe(8);
    const rows = can();
    expect(rows.some((r) => r.lines.join(' ').startsWith('Stopped: the southern oil lane'))).toBe(false);
    says('the stopped lane\'s entry is gone');
    const raid = rows.find((r) => r.lines.join(' ').startsWith('Raiders sink'))!;
    expect([plain(raid.title), raid.lines.join(' ').trim()]).toEqual(['Lost to raiders \u00B7 2.4 a month', 'Raiders sink 21% of what the southern oil lane carries, 2.4 a month. No fleet of yours can save much of it: more destroyers would, and fewer enemy submarines.']);
    says('an entry titled "Lost to raiders \u00B7 2.4 a month" reads "Raiders sink 21% of what the southern oil lane carries, 2.4 a month. No fleet of yours can save much of it: more destroyers would, and fewer enemy submarines."');
    expect(comes()).toEqual({ heading: 'COMES IN EACH MONTH · 11.9', lane: ['The southern oil lane · 9', '79% getting through'] });
    says('under COMES IN EACH MONTH · 11.9 the line "The southern oil lane · 9" reads "79% getting through"');
  });

  it('the month ends on the second press, and in September the lane still runs', () => {
    load();
    expect(TC().view().round.bright).toBe(22);
    says('22 armies at the front still have moves left: the first press shows the nudge');
    expect(orders.filter((l) => l.startsWith('end-month'))).toEqual(['end-month', 'end-month\t\tdoes']);
    TC().act(can()[0].buttons[0].act);
    const e = TC().endMonth() as { month?: { lead?: { headline?: string } } };
    expect(TC().view().date).toBe('September 1943');
    expect(e.month?.lead?.headline).toBe('Hankow is lost');
    says('September 1943, and the month\'s card, which leads "Hankow is lost"');
    const row = list().find((r) => r.k === 'page:oil' && r.tone === 2)!;
    expect(row.t).toBe('THE OIL HAS RUN OUT');
    says('In the chief\'s list, still in red: THE OIL HAS RUN OUT');
    expect(page().headline).toBe('Run out: only 62% of the need was met as this month opened');
    says('headed now "Run out: only 62% of the need was met as this month opened"');
    const stopped = can().filter((r) => r.lines.join(' ').startsWith('Stopped:'));
    expect(stopped.map((r) => [r.title, r.lines.join(' ').slice(0, 27)])).toEqual([['Lost for good', 'Stopped: the American trade']]);
    says('No entry speaks of a stopped lane but the American trade\'s, under "Lost for good"');
    expect(comes()).toEqual({ heading: 'COMES IN EACH MONTH · 12.1', lane: ['The southern oil lane · 9.2', '81% getting through'] });
    says('Under COMES IN EACH MONTH · 12.1 the line "The southern oil lane · 9.2" reads "81% getting through"');
    expect(orders.filter((l) => l === 'close')).toHaveLength(3);
  });
});
