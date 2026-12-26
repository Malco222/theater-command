// The coast watch reports real sailings (release 2; the Pacific playtest of 24 December 2026, notes J56, J67 and A61:
// thirteen warnings of landings that never came, none of the four that did). src/campaign/truewatch.ts and
// watchnow.ts, data/campaign/truewatch.json, behind the switch g.flags.truewatch; read by turn.ts beginHuman, navy.ts
// coastReport and the bridge's list. The gate: off, the watch reports any two corps left on a quay within reach of
// the player's home coast. On, in the Pacific it reports a shore of his only while a landing can sail for it as
// things stand, by a card and a red row; a shore he covers leaves the row at once; and nothing but what he is told
// changes.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });

import { beforeAll, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { addCorps, atWar, computeSupply, createGame, declareWar, placeName, removeCorps } from '../src/campaign/game';
import { coastReport } from '../src/campaign/navy';
import { pacificGround } from '../src/campaign/pacific';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { TRUEWATCH, setTrueWatch, trueWatchOn, trueWatchSays, trueWatchSet, watchFill } from '../src/campaign/truewatch';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Game, Headline } from '../src/campaign/types';
import { openShores, standsRow, stillOpen, watchOpens, watchRow } from '../src/campaign/watchnow';

interface Row { k: string; t: string; tip: string; tone?: number }
const TC = (globalThis as unknown as { TC: {
  start(o: Record<string, unknown>): unknown; load(text: string): unknown; view(): { trueWatch: boolean; todo: Row[] }; save(): { text: string }; page(id: string): { title: string; headline: string; note: string; sections: { heading: string; rows: { nat: string; title: string; lines: string[]; tones?: string[]; buttons: { label: string; act: string }[] }[] }[] } | null;
  act(a: string): { ok: boolean; note: string; view: { trueWatch: boolean } }; r2Ship(acts: string[]): unknown;
} }).TC;

const S = TRUEWATCH.says;
const WAR = 32;

/** The Pacific's war in a month of its own: Japan at war with America, Britain, the Dutch and the dominions. */
const toWar = (g: Game, turn = WAR): Game => {
  g.turn = turn;
  for (const e of ['USA', 'UK', 'NED', 'AUS', 'NZL']) if (!atWar(g, 'JAP', e)) declareWar(g, 'JAP', e);
  g.turn = turn;
  computeSupply(g);
  return g;
};
let base = '';
beforeAll(() => {
  // America in the player's hands on the whole world, its first month open; then the Pacific's war.
  const g = startOpen(createGame(3, 'USA'));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  base = saveGame(toWar(g));
}, 600000);

/** America's war against Japan as its month stands open, the rule on or off. */
const war = (on = true): Game => { const g = loadGame(base)!; setTrueWatch(g, on); return g; };
let made = 0;
/** A corps of full strength set down free in a harbour, in supply. */
const put = (g: Game, nat: string, at: string, kind: Corps['kind'] = 'inf'): Corps => {
  const c = addCorps(g, nat, `test corps ${++made}`, kind, 1, at, {});
  c.hold = false;
  computeSupply(g);
  return c;
};
const names = (g: Game): string[] => openShores(g, 'USA').map((o) => `${o.quay.name}>${o.shore.name}`);
const cards = (g: Game): Headline[] => g.headlines.filter((h) => h.warn === 'Coast watch');
const marks = (g: Game): string[] => Object.keys(g.flags).filter((k) => k === 'truewatch' || k.startsWith('tw:') || k.startsWith('twc:'));
const watchRows = (rows: Row[]): Row[] => rows.filter((r) => / CAN LAND (AT|ON) /.test(r.t));

/** A force brought up to that harbour and kept for that shore alone: one open shore. */
const only = (g: Game, at: string, shore: string): Corps => {
  const c = put(g, 'JAP', at);
  c.hold = true;
  g.flags[`st:hopUp:${c.id}`] = g.turn;
  g.flags[`st:hopFor:${c.id}`] = g.byName[shore].id + 1;
  return c;
};
const guamOnly = (g: Game): Corps => only(g, 'Kwajalein', 'Guam');

/** The shores a row's sentences name, in their order. */
const shoresSaid = (tip: string): string[] => [...tip.matchAll(/ can land on (.+?)\./g)].flatMap((m) => m[1].split(/, | and /));

