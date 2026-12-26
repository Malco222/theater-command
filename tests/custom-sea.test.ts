// A battle of your own at sea (Rules/custom-bridge.ts, domain 'sea'): offered only to a table that says it can command a
// fleet. Two fleets out of equal treasuries, at the campaign's own prices, on a war of only the two; fought on the sea
// field and told in the page's own after card. The units decide it: neither end of the sea, no flag and no water.
import { describe, expect, it } from 'vitest';
import { runOut } from '../src/battle/core/clock';
import { SeaSim } from '../src/battle/sea/sim';
import { SEA_CLASSES } from '../src/battle/sea/types';
import { createGame } from '../src/campaign/game';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import SAILORS from '../data/battle/sailors.json';
import { SEA_PLACES, customArmy, customCheck, customOffer, seaSandbox, shipsOf, type CustomSpec } from '../unreal/TheaterCommand/Rules/custom-bridge';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { evenLuck } from './sea-luck';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const spec = (over: Partial<CustomSpec> = {}): CustomSpec => ({
  domain: 'sea', place: 'nsea', size: 'battle', role: 'att', seed: 5, me: { nat: 'UK', kit: 3, train: 1 }, them: { nat: 'GER', kit: 3, train: 1 }, ...over,
});
const buys = (over: Partial<CustomSpec>, me: Record<string, number>, them: Record<string, number> | null = null): CustomSpec =>
  spec({ ...over, me: { nat: 'UK', kit: 3, train: 1, ...over.me, buys: me }, them: { nat: 'GER', kit: 3, train: 1, ...over.them, buys: them } });
const open = customOffer({ sea: true }) as any;

describe('the sea offered', () => {
  it('is shown and locked, and the offer is the one it was, until the table says it can command a fleet', () => {
    const shut = customOffer() as any;
    expect(shut.sea).toMatchObject({ open: false });
    expect(shut.sea.why).toMatch(/not ready yet/);
    expect('seaPlaces' in shut).toBe(false);
    expect(JSON.stringify(shut)).not.toMatch(/"ships"|"only"|seaBlurb/);
    expect(shut).toEqual(customOffer({ sea: false }));
    // (and the land's and the air's parts are the same open or shut)
    for (const k of ['land', 'air', 'kits', 'training', 'places', 'airPlaces', 'size']) expect(open[k]).toEqual(shut[k]);
    expect(open.nations.filter((n: any) => !n.only).map(({ ships: _s, ...n }: any) => n)).toEqual(shut.nations);
  });

  it('open: four kinds of ship at the arsenal\'s prices, a treasury for each size, and seas in open water', () => {
    expect(open.sea.open).toBe(true);
    expect(open.sea.buys.map((b: any) => [b.kind, b.count, b.cost])).toEqual([['bb', 1, 40], ['cv', 1, 36], ['ca', 1, 12], ['dd', 4, 10]]);
    expect(open.sizes.map((x: any) => x.sea)).toEqual([100, 140, 200]);
    for (const x of open.sizes) expect(x.seaBlurb.length).toBeGreaterThan(20);
    expect(open.seaPlaces.length).toBe(SEA_PLACES.length);
    for (const p of open.seaPlaces) expect(Object.keys(p)).toEqual(['id', 'region', 'month', 'name', 'blurb']);
  });

  it('says what each nation can sail: battleships and carriers where the campaign lets it have them, none without a coast', () => {
    const all = ['bb', 'cv', 'ca', 'dd'];
    for (const n of ['UK', 'GER', 'USA', 'SOV', 'FRA', 'ITA', 'JAP', 'CAN', 'AUS', 'NZL', 'VIC']) expect(shipsOf(n), n).toEqual(all);
    for (const n of ['SWE', 'NOR', 'POL', 'GRE', 'TUR', 'NED']) expect(shipsOf(n), n).toEqual(['ca', 'dd']);
    // (Brazil had battleships of its own on the first day, and never a carrier)
    expect(shipsOf('BRA')).toEqual(['bb', 'ca', 'dd']);
    for (const n of ['SUI', 'HUN', 'LUX', 'SVK']) expect(shipsOf(n), n).toEqual([]);
    // Japan and the dominions are for the sea alone: the land's and the air's battlefields do not know them.
    expect(open.nations.filter((n: any) => n.only).every((n: any) => n.only === 'sea' && n.ships.length > 0)).toBe(true);
    expect(open.nations.find((n: any) => n.nat === 'JAP')).toMatchObject({ name: 'Japan', adj: 'Japanese', major: true, only: 'sea' });
  });
});

