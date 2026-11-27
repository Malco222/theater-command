// The shore guns (release 2; Brian 26 November 2026 03:49Z, "battleships should be able to bombard coastal towns and
// troops near them"), the review's mends of 26 November 2026, each behind the shore guns' switch ('shoreGuns', held back
// from the ship list); off, every war plays as it did:
//   ruling 8(e)  the staff shells at the rule's own readiness (0.4), not at ai.ready, and holds a fleet back only for a
//                job it has named: a refit its admirals ordered, its staff's named crossing, the gunline of its main effort;
//   ruling 5     a town's garrison is troops ashore, as the corps in its fields are, for every side;
//   the map      a coast lit red that is also the fleet's own harbour, or a port it could make its home, opens the shell
//                card, and the card carries the port's order: no order is lost (the 3D: RightClickOn, the tip, the paint);
//   the web game the tray's figure and the empty list of coasts read the raw bar and the rules' own reasons.
import { describe, expect, it } from 'vitest';
import { atWar, createGame, declareWar, placeName, relocate } from '../src/campaign/game';
import { SHORE, bombardTargets, detach, gunWeight, rawGuns, setShoreGuns, shoreAI, shoreSpot, whyNotBombard } from '../src/campaign/fleets';
import { gunfireOver } from '../src/campaign/gunfire';
import { setHeavySeas } from '../src/campaign/heavyseas';
import { setFog } from '../src/campaign/intel';
import { FLEETS, NAVY, baseTargets, cutOff, cutOffHomeTip, harbourFor, namedCrossingSeas, rebase, sail, zoneOf, type GunLine } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { garrisonOf, joinTown } from '../src/campaign/siege';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, noCoastWhy, orderFleet, stepAI } from '../src/campaign/turn';
import type { Corps, Fleet, Game, Region } from '../src/campaign/types';
import { AIRWAR } from '../src/campaign/air';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
// (Read as text, as the other tests read a source.)
import controller from '../unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignPlayerController.cpp?raw';
import page from '../src/campaign/ui/main.ts?raw';

const B = FLEETS.bombard;
type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
type Button = { label: string; act: string; ok: boolean; tip: string };
type Row = { title: string; lines: string[]; buttons: Button[] };
type Page = { id: string; sections: { heading: string; text: string; rows: Row[] }[] };
type Out = { ok: boolean; note: string; open?: string };
type Hand = { coasts: number[] };

/** A grand campaign with Britain at the table, played until she is at war with Germany and it is her month (seed 3: September 1939). */
function britain(seed = 3): Game {
  const g = startOpen(createGame(seed, 'UK'));
  for (let m = 0; m < 12; m++) {
    let guard = 0;
    while (!humanUp(g) && guard++ < 200) stepAI(g);
    beginHuman(g);
    if (g.nations.UK.atWar.length && g.nations.GER.atWar.includes('UK')) return g;
    endHuman(g);
  }
  throw new Error('Britain never went to war');
}
const named = (g: Game, name: string): Fleet => g.fleets.find((f) => f.name === name)!;
const place = (g: Game, name: string): Region => g.regions.find((r) => r.name === name)!;
/** Puts a corps of `nat` on a province, fit and in the open. */
function put(g: Game, nat: string, r: Region): Corps {
  const c = g.corps.find((x) => x.nat === nat && !x.dead && x.kind === 'inf' && x.reg !== r.id && !x.town && !garrisonOf(g.regions[x.reg]).includes(x))!;
  relocate(g, c, r);
  c.org = 0.9; c.dug = false;
  return c;
}
const linked = (g: Game, a: number, b: number): boolean => g.links.some(([x, y]) => (x === a && y === b) || (x === b && y === a));

