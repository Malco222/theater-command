// Neutral harbours are closed (release 2, src/campaign/neutralports.ts; built 24 December 2026, switched on by
// Brian's pick that day). The fault, found by playing whole Pacific wars that day: while Japan and the Soviet Union were at
// peace, Australian troops gathered at Sovetskaya Gavan to land at Kyoto, and America's fleet sailed out of
// Vladivostok into the Tsushima Strait. With the switch on, a friend's harbour is shut to a country's warships and
// troopships while that country fights an enemy the friend is at peace with and that enemy's home coast lies within a
// landing's reach of the harbour. Here: which harbours are shut and which stay open; the month they open; the fleet
// that moves out; the base order refused in a sentence; the landing refused and unplanned; shipping in refused and
// out allowed; the coast watch; the switch off (the same save); the bridge; and the C++ rows that name it (NOT
// COMPILED where they were written).
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { addCorps, createGame, setWar } from '../src/campaign/game';
import {
  NAVY, baseTargets, canShip, coastReport, crossingsOf, harbourFor, landingTargets, navalUpkeep, planCrossing, plannedCrossing, rebase, shipCorps, whyNotLand, whyNotShip,
} from '../src/campaign/navy';
import { NEUTRAL, coastsNear, harbourShut, neutralOn, neutralSet, setNeutral, shutFromLine, shutLine } from '../src/campaign/neutralports';
import { shoreLift } from '../src/campaign/pacific';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { harbourName } from '../src/campaign/towns';
import type { Corps, Fleet, Game, Region } from '../src/campaign/types';

const TC = (globalThis as unknown as { TC: {
  load(text: string): unknown; save(): { text: string }; view(): { neutralports: boolean };
  act(a: string): { ok: boolean; note: string }; r2Ship(ids: string[]): unknown; forceOrder(key: string): { ok: boolean; note: string };
} }).TC;

const SHUT = "Vladivostok is closed to your warships and troopships: the Soviet Union is at peace with Japan, and a neutral's harbour gives no base against Japan's coast. It opens the month the Soviet Union is at war with Japan.";

let world: string;
beforeAll(() => { const g = startOpen(createGame(17, null)); g.flags.hist = 3; world = saveGame(g); }, 300000);

/**
 * The whole world in its first month: America, Australia and the Soviet Union in one alliance, America and Australia
 * at war with Japan, the Soviet Union at war with Germany and at peace with Japan. The switch on unless `on` is false.
 */
function scene(o: { human?: string; on?: boolean } = {}): Game {
  const g = loadGame(world)!;
  for (const n of ['USA', 'SOV', 'UK', 'AUS']) g.nations[n].align = 'allies';
  setWar(g, 'USA', 'JAP');
  setWar(g, 'AUS', 'JAP');
  setWar(g, 'SOV', 'GER');
  if (o.human) g.human = o.human;
  if (o.on !== false) setNeutral(g, true);
  return g;
}
const at = (g: Game, n: string): Region => g.byName[n];
/** A fresh American corps on the quay at a place, with shipping for it. */
function quay(g: Game, n: string, name = 'Quay Corps', divs = 2): Corps {
  g.nations.USA.sealift = Math.max(g.nations.USA.sealift, 3);
  return addCorps(g, 'USA', name, 'inf', divs, at(g, n).id, {});
}
/**
 * The month America's landing ships are in those waters, with its two Pacific fleets at sea in the Sea of Japan: a
 * sea the enemy's fleets hold is closed to troopships whatever this rule says, so the scenes of a landing open it.
 */
function late(g: Game): Game {
  g.turn = Math.max(g.turn, shoreLift(g, 'USA', at(g, 'Kushiro'))?.due ?? 1);
  const sea = at(g, 'Vladivostok').seas[0];
  for (const f of g.fleets) if (f.nat === 'USA' && /Pacific/.test(f.name)) { f.zone = sea; f.station = sea; f.stance = 'patrol'; }
  return g;
}
/** America's Pacific Fleet lying at a harbour as if it had always been based there. */
function based(g: Game, n: string): Fleet {
  const f = g.fleets.find((x) => x.nat === 'USA' && x.name === 'Pacific Fleet')!, r = at(g, n), sea = r.seas[0];
  f.base = r.id; f.port = r.name; f.home = sea; f.zone = sea; f.station = sea; f.stance = 'port'; f.tied = false;
  delete f.passage;
  return f;
}
const afloat = (f: Fleet): number => f.ships.bb + f.ships.cv + f.ships.ca + f.ships.dd + f.ships.ss;

