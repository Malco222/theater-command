// Peace by asking (release 2, src/campaign/parley.ts; built 15 December 2026, on since Brian chose it on 22
// December). Played on the whole-world chart. A country the computer runs signs a peace with the player once three things
// read from the map have all held six months running: it cannot come at him by sea, it cannot come at him by land,
// and it has lost more ground to him than it has taken. Here: where the rule reads and where it does not; that the
// blow on a harbour alone brings no peace, and that a fleet rebuilt sets the months back to nothing; that Japan,
// keeping America's fleet under the line for six months and holding Hawaii, Guam, Wake and the Philippines, has peace
// for the asking, with the ground it holds its own, both out of each other's war, a client state out with its
// patron, and Britain and China fighting on; China at a land front; the offer a beaten country makes, taken and
// withdrawn; a seated America against a computer's Japan, beside Japan's own rule of terms; and that a save keeps
// the months counted, the offer and the truce.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
import { addCorps, atWar, capture, checkTerms, createGame, declareWar, removeCorps, setWar } from '../src/campaign/game';
import { monthlyDiplomacy } from '../src/campaign/diplomacy';
import { CLASSES } from '../src/campaign/navy';
import {
  PARLEY, parleyAccept, parleyAsk, parleyCard, parleyFoes, parleyGround, parleyLand, parleyMonth, parleyMonths, parleyOffer, parleyOn, parleyRead,
  parleyOld, parleySea, parleySet, parleySigns, parleyView, setParley, truceBars, truceLeft,
} from '../src/campaign/parley';
import { ROUSED, rousedAt, setRoused } from '../src/campaign/roused';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

function month(g: Game): void {
  endHuman(g);
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
}
/** A grand campaign on the whole world at the free stop, seated as told, with Peace by asking on. */
function seated(nat: string | null): Game {
  const g = startOpen(createGame(17, nat));
  if (nat) for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  setParley(g, true);
  if (nat) beginHuman(g);
  return g;
}
/** A month's opening as the rule reads it and nothing else moving: the calendar turns and the count is taken. */
const opening = (g: Game, n = 1): void => { for (let i = 0; i < n; i++) { g.turn++; parleyMonth(g); } };
/** Ground taken as a war takes it: nobody of the old holder left on it, and the province in the taker's hands. */
function take(g: Game, names: string[], by: string): void {
  for (const name of names) {
    const r = g.byName[name];
    for (const c of [...r.units, ...(r.garr ?? [])]) if (c.nat !== by) removeCorps(g, c);
    capture(g, r, by);
  }
}
/** A navy cut down to that share of each class of its ships. */
function cut(g: Game, nat: string, share: number): void {
  for (const f of g.fleets) if (f.nat === nat) for (const k of CLASSES) f.ships[k] = Math.floor(f.ships[k] * share);
}
/** Every corps of a country at so much of its strength. */
const worn = (g: Game, nat: string, str: number): void => { for (const c of g.corps) if (c.nat === nat && !c.dead) c.str = str; };
/** Five of the eight cities worth holding that China still has on the first day, its capital apart. */
const INLAND = ['Changsha', 'Kweilin', 'Foochow', 'Sian', 'Kunming'];
/**
 * China losing the war the player fights: the rule has read the war once (so what Japan held in China before the
 * campaign's first month stays out of the count), China's armies are worn down, and five inland cities have fallen
 * to Japan since.
 */
function chinaLosing(g: Game): void {
  parleyMonth(g);
  worn(g, 'CHN', 0.3);
  take(g, INLAND, 'JAP');
}
const said = (g: Game, re: RegExp): number => g.headlines.filter((h) => re.test(h.text)).length;
const news = (g: Game, from: number): string[] => g.headlines.slice(from).map((h) => h.text);
/** No word of the rule's own book-keeping in what a player is given to read. */
const plainWords = (text: string): void => { expect(text, text).not.toMatch(/\bVP\b|victory point|parley|roused|\bflag|\b(USA|JAP|CHN|MAN|SOV)\b|undefined|NaN|\{|\}/); };

const PACIFIC = ['Pearl Harbor', 'Honolulu', 'Wake', 'Guam', 'Lingayen', 'Manila', 'Bataan', 'Cebu', 'Davao'];
const ISLANDS = ['Kwajalein', 'Truk', 'Saipan', 'Palau', 'Iwo Jima'];

let japan: string, america: string, nobody: string;
beforeAll(() => { japan = saveGame(seated('JAP')); america = saveGame(seated('USA')); nobody = saveGame(seated(null)); }, 300000);

/** Japan at war with America and Britain, America's navy cut to a third, and Hawaii, Guam, Wake and the Philippines in Japan's hands. */
function pacificWon(text = japan): Game {
  const g = loadGame(text)!;
  declareWar(g, 'JAP', 'USA');
  declareWar(g, 'JAP', 'UK');
  cut(g, 'USA', 0.3);
  take(g, PACIFIC, 'JAP');
  return g;
}

