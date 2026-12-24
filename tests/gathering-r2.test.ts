// An army gathering against the player, kept in view (release 2, src/campaign/gathering.ts and the row of the chief's
// list in the bridge). The Pacific thread's Bolivia of 24 December 2026: Brazil's card came once, three months ahead,
// and nothing stood on the list in the two months between; "man the frontier and it will think again", and Brazil had
// 27 divisions to Bolivia's 11.
//
// What is pinned here: the view stands from the month the army starts until war or the stand-down and changes nothing;
// the divisions it counts do hold that staff off, however low its fog reads them; the row's titles, tones and words in
// each case; and the card that now points to the list.
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { aside } from '../src/campaign/ai';
import { corpsBase, createGame, setWar } from '../src/campaign/game';
import { gatheringOnPlayer } from '../src/campaign/gathering';
import { ANYTHING } from '../src/campaign/noscript';
import { isOpeningOp, pounceRead, pounceTold, setOpenings } from '../src/campaign/opening';
import { OWN, OWN_OP, acrossSea, beachMost, beachesOf, isOwnOp, markOf, shoresOf, willOf } from '../src/campaign/ownwars';
import { loadGame, saveGame } from '../src/campaign/save';
import { decide, opsOf, prospect, startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import { turnToDate } from '../src/core/ticket';
import { KIND, TERRAIN_DEF, type Game } from '../src/campaign/types';

interface Row { k: string; t: string; tip: string; tone?: number }
declare const TC: { load(text: string): void; view(): { todo: Row[] } };

/** A grand campaign's first month at Anything goes with no script, the player seated. */
function sandbox(me: string, seed: number): Game {
  const g = startOpen(createGame(seed, me));
  g.flags.hist = ANYTHING;
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  setOpenings(g, true);
  g.flags.noscript = 1;
  return g;
}
/** Everybody at peace, outside every alliance. */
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
const seedWhere = (want: (g: Game) => boolean, me: string): Game => {
  for (let s = 1; s < 60; s++) { const g = calm(sandbox(me, s)); if (want(g)) return g; }
  throw new Error('no such seed');
};
const clone = (g: Game): Game => loadGame(saveGame(g))!;
const news = (g: Game): string => g.headlines.map((h) => h.text).join('\n');
const list = (g: Game): Row[] => { TC.load(saveGame(g)); return TC.view().todo; };
const row = (g: Game): Row | undefined => list(g).find((r) => /MAY ATTACK|ATTACK MAY COME|HELD OFF FOR NOW/.test(r.t));
const skipOf = (g: Game, nat: string) => (r: Game['regions'][number]): boolean => aside(g, r, nat);
const opOf = (g: Game, nat: string) => opsOf(g, nat)[(g.flags[`st:op:${nat}`] ?? 0) - 1];
const fieldOf = (g: Game, nat: string) => g.corps.filter((c) => c.nat === nat && !c.dead && c.kind !== 'fort' && c.divs > 0);
const kept = new Map<string, string>();
/** A staged war kept as a save, so that every test begins from its own copy of it. */
const once = (key: string, make: () => Game): Game => { if (!kept.has(key)) kept.set(key, saveGame(make())); return loadGame(kept.get(key)!)!; };

/**
 * Poland in the player's hands and a Germany that has its eye on it (the war of tests/own-wars-r2.test.ts, in which the
 * seed's first month has already shut Poland's last corps in Warsaw); `up` once its staff has begun to bring the army up.
 */
const poland = (up = true): Game => once(`poland:${up}`, () => {
  const g = seedWhere((h) => { h.turn = 40; army(h, 'GER', 90); return !willOf(h, 'GER').content && markOf(h, 'GER') === 'POL' && pounceRead(h, 'GER', 'POL', false, true) !== null; }, 'POL');
  if (up) {
    for (let m = 0; m < 60 && !g.flags['st:op:GER']; m++) { decide(g, 'GER'); if (!g.flags['st:op:GER']) g.turn++; }
    if (!g.flags['st:op:GER']) throw new Error('the army never came up');
  }
  return g;
});

/**
 * Belgium in the player's hands on the map of the first day, at peace with everybody, beside a Germany whose army has
 * begun to come up against it: the flags and the card as staff.ts decide and opening.ts pounceTold leave them. (Poland
 * will not do for the sums: this file's first month is history's, and it leaves Germans in Warsaw in every seed.)
 */
const ME = 'BEL';
const fresh = (): Game => once('fresh', () => {
  const g = calm(sandbox(ME, 1));
  if (g.regions.some((r) => r.owner === ME && r.ctrl !== ME) || g.corps.some((c) => !c.dead && c.nat !== ME && g.regions[c.reg]?.ctrl === ME)) throw new Error('not the first day\'s map');
  const k = opsOf(g, 'GER').findIndex((o) => o.id === `${OWN_OP}${ME}`), op = opsOf(g, 'GER')[k];
  g.flags['st:op:GER'] = k + 1; g.flags['st:opAt:GER'] = g.turn;
  pounceTold(g, 'GER', ME, 'up', op.prep, [], true);
  return g;
});
/** A copy of the war with so many divisions more for the player in one province, as the weakest of his field corps. */
function with_(g: Game, at: number, divs: number): Game {
  const h = clone(g), f = fieldOf(h, ME);
  const weak = f.reduce((b, c) => ((corpsBase(h, c) * KIND[c.kind].def) / c.divs < (corpsBase(h, b) * KIND[b.kind].def) / b.divs ? c : b), f[0]);
  h.corps.push({ ...weak, id: h.nextCorps++, name: 'Reserve', divs, reg: at, path: undefined } as typeof weak);
  return clone(h);
}

describe('the view of an army gathering against the player', () => {
  it('stands from the month the staff begins to bring its army up, with who, since when and from when, and changes nothing', () => {
    expect(gatheringOnPlayer(poland(false))).toEqual([]);
    const g = poland(), op = opOf(g, 'GER');
    expect(op.id).toBe(`${OWN_OP}POL`);
    expect(isOpeningOp(op) && isOwnOp(op)).toBe(true);
    const was = saveGame(g);
    const [G, ...rest] = gatheringOnPlayer(g);
    expect(saveGame(g)).toBe(was);
    expect(rest).toEqual([]);
    expect(G).toMatchObject({ nat: 'GER', on: 'POL', own: true, sea: false, since: g.turn, from: g.turn + op.prep! });
    expect(op.prep).toBeGreaterThanOrEqual(OWN.player.lead);
    expect(G.theirs.divs).toBeGreaterThan(0);
  });

  it('is gone once war is declared and once the army is stood down, and there is none without a player', () => {
    const g = poland();
    for (let m = 0; m < 12 && g.flags['st:op:GER']; m++) { g.turn++; decide(g, 'GER'); }
    expect(g.flags['st:go:GER']).toBe(g.turn);
    expect(gatheringOnPlayer(g)).toEqual([]);
    const fought = fresh();
    setWar(fought, 'GER', ME);
    expect(gatheringOnPlayer(fought)).toEqual([]);

    const h = poland();
    army(h, 'POL', 200); h.turn++;
    decide(h, 'GER');
    expect(news(h)).toContain('stood its army down from your frontier');
    expect(gatheringOnPlayer(h)).toEqual([]);

    const nobody = fresh();
    nobody.human = null as unknown as string;
    expect(gatheringOnPlayer(nobody)).toEqual([]);
  });

  it('names his provinces on that frontier, the best ground first, and what he has there and elsewhere', () => {
    const g = fresh(), G = gatheringOnPlayer(g)[0];
    expect(G).toMatchObject({ nat: 'GER', on: ME, own: true, sea: false });
    expect(G.at.length).toBeGreaterThan(0);
    for (const id of G.at) { expect(g.regions[id].ctrl).toBe(ME); expect(g.regions[id].nb.some((j) => g.regions[j].ctrl === 'GER')).toBe(true); }
    for (let i = 1; i < G.at.length; i++) expect(TERRAIN_DEF[g.regions[G.at[i - 1]].terrain]).toBeGreaterThanOrEqual(TERRAIN_DEF[g.regions[G.at[i]].terrain]);
    const field = fieldOf(g, ME);
    expect(G.mine).toBe(Math.round(field.reduce((s, c) => s + c.divs, 0)));
    expect(G.free).toBe(Math.floor(field.filter((c) => !G.at.includes(c.reg)).reduce((s, c) => s + c.divs, 0)));
    // (Germany has the odds as the armies stand: there is something to bring.)
    expect(G.more).toBeGreaterThan(0);
  });

  it('counts divisions that do hold that staff off: with them it does not find its odds, however low its fog reads them', () => {
    const g = fresh(), op = opOf(g, 'GER'), G = gatheringOnPlayer(g)[0];
    const plain = (h: Game): number => prospect(h, 'GER', op, skipOf(h, 'GER'), true)!.ratio;
    expect(plain(g)).toBeGreaterThanOrEqual(op.ratio!);
    // (Brought to the poorest ground of that frontier, as the weakest of his corps: any he brings does as well or better.)
    const poorest = G.at[G.at.length - 1];
    const held = with_(g, poorest, G.more!);
    expect(plain(held)).toBeLessThan(op.ratio! * OWN.player.spare);
    // (Its own reading, month after month: a new draw of the fog each month, and never the odds it asks.)
    for (let m = 0; m < 24; m++) {
      held.turn = g.turn + m;
      expect(prospect(held, 'GER', op, skipOf(held, 'GER'))!.ratio).toBeLessThan(op.ratio!);
    }
    // (The view of that map says so: nothing more to bring.)
    held.turn = g.turn;
    expect(gatheringOnPlayer(held)[0].more).toBe(0);
    // (Half of them is not enough as the armies stand: the count is no round number put on for safety.)
    if (G.more! >= 4) expect(gatheringOnPlayer(with_(g, poorest, Math.floor(G.more! / 2)))[0].more).toBeGreaterThan(0);
  });
});

describe('the row on the chief\'s list', () => {
  it('names the month while war is months off, turns red the month before, and stays until war or the stand-down', () => {
    expect(row(poland(false))).toBeUndefined();
    const g = fresh(), G = gatheringOnPlayer(g)[0];
    expect(G.from - g.turn).toBeGreaterThanOrEqual(OWN.player.lead);
    const month = turnToDate(G.from).label.split(' ')[0];
    const r = row(g)!;
    expect(r.t).toBe(`GERMANY MAY ATTACK FROM ${month.toUpperCase()}`);
    expect(r.tone).toBe(1);
    expect(r.tip).toContain('Germany is bringing its army up to your frontier: its staff wants ');
    expect(r.tip).toContain(`It may declare war from ${turnToDate(G.from).label} on.`);
    // (The same title the month after, so that a run of quiet months is not stopped for it a second time.)
    const next = clone(g); next.turn = G.from - 2;
    expect(next.turn).toBeGreaterThan(g.turn);
    expect(row(next)!.t).toBe(r.t);
    const eve = clone(g); eve.turn = G.from - 1;
    expect(row(eve)).toMatchObject({ t: 'GERMANY MAY ATTACK NEXT MONTH', tone: 2 });
    expect(row(eve)!.tip).toContain('It may declare war next month.');
    const due = clone(g); due.turn = G.from;
    expect(row(due)).toMatchObject({ t: 'GERMANY MAY ATTACK ANY MONTH NOW', tone: 2 });
    expect(row(due)!.tip).toContain('It may declare war any month now.');
    // (War declared, or the army gone home: the row goes with it.)
    const war = poland();
    expect(row(war)).toBeDefined();
    for (let m = 0; m < 12 && war.flags['st:op:GER']; m++) { war.turn++; decide(war, 'GER'); }
    expect(row(war)).toBeUndefined();
  });

  it('says how many divisions more would hold it off and what he has to bring, or that the frontier holds', () => {
    const g = fresh(), G = gatheringOnPlayer(g)[0];
    const first = g.regions[G.at[0]].name;
    // (Within reach: a reserve stands behind the frontier, where that staff counts it for less than on it.)
    const back = g.regions.find((r) => r.ctrl === ME && !r.overseas && !G.at.includes(r.id))!;
    const near = with_(g, back.id, Math.ceil(G.more! * 0.8)), N = gatheringOnPlayer(near)[0];
    expect(N.more).toBeGreaterThan(0);
    expect(N.free).toBeGreaterThanOrEqual(N.more!);
    const rn = row(near)!;
    expect(rn.k).toBe(`goto:${G.at[0]}`);
    expect(rn.tone).toBe(1);
    expect(rn.tip).toMatch(new RegExp(`As both armies stand today, your staff reckons ${N.more} more divisions? on that frontier, at .+ would hold it off\\. You have \\d+ elsewhere to bring\\. A press shows you ${first}\\.$`));
    // (A little short even with all he has elsewhere: the rest would have to be raised.)
    expect(G.more! - G.free).toBeGreaterThan(3);
    const short = with_(g, G.at[G.at.length - 1], G.more! - G.free - 3), S = gatheringOnPlayer(short)[0];
    expect(S.more!).toBeGreaterThan(S.free);
    expect(S.more! - S.free).toBeLessThanOrEqual(OWN.player.raise);
    expect(row(short)!.tip).toMatch(new RegExp(`your staff reckons ${S.more} more divisions on that frontier, at .+ would hold it off\\. You have only ${S.free} elsewhere to bring: the rest would have to be raised\\. A press shows you ${first}\\.$`));
    // (The frontier held as it stands: said so until the army goes home.)
    const held = with_(g, G.at[G.at.length - 1], G.more!);
    expect(gatheringOnPlayer(held)[0].more).toBe(0);
    const rh = row(held)!;
    expect(rh.t).toBe('GERMANY IS HELD OFF FOR NOW');
    expect(rh.tone).toBeUndefined();
    expect(rh.tip).toContain('your staff reckons that frontier is held strongly enough. Keep it so and Germany will stand its army down.');
  });

  it('says plainly where no frontier guard he could raise would do, and points to friends where a path is open', () => {
    const g = fresh();
    army(g, ME, 6); army(g, 'GER', 300);
    const G = gatheringOnPlayer(g)[0];
    expect(G.more! - G.free).toBeGreaterThan(OWN.player.raise);
    const r = row(g)!;
    expect(r.t).toMatch(/^GERMANY MAY ATTACK /);
    expect(r.tip).toMatch(/Its army is (about )?\d+ divisions to your 6, too strong for a frontier guard to hold off: your staff reckons that would take \d+ more divisions there\./);
    expect(r.tip).toContain('Raise what you can and gather your army on your strongest ground.');
    expect(G.friends).toBe(true);
    expect(r.k).toBe('diplomacy');
    expect(r.tip).toContain("A league or an alliance with a strong neighbour would count for more: a press opens DIPLOMACY, where YOUR COUNTRY'S PATH is.");
    // (With no path left to choose, here a League that was founded and has fallen, he is shown his frontier instead.)
    const alone = clone(g);
    alone.flags['league:born'] = 1;
    const A = gatheringOnPlayer(alone)[0];
    expect(A.friends).toBe(false);
    expect(row(alone)).toMatchObject({ k: `goto:${A.at[0]}` });
    expect(row(alone)!.tip).not.toContain('DIPLOMACY');
  });

  it('for ships gathering against him names the harbours that staff reckons open, by its own count', () => {
    const g = once('ships', () => {
      const h = seedWhere((x) => { if (willOf(x, 'UK').content) return false; x.turn = 40; for (const c of x.corps) if (c.nat === 'UK') c.hold = false; army(x, 'UK', 120); return markOf(x, 'UK') === 'FRA' && acrossSea(x, 'UK', 'FRA'); }, 'FRA');
      const k = opsOf(h, 'UK').findIndex((o) => o.id === `${OWN_OP}FRA`), op = opsOf(h, 'UK')[k];
      h.flags['st:op:UK'] = k + 1; h.flags['st:opAt:UK'] = h.turn;
      pounceTold(h, 'UK', 'FRA', 'up', op.prep, [], true);
      return h;
    });
    const op = opOf(g, 'UK'), name = g.nations.UK.name;
    expect(op.sea && op.ratio === undefined).toBe(true);
    expect(news(g)).toContain(`${name} is gathering ships and troops in its harbours`);
    const G = gatheringOnPlayer(g)[0];
    expect(G).toMatchObject({ nat: 'UK', on: 'FRA', sea: true, more: null, from: g.turn + op.prep! });
    expect(G.most).toBe(Math.floor(beachMost(g, 'UK')!));
    expect(G.at).toEqual(beachesOf(g, 'UK', 'FRA', shoresOf(g, 'UK').get('FRA') ?? []).map((x) => x.id));
    const r = row(g)!;
    expect(r.tip).toContain(`${name} is gathering ships and troops in its harbours: its staff wants `);
    if (G.at.length) {
      expect(r.t).toMatch(/^(.+ MAY ATTACK|AN ATTACK MAY COME) FROM [A-Z]+$/);
      expect(r.tip).toContain(`It lands only where it reckons no more than ${G.most === 1 ? '1 division' : `${G.most} divisions`} within a march of a harbour`);
      expect(r.tip).toContain(g.regions[G.at[0]].name);
      expect(r.k).toBe(`goto:${G.at[0]}`);
    } else expect(r.t).toMatch(/IS HELD OFF FOR NOW$/);
  });
});

describe('the warning card', () => {
  it('of a war of that staff\'s own choosing points him to his list, where the row stands', () => {
    const g = poland();
    expect(news(g)).toMatch(/Germany is bringing its army up to your frontier: its staff wants .+ and reckons its army the stronger\. It may declare war as soon as in \d+ months\. Your list says what would hold it off\./);
    expect(row(g)).toBeDefined();
  });
});
