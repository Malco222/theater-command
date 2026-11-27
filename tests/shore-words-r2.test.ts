// (Release 2; the shore guns' words, the UI director 26 November 2026 17:57Z and 17:59Z, and the design director's item 9 of
// 17:57Z, on Brian's 03:49Z: "battleships should be able to bombard coastal towns and troops near them".) The card's two
// weights each go by their own name, on and off alike: the headline is the weight of fire, the refusal the raw weight
// against the bar, rounded down. The tip, the note and the fleet's page say the measure, not a ship class. A coast of his
// own side's with no enemy on it says so when the fleet is set down there, the switch on or off. Under the switch: the
// refusals, the plan lines, the report, the note and the OPTIONS notes in her words. None of it is saved with the switches
// off: the identity kit reads the whole save.
import { describe, expect, it } from 'vitest';
import {
  SHORE, bombard, countWords, detach, gunWeight, noEnemyThere, planBombard, rawGuns, seaHeldBy, setShoreGuns, whyNotBombard,
} from '../src/campaign/fleets';
import { allied, atWar, createGame, placeName, relocate } from '../src/campaign/game';
import { setHeavySeas } from '../src/campaign/heavyseas';
import { closedTo, fleetName, sail, zoneOf } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { townName } from '../src/campaign/towns';
import { beginHuman, endHuman, humanUp, noCoastWhy, orderFleet, shellRefusals, stepAI } from '../src/campaign/turn';
import type { Corps, Fleet, Game, Region } from '../src/campaign/types';
import { setWeather, skyAt } from '../src/campaign/weather';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
// (Read as text the way the other tests read a source, Vite's '?raw' import, which tests/ahead/raw.d.ts declares for tsc.)
import controller from '../unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignPlayerController.cpp?raw';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
type Hand = { coasts: number[]; noShell: { region: number; why: string }[] };
type Button = { label: string; act: string; ok: boolean; tip: string };
type Row = { title: string; lines: string[]; buttons: Button[] };
type Page = { headline: string; note: string; sections: { heading: string; text: string; rows: Row[] }[] };
type Out = { ok: boolean; note: string };
const cap = (t: string): string => t[0].toUpperCase() + t.slice(1);
const saved = (): string => (TC().save() as { text: string }).text;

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
const named = (g: Game, name: string, nat?: string): Fleet => g.fleets.find((f) => f.name === name && (!nat || f.nat === nat))!;
const place = (g: Game, name: string): Region => g.regions.find((r) => r.name === name)!;
/** Puts a corps of `nat` on a province, fit and in the open. */
function put(g: Game, nat: string, r: Region): Corps {
  const c = g.corps.find((x) => x.nat === nat && !x.dead && x.kind === 'inf' && x.reg !== r.id)!;
  relocate(g, c, r);
  c.org = 0.9; c.dug = false;
  return c;
}
/** The Home Fleet on patrol in the North Sea, no gale, the shore guns as given. */
function off(on: boolean): { g: Game; home: Fleet; z: number } {
  const g = britain();
  setShoreGuns(g, on);
  setHeavySeas(g, false);
  const home = named(g, 'Home Fleet');
  const z = zoneOf(g, 'nsea');
  expect(orderFleet(g, home.id, z, 'patrol')).toBe(true);
  return { g, home, z };
}
/** His own side's coasts of the fleet's sea with no enemy troops on them. */
const quietCoasts = (g: Game, f: Fleet): Region[] =>
  g.seas[f.zone].coast.map((id) => g.regions[id]).filter((r) => allied(g, f.nat, r.ctrl) && !r.units.some((u) => !u.dead && atWar(g, f.nat, u.nat)));

// ---- Item 9: his own side's coast with no enemy on it --------------------------------------------------------------

