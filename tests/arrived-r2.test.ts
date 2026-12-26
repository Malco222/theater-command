// An enemy army that has just come up beside his: the row of the chief's list (src/campaign/arrived.ts). The small
// countries' playtest of 25 December 2026, find 18: eleven German divisions new beside Salonika's seven, nothing on the
// list, and Salonika gone the month after.
// @ts-ignore (node's own module: the test reads a played save from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { ARRIVED_CHANCE, ARRIVED_LEAST, ARRIVED_OVER, STANDS_CHANCE, STANDS_DEAR, arrivals, chanceAgainst, enemyBeside, noteArrivals } from '../src/campaign/arrived';
import { WEAK_ODDS, fallWarning, reading } from '../src/campaign/danger';
import { addCorps, allied, removeCorps } from '../src/campaign/game';
import { sightOf } from '../src/campaign/intel';
import { quietRowClass } from '../src/campaign/quiet';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Row { k: string; t: string; tip: string; tone?: number }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; view(): { todo: Row[] }; act(verb: string): { ok: boolean; note: string }; page(id: string): { sections: { rows: { title: string; buttons: { act: string }[] }[] }[] } } }).TC;
const save = readFileSync('unreal/TheaterCommand/Tools/map_feel/leftempty-ger-apr1940.save.json', 'utf8') as string;
const row = (g: Game): Row | undefined => { TC.load(saveGame(g)); return TC.view().todo.find((r) => r.t.startsWith('A STRONGER ENEMY')); };

/** Germany, April 1940, with nobody but its own men in and beside Antwerp; `up` divisions come to Flanders as the month opens, where `were` stood. */
function flanders(up: number, were = 0, change?: (g: Game, A: Region) => void): { g: Game; A: Region; F: Region } {
  const g = loadGame(save)!, A = g.byName['Antwerp'], F = g.byName['Flanders'];
  for (const j of A.nb) for (const u of [...g.regions[j].units]) if (!allied(g, u.nat, 'GER')) removeCorps(g, u);
  const add = (n: number, name: string): void => { for (let k = 0; k < n; k += 4) addCorps(g, 'FRA', `${name} ${k / 4 + 1}`, 'inf', Math.min(4, n - k), F.id, {}); };
  add(were, 'There');
  const before = enemyBeside(g), held = new Set(g.regions.filter((r) => r.ctrl === 'GER').map((r) => r.id));
  add(up, 'New');
  change?.(g, A);
  noteArrivals(g, before, held);
  return { g, A, F };
}
/** All but so many divisions of the men in Antwerp gone. */
const thin = (divs: number) => (g: Game, A: Region): void => { for (const u of [...A.units, ...(A.garr ?? [])]) removeCorps(g, u); addCorps(g, 'GER', 'The guard', 'inf', divs, A.id, {}); };

/** Strong guards for Luxembourg and Liege, which the French could take in this April too. */
const quiet = (g: Game): void => { for (const name of ['Luxembourg', 'Liege']) for (let k = 0; k < 5; k++) addCorps(g, 'GER', `${name} ${k + 1}`, 'inf', 4, g.byName[name].id, {}); };