describe('where the rule reads', () => {
  it('reads with its switch on, in the grand campaign, at the stops that keep no book, on the whole world', () => {
    const g = loadGame(japan)!;
    expect(parleySet(g)).toBe(true);
    expect(parleyOn(g)).toBe(true);
    expect(PARLEY.stops).toEqual([3, 4, 5]);
    for (const stop of [1, 2]) { const h = loadGame(japan)!; h.flags.hist = stop; expect(parleyOn(h), `stop ${stop}`).toBe(false); expect(parleyView(h)).toBeNull(); expect(parleyFoes(h)).toEqual([]); }
    for (const stop of [3, 4, 5]) { const h = loadGame(japan)!; h.flags.hist = stop; expect(parleyOn(h), `stop ${stop}`).toBe(true); }
    const last = loadGame(japan)!; last.flags.dom = 1; expect(parleyOn(last)).toBe(false);
    const off = loadGame(japan)!; setParley(off, false); expect(parleyOn(off)).toBe(false); expect(parleyView(off)).toBeNull();
    const old = loadGame(japan)!; delete old.flags.world; expect(parleyOn(old)).toBe(false);
  });

  it('reads only a war the player is in, against a country the computer runs, where Japan is one of the two', () => {
    const g = loadGame(japan)!;
    // (Japan's war in China is two years old on the first day, and Manchukuo's is its patron's.)
    expect(atWar(g, 'JAP', 'CHN')).toBe(true);
    expect(parleyFoes(g)).toEqual(['CHN']);
    // The player's own country is never judged: there is no card of it, and nothing is ever counted against it.
    expect(parleyCard(g, 'JAP')).toBeNull();
    expect(parleySigns(g, 'JAP')).toBe(false);
    // A seated America reads nothing of Japan's war in China, and nothing of its own war with Germany.
    const a = loadGame(america)!;
    expect(parleyFoes(a)).toEqual([]);
    declareWar(a, 'USA', 'GER');
    expect(parleyFoes(a)).toEqual([]);
    declareWar(a, 'USA', 'JAP');
    expect(parleyFoes(a)).toEqual(['JAP']);
    // With nobody at the table nothing is read, whatever stands on the map, and nothing is written.
    const n = loadGame(nobody)!;
    expect(parleyOn(n)).toBe(true);
    expect(parleyFoes(n)).toEqual([]);
    const before = Object.keys(n.flags).filter((k) => k.startsWith('parley')).sort();
    opening(n, 8);
    monthlyDiplomacy(n);
    expect(Object.keys(n.flags).filter((k) => k.startsWith('parley')).sort()).toEqual(before);
    expect(before).toEqual(['parley']);
  });

  it('a client state fighting beside its patron makes no peace of its own', () => {
    const g = loadGame(japan)!;
    // (Mongolia's war with Japan is the Soviet Union's: far.ts.)
    setWar(g, 'JAP', 'SOV');
    setWar(g, 'JAP', 'MGL');
    setWar(g, 'MAN', 'SOV');
    expect(parleyFoes(g)).toContain('SOV');
    expect(parleyFoes(g)).not.toContain('MGL');
    expect(parleyCard(g, 'MGL')).toBeNull();
    expect(parleyAsk(g, 'MGL').ok).toBe(false);
  });

  it('reading it writes nothing', () => {
    const g = pacificWon();
    opening(g, 3);
    const before = saveGame(g);
    parleyView(g); parleyCard(g, 'USA'); parleyRead(g, 'JAP', 'USA'); parleySigns(g, 'USA'); parleyFoes(g); parleyLand(g, 'JAP', 'CHN');
    expect(saveGame(g)).toBe(before);
  });
});

