// The raid's card in the 3D game (release 2, unreal/TheaterCommand/Rules/campaign-bridge.ts raidCardOf; the air battle
// tester, 26 December 2026, finds 71 and 72). Over a place out of sight the card said "No fighters in reach" beside odds
// and losses that allowed for hundreds; and a strike that should sink four carriers had no box for them. The card only
// words the rules' own plan: no war changes.
import { describe, expect, it } from 'vitest';
import { switchRaidFog } from '../src/campaign/airfog';
import { scout, type RaidKind } from '../src/campaign/airwar';
import { syncWings } from '../src/campaign/carriers';
import { setEveryHit } from '../src/campaign/everyhit';
import { createGame } from '../src/campaign/game';
import { SIGHT, sightOf } from '../src/campaign/intel';
import { CLASSES, NAVY, zoneOf } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, previewRaid, raidTargetsFor, setAirfieldTargets, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

// eslint-disable-next-line @typescript-eslint/no-explicit-any
const TC = (globalThis as any).TC;

/** Germany at war with its neighbors in the summer of 1940 or soon after, the player's month open. */
const WAR: string = (() => {
  const g = startOpen(createGame(3, 'GER'));
  for (let m = 0; m < 14; m++) {
    let guard = 0;
    while (!humanUp(g) && guard++ < 200) stepAI(g);
    beginHuman(g);
    if (m > 3 && raidTargetsFor(g, 'bomb').length > 5) break;
    endHuman(g);
  }
  return saveGame(g);
})();
const war = (fog: boolean): Game => { const g = loadGame(WAR)!; switchRaidFog(g, fog); setAirfieldTargets(g, true); return g; };
const KINDS: RaidKind[] = ['bomb', 'superiority', 'airfield', 'ground', 'strike'];
/** Every raid of these kinds the player can fly, as the 3D game's card has it, beside the rules' plan. */
const cards = (g: Game, kinds = KINDS) => {
  TC.load(saveGame(g));
  return kinds.flatMap((k) => raidTargetsFor(g, k).slice(0, 12).map((t) => ({ k, t: t.id, p: previewRaid(g, k, t.id) })).filter((x) => !x.p.why)
    .map((x) => ({ ...x, c: TC.page(`plan:${x.k}:${x.t}:${x.p.picked.join('.')}`).card })));
};

