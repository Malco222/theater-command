// Cities are not stormed from the sea (release 2, src/campaign/cityshore.ts; built 24 December 2026, off until the
// owner answers). The fault, found by playing Japan through a whole Pacific war by hand: in the month war was declared
// a force landed straight into Manila, which two divisions held, and the Philippines were over in one press. Here: the
// refusal and its words, the shores it sends the force to, what is left as it was (an empty city, a city alone on its
// rock, neutral ground round a city, airborne troops), a staff's planned landing, where the rule reads, what the switch
// leaves alone when off, the bridge, and the C++ rows (NOT COMPILED where they were written). And, from the playtest
// by hand of 25 December 2026: the refusal is asked last and tells a player nothing of a city out of his reach; the
// shores it names to him are the ones his own landing card lets this force reach, the best card first.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { addCorps, createGame, removeCorps, setWar } from '../src/campaign/game';
import { NAVY, landCorps, seaPath, whyNotLand } from '../src/campaign/navy';
import { CITYSHORE, cityShoreOn, cityShoreSays, cityShoreSet, cityShut, cityShutLine, planShores, setCityShore, shoresBeside } from '../src/campaign/cityshore';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import type { Corps, Game, Region } from '../src/campaign/types';

const TC = (globalThis as unknown as { TC: {
  load(text: string): unknown; view(): { cityShore: boolean }; act(a: string): { ok: boolean; note: string };
  seaReach(ids: number[]): { ports: number[]; beaches: number[] }; bySeaWhy(ids: number[], to: number): { why: string };
} }).TC;

let world: string;
beforeAll(() => { const g = startOpen(createGame(17, null)); g.flags.hist = 3; world = saveGame(g); }, 300000);

function corps(g: Game, nat: string, at: Region, name: string, divs = 3): Corps {
  const c = addCorps(g, nat, name, 'inf', divs, at.id, {});
  c.divs = divs; c.str = 1; c.ap = c.apMax;
  return c;
}
const empty = (g: Game, r: Region): void => { for (const u of [...r.units, ...((r as { garr?: Corps[] }).garr ?? [])]) removeCorps(g, u); };

/**
 * The whole world in its first month at stop 3, Japan seated and at war with America this very month, a Japanese force
 * on a quay within a landing's reach of Manila, and no navy or air force but Japan's: nothing but the shore decides.
 */
function war(on: boolean): { g: Game; manila: Region; from: Region; c: Corps; line: string } {
  const g = loadGame(world)!;
  if (on) setCityShore(g, true);
  g.human = 'JAP';
  setWar(g, 'JAP', 'USA');
  g.fleets = g.fleets.filter((f) => f.nat === 'JAP');
  for (const f of g.airFleets) if (f.nat !== 'JAP') { f.ftr = 0; f.bmr = 0; }
  g.nations.JAP.sealift = 9;
  const manila = g.byName.Manila;
  const from = g.regions.find((r) => r.owner === 'JAP' && r.ctrl === 'JAP' && !!r.port && !!seaPath(g, 'JAP', r, manila, { max: NAVY.landing.range, surprise: true }))!;
  const c = corps(g, 'JAP', from, 'Landing Force');
  // (What the player is told: the shores this force's own landing card lets it reach, the best card first.)
  const line = 'American troops hold the city of Manila, and no force storms a held city straight from its ships. Land on a shore beside it, at Lingayen, Legaspi or Bataan, and march in.';
  return { g, manila, from, c, line };
}