describe('the three conditions, read from the map', () => {
  it('by sea: its fleets against yours, by the fighting power the navy gives them', () => {
    const g = loadGame(japan)!;
    const s = parleySea(g, 'JAP', 'USA');
    expect(s.his).toBeGreaterThan(0);
    expect(s.met).toBe(false);
    expect(s.his / s.yours).toBeGreaterThan(PARLEY.sea);
    // A country with no fleet cannot come by sea.
    expect(parleySea(g, 'JAP', 'CHN')).toMatchObject({ his: 0, met: true });
    cut(g, 'USA', 0.3);
    const t = parleySea(g, 'JAP', 'USA');
    expect(t.his / t.yours).toBeLessThanOrEqual(PARLEY.sea);
    expect(t.met).toBe(true);
    expect(PARLEY.sea).toBe(0.5);
  });

  it('by land: where the two armies are in touch, its strength there against yours', () => {
    const g = loadGame(japan)!;
    const l = parleyLand(g, 'JAP', 'CHN');
    expect(l.touch).toBe(true);
    expect(l.his).toBeGreaterThan(0);
    expect(l.yours).toBeGreaterThan(0);
    // (On the first day China fields about as much at the front as Japan and Manchukuo do.)
    expect(l.his / l.yours).toBeGreaterThan(PARLEY.land);
    expect(l.met).toBe(false);
    worn(g, 'CHN', 0.3);
    expect(parleyLand(g, 'JAP', 'CHN').met).toBe(true);
    // Nothing in touch: met. America and Japan hold no ground in touch on the first day.
    expect(parleyLand(g, 'JAP', 'USA')).toMatchObject({ touch: false, his: 0, yours: 0, met: true });
    expect(PARLEY.land).toBe(0.6);
  });

  it('ground: what it owned that your side holds, less what you owned that its side holds', () => {
    const g = loadGame(japan)!;
    // (Japan's hold on China on the first day: Peiping, Nanking, Shanghai and the rest.)
    const held = g.regions.filter((r) => r.owner === 'CHN' && r.ctrl === 'JAP').reduce((n, r) => n + r.vp, 0);
    expect(held).toBe(20);
    // That war is older than the campaign, and what Japan held before the first month is no ground China has lost in
    // the war the player fights: until the rule has read the war once nothing counts, and then only what falls after.
    expect(parleyOld(g, 'JAP', 'CHN')).toBe(true);
    expect(parleyGround(g, 'JAP', 'CHN')).toEqual({ lost: held, taken: 0, before: held, met: false });
    parleyMonth(g);
    expect(g.flags['parley:base:JAP:CHN']).toBe(held);
    expect(parleyGround(g, 'JAP', 'CHN')).toEqual({ lost: held, taken: 0, before: held, met: false });
    take(g, INLAND.slice(0, 4), 'JAP');
    expect(parleyGround(g, 'JAP', 'CHN')).toEqual({ lost: held + 4, taken: 0, before: held, met: false });
    take(g, INLAND.slice(4), 'JAP');
    expect(parleyGround(g, 'JAP', 'CHN')).toEqual({ lost: held + 5, taken: 0, before: held, met: true });
    // The first reading is kept: a later month does not move it.
    opening(g, 3);
    expect(g.flags['parley:base:JAP:CHN']).toBe(held);
    // A war declared in the campaign starts from nothing.
    expect(parleyGround(g, 'JAP', 'USA')).toEqual({ lost: 0, taken: 0, before: 0, met: false });
    declareWar(g, 'JAP', 'USA');
    expect(parleyOld(g, 'JAP', 'USA')).toBe(false);
    take(g, ['Guam', 'Wake'], 'JAP');
    expect(parleyGround(g, 'JAP', 'USA')).toEqual({ lost: 2, taken: 0, before: 0, met: false });
    take(g, ['Manila', 'Lingayen', 'Bataan'], 'JAP');
    expect(parleyGround(g, 'JAP', 'USA')).toEqual({ lost: 7, taken: 0, before: 0, met: true });
    // What America takes of Japan's counts against it.
    take(g, ['Saipan', 'Truk', 'Palau'], 'USA');
    expect(parleyGround(g, 'JAP', 'USA')).toEqual({ lost: 7, taken: 3, before: 0, met: false });
    opening(g);
    expect(g.flags['parley:base:JAP:USA']).toBeUndefined();
    expect(PARLEY.lead).toBe(5);
  });
});

describe('the harbour struck, and nothing more', () => {
  it('a blow on the fleet alone brings no peace: America will not talk yet', () => {
    const g = loadGame(japan)!;
    declareWar(g, 'JAP', 'USA');
    // The Pacific Fleet's battleships are gone, as a harbour raid would leave it.
    const pac = g.fleets.find((f) => f.nat === 'USA' && f.name === 'Pacific Fleet')!;
    expect(pac.ships.bb).toBeGreaterThan(0);
    pac.ships.bb = 0;
    opening(g, 8);
    expect(parleyMonths(g, 'USA')).toBe(0);
    expect(parleyOffer(g, 'USA')).toBe(false);
    const a = parleyAsk(g, 'USA');
    expect(a.ok).toBe(false);
    expect(a.said).toMatch(/^America will not talk yet: /);
    expect(a.said).toContain('it has not lost more ground to you than it has taken from you');
    expect(a.said).toContain('0 of 6 months so far');
    plainWords(a.said);
    expect(atWar(g, 'JAP', 'USA')).toBe(true);
    // Even with its whole navy at the bottom for eight months, a country that has lost no ground does not sign.
    cut(g, 'USA', 0);
    expect(parleySea(g, 'JAP', 'USA').met).toBe(true);
    opening(g, 8);
    expect(parleyMonths(g, 'USA')).toBe(0);
    const b = parleyAsk(g, 'USA');
    expect(b.ok).toBe(false);
    expect(b.said).toBe('America will not talk yet: it has not lost more ground to you than it has taken from you by the 5 it takes (you are 5 short). All three must hold together for 6 months running: 0 of 6 months so far.');
    expect(parleyCard(g, 'USA')!.then).toBe('America will not talk yet.');
    // Asking costs nothing and throws no dice: the war is what it was.
    const before = saveGame(g);
    parleyAsk(g, 'USA');
    expect(saveGame(g)).toBe(before);
  });

  it('a fleet rebuilt sets the months back to nothing', () => {
    const g = pacificWon();
    expect(parleyRead(g, 'JAP', 'USA')).toEqual({ sea: true, land: true, ground: true, all: true });
    opening(g, 4);
    expect(parleyMonths(g, 'USA')).toBe(4);
    expect(parleyCard(g, 'USA')!.months).toBe('4 of 6 months');
    // America's yards give it a navy again: half as strong again as the line.
    const usa = g.fleets.filter((f) => f.nat === 'USA');
    for (const f of usa) f.ships.bb += 6;
    expect(parleySea(g, 'JAP', 'USA').met).toBe(false);
    opening(g);
    expect(parleyMonths(g, 'USA')).toBe(0);
    expect(parleyCard(g, 'USA')!.months).toBe('0 of 6 months');
    expect(parleyAsk(g, 'USA').said).toContain('it can still come at you by sea');
    // Sunk again, the count begins again from the first month.
    for (const f of usa) f.ships.bb = 0;
    opening(g);
    expect(parleyMonths(g, 'USA')).toBe(1);
    opening(g, 4);
    expect(parleySigns(g, 'USA')).toBe(false);
    expect(parleyAsk(g, 'USA').said).toBe('America will not talk yet. It cannot come at you and it has lost more than it has taken, but that has held for 5 of 6 months only.');
    opening(g);
    expect(parleySigns(g, 'USA')).toBe(true);
  });
});

