// Bring the reserves up (release 2; the third campaign playtest of 24 December 2026, find 1: "Marching armies up by hand
// is most of a big country's clicking"). Of Germany's 2,254 presses in 60 months 62% were march orders, two in three of
// them a rear corps sent to the front, one army at a time. What is asked, each through the game's own functions:
//
// 1. The page MOVE THE ARMY says who would go where before anything is ordered: the thinnest place against the enemy he
//    can see first, never more corps than a place has room for, those on their way counted.
// 2. One press at its head sends them all, one on a row sends those; each order is the march a click on the map gives.
// 3. Who stays: the capital's garrison, a coast an enemy could land on, the border of a country that is no friend, an
//    army told to hold its line, and a corps no road of his side's leads from: counted, and not ordered.
// 4. The chief's list has a row for it while three corps or more wait and the front has room; it stops no quiet run.
// 5. Asking changes nothing, and a war nobody plays is the same war.
import { describe, expect, it } from 'vitest';
import { addCorps, allied, atWar, capture, createGame, removeCorps, roomForAll } from '../src/campaign/game';
import { sightOf } from '../src/campaign/intel';
import { farRoad, marchOf } from '../src/campaign/marches';
import { quietRowClass } from '../src/campaign/quiet';
import { RESERVE_FAR, RESERVE_QUIET, planReserves, reservesOf, shareOut } from '../src/campaign/reserves';
import { atFront, holdArmy } from '../src/campaign/round';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Button { label: string; act: string; ok: boolean; tip: string }
interface PageLike { id: string; title: string; headline: string; note: string; top: Button[]; sections: { heading: string; text: string; rows: { title: string; lines: string[]; buttons: Button[] }[] }[] }
interface Bridge {
  load(text: string): unknown;
  view(): { todo: { k: string; t: string; tip: string; tone?: number }[]; corps: { id: number; reg: number; marchTo: number }[]; pages: { id: string; label: string }[] };
  page(id: string, region?: number): PageLike | null;
  act(action: string, region?: number): { ok: boolean; note: string };
  endMonth(): { headlines: { text: string; nat: string }[] };
  save(): { text: string };
}
const TC = (globalThis as Record<string, unknown>).TC as Bridge;

const ME = 'FRA';
/** September 1939, France's player up with his first month in front of him, at war with Germany along the Saar. */
const START = ((): string => {
  const g = startOpen(createGame(25, ME));
  let guard = 0;
  while (!humanUp(g) && guard++ < 400) stepAI(g);
  beginHuman(g);
  return saveGame(g);
})();
const at = (g: Game, name: string): number => g.byName[name].id;
const REAR = ['Limousin', 'Poitou', 'Berry', 'Auvergne'];
/** The same month with two more corps in each of four provinces of the south-west. */
function rear(): { g: Game; put: Corps[] } {
  const g = loadGame(START)!, put: Corps[] = [];
  for (const name of REAR) for (let k = 0; k < 2; k++) put.push(addCorps(g, ME, `Rear Corps ${name} ${k}`, 'inf', 3, at(g, name), {}));
  return { g, put };
}
/** The same with every corps' moves for the month spent, so that a march takes its months. */
function tired(): { g: Game; put: Corps[] } {
  const x = rear();
  for (const c of x.g.corps) if (c.nat === ME) c.ap = 0;
  return x;
}
const now = (): Game => loadGame(TC.save().text)!;
const section = (p: PageLike, head: string): PageLike['sections'][number] => p.sections.find((x) => x.heading.startsWith(head))!;
const count = (t: string): number => Number(/\d+/.exec(t)?.[0] ?? 0);

