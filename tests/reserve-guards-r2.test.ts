// What the one press for the reserves leaves behind (release 2; the campaign playtest of 25 December 2026, finds 26 to
// 34). Britain, May 1941: the Germans stood two provinces from Mersa Matruh, SEND took the strongest corps in Egypt to
// Mogadishu, five months away, and Cairo fell in September. All three corps of Java left the same month, each harbour
// counting on the troops of the next. What is asked:
//
// 1. A corps near a hard pressed front is not sent on a long march to another; without that front it is.
// 2. A place in front of a town he cannot afford to lose is served before one where the enemy is stronger, and the page
//    names the town.
// 3. An emptied harbour's guard next door stays there itself.
// 4. A province behind an empty border is that border's watch.
// 5. The months on a row are those of the note after the press.
// 6. A country without ships reads what it would have to build, and what that costs; one with ships reads nothing.
// 7. A landing leaves a guard in the harbour it sails from, where the enemy stands beside it.
// 8. The news of a reserve of men running low says how many his ministers have called up since.
// 9. A remnant no order can help is no row of the chief's list.
import { describe, expect, it } from 'vitest';
import { addCorps, atWar, createGame, headline, setWar } from '../src/campaign/game';
import { landReady } from '../src/campaign/goodshores';
import { RESERVE_NEAR, monthsAway, planReserves, sendReserves, shareOut, type FrontPlace } from '../src/campaign/reserves';
import { poolAtStart } from '../src/campaign/manpower';
import { loadGame, saveGame } from '../src/campaign/save';
import { shipsWay, shipsWayWords } from '../src/campaign/shipping';
import { startOpen } from '../src/campaign/staff';
import { cornered } from '../src/campaign/troubleabroad';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Game } from '../src/campaign/types';
import { keepWider, setWider, widerMonth } from '../src/campaign/wider';
import { reserveSections } from '../unreal/TheaterCommand/Rules/moves-page';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

/** Britain's own month, at war with Germany and Italy: one corps each at Cairo, Alexandria and in Palestine, two at Mersa Matruh, two Italian ones at Bardia. */
const START = ((): string => {
  const g = startOpen(createGame(7, 'UK'));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  for (const e of ['GER', 'ITA']) if (!atWar(g, 'UK', e)) setWar(g, 'UK', e);
  return saveGame(g);
})();
const britain = (): Game => loadGame(START)!;
const id = (g: Game, name: string): number => g.byName[name].id;
function put(g: Game, nat: string, name: string, divs: number, where: string): Corps {
  const c = addCorps(g, nat, name, 'inf', divs, g.nations[nat].capital, {}), from = g.regions[c.reg], to = g.byName[where];
  from.units.splice(from.units.indexOf(c), 1);
  c.reg = to.id; to.units.push(c); g.supplyDirty = true;
  return c;
}
const place = (g: Game, name: string, weight: number, more: Partial<FrontPlace> = {}): FrontPlace => ({ region: id(g, name), war: true, foes: 2, weight, dark: false, held: [], coming: [], ...more });
/** Ground on the way from Egypt to the Bosporus, in British hands. */
const ROAD = ['Lebanon', 'Damascus', 'Syria', 'Adana', 'Konya', 'Antalya', 'Anatolia', 'Izmir', 'Bursa', 'Istanbul'];
const open = (g: Game): void => { for (const n of ROAD) { const r = g.byName[n]; for (const c of r.units) c.dead = true; g.corps = g.corps.filter((c) => !c.dead); r.units = []; r.ctrl = 'UK'; } g.supplyDirty = true; };

