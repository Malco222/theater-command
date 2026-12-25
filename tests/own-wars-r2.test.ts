// Wars of a country's own choosing (release 2; Brian, 24 December 2026, of the anything goes setting: "make sure the
// historical parts you keep bringing up about when countries actually attack as well as the size of their armies. Don't
// apply to that. I want that game mode to be like a sandbox where it's completely different and not tied to historical
// timelines and events"). src/campaign/ownwars.ts: read only at the last stop of the history dial with no script.
import { describe, expect, it } from 'vitest';
import ownData from '../data/campaign/ownwars.json';
import { allied, atWar, createGame, setWar } from '../src/campaign/game';
import { dealClaim } from '../src/campaign/sandclaims';
import { ANYTHING, dealtClaims, mapStrength, noScript } from '../src/campaign/noscript';
import { isOpeningOp, pounceRead, pounceTold, setOpenings } from '../src/campaign/opening';
import { FRIEND_OP, OWN, OWN_OP, acrossSea, armsWanted, beachesOf, behind, bigEnough, bordering, choosesOwn, colonyShare, covets, facing, friendCalls, grudgeOf, inMarch, isOwnOp, leadFor, markOf, nerveDealt, numbersOn, ownOps, passOver, shoresOf, wants, willOf } from '../src/campaign/ownwars';
import { loadGame, saveGame } from '../src/campaign/save';
import { OPEN, decide, ops, opsOf, seaBase, seaFoe, startOpen, temper } from '../src/campaign/staff';
import { beginHuman, humanUp, runTurnAI, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

/** A grand campaign's first month at the last stop of the dial, with no script unless told otherwise. */
function sandbox(me: string | null = null, seed = 1, script = false, stop = ANYTHING): Game {
  const g = startOpen(createGame(seed, me as unknown as string));
  g.flags.hist = stop;
  if (me) { for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g); beginHuman(g); }
  setOpenings(g, true);
  if (!script) g.flags.noscript = 1;
  return g;
}
const clone = (g: Game): Game => loadGame(saveGame(g))!;
/** Everybody at peace, outside every alliance: the map and the armies of the first month with no quarrel on it. */
function calm(g: Game): Game {
  for (const n of Object.values(g.nations)) { n.atWar = []; n.align = 'independent'; n.league = false; }
  for (const k of Object.keys(g.flags)) if (k.startsWith('war:')) delete g.flags[k];
  g.supplyDirty = true;
  return g;
}
/** A country's field army set to so many divisions, share and share alike. */
function army(g: Game, nat: string, divs: number): void {
  const cs = g.corps.filter((c) => c.nat === nat && !c.dead);
  for (const c of cs) { c.divs = divs / cs.length; c.str = 1; }
}
/** The first seed from `from` on whose war deals what is asked. */
const seedWhere = (want: (g: Game) => boolean, me: string | null = null): Game => {
  for (let s = 1; s < 60; s++) { const g = calm(sandbox(me, s)); if (want(g)) return g; }
  throw new Error('no such seed');
};
const awake = (g: Game, nat: string): boolean => !willOf(g, nat).content;
/** A country's commands at home taken off their standing orders: an army that can sail. */
function afield(g: Game, nat: string): Game {
  for (const c of g.corps) if (c.nat === nat) c.hold = false;
  return g;
}
const news = (g: Game): string => g.headlines.map((h) => h.text).join('\n');

