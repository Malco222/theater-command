// Three more ideas for a town (release 2; Brian 10 December 2026 13:27Z, "yes to all": each ON with its own Options
// switch; src/campaign/railtowns.ts, data/campaign/buildings.json '_rail').
// 1. Rail towns: a town whose line works builds cheaper, and sooner at a junction; a cut line slows its building.
// 2. Evacuate the works: a threatened town's factory goes by train to the safest town its lines reach.
// 3. Builders or soldiers: two corps raised at a town in one month slip its town buildings a month.
// Off, nothing of any of them is read.
import { describe, expect, it } from 'vitest';
import { CIVIC, civicPrice, orderCivic } from '../src/campaign/buildings';
import { offers } from '../src/campaign/arsenal';
import { orderCorps } from '../src/campaign/economy';
import { atWar, createGame, relocate } from '../src/campaign/game';
import { cutRail, mendRail, railsAt, workingFactories } from '../src/campaign/rails';
import {
  evacTarget, evacsOf, evacuateWorks, outnumberedAt, raiseWords, raisedAt, railTerms, railTownOf, railTownsMonth, railWords,
  setBuildersSoldiers, setEvacWorks, setRailTowns, threatened, whyNotEvacuate,
} from '../src/campaign/railtowns';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import type { Build, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

const grand = (human: string | null = 'POL'): Game => startOpen(createGame(5, human));
const line = (id: string) => CIVIC.lines.find((x) => x.id === id)!;
const civicGoing = (g: Game, nat: string, region: number, item = 'market', eta = g.turn + 3): Build => {
  const b: Build = { id: g.nextBuild++, what: 'civic', item, name: `Market hall at ${g.regions[region].name}`, region, ordered: g.turn, eta, cost: 9 };
  g.nations[nat].queue.push(b);
  return b;
};
const home = (g: Game, nat: string): Region[] => g.regions.filter((r) => r.owner === nat && r.ctrl === nat);

describe('three more ideas for a town, switched off', () => {
  it('reads nothing: prices as they were, no evacuation, no slips', () => {
    const g = grand();
    const warsaw = g.regions[g.nations.POL.capital];
    expect(railTownOf(g, warsaw)).toBeNull();
    expect(railTerms(g, warsaw.id, 9, 3)).toEqual({ cost: 9, months: 3 });
    expect(railWords(g, warsaw)).toBeNull();
    expect(whyNotEvacuate(g, 'POL', warsaw.id)).toMatch(/switched off/);
    expect(raiseWords(g, 'POL', warsaw)).toBe('');
    cutRail(g, warsaw.id, 'bombed');
    const b = civicGoing(g, 'POL', warsaw.id);
    const eta = b.eta;
    g.turn += 1;
    railTownsMonth(g, 'POL');
    expect(b.eta).toBe(eta);
    expect(g.evacs).toBeUndefined();
  });
});

describe('rail towns', () => {
  it('a junction builds a fifth cheaper and a month sooner, a station a tenth cheaper; a cut line is slower', () => {
    const g = grand();
    setRailTowns(g, true);
    const towns = home(g, 'POL');
    const junction = towns.find((r) => railTownOf(g, r) === 'junction')!;
    const station = towns.find((r) => railTownOf(g, r) === 'station')!;
    expect(railsAt(junction.id).length).toBeGreaterThanOrEqual(CIVIC.rail.junction.lines);
    expect(railsAt(station.id).length).toBeLessThan(CIVIC.rail.junction.lines);
    const l = line('school');
    const plainCost = l.cost[0], plainMonths = l.months[0];
    expect(civicPrice(g, l, junction.id, 1)).toMatchObject({ cost: Math.round(plainCost * CIVIC.rail.junction.price * 10) / 10, months: plainMonths >= 2 ? plainMonths - 1 : plainMonths });
    expect(civicPrice(g, l, station.id, 1)).toMatchObject({ cost: Math.round(plainCost * CIVIC.rail.station.price * 10) / 10, months: plainMonths });
    expect(railWords(g, junction)!.word).toBe('RAIL JUNCTION');
    expect(railWords(g, station)!.line).toMatch(/cost 10% less\./);
    // the line cut: full price, half again as long
    cutRail(g, station.id, 'bombed');
    expect(railTownOf(g, station)).toBe('cut');
    expect(civicPrice(g, l, station.id, 1)).toMatchObject({ cost: plainCost, months: Math.ceil(plainMonths * CIVIC.rail.cut.slow) });
    expect(railWords(g, station)!.word).toBe('LINE CUT');
  });

  it('what is going up in a town whose line is cut slips a month a month, two at most', () => {
    const g = grand();
    setRailTowns(g, true);
    const town = home(g, 'POL').find((r) => railTownOf(g, r) === 'station')!;
    const b = civicGoing(g, 'POL', town.id, 'market', g.turn + 2);
    const eta = b.eta;
    cutRail(g, town.id, 'bombed');
    for (let k = 0; k < 4; k++) { g.turn += 1; railTownsMonth(g, 'POL'); }
    expect(b.eta).toBe(eta + CIVIC.rail.cut.slip);
    expect(b.slip).toBe(CIVIC.rail.cut.slip);
    // and a line relayed lets the next one through on time
    mendRail(g, town.id);
    const c = civicGoing(g, 'POL', town.id, 'school', g.turn + 2);
    g.turn += 1;
    railTownsMonth(g, 'POL');
    expect(c.eta).toBe(g.turn + 1);
  });
});

describe('evacuate the works', () => {
  it('sends a threatened town\'s factory by train to the safest town its lines reach; it works again on arrival', () => {
    const g = grand();
    setEvacWorks(g, true);
    expect(atWar(g, 'POL', 'GER')).toBe(true);
    const silesia = home(g, 'POL').find((r) => workingFactories(g, r) > 0 && threatened(g, r, 'POL') && r.id !== g.nations.POL.capital)!;
    expect(silesia).toBeTruthy();
    const quiet = home(g, 'POL').find((r) => workingFactories(g, r) > 0 && !threatened(g, r, 'POL'));
    if (quiet) expect(whyNotEvacuate(g, 'POL', quiet.id)).toMatch(/not at .+'s door/);
    expect(whyNotEvacuate(g, 'POL', silesia.id)).toBeNull();
    const to = evacTarget(g, 'POL', silesia.id)!;
    expect(to.owner).toBe('POL');
    expect(threatened(g, to, 'POL')).toBe(false);
    const fac = silesia.fac, there = to.fac;
    expect(evacuateWorks(g, 'POL', silesia.id)!.id).toBe(to.id);
    expect(silesia.fac).toBe(fac - 1);
    expect(evacsOf(g, 'POL')).toEqual([{ nat: 'POL', from: silesia.id, to: to.id, due: g.turn + CIVIC.evac.months }]);
    // one a month from a town
    if (workingFactories(g, silesia) > 0) expect(whyNotEvacuate(g, 'POL', silesia.id)).toMatch(/already left/);
    // it survives a save
    const again = loadGame(saveGame(g))!;
    expect(again.regions[silesia.id].fac).toBe(fac - 1);
    expect(again.evacs).toEqual(g.evacs);
    // on arrival
    for (let k = 0; k < CIVIC.evac.months; k++) { g.turn += 1; railTownsMonth(g, 'POL'); }
    expect(to.fac).toBe(there + 1);
    expect(g.evacs).toBeUndefined();
    const later = loadGame(saveGame(g))!;
    expect(later.regions[to.id].fac).toBe(there + 1);
    expect(later.regions[silesia.id].fac).toBe(fac - 1);
  });

  it('a factory whose town falls before it arrives is lost; a cut line keeps it where it is', () => {
    const g = grand();
    setEvacWorks(g, true);
    const from = home(g, 'POL').find((r) => workingFactories(g, r) > 0 && threatened(g, r, 'POL'))!;
    const to = evacuateWorks(g, 'POL', from.id)!;
    const there = to.fac;
    to.ctrl = 'GER';
    for (let k = 0; k < CIVIC.evac.months; k++) { g.turn += 1; railTownsMonth(g, 'POL'); }
    expect(to.fac).toBe(there);
    expect(g.headlines.some((h) => /was lost: .+ fell before it arrived/.test(h.text))).toBe(true);
    const other = home(g, 'POL').find((r) => workingFactories(g, r) > 0 && threatened(g, r, 'POL') && r.id !== from.id);
    if (other) {
      cutRail(g, other.id, 'bombed');
      expect(whyNotEvacuate(g, 'POL', other.id)).toMatch(/railway is cut/);
    }
  });

  it('a small town whose only factory went by train says why it cannot build another', () => {
    const g = grand();
    setEvacWorks(g, true);
    const town = home(g, 'POL').find((r) => r.terrain !== 'urban' && !r.cap && r.vp < 2 && !r.overseas)!;
    expect(town).toBeTruthy();
    town.fac = 0;
    const why = () => offers(g, 'POL', town.id).find((o) => o.key === 'work:factory')!.why;
    expect(why()).toMatch(/^Factories are built in cities/);
    g.flags[`evf:${town.id}`] = -1;
    expect(why()).toMatch(/^Its factory went by train to the rear/);
  });

  it('the computer sends its works away only where it is outnumbered', () => {
    const g = grand('GER');
    setEvacWorks(g, true);
    const pol = home(g, 'POL').filter((r) => workingFactories(g, r) > 0 && threatened(g, r, 'POL'));
    expect(pol.length).toBeGreaterThan(0);
    const weak = pol.filter((r) => outnumberedAt(g, 'POL', r));
    const before = evacsOf(g, 'POL').length;
    railTownsMonth(g, 'POL');
    expect(evacsOf(g, 'POL').length - before).toBe(weak.some((r) => whyNotEvacuate(g, 'POL', r.id) === null || g.flags[`evt:${r.id}`] === g.turn) ? 1 : 0);
    // strip every German corps from round the Polish towns: nothing outnumbers them, nothing more is sent
    const g2 = grand('GER');
    setEvacWorks(g2, true);
    for (const c of g2.corps.filter((u) => u.nat === 'GER' && !u.dead)) relocate(g2, c, g2.regions[g2.nations.GER.capital]);
    railTownsMonth(g2, 'POL');
    expect(evacsOf(g2, 'POL')).toEqual([]);
  });
});

describe('builders or soldiers', () => {
  it('two corps raised at one town in a month slip its town buildings a month; the board warns before the second', () => {
    const g = grand('GER');
    setBuildersSoldiers(g, true);
    const n = g.nations.GER, at = g.regions[n.capital];
    n.pp = 500;
    const b = orderCivic(g, 'GER', at.id, 'market')!;
    expect(b).toBeTruthy();
    const eta = b.eta;
    expect(raiseWords(g, 'GER', at)).toBe('');
    expect(orderCorps(g, 'GER', 'inf', at.id)).not.toBeNull();
    expect(raisedAt(g, 'GER', at.id)).toBe(1);
    expect(raiseWords(g, 'GER', at)).toMatch(/^One more corps raised at .+ this month/);
    expect(orderCorps(g, 'GER', 'inf', at.id)).not.toBeNull();
    expect(raiseWords(g, 'GER', at)).toMatch(/^2 corps are being raised at/);
    g.turn += 1;
    railTownsMonth(g, 'GER');
    expect(b.eta).toBe(eta + CIVIC.raise.months);
    expect(g.headlines.some((h) => /took the men off its building sites: the market hall will be a month later\./.test(h.text))).toBe(true);
    // the next month: nothing more
    g.turn += 1;
    railTownsMonth(g, 'GER');
    expect(b.eta).toBe(eta + CIVIC.raise.months);
  });

  it('one corps, or support teams, take nobody off the building sites', () => {
    const g = grand('GER');
    setBuildersSoldiers(g, true);
    const n = g.nations.GER, at = g.regions[n.capital];
    n.pp = 500;
    const b = orderCivic(g, 'GER', at.id, 'market')!;
    const eta = b.eta;
    orderCorps(g, 'GER', 'inf', at.id);
    n.queue.push({ id: g.nextBuild++, what: 'corps', kind: 'mg', divs: 1, name: 'MG team', region: at.id, ordered: g.turn, eta: g.turn + 2, cost: 5 } as Build);
    expect(raisedAt(g, 'GER', at.id)).toBe(1);
    g.turn += 1;
    railTownsMonth(g, 'GER');
    expect(b.eta).toBe(eta);
  });
});

describe('the BUILD board and the switches (3D bridge)', () => {
  it('ships ON through the release 2 list; the board names the railway and offers to evacuate a threatened town', () => {
    TC().start({ human: 'POL', view: 'grand', world: true, from: 1 });
    const v = TC().r2Ship(['railtownsrule', 'evacworksrule', 'builderssoldiersrule']);
    expect(v).not.toBeNull();
    expect(v).toMatchObject({ railTowns: true, evacWorks: true, buildersSoldiers: true });
    const b = TC().buildBoard(-1);
    expect(b.railWord).toBe('RAIL JUNCTION');
    expect(b.railLine).toMatch(/railway lines meet at Warsaw/);
    expect(b.raise).toBe('');
    const ev = b.extras.find((x: { key: string }) => x.key === 'evac');
    expect(ev).toBeTruthy();
    expect(ev.choices[0].label).toMatch(/^EVACUATE TO /);
    expect(ev.choices[0].cost).toBe(0);
    const r = TC().act(ev.choices[0].act, b.region);
    expect(r.ok).toBe(true);
    expect(r.note).toMatch(/A factory leaves Warsaw by train for /);
    const after = TC().buildBoard(-1).extras.find((x: { key: string }) => x.key === 'evac');
    expect(after).toMatchObject({ has: true, says: 'ON THE TRAINS' });
    expect(after.line).toMatch(/^1 factory to .+, at work in .+ 1939\./);
    // switched off from OPTIONS
    expect(TC().act('railtownsrule:off', -1).view.railTowns).toBe(false);
    expect(TC().buildBoard(-1).railWord).toBe('');
    expect(TC().act('builderssoldiersrule:off', -1).view.buildersSoldiers).toBe(false);
    expect(TC().act('evacworksrule:off', -1).view.evacWorks).toBe(false);
    expect(TC().buildBoard(-1).extras.some((x: { key: string }) => x.key === 'evac')).toBe(false);
  });
});
