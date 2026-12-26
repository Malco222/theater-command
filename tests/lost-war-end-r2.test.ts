// A lost war is the player's to end (release 2, src/campaign/laydown.ts; the playtest of late wars, second night, 26 December
// 2026: Japan, led from Formosa with two provinces left, went through nine months with nothing to do and nobody who would end it).
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { inExile, setExile } from '../src/campaign/exile';
import { atWar, capitulate, computeSupply, createGame, declareWar } from '../src/campaign/game';
import { foughtOn, laidDown, lostWar, orderLayDown } from '../src/campaign/laydown';
import { liberationMonth } from '../src/campaign/liberation';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

interface Page { title: string; headline: string; note: string; top: { label: string; act: string; ok: boolean }[]; sections: { heading: string; text: string; rows: { title: string; lines: string[] }[] }[] }
interface Bridge { load(text: string): unknown; save(): { text: string }; view(): Record<string, any>; act(a: string): { ok: boolean; note?: string }; page(id: string): Page; endMonth(): Record<string, any> }
const TC = (globalThis as unknown as { TC: Bridge }).TC;
const ROW = 'YOUR COUNTRY IS IN ENEMY HANDS', SAID = 'YOU LAY DOWN YOUR ARMS THIS MONTH';
const rowOf = (): string | undefined => TC.view().todo.find((r: { k: string }) => r.k === 'page:lastact')?.t;

let begun = '', lost = '';
/** The Netherlands of September 1939 at war with Germany, the home country beaten and its government sailed to the Indies. */
const exiled = (): Game => loadGame(begun)!;
/** The same months later, its friends beaten too and two provinces left of the Indies. */
const beaten = (): Game => loadGame(lost)!;
beforeAll(() => {
  const g = startOpen(createGame(17, 'NED'));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  if (!atWar(g, 'GER', 'NED')) declareWar(g, 'GER', 'NED');
  setExile(g, true);
  computeSupply(g);
  capitulate(g, 'NED', 'GER');
  begun = saveGame(g);
  g.flags['exile:NED'] = g.turn - 3;
  for (const nat of ['FRA', 'UK']) if (g.nations[nat].alive) capitulate(g, nat, 'GER');
  let keep = 2;
  for (const r of g.regions) if (r.ctrl === 'NED' && r.id !== g.nations.NED.capital && --keep <= 0) r.ctrl = 'GER';
  for (const c of g.corps) if (c.nat === 'NED' && g.regions[c.reg].ctrl !== 'NED') c.dead = true;
  g.corps = g.corps.filter((c) => !c.dead);
  for (const r of g.regions) r.units = r.units.filter((c) => !c.dead);
  g.nations.NED.resilience = 99; // (as Japan of 1945: nothing the enemy does brings it down by itself)
  computeSupply(g);
  lost = saveGame(g);
}, 300_000);

