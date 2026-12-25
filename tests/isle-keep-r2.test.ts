// Taken islands keep a guard (release 2; the Pacific thread, 25 December 2026). src/campaign/islekeep.ts (the switch
// and its words) and heldisles.ts (the reckoning), read by a computer staff's ships in ai.ts hop, behind the switch
// g.flags.islekeep, on as shipped by the owner's pick of 25 December 2026.
//
// The gate. Off, a staff's ships take whoever stands ready on an island for the next landing and leave its base
// command of about 1,000 men. On, they take nobody from an island its side took in this war beyond what leaves a guard
// the enemy must stop for: the strongest wave he has standing in one harbour his ships take a landing's force from,
// within a landing's reach, as the holder's staff reckons it and no more than the island has room for, times the share
// at which that wave would not have the odds a staff asks of its own landings; and an island of its own short of that
// guard is relieved first, by the weakest free corps the ships can bring that month that makes it up. The scene is the
// Mac's saved war of the three Pacific rules (September 1943, America seated, Tools/pacific_run/saves). What it does
// to whole wars is measured outside the suite (the ship list row tells it).
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';
import { hop, hopWatch } from '../src/campaign/ai';
import { addCorps, atWar } from '../src/campaign/game';
import { guardAsked, keptBack, shortIsles, takenIsle, waveFeared } from '../src/campaign/heldisles';
import { islandOf } from '../src/campaign/islands';
import { isleKeepHelp, isleKeepOn, setIsleKeep } from '../src/campaign/islekeep';
import { leavesHome, mayLeave } from '../src/campaign/middleeast';
import { NAVY, canShip, liftLeft } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { characterOf, descentAsks } from '../src/campaign/staff';
import { staffEye } from '../src/campaign/staffknows';
import type { Corps, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

// eslint-disable-next-line @typescript-eslint/no-explicit-any
type Any = any;
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
const SAVE = gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/pacific_run/saves/usa-1943-09-fleet-front.json.gz', import.meta.url))).toString();
/** The saved war, America seated, September 1943, with the switch as asked. */
function war(on: boolean): Game {
  TC().load(SAVE);
  const g = loadGame(TC().save().text)!;
  expect(setIsleKeep(g, on)).toBe(true);
  return g;
}
const place = (g: Game, name: string): Region => g.regions[g.byName[name].id];
const eyeOf = (g: Game, nat: string) => staffEye(g, nat, characterOf(g, nat));
const size = (c: Corps): number => c.divs * c.str;
const corps = (g: Game, at: string, name: RegExp): Corps => place(g, at).units.find((u) => !u.dead && name.test(u.name))!;
/** Whole divisions of a country set down in a harbour, as its transports leave them there (scenes only). */
function land(g: Game, at: string, nat: string, n: number): void {
  const r = place(g, at), like = g.corps.find((c) => c.nat === nat && !c.dead && c.kind === 'inf' && !c.stay && c.town === undefined)!;
  for (let i = 0; i < n; i++) r.units.push({ ...like, id: 99100 + i, reg: r.id, divs: 1, str: 1, full: undefined, hold: false });
}
/** What a staff's ships did in its month of landings, as the harness is told. */
function sails(g: Game, nat: string): string[] {
  const told: string[] = [];
  hopWatch.tell = (e) => { if (e.kind !== 'aim') told.push(`${e.kind} ${e.to.name} from ${e.from.name}: ${e.force.map((c) => c.name).join(', ')}${e.why ? ` (${e.why})` : ''}`); };
  try { hop(g, nat, null); } finally { hopWatch.tell = null; }
  return told;
}

describe('the switch', () => {
  it('the act turns it on and off in any month and says what it does; it keeps nothing but its flag', () => {
    TC().start({ human: 'SOV', view: 'grand', seed: 3, world: true });
    expect(TC().view().islekeep).toBe(false);
    expect(TC().act('islekeeprule:on').note).toMatch(/stays on an island it has taken until the men left there could stop the strongest landing/);
    expect(TC().view().islekeep).toBe(true);
    expect(TC().act('islekeeprule:off').note).toMatch(/switched off: a landing force sails on at once/);
    expect(TC().view().islekeep).toBe(false);
    const g = war(false), before = Object.keys(g.flags).sort();
    setIsleKeep(g, true);
    expect(isleKeepOn(g)).toBe(true);
    expect(isleKeepHelp(g)).toMatch(/^Taken islands keep a guard: a computer country's landing force stays/);
    expect(Object.keys(g.flags).sort().filter((k) => !before.includes(k))).toEqual(['islekeep']);
    setIsleKeep(g, false);
    expect(Object.keys(g.flags).sort()).toEqual(before);
  }, 300000);

  it('has its row in the ship list, ON by the owner\'s pick, and its place on the Options shelf of the computer countries', () => {
    const SRC = '../unreal/TheaterCommand/Source/TheaterCommand/';
    expect(read(`${SRC}Release2Ship.cpp`)).toContain('{ TEXT("islekeep"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("islekeeprule"), true, TEXT("ON for the update after 26 December, by the owner\'s pick of 25 December 2026');
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("islekeeprule"), TEXT("rivals") }');
    expect(read(`${SRC}Campaign/CampaignPlayerController.cpp`)).toContain('Add(TEXT("islekeeprule"), TEXT("Taken islands keep a guard")');
  });

  it('off, nothing is asked, nobody is kept, and the ships\' month is the same to the letter', () => {
    const g = war(false);
    for (const r of g.regions) expect(guardAsked(g, 'JAP', r, eyeOf(g, 'JAP'))).toBe(0);
    expect(shortIsles(g, 'JAP', eyeOf(g, 'JAP'))).toEqual([]);
    const kwajalein = place(g, 'Kwajalein');
    expect(keptBack(g, 'JAP', kwajalein, kwajalein.units, eyeOf(g, 'JAP')).size).toBe(0);
    const h = war(true);
    setIsleKeep(h, false);
    const told = sails(g, 'JAP');
    expect(sails(h, 'JAP')).toEqual(told);
    expect(told.some((t) => /guard|relief/.test(t))).toBe(false);
    expect(saveGame(h)).toBe(saveGame(g));
  }, 300000);
});

describe('the guard an island asks for', () => {
  it('is the strongest wave the enemy has within a landing\'s reach, at the share his own staff would not land against', () => {
    const g = war(true), eye = eyeOf(g, 'JAP'), D = descentAsks()!;
    const share = NAVY.landing.assault / D.odds;
    expect(share).toBeCloseTo(0.4, 6);
    const guam = place(g, 'Guam');
    expect(takenIsle(g, 'JAP', guam)).toBe(true);
    const wave = waveFeared(g, 'JAP', guam, eye);
    expect(wave).toBeGreaterThan(1);
    expect(guardAsked(g, 'JAP', guam, eye)).toBeCloseTo(wave * share, 9);
    // (no more men than the island has room for: an atoll takes one division's worth, whatever stands in reach)
    const wake = place(g, 'Wake');
    expect(islandOf(g, wake)!.room).toBe(1);
    expect(waveFeared(g, 'JAP', wake, eye)).toBe(1);
    expect(guardAsked(g, 'JAP', wake, eye)).toBeCloseTo(0.4, 9);
    expect(islandOf(g, guam)!.room).toBe(2);
    expect(wave).toBeLessThanOrEqual(2);
  }, 300000);

  it('reckons only with a harbour a landing sails from: none with a front of its own by land', () => {
    const g = war(true), jolo = place(g, 'Jolo'), quiet = waveFeared(g, 'JAP', jolo, eyeOf(g, 'JAP'));
    expect(quiet).toBeLessThan(0.5);
    // (three American divisions on Celebes with no enemy next door: Jolo across the water must reckon with them)
    land(g, 'Kendari', 'USA', 3);
    expect(place(g, 'Kendari').nb.some((j) => atWar(g, 'USA', g.regions[j].ctrl))).toBe(false);
    expect(waveFeared(g, 'JAP', jolo, eyeOf(g, 'JAP'))).toBeGreaterThan(2);
    // (the same three at Davao, where the Japanese at Del Monte face them by land: they are that front's, and Jolo
    // asks for nobody more)
    const h = war(true), davao = place(h, 'Davao');
    land(h, 'Davao', 'USA', 3);
    expect(davao.nb.filter((j) => atWar(h, 'USA', h.regions[j].ctrl)).map((j) => h.regions[j].name)).toEqual(['Del Monte']);
    expect(waveFeared(h, 'JAP', place(h, 'Jolo'), eyeOf(h, 'JAP'))).toBeCloseTo(quiet, 9);
    // (that front gone, they are a landing's force again)
    place(h, 'Del Monte').ctrl = 'USA';
    expect(waveFeared(h, 'JAP', place(h, 'Jolo'), eyeOf(h, 'JAP'))).toBeGreaterThan(2);
  }, 300000);

  it('reckons from a computer country\'s homeland with no more corps than its floor at home lets sail; a player sends whom he likes', () => {
    const g = war(true), saipan = place(g, 'Saipan'), eye = eyeOf(g, 'UK');
    expect(takenIsle(g, 'UK', saipan)).toBe(true);
    // (Japan guards its home, the rule of the three: of eighteen divisions in its home harbours none may leave)
    let home = 0;
    for (const p of g.regions) if (p.ctrl === 'JAP' && p.port && leavesHome(g, 'JAP', p)) for (const u of p.units) if (!u.dead && u.nat === 'JAP') home += size(u);
    expect(home).toBeGreaterThan(15);
    expect(mayLeave(g, 'JAP')).toBe(0);
    expect(waveFeared(g, 'UK', saipan, eye)).toBeLessThan(0.5);
    // (a player in Japan's seat keeps no floor: the whole of Saipan's room is feared)
    g.human = 'JAP';
    expect(islandOf(g, saipan)!.room).toBe(2);
    expect(waveFeared(g, 'UK', saipan, eye)).toBe(2);
  }, 300000);

  it('is nothing on an island never lost, on ground that is no island, and where no enemy has ships to land with', () => {
    const g = war(true), eye = eyeOf(g, 'JAP');
    const own = g.regions.filter((r) => r.ctrl === 'JAP' && r.owner === 'JAP' && !r.prev && !!islandOf(g, r) && r.seas.length > 0);
    expect(own.length).toBeGreaterThan(0);
    for (const r of own) { expect(takenIsle(g, 'JAP', r)).toBe(false); expect(guardAsked(g, 'JAP', r, eye)).toBe(0); }
    const mainland = g.regions.filter((r) => r.ctrl === 'JAP' && !!r.prev && r.nb.length > 0 && !islandOf(g, r));
    expect(mainland.length).toBeGreaterThan(0);
    for (const r of mainland) expect(guardAsked(g, 'JAP', r, eye)).toBe(0);
    expect(guardAsked(g, 'JAP', place(g, 'Wake'), eye)).toBeGreaterThan(0);
    for (const e of g.nations.JAP.atWar) g.nations[e].sealift = 0;
    for (const r of g.regions) expect(guardAsked(g, 'JAP', r, eye)).toBe(0);
  }, 300000);
});

describe('who stays', () => {
  it('the fewest and weakest of the corps ready to sail that make up the guard with everybody else there', () => {
    const g = war(true), eye = eyeOf(g, 'JAP'), wake = place(g, 'Wake');
    const post = corps(g, 'Wake', /^Sakaguchi Detachment/), like = corps(g, 'Kwajalein', /^1st Machine-Gun Brigade/);
    const asked = guardAsked(g, 'JAP', wake, eye);
    expect(asked).toBeCloseTo(0.4, 9);
    expect(size(post)).toBeLessThan(asked);
    const of = (id: number, str: number): Corps => ({ ...like, id, reg: wake.id, str }) as Corps;
    const whole = of(99001, 1), fifth = of(99002, 0.2), twentieth = of(99003, 0.05), tenth = of(99004, 0.1);
    expect([...keptBack(g, 'JAP', wake, [whole], eye)]).toEqual([whole]);
    // (a weaker corps that makes it up alone stays in its place, and the stronger sails)
    expect([...keptBack(g, 'JAP', wake, [whole, fifth], eye)]).toEqual([fifth]);
    // (one too weak to make it up alone is free, and the one that does stays: the fewest come first)
    expect([...keptBack(g, 'JAP', wake, [whole, twentieth], eye)]).toEqual([whole]);
    // (all of them short together, the detachment gone: all stay)
    wake.units = wake.units.filter((u) => u !== post);
    expect(size(fifth) + size(tenth)).toBeLessThan(asked);
    expect(keptBack(g, 'JAP', wake, [fifth, tenth], eye)).toEqual(new Set([fifth, tenth]));
    // (the island's own post strong enough: nobody is kept)
    wake.units.push(post);
    post.str = (asked + 0.01) / post.divs;
    expect(keptBack(g, 'JAP', wake, [whole], eye).size).toBe(0);
    // (as on Kwajalein in the save: nobody in reach but a weak post, its guard detachment is guard enough, the brigade is free)
    const kwajalein = place(g, 'Kwajalein');
    expect(guardAsked(g, 'JAP', kwajalein, eye)).toBeLessThanOrEqual(size(corps(g, 'Kwajalein', /guard detachment/)));
    expect(keptBack(g, 'JAP', kwajalein, [like], eye).size).toBe(0);
  }, 300000);

  it('the ships leave the guard on its island: with an enemy division in reach the brigade on Kwajalein stays; off it is brought up for a landing', () => {
    // (a British division set down on Tarawa, within a landing's reach of Kwajalein)
    const off = war(false), was = corps(off, 'Kwajalein', /^1st Machine-Gun Brigade/);
    land(off, 'Tarawa', 'UK', 1);
    const told = sails(off, 'JAP');
    expect(told.some((t) => /^bring \w+ from Kwajalein: 1st Machine-Gun Brigade/.test(t))).toBe(true);
    expect(off.regions[was.reg].name).not.toBe('Kwajalein');
    const on = war(true), stays = corps(on, 'Kwajalein', /^1st Machine-Gun Brigade/), kwajalein = place(on, 'Kwajalein');
    land(on, 'Tarawa', 'UK', 1);
    expect(guardAsked(on, 'JAP', kwajalein, eyeOf(on, 'JAP'))).toBeCloseTo(0.4, 9);
    const flags = new Set(Object.keys(on.flags));
    const kept = sails(on, 'JAP');
    expect(kept).toContain(`aside Kwajalein from Kwajalein: ${stays.name} (the island's guard)`);
    expect(kept.some((t) => /from Kwajalein: 1st Machine-Gun Brigade/.test(t) && !/guard\)$/.test(t))).toBe(false);
    expect(on.regions[stays.reg].name).toBe('Kwajalein');
    // (the rule keeps no note of the corps it leaves there: it is the staff's again the month the guard is made up)
    expect(Object.keys(on.flags).filter((k) => !flags.has(k) && (/keep/i.test(k) || k.endsWith(`:${stays.id}`)))).toEqual([]);
    // (and the save's own case: the tank regiment alone on Jolo, with nobody else to make up the little asked there)
    expect(kept).toContain(`aside Jolo from Jolo: ${corps(on, 'Jolo', /^4th Tank Regiment/).name} (the island's guard)`);
  }, 300000);
});