describe('a coast of his own side\'s with no enemy on it (the design director\'s item 9)', () => {
  it('the fleet in hand says that no enemy is on that coast, at sea or in harbour, the switch on or off, and the card agrees', () => {
    for (const on of [false, true]) {
      const { g, home } = off(on);
      TC().load(saveGame(g));
      const before = saved();
      const quiet = quietCoasts(g, home);
      expect(quiet.length).toBeGreaterThan(0);
      const told = new Map((TC().fleetInHand(home.id) as Hand).noShell.map((x) => [x.region, x.why]));
      for (const r of quiet) {
        const why = `${placeName(r.name, true)} is not in enemy hands, and no enemy troops stand there.`;
        expect(noEnemyThere(r)).toBe(why);
        expect(told.get(r.id)).toBe(why);
        // the rules' own reason, and the card's, are the same sentence
        expect(whyNotBombard(g, home, r, undefined, 'UK')).toBe(why);
        const card = TC().page(`shell:${home.id}:${r.id}`) as Page;
        expect(card.sections[0].rows).toEqual([]);
        expect(card.sections[0].text).toBe(why);
      }
      // In harbour: the enemy's coasts say it is in harbour, his own quiet ones still that no enemy is there.
      expect(orderFleet(g, home.id, home.home, 'port')).toBe(true);
      TC().load(saveGame(g));
      const moored = new Map((TC().fleetInHand(home.id) as Hand).noShell.map((x) => [x.region, x.why]));
      for (const r of quietCoasts(g, home)) expect(moored.get(r.id)).toBe(noEnemyThere(r));
      const enemy = [...moored].filter(([id]) => atWar(g, 'UK', g.regions[id].ctrl));
      expect(enemy.length).toBeGreaterThan(0);
      for (const [, why] of enemy) expect(why).toMatch(/is in harbour/);
      // Reading it changes nothing in the saved war.
      TC().load(before);
      TC().fleetInHand(home.id);
      for (const r of quiet) TC().page(`shell:${home.id}:${r.id}`);
      expect(saved()).toBe(before);
    }
  });

  it('a coast of his side\'s with enemy troops on it never says that none are there', () => {
    for (const on of [false, true]) {
      const { g, home } = off(on);
      const york = place(g, 'Lincolnshire');
      expect(york.ctrl).toBe('UK');
      expect(york.seas).toContain(home.zone);
      put(g, 'GER', york);
      TC().load(saveGame(g));
      const hand = TC().fleetInHand(home.id) as Hand;
      // off, it cannot be shelled, and the sentence is the shipped one; on, its troops can be shelled
      if (!on) expect(hand.noShell.find((x) => x.region === york.id)?.why).toBe('The enemy does not hold Lincolnshire.');
      else expect(hand.coasts).toContain(york.id);
      expect(shellRefusals(g, home.id, true).find((x) => x.region === york.id)?.why ?? '').not.toMatch(/no enemy troops stand there/);
    }
  });

  it('the web game\'s list of coasts still leaves his quiet coasts out', () => {
    const { g, home } = off(true);
    const quiet = new Set(quietCoasts(g, home).map((r) => r.id));
    expect(shellRefusals(g, home.id).some((x) => quiet.has(x.region))).toBe(false);
    expect(shellRefusals(g, home.id, true).filter((x) => quiet.has(x.region)).length).toBe(quiet.size);
  });

  it('the map tests its harbour and a port it could make its home first, and the general notice last', () => {
    const at = controller.indexOf('void ACampaignPlayerController::RightClickOn(');
    const body = controller.slice(at, controller.indexOf('bool ACampaignPlayerController::IsBusyForSteps()', at));
    const base = body.indexOf('RegionId == Held->Base'), bases = body.indexOf('Held->Bases.Contains(RegionId)');
    const noShell = body.indexOf('FleetHand.NoShell.Find(RegionId)'), general = body.indexOf('A fleet keeps to the sea');
    expect(Math.min(base, bases, noShell, general)).toBeGreaterThan(0);
    expect(base).toBeLessThan(noShell);
    expect(bases).toBeLessThan(noShell);
    expect(noShell).toBeLessThan(general);
  });
});

// ---- 0: the two weights, each by its own name ------------------------------------------------------------------------

