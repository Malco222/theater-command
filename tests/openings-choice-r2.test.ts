// Countries take their chance (release 2; Brian, 16 December 2026: "i want countries to be oppertunistic. if they see
// your bogged down in one thearter they might try and take advantage of it else where", "it doesnt always happen the
// same way. i want it to feel diferent each time. also I want you to really work well and try and support your
// allies"). src/campaign/opening.ts, the choice: what a staff does with the two readings, behind its own switch.
import { harbourName } from '../src/campaign/towns';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { NAVY, coastReport } from '../src/campaign/navy';
import { OPENINGS, OPENING_OP, backOf, couldPounce, friendNeed, helpAsks, helpTold, isOpeningOp, openingBoost, openingFor, openingLanded, openingOps, openingTold, openingWatch, openingsOn, pounceRead, pounceTold, setOpenings, shieldOf, standsBy, tasteOf, tiedRead, tookFrom, type Opening } from '../src/campaign/opening';
import { landingWatch, reserveWatch, runAI } from '../src/campaign/ai';
import { allied, atWar, capitulate, createGame, declareWar, fieldArmy, homeLost, setWar } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { monthCard, monthMark } from '../src/campaign/monthcard';
import { decide, fronts, holdsOurs, lostOverSea, opensOn, ops, opsOf, probing, prospect, quietWith, seaBase, seaChance, seaFoe, staffPhase, startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, runTurnAI, stepAI } from '../src/campaign/turn';
import type { Corps, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

/** A grand campaign at its first month, nobody in a seat or one country led by the player, the rule on or off. */
function opened(me: string | null, seed = 1, on = true): Game {
  const g = startOpen(createGame(seed, me as unknown as string));
  if (me) { for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g); beginHuman(g); }
  if (on) setOpenings(g, true);
  return g;
}
/** A war nobody plays (seed 3), so many months in. */
function war(months: number, on = true): Game {
  const g = opened(null, 3, false);
  for (let m = 0; m < months; m++) runTurnAI(g);
  if (on) setOpenings(g, true);
  return g;
}
const clone = (g: Game): Game => loadGame(saveGame(g))!;
/** France is fighting Germany this month: her army on that frontier counts whole, not as watching a quiet front. */
const fighting = (g: Game): void => { g.nations.FRA.lastFight.GER = g.turn; };
const made = (g: Game, nat: string) => opsOf(g, nat)[(g.flags[`st:op:${nat}`] ?? 0) - 1];

