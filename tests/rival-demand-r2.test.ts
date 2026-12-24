// A rival's demand (release 2, Anything goes; its own switch `rival`, act `rivalrule`; built 24 December 2026 for the
// update after that Saturday's; its ship list row is on since the owner's pick "Let Japan demand land" of that day).
// The neighbour's demand asks a country about the player's size on a land border, so America and the Soviet Union in
// his hands were asked for nothing in ten first years of ten. With the switch on another great power at peace demands
// far ground of his: one that borders him, by land (Japan for North Sakhalin); one that borders him nowhere, by sea,
// for a harbour its admirals would dare to sail for and it has the men for (Japan for Attu). Here: it is off and inert
// until switched, and a saved rival claim reads as an ordinary one with it off; the deal for America and for the
// Soviet Union; the warning and the list, with
// "sail" for "march" and one division enough on an island with room for one; the three things that hold a rival by sea
// off (troops on the ground, a fleet beside its way, no landing force at its harbour once its notice has run) and what
// his list says of each; its staff brings that force to the harbour in the months of its notice; its war is for the
// ground it named and nowhere else, from the quay its staff picks for that shore; a landing that has not come off in a
// season ends in a peace for no ground; what his list and the peace table say once it has declared (the month it sails,
// the last month its army stands still, an offer withdrawn once it has taken more, a war in full for good from then on);
// nothing of it reads for a small country or at another stop of the dial; and the C++ rows name the one switch, on in
// the ship list.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { claimGuard, claimsMonth, moment } from '../src/campaign/claims';
import { addCorps, atWar, capture, createGame, removeCorps, setWar } from '../src/campaign/game';
import { HISTORY } from '../src/campaign/history';
import { whyNotLand } from '../src/campaign/navy';
import { SANDBOX, claimKeys, dealtClaim, dealtClaims, noScript, rivalMuster, rivalOn, rivalSet, setRival, type DealtClaim } from '../src/campaign/noscript';
import { PARLEY, claimAims, parleyAccept, parleyAsk, parleyCard, parleyMonth, parleyOffer, parleySettle, parleyTaken, rivalShut, setParley } from '../src/campaign/parley';
import { setNoscript } from '../src/campaign/sandbox';
import { dealClaim, demandOnPlayer, rivalComing, rivalGround } from '../src/campaign/sandclaims';
import { loadGame, saveGame } from '../src/campaign/save';
import { OPEN, opensOn, quayFor, seaBase, startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

interface Row { k: string; t: string; tip: string; tone?: number }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; save(): { text: string }; view(): { todo: Row[]; rival: boolean }; act(a: string): { ok: boolean; note: string }; r2Ship(acts: string[]): unknown; starts(): { level: number; depth: number }; start(o: object): unknown; endMonth(): unknown; page(id: string): { note: string } | null } }).TC;

const C = HISTORY.claims, R = SANDBOX.rival;

/** A grand campaign on the whole world at a stop of the dial with a great power the player's, the sandbox's switch on or off, Peace by asking on in Options, and the rival's switch as asked. */
function seated(nat = 'USA', rival = true, seed = 31, stop = 5, sand = true): Game {
  const g = startOpen(createGame(seed, nat));
  if (stop !== 3) g.flags.hist = stop;
  if (sand) setNoscript(g, true);
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  setParley(g, true);
  beginHuman(g);
  if (rival) setRival(g, true);
  return g;
}
const opening = (g: Game, n = 1): void => { for (let i = 0; i < n; i++) { g.turn++; claimsMonth(g); } };
/** A month's opening of a war: the claims' and the peace table's. */
const warMonth = (g: Game, n = 1): void => { for (let i = 0; i < n; i++) { g.turn++; claimsMonth(g); parleyMonth(g); } };
const cards = (g: Game, title: string): string[] => g.headlines.filter((h) => h.warn === title).map((h) => h.text);
const told = (g: Game): string[] => g.headlines.map((h) => h.text);
/** The row of his list that speaks of Japan's demand, as the 3D reads it. */
const row = (g: Game): Row | undefined => { TC.load(saveGame(g)); return TC.view().todo.find((r) => /^JAPAN |RIVAL/.test(r.t)); };
/** Japan's claim on the player as it stands. */
const japans = (g: Game): DealtClaim => dealtClaims(g).find((c) => c.nat === 'JAP' && c.on === g.human)!;
/** The openings up to the one Japan's dice send it (never more than a year and a half). */
function untilWar(g: Game, id: string): void { for (let k = 0; g.flags[`amb:go:${id}`] === undefined && k < 18; k++) opening(g); }
/** America's battle fleet in harbour beside the way to the Aleutians. */
function fleetNorth(g: Game): void {
  const f = g.fleets.find((x) => x.nat === 'USA' && x.name === 'Pacific Fleet')!, at = g.byName['Dutch Harbor'];
  f.base = at.id; f.port = at.name; f.home = at.seas[0]; f.zone = at.seas[0];
}
/** Japan's field army at home gone from its harbours: nobody it could put in a ship. */
function noForce(g: Game): void { for (const c of g.corps.filter((u) => u.nat === 'JAP' && !u.dead && !u.hold && u.kind !== 'fort' && !g.regions[u.reg]?.overseas)) removeCorps(g, c); }
/** A landing's force of Japan's at Kushiro, the harbour its staff gathers at for the Aleutians: what its army brings there in the months of its notice. */
function muster(g: Game): void { for (let i = 0; i < OPEN.descent.force; i++) addCorps(g, 'JAP', 'Northern Army', 'inf', 1, 'Kushiro', {}); }
/** Japan's corps at Kushiro that could sail. */
const atKushiro = (g: Game): number => g.byName['Kushiro'].units.filter((u) => u.nat === 'JAP' && !u.dead && !u.hold && u.kind !== 'fort' && u.kind !== 'eng').length;