describe('a lost war is his to end', () => {
  it('is offered only where the war is lost past help', () => {
    const g = exiled();
    expect(inExile(g, 'NED')).toBe(true);
    expect(lostWar(g)).toBeNull(); // the Indies stand, and Britain and France fight beside it
    g.flags['exile:NED'] = g.turn - 3;
    expect(lostWar(g)).toBeNull();
    const b = beaten();
    expect(lostWar(b)).toMatchObject({ home: 0, held: 2, foes: ['GER'], to: 'GER' });
    b.flags['exile:NED'] = b.turn; // its first months are for finding its feet
    expect(lostWar(b)).toBeNull();
    const d = beaten();
    d.flags.dom = d.turn;
    expect(lostWar(d)).toBeNull(); // the last act of the world has its own end
    const h = beaten(), home = h.regions.filter((r) => r.owner === 'NED' && !r.overseas);
    home[0].ctrl = 'NED';
    expect(lostWar(h)).toBeNull(); // a part of the home country is his again
  });

  // (The third look of the same night: Italy, fallen in April 1945, led on from Tripoli with 75 provinces of Africa; nothing
  // changed hands from May 1945 on, and nothing could end it.)
  it('is offered too where much is left overseas and nothing has changed hands for half a year', () => {
    const wide = (moved: number): Game => {
      const g = beaten();
      let n = 0;
      for (const r of g.regions) { if (r.prev === 'NED') r.prev = null; if ((r.first ?? r.owner) === 'NED' && r.overseas) { r.ctrl = 'NED'; r.since = 1; n++; } }
      expect(n).toBeGreaterThan(10);
      g.turn = 20;
      g.flags['exile:NED'] = 10;
      const last = g.regions.find((r) => r.ctrl !== 'NED' && r.owner !== 'NED' && !r.overseas)!;
      last.prev = 'NED'; last.since = moved; // (the last province he lost)
      return g;
    };
    expect(lostWar(wide(15))).toBeNull();
    const g = wide(14);
    expect(lostWar(g)).toMatchObject({ home: 0, still: 6, foes: ['GER'] });
    TC.load(saveGame(g));
    expect(rowOf()).toBe(ROW);
    expect(TC.page('lastact').note).toContain('no great power fights beside you. No ground has been won or lost for 6 months. You can lay down your arms');
    expect(TC.act('dom:lay:yes').ok).toBe(true);
    // (A province lost in the month he said it doesn't take his word back.)
    const said = loadGame(TC.save().text)!;
    said.regions.find((r) => r.ctrl === 'NED' && r.id !== said.nations.NED.capital)!.since = said.turn;
    expect(lostWar(said)).not.toBeNull();
  });

  it('stands on the list and on the page, and says how the war stands', () => {
    TC.load(lost);
    expect(rowOf()).toBe(ROW);
    const p = TC.page('lastact');
    expect(p.headline).toBe('Your country is in enemy hands');
    expect(p.note).toContain('all of your home ground is in enemy hands, and 2 provinces are left under your flag');
    expect(p.note).toContain('Germany fights against you, and no great power fights beside you');
    expect(p.top.map((b) => b.label)).toEqual(['LAY DOWN YOUR ARMS', 'FIGHT ON']);
    expect(p.sections[0].rows.map((r) => r.title)).toEqual([expect.stringMatching(/^You led the Netherlands for /), 'No country fell to you', '2 provinces under your flag today']);
  });

  it('to fight on takes the row off the list for a year, and the end of the great war is his to choose again', () => {
    TC.load(lost);
    expect(TC.act('dom:lay:no').ok).toBe(true);
    expect(rowOf()).toBe('THE WAR IS DECIDED: CHOOSE ITS END'); // (Britain and France are beaten here)
    expect(TC.page('lastact').headline).toBe('The war is decided');
    const g = loadGame(TC.save().text)!;
    expect(foughtOn(g)).toBe(true);
    g.turn += 12;
    expect(foughtOn(g)).toBe(false);
  });

  it('is asked twice, and his word can be taken back until the month ends', () => {
    TC.load(lost);
    expect(TC.act('dom:lay').ok).toBe(true);
    expect(TC.page('lastact').top.map((b) => b.label)).toEqual(['YES, LAY THEM DOWN', 'FIGHT ON']);
    expect(rowOf()).toBe(ROW);
    expect(TC.act('dom:lay:yes')).toMatchObject({ ok: true, note: 'Your country lays down its arms as this month ends.' });
    expect(rowOf()).toBe(SAID);
    expect(TC.page('lastact').top.map((b) => b.label)).toEqual(['NO, WE FIGHT ON']);
    expect(TC.act('dom:lay:no').ok).toBe(true);
    expect(laidDown(loadGame(TC.save().text)!)).toBe(false);
    TC.endMonth();
    expect(TC.view().human).toBe('NED');
  }, 60_000);

  it('ends his war as the month ends, with the card and the count', () => {
    TC.load(lost);
    TC.act('dom:lay');
    TC.act('dom:lay:yes');
    const out = TC.endMonth();
    expect(out.fallen).toBe('NED');
    const card = out.announce.find((a: { nat: string; ending?: boolean }) => a.nat === 'NED' && a.ending);
    expect(card.title).toBe('THE NETHERLANDS HAS FALLEN');
    expect(card.facts.map((f: { label: string }) => f.label)).toContain('You led it for');
    expect(TC.view().human).toBeNull();
    expect(loadGame(TC.save().text)!.flags.laydown).toBeUndefined();
    expect(TC.page('goals').sections[0]).toMatchObject({ heading: 'YOUR WAR, COUNTED', text: expect.stringMatching(/^The Netherlands fell to Germany in /) });
  }, 60_000);

  // (Breaking the game on purpose, 26 December 2026: Australia took Batavia into its keeping as the Netherlands fell, and the
  // month after "freed" the country there, with the player at its head again.)
  it('stays ended: the country falls with the capital it left as its seat, and is freed there, not at its colony', () => {
    TC.load(lost);
    const g0 = loadGame(lost)!, batavia = g0.nations.NED.capital, home = g0.flags['exhome:NED'];
    expect(g0.regions[batavia].name).toBe('Batavia');
    TC.act('dom:lay');
    TC.act('dom:lay:yes');
    const card = TC.endMonth().announce.find((a: { nat: string; ending?: boolean }) => a.nat === 'NED' && a.ending);
    expect(card.more).toMatch(/ holds Amsterdam at the end of /); // (his own card says where it can come back)
    const g = loadGame(TC.save().text)!;
    expect(g.nations.NED).toMatchObject({ alive: false, capital: home });
    expect(inExile(g, 'NED')).toBe(false);
    expect(g.regions[batavia].ctrl).toBe('AUS');
    liberationMonth(Object.assign(g, { turn: g.turn + 2 }));
    expect(g.nations.NED.alive).toBe(false);
    expect(g.human).toBeNull();
  }, 60_000);

  it('takes the first steps of the chief of staff off the screen with the country: there is no army left to pick up', () => {
    const src = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignPlayerController.cpp', import.meta.url), 'utf8');
    const at = src.indexOf('%s has fallen. The world goes on without you.');
    expect(at).toBeGreaterThan(0);
    expect(src.slice(at, src.indexOf('\n\t}', at))).toContain('Adviser.bOn = false;');
  });

  it('signs no armistice for a France led from its colonies: no Vichy keeps a south Germany has held for months', () => {
    const g = startOpen(createGame(4, 'FRA'));
    for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
    beginHuman(g);
    if (!atWar(g, 'GER', 'FRA')) declareWar(g, 'GER', 'FRA');
    setExile(g, true);
    computeSupply(g);
    capitulate(g, 'FRA', 'GER');
    expect(inExile(g, 'FRA')).toBe(true);
    g.flags.laydown = 0; // (its last fall: no government sails on)
    capitulate(g, 'FRA', 'GER', 'France lays down its arms.');
    expect(g.nations.FRA.alive).toBe(false);
    expect(g.nations.VIC.alive).toBe(false);
    expect(g.regions.some((r) => r.ctrl === 'VIC')).toBe(false);
    expect(g.headlines.some((h) => /Vichy/.test(h.text) && h.turn === g.turn)).toBe(false);
  }, 60_000);

  it('cannot be said in a war that is not lost, and lapses where the war has turned by then', () => {
    const g = exiled();
    expect(orderLayDown(g, true)).toBe(false);
    TC.load(begun);
    expect(TC.act('dom:lay:yes').ok).toBe(false);
    expect(rowOf()).toBeUndefined();
    const b = beaten();
    expect(orderLayDown(b, true)).toBe(true);
    expect(orderLayDown(b, true)).toBe(false);
    b.regions.filter((r) => r.owner === 'NED' && !r.overseas).forEach((r) => { r.ctrl = 'NED'; });
    TC.load(saveGame(b));
    TC.endMonth();
    expect(TC.view().human).toBe('NED');
    expect(loadGame(TC.save().text)!.flags.laydown).toBeUndefined();
  }, 60_000);
});