describe('who would go where, before anything is ordered', () => {
  it('sends the corps of the rear to the front, the thinnest place first, with room for each and a road to it', () => {
    const { g, put } = rear();
    const seen = sightOf(g, ME), plan = planReserves(g)!;
    expect(plan.now.eve).toBe(false);
    for (const c of put) expect(plan.now.waiting.map((x) => x.id)).toContain(c.id);
    const sent = plan.goals.flatMap((x) => x.send.map((w) => w.c));
    // (Alsace and Lorraine have room for three each beside the two that hold them. The rest are counted, not ordered.)
    expect(sent.length).toBe(Math.min(plan.now.waiting.length, plan.now.places));
    expect(sent.length).toBeGreaterThanOrEqual(6);
    expect(new Set(sent.map((c) => c.id)).size).toBe(sent.length);
    expect(sent.length + plan.full.length + plan.far.length).toBe(plan.now.waiting.length);
    for (const x of plan.goals) {
      const r = g.regions[x.front.region];
      expect(allied(g, ME, r.ctrl)).toBe(true);
      expect(r.nb.some((j) => atWar(g, ME, g.regions[j].ctrl) || g.regions[j].units.some((u) => atWar(g, ME, u.nat)))).toBe(true);
      expect(roomForAll(g, r, [...x.front.coming, ...x.send.map((w) => w.c)])).toBe(true);
      // (What is said to stand beside it is what he can see.)
      const seenFoes = r.nb.reduce((n, j) => n + (seen[j] ? g.regions[j].units.filter((u) => !u.dead && u.kind !== 'fort' && atWar(g, ME, u.nat)).length : 0), 0);
      if (!seenFoes) expect(x.front.weight === 0 || x.front.foes > 0).toBe(true);
      for (const w of x.send) { expect(farRoad(g, w.c, r.id)!.cost).toBe(w.cost); expect(w.months).toBeLessThanOrEqual(RESERVE_FAR); }
      // A place with nobody seen beside it is asked for a guard, no army.
      if (!x.front.weight && !x.front.dark) expect(x.front.held.length + x.front.coming.length + x.send.length).toBeLessThanOrEqual(Math.max(RESERVE_QUIET, x.front.held.length));
    }
    // The thinnest first: the enemy's weight over what stands there.
    const thin = plan.goals.map((x) => x.front.weight / (x.front.held.reduce((n, c) => n + c.divs * c.str, 0) + 1));
    expect(thin[0]).toBeGreaterThanOrEqual(thin[thin.length - 1]);
  });

  it('gives a place the corps with the shortest road, and none to a place that is full or already spoken for', () => {
    const { g, put } = rear();
    const plan = planReserves(g)!, f = plan.now.room.find((x) => x.weight > 0 && x.held.length <= 3)!;
    const far = put[0], near = addCorps(g, ME, 'Near Corps', 'inf', 3, at(g, 'Champagne'), {});
    const one = shareOut(g, [far, near], [{ ...f, held: g.regions[f.region].units.filter((u) => !u.dead) }]);
    expect(one.goals[0].send[0].c.id).toBe(near.id);
    // (Corps on their way fill it: nobody else is sent.)
    const coming = Array.from({ length: 5 }, () => far);
    const none = shareOut(g, [near], [{ ...f, coming }]);
    expect(none.goals).toEqual([]);
    expect(none.full.map((c) => c.id)).toEqual([near.id]);
  });

  it('asking changes nothing in the war', () => {
    const { g } = rear();
    TC.load(saveGame(g));
    const before = TC.save().text;
    expect(TC.page('moves')!.title).toBe('MOVE THE ARMY');
    TC.view();
    expect(TC.save().text).toBe(before);
  });
});

