// The enemy's secret services and buyers under your fog (release 2; Brian, 16 December 2026: "have the other countries
// go off what they can see or know with spies or intel from their allies" and "i dont want them to have an advantage vs
// the player and have the same type of fog of war impact"). Behind g.flags.staffFog. The gate: off, each of these reads
// the true map as it always did; on, a computer country acts on what it could know:
//   - it builds radio-detection vans once it has met his agents (a catch, or the alarm of an attempt), not because one
//     works unnoticed on its ground;
//   - its saboteurs go for an airfield only where its side knows air groups of his to be, and leave a railway out only
//     where they know it to be cut;
//   - it believes a dummy army only where its side can see the province, at its own guess of a corps;
//   - it weighs what goods are worth to a rival by that rival's books, or without them by what the map shows.
import { describe, expect, it } from 'vitest';
import { setStaffFog, staffEye, countWorth, underFog } from '../src/campaign/staffknows';
import { createGame } from '../src/campaign/game';
import { SIGHT, cutKnownTo, plotAim, sightOf } from '../src/campaign/intel';
import { computerVans, hasVans, setRadioRule } from '../src/campaign/spycraft';
import { SPYOPS, phantoms, setDummyRule } from '../src/campaign/spyops';
import { realShare } from '../src/campaign/staffchecks';
import { setAirPiece } from '../src/campaign/airversion';
import { cutRail, onNet } from '../src/campaign/rails';
import { rowsOf, startBargains, worthTo } from '../src/campaign/bargains';
import { income } from '../src/campaign/economy';
import { wealthOf } from '../src/campaign/trade';
import { atkPower } from '../src/campaign/ai';
import { startOpen } from '../src/campaign/staff';
import { KIND, type Agent, type AirReport, type Game } from '../src/campaign/types';

/** A grand campaign with Britain in the player's seat, at war with Germany. */
const war = (fog: boolean): Game => {
  const g = startOpen(createGame(7, 'UK'));
  setStaffFog(g, fog);
  return g;
};
const plant = (g: Game, at: string): Agent => {
  const a: Agent = { id: g.intel.next++, nat: 'UK', name: `Test ${g.intel.next}`, xp: 0, reg: g.byName[at].id, ready: g.turn, mission: 'watch', born: g.turn - 5 };
  g.intel.agents.push(a);
  return a;
};
/** What the services aim at over many months' draws: how many plots of each kind, and the fields picked. */
const aims = (g: Game): { airfield: number; other: number; fields: Set<number> } => {
  const out = { airfield: 0, other: 0, fields: new Set<number>() };
  const t = g.turn;
  for (let k = 0; k < 300; k++) {
    g.turn = t + k;
    const a = plotAim(g, 'UK', 'GER');
    if (a?.kind === 'airfield') { out.airfield++; out.fields.add(a.reg); } else if (a) out.other++;
  }
  g.turn = t;
  return out;
};

describe('radio-detection vans', () => {
  it('with the switch off a country builds them as soon as an agent of his works on its ground, noticed or not', () => {
    const g = war(false);
    setRadioRule(g, true);
    g.nations.GER.pp = 500;
    plant(g, 'Ruhr');
    computerVans(g, 'UK');
    expect(hasVans(g, 'GER')).toBe(true);
  });
  it('under the fog it builds them only once it has met his agents: a catch, or the alarm of an attempt', () => {
    const g = war(true);
    setRadioRule(g, true);
    expect(underFog(g, 'GER')).toBe(true);
    g.nations.GER.pp = 500;
    const a = plant(g, 'Ruhr');
    computerVans(g, 'UK');
    expect(hasVans(g, 'GER')).toBe(false);
    // An alarm on somebody else's ground tells Germany nothing.
    const paris = g.byName.Paris ?? g.regions.find((r) => r.ctrl === 'FRA')!;
    g.intel.heat[paris.id] = g.turn + 2;
    computerVans(g, 'UK');
    expect(hasVans(g, 'GER')).toBe(false);
    // An attempt at the Ruhr raised the alarm there (intel.ts attempt): now it knows somebody is at work.
    g.intel.heat[a.reg] = g.turn + 2;
    computerVans(g, 'UK');
    expect(hasVans(g, 'GER')).toBe(true);
    expect(g.flags['spymet:GER']).toBe(g.turn);
    // And a catch alone is enough, as it always was.
    const h = war(true);
    setRadioRule(h, true);
    h.nations.GER.pp = 500;
    h.flags['spycaught:GER'] = h.turn;
    computerVans(h, 'UK');
    expect(hasVans(h, 'GER')).toBe(true);
  });
  it('remembers the alarm until it can pay', () => {
    const g = war(true);
    setRadioRule(g, true);
    g.nations.GER.pp = 0;
    g.intel.heat[g.byName.Ruhr.id] = g.turn + 1;
    computerVans(g, 'UK');
    expect(hasVans(g, 'GER')).toBe(false);
    delete g.intel.heat[g.byName.Ruhr.id];
    g.turn += 3;
    g.nations.GER.pp = 500;
    computerVans(g, 'UK');
    expect(hasVans(g, 'GER')).toBe(true);
  });
});