describe('where it reads', () => {
  it('only at anything goes with the switch on: everywhere else the staffs keep history\'s list and history\'s nerve', () => {
    for (const g of [sandbox(null, 1, true), sandbox(null, 1, false, 4), sandbox(null, 1, false, 3)]) {
      expect(noScript(g)).toBe(false);
      expect(choosesOwn(g, 'GER')).toBe(false);
      expect(ownOps(g, 'GER')).toEqual([]);
      expect(nerveDealt(g, 'GER')).toBeNull();
      expect(opsOf(g, 'GER').slice(0, ops('GER').length)).toEqual(ops('GER'));
      expect(opsOf(g, 'GER').some((o) => isOwnOp(o) || o.id.startsWith(FRIEND_OP))).toBe(false);
      expect(markOf(g, 'GER')).toBeNull();
    }
  });

  it('never chooses for the player, and leaves nobody else to history\'s list', () => {
    const g = sandbox('GER');
    expect(choosesOwn(g, 'GER')).toBe(false);
    expect(ownOps(g, 'GER')).toEqual([]);
    expect(OWN.leave).toEqual([]);
    for (const nat of Object.keys(g.nations)) if (nat !== 'GER') expect(choosesOwn(g, nat)).toBe(true);
  });

  it('names no country but those left alone, and no month of the year', () => {
    const g = sandbox();
    const { leave, _leave, _about, ...rest } = ownData as unknown as Record<string, unknown>;
    void leave; void _leave; void _about;
    const words = JSON.stringify(rest).split(/[^A-Za-z]+/);
    for (const id of Object.keys(g.nations)) expect(words).not.toContain(id);
    expect(ownOps(g, 'GER').every((o) => o.season === undefined && o.from === undefined && o.to === undefined)).toBe(true);
  });
});

describe('history\'s great attacks', () => {
  it('keep their places in the list and can never be taken up', () => {
    const g = sandbox();
    for (const nat of ['GER', 'SOV', 'ITA', 'ROM', 'FIN']) {
      const past = opsOf(g, nat).slice(0, ops(nat).length);
      expect(past.map((o) => o.id)).toEqual(ops(nat).map((o) => o.id));
      for (const o of past) { expect(o.declare).toBeUndefined(); expect(o.landings).toBeUndefined(); expect(o.chance).toBe(0); expect(o.if).toEqual(['alive:']); }
    }
  });

  it('one being prepared when the switch goes on is stood down', () => {
    const g = sandbox(null, 1, true);
    g.flags['st:op:GER'] = 1; g.flags['st:opAt:GER'] = g.turn;
    g.flags.noscript = 1;
    decide(g, 'GER');
    expect(g.flags['st:op:GER']).toBeUndefined();
  });

  it('the list is as long in the last month as in the first, so a choice under way keeps its place', () => {
    const g = sandbox();
    const at = (): string[] => opsOf(g, 'ROM').map((o) => o.id);
    const first = at();
    g.turn = 40; setWar(g, 'ROM', 'BUL'); g.nations.HUN.alive = false;
    expect(at()).toEqual(first);
  });
});

describe('what a country is dealt', () => {
  it('is the same all through one war and in a loaded one, inside the ranges, and differs from war to war', () => {
    const g = sandbox(null, 7), W = OWN.will;
    let content = 0, all = 0;
    for (const nat of Object.keys(g.nations)) {
      const w = willOf(g, nat);
      expect(willOf(clone(g), nat)).toEqual(w);
      expect(w.wakes).toBeGreaterThanOrEqual(W.wakes[0]); expect(w.wakes).toBeLessThanOrEqual(W.wakes[1]);
      expect(w.keen).toBeGreaterThanOrEqual(W.keen[0]); expect(w.keen).toBeLessThanOrEqual(W.keen[1]);
      expect(w.bar).toBeGreaterThanOrEqual(W.bar[0]); expect(w.bar).toBeLessThanOrEqual(W.bar[1]);
      expect([1, 2, 3]).toContain(w.prep);
      all++; if (w.content) content++;
    }
    expect(content / all).toBeGreaterThan(0.1); expect(content / all).toBeLessThan(0.55);
    const wakes = [1, 2, 3, 4, 5, 6].map((s) => willOf(sandbox(null, s), 'GER').wakes);
    expect(new Set(wakes).size).toBeGreaterThan(3);
  });

  it('the nerve is dealt too: a small country opens an offensive as a great one does', () => {
    const g = sandbox();
    expect(temper(sandbox(null, 1, true), 'NOR').attackAt).toBeGreaterThan(50);
    for (const nat of ['NOR', 'GRE', 'GER', 'SOV']) expect(temper(g, nat).attackAt).toBeLessThan(4);
  });
});