describe('one press', () => {
  it('sends them all: each corps marches to the place shown, goes on by itself, and stands at the front months later', () => {
    const { g } = tired();
    TC.load(saveGame(g));
    const p = TC.page('moves')!, all = p.top.find((b) => b.act === 'moves:send')!;
    const n = count(all.label);
    expect(all.label).toBe(`SEND ${n} CORPS UP`);
    expect(n).toBeGreaterThanOrEqual(6);
    const plan = planReserves(now())!, from = new Map(plan.goals.flatMap((x) => x.send.map((w) => [w.c.id, w.c.reg] as const)));
    const goalOf = new Map(plan.goals.flatMap((x) => x.send.map((w) => [w.c.id, x.front.region] as const)));
    expect(goalOf.size).toBe(n);
    const did = TC.act('moves:send');
    expect(did.ok).toBe(true);
    expect(did.note).toMatch(new RegExp(`^${n} corps are on the road to \\d+ places at the front: .*the last in about .+ more\\. Any other order ends a march\\.$`));
    const after = now();
    for (const [id, to] of goalOf) { const c = after.corps.find((x) => x.id === id)!; expect(c.reg === to || marchOf(after, c) === to).toBe(true); }
    // The page now shows them on their way, and none of them waits.
    const next = TC.page('moves')!;
    expect(count(section(next, 'ON THEIR WAY').heading)).toBe([...goalOf].filter(([id, to]) => after.corps.find((x) => x.id === id)!.reg !== to).length);
    expect(reservesOf(after)!.waiting.some((c) => goalOf.has(c.id))).toBe(false);
    for (let m = 0; m < 4; m++) TC.endMonth();
    const later = now();
    const stand = later.corps.filter((c) => !c.dead && goalOf.has(c.id));
    expect(stand.length).toBeGreaterThan(0);
    // (None of them is left where it waited, and most stand at the front.)
    expect(stand.some((c) => c.reg === from.get(c.id))).toBe(false);
    expect(stand.filter((c) => atFront(later, c.reg)).length).toBeGreaterThanOrEqual(Math.ceil(stand.length / 2));
  }, 60_000);

  it('a row sends its own, and STOP THEM ends their marches where they stand', () => {
    const { g } = tired();
    TC.load(saveGame(g));
    const row = section(TC.page('moves')!, 'BRING THE RESERVES UP').rows.find((r) => r.buttons.some((b) => /^moves:send:/.test(b.act)))!;
    const press = row.buttons.find((b) => /^moves:send:/.test(b.act))!, to = Number(press.act.split(':')[2]), n = count(row.title.split('\u00B7')[1]);
    expect(press.label).toBe(n === 1 ? 'SEND THIS ONE' : `SEND THESE ${n}`);
    expect(row.buttons.some((b) => b.act === `goto:region:${to}`)).toBe(true);
    const were = planReserves(now())!.goals.find((x) => x.front.region === to)!.send.map((w) => w.c.id);
    expect(TC.act(press.act).ok).toBe(true);
    const mid = now(), bound = mid.corps.filter((c) => marchOf(mid, c) >= 0);
    expect(bound.every((c) => were.includes(c.id) && marchOf(mid, c) === to)).toBe(true);
    expect(bound.length).toBeGreaterThan(0);
    const stop = TC.act(`moves:stop:${to}`);
    expect(stop.ok).toBe(true);
    expect(stop.note).toMatch(/ stops? at .+ and waits? for your orders\.$/);
    const end = now();
    expect(end.corps.some((c) => marchOf(end, c) >= 0)).toBe(false);
  });
});