describe('the card\'s two weights, each by its own name, on and off alike', () => {
  it('the headline is the weight of fire; the refusal the raw weight, rounded down, against the bar', () => {
    for (const on of [false, true]) {
      const { g, home } = off(on);
      const r = place(g, 'Hamburg');
      put(g, 'GER', r);
      // One battleship, two cruisers and eight destroyers (Force H's mix): raw weight 19.2, under the bar of 20 with the
      // switch off. One battleship, three cruisers and two destroyers: 19.8, which must never read "20, and 20 is needed".
      const h = detach(g, home, { bb: 1, ca: 2, dd: 8 })!, near = detach(g, home, { bb: 1, ca: 3, dd: 2 })!;
      const light = detach(g, home, { ca: 3, dd: 2 })!;
      expect([rawGuns(h), rawGuns(near), rawGuns(light)].map((x) => Math.round(x * 10) / 10)).toEqual([19.2, 19.8, 9.8]);
      if (!on) {
        expect(whyNotBombard(g, h, r, 'troops')).toBe(`${cap(fleetName(h))} has too few heavy guns to shell a coast: their raw weight is 19, and 20 is needed (two battleships, or seven cruisers).`);
        expect(whyNotBombard(g, near, r, 'troops')).toBe(`${cap(fleetName(near))} has too few heavy guns to shell a coast: their raw weight is 19, and 20 is needed (two battleships, or seven cruisers).`);
      } else {
        expect(whyNotBombard(g, h, r, 'troops')).toBeNull();
        expect(whyNotBombard(g, light, r, 'troops')).toBe(`${cap(fleetName(light))} has too few heavy guns to shell a coast: their raw weight is 9, and ${SHORE.least} is needed (one battleship, or four cruisers).`);
      }
      TC().load(saveGame(g));
      const card = TC().page(`shell:${h.id}:${r.id}`) as Page;
      expect(card.headline).toBe(`${h.name}: weight of fire ${Math.round(gunWeight(g, h))}`);
      if (!on) expect(card.sections[0].text).toBe(whyNotBombard(g, h, r, undefined, 'UK'));
      const fleet = TC().page(`shell:${home.id}:${r.id}`) as Page;
      expect(fleet.headline).toBe(`Home Fleet: weight of fire ${Math.round(gunWeight(g, home))}`);
    }
  });

  it('a fleet named for itself takes no article', () => {
    const { g, home } = off(false);
    const r = place(g, 'Hamburg');
    put(g, 'GER', r);
    const h = detach(g, home, { bb: 1, ca: 2, dd: 8 }, 'Force H')!;
    expect(whyNotBombard(g, h, r, 'troops')).toMatch(/^Force H has too few heavy guns to shell a coast: their raw weight is 19, and 20 is needed/);
  });

  it('counts in words to ten, in figures from 11', () => {
    expect([0, 1, 2, 4, 7, 10, 11, 23].map(countWords)).toEqual(['no', 'one', 'two', 'four', 'seven', 'ten', '11', '23']);
  });

  it('off, the saved shelling keeps its lines as they were: the plan\'s Guns line, the report\'s sentences', () => {
    const { g, home } = off(false);
    const r = place(g, 'Hamburg');
    put(g, 'GER', r);
    const rep = bombard(g, home, r, 'troops')!;
    const guns = rep.lines.find((l) => l.label === 'Guns')!;
    expect(guns.effect).toBe(`Weight of fire ${Math.round(rep.guns)}: a battleship counts 10, a cruiser 3`);
    expect(rep.lines.map((l) => l.label)).not.toContain('Heavy guns');
    expect(rep.result).not.toMatch(/hit the battleship/);
  });
});

// ---- 1: what ships without the switch ------------------------------------------------------------------------------

