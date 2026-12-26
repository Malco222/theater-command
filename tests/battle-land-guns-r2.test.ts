// Ships' guns on the land field (release 2, the shore guns; Brian, 2026-11-26 03:49Z: "battleships should be able to
// bombard coastal towns and troops near them", and 2026-12-26: "how about unified battles where land sea and air units
// can all work together?"). A side's fleets off a coastal battle are guests on the field by the fighters' book
// (tests/battle-land-air.test.ts): the card counted their gunfire, the side's blows hold that share back while it has
// salvos left, and each salvo pays it out where its shells fall, never more. No guns on the ticket, nothing changes;
// no salvo before the armies meet; the staff fire one left ready; the player's own falls where he calls it; no shell
// of his side falls among his own men; and beside fighters on call each keeps its own book.
import { describe, expect, it } from 'vitest';
import type { AirOnCall, FieldEvent, SeaOnCall, Side } from '../src/battle/core';
import { LAND, LandBattle, handBack, landTicket, sampleTicket } from '../src/battle/land';
import { setShoreGuns } from '../src/campaign/fleets';
import { assess, createGame, relocate } from '../src/campaign/game';
import type { Gunfire } from '../src/campaign/gunfire';
import { zoneOf } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Fleet, Game, Region } from '../src/campaign/types';

const FLEET = (id: number, nat: string, heavy = true): SeaOnCall['fleets'] => [{ id, name: `${id} Fleet`, nat, heavy }];
const GUNS = (share: number, salvos = 3, nat = 'UK', heavy = true): SeaOnCall => ({ share, salvos, fleets: FLEET(1, nat, heavy) });
const AIR = (share: number, strikes = 3, nat = 'UK'): AirOnCall => ({ share, strikes, groups: [{ id: 1, name: '1 Group', nat, planes: 40, lose: 0.5 }] });

/** The plain order: every block of the attack at the enemy block nearest them, the defence on the computer. */
function plain(b: LandBattle): void {
  b.ai.att = false; b.ai.def = true;
  const mine = b.units.filter((u) => u.side === 'att' && u.kind !== 'fort'), foes = b.units.filter((u) => u.side === 'def');
  const cx = mine.reduce((a, u) => a + u.x, 0) / mine.length, cy = mine.reduce((a, u) => a + u.y, 0) / mine.length;
  const t = foes.reduce((m, f) => (Math.hypot(f.x - cx, f.y - cy) < Math.hypot(m.x - cx, m.y - cy) ? f : m), foes[0]);
  b.command({ do: 'attack', units: mine.map((u) => u.id), target: t.id }, 'att');
}

/** Fight it out, every event kept. 'each' runs before every tick. */
function fight(b: LandBattle, each?: (b: LandBattle) => void): FieldEvent[] {
  const ev: FieldEvent[] = [];
  for (let i = 0; i < 1e5 && !b.over; i++) { each?.(b); b.step(); ev.push(...b.view().events); }
  return ev;
}

const ticket = (sea?: Partial<Record<Side, SeaOnCall>>, air?: Partial<Record<Side, AirOnCall>>, seed = 7919 * 3 + 13) =>
  sampleTicket('plains', 1.25, { seed, humanAtt: true, date: 'June 1942', ...(sea ? { sea } : {}), ...(air ? { air } : {}) });

const adds = (l: { withheld: number; landed: number; wasted: number }): number => Math.abs(l.withheld - l.landed - l.wasted) / Math.max(1, l.withheld);

describe('no ships\' guns on call, no change', () => {
  it('a side with no share, no salvos or no fleet is a battle without them: the same events, the same end, nothing in the view', () => {
    const run = (sea?: Partial<Record<Side, SeaOnCall>>) => { const b = new LandBattle(ticket(sea)); plain(b); return { ev: fight(b), b }; };
    const none = run();
    for (const sea of [{ att: GUNS(0) }, { att: GUNS(0.1, 0) }, { att: { share: 0.1, salvos: 2, fleets: [] } }]) {
      const got = run(sea);
      expect(got.ev).toEqual(none.ev);
      expect(got.b.over).toEqual(none.b.over);
      expect(got.b.hasGuns('att')).toBe(false);
    }
    expect('guns' in new LandBattle(ticket()).view()).toBe(false);
    expect(none.ev.some((e) => e.what === 'land:guns-call' || e.what === 'land:guns-fell')).toBe(false);
  });
});