describe('the computer\'s fleet', () => {
  it('fits its treasury and the room, always with a screen, and only what its nation can sail', () => {
    for (const { nat, ships } of open.nations as { nat: string; ships: string[] }[]) for (const size of ['clash', 'battle', 'great']) {
      if (!ships.length) continue;
      const a = customArmy(spec({ size, me: { nat } }), 'me');
      expect(a.spent, nat + size).toBeLessThanOrEqual(a.budget);
      expect(a.spent, nat + size).toBeGreaterThanOrEqual(a.budget * 0.85);
      expect(SEA_CLASSES.reduce((n, k) => n + (a.buys[k] ?? 0) * (k === 'dd' ? 4 : 1), 0)).toBeLessThanOrEqual(a.room);
      expect(a.buys.dd).toBeGreaterThan(0);
      for (const k of Object.keys(a.buys)) expect(ships, nat).toContain(k);
    }
    expect(customArmy(spec({ size: 'great' }), 'them').buys).toEqual({ bb: 3, cv: 1, ca: 2, dd: 2 });
  });
});

describe('whether two fleets can meet', () => {
  it('says plainly what is wrong with a pick', () => {
    const why = (s: CustomSpec) => customCheck(s).why;
    expect(customCheck(spec())).toMatchObject({ ok: true, why: null });
    expect(why(spec({ place: 'orel' }))).toBe('Pick a sea.');
    expect(why(spec({ them: { nat: 'UK' } }))).toMatch(/two different nations/);
    expect(why(spec({ me: { nat: 'SUI' } }))).toBe('Switzerland has no coast, and no navy: pick a nation with a harbour.');
    expect(why(buys({}, {}))).toBe('Your fleet has nothing in it yet.');
    expect(why(buys({}, { bb: 4 }))).toBe('Your fleet costs 16,000, more than the treasury of 14,000.');
    expect(why(buys({}, { ca: 3, dd: 4 }))).toBe('Your fleet has 19 ships; there is room in this battle for 18.');
    expect(why(buys({ me: { nat: 'SWE' } }, { bb: 1 }))).toBe('Sweden has no battleships and could not build one: only a great power\'s navy can.');
    expect(why(buys({ me: { nat: 'BRA' } }, { cv: 1, dd: 1 }))).toBe('Brazil has no carriers and could not build one: only a great power\'s navy can.');
    expect(why(buys({}, { cv: 3 }))).toBe('Your fleet needs ships with guns: carriers cannot hold the sea alone.');
    expect(why(buys({}, { ca: 1 }, { cv: 1 }))).toBe('The computer\'s fleet needs ships with guns: carriers cannot hold the sea alone.');
    expect(why(buys({}, { cv: 1, ca: 2 }, { cv: 1, dd: 2 }))).toMatch(/^Carriers on both sides and no battleship/);
    expect(why(buys({}, { cv: 1, ca: 2 }, { cv: 1, bb: 1 }))).toBeNull();
    expect(why(buys({}, { cv: 1, ca: 2 }, { ca: 3 }))).toBeNull();
  });
  it('counts the spending and the ships of each side', () => {
    const c = customCheck(buys({}, { bb: 1, dd: 2 }, { ca: 4 }));
    expect(c.me).toMatchObject({ spent: 60, budget: 140, room: 18, count: 9 });
    expect(c.them).toMatchObject({ spent: 48, count: 4 });
  });
});

describe('the battle the two fleets fight', () => {
  it('is made in every sea, either side his, with only the two fleets in it and no admiral or coast to tip it', () => {
    for (const p of SEA_PLACES) for (const role of ['att', 'def'] as const) {
      const box = seaSandbox(spec({ place: p.id, role }))!, t = box.ticket;
      expect(t.place.zoneName).toBe(p.sea);
      expect(t.title).toBe(`A battle of your own: ${p.name}`);
      expect(box.look).toMatchObject({ when: { month: p.month - 1 }, latLon: p.at });
      expect([t.att.human, t.def.human]).toEqual([role === 'att', role === 'def']);
      expect(t[role].nat).toBe('UK');
      expect(t.place.air).toEqual({ att: 0, def: 0 });
      expect(t.place.fleets.map((f) => [f.admiral, f.deck])).toEqual([[null, 1], [null, 1]]);
      expect(box.g.fleets.length).toBe(2);
      // (made afresh from the same pick, the same battle)
      expect(JSON.stringify(seaSandbox(spec({ place: p.id, role }))!.ticket)).toBe(JSON.stringify(t));
    }
  });

  it('is fought on a sea the sailors\' table knows, or no man would ever be seen in its water', () => {
    // ("The wide Pacific" said 'philippine', which no table has: its sunk ships went down without a soul)
    const water = SAILORS.water as Record<string, unknown>;
    for (const p of SEA_PLACES) expect(water[p.key], p.name).toMatch(/^[actw]{12}$/);
  });

  it('gives no flag an edge: trained and fitted out alike, every navy\'s ships weigh the same', () => {
    for (const kit of [1, 2, 3, 4]) {
      const muls = new Set<number>();
      for (const { nat, ships } of open.nations as { nat: string; ships: string[] }[]) {
        if (!ships.length) continue;
        const t = seaSandbox({ ...buys({}, { ca: 4, dd: 2 }, { ca: 4, dd: 2 }), me: { nat, kit, train: 1, buys: { ca: 4, dd: 2 } }, them: { nat: nat === 'GER' ? 'UK' : 'GER', kit, train: 1, buys: { ca: 4, dd: 2 } } })!.ticket;
        muls.add(t.place.fleets[0].mul);
        expect(t.reckoning.odds, nat).toBeCloseTo(1, 9);
      }
      expect(muls.size, 'kit ' + kit).toBe(1);
    }
  }, 60_000);

  it('better training and better kit raise the odds', () => {
    const odds = (me: object) => seaSandbox({ ...spec(), me: { nat: 'UK', kit: 2, train: 1, ...me }, them: { nat: 'GER', kit: 2, train: 1 } })!.ticket.reckoning.odds;
    expect(odds({})).toBeCloseTo(1, 9);
    expect(odds({ train: 3 })).toBeGreaterThan(1.2);
    expect(odds({ kit: 4 })).toBeGreaterThan(1.05);
    expect(odds({ train: 0 })).toBeLessThan(0.9);
  });

  // The luck of the day spread evenly over the dice's run, as the parity test does (tests/sea-luck.ts). Three hundred games
  // a size on seeds of all kinds, by hand, gave the attack .470, .473 and .467.
  it.each(['clash', 'battle', 'great'])('%s: with the staff on both sides and the computer\'s own picks, neither end wins much more than half', (size) => {
    let won = 0;
    const seeds = evenLuck(24);
    for (const seed of seeds) {
      const t = seaSandbox(spec({ size, seed }))!.ticket;
      const sim = new SeaSim({ ...t, att: { ...t.att, human: false } });
      runOut(sim);
      if (sim.over!.winner === 'att') won++;
    }
    expect(won / seeds.length).toBeGreaterThanOrEqual(0.3);
    expect(won / seeds.length).toBeLessThanOrEqual(0.7);
  }, 120_000);
});

