// Garrisons cut off, a force ashore with no harbour, and a goal town threatened from the sea (release 2; the Pacific
// playtest and the landings' notes of 24 December 2026; src/campaign/forgotten.ts and troubleabroad.ts seaThreat).
//
// Wake's three American corps ran out of stores and no row of the chief of staff's list said so (find A37): the list
// counted the corps that lay down their arms, and an island's garrison withers instead. A force put ashore whose harbour
// was blown up as it fell starved in its second month. And Saipan, one of the four towns of Japan's long campaign, fell
// with no warning, for no road leads to it (find J41). Each has a row now, by what his own side sees.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { cutOffPlaces, cutOffRows, storesMonths } from '../src/campaign/forgotten';
import { addCorps, atWar, capture, computeSupply, createGame, declareWar, endPhase, removeCorps, startPhase } from '../src/campaign/game';
import { setFog } from '../src/campaign/intel';
import { corpsMood } from '../src/campaign/morale';
import { closedTo } from '../src/campaign/navy';
import { PRIZES, prizeOut, wreckPrize } from '../src/campaign/prizes';
import { quietRowClass, quietRowMark, quietRowSigns } from '../src/campaign/quiet';
import { saveGame } from '../src/campaign/save';
import { pocketView } from '../src/campaign/siege';
import { startOpen } from '../src/campaign/staff';
import { goalThreats } from '../src/campaign/troubleabroad';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Game, Region } from '../src/campaign/types';

const LONG = 240000;
interface Todo { k: string; t: string; tip: string; tone?: number; sort?: string }
const TC = (globalThis as Record<string, unknown>).TC as { load(text: string): unknown; view(): { todo: Todo[] } };
/** The chief of staff's list as the 3D game is handed it, for the war as it stands. */
const list = (g: Game): Todo[] => { TC.load(saveGame(g)); return TC.view().todo; };
const CUT = / CUT OFF | ARE CUT OFF /, UNFED = / OUT UNFED/;

/** The whole world in January 1942, Japan at war with the western powers, in one power's hands and with its month open. */
function war(human: string): Game {
  const g = startOpen(createGame(3, human));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  for (const e of ['USA', 'UK', 'NED', 'AUS']) if (!atWar(g, 'JAP', e)) declareWar(g, 'JAP', e);
  for (const a of ['GER', 'ITA']) if (!atWar(g, a, 'USA')) declareWar(g, a, 'USA');
  g.turn = 28;
  setFog(g, false);
  return g;
}
const empty = (g: Game, r: Region): void => { for (const u of [...r.units, ...(r.garr ?? [])]) removeCorps(g, u); };
/** A place in one nation's hands for a good while, with so many corps of its own on it and nobody else. */
function hold(g: Game, place: string, nat: string, corps: number): Corps[] {
  const r = g.byName[place];
  empty(g, r);
  if (r.ctrl !== nat) capture(g, r, nat);
  r.since = 20;
  return Array.from({ length: corps }, (_, i) => addCorps(g, nat, `${place} No. ${i + 1}`, 'inf', 1, place, {}));
}
/** The seas round a place closed to `to`: the fleets of `by` on patrol in them, and `to`'s own ships in harbour. */
function close(g: Game, places: string[], by: string[], to: string): void {
  const seas = [...new Set(places.flatMap((p) => g.byName[p].seas))];
  let k = 0;
  for (const f of g.fleets) {
    if (by.includes(f.nat)) { f.zone = seas[k++ % seas.length]; f.stance = 'patrol'; } else if (f.nat === to || by.some((x) => atWar(g, x, f.nat))) f.stance = 'port';
  }
  computeSupply(g);
}
function month(g: Game, nat: string): void {
  g.turn++;
  startPhase(g, nat); endPhase(g, nat);
  for (const f of g.fleets) if (f.nat === nat) f.stance = 'port';
}