describe('Japan holds the Pacific: peace for the asking', () => {
  it('six months under the line with Hawaii, Guam, Wake and the Philippines held, and America signs', () => {
    const g = pacificWon();
    // (A client state dragged into this war beside its patron leaves it with it.)
    setWar(g, 'MAN', 'USA');
    // (And a Japanese corps standing on ground America still holds goes home.)
    const midway = g.byName['Midway'];
    const guest = g.corps.find((c) => c.nat === 'JAP' && !c.dead && c.kind === 'inf' && g.regions[c.reg].owner === 'JAP')!;
    g.regions[guest.reg].units = g.regions[guest.reg].units.filter((u) => u !== guest);
    guest.reg = midway.id; midway.units.push(guest);
    expect(midway.ctrl).toBe('USA');
    const chinaHeld = g.regions.filter((r) => r.owner === 'CHN' && r.ctrl === 'JAP').map((r) => r.name);
    const third = (): string => g.regions.filter((r) => !['USA', 'JAP'].includes(r.owner)).map((r) => `${r.id}:${r.owner}:${r.ctrl}`).join(' ');
    const others = third();
    opening(g, 5);
    expect(parleySigns(g, 'USA')).toBe(false);
    expect(parleyAsk(g, 'USA').said).toContain('5 of 6 months');
    const h0 = g.headlines.length;
    opening(g);
    // The sixth month: it will sign, and being the computer's it offers.
    expect(parleyMonths(g, 'USA')).toBe(6);
    expect(parleySigns(g, 'USA')).toBe(true);
    expect(parleyOffer(g, 'USA')).toBe(true);
    expect(news(g, h0).filter((t) => /^America offers you peace/.test(t))).toHaveLength(1);
    const card = parleyCard(g, 'USA')!;
    expect(card).toMatchObject({ nat: 'USA', name: 'America', n: 6, of: 6, months: '6 of 6 months', then: 'America will sign if you ask.', signs: true, offer: true });
    expect(card.label).toBe('America signs a peace when all three have held for 6 months running');
    expect(card.rows).toEqual([
      { text: 'It cannot come at you by sea', met: true, now: '' },
      { text: 'It cannot come at you by land', met: true, now: '' },
      { text: 'It has lost more ground to you than it has taken from you, by 5 or more', met: true, now: '' },
    ]);
    expect(card.terms[0]).toBe('Each side keeps the ground it holds.');
    expect(card.terms[1]).toBe('You would keep Manila, Honolulu, Pearl Harbor and 6 more.');
    for (const l of card.lines) plainWords(l);
    // He asks, and peace is made at once.
    const h1 = g.headlines.length;
    const a = parleyAsk(g, 'USA');
    expect(a.ok).toBe(true);
    expect(a.said).toBe('Japan makes peace with America and keeps Manila, Honolulu, Pearl Harbor and 6 more.');
    // Both leave each other's war, and the client with its patron.
    expect(atWar(g, 'JAP', 'USA')).toBe(false);
    expect(atWar(g, 'USA', 'JAP')).toBe(false);
    expect(atWar(g, 'MAN', 'USA')).toBe(false);
    // Each keeps what it holds: the ground is Japan's own now.
    for (const name of PACIFIC) expect(g.byName[name], name).toMatchObject({ owner: 'JAP', ctrl: 'JAP' });
    expect(midway).toMatchObject({ owner: 'USA', ctrl: 'USA' });
    expect(midway.units.some((u) => u.nat === 'JAP')).toBe(false);
    expect(guest.dead).toBe(false);
    expect(g.regions[guest.reg].ctrl).toBe('JAP');
    // Britain and China fight on, and no third country's ground has changed.
    expect(atWar(g, 'JAP', 'UK')).toBe(true);
    expect(atWar(g, 'JAP', 'CHN')).toBe(true);
    expect(atWar(g, 'MAN', 'CHN')).toBe(true);
    expect(g.regions.filter((r) => r.owner === 'CHN' && r.ctrl === 'JAP').map((r) => r.name)).toEqual(chinaHeld);
    expect(third()).toBe(others);
    // The news, one sentence under each flag, and the client's line.
    const told = g.headlines.slice(h1);
    expect(told.map((h) => [h.nat, h.text])).toEqual([
      ['JAP', 'Japan makes peace with America and keeps Manila, Honolulu, Pearl Harbor and 6 more.'],
      ['USA', 'America makes peace with Japan and gives up Manila, Honolulu, Pearl Harbor and 6 more.'],
      ['MAN', 'Manchukuo and America are at peace too: Japan has made its peace.'],
    ]);
    for (const h of told) { expect(h.head).toBe('Peace between Japan and America'); plainWords(h.text); }
    // The months counted and the offer are struck, and a truce stands.
    expect(parleyMonths(g, 'USA')).toBe(0);
    expect(parleyOffer(g, 'USA')).toBe(false);
    expect(truceLeft(g, 'JAP', 'USA')).toBe(PARLEY.truce);
    expect(truceBars(g, 'USA', 'JAP')).toBe(true);
    expect(parleyFoes(g)).not.toContain('USA');
    expect(parleyView(g)!.truces).toEqual([{ nat: 'USA', name: 'America', left: 24, of: 24, line: 'Truce with America: 24 of 24 months left. Its staff makes no war on you while it lasts. Declaring war on it ends the truce.' }]);
    // And a second asking finds nobody to ask.
    expect(parleyAsk(g, 'USA')).toEqual({ ok: false, said: 'There is nobody there to ask for peace.' });
  });

  it('the months are counted as real months open, by the month\'s own diplomacy', () => {
    const g = pacificWon();
    const t0 = g.turn;
    month(g);
    expect(g.turn).toBe(t0 + 1);
    // (Whatever the month did to the map, the count is what the three read as it opened.)
    const first = parleyMonths(g, 'USA');
    expect([0, 1]).toContain(first);
    expect(first).toBe(1);
    month(g);
    expect(parleyMonths(g, 'USA')).toBe(parleyRead(g, 'JAP', 'USA').all ? 2 : parleyMonths(g, 'USA'));
    expect(parleyMonths(g, 'USA')).toBeLessThanOrEqual(2);
  }, 300000);

  it('on a peace between Japan and America, America\'s patience is set down to what one blow costs', () => {
    const g = loadGame(japan)!;
    setRoused(g, true);
    g.flags['roused:USA'] = 61; g.flags['roused:USA:at'] = 2;
    declareWar(g, 'JAP', 'USA');
    // (War made on America by a Japan outside the Axis costs patience once: roused.ts.)
    expect(rousedAt(g)).toBe(61 + ROUSED.struck);
    cut(g, 'USA', 0.3);
    take(g, PACIFIC, 'JAP');
    opening(g, 6);
    const keys = (): string => Object.keys(g.flags).filter((k) => k.startsWith('roused:')).sort().map((k) => (k === 'roused:USA' ? k : `${k}=${g.flags[k]}`)).join(' ');
    const before = keys();
    expect(parleyAsk(g, 'USA').ok).toBe(true);
    expect(rousedAt(g)).toBe(Math.min(ROUSED.struck, PARLEY.roused));
    expect(rousedAt(g)).toBe(25);
    expect(rousedAt(g)).toBeLessThan(50);
    // Nothing else of that rule is touched.
    expect(keys()).toBe(before);
    // With America's patience switched off, the peace writes nothing of it.
    const h = pacificWon();
    opening(h, 6);
    expect(parleyAsk(h, 'USA').ok).toBe(true);
    expect(Object.keys(h.flags).filter((k) => k.startsWith('roused'))).toEqual([]);
  });
});