describe('the staff\'s bar is the rule\'s own readiness, held back only for a job it has named (ruling 8(e))', () => {
  /** Britain's fleets in harbour, Germany's Battle Fleet on patrol in the North Sea, and no crossing named by Germany or an ally. */
  function germanSea(on: boolean): { g: Game; ger: Fleet; z: number } {
    const g = britain();
    setShoreGuns(g, on);
    setHeavySeas(g, false);
    setFog(g, true);
    const z = zoneOf(g, 'nsea');
    for (const f of g.fleets) if (f.nat === 'UK' || f.nat === 'FRA') sail(g, f, f.home, 'port');
    for (const k of Object.keys(g.flags)) if (k.startsWith('st:aim:') || k.startsWith('st:quay:')) delete g.flags[k];
    const ger = named(g, 'Battle Fleet');
    ger.ships.bb = 6; ger.ready = 1;
    delete ger.shelled;
    expect(sail(g, ger, z, 'patrol')).toBe(true);
    return { g, ger, z };
  }
  /** Enemy troops round Bremen, a German coastal town (ruling 2(a)): the target his staff shells with the switch on. */
  const shells = (g: Game, ger: Fleet, ready: number, gunline: GunLine | null = null): boolean => {
    const h = loadGame(saveGame(g))!;
    const f = h.fleets.find((x) => x.id === ger.id)!;
    f.ready = ready;
    const bremen = place(h, 'Bremen');
    put(h, 'UK', bremen);
    const from = h.shoreReports.length;
    shoreAI(h, 'GER', gunline);
    return h.shoreReports.slice(from).some((x) => x.fleet === f.name);
  };

  it('with the switch on it shells at 0.4, as the player may: a fleet that shelled at 0.8 is not idle until it refits', () => {
    const { g, ger } = germanSea(true);
    expect(namedCrossingSeas(g, 'GER').size).toBe(0);
    for (const r of [0.45, 0.6, 0.7, 0.74, 0.75, 0.9]) expect(shells(g, ger, r)).toBe(true);
    expect(shells(g, ger, B.minReady - 0.01)).toBe(false);
    // The scenario: one shelling at 0.8 leaves it at 0.7, and it shells again the next month.
    expect(B.ready).toBe(0.1);
    expect(shells(g, ger, 0.8 - B.ready)).toBe(true);
  });

  it('with the switch off the staff\'s own bar stands, ai.ready', () => {
    expect(FLEETS.ai.ready).toBe(0.75);
    // Off, a German coast round which British troops stand is no target: Yorkshire, British, with a German corps beside it.
    const { g, ger } = germanSea(false);
    const york = place(g, 'Yorkshire');
    const nb = york.nb.map((j) => g.regions[j]).find((x) => !linked(g, york.id, x.id) && x.ctrl === 'UK')!;
    put(g, 'UK', york);
    put(g, 'GER', nb);
    for (const [r, fired] of [[0.6, false], [0.74, false], [0.75, true]] as const) {
      const h = loadGame(saveGame(g))!;
      h.fleets.find((x) => x.id === ger.id)!.ready = r;
      const from = h.shoreReports.length;
      shoreAI(h, 'GER');
      expect(h.shoreReports.slice(from).some((x) => x.fleet === ger.name && x.region === york.id)).toBe(fired);
    }
  });

  it('a fleet on a sea of its staff\'s named crossing keeps the readiness to give it gunfire after the shelling', () => {
    const { g, ger, z } = germanSea(true);
    const york = place(g, 'Yorkshire'), bremen = place(g, 'Bremen');
    g.flags['st:aim:GER'] = york.id + 1;
    g.flags['st:quay:GER'] = bremen.id + 1;
    expect(namedCrossingSeas(g, 'GER').has(z)).toBe(true);
    // Under the bar after the shelling (0.45 less 0.1): held back for the crossing. Over it: it shells.
    expect(shells(g, ger, 0.45)).toBe(false);
    expect(shells(g, ger, 0.55)).toBe(true);
    // The beach itself (8(d)) is held to the same: the job's own coast is no reason to leave the job short.
    const h = loadGame(saveGame(g))!;
    const f = h.fleets.find((x) => x.id === ger.id)!;
    put(h, 'UK', h.regions[york.id]);
    const from = h.shoreReports.length;
    f.ready = 0.45;
    shoreAI(h, 'GER');
    expect(h.shoreReports.slice(from).some((x) => x.fleet === f.name)).toBe(false);
    f.ready = 0.55;
    shoreAI(h, 'GER');
    expect(h.shoreReports.slice(from).filter((x) => x.fleet === f.name).map((x) => x.region)).toEqual([york.id]);
    expect(f.ready).toBeGreaterThanOrEqual(B.minReady);
  });

  it('a fleet off the coastal battles of its main effort (8(f)) is held back the same way, and only there', () => {
    const { g, ger, z } = germanSea(true);
    const line: GunLine = { seas: new Set([z]), weight: 1, fits: () => true };
    expect(shells(g, ger, 0.45, line)).toBe(false);
    expect(shells(g, ger, 0.55, line)).toBe(true);
    const elsewhere: GunLine = { seas: new Set([zoneOf(g, 'baltic')]), weight: 1, fits: () => true };
    expect(shells(g, ger, 0.45, elsewhere)).toBe(true);
  });

  it('a fleet its admirals sent in to refit stays in until it is fit to sail again (navalAI\'s sortieAt)', () => {
    const { g, ger, z } = germanSea(true);
    for (const f of g.fleets) if (f.nat === 'GER' && f.duty !== 'raid') sail(g, f, f.home, 'port');
    // A German squadron at sea in the North Sea, too light to shell, lets the staff see the coast.
    const scouts = named(g, 'Swinemunde Fleet');
    expect(rawGuns(scouts)).toBeLessThan(SHORE.least);
    expect(sail(g, scouts, z, 'patrol')).toBe(true);
    expect(ger.stance).toBe('port');
    expect(NAVY.ready.sortieAt).toBe(0.75);
    expect(shells(g, ger, NAVY.ready.sortieAt - 0.05)).toBe(false);
    expect(shells(g, ger, NAVY.ready.sortieAt)).toBe(true);
  });
});