describe('the relief', () => {
  it('the islands short of their guard are listed the worthiest first, and none with the enemy ashore', () => {
    const g = war(true), eye = eyeOf(g, 'JAP');
    const list = shortIsles(g, 'JAP', eye);
    expect(list[0].r.name).toBe('Guam');
    const value = (r: Region): number => 2 + r.vp + r.fac + (r.cap ? 6 : 0);
    for (let i = 1; i < list.length; i++) expect(value(list[i - 1].r)).toBeGreaterThanOrEqual(value(list[i].r));
    for (const x of list) { expect(x.r.ctrl).toBe('JAP'); expect(x.short).toBeGreaterThan(0); expect(x.short).toBeLessThanOrEqual(guardAsked(g, 'JAP', x.r, eye)); }
    const wake = list.find((x) => x.r.name === 'Wake')!;
    expect(wake).toBeDefined();
    expect(wake.short).toBeCloseTo(0.4 - size(corps(g, 'Wake', /^Sakaguchi Detachment/)), 9);
    // (an enemy corps set ashore beside the post, as a landing leaves it: the fight for the island is the army's, not the ships')
    wake.r.units.push({ ...g.corps.find((c) => c.nat === 'USA' && !c.dead)!, id: 99010, reg: wake.r.id });
    expect(shortIsles(g, 'JAP', eye).some((x) => x.r.name === 'Wake')).toBe(false);
  }, 300000);

  it('a free corps the ships can bring that month goes to an island short of its guard before anybody lands: the weakest that makes it up', () => {
    const g = war(true), kwajalein = place(g, 'Kwajalein'), brigade = corps(g, 'Kwajalein', /^1st Machine-Gun Brigade/);
    const division = addCorps(g, 'JAP', 'Relief Division', 'inf', 1, kwajalein.id, {}), regiment = addCorps(g, 'JAP', 'Relief Regiment', 'inf', 0.6, kwajalein.id, {});
    const lift = liftLeft(g, 'JAP');
    expect(shortIsles(g, 'JAP', eyeOf(g, 'JAP')).slice(0, 4).map((x) => x.r.name)).toEqual(['Guam', 'Wake', 'Etorofu', 'Paramushiro']);
    // (the ships can bring nobody to Guam this month, and Wake has room beside its detachment for the regiment alone)
    for (const c of [brigade, division, regiment]) expect(canShip(g, c, place(g, 'Guam'))).toBe(false);
    expect([division, regiment].map((c) => canShip(g, c, place(g, 'Wake')))).toEqual([false, true]);
    const told = sails(g, 'JAP');
    expect(told.filter((t) => /\(relief\)$/.test(t))).toEqual([
      'bring Wake from Kwajalein: Relief Regiment (relief)',
      `bring Etorofu from Kwajalein: ${brigade.name} (relief)`,
      'bring Paramushiro from Kwajalein: Relief Division (relief)',
    ]);
    expect([regiment, brigade, division].map((c) => g.regions[c.reg].name)).toEqual(['Wake', 'Etorofu', 'Paramushiro']);
    expect(liftLeft(g, 'JAP')).toBe(lift - 3);
    const still = shortIsles(g, 'JAP', eyeOf(g, 'JAP')).map((x) => x.r.name);
    expect(still[0]).toBe('Guam');
    for (const name of ['Wake', 'Etorofu', 'Paramushiro']) expect(still).not.toContain(name);
    // (off, the same corps are the staff's for its landings, as before)
    const off = war(false), there = place(off, 'Kwajalein');
    const d = addCorps(off, 'JAP', 'Relief Division', 'inf', 1, there.id, {});
    addCorps(off, 'JAP', 'Relief Regiment', 'inf', 0.6, there.id, {});
    expect(sails(off, 'JAP').some((t) => /relief|guard/.test(t))).toBe(false);
    expect(off.regions[d.reg].name).not.toBe('Paramushiro');
  }, 300000);
});