describe('China, at a land front', () => {
  it('a China that fields as much as Japan at the front does not sign, however long', () => {
    const g = loadGame(japan)!;
    // (On the first day neither holds: its armies stand, and it has lost nothing in the war the player fights.)
    expect(parleyRead(g, 'JAP', 'CHN')).toEqual({ sea: true, land: false, ground: false, all: false });
    expect(parleyAsk(g, 'CHN')).toEqual({ ok: false, said: 'China will not talk yet: it can still come at you by land and it has not lost more ground to you since this campaign began than it has taken from you by the 5 it takes (you are 5 short; what you held on the first day is not counted). All three must hold together for 6 months running: 0 of 6 months so far.' });
    // Five inland cities fall, and its armies stand all the same.
    parleyMonth(g);
    take(g, INLAND, 'JAP');
    expect(parleyRead(g, 'JAP', 'CHN')).toEqual({ sea: true, land: false, ground: true, all: false });
    opening(g, 12);
    expect(parleyMonths(g, 'CHN')).toBe(0);
    expect(parleyOffer(g, 'CHN')).toBe(false);
    expect(said(g, /offers you peace/)).toBe(0);
    expect(parleyAsk(g, 'CHN')).toEqual({ ok: false, said: 'China will not talk yet: it can still come at you by land. All three must hold together for 6 months running: 0 of 6 months so far.' });
    expect(atWar(g, 'JAP', 'CHN')).toBe(true);
  });

  it('a China worn down at the front that has lost no ground since the campaign began does not sign, however long', () => {
    const g = loadGame(japan)!;
    worn(g, 'CHN', 0.3);
    expect(parleyRead(g, 'JAP', 'CHN')).toEqual({ sea: true, land: true, ground: false, all: false });
    opening(g, 12);
    expect(parleyMonths(g, 'CHN')).toBe(0);
    expect(parleyOffer(g, 'CHN')).toBe(false);
    expect(parleyAsk(g, 'CHN')).toEqual({ ok: false, said: 'China will not talk yet: it has not lost more ground to you since this campaign began than it has taken from you by the 5 it takes (you are 5 short; what you held on the first day is not counted). All three must hold together for 6 months running: 0 of 6 months so far.' });
    expect(parleyCard(g, 'CHN')!.rows[2]).toEqual({ text: 'It has lost more ground to you since this campaign began than it has taken from you, by 5 or more', met: false, now: 'You are 5 short; each place counts for the number beside it. Of its own ground, what lies beside ground your side holds: Changsha (1), Foochow (1). The place of its own that counts most is Chungking (4).' });
    for (const l of parleyCard(g, 'CHN')!.lines) plainWords(l);
  });

  it('under the line by land for six months, having lost more than it has taken, China signs: Japan keeps what it holds', () => {
    const g = loadGame(japan)!;
    chinaLosing(g);
    const held = g.regions.filter((r) => r.owner === 'CHN' && r.ctrl === 'JAP');
    expect(held.length).toBeGreaterThan(8);
    opening(g, 5);
    expect(parleyAsk(g, 'CHN').ok).toBe(false);
    opening(g);
    expect(parleySigns(g, 'CHN')).toBe(true);
    const h1 = g.headlines.length;
    expect(parleyAsk(g, 'CHN').ok).toBe(true);
    expect(atWar(g, 'JAP', 'CHN')).toBe(false);
    // Manchukuo's war with China was its patron's, and ends with it.
    expect(atWar(g, 'MAN', 'CHN')).toBe(false);
    for (const r of held) expect(r, r.name).toMatchObject({ owner: 'JAP', ctrl: 'JAP' });
    expect(g.byName['Chungking']).toMatchObject({ owner: 'CHN', ctrl: 'CHN' });
    expect(news(g, h1)).toEqual([
      'Japan makes peace with China and keeps Nanking, Shanghai, Canton and 41 more.',
      'China makes peace with Japan and gives up Nanking, Shanghai, Canton and 41 more.',
      'Manchukuo and China are at peace too: Japan has made its peace.',
    ]);
    // Nobody of the one stands on the other's ground.
    for (const c of g.corps) {
      if (c.dead) continue;
      const at = g.regions[c.reg].ctrl;
      if (c.nat === 'CHN') expect(['JAP', 'MAN'], `${c.name} at ${g.regions[c.reg].name}`).not.toContain(at);
      if (c.nat === 'JAP' || c.nat === 'MAN') expect(at, `${c.name} at ${g.regions[c.reg].name}`).not.toBe('CHN');
    }
    expect(truceLeft(g, 'CHN', 'JAP')).toBe(24);
    // (The client's own war is under the truce too.)
    expect(truceBars(g, 'CHN', 'MAN')).toBe(true);
  });

  it('a country\'s own capital is handed back: no rule moves a seat of government', () => {
    const g = loadGame(japan)!;
    chinaLosing(g);
    const seat = g.byName['Chungking'];
    // (Held by hand, with the country still standing: a state no war here reaches while China lives, and the rule's answer to it.)
    for (const c of [...seat.units, ...(seat.garr ?? [])]) removeCorps(g, c);
    seat.ctrl = 'JAP';
    const army = addCorps(g, 'JAP', 'Test Army', 'inf', 30, 'Chungking', {});
    opening(g, 6);
    expect(parleyCard(g, 'CHN')!.terms.join(' ')).not.toContain('Chungking');
    expect(parleyAsk(g, 'CHN').ok).toBe(true);
    expect(seat).toMatchObject({ owner: 'CHN', ctrl: 'CHN', cap: true });
    expect(g.nations.CHN.capital).toBe(seat.id);
    // The army that held it goes home with the rest.
    expect(army.dead).toBe(false);
    expect(army.reg).not.toBe(seat.id);
    expect(['JAP', 'MAN']).toContain(g.regions[army.reg].ctrl);
  });
});