describe('which harbours are shut', () => {
  it('is off in a new war, and then no harbour is shut and the war has no flag for it', () => {
    const g = scene({ on: false });
    expect(neutralSet(g)).toBe(false);
    expect('neutralports' in g.flags).toBe(false);
    for (const r of g.regions) expect(harbourShut(g, 'USA', r)).toBeNull();
  });

  it('shuts Vladivostok and Sovetskaya Gavan to America and Australia, and leaves Murmansk and their own harbours open', () => {
    const g = scene();
    expect(neutralOn(g)).toBe(true);
    for (const nat of ['USA', 'AUS']) {
      expect(harbourShut(g, nat, at(g, 'Vladivostok'))).toEqual({ host: 'SOV', foe: 'JAP' });
      expect(harbourShut(g, nat, at(g, 'Sovetskaya Gavan'))).toEqual({ host: 'SOV', foe: 'JAP' });
      expect(harbourShut(g, nat, at(g, 'Murmansk'))).toBeNull();
    }
    expect(shutLine(g, 'USA', at(g, 'Vladivostok'))).toBe(SHUT);
    // Its own harbours, its holder's own ships, and a country no friend of the holder (closed to it already).
    expect(harbourShut(g, 'USA', at(g, 'Pearl Harbor'))).toBeNull();
    expect(harbourShut(g, 'SOV', at(g, 'Vladivostok'))).toBeNull();
    expect(harbourShut(g, 'JAP', at(g, 'Vladivostok'))).toBeNull();
    // Japan's home coast is what lies in reach of Vladivostok, and no coast of Japan's lies in reach of Murmansk.
    const home = (r: Region): boolean => coastsNear(g, r).some((id) => g.regions[id].owner === 'JAP' && g.regions[id].ctrl === 'JAP' && !g.regions[id].overseas);
    expect(home(at(g, 'Vladivostok'))).toBe(true);
    expect(home(at(g, 'Murmansk'))).toBe(false);
    expect(NEUTRAL.reach).toBe(NAVY.landing.range);
  });

  it('by the same rule shuts Murmansk to a country fighting Germany while the Soviet Union is at peace with Germany', () => {
    const g = loadGame(world)!;
    for (const n of ['SOV', 'UK']) g.nations[n].align = 'allies';
    setWar(g, 'UK', 'GER');
    setNeutral(g, true);
    expect(harbourShut(g, 'UK', at(g, 'Murmansk'))).toEqual({ host: 'SOV', foe: 'GER' });
    expect(harbourShut(g, 'UK', at(g, 'Vladivostok'))).toBeNull();
    setWar(g, 'SOV', 'GER');
    expect(harbourShut(g, 'UK', at(g, 'Murmansk'))).toBeNull();
  });

  it('counts only the great powers its table names, and every enemy with the list empty', () => {
    const g = scene();
    const v = at(g, 'Vladivostok');
    const kept = NEUTRAL.foes;
    expect(kept).toEqual(['GER', 'ITA', 'JAP', 'UK', 'FRA', 'USA', 'SOV']);
    expect(harbourShut(g, 'USA', v)).toEqual({ host: 'SOV', foe: 'JAP' });
    try {
      NEUTRAL.foes = ['GER'];
      expect(harbourShut(g, 'USA', v)).toBeNull();
      NEUTRAL.foes = ['GER', 'JAP'];
      expect(harbourShut(g, 'USA', v)).toEqual({ host: 'SOV', foe: 'JAP' });
      NEUTRAL.foes = [];
      expect(harbourShut(g, 'USA', v)).toEqual({ host: 'SOV', foe: 'JAP' });
    } finally { NEUTRAL.foes = kept; }
  });

  it('reads only in free play on the whole world at the stops its table names', () => {
    const g = scene();
    const v = at(g, 'Vladivostok');
    for (const stop of NEUTRAL.stops) { g.flags.hist = stop; expect(harbourShut(g, 'USA', v), `stop ${stop}`).not.toBeNull(); }
    for (const stop of [1, 2]) { g.flags.hist = stop; expect(harbourShut(g, 'USA', v), `stop ${stop}`).toBeNull(); }
    g.flags.hist = 3;
    delete g.flags.open;
    expect(harbourShut(g, 'USA', v)).toBeNull();
  });

  it('opens them the month the Soviet Union is at war with Japan', () => {
    const g = scene();
    setWar(g, 'SOV', 'JAP');
    for (const n of ['Vladivostok', 'Sovetskaya Gavan']) for (const nat of ['USA', 'AUS']) expect(harbourShut(g, nat, at(g, n))).toBeNull();
    const c = quay(g, 'Pearl Harbor');
    expect(whyNotShip(g, c, at(g, 'Vladivostok')) ?? '').not.toMatch(/closed to your warships/);
  });

  it("leaves America's harbours open to Britain against Germany, and shuts Pearl Harbor to Britain while Japan fights Britain and not America", () => {
    const g = loadGame(world)!;
    for (const n of ['USA', 'UK']) g.nations[n].align = 'allies';
    setWar(g, 'UK', 'GER');
    setNeutral(g, true);
    const east = ['New York', 'Norfolk', 'Boston'].map((n) => g.byName[n]).filter((r) => r && r.port && r.ctrl === 'USA');
    expect(east.length).toBeGreaterThan(0);
    for (const r of east) expect(harbourShut(g, 'UK', r), r.name).toBeNull();
    // Every harbour America holds is open to Britain while Germany is Britain's only enemy America is at peace with.
    const held = g.regions.filter((r) => r.port && r.seas.length > 0 && r.ctrl === 'USA');
    expect(held.filter((r) => harbourShut(g, 'UK', r)).map((r) => r.name)).toEqual([]);
    setWar(g, 'UK', 'JAP');
    expect(harbourShut(g, 'UK', at(g, 'Pearl Harbor'))).toEqual({ host: 'USA', foe: 'JAP' });
    for (const r of east) expect(harbourShut(g, 'UK', r), r.name).toBeNull();
    setWar(g, 'USA', 'JAP');
    expect(harbourShut(g, 'UK', at(g, 'Pearl Harbor'))).toBeNull();
  });
});