describe('a landing in a city that enemy troops hold', () => {
  it('Manila is a city on a coast, held, with three shores beside it', () => {
    const { g, manila } = war(true);
    expect(manila.terrain).toBe('urban');
    expect(manila.units.filter((u) => u.nat === 'USA').length).toBeGreaterThan(0);
    expect(manila.nb.map((i) => g.regions[i].name).sort()).toEqual(['Bataan', 'Legaspi', 'Lingayen']);
    expect(cityShut(g, 'JAP', manila)).toBe(true);
    expect(shoresBeside(g, 'JAP', manila).map((r) => r.name).sort()).toEqual(['Bataan', 'Legaspi', 'Lingayen']);
  });
  it('with the rule off the force may land straight into it, as it always could', () => {
    const { g, manila, c } = war(false);
    expect(cityShut(g, 'JAP', manila)).toBe(false);
    expect(cityShutLine(g, 'JAP', manila)).toBeNull();
    expect(whyNotLand(g, [c], manila)).toBeNull();
    expect(landCorps(g, [c], manila).ok).toBe(true);
  });
  it('with it on the landing is refused, in a sentence that names the shores beside the city', () => {
    const { g, manila, from, c, line } = war(true);
    expect(whyNotLand(g, [c], manila)).toBe(line);
    const res = landCorps(g, [c], manila);
    expect([res.ok, res.why]).toEqual([false, line]);
    expect(c.reg).toBe(from.id);
    expect(c.ap).toBe(c.apMax);
  });
  it('the same force lands on a shore beside it, and may march in from there', () => {
    const { g, manila, c } = war(true);
    const shore = shoresBeside(g, 'JAP', manila)[0];
    expect(whyNotLand(g, [c], shore)).toBeNull();
    expect(landCorps(g, [c], shore).ok).toBe(true);
  });
  it('to a staff, which reads no sentence, the shore the fewest enemy divisions hold comes first', () => {
    const { g, manila } = war(true);
    const first = shoresBeside(g, 'JAP', manila);
    for (const r of first) empty(g, r);
    expect(shoresBeside(g, 'JAP', manila).map((r) => r.id)).toEqual([...first].sort((a, b) => a.id - b.id).map((r) => r.id));
    const low = [...first].sort((a, b) => a.id - b.id)[0];
    corps(g, 'USA', low, 'Shore Guard', 2);
    expect(shoresBeside(g, 'JAP', manila)[2].id).toBe(low.id);
  });
  it('with its own side already beside the city, the sentence says to march in from there', () => {
    const { g, manila, c } = war(true);
    const lingayen = g.byName.Lingayen;
    empty(g, lingayen);
    lingayen.ctrl = 'JAP';
    expect(whyNotLand(g, [c], manila)).toBe('American troops hold the city of Manila, and no force storms a held city straight from its ships. March in from Lingayen.');
  });
  it('where every shore beside it is itself a held city, the sentence says to come by land', () => {
    const { g } = war(true);
    const b = g.byName.Baltimore;
    for (const name of ['Baltimore', 'Washington', 'Philadelphia']) if (!g.byName[name].units.some((u) => u.nat === 'USA')) corps(g, 'USA', g.byName[name], `${name} Guard`, 1);
    expect(shoresBeside(g, 'JAP', b)).toEqual([]);
    expect(cityShutLine(g, 'JAP', b)).toBe('American troops hold the city of Baltimore, and no force storms a held city straight from its ships. Come at it by land.');
  });
  it('a held city is no shore beside another: Yokohama is not offered for Tokyo', () => {
    const { g } = war(true);
    const tokyo = g.byName.Tokyo, yokohama = g.byName.Yokohama;
    if (!yokohama.units.some((u) => u.nat === 'JAP')) corps(g, 'JAP', yokohama, 'Yokohama Guard', 1);
    if (!tokyo.units.some((u) => u.nat === 'JAP')) corps(g, 'JAP', tokyo, 'Tokyo Guard', 1);
    const names = shoresBeside(g, 'USA', tokyo).map((r) => r.name);
    expect(names).not.toContain('Yokohama');
    expect(names.length).toBeGreaterThan(0);
    empty(g, yokohama);
    expect(shoresBeside(g, 'USA', tokyo).map((r) => r.name)).toContain('Yokohama');
  });
});

