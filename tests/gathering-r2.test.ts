// An army gathering against the player, kept in view (release 2, src/campaign/gathering.ts and the row of the chief's
// list in the bridge). The Pacific thread's Bolivia of 24 December 2026: Brazil's card came once, three months ahead,
// and nothing stood on the list in the two months between; "man the frontier and it will think again", and Brazil had
// 27 divisions to Bolivia's 11.
//
// What is pinned here: the view stands from the month the army starts until war or the stand-down and changes nothing;
// the divisions it counts do hold that staff off, however low its fog reads them; the row's titles, tones and words in
// each case; and the card that now points to the list. And, from the playtester's replay of the same evening: what he
// could still raise is his own treasury's and reserve's to say (Bulgaria: "too strong" with 20,874 in hand, and three
// corps ordered that month held Romania off), no count larger than the army that is coming (Portugal: "about 20
// divisions to your 8 ... 28 more"), and a country's article within a sentence.
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { aside } from '../src/campaign/ai';
import { corpsBase, createGame, newsName, setWar } from '../src/campaign/game';
import { gatheringOnPlayer } from '../src/campaign/gathering';
import { ANYTHING } from '../src/campaign/noscript';
import { isOpeningOp, pounceRead, pounceTold, setOpenings } from '../src/campaign/opening';
import { OWN, OWN_OP, acrossSea, beachMost, beachesOf, isOwnOp, markOf, shoresOf, willOf } from '../src/campaign/ownwars';
import { corpsCost, specOf } from '../src/campaign/economy';
import { menLeft } from '../src/campaign/manpower';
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
    expect(rn.tip).toMatch(new RegExp(`As both armies stand today, your staff reckons ${N.more} more divisions? on that frontier, at .+, would hold it off\\. You have \\d+ elsewhere to bring\\. Click to see ${first}\\.$`));
    // (A little short even with all he has elsewhere, and a corps takes five months to raise: too late for that.)
    expect(G.more! - G.free).toBeGreaterThan(3);
    const short = with_(g, G.at[G.at.length - 1], G.more! - G.free - 3), S = gatheringOnPlayer(short)[0];
    expect(S.more!).toBeGreaterThan(S.free);
    expect(specOf(short, 'inf')!.months).toBeGreaterThan(S.from - short.turn);
    expect(S.levy).toEqual({ divs: 0, late: true });
    expect(row(short)!.tip).toContain(`your staff reckons that would take ${S.more} more divisions there. You have ${S.free} elsewhere to bring, and it is too late to raise more.`);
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
    expect(G.more! - G.free).toBeGreaterThan(G.levy!.divs);
    expect(G.more!).toBeLessThanOrEqual(G.theirs.divs);
    const r = row(g)!;
    expect(r.t).toMatch(/^GERMANY MAY ATTACK /);
    expect(r.tip).toMatch(/Its army is (about )?\d+ divisions to your 6, too strong for a frontier guard to hold off: your staff reckons that would take \d+ more divisions there[.,] /);
    // (Five months to raise a corps, and war in three: he is not told to raise what could not come in time.)
    expect(G.levy!.late).toBe(true);
    expect(r.tip).toMatch(/ Gather your army on your strongest ground\.$/);
    expect(G.friends).toBe(true);
    expect(r.k).toBe('diplomacy');
    expect(r.tip).toContain("A league or an alliance with a strong neighbour would count for more: click to open DIPLOMACY, where YOUR COUNTRY'S PATH is.");
    // (With no path left to choose, here a League that was founded and has fallen, he is shown his frontier instead.)
    const alone = clone(g);
    alone.flags['league:born'] = 1;
    const A = gatheringOnPlayer(alone)[0];
    expect(A.friends).toBe(false);
    expect(row(alone)).toMatchObject({ k: `goto:${A.at[0]}` });
    expect(row(alone)!.tip).not.toContain('DIPLOMACY');
  });

  // (The Soviet Union by hand, 26 December 2026: "SPAIN MAY ATTACK NEXT MONTH" was red and first on its list, and Spain was after Britain.)
  it('names an ally\'s danger for what it is, and is red only beside a frontier of his own', () => {
    const ally = (me: string): Row => {
      const h = clone(fresh());
      h.human = me; h.nations[ME].align = h.nations[me].align = 'allies';
      for (const n of Object.values(h.nations)) n.atWar = [];
      h.turn = gatheringOnPlayer(h)[0].from;
      h.phase = h.order.indexOf(me); // (his month: nobody moves before it)
      return row(h)!;
    };
    const far = ally('UK'), near = ally('FRA');
    expect(far).toMatchObject({ k: 'diplomacy', t: 'GERMANY MAY ATTACK YOUR ALLY', tone: 1 });
    expect(far.tip).toBe('Germany is bringing its army up against Belgium, and war on Belgium would be war on you. It may declare war any month now. It has no frontier with you.');
    expect(near).toMatchObject({ t: 'GERMANY MAY ATTACK YOUR ALLY', tone: 2 });
    expect(near.tip).toMatch(/It may declare war any month now\.$/);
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
    expect(news(g)).toContain(`${newsName(g.nations.UK)} is gathering ships and troops in its harbours`);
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

describe('what he could still raise before war may be declared', () => {
  /** The same war with Quick building on (a corps of infantry in one month), so much in the treasury and so many divisions' worth of men in reserve. */
  const means = (g: Game, pp: number, men: number): Game => { const h = clone(g); h.flags.quick = 1; h.nations[ME].pp = pp; h.flags[`mp:${ME}`] = men; return h; };
  /** A frontier that asks `rest` divisions more than he has elsewhere. */
  const lacking = (rest: number): Game => {
    const g = fresh(), G = gatheringOnPlayer(g)[0];
    const h = with_(g, G.at[G.at.length - 1], G.more! - G.free - rest), H = gatheringOnPlayer(h)[0];
    expect(H.more! - H.free).toBeGreaterThan(0);
    return h;
  };

  it('is what his treasury and the months\' income pay for, his reserve of men fills, and a month\'s raising allows', () => {
    const g = lacking(3), each = corpsCost(g, ME, 'inf') / specOf(g, 'inf')!.divs;
    // (A corps of infantry takes five months as the rules stand, and war may be declared in three: none in time.)
    expect(gatheringOnPlayer(g)[0].levy).toEqual({ divs: 0, late: true });
    const rich = means(g, each * 40, 40), R = gatheringOnPlayer(rich)[0];
    expect(specOf(rich, 'inf')!.months).toBe(1);
    expect(menLeft(rich, ME)).toBe(40);
    expect(R.levy!.late).toBe(false);
    expect(R.levy!.divs).toBeGreaterThanOrEqual(R.more! - R.free);
    // (Whole corps of the arm's own size: money for seven divisions raises two corps.)
    const size = specOf(rich, 'inf')!.divs;
    expect(gatheringOnPlayer(means(g, each * (2 * size + 1), 40))[0].levy!.divs).toBeLessThanOrEqual(2 * size);
    // (No money and nothing coming in, or no men: none.)
    const poor = means(g, 0, 40);
    poor.nations[ME].pp = -1e6;
    expect(gatheringOnPlayer(poor)[0].levy).toEqual({ divs: 0, late: false });
    expect(gatheringOnPlayer(means(g, each * 40, 0))[0].levy!.divs).toBe(0);
    expect(gatheringOnPlayer(means(g, each * 40, size))[0].levy!.divs).toBe(size);
    // (Asked only where he has not enough elsewhere: a frontier that holds, or that he can man, reads no books.)
    const G = gatheringOnPlayer(fresh())[0];
    expect(gatheringOnPlayer(means(with_(fresh(), G.at[G.at.length - 1], G.more!), each * 40, 40))[0].levy).toBeNull();
  });

  it('with the money, the men and the time for the rest the row says so, and "too strong" only where he has not', () => {
    const g = lacking(3), each = corpsCost(g, ME, 'inf') / specOf(g, 'inf')!.divs;
    const first = g.regions[gatheringOnPlayer(g)[0].at[0]].name;
    const rich = means(g, each * 40, 40), R = gatheringOnPlayer(rich)[0], rest = R.more! - R.free;
    const r = row(rich)!;
    expect(r.k).toBe(`goto:${R.at[0]}`);
    expect(r.tone).toBe(1);
    expect(r.tip).toMatch(new RegExp(`your staff reckons ${R.more} more divisions on that frontier, at .+, would hold it off\\. You have only ${R.free} elsewhere to bring\\. The other ${rest} would have to be raised: you have the money, the men and the time for them\\. Click to see ${first}\\.$`));
    expect(r.tip).not.toContain('too strong');
    // (The month before war may be declared. A corps ordered now is handed over as his own month opens: in time if that
    // staff moves after him in a month, and too late if it moves first.)
    const seat = (h: Game, first: boolean): Game => { const o = h.order.filter((x) => x !== 'GER' && x !== ME); h.order = first ? ['GER', ...o, ME] : [ME, ...o, 'GER']; h.phase = h.order.indexOf(ME); return h; };
    const after = seat(clone(rich), false); after.turn = R.from - 1;
    const A = gatheringOnPlayer(after)[0];
    expect(A.levy!.late).toBe(false);
    expect(A.more! - A.free).toBeGreaterThan(0);
    expect(A.more! - A.free).toBeLessThanOrEqual(A.levy!.divs);
    expect(row(after)!.tip).toMatch(/It may declare war next month\. .+ would have to be raised: you have the money, the men and the time for (it|them)\. Click to see /);
    const before = seat(clone(rich), true); before.turn = R.from - 1;
    const B4 = gatheringOnPlayer(before)[0];
    expect(B4.levy).toEqual({ divs: 0, late: true });
    expect(row(before)!.tip).toContain(`your staff reckons that would take ${B4.more} more divisions there. You have ${B4.free} elsewhere to bring, and it is too late to raise more.`);
    expect(row(before)!.tip).toContain('Gather your army on your strongest ground.');
    expect(row(before)!.tip).not.toContain('Raise what you can');
    // (And with months in hand the seat costs him one of them.)
    const m = (first: boolean): number => { const h = means(seat(clone(g), first), each * 400, 400); h.nations[ME].pp = each * 400; return gatheringOnPlayer(h)[0].levy!.divs; };
    expect(m(true)).toBeLessThanOrEqual(m(false));
    // (The money for one corps only: said, with how far it goes.)
    const size = specOf(g, 'inf')!.divs;
    const far = lacking(size + 2), thin = means(far, each * size, 40), T = gatheringOnPlayer(thin)[0];
    expect(T.levy).toEqual({ divs: size, late: false });
    expect(T.more! - T.free).toBeGreaterThan(size);
    expect(row(thin)!.tip).toContain(`too strong for a frontier guard to hold off: your staff reckons that would take ${T.more} more divisions there. You have ${T.free} elsewhere to bring, and the money and the men for only ${size} more before then.`);
    expect(row(thin)!.tip).toContain('Raise what you can and gather your army on your strongest ground.');
    // (Nothing elsewhere and nothing to raise with.)
    const bare = means(fresh(), 0, 0);
    army(bare, ME, 6); army(bare, 'GER', 300);
    for (const c of fieldOf(bare, ME)) c.reg = gatheringOnPlayer(bare)[0].at[0];
    const B = gatheringOnPlayer(clone(bare))[0];
    expect(B.free).toBe(0);
    expect(B.more!).toBeLessThanOrEqual(B.theirs.divs);
    expect(row(bare)!.tip).toContain(`your staff reckons that would take ${B.more} more divisions there, and you have the money and the men for none of them before then.`);
  });

  it('never names a count larger than the whole army that is coming', () => {
    const g = fresh();
    // (His divisions weigh far less than theirs one for one: worn down to a fifth of their strength.)
    army(g, ME, 6);
    for (const c of fieldOf(g, ME)) c.str = 0.2;
    const G = gatheringOnPlayer(clone(g))[0];
    expect(G.more!).toBeGreaterThan(G.theirs.divs);
    const r = row(g)!;
    expect(r.tip).toMatch(/Its army is (about )?\d+ divisions to your 6, too strong for a frontier guard to hold off: that would take more divisions than you could bring and raise( in time)?\. /);
    expect(r.tip).not.toMatch(/\d+ more divisions/);
    expect(r.tip).toContain('Gather your army on your strongest ground.');
  });

  it('gives a country its article within a sentence and at its head, and none in the title', () => {
    const g = fresh();
    g.nations.GER.name = 'Soviet Union';
    const r = row(g)!;
    expect(r.tip).toMatch(/^The Soviet Union is bringing its army up to your frontier: /);
    const G = gatheringOnPlayer(g)[0];
    const eve = clone(g); eve.turn = G.from - 1;
    expect(row(eve)!.t).toBe('SOVIET UNION MAY ATTACK NEXT MONTH');
    const held = with_(g, G.at[G.at.length - 1], G.more!);
    expect(row(held)!.tip).toContain('Keep it so and the Soviet Union will stand its army down.');
  });
});

describe('the warning card', () => {
  it('of a war of that staff\'s own choosing points him to his list, where the row stands', () => {
    const g = poland();
    expect(news(g)).toMatch(/Germany is bringing its army up to your frontier: its staff wants .+ and reckons its army the stronger\. It may declare war as soon as in \d+ months\. Your list says what would hold it off\./);
    expect(row(g)).toBeDefined();
  });
});