describe('the raid card over a place out of sight', () => {
  it('says what is known of the enemy fighters there, and never that there are none', () => {
    const all = cards(war(true)).filter((x) => x.p.fog && !x.p.fog.live);
    expect(all.length).toBeGreaterThan(5);
    let never = 0;
    for (const { p, c } of all) {
      const seen = p.fog!.fightersSeen;
      if (seen < 0) { never++; expect([c.foes, c.foesWords]).toEqual(['Unknown', 'enemy fighters: not scouted']); expect(c.foesTip).toContain('Scout the place'); }
      else { expect(c.foes).toBe(seen >= 1 ? `About ${Math.round(seen)}` : 'No'); expect(c.foesWords).toMatch(/^enemy fighters (seen|last seen) /); expect(c.foesTip).toContain('More may have come since.'); }
      expect(c.bombersUpTo).toBe(p.fog!.bomberLossN[0] < p.fog!.bomberLossN[1]);
      expect(c.fightersUpTo).toBe(p.fog!.fighterLossN[0] < p.fog!.fighterLossN[1]);
      expect(p.effects.join(' ')).not.toContain('No fighters will come up to meet it.');
      const odds = c.hits.find((h: { words: string }) => h.words.startsWith('fighter odds'));
      if (odds) expect(odds.words).toBe('fighter odds going in, at the worst');
    }
    expect(never).toBeGreaterThan(0);
  });

  it('in sight, scouted or with the fog switched off, it counts the fighters as before', () => {
    const g = war(true);
    let flown = 0;
    for (const x of cards(g, ['bomb', 'superiority', 'airfield']).filter((y) => y.p.fog && !y.p.fog.live)) {
      const h = loadGame(saveGame(g))!;
      if (!x.p.picked.some((id) => scout(h, id, x.t).ok)) continue;
      const now = previewRaid(h, x.k, x.t);
      if (now.why) continue;
      TC.load(saveGame(h));
      expect(TC.page(`plan:${x.k}:${x.t}:${now.picked.join('.')}`).card).not.toHaveProperty('foes');
      flown++;
    }
    expect(flown).toBeGreaterThan(0);
    for (const { p, c } of [...cards(g).filter((x) => x.p.fog?.live), ...cards(war(false))]) {
      expect(c).not.toHaveProperty('foes');
      expect(c).not.toHaveProperty('bombersUpTo');
      expect(p.effects.join(' ')).not.toContain('at the worst');
    }
  });

  it('an airfield nobody has seen: the card is the same whatever stands there, and a flight over it tells', () => {
    const g = war(true), sight = sightOf(g, 'GER');
    // (Where none is out of sight in this war, a field deep in the enemy's land that a long-range group can reach.)
    const unseen = raidTargetsFor(g, 'airfield').filter((t) => sight[t.id] === SIGHT.none && !previewRaid(g, 'airfield', t.id).why);
    expect(unseen.length).toBeGreaterThan(0);
    const t = unseen[0], who = g.airFleets.find((f) => f.nat === t.holder && f.ship === undefined && f.bmr > 0) ?? g.airFleets.find((f) => f.nat === t.holder && f.ship === undefined)!;
    const card = (n: number): { p: ReturnType<typeof previewRaid>; h: Game } => {
      const h = loadGame(saveGame(g))!;
      // Bombers alone, so that the fighters that may come up are the same.
      h.airFleets = h.airFleets.filter((f) => f.base !== t.id || f.ftr > 0);
      if (n) h.airFleets.push({ ...structuredClone(who), id: h.nextAir++, base: t.id, ftr: 0, bmr: n, kind: 'bmr', est: { ftr: 0, bmr: n }, ready: 1 });
      return { p: previewRaid(h, 'airfield', t.id), h };
    };
    const none = card(0), many = card(400);
    expect(none.p.why).toBeNull();
    expect(many.p.effects).toEqual(none.p.effects);
    expect([many.p.success, many.p.fog!.success, many.p.figures, many.p.foeLossN, many.p.worth]).toEqual([none.p.success, none.p.fog!.success, none.p.figures, none.p.foeLossN, none.p.worth]);
    expect(many.p.effects.join(' ')).toContain('Nobody has seen what is based there');
    expect(many.p.effects.join(' ')).not.toMatch(/\d aircraft (grounded|destroyed)/);
    // Scouted, the two are told apart.
    const told = [none, many].map(({ h }) => {
      expect(h.airFleets.some((f) => f.nat === 'GER' && scout(h, f.id, t.id).ok)).toBe(true);
      return previewRaid(h, 'airfield', t.id);
    });
    expect(told[1].figures.field!.grounded + told[1].figures.field!.ground).toBeGreaterThan(told[0].figures.field!.grounded + told[0].figures.field!.ground + 5);
    expect(told[1].effects.join(' ')).not.toContain('Nobody has seen');
  });

  it('an airfield has its boxes: aircraft that cannot fly, aircraft destroyed, then the odds', () => {
    let full = 0;
    for (const { p, c } of cards(war(false), ['airfield'])) {
      const words = c.hits.map((h: { words: string }) => h.words), f = p.figures.field;
      if (!f || Math.round(f.grounded) < 1 || Math.round(f.ground) < 1) continue;
      full++;
      expect(words[0]).toBe('aircraft grounded until the field is mended');
      expect(words[1]).toBe('aircraft destroyed on the ground');
      expect(Number(c.hits[1].n.replace(/,/g, ''))).toBeCloseTo(f.ground, 0);
    }
    expect(full).toBeGreaterThan(0);
  });

  it('a strike on a fleet leads with the ships that should go down, then the chance of one more, then the hits', () => {
    const g = startOpen(createGame(3, 'UK'));
    for (let m = 0; m < 12; m++) {
      let guard = 0;
      while (!humanUp(g) && guard++ < 200) stepAI(g);
      beginHuman(g);
      if (g.nations.GER.atWar.includes('UK')) break;
      endHuman(g);
    }
    const home = g.fleets.find((f) => f.name === 'Home Fleet')!, foe = g.fleets.find((f) => f.name === 'Battle Fleet')!;
    for (const f of [home, foe]) { f.zone = zoneOf(g, 'natl'); f.stance = 'patrol'; f.lane = undefined; }
    setEveryHit(g, true);
    let sure = 0, chances = 0, both = 0;
    for (const cv of [2, 6, 12, 24]) for (const have of [{ bb: 1, cv: 0, ca: 0, dd: 0 }, { bb: 0, cv: 1, ca: 0, dd: 4 }, { bb: 2, cv: 4, ca: 3, dd: 12 }]) {
      home.ships.cv = cv;
      foe.ships = { ...have, ss: 0 };
      syncWings(g);
      TC.load(saveGame(g));
      const p = previewRaid(g, 'fleet', foe.id), c = TC.page(`plan:fleet:${foe.id}:${p.picked.join('.')}`).card;
      expect(p.why).toBeNull();
      expect(c.hits.length).toBeLessThanOrEqual(3);
      const words: string[] = c.hits.map((h: { n: string; words: string }) => `${h.n} ${h.words}`), said = p.effects.join(' ');
      const down = words.filter((w) => w.endsWith(' should go down')), more = words.filter((w) => /^\d+% chance (an?|another) .+ goes down$/.test(w));
      for (const w of down) {
        const m = /^(\d+) (.+) should go down$/.exec(w)!, k = CLASSES.find((x) => NAVY.classes[x].one === m[2] || NAVY.classes[x].many === m[2])!;
        expect(Math.abs(p.figures.sunk![k] - Number(m[1])), w).toBeLessThan(1);
        expect(Number(m[1])).toBeLessThanOrEqual(foe.ships[k]);
        expect(m[2]).toBe(Number(m[1]) === 1 ? NAVY.classes[k].one : NAVY.classes[k].many);
      }
      expect(down.length > 0, said).toBe(/That should sink \d/.test(said));
      expect(more.length, said).toBe(/chance of \d+%/.test(said) ? 1 : 0);
      // The ships stand before the chance, and the chance before the hits.
      const at = words.map((w) => (down.includes(w) ? 0 : more.includes(w) ? 1 : 2));
      expect(at).toEqual([...at].sort((a, b) => a - b));
      if (down.length) sure++;
      if (more.length) chances++;
      if (down.length && more.length) both++;
    }
    expect(sure).toBeGreaterThan(3);
    expect(chances).toBeGreaterThan(0);
    expect(both).toBeGreaterThan(0);
  });
});