describe('the offer', () => {
  /** China worn down at the front with five inland cities lost, and six months counted: its offer stands. */
  function offered(): Game {
    const g = loadGame(japan)!;
    chinaLosing(g);
    opening(g, 6);
    return g;
  }

  it('a country that will sign offers peace that month, once, with a headline, and the offer stands while all three hold', () => {
    const g = loadGame(japan)!;
    chinaLosing(g);
    opening(g, 5);
    expect(parleyOffer(g, 'CHN')).toBe(false);
    expect(said(g, /offers you peace/)).toBe(0);
    opening(g);
    expect(parleyOffer(g, 'CHN')).toBe(true);
    const h = g.headlines.find((x) => /offers you peace/.test(x.text))!;
    expect(h).toMatchObject({ nat: 'CHN', kind: 'event', head: 'China offers peace' });
    expect(h.text).toBe('China offers you peace: each side keeps the ground it holds. It can no longer come at you by sea or by land, and it has lost more ground than it has taken. The offer stands while that is so. Open PEACE TALKS to accept it.');
    plainWords(h.text);
    const card = parleyCard(g, 'CHN')!;
    expect(card.offer).toBe(true);
    expect(card.lines).toContain('China has offered you peace. The offer stands while all three hold.');
    // It stands, and is told once.
    opening(g, 7);
    expect(parleyOffer(g, 'CHN')).toBe(true);
    expect(said(g, /offers you peace/)).toBe(1);
    expect(atWar(g, 'JAP', 'CHN')).toBe(true);
  });

  it('ACCEPT makes the peace', () => {
    const g = offered();
    const a = parleyAccept(g, 'CHN');
    expect(a).toEqual({ ok: true, said: 'Japan makes peace with China and keeps Nanking, Shanghai, Canton and 41 more.' });
    expect(atWar(g, 'JAP', 'CHN')).toBe(false);
    expect(parleyOffer(g, 'CHN')).toBe(false);
    expect(truceLeft(g, 'JAP', 'CHN')).toBe(24);
  });

  it('with no offer there is nothing to accept, and nothing is asked or taken outside his own month', () => {
    const g = loadGame(japan)!;
    expect(parleyAccept(g, 'CHN')).toEqual({ ok: false, said: 'China has made you no offer of peace.' });
    const o = offered();
    expect(parleyAccept(o, 'CHN', false)).toEqual({ ok: false, said: 'Peace is asked for in your own month.' });
    expect(parleyAsk(o, 'CHN', false)).toEqual({ ok: false, said: 'Peace is asked for in your own month.' });
    expect(atWar(o, 'JAP', 'CHN')).toBe(true);
    expect(parleyOffer(o, 'CHN')).toBe(true);
  });

  it('it lapses, with a headline, the month a condition fails', () => {
    const g = offered();
    // China's armies are made good again.
    worn(g, 'CHN', 1);
    const h0 = g.headlines.length;
    opening(g);
    expect(parleyOffer(g, 'CHN')).toBe(false);
    expect(parleyMonths(g, 'CHN')).toBe(0);
    const told = g.headlines.slice(h0);
    expect(told).toHaveLength(1);
    expect(told[0]).toMatchObject({ nat: 'CHN', head: 'China withdraws its offer', text: 'China withdraws its offer of peace: it can come at you by land again.' });
    expect(parleyAccept(g, 'CHN')).toEqual({ ok: false, said: 'China has made you no offer of peace.' });
    // And an offer that no longer holds when he reaches for it is withdrawn there and then.
    const o = offered();
    worn(o, 'CHN', 1);
    const a = parleyAccept(o, 'CHN');
    expect(a).toEqual({ ok: false, said: 'China withdraws its offer of peace: it can come at you by land again.' });
    expect(parleyOffer(o, 'CHN')).toBe(false);
    expect(atWar(o, 'JAP', 'CHN')).toBe(true);
  });

  it('switched off, the months counted and the offer are struck; a truce signed stays in the campaign', () => {
    const g = offered();
    setParley(g, false);
    expect(Object.keys(g.flags).filter((k) => k.startsWith('parley'))).toEqual([]);
    const t = offered();
    parleyAccept(t, 'CHN');
    setParley(t, false);
    expect(Object.keys(t.flags).filter((k) => k.startsWith('parley'))).toEqual(['parley:truce:CHN:JAP']);
    expect(truceBars(t, 'CHN', 'JAP')).toBe(false); // (unread while the switch is off)
    setParley(t, true);
    expect(truceBars(t, 'CHN', 'JAP')).toBe(true);
  });
});