describe('warships', () => {
  it('a fleet found based there moves to an open harbour as its month opens, whole, with news for the player alone', () => {
    for (const human of ['USA', '']) {
      const g = scene({ human: human || undefined });
      const f = based(g, 'Vladivostok'), had = afloat(f), fleets = g.fleets.length;
      navalUpkeep(g, 'USA');
      expect(f.base, `seated ${human}`).not.toBe(at(g, 'Vladivostok').id);
      const to = g.regions[f.base];
      expect(to.port && harbourShut(g, 'USA', to) === null).toBe(true);
      // Nothing is interned, sunk or struck off: the fleet is whole and on the list.
      expect(afloat(f)).toBe(had);
      expect(g.fleets.includes(f)).toBe(true);
      expect(g.fleets.length).toBeGreaterThanOrEqual(fleets);
      const news = g.headlines.filter((h) => /leaves Vladivostok/.test(h.text)).map((h) => h.text);
      if (human) expect(news).toEqual([`The Pacific Fleet leaves Vladivostok: the Soviet Union is at peace with Japan and has closed its harbours to warships at war with Japan. Its new base is ${to.name}.`]);
      else expect(news).toEqual([]);
    }
  });

  it('with the switch off the same fleet stays where it is', () => {
    const g = scene({ on: false });
    const f = based(g, 'Vladivostok');
    navalUpkeep(g, 'USA');
    expect(f.base).toBe(at(g, 'Vladivostok').id);
  });

  it('refuses it as a base in a sentence, offers it on no list, and the staff picks another', () => {
    const off = scene({ on: false }), g = scene({ human: 'USA' });
    const v = at(g, 'Vladivostok'), f = g.fleets.find((x) => x.nat === 'USA' && x.name === 'Pacific Fleet')!;
    const fOff = off.fleets.find((x) => x.id === f.id)!;
    expect(baseTargets(off, fOff).some((r) => r.id === v.id)).toBe(true);
    expect(baseTargets(g, f).some((r) => r.id === v.id)).toBe(false);
    expect(baseTargets(g, f).some((r) => r.id === at(g, 'Sovetskaya Gavan').id)).toBe(false);
    expect(baseTargets(g, f).length).toBeGreaterThan(0);
    const was = f.base;
    expect(rebase(g, f, v)).toBe(false);
    expect(rebase(g, f, v, true)).toBe(false);
    expect(f.base).toBe(was);
    TC.load(saveGame(g));
    const out = TC.forceOrder(`fleetbase:${f.id}:${v.id}`);
    expect(out.ok).toBe(false);
    expect(out.note).toBe(SHUT);
    // The staff's own search for a harbour (harbourFor) passes a shut one by, its own base there included.
    const lying = based(scene(), 'Vladivostok');
    const g2 = scene(), f2 = based(g2, 'Vladivostok');
    expect(lying.base).toBe(v.id);
    const pick = harbourFor(g2, f2);
    expect(pick === null || (pick.id !== v.id && harbourShut(g2, 'USA', pick) === null)).toBe(true);
    expect(rebase(off, fOff, off.byName.Vladivostok)).toBe(true);
  });
});