describe('the coast watch reports real sailings: the switch', () => {
  it('is off in a new war, goes on and off by its act in any month, and off leaves the save as it was', () => {
    TC.start({ human: 'UK', view: 'grand', seed: 7, world: true, ship: [] });
    const text = TC.save().text;
    expect(TC.view().trueWatch).toBe(false);
    const on = TC.act('truewatchrule:on');
    expect([on.ok, on.view.trueWatch, on.note]).toEqual([true, true, S.on]);
    const off = TC.act('truewatchrule:off');
    expect([off.ok, off.view.trueWatch, off.note]).toEqual([true, false, S.off]);
    expect(TC.save().text).toBe(text);
    TC.r2Ship(['truewatchrule']);
    expect(TC.view().trueWatch).toBe(true);
  });

  it('reads only in the grand campaign, and switched off takes its marks with it', () => {
    const g = war();
    expect([trueWatchSet(g), trueWatchOn(g)]).toEqual([true, true]);
    g.flags['tw:s:0'] = 5; g.flags['tw:q:0'] = 6; g.flags['tw:b:0'] = 1; g.flags['twc:4'] = 30; g.flags['st:watch:USA'] = 30;
    expect(setTrueWatch(g, false)).toBe(false);
    expect(marks(g)).toEqual([]);
    expect(g.flags['st:watch:USA']).toBe(30);
    setTrueWatch(g, true);
    delete g.flags.open;
    expect([trueWatchSet(g), trueWatchOn(g)]).toEqual([true, false]);
    expect([trueWatchSays(true), trueWatchSays(false)]).toEqual([S.on, S.off]);
  });

  it('its sentences fill whole: no word is left in braces', () => {
    const words = { adj: 'Japanese', Adj: 'Japanese', quay: 'Kwajalein', force: 'one corps', shore: 'Wake', shores: 'Wake', SHORE: 'WAKE', stop: 'x', n: 3, list: 'a', more: '', first: 'Wake' };
    for (const k of ['card', 'cardMore', 'stop', 'stopBare', 'stopMany', 'rowOne', 'rowMany', 'rowTip', 'rowLine', 'rowMore'] as const) expect(watchFill(S[k], words), k).not.toMatch(/[{}]/);
    expect(TRUEWATCH.again).toBeGreaterThanOrEqual(1);
    expect(TRUEWATCH.keep).toBeGreaterThanOrEqual(TRUEWATCH.names);
    expect(TRUEWATCH.cardNames).toBeGreaterThanOrEqual(1);
  });
});