describe('the switch (noscript.ts rivalSet, rivalOn)', () => {
  it('is off in a new campaign: America is asked for nothing, and switching it on and off again leaves the same campaign', () => {
    const g = seated('USA', false);
    expect(rivalSet(g)).toBe(false);
    opening(g, 3);
    expect(dealtClaims(g).filter((c) => c.on === 'USA')).toEqual([]);
    expect(Object.keys(g.flags).filter((k) => /^ns:c[rdq]:/.test(k))).toEqual([]);
    const before = saveGame(g);
    expect(setRival(g, true)).toBe(true);
    expect(rivalOn(g)).toBe(true);
    expect(setRival(g, false)).toBe(false);
    expect(saveGame(g)).toBe(before);
  }, 600000);

  it('a rival\'s claim in a save reads as an ordinary one with the switch off, which no gate lets through', () => {
    const g = seated();
    opening(g);
    const c = japans(g);
    expect(c).toMatchObject({ name: 'Attu', rival: true, lift: R.lift });
    setRival(g, false);
    const plain = dealtClaim(g, 'JAP')!;
    expect(plain).toMatchObject({ id: c.id, name: 'Attu' });
    expect(plain.rival).toBeUndefined();
    expect(plain.lift).toBeUndefined();
    expect(plain.shy).toBeUndefined();
    opening(g, 12);
    expect(g.flags[`amb:${c.id}`]).toBeUndefined();
    expect(g.flags[`amb:ask:${c.id}`]).toBeUndefined();
    expect(atWar(g, 'JAP', 'USA')).toBe(false);
    expect(demandOnPlayer(g)).toBeNull();
    expect(row(g)).toBeUndefined();
  }, 600000);

  it('the bridge switches it and says in plain words what it does; it reads only at Anything goes with nothing scripted', () => {
    const g = seated('USA', false);
    TC.load(saveGame(g));
    expect(TC.view().rival).toBe(false);
    expect(TC.act('rivalrule:on')).toMatchObject({ ok: true, note: R.says.on });
    expect(TC.view().rival).toBe(true);
    expect(TC.act('rivalrule:off')).toMatchObject({ ok: true, note: R.says.off });
    expect(TC.view().rival).toBe(false);
    for (const s of Object.values(R.says)) expect(s).not.toMatch(/rivalrule|\bflag|undefined|\u2014|\u2013/);
    // (at history's own stop, and at Anything goes with the sandbox's switch off, the rule is set and read by nobody)
    for (const [stop, sand] of [[3, true], [5, false]] as [number, boolean][]) {
      const h = seated('USA', true, 31, stop, sand);
      expect(rivalSet(h)).toBe(true);
      expect(noScript(h)).toBe(false);
      expect(rivalOn(h)).toBe(false);
      TC.load(saveGame(h));
      expect(TC.act('rivalrule:on')).toMatchObject({ ok: true, note: R.says.other });
      opening(h, 2);
      expect(Object.keys(h.flags).filter((k) => /^ns:c[rdq]:/.test(k))).toEqual([]);
    }
  }, 600000);
});