describe('the neighbour a staff marks', () => {
  it('stands on its own frontier or across the sea from it, is weaker by its own bar, and nobody is marked before the staff wakes', () => {
    let marks = 0;
    for (let s = 1; s <= 4; s++) {
      const g = calm(sandbox(null, s));
      for (const nat of Object.keys(g.nations)) {
        const w = willOf(g, nat);
        g.turn = 1;
        if (w.wakes > 1) expect(markOf(g, nat)).toBeNull();
        g.turn = 40;
        const x = markOf(g, nat);
        if (!x) continue;
        marks++;
        expect(w.content).toBe(false);
        const sea = acrossSea(g, nat, x);
        expect(facing(g, nat, x) || sea).toBe(true);
        expect(numbersOn(g, nat, x, colonyShare(g, x))).toBeGreaterThanOrEqual(w.bar);
        expect(grudgeOf(g, nat, x)).toBeGreaterThanOrEqual(OWN.mark.cold);
      }
    }
    expect(marks).toBeGreaterThan(12);
  });

  it('is not the same in every war', () => {
    const seen = new Set<string>();
    for (let s = 1; s <= 14; s++) { const g = calm(sandbox(null, s)); g.turn = 40; seen.add(markOf(g, 'GER') ?? '-'); }
    expect(seen.size).toBeGreaterThan(3);
  });

  it('is never a friend, never one it is at war with, and nobody at all while the last such war is fresh', () => {
    const g = seedWhere((h) => { h.turn = 40; return markOf(h, 'GER') !== null; });
    const x = markOf(g, 'GER')!;
    const f = clone(g); f.nations.GER.align = 'axis'; f.nations[x].align = 'axis';
    expect(allied(f, 'GER', x)).toBe(true); expect(markOf(f, 'GER')).not.toBe(x);
    const w = clone(g); setWar(w, 'GER', x);
    expect(markOf(w, 'GER')).not.toBe(x);
    const r = clone(g); r.flags['own:last:GER'] = 40 - OWN.mark.rest + 1;
    expect(markOf(r, 'GER')).toBeNull();
    r.flags['own:last:GER'] = 40 - OWN.mark.rest;
    expect(markOf(r, 'GER')).toBe(x);
  });

  it('is let go when its army grows past the bar, a little later once the staff\'s own is coming up', () => {
    const g = seedWhere((h) => { h.turn = 40; return markOf(h, 'GER') === 'POL'; });
    const bar = willOf(g, 'GER').bar;
    army(g, 'GER', 60); army(g, 'POL', 60 / (bar * 0.9));
    const k = numbersOn(g, 'GER', 'POL');
    expect(k).toBeLessThan(bar); expect(k).toBeGreaterThan(bar * OWN.mark.held);
    expect(covets(g, 'GER', 'POL', false)).toBe(false);
    expect(covets(g, 'GER', 'POL', true)).toBe(true);
    army(g, 'POL', 60 / (bar * OWN.mark.held * 0.9));
    expect(covets(g, 'GER', 'POL', true)).toBe(false);
  });

  it('is likelier the one whose ground it claims', () => {
    const g = sandbox();
    for (let nth = 0; !dealClaim(g, 'GER', nth, 1); nth++);;
    const c = dealtClaims(g).find((a) => a.nat === 'GER')!;
    expect(grudgeOf(g, 'GER', c.on)).toBeGreaterThanOrEqual(OWN.mark.claim);
    const least = Math.min(...Object.keys(g.nations).filter((x) => x !== 'GER' && x !== c.on).map((x) => grudgeOf(g, 'GER', x)));
    expect(least).toBeLessThan(0.2);
  });

  it('is passed over for a while when the ground shows it too strong', () => {
    const g = seedWhere((h) => { h.turn = 40; return markOf(h, 'GER') !== null; });
    const x = markOf(g, 'GER')!;
    passOver(g, 'GER', x);
    expect(markOf(g, 'GER')).not.toBe(x);
    g.turn += OWN.mark.pass;
    expect(markOf(g, 'GER')).toBe(x);
  });

  it('lies across ground of its own or of a colony close by, never across a far colony\'s frontier alone', () => {
    const g = calm(sandbox());
    const far = g.regions.find((r) => r.overseas && r.ctrl === r.owner && r.nb.some((j) => { const z = g.regions[j].ctrl; return z !== r.ctrl && facing(g, r.ctrl, z) && !inMarch(g, r.ctrl, z); }))!;
    const z = far.nb.map((j) => g.regions[j].ctrl).find((y) => y !== far.ctrl && !inMarch(g, far.ctrl, y))!;
    army(g, far.ctrl, 400);
    g.nations[far.ctrl].sealift = 0;
    expect(covets(g, far.ctrl, z, true)).toBe(false);
    expect(pounceRead(g, far.ctrl, z)).toBeNull();
  });

  it('is no giant beside it, however busy the giant is', () => {
    const g = calm(sandbox());
    const dwarf = Object.keys(g.nations).find((k) => g.nations[k].alive && bordering(g, k, 'GER') && mapStrength(g, k) < OWN.mark.alone * mapStrength(g, 'GER'))!;
    army(g, dwarf, 900);
    for (let t = 2; t < 80; t += 6) { g.turn = t; expect(markOf(g, dwarf)).not.toBe('GER'); }
    expect(pounceRead(g, dwarf, 'GER')).toBeNull();
    expect(bigEnough(g, 'GER', dwarf)).toBe(true);
  });

  it('has no more than two enemies already: nobody begins his own war with a country that is fighting three', () => {
    const g = seedWhere((h) => { h.turn = 40; return markOf(h, 'GER') !== null; });
    const x = markOf(g, 'GER')!, most = OWN.mark.crowd;
    const far = Object.keys(g.nations).filter((k) => k !== 'GER' && k !== x && g.nations[k].alive && !facing(g, 'GER', k) && !facing(g, x, k)).slice(0, most + 1);
    expect(far.length).toBe(most + 1);
    for (const k of far.slice(0, most)) setWar(g, x, k);
    expect(markOf(g, 'GER')).toBe(x);
    expect(covets(g, 'GER', x, true)).toBe(true);
    setWar(g, x, far[most]);
    expect(markOf(g, 'GER')).not.toBe(x);
    expect(covets(g, 'GER', x, true)).toBe(false);
  });

  it('is weighed with the friends who would stand beside it', () => {
    const g = calm(sandbox());
    const alone = numbersOn(g, 'GER', 'BEL');
    g.nations.BEL.align = 'allies'; g.nations.FRA.align = 'allies';
    expect(numbersOn(g, 'GER', 'BEL')).toBeLessThan(alone * 0.6);
  });

  it('is not marched on with a warring neighbour\'s army standing at the staff\'s back', () => {
    const g = calm(sandbox());
    army(g, 'GER', 60); army(g, 'POL', 60);
    expect(behind(g, 'GER', 'DEN')).toBeNull(); // at peace with everyone: watched, not feared
    setWar(g, 'POL', 'LIT');
    expect(behind(g, 'GER', 'DEN')).toBe('POL');
    expect(behind(g, 'GER', 'POL')).toBeNull(); // the one it goes for is in front of it
  });
});