describe('what is left as it was', () => {
  it('an empty city is taken from its quay', () => {
    const { g, manila, c } = war(true);
    empty(g, manila);
    expect(cityShut(g, 'JAP', manila)).toBe(false);
    expect(whyNotLand(g, [c], manila)).toBeNull();
  });
  it('a city alone on its rock is stormed from the sea, there being no other way in', () => {
    const { g } = war(true);
    setWar(g, 'ITA', 'UK');
    const malta = g.byName.Malta;
    if (!malta.units.some((u) => u.nat === 'UK')) corps(g, 'UK', malta, 'Malta Garrison', 1);
    expect([malta.terrain, malta.nb.length]).toEqual(['urban', 0]);
    expect(cityShut(g, 'ITA', malta)).toBe(false);
  });
  it('nor is a city shut that has only a neutral\'s ground round it', () => {
    const { g } = war(true);
    setWar(g, 'JAP', 'UK');
    const singapore = g.byName.Singapore, johore = g.byName.Johore;
    expect(singapore.nb).toEqual([johore.id]);
    expect(cityShut(g, 'JAP', singapore)).toBe(true);
    expect(shoresBeside(g, 'JAP', singapore).map((r) => r.name)).toEqual(['Johore']);
    empty(g, johore);
    johore.ctrl = 'SWE';
    expect(cityShut(g, 'JAP', singapore)).toBe(false);
  });
  it('a province that is no city is landed on as before, however many hold it', () => {
    const { g, c } = war(true);
    const lingayen = g.byName.Lingayen;
    corps(g, 'USA', lingayen, 'Beach Guard');
    expect(lingayen.terrain).not.toBe('urban');
    expect(cityShut(g, 'JAP', lingayen)).toBe(false);
    expect(whyNotLand(g, [c], lingayen)).toBeNull();
  });
  it('airborne troops are never told of it', () => {
    const { g, manila, c, line } = war(true);
    expect(whyNotLand(g, [c], manila)).toBe(line);
    (c as { airborne?: boolean }).airborne = true;
    expect(cityShutLine(g, 'JAP', manila)).not.toBeNull();
    expect(whyNotLand(g, [c], manila) ?? '').not.toContain('storms a held city');
  });
  it('a country at peace with the city\'s holders is told what it always was', () => {
    const { g, manila, from } = war(true);
    const other = corps(g, 'JAP', from, 'Second Force');
    const peace = loadGame(saveGame(g))!;
    expect(cityShut(peace, 'GER', manila)).toBe(false);
    expect(whyNotLand(g, [other], manila)).toBe(war(true).line);
  });
});