describe('a town\'s garrison spots for the guns (ruling 5)', () => {
  /** Malta, British, with no land neighbour; a British squadron of two battleships without carriers on its sea. */
  function malta(): { g: Game; r: Region; bbs: Fleet; home: Fleet } {
    const g = britain();
    setShoreGuns(g, true);
    setHeavySeas(g, false);
    const r = place(g, 'Malta');
    expect(r.ctrl).toBe('UK');
    expect(r.nb.filter((j) => !linked(g, r.id, j))).toEqual([]);
    for (const c of [...r.units]) relocate(g, c, g.regions[g.nations.UK.capital]);
    const home = named(g, 'Home Fleet');
    const bbs = detach(g, home, { bb: 2 })!;
    bbs.zone = r.seas[0]; bbs.stance = 'patrol'; bbs.ready = 1;
    return { g, r, bbs, home };
  }

  it('the corps inside the town are troops ashore, as those in its fields are; fortress crews are not', () => {
    const { g, r, bbs } = malta();
    const P = SHORE.spot;
    expect(shoreSpot(g, bbs, r, ['GER'])).toEqual({ spot: P.base, ashore: false, air: null, closed: false });
    const uk = put(g, 'UK', r);
    expect(shoreSpot(g, bbs, r, ['GER']).ashore).toBe(true);
    r.units.splice(r.units.indexOf(uk), 1);
    joinTown(g, r, uk);
    expect(garrisonOf(r)).toContain(uk);
    expect(r.units).not.toContain(uk);
    // The case ruling 2(a) opened: his own garrison in the town, the enemy in its fields.
    put(g, 'GER', r);
    expect(whyNotBombard(g, bbs, r, 'troops', 'UK')).toBeNull();
    expect(shoreSpot(g, bbs, r, ['GER'])).toEqual({ spot: P.base + P.ashore, ashore: true, air: null, closed: false });
    const kind = uk.kind;
    uk.kind = 'fort';
    expect(shoreSpot(g, bbs, r, ['GER']).ashore).toBe(false);
    uk.kind = kind;
  });

  it('in a storm of the town the defence\'s gunfire is spotted by the garrison, as the attack\'s is by the besiegers', () => {
    const { g, r, bbs } = malta();
    const uk = put(g, 'UK', r);
    r.units.splice(r.units.indexOf(uk), 1);
    joinTown(g, r, uk);
    put(g, 'GER', r);
    const P = SHORE.spot;
    const cover = AIRWAR.ground.cover[r.terrain] ?? 1;
    const gf = gunfireOver(g, new Set(['GER']), new Set(['UK']), r, {}, null)!;
    const k = gf.def.fleets.find((x) => x.id === bbs.id)!;
    expect(k).toBeDefined();
    expect(k.W).toBeCloseTo(gunWeight(g, bbs) * (P.base + P.ashore) * cover, 9);
  });

  it('a garrison in a town that borders the coast by land spots too', () => {
    const g = britain();
    setShoreGuns(g, true);
    const home = named(g, 'Home Fleet');
    const bbs = detach(g, home, { bb: 2 })!;
    const r = place(g, 'Hamburg');
    const nb = r.nb.map((j) => g.regions[j]).find((x) => x.ctrl === 'GER' && !linked(g, r.id, x.id))!;
    expect(shoreSpot(g, bbs, r, ['GER']).ashore).toBe(false);
    const uk = put(g, 'UK', nb);
    nb.units.splice(nb.units.indexOf(uk), 1);
    joinTown(g, nb, uk);
    expect(shoreSpot(g, bbs, r, ['GER']).ashore).toBe(true);
  });
});