describe('troopships', () => {
  it('no landing sails from a shut harbour and none is planned from it', () => {
    const off = late(scene({ on: false })), g = late(scene());
    const beach = at(g, 'Etorofu'), from = at(g, 'Sovetskaya Gavan');
    const c = quay(g, 'Sovetskaya Gavan', 'Landing Corps', 1), cOff = quay(off, 'Sovetskaya Gavan', 'Landing Corps', 1);
    // Off, the force may sail from the Soviet quay for Japan's own islands, and the staff may name the crossing.
    expect(whyNotLand(off, [cOff], off.byName.Etorofu)).toBeNull();
    expect(landingTargets(off, [cOff]).map((r) => r.name)).toContain('Etorofu');
    expect(crossingsOf(off, 'USA').filter((x) => x.from.owner === 'SOV').length).toBeGreaterThan(0);
    expect(planCrossing(off, 'USA', off.byName['Sovetskaya Gavan'], off.byName.Etorofu)).toBe(true);
    expect(plannedCrossing(off, 'USA')?.from.name).toBe('Sovetskaya Gavan');
    // On, it is refused in a sentence, offered no beach, and no crossing is listed or named from there.
    expect(whyNotLand(g, [c], beach)).toBe("No landing sails from Sovetskaya Gavan: the Soviet Union is at peace with Japan, and a neutral's harbour gives no base against Japan's coast. Ship the troops out to a harbour of your own, or one of a friend who is at war with Japan, and land from there.");
    expect(shutFromLine(g, 'AUS', from)).toMatch(/^No landing sails from Sovetskaya Gavan: the Soviet Union is at peace with Japan/);
    expect(landingTargets(g, [c])).toEqual([]);
    expect(crossingsOf(g, 'USA').filter((x) => x.from.owner === 'SOV')).toEqual([]);
    expect(planCrossing(g, 'USA', from, beach)).toBe(false);
    expect(plannedCrossing(g, 'USA')).toBeNull();
    // A crossing named before the harbour shut is a plan no longer.
    const named = late(scene({ on: false }));
    expect(planCrossing(named, 'USA', named.byName['Sovetskaya Gavan'], named.byName.Etorofu)).toBe(true);
    setNeutral(named, true);
    expect(plannedCrossing(named, 'USA')).toBeNull();
    // From a harbour of its own the rule says nothing.
    const own = quay(g, 'Pearl Harbor', 'Own Corps', 1);
    expect(whyNotLand(g, [own], beach) ?? '').not.toMatch(/No landing sails from/);
  });

  it('ships no corps into one, and still ships a corps out of one to an open harbour', () => {
    const g = scene(), off = scene({ on: false });
    const v = at(g, 'Vladivostok');
    const inbound = quay(g, 'Pearl Harbor', 'Inbound Corps'), inboundOff = quay(off, 'Pearl Harbor', 'Inbound Corps');
    expect(whyNotShip(g, inbound, v)).toBe(SHUT);
    expect(canShip(g, inbound, v)).toBe(false);
    expect(shipCorps(g, inbound, v)).toBe(false);
    expect(whyNotShip(off, inboundOff, off.byName.Vladivostok) ?? '').not.toMatch(/closed to your warships/);
    // Out: no refusal of this rule's to any open harbour, and from one shut harbour to another it is refused.
    const out = quay(g, 'Vladivostok', 'Outbound Corps');
    expect(whyNotShip(g, out, at(g, 'Sovetskaya Gavan'))).toMatch(/^Sovetskaya Gavan is closed to your warships and troopships/);
    const open = g.regions.filter((r) => r.port && r.seas.length > 0 && r.ctrl === 'USA');
    for (const r of open) expect(whyNotShip(g, out, r) ?? '', r.name).not.toMatch(/closed to your warships|No landing sails/);
    const reach = open.filter((r) => canShip(g, out, r));
    expect(reach.length, 'an open harbour within a month of Vladivostok').toBeGreaterThan(0);
    expect(shipCorps(g, out, reach[0])).toBe(true);
  });
});

