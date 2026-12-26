// What a click on a page of the 3D game's campaign costs the rules (speed, 25 December 2026). The Mac's logs of the
// night before had a page answered in 50 ms on average and 197 at worst; asked of wars saved at their busiest, the list
// of sea crossings took America 0.8 s in the cloud, and most of it was one thing asked over and over: the same few seas
// counted for every quay and beach, a full account written for hundreds of crossings of which a dozen are shown, every
// target of every raid worked out with every group that could fly it to print one number, one nation's wealth summed
// again for each country of the world. Each of these is now asked once, or asked for the number alone. This file holds
// what that rests on: the short way gives the answer the long way gives, in wars of three countries.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { raidCount, raidKindRows, raidKinds, raidTargets, type RaidKind } from '../src/campaign/airwar';
import { allied, atWar } from '../src/campaign/game';
import { gateBar, gateBars } from '../src/campaign/gates';
import { civicSum } from '../src/campaign/buildings';
import { ledger } from '../src/campaign/economy';
import { crossingAccount, crossingsOf, fleetReach, seaReading, seaSide } from '../src/campaign/navy';
import { loadGame } from '../src/campaign/save';
import { dealWorth, hasTradeBook, tradeBook, tradeRoute } from '../src/campaign/trade';
import { lookAtTowns, planKeeps, townBooks, townsWorth } from '../src/campaign/townworth';
import { raidCountFor, raidMenu } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

const SAVES = [
  'unreal/TheaterCommand/Tools/map_feel/feel4-ger-dec1941.save.json',
  'unreal/TheaterCommand/Tools/map_feel/feel3-uk-jan1946.save.json',
  'unreal/TheaterCommand/Tools/map_feel/feel5-ita-mar1941.save.json',
];
const wars = new Map<string, Game>();
const war = (file: string): Game => { let g = wars.get(file); if (!g) wars.set(file, (g = loadGame(readFileSync(file, 'utf8') as string)!)); return g; };

describe.each(SAVES)('a page asked in %s', (file) => {
  it('counts each side of a sea once a reading, as it would count it afresh', () => {
    const g = war(file), me = g.human!;
    const others = [me, ...Object.keys(g.nations).filter((n) => atWar(g, me, n) || allied(g, me, n)).slice(0, 4)];
    const fresh = others.map((n) => g.seas.map((z) => [seaSide(g, z.id, n, false), seaSide(g, z.id, n, true)]));
    const kept = seaReading(g, () => others.map((n) => g.seas.map((z) => [seaSide(g, z.id, n, false), seaSide(g, z.id, n, true)])));
    expect(kept).toEqual(fresh);
    // (asked twice in a reading it is the one counted before; and it is gone with the reading)
    seaReading(g, () => expect(seaSide(g, 0, me, true)).toBe(seaSide(g, 0, me, true)));
    expect(seaSide(g, 0, me, true)).not.toBe(seaSide(g, 0, me, true));
  });

  it('gives each crossing it lists the account that crossing has when it is asked for alone', () => {
    const g = war(file), me = g.human!;
    const before = JSON.stringify(g.sky);
    const listed = crossingsOf(g, me, { short: true });
    for (const x of listed) expect(x.account).toEqual(crossingAccount(g, me, x.path, x.to));
    expect(JSON.stringify(g.sky)).toBe(before);
    // (asked for every beach: each beach once, open today, and no crossing the page lists to it is safer)
    const every = crossingsOf(g, me, { every: true });
    expect(new Set(every.map((x) => x.to.id)).size).toBe(every.length);
    const at = new Map(every.map((x) => [x.to.id, x]));
    for (const x of every) { expect(x.bar).toBeNull(); expect(x.account).toEqual(crossingAccount(g, me, x.path, x.to)); }
    for (const x of listed) if (x.bar === null && !x.planned) expect(at.get(x.to.id)!.account.risk).toBeLessThanOrEqual(x.account.risk);
  });

  it('counts a raid\'s targets as it would list them, for all his groups and for one', () => {
    const g = war(file), me = g.human!, KINDS = raidKindRows(g).map((k) => k.key as RaidKind);
    const mine = g.airFleets.filter((f) => f.nat === me).slice(0, 6).map((f) => f.id);
    for (const kind of KINDS) {
      expect(raidCount(g, kind), kind).toBe(raidTargets(g, kind).length);
      for (const id of mine) {
        expect(raidCount(g, kind, me, id), `${kind} ${id}`).toBe(raidTargets(g, kind, me, id).length);
        expect(raidCountFor(g, kind, id)).toBe(raidCount(g, kind, me, id));
      }
    }
    // (one group's targets are among those of all his groups)
    for (const kind of KINDS) for (const id of mine.slice(0, 2)) {
      const all = new Set(raidTargets(g, kind).map((t) => t.id));
      for (const t of raidTargets(g, kind, me, id)) expect(all.has(t.id), kind).toBe(true);
    }
    const menu = raidKinds(g);
    for (const row of menu) {
      expect(raidKinds(g, me, row.key)).toEqual([row]);
      expect(raidMenu(g, row.key)).toEqual(raidMenu(g).filter((k) => k.key === row.key));
    }
  });

  it('reads the trade book as each country of it would be read alone', () => {
    const g = war(file), me = g.human!;
    const book = tradeBook(g, me);
    expect(hasTradeBook(g, me)).toBe(book !== null);
    if (!book) return;
    for (const o of book.offers) {
      if (atWar(g, me, o.nat)) { expect(o.way, o.nat).toBe('none'); continue; }
      const r = tradeRoute(g, me, o.nat);
      expect(o.way, o.nat).toBe(r.way);
      expect(o.pays, o.nat).toBe(dealWorth(g, me, o.nat, r.way === 'none' ? 1 : r.keeps) * (1 - r.lost) * (1 + civicSum(g, me).trade));
    }
    expect(tradeBook(g, me)).toEqual(book);
  });

  it('looks at his towns once for the list with a factory and the list without', () => {
    const g = war(file), me = g.human!;
    const L = ledger(g, me), needs = { farms: 3, men: true };
    expect(townBooks(g, me, L)).toEqual(townBooks(g, me));
    expect(planKeeps(g, me, L)).toBe(planKeeps(g, me));
    const looked = lookAtTowns(g, me, needs), seen = JSON.stringify([looked.b, looked.all.map((o) => ({ ...o, town: '' })), [...looked.free]]);
    const home = g.regions.find((r) => r.ctrl === me && r.owner === me)!;
    const factory = { region: home.id, label: 'Factory', cost: 100, months: 3, gain: 20, need: '' } as unknown as Parameters<typeof townsWorth>[3];
    for (const f of [null, factory, null]) expect(townsWorth(g, me, needs, f, looked)).toEqual(townsWorth(g, me, needs, f));
    expect(JSON.stringify([looked.b, looked.all.map((o) => ({ ...o, town: '' })), [...looked.free]])).toBe(seen);
  });

  it('finds the gate that bars a fleet from each sea by one walk, as by a walk for each', () => {
    const g = war(file), me = g.human!;
    for (const f of g.fleets.filter((x) => x.nat === me).slice(0, 5)) {
      const barOf = gateBars(g, f), now = new Set(fleetReach(g, f));
      for (const z of g.seas) {
        expect(barOf(z.id), `${f.id} ${z.id}`).toEqual(gateBar(g, f, z.id));
        if (now.has(z.id)) expect(barOf(z.id)).toBeNull();
      }
    }
  });
});