describe('America: a rival across the sea (sandclaims.ts rivalGround, crossings)', () => {
  it('Japan demands an island or a far harbour it would dare to sail for, and no other great power demands anything', () => {
    const g = seated();
    const far = rivalGround(g, 'USA');
    expect([...far.keys()]).toEqual(['JAP']);
    const { land, sea } = far.get('JAP')!;
    expect(land).toEqual([]);
    const names = sea.map((r) => r.name);
    for (const nm of ['Attu', 'Kiska', 'Adak', 'Dutch Harbor', 'Aparri', 'Legaspi']) expect(names, nm).toContain(nm);
    // (never a harbour of his own country's mainland, and none beside his battle fleet's base: its staff would not risk that crossing)
    for (const r of sea) expect(r.overseas || g.regions.filter((x) => x.owner === 'USA' && !x.overseas).every((x) => x.id !== r.id), r.name).toBe(true);
    for (const nm of ['Los Angeles', 'San Francisco', 'San Diego', 'Seattle']) expect(names, nm).not.toContain(nm);
    opening(g);
    const c = japans(g);
    expect(c).toMatchObject({ id: 'ns-JAP-USA-0', name: 'Attu', rival: true, lift: R.lift });
    expect(c.shy).toBeUndefined();
    const k = claimKeys('JAP');
    expect(g.flags[k.rival]).toBe(2);
    expect(g.flags[k.dare]).toBe(1);
    expect(g.regions[g.flags[k.quay] - 1].name).toBe('Kushiro');
    expect(dealtClaims(g).filter((x) => x.on === 'USA').map((x) => x.nat)).toEqual(['JAP']);
    // (the claim is dealt again like any other, and its rival's marks go with it)
    dealClaim(g, 'JAP', 1, 999);
    expect(g.flags[k.rival]).toBeUndefined();
    expect(g.flags[k.dare]).toBeUndefined();
    expect(g.flags[k.quay]).toBeUndefined();
  }, 600000);

  it('it warns him two months ahead that it may sail, and his list says what holds it off: one division on an island with room for one', () => {
    const g = seated();
    opening(g);
    const c = japans(g);
    opening(g, c.wakes - g.turn);
    expect(g.flags[`amb:${c.id}`]).toBe(c.wakes);
    const card = cards(g, 'A claim on your ground').pop()!;
    expect(card).toBe(`Japan presses its claim to Attu: it is held by a handful of troops. It wants the harbour. The United States is warned that it may sail. It will not sail for ${C.notice} months at least, and what it weighs is the troops you keep there. Your list says how many more would hold it off.`);
    expect(claimGuard(g, c)).toMatchObject({ more: 1, apart: { stand: 0, most: 0 } });
    const r = row(g)!;
    expect(r.t).toBe('JAPAN DEMANDS ATTU');
    expect(r.k).toBe(`goto:${g.byName['Attu'].id}`);
    expect(r.tip).toContain('Japan demands Attu and may sail for it from');
    expect(r.tip).toContain('It goes for Attu only while no division of yours stands there: your staff reckons 1 more division there would hold it off.');
    expect(demandOnPlayer(g)).toMatchObject({ nat: 'JAP', ground: 'Attu', state: 'pressing', rival: 'sea' });
    // (he brings it: the demand eases, and rests in its time)
    addCorps(g, 'USA', 'Aleutian Garrison', 'inf', 1, 'Attu', {});
    expect(moment(g, japans(g))).toBeNull();
    opening(g, C.lapse + 1);
    expect(atWar(g, 'JAP', 'USA')).toBe(false);
    expect(told(g)).toContain('Japan lets its claim to Attu rest for now.');
  }, 600000);

  it('on a harbour that is no such island it takes more than two divisions, as for any ground no front reaches', () => {
    const g = seated();
    opening(g);
    const k = claimKeys('JAP');
    g.flags[k.at] = g.byName['Dutch Harbor'].id;
    const c = japans(g);
    expect(c.name).toBe('Dutch Harbor');
    expect(claimGuard(g, c)).toMatchObject({ more: C.thin + 1, apart: { stand: 0, most: C.thin } });
  }, 600000);

  it('his battle fleet beside the way holds it off: its admirals will not risk the crossing, his list says so, and the demand rests', () => {
    // (there before its month comes: the demand is made on a card that says what holds it off, and never pressed)
    const g = seated();
    opening(g);
    const c = japans(g);
    fleetNorth(g);
    opening(g, c.wakes - g.turn);
    expect(g.flags[claimKeys('JAP').dare]).toBeUndefined();
    expect(japans(g).shy).toBe('sea');
    expect(moment(g, japans(g))).toBeNull();
    expect(cards(g, 'A rival demands your ground')).toEqual(['Japan demands Attu of you. It wants the harbour. It does not sail while your fleets and aircraft cover those waters as they do today: its admirals will not risk the crossing. Should they leave, what it weighs is the troops you keep at Attu.']);
    opening(g, 14);
    expect(g.flags[`amb:${c.id}`]).toBeUndefined();
    expect(atWar(g, 'JAP', 'USA')).toBe(false);
    // (sent there after its warning: the list says who holds it off and what would if they left, and the demand rests)
    const h = seated();
    opening(h);
    opening(h, japans(h).wakes - h.turn);
    expect(row(h)!.t).toBe('JAPAN DEMANDS ATTU');
    fleetNorth(h);
    opening(h);
    expect(japans(h).shy).toBe('sea');
    const r = row(h)!;
    expect(r.t).toBe('JAPAN IS HELD OFF AT ATTU');
    expect(r.tip).toContain('Japan still demands Attu, but its admirals will not risk the crossing while your fleets and aircraft cover those waters as they do.');
    expect(r.tip).toContain('Should they leave: it goes for Attu only while no division of yours stands there');
    expect(demandOnPlayer(h)).toMatchObject({ state: 'eased', shy: 'sea' });
    opening(h, C.lapse);
    expect(atWar(h, 'JAP', 'USA')).toBe(false);
    expect(told(h)).toContain('Japan lets its claim to Attu rest for now.');
    expect(row(h)).toBeUndefined();
  }, 600000);

  it('once its notice has run it sails only with a landing force at its harbour: without one his list says it is not ready, and the demand waits', () => {
    const g = seated();
    opening(g);
    const c = japans(g), k = claimKeys('JAP');
    // (the harbour its staff would gather at for Attu, asked as it would be at war, and kept for its staff)
    const w = loadGame(saveGame(g))!;
    setWar(w, 'JAP', 'USA');
    expect(quayFor(w, 'JAP', [w.byName['Attu']])!.name).toBe('Kushiro');
    expect(g.flags[k.quay]).toBe(g.byName['Kushiro'].id + 1);
    expect(rivalMuster(g, 'JAP')).toBeNull();
    opening(g, c.wakes - g.turn);
    expect(g.flags[`amb:${c.id}`]).toBe(c.wakes);
    expect(rivalMuster(g, 'JAP')!.name).toBe('Kushiro');
    // (its northern corps gone, as after a war of its own elsewhere: through its notice the demand stands as it was)
    noForce(g);
    opening(g, C.notice - 1);
    expect(g.flags[k.dare]).toBe(1);
    expect(row(g)!.t).toBe('JAPAN DEMANDS ATTU');
    // (the notice has run and nobody stands at Kushiro: it does not declare, whatever its dice say)
    opening(g);
    expect(atKushiro(g)).toBe(0);
    expect(g.flags[k.dare]).toBe(2);
    expect(japans(g).shy).toBe('men');
    expect(moment(g, japans(g))).toBeNull();
    const r = row(g)!;
    expect(r.t).toBe('JAPAN IS NOT READY TO SAIL');
    expect(r.tip).toContain('Japan still demands Attu, but it has no landing force at the harbour it would sail from.');
    expect(r.tip).toContain('Should it bring one up: it goes for Attu only while no division of yours stands there');
    expect(demandOnPlayer(g)).toMatchObject({ state: 'eased', shy: 'men' });
    opening(g, 2);
    expect(g.flags[`amb:go:${c.id}`]).toBeUndefined();
    expect(atWar(g, 'JAP', 'USA')).toBe(false);
    // (three corps brought to Kushiro: it is ready again, gives its notice afresh, and goes when its dice say)
    muster(g);
    opening(g);
    expect(g.flags[k.dare]).toBe(1);
    expect(japans(g).shy).toBeUndefined();
    expect(cards(g, 'A claim on your ground').pop()).toContain('Japan presses its demand for Attu again');
    untilWar(g, c.id);
    expect(atWar(g, 'JAP', 'USA')).toBe(true);
    // (left alone, the demand that is not ready rests like any other)
    const h = seated();
    opening(h);
    opening(h, japans(h).wakes - h.turn);
    noForce(h);
    opening(h, C.notice + C.lapse);
    expect(atWar(h, 'JAP', 'USA')).toBe(false);
    expect(told(h)).toContain('Japan lets its claim to Attu rest for now.');
    expect(rivalMuster(h, 'JAP')).toBeNull();
  }, 600000);

  it('its staff brings that force to the harbour in the months of its notice, declares with it there, and lands on the ground it named', () => {
    const door = TC.starts();
    TC.start({ human: 'USA', view: 'grand', seed: 31, world: true, level: door.level, depth: door.depth, history: 5 });
    TC.r2Ship(['noscriptrule', 'parleyrule', 'rivalrule']);
    const now = (): Game => loadGame(TC.save().text)!;
    let g = now();
    expect(noScript(g) && rivalOn(g)).toBe(true);
    const seen: string[] = [];
    let warned = 0, war = 0, fell = 0;
    for (let m = 0; m < 14 && !fell; m++) {
      TC.endMonth();
      g = now();
      const c = japans(g);
      if (!c) continue;
      if (!warned && g.flags[`amb:${c.id}`] !== undefined) warned = g.flags[`amb:${c.id}`];
      if (!war && g.flags[`amb:go:${c.id}`] !== undefined) war = g.flags[`amb:go:${c.id}`];
      if (g.byName[c.name].ctrl === 'JAP') fell = g.turn;
      seen.push(`t${g.turn} ${c.name} warned ${warned} war ${war} at Kushiro ${atKushiro(g)} holder ${g.byName[c.name].ctrl}`);
    }
    expect(warned, seen.join(' | ')).toBeGreaterThan(0);
    expect(war - warned, seen.join(' | ')).toBeGreaterThanOrEqual(C.notice);
    expect(fell, seen.join(' | ')).toBeGreaterThan(0);
    expect(fell - war, seen.join(' | ')).toBeLessThanOrEqual(1);
    // (no other ground of his is touched)
    expect(g.regions.filter((r) => r.owner === 'USA' && r.ctrl === 'JAP').map((r) => r.name)).toEqual([japans(g).name]);
  }, 1200000);
});