describe('the war itself', () => {
  /** Poland in the player's hands, and a Germany that has its eye on it. */
  const poland = (): Game => {
    const g = seedWhere((h) => { h.turn = 40; army(h, 'GER', 90); return awake(h, 'GER') && markOf(h, 'GER') === 'POL' && pounceRead(h, 'GER', 'POL', false, true) !== null; }, 'POL');
    return g;
  };

  it('the army comes up, the player is warned, and war is declared with its reason when it is up', () => {
    const g = poland(), prep = willOf(g, 'GER').prep;
    let up = -1, war = -1;
    for (let m = 0; m < 60 && war < 0; m++) {
      decide(g, 'GER');
      const op = opsOf(g, 'GER')[(g.flags['st:op:GER'] ?? 0) - 1];
      if (up < 0 && isOwnOp(op)) {
        up = g.turn;
        expect(op.id).toBe(`${OWN_OP}POL`);
        expect(isOpeningOp(op)).toBe(true);
        expect(news(g)).toContain('Germany is bringing its army up to your frontier: its staff wants');
      }
      if (g.flags['st:go:GER'] === g.turn) war = g.turn;
      g.turn++;
    }
    expect(up).toBeGreaterThan(0);
    expect(war - up).toBeGreaterThanOrEqual(prep);
    expect(pounceTold(g, 'GER', 'POL', 'go', 1, [], true)).toMatch(/^Its staff wants .+ and reckons its army the stronger\.$/);
    expect(g.flags['own:last:GER']).toBe(g.turn);
  });

  it('is called off, and the player told, when he mans the frontier', () => {
    const g = poland();
    for (let m = 0; m < 60 && !g.flags['st:op:GER']; m++) { decide(g, 'GER'); if (!g.flags['st:op:GER']) g.turn++; }
    expect(g.flags['st:op:GER']).toBeTruthy();
    army(g, 'POL', 200); g.turn++;
    decide(g, 'GER');
    expect(g.flags['st:op:GER']).toBeUndefined();
    expect(news(g)).toContain('stood its army down from your frontier');
  });

  it('says what it is for: oil before factories, and the ground on the frontier where there is neither', () => {
    const g = calm(sandbox());
    const oil = g.regions.find((r) => r.oil && !r.overseas && r.ctrl === 'ROM');
    if (oil) expect(wants(g, 'HUN', 'ROM')).toBe(`the oil of ${oil.name}`);
    for (const r of g.regions) r.oil = false;
    expect(wants(g, 'GER', 'FRA')).toMatch(/^the factories of /);
    for (const r of g.regions) r.fac = 0;
    expect(g.regions.some((r) => r.name === wants(g, 'GER', 'FRA') && r.nb.some((j) => g.regions[j].ctrl === 'GER'))).toBe(true);
  });
});