describe('where his saboteurs go', () => {
  /** Britain's groups on her home fields, none of them in Germany's sight. */
  const home = (g: Game): Game['airFleets'] => g.airFleets.filter((f) => f.nat === 'UK' && f.ship === undefined && f.base >= 0 && g.regions[f.base].owner === 'UK' && g.regions[f.base].ctrl === 'UK' && !g.regions[f.base].overseas);

  it('with the switch off they pick a field by the groups that really stand on it', () => {
    const g = war(false);
    setAirPiece(g, 'field', true);
    expect(home(g).length).toBeGreaterThan(1);
    const a = aims(g);
    expect(a.airfield).toBeGreaterThan(0);
    for (const id of a.fields) expect(home(g).some((f) => f.base === id)).toBe(true);
  });
  it('under the fog no plot goes for a field whose groups the service knows nothing of', () => {
    const g = war(true);
    setAirPiece(g, 'field', true);
    const s = sightOf(g, 'GER');
    expect(home(g).every((f) => s[f.base] !== SIGHT.full)).toBe(true);
    const a = aims(g);
    expect(a.airfield).toBe(0);
    expect(a.other).toBeGreaterThan(0);
  });
  it('and goes only for the field of a group its side has met in the air', () => {
    const g = war(true);
    setAirPiece(g, 'field', true);
    const f = home(g)[0], target = g.regions.find((r) => r.ctrl === 'GER' && r.owner === 'GER')!;
    const ger = g.airFleets.find((x) => x.nat === 'GER' && x.ship === undefined)!;
    const rep = {
      id: 1, turn: g.turn, mission: 'bomb', region: target.id, zone: -1, attNat: 'UK', defNat: 'GER',
      att: [{ nat: 'UK', fleet: f.name, id: f.id, base: f.base, leader: null, ftr: 0, bmr: 80, lostFtr: 0, lostBmr: 6 }],
      def: [{ nat: 'GER', fleet: ger.name, id: ger.id, base: ger.base, leader: null, ftr: 60, bmr: 0, lostFtr: 3, lostBmr: 0 }],
      won: false, hits: 0, text: '',
    } as unknown as AirReport;
    g.airReports = [rep];
    const a = aims(g);
    expect(a.airfield).toBeGreaterThan(0);
    expect([...a.fields]).toEqual([f.base]);
  });
  it('a railway is left out only where the service knows it to be cut', () => {
    const g = war(true);
    const s = sightOf(g, 'GER');
    const line = g.regions.filter((r) => r.ctrl === 'UK' && r.owner === 'UK' && !r.overseas && onNet(r.id) && s[r.id] !== SIGHT.full);
    expect(line.length).toBeGreaterThan(2);
    // Torn up by his own troops, out of its sight: it does not know.
    expect(cutRail(g, line[0].id, 'retreat')).toBe(true);
    expect(cutKnownTo(g, 'GER', line[0].id)).toBe(false);
    // Blown by saboteurs or bombed: its own side did it.
    expect(cutRail(g, line[1].id, 'saboteurs')).toBe(true);
    expect(cutKnownTo(g, 'GER', line[1].id)).toBe(true);
    expect(cutRail(g, line[2].id, 'bombed')).toBe(true);
    expect(cutKnownTo(g, 'GER', line[2].id)).toBe(true);
    // The player's own country, and everybody with the switch off, read the truth.
    expect(cutKnownTo(g, 'UK', line[0].id)).toBe(true);
    setStaffFog(g, false);
    expect(cutKnownTo(g, 'GER', line[0].id)).toBe(true);
  });
});