describe('who the press takes from behind a front', () => {
  it('leaves a corps near a hard pressed front where it is, rather than send it on a march of months', () => {
    const g = britain();
    open(g);
    const c = put(g, 'UK', 'Desert Reserve', 3, 'Alexandria');
    c.ap = 0;
    const far = place(g, 'Istanbul', 6), near = place(g, 'Sidi Barrani', 4);
    const free = shareOut(g, [c], [far]);
    expect(free.goals).toHaveLength(1);
    expect(free.goals[0].months).toBeGreaterThan(RESERVE_NEAR);
    const tied = shareOut(g, [c], [far], [near]);
    expect(tied.goals).toHaveLength(0);
    expect(tied.full).toEqual([c]);
    // (A place close by is another matter, and so is the seat of a government in exile.)
    expect(shareOut(g, [c], [far, place(g, 'Sinai', 1)], [near]).goals.map((x) => x.front.region)).toEqual([id(g, 'Sinai')]);
    expect(shareOut(g, [c], [{ ...far, seat: 3 }], [near]).goals).toHaveLength(1);
  });

  it('serves the place in front of a town he cannot afford to lose before a thinner one, and names the town', () => {
    const g = britain(), c = put(g, 'UK', 'Desert Reserve', 3, 'Alexandria');
    c.ap = 0;
    const other = place(g, 'Transjordan', 8), desert = place(g, 'Sidi Barrani', 4);
    expect(shareOut(g, [c], [desert, other]).goals.map((x) => x.front.region)).toEqual([other.region]);
    expect(shareOut(g, [c], [{ ...desert, covers: id(g, 'Cairo') }, other]).goals.map((x) => x.front.region)).toEqual([desert.region]);
    const row = planReserves(g)!.goals.find((x) => x.front.region === desert.region)!;
    expect(row.front.covers).toBe(id(g, 'Cairo'));
    const page = reserveSections(g, true)[0];
    expect(page.text).toContain('Places in front of Cairo come first');
    expect(page.rows.find((r) => r.title.startsWith('Sidi Barrani'))!.lines.join(' ')).toContain('It covers Cairo.');
  });

  it('keeps the guard of an emptied harbour next door to it', () => {
    // (No ships of his side's and no aircraft: the sea before Egypt is open to the Italians at Tobruk.)
    const g = britain();
    g.fleets = g.fleets.filter((f) => f.nat !== 'UK' && f.nat !== 'FRA');
    for (const a of g.airFleets) if (a.nat === 'UK' || a.nat === 'FRA') { a.ftr = 0; a.bmr = 0; }
    const plan = planReserves(g)!, going = new Set(plan.goals.flatMap((x) => x.send.map((w) => w.c)));
    const here = (name: string): Corps[] => g.byName[name].units.filter((c) => c.nat === 'UK' && !going.has(c));
    expect(going.size).toBeGreaterThan(0);
    // Alexandria: a corps stays in it or beside it.
    expect(['Alexandria', ...g.byName.Alexandria.nb.map((j) => g.regions[j].name)].some((n) => here(n).length > 0)).toBe(true);
  });

  it('counts the troops behind an empty border as its watch', () => {
    const g = britain();
    // (Italy at peace, as in April 1940: four divisions at Bardia, nobody at Sidi Barrani, two corps at Mersa Matruh.)
    for (const [a, b] of [['UK', 'ITA'], ['ITA', 'UK']]) g.nations[a].atWar = g.nations[a].atWar.filter((n) => n !== b);
    for (const n of Object.values(g.nations)) if (n.id !== 'UK' && n.atWar.includes('ITA')) n.atWar = n.atWar.filter((x) => x !== 'ITA');
    g.nations.ITA.atWar = [];
    g.supplyDirty = true;
    const at = g.byName['Mersa Matruh'].units.filter((c) => c.nat === 'UK'), now = planReserves(g)!.now;
    expect(at.length).toBeGreaterThan(0);
    expect(g.byName['Sidi Barrani'].units).toHaveLength(0);
    expect(now.stays.filter((x) => x.why === 'border').flatMap((x) => x.corps).some((c) => at.includes(c))).toBe(true);
  });
});