describe('corps cut off where only a ship can reach them', () => {
  it('Wake: nothing while stores are long, amber the month before, red when they run out, and one plain line once they have withered', () => {
    const g = war('USA'), wake = g.byName['Wake'], cs = hold(g, 'Wake', 'USA', 3);
    close(g, ['Wake'], ['JAP'], 'USA');
    expect(closedTo(g, wake.seas[0], 'USA')).toBe(true);
    for (const c of cs) expect([c.supplied, storesMonths(g, c)]).toEqual([false, 3]);
    const mine = (): Todo[] => list(g).filter((r) => r.k === `siege:${wake.id}`);
    expect(mine(), 'three months of stores').toEqual([]);

    month(g, 'USA');
    let [x] = mine();
    expect(x).toMatchObject({ t: '3 CORPS CUT OFF ON WAKE', tone: 1 });
    for (const c of cs) { expect(x.tip).toContain(c.name); expect(corpsMood(g, c).restLine).toContain('its stores last 2 months more'); }
    expect(x.tip).toContain('on Wake are cut off from supply. Their stores run out next month, and then they wither to a quarter of their strength: they hold on but cannot attack.');
    // What ends it: the sea to open, or the lift, or that there is none.
    expect(x.tip).toMatch(/The enemy's ships and aircraft hold .+ against your supply ships: a fleet of yours there, strong enough to drive them off, brings the stores in\./);
    expect(x.tip).toMatch(/(take .+ off to .+ this month: BY SEA on the army's tray\.|No ship of yours can take them off this month\.) A press takes them in hand\.$/);
    expect(quietRowClass(x).id).toBe('cut-off');

    month(g, 'USA');
    [x] = mine();
    expect(x).toMatchObject({ t: '3 CORPS CUT OFF ON WAKE', tone: 2 });
    expect(x.tip).toContain('Their stores run out this month, and then they wither');
    for (const c of cs) expect(corpsMood(g, c).restLine).toContain('its stores run out this month');

    month(g, 'USA');
    [x] = mine();
    expect(x.t).toBe('3 CORPS HOLD OUT UNFED ON WAKE');
    expect(x.tone ?? 0).toBe(0);
    expect(x.tip).toContain('They have withered as far as they will, cannot attack and get no drafts until stores reach them by sea.');
    // (The row for corps that will lay down their arms never spoke for them, and does not now.)
    expect(list(g).some((r) => /NO SUPPLIES/.test(r.t))).toBe(false);

    // The enemy gone from the sea, his ships bring the stores and the row goes.
    for (const f of g.fleets) if (f.nat === 'JAP') f.stance = 'port';
    month(g, 'USA');
    expect(cs.every((c) => c.supplied)).toBe(true);
    expect(mine()).toEqual([]);
  }, LONG);

  it('a row a place for three, the first to starve at the head, and one row that counts the others', () => {
    const g = war('JAP'), places = ['Kwajalein', 'Wake', 'Truk', 'Palau', 'Saipan'].filter((p) => g.byName[p]);
    expect(places).toHaveLength(5);
    const cs = places.flatMap((p, i) => hold(g, p, 'JAP', i + 1));
    close(g, places, ['USA', 'UK', 'NED', 'AUS'], 'JAP');
    const out = cutOffPlaces(g, 'JAP', new Set());
    // (Whoever else of Japan's the closed seas starve is counted too: the rows are read against the reading itself.)
    for (const p of places) expect(out.find((x) => x.region === g.byName[p].id)?.corps.length).toBe(places.indexOf(p) + 1);
    for (const c of cs) g.flags[`wither:${c.id}`] = c.reg === g.byName['Truk'].id ? 1 : 2;
    const live = cutOffPlaces(g, 'JAP', new Set()).filter((x) => x.left > 0 && x.left <= 2), rows = list(g).filter((r) => CUT.test(r.t));
    expect(live.length).toBeGreaterThanOrEqual(5);
    expect(rows).toHaveLength(4);
    expect(rows[0]).toMatchObject({ t: '3 CORPS CUT OFF ON TRUK', tone: 2, k: `siege:${g.byName['Truk'].id}` });
    expect(rows.slice(1).map((r) => r.tone)).toEqual([1, 1, 1]);
    const rest = live.slice(3), n = rest.reduce((a, x) => a + x.corps.length, 0);
    expect(rest.length).toBeGreaterThan(1);
    expect(rows[3].t).toBe(`${n} MORE CUT OFF AT ${rest.length} PLACES`);
    // (One place more is named, not counted.)
    const truk = live[0], fourth = cutOffRows(g, 'JAP', [...live.filter((x) => x !== truk).slice(0, 3), truk]);
    expect(fourth).toHaveLength(4);
    expect(fourth[3].t).toBe('3 MORE CUT OFF ON TRUK');
    expect(rows.every((r) => r.t.length <= 34)).toBe(true);
  }, LONG);

  it('the quiet run stops when it comes and again when the stores give out, and withered men never stop it', () => {
    const names = (w: string): boolean => w === 'wake', soon = { k: 'siege:9', t: '3 CORPS CUT OFF ON WAKE', tip: '' }, last = { ...soon, sort: 'last' };
    expect(quietRowSigns([soon], [], names)).toEqual([{ key: 'supplies', why: '3 corps cut off on Wake.' }]);
    expect(quietRowSigns([soon], [quietRowMark(soon)], names)).toEqual([]);
    expect(quietRowSigns([last], [quietRowMark(soon)], names)).toEqual([{ key: 'supplies', why: '3 corps cut off on Wake: their stores run out this month.' }]);
    expect(quietRowSigns([last], [quietRowMark(last)], names)).toEqual([]);
    expect(quietRowSigns([{ k: 'siege:9', t: '3 CORPS HOLD OUT UNFED ON WAKE', tip: '' }], [], names)).toEqual([]);
    expect(UNFED.test('3 CORPS HOLD OUT UNFED ON WAKE')).toBe(true);
  });
});

describe('a force ashore whose harbour is wrecked', () => {
  /**
   * France fallen, and two British corps ashore in the Cotentin with Germans all round them; the harbour of Cherbourg,
   * its town, blown up for so many months (0: whole). As Britain's month opens.
   */
  function cherbourg(months: number): { g: Game; r: Region } {
    const g = war('UK'), r = g.byName['Cotentin'];
    for (const x of g.regions) if (x.owner === 'FRA' && !x.overseas && x.nb.length) { empty(g, x); if (x.ctrl !== 'GER') capture(g, x, 'GER'); }
    g.nations.FRA.alive = false;
    for (const j of r.nb) addCorps(g, 'GER', `Test ${g.regions[j].name}`, 'inf', 3, g.regions[j].name, {});
    hold(g, 'Cotentin', 'UK', 2);
    if (months) wreckPrize(g, r, 'harbour', months);
    next(g);
    return { g, r };
  }
  const next = (g: Game): void => { g.turn++; startPhase(g, 'UK'); };
  const about = (g: Game, r: Region): Todo[] => list(g).filter((y) => y.k === `goto:${r.id}` || y.k === `siege:${r.id}`);

  it('is told which harbour, for how long, what it lives on and what engineers would do, in the rules\' own numbers', () => {
    const { g, r } = cherbourg(7), v = pocketView(g, r.id)!;
    expect(r.ctrl).toBe('UK');
    expect([v.nat, v.left], 'cut off by the rules\' own count').toEqual(['UK', 1]);
    const [x, ...more] = about(g, r);
    expect(more).toEqual([]);
    expect(x).toMatchObject({ k: `goto:${r.id}`, t: 'NO HARBOUR AT CHERBOURG', tone: 1 });
    const out = prizeOut(g, r, 'harbour');
    expect([out, PRIZES.mend]).toEqual([6, 1]);
    expect(x.tip).toBe('The harbour of Cherbourg is wrecked, and no ship can use it for six months more. An engineer corps standing there would have the quays working in three months. None is there now. '
      + 'Until a ship can come in, your two corps ashore live on the stores of Cherbourg, enough for one month more, and then on what they carry. Another harbour taken beside it would feed them too.');
    expect(quietRowClass(x).id).toBe('no-harbour');
    expect(quietRowSigns([x], [], () => false)[0].key).toBe('supplies');
    expect(quietRowSigns([x], [quietRowMark(x)], () => false)).toEqual([]);

    // The months it gives engineers are the rules' own: with a corps of them there the quays work three months on.
    const e = addCorps(g, 'UK', 'Test Engineers', 'eng', 1, 'Cotentin', {});
    expect(about(g, r).some((y) => /NO HARBOUR/.test(y.t)), 'engineers at work').toBe(false);
    // (Kept fed here: with the town's stores spent they would starve with the rest before they were done.)
    const mend = [0, 1, 2].map(() => { endPhase(g, 'UK'); next(g); e.org = 1; e.dead = false; return prizeOut(g, r, 'harbour'); });
    expect(mend).toEqual([4, 2, 0]);
  }, LONG);

  it('with the town\'s stores gone it is one row still: corps cut off, the wreck and all', () => {
    const { g, r } = cherbourg(7);
    next(g);
    const [x, ...more] = about(g, r);
    expect(more).toEqual([]);
    expect(x).toMatchObject({ k: `siege:${r.id}`, t: '2 CORPS CUT OFF IN THE COTENTIN', tone: 1 });
    expect(x.tip).toContain('The harbour of Cherbourg is wrecked, and no ship can use it for five months more.');
    expect(x.tip).toContain('and then they lay down their arms.');
    expect(list(g).some((y) => /NO SUPPLIES/.test(y.t)), 'and not in the row for a march back as well').toBe(false);
  }, LONG);

  it('is not said where the harbour is whole', () => {
    const { g, r } = cherbourg(0);
    expect(about(g, r).filter((y) => /HARBOUR/.test(y.t))).toEqual([]);
  }, LONG);
});

describe('a town his campaign asks for, threatened from the sea', () => {
  const saipan = (g: Game): Todo | undefined => list(g).find((r) => /^SAIPAN IS THREATENED$/.test(r.t));
  it('by a fleet seen off it that outnumbers his own there; and not by a few ships, nor where his own stand', () => {
    const g = war('JAP'), r = g.byName['Saipan'];
    hold(g, 'Saipan', 'JAP', 1);
    for (const f of g.fleets) f.stance = 'port';
    expect(saipan(g)).toBeUndefined();
    const f = g.fleets.filter((x) => x.nat === 'USA').sort((a, b) => (b.ships.dd + b.ships.ca) - (a.ships.dd + a.ships.ca))[0];
    f.zone = r.seas[0]; f.stance = 'patrol';
    const x = saipan(g)!;
    expect(x).toMatchObject({ k: `goto:${r.id}`, tone: 1 });
    expect(x.tip).toMatch(/off Saipan, and your side has fewer ships there to meet it\. Troops can come ashore there from the sea\. Saipan is a town your long campaign, .+, asks for\. You have one corps in it\. More can come only by sea: /);
    expect(goalThreats(g, 'JAP').find((y) => y.region === r.id)).toMatchObject({ how: 'sea', by: 'USA', fleet: f.id });
    const few = { ...f.ships };
    f.ships = { bb: 0, cv: 0, ca: 1, dd: 2, ss: 0 };
    expect(saipan(g), 'three ships').toBeUndefined();
    f.ships = few;
    const mine = g.fleets.filter((y) => y.nat === 'JAP');
    for (const y of mine) { y.zone = r.seas[0]; y.stance = 'patrol'; }
    expect(saipan(g), 'his own fleets lie off it').toBeUndefined();
  }, LONG);
  it('by an island one sea off that the enemy has just taken; and no longer once that is months past', () => {
    const g = war('JAP');
    hold(g, 'Saipan', 'JAP', 1);
    for (const f of g.fleets) f.stance = 'port';
    const truk = g.byName['Truk'];
    empty(g, truk); capture(g, truk, 'USA'); truk.since = g.turn - 1;
    const x = saipan(g)!;
    expect(x.tone).toBe(1);
    expect(x.tip).toMatch(/^The United States took Truk in [A-Z][a-z]+ 194\d, (on the same sea as|one sea from) Saipan\. Troops can come ashore there from the sea\. /);
    truk.since = g.turn - 6;
    expect(saipan(g)).toBeUndefined();
  }, LONG);
});