describe('a seated America against a computer\'s Japan', () => {
  /** America at war with Japan, Japan's navy cut to a third, and five of Japan's islands in American hands. */
  function islandsTaken(): Game {
    const g = loadGame(america)!;
    declareWar(g, 'USA', 'JAP');
    cut(g, 'JAP', 0.3);
    take(g, ISLANDS, 'USA');
    return g;
  }

  it('the other way round: Japan signs when it cannot come at America and has lost more than it has taken', () => {
    const g = islandsTaken();
    expect(parleyFoes(g)).toEqual(['JAP']);
    expect(parleyRead(g, 'USA', 'JAP')).toEqual({ sea: true, land: true, ground: true, all: true });
    expect(parleyGround(g, 'USA', 'JAP')).toEqual({ lost: 5, taken: 0, before: 0, met: true });
    opening(g, 5);
    expect(parleyAsk(g, 'JAP').said).toBe('Japan will not talk yet. It cannot come at you and it has lost more than it has taken, but that has held for 5 of 6 months only.');
    opening(g);
    expect(parleyOffer(g, 'JAP')).toBe(true);
    expect(said(g, /^Japan offers you peace/)).toBe(1);
    // America is never judged: nothing is counted against the player's own country, whatever stands on the map.
    expect(Object.keys(g.flags).filter((k) => k.startsWith('parley:')).sort()).toEqual(['parley:n:USA:JAP', 'parley:offer:USA:JAP']);
    const h1 = g.headlines.length;
    expect(parleyAccept(g, 'JAP').ok).toBe(true);
    expect(atWar(g, 'USA', 'JAP')).toBe(false);
    for (const name of ISLANDS) expect(g.byName[name], name).toMatchObject({ owner: 'USA', ctrl: 'USA' });
    expect(news(g, h1)).toEqual([
      'America makes peace with Japan and keeps Iwo Jima, Kwajalein, Palau and 2 more.',
      'Japan makes peace with America and gives up Iwo Jima, Kwajalein, Palau and 2 more.',
    ]);
    // Japan's war in China is its own affair still.
    expect(atWar(g, 'JAP', 'CHN')).toBe(true);
    expect(truceBars(g, 'JAP', 'USA')).toBe(true);
    // Its staff makes no war on America while the truce lasts.
    declareWar(g, 'JAP', 'USA');
    expect(atWar(g, 'JAP', 'USA')).toBe(false);
  });

  it('a Japan that holds American ground worth as much as the islands lost does not sign', () => {
    const g = islandsTaken();
    for (const name of ['Manila', 'Lingayen', 'Bataan']) { const r = g.byName[name]; for (const c of [...r.units, ...(r.garr ?? [])]) removeCorps(g, c); capture(g, r, 'JAP'); }
    expect(parleyGround(g, 'USA', 'JAP')).toEqual({ lost: 5, taken: 5, before: 0, met: false });
    opening(g, 8);
    expect(parleyMonths(g, 'JAP')).toBe(0);
    expect(parleyAsk(g, 'JAP').said).toContain('it has not lost more ground to you than it has taken from you');
  });

  it('beside Japan\'s own rule of terms: the two never act on the same thing', () => {
    const g = islandsTaken();
    opening(g, 6);
    expect(parleyOffer(g, 'JAP')).toBe(true);
    // Japan's own terms want the war on its home ground and its people at the end of what they can bear: neither is so here.
    expect(checkTerms(g, 'JAP')).toBe(false);
    expect(g.nations.JAP.alive).toBe(true);
    expect(parleyOffer(g, 'JAP')).toBe(true);
    // Where both of its own conditions do hold, it gives in as its own rule says, at the opening of its own month:
    // the offer goes with the country that made it, with no news of its own, and nothing is left to ask.
    take(g, ['Okinawa'], 'USA');
    g.nations.JAP.res!.hunger = 1000;
    expect(checkTerms(g, 'JAP')).toBe(true);
    expect(g.nations.JAP.alive).toBe(false);
    expect(parleyCard(g, 'JAP')).toBeNull();
    expect(parleyAccept(g, 'JAP')).toEqual({ ok: false, said: 'There is nobody there to ask for peace.' });
    const h0 = g.headlines.length;
    opening(g);
    expect(g.headlines.length).toBe(h0);
    expect(Object.keys(g.flags).filter((k) => k.startsWith('parley:'))).toEqual([]);
    // The other order: the peace taken first. Japan's terms rule then reads its other wars, and America is out of them.
    const p = islandsTaken();
    opening(p, 6);
    expect(parleyAccept(p, 'JAP').ok).toBe(true);
    p.nations.JAP.res!.hunger = 1000;
    checkTerms(p, 'JAP');
    expect(atWar(p, 'USA', 'JAP')).toBe(false);
    expect(p.nations.JAP.fellOn?.to).not.toBe('USA');
  });
});