describe('the salvos carry what the card counted, no more', () => {
  it('what the blows held back is paid where the shells fall: the ledger adds up, for either side and both', () => {
    for (const sea of [{ att: GUNS(0.13) }, { def: GUNS(0.09, 2, 'GER') }, { att: GUNS(0.05), def: GUNS(0.03, 2, 'GER') }]) {
      const b = new LandBattle(ticket(sea));
      plain(b); fight(b);
      for (const s of ['att', 'def'] as Side[]) {
        if (!b.hasGuns(s)) continue;
        expect(b.seaLedger[s].withheld).toBeGreaterThan(0);
        expect(adds(b.seaLedger[s])).toBeLessThan(1e-9);
      }
    }
  });
  it('the staff fire every salvo of a side nobody aims for: none of it is wasted, and each is drawn as its shells', () => {
    const b = new LandBattle(ticket({ att: GUNS(0.13) }));
    plain(b);
    const ev = fight(b), calls = ev.filter((e) => e.what === 'land:guns-call' && e.side === 'att'), fell = ev.filter((e) => e.what === 'land:guns-fell');
    expect(calls.length).toBeGreaterThan(0);
    expect(calls.every((e) => e.extra!.by === 'staff' && e.text === 'The staff called in the ships\' guns.')).toBe(true);
    expect(b.seaLedger.att.landed).toBeGreaterThan(0);
    expect(b.seaLedger.att.wasted).toBe(0);
    // A battleship's shells are drawn as the heaviest burst the field has, marked as the ships'.
    const shells = ev.filter((e) => e.what === 'shell' && (e.extra as { naval?: boolean } | undefined)?.naval);
    expect(shells.length).toBe(fell.length * LAND.sea.shells);
    expect(shells.every((e) => e.cal === 'bomb')).toBe(true);
    // Every salvo that fell says what it struck, in the player's dispatches.
    expect(fell.every((e) => /^The ships' guns shelled /.test(e.text))).toBe(true);
  });
  it('a fleet with no battleships fires a heavy gun\'s shells', () => {
    const b = new LandBattle(ticket({ att: GUNS(0.13, 3, 'UK', false) }));
    plain(b);
    const shells = fight(b).filter((e) => e.what === 'shell' && (e.extra as { naval?: boolean } | undefined)?.naval);
    expect(shells.length).toBeGreaterThan(0);
    expect(shells.every((e) => e.cal === 'heavy')).toBe(true);
  });
  it('no salvo before the armies meet, and the first not before LAND.sea.first after', () => {
    const b = new LandBattle(ticket({ att: GUNS(0.13) }));
    plain(b);
    expect(b.gunsWhyNot('att')).toBe('After the armies meet');
    expect(b.callGuns('att', [400, 400])).toBe(false);
    const first = fight(b).find((e) => e.what === 'land:guns-call');
    expect(first).toBeDefined();
    expect(first!.t).toBeGreaterThanOrEqual(b.contactAt! + LAND.sea.first);
  });
  it('a block that leaves the field still pays what it is owed, never wasted', () => {
    const b = new LandBattle(ticket({ att: GUNS(0.13) }));
    plain(b);
    let sent = false;
    fight(b, (x) => {
      if (sent || x.contactAt === null || x.t < x.contactAt + 25) return;
      sent = true;
      const bank = (x as unknown as { seaBank: Record<Side, Map<number, number>> }).seaBank.att;
      x.command({ do: 'withdraw', units: [...bank.keys()].filter((id) => x.unit(id)?.state !== 'gone') }, 'def');
    });
    expect(sent).toBe(true);
    expect(b.seaLedger.att.wasted).toBe(0);
    expect(adds(b.seaLedger.att)).toBeLessThan(1e-9);
  });
  it('handed to the staff, what is owed is paid before the roll, a salvo on its way too, and the chance offered counts it', () => {
    const make = (): LandBattle => { const b = new LandBattle(ticket({ att: GUNS(0.13) })); plain(b); return b; };
    const b = make();
    // To the moment a salvo is on its way, with the bank filling again behind it.
    for (let i = 0; i < 1e5 && !b.over && !(b.gunsView().guns?.att?.eta ?? 0); i++) b.step();
    for (let i = 0; i < 20 && !b.over; i++) b.step();
    expect(b.over).toBeNull();
    const x = b as unknown as { standing(due?: Map<number, number>): Record<Side, number>; dueNow(): Map<number, number> | undefined; payGuns(): void };
    const seen = x.standing(x.dueNow());
    const copy = make();
    while (copy.t < b.t) copy.step();
    (copy as unknown as typeof x).payGuns();
    const paid = copy.standing();
    expect(seen.att).toBeCloseTo(paid.att, 12);
    expect(seen.def).toBeCloseTo(paid.def, 12);
    b.command({ do: 'dice' }, 'att');
    expect(b.over).not.toBeNull();
    expect(b.seaLedger.att.withheld).toBeGreaterThan(0);
    expect(adds(b.seaLedger.att)).toBeLessThan(1e-9);
    expect(b.seaLedger.att.wasted).toBe(0);
  });
  it('the same ticket and the same orders give the same battle, salvos and all', () => {
    const a = new LandBattle(ticket({ att: GUNS(0.1), def: GUNS(0.05, 2, 'GER') })), b = new LandBattle(ticket({ att: GUNS(0.1), def: GUNS(0.05, 2, 'GER') }));
    plain(a); plain(b);
    expect(fight(a)).toEqual(fight(b));
    expect(a.over).toEqual(b.over);
  });
});

describe('the player\'s own salvo', () => {
  /** A battle fought to the second the attack's first salvo is ready, the staff's call not yet made. */
  const ready = (): LandBattle => {
    const b = new LandBattle(ticket({ att: GUNS(0.13) }));
    plain(b);
    for (let i = 0; i < 1e5 && !b.over && !b.gunsReady('att'); i++) b.step();
    expect(b.gunsReady('att')).toBe(true);
    return b;
  };
  it('falls round the point he calls: on an enemy block it lands and says so, and nothing of it falls before it arrives', () => {
    const b = ready();
    const bank = (b as unknown as { seaBank: Record<Side, Map<number, number>> }).seaBank.att;
    const owed = [...bank.values()].reduce((n, v) => n + v, 0), landed0 = b.seaLedger.att.landed;
    expect(owed).toBeGreaterThan(0);
    // The enemy block farthest from his own men, so the point is clear of them.
    const mine = b.units.filter((u) => u.side === 'att'), far = (f: { x: number; y: number }): number => Math.min(...mine.map((u) => Math.hypot(u.x - f.x, u.y - f.y)));
    const t = b.units.filter((u) => u.side === 'def' && u.kind !== 'fort' && u.state !== 'gone').reduce((m, f) => (far(f) > far(m) ? f : m));
    expect(b.gunsWhyNot('att', [t.x, t.y])).toBeNull();
    const called = b.t;
    expect(b.command({ do: 'land:guns', x: t.x, y: t.y }, 'att')).toBe(true);
    expect(b.gunsWhyNot('att')).toBe('A salvo is on its way');
    expect(b.gunsView().guns!.att!.at).toEqual([Math.round(t.x * 10) / 10, Math.round(t.y * 10) / 10]);
    // The enemy is not told where it will fall until it does.
    expect(b.gunsView('def').guns!.att!.at).toBeNull();
    expect(b.gunsView('def').guns!.att!.eta).toBeNull();
    const ev: FieldEvent[] = [];
    while (!b.over && b.t < called + LAND.sea.eta + LAND.sea.secs + 1) { b.step(); ev.push(...b.view().events); }
    const shells = ev.filter((e) => e.what === 'shell' && (e.extra as { naval?: boolean } | undefined)?.naval);
    expect(shells.length).toBeGreaterThan(0);
    expect(shells.every((e) => e.t >= called + LAND.sea.eta - 1e-9)).toBe(true);
    // Each shell within the pattern round the point called.
    expect(shells.every((e) => Math.hypot(e.x! - t.x, e.y! - t.y) <= Math.hypot(LAND.sea.long, LAND.sea.wide) + 3)).toBe(true);
    expect(b.seaLedger.att.landed).toBeGreaterThan(landed0);
    const said = ev.find((e) => e.what === 'land:guns-fell');
    expect(said?.text).toMatch(/^The ships' guns shelled /);
    expect(adds({ withheld: owed, landed: b.seaLedger.att.landed - landed0, wasted: b.seaLedger.att.wasted })).toBeLessThan(1e-9);
  });
  it('called on empty ground, all of it is lost: the card\'s share is spent, not kept', () => {
    const b = ready();
    const bank = (b as unknown as { seaBank: Record<Side, Map<number, number>> }).seaBank.att;
    const owed = [...bank.values()].reduce((n, v) => n + v, 0);
    // A corner of the field far from every block.
    const corners: [number, number][] = [[5, 5], [5, b.field.h - 5], [b.field.w - 5, 5], [b.field.w - 5, b.field.h - 5]];
    const clear = (p: [number, number]): number => Math.min(...b.units.filter((u) => u.state !== 'gone').map((u) => Math.hypot(u.x - p[0], u.y - p[1]) - Math.max(u.w, u.d) / 2));
    const at = corners.reduce((m, p) => (clear(p) > clear(m) ? p : m));
    expect(clear(at)).toBeGreaterThan(LAND.sea.close + Math.hypot(LAND.sea.long, LAND.sea.wide));
    const called = b.t, landed0 = b.seaLedger.att.landed;
    expect(b.callGuns('att', at)).toBe(true);
    const ev: FieldEvent[] = [];
    while (!b.over && b.t < called + LAND.sea.eta + LAND.sea.secs + 1) { b.step(); ev.push(...b.view().events); }
    expect(b.seaLedger.att.landed).toBe(landed0);
    expect(b.seaLedger.att.wasted).toBeCloseTo(owed, 9);
    expect(ev.find((e) => e.what === 'land:guns-fell')?.text).toBe('The ships\' salvo fell on empty ground.');
  });
  it('is refused within LAND.sea.close of his own men, and costs him nothing', () => {
    const b = ready();
    const own = b.units.find((u) => u.side === 'att' && u.state !== 'gone')!;
    expect(b.gunsWhyNot('att', [own.x, own.y])).toBe('Too close to your own men');
    expect(b.callGuns('att', [own.x, own.y])).toBe(false);
    expect(b.gunsReady('att')).toBe(true);
    expect(b.gunsView().guns!.att!.left).toBe(3);
  });
  it('no shell of his side ever falls within LAND.sea.own of his own men, whoever calls it', () => {
    const b = new LandBattle(ticket({ att: GUNS(0.13, 6) }));
    plain(b);
    let n = 0;
    for (let i = 0; i < 1e5 && !b.over; i++) {
      // His own call whenever one is ready, on the enemy block nearest his men that he may still call it on.
      if (b.gunsReady('att')) {
        const mine = b.units.filter((u) => u.side === 'att' && u.state !== 'gone');
        const near = (f: { x: number; y: number }): number => Math.min(...mine.map((u) => Math.hypot(u.x - f.x, u.y - f.y)));
        const t = b.units.filter((u) => u.side === 'def' && u.kind !== 'fort' && u.state !== 'gone' && b.gunsWhyNot('att', [u.x, u.y]) === null).sort((p, q) => near(p) - near(q))[0];
        if (t) b.callGuns('att', [t.x, t.y]);
      }
      b.step();
      for (const e of b.view().events) {
        if (e.what !== 'shell' || !(e.extra as { naval?: boolean } | undefined)?.naval) continue;
        n++;
        for (const u of b.units) if (u.side === 'att' && u.state !== 'gone' && u.state !== 'withdrawn') expect(Math.hypot(u.x - e.x!, u.y - e.y!) - Math.max(u.w, u.d) / 2).toBeGreaterThanOrEqual(LAND.sea.own - 2.5);
      }
    }
    expect(n).toBeGreaterThan(0);
    expect(adds(b.seaLedger.att)).toBeLessThan(1e-9);
  });
});

describe('the field ends as the card priced it', () => {
  it('guns on call shift who wins no more than fighters on call do: over 40 fields, within a tenth of the same field without them', () => {
    // The card's strength is the same with the guns as without (the ticket's odds are the card's): held back and paid
    // late, a share of it must not make the side that has the ships lose the battles it won, nor win those it lost.
    const wins = (sea?: Partial<Record<Side, SeaOnCall>>): number => {
      let n = 0;
      for (let seed = 1; seed <= 40; seed++) {
        const b = new LandBattle(sampleTicket('plains', 1.3, { seed: seed * 7919 + 13, date: 'June 1942', ...(sea ? { sea } : {}) }));
        b.ai.att = true; b.ai.def = true;
        for (let i = 0; i < 2e5 && !b.over; i++) b.step();
        if (b.over!.winner === 'att') n++;
      }
      return n / 40;
    };
    const bare = wins();
    expect(bare).toBeGreaterThan(0.3);
    expect(bare).toBeLessThan(0.9);
    expect(Math.abs(wins({ att: GUNS(0.13, 4) }) - bare)).toBeLessThanOrEqual(0.1);
    expect(Math.abs(wins({ def: GUNS(0.09, 3, 'GER') }) - bare)).toBeLessThanOrEqual(0.1);
  }, 240000);
});

describe('beside fighters on call', () => {
  it('each keeps its own book, and both add up', () => {
    const b = new LandBattle(ticket({ att: GUNS(0.1) }, { att: AIR(0.1) }));
    plain(b);
    const ev = fight(b);
    expect(ev.some((e) => e.what === 'land:air-call')).toBe(true);
    expect(ev.some((e) => e.what === 'land:guns-call')).toBe(true);
    expect(b.airLedger.att.withheld).toBeGreaterThan(0);
    expect(b.seaLedger.att.withheld).toBeGreaterThan(0);
    expect(adds(b.airLedger.att)).toBeLessThan(1e-9);
    expect(adds(b.seaLedger.att)).toBeLessThan(1e-9);
  });
  it('the guns\' share is of what the air leaves: a blow keeps (1 - air)(1 - guns) of itself while both have calls left', () => {
    // Up to the first call of either, every blow of the attack is held for both: the two books stand in that ratio.
    const a = 0.1, s = 0.12;
    const b = new LandBattle(ticket({ att: GUNS(s) }, { att: AIR(a) }));
    plain(b);
    for (let i = 0; i < 1e5 && !b.over && b.airLedger.att.landed === 0 && b.seaLedger.att.landed === 0 && !b.log.some((e) => e.what === 'land:air-call' || e.what === 'land:guns-call'); i++) b.step();
    expect(b.airLedger.att.withheld).toBeGreaterThan(0);
    expect(b.seaLedger.att.withheld / b.airLedger.att.withheld).toBeCloseTo(((1 - a) * s) / a, 9);
  });
});

describe('a campaign battle on a coast', () => {
  /** A grand campaign with Britain at the table, played until she is at war with Germany and it is her month. Played once, then read back from its save. */
  let text: string | null = null;
  function britain(): Game {
    if (!text) {
      const g = startOpen(createGame(3, 'UK'));
      for (let m = 0; m < 12 && !text; m++) {
        let guard = 0;
        while (!humanUp(g) && guard++ < 200) stepAI(g);
        beginHuman(g);
        if (g.nations.UK.atWar.length && g.nations.GER.atWar.includes('UK')) text = saveGame(g);
        else endHuman(g);
      }
      if (!text) throw new Error('Britain never went to war');
    }
    return loadGame(text)!;
  }
  /** Eight British corps at Hanover against Bremen on the North Sea, the Home Fleet on patrol off it: the shore guns off, or on. */
  function bremen(on: boolean): { g: Game; home: Fleet; r: Region; army: Corps[] } {
    const g = britain();
    setShoreGuns(g, on);
    const home = g.fleets.find((f) => f.name === 'Home Fleet' && f.nat === 'UK')!;
    expect(home.zone).toBe(zoneOf(g, 'nsea'));
    const r = g.regions.find((x) => x.name === 'Bremen')!, hanover = g.regions.find((x) => x.name === 'Hanover')!;
    const uk = g.corps.find((c) => c.name === 'Northern Command')!;
    const army = [uk, ...g.corps.filter((c) => c.nat === 'UK' && !c.dead && c !== uk && (c.kind === 'inf' || c.kind === 'arm')).slice(0, 7)];
    for (const c of army) relocate(g, c, hanover);
    const ger = g.corps.find((c) => c.nat === 'GER' && c.kind === 'inf' && !c.dead && !g.regions[c.reg].seas.length)!;
    relocate(g, ger, r);
    ger.dug = false; ger.org = 0.9;
    return { g, home, r, army };
  }
  const power = (b: LandBattle, s: Side): number => b.units.filter((u) => u.side === s).reduce((n, u) => n + u.power0, 0);

  it('the shore guns off: the ticket carries no ships, and the field is the one it was', () => {
    const { g, r, army } = bremen(false);
    const t = landTicket(g, army, r)!;
    expect('sea' in t.att).toBe(false);
    expect('sea' in t.def).toBe(false);
    const b = new LandBattle(t);
    expect(b.hasGuns('att')).toBe(false);
    expect('guns' in b.view()).toBe(false);
  });

  it('the shore guns on: the fleet the card counted is on call, for the share the card gave it, and fires on the field', () => {
    const off = bremen(false), bare = landTicket(off.g, off.army, off.r)!;
    const { g, home, r, army } = bremen(true);
    const card = (assess(g, army, r) as { sea?: Gunfire }).sea!;
    expect(card.att.n).toBeGreaterThan(0);
    const t = landTicket(g, army, r)!;
    // The share of the side's strength the card gave the guns: it multiplied by 1 + n.
    expect(t.att.sea).toEqual({ share: card.att.n / (1 + card.att.n), salvos: Math.max(LAND.sea.min, Math.min(LAND.sea.most, Math.round(card.att.W / LAND.sea.perW))), fleets: [{ id: home.id, name: 'Home Fleet', nat: 'UK', heavy: true }] });
    expect('sea' in t.def).toBe(false);
    expect(t.reckoning.A).toBeCloseTo(bare.reckoning.A * (1 + card.att.n), 6);
    // The blocks still share out exactly the card's power: the guns are in it, never on top of it.
    const b = new LandBattle(t);
    expect(power(b, 'att')).toBeCloseTo(t.reckoning.A, 6);
    expect(power(b, 'def')).toBeCloseTo(t.reckoning.D, 6);
    b.ai.att = true; b.ai.def = true;
    const ev = fight(b);
    expect(ev.some((e) => e.what === 'land:guns-call')).toBe(true);
    const shells = ev.filter((e) => e.what === 'shell' && (e.extra as { naval?: boolean; fleet?: number } | undefined)?.naval);
    expect(shells.length).toBeGreaterThan(0);
    expect(shells.every((e) => e.cal === 'bomb' && (e.extra as { fleet: number }).fleet === home.id)).toBe(true);
    expect(b.seaLedger.att.withheld).toBeGreaterThan(0);
    expect(adds(b.seaLedger.att)).toBeLessThan(1e-9);
    // Handed back, the campaign books the gunfire as it does for a battle its staff settle: the fleet has fired this
    // week and paid its readiness, and the report carries the guns' share.
    const ready = home.ready;
    expect('fired' in home).toBe(false);
    const rep = handBack(g, army, r, b.over!)!;
    expect((rep as { sea?: { att: number; def: number } }).sea).toEqual({ att: card.att.n, def: 0 });
    expect('fired' in home).toBe(true);
    expect(home.ready).toBeLessThan(ready);
  });
});