describe('a war across the sea', () => {
  /** Britain with its eye on a country it cannot walk to, its army the stronger, in the first war that deals it so. */
  const over = (me: string | null = null): { g: Game; x: string } => {
    const g = seedWhere((h) => { if (!awake(h, 'UK')) return false; h.turn = 40; army(afield(h, 'UK'), 'UK', 120); const x = markOf(h, 'UK'); return x !== null && acrossSea(h, 'UK', x) && (me === null || x === me); }, me);
    return { g, x: markOf(g, 'UK')! };
  };

  it('is for a country with the shipping and an army to send, against whoever holds the harbours in reach', () => {
    const g = calm(sandbox());
    const near = shoresOf(g, 'UK');
    expect(near.has('FRA') && near.has('BEL')).toBe(true);
    for (const x of near.keys()) expect(bordering(g, 'UK', x)).toBe(false);
    expect(near.has('SUI')).toBe(false);
    expect(shoresOf(g, 'SUI').size).toBe(0);
    g.nations.UK.sealift = OWN.sea.lift - 1;
    expect(shoresOf(g, 'UK').size).toBe(0);
    g.nations.UK.sealift = 4;
    army(g, 'UK', OWN.sea.least - 1);
    expect(shoresOf(g, 'UK').size).toBe(0);
  });

  it('asks no frontier: the ships gather a month, then war is declared', () => {
    const { g, x } = over();
    const op = ownOps(g, 'UK').find((o) => o.id === `${OWN_OP}${x}`)!;
    expect(op.sea).toBe(true);
    expect(op.ratio).toBeUndefined();
    expect(op.prep).toBe(OWN.sea.prep);
    let gone = -1;
    for (let k = 0; k < 60 && gone < 0; k++) { decide(g, 'UK'); if (g.flags[`st:done:UK:${OWN_OP}${x}`] === g.turn) gone = k; else g.turn++; }
    expect(gone).toBeGreaterThan(0);
  });

  it('the player is told that the ships gather, and that they went home when he raised his army', () => {
    const { g } = over('FRA');
    pounceTold(g, 'UK', 'FRA', 'up', 1, ['FRA'], true);
    expect(news(g)).toContain('is gathering ships and troops in its harbours');
    expect(news(g)).toContain('Raise more troops and guard your harbours');
    army(g, 'FRA', 900);
    expect(covets(g, 'UK', 'FRA', true)).toBe(false);
  });
});