describe('an enemy army new beside his ground', () => {
  it('is told in the month it comes, with where it stands, what is there against it and who could help', () => {
    const { g, A, F } = flanders(11, 0, thin(4)), [x] = arrivals(g);
    expect([x.region, x.from, x.by]).toEqual([A.id, F.id, 'FRA']);
    expect(Math.round(x.weight)).toBe(11);
    const r = row(g)!;
    expect([r.k, r.t, r.tone]).toEqual([`siege:${A.id}`, 'A STRONGER ENEMY BESIDE ANTWERP', 1]);
    expect(r.tip).toMatch(/^French troops have come up to Flanders, beside Antwerp, and can attack it next month\. The enemy has about eleven divisions beside it, against four of yours there, and a chance of about \d\d% to take it\. (Nearest|Best) other help: .+ With them there the enemy would /);
    expect(r.tip).toContain('Bring more troops there, dig in, or fall back before it comes.');
    // (Belgium led from the Congo, August 1940: with nobody at Buta there was nothing to dig in or fall back with.)
    const bare = row(flanders(11, 0, (h, B) => { for (const u of [...B.units, ...(B.garr ?? [])]) removeCorps(h, u); }).g)!;
    expect(bare.tip).toMatch(/against nobody of yours there\. (Nearest|Best) help: .+\. (Send troops there before it comes|Raise troops near it \(BUILD\)), or be ready to lose it\./);
    expect(bare.k).toBe(`goto:${A.id}`);
    // A month he does not see tells it by the row's own words.
    expect(quietRowClass(r).id).toBe('arrived');
  });

  // (The newcomer's night playtest of 26 December 2026: France, August 1940, "A STRONGER ENEMY BESIDE PARIS" in amber, and the month after 29 provinces and 34 corps gone with Paris.)
  it('says it red, first and in plain words where the capital, and the country with it, can fall next month', () => {
    const seat = (g: Game, A: Region): void => { g.nations.GER.capital = A.id; g.nations.GER.resilience = 0.3; };
    const todo = (g: Game): Row[] => { TC.load(saveGame(g)); return TC.view().todo; };
    const r = todo(flanders(24, 0, (g, A) => { thin(4)(g, A); seat(g, A); }).g)[0];
    expect([r.t, r.tone]).toEqual(['ANTWERP CAN FALL NEXT MONTH', 2]);
    expect(r.tip).toMatch(/If Antwerp is taken, Germany [^.]+\./);
    expect(r.tip).toMatch(/Bring every corps you can there before it comes, and dig in\./);
    expect(r.tip).not.toMatch(/fall back/);
    expect(quietRowClass(r).key).toBe('danger');
    // Full to the last place: no help is named that finds no room there.
    const full = todo(flanders(60, 0, (g, A) => { thin(1)(g, A); seat(g, A); for (let k = 0; k < 9; k++) addCorps(g, 'GER', `Small ${k + 1}`, 'inf', 1, A.id, {}); }).g)[0];
    expect(full.t).toBe('ANTWERP CAN FALL NEXT MONTH');
    expect(full.tip).toMatch(/Antwerp has no room for one corps more\. Dig in there, and beat the army beside it first if an attack looks fair\./);
    // A capital whose loss the country would bear keeps the row it had.
    const bears = todo(flanders(24, 0, (g, A) => { thin(4)(g, A); g.nations.GER.capital = A.id; }).g).find((y) => /ANTWERP/.test(y.t))!;
    expect([bears.t, bears.tone]).toEqual(['A STRONGER ENEMY BESIDE ANTWERP', 1]);
  });

  // (July 1940, played again: one tank corps beside Paris, too weak alone for any alarm, 37 divisions behind it; Paris fell in seven replays of eight.)
  it('and so where the army beside it is weak alone, and the mass of the enemy stands close behind it', () => {
    const place = (behind: number, more?: (g: Game, A: Region) => void): Game => flanders(0, 2, (g, A) => {
      thin(6)(g, A); g.nations.GER.capital = A.id; g.nations.GER.resilience = 0.3;
      // (Three provinces off, beyond the two his staff could bring corps from, and in his sight.)
      const F = g.byName['Flanders'], one = new Set([A.id, ...A.nb]), two = new Set([...one, ...[...one].flatMap((j) => g.regions[j].nb)]), sight = sightOf(g, 'GER');
      const near = g.regions.filter((r) => !two.has(r.id) && sight[r.id] && r.nb.some((j) => two.has(j)) && r.ctrl === 'FRA');
      expect(near.length).toBeGreaterThan(0);
      for (const r of g.regions) if (r.id !== F.id) for (const u of [...r.units]) if (u.nat === 'FRA' || u.nat === 'UK') removeCorps(g, u);
      for (let k = 0; k < behind; k += 4) addCorps(g, 'FRA', `Behind ${k / 4 + 1}`, 'inf', 4, near[(k / 4) % near.length].id, {});
      more?.(g, A);
    }).g;
    const rows = (g: Game): Row[] => { TC.load(saveGame(g)); return TC.view().todo; };
    const g = place(40), r = reading(g, 'GER')!;
    expect(r.threat!.odds).toBeLessThan(WEAK_ODDS);
    expect(r).toMatchObject({ canFall: true, how: 'taken', mass: { by: 'FRA' } });
    expect(fallWarning(g)!.note).toBe('Bring more troops there: about 42 French divisions stand within three provinces of Antwerp, against 6 in the city.');
    const [x] = rows(g);
    expect([x.t, x.tone]).toEqual(['ANTWERP CAN FALL NEXT MONTH', 2]);
    expect(x.tip).toContain('Far more is close behind: about 42 French divisions stand within three provinces of Antwerp, against 6 in the city.');
    expect(x.tip).not.toMatch(/the enemy would/);
    expect(quietRowClass(x).key).toBe('danger');
    // The heaviest corps that can be there this month, at one press of the page the row opens; and as few as it takes.
    const h2 = place(40, (y) => { for (const [n, d] of [['Small guard', 1], ['Big guard', 6]] as const) addCorps(y, 'GER', n, 'inf', d, y.byName['Ruhr'].id, {}); }), [y] = rows(h2), at = h2.byName['Antwerp'].id;
    expect(y.k).toBe('page:moves');
    expect(y.tip).toMatch(/Big guard in the Ruhr can be there this month: that makes about 12\. Click to open MOVE THE ARMY, where one button sends it\./);
    const send = TC.page('moves').sections.flatMap((z) => z.rows).find((z) => z.buttons.some((b) => b.act === `moves:help:${at}`))!;
    expect(send.title).toBe('Antwerp  \u00B7  threatened');
    expect(TC.act(`moves:help:${at}`)).toMatchObject({ ok: true, note: 'Big guard in the Ruhr is at Antwerp.' });
    expect(TC.view().todo.some((z) => / CAN FALL NEXT MONTH$/.test(z.t))).toBe(false);
    // Less than MASS_ODDS to one, or with the city manned against it: within reach, and no alarm.
    for (const h of [place(20), place(40, (y, A) => { for (let k = 0; k < 2; k++) addCorps(y, 'GER', `Help ${k + 1}`, 'inf', 3, A.id, {}); })]) {
      expect(reading(h, 'GER')).toMatchObject({ canFall: false, mass: null, seat: 'reach' });
      expect(rows(h).some((y) => / CAN FALL NEXT MONTH$/.test(y.t))).toBe(false);
    }
  });

  // (The late wars' third round, 26 December 2026. Germany, May 1944: the Soviet army at Dresden, news in April and the first row of the
  // list, stood there still, strong enough alone to need no mass behind it. The list had PARIS IS THREATENED and no word of Berlin, which fell.)
  it('and so in every month that army stands there, not only in the month it came, and once', () => {
    const seat = (g: Game, A: Region): void => { thin(4)(g, A); A.owner = 'GER'; g.nations.GER.capital = A.id; g.nations.GER.resilience = 0.3; };
    const { g, A } = flanders(0, 24, seat);
    expect(arrivals(g).filter((x) => x.region === A.id)).toEqual([]);
    const r = reading(g, 'GER')!;
    expect([r.canFall, r.mass, r.threat!.odds >= WEAK_ODDS]).toEqual([true, null, true]);
    TC.load(saveGame(g));
    const todo = TC.view().todo, x = todo[0];
    expect([x.t, x.tone]).toEqual(['ANTWERP CAN FALL NEXT MONTH', 2]);
    expect(x.tip).toMatch(/^French troops stand in Flanders, beside Antwerp, and can attack it next month\./);
    expect(x.tip).toMatch(/a chance of about \d\d% to take it\. If Antwerp is taken, Germany /);
    expect(todo.filter((y) => /ANTWERP/.test(y.t))).toHaveLength(1);
    expect(quietRowClass(x).key).toBe('danger');
  });

  // (Mogadishu, January 1945, the last seat of Italy's government: nobody in it, the enemy two marches off, and the list had THE ROAD TO ADDIS ABABA IS OPEN.)
  it('and so where nobody stands beside it yet, but it lies empty within reach', () => {
    const { g, A } = flanders(0, 0, (h, B) => {
      B.owner = 'GER'; h.nations.GER.capital = B.id; h.nations.GER.resilience = 0.3;
      for (const j of [B.id, ...B.nb]) for (const u of [...h.regions[j].units, ...(h.regions[j].garr ?? [])]) removeCorps(h, u);
      const one = new Set([B.id, ...B.nb]), next = h.regions.find((r) => !one.has(r.id) && r.ctrl === 'FRA' && r.nb.some((j) => B.nb.includes(j) && allied(h, h.regions[j].ctrl, 'FRA')))!;
      for (let k = 0; k < 3; k++) addCorps(h, 'FRA', `Two marches off ${k + 1}`, 'inf', 4, next.id, {});
    });
    const w = fallWarning(g)!;
    expect([w.level, !!w.reading.open, w.reading.threat]).toEqual(['fall', true, null]);
    TC.load(saveGame(g));
    const x = TC.view().todo[0];
    expect([x.k, x.t, x.tone]).toEqual([`goto:${A.id}`, 'ANTWERP CAN FALL NEXT MONTH', 2]);
    expect(x.tip).toMatch(/^Antwerp stands empty, two marches from French troops at Lille.*\. If Antwerp is taken, Germany [^.]+\..* Put an army into Antwerp/);
  });

  it('is not told for a front\'s coming and going, for an army that stood there before, or where his own men are a match for it', () => {
    expect(arrivals(flanders(ARRIVED_LEAST - 1, 0, thin(1)).g).filter((x) => !x.stands)).toEqual([]);
    expect(arrivals(flanders(11, 0, thin(10)).g).some((x) => x.region === flanders(0).A.id)).toBe(false);
  });

  // (Moscow, June 1942: 28 divisions beside 22, "a stronger enemy", and not one chance in a hundred of taking it.)
  it('is not told where what he sees there has no real chance against his men, and says the chance where it has', () => {
    const weak = flanders(11, 0, thin(8)), sure = flanders(11, 0, thin(1));
    expect(enemyBeside(weak.g).get(weak.F.id)!).toBeGreaterThan(8 * ARRIVED_OVER);
    expect(arrivals(weak.g).some((x) => x.region === weak.A.id)).toBe(false);
    expect(arrivals(sure.g)[0].chance!).toBeGreaterThan(arrivals(flanders(11, 0, thin(4)).g)[0].chance!);
    expect(arrivals(sure.g)[0].chance!).toBeGreaterThan(ARRIVED_CHANCE);
    // Nobody there: the sentence says so, and no chance is needed.
    expect(row(flanders(11, 0, (h, B) => { for (const u of [...B.units, ...(B.garr ?? [])]) removeCorps(h, u); }).g)!.tip).toContain('against nobody of yours there. ');
  });

  it('goes once he has brought up enough, and with the month', () => {
    const { g, A } = flanders(11, 0, thin(4));
    for (let k = 0; k < 2; k++) addCorps(g, 'GER', `Fresh ${k + 1}`, 'inf', 4, A.id, {});
    expect(arrivals(g).some((x) => x.region === A.id)).toBe(false);
    const next = flanders(11, 0, thin(4)).g;
    next.turn++;
    expect(arrivals(next).filter((x) => !x.stands)).toEqual([]);
    noteArrivals(next, enemyBeside(next), new Set());
    expect(Object.keys(next.flags).filter((k) => k.startsWith('came:'))).toEqual([]);
  });

  // (The campaign playtest of the same day, find 42: Rangoon, Algiers and Tunis fell with the enemy in sight next door and no word.)
  it('a town away from home is told although nobody new came: amber for a month, then a standing row', () => {
    const { g, A } = flanders(0, 11, (h, B) => { thin(2)(h, B); quiet(h); }), [x] = arrivals(g);
    expect(x).toMatchObject({ region: A.id, by: 'FRA', stands: true });
    const r = row(g)!;
    expect([r.t, r.tone]).toEqual(['A STRONGER ENEMY BESIDE ANTWERP', 1]);
    expect(r.tip).toMatch(/^French troops stand in Flanders, beside Antwerp, and can attack it next month\. The enemy has about eleven divisions beside it, against two of yours there, and a chance of about \d\d% to take it\. (Nearest|Best) other help: .+ With (it|them) there the enemy would /);
    expect(quietRowClass(r).id).toBe('arrived');
    // Home ground has its own alarms, and a place worth nothing no row at all.
    const own = flanders(0, 11, (h, B) => { thin(2)(h, B); quiet(h); B.owner = 'GER'; });
    expect(arrivals(own.g)).toEqual([]);
    const bare = flanders(0, 11, (h, B) => { thin(2)(h, B); quiet(h); B.vp = 0; });
    expect(arrivals(bare.g)).toEqual([]);
    // His own men a match for it: nothing.
    expect(arrivals(flanders(0, 11, thin(10)).g).some((y) => y.region === A.id)).toBe(false);
    // Left there a month: the bridge counts it, the amber goes, and no quiet run stops for it again. (Of 36 such towns 14 fell in
    // the row's first month and 4 of the other 26 later: the playtest of 25 December.)
    const old = JSON.parse(saveGame(g)) as { flags: Record<string, unknown> };
    old.flags.todoStood = { [`foe:${A.id}`]: 1 };
    TC.load(JSON.stringify(old));
    const late = TC.view().todo.find((y) => y.t.startsWith('A STRONGER ENEMY'));
    expect(late?.tone).toBeUndefined();
    expect(quietRowClass({ ...r, sort: 'old' }).id).toBe('arrived-old');
  });

  // (The same playtest's evening: Mandalay, Medan, Bangalore and Calcutta were lost to one tank regiment next door and no word,
  // and Singapore stood four months at 54 to 60 chances in a hundred, its coast guns counted as a division.)
  it('a town away from home goes by the chance alone: a regiment beside an empty one is told, and a great harbor from a third on', () => {
    const empty = (h: Game, B: Region): void => { for (const u of [...B.units, ...(B.garr ?? [])]) removeCorps(h, u); quiet(h); };
    const few = flanders(0, 1, (h, B) => { empty(h, B); h.byName['Flanders'].units.find((u) => u.nat === 'FRA')!.str = 0.25; }), [x] = arrivals(few.g);
    expect(x).toMatchObject({ region: few.A.id, stands: true, held: 0 });
    expect(x.weight).toBeLessThan(0.3);
    expect(x.chance!).toBeGreaterThan(0.95);
    expect(row(few.g)!.tip).toMatch(/^French troops stand in Flanders, beside Antwerp, and can attack it next month\. The enemy has less than one division beside it, against nobody of yours there\. /);
    // A chance between a third and what his own staff calls a good attack: told of a great harbor alone.
    const at = (divs: number, vp: number): Game => flanders(0, 11, (h, B) => { thin(divs)(h, B); quiet(h); B.vp = vp; }).g;
    const divs = [2, 3, 4, 5, 6, 7].find((n) => { const g = at(n, 1), c = chanceAgainst(g, g.byName['Antwerp'], sightOf(g))!; return c >= ARRIVED_CHANCE && c < STANDS_CHANCE; })!;
    expect(divs).toBeGreaterThan(0);
    expect([1, STANDS_DEAR - 1, STANDS_DEAR].map((vp) => arrivals(at(divs, vp)).length)).toEqual([0, 0, 1]);
    // The men of a fortress are no troops: they are told as what they are.
    const guns = flanders(0, 4, (h, B) => { empty(h, B); addCorps(h, 'GER', 'Coast guns', 'fort', 1, B.id, {}); });
    expect(arrivals(guns.g)[0]).toMatchObject({ region: guns.A.id, guns: true });
    expect(row(guns.g)!.tip).toContain('against the men of its fortress alone');
  });

  it('what help would change is worked out with it there, and nothing is written', () => {
    const { g, A } = flanders(0, 11, thin(1)), before = saveGame(g), seen = sightOf(g);
    const alone = chanceAgainst(g, A, seen)!, eight = [1, 2].map((k) => { const h = flanders(0).g; return addCorps(h, 'GER', `Help ${k}`, 'inf', 4, h.byName['Rhineland'].id, {}); });
    const with_ = chanceAgainst(g, A, seen, eight)!;
    expect(with_).toBeLessThan(alone);
    expect(saveGame(g)).toBe(before);
    // As the forecast reads it once they stand there.
    for (const c of eight) addCorps(g, 'GER', c.name, 'inf', 4, A.id, {});
    expect(Math.abs(chanceAgainst(g, A, seen)! - with_)).toBeLessThan(0.05);
  });
});