describe('a shore a landing can sail for as things stand', () => {
  it('none while no enemy force stands free in a harbour within reach, and none with the switch off', () => {
    const g = war();
    expect(names(g)).toEqual([]);
    put(g, 'JAP', 'Kwajalein');
    expect(names(g)).toContain('Kwajalein>Guam');
    setTrueWatch(g, false);
    expect(names(g)).toEqual([]);
  });

  it("names the staff, the harbour, the shore and the corps that would go, the worthiest shore first, and only shores in the player's hands", () => {
    const g = war();
    put(g, 'JAP', 'Paramushiro');
    const open = openShores(g, 'USA');
    expect(open.length).toBeGreaterThanOrEqual(2);
    expect(open.map((o) => o.shore.name)).toContain('Attu');
    for (const o of open) expect([o.by, o.quay.name, o.shore.ctrl, o.corps, o.free], o.shore.name).toEqual(['JAP', 'Paramushiro', 'USA', 1, 1]);
    const worth = open.map((o) => 2 * o.shore.vp + o.shore.fac + (o.shore.cap ? 8 : 0));
    expect(worth).toEqual([...worth].sort((a, b) => b - a));
    expect(new Set(open.map((o) => o.shore.id)).size).toBe(open.length);
  });

  it('asks the nearest harbour first: a force nearer a shore is the one named for it', () => {
    const g = war();
    put(g, 'JAP', 'Kwajalein');
    expect(names(g)).toContain('Kwajalein>Guam');
    put(g, 'JAP', 'Truk');
    expect(names(g)).toContain('Truk>Guam');
    expect(names(g)).not.toContain('Kwajalein>Guam');
  });

  it('reads and changes nothing', () => {
    const g = war();
    put(g, 'JAP', 'Kwajalein');
    watchOpens(g);
    const before = saveGame(g);
    expect(openShores(g, 'USA').length).toBeGreaterThan(0);
    expect(watchRow(g, 'USA')).not.toBeNull();
    expect(saveGame(g)).toBe(before);
  });

  it('counts only a corps a staff would send: in supply, near full strength, a field corps under no standing order', () => {
    for (const spoil of ['hold', 'weak', 'hungry', 'engineers'] as const) {
      const g = war();
      const c = put(g, 'JAP', 'Kwajalein', spoil === 'engineers' ? 'eng' : 'inf');
      if (spoil === 'hold') c.hold = true;
      if (spoil === 'weak') c.str = 0.6;
      if (spoil === 'hungry') c.supplied = false;
      expect(names(g), spoil).toEqual([]);
    }
    // (A corps the ships brought up is held where it was put, and is the staff's to land all the same.)
    const g = war();
    const c = put(g, 'JAP', 'Kwajalein');
    c.hold = true;
    g.flags[`st:hopUp:${c.id}`] = g.turn;
    expect(names(g)).toContain('Kwajalein>Guam');
  });

  it('a corps the ships brought up for one shore is counted for no other', () => {
    const g = war();
    const c = put(g, 'JAP', 'Paramushiro');
    expect(names(g).length).toBeGreaterThanOrEqual(2);
    c.hold = true;
    g.flags[`st:hopUp:${c.id}`] = g.turn;
    g.flags[`st:hopFor:${c.id}`] = g.byName.Attu.id + 1;
    expect(names(g)).toEqual(['Paramushiro>Attu']);
    // (Set aside by its staff, the shore no longer keeps the corps.)
    g.flags[`st:hopOff:JAP:${g.byName.Attu.id}`] = g.turn;
    expect(names(g).length).toBeGreaterThanOrEqual(2);
  });

  it('a garrison that would throw the force back takes its shore off the list, and no other', () => {
    const g = war();
    put(g, 'JAP', 'Paramushiro');
    const before = names(g);
    expect(before).toContain('Paramushiro>Attu');
    for (let i = 0; i < 3; i++) put(g, 'USA', 'Attu');
    expect(names(g)).toEqual(before.filter((n) => n !== 'Paramushiro>Attu'));
  });

  it('nothing of a staff at peace with him, and nothing of a shore he has lost', () => {
    const g = war();
    put(g, 'JAP', 'Kwajalein');
    expect(names(g)).toContain('Kwajalein>Guam');
    g.byName.Guam.ctrl = 'JAP';
    expect(names(g)).not.toContain('Kwajalein>Guam');
    const h = war();
    h.nations.USA.atWar = h.nations.USA.atWar.filter((n) => n !== 'JAP');
    h.nations.JAP.atWar = h.nations.JAP.atWar.filter((n) => n !== 'USA');
    put(h, 'JAP', 'Kwajalein');
    expect(names(h)).toEqual([]);
  });
});