describe('the coast watch', () => {
  /** Japan at the table, an idle American force on the quay at Sovetskaya Gavan, the landing ships there. */
  const watch = (on: boolean): string[] => {
    const g = late(scene({ human: 'JAP', on }));
    // (The watch names the fullest quay in reach: more corps here than on any quay America has at the start.)
    for (let k = 0; k < NAVY.watch!.corps + 8; k++) quay(g, 'Sovetskaya Gavan', `Quay Corps ${k}`);
    coastReport(g, 'USA');
    return g.headlines.filter((h) => (h.warn === 'Coast watch' || h.head?.startsWith('Coast watch')) && h.nat === 'JAP').map((h) => h.text);
  };

  it('names the quay with the switch off, and is silent about it with the switch on', () => {
    const g = scene();
    const name = harbourName(at(g, 'Sovetskaya Gavan'));
    const off = watch(false), on = watch(true);
    expect(off.length).toBe(1);
    expect(off[0]).toMatch(new RegExp(`^The coast watch reports American shipping gathering at ${name}, with troops on the quays`));
    expect(on.some((t) => t.includes(name) || t.includes('Vladivostok')), on.join(' | ')).toBe(false);
  });
});

describe('the switch', () => {
  it('off is the same save: on and off again leaves no key, and on adds its flag alone', () => {
    const a = scene({ on: false }), b = scene({ on: false });
    const text = saveGame(a);
    setNeutral(b, true);
    const on = loadGame(saveGame(b))!;
    expect(on.flags.neutralports).toBe(1);
    delete on.flags.neutralports;
    expect(saveGame(on)).toBe(text);
    setNeutral(b, false);
    expect('neutralports' in b.flags).toBe(false);
    expect(saveGame(b)).toBe(text);
  });

  it("off, a navy's month is the month it was", () => {
    const a = scene({ on: false }), b = scene({ on: false });
    based(a, 'Vladivostok'); based(b, 'Vladivostok');
    setNeutral(b, true); setNeutral(b, false);
    navalUpkeep(a, 'USA'); navalUpkeep(b, 'USA');
    expect(saveGame(b)).toBe(saveGame(a));
  });

  it('goes on and off by its act, the picture says so, and the ship list can switch it on', () => {
    TC.load(world);
    expect(TC.view().neutralports).toBe(false);
    const on = TC.act('neutralportsrule:on');
    expect(on.ok).toBe(true);
    expect(on.note).toBe(NEUTRAL.says.on);
    expect(TC.view().neutralports).toBe(true);
    expect(loadGame(TC.save().text)!.flags.neutralports).toBe(1);
    const off = TC.act('neutralportsrule:off');
    expect(off.note).toBe(NEUTRAL.says.off);
    expect(TC.view().neutralports).toBe(false);
    expect('neutralports' in loadGame(TC.save().text)!.flags).toBe(false);
    TC.r2Ship(['neutralportsrule']);
    expect(TC.view().neutralports).toBe(true);
    TC.load(world);
    expect(TC.view().neutralports).toBe(false);
  });

  it('says in plain sentences what it does, naming cause and cure', () => {
    for (const k of ['on', 'off', 'shut', 'shutFrom', 'left', 'leftBack']) expect(NEUTRAL.says[k], k).toMatch(/^[A-Z{].*\.$/);
    expect(NEUTRAL.says.shut).toMatch(/It opens the month \{host\} is at war with \{foe\}\./);
    expect(NEUTRAL.says.shutFrom).toMatch(/Ship the troops out/);
    expect(NEUTRAL.stops).toEqual([3, 4, 5]);
  });
});

describe('the C++ rows that name it (not compiled where they were written)', () => {
  it('has its ship list row switched on, by Brian\'s pick, its Options row, its view field and its shelf', () => {
    const src = (p: string): string => (readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string);
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp');
    const cv = src('Campaign/CampaignView.h'), shelves = src('Campaign/CampaignOptionShelves.h');
    expect(ship).toContain('{ TEXT("neutralports"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("neutralportsrule"), true, TEXT("Neutral harbours are closed (neutralports.ts, built 24 Dec 2026): ON since 24 Dec 2026, Brian\'s pick on a card');
    expect(ship.split('\n').find((l) => l.includes('TEXT("neutralports")'))).toMatch(/the C\+\+ rows NOT COMPILED there"\), false \},$/);
    expect(pc).toMatch(/Add\(TEXT\("neutralportsrule"\), TEXT\("Neutral harbou?rs are closed"\), TEXT\("/); // (American on the screen: Tools/american)
    expect(pc).toContain('Now.bNeutralPorts ? TEXT("ON") : TEXT("OFF"), Now.bNeutralPorts);');
    expect(pc).toContain('Id == TEXT("neutralportsrule") ? Now.bNeutralPorts : ');
    expect(pc).toContain('|| Id == TEXT("neutralportsrule")');
    expect(cs).toContain('TryGetBoolField(TEXT("neutralports"), Out.bNeutralPorts)');
    expect(cv).toContain('bool bNeutralPorts = false;');
    expect(shelves).toContain('{ TEXT("neutralportsrule"), TEXT("sea") }');
  });
});