describe('its war is for the ground it named (parley.ts rivalShut)', () => {
  it('its staff looks at no other harbour of his, lands nowhere else, and gathers at the quay for that shore; not with the switch off, nor once it fights somebody else', () => {
    const g = seated();
    opening(g);
    const c = japans(g);
    muster(g);
    untilWar(g, c.id);
    expect(atWar(g, 'JAP', 'USA')).toBe(true);
    expect(g.turn - g.flags[`amb:${c.id}`]).toBeGreaterThanOrEqual(C.notice);
    expect(claimAims(g, 'JAP')).toEqual(['Attu']);
    const attu = g.byName['Attu'];
    expect(rivalShut(g, 'JAP', attu)).toBe(false);
    expect(opensOn(g, 'JAP', attu)).toBe(true);
    for (const nm of ['Kiska', 'Dutch Harbor', 'Guam', 'Pearl Harbor']) {
      expect(rivalShut(g, 'JAP', g.byName[nm]), nm).toBe(true);
      expect(opensOn(g, 'JAP', g.byName[nm]), nm).toBe(false);
    }
    const men = g.corps.filter((u) => u.nat === 'JAP' && !u.dead && !u.hold && u.kind === 'inf').slice(0, 1);
    expect(whyNotLand(g, men, g.byName['Kiska'])).toBe('Japan came for the ground it named, and lands nowhere else this month.');
    expect(seaBase(g, 'JAP')!.name).toBe('Kushiro');
    // (the switch off: the same war is fought in full, as it was before the rule)
    const off = loadGame(saveGame(g))!;
    setRival(off, false);
    expect(rivalShut(off, 'JAP', off.byName['Kiska'])).toBe(false);
    expect(opensOn(off, 'JAP', off.byName['Kiska'])).toBe(true);
    expect(whyNotLand(off, off.corps.filter((u) => u.nat === 'JAP' && !u.dead && !u.hold && u.kind === 'inf').slice(0, 1), off.byName['Kiska'])).not.toBe('Japan came for the ground it named, and lands nowhere else this month.');
    // (another war beside this one: it fights him in full)
    setWar(g, 'JAP', 'CHN');
    expect(claimAims(g, 'JAP')).toBeNull();
    expect(rivalShut(g, 'JAP', g.byName['Kiska'])).toBe(false);
  }, 600000);

  it('a landing that has not come off in a season ends in an offer of peace for no ground; a neighbour\'s march still takes a year', () => {
    const g = seated();
    opening(g);
    const c = japans(g);
    muster(g);
    untilWar(g, c.id);
    expect(atWar(g, 'JAP', 'USA')).toBe(true);
    expect(R.tired).toBeLessThan(PARLEY.sand.tired);
    warMonth(g, R.tired - 1);
    expect(parleySettle(g, 'JAP')).toBeNull();
    expect(parleyOffer(g, 'JAP')).toBe(false);
    warMonth(g);
    expect(parleySettle(g, 'JAP')).toMatchObject({ kind: 'tired', id: c.id });
    expect(parleyOffer(g, 'JAP')).toBe(true);
    expect(told(g).some((t) => t.includes('its march for Attu has come to nothing, and it asks for no ground'))).toBe(true);
    // (with the switch off that war waits the year any claim's war waits)
    const off = seated();
    opening(off);
    muster(off);
    untilWar(off, japans(off).id);
    expect(atWar(off, 'JAP', 'USA')).toBe(true);
    setRival(off, false);
    warMonth(off, R.tired);
    expect(parleySettle(off, 'JAP')).toBeNull();
  }, 600000);
});