describe('what the page and the note say', () => {
  it('gives the same months before the press and after it', () => {
    const g = britain();
    open(g);
    const plan = planReserves(g)!, said = new Map(plan.goals.flatMap((x) => x.send.map((w) => [w.c.id, monthsAway(w)] as const)));
    expect([...said.values()].some((n) => n > 0)).toBe(true);
    const did = sendReserves(g, plan, -1);
    for (const w of did.went) expect(w.months, w.c.name).toBe(said.get(w.c.id));
  });

  it('tells a country without ships what it would have to build first', () => {
    const g = britain();
    expect(shipsWay(g, 'UK')).toBeNull();
    expect(shipsWayWords(g, 'UK')).toBe('');
    g.flags.quick = 1;
    g.nations.UK.sealift = 0;
    const w = shipsWay(g, 'UK')!;
    expect(w.yard).toBe(0);
    expect(w.ship).toBeGreaterThan(0);
    expect(shipsWayWords(g, 'UK')).toMatch(/^Troopships built( at .+)? \([\d,]+, to carry one corps a month\) would take them over the sea: order them under BUILD\.$/);
  });

  it('says in the news of a thin reserve how many have been called up since', () => {
    const g = startOpen(createGame(3, 'SWE'));
    for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
    beginHuman(g);
    setWider(g, true);
    keepWider(g, true);
    g.nations.SWE.pc = 500;
    g.flags['mps:SWE'] = poolAtStart(g, 'SWE');
    g.flags['mp:SWE'] = 0;
    const text = 'The reserve of men is running short: 51,000 are left, under 25% of what the war began with.';
    headline(g, 'info', text, 'SWE');
    const came = widerMonth(g);
    const line = g.headlines.find((h) => h.text.startsWith(text))!.text;
    expect(came).toBeGreaterThan(0);
    expect(line).toMatch(/Since then your ministers have called up [\d,]+ more, as you told them to: the reserve holds [\d,]+ now\.$/);
  });

  it('has no row for a remnant that no order can help', () => {
    const g = britain();
    const c = put(g, 'UK', 'Lost Garrison', 3, 'Bir Hakeim');
    g.byName['Bir Hakeim'].ctrl = 'UK';
    for (const n of ['Sidi Barrani', 'Mersa Matruh', 'Siwa', 'El Alamein', 'Qattara Depression']) { const r = g.byName[n]; for (const u of r.units) u.dead = true; r.units = []; r.ctrl = 'ITA'; }
    g.corps = g.corps.filter((u) => !u.dead);
    g.supplyDirty = true;
    c.str = 0.3;
    expect(cornered(g, 'UK').flatMap((x) => x.corps)).toContain(c);
    c.str = 0.06;
    expect(cornered(g, 'UK').flatMap((x) => x.corps)).not.toContain(c);
  });
});

describe('a landing and the harbour it sails from', () => {
  it('leaves the lightest corps that will do, or says what stands beside the harbour', () => {
    const g = britain(), from = g.byName.Alexandria;
    for (const c of [...from.units]) c.dead = true;
    from.units = [];
    g.corps = g.corps.filter((c) => !c.dead);
    const big = [put(g, 'UK', 'First', 4, 'Alexandria'), put(g, 'UK', 'Second', 4, 'Alexandria')], small = put(g, 'UK', 'Third', 2, 'Alexandria');
    for (const c of [...big, small]) c.ap = c.apMax;
    g.nations.UK.sealift = 5;
    // (A shore even two of them would take.)
    const shore = g.regions.find((r) => r.ctrl === 'ITA' && (landReady(g, from.id, r.id)?.chance ?? 0) > 0.95);
    expect(shore).toBeDefined();
    const all = landReady(g, from.id, shore!.id)!;
    expect(all).toMatchObject({ guard: 0, thin: -1 });
    expect(all.corps).toHaveLength(3);
    // An Italian corps of two divisions at El Alamein, next door.
    const foe = put(g, 'ITA', 'Raiders', 2, 'El Alamein');
    g.byName['El Alamein'].ctrl = 'ITA';
    const kept = landReady(g, from.id, shore!.id)!;
    expect(kept.corps).not.toContain(small.id);
    expect(kept).toMatchObject({ guard: 1, thin: -1 });
    // More of them than all three could hold off: nobody stays for that, and the row says it.
    foe.divs = 40;
    expect(landReady(g, from.id, shore!.id)).toMatchObject({ guard: 0, thin: id(g, 'El Alamein') });
  });
});