describe('what the refusal tells a player (the playtest by hand of 25 December 2026)', () => {
  // (The month after war was declared: no surprise, so the sea and the sky are asked as in any month.)
  const later = (on: boolean) => { const w = war(on); w.g.turn += 1; for (const x of w.g.corps) x.ap = x.apMax; return w; };
  it('is asked last: a force that could not sail there anyway is told what it always was, word for word, held city or not', () => {
    const { g, manila, c } = later(true);
    // A port of Japan's out of a landing's reach of Manila.
    const far = g.regions.find((r) => r.owner === 'JAP' && r.ctrl === 'JAP' && !!r.port && r.seas.length > 0 && !seaPath(g, 'JAP', r, manila, { max: NAVY.landing.range }))!;
    const other = corps(g, 'JAP', far, 'Far Force');
    const on = whyNotLand(g, [other], manila);
    expect(on).not.toBeNull();
    expect(on).not.toContain('hold the city');
    setCityShore(g, false);
    expect(whyNotLand(g, [other], manila)).toBe(on);
    setCityShore(g, true);
    // And with the city emptied, the same words: the answer does not turn on who stands in it.
    empty(g, manila);
    expect(whyNotLand(g, [other], manila)).toBe(on);
    // A force with no shipping at all is told of its shipping, not of the city.
    const { g: g2, manila: m2, c: c2 } = later(true);
    g2.nations.JAP.sealift = 0;
    expect(whyNotLand(g2, [c2], m2)).toBe('Japan has no shipping for a landing.');
    expect(c.nat).toBe('JAP');
  });
  it('a force that has moved this month is told so, not whether the city is held', () => {
    const { g, manila, c } = later(true);
    c.ap = 0;
    expect(whyNotLand(g, [c], manila)).toBe('Only corps that have not moved this month can embark.');
  });
  it('names only the shores this force can land on, the best card first', () => {
    const { g, manila } = war(true);
    const all = shoresBeside(g, 'JAP', manila, true);
    expect(all.map((r) => r.name)).toEqual([...all].sort((a, b) => a.id - b.id).map((r) => r.name));
    const says = (card: (x: Region) => { why: string | null; rank: number }): string => cityShutLine(g, 'JAP', manila, card)!.replace(/^.*ships\. /, '');
    // One shore open to it: that one alone.
    expect(says((x) => (x.name === 'Bataan' ? { why: null, rank: 3 } : { why: 'The Luzon Sea is closed to your troopships.', rank: 0 }))).toBe('Land on a shore beside it, at Bataan, and march in.');
    // All open: by the card's rank, then as the map lists them.
    const rank: Record<string, number> = { Lingayen: 0.01, Bataan: 1.2, Legaspi: 3 };
    expect(says((x) => ({ why: null, rank: rank[x.name] }))).toBe('Land on a shore beside it, at Lingayen, Bataan or Legaspi, and march in.');
    expect(says(() => ({ why: null, rank: 1 }))).toBe(`Land on a shore beside it, at ${all[0].name}, ${all[1].name} or ${all[2].name}, and march in.`);
  });
  it('where the force can land on none of them it says so, with what bars the first as the map lists them', () => {
    const { g, manila } = war(true);
    const all = shoresBeside(g, 'JAP', manila, true).map((r) => r.name);
    const line = cityShutLine(g, 'JAP', manila, (x) => ({ why: `The sea off ${x.name} is closed to your troopships.`, rank: 0 }))!;
    expect(line).toBe(`American troops hold the city of Manila, and no force storms a held city straight from its ships. The shores beside it are ${all[0]}, ${all[1]} and ${all[2]}, and this force can land on none of them this month. ${all[0]}: The sea off ${all[0]} is closed to your troopships.`);
    // One shore beside it, and that one barred.
    for (const name of all.slice(1)) { const r = g.byName[name]; empty(g, r); r.ctrl = 'SWE'; }
    expect(shoresBeside(g, 'JAP', manila, true).map((r) => r.name)).toEqual([all[0]]);
    expect(cityShutLine(g, 'JAP', manila, () => ({ why: 'No.', rank: 0 }))).toBe(`American troops hold the city of Manila, and no force storms a held city straight from its ships. The shore beside it is ${all[0]}, and this force cannot land there this month. No.`);
  });
  it('the order it names them in is the landing card\'s, which follows no count of the troops there he could not read from that card', () => {
    const { g, manila, c, line } = war(true);
    expect(whyNotLand(g, [c], manila)).toBe(line);
    // A strong army set down at Lingayen: the staff's own order puts it last; the player's sentence follows his card.
    corps(g, 'USA', g.byName.Lingayen, 'Beach Army', 9);
    corps(g, 'USA', g.byName.Lingayen, 'Second Beach Army', 9);
    expect(shoresBeside(g, 'JAP', manila)[2].name).toBe('Lingayen');
    const told = whyNotLand(g, [c], manila)!;
    expect(told).toMatch(/^American troops hold the city of Manila, and no force storms a held city straight from its ships\. Land on a shore beside it, at /);
    expect(told.indexOf('Lingayen')).toBeGreaterThan(told.indexOf('Legaspi'));
  });
  it('a computer staff is refused as before, in the staff\'s own words', () => {
    const { g, manila, c } = war(true);
    g.human = 'USA';
    expect(whyNotLand(g, [c], manila)).toBe(cityShutLine(g, 'JAP', manila));
    expect(cityShutLine(g, 'JAP', manila)).toMatch(/at \w+, \w+ or \w+, and march in\.$/);
    expect(landCorps(g, [c], manila).ok).toBe(false);
  });
});

describe('a landing a staff\'s plan names', () => {
  it('goes to the plan\'s own shores first, then to the shores beside a city that is shut', () => {
    const { g, manila } = war(true);
    const beside = shoresBeside(g, 'JAP', manila).map((r) => r.name);
    expect(planShores(g, 'JAP', ['Manila', 'Aparri'])).toEqual(['Manila', 'Aparri', ...beside]);
    expect(planShores(g, 'JAP', ['Manila', beside[1]])).toEqual(['Manila', beside[1], ...beside.filter((n) => n !== beside[1])]);
    expect(planShores(g, 'JAP', ['Nowhere', 'Aparri'])).toEqual(['Nowhere', 'Aparri']);
  });
  it('is the plan\'s own list, the very same, where no city is shut and with the rule off', () => {
    const names = ['Manila', 'Aparri'];
    const on = war(true);
    empty(on.g, on.manila);
    expect(planShores(on.g, 'JAP', names)).toBe(names);
    expect(planShores(war(false).g, 'JAP', names)).toBe(names);
  });
});

