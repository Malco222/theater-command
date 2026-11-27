// Gunfire from the sea (release 2; Brian 26 November 2026 03:49Z, "battleships should be able to bombard coastal towns
// and troops near them"; the design director's rulings 3, 4 and 8(f), 04:58Z and 05:03Z). Behind the shore guns' switch,
// the war's flag 'shoreGuns' (stage.json 'shoreGuns', false), held back from the ship list. With it on:
//   ruling 3   in a land battle fought in a coastal province, each side's fleets at sea on its seas (or an ally's at war
//              with the other side) that pass the bar to shell, have the readiness for it, can stand in this month and
//              have not fired this battle-week raise its strength: most x min(1, W / full), W their weight of fire by
//              spotting and cover; in the attack the battleships' share breaks the works too, never past the guns' own
//              cap; after the battle each pays readiness and is done for the week, and the coast's batteries answer it;
//              every odds preview prices it as the battle does;
//   ruling 4   no dated row of landing ships: every nation lands at 'assault', raised by the guns off the beach with the
//              landing's larger share, and the card says why a landing is weaker than it was;
//   ruling 8f  the computer's admirals stand fleets with guns off the coastal battles of their staff's main effort, by
//              its own plan at its own sight.
// Off, nothing is read or written and no die is thrown (the identity kit holds the whole save to that, month by month).
import { describe, expect, it } from 'vitest';
import { SHORE, bombard, coastBatteries, detach, gunWeight, heavyShare, setShoreGuns, shoreSpot } from '../src/campaign/fleets';
import { GUNS, assess, createGame, relocate, resolveBattle } from '../src/campaign/game';
import { gunfireOver, gunlineOf, landingWords } from '../src/campaign/gunfire';
import { setHeavySeas } from '../src/campaign/heavyseas';
import { SIGHT, sightOf } from '../src/campaign/intel';
import { FLEETS, NAVY, assaultStrength, closedTo, craftOf, landCorps, navalAI, planLanding, sail, zoneOf } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { dcOf } from '../src/campaign/tech';
import { beginHuman, endHuman, humanUp, previewAttack, runTurnAI, stepAI } from '../src/campaign/turn';
import type { Corps, Fleet, Game, PlanPhase, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const S = SHORE.support;
type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

/** A grand campaign with Britain at the table, played until she is at war with Germany and it is her month (seed 3: September 1939). Played once, then read back from its save for each case. */
let britainText: string | null = null;
function britain(): Game {
  if (!britainText) {
    const g = startOpen(createGame(3, 'UK'));
    for (let m = 0; m < 12 && !britainText; m++) {
      let guard = 0;
      while (!humanUp(g) && guard++ < 200) stepAI(g);
      beginHuman(g);
      if (g.nations.UK.atWar.length && g.nations.GER.atWar.includes('UK')) britainText = saveGame(g);
      else endHuman(g);
    }
    if (!britainText) throw new Error('Britain never went to war');
  }
  return loadGame(britainText)!;
}
const named = (g: Game, name: string, nat = 'UK'): Fleet => g.fleets.find((f) => f.name === name && f.nat === nat)!;
const place = (g: Game, name: string): Region => g.regions.find((r) => r.name === name)!;

/**
 * A British corps at Hanover attacking Bremen (plains, on the North Sea, nothing dug), held by one German corps in the
 * open, with the Home Fleet on patrol in the North Sea (seven battleships, two carriers with their aircraft): the war
 * with the switch off, or on.
 */
function bremen(on: boolean): { g: Game; home: Fleet; r: Region; uk: Corps; ger: Corps } {
  const g = britain();
  setShoreGuns(g, on);
  const home = named(g, 'Home Fleet');
  expect(home.zone).toBe(zoneOf(g, 'nsea'));
  expect(home.stance).toBe('patrol');
  const r = place(g, 'Bremen');
  const uk = g.corps.find((c) => c.name === 'Northern Command')!;
  relocate(g, uk, place(g, 'Hanover'));
  const ger = g.corps.find((c) => c.nat === 'GER' && c.kind === 'inf' && !c.dead && !g.regions[c.reg].seas.length)!;
  relocate(g, ger, r);
  ger.dug = false; ger.org = 0.9;
  return { g, home, r, uk, ger };
}

describe('the switch off', () => {
  it('reads nothing, writes nothing and throws no die: no gunfire, no fired stamp, no report field, the dated row stands', () => {
    const { g, home, r, uk } = bremen(false);
    const ready = home.ready;
    const a = assess(g, [uk], r);
    expect('sea' in a).toBe(false);
    expect(a.lines.map((l) => l.label)).not.toContain('Gunfire from the sea');
    expect(gunfireOver(g, new Set(['UK']), new Set(['GER']), r, {}, null)).toBeNull();
    const rep = resolveBattle(g, [uk], r);
    expect('sea' in rep).toBe(false);
    expect('fired' in home).toBe(false);
    expect(home.ready).toBe(ready);
    expect(saveGame(g)).not.toMatch(/"fired"/);
    // The dated row of landing ships: from month 46 the British and Americans land at 0.8, everyone else at 0.6.
    const turn = g.turn;
    g.turn = 46;
    expect(assaultStrength(g, 'UK')).toBe(0.8);
    expect(assaultStrength(g, 'USA')).toBe(0.8);
    expect(assaultStrength(g, 'GER')).toBe(NAVY.landing.assault);
    g.turn = turn;
  });

  it('a battle inland is worked out as it always was, with the switch on too', () => {
    const { g, uk } = bremen(true);
    const inland = place(g, 'Hanover');
    expect(inland.seas.length).toBe(0);
    expect(gunfireOver(g, new Set(['UK']), new Set(['GER']), inland, {}, null)).toBeNull();
    expect(g.corps.includes(uk)).toBe(true);
  });
});

describe('gunfire support in a land battle on the coast (ruling 3)', () => {
  it('raises the attack by most x min(1, W / full); the card names the fleet; every preview and the battle agree', () => {
    const was = bremen(false);
    const a0 = assess(was.g, [was.uk], was.r);
    const { g, home, r, uk } = bremen(true);
    const a = assess(g, [uk], r);
    const sp = shoreSpot(g, home, r, false);
    // Troops of its side beside the coast, and aircraft from its carriers (whatever the battle's sky): the fall of shot is
    // seen in full. Plains: no cover.
    expect(sp.spot).toBe(1);
    const W = gunWeight(g, home) * sp.spot;
    expect(W).toBeGreaterThan(S.full);
    expect(a.sea!.att.fleets.map((k) => k.name)).toEqual(['Home Fleet']);
    expect(a.sea!.att.W).toBeCloseTo(W, 9);
    expect(a.sea!.att.n).toBeCloseTo(S.most.attack * Math.min(1, W / S.full), 12);
    expect(a.sea!.def.fleets).toEqual([]);
    expect(a.A / a0.A).toBeCloseTo(1 + S.most.attack, 9);
    const line = a.lines.find((l) => l.label === 'Gunfire from the sea')!;
    expect(line.value).toMatch(/^the Home Fleet \(weight \d+\) for the attack$/);
    expect(line.effect).toMatch(/^Attack up 15%/);
    expect(line.effect).toMatch(/pays 5% of its readiness/);
    // Card and result: the player's preview prices it as the battle does.
    expect(previewAttack(g, [uk], r)!.odds).toBe(a.odds);
    const ready = home.ready, ships = { ...home.ships };
    const rep = resolveBattle(g, [uk], r);
    expect(rep.aPower).toBe(a.A);
    expect(rep.sea).toEqual({ att: Math.round(a.sea!.att.n * 1000) / 1000, def: 0 });
    expect(rep.lines.find((l) => l.label === 'Gunfire from the sea')).toBeDefined();
    // Booked once, as close air is: readiness paid, the week's stamp. No batteries here: no ship lost.
    expect(home.ready).toBeCloseTo(ready - S.ready, 12);
    expect(home.fired).toBe(g.turn * 10 + g.week);
    expect(home.ships).toEqual(ships);
  });

  it('fires once a battle-week, and a fleet that shelled the coast this month still fires, paying again', () => {
    const { g, home, r, uk } = bremen(true);
    // It shells a coast first (Hamburg's troops): that costs it the shelling's readiness, and it still gives gunfire.
    const ham = place(g, 'Hamburg');
    const foe = g.corps.find((c) => c.nat === 'GER' && c.kind === 'inf' && !c.dead && !g.regions[c.reg].seas.length)!;
    relocate(g, foe, ham);
    const ready = home.ready;
    expect(bombard(g, home, ham, 'troops')).not.toBeNull();
    expect(home.shelled).toBe(g.turn);
    const a = assess(g, [uk], r);
    expect(a.sea!.att.fleets.map((k) => k.id)).toEqual([home.id]);
    resolveBattle(g, [uk], r);
    expect(home.ready).toBeCloseTo(ready - FLEETS.bombard.ready - S.ready, 12);
    // The same battle-week again: it holds its fire, and the card says why.
    const again = assess(g, [uk], r);
    expect('sea' in again).toBe(false);
    const line = again.lines.find((l) => l.label === 'Gunfire from the sea')!;
    expect(line.value).toBe('No fleet off the coast fires');
    expect(line.effect).toBe('The Home Fleet has given gunfire to a battle this week already');
  });

  it('serves the defence too, and an ally\'s fleet at war with the attacker counts on its side', () => {
    const run = (on: boolean): { g: Game; a: ReturnType<typeof assess> } => {
      const g = britain();
      setShoreGuns(g, on);
      const r = place(g, 'East Anglia');
      expect(r.seas).toContain(zoneOf(g, 'nsea'));
      const ger = g.corps.find((c) => c.nat === 'GER' && c.kind === 'inf' && !c.dead && !g.regions[c.reg].seas.length)!;
      relocate(g, ger, g.regions[r.nb.find((j) => g.regions[j].ctrl === 'UK')!]);
      const uk = g.corps.find((c) => c.name === 'Northern Command')!;
      relocate(g, uk, r);
      uk.dug = false;
      const fra = named(g, 'Atlantic Fleet', 'FRA');
      expect(sail(g, fra, zoneOf(g, 'nsea'), 'patrol')).toBe(true);
      return { g, a: assess(g, [ger], r) };
    };
    const off = run(false), on = run(true);
    const r = (g: Game): Region => place(g, 'East Anglia');
    expect(on.a.sea!.att.fleets).toEqual([]);
    // (East Anglia is on the Channel too: the Dover Fleet's cruisers there count with the rest.)
    expect(r(on.g).seas).toContain(zoneOf(on.g, 'channel'));
    expect(on.a.sea!.def.fleets.map((k) => `${k.nat}:${k.name}`).sort()).toEqual(['FRA:Atlantic Fleet', 'UK:Dover Fleet', 'UK:Home Fleet']);
    expect(on.a.sea!.def.n).toBeCloseTo(S.most.defence, 12);
    expect(on.a.D / off.a.D).toBeCloseTo(1 + S.most.defence, 9);
    expect(on.a.A).toBe(off.a.A);
    expect(on.a.lines.find((l) => l.label === 'Gunfire from the sea')!.effect).toMatch(/^Defence up 10%/);
  });

  it('the bar, the readiness, a gale and a sea the enemy holds keep the guns silent, for every side', () => {
    // Destroyers alone are no guns for a coast: under the bar, they are not counted and not named.
    {
      const { g, home, r, uk } = bremen(true);
      home.ready = 0.3;
      const dd = detach(g, home, { dd: 20 })!;
      dd.ready = 1;
      const a = assess(g, [uk], r);
      expect('sea' in a).toBe(false);
      expect(a.lines.find((l) => l.label === 'Gunfire from the sea')!.effect).toBe('The Home Fleet is too worn to stand in to the coast');
    }
    // A gale over the North Sea (seed 3, September 1939, once heavy seas blow): for both sides.
    {
      const { g, r, uk } = bremen(true);
      const ger = named(g, 'Battle Fleet', 'GER');
      expect(sail(g, ger, zoneOf(g, 'nsea'), 'patrol')).toBe(true);
      // (Off the British fleets' coast, the North Sea is theirs: the German fleet could not stand in there anyway.)
      expect(gunfireOver(g, new Set(['UK']), new Set(['GER']), r, {}, null)!.def.held.map((h) => h.why)).toEqual(["The enemy's ships and aircraft hold the North Sea: the Battle Fleet cannot stand in to the coast under them this month."]);
      setHeavySeas(g, true);
      const a = assess(g, [uk], r);
      expect('sea' in a).toBe(false);
      expect(a.lines.find((l) => l.label === 'Gunfire from the sea')!.effect).toMatch(/^A gale blows over the North Sea: the Home Fleet cannot stand in to the coast this month/);
      expect(gunfireOver(g, new Set(['UK']), new Set(['GER']), r, {}, null)!.def.held.map((h) => h.why)).toEqual(['A gale blows over the North Sea: the Battle Fleet cannot stand in to the coast this month.']);
    }
    // A sea the enemy holds.
    {
      const { g, r, uk } = bremen(true);
      const ger = named(g, 'Battle Fleet', 'GER');
      expect(sail(g, ger, zoneOf(g, 'nsea'), 'patrol')).toBe(true);
      ger.ships.bb = 80;
      expect(closedTo(g, zoneOf(g, 'nsea'), 'UK')).toBe(true);
      const a = assess(g, [uk], r);
      expect(a.sea!.att.fleets).toEqual([]);
      expect(a.sea!.def.fleets.map((k) => k.name)).toEqual(['Battle Fleet']);
      expect(a.lines.find((l) => l.label === 'Gunfire from the sea')!.effect).toMatch(/The enemy's ships and aircraft hold the North Sea: the Home Fleet cannot stand in/);
    }
  });

  it('the battleships\' shells break the works in the attack, never past the guns\' own cap', () => {
    const cut = (on: boolean, guns: number): number => {
      const { g, r, uk, ger } = bremen(on);
      ger.dug = true; ger.dugFor = 3; ger.supplied = true;
      const force = [uk];
      if (guns) {
        const art = g.corps.find((c) => c.nat === 'UK' && c.kind === 'inf' && !c.dead && c.id !== uk.id)!;
        relocate(g, art, place(g, 'Hanover'));
        art.kind = 'art'; art.divs = guns; art.str = 1; art.supplied = true;
        force.push(art);
      }
      return assess(g, force, r).faced!.worksCut;
    };
    const home = bremen(true).home;
    const ships = S.soften * heavyShare(home);
    expect(cut(false, 0)).toBe(0);
    expect(cut(true, 0)).toBeCloseTo(ships, 12);
    // Two divisions of guns ashore with them: the two together, within the cap.
    const land = Math.min(GUNS.softenMost, GUNS.soften * 2);
    expect(cut(false, 2)).toBeCloseTo(land, 12);
    expect(cut(true, 2)).toBeCloseTo(Math.min(GUNS.softenMost, 1 - (1 - land) * (1 - ships)), 12);
    // Guns ashore at the cap already: the ships' shells add nothing to the same works.
    expect(cut(false, 10)).toBeCloseTo(GUNS.softenMost, 12);
    expect(cut(true, 10)).toBeCloseTo(GUNS.softenMost, 12);
  });

  it('the coast\'s batteries answer the gunfire as they answer a shelling: the light ships sink, the battleships only wear', () => {
    const { g, home, r, uk } = bremen(true);
    r.fort = { lv: 4, vs: [] };
    const bat = coastBatteries(g, r, 'UK');
    expect(bat.sink).toBeGreaterThan(0);
    const a = assess(g, [uk], r);
    const k = a.sea!.att.fleets[0];
    expect(k.sink).toBe(bat.sink);
    expect(k.reply).toBeCloseTo(bat.sink / dcOf(g, 'UK'), 12);
    expect(k.wear).toBeCloseTo(SHORE.batteries.bbWear * k.reply, 12);
    expect(a.lines.find((l) => l.label === 'Gunfire from the sea')!.effect).toMatch(/the shore batteries are likely to sink about \d+% of the cruisers and destroyers that stand in, and their fire costs a fleet with battleships about \d+% of its readiness/);
    const ready = home.ready, bb = home.ships.bb;
    resolveBattle(g, [uk], r);
    expect(home.ships.bb).toBe(bb);
    expect(home.lost.bb).toBe(0);
    expect(home.ready).toBeCloseTo(ready - S.ready - k.wear, 12);
  });
});

describe('landings by the guns offshore (ruling 4)', () => {
  /** The Northern Command embarked at a British port on the North Sea, the sky over the beach won, Bremen held as above. */
  function beach(on: boolean): { g: Game; home: Fleet; r: Region; uk: Corps } {
    const s = bremen(on);
    const port = s.g.regions.find((x) => x.ctrl === 'UK' && x.port && x.seas.includes(zoneOf(s.g, 'nsea')))!;
    relocate(s.g, s.uk, port);
    (s.g.sky as Record<number, unknown>)[s.r.id] = { nat: 'UK', turn: s.g.turn };
    return s;
  }

  it('drops the dated row at every stop: every nation lands at the assault strength, and the research still counts', () => {
    const g = britain();
    setShoreGuns(g, true);
    const turn = g.turn;
    for (const t of [1, 46, 70]) {
      g.turn = t;
      for (const nat of ['UK', 'USA', 'GER', 'JAP', 'SOV', 'ITA']) expect(assaultStrength(g, nat)).toBe(NAVY.landing.assault);
    }
    g.turn = 46;
    expect(craftOf(g, 'UK')).toBe(0.8);
    expect(craftOf(g, 'GER')).toBe(NAVY.landing.assault);
    g.turn = turn;
  });

  it('the guns off the beach raise the landing with the landing\'s share; the escort counts once; card and result agree', () => {
    const was = beach(false);
    const p0 = planLanding(was.g, [was.uk], was.r);
    expect(p0.why).toBeNull();
    const { g, home, r, uk } = beach(true);
    const p = planLanding(g, [uk], r);
    expect(p.why).toBeNull();
    const a = p.assess!;
    // The Home Fleet off the beach is the troopships' escort too: it is counted once.
    expect(a.sea!.att.fleets.filter((k) => k.id === home.id)).toHaveLength(1);
    expect(a.sea!.att.n).toBeCloseTo(S.most.landing * Math.min(1, a.sea!.att.W / S.full), 12);
    expect(a.A / p0.assess!.A).toBeCloseTo(1 + a.sea!.att.n, 9);
    const line = a.lines.find((l) => l.label === 'Landing')!;
    expect(line.effect).toBe(`Attack cut to 60%, and the gunfire of the ships off the beach brings it back to ${Math.round(0.6 * (1 + a.sea!.att.n) * 100)}%`);
    expect(a.lines.find((l) => l.label === 'Gunfire from the sea')!.effect).toMatch(/^Landing up 25%/);
    const res = landCorps(g, [uk], r);
    expect(res.ok).toBe(true);
    expect(res.report!.sea!.att).toBe(Math.round(a.sea!.att.n * 1000) / 1000);
    expect(home.fired).toBe(g.turn * 10 + g.week);
  });

  it('the card says why a landing is weaker than it was, and the landing card in the 3D says it too', () => {
    const { g, r, uk } = beach(true);
    const gf = gunfireOver(g, new Set(['UK']), new Set(['GER']), r, { sea: 0.6 }, 'att')!;
    const none = { ...gf, att: { ...gf.att, n: 0 } };
    const turn = g.turn;
    g.turn = 46;
    expect(landingWords(g, none, 'UK', 0.6)).toBe('Attack cut to 60%: no fleet with heavy guns stands off the beach to cover it. Landing ships no longer lift a landing to 80% by themselves: only the guns off the beach raise it');
    expect(landingWords(g, none, 'GER', 0.6)).toBe('Attack cut to 60%: no fleet with heavy guns stands off the beach to cover it');
    g.turn = turn;
    const said = planLanding(g, [uk], r).assess!.lines.find((l) => l.label === 'Landing')!.effect!;
    expect(said).toMatch(/^Attack cut to 60%, and the gunfire of the ships off the beach brings it back to \d+%$/);
    TC().load(saveGame(g));
    const card = TC().landingPlan([uk.id], r.id) as { ok: boolean; lines: string[] };
    expect(card.ok).toBe(true);
    expect(card.lines).toContain(`${said}.`);
    // Off, the card is as it was: no such line.
    const off = beach(false);
    TC().load(saveGame(off.g));
    const was = TC().landingPlan([off.uk.id], off.r.id) as { ok: boolean; lines: string[] };
    expect(was.ok).toBe(true);
    expect(was.lines.some((l) => /^Attack cut to/.test(l))).toBe(false);
  });
});

describe('the computer\'s admirals stand fleets with guns off the coastal battles of the main effort (ruling 8(f))', () => {
  it('a French fleet hunting in the Western Approaches goes to patrol the Channel off its staff\'s battles; not into a sea where it is the weaker', () => {
    const base = britain();
    setShoreGuns(base, true);
    const text = saveGame(base);
    const fleetAfter = (line: ((g: Game) => Parameters<typeof navalAI>[3]) | null): [string, string] => {
      const g = loadGame(text)!;
      navalAI(g, 'FRA', undefined, line ? line(g) : undefined);
      const f = named(g, 'Atlantic Fleet', 'FRA');
      return [g.seas[f.zone].key, f.stance];
    };
    expect(fleetAfter(null)).toEqual(['wapp', 'hunt']);
    expect(fleetAfter((g) => ({ seas: new Set([zoneOf(g, 'channel')]), weight: S.effort, fits: () => true }))).toEqual(['channel', 'patrol']);
    // A fleet that does not fit (no guns for it, worn, or a gale there) is not moved for it.
    expect(fleetAfter((g) => ({ seas: new Set([zoneOf(g, 'channel')]), weight: S.effort, fits: () => false }))).toEqual(['wapp', 'hunt']);
    // The Skagerrak is Germany's: the French fleet would be the weaker there.
    expect(fleetAfter((g) => ({ seas: new Set([zoneOf(g, 'skag')]), weight: S.effort, fits: () => true }))).toEqual(['wapp', 'hunt']);
  });

  it('reads the staff\'s own plan at its own sight, and nothing with the switch off', () => {
    const g = britain();
    const ph = { from: 1, to: 99, posture: 'attack', main: ['Bremen'] } as PlanPhase;
    expect(gunlineOf(g, 'FRA', ph)).toBeNull();
    setShoreGuns(g, true);
    const line = gunlineOf(g, 'FRA', ph)!;
    expect([...line.seas]).toEqual(place(g, 'Bremen').seas);
    expect(line.weight).toBe(S.effort);
    const atl = named(g, 'Atlantic Fleet', 'FRA');
    expect(line.fits(atl, zoneOf(g, 'nsea'))).toBe(true);
    expect(line.fits(named(g, 'Swinemunde Fleet', 'GER'), zoneOf(g, 'nsea'))).toBe(false);
    // Defending, or a battle inland, gives no such sea.
    expect(gunlineOf(g, 'FRA', { ...ph, posture: 'defend' })).toBeNull();
    expect(gunlineOf(g, 'FRA', { ...ph, main: ['Hanover'] })).toBeNull();
    // A coast its own side has no eye on is no battle of its plan's for the admirals.
    const sight = sightOf(g, 'FRA');
    const blind = g.regions.find((x) => x.ctrl === 'GER' && x.seas.length > 0 && sight[x.id] === SIGHT.none);
    if (blind) expect(gunlineOf(g, 'FRA', { ...ph, main: [blind.name] })).toBeNull();
  });
});

describe('a war played with the shore guns on', () => {
  it('opened as the bridge opens one: the guns offshore fire within the rules, and only on coasts', () => {
    TC().start({ view: 'grand', human: null, seed: 17, world: true });
    TC().r2Ship(['nicknames', 'marked', 'taskforcerule', 'rearguardrule', 'rearbridgesrule', 'shadowrule', 'voyagelogrule', 'seaminesrule', 'heavyseasrule', 'shadowrelayrule', 'fleetwhyrule', 'settledtownsrule', 'columns', 'logistics:lorryShift', 'logistics:wagons', 'logistics:dumps']);
    const g = loadGame((TC().save() as { text: string }).text)!;
    setShoreGuns(g, true);
    for (let m = 0; m < 14; m++) runTurnAI(g);
    const fired = g.reports.filter((rep) => rep.sea);
    expect(fired.length).toBeGreaterThan(0);
    for (const rep of fired) {
      expect(g.regions[rep.region].seas.length).toBeGreaterThan(0);
      expect(rep.sea!.att).toBeLessThanOrEqual(S.most.landing);
      expect(rep.sea!.def).toBeLessThanOrEqual(S.most.defence);
      expect(rep.sea!.att + rep.sea!.def).toBeGreaterThan(0);
    }
    for (const f of g.fleets) if (f.fired !== undefined) expect(Math.floor(f.fired / 10)).toBeLessThanOrEqual(g.turn);
    // A war played with it off writes none of it.
    TC().start({ view: 'grand', human: null, seed: 17, world: true });
    const h = loadGame((TC().save() as { text: string }).text)!;
    for (let m = 0; m < 4; m++) runTurnAI(h);
    expect(h.reports.some((rep) => 'sea' in rep)).toBe(false);
    expect(h.fleets.some((f) => 'fired' in f)).toBe(false);
  }, 120_000);
});