describe('the player\'s own country', () => {
  const P = OWN.player;

  it('the army comes up against him for the lead at least, the warning says so, and war is declared no sooner', () => {
    const g = seedWhere((h) => { h.turn = 40; army(h, 'GER', 90); return awake(h, 'GER') && markOf(h, 'GER') === 'POL' && pounceRead(h, 'GER', 'POL', false, true) !== null; }, 'POL');
    expect(P.lead).toBeGreaterThan(1);
    let up = -1, war = -1;
    for (let m = 0; m < 80 && war < 0; m++) {
      decide(g, 'GER');
      const op = opsOf(g, 'GER')[(g.flags['st:op:GER'] ?? 0) - 1];
      if (up < 0 && isOwnOp(op)) {
        up = g.turn;
        expect(op.id).toBe(`${OWN_OP}POL`);
        expect(op.prep).toBe(Math.max(willOf(g, 'GER').prep, P.lead));
        expect(news(g)).toContain(`It may declare war as soon as in ${op.prep} months`);
      }
      if (g.flags['st:go:GER'] === g.turn) war = g.turn;
      g.turn++;
    }
    expect(up).toBeGreaterThan(0);
    expect(war - up).toBeGreaterThanOrEqual(P.lead);
  });

  it('ships gather against him as long, and for everybody else their own months', () => {
    const g = seedWhere((h) => { if (!awake(h, 'UK')) return false; h.turn = 40; army(afield(h, 'UK'), 'UK', 120); return markOf(h, 'UK') === 'FRA' && acrossSea(h, 'UK', 'FRA'); }, 'FRA');
    const op = ownOps(g, 'UK').find((o) => o.id === `${OWN_OP}FRA`)!;
    expect(op.sea).toBe(true);
    expect(op.prep).toBe(Math.max(OWN.sea.prep, P.lead));
    expect(leadFor(g, 'FRA', 1)).toBe(P.lead);
    expect(leadFor(g, 'FRA', P.lead + 2)).toBe(P.lead + 2);
    expect(leadFor(g, 'BEL', 1)).toBe(1);
    const nobody = calm(sandbox());
    for (const x of Object.keys(nobody.nations)) expect(leadFor(nobody, x, 1)).toBe(1);
    const W = willOf(nobody, 'GER');
    for (const o of ownOps(nobody, 'GER')) if (isOwnOp(o)) expect([W.prep, OWN.sea.prep, OWN.sea.stage]).toContain(o.prep);
  });
});

describe('a war that begins with ships', () => {
  it('is only for harbours a landing force could hold, as the staff knows the army behind them', () => {
    const g = calm(sandbox()), shores = shoresOf(g, 'UK').get('NED')!;
    expect(shores.length).toBeGreaterThan(0);
    army(g, 'UK', 120); army(g, 'NED', 1);
    // (An army whose corps at home all hold their places has nobody to send.)
    for (const c of g.corps) if (c.nat === 'UK' && !g.regions[c.reg].overseas) c.hold = true;
    expect(beachesOf(g, 'UK', 'NED', shores)).toEqual([]);
    afield(g, 'UK');
    expect(beachesOf(g, 'UK', 'NED', shores)).toEqual(shores);
    army(g, 'NED', 300);
    expect(beachesOf(g, 'UK', 'NED', shores).length).toBeLessThan(shores.length);
    army(g, 'UK', 1);
    expect(beachesOf(g, 'UK', 'NED', shores)).toEqual([]);
    expect(acrossSea(g, 'UK', 'NED')).toBe(false);
    expect(covets(g, 'UK', 'NED', true)).toBe(false);
  });

  it('looks for its beach at once, and a march over the home frontier does not touch the ships\' orders', () => {
    const g = calm(sandbox()), ids = Object.keys(g.nations);
    army(g, 'UK', 120); army(g, 'NED', 1);
    pounceTold(g, 'UK', 'NED', 'go', 1, [], true);
    expect(ids[g.flags['st:claim:UK'] - 1]).toBe('NED');
    expect(seaFoe(g, 'UK')).toBeNull(); // no war yet
    setWar(g, 'UK', 'NED');
    expect(seaFoe(g, 'UK')?.foe).toBe('NED');
    // (Nor does a war that was dealt on the first day wait a quiet year for its beach; with history's script it does.)
    const h = calm(sandbox()); setWar(h, 'UK', 'NED');
    expect(seaFoe(h, 'UK')?.foe).toBe('NED');
    const old = calm(sandbox(null, 1, true)); setWar(old, 'UK', 'NED');
    expect(seaFoe(old, 'UK')?.foe).not.toBe('NED');
    pounceTold(g, 'GER', 'POL', 'go', 1, [], true);
    expect(g.flags['st:claim:GER']).toBeUndefined();
  });

  it('a colony by the home coast counts as home ground: Japan marches from Korea, Britain not from India', () => {
    const g = calm(sandbox());
    if (!g.nations.MAN) return; // the old chart has no Korea
    expect(bordering(g, 'JAP', 'MAN')).toBe(false);
    expect(inMarch(g, 'JAP', 'MAN')).toBe(true);
    expect(facing(g, 'UK', 'SIA') || facing(g, 'UK', 'CHN')).toBe(true);
    expect(inMarch(g, 'UK', 'CHN')).toBe(false);
  });
});