describe('once it has declared: his list and the peace table (played by hand on 24 December 2026)', () => {
  /** Japan at war with America for Attu, its landing force at Kushiro and nobody ashore yet. */
  function sailed(): { g: Game; c: DealtClaim } {
    const g = seated();
    opening(g);
    const c = japans(g);
    muster(g);
    untilWar(g, c.id);
    expect(atWar(g, 'JAP', 'USA')).toBe(true);
    return { g, c };
  }
  /** A place changes hands; where Japan takes it, a corps of its own stands on it. */
  function fallen(g: Game, name: string, by = 'JAP'): void {
    const r = g.byName[name];
    for (const u of [...r.units, ...(r.garr ?? [])]) if (u.nat !== by) removeCorps(g, u);
    capture(g, r, by);
    if (by === 'JAP') addCorps(g, 'JAP', 'Northern Army', 'inf', 1, name, {});
  }
  const stand = PARLEY.sand.stand;

  it('the month it is at war for the ground and has not landed, his list says so in red, and what would still hold it', () => {
    const { g, c } = sailed();
    expect(rivalComing(g)).toMatchObject({ id: c.id, nat: 'JAP', ground: 'Attu', rival: 'sea', state: 'pressing' });
    expect(row(g)).toEqual({
      k: `goto:${g.byName['Attu'].id}`, tone: 2, t: 'JAPAN SAILS FOR ATTU',
      tip: 'Japan is at war with you for Attu and may land there any day. Your staff reckons 1 more division there would still hold it off, sent this month. While it fights you alone it lands nowhere else of yours. A press shows you Attu.',
    });
    // (a division sent there in that month)
    const held = loadGame(saveGame(g))!;
    addCorps(held, 'USA', 'Alaska Command', 'inf', 1, 'Attu', {});
    expect(row(held)!.tip).toBe('Japan is at war with you for Attu and may land there any day. Your staff reckons Attu is held strongly enough as it stands. While it fights you alone it lands nowhere else of yours. A press shows you Attu.');
    // (nothing with the switch off, nothing once it fights somebody else too, and nothing once it holds the ground: the offer's row then)
    const off = loadGame(saveGame(g))!;
    setRival(off, false);
    expect(rivalComing(off)).toBeNull();
    expect(row(off)).toBeUndefined();
    const wide = loadGame(saveGame(g))!;
    setWar(wide, 'JAP', 'CHN');
    expect(rivalComing(wide)).toBeNull();
    fallen(g, 'Attu');
    expect(rivalComing(g)).toBeNull();
    parleyTaken(g, 'JAP');
    expect(row(g)).toMatchObject({ k: 'page:peace', t: 'JAPAN OFFERS PEACE' });
  }, 600000);

  it('by land the same row says "marches"', () => {
    const g = seated('SOV');
    opening(g);
    const c = japans(g);
    for (let k = 0; g.flags[`amb:go:${c.id}`] === undefined && k < 24; k++) opening(g);
    expect(atWar(g, 'JAP', 'SOV')).toBe(true);
    expect(row(g)).toMatchObject({
      tone: 2, t: 'JAPAN MARCHES ON NORTH SAKHALIN',
      tip: 'Japan is at war with you for North Sakhalin and marches on it now. Your staff reckons 3 more divisions there would still hold it off, sent this month. While it fights you alone it attacks nowhere else of yours. A press shows you North Sakhalin.',
    });
  }, 600000);

  it('the last month its army stands still, and from then on, the offer\'s row is red and says what comes and what it can reach', () => {
    const { g } = sailed();
    fallen(g, 'Attu');
    parleyTaken(g, 'JAP');
    expect(parleyOffer(g, 'JAP')).toBe(true);
    expect(g.headlines[g.headlines.length - 1].text).toBe('Japan offers you peace: it keeps Attu, the ground it demanded, and gives back everything else it has taken. What you have taken from it goes back too. The offer stands while it holds Attu and nothing more of yours. Open PEACE TALKS to accept it. Its army goes no further for now: PEACE TALKS says for how long.');
    const stands = 'Japan has offered you peace. The offer stands while it holds Attu and nothing more of yours.';
    // (while it still stands for more than this month: as before, and the row is plain)
    for (let left = stand - 1; left > 0; left--) {
      const card = parleyCard(g, 'JAP')!;
      expect(card.urgent).toBeUndefined();
      expect(card.offered).toBe(`${stands} Its army goes no further this month or the next${left > 1 ? ` ${left}` : ''}.`);
      expect(row(g)!.tone).toBeUndefined();
      warMonth(g);
    }
    // (the last month it stands)
    expect(claimAims(g, 'JAP')).toEqual([]);
    let card = parleyCard(g, 'JAP')!;
    expect(card.urgent).toBe(true);
    const m = /^(.*) Its army goes no further this month\. From next month it fights the war in full and can reach (.+), the nearest to Attu, and (.+), (.+), (.+) and (\d+) more\. Once it has taken more of yours it no longer signs for Attu alone\.$/.exec(card.offered);
    expect(m, card.offered).not.toBeNull();
    expect(m![1]).toBe(stands);
    // (what the map shows: harbours of his within a landing's range of a harbour Japan holds. First the one nearest the
    // island it has taken, on the same sea as Attu, which is where the war played by hand went first; then the three worth most)
    expect(g.byName[m![2]], m![2]).toMatchObject({ ctrl: 'USA', overseas: true });
    expect(g.byName[m![2]].seas.some((z) => g.byName['Attu'].seas.includes(z))).toBe(true);
    for (const nm of m!.slice(3, 6)) expect(g.byName[nm], nm).toMatchObject({ ctrl: 'USA' });
    expect(m!.slice(3, 6)).toContain('Pearl Harbor');
    expect(m!.slice(3, 6)).not.toContain(m![2]);
    expect(Number(m![6])).toBeGreaterThan(3);
    // (a neighbour's warning, and this one with the switch off, names the largest only, as it did)
    const plain = loadGame(saveGame(g))!;
    setRival(plain, false);
    expect(parleyCard(plain, 'JAP')!.offered).toMatch(/can reach [^,]+, [^,]+, [^,]+ and \d+ more\.$/);
    expect(row(g)).toMatchObject({ k: 'page:peace', t: 'JAPAN OFFERS PEACE', tone: 2, tip: card.tips!.chip });
    expect(card.tips!.chip).toContain('From next month it fights the war in full and can reach');
    // (and once it stands no longer)
    warMonth(g);
    expect(claimAims(g, 'JAP')).toBeNull();
    card = parleyCard(g, 'JAP')!;
    expect(card.urgent).toBe(true);
    expect(card.offered).toMatch(/ Its army no longer waits for your answer\. It fights the war in full now and can reach .+ and \d+ more\. Once it has taken more of yours it no longer signs for Attu alone\.$/);
    expect(row(g)!.tone).toBe(2);
    expect(card.lines.join(' ')).not.toMatch(/undefined|NaN|\{|\}|\bJAP\b|\bUSA\b/);
  }, 600000);

  it('once it has taken more than it demanded it no longer signs for that ground alone, until that is all it holds again', () => {
    const { g, c } = sailed();
    fallen(g, 'Attu');
    parleyTaken(g, 'JAP');
    warMonth(g, stand);
    expect(claimAims(g, 'JAP')).toBeNull();
    expect(parleySettle(g, 'JAP')).toMatchObject({ kind: 'claim', id: c.id });
    // (it takes Kiska: reached for before its month is out, the offer is gone there and then, with its news)
    const quick = loadGame(saveGame(g))!;
    fallen(quick, 'Kiska');
    expect(parleyAccept(quick, 'JAP')).toEqual({ ok: false, said: 'Japan withdraws its offer of peace: it has taken Kiska as well, and no longer signs for Attu alone.' });
    expect(atWar(quick, 'JAP', 'USA')).toBe(true);
    // (and as its own month ends it is withdrawn, so no offer stands on his list that it would not sign)
    fallen(g, 'Kiska');
    expect(parleySettle(g, 'JAP')).toBeNull();
    const before = g.headlines.length;
    parleyTaken(g, 'JAP');
    expect(parleyOffer(g, 'JAP')).toBe(false);
    expect(g.headlines.length).toBe(before + 1);
    expect(g.headlines[before]).toMatchObject({ head: 'Japan withdraws its offer', text: 'Japan withdraws its offer of peace: it has taken Kiska as well, and no longer signs for Attu alone.', nat: 'JAP' });
    parleyTaken(g, 'JAP');
    expect(g.headlines.length).toBe(before + 1);
    expect(row(g)).toBeUndefined();
    expect(parleyAsk(g, 'JAP').ok).toBe(false);
    expect(atWar(g, 'JAP', 'USA')).toBe(true);
    const lines = parleyCard(g, 'JAP')!.lines.join(' ');
    expect(lines).toContain('Japan will not talk yet.');
    expect(lines).toContain('Taking back what you have lost would count: Attu (1), Kiska (1).');
    warMonth(g);
    expect(parleyOffer(g, 'JAP')).toBe(false);
    // (a neighbour's claim, and this one with the switch off, is signed for whatever else it holds: a small country's way out stays)
    const off = loadGame(saveGame(g))!;
    setRival(off, false);
    expect(parleySettle(off, 'JAP')).toMatchObject({ kind: 'claim', id: c.id });
    // (he takes Kiska back: Attu is all it holds of his again, and it offers again as the month opens)
    fallen(g, 'Kiska', 'USA');
    expect(parleySettle(g, 'JAP')).toMatchObject({ kind: 'claim', id: c.id });
    warMonth(g);
    expect(parleyOffer(g, 'JAP')).toBe(true);
    expect(g.headlines[g.headlines.length - 1].head).toBe('Japan offers peace');
    const said = parleyAccept(g, 'JAP');
    expect(said.ok).toBe(true);
    expect(atWar(g, 'JAP', 'USA')).toBe(false);
    expect(g.byName['Attu']).toMatchObject({ owner: 'JAP', ctrl: 'JAP' });
    expect(g.byName['Kiska']).toMatchObject({ owner: 'USA', ctrl: 'USA' });
  }, 600000);

  it('a rival that has once held more than it named fights the war in full for good: taking that ground back does not bind it again', () => {
    const { g } = sailed();
    fallen(g, 'Attu');
    parleyTaken(g, 'JAP');
    warMonth(g, stand);
    expect(claimAims(g, 'JAP')).toBeNull();
    expect(g.flags['parley:full:USA:JAP']).toBeUndefined();
    // (he takes Attu back before it has taken anything more: the war is still for Attu, and it comes for that alone again)
    const early = loadGame(saveGame(g))!;
    fallen(early, 'Attu', 'USA');
    warMonth(early);
    expect(claimAims(early, 'JAP')).toEqual(['Attu']);
    expect(rivalShut(early, 'JAP', early.byName['Dutch Harbor'])).toBe(true);
    expect(row(early)).toMatchObject({ t: 'JAPAN SAILS FOR ATTU', tone: 2 });
    expect(early.flags['parley:full:USA:JAP']).toBeUndefined();
    // (with the switch off nothing is marked, whatever it takes)
    const off = loadGame(saveGame(g))!;
    setRival(off, false);
    fallen(off, 'Kiska');
    parleyTaken(off, 'JAP');
    warMonth(off);
    expect(off.flags['parley:full:USA:JAP']).toBeUndefined();
    // (it takes Kiska: marked as its own month ends)
    fallen(g, 'Kiska');
    parleyTaken(g, 'JAP');
    expect(g.flags['parley:full:USA:JAP']).toBe(g.turn);
    // (played by hand that December: he takes Attu back in the middle of that war. Its army does not stand still again,
    // its ships are bound to no one shore, and no row says it sails for Attu alone)
    fallen(g, 'Attu', 'USA');
    warMonth(g);
    expect(claimAims(g, 'JAP')).toBeNull();
    expect(rivalShut(g, 'JAP', g.byName['Dutch Harbor'])).toBe(false);
    expect(rivalComing(g)).toBeNull();
    expect(row(g)).toBeUndefined();
    // (nor when he has taken back all it took)
    fallen(g, 'Kiska', 'USA');
    warMonth(g);
    expect(claimAims(g, 'JAP')).toBeNull();
    expect(rivalShut(g, 'JAP', g.byName['Dutch Harbor'])).toBe(false);
    // (with nothing of his in its hands and its war a season old it signs for no ground, as a landing that never came off does)
    warMonth(g, R.tired);
    expect(parleySettle(g, 'JAP')).toMatchObject({ kind: 'tired' });
    expect(parleyOffer(g, 'JAP')).toBe(true);
    expect(parleyAccept(g, 'JAP').ok).toBe(true);
    expect(atWar(g, 'JAP', 'USA')).toBe(false);
    // (the mark is struck with the war)
    expect(g.flags['parley:full:USA:JAP']).toBeUndefined();
    expect(g.byName['Attu']).toMatchObject({ owner: 'USA', ctrl: 'USA' });
  }, 600000);

  it('PEACE TALKS says how a rival signs, in its own numbers, and only with the switch on', () => {
    const { g } = sailed();
    TC.load(saveGame(g));
    const note = TC.page('peace')!.note;
    expect(note).toContain(`for no ground at all once its war is ${PARLEY.sand.tired} months old and it holds nothing of yours`);
    expect(note).toContain(`A great power that demanded ground of yours signs the same way, with two differences. One that came by sea signs for no ground once its war is ${R.tired} months old and it holds nothing of yours. And once it holds more of yours than it demanded, it no longer signs for that ground alone, nor stops for it again: the war then ends as any other does.`);
    expect(note).not.toMatch(/undefined|NaN|\{|\}/);
    setRival(g, false);
    TC.load(saveGame(g));
    expect(TC.page('peace')!.note).not.toContain('A great power that demanded ground of yours');
  }, 600000);
});