describe('from FIGHT to the after card, on the table\'s own calls', () => {
  /** Played to its end on the table's clock at four times the pace, his fleet sent at the enemy at the start. */
  function played(over: Partial<CustomSpec>, orders = true): any {
    const start = TC().customSeaStart(spec(over));
    expect(start, String(TC().customWhy())).toBeTruthy();
    if (orders) {
      const of = (side: boolean) => start.view.units.filter((u: any) => (u.side === start.view.me) === side);
      expect(TC().battleOrder({ do: 'attack', units: of(true).map((u: any) => u.id), target: of(false)[0].id }).ok).toBe(true);
    }
    TC().battleSpeed(4);
    let out = start.view;
    for (let k = 0; k < 2000 && !out.over; k++) out = TC().battleTick(4);
    expect(out.over).toBeTruthy();
    return { start, end: TC().battleEnd() };
  }

  it('starts with no war on the table, and hands the page its level and its lines', () => {
    const { start, end } = played({ size: 'clash' });
    expect(Object.keys(start)).toEqual(['field', 'head', 'look', 'view']);
    expect(start.head).toMatchObject({ title: 'A battle of your own: The North Sea', zoneName: 'North Sea', att: { nat: 'UK', human: true }, def: { nat: 'GER', human: false } });
    expect(start.look).toMatchObject({ lat: 56.3, lon: 3.2 });
    expect(start.look.when).toMatchObject({ month: 4 });
    expect(Object.keys(start.view.sea.called).length).toBe(start.view.units.length);
    expect(end.after.level).toMatch(/victory|defeat/i);
    expect(end.after.lines.length).toBeGreaterThan(1);
  }, 60_000);

  it('the same when he defends, his own name on his own ships', () => {
    const { start, end } = played({ size: 'clash', role: 'def', place: 'coral', me: { nat: 'JAP' }, them: { nat: 'USA' } }, false);
    expect(start.view.me).toBe('def');
    expect(start.head).toMatchObject({ zoneName: 'Coral Sea', def: { nat: 'JAP', human: true } });
    expect(end.after.level).toMatch(/victory|defeat/i);
  }, 60_000);

  it('handed to the staff before a shot, the card tells what their settlement cost', () => {
    TC().customSeaStart(spec({ size: 'great' }));
    TC().battleSpeed(1);
    let out = TC().battleTick(1);
    expect(TC().battleOrder({ do: 'dice' }).ok).toBe(true);
    for (let k = 0; k < 20 && !out.over; k++) out = TC().battleTick(4);
    expect(out.over).toBeTruthy();
    const end = TC().battleEnd();
    expect(end.after.lines.join(' ')).toMatch(/staff/);
    expect(end.after.lines.join(' ')).toMatch(/lost|sunk/);
  });

  it('says why where it cannot be fought, and starts nothing', () => {
    expect(TC().customSeaStart(spec({ me: { nat: 'LUX' } }))).toBeNull();
    expect(TC().customWhy()).toMatch(/no coast/);
    expect(TC().customSeaStart({ ...spec(), domain: 'land' })).toBeNull();
  });

  it('a campaign on the table is not touched by it', () => {
    TC().load(saveGame(startOpen(createGame(5, 'UK'))));
    const was = TC().save().text;
    played({ size: 'clash' }, false);
    expect(TC().save().text).toBe(was);
  }, 90_000);
});