describe('the force for a landing', () => {
  it('stands at one harbour two months into a war across the sea, with no quiet year; by history\'s script nobody gathers yet', () => {
    const atQuay = (script: boolean): number => {
      const g = calm(sandbox(null, 1, script));
      setWar(g, 'GER', 'UK');
      runTurnAI(g); runTurnAI(g);
      const quay = atWar(g, 'GER', 'UK') ? seaBase(g, 'GER') : null;
      return quay ? quay.units.filter((u) => u.nat === 'GER' && !u.dead && !u.hold && u.kind !== 'fort' && u.kind !== 'eng').length : 0;
    };
    expect(atQuay(false)).toBeGreaterThanOrEqual(OPEN.descent.force);
    expect(atQuay(true)).toBe(0);
  });
});

describe('a war over a colony', () => {
  it('is for the colony: its prize and its words are the places along that line, and only a share of the army is in the way', () => {
    const g = seedWhere((h) => colonyShare(h, 'FRA') < 0.7);
    const share = colonyShare(g, 'FRA');
    const line = g.regions.filter((r) => r.ctrl === 'FRA' && r.nb.some((j) => g.regions[j].ctrl === 'ESP' && !g.regions[j].overseas));
    expect(line.length).toBeGreaterThan(0);
    army(g, 'FRA', 100); army(g, 'ESP', 100 * willOf(g, 'ESP').bar);
    g.nations.ESP.sealift = 0;
    const homeland = wants(g, 'ESP', 'FRA'), whole = covets(g, 'ESP', 'FRA', true);
    for (const r of line) r.overseas = true;
    const near = new Set(line.flatMap((r) => [r.name, ...r.nb.map((j) => g.regions[j].name)]));
    const said = wants(g, 'ESP', 'FRA').replace(/^the (oil|factories) of /, '');
    expect(near.has(said)).toBe(true);
    expect(homeland).toContain('the ');
    // A share of the army it would meet at home: what is enough here is not enough there.
    army(g, 'ESP', 100 * willOf(g, 'ESP').bar * share * 0.95);
    const colony = covets(g, 'ESP', 'FRA', true);
    for (const r of line) r.overseas = false;
    expect(covets(g, 'ESP', 'FRA', true)).toBe(false);
    if (choosesOwn(g, 'ESP') && whole) expect(colony).toBe(true);
  });
});

describe('the share of an empire\'s army that stands in the way of a war for its colonies', () => {
  it('is dealt once a war for each empire, inside its range, the same for every staff and in a loaded war, and differs from war to war', () => {
    const seen = new Set<number>();
    for (let s = 1; s <= 8; s++) {
      const g = sandbox(null, s), k = colonyShare(g, 'UK');
      expect(k).toBeGreaterThanOrEqual(OWN.sea.colony[0]); expect(k).toBeLessThanOrEqual(OWN.sea.colony[1]);
      g.turn = 30;
      expect(colonyShare(clone(g), 'UK')).toBe(k);
      seen.add(Math.round(k * 20));
    }
    expect(seen.size).toBeGreaterThan(3);
    const g = sandbox();
    expect(colonyShare(g, 'UK')).not.toBe(colonyShare(g, 'FRA'));
  });
});