describe('the Soviet Union: a rival on its border', () => {
  it('Japan demands North Sakhalin and comes by land: the same warning with "march", three divisions hold it off, and no ship is named', () => {
    const g = seated('SOV');
    const far = rivalGround(g, 'SOV');
    expect([...far.keys()]).toEqual(['JAP']);
    expect(far.get('JAP')!.sea).toEqual([]);
    expect(far.get('JAP')!.land.map((r) => r.name).sort()).toEqual(['North Sakhalin', 'Vladivostok']);
    opening(g);
    const c = japans(g);
    expect(c).toMatchObject({ name: 'North Sakhalin', rival: true });
    expect(c.lift).toBeUndefined();
    expect(c.shy).toBeUndefined();
    expect(g.flags[claimKeys('JAP').rival]).toBe(1);
    expect(g.flags[claimKeys('JAP').dare]).toBeUndefined();
    opening(g, c.wakes - g.turn);
    expect(cards(g, 'A claim on your ground').pop()).toContain('The Soviet Union is warned that it may march. It will not march for 2 months at least');
    const r = row(g)!;
    expect(r.t).toBe('JAPAN DEMANDS NORTH SAKHALIN');
    expect(r.tip).toContain('Japan demands North Sakhalin and may march for it from');
    expect(r.tip).toContain(`It goes for North Sakhalin only while no more than ${C.thin} divisions stand there: your staff reckons ${C.thin + 1} more divisions there would hold it off.`);
    expect(demandOnPlayer(g)).toMatchObject({ rival: 'land' });
    addCorps(g, 'SOV', 'Sakhalin Corps', 'inf', C.thin + 1, 'North Sakhalin', {});
    expect(moment(g, japans(g))).toBeNull();
    // (the list keeps the place in its title, though "IS" no longer fits beside so long a name)
    opening(g);
    expect(row(g)!.t).toBe('JAPAN HELD OFF AT NORTH SAKHALIN');
  }, 600000);
});