describe('who stays', () => {
  it('the capital keeps a corps, an army told to hold holds, and corps with no road are counted', () => {
    const { g, put } = rear();
    (globalThis as Record<string, unknown>).TC_HOLD_ORDER = true;
    expect(holdArmy(g, at(g, 'Poitou'), true)).toBeGreaterThanOrEqual(2);
    const isle = addCorps(g, ME, 'Island Corps', 'inf', 3, at(g, 'Corsica'), {}), worn = addCorps(g, ME, 'Worn Corps', 'inf', 3, at(g, 'Berry'), {});
    worn.str = 0.3;
    for (let k = 0; k < 2; k++) addCorps(g, ME, `Paris Corps ${k}`, 'inf', 3, at(g, 'Paris'), {});
    const plan = planReserves(g)!, waits = new Set(plan.now.waiting.map((c) => c.id));
    const why = (c: Corps): string | undefined => plan.now.stays.find((x) => x.corps.includes(c))?.why;
    for (const c of put.filter((x) => x.reg === at(g, 'Poitou'))) { expect(waits.has(c.id)).toBe(false); expect(why(c)).toBe('held'); }
    expect(why(worn)).toBe('worn');
    expect(['sea', 'coast']).toContain(why(isle));
    const paris = g.regions[at(g, 'Paris')].units.filter((c) => !c.dead && !waits.has(c.id) && c.kind !== 'eng');
    expect(paris.length).toBeGreaterThanOrEqual(1);
    TC.load(saveGame(g));
    const stay = section(TC.page('moves')!, 'BRING THE RESERVES UP').rows.find((r) => / where they are$/.test(r.title))!;
    expect(stay.lines).toContain('1 corps is under half strength and rests: Berry.');
    expect(stay.lines.some((l) => /by your order: /.test(l) && l.includes('Poitou'))).toBe(true);
  });

  it('with the front they can march to full they are told so, whatever room there is beyond the sea', () => {
    // (Played: nine corps at Lwow were said to have no friendly road once the front had filled, for want of one to Africa.)
    const { g, put } = rear(), tunis = g.byName.Tunis;
    for (const u of [...tunis.units, ...(tunis.garr ?? [])]) removeCorps(g, u);
    capture(g, tunis, 'GER');
    TC.load(saveGame(g));
    expect(TC.act('moves:send').ok).toBe(true);
    const h = now(), plan = planReserves(h)!, left = put.filter((c) => plan.now.waiting.some((x) => x.id === c.id));
    expect(plan.now.fronts.some((f) => !f.weight && f.region !== at(h, 'Alsace') && f.region !== at(h, 'Lorraine'))).toBe(true);
    expect(left.length).toBeGreaterThanOrEqual(3);
    for (const c of left) expect(plan.full.some((x) => x.id === c.id)).toBe(true);
    expect(plan.goals.flatMap((x) => x.send).filter((w) => left.some((c) => c.id === w.c.id))).toEqual([]);
    expect(section(TC.page('moves')!, 'BRING THE RESERVES UP').text).toMatch(/ corps find no place: .*the front is full\. They wait at /);
  });

  it('nobody is sent for a country at peace with everyone and no war of its own to come, and nothing outside his month', () => {
    const g = loadGame(START)!;
    g.nations[ME].atWar = [];
    g.nations.GER.atWar = g.nations.GER.atWar.filter((x) => x !== ME);
    TC.load(saveGame(g));
    expect(TC.view().todo.some((r) => r.k === 'page:moves')).toBe(false);
  });
});

describe("the chief's list", () => {
  it('has one row for them while the front has room, a chore that stops no quiet run, and it goes once they are sent', () => {
    const { g } = rear();
    TC.load(saveGame(g));
    const rows = TC.view().todo.filter((r) => r.k === 'page:moves');
    expect(rows.length).toBe(1);
    const n = reservesOf(now())!.waiting.length;
    expect(rows[0].t).toBe(`${n} CORPS WAIT IN THE REAR`);
    expect(rows[0].t.length).toBeLessThanOrEqual(34);
    expect(rows[0].tone).toBeUndefined();
    expect(rows[0].tip).toMatch(new RegExp(`^${n} corps stand behind the front with no order: .+ The front has room( for \\d+ of them)?, first of all at .+\\. Open MOVE THE ARMY to see who would go where and send them at one press\\.`));
    // (HOLD THIS LINE is named only where the order can be given.)
    const flags = globalThis as Record<string, unknown>, was = flags.TC_HOLD_ORDER;
    flags.TC_HOLD_ORDER = false;
    expect(TC.view().todo.find((r) => r.k === 'page:moves')!.tip + TC.page('moves')!.note).not.toContain('HOLD THIS LINE');
    flags.TC_HOLD_ORDER = true;
    expect(TC.view().todo.find((r) => r.k === 'page:moves')!.tip).toContain('told HOLD THIS LINE.');
    expect(TC.page('moves')!.note).toContain('tell it HOLD THIS LINE.');
    flags.TC_HOLD_ORDER = was;
    const kind = quietRowClass(rows[0]);
    expect(kind.id).toBe('reserves');
    expect(kind.key).toBeNull();
    expect(TC.view().pages.some((p) => p.id === 'moves' && p.label === 'MOVE THE ARMY')).toBe(true);
    TC.act('moves:send');
    expect(TC.view().todo.some((r) => r.k === 'page:moves')).toBe(false);
  });
});