describe('how much army a staff wants', () => {
  it('a hungry one raises more before it wakes, a content one when a neighbour that is no friend outgrows it', () => {
    const hungry = seedWhere((h) => awake(h, 'GER') && willOf(h, 'GER').wakes > OWN.arms.ahead + 1);
    const W = willOf(hungry, 'GER');
    army(hungry, 'GER', 900);
    hungry.turn = W.wakes - OWN.arms.ahead - 1;
    expect(armsWanted(hungry, 'GER')).toBe(1);
    hungry.turn++;
    expect(armsWanted(hungry, 'GER')).toBe(OWN.arms.more);
    const calmer = seedWhere((h) => !awake(h, 'GER'));
    army(calmer, 'GER', 900);
    expect(armsWanted(calmer, 'GER')).toBe(1);
    army(calmer, 'GER', 5);
    expect(armsWanted(calmer, 'GER')).toBe(OWN.arms.more);
    expect(armsWanted(sandbox(null, 1, true), 'GER')).toBe(1);
  });
});

describe('a staff with nothing to do', () => {
  it('settles for less the longer its army stands idle', () => {
    let more = 0, less = 0;
    for (let s = 1; s <= 12; s++) {
      const g = calm(sandbox(null, s));
      for (const nat of Object.keys(g.nations)) {
        const W = willOf(g, nat);
        if (W.content) continue;
        g.turn = W.wakes; const early = markOf(g, nat);
        g.turn = W.wakes + OWN.mark.idle; const late = markOf(g, nat);
        if (!early && late) more++;
        if (early && !late) less++;
      }
    }
    expect(more).toBeGreaterThan(3);
    expect(less).toBe(0);
  });
});

describe('a friend\'s war', () => {
  const trio = (): Game => {
    const g = calm(sandbox());
    g.nations.FRA.align = 'allies'; g.nations.BEL.align = 'allies'; g.nations.UK.align = 'allies';
    setWar(g, 'GER', 'BEL'); g.flags['war:GER:BEL'] = g.turn;
    return g;
  };

  it('is joined by a fellow member who can come at the enemy, by land or over the sea, and by nobody else', () => {
    const g = trio();
    expect(friendCalls(g, 'FRA', 'GER')).toBe('BEL');
    expect(friendCalls(g, 'UK', 'GER')).toBe('BEL');
    expect(friendCalls(g, 'NED', 'GER')).toBeNull(); // in no alliance
    g.nations.UK.sealift = 0;
    if (!facing(g, 'UK', 'GER')) expect(friendCalls(g, 'UK', 'GER')).toBeNull();
    expect(friendCalls(g, 'FRA', 'SOV')).toBeNull(); // no friend is fighting it
  });

  it('never beside one no better able than itself to stand up to a giant', () => {
    const g = calm(sandbox());
    const small = Object.keys(g.nations).filter((k) => g.nations[k].alive && k !== 'SOV' && bordering(g, k, 'SOV') && mapStrength(g, k) < 0.2 * mapStrength(g, 'SOV'));
    const [a, b] = small;
    g.nations[a].align = 'allies'; g.nations[b].align = 'allies'; setWar(g, 'SOV', b);
    expect(friendCalls(g, a, 'SOV')).toBeNull();
    g.nations.GER.align = 'allies'; setWar(g, 'SOV', 'GER');
    expect(friendCalls(g, a, 'SOV')).not.toBeNull();
  });

  it('over the sea only against the friend\'s chief enemy', () => {
    const g = trio();
    setWar(g, 'NOR', 'BEL');
    expect(friendCalls(g, 'UK', 'NOR')).toBeNull();
    expect(friendCalls(g, 'UK', 'GER')).toBe('BEL');
  });

  it('comes sooner or later to a faithful friend, at once and with its reason, and to none at stop 4', () => {
    const g = trio();
    for (let m = 0; m < 80 && g.flags['st:go:FRA'] !== g.turn; m++) { g.turn++; decide(g, 'FRA'); }
    const op = opsOf(g, 'FRA')[(g.flags['st:goOp:FRA'] ?? 0) - 1];
    expect(op.id).toBe(`${FRIEND_OP}GER`);
    expect(op.news).toBe('It stands by Belgium, which was attacked.');
    expect(atWar(g, 'FRA', 'GER')).toBe(false); // declared as its army's month is played (ai.ts), not while it decides
    const h = trio(); h.flags.hist = 4;
    expect(friendCalls(h, 'FRA', 'GER')).toBeNull();
  });
});