describe('a red coast that is also the fleet\'s harbour or a port it could make its home', () => {
  /** The Home Fleet on patrol in the North Sea, a German corps in the fields of a British port on it. */
  function besieged(on: boolean, port: (g: Game, f: Fleet) => Region): { g: Game; home: Fleet; r: Region; before: string } {
    const g = britain();
    setShoreGuns(g, on);
    setHeavySeas(g, false);
    const home = named(g, 'Home Fleet');
    expect(orderFleet(g, home.id, zoneOf(g, 'nsea'), 'patrol')).toBe(true);
    const r = port(g, home);
    put(g, 'GER', r);
    TC().load(saveGame(g));
    return { g, home, r, before: (TC().save() as { text: string }).text };
  }
  const ownBase = (g: Game, f: Fleet): Region => g.regions[f.base];
  const otherPort = (g: Game, f: Fleet): Region => baseTargets(g, f).find((x) => x.seas.includes(f.zone) && x.ctrl === 'UK' && x.id !== f.base)!;

  it('its own harbour: the card opens with the harbour\'s order, the order the map gives, and it is that order', () => {
    const { g, home, r, before } = besieged(true, ownBase);
    expect(r.seas).toContain(home.zone);
    expect(bombardTargets(g, home, 'UK').map((x) => x.id)).toContain(r.id);
    expect((TC().fleetInHand(home.id) as Hand).coasts).toContain(r.id);
    const card = TC().page(`shell:${home.id}:${r.id}`) as Page;
    expect(card.sections[0].heading).toBe('WHAT TO SHELL');
    expect(card.sections[0].rows.map((x) => x.buttons[0].label)).toContain('SHELL THE TROOPS');
    const port = card.sections.find((x) => x.heading === 'OR THE PORT')!;
    expect(port.rows.length).toBe(1);
    expect(port.rows[0].buttons).toEqual([expect.objectContaining({ label: 'INTO HARBOUR HERE', act: `fleet:${home.id}:${home.home}:port`, ok: true })]);
    // (the UI director's words, 26 November 2026 17:57Z: one word for the home port on the row, the line and the button)
    expect(port.rows[0].title).toBe(`${placeName(r.name, true)}: the fleet's home port`);
    expect(port.rows[0].lines).toEqual(['The Home Fleet can come into harbour here instead and lie there for the month: a fleet in harbour refits quickly, but its guns stay silent.']);
    expect(port.rows[0].buttons[0].tip).toBe(`The Home Fleet returns to harbour at ${home.port}.`);
    // The press is the map's own FleetToHarbour order (forceOrder 'fleet:<id>:<home>:port'): the same war after it.
    const out = TC().act(`fleet:${home.id}:${home.home}:port`) as Out;
    expect(out.ok).toBe(true);
    const viaCard = (TC().save() as { text: string }).text;
    TC().load(before);
    expect((TC().forceOrder(`fleet:${home.id}:${home.home}:port`) as Out).ok).toBe(true);
    expect((TC().save() as { text: string }).text).toBe(viaCard);
    expect(loadGame(viaCard)!.fleets.find((x) => x.id === home.id)!.stance).toBe('port');
  });

  it('a port it could make its home: the card gives the home port\'s order, the one FleetToNewBase gives', () => {
    const { g, home, r, before } = besieged(true, otherPort);
    expect(baseTargets(g, home).map((x) => x.id)).toContain(r.id);
    expect((TC().fleetInHand(home.id) as Hand).coasts).toContain(r.id);
    const card = TC().page(`shell:${home.id}:${r.id}`) as Page;
    const port = card.sections.find((x) => x.heading === 'OR THE PORT')!;
    expect(port.rows[0].buttons).toEqual([expect.objectContaining({ label: 'MAKE IT THE HOME PORT', act: `fleetbase:${home.id}:${r.id}`, ok: true })]);
    expect(port.rows[0].title).toBe(`${placeName(r.name, true)}: a friendly port`);
    expect(port.rows[0].lines).toEqual([`The Home Fleet can make ${placeName(r.name)} its home port instead and lie in harbour there for the month. Its guns stay silent.`]);
    const out = TC().act(`fleetbase:${home.id}:${r.id}`) as Out;
    expect(out.ok).toBe(true);
    expect(out.note).toBe(`The Home Fleet moves its base to ${placeName(r.name)} and lies in harbour there for the month.`);
    expect(out.note).toBe(port.rows[0].buttons[0].tip);
    expect(out.open).toBe(`fleet:${home.id}`);
    const viaCard = (TC().save() as { text: string }).text;
    TC().load(before);
    expect((TC().forceOrder(`fleetbase:${home.id}:${r.id}`) as Out).ok).toBe(true);
    expect((TC().save() as { text: string }).text).toBe(viaCard);
    expect(loadGame(viaCard)!.fleets.find((x) => x.id === home.id)!.base).toBe(r.id);
  });

  it('cut off beyond a shut strait with its home port on its side, the card brings it in as the fleet page does', () => {
    // (Italy's 2nd Fleet based at Spanish Morocco, held by Italy here, and out on the seas off Iberia when Italy goes to
    // war with Britain, who holds Gibraltar: cut off, as fleet-cut-off-152 sets it, with its own base on both sides of
    // the strait. A British corps in Spanish Morocco's fields makes the base a red coast.)
    const g = startOpen(createGame(3, 'ITA'));
    for (let k = 0; !humanUp(g) && k < 60; k++) stepAI(g);
    beginHuman(g);
    const f = g.fleets.find((x) => x.nat === 'ITA' && x.name === '2nd Fleet')!;
    const sm = place(g, 'Spanish Morocco');
    sm.ctrl = 'ITA';
    expect(rebase(g, f, sm)).toBe(true);
    expect(sail(g, f, zoneOf(g, 'iberia'), 'patrol')).toBe(true);
    if (!atWar(g, 'ITA', 'UK')) declareWar(g, 'ITA', 'UK');
    setShoreGuns(g, true);
    setHeavySeas(g, false);
    f.ships.bb = Math.max(f.ships.bb, 2);
    f.ready = 0.9;
    put(g, 'UK', sm);
    expect(cutOff(g, f)).toBe(true);
    expect(harbourFor(g, f)?.id).toBe(sm.id);
    TC().load(saveGame(g));
    const before = (TC().save() as { text: string }).text;
    expect((TC().fleetInHand(f.id) as Hand).coasts).toContain(sm.id);
    const card = TC().page(`shell:${f.id}:${sm.id}`) as Page;
    const port = card.sections.find((x) => x.heading === 'OR THE PORT')!;
    const fleetPage = TC().page(`fleet:${f.id}`) as Page & { top: Button[] };
    const back = fleetPage.top.find((b) => b.label === 'RETURN TO HARBOUR')!;
    expect(back).toEqual(expect.objectContaining({ act: `fleet:${f.id}:${f.home}:port`, ok: true, tip: cutOffHomeTip(g, f) }));
    expect(port.rows[0].buttons).toEqual([expect.objectContaining({ label: 'INTO HARBOUR HERE', act: back.act, ok: true, tip: cutOffHomeTip(g, f) })]);
    const out = TC().act(back.act) as Out;
    expect(out.ok).toBe(true);
    expect(loadGame((TC().save() as { text: string }).text)!.fleets.find((x) => x.id === f.id)!.stance).toBe('port');
    TC().load(before);
  });

  it('with the switch off his own ports are never red, and the card has no port rows', () => {
    for (const port of [ownBase, otherPort]) {
      const { home, r } = besieged(false, port);
      expect((TC().fleetInHand(home.id) as Hand).coasts).not.toContain(r.id);
      const card = TC().page(`shell:${home.id}:${r.id}`) as Page;
      expect(card.sections.map((x) => x.heading)).toEqual(['WHAT TO SHELL']);
    }
  });

  it('the 3D follows one order: the pointer, the tip, the paint and the click test the red coast first', () => {
    const body = (from: string, to: string): string => {
      const a = controller.indexOf(from);
      expect(a).toBeGreaterThanOrEqual(0);
      return controller.slice(a, controller.indexOf(to, a));
    };
    const click = body('void ACampaignPlayerController::RightClickOn(', 'bool ACampaignPlayerController::IsBusyForSteps(');
    const coast = click.indexOf('FleetHand.Coasts.Contains(RegionId)');
    expect(coast).toBeGreaterThan(0);
    expect(coast).toBeLessThan(click.indexOf('RegionId == Held->Base'));
    expect(coast).toBeLessThan(click.indexOf('Held->Bases.Contains(RegionId)'));
    const tip = body('Right-click: %s stands in to shell this coast', 'Right-click: %s makes this its home port');
    expect(tip).toMatch(/Held->Base == TipRegion/);
    expect(tip.indexOf('stands in to shell')).toBeLessThan(tip.indexOf('returns to harbour here'));
    expect(controller).toMatch(/The same card can bring it into harbour here instead\./);
    expect(controller).toMatch(/The same card can make this its home port instead\./);
    // the paint: a port that is also a red coast is red only
    const lay = body('void ACampaignPlayerController::LayOutFleet(', 'struct FClass');
    expect(lay).toMatch(/for \(int32 PortRegion : Fleet->Bases\)\s*\{\s*if \(!FleetHand\.bShelled && FleetHand\.Coasts\.Contains\(PortRegion\)\)/);
    // the split made for the card stands when the card's port order goes ahead
    expect(controller).toMatch(/fleetbase:%d:"\), HeldBackFrom/);
  });
});

describe('the web game\'s fleet tray and its list of coasts (ruling 1, 9)', () => {
  it('with the switch on the empty list says the rules\' own reason, the bar on the raw weight', () => {
    const g = britain();
    setShoreGuns(g, true);
    setHeavySeas(g, false);
    const home = named(g, 'Home Fleet');
    expect(orderFleet(g, home.id, home.home, 'port')).toBe(true);
    expect(noCoastWhy(g, home.id)).toBe(whyNotBombard(g, home, g.regions[home.base], undefined, 'UK'));
    expect(noCoastWhy(g, home.id)).toMatch(/is in harbour/);
    // Three cruisers: raw weight 9, under the bar of 10.
    const three = detach(g, home, { ca: 3 })!;
    expect(orderFleet(g, three.id, zoneOf(g, 'nsea'), 'patrol')).toBe(true);
    expect(rawGuns(three)).toBe(9);
    const hamburg = place(g, 'Hamburg');
    put(g, 'GER', hamburg);
    const why = whyNotBombard(g, three, hamburg, undefined, 'UK')!;
    expect(why).toMatch(/raw weight is 9, and 10 is needed/);
    expect(noCoastWhy(g, three.id)).toContain(why);
  });

  it('the tray and the list read the switch, and off they are the lines they were', () => {
    expect(page).toContain("const guns = !pieces ? '' : sg ? (rawGuns(f) >= SHORE.least ? ` · weight of fire ${num(card.guns)}` : '') : card.guns >= FLEETS.bombard.least ? ` · guns ${num(card.guns)}` : '';");
    expect(page).toContain("const none = shoreGunsOn(g) ? esc(noCoastWhy(g, f.id)) : !atSea(f) ? 'In harbour. Send the fleet to sea off an enemy coast first.' : card.guns < FLEETS.bombard.least * 0.5 || f.ships.bb + f.ships.ca <= 0 ? 'Too few heavy guns: shelling a coast is work for battleships and cruisers.' : card.shelled ? 'Its guns have already spoken this month.' : 'No enemy coast on this sea has troops in sight or industry to hit.';");
  });
});
