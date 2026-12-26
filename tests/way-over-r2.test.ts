// The way to an enemy overseas (release 2, row wayover, ON since 26 December 2026 by the coordinator's choice; src/campaign/wayover.ts,
// wayoverrule.ts, navy.ts hisWay and coverHis, Rules/moves-way.ts). On the saved game of America in July 1944 from the
// late wars' playtest of 26 December 2026: Japan still stood in January 1946 in that war, with six corps of three
// divisions in Pennsylvania that no road led from to any front and Kushiro three seas from Honolulu.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { marchOf } from '../src/campaign/marches';
import { plannedCrossing } from '../src/campaign/navy';
import { loadGame } from '../src/campaign/save';
import { standing, wayNow, waysOver } from '../src/campaign/wayover';
import { WAYOVER, wayOverOn } from '../src/campaign/wayoverrule';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
// (the 3D game sets these three before it loads the rules, CampaignSession.cpp)
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; flags.TC_HOLD_ORDER = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; delete flags.TC_HOLD_ORDER; });
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const SRC = '../unreal/TheaterCommand/Source/TheaterCommand/';
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
const SHIP: string[] = [];
for (const m of read(`${SRC}Release2Ship.cpp`).matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const NAME = 'usa-1944-07-no-way-to-japan';
/** The saved game as the 3D game loads it: the ship list's ON rows, of which this rule is not one (the saved game carries its switch). */
function load(): void {
  TC().load(gunzipSync(readFileSync(new URL(`../unreal/TheaterCommand/Tools/pacific_run/saves/${NAME}.json.gz`, import.meta.url))).toString());
  TC().r2Ship(SHIP);
}
const game = () => loadGame(TC().save().text)!;
interface Button { label: string; act: string; ok: boolean; tip: string }
interface Row { nat: string; title: string; lines: string[]; tones: string[]; buttons: Button[] }
interface Section { heading: string; text: string; rows: Row[] }
const page = (): { headline: string; sections: Section[] } => TC().page('moves');
const way = (): Section | undefined => page().sections.find((s) => s.heading.startsWith('THE WAY TO '));
const at = (name: string): number => game().regions.find((r) => r.name === name)!.id;

describe('the way to an enemy overseas', () => {
  it('is on in the ship list by the coordinator\'s choice, and the saved game carries it on as well', () => {
    expect(SHIP).toContain('wayoverrule');
    expect(read(`${SRC}Release2Ship.cpp`)).toMatch(/TEXT\("wayover"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("wayoverrule"\), true,/);
    load();
    const g = game();
    expect([g.human, TC().view().date, wayOverOn(g), TC().view().wayover]).toEqual(['USA', 'July 1944', true, true]);
  });

  it('names the crossing: the shore a road leads from to Tokyo, the harbour, who would go and what bars it', () => {
    load();
    const p = page(), s = way()!;
    expect(p.headline.startsWith('A way to Japan by sea. ')).toBe(true);
    // (before the shores he could land on today)
    expect(p.sections.map((x) => x.heading).slice(0, 2)).toEqual(['THE WAY TO JAPAN', 'SHORES YOU COULD LAND ON  \u00B7  2']);
    expect(s.text).toBe('Your army cannot march to Japan: it must cross the sea. This is the crossing your staff would take. The landing itself is always your own order.');
    const [row] = s.rows;
    expect([row.nat, row.title]).toEqual(['JAP', 'Honolulu to Kushiro  \u00B7  six marches from Tokyo']);
    expect(row.lines).toEqual([
      'From Kushiro a road leads to Tokyo, six marches on. It is three seas from Honolulu, your harbour, and the crossing your ships can make most safely.',
      'You cannot see who holds Kushiro. Aircraft based near it or agents would show you before you sail.',
      'Five corps would go: XXIII Corps, XIX Corps, XX Corps, XXI Corps and XXII Corps. None is at Honolulu yet; they could be there in about two months. Your ships carry eight corps a month.',
      'Japanese fighters hold the sky over Kushiro, and no invasion fleet can cross under them. Win the sky there first. As things stand about 7 in 100 of the men would be caught at sea.',
      'No ground of yours is near enough for your fighters, so only a carrier fleet can win that sky. In a month of closed sky theirs stay down and a landing can sail (August: cloud or clear, 2 chances in 5 each; closed, 1 in 5).',
      'Once it is your plan, your admirals keep a fleet off the beach and clear the sea on the way and your air staff fights for the sky over it.',
    ]);
    expect(row.tones).toEqual(['', 'amber', '', 'amber', '', 'muted']);
    expect(row.buttons.map((b) => [b.label, b.act, b.ok])).toEqual([['MAKE THIS THE PLAN', `moves:way:${at('Honolulu')}.${at('Kushiro')}`, true], ['GO THERE', `goto:region:${at('Kushiro')}`, true]]);
    expect(row.buttons[0].tip).toBe('Names this crossing as your plan and orders the five corps to Honolulu. Nobody lands yet: the landing stays your own order, given from Honolulu when you are ready.');
  });

  it('gives the campaign\'s own row the same way in a few words', () => {
    load();
    const g = game(), n = wayNow(g)!;
    expect({ ...n, corps: n.corps.map((c) => c.name) }).toEqual({
      foe: 'JAP', harbour: at('Honolulu'), beach: at('Kushiro'), corps: ['XXIII Corps', 'XIX Corps', 'XX Corps', 'XXI Corps', 'XXII Corps'], months: 2, planned: false,
      wanting: ['the sky over Kushiro, which enemy fighters hold', '5 more corps on the quay at Honolulu'],
    });
    // (real corps, not guard posts: every one of them is of WAYOVER.corps divisions or more)
    expect(n.corps.every((c) => c.divs * c.str >= WAYOVER.corps)).toBe(true);
    // (the reading is the month's advice: asked again, nothing is worked out twice)
    expect(waysOver(g)).toBe(waysOver(g));
  });

  it('one press names it as his plan and sends the corps, and the page then shows the plan and not a second force', () => {
    load();
    const act = way()!.rows[0].buttons[0].act, did = TC().act(act) as { ok: boolean; note: string };
    expect(did.ok).toBe(true);
    expect(did.note).toBe('The crossing from Honolulu to Kushiro is your plan now. Five corps go to Honolulu, the last there in about a month. From next month your admirals clear the sea for it, and your air staff fights for the sky over the beach. The landing itself stays your own order.');
    const g = game(), plan = plannedCrossing(g, 'USA')!;
    expect([plan.from.name, plan.to.name]).toEqual(['Honolulu', 'Kushiro']);
    const w = waysOver(g)[0], st = standing(g, w);
    expect(w.planned).toBe(true);
    // (the five he sent are the force: one came in by sea at once, four are on the road and the sea)
    expect(w.force.map((x) => x.c.name).sort()).toEqual(['XIX Corps', 'XX Corps', 'XXI Corps', 'XXII Corps', 'XXIII Corps']);
    expect([st.there.map((c) => c.name), st.coming.length, st.rest.length]).toEqual([['XXIII Corps'], 4, 0]);
    for (const c of st.coming) expect(g.regions[marchOf(g, c)].name).toBe('Honolulu');
    const s = way()!, [row] = s.rows;
    expect(page().headline.startsWith('Your landing at Kushiro is being prepared. ')).toBe(true);
    expect(s.text).toBe('Your army cannot march to Japan: it must cross the sea. This is how your plan stands. The landing itself is always your own order.');
    expect(row.lines[2]).toBe('Five corps would go: XXIII Corps, XIX Corps, XX Corps, XXI Corps and XXII Corps. One corps stands at Honolulu, four are on the way. Your ships carry eight corps a month.');
    expect(row.lines[4]).toMatch(/ so only a carrier fleet can win that sky: your admirals bring yours up\. /);
    expect([row.lines[5], row.tones[5]]).toEqual(['This crossing is your plan. While it is your plan, your admirals keep a fleet off the beach and clear the sea on the way and your air staff fights for the sky over it.', 'good']);
    expect(row.buttons.map((b) => b.label)).toEqual(['DROP THE PLAN', 'PICK UP THE ARMY', 'GO THERE']);
  }, 120000);

  it('his admirals bring the battle fleet out of harbour to the sea off the beach, and dropping the plan sends them back to their own work', () => {
    load();
    const fleet = () => { const g = game(), f = g.fleets.find((x) => x.name === 'Pacific Fleet')!; return [f.ships.bb, f.stance, f.stance === 'port' ? '' : g.seas[f.zone].name]; };
    // (sixteen battleships at Midway, in port because enemy bombers command the seas in their reach)
    expect(fleet()).toEqual([16, 'port', '']);
    TC().act(way()!.rows[0].buttons[0].act);
    TC().endMonth();
    expect(TC().view().date).toBe('August 1944');
    expect(fleet()).toEqual([16, 'patrol', 'Kurile Waters']);
    const did = TC().act('moves:way:drop') as { ok: boolean; note: string };
    expect([did.ok, did.note]).toEqual([true, 'The plan is dropped. Your admirals and your air staff go back to their own work; the corps on their way to the quay march on.']);
    expect(plannedCrossing(game(), 'USA')).toBeNull();
    expect(way()!.rows[0].buttons[0].label).toBe('MAKE THIS THE PLAN');
  }, 300000);

  it('switched off, nothing is named and nothing is read', () => {
    load();
    const off = TC().act('wayoverrule:off') as { ok: boolean; note: string };
    expect([off.ok, off.note]).toEqual([true, WAYOVER.says.off]);
    expect([TC().view().wayover, way(), waysOver(game()), wayNow(game())]).toEqual([false, undefined, [], null]);
    expect((TC().act('moves:way:1.2') as { ok: boolean; note: string })).toMatchObject({ ok: false, note: WAYOVER.says.off });
    const on = TC().act('wayoverrule:on') as { ok: boolean; note: string };
    expect([on.ok, on.note, !!way()]).toEqual([true, WAYOVER.says.on, true]);
  });

  it('has its Options row on the armies\' shelf, read from the view, and flipped by the row\'s own act', () => {
    const pc = read(`${SRC}Campaign/CampaignPlayerController.cpp`);
    expect(pc).toContain('Add(TEXT("wayoverrule"), TEXT("The way to an enemy overseas")');
    expect(pc).toContain('Now.bWayOver ? TEXT("ON") : TEXT("OFF"), Now.bWayOver);');
    expect(pc).toContain('Id == TEXT("wayoverrule") ? Now.bWayOver');
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("wayoverrule"), TEXT("armies") }');
    expect(read(`${SRC}Campaign/CampaignSession.cpp`)).toContain('Object->TryGetBoolField(TEXT("wayover"), Out.bWayOver);');
    expect(read(`${SRC}Campaign/CampaignView.h`)).toContain('bool bWayOver = false;');
  });
});