describe('the card and the red row', () => {

  it('as the month opens an open shore gets a card that names the harbour, the force and what would hold it off', () => {
    const g = war();
    guamOnly(g);
    const had = cards(g).length;
    watchOpens(g);
    const got = cards(g).slice(had);
    expect(got.length).toBe(1);
    const guam = g.byName.Guam;
    expect([got[0].nat, got[0].region, got[0].about, got[0].turn]).toEqual(['USA', guam.id, 'JAP', g.turn]);
    expect(got[0].text).toBe(watchFill(S.card, { adj: 'Japanese', quay: 'Kwajalein', force: 'one corps', shores: 'Guam', stop: watchFill(S.stop, { shore: 'Guam' }) }));
    expect(got[0].text).toContain('a garrison strong enough to throw them back would hold them off');
    expect(g.flags[`twc:${guam.id}`]).toBe(g.turn);
    expect([g.flags['tw:s:0'], g.flags['tw:q:0'], g.flags['tw:b:0']]).toEqual([guam.id + 1, g.byName.Kwajalein.id + 1, g.order.indexOf('JAP') + 1]);
  });

  it('a shore nobody holds is told so', () => {
    const g = war();
    only(g, 'Paramushiro', 'Attu');
    const had = cards(g).length;
    watchOpens(g);
    expect(cards(g).slice(had).map((h) => h.text)).toEqual([watchFill(S.card, { adj: 'Japanese', quay: 'Paramushiro', force: 'one corps', shores: 'Attu', stop: watchFill(S.stopBare, { shore: 'Attu' }) })]);
    expect(cards(g)[cards(g).length - 1].text).toContain('nobody holds it now');
  });

  it('one card for a harbour, however many shores its force could sail for: it names the worthiest and counts the rest', () => {
    const g = war();
    put(g, 'JAP', 'Paramushiro');
    const north = openShores(g, 'USA');
    expect(north.length).toBeGreaterThan(TRUEWATCH.cardNames);
    expect(new Set(north.map((o) => o.quay.name))).toEqual(new Set(['Paramushiro']));
    const had = cards(g).length;
    watchOpens(g);
    const got = cards(g).slice(had);
    expect(got.length).toBe(1);
    const shown = north.slice(0, TRUEWATCH.cardNames).map((o) => placeName(o.shore.name));
    expect(got[0].text.startsWith('The coast watch reports Japanese shipping gathering at Paramushiro, with troops on the quays: enough to carry one corps. ')).toBe(true);
    expect(got[0].text).toContain(`Nothing bars their way to ${shown.slice(0, -1).join(', ')}, ${shown[shown.length - 1]} or ${north.length - shown.length} more of your shores, and they can sail`);
    expect(got[0].text.endsWith(S.stopMany)).toBe(true);
    expect(got[0].region).toBe(north[0].shore.id);
    for (const o of north) expect(g.flags[`twc:${o.shore.id}`], o.shore.name).toBe(g.turn);
  });

  it('one card a month for an enemy, however many harbours its forces stand in: it names the harbours, and the shores of them all', () => {
    // (The long check of 25 December 2026: three harbours wrote three cards in the month Japan went to war, which took
    // both bands of the month's card and left "Japan offers peace" under them.)
    const g = war();
    put(g, 'JAP', 'Paramushiro'); put(g, 'JAP', 'Kwajalein');
    const open = openShores(g, 'USA'), north = open.filter((o) => o.quay.name === 'Paramushiro');
    expect(north.length).toBeGreaterThan(TRUEWATCH.cardNames);
    expect(open.length).toBe(north.length + 1);
    const had = cards(g).length;
    watchOpens(g);
    const got = cards(g).slice(had);
    expect(got.length).toBe(1);
    const quays = [...new Set(open.map((o) => o.quay.name))];
    expect([...quays].sort()).toEqual(['Kwajalein', 'Paramushiro']);
    expect(got[0].text.startsWith(`The coast watch reports Japanese shipping gathering at two harbours: ${quays[0]} and ${quays[1]}, with troops on the quays, enough to carry 2 corps in all. `)).toBe(true);
    const shown = open.slice(0, TRUEWATCH.cardNames).map((o) => placeName(o.shore.name));
    expect(got[0].text).toContain(`Nothing bars their way to ${shown.slice(0, -1).join(', ')}, ${shown[shown.length - 1]} or ${open.length - shown.length} more of your shores, and they can sail`);
    expect(got[0].text.endsWith(S.stopMany)).toBe(true);
    expect([got[0].region, got[0].warn, got[0].about]).toEqual([open[0].shore.id, 'Coast watch', 'JAP']);
    // (Every shore of its is marked as named, kept for the row or not.)
    for (const o of open) expect(g.flags[`twc:${o.shore.id}`], o.shore.name).toBe(g.turn);
    // the month's card heads its band with the count, where the names would not fit
    expect(got[0].text.split(': ')[0]).toBe('The coast watch reports Japanese shipping gathering at two harbours');
  });

  it('the same shore is named by no second card for half a year, open all the while or barred in between', () => {
    const g = war();
    const c = guamOnly(g);
    watchOpens(g);
    const n = cards(g).length;
    g.turn++;
    watchOpens(g);
    expect(cards(g).length).toBe(n);
    expect(watchRow(g, 'USA')?.t).toBe(watchFill(S.rowOne, { SHORE: 'GUAM' }));
    // (Barred for a month: the force is gone, and the row with it. Back the month after, no card and no news: its plain row.)
    g.turn++;
    removeCorps(g, c);
    watchOpens(g);
    expect([cards(g).length, watchRow(g, 'USA'), marks(g).filter((k) => k.startsWith('tw:'))]).toEqual([n, null, []]);
    g.turn++;
    guamOnly(g);
    watchOpens(g);
    expect(cards(g).length).toBe(n);
    expect([watchRow(g, 'USA'), standsRow(g, 'USA')?.t]).toEqual([null, 'GUAM STILL LIES OPEN']);
    g.turn = WAR + TRUEWATCH.again;
    watchOpens(g);
    expect(cards(g).length).toBe(n + 1);
  });

  // (The late wars' third round, 26 December 2026: one Japanese corps on Mindoro gave a player's America seven full-screen
  // cards in twelve months, each for another shore worth nothing.)
  it('within that half year a new shore has a card only where it weighs, or where more corps could sail than he was told of; the red row names it all the same', () => {
    // (A force kept for Attu, then free for any shore of the north.)
    const h = war();
    const north = only(h, 'Paramushiro', 'Attu');
    watchOpens(h);
    const m = cards(h).length;
    expect([h.flags['twc:c:JAP'], h.flags['twc:m:JAP']]).toEqual([h.turn, 1]);
    h.turn++;
    delete h.flags[`st:hopFor:${north.id}`];
    const fresh = openShores(h, 'USA').filter((o) => h.flags[`twc:${o.shore.id}`] === undefined);
    expect(fresh.length).toBeGreaterThan(0);
    expect(fresh.every((o) => o.shore.vp < TRUEWATCH.cardVp && !o.shore.cap)).toBe(true);
    const kept = saveGame(h);
    watchOpens(h);
    expect(cards(h).length).toBe(m);
    expect(watchRow(h, 'USA')).not.toBeNull();
    // the shore no card has named is named by the next one, half a year after the first
    expect(h.flags[`twc:${fresh[0].shore.id}`]).toBeUndefined();
    // a shore of weight is worth a card at once
    const w = loadGame(kept)!;
    w.regions[fresh[0].shore.id].vp = TRUEWATCH.cardVp;
    watchOpens(w);
    expect(cards(w).length).toBe(m + 1);
    expect(cards(w)[m].text).toContain(placeName(fresh[0].shore.name));
    expect(cards(w)[m].text).not.toContain('Attu');
    // and so is a bigger force than the cards told of
    const b = loadGame(kept)!;
    b.flags['twc:m:JAP'] = 0;
    watchOpens(b);
    expect(cards(b).length).toBe(m + 1);
  });

  it('the row is red, names the shores and goes to the worthiest; with more than it names it says how many more', () => {
    const g = war();
    guamOnly(g);
    watchOpens(g);
    const one = watchRow(g, 'USA')!;
    expect([one.t, one.tone, one.k]).toEqual(['THE ENEMY CAN LAND AT GUAM', 2, `goto:${g.byName.Guam.id}`]);
    expect(one.tip).toBe(watchFill(S.rowTip, { list: 'Japanese troops at Kwajalein can land on Guam.', more: '', first: 'Guam' }));
    const h = war();
    put(h, 'JAP', 'Paramushiro');
    const open = openShores(h, 'USA');
    expect(open.length).toBeGreaterThan(TRUEWATCH.keep);
    watchOpens(h);
    const many = watchRow(h, 'USA')!;
    expect(many.t).toBe(watchFill(S.rowMany, { n: TRUEWATCH.keep }));
    expect(many.k).toBe(`goto:${open[0].shore.id}`);
    expect(many.tip).toContain(watchFill(S.rowMore, { n: TRUEWATCH.keep - TRUEWATCH.names }).trim());
    // (One sentence for the harbor they all wait in, where there was one for each shore: to-do lists read on 26 December 2026.)
    expect((many.tip.match(/ can land on /g) ?? []).length).toBe(1);
    expect(shoresSaid(many.tip)).toEqual(open.slice(0, TRUEWATCH.names).map((o) => placeName(o.shore.name)));
    expect(marks(h).filter((k) => k.startsWith('tw:s:')).length).toBe(TRUEWATCH.keep);
  });

  it('a shore he covers leaves the row at once, before any new month', () => {
    const g = war();
    put(g, 'JAP', 'Paramushiro');
    const open = openShores(g, 'USA');
    watchOpens(g);
    const first = open[0].shore, said = (tip: string): boolean => shoresSaid(tip).includes(placeName(first.name));
    const before = watchRow(g, 'USA')!;
    expect([before.k, said(before.tip)]).toEqual([`goto:${first.id}`, true]);
    for (let i = 0; i < 3; i++) put(g, 'USA', first.name);
    // (An army set down there covers the shores beside it too: what the row keeps is what would still pass now.)
    const now = new Set(openShores(g, 'USA').map((o) => o.shore.id)), still = open.slice(0, TRUEWATCH.keep).filter((o) => now.has(o.shore.id));
    expect(still.length).toBeGreaterThan(1);
    expect(still.length).toBeLessThan(TRUEWATCH.keep);
    const after = watchRow(g, 'USA')!;
    expect([after.k, said(after.tip), after.t]).toEqual([`goto:${still[0].shore.id}`, false, watchFill(S.rowMany, { n: still.length })]);
    // (And the force that sails away, or a shore lost, takes its line with it.)
    const h = war();
    const c = guamOnly(h);
    watchOpens(h);
    expect(watchRow(h, 'USA')).not.toBeNull();
    removeCorps(h, c);
    expect(watchRow(h, 'USA')).toBeNull();
  });

  it("the row is the player's alone, and nothing is written in a war nobody plays or with the switch off", () => {
    const g = war();
    guamOnly(g);
    watchOpens(g);
    expect(watchRow(g, 'JAP')).toBeNull();
    const off = war(false);
    guamOnly(off);
    const n = cards(off).length;
    watchOpens(off);
    expect([cards(off).length, watchRow(off, 'USA'), marks(off)]).toEqual([n, null, []]);
    const nobody = war();
    guamOnly(nobody);
    nobody.human = null;
    watchOpens(nobody);
    expect([cards(nobody).length, marks(nobody)]).toEqual([n, ['truewatch']]);
  });

  it("the watch reports as his month opens, and the chief's list carries the row", () => {
    const g = war();
    guamOnly(g);
    const n = cards(g).length;
    beginHuman(g);
    expect(cards(g).length).toBe(n + 1);
    expect(cards(g)[n].region).toBe(g.byName.Guam.id);
    TC.load(saveGame(g));
    expect(watchRows(TC.view().todo).map((r) => [r.t, r.tone, r.k])).toEqual([['THE ENEMY CAN LAND AT GUAM', 2, `goto:${g.byName.Guam.id}`]]);
    expect(TC.act('truewatchrule:off').ok).toBe(true);
    expect(watchRows(TC.view().todo)).toEqual([]);
    expect(marks(loadGame(TC.save().text)!)).toEqual([]);
  });

  it('switched on in his own month it reports at once', () => {
    const g = war(false);
    guamOnly(g);
    TC.load(saveGame(g));
    expect(watchRows(TC.view().todo)).toEqual([]);
    const on = TC.act('truewatchrule:on');
    expect([on.ok, on.note]).toEqual([true, S.on]);
    expect(watchRows(TC.view().todo).map((r) => r.t)).toEqual(['THE ENEMY CAN LAND AT GUAM']);
    const now = loadGame(TC.save().text)!;
    expect(cards(now).filter((h) => h.turn === now.turn && h.region === now.byName.Guam.id).length).toBe(1);
  });
});

