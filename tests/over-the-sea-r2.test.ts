// MOVE THE ARMY over the sea (src/campaign/seareserves.ts, src/campaign/goodshores.ts; Rules/moves-sea.ts,
// Rules/moves-shores.ts; the campaign's seventh round of 25 December 2026). A country behind the sea has no road to the
// front: its page said "13 corps need ships" and stopped. Now one press ships them to where his own troops fight, no far
// harbour is emptied by it, and the shores he could land on stand there as the attacks by land do, each his own call.
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { addCorps, allied, atWar, computeSupply, fights, hostileUnits, placed, removeCorps } from '../src/campaign/game';
import { SHORE_RISK, landReady, shoresNow } from '../src/campaign/goodshores';
import { sightOf } from '../src/campaign/intel';
import { marchOf } from '../src/campaign/marches';
import { planLanding } from '../src/campaign/navy';
import { FAIR } from '../src/campaign/openground';
import { planReserves } from '../src/campaign/reserves';
import { SEA_LOST, SEA_MOST, SEA_SAFE, planSea } from '../src/campaign/seareserves';
import { loadGame, saveGame } from '../src/campaign/save';
import { placesSaid } from '../src/campaign/towns';
import type { Corps, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Button { label: string; act: string; ok: boolean; tip: string }
interface Row { title: string; lines: string[]; tones?: string[]; buttons: Button[] }
interface Page { headline: string; top: Button[]; sections: { heading: string; text: string; rows: Row[] }[] }
interface Did { ok: boolean; note: string }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const read = (name: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${name}`, import.meta.url), 'utf8') as string;
const game = (): Game => loadGame((TC().save() as { text: string }).text)!;
const page = (): Page => TC().page('moves') as Page;
const act = (what: string): Did => { const d = TC().act(what, -1) as Did; return { ok: d.ok, note: d.note }; };
const SHIP: string[] = [];
for (const m of read('Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const doors = globalThis as { TC_BUILD_DOOR?: unknown; TC_HOME_FRONT?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { doors.TC_HOME_FRONT = 1; doors.TC_BUILD_DOOR = 1; doors.TC_HOLD_ORDER = 1; });
afterEach(() => { delete doors.TC_BUILD_DOOR; delete doors.TC_HOME_FRONT; delete doors.TC_HOLD_ORDER; });

/** Britain, November 1940: a front at El Alamein and the army at home. */
function open(change: (g: Game) => void = () => {}): Game {
  TC().load(read('Tools/map_feel/feel3-uk-nov1940.save.json'));
  TC().r2Ship(SHIP);
  const g = game(); change(g); computeSupply(g);
  TC().load(saveGame(g)); TC().r2Ship(SHIP);
  return game();
}
/** The sea his own: no enemy fleet, submarine or aircraft left to close it. */
function calm(g: Game): void {
  for (const n of Object.values(g.nations)) if (atWar(g, 'UK', n.id)) {
    n.air = 0;
    g.fleets = g.fleets.filter((f) => f.nat !== n.id);
    g.airFleets = g.airFleets.filter((f) => f.nat !== n.id);
  }
}
const row = (p: Page, head: string) => p.sections.find((x) => x.heading.startsWith(head));
const byId = (g: Game, ids: number[]): Corps[] => ids.map((id) => g.corps.find((c) => c.id === id)!);

describe('corps that only ships can bring to the front', () => {
  it('go at one press to where his own troops fight', () => {
    // (The corps in Egypt that the road brings to the front are gone, so that only ships can.)
    const g = open((x) => { calm(x); for (const w of planReserves(x)!.goals.flatMap((y) => y.send)) removeCorps(x, w.c); });
    const sea = planSea(g, planReserves(g))!, own = sea.goals.filter((x) => x.own);
    expect(own.length).toBeGreaterThan(0);
    for (const x of sea.goals) {
      expect(x.send.length).toBeLessThanOrEqual(SEA_MOST);
      expect(x.risk).toBeLessThan(SEA_SAFE);
      for (const w of x.send) expect([w.c.nat, sea.all.includes(w.c), w.months >= 0]).toEqual(['UK', true, true]);
    }
    const n = own.reduce((k, x) => k + x.send.length, 0), p = page(), top = p.top.find((b) => b.act === 'moves:sea')!;
    expect(top.label).toBe(n === 1 ? 'SHIP ONE CORPS OUT' : `SHIP ${n} CORPS OUT`);
    expect(row(p, 'SEND THEM BY SEA')!.rows).toHaveLength(sea.goals.length);
    const did = act('moves:sea'), after = game();
    expect([did.ok, did.note]).toEqual([true, expect.stringMatching(new RegExp(`^${n} corps goe?s? by sea to El Alamein`))]);
    for (const x of own) for (const w of x.send) {
      const c = after.corps.find((u) => u.id === w.c.id)!;
      expect(marchOf(after, c) === x.front.region || c.reg === x.front.region || c.reg !== w.c.reg).toBe(true);
    }
    // (The same press has nobody left to send there.)
    expect(page().top.map((b) => b.act)).not.toContain('moves:sea');
  });

  // (The newcomer's playtest of 26 December 2026, Italy after the fall of France: the army stood in Savoy, Piedmont and
  // Lombardy, a march from Genoa, and the page said it had no friendly road to the front and offered no ship.)
  it('and those inland with a harbour down the road count among them', () => {
    const inland = (g: Game): number => g.regions.find((r) => r.ctrl === 'UK' && r.owner === 'UK' && !r.seas.length && r.nb.some((j) => g.regions[j].port && g.regions[j].ctrl === 'UK'))!.id;
    const g = open((x) => { calm(x); for (const w of planReserves(x)!.goals.flatMap((y) => y.send)) removeCorps(x, w.c); addCorps(x, 'UK', 'Midland Corps', 'inf', 4, x.regions[inland(x)].name, {}); });
    const plan = planReserves(g)!, c = g.corps.find((u) => u.name === 'Midland Corps')!;
    expect(g.regions[c.reg].seas).toHaveLength(0);
    expect(plan.now.stays.filter((x) => x.why === 'cut').flatMap((x) => x.corps)).not.toContain(c);
    expect(planSea(g, plan)!.all).toContain(c);
  });

  // (The newcomer's night of 26 December 2026, America, December 1943: SHIP 6 CORPS OUT to Rome and Tuscany, both by Anzio, whose quay
  // took three. The others "could not go: there is no such road to Tuscany".)
  it('and never more by a harbour than its quay takes: the rest by the next one, or not at all', () => {
    TC().load(read('Tools/map_feel/feel7-usa-sep1943.save.json')); TC().r2Ship(SHIP);
    const x = game(); addCorps(x, 'USA', 'Depot', 'inf', 2, 'Bergen', {}); computeSupply(x);
    TC().load(saveGame(x)); TC().r2Ship(SHIP);
    const g = game(), sea = planSea(g, planReserves(g))!, ways = sea.goals.flatMap((y) => y.send), at = (id: number): string => g.regions[id].name;
    // Bergen, with four corps on it, takes one more. Those for Oslo went by it too on paper; they land at Trondheim.
    expect(ways.filter((w) => at(w.way.via) === 'Bergen')).toHaveLength(1);
    expect(sea.goals.find((y) => at(y.front.region) === 'Oslo')!.send.map((w) => at(w.way.port))).toEqual(['Trondheim', 'Trondheim', 'Trondheim']);
    for (const p of new Set(ways.map((w) => w.way.via))) expect(placed(g, g.regions[p], 'USA').length + ways.filter((w) => w.way.via === p && w.way.sails <= 0).length).toBeLessThanOrEqual(5);
    for (const y of sea.goals) expect(act(`moves:sea:${y.front.region}`).note).not.toContain('could not go');
  });

  it('ships nobody to a place his supplies do not reach', () => {
    // (Find 33 of the playtest of 25 December 2026: a corps from Kent to Atjeh, out of supply the month it landed.)
    TC().load(read('Tools/map_feel/feel7-usa-sep1943.save.json')); TC().r2Ship(SHIP);
    const g = game(), bergen = g.byName.Bergen.id;
    expect(planSea(g, planReserves(g))!.goals.map((x) => x.front.region)).toContain(bergen);
    const h = game();
    h.supply.USA[bergen] = 0;
    expect(planSea(h, planReserves(h))!.goals.map((x) => x.front.region)).not.toContain(bergen);
  }, 60000);

  // (Find 39 of the playtest of 25 December 2026: eight of twelve corps shipped to Borneo and Sumatra were turned back on
  // the way, the place they were bound for lost before they came.)
  it('ships nobody on a long crossing to a place that will fall before they come, coast guns or no', () => {
    // (Germany, May 1941: Misrata is two months away or more for every German corps that waits, and nine British divisions stand next door.)
    const sent = (divs: number, guns = 0): { months: number[]; times: number } => {
      TC().load(read('Tools/map_feel/feel2-ger-may1941.save.json')); TC().r2Ship(SHIP);
      const x = game();
      addCorps(x, 'GER', 'Late Corps', 'inf', 3, 'Stettin', {}); addCorps(x, 'UK', 'Sirte Corps', 'inf', 3, 'Sirte', {});
      addCorps(x, 'ITA', 'Misrata Corps', 'inf', divs, 'Misrata', {});
      if (guns) addCorps(x, 'ITA', 'Coast Guns', 'fort', guns, 'Misrata', {});
      TC().load(saveGame(x)); TC().r2Ship(SHIP);
      const g = game(), plan = planReserves(g)!, at = plan.now.fronts.find((y) => g.regions[y.region].name === 'Misrata')!;
      return { months: planSea(g, plan)!.goals.find((y) => y.front.region === at.region)?.send.map((w) => w.months) ?? [], times: at.weight / divs };
    };
    const strong = sent(5), weak = sent(4), guns = sent(4, 3);
    expect([strong.times < SEA_LOST, weak.times > SEA_LOST, guns.times > SEA_LOST]).toEqual([true, true, true]);
    // (Two from inland are there sooner than the three of Stettin would have been, which the page alone knew of until 26 December 2026.)
    expect([strong.months, weak.months, guns.months]).toEqual([[2, 2], [], []]);
  }, 60000);

  // (The newcomer's night of 26 December 2026: one corps out of Wales for Aparri, which nobody held, beside four Japanese corps.)
  it('ships nobody to a place that would fall with all who can come as well', () => {
    const sent = (divs: number): { n: number; times: number } => {
      const g = open((x) => {
        calm(x);
        // (Only ships can bring anybody: the corps of Egypt that the road brings to the front are gone, and those at it.)
        for (const w of planReserves(x)!.goals.flatMap((y) => y.send)) removeCorps(x, w.c);
        for (const c of x.corps.filter((y) => !y.dead && allied(x, y.nat, 'UK') && x.regions[y.reg].name === 'El Alamein')) removeCorps(x, c);
        addCorps(x, 'ITA', 'Matruh Corps', 'inf', divs, 'Mersa Matruh', {});
      }), plan = planReserves(g)!, at = plan.now.fronts.find((y) => g.regions[y.region].name === 'El Alamein')!;
      const go = planSea(g, plan)!.goals.find((y) => y.front.region === at.region)?.send.map((w) => w.c) ?? [];
      return { n: go.length, times: at.weight / Math.max(1, go.reduce((k, c) => k + c.divs, 0)) };
    };
    const few = sent(3), many = sent(60);
    expect(few.n).toBeGreaterThan(0);
    expect(many.n).toBe(0);
  }, 60000);

  it('the list\'s row promises one press only where the page has it, and says whose front it is where none of his own needs them', () => {
    // (A British war of October 1941 read "your ships could take 9 corps to the front, first of all to Voronezh ... at one press".)
    const told: string[] = [];
    for (const save of ['feel7-usa-sep1943', 'feel2-ger-may1941']) {
      TC().load(read(`Tools/map_feel/${save}.save.json`)); TC().r2Ship(SHIP);
      const g = game();
      // (Two corps wait at Stettin in the German war, and so few have no row.)
      // (And Misrata stands empty beside six divisions, four months away: nobody would be there in time. So Italy holds it here.)
      // (And the two Norwegian divisions beside an empty Oslo are gone: they are a row of their own, which takes this one's place.)
      if (save === 'feel2-ger-may1941') { for (const c of [...g.byName.Oppland.units]) removeCorps(g, c); addCorps(g, 'GER', 'Late Corps', 'inf', 3, 'Stettin', {}); addCorps(g, 'ITA', 'Misrata Corps', 'inf', 7, 'Misrata', {}); addCorps(g, 'UK', 'Sirte Corps', 'inf', 6, 'Sirte', {}); }
      TC().load(saveGame(g)); TC().r2Ship(SHIP);
      TC().act('desk:research:staff'); // (five rows stand on the list, and idle teams would take this one's place)
      const row = (TC().view() as { todo: { t: string; tip: string }[] }).todo.find((x) => / CORPS WAIT FOR SHIPS$/.test(x.t))!, press = page().top.find((b) => b.act === 'moves:sea');
      told.push(`${save}: ${row.t}, ${press ? press.label : 'no press for all'}`);
      if (/ at one press\.$/.test(row.tip)) expect(press!.label).toBe(`SHIP ${row.t.split(' ')[0]} CORPS OUT`);
      else expect(row.tip).toMatch(/ each place there has a button of its own\.$/);
      expect(/ to the front of /.test(row.tip)).toBe(!press);
    }
    expect(told).toEqual(['feel7-usa-sep1943: 7 CORPS WAIT FOR SHIPS, SHIP 2 CORPS OUT', 'feel2-ger-may1941: 3 CORPS WAIT FOR SHIPS, no press for all']);
  }, 60000);
  it('says why nobody goes where no crossing is safe', () => {
    open();
    const p = page(), stay = row(p, 'BRING THE RESERVES UP')!.rows.at(-1)!;
    expect(p.top.map((b) => b.act)).not.toContain('moves:sea');
    // (With Germany across the Channel these wait for a landing too: the newcomer's night of 26 December 2026.)
    expect(stay.lines.find((l) => l.includes('for a landing of yours'))).toMatch(/^\d+ corps have the enemy's shore across the water, and wait for a landing of yours: .+\. No front that is short of troops can be reached safely by sea today\.$/);
    expect(stay.lines.join(' ')).not.toContain('need ships');
  });

  it('never empties a far harbour, and says who keeps it', () => {
    let port = -1;
    const g = open((x) => {
      calm(x);
      const r = x.regions.find((q) => q.port && q.seas.length && q.owner !== 'UK' && allied(x, 'UK', q.ctrl) && !q.units.some((u) => fights(u)) && !(q.garr ?? []).length && q.nb.every((j) => allied(x, 'UK', x.regions[j].ctrl) && !x.regions[j].units.some((u) => u.nat === 'UK')))!;
      port = r.id;
      for (const k of [1, 2]) addCorps(x, 'UK', `Far Corps ${k}`, 'inf', k + 1, port, {});
    });
    const now = planReserves(g)!.now, there = now.stays.filter((x) => x.region === port);
    const kept = there.filter((x) => x.why === 'harbour' || x.why === 'coast').flatMap((x) => x.corps), gone = there.filter((x) => x.why === 'sea').flatMap((x) => x.corps);
    expect([kept.map((c) => c.name), gone.map((c) => c.name)]).toEqual([['Far Corps 1'], ['Far Corps 2']]);
    for (const x of planSea(g, planReserves(g))!.goals) for (const w of x.send) expect(w.c.name).not.toBe('Far Corps 1');
  });

  it('counts no coast guns as the corps that keeps it (Singapore, April 1940)', () => {
    let port = -1;
    const g = open((x) => {
      calm(x);
      const r = x.regions.find((q) => q.port && q.seas.length && q.owner !== 'UK' && allied(x, 'UK', q.ctrl) && !q.units.some((u) => fights(u)) && !(q.garr ?? []).length && q.nb.every((j) => allied(x, 'UK', x.regions[j].ctrl) && !x.regions[j].units.some((u) => u.nat === 'UK')))!;
      port = r.id;
      addCorps(x, 'UK', 'Coast Guns', 'fort', 1, port, {});
      addCorps(x, 'UK', 'Garrison', 'inf', 1, port, {});
    });
    const there = planReserves(g)!.now.stays.filter((x) => x.region === port);
    expect(there.map((x) => [x.why === 'harbour' || x.why === 'coast', x.corps.map((c) => c.name)])).toEqual([[true, ['Garrison']]]);
  });
});

describe('the shores he could land on', () => {
  it('are the landing card\'s own figures, the best first, none under a fair chance', () => {
    const g = open(calm), s = shoresNow(g)!, sight = sightOf(g, 'UK');
    expect(s.quays.length).toBeGreaterThan(0);
    expect(s.shores.length + s.strong.length + s.poor.length + s.dark.length).toBeGreaterThan(0);
    for (const x of [...s.shores, ...s.strong]) {
      const p = planLanding(g, byId(g, x.corps), g.regions[x.to]);
      expect([p.why, Math.abs(p.risk - x.risk) < 1e-9, x.chance >= FAIR, x.risk < SHORE_RISK, !!sight[x.to]]).toEqual([null, true, true, true, true]);
      expect(x.foes).toBe(hostileUnits(g, g.regions[x.to], 'UK').length);
    }
    for (const id of s.dark) expect(!!sight[id]).toBe(false);
  });

  /** Hardly an enemy left anywhere: one corps in every third place where he has any. */
  const thin = (g: Game): void => {
    calm(g);
    for (const r of g.regions) if (atWar(g, 'UK', r.ctrl)) r.units.filter((c) => !c.dead).slice(r.id % 3 ? 0 : 1).forEach((c) => removeCorps(g, c));
  };

  it('stand on the page a row each, with a press of their own and none for all', () => {
    const g = open(thin), s = shoresNow(g)!, p = page(), sec = row(p, 'SHORES YOU COULD LAND ON')!;
    expect(s.shores.length).toBeGreaterThan(0);
    expect(sec.heading).toBe(`SHORES YOU COULD LAND ON  \u00B7  ${s.shores.length}`);
    expect(p.headline).toContain(s.shores.length === 1 ? 'One shore you could land on' : `${s.shores.length} shores you could land on`);
    const rows = sec.rows.filter((r) => r.buttons.length);
    expect(rows).toHaveLength(Math.min(5, s.shores.length));
    expect(sec.rows.length).toBe(rows.length + (s.shores.length > 5 ? 1 : 0));
    rows.forEach((r, i) => {
      const x = s.shores[i];
      expect(r.title.startsWith(`${g.regions[x.to].name}  \u00B7  `)).toBe(true);
      expect(r.buttons.map((b) => [b.label, b.act])).toEqual([[`LAND ${x.corps.length} CORPS`, `strike:l${x.from}.${x.to}`], ['PICK UP THE ARMY', `goto:army:${x.from}`], ['GO THERE', `goto:region:${x.to}`]]);
      expect(r.lines.join(' ')).toContain(`${x.corps.length} corps from ${g.regions[x.from].name}`);
      expect(r.lines.join(' ')).not.toMatch(/undefined|NaN|\d\.\d/);
    });
    if (s.dark.length) expect(sec.text).toMatch(/You cannot see what stands at /);
    // (The press at the head is for attacks by land. It moves nobody over the sea.)
    if (p.top.some((b) => b.act === 'strike:all')) act('strike:all');
    for (const x of s.shores) expect(byId(game(), x.corps).some((c) => c && c.reg === x.to)).toBe(false);
  });

  it('LAND sends that force by the order a landing on the map gives, once', () => {
    const g = open(thin), x = shoresNow(g)!.shores[0], what = `strike:l${x.from}.${x.to}`;
    expect(landReady(g, x.from, x.to)!.corps).toEqual(x.corps);
    const did = act(what), after = game();
    expect([did.ok, did.note]).toEqual([true, expect.stringContaining(g.regions[x.to].name)]);
    expect(byId(after, x.corps).some((c) => c && c.reg === x.to)).toBe(true);
    expect(allied(after, 'UK', after.regions[x.to].ctrl)).toBe(true);
    const twice = act(what);
    expect([twice.ok, twice.note]).toEqual([false, placesSaid(g, `Nobody at ${g.regions[x.from].name} can sail there now: the troops, the ships or the sea have changed since.`)]);
  });

  it('says nothing to a country at peace, or to one whose ships carry nobody', () => {
    open((g) => { thin(g); g.nations.UK.sealift = 0; });
    expect(row(page(), 'SHORES YOU COULD LAND ON')).toBeUndefined();
  });
});