describe('where it reads, and what the switch leaves alone', () => {
  it('reads in free play on the whole-world chart at the stops its table names', () => {
    const { g } = war(true);
    expect(CITYSHORE.stops).toEqual([3, 4, 5]);
    expect(cityShoreOn(g)).toBe(true);
    g.flags.hist = 2; expect(cityShoreOn(g)).toBe(false);
    g.flags.hist = 4; expect(cityShoreOn(g)).toBe(true);
    g.flags.hist = 5; expect(cityShoreOn(g)).toBe(true);
    g.flags.open = 0; expect(cityShoreOn(g)).toBe(false);
  });
  it('keeps nothing in a save but its own switch, and nothing at all when off', () => {
    const off = war(false).g, on = war(true).g;
    expect(Object.keys(off.flags).filter((k) => k.includes('cityshore'))).toEqual([]);
    expect(Object.keys(on.flags).filter((k) => k.includes('cityshore'))).toEqual(['cityshore']);
    expect(saveGame(off)).not.toContain('cityshore');
    expect(setCityShore(on, false)).toBe(false);
    expect(saveGame(on)).not.toContain('cityshore');
  });
  it('is shut still after a save', () => {
    const { g, manila, c, line } = war(true);
    const again = loadGame(saveGame(g))!;
    expect(whyNotLand(again, [again.corps.find((x) => x.id === c.id)!], again.regions[manila.id])).toBe(line);
  });
});

describe('the bridge and the C++ rows', () => {
  it('BY SEA refuses the city in the rule\'s own words and offers the shores beside it; the switch turns in any month', () => {
    const { g, manila, c, line } = war(true);
    const shore = shoresBeside(g, 'JAP', manila)[0];
    TC.load(saveGame(g));
    expect(TC.view().cityShore).toBe(true);
    expect(TC.bySeaWhy([c.id], manila.id).why).toBe(line);
    expect(TC.seaReach([c.id]).beaches).not.toContain(manila.id);
    expect(TC.seaReach([c.id]).beaches).toContain(shore.id);
    expect(TC.act('cityshorerule:off').note).toBe(cityShoreSays(false));
    expect(TC.view().cityShore).toBe(false);
    expect(TC.bySeaWhy([c.id], manila.id).why).toBe('');
    expect(TC.seaReach([c.id]).beaches).toContain(manila.id);
    const on = TC.act('cityshorerule:on');
    expect([on.ok, on.note]).toEqual([true, cityShoreSays(true)]);
  });
  it('ships on by the coordinator\'s choice of 26 December 2026, with its row in Options', () => {
    const at = (p: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${p}`, 'utf8');
    const row = at('Release2Ship.cpp').split('\n').find((l) => l.includes('TEXT("cityshore")'))!;
    expect(row).toContain('TEXT("cityshorerule"), true, TEXT("ON for the update after 26 December by the coordinator\'s choice of 26 December 2026, which is not the owner\'s own pick');
    expect(at('Campaign/CampaignPlayerController.cpp')).toContain('Add(TEXT("cityshorerule"), TEXT("Cities are not stormed from the sea")');
    expect(at('Campaign/CampaignPlayerController.cpp')).toContain('Id == TEXT("cityshorerule") ? Now.bCityShore');
    expect(at('Campaign/CampaignSession.cpp')).toContain('TEXT("cityShore"), Out.bCityShore');
    expect(at('Campaign/CampaignView.h')).toContain('bool bCityShore = false;');
    expect(at('Campaign/CampaignOptionShelves.h')).toContain('{ TEXT("cityshorerule"), TEXT("armies") }');
    expect(cityShoreSet(war(false).g)).toBe(false);
  });
});