// The playtest of 25 December 2026, second half, find 2: "LANDINGS CAN SAIL FOR n OF YOUR SHORES" stood red in 40 of 52
// months of America's wars, for the guards on the islands next door, "and a player learns to skip it".
describe('a shore that lies open month after month', () => {
  /** So many months pass with nothing changed on the map, the watch asked as each opens. */
  const months = (g: Game, n = 1): void => { for (let i = 0; i < n; i++) { g.turn++; watchOpens(g); } };
  const olds = (g: Game): string[] => stillOpen(g, 'USA').filter((x) => x.old).map((x) => x.shore.name);

  it('is red for two months, then a plain row among the standing jobs that opens the page of open shores', () => {
    const g = war();
    guamOnly(g);
    watchOpens(g);
    expect([watchRow(g, 'USA')?.tone, standsRow(g, 'USA')]).toEqual([2, null]);
    months(g, TRUEWATCH.news - 1);
    expect([watchRow(g, 'USA')?.tone, standsRow(g, 'USA')]).toEqual([2, null]);
    months(g);
    expect(watchRow(g, 'USA')).toBeNull();
    const row = standsRow(g, 'USA')!;
    expect([row.t, row.n]).toEqual(['GUAM STILL LIES OPEN', 1]);
    expect(row.tip).toContain('Japanese troops at Kwajalein can land on Guam.');
    expect(row.said).toBe('a landing can still sail for Guam (SHORES THAT LIE OPEN)');
    TC.load(saveGame(g));
    const todo = TC.view().todo;
    expect(watchRows(todo)).toEqual([]);
    const last = todo[todo.length - 1];
    if (last.k === 'page:coast') expect([last.t, last.tone]).toEqual(['GUAM STILL LIES OPEN', undefined]);
    else { expect(last.t).toMatch(/^\d+ (STANDING JOBS|CHORES WAIT)$/); expect(last.tip).toContain('a landing can still sail for Guam (SHORES THAT LIE OPEN)'); }
    const p = TC.page('coast')!;
    expect([p.title, p.headline]).toEqual(['SHORES THAT LIE OPEN', S.pageHeadOne]);
    expect(p.sections.map((x) => x.heading)).toEqual([S.pageOld]);
    const [guam] = p.sections[0].rows;
    expect([guam.nat, guam.title, guam.lines, guam.buttons.map((b) => b.act)]).toEqual(['JAP', 'Guam', ['Japanese troops at Kwajalein can land there: one corps could sail.', 'You have one corps there, less than one division, too few to throw them back.'], [`goto:region:${g.byName.Guam.id}`]]);
    expect(guam.tones).toHaveLength(guam.lines.length);
  });

  it('is news again the month more of them could sail, and not when fewer could', () => {
    const g = war();
    const first = guamOnly(g);
    watchOpens(g);
    months(g, 4);
    expect([watchRow(g, 'USA'), olds(g)]).toEqual([null, ['Guam']]);
    // A second corps on the quay, for the same shore: red again, for two months more.
    const second = put(g, 'JAP', 'Kwajalein');
    for (const k of ['hopFor', 'hopUp']) if (g.flags[`st:${k}:${first.id}`] !== undefined) g.flags[`st:${k}:${second.id}`] = g.flags[`st:${k}:${first.id}`];
    months(g);
    expect(g.flags[`twc:f:${g.byName.Guam.id}`]).toBeGreaterThan(1);
    expect(watchRow(g, 'USA')?.t).toBe('THE ENEMY CAN LAND AT GUAM');
    months(g, 2);
    expect(watchRow(g, 'USA')).toBeNull();
    // It sails off again, and comes back: he was told of two.
    removeCorps(g, second);
    months(g);
    expect([watchRow(g, 'USA'), olds(g)]).toEqual([null, ['Guam']]);
    const third = put(g, 'JAP', 'Kwajalein');
    for (const k of ['hopFor', 'hopUp']) if (g.flags[`st:${k}:${first.id}`] !== undefined) g.flags[`st:${k}:${third.id}`] = g.flags[`st:${k}:${first.id}`];
    months(g);
    expect(watchRow(g, 'USA')).toBeNull();
  });

  it('a way that opens and shuts by the month is one story; barred for half a year, it is a new one', () => {
    const g = war(), c = guamOnly(g);
    watchOpens(g);
    months(g, 3);
    removeCorps(g, c);
    months(g, 2);
    expect([watchRow(g, 'USA'), standsRow(g, 'USA')]).toEqual([null, null]);
    const back = guamOnly(g);
    months(g);
    expect([watchRow(g, 'USA'), olds(g)]).toEqual([null, ['Guam']]);
    removeCorps(g, back);
    months(g, TRUEWATCH.again);
    expect(marks(g).filter((k) => /^twc:[lnf]:/.test(k))).toEqual([]);
    guamOnly(g);
    months(g);
    expect(watchRow(g, 'USA')?.tone).toBe(2);
  });

  it('news keeps its place where more shores lie open than the list keeps, and the red row says how many are old', () => {
    const g = war();
    guamOnly(g);
    watchOpens(g);
    months(g, 3);
    put(g, 'JAP', 'Paramushiro');
    months(g);
    const all = stillOpen(g, 'USA'), row = watchRow(g, 'USA')!;
    expect(all).toHaveLength(TRUEWATCH.keep);
    expect(all.every((x) => !x.old)).toBe(true);
    expect(row.t).toBe(watchFill(S.rowMany, { n: TRUEWATCH.keep }));
    // With one new and one old, each has its own row and the red one counts the other.
    const h = war();
    const north = only(h, 'Paramushiro', 'Attu');
    watchOpens(h);
    months(h, 2);
    expect(watchRow(h, 'USA')).toBeNull();
    guamOnly(h);
    months(h);
    expect(watchRow(h, 'USA')!.t).toBe('THE ENEMY CAN LAND AT GUAM');
    expect(watchRow(h, 'USA')!.tip).toContain(S.rowOldOne.trim());
    expect(standsRow(h, 'USA')!.t).toBe('ATTU STILL LIES OPEN');
    expect(north.dead).toBeFalsy();
    TC.load(saveGame(h));
    expect(TC.page('coast')!.sections.map((x) => [x.heading, x.rows.map((r) => r.title)])).toEqual([[S.pageNews, ['Guam']], [S.pageOld, ['Attu']]]);
  });

  it('asked twice in one month, a month is counted once; the page is empty with nothing open and gone with the switch off', () => {
    const g = war(), c = guamOnly(g);
    watchOpens(g); watchOpens(g); watchOpens(g);
    expect(g.flags[`twc:n:${g.byName.Guam.id}`]).toBe(1);
    removeCorps(g, c);
    TC.load(saveGame(g));
    const p = TC.page('coast')!;
    expect([p.headline, p.note, p.sections]).toEqual([S.pageHeadNone, '', []]);
    TC.act('truewatchrule:off');
    expect(TC.page('coast')).toEqual({ ok: false });
  });
});