describe('the tip, the note and the fleet\'s page say the measure (ships without the switch)', () => {
  /** The Home Fleet on patrol in the North Sea, and a German coast there whose town alone can be shelled. */
  function offTheTown(): { g: Game; home: Fleet; r: Region } {
    const { g, home } = off(false);
    const r = g.seas[home.zone].coast.map((id) => g.regions[id]).find((x) => {
      const can = planBombard(g, home, x, undefined, 'UK').can;
      return x.ctrl === 'GER' && can.town && !can.troops && !can.city;
    });
    if (!r) throw new Error('no coast held for its town alone');
    return { g, home, r };
  }
  const TIP = 'The guns fall on the town\'s works and the troops behind them, and break down the defences an army must storm.';

  it('the town\'s row, on the card and on the fleet\'s page', () => {
    const { g, home, r } = offTheTown();
    TC().load(saveGame(g));
    const before = saved();
    const card = TC().page(`shell:${home.id}:${r.id}`) as Page;
    expect(card.note).toBe('A fleet with enough heavy guns can stand in to an enemy coast and shell it: the enemy troops there, the defences of its town, or the docks and works of its city. The weight of its guns decides how much they do, and a fortress on the coast shoots back.');
    const page = TC().page(`fleet:${home.id}`) as Page;
    const row = page.sections.find((x) => x.heading === 'COASTS TO SHELL')!.rows.find((x) => x.title === r.name)!;
    expect(row.buttons.find((b) => b.label === 'SHELL THE DEFENCES')!.tip).toBe(TIP);
    const plan = planBombard(g, home, r, 'town', 'UK');
    expect(plan.town!.works).toBeGreaterThanOrEqual(0.5);
    expect(row.lines).toContain(`The shelling would break down about ${Math.round(plan.town!.works)}% of ${townName(r)}'s works.`);
    expect(saved()).toBe(before);
  });
});

// ---- 2: under the switch -----------------------------------------------------------------------------------------------