describe('a save keeps it', () => {
  it('the months counted, an offer that stands, and a truce, and the card reads the same after a load', () => {
    // (China first: the rule's first reading of that older war counts no month of anybody's.)
    const g = loadGame(japan)!;
    chinaLosing(g);
    declareWar(g, 'JAP', 'USA');
    declareWar(g, 'JAP', 'UK');
    cut(g, 'USA', 0.3);
    take(g, PACIFIC, 'JAP');
    opening(g, 4);
    const mid = loadGame(saveGame(g))!;
    expect(parleyMonths(mid, 'USA')).toBe(4);
    expect(parleyMonths(mid, 'CHN')).toBe(4);
    expect(parleyView(mid)).toEqual(parleyView(g));
    opening(mid, 2);
    opening(g, 2);
    expect(parleyOffer(mid, 'USA')).toBe(true);
    expect(parleyOffer(mid, 'CHN')).toBe(true);
    expect(saveGame(mid)).toBe(saveGame(g));
    const kept = loadGame(saveGame(mid))!;
    expect(parleyOffer(kept, 'USA')).toBe(true);
    expect(parleyView(kept)).toEqual(parleyView(mid));
    expect(parleyAccept(kept, 'USA').ok).toBe(true);
    opening(kept, 3);
    const after = loadGame(saveGame(kept))!;
    expect(truceLeft(after, 'JAP', 'USA')).toBe(21);
    expect(truceBars(after, 'USA', 'JAP')).toBe(true);
    expect(parleyOffer(after, 'CHN')).toBe(true);
    expect(parleyView(after)).toEqual(parleyView(kept));
    expect(saveGame(after)).toBe(saveGame(kept));
  });
});