describe('his dummy armies', () => {
  const dummy = (g: Game, reg: number): void => {
    setDummyRule(g, true);
    (g.intel.dummies ??= []).push({ id: 1, nat: 'UK', reg, from: g.turn, until: g.turn + 3 } as unknown as NonNullable<Game['intel']['dummies']>[number]);
  };
  it('with the switch off are believed anywhere, at his army\'s true average', () => {
    const g = war(false);
    const far = g.regions.find((r) => r.ctrl === 'UK' && r.owner === 'UK' && !r.overseas)!;
    dummy(g, far.id);
    const p = phantoms(g, 'GER').get(far.id)!;
    const mine = g.corps.filter((c) => c.nat === 'UK' && !c.dead && c.kind !== 'fort');
    expect(p).toBeCloseTo(SPYOPS.dummy.corps * mine.reduce((t, c) => t + atkPower(g, c), 0) / mine.length, 6);
  });
  it('under the fog are believed only where the staff\'s side can see the province, at its own guess of a corps', () => {
    const g = war(true);
    const s = sightOf(g, 'GER');
    const unseen = g.regions.find((r) => r.ctrl === 'UK' && r.owner === 'UK' && !r.overseas && s[r.id] === SIGHT.none)!;
    dummy(g, unseen.id);
    expect(phantoms(g, 'GER').size).toBe(0);
    const seen = g.regions.find((r) => (r.ctrl === 'UK' || r.ctrl === 'FRA') && s[r.id] === SIGHT.full)!;
    g.intel.dummies![0].reg = seen.id;
    const eye = staffEye(g, 'GER', 'cautious')!;
    expect(phantoms(g, 'GER').get(seen.id)).toBeCloseTo(countWorth(g, eye, 'UK', SPYOPS.dummy.corps) * KIND.inf.atk, 6);
    // (Nothing of it is his army's true average: make his corps giants, and the staff's guess does not move.)
    const before = phantoms(g, 'GER').get(seen.id)!;
    for (const c of g.corps) if (c.nat === 'UK' && s[c.reg] === SIGHT.none) { c.xp = 1; c.str = 1; c.org = 1; }
    expect(phantoms(g, 'GER').get(seen.id)).toBeCloseTo(before, 6);
    // The player's own seat is never asked.
    expect(phantoms(g, 'UK').size).toBe(0);
  });
  it('the real defenders\' share is taken from the staff\'s own reckoning of them', () => {
    const g = war(true);
    expect(realShare(g, [], 10, 30)).toBeCloseTo(0.75, 6);
    expect(realShare(g, [], 10, 0)).toBe(0);
    expect(realShare(g, [], 0, 30)).toBe(1);
  });
});

describe('a rival\'s worth in a bid', () => {
  it('is weighed by its books, or without them by what the map shows of its ground', () => {
    const g = war(true);
    startBargains(g);
    const row = rowsOf(g).find((r) => (r.output?.GER ?? 0) > 0)!;
    expect(row).toBeTruthy();
    const out = row.output!.GER;
    // Britain is the player: never under the fog, whoever asks. Italy, a computer country without Germany's books... is her ally: she reads them.
    expect(worthTo(g, row, 'GER', 'ITA')).toBeCloseTo(worthTo(g, row, 'GER'), 6);
    // France, at war with Germany and with no agent on her books, goes by the map.
    expect(underFog(g, 'FRA')).toBe(true);
    const diff = worthTo(g, row, 'GER', 'FRA') - worthTo(g, row, 'GER');
    expect(diff).toBeCloseTo(out * (Math.max(0, wealthOf(g, 'GER')) - Math.max(0, income(g, 'GER'))), 6);
    expect(Math.abs(wealthOf(g, 'GER') - income(g, 'GER'))).toBeGreaterThan(0.01);
    // With the switch off, the true income as before.
    setStaffFog(g, false);
    expect(worthTo(g, row, 'GER', 'FRA')).toBeCloseTo(worthTo(g, row, 'GER'), 6);
  });
});
