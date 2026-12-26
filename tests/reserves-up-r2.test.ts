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
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { addCorps, allied, atWar, capture, createGame, removeCorps, roomForAll, setWar } from '../src/campaign/game';
import { sightOf } from '../src/campaign/intel';
import { farRoad, marchOf, orderMarch } from '../src/campaign/marches';
import { quietRowClass } from '../src/campaign/quiet';
import { RESERVE_BEHIND, RESERVE_FAR, RESERVE_QUIET, TOWN_WANTS, planReserves, reservesOf, shareOut } from '../src/campaign/reserves';
import { atFront, holdArmy } from '../src/campaign/round';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI, townSiege } from '../src/campaign/turn';
import type { Corps, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { monthPlan } from '../unreal/TheaterCommand/Rules/moves-page';

interface Button { label: string; act: string; ok: boolean; tip: string }
interface Row { k: string; t: string; tip: string; tone?: number }
interface PageLike { id: string; title: string; headline: string; note: string; top: Button[]; sections: { heading: string; text: string; rows: { title: string; lines: string[]; buttons: Button[] }[] }[] }
interface Bridge {
  load(text: string): unknown;
  view(): { todo: Row[]; corps: { id: number; reg: number; marchTo: number }[]; pages: { id: string; label: string }[] };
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
/** How many the chief's list counts: with the front full, those that stand just behind it are not asked about. */
const asked = (r: { waiting: Corps[]; places: number; ready: number }): number => r.waiting.length - (r.places ? 0 : r.ready);
const section = (p: PageLike, head: string): PageLike['sections'][number] => p.sections.find((x) => x.heading.startsWith(head))!;
const count = (t: string): number => Number(/\d+/.exec(t)?.[0] ?? 0);

describe('who would go where, before anything is ordered', () => {
  it('sends the corps of the rear to the front, the thinnest place first, with room for each and a road to it', () => {
    const { g, put } = rear();
    const seen = sightOf(g, ME), plan = planReserves(g)!;
    expect(plan.now.eve).toBe(false);
    // (All eight but two: with nobody on the border of Spain, the corps one province behind it are its watch.)
    const watch = plan.now.stays.filter((x) => x.why === 'border').flatMap((x) => x.corps.map((c) => c.id));
    expect(put.filter((c) => watch.includes(c.id))).toHaveLength(2);
    for (const c of put) expect([...plan.now.waiting.map((x) => x.id), ...watch]).toContain(c.id);
    const sent = plan.goals.flatMap((x) => x.send.map((w) => w.c));
    // (Alsace and Lorraine have room for three each beside the two that hold them. The rest are counted, not ordered.)
    expect(sent.length).toBe(Math.min(plan.now.waiting.length, plan.now.places));
    expect(sent.length).toBeGreaterThanOrEqual(6);
    expect(new Set(sent.map((c) => c.id)).size).toBe(sent.length);
    const close = plan.close.flatMap((x) => x.send.map((w) => w.c));
    expect(sent.length + close.length + plan.ready.length + plan.full.length + plan.far.length + plan.jam.length).toBe(plan.now.waiting.length);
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

  // (The second night of whole campaigns, 26 December 2026: SEND ONE CORPS UP, and "Nobody could be sent. LXXXV Artillery Corps is there already": 5 of 54 German months.)
  it('nobody is sent to where he stands: guns beside a corps behind the front stay there', () => {
    // The front full, and behind it two corps that fight with two of guns in each province; nobody else waits.
    const { g } = tired(), first = planReserves(g)!, places = first.now.behind.map((f) => f.region), guns = new Set<number>();
    for (const x of first.goals) for (const w of x.send) w.c.reg = x.front.region;
    for (const c of first.now.waiting) if (!first.goals.some((x) => x.send.some((w) => w.c === c))) removeCorps(g, c);
    for (const to of places) for (const [k, kind] of (['inf', 'inf', 'art', 'art'] as const).entries()) {
      const c = addCorps(g, ME, `Behind ${to}.${k}`, kind, kind === 'inf' ? 3 : 1, to, {});
      if (kind === 'art') guns.add(c.id);
    }
    const plan = planReserves(loadGame(saveGame(g))!)!, sent = [...plan.goals, ...plan.close];
    expect(sent.flatMap((x) => x.send.filter((w) => w.c.reg === x.front.region))).toEqual([]);
    for (const x of sent) expect(x.send.length).toBeGreaterThan(0);
    // (One place keeps more of them than its first count, and says so: they are there, and wait for no order.)
    expect(plan.ready.filter((c) => guns.has(c.id)).length).toBeGreaterThan(places.length);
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
    const plan = planReserves(now())!, both = [...plan.goals, ...plan.close], from = new Map(both.flatMap((x) => x.send.map((w) => [w.c.id, w.c.reg] as const)));
    const goalOf = new Map(both.flatMap((x) => x.send.map((w) => [w.c.id, x.front.region] as const))), up = new Set(plan.goals.flatMap((x) => x.send.map((w) => w.c.id)));
    expect(goalOf.size).toBe(n);
    const did = TC.act('moves:send');
    expect(did.ok).toBe(true);
    expect(did.note).toMatch(new RegExp(`^${n} corps are on the road to \\d+ places at the front and \\d+ provinces just behind it: .*the last in about .+ more\\. Any other order ends a march\\.$`));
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
    // (None of them is left where it waited, and most of those with a place at the front stand there.)
    expect(stand.some((c) => c.reg === from.get(c.id))).toBe(false);
    expect(stand.filter((c) => up.has(c.id) && atFront(later, c.reg)).length).toBeGreaterThanOrEqual(Math.ceil(stand.filter((c) => up.has(c.id)).length / 2));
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
    expect(stop.note).toMatch(/ stops? (?:at|in|on) .+ and waits? for your orders\.$/);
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
    const stay = TC.page('moves')!.sections.flatMap((x) => x.rows).find((r) => / where they are$/.test(r.title))!;
    expect(stay.lines).toContain('1 corps is under half strength and rests: Berry.');
    expect(stay.lines.some((l) => /by your order: /.test(l) && l.includes('Poitou'))).toBe(true);
  });

  it('with the front they can march to full they are told so, whatever room there is beyond the sea', () => {
    // (Played: nine corps at Lwow were said to have no friendly road once the front had filled, for want of one to Africa.)
    const { g, put } = rear(), tunis = g.byName.Tunis;
    for (const u of [...tunis.units, ...(tunis.garr ?? [])]) removeCorps(g, u);
    capture(g, tunis, 'GER');
    for (let k = 0; k < 8; k++) put.push(addCorps(g, ME, `Late Corps ${k}`, 'inf', 3, at(g, 'Berry'), {}));
    TC.load(saveGame(g));
    expect(TC.act('moves:send').ok).toBe(true);
    const h = now(), plan = planReserves(h)!, left = put.filter((c) => plan.now.waiting.some((x) => x.id === c.id));
    expect(plan.now.fronts.some((f) => !f.weight && f.region !== at(h, 'Alsace') && f.region !== at(h, 'Lorraine'))).toBe(true);
    expect(left.length).toBeGreaterThanOrEqual(3);
    // (Some stand ready in a province just behind the front; the others are told why they wait.)
    for (const c of left) expect([...plan.full, ...plan.ready].some((x) => x.id === c.id)).toBe(true);
    expect([...plan.goals, ...plan.close].flatMap((x) => x.send).filter((w) => left.some((c) => c.id === w.c.id))).toEqual([]);
    expect(section(TC.page('moves')!, 'BRING THE RESERVES UP').text).toMatch(/ corps find no place: .*the front is full, and so is the ground behind it\. They wait in /);
  });

  // (The playtest of round five, find 2: September 1941, the front full, and 22 corps left on the Saar and at Warsaw,
  // three to five months from the ground that opened next.)
  it('those a full front has no room for close up in the provinces just behind it, a few in each', () => {
    const { g } = tired();
    const plan = planReserves(g)!, line = new Set(plan.now.fronts.map((f) => f.region));
    expect(plan.now.places).toBeLessThan(plan.now.waiting.length);
    expect(plan.close.length).toBeGreaterThan(0);
    for (const x of plan.close) {
      const r = g.regions[x.front.region];
      expect(line.has(r.id)).toBe(false);
      expect(atFront(g, r.id)).toBe(false);
      expect(x.front.behind!.length).toBeGreaterThan(0);
      for (const f of x.front.behind!) { expect(line.has(f)).toBe(true); expect(r.nb).toContain(f); }
      // (`held` counts those that wait there already.)
      expect(x.front.held.filter((c) => !c.dead && c.kind !== 'eng' && c.kind !== 'art' && c.kind !== 'fort').length + x.front.coming.length + x.send.length).toBeLessThanOrEqual(RESERVE_BEHIND);
    }
    TC.load(saveGame(g));
    const p = TC.page('moves')!;
    expect(p.headline).toMatch(/^\d+ corps wait in the rear\. The front has a place for \d+, and there is room for \d+ just behind it/);
    const part = section(p, 'CLOSE UP BEHIND THE FRONT');
    expect(part.text).toMatch(/^The front has no room for the others yet\./);
    expect(part.rows[0].lines[1]).toMatch(/^It lies just behind .+, where the front has no room for more\. From here they (are|would be) there as soon as a place opens or the front moves on\./);
    // Once they stand there nobody is asked about them again, and they are the next to go up when a place opens.
    expect(TC.act('moves:send').ok).toBe(true);
    for (let m = 0; m < 2; m++) TC.endMonth();
    const h = reservesOf(now())!;
    expect(h.ready).toBeGreaterThan(0);
    expect(TC.view().todo.filter((r) => r.k === 'page:moves').every((r) => r.t === `${asked(h)} CORPS WAIT IN THE REAR`)).toBe(true);
  }, 60_000);

  // (The same find: 33 of 73 German corps stood beside Lwow, Minsk and Kiev, besieged by others of their own, and were
  // counted neither at the front nor in the rear.)
  it('an army next door to a town its own side stands round is in the rear', () => {
    const g = loadGame(START)!, saar = g.byName.Saar, lorraine = at(g, 'Lorraine');
    expect(atFront(g, lorraine)).toBe(true);
    for (const u of [...saar.units]) removeCorps(g, u);
    addCorps(g, ME, 'Siege Corps', 'inf', 4, saar.id, {});
    for (const j of g.regions[lorraine].nb) if (j !== saar.id && atWar(g, ME, g.regions[j].ctrl)) capture(g, g.regions[j], ME);
    expect(saar.ctrl).toBe('GER');
    expect(atFront(g, saar.id)).toBe(true); // (the army round the town itself is at the front)
    expect(atFront(g, lorraine)).toBe(false);
    const spare = [0, 1, 2].map((k) => addCorps(g, ME, `Spare Corps ${k}`, 'inf', 3, lorraine, {}));
    const now = reservesOf(g)!;
    expect(now.fronts.some((f) => f.region === lorraine)).toBe(false);
    expect(spare.some((c) => now.waiting.includes(c))).toBe(true);
  });

  // (Find 7: nine corps, one a province, for the three divisions Switzerland shows.)
  it('one guard watches the whole border of a country that shows little', () => {
    const g = loadGame(START)!, border = g.regions.filter((r) => r.ctrl === ME && r.nb.some((j) => g.regions[j].ctrl === 'ESP')).map((r) => r.id);
    for (const r of border) for (const u of [...g.regions[r].units]) removeCorps(g, u);
    const put = border.flatMap((r) => [0, 1].map((k) => addCorps(g, ME, `Border Corps ${r} ${k}`, 'inf', 4, r, {})));
    const seen = sightOf(g, ME), across = g.regions.filter((r) => r.ctrl === 'ESP' && seen[r.id] && r.nb.some((j) => border.includes(j))).flatMap((r) => r.units).reduce((n, u) => n + u.divs * u.str, 0);
    const watch = reservesOf(g)!.stays.filter((x) => x.why === 'border').flatMap((x) => x.corps).filter((c) => put.includes(c));
    expect(border.length).toBeGreaterThan(1);
    expect(watch.length).toBeGreaterThan(0);
    expect(watch.reduce((n, c) => n + c.divs * c.str, 0)).toBeLessThan(Math.max(8, across * 2 + 8));
  });

  // (The late wars of 26 December 2026: ten German divisions in Berlin before four hundred, and 28 on the borders of
  // Belgium, Spain and Switzerland. Here France, with the enemy in Champagne.)
  it('with the enemy near the capital one corps watches each quiet border, and the others are called home', () => {
    const g = loadGame(START)!, border = g.regions.filter((r) => r.ctrl === ME && r.nb.some((j) => g.regions[j].ctrl === 'ESP')).map((r) => r.id);
    const inside = g.regions.filter((r) => r.ctrl === 'ESP' && r.nb.some((j) => border.includes(j)));
    for (const r of border) for (const u of [...g.regions[r].units]) removeCorps(g, u);
    for (const r of inside) for (let k = 0; k < 3; k++) addCorps(g, 'ESP', `Spanish Corps ${k}`, 'inf', 5, r.id, {});
    const put = border.flatMap((r) => [0, 1, 2].map((k) => addCorps(g, ME, `Border Corps ${r} ${k}`, 'inf', 4, r, {})));
    const text = saveGame(g), ids = new Set(put.map((c) => c.id));
    const watch = (h: Game): Corps[] => reservesOf(h)!.stays.filter((x) => x.why === 'border').flatMap((x) => x.corps).filter((c) => ids.has(c.id));
    const quiet = loadGame(text)!;
    expect(reservesOf(quiet)!.home).toBeUndefined();
    expect(watch(quiet).length).toBeGreaterThan(2);
    // The enemy in Champagne with more than all that faces him.
    const near = (h: Game): Game => {
      const lost = h.regions[at(h, 'Champagne')], foe = h.regions.map((r) => r.ctrl).find((n) => atWar(h, ME, n))!;
      for (const u of [...lost.units]) removeCorps(h, u);
      capture(h, lost, foe);
      for (let k = 0; k < 4; k++) addCorps(h, foe, `Spearhead ${k}`, 'inf', 9, lost.id, {});
      return h;
    };
    const pressed = near(loadGame(text)!), now = reservesOf(pressed)!;
    expect(now.home).toBe(true);
    expect(watch(pressed)).toHaveLength(1);
    expect(now.waiting.filter((c) => ids.has(c.id)).length).toBeGreaterThan(0);
    // Spain in an alliance with one of his enemies is watched as before.
    const wary = near(loadGame(text)!), foe = wary.regions.map((r) => r.ctrl).find((n) => atWar(wary, ME, n))!;
    wary.nations.ESP.align = wary.nations[foe].align;
    expect(allied(wary, foe, 'ESP')).toBe(true);
    if (!atWar(wary, ME, 'ESP')) expect(watch(wary).length).toBeGreaterThan(1);
  });

  // (The same find: Hamburg, which the coast watch had named twice, stood empty while eleven corps watched neutrals.)
  it('a coast the watch has named and nobody holds is asked for one corps, before any other place, and whoever stands there stays', () => {
    const { g } = rear(), coast = at(g, 'Brittany');
    for (const u of [...g.regions[coast].units]) removeCorps(g, u);
    expect(reservesOf(g)!.room.some((f) => f.coast)).toBe(false);
    g.headlines.push({ turn: g.turn, nat: ME, region: coast, warn: 'Coast watch', text: 'The coast watch in Brittany sees ships gather.' } as Game['headlines'][number]);
    removeCorps(g, addCorps(g, ME, 'Passing Corps', 'inf', 1, coast, {})); // (the reading is kept until one of his corps stands otherwise)
    g.corps.find((c) => c.nat === ME && !c.dead)!.str -= 0.05;
    const plan = planReserves(g)!, goal = plan.goals.find((x) => x.front.coast)!;
    expect(goal.front.region).toBe(coast);
    expect(goal.send.length).toBe(1);
    TC.load(saveGame(g));
    const row = section(TC.page('moves')!, 'BRING THE RESERVES UP').rows.find((r) => r.title.startsWith('Brittany'))!;
    expect(row.lines[1]).toBe('Nobody holds it. The coast watch has seen enemy ships and troops gather within reach of it: one corps ashore is enough to meet a landing.');
    expect(TC.view().todo.find((r) => r.k === 'page:moves')!.tip).toContain(' The coast watch has named Brittany, where nobody stands. ');
    expect(TC.act('moves:send').note).toContain('a coast the watch has named');
    // Another that stands there already is not sent elsewhere.
    const h = loadGame(saveGame(g))!, guard = addCorps(h, ME, 'Coast Corps', 'inf', 3, coast, {}), r = reservesOf(h)!;
    expect(r.waiting.some((c) => c.id === guard.id)).toBe(false);
    expect(r.room.some((f) => f.coast)).toBe(false);
  }, 60_000);

  it('a war declared after the page was read has its front on it the same day', () => {
    // (The playtest of 24 December 2026, on the campaign's sixth round: Italy read the page, went to war with Yugoslavia, and
    // SEND still marched its reserves to another border until the month was over.)
    const { g } = rear(), read = (x: Game): string[] => { const r = reservesOf(x)!; return [...r.fronts.map((f) => `${g.regions[f.region].name} ${f.war} ${f.foes}`), `${r.places} ${r.waiting.length}`]; };
    const nextToItaly = (l: string[]): boolean => l.some((t) => / true /.test(t) && g.regions[at(g, t.split(/ (?:true|false) /)[0])].nb.some((j) => g.regions[j].ctrl === 'ITA'));
    expect(atWar(g, ME, 'ITA')).toBe(false);
    expect(nextToItaly(read(g))).toBe(false);
    setWar(g, ME, 'ITA');
    const same = read(g);
    expect(nextToItaly(same)).toBe(true);
    expect(same).toEqual(read(loadGame(saveGame(g))!));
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
    const wait = reservesOf(now())!, n = asked(wait);
    expect(rows[0].t).toBe(`${n} CORPS WAIT IN THE REAR`);
    expect(rows[0].t.length).toBeLessThanOrEqual(34);
    expect(rows[0].tone).toBeUndefined();
    expect(rows[0].tip).toMatch(new RegExp(`^${n} corps stand behind the front with no order: .+ The front has room( for \\d+ of them)?, first of all in .+, and there is room just behind it\\. Open MOVE THE ARMY to see who would go where and send them at one press\\.`));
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

describe('said once for every month (25 December 2026: the same press as each month of a German war opened)', () => {
  const where = (): Map<number, [number, number]> => new Map(now().corps.filter((c) => c.nat === ME && !c.dead).map((c) => [c.id, [c.reg, marchOf(now(), c)]]));
  it('the order sends those that wait now, says so on the page, and is taken back', () => {
    const { g, put } = tired();
    TC.load(saveGame(g));
    TC.act('moves:send');
    const pressed = where();
    TC.load(saveGame(g));
    const row = (): { title: string; buttons: Button[] } => section(TC.page('moves')!, 'EVERY MONTH').rows[0];
    expect(row().buttons.map((b) => [b.label, b.act, b.ok])).toEqual([['SEND THEM UP EVERY MONTH', 'moves:keep:1', true]]);
    const did = TC.act('moves:keep:1');
    expect(did.ok).toBe(true);
    expect(did.note).toMatch(/^From now on the corps that wait in the rear go up as each month opens\. \d+ corps are on the road to /);
    expect(where()).toEqual(pressed);
    expect(put.some((c) => pressed.get(c.id)![1] >= 0)).toBe(true);
    expect(row().title).toBe('Corps that wait in the rear go up by themselves');
    expect(TC.page('moves')!.note).toMatch(/^Corps in the rear go up by themselves each month\. /);
    // (Taken back, those on the road go on.)
    expect(TC.act('moves:keep:0').ok).toBe(true);
    expect(now().flags[`sendk:${ME}`]).toBeUndefined();
    expect(where()).toEqual(pressed);
  });

  it('as a month opens it does what the press would do then, tells it in a line, and leaves the army told to hold', () => {
    const { g, put } = rear();
    holdArmy(g, put[0].reg, true);
    TC.load(saveGame(g));
    TC.endMonth();
    const before = where();
    TC.act('moves:send');
    const pressed = where();
    expect(put.some((c) => before.get(c.id)?.join() !== pressed.get(c.id)?.join())).toBe(true);
    g.flags[`sendk:${ME}`] = 1;
    TC.load(saveGame(g));
    const lines = TC.endMonth().headlines.filter((h) => h.nat === ME).map((h) => h.text);
    expect(where()).toEqual(pressed);
    expect(lines.filter((t) => /^\d+ corps that waited in the rear (are on the road|have marched) to /.test(t))).toHaveLength(1);
    expect(TC.view().todo.some((r) => r.t.endsWith('CORPS WAIT IN THE REAR'))).toBe(false);
    for (const c of put.slice(0, 2)) expect(where().get(c.id)).toEqual([c.reg, -1]);
  });

  // (Try to break the game, 26 December 2026: Britain sent a corps to Mongo by hand. "VIII Motorized Corps has arrived at
  // Mongo", and it stood at Zouar, three provinces on: the order had taken it as it came.)
  it('a corps he sent to a place himself stands there in the month it comes, and goes up in the next unless he holds it', () => {
    const { g, put } = tired(), mine = put[0], to = at(g, REAR[2]);
    expect(orderMarch(g, mine, to).kept).toBe(true);
    g.flags[`sendk:${ME}`] = 1;
    TC.load(saveGame(g));
    TC.endMonth();
    expect(where().get(mine.id)).toEqual([to, -1]);
    // (The others that waited went up as ever.)
    expect(put.slice(1).some((c) => where().get(c.id)!.join() !== [c.reg, -1].join())).toBe(true);
    const next = TC.save().text, held = loadGame(next)!;
    expect(holdArmy(held, to, true)).toBeGreaterThan(0);
    TC.load(saveGame(held));
    TC.endMonth();
    expect(where().get(mine.id)).toEqual([to, -1]);
    TC.load(next);
    TC.endMonth();
    expect(where().get(mine.id)).not.toEqual([to, -1]);
  });

  // (The playtest of the monthly orders, 25 December 2026, find 5: Brazil at peace in September 1939, three of its four
  // corps on the road to the empty Amazon, the border of the countries its campaign names.)
  it('at peace it sends nobody to a border with no army beyond it, and says so; the press for once still does', () => {
    const begin = (nat: string): Game => { (TC as unknown as { start: (o: object) => void }).start({ human: nat, seed: 5, view: 'grand' }); return loadGame(TC.save().text)!; };
    const stand = (g: Game): number[][] => g.corps.filter((c) => c.nat === g.human && !c.dead).map((c) => [c.id, c.reg, marchOf(g, c)]);
    const nor = begin('NOR'), plan = planReserves(nor)!;
    expect(plan.now.eve).toBe(true);
    expect(plan.goals.length).toBeGreaterThan(0);
    expect(plan.goals.every((x) => !x.front.foes)).toBe(true);
    expect(monthPlan(nor)!.goals).toEqual([]);
    const said = 'No army is seen on the other side of your border yet, so for now they stay.';
    expect(TC.act('moves:keep:1').note).toBe(`From now on the corps that wait in the rear go up as each month opens. ${said}`);
    const at = stand(now());
    expect(section(TC.page('moves')!, 'EVERY MONTH').rows[0].lines).toContain(said);
    TC.endMonth();
    expect(stand(now())).toEqual(at);
    expect(TC.act('moves:send').ok).toBe(true);
    // Turkey's border at Diyarbakir has the other side's troops beyond it: there the order sends as the press would.
    const tur = begin('TUR');
    expect(planReserves(tur)!.now.eve).toBe(true);
    expect(monthPlan(tur)!.goals.map((x) => tur.regions[x.front.region].name)).toEqual(['Diyarbakir']);
    expect(TC.act('moves:keep:1').note).toMatch(/^From now on the corps that wait in the rear go up as each month opens\. (One|1) corps is on the road to Diyarbakir/);
  }, 120000);

  // (The newcomer's playtest of 26 December 2026: Italy at peace in April 1940, whose campaign aims at Britain, was told to
  // send eight corps to Liege and the Rhineland, where Germany was at war with Britain, "on the border with" it.)
  it('at peace nobody is sent to the front of an ally\u2019s own war, and an ally\u2019s quiet border still counts', () => {
    (TC as unknown as { start: (o: object) => void }).start({ human: 'ITA', seed: 5, view: 'grand' });
    const g = loadGame(TC.save().text)!, beyond = g.regions.find((r) => r.ctrl === 'FRA' && r.nb.some((j) => g.regions[j].ctrl === 'GER'))!.id;
    expect(allied(g, 'ITA', 'GER')).toBe(true);
    if (!atWar(g, 'GER', 'UK')) setWar(g, 'GER', 'UK');
    addCorps(g, 'UK', 'British Expeditionary Force', 'inf', 3, beyond, {});
    const near = (x: Game): string[] => planReserves(loadGame(saveGame(x))!)!.now.fronts.map((f) => x.regions[f.region].ctrl!);
    expect(planReserves(g)!.now.eve).toBe(true);
    expect(near(g).length).toBeGreaterThan(0);
    expect(near(g)).not.toContain('GER');
    // (the same border, were Germany at peace with Britain too, is one to stand on: Romania's, before the war with Russia)
    for (const n of Object.values(g.nations)) n.atWar = n.id === 'GER' ? [] : n.atWar.filter((x) => x !== 'GER');
    expect(near(g)).toContain('GER');
  }, 120000);

  it('while it stands, no row of the list asks for that press', () => {
    const { g } = tired();
    const rows = (): string[] => TC.view().todo.map((r) => r.t).filter((t) => /CORPS (WAIT IN THE REAR|STAND FAR FROM THE FRONT)$/.test(t));
    TC.load(saveGame(g));
    expect(rows()).toHaveLength(1);
    g.flags[`sendk:${ME}`] = 1;
    TC.load(saveGame(g));
    expect(rows()).toEqual([]);
  });
});

describe('a row only where the page has its press', () => {
  it('one press does the whole of it: a second one in the same month finds nobody to send', () => {
    // (While it was built, 25 December 2026: fronts hard pressed before the press were so no longer after it, and troops on
    // the march away still counted as the watch of the border they stood on. Each freed more corps, one press after another.)
    TC.load(readFileSync(new URL('../unreal/TheaterCommand/Tools/map_feel/feel3-sov-dec1941.save.json', import.meta.url), 'utf8') as string);
    const { waiting, stays } = planReserves(now())!.now, stay = stays.flatMap((x) => x.corps.map((c) => c.id)).sort();
    expect(waiting).toHaveLength(22);
    expect(TC.act('moves:send').note).toMatch(/^22 corps are on the road to 8 places at the front/);
    const then = planReserves(now())!.now;
    expect(then.waiting).toEqual([]);
    expect(then.stays.flatMap((x) => x.corps.map((c) => c.id)).sort()).toEqual(stay);
    expect(TC.page('moves')!.top.some((b) => b.act === 'moves:send')).toBe(false);
  }, 60000);

  it('three corps in the west with the border of Romania open, too far off to be sent (Germany, November 1940)', () => {
    TC.load(readFileSync(new URL('../unreal/TheaterCommand/Tools/map_feel/feel7-ger-sep1940.save.json', import.meta.url), 'utf8') as string);
    const row = (): Row | undefined => TC.view().todo.find((r) => r.t.endsWith('CORPS WAIT IN THE REAR')), sends = (): Button[] => TC.page('moves')!.top.filter((b) => b.act === 'moves:send');
    expect([row()!.t, sends().length]).toEqual(['12 CORPS WAIT IN THE REAR', 1]);
    for (const a of ['moves:new:front', 'desk:build:staff', 'desk:towns:staff', 'moves:keep:1']) TC.act(a);
    for (let m = 0; m < 2; m++) {
      for (let k = 0; k < 4; k++) for (const a of ['strike:all', 'walkin:all']) TC.act(a);
      TC.act('moves:send');
      TC.endMonth();
    }
    TC.act('moves:send');
    TC.act('moves:keep:0');
    const { now: at, goals, close } = planReserves(now())!;
    expect([at.waiting.length >= 2, at.places >= 3, goals.length + close.length]).toEqual([true, true, 0]);
    expect(sends()).toEqual([]);
    expect(row()).toBeUndefined();
  }, 120000);
});

describe('beside a town that only its own guard holds (the playtest of whole campaigns, 26 December 2026)', () => {
  it('a quiet place asks for the divisions a siege needs, not for one corps, and the page says why', () => {
    // (Germany beside Turin for twelve months: two corps of a division each at the border, ten in the rear, "the front is full".)
    const { g } = rear();
    for (const c of g.corps) if (c.nat === ME && c.kind !== 'fort') c.divs = 1;
    const town = g.regions.find((r) => r.ctrl === 'GER' && (townSiege(g, r.id)?.guard ?? 0) > 0 && r.nb.some((j) => g.regions[j].ctrl === ME))!, place = g.regions[town.nb.find((j) => g.regions[j].ctrl === ME)!];
    for (const j of place.nb) if (atWar(g, ME, g.regions[j].ctrl)) for (const c of [...g.regions[j].units, ...(g.regions[j].garr ?? [])]) removeCorps(g, c);
    for (const c of [...place.units]) if (c.kind !== 'fort') removeCorps(g, c);
    const seen = sightOf(g, ME).fill(2), f = reservesOf(g, seen)!.fronts.find((x) => x.region === place.id)!;
    expect([f.weight, f.town?.at]).toEqual([0, town.id]);
    expect(f.town!.need).toBeCloseTo(TOWN_WANTS * Math.max(1, townSiege(g, town.id)!.guard) + 1, 6);
    const sent = planReserves(g, seen)!.goals.find((x) => x.front.region === place.id)!.send.map((x) => x.c), divs = (cs: Corps[]): number => cs.reduce((n, c) => n + c.divs * c.str, 0);
    expect(sent.length).toBeGreaterThan(RESERVE_QUIET);
    expect(divs(sent)).toBeGreaterThanOrEqual(f.town!.need);
    expect(divs(sent.slice(0, -1))).toBeLessThan(f.town!.need); // (and no more than that)
    // Where the divisions beside the town are enough already, LAY SIEGE sends them, and no more are asked for (Beirut, August 1945).
    const full = loadGame(saveGame(g))!, by = town.nb.find((j) => j !== place.id && full.regions[j].ctrl === ME);
    if (by !== undefined) { addCorps(full, ME, 'Beside it', 'inf', Math.ceil(f.town!.need), by, {}); expect(reservesOf(full, sightOf(full, ME).fill(2))!.fronts.find((x) => x.region === place.id)!.town).toBeUndefined(); }
    expect(by).toBeDefined();
    // Guns alone take none of that room: three gun units came to Milan first, and with five corps there the province was full.
    const guns = loadGame(saveGame(g))!;
    for (const c of guns.corps) if (c.nat === ME && c.kind !== 'fort') c.kind = 'art';
    expect(planReserves(guns, sightOf(guns, ME).fill(2))?.goals.find((x) => x.front.region === place.id)?.send.length ?? 0).toBeLessThanOrEqual(RESERVE_QUIET);
    // Troops of the enemy in the country round the town, and it is a place like any other.
    addCorps(g, 'GER', 'Back again', 'inf', 1, town.id, {});
    const back = loadGame(saveGame(g))!;
    expect(reservesOf(back, sightOf(back, ME).fill(2))!.fronts.find((x) => x.region === place.id)!.town).toBeUndefined();
  });
});