describe('where none of it reads', () => {
  it('a small country\'s first months are the same with the switch on as with it off', () => {
    const a = seated('BOL', false, 17), b = seated('BOL', true, 17);
    opening(a, 6);
    opening(b, 6);
    expect(rivalGround(b, 'BOL').size).toBe(0);
    expect(Object.keys(b.flags).filter((k) => /^ns:c[rdq]:/.test(k))).toEqual([]);
    delete b.flags.rival;
    expect(saveGame(b)).toBe(saveGame(a));
  }, 600000);
});

describe('the C++ rows', () => {
  it('the Options row, the picture\'s field and the ship list name the same switch, and it ships ON by the owner\'s pick', () => {
    const src = (p: string): string => (readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string);
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp'), cv = src('Campaign/CampaignView.h'), sh = src('Campaign/CampaignOptionShelves.h');
    expect(ship).toMatch(/\{ TEXT\("rival"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("rivalrule"\), true, TEXT\("A rival's demand .*ON since 24 Dec 2026, the owner's pick on a card \(\\"Let Japan demand land\\"\).*the C\+\+ rows NOT COMPILED.*"\), false \},/);
    expect(ship.match(/TEXT\("rivalrule"\)/g)!.length).toBe(1);
    expect(pc).toContain('Add(TEXT("rivalrule"), TEXT("A rival\'s demand")');
    expect(pc).toContain('Now.bRival ? TEXT("ON") : TEXT("OFF"), Now.bRival);');
    expect(pc).toContain('Id == TEXT("rivalrule") ? Now.bRival');
    expect(pc).toContain('|| Id == TEXT("rivalrule")');
    expect(cs).toContain('TryGetBoolField(TEXT("rival"), Out.bRival)');
    expect(cv).toContain('bool bRival = false;');
    expect(sh).toContain('{ TEXT("rivalrule"), TEXT("rivals") }');
  });

  it('the bridge\'s list switches it only when it is named', () => {
    const g = seated('USA', false);
    TC.load(saveGame(g));
    TC.r2Ship(['noscriptrule']);
    expect(TC.view().rival).toBe(false);
    TC.r2Ship(['noscriptrule', 'rivalrule']);
    expect(TC.view().rival).toBe(true);
  }, 600000);
});