describe('the older card, of troops left on a quay', () => {
  /** A new war with that country in the player's hands, in a later month of the Pacific's war, two corps of an enemy's on one of its quays. */
  const quay = (human: string, att: string, at: string, on: boolean): Game => {
    const g = toWar(startOpen(createGame(3, human)), 44);
    setTrueWatch(g, on);
    put(g, att, at); put(g, att, at);
    return g;
  };
  // (As a card or, where no landing could cross, as a titled line of the month's news.)
  const said = (g: Game): Headline[] => g.headlines.filter((h) => h.warn === 'Coast watch' || h.head?.startsWith('Coast watch'));
  const told = (g: Game, att: string): Headline[] => { const n = said(g).length; coastReport(g, att); return said(g).slice(n); };
  const watchMarks = (g: Game): string[] => Object.entries(g.flags).filter(([k]) => k.startsWith('cw') || k.startsWith('st:watch')).map(([k, v]) => `${k}=${v}`).sort();

  it("is no longer written for a coast of the Pacific's ground against a staff that lands there of its own accord; his staff mans the harbours all the same", () => {
    const off = quay('JAP', 'USA', 'Attu', false), on = quay('JAP', 'USA', 'Attu', true);
    const was = told(off, 'USA');
    expect(was.length).toBe(1);
    expect(was[0].text).toContain('American shipping gathering at Attu');
    expect(pacificGround(off, off.regions[was[0].region!])).toBe(true);
    expect(told(on, 'USA')).toEqual([]);
    expect(watchMarks(on)).toEqual(watchMarks(off));
    expect(watchMarks(on).length).toBeGreaterThan(0);
  });

  it('is kept for a home coast that is not on that ground', () => {
    const off = quay('USA', 'JAP', 'Paramushiro', false), on = quay('USA', 'JAP', 'Paramushiro', true);
    const was = told(off, 'JAP'), now = told(on, 'JAP');
    expect(was.length).toBe(1);
    expect(pacificGround(off, off.regions[was[0].region!])).toBe(false);
    expect(now.map((h) => h.text)).toEqual(was.map((h) => h.text));
  });
});
