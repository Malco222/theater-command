// The pages the update after 26 December 2026 made slower (MOVES with "The way to an enemy overseas" and with an ally to
// ask along, PEACE with the prices), and the shorter ways they are read by since. Nothing on them changed: each shorter
// way is asked here beside the longer one it stands for, on wars saved from play.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { gunzipSync } from 'node:zlib';
import { afloat, airBases, airFleetsOf, airRange, km, skyReach } from '../src/campaign/air';
import { copiesOf } from '../src/campaign/drypeace';
import { allied, atWar } from '../src/campaign/game';
import { looking } from '../src/campaign/look';
import { farGround } from '../src/campaign/marches';
import { alliesOf, placesFor, setMeeting, strikesAt } from '../src/campaign/meeting';
import { crossingRisk, sailRisks, sailWay, seaReading, sortieAgainst } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { countMonths, seaLook, seaMarchTo, seaMarches } from '../src/campaign/seamarch';
import { fieldCtrl } from '../src/campaign/siege';
import type { Game } from '../src/campaign/types';

const war = (name: string): Game => loadGame(gunzipSync(readFileSync(new URL(`../unreal/TheaterCommand/Tools/pacific_run/saves/${name}.json.gz`, import.meta.url))).toString())!;
const WARS = ['usa-1942-03-landings-on', 'usa-1943-11-carriers-bare', 'jap-1944-06-manchuria-falling', 'chn-1942-03-alone'];

describe.each(WARS)('%s', (name) => {
  it('an ally could strike where its whole list of places says so', () => {
    const g = war(name);
    setMeeting(g, true);
    const foe = g.regions.filter((r) => atWar(g, g.human!, fieldCtrl(g, r))).map((r) => r.id);
    let some = 0;
    for (const n of alliesOf(g).slice(0, 4)) {
      // (Asked before the long list and after it: the first time there is no reading of the ally's fronts to go by.)
      const first = strikesAt(g, n, foe), all = placesFor(g, n, 'strike', 999);
      expect([...first].sort((a, b) => a - b), n).toEqual(all.filter((id) => foe.includes(id)).sort((a, b) => a - b));
      expect([...strikesAt(g, n, foe)].sort((a, b) => a - b), n).toEqual([...first].sort((a, b) => a - b));
      for (const id of all.slice(0, 5)) expect(strikesAt(war(name), n, [id]).size, `${n} at ${g.regions[id].name}`).toBeLessThanOrEqual(1);
      some += all.length;
    }
    if (name.startsWith('usa')) expect(some).toBeGreaterThan(5);
  }, 60_000);

  it('the order over the sea to a place is the one read from the look at all of them', () => {
    const g = war(name), me = g.human!, at = new Set<number>();
    let ways = 0;
    for (const c of g.corps.filter((x) => !x.dead && x.nat === me && x.kind !== 'fort' && x.town === undefined)) {
      if (at.has(c.reg) || at.size >= 6) continue;
      at.add(c.reg);
      const ground = farGround(g, c), sea = seaLook(g, c, ground), there = [...sea.places()];
      for (let i = 0; i < there.length; i += Math.max(1, there.length >> 4)) {
        const way = seaMarchTo(g, c, there[i], ground);
        // (The look ends at 900 places: past them its months are a first guess, and the order is asked for by itself.)
        if (there.length < 900) expect(sea.months(there[i])).toBe(way ? countMonths(c, way.arrives) : undefined);
        expect(sea.to(there[i]), `${c.name} to ${g.regions[there[i]].name}`).toEqual(way);
        if (way) ways++;
      }
      expect([...seaMarches(g, c, ground)]).toEqual(there.map((id) => [id, sea.months(id)]));
      const none = g.regions.find((r) => !allied(g, me, r.ctrl))!;
      expect(sea.to(none.id)).toBeNull();
    }
    if (name.startsWith('usa')) expect(ways).toBeGreaterThan(20);
  }, 60_000);

  it('a voyage is as dangerous inside a sea reading as outside one', () => {
    const g = war(name), me = g.human!, ports = g.regions.filter((r) => r.port && r.seas.length && allied(g, me, r.ctrl)).filter((_, i) => i % 9 === 0).slice(0, 24);
    const alone = ports.map((a) => ports.map((b) => { const p = sailWay(g, me, a, b); return p ? [crossingRisk(g, me, p), sortieAgainst(g, me, p)] : null; }));
    const read = seaReading(g, () => ports.map((a) => { const to = sailRisks(g, me, a); return ports.map((b) => { const v = to(b), p = sailWay(g, me, a, b); return v < 0 || !p ? null : [v, sortieAgainst(g, me, p)]; }); }));
    expect(read).toEqual(alone);
    expect(ports.map((a) => { const to = sailRisks(g, me, a); return ports.map((b) => to(b)); })).toEqual(alone.map((row) => row.map((x) => x?.[0] ?? -1)));
  }, 60_000);

  it('fighters reach the shores they reached when every field in the world was asked first', () => {
    const g = war(name);
    for (const n of [g.human!, ...g.nations[g.human!].atWar.slice(0, 2)]) {
      const wings = airFleetsOf(g, n).filter((f) => f.kind === 'ftr' && f.ftr > 0 && !afloat(f)), far = new Map<number, number>(), seen = new Set<number>(), reach = skyReach(g, n);
      for (const f of wings) { const range = airRange(f, g).ftr; if (seen.has(range)) continue; seen.add(range); for (const r of airBases(g, f)) far.set(r.id, Math.max(far.get(r.id) ?? 0, range)); }
      for (const r of g.regions.filter((x, i) => x.seas.length && i % 17 === 0)) {
        let want: ReturnType<typeof reach> = null, d = Infinity;
        for (const f of wings) if (km(g, f.base, r.id) <= airRange(f, g).ftr) { want = { how: 'now', base: f.base }; break; }
        if (!want) for (const [base, range] of far) { const k = km(g, base, r.id); if (k <= range && k < d) { d = k; want = { how: 'forward', base }; } }
        expect(reach(r.id), `${n} over ${r.name}`).toEqual(want);
      }
    }
  }, 60_000);
});

it('each copy of a game is its own, with the ties of the game', () => {
  const g = war('jap-1944-06-manchuria-falling'), text = saveGame(g), next = copiesOf(g), a = next(), b = next();
  for (const h of [a, b]) {
    expect(saveGame(h)).toBe(text);
    for (const c of h.corps) if (!c.dead) expect(h.regions[c.reg].units.includes(c)).toBe(g.regions[c.reg].units.some((u) => u.id === c.id));
    expect(Object.values(h.byName).every((r) => h.regions[r.id] === r)).toBe(true);
    expect(h.regions[7].nb).toBe(g.regions[7].nb);
  }
  // (All that is done to the first is unknown to the second, and to the game.)
  a.corps.forEach((c) => { c.str = 0.123; c.reg = 0; });
  a.regions.forEach((r) => { r.ctrl = 'XXX'; r.units.length = 0; });
  Object.keys(a.nations).forEach((n) => { a.nations[n].atWar.length = 0; a.nations[n].alive = false; });
  Object.keys(a.flags).forEach((k) => { a.flags[k] = -7; });
  a.fleets.forEach((f) => { f.zone = -9; }); a.airFleets.forEach((f) => { f.base = -9; }); a.headlines.length = 0; a.reports.length = 0; a.rng.next();
  expect(saveGame(b)).toBe(text);
  expect(saveGame(g)).toBe(text);
  expect(looking(g, () => saveGame(copiesOf(g)()))).toBe(text);
});