describe('the switch', () => {
  it('is off until it is turned on, and off nothing answers', () => {
    const g = opened(null, 1, false);
    expect(openingsOn(g)).toBe(false);
    expect(openingOps(g, 'ITA')).toEqual([]);
    expect(opsOf(g, 'ITA')).toBe(ops('ITA'));
    expect(couldPounce(g, 'ITA', 'FRA')).toBe(false);
    expect(pounceRead(g, 'ITA', 'FRA')).toBeNull();
    expect(openingBoost(g, 'ITA', ['FRA'])).toBe(1);
    for (const f of fronts(g, 'GER')) expect(openingFor(g, 'GER', f)).toBeNull();
    expect(setOpenings(g, true)).toBe(true);
    expect(openingsOn(g)).toBe(true);
    expect(openingsOn(clone(g))).toBe(true);
  });

  it('turned off again it forgets what it kept and stands down an army brought up for a chance', () => {
    const g = opened('FRA');
    g.flags['opn:up:ITA:FRA'] = 3;
    g.flags['st:op:ITA'] = ops('ITA').length + 2;
    g.flags['st:opAt:ITA'] = 3;
    g.flags['st:op:GER'] = 1;
    expect(setOpenings(g, false)).toBe(true);
    expect(Object.keys(g.flags).filter((k) => k.startsWith('opn:'))).toEqual([]);
    expect(g.flags['st:op:ITA']).toBeUndefined();
    expect(g.flags['st:op:GER']).toBe(1);
    expect(g.flags.openings).toBeUndefined();
  });

  it('is an act of the bridge and a row of the 3D game', () => {
    const tc = TC();
    tc.start({ human: 'FRA', view: 'grand', seed: 3 });
    expect(tc.view().openings).toBe(false);
    expect(tc.act('openingsrule:on').ok).toBe(true);
    expect(tc.view().openings).toBe(true);
    expect(tc.act('openingsrule:off').ok).toBe(true);
    expect(tc.view().openings).toBe(false);
    const root = 'unreal/TheaterCommand/Source/TheaterCommand/';
    expect(readFileSync(`${root}Release2Ship.cpp`, 'utf8')).toMatch(/\{ TEXT\("openings"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("openingsrule"\), (true|false),/);
    const pc = readFileSync(`${root}Campaign/CampaignPlayerController.cpp`, 'utf8');
    expect(pc).toContain('Add(TEXT("openingsrule"), TEXT("Countries take their chance")');
    expect(pc).toContain('else if (Id == TEXT("openingsrule"))');
    expect(readFileSync(`${root}Campaign/CampaignView.h`, 'utf8')).toContain('bool bOpenings = false;');
    expect(readFileSync(`${root}Campaign/CampaignSession.cpp`, 'utf8')).toContain('TryGetBoolField(TEXT("openings"), Out.bOpenings)');
  });
});

describe('what each staff is dealt', () => {
  it('is the same all through one war, inside the ranges, and differs from war to war and staff to staff', () => {
    const T = OPENINGS.taste;
    const eyes = new Set<string>(), sat: boolean[] = [];
    for (let seed = 1; seed <= 12; seed++) {
      const g = opened(null, seed);
      const t = tasteOf(g, 'ITA');
      expect(tasteOf(g, 'ITA')).toEqual(t);
      expect(t.eye).toBeGreaterThanOrEqual(0.2);
      expect(t.eye).toBeLessThanOrEqual(0.9);
      expect(t.appetite).toBeGreaterThanOrEqual(0);
      expect(t.loyalty).toBeGreaterThanOrEqual(T.loyalty[0]);
      expect(t.loyalty).toBeLessThanOrEqual(T.loyalty[1]);
      expect(t.prep).toBeGreaterThanOrEqual(1);
      expect(t.prep).toBeLessThanOrEqual(T.prep);
      expect(t.keen === 0 || (t.keen >= T.keen[0] && t.keen <= T.keen[1])).toBe(true);
      eyes.add(t.eye.toFixed(3));
      sat.push(t.keen === 0);
      expect(tasteOf(g, 'GER')).not.toEqual(t);
    }
    expect(eyes.size).toBeGreaterThan(8);
    // Some staffs sit a war out, most do not.
    expect(sat.some(Boolean)).toBe(true);
    expect(sat.filter(Boolean).length).toBeLessThan(8);
  });
});

describe('at war', () => {
  it('a staff weighs one front: the enemy on the ground it looks from is not elsewhere', () => {
    const g = war(8);
    const all = tiedRead(g, 'SOV', 'GER');
    expect(all.tied).toBeGreaterThan(0.3);
    // Looked at from every province Germany's troops stand in, none of them is away.
    const where = [...new Set(g.corps.filter((c) => c.nat === 'GER' && !c.dead && c.reg >= 0).map((c) => c.reg))];
    expect(tiedRead(g, 'SOV', 'GER', where).tied).toBe(0);
  });

  it('shortens the odds a staff asks where its enemy looks taken up, never under the floor, and tells why', () => {
    let found: { nat: string; O: Opening } | null = null;
    for (const months of [8, 9]) {
      const g = war(months);
      const before = saveGame(g);
      for (const nat of Object.keys(g.nations)) {
        const n = g.nations[nat];
        if (!n.alive || n.dormant || !n.atWar.length) continue;
        for (const f of fronts(g, nat)) {
          const O = openingFor(g, nat, f);
          if (!O) continue;
          expect(O.ask).toBeGreaterThanOrEqual(OPENINGS.atWar.floor);
          expect(O.ask).toBeLessThanOrEqual(1 - OPENINGS.atWar.show);
          expect(atWar(g, nat, O.enemy)).toBe(true);
          expect(O.enemy).toBe(f.key);
          if (O.why === 'tied') { expect(O.tied).toBeGreaterThanOrEqual(tasteOf(g, nat).eye); found ??= { nat, O }; }
          else expect(O.friend).not.toBeNull();
        }
      }
      // (A reading: nothing is written, nothing rolled.)
      expect(saveGame(g)).toBe(before);
    }
    expect(found).not.toBeNull();
  });

  it('a staff on the defensive strikes at weak points at once, and only with the rule on', () => {
    const g = war(8);
    let seen = 0;
    for (const nat of Object.keys(g.nations)) {
      const P = probing(g, nat);
      for (const [e, O] of P?.seen ?? []) { seen++; expect(P!.enemies.has(e)).toBe(true); expect(O.enemy).toBe(e); }
    }
    expect(seen).toBeGreaterThan(0);
    setOpenings(g, false);
    for (const nat of Object.keys(g.nations)) expect(probing(g, nat)?.seen).toBeUndefined();
  });

  it('never for the player\'s own country, and never where history\'s book stands', () => {
    const g = opened('GER');
    for (const f of fronts(g, 'GER')) expect(openingFor(g, 'GER', f)).toBeNull();
    expect(openingOps(g, 'GER')).toEqual([]);
    const h = war(8);
    const some = (): number => Object.keys(h.nations).reduce((s, nat) => s + (h.nations[nat].alive && h.nations[nat].atWar.length ? fronts(h, nat).filter((f) => openingFor(h, nat, f)).length : 0), 0);
    expect(some()).toBeGreaterThan(0);
    for (const stop of [1, 2]) { h.flags.hist = stop; expect(some()).toBe(0); expect(openingOps(h, 'ITA')).toEqual([]); expect(couldPounce(h, 'ITA', 'FRA')).toBe(false); }
  });

  it('tells the player when it is against him, for him, or an ally\'s doing, and nobody else', () => {
    const O: Opening = { ask: 0.8, enemy: 'FRA', why: 'tied', tied: 0.6, with: 'GER', friend: null };
    const said = (g: Game): string[] => g.headlines.filter((h) => h.turn === g.turn).map((h) => h.text);
    const fra = opened('FRA');
    openingTold(fra, 'ITA', O);
    expect(said(fra).some((t) => /Italy takes its chance: its staff reckons your army is taken up against Germany, and opens an offensive against you/.test(t))).toBe(true);
    // A weak point struck: told with the place, and once in 'again' months for the same two countries.
    const n = fra.headlines.length;
    const at = fra.regions.find((r) => r.ctrl === 'FRA')!;
    openingTold(fra, 'ITA', O, at.id);
    expect(fra.headlines.length).toBe(n + 1);
    expect(fra.headlines[n].text).toContain(`strikes at a weak point of your line, ${at.name}`);
    openingTold(fra, 'ITA', O, at.id);
    expect(fra.headlines.length).toBe(n + 1);
    // For him: a friend's offensive to take the weight off the player.
    const help: Opening = { ask: 0.85, enemy: 'GER', why: 'help', tied: 0.1, with: 'FRA', friend: 'FRA' };
    openingTold(fra, 'UK', help);
    expect(said(fra).some((t) => /The United Kingdom opens an offensive against Germany to take the weight off you/.test(t))).toBe(true);
    // Nobody else's wars: a neutral seat hears nothing.
    const swe = opened('SWE');
    const m = swe.headlines.length;
    openingTold(swe, 'ITA', O);
    expect(swe.headlines.length).toBe(m);
  });
});

describe('at peace', () => {
  it('who may go for whom: a side\'s member or a leaner against that side\'s enemy, across a frontier of its own', () => {
    const g = opened(null);
    expect(couldPounce(g, 'ITA', 'FRA')).toBe(true);
    expect(couldPounce(g, 'ESP', 'FRA')).toBe(true);
    // Not its own side, not a country nobody else is fighting, not without a frontier, not itself.
    expect(couldPounce(g, 'ITA', 'GER')).toBe(false);
    expect(couldPounce(g, 'ITA', 'YUG')).toBe(false);
    expect(couldPounce(g, 'ITA', 'POL')).toBe(false);
    expect(couldPounce(g, 'ITA', 'ITA')).toBe(false);
    // A country outside both sides only where anything goes.
    expect(couldPounce(g, 'SOV', 'POL')).toBe(false);
    g.flags.hist = 5;
    expect(couldPounce(g, 'SOV', 'POL')).toBe(true);
    // Alone, it weighs the whole army it would face: a small country does not go for a great power's colony.
    expect(tiedRead(g, 'BRA', 'FRA').army * (1 - tiedRead(g, 'BRA', 'FRA').tied)).toBeGreaterThan(fieldArmy(g, 'BRA') / OPENINGS.atPeace.alone);
    expect(couldPounce(g, 'BRA', 'FRA')).toBe(true);
    g.nations.FRA.lastFight.GER = g.turn;
    expect(pounceRead(g, 'BRA', 'FRA')).toBeNull();
    // Japan's choices and America's entry are decided elsewhere.
    for (const x of Object.keys(g.nations)) for (const nat of OPENINGS.leave) expect(couldPounce(g, nat, x)).toBe(false);
  });

  it('a country in no alliance goes only with an army of its own: a leaner as a country outside both sides', () => {
    // (Found on the whole-world map, 22 December 2026: Liberia, leaning to the Axis with a third of a division, declared
    // war on the British Empire because Sierra Leone stood empty while Britain fought Italy.)
    const g = opened(null);
    fighting(g);
    expect(g.nations.ESP.align).toBe('leaning_axis');
    expect(couldPounce(g, 'ESP', 'FRA')).toBe(true);
    const r = tiedRead(g, 'ESP', 'FRA'), free = r.army * (1 - r.tied);
    const was = { ...OPENINGS.atPeace }, sits = OPENINGS.taste.sits, eye = OPENINGS.taste.eye;
    try {
      // (Every staff keen and sharp-eyed for this: what is weighed here is the army, not the staff's temper.)
      OPENINGS.taste.sits = 0; OPENINGS.taste.eye = [0.2, 0.2];
      expect(r.tied).toBeGreaterThan(tasteOf(g, 'ESP').eye);
      // France has far more free than twice Spain's army: no chance, however wide the opening looks.
      expect(fieldArmy(g, 'ESP')).toBeLessThan(OPENINGS.atPeace.alone * free);
      expect(pounceRead(g, 'ESP', 'FRA')).toBeNull();
      // The army is what holds it: asked for less, the same staff in the same month has its reason.
      OPENINGS.atPeace.alone = 0.5 * fieldArmy(g, 'ESP') / free;
      expect(pounceRead(g, 'ESP', 'FRA')).not.toBeNull();
      // A member of an alliance has that alliance's war to cover it, and is asked for no such army.
      Object.assign(OPENINGS.atPeace, was);
      OPENINGS.atPeace.alone = 99;
      expect(pounceRead(g, 'ITA', 'FRA')).toMatchObject({ why: 'tied', with: 'GER' });
    } finally { Object.assign(OPENINGS.atPeace, was); OPENINGS.taste.sits = sits; OPENINGS.taste.eye = eye; }
  });

  it('no staff knocks down the country that keeps a dangerous neighbour busy', () => {
    // (Found by the Pacific thread, 22 December 2026: where anything goes the Soviet Union declared war on China in the
    // third month, "taken up against Japan", and so set Japan's army free on its own frontier.)
    const g = opened(null);
    g.flags.hist = 5;
    g.nations.POL.lastFight.GER = g.turn;
    const sits = OPENINGS.taste.sits, eye = OPENINGS.taste.eye, was = OPENINGS.atPeace.shield;
    try {
      // (Every staff keen and sharp-eyed for this: what is weighed here is the map, not the staff's temper.)
      OPENINGS.taste.sits = 0; OPENINGS.taste.eye = [0.2, 0.2];
      // Germany does not stand on the Soviet frontier yet: Poland is nobody's shield, and the Red Army may take its chance.
      const touches = (a: string, b: string): boolean => g.regions.some((r) => r.ctrl === a && r.nb.some((j) => g.regions[j].ctrl === b));
      expect(touches('SOV', 'GER')).toBe(false);
      expect(shieldOf(g, 'SOV', 'POL')).toBeNull();
      expect(pounceRead(g, 'SOV', 'POL')).toMatchObject({ why: 'tied' });
      // The same month with a German province on that frontier: Poland holds a great army off the Soviet border.
      const h = clone(g);
      const door = h.regions.find((r) => r.ctrl !== 'SOV' && r.ctrl !== 'POL' && r.ctrl !== 'GER' && r.nb.some((j) => h.regions[j].ctrl === 'SOV') && r.nb.some((j) => h.regions[j].ctrl === 'POL'))
        ?? h.regions.find((r) => r.ctrl === 'POL' && r.nb.some((j) => h.regions[j].ctrl === 'SOV') && !r.units.length)!;
      door.ctrl = 'GER';
      expect(h.regions.some((r) => r.ctrl === 'SOV' && r.nb.includes(door.id))).toBe(true);
      expect(fieldArmy(h, 'GER')).toBeGreaterThan(OPENINGS.atPeace.shield * fieldArmy(h, 'SOV'));
      expect(shieldOf(h, 'SOV', 'POL')).toBe('GER');
      expect(pounceRead(h, 'SOV', 'POL')).toBeNull();
      // Only an army worth fearing makes a shield of its enemy.
      OPENINGS.atPeace.shield = 50;
      expect(shieldOf(h, 'SOV', 'POL')).toBeNull();
      expect(pounceRead(h, 'SOV', 'POL')).toMatchObject({ why: 'tied' });
      OPENINGS.atPeace.shield = was;
      // A country the staff is itself at war with needs no frontier and no size: its enemy is fighting the staff's war.
      const w = clone(g);
      setWar(w, 'SOV', 'GER');
      expect(shieldOf(w, 'SOV', 'POL')).toBe('GER');
      expect(pounceRead(w, 'SOV', 'POL')).toBeNull();
      // Its own side's army set free is no danger to it: Italy has Germany on the Brenner, and France is no shield of hers.
      expect(touches('ITA', 'GER')).toBe(true);
      fighting(g);
      expect(shieldOf(g, 'ITA', 'FRA')).toBeNull();
      expect(pounceRead(g, 'ITA', 'FRA')).toMatchObject({ why: 'tied', with: 'GER' });
    } finally { OPENINGS.taste.sits = sits; OPENINGS.taste.eye = eye; OPENINGS.atPeace.shield = was; }
  });

  it('a staff minds its own back: no chance while an army at war, no friend\'s, stands free on its own frontier', () => {
    // Yugoslavia has beaten Slovakia, which fought beside the Axis, and holds it: a cause for a faithful Italian staff
    // (seed 2 deals one). But France is at war with Italy's ally and her army stands free on the Alps.
    const g = opened(null, 2);
    declareWar(g, 'YUG', 'SVK');
    capitulate(g, 'SVK', 'YUG');
    const t = tasteOf(g, 'ITA');
    expect(t.keen > 0 && t.loyalty >= OPENINGS.atPeace.took).toBe(true);
    expect(couldPounce(g, 'ITA', 'YUG')).toBe(true);
    expect(backOf(g, 'ITA', 'YUG')).toBe('FRA');
    expect(pounceRead(g, 'ITA', 'YUG')).toBeNull();
    const was = OPENINGS.atPeace.back;
    try {
      // The reading by itself, with the number out of reach: she goes.
      OPENINGS.atPeace.back = 50;
      expect(backOf(g, 'ITA', 'YUG')).toBeNull();
      expect(pounceRead(g, 'ITA', 'YUG')).toEqual({ why: 'took', tied: 0, with: null, friend: 'SVK' });
      OPENINGS.atPeace.back = 0;
      expect(backOf(g, 'ITA', 'YUG')).toBeNull();
      // However small the number: the target and the allies its war brings in are weighed on the frontier itself, a
      // friend is no danger, and a neighbour at peace with everyone (Switzerland, Yugoslavia now) is only watched.
      OPENINGS.atPeace.back = 0.01;
      expect(backOf(g, 'ITA', 'FRA')).toBeNull();
      expect(['FRA', 'UK']).toContain(backOf(g, 'ITA', 'YUG'));
    } finally { OPENINGS.atPeace.back = was; }
    // France beaten in the field: what is left of her army is no danger, Italy's back is free, and the cause stands.
    expect(tiedRead(g, 'ITA', 'FRA').army).toBeGreaterThan(OPENINGS.atPeace.back * fieldArmy(g, 'ITA'));
    for (const c of g.corps) if (c.nat === 'FRA') c.divs *= 0.25;
    expect(tiedRead(g, 'ITA', 'FRA').army).toBeLessThan(OPENINGS.atPeace.back * fieldArmy(g, 'ITA'));
    expect(backOf(g, 'ITA', 'YUG')).toBeNull();
    expect(pounceRead(g, 'ITA', 'YUG')).toEqual({ why: 'took', tied: 0, with: null, friend: 'SVK' });
    // An enemy it is fighting already is a front, not a back: Germany, at war with France, is free to answer too.
    expect(backOf(g, 'GER', 'YUG')).toBeNull();
  });

  it('a staff\'s own great choices come after history\'s, one for each other country, and keep their places', () => {
    const g = opened(null);
    expect(tasteOf(g, 'ITA').keen).toBeGreaterThan(0);
    const list = opsOf(g, 'ITA'), own = openingOps(g, 'ITA');
    expect(list.slice(0, ops('ITA').length)).toEqual(ops('ITA'));
    expect(own.length).toBe(Object.keys(g.nations).length - 1);
    expect(own.every((o) => isOpeningOp(o) && o.declare![0] === o.chief && o.id === `${OPENING_OP}${o.chief}` && o.if!.includes(`opening:${o.chief}`))).toBe(true);
    // War on France is war on her allies already fighting Italy's side: one war.
    const fra = own.find((o) => o.chief === 'FRA')!;
    expect(fra.declare).toEqual(expect.arrayContaining(['FRA', 'UK', 'POL']));
    expect(own.find((o) => o.chief === 'YUG')!.declare).toEqual(['YUG']);
    const at = list.findIndex((o) => o.id === 'opening:FRA');
    for (let m = 0; m < 3; m++) runTurnAI(g);
    expect(opsOf(g, 'ITA').findIndex((o) => o.id === 'opening:FRA')).toBe(at);
  });

  it('brings the army up, warns the player, and declares war when it is up', () => {
    const g = opened('FRA');
    const t = tasteOf(g, 'ITA');
    expect(t.keen).toBeGreaterThan(0);
    // France's army only watches the German frontier: Italy sees no opening. Once it is fighting there, she does.
    expect(pounceRead(g, 'ITA', 'FRA')).toBeNull();
    fighting(g);
    const why = pounceRead(g, 'ITA', 'FRA')!;
    expect(why).toMatchObject({ why: 'tied', with: 'GER' });
    expect(why.tied).toBeGreaterThanOrEqual(t.eye);
    const p = prospect(g, 'ITA', opsOf(g, 'ITA').find((o) => o.id === 'opening:FRA')!, undefined)!;
    expect(p.ratio).toBeGreaterThan(OPENINGS.atPeace.odds);
    const told: string[] = [];
    openingWatch.tell = (e) => { told.push(`${e.what}:${e.nat}:${e.on}`); };
    try {
      for (let m = 0; m < 24 && !g.flags['st:op:ITA']; m++) { if (m) g.turn++; fighting(g); decide(g, 'ITA'); }
      const op = made(g, 'ITA');
      expect(isOpeningOp(op)).toBe(true);
      expect(['FRA', 'UK']).toContain(op.chief);
      expect(told).toContain(`up:ITA:${op.chief}`);
      const card = g.headlines.find((h) => h.turn === g.turn && h.warn === 'An army on your frontier')!;
      expect(card.text).toMatch(/^Italy is bringing its army up to your frontier(, and (France|the United Kingdom)'s)?: /);
      // (The month's band says it whole, or whole up to the comma: never cut in the middle with "…".)
      expect(monthCard(g, { ...monthMark(g, g.human!), h: 0 }, g.human!).bands.filter((b) => b.title === 'An army on your frontier').map((b) => b.head)).toEqual([expect.stringMatching(/^Italy is bringing its army up to your frontier(, and .+'s)?$/)]);
      expect(card.text).toContain('taken up against Germany');
      expect(card.text).toContain('It may declare war as soon as');
      // While the army comes up nothing is declared.
      expect(staffPhase(g, 'ITA')?.declare ?? []).toEqual([]);

      // He does nothing about it: the blow falls when the army is up.
      const go = clone(g);
      for (let m = 0; m < t.prep + 1 && go.flags['st:go:ITA'] !== go.turn; m++) { go.turn++; fighting(go); decide(go, 'ITA'); }
      expect(go.flags['st:go:ITA']).toBe(go.turn);
      expect(opsOf(go, 'ITA')[go.flags['st:goOp:ITA'] - 1].id).toBe(op.id);
      expect(staffPhase(go, 'ITA')!.declare).toEqual(expect.arrayContaining(['FRA', 'UK']));

      // He mans the frontier Italy weighed: she stands down, says so, and thinks again in half a year.
      const off = clone(g);
      off.turn++;
      fighting(off);
      const line = prospect(off, 'ITA', made(off, 'ITA'), undefined)!;
      for (const c of off.corps) if (!c.dead && (c.nat === 'FRA' || c.nat === 'UK') && line.depth[c.reg] >= 1 && line.depth[c.reg] <= 2) c.divs *= 8;
      // (The odds are gone, or a frontier the war would open could no longer be held: either way there is no prospect.)
      const now = prospect(off, 'ITA', made(off, 'ITA'), undefined);
      expect(now === null || now.ratio < 0.8 * OPENINGS.atPeace.odds).toBe(true);
      decide(off, 'ITA');
      expect(off.flags['st:op:ITA']).toBeUndefined();
      expect(off.flags['st:go:ITA'] ?? 0).not.toBe(off.turn);
      expect(off.flags[`st:cool:ITA:${op.id}`]).toBe(off.turn + 6);
      expect(off.headlines.some((h) => h.turn === off.turn && /Italy has stood its army down from your frontier/.test(h.text))).toBe(true);
      expect(off.headlines.find((h) => h.turn === off.turn && /Italy has stood its army down/.test(h.text))!.head).toBe('Italy stands its army down from your frontier');
      expect(told).toContain(`off:ITA:${op.chief}`);
      expect(Object.keys(off.flags).filter((k) => k.startsWith('opn:up:') || k.startsWith('opn:me:'))).toEqual([]);
    } finally { openingWatch.tell = null; }
  });

  it('a country at peace brings its army up on its own ground, never on ground a friend fights that war from', () => {
    const g = opened('FRA');
    fighting(g);
    const k = opsOf(g, 'ITA').findIndex((o) => o.id === 'opening:FRA');
    g.flags['st:op:ITA'] = k + 1;
    g.flags['st:opAt:ITA'] = g.turn;
    // (Little to be had in Africa, and an army at home: the front she weighs is the one in Europe.)
    for (const c of g.corps) if (g.regions[c.reg].overseas) c.divs = c.nat === 'ITA' ? 0.05 : 0.1; else if (c.nat === 'ITA') c.divs *= 3;
    // Italy is at peace, and Germany, her friend, fights France along the Rhine: the front a war would open has both.
    const line = prospect(g, 'ITA', opsOf(g, 'ITA')[k], undefined)!;
    expect(line.ours.some((id) => g.regions[id].ctrl === 'GER')).toBe(true);
    // (A month's orders are kept once given: a copy of the game reads them afresh.)
    const ph = staffPhase(clone(g), 'ITA')!;
    expect(ph.posture).toBe('redeploy');
    expect(ph.assembly!.length).toBeGreaterThan(0);
    for (const nm of [...ph.assembly!, ...ph.armour!]) expect(g.byName[nm].ctrl).toBe('ITA');
    // Her fast troops stand at the French frontier itself, wherever the war's best way in would lie.
    expect(ph.armour!.length).toBeGreaterThan(0);
    expect(ph.armour!.some((nm) => g.byName[nm].nb.some((j) => g.regions[j].ctrl === 'FRA'))).toBe(true);
  });

  it('with the rule off the same staff in the same months makes up nothing', () => {
    const g = opened('FRA', 1, false);
    for (let m = 0; m < 12; m++) { if (m) g.turn++; fighting(g); decide(g, 'ITA'); expect(g.flags['st:op:ITA'] ?? 0).toBeLessThanOrEqual(ops('ITA').length); }
    expect(Object.keys(g.flags).filter((k) => k.startsWith('opn:'))).toEqual([]);
  });

  it('a great choice of history\'s is taken up likelier against a country that looks taken up, never less likely', () => {
    const g = opened(null);
    fighting(g);
    const b = openingBoost(g, 'ITA', ['FRA', 'UK']);
    expect(b).toBeGreaterThan(1);
    expect(b).toBeLessThanOrEqual(1 + OPENINGS.atPeace.boost);
    expect(openingBoost(g, 'ITA', [])).toBe(1);
    expect(openingBoost(g, 'ITA', ['YUG'])).toBe(1);
  });
});

// The campaign playtester's find of 22 December 2026: a small country in the player's hands made war on its
// neighbours one after another, members of both alliances among them, and no great power ever answered, because once
// the friend had fallen nobody was at war with the taker any more. A country outside a side that made war on one of
// its members, beat it and still holds its ground is that side's enemy: a member staff faithful enough may go for it
// on that account alone, by the same lines as any chance at peace. Nothing is automatic.
describe('a fallen friend\'s country', () => {
  // (France, at war and free on the Alps in these scenes, would keep a prudent Italian staff at home: that reading
  // has its own test, 'a staff minds its own back'. Here the cause is weighed by itself.)
  let back = 0;
  beforeEach(() => { back = OPENINGS.atPeace.back; OPENINGS.atPeace.back = 0; });
  afterEach(() => { OPENINGS.atPeace.back = back; });
  /** Yugoslavia has made war on Slovakia, which fights beside the Axis, beaten it, and holds it. */
  function taken(me: string | null, seed = 1): Game {
    const g = opened(me, seed);
    declareWar(g, 'YUG', 'SVK');
    capitulate(g, 'SVK', 'YUG');
    return g;
  }

  it('is a cause to the members of its side for as long as the taker holds any of it', () => {
    const g = opened('YUG');
    expect(g.nations.SVK.align).toBe('axis_cobelligerent');
    expect(tookFrom(g, 'axis', 'YUG')).toBeNull();
    declareWar(g, 'YUG', 'SVK');
    // While Slovakia fights, the war itself makes Yugoslavia its side's enemy, as it did before.
    expect(tookFrom(g, 'axis', 'YUG')).toBeNull();
    expect(couldPounce(g, 'ITA', 'YUG')).toBe(true);
    capitulate(g, 'SVK', 'YUG');
    expect(g.nations.SVK.alive).toBe(false);
    expect(g.nations.YUG.atWar).toEqual([]);
    expect(g.regions.some((r) => r.owner === 'SVK' && r.ctrl === 'YUG')).toBe(true);
    // Nobody is at war with Yugoslavia now, and the Axis still has its cause. The Allies have none.
    expect(tookFrom(g, 'axis', 'YUG')).toBe('SVK');
    expect(tookFrom(g, 'allies', 'YUG')).toBeNull();
    expect(couldPounce(g, 'ITA', 'YUG')).toBe(true);
    expect(couldPounce(g, 'GER', 'YUG')).toBe(true);
    // Not a country that only leans to that side, not the other side, and never the country itself.
    expect(g.nations.HUN.align).toBe('leaning_axis');
    expect(couldPounce(g, 'HUN', 'YUG')).toBe(false);
    expect(couldPounce(g, 'GRE', 'YUG')).toBe(false);
    expect(couldPounce(g, 'YUG', 'ITA')).toBe(false);
    // Where history's book stands nobody takes a chance history did not, and with the rule off nobody at all.
    const book = clone(g);
    book.flags.hist = 2;
    expect(couldPounce(book, 'ITA', 'YUG')).toBe(false);
    const off = clone(g);
    setOpenings(off, false);
    expect(couldPounce(off, 'ITA', 'YUG')).toBe(false);
    expect(pounceRead(off, 'ITA', 'YUG')).toBeNull();
    // The ground lost again, the cause is gone with it.
    const back = clone(g);
    for (const r of back.regions) if (r.owner === 'SVK') r.ctrl = 'GER';
    expect(tookFrom(back, 'axis', 'YUG')).toBeNull();
    expect(couldPounce(back, 'ITA', 'YUG')).toBe(false);
  });

  it('is no cause where the fallen country began that war itself', () => {
    const g = opened('YUG');
    declareWar(g, 'SVK', 'YUG');
    capitulate(g, 'SVK', 'YUG');
    expect(g.regions.some((r) => r.owner === 'SVK' && r.ctrl === 'YUG')).toBe(true);
    expect(tookFrom(g, 'axis', 'YUG')).toBeNull();
    expect(couldPounce(g, 'ITA', 'YUG')).toBe(false);
  });

  it('a faithful staff goes for it on that account alone; a deaf one, and one that sits this war out, do not', () => {
    let goes = 0, stays = 0;
    for (let seed = 1; seed <= 10; seed++) {
      const g = taken('YUG', seed);
      const t = tasteOf(g, 'ITA');
      const why = pounceRead(g, 'ITA', 'YUG');
      if (t.keen > 0 && t.loyalty >= OPENINGS.atPeace.took) { expect(why).toEqual({ why: 'took', tied: 0, with: null, friend: 'SVK' }); goes++; }
      else { expect(why).toBeNull(); stays++; }
    }
    expect(goes).toBeGreaterThan(stays);
    expect(stays).toBeGreaterThan(0);
  });

  it('warns him as an ally of the country watched in words the month\'s band has room for (25 December 2026)', () => {
    for (const on of ['SOV', 'UK', 'USA', 'POL']) {
      const g = opened('FRA');
      const mark = monthMark(g, 'FRA');
      pounceTold(g, 'ITA', on, 'up', 2, ['FRA']);
      const text = g.headlines[g.headlines.length - 1].text, heads = monthCard(g, mark, 'FRA').bands.map((b) => b.head);
      expect(text).toMatch(/^Italy is bringing its army up to your frontier, and [^:]+'s?: its staff reckons .+ army is taken up against /);
      expect(heads).toHaveLength(1);
      expect(heads[0]).toMatch(/^Italy is bringing its army up to your frontier(, and [^:…]+'s?)?$/);
    }
  });

  it('brings the army up, tells the player why, and declares war when it is up, unless he mans the frontier', () => {
    const g = taken('YUG', 2);
    const t = tasteOf(g, 'ITA');
    expect(t.keen).toBeGreaterThan(0);
    expect(t.loyalty).toBeGreaterThanOrEqual(OPENINGS.atPeace.took);
    const told: string[] = [];
    openingWatch.tell = (e) => { told.push(`${e.what}:${e.nat}:${e.on}:${e.why ?? ''}:${e.friend ?? ''}`); };
    try {
      for (let m = 0; m < 24 && !g.flags['st:op:ITA']; m++) { if (m) g.turn++; decide(g, 'ITA'); }
      const op = made(g, 'ITA');
      expect(op.id).toBe('opening:YUG');
      expect(op.declare).toEqual(['YUG']);
      expect(told).toContain('up:ITA:YUG:took:SVK');
      const card = g.headlines.find((h) => h.turn === g.turn && h.warn === 'An army on your frontier')!;
      expect(card.text).toMatch(/^Italy is bringing its army up to your frontier: you made war on Slovakia, which stood on its side, and hold what you took\. Its staff means to take it back\. It may declare war as soon as /);
      expect(card.text).toMatch(/Man the frontier you share with it and it will think again\.$/);
      expect(staffPhase(g, 'ITA')?.declare ?? []).toEqual([]);

      // He does nothing about it: the blow falls when the army is up, and the declaration says what it is for.
      const go = clone(g);
      for (let m = 0; m < t.prep + 1 && go.flags['st:go:ITA'] !== go.turn; m++) { go.turn++; decide(go, 'ITA'); }
      expect(go.flags['st:go:ITA']).toBe(go.turn);
      expect(staffPhase(go, 'ITA')!.declare).toEqual(['YUG']);
      expect(pounceTold(go, 'ITA', 'YUG', 'go')).toBe('It means to take back what you took from Slovakia.');

      // He mans the frontier Italy weighed: she stands down and says so. The cause stands, and she thinks again later.
      const off = clone(g);
      off.turn++;
      const line = prospect(off, 'ITA', made(off, 'ITA'), undefined)!;
      for (const c of off.corps) if (!c.dead && c.nat === 'YUG' && line.depth[c.reg] >= 1 && line.depth[c.reg] <= 2) c.divs *= 12;
      const now = prospect(off, 'ITA', made(off, 'ITA'), undefined);
      expect(now === null || now.ratio < 0.8 * OPENINGS.atPeace.odds).toBe(true);
      decide(off, 'ITA');
      expect(off.flags['st:op:ITA']).toBeUndefined();
      expect(off.headlines.some((h) => h.turn === off.turn && /Italy has stood its army down from your frontier/.test(h.text))).toBe(true);
      expect(tookFrom(off, 'axis', 'YUG')).toBe('SVK');
    } finally { openingWatch.tell = null; }
  });

  it('an ally of the country threatened, and of the one that threatens, reads the same reason', () => {
    // (Greece stands beside nobody here: the line for a friend is read through a seat allied to Italy.)
    const g = taken(null, 2);
    g.human = 'GER';
    const n = g.headlines.length;
    pounceTold(g, 'ITA', 'YUG', 'up', 1, ['YUG']);
    expect(g.headlines.length).toBe(n + 1);
    expect(g.headlines[n].text).toBe('Italy is bringing its army up to Yugoslavia\'s frontier: Yugoslavia made war on Slovakia, which stood on its side, and holds what it took.');
  });
});

// "I want you to really work well and try and support your allies" (Brian, 16 December 2026). Measured before this
// was built: over three whole wars no computer country ever put a reserve on a friend's ground, and Hungary fell with
// forty German divisions idle beside it.
describe('standing by a friend', () => {
  /** Every staff dealt the same loyalty, for the length of one test. */
  const loyal = <T>(l: number, run: () => T): T => {
    const was = OPENINGS.taste.loyalty;
    OPENINGS.taste.loyalty = [l, l];
    try { return run(); } finally { OPENINGS.taste.loyalty = was; }
  };
  /** Belgium in the war beside France, the two provinces of its frontier with Germany left bare. */
  function belgium(me: string | null = null): Game {
    const g = opened(me);
    g.nations.BEL.align = 'allies';
    setWar(g, 'BEL', 'GER');
    for (const r of g.regions) if (r.owner === 'BEL' && r.nb.some((j) => g.regions[j].ctrl === 'GER')) {
      for (const c of g.corps) if (c.reg === r.id && c.nat === 'BEL' && c.kind !== 'fort') c.reg = g.nations.BEL.capital;
    }
    return g;
  }
  const lentOf = (g: Game, nat: string) => g.corps.filter((c) => c.nat === nat && !c.dead && g.flags[`hlp:${c.id}`] !== undefined);

  it('a staff stands by the friends that fight its own enemy, by its loyalty and their need', () => {
    const g = opened(null);
    const H = OPENINGS.help!;
    expect(atWar(g, 'FRA', 'GER') && atWar(g, 'POL', 'GER') && allied(g, 'FRA', 'POL')).toBe(true);
    // A faithful staff weighs a friend's ground before anything is lost; a friend at peace is nobody's to stand by.
    expect(friendNeed(g, 'UK')).toBe(0);
    const faithful = loyal(1, () => standsBy(g, 'FRA'))!;
    expect(faithful.get('UK')).toBeCloseTo(H.base, 6);
    expect(faithful.has('BEL')).toBe(false);
    expect(faithful.has('FRA')).toBe(false);
    // The enemy at a friend's capital (East Prussia lies next to Warsaw): every staff comes, the faithful with more,
    // and a cold one leaves an unhurt friend to itself.
    const seat = g.regions[g.nations.POL.capital];
    expect(seat.nb.some((j) => g.regions[j].ctrl === 'GER')).toBe(true);
    expect(friendNeed(g, 'POL')).toBe(H.gate);
    expect(faithful.get('POL')).toBeCloseTo(H.base + (1 - H.base) * H.gate, 6);
    const cold = loyal(0.2, () => standsBy(g, 'FRA'))!;
    expect(cold.get('POL')).toBeCloseTo(H.dire * H.gate, 6);
    expect(cold.has('UK')).toBe(false);
    // With no enemy at the gate and nothing lost, the cold staff stands by nobody.
    const far = clone(g);
    for (const j of far.regions[far.nations.POL.capital].nb) if (far.regions[j].ctrl === 'GER') far.regions[j].ctrl = 'POL';
    expect(friendNeed(far, 'POL')).toBe(0);
    expect(loyal(0.2, () => standsBy(far, 'FRA'))).toBeNull();
    // Half its home country lost: its need is whole.
    const home = g.regions.filter((r) => r.owner === 'POL' && r.id !== seat.id).sort((a, b) => b.vp - a.vp);
    for (const r of home) { if (homeLost(g, 'POL') >= 0.5) break; r.ctrl = 'GER'; }
    expect(friendNeed(g, 'POL')).toBe(1);
    expect(loyal(0.2, () => standsBy(g, 'FRA'))!.get('POL')).toBeCloseTo(H.dire, 6);
    expect(loyal(1, () => standsBy(g, 'FRA'))!.get('POL')).toBe(1);
  });

  it('nobody with the rule off, where history\'s book stands, or for the player\'s own country', () => {
    loyal(1, () => {
      const g = opened(null);
      expect(standsBy(g, 'FRA')).not.toBeNull();
      for (const stop of [1, 2]) { const h = clone(g); h.flags.hist = stop; expect(standsBy(h, 'FRA')).toBeNull(); }
      const off = clone(g);
      setOpenings(off, false);
      expect(standsBy(off, 'FRA')).toBeNull();
      expect(standsBy(g, 'SWE')).toBeNull(); // a country at peace has nobody's war to help in
      const fra = opened('FRA');
      expect(standsBy(fra, 'FRA')).toBeNull();
      expect(standsBy(fra, 'UK')!.has('FRA')).toBe(true);
      // Nor a staff whose army another rule places (Japan's, in the file).
      expect(OPENINGS.help!.leave).toEqual(['JAP']);
      OPENINGS.help!.leave = ['JAP', 'FRA'];
      try { expect(standsBy(g, 'FRA')).toBeNull(); expect(standsBy(g, 'UK')).not.toBeNull(); } finally { OPENINGS.help!.leave = ['JAP']; }
    });
  });

  it('its spare corps go to hold a friend\'s bare line, marked as lent and no more than its share; none with the rule off', () => {
    loyal(1, () => {
      const g = belgium();
      const off = clone(g);
      setOpenings(off, false);
      const sent: string[] = [];
      reserveWatch.tell = (e) => { if (e.nat === 'FRA' && e.to.owner === 'BEL') sent.push(e.corps.name); };
      const reach = OPENINGS.help!.reach;
      try {
        runAI(off, 'FRA');
        expect(sent).toEqual([]);
        expect(lentOf(off, 'FRA')).toEqual([]);
        // A neighbour's line and no further: with no reach nobody goes.
        const near = clone(g);
        OPENINGS.help!.reach = 0;
        runAI(near, 'FRA');
        expect(sent).toEqual([]);
        expect(lentOf(near, 'FRA')).toEqual([]);
        OPENINGS.help!.reach = reach;
        runAI(g, 'FRA');
      } finally { reserveWatch.tell = null; OPENINGS.help!.reach = reach; }
      expect(sent.length).toBeGreaterThan(0);
      const lent = lentOf(g, 'FRA');
      expect(lent.map((c) => c.name).sort()).toEqual([...sent].sort());
      for (const c of lent) expect(g.regions[c.reg].owner === 'BEL' || g.regions[c.reg].owner === 'FRA').toBe(true);
      expect(lent.some((c) => g.regions[c.reg].owner === 'BEL')).toBe(true);
      const field = g.corps.filter((c) => c.nat === 'FRA' && !c.dead && c.kind !== 'fort').length;
      expect(lent.length).toBeLessThanOrEqual(Math.floor(OPENINGS.help!.most * field));
      // The mark is kept in the save, and the staff sends no second wave past its share.
      const again = clone(g);
      expect(lentOf(again, 'FRA').length).toBe(lent.length);
      const was = OPENINGS.help!.most;
      OPENINGS.help!.most = lent.length / field;
      try {
        for (const c of again.corps) if (c.nat === 'FRA') c.ap = 6;
        runAI(again, 'FRA');
        expect(lentOf(again, 'FRA').length).toBeLessThanOrEqual(lent.length);
      } finally { OPENINGS.help!.most = was; }
    });
  });

  it('a lent corps comes home, and loses its mark, when the friend is no longer stood by', () => {
    loyal(1, () => {
      const g = belgium();
      runAI(g, 'FRA');
      const lent = lentOf(g, 'FRA');
      expect(lent.length).toBeGreaterThan(0);
      // A corps marked as lent that stands on its own country's ground is a reserve like any other the next time its staff looks.
      const home = clone(g);
      const idle = home.corps.find((c) => c.nat === 'FRA' && !c.dead && c.kind !== 'fort' && home.regions[c.reg].owner === 'FRA' && home.flags[`hlp:${c.id}`] === undefined)!;
      home.flags[`hlp:${idle.id}`] = home.turn;
      setOpenings(home, false);
      runAI(home, 'FRA');
      expect(home.flags[`hlp:${idle.id}`]).toBeUndefined();
      // The rule turned off in the middle of a war: nobody is stood by, and the staff brings its corps back.
      setOpenings(g, false);
      for (let m = 0; m < 4 && lentOf(g, 'FRA').length; m++) { for (const c of g.corps) if (c.nat === 'FRA') c.ap = 6; runAI(g, 'FRA'); }
      expect(lentOf(g, 'FRA')).toEqual([]);
      for (const c of lent) if (!c.dead) expect(g.regions[c.reg].owner).toBe('FRA');
    });
  });

  // (Four whole wars followed corps by corps, 22 December 2026: of 98 corps marked as lent 25 ever stood on the
  // friend's ground. A corps no train could take nearer was marked and stayed where it was; one that set off was
  // called elsewhere the month after; and a country with an army in a side theatre lost every journey each month.)
  it('nobody is promised who cannot get there: a corps is marked and counted only once it has set off', () => {
    loyal(1, () => {
      const g = belgium();
      // An army that takes no train (a slow command): a friend's line is within a month's march, or out of reach.
      g.nations.FRA.slowCommand = true;
      const march = OPENINGS.help!.march;
      expect(march).toBeGreaterThan(0);
      expect(helpAsks().march).toBe(march);
      const sent: Corps[] = [];
      reserveWatch.tell = (e) => { if (e.nat === 'FRA' && e.to.owner === 'BEL' && !e.kept) sent.push(e.corps); };
      try {
        const none = clone(g);
        OPENINGS.help!.march = 0;
        runAI(none, 'FRA');
        expect(sent).toEqual([]);
        expect(lentOf(none, 'FRA')).toEqual([]);
        OPENINGS.help!.march = march;
        const at = new Map(g.corps.map((c) => [c.id, c.reg]));
        runAI(g, 'FRA');
        expect(sent.length).toBeGreaterThan(0);
        const lent = lentOf(g, 'FRA');
        expect(lent.length).toBeGreaterThan(0);
        for (const c of lent) expect(c.reg).not.toBe(at.get(c.id));
        for (const c of sent) if (c.reg === at.get(c.id)) { expect(g.flags[`hlp:${c.id}`]).toBeUndefined(); expect(g.flags[`hlpTo:${c.id}`]).toBeUndefined(); }
        // Still on its way a corps keeps where it is bound; on the friend's ground it is on its way no more.
        for (const c of lent) {
          expect(g.flags[`hlp:${c.id}`]).toBe(g.turn);
          expect(g.flags[`hlpTo:${c.id}`] === undefined).toBe(g.regions[c.reg].owner === 'BEL');
        }
      } finally { reserveWatch.tell = null; OPENINGS.help!.march = march; }
    });
  });

  it('a corps on its way keeps on to that friend; a month with no step, or nobody stood by, calls it off', () => {
    loyal(1, () => {
      const g = belgium();
      // A corps the staff would send this month, found on a copy of the war.
      const dry = clone(g);
      let pick = -1, bound = -1;
      reserveWatch.tell = (e) => { if (pick < 0 && e.nat === 'FRA' && e.to.owner === 'BEL' && !e.kept && dry.regions[e.corps.reg].owner === 'FRA') { pick = e.corps.id; bound = e.to.id; } };
      try { runAI(dry, 'FRA'); } finally { reserveWatch.tell = null; }
      expect(pick).toBeGreaterThanOrEqual(0);
      const onWay = (x: Game, last: number, ap: number): Corps => {
        const c = x.corps.find((q) => q.id === pick)!;
        x.flags[`hlp:${pick}`] = last;
        x.flags[`hlpTo:${pick}`] = bound;
        c.ap = ap;
        return c;
      };
      // It made its step last month: this month it goes on, to the friend it was sent to.
      const on = clone(g);
      const c = onWay(on, on.turn - 1, 6);
      const from = c.reg;
      runAI(on, 'FRA');
      expect(c.reg).not.toBe(from);
      expect(on.flags[`hlp:${pick}`]).toBe(on.turn);
      const now = on.regions[c.reg];
      if (now.owner === 'BEL') expect(on.flags[`hlpTo:${pick}`]).toBeUndefined();
      else expect(on.regions[on.flags[`hlpTo:${pick}`]].owner).toBe('BEL');
      // With no moves in hand it waits a month and is still on its way; after a whole month without a step it is
      // called off, and on its own country's ground it is lent to nobody.
      const waits = clone(g);
      onWay(waits, waits.turn - 1, 0);
      runAI(waits, 'FRA');
      expect(waits.flags[`hlpTo:${pick}`]).toBe(bound);
      expect(waits.flags[`hlp:${pick}`]).toBe(waits.turn - 1);
      const stale = clone(g);
      onWay(stale, stale.turn - 2, 0);
      runAI(stale, 'FRA');
      expect(stale.flags[`hlpTo:${pick}`]).toBeUndefined();
      expect(stale.flags[`hlp:${pick}`]).toBeUndefined();
      // Nobody stood by any more (the rule turned off): nobody is on his way.
      const off = clone(g);
      onWay(off, off.turn - 1, 0);
      setOpenings(off, false);
      runAI(off, 'FRA');
      expect(off.flags[`hlpTo:${pick}`]).toBeUndefined();
      expect(off.flags[`hlp:${pick}`]).toBeUndefined();
    });
  });

  it('a staff with an army in a side theatre keeps its journeys like any other', () => {
    loyal(1, () => {
      // Britain, with her army in Egypt under a staff of its own, has a corps at home on its way to France.
      const g = opened(null);
      expect(standsBy(g, 'UK')!.has('FRA')).toBe(true);
      const c = g.corps.find((q) => q.nat === 'UK' && !q.dead && q.kind !== 'fort' && g.regions[q.reg].owner === 'UK' && q.reg === g.nations.UK.capital)
        ?? g.corps.find((q) => q.nat === 'UK' && !q.dead && q.kind !== 'fort' && g.regions[q.reg].owner === 'UK' && g.regions[q.reg].ctrl === 'UK')!;
      const to = g.regions[g.nations.FRA.capital];
      g.flags[`hlp:${c.id}`] = g.turn - 1;
      g.flags[`hlpTo:${c.id}`] = to.id;
      c.ap = 0;
      runAI(g, 'UK');
      expect(g.flags[`hlpTo:${c.id}`]).toBe(to.id);
      expect(g.flags[`hlp:${c.id}`]).toBe(g.turn - 1);
    });
  });

  // (The same four wars: three German fast corps a month on their way to Bucharest were railed back for their own
  // staff's summer offensive, and Romania fell two months later.)
  it('a corps on its way to a friend is not taken for its own staff\'s offensive', () => {
    loyal(1, () => {
      // Germany's first month: its army closes up on Poland, and Slovakia fights that war beside it.
      const g = opened(null);
      expect(standsBy(g, 'GER')!.has('SVK')).toBe(true);
      const slovakia = g.regions.find((r) => r.owner === 'SVK' && r.ctrl === 'SVK')!;
      const byPoland = (x: Game, id: number): boolean => x.regions[id].owner === 'POL' || x.regions[id].nb.some((j) => x.regions[j].owner === 'POL');
      // A corps in the rear that the staff brings up to the Polish front this month, found on a copy of the war.
      const dry = clone(g);
      const at = new Map(dry.corps.map((c) => [c.id, c.reg]));
      runAI(dry, 'GER');
      const up = dry.corps.find((c) => c.nat === 'GER' && !c.dead && !byPoland(dry, at.get(c.id)!) && byPoland(dry, c.reg));
      expect(up).toBeDefined();
      // On its way to Slovakia since last month, the same corps goes on there, and the offensive goes without it.
      const c = g.corps.find((q) => q.id === up!.id)!;
      g.flags[`hlp:${c.id}`] = g.turn - 1;
      g.flags[`hlpTo:${c.id}`] = slovakia.id;
      runAI(g, 'GER');
      expect(g.regions[c.reg].owner).toBe('SVK');
      expect(g.flags[`hlp:${c.id}`]).toBe(g.turn);
      expect(g.flags[`hlpTo:${c.id}`]).toBeUndefined();
    });
  });

  it('tells the player when the help is for his own line, once in a while, and nobody else\'s help', () => {
    const g = opened('FRA');
    const at = g.regions.find((r) => r.owner === 'FRA' && r.ctrl === 'FRA')!;
    const n = g.headlines.length;
    helpTold(g, 'UK', 'I Corps', at);
    expect(g.headlines.length).toBe(n + 1);
    expect(g.headlines[n].text).toBe(`The United Kingdom stands by you: its I Corps is coming up to help hold ${at.name}. It stays its own to command, and goes home when its own line needs it.`);
    helpTold(g, 'UK', 'II Corps', at);
    expect(g.headlines.length).toBe(n + 1);
    g.turn += OPENINGS.help!.again;
    helpTold(g, 'UK', 'II Corps', at);
    expect(g.headlines.length).toBe(n + 2);
    const pol = g.regions.find((r) => r.owner === 'POL' && r.ctrl === 'POL')!;
    helpTold(g, 'UK', 'III Corps', pol);
    expect(g.headlines.length).toBe(n + 2);
  });
});

// The campaign playtest's find of 22 December 2026: Ireland took Ulster with one division in the war's second month
// and held it to December 1945, with fifteen to thirty-six British divisions at home and ships for five corps a
// month. Two rules stood in the way: "a nation with the enemy on its own soil sends nobody by sea", written for an
// invaded mainland, and the second front's force of three corps asked at the quay before any crossing.
describe('its own country across the water', () => {
  const put = (g: Game, c: Corps, to: Region): void => { const from = g.regions[c.reg]; from.units.splice(from.units.indexOf(c), 1); c.reg = to.id; to.units.push(c); };
  /** Ireland at war with Britain and standing in Ulster with its army, in the war's first month. */
  function seized(on = true, me: string | null = null): { g: Game; ulster: Region } {
    const g = opened(me, 7, on);
    const ulster = g.byName.Ulster;
    setWar(g, 'IRL', 'UK');
    for (const c of [...ulster.units]) if (c.nat !== 'IRL') put(g, c, g.regions[g.nations.UK.capital]);
    ulster.ctrl = 'IRL';
    put(g, g.corps.find((c) => c.nat === 'IRL' && !c.dead && c.kind !== 'fort')!, ulster);
    return { g, ulster };
  }

  it('is ground of its own that an enemy holds and no army can march to: only with the rule on, and never where history\'s book stands', () => {
    const { g, ulster } = seized();
    expect(ulster.owner).toBe('UK');
    expect(ulster.nb.every((j) => g.regions[j].ctrl === 'IRL')).toBe(true);
    expect(lostOverSea(g, 'UK', ulster)).toBe(true);
    expect(holdsOurs(g, 'UK', 'IRL')).toBe(true);
    expect(holdsOurs(g, 'UK', 'GER')).toBe(false);
    // Ireland's own ground is not Britain's to call lost, nor is Ulster Ireland's.
    expect(lostOverSea(g, 'UK', g.byName.Dublin)).toBe(false);
    expect(lostOverSea(g, 'IRL', ulster)).toBe(false);
    for (const stop of [1, 2]) { const h = clone(g); h.flags.hist = stop; expect(lostOverSea(h, 'UK', h.byName.Ulster)).toBe(false); expect(holdsOurs(h, 'UK', 'IRL')).toBe(false); }
    const off = clone(g);
    setOpenings(off, false);
    expect(lostOverSea(off, 'UK', off.byName.Ulster)).toBe(false);
    expect(holdsOurs(off, 'UK', 'IRL')).toBe(false);
    // With a British army beside it there is a land front, and the old rule stands whole: so with a friend's.
    const beside = clone(g);
    beside.byName.Connacht.ctrl = 'UK';
    expect(lostOverSea(beside, 'UK', beside.byName.Ulster)).toBe(false);
    beside.byName.Connacht.ctrl = 'FRA';
    expect(allied(beside, 'UK', 'FRA')).toBe(true);
    expect(lostOverSea(beside, 'UK', beside.byName.Ulster)).toBe(false);
    // And a mainland province the enemy has taken is the army's business, beside the front or deep behind it.
    const inv = opened(null, 7);
    const lost = inv.regions.find((r) => r.owner === 'POL' && !r.overseas && r.nb.some((j) => inv.regions[j].ctrl === 'GER') && r.nb.some((j) => inv.regions[j].ctrl === 'POL'))!;
    lost.ctrl = 'GER';
    expect(atWar(inv, 'POL', 'GER')).toBe(true);
    expect(lostOverSea(inv, 'POL', lost)).toBe(false);
    for (const j of lost.nb) if (inv.regions[j].ctrl === 'POL') inv.regions[j].ctrl = 'GER';
    expect(lost.nb.some((j) => inv.regions[j].ctrl === 'POL')).toBe(false);
    expect(inv.regions.some((r) => r.ctrl === 'POL')).toBe(true);
    expect(lostOverSea(inv, 'POL', lost)).toBe(false);
  });

  it('does not keep the staff\'s ships at home, and its holder is their first business: with the rule off they send nobody', () => {
    const { g, ulster } = seized();
    const sea = seaFoe(g, 'UK');
    expect(sea?.foe).toBe('IRL');
    expect(sea?.second).toBe(true);
    // History's list of shores has no word for the British Isles: its own ground is open to it all the same.
    expect(opensOn(g, 'UK', ulster)).toBe(true);
    expect(opensOn(g, 'UK', g.byName.Dublin)).toBe(false);
    expect(seaBase(g, 'UK', 0)?.owner).toBe('UK');
    const { g: off, ulster: there } = seized(false);
    expect(seaFoe(off, 'UK')).toBeNull();
    expect(opensOn(off, 'UK', there)).toBe(false);
  });

  it('the fewest corps that will do cross for it the month they stand at the quay; with the rule off nobody crosses', () => {
    const scene = (on: boolean): { ulster: Region; landed: { to: string; force: string[]; taken: boolean }[]; sent: Corps[] } => {
      const { g, ulster } = seized(on);
      // (The quay the staff picks with the rule on; the same harbour with it off, where the staff names none.)
      const quay = on ? seaBase(g, 'UK', 0)! : g.byName[seaBase(seized().g, 'UK', 0)!.name];
      const sent = g.corps.filter((c) => c.nat === 'UK' && !c.dead && c.kind === 'inf' && g.regions[c.reg].owner === 'UK' && !g.regions[c.reg].overseas).slice(0, 3);
      for (const c of sent) { put(g, c, quay); c.hold = false; }
      const landed: { to: string; force: string[]; taken: boolean }[] = [];
      landingWatch.tell = (e) => { if (e.nat === 'UK') landed.push({ to: e.to.name, force: e.force.map((c) => c.name), taken: e.taken }); };
      try { runAI(g, 'UK'); } finally { landingWatch.tell = null; }
      return { ulster, landed, sent };
    };
    const a = scene(true);
    expect(a.sent.length).toBe(3);
    expect(a.landed.length).toBe(1);
    expect(a.landed[0].to).toBe('Ulster');
    expect(a.landed[0].taken).toBe(true);
    // One corps of two divisions has not the staff's odds on one division dug in at Belfast; two have, and the third stays.
    expect(a.landed[0].force).toEqual(a.sent.slice(0, 2).map((c) => c.name));
    expect(a.ulster.ctrl).toBe('UK');
    expect(a.ulster.units.filter((u) => u.nat === 'UK' && !u.dead).length).toBe(2);
    const b = scene(false);
    expect(b.landed).toEqual([]);
    expect(b.ulster.ctrl).toBe('IRL');
  });

  it('is watched for by the coast watch of whoever holds it: one corps on a quay is reported, and it is the coast named', () => {
    // (The campaign playtest's find of 22 December 2026: one British corps crossed to Ulster and Ireland's player had no warning.)
    const told = (g: Game): string[] => g.headlines.map((h) => h.text).filter((t) => t.startsWith('The coast watch reports British shipping'));
    /** Britain's home army off its quays but for one corps, in a harbour within a landing of Ulster. */
    const lone = (g: Game): Region => {
      const quay = g.byName.Lancashire, inland = g.regions.find((r) => r.owner === 'UK' && !r.overseas && !r.port)!;
      expect(!!quay.port && quay.owner === 'UK' && !!inland).toBe(true);
      const field = g.corps.filter((c) => c.nat === 'UK' && !c.dead && c.kind !== 'fort' && c.kind !== 'eng' && !c.airborne && !c.town && g.regions[c.reg].owner === 'UK' && !g.regions[c.reg].overseas);
      for (const c of field) put(g, c, inland);
      put(g, field.find((c) => c.kind === 'inf')!, quay);
      return quay;
    };
    const { g } = seized(true, 'IRL');
    const quay = lone(g);
    coastReport(g, 'UK');
    expect(told(g)).toEqual([`The coast watch reports British shipping gathering at ${harbourName(quay)}, with troops on the quays: enough to carry one corps. Ulster is within their reach, and a landing could come as soon as next month.`]);
    expect(g.flags['st:watch:IRL']).toBe(g.turn);
    // Once in the watch's half year, whichever harbour the corps stands in; then again.
    put(g, quay.units.find((u) => u.nat === 'UK' && u.kind === 'inf')! as Corps, g.byName.Clydeside);
    g.turn += 1;
    coastReport(g, 'UK');
    expect(told(g).length).toBe(1);
    g.turn += NAVY.watch!.every;
    coastReport(g, 'UK');
    expect(told(g).length).toBe(2);
    expect(told(g)[1]).toContain(`gathering at ${harbourName(g.byName.Clydeside)}`);
    expect(told(g)[1]).toContain('Ulster is within their reach');
    // With the rule off one corps on a quay is no gathering, as it never was; two are, and the coast named is Ireland's own.
    const off = seized(false, 'IRL').g;
    const there = lone(off);
    coastReport(off, 'UK');
    expect(told(off)).toEqual([]);
    put(off, off.corps.find((c) => c.nat === 'UK' && !c.dead && c.kind === 'inf' && c.reg !== there.id)!, there);
    coastReport(off, 'UK');
    expect(told(off).length).toBe(1);
    expect(told(off)[0]).not.toContain('Ulster');
    // The player's own lone corps in a harbour of his is seen as it always was: nobody mans a harbour for it.
    const mine = seized(true, 'UK').g;
    lone(mine);
    const before = mine.headlines.length;
    coastReport(mine, 'UK');
    expect(mine.headlines.length).toBe(before);
    expect(mine.flags['st:watch:IRL']).toBeUndefined();
  });
});

describe('a chance at sea', () => {
  const put = (g: Game, c: Corps, to: Region): void => { const from = g.regions[c.reg]; from.units.splice(from.units.indexOf(c), 1); c.reg = to.id; to.units.push(c); };
  /** Every staff dealt a sharp eye for an opening and the appetite to go with it, for the length of one test. */
  const keen = <T>(run: () => T): T => {
    const eye = OPENINGS.taste.eye, appetite = OPENINGS.taste.appetite;
    OPENINGS.taste.eye = [0.2, 0.2];
    OPENINGS.taste.appetite = [0.45, 0.45];
    try { return run(); } finally { OPENINGS.taste.eye = eye; OPENINGS.taste.appetite = appetite; }
  };
  /** With no chance at sea in the file, for the length of one call. */
  const without = <T>(run: () => T): T => { OPENINGS.atSea = false; try { return run(); } finally { OPENINGS.atSea = true; } };
  /**
   * Italy at war with Britain and with France in the war's first month, at a stop of the history dial ('Loose', where
   * no shore waits for history's date, unless another is asked): its army stands on the Alps and in Libya, and the
   * garrison of Sardinia has been called to the mainland.
   */
  function scene(stop = 4, on = true): { g: Game; sardinia: Region } {
    const g = opened(null, 1, on);
    setWar(g, 'ITA', 'UK');
    setWar(g, 'ITA', 'FRA');
    if (stop !== 3) g.flags.hist = stop;
    const sardinia = g.byName.Sardinia;
    for (const c of [...sardinia.units]) if (c.nat === 'ITA') put(g, c, g.regions[g.nations.ITA.capital]);
    return { g, sardinia };
  }

  it('is an opening read from the shores a staff could land on: his army taken up against another enemy, and away from them', () => {
    const { g } = scene();
    // The staff Britain is dealt in this war asks to see more of his army away than it does: no chance.
    const tied = keen(() => seaChance(g, 'UK', 'ITA'))!.tied;
    expect(tasteOf(g, 'UK').eye).toBeGreaterThan(tied);
    expect(seaChance(g, 'UK', 'ITA')).toBeNull();
    keen(() => {
      const O = seaChance(g, 'UK', 'ITA')!;
      expect(O.enemy).toBe('ITA');
      expect(O.why).toBe('tied');
      expect(O.with).toBe('FRA');
      expect(O.tied).toBeGreaterThan(0.2);
      expect(O.ask).toBeLessThan(1);
      // An enemy with no other war on his hands is tied down by nobody.
      const alone = opened(null, 1);
      alone.flags.hist = 4;
      setWar(alone, 'ITA', 'UK');
      expect(seaChance(alone, 'UK', 'ITA')).toBeNull();
      // But an army fighting the staff's own in another theatre is taken up there: half of Italy's field army on the
      // frontier of British Africa, in battle this month, is away from Sardinia to a British staff, and "elsewhere"
      // is the word for it.
      const africa = opened(null, 1);
      africa.flags.hist = 4;
      setWar(africa, 'ITA', 'UK');
      const border = africa.regions.find((r) => r.ctrl === 'ITA' && r.overseas && r.nb.some((j) => africa.regions[j].ctrl === 'UK'))!;
      const army = africa.corps.filter((c) => c.nat === 'ITA' && !c.dead && c.kind !== 'fort' && !africa.regions[c.reg].overseas);
      for (const c of army.slice(0, Math.ceil(army.length / 2))) put(africa, c, border);
      (africa.nations.ITA.lastFight ??= {}).UK = africa.turn;
      const shores = africa.regions.filter((r) => r.ctrl === 'ITA' && r.name === 'Sardinia').map((r) => r.id);
      expect(tiedRead(africa, 'UK', 'ITA', shores).tied).toBe(0);
      expect(tiedRead(africa, 'UK', 'ITA', shores, true).tied).toBeGreaterThan(0.3);
      const A = seaChance(africa, 'UK', 'ITA')!;
      expect(A.why).toBe('tied');
      expect(A.with).toBe('UK');
      // (On a land front the rule is as it was: the rest of the enemy's line is not elsewhere.)
      expect(openingFor(africa, 'UK', { enemies: ['ITA'], ours: [], edge: shores })).toBeNull();
      // Nor is one whose shores are out of a landing's reach of the seas the staff sails from.
      expect(seaChance(g, 'UK', 'ITA', [])).toBeNull();
      expect(seaChance(g, 'UK', 'ITA', g.byName.Clydeside.seas)).toBeNull();
      // Nothing with the switch off, where history's book stands, with no chance at sea in the file, for a staff
      // whose wars are decided elsewhere, or for the player's own country.
      const off = clone(g);
      setOpenings(off, false);
      expect(seaChance(off, 'UK', 'ITA')).toBeNull();
      for (const stop of [1, 2]) { const h = clone(g); h.flags.hist = stop; expect(seaChance(h, 'UK', 'ITA')).toBeNull(); }
      expect(without(() => seaChance(g, 'UK', 'ITA'))).toBeNull();
      const leave = OPENINGS.leave;
      OPENINGS.leave = [...leave, 'UK'];
      try { expect(seaChance(g, 'UK', 'ITA')).toBeNull(); } finally { OPENINGS.leave = leave; }
      const mine = clone(g);
      mine.human = 'UK';
      expect(seaChance(mine, 'UK', 'ITA')).toBeNull();
      // History's dates stand at the stop that keeps them: Italy's own shores, the islands too, are shut to a
      // second front until April 1943 there, and a shore shut to the staff is no shore to read an opening from.
      const usual = scene(3).g;
      expect(opensOn(usual, 'UK', usual.byName.Sardinia)).toBe(true);
      expect(seaChance(usual, 'UK', 'ITA')).toBeNull();
      expect(seaFoe(usual, 'UK')).toBeNull();
    });
  });

  it('turns the staff\'s ships to him without the quiet year, for a season, and after it only while the opening still reads', () => {
    const { g } = scene();
    keen(() => {
      const sea = seaFoe(g, 'UK');
      expect(sea?.foe).toBe('ITA');
      expect(sea?.second).toBe(true);
      expect(g.flags['st:foeCh:UK']).toBe(1);
      expect(quietWith(g, 'UK', 'ITA')).toBeLessThan(12);
      expect(seaBase(g, 'UK', 0)?.owner).toBe('UK');
      // With no chance at sea, or with the rule off, the staff waits its quiet year as it always did.
      const b = scene().g;
      expect(without(() => seaFoe(b, 'UK'))).toBeNull();
      expect(b.flags['st:foe:UK']).toBeUndefined();
      expect(b.flags['st:foeCh:UK']).toBeUndefined();
      expect(seaFoe(scene(4, false).g, 'UK')).toBeNull();
      // While the opening reads it keeps him, season after season.
      const still = clone(g);
      still.turn += 3;
      expect(seaFoe(still, 'UK')?.foe).toBe('ITA');
      expect(still.flags['st:foeAt:UK']).toBe(still.turn);
    });
    // The opening gone (the staff's own eye asks more than it sees): he is kept for the season, and then let go.
    expect(clone(g).flags['st:foeCh:UK']).toBe(1);
    expect(seaFoe(g, 'UK')?.foe).toBe('ITA');
    g.turn += 2;
    expect(seaFoe(g, 'UK')?.foe).toBe('ITA');
    g.turn += 1;
    expect(seaFoe(g, 'UK')).toBeNull();
    expect(g.flags['st:foe:UK']).toBeUndefined();
    expect(g.flags['st:foeCh:UK']).toBeUndefined();
  });

  it('lands the month its force stands ready and every test passes, with no dice; the same force waits where the dice are thrown', () => {
    const run = (how: 'chance' | 'dice' | 'none'): { sardinia: Region; landed: { to: string; corps: number; taken: boolean }[]; told: string[] } => keen(() => {
      const { g, sardinia } = scene();
      // (The staff chooses him for the opening; for 'dice' the opening is then left unread at the moment of sailing.)
      const sea = how === 'none' ? without(() => seaFoe(g, 'UK')) : seaFoe(g, 'UK');
      const quay = how === 'none' ? g.byName.Cornwall : seaBase(g, 'UK', 0)!;
      expect(quay.name).toBe('Cornwall');
      expect(sea?.foe).toBe(how === 'none' ? undefined : 'ITA');
      const sent = g.corps.filter((c) => c.nat === 'UK' && !c.dead && c.kind === 'inf' && g.regions[c.reg].owner === 'UK' && !g.regions[c.reg].overseas).slice(0, 3);
      for (const c of sent) { put(g, c, quay); c.hold = false; }
      const landed: { to: string; corps: number; taken: boolean }[] = [], told: string[] = [];
      landingWatch.tell = (e) => { if (e.nat === 'UK') landed.push({ to: e.to.name, corps: e.force.length, taken: e.taken }); };
      openingWatch.tell = (e) => { if (e.what === 'landing') told.push(`${e.nat} on ${e.on}: ${e.why}, against ${e.with}`); };
      try { if (how === 'chance') runAI(g, 'UK'); else without(() => runAI(g, 'UK')); } finally { landingWatch.tell = null; openingWatch.tell = null; }
      return { sardinia, landed, told };
    });
    const a = run('chance');
    expect(a.landed).toEqual([{ to: 'Sardinia', corps: 3, taken: true }]);
    expect(a.sardinia.ctrl).toBe('UK');
    expect(a.told).toEqual(['UK on ITA: tied, against FRA']);
    // (The war's dice for Britain's landing say no in its first month.)
    const b = run('dice');
    expect(b.landed).toEqual([]);
    expect(b.sardinia.ctrl).toBe('ITA');
    const c = run('none');
    expect(c.landed).toEqual([]);
    expect(c.told).toEqual([]);
  });

  it('tells the player when the landing is on him or his ally, or made by his ally, and nobody else', () => {
    const O: Opening = { ask: 0.9, enemy: 'ITA', why: 'tied', tied: 0.5, with: 'FRA', friend: null };
    const ita = opened('ITA');
    const at = ita.byName.Sardinia.id;
    let n = ita.headlines.length;
    openingLanded(ita, 'UK', O, at);
    expect(ita.headlines.length).toBe(n + 1);
    expect(ita.headlines[n].text).toBe('The United Kingdom takes its chance by sea: its staff reckons your army is taken up against France, and lands at Sardinia.');
    expect(ita.headlines[n].kind).toBe('event');
    openingLanded(ita, 'UK', { ...O, with: 'UK' }, at);
    expect(ita.headlines[n + 1].text).toBe('The United Kingdom takes its chance by sea: its staff reckons your army is taken up elsewhere, and lands at Sardinia.');
    const fra = opened('FRA');
    n = fra.headlines.length;
    openingLanded(fra, 'UK', O, at);
    expect(fra.headlines[n].text).toBe('The United Kingdom takes its chance by sea: its staff reckons Italy\'s army is taken up against you, and lands at Sardinia.');
    expect(fra.headlines[n].kind).toBe('info');
    openingLanded(fra, 'UK', { ...O, why: 'help', friend: 'FRA' }, at);
    expect(fra.headlines[n + 1].text).toBe('The United Kingdom lands at Sardinia to take the weight off you.');
    const swe = opened('SWE');
    n = swe.headlines.length;
    openingLanded(swe, 'UK', O, at);
    expect(swe.headlines.length).toBe(n);
  });
});


describe('the moments that concern the player, on the month\'s card', () => {
  it('have a title of their own, and the card sets them above the battles; other countries\' wars have none', () => {
    const fra = opened('FRA');
    const mark = monthMark(fra, 'FRA');
    const at = fra.regions.find((r) => r.owner === 'FRA' && r.ctrl === 'FRA')!;
    const last = (g: Game) => g.headlines[g.headlines.length - 1];
    helpTold(fra, 'UK', 'I Corps', at);
    expect(last(fra).head).toBe(`The United Kingdom stands by you at ${at.name}`);
    // The card: a brass NEWS band, or the NEWS item above the first battle row where two bands stand already.
    const card = monthCard(fra, mark, 'FRA');
    const face = [...card.bands.map((b) => `${b.word}: ${b.head}`), ...card.rows.slice(0, card.show).map((r) => `${r.tag}: ${r.head}`)];
    expect(face).toContain(`NEWS: The United Kingdom stands by you at ${at.name}`);
    // A chance taken against him, on land and by sea; a friend's attack and landing for him.
    const O: Opening = { ask: 0.8, enemy: 'FRA', why: 'tied', tied: 0.6, with: 'GER', friend: null };
    openingTold(fra, 'ITA', O);
    expect(last(fra).head).toBe('Italy takes its chance against you');
    const corsica = fra.byName.Corsica.id;
    openingLanded(fra, 'ITA', O, corsica);
    expect(last(fra).head).toBe('Italy takes its chance by sea at Corsica');
    const help: Opening = { ask: 0.85, enemy: 'GER', why: 'help', tied: 0.1, with: 'FRA', friend: 'FRA' };
    openingTold(fra, 'UK', help);
    expect(last(fra).head).toBe('The United Kingdom attacks to take the weight off you');
    openingLanded(fra, 'UK', { ...help, enemy: 'ITA' }, fra.byName.Sardinia.id);
    expect(last(fra).head).toBe('The United Kingdom lands at Sardinia');
    // An enemy's attack on him to help a friend of its own.
    openingTold(fra, 'ITA', { ...O, why: 'help', friend: 'GER' });
    expect(last(fra).head).toBe('Italy attacks you to take the weight off Germany');
    // An ally's chance against a third country is news as before, with no title: it is not his own war's moment.
    const n = fra.headlines.length;
    openingLanded(fra, 'UK', { ...O, enemy: 'ITA', with: 'FRA' }, fra.byName.Sardinia.id);
    expect(fra.headlines.length).toBe(n + 1);
    expect(last(fra).head).toBeUndefined();
    // The title is display only: it is saved with the line and changes nothing else of the war.
    const back = loadGame(saveGame(fra))!;
    expect(back.headlines.filter((h) => h.head).map((h) => h.head)).toEqual(fra.headlines.filter((h) => h.head).map((h) => h.head));
  });
});
