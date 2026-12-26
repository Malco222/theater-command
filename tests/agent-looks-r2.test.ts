// SEND AN AGENT TO LOOK: a shore nobody has looked at gets a row and one button (release 2; the newcomer's night of 26 December
// 2026). Of six shores MOVE THE ARMY said "You cannot see what stands there ... agents would show you", and the way there led
// over the SPIES page, its agents' cards and the map.
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { computeSupply, placeName } from '../src/campaign/game';
import { pull, shoresNow } from '../src/campaign/goodshores';
import { handOver, staffMonth } from '../src/campaign/desks';
import { abroad, agentsOf, atWork } from '../src/campaign/intel';
import { loadGame, saveGame } from '../src/campaign/save';
import { NIGHT } from '../src/campaign/nightpresses';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Button { label: string; act: string; ok: boolean; tip: string }
interface Page { headline: string; top: Button[]; sections: { heading: string; text: string; rows: { title: string; lines: string[]; buttons: Button[] }[] }[] }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const read = (name: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${name}`, import.meta.url), 'utf8') as string;
const war = (): Game => loadGame((TC().save() as { text: string }).text)!;
const page = (): Page => TC().page('moves') as Page;
const act = (what: string): { ok: boolean; note: string } => { const d = TC().act(what, -1) as { ok: boolean; note: string }; return { ok: d.ok, note: d.note }; };
const SHIP: string[] = [];
for (const m of read('Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const doors = globalThis as { TC_BUILD_DOOR?: unknown; TC_HOME_FRONT?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { doors.TC_HOME_FRONT = 1; doors.TC_BUILD_DOOR = 1; doors.TC_HOLD_ORDER = 1; });
afterEach(() => { delete doors.TC_BUILD_DOOR; delete doors.TC_HOME_FRONT; delete doors.TC_HOLD_ORDER; });

/** Britain in November 1940: a front in Egypt, an army at home, and Germany across the Channel. */
function britain(change: (g: Game) => void = () => {}): Game {
  TC().load(read('Tools/map_feel/feel3-uk-nov1940.save.json')); TC().r2Ship(SHIP);
  const g = war(); change(g); computeSupply(g);
  TC().load(saveGame(g)); TC().r2Ship(SHIP);
  return war();
}
const shores = () => page().sections.find((x) => x.heading.startsWith('SHORES YOU COULD LAND ON'));

describe('a shore nobody has looked at', () => {
  it('has a row that sends a spare agent there at one press, and then says that one is on the way', () => {
    const g = britain(), dark = shoresNow(g)!.dark, none = new Set<number>();
    const r = shores()!.rows.find((x) => x.title.endsWith('nobody has looked'))!, b = r.buttons.find((x) => x.label === 'SEND AN AGENT TO LOOK')!;
    const [, , who, to] = b.act.split(':').map(Number);
    expect(dark).toContain(to);
    // (His aim is Mersa Matruh, beside his own front: no landing serves it, so the shore worth the most is named.)
    expect(pull(g, g.regions[to], none)).toBe(Math.max(...dark.map((id) => pull(g, g.regions[id], none))));
    expect(r.lines[0]).not.toContain('your next aim');
    const spy = agentsOf(g, 'UK').find((a) => a.id === who)!;
    expect([abroad(g, spy), spy.mission]).toEqual([false, 'guard']);
    expect(act(b.act)).toEqual({ ok: true, note: `Agent ${spy.name} sets out for ${placeName(g.regions[to].name)}. The first report comes next month.` });
    const then = shores()!.rows.find((x) => x.title.startsWith(placeName(g.regions[to].name)))!;
    expect(then.title).toContain('an agent is on the way');
    expect(then.buttons).toEqual([]);
    expect(act(b.act).ok).toBe(false);
  }, 60000);

  it('is the one nearest to an aim only a landing can reach', () => {
    const g = britain((x) => { Object.assign(x.flags, { 'aim:open': 1, 'aim:at': x.byName.Paris.id }); }), paris = g.byName.Paris, dark = shoresNow(g)!.dark;
    const far = (id: number): number => Math.hypot(g.regions[id].x - paris.x, g.regions[id].y - paris.y), near = [...dark].sort((a, b) => far(a) - far(b))[0];
    const r = shores()!.rows.find((x) => x.title.endsWith('nobody has looked'))!;
    expect(r.title.startsWith(placeName(g.regions[near].name))).toBe(true);
    expect(r.lines[0]).toMatch(/^The nearest of them to Paris, your next aim\. /);
  }, 60000);

  it('has none with that taken out (data/campaign/nightpresses.json), and the text still names the shores', () => {
    NIGHT.agent = false;
    try {
      britain();
      expect(shores()!.rows.some((x) => x.title.endsWith('nobody has looked'))).toBe(false);
      expect(shores()!.text).toContain('Not listed');
    } finally { NIGHT.agent = true; }
  }, 60000);

  it('has none where his last agent at home would leave', () => {
    britain((x) => { const home = agentsOf(x, 'UK').filter((a) => !abroad(x, a)); x.intel.agents = x.intel.agents.filter((a) => !home.slice(1).includes(a)); });
    expect(shores()!.rows.some((x) => x.title.endsWith('nobody has looked'))).toBe(false);
  }, 60000);

  it('keeps the agent he sent for three months, though the staff runs the secret service', () => {
    britain();
    const b = shores()!.rows.find((x) => x.title.endsWith('nobody has looked'))!.buttons[0], [, , who, to] = b.act.split(':').map(Number);
    expect(act(b.act).ok).toBe(true);
    /** The agent after one month of the staff's desk, `gone` months after its arrival, with nobody at home to hunt; `his`: as the player's own order. */
    const later = (gone: number, his: boolean): { reg: number; mission: string } => {
      const g = war(), spy = agentsOf(g, 'UK').find((a) => a.id === who)!;
      handOver(g, 'spies', true);
      for (const a of agentsOf(g, 'UK')) if (a !== spy && !abroad(g, a)) { a.mission = 'guard'; a.ready = g.turn; }
      g.turn = spy.ready + gone;
      if (!his) delete spy.own;
      expect(atWork(g, spy)).toBe(true);
      spy.mission = 'rail';
      staffMonth(g);
      return { reg: spy.reg, mission: spy.mission };
    };
    expect(later(0, true)).toEqual({ reg: to, mission: 'rail' });
    expect(later(2, true)).toEqual({ reg: to, mission: 'rail' });
    expect(later(0, false)).not.toEqual({ reg: to, mission: 'rail' });
    expect(later(3, true)).toEqual(later(3, false));
  }, 60000);
});