describe('under the shore guns', () => {
  it('a sea the enemy holds: one form for each cause, its fleets, its aircraft, or both', () => {
    const { g, home, z } = off(true);
    setWeather(g, false);
    const r = place(g, 'Hamburg');
    put(g, 'GER', r);
    const ger = named(g, 'Battle Fleet', 'GER');
    const base = loadGame(saveGame(g))!;
    // Its fleets: a great German fleet in the North Sea, and no more aircraft than it has.
    expect(sail(g, ger, z, 'patrol')).toBe(true);
    ger.ships.bb = 80;
    expect(seaHeldBy(g, z, 'UK')).toBe('ships');
    expect(whyNotBombard(g, home, r, 'troops')).toBe('The enemy\'s fleets hold the North Sea: the Home Fleet cannot stand in to the coast this month.');
    // Its aircraft: no German ship at sea there, and a German air force many times what it is.
    const a = loadGame(saveGame(base))!;
    for (const f of a.fleets) if (f.nat === 'GER' && f.zone === z) f.stance = 'port';
    a.nations.GER.air *= 400;
    expect(closedTo(a, z, 'UK')).toBe(true);
    expect(seaHeldBy(a, z, 'UK')).toBe('air');
    expect(whyNotBombard(a, named(a, 'Home Fleet'), a.regions[r.id], 'troops')).toBe('Enemy aircraft hold the sky over the North Sea: the Home Fleet cannot stand in to the coast under them this month.');
    // Both: each would hold it alone.
    const b = loadGame(saveGame(a))!;
    const bger = named(b, 'Battle Fleet', 'GER');
    expect(sail(b, bger, z, 'patrol')).toBe(true);
    bger.ships.bb = 80;
    expect(seaHeldBy(b, z, 'UK')).toBe('both');
    expect(whyNotBombard(b, named(b, 'Home Fleet'), b.regions[r.id], 'troops')).toBe('The enemy\'s ships and aircraft hold the North Sea: the Home Fleet cannot stand in to the coast this month.');
    // An open sea is held by nobody.
    expect(seaHeldBy(base, z, 'UK')).toBeNull();
  });

  it('a gale over its sea, with the fleet\'s own name', () => {
    const { g, home } = off(true);
    const r = place(g, 'Hamburg');
    put(g, 'GER', r);
    const h = detach(g, home, { bb: 1, ca: 2, dd: 8 }, 'Force H')!;
    setHeavySeas(g, true);
    expect(whyNotBombard(g, h, r, 'troops')).toBe('A gale blows over the North Sea: Force H cannot stand in to the coast this month.');
  });

  it('the plan lines: the raw weight against the bar, the weight of fire, the spotting and the batteries', () => {
    const { g, home } = off(true);
    const r = place(g, 'Hamburg');
    put(g, 'GER', r);
    r.fort = { lv: 4, vs: [] };
    const plan = planBombard(g, home, r, 'troops');
    const line = (label: string) => plan.lines.find((l) => l.label === label)!;
    expect(line('Heavy guns')).toEqual({ label: 'Heavy guns', value: `Raw weight ${Math.floor(rawGuns(home))}: 10 is needed to shell a coast`, effect: 'A battleship counts 10, a cruiser 3, a destroyer 0.4' });
    expect(line('Weight of fire')).toEqual({ label: 'Weight of fire', value: `${Math.round(plan.guns)}`, effect: 'The raw weight, scaled by its navy\'s quality, its readiness and its fuel: what the shells do goes by this' });
    const sp = plan.spot!.spot;
    expect(line('Spotting').effect).toBe(sp >= 1 ? 'The troops take all that the guns can do to them' : `The troops take about ${Math.round(sp * 100)}% of what the guns could do to them`);
    expect(line('Shore batteries').value).toBe(`Fortress level 4: guns of weight ${Math.round(plan.batteries!)}`);
    expect(line('Shore batteries').effect).toBe(`About ${Math.round(plan.reply * 100)}% of the cruisers and destroyers that stand in are likely to be sunk; the batteries do not sink battleships, but their fire costs the fleet about ${Math.round(plan.wear! * 100)}% more of its readiness`);
    // The town or city: the works' share.
    const city = planBombard(g, home, r, 'city');
    const works = city.lines.find((l) => l.label === 'Spotting')!.effect;
    expect(works).toMatch(/^The works take (about \d+% of what the guns could do to them|all that the guns can do to them)$/);
    // The card's fortress line says the rule as the plan line does.
    TC().load(saveGame(g));
    const card = TC().page(`shell:${home.id}:${r.id}`) as Page;
    expect(card.sections[0].rows[0].lines[1]).toMatch(/ The batteries do not sink battleships, but their fire costs the fleet about \d+% more of its readiness\.$/);
  });

  it('the spotting under a closed sky names the aircraft kept down', () => {
    const { g } = off(true);
    const r = place(g, 'Hamburg');
    put(g, 'GER', r);
    let closedAt = -1;
    for (let t = 1; t < 80 && closedAt < 0; t++) {
      const h = loadGame(saveGame(g))!;
      h.turn = t;
      setWeather(h, true);
      if (skyAt(h, r.id) === 'closed') closedAt = t;
    }
    expect(closedAt).toBeGreaterThan(0);
    const h = loadGame(saveGame(g))!;
    h.turn = closedAt;
    setWeather(h, true);
    const plan = planBombard(h, named(h, 'Home Fleet'), h.regions[r.id], 'troops');
    expect(plan.spot!.closed).toBe(true);
    expect(plan.lines.find((l) => l.label === 'Spotting')!.value).toBe('Nobody ashore or overhead to see the fall of shot; its carriers\' aircraft cannot fly under the closed sky');
    expect(plan.lines.find((l) => l.label === 'Spotting')!.effect).toBe(`The troops take about ${Math.round(SHORE.spot.base * 100)}% of what the guns could do to them`);
  });

  it('the report: the batteries hit the battleship, or the battleships, and sank none', () => {
    for (const bbs of [1, 2]) {
      const { g, home } = off(true);
      const r = place(g, 'Hamburg');
      put(g, 'GER', r);
      r.fort = { lv: 4, vs: [] };
      const sq = detach(g, home, { bb: bbs })!;
      const plan = planBombard(g, sq, r, 'troops');
      const rep = bombard(g, sq, r, 'troops')!;
      const pct = `${Math.round(plan.wear! * 100)}%`;
      expect(rep.result).toContain(bbs === 1
        ? ` The shore batteries hit the battleship but did not sink it, and cost the fleet ${pct} more of its readiness.`
        : ` The shore batteries hit the battleships but sank none of them, and cost the fleet ${pct} more of its readiness.`);
    }
  });

  it('the card\'s note, and the notes of the OPTIONS rows', () => {
    const { g, home } = off(true);
    const r = place(g, 'Hamburg');
    put(g, 'GER', r);
    TC().load(saveGame(g));
    const card = TC().page(`shell:${home.id}:${r.id}`) as Page;
    expect(card.note).toBe('A fleet with enough heavy guns can stand in to a coast and shell it: the enemy\'s troops there, whoever holds the ground, the defences of an enemy town, or the docks and works of an enemy city. The weight of its guns decides how much they do; someone to see the fall of shot makes them tell; a fortress on the coast shoots back.');
    expect((TC().act('shoregunsrule:on') as Out).note).toBe('The shore guns are on: one battleship, or four cruisers, can shell a coast, and enemy troops on a coast can be shelled whoever holds the ground. Someone ashore or overhead to see the fall of shot makes the shells tell, and battleships\' shells reach troops under shelter. A gale, or an enemy holding the sea or the sky over it, keeps the ships from standing in. A fortress\'s batteries wear battleships and sink lighter ships. Fleets off a coast give gunfire to your army\'s battles there, and only the guns off a beach raise a landing against a defended shore.');
    expect((TC().act('shoregunsrule:off') as Out).note).toBe('The shore guns are off: shelling a coast, and landings, are as before.');
    expect((TC().act('staffkeepsordersrule:on') as Out).note).toBe('Your orders are your own: where your admirals run the navy, they leave alone every fleet you have ordered yourself or made into a task force, at sea or in harbour, and every fleet they send out says why. No staff sends out the surface ships of a navy whose government is treating for peace.');
    expect((TC().act('staffkeepsordersrule:off') as Out).note).toBe('Your admirals take fleets as before: they may shell a coast with a fleet at sea that you ordered yourself, and they give orders to your task forces once you hand them the navy again.');
  });

  it('the web game\'s list of coasts: one other coast, or a count of them in words', () => {
    const { g, home, z } = off(true);
    const three = detach(g, home, { ca: 3 })!;
    expect(orderFleet(g, three.id, z, 'patrol')).toBe(true);
    const r = place(g, 'Hamburg');
    put(g, 'GER', r);
    const tail = (f: Fleet): string => {
      const refused = shellRefusals(g, f.id);
      const said = [...new Set(refused.map((x) => x.why))].slice(0, 3);
      const rest = refused.filter((x) => !said.includes(x.why)).length;
      return rest === 0 ? '' : rest === 1 ? ' Nor can one other coast of the North Sea be shelled, for a reason of its own.' : ` Nor can ${countWords(rest)} other coasts of the North Sea be shelled, each for its own reason.`;
    };
    const all = shellRefusals(g, three.id);
    expect(all.length).toBeGreaterThan(3);
    expect(noCoastWhy(g, three.id).endsWith(tail(three))).toBe(true);
    expect(tail(three)).not.toBe('');
    // Four coasts, each refused for a reason of its own: one other.
    const sea = g.seas[z];
    const keep = [...new Map(all.map((x) => [x.why, x.region])).values()].slice(0, 4);
    expect(keep.length).toBe(4);
    g.seas = g.seas.map((s, i) => (i === z ? { ...s, coast: keep } : s));
    expect(noCoastWhy(g, three.id).endsWith(' Nor can one other coast of the North Sea be shelled, for a reason of its own.')).toBe(true);
    g.seas = g.seas.map((s, i) => (i === z ? sea : s));
  });
});
