// The unit cards' second three ideas (release 2; Brian, 9 December 2026 20:49Z "yes to add", confirmed 23:02Z), each
// behind its own switch (src/campaign/unitcards.ts, data/campaign/unitcards.json): retrain a corps, build your own corps,
// battle traits. The gate: off, nothing can be ordered and the war is the war; retrain and own corps on and unused, the
// war is the same war; each order does what its card says, is paid for, and survives a save.
import { describe, expect, it } from 'vitest';
import {
  RETRAIN, SIZES, TRAITS, cancelRetrain, draftsReach, orderRetrain, orderSizedCorps, orderTrait, orderVetSized, retrainMonth, retrainTerms, setOwnCorps,
  setRetrain, setTraits, setVetCadres, sizeTerms, traitAttackMul, traitDefenceMul, traitMonth, traitOf, whyNoRetrain, whyNoSize, whyNoTrait,
} from '../src/campaign/unitcards';
import { cancelBuild, corpsCost, corpsList, specOf } from '../src/campaign/economy';
import { byHand, setDesk } from '../src/campaign/depth';
import { assess, createGame, relocate } from '../src/campaign/game';
import { menLeft } from '../src/campaign/manpower';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, canOrder, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import { whyNotOrder } from '../src/campaign/armies';
import type { Corps, Game } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const FLAGS = ['retrain', 'ownCorps', 'battleTraits'];

/** A grand campaign with the player's first month open: 'on' the switches to set on (all three by default). */
function opened(human = 'GER', seed = 3, on: string[] = FLAGS): Game {
  const g = startOpen(createGame(seed, human));
  if (on.includes('retrain')) setRetrain(g, true);
  if (on.includes('ownCorps')) setOwnCorps(g, true);
  if (on.includes('battleTraits')) setTraits(g, true);
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  return g;
}
function month(g: Game): void {
  endHuman(g);
  for (let k = 0; !humanUp(g) && k < 200; k++) stepAI(g);
  beginHuman(g);
}
/** A corps of the player's standing quietly at home, in supply. */
function quiet(g: Game, nat = 'GER', not: number[] = []): Corps {
  const c = g.corps.find((x) => x.nat === nat && !x.dead && x.kind === 'inf' && !x.town && !x.fortress && !x.garr && !x.elite && !not.includes(x.id) && draftsReach(g, x) && g.regions[x.reg].owner === nat && !g.regions[x.reg].nb.some((j) => g.nations[nat].atWar.includes(g.regions[j].ctrl)));
  expect(c, 'a quiet corps at home').toBeDefined();
  return c!;
}
const capital = (g: Game, nat = 'GER'): number => g.nations[nat].capital;
const hash = (s: string): number => { let h = 7; for (let i = 0; i < s.length; i++) h = (h * 31 + s.charCodeAt(i)) % 2147483647; return h; };
const war = (g: Game): string => {
  const d = JSON.parse(saveGame(g)) as { flags: Record<string, number> };
  for (const k of FLAGS) delete d.flags[k];
  return JSON.stringify(d);
};
/** A quiet infantry corps standing in the capital, whole and untouched this month. */
function atCapital(g: Game): Corps {
  const c = quiet(g);
  relocate(g, c, g.regions[capital(g)]);
  c.ap = c.apMax; c.fought = false; c.supplied = true;
  return c;
}

describe('the switches', () => {
  it('a new war carries none of them; off, nothing can be ordered', () => {
    const g = opened('GER', 3, []);
    for (const k of FLAGS) expect(g.flags[k]).toBeUndefined();
    const c = atCapital(g);
    g.nations.GER.pp = 2000;
    expect(whyNoRetrain(g, c, 'arm')).toMatch(/switched off/);
    expect(orderRetrain(g, c.id, 'arm')).toMatch(/switched off/);
    expect(c.retrain).toBeUndefined();
    expect(whyNoSize(g, 'GER', 'inf', 4)).toMatch(/switched off/);
    expect(orderSizedCorps(g, 'GER', 'inf', capital(g), 4)).toBeNull();
    c.xp = 0.8;
    expect(whyNoTrait(g, c, 'street')).toMatch(/switched off/);
    expect(orderTrait(g, c.id, 'street')).toMatch(/switched off/);
    expect(c.trait).toBeUndefined();
  });

  it('retraining and own sizes on and unused: the war is the same war, month by month', () => {
    const a = opened('GER', 3, []), b = opened('GER', 3, ['retrain', 'ownCorps']);
    expect(war(a)).toBe(war(b));
    for (let m = 0; m < 5; m++) {
      month(a); month(b);
      expect(hash(war(a)), `month ${m + 1}`).toBe(hash(war(b)));
    }
  });

  it('battle traits switched off is the war with none: no corps takes one, and none counts', () => {
    const a = opened('GER', 3, []), b = opened('GER', 3, []);
    setTraits(b, false);
    for (let m = 0; m < 4; m++) { month(a); month(b); }
    expect(hash(war(a))).toBe(hash(war(b)));
    expect(b.corps.some((c) => c.trait)).toBe(false);
  });

  it('battle traits on: every army\'s veterans learn one by where they stand (battle rules are every nation\'s)', () => {
    const g = opened('GER', 3, ['battleTraits']);
    // A few corps of other armies made veterans, and one of the player's.
    const theirs = g.corps.filter((c) => !c.dead && c.nat !== g.human && c.kind === 'inf').slice(0, 4);
    for (const c of theirs) c.xp = 0.7;
    const mine = quiet(g);
    mine.xp = 0.7;
    for (let m = 0; m < 2; m++) month(g);
    const vets = theirs.filter((c) => !c.dead && c.xp >= TRAITS.minXp);
    expect(vets.length).toBeGreaterThan(0);
    for (const c of vets) expect(Object.keys(TRAITS.list)).toContain(c.trait?.k);
    // The player's own are his to pick.
    expect(mine.trait).toBeUndefined();
  });
});

describe('retrain a corps', () => {
  it('pays a share of a new corps, keeps it out of the line, and brings it back as the new arm with its name and most of its experience', () => {
    const g = opened();
    const c = atCapital(g);
    c.xp = 0.5;
    g.nations.GER.pp = 2000;
    const t = retrainTerms(g, c, 'arm')!;
    expect(t.price).toBeCloseTo(Math.round(RETRAIN.price * corpsList(g, 'GER', 'arm') * (c.divs / specOf(g, 'arm')!.divs) * 10) / 10, 5);
    expect(t.months).toBe(Math.ceil(RETRAIN.months * specOf(g, 'arm')!.months));
    expect(whyNoRetrain(g, c, 'inf')).toMatch(/cannot be retrained as infantry/);
    expect(whyNoRetrain(g, c, 'arm')).toBeNull();
    const pp = g.nations.GER.pp, name = c.name, divs = c.divs, men = menLeft(g, 'GER');
    expect(orderRetrain(g, c.id, 'arm')).toBeNull();
    expect(g.nations.GER.pp).toBeCloseTo(pp - t.price, 5);
    expect(c.retrain?.to).toBe('arm');
    expect(canOrder(g, c)).toBe(false);
    expect(whyNotOrder(g, c)).toMatch(/^Retraining as tanks, ready .*: no orders till then\./);
    // Called back in the month it was sent: the money comes back and it is free.
    expect(cancelRetrain(g, c.id)).toBeNull();
    expect(g.nations.GER.pp).toBeCloseTo(pp, 5);
    expect(canOrder(g, c)).toBe(true);
    expect(orderRetrain(g, c.id, 'arm')).toBeNull();
    month(g);
    expect(cancelRetrain(g, c.id)).toMatch(/under way/);
    expect(c.kind).toBe('inf');
    expect(c.ap).toBe(0);
    for (let m = 1; m < t.months; m++) month(g);
    const done = g.corps.find((x) => x.id === c.id)!;
    expect(done.retrain).toBeUndefined();
    expect(done.kind).toBe('arm');
    expect(done.name).toBe(name);
    expect(done.divs).toBe(divs);
    expect(done.xp).toBeGreaterThan(0.3);
    expect(done.ap).toBeGreaterThan(0);
    // It keeps its men: none taken from the reserve for it.
    expect(menLeft(g, 'GER')).toBeGreaterThanOrEqual(men - 3);
    expect(done.log?.some((d) => d[1] === 'retrained')).toBe(true);
  });

  it('is his to give while his staff has the recruitment desk', () => {
    const g = opened(), c = atCapital(g);
    g.nations.GER.pp = 2000;
    setDesk(g, 'build', true);
    expect(byHand(g, 'GER', 'build')).toBe(false);
    expect(whyNoRetrain(g, c, 'arm')).toBeNull();
    expect(orderRetrain(g, c.id, 'arm')).toBeNull();
    // And another country's corps is no more his than before.
    const other = g.corps.find((x) => x.nat === 'FRA' && !x.dead && x.kind === 'inf')!;
    expect(whyNoRetrain(g, other, 'arm')).toMatch(/your own corps/);
  });

  it('driven from home, or cut off, the retraining is cut short and the money is lost', () => {
    const g = opened();
    const c = atCapital(g);
    g.nations.GER.pp = 2000;
    expect(orderRetrain(g, c.id, 'mot')).toBeNull();
    c.supplied = false;
    expect(retrainMonth(g, c)).toBe(false);
    expect(c.retrain).toBeUndefined();
    expect(c.kind).toBe('inf');
  });

  it('needs a quiet month at home, the industry for the arm and the money', () => {
    const g = opened();
    const c = atCapital(g);
    g.nations.GER.pp = 0;
    expect(whyNoRetrain(g, c, 'arm')).toMatch(/treasury has/);
    g.nations.GER.pp = 2000;
    c.fought = true;
    expect(whyNoRetrain(g, c, 'arm')).toMatch(/fought this month/);
    c.fought = false;
    c.ap = 1;
    expect(whyNoRetrain(g, c, 'arm')).toMatch(/marched this month/);
  });
});

describe('build your own corps', () => {
  it('a corps of the size picked, each division at its share of the price, slower when bigger', () => {
    const g = opened();
    g.nations.GER.pp = 2000;
    const spec = specOf(g, 'inf')!;
    expect(whyNoSize(g, 'GER', 'inf', 0)).toMatch(/divisions/);
    expect(whyNoSize(g, 'GER', 'inf', SIZES.most + 1)).toMatch(/divisions/);
    const t = sizeTerms(g, 'GER', 'inf', 4)!;
    expect(t.cost).toBeCloseTo(Math.round(corpsCost(g, 'GER', 'inf') * (4 / spec.divs) * 10) / 10, 5);
    expect(t.months).toBe(spec.months + (4 - spec.divs) * SIZES.slower);
    const pp = g.nations.GER.pp, men = menLeft(g, 'GER');
    const b = orderSizedCorps(g, 'GER', 'inf', capital(g), 4)!;
    expect(b.divs).toBe(4);
    expect(b.eta - g.turn).toBe(t.months);
    expect(g.nations.GER.pp).toBeCloseTo(pp - t.cost, 5);
    expect(menLeft(g, 'GER')).toBeCloseTo(men - 4, 5);
    // A one-division corps costs a third and forms in the arm's own months.
    const one = orderSizedCorps(g, 'GER', 'inf', capital(g), 1)!;
    expect(one.divs).toBe(1);
    expect(one.eta - g.turn).toBe(spec.months);
    // Taken back in its month, the whole price and its men come back.
    const before = g.nations.GER.pp, menBefore = menLeft(g, 'GER');
    expect(cancelBuild(g, 'GER', one.id)).toBe(true);
    expect(g.nations.GER.pp).toBeGreaterThan(before);
    expect(menLeft(g, 'GER')).toBeCloseTo(menBefore + 1, 5);
    for (let m = 0; m < t.months; m++) month(g);
    const formed = g.corps.find((c) => c.name === b.name && !c.dead);
    expect(formed?.divs).toBe(4);
  });

  it('the arm\'s own size is RAISE as before; round veterans at a size picked', () => {
    const g = opened();
    setVetCadres(g, true);
    g.nations.GER.pp = 2000;
    const donor = quiet(g);
    donor.xp = 0.7;
    const b = orderVetSized(g, 'GER', 'inf', capital(g), 2)!;
    expect(b).not.toBeNull();
    expect(b.divs).toBe(2);
    expect(b.vet).toBe(donor.id);
  });
});

describe('battle traits', () => {
  it('a veteran of the player\'s picks one; it can change it in that month only', () => {
    const g = opened();
    const c = quiet(g);
    c.xp = 0.5;
    expect(whyNoTrait(g, c, 'street')).toMatch(/once it is veteran/i);
    c.xp = 0.65;
    expect(orderTrait(g, c.id, 'street')).toBeNull();
    expect(traitOf(g, c)).toBe('street');
    expect(orderTrait(g, c.id, 'rough')).toBeNull();
    expect(traitOf(g, c)).toBe('rough');
    month(g);
    expect(whyNoTrait(g, c, 'street')).toMatch(/one trade/);
    expect(c.log?.some((d) => d[1] === 'trait')).toBe(true);
  });

  it('counts only where it applies: streets in towns, rough ground in forest and hills; and in the battle\'s ticket', () => {
    const g = opened();
    const c = quiet(g);
    c.xp = 0.7;
    orderTrait(g, c.id, 'street');
    const town = g.regions.find((r) => r.terrain === 'urban')!, open = g.regions.find((r) => r.terrain === 'plains')!;
    expect(traitAttackMul(g, c, town, false, true)).toBeCloseTo(1 + TRAITS.gain, 6);
    expect(traitAttackMul(g, c, open, true, true)).toBeCloseTo(1 + TRAITS.gain, 6);
    expect(traitAttackMul(g, c, open, false, true)).toBe(1);
    expect(traitDefenceMul(g, c, town, false)).toBeCloseTo(1 + TRAITS.gain, 6);
    // The ticket of an attack on a city: the specialty's line, and the attack's weight up by the gain for that corps.
    const target = g.regions.find((r) => r.terrain === 'urban' && g.nations.GER.atWar.includes(r.ctrl) && r.nb.some((j) => g.regions[j].ctrl === 'GER'));
    expect(target, 'an enemy city on the border').toBeDefined();
    if (target) {
      relocate(g, c, g.regions[target.nb.find((j) => g.regions[j].ctrl === 'GER')!]);
      const withIt = assess(g, [c], target);
      expect(withIt.lines.some((l) => l.label === 'Battle specialty')).toBe(true);
      setTraits(g, false);
      const without = assess(g, [c], target);
      expect(without.lines.some((l) => l.label === 'Battle specialty')).toBe(false);
      expect(withIt.A / without.A).toBeCloseTo(1 + TRAITS.gain, 3);
    }
  });

  it('lost once green drafts thin it below seasoned; a save keeps the specialty and the retraining', () => {
    const g = opened();
    const c = atCapital(g);
    c.xp = 0.7;
    orderTrait(g, c.id, 'winter');
    g.nations.GER.pp = 2000;
    expect(orderRetrain(g, c.id, 'mot')).toBeNull();
    const back = loadGame(saveGame(g))!;
    const d = back.corps.find((x) => x.id === c.id)!;
    expect(d.trait?.k).toBe('winter');
    expect(d.retrain?.to).toBe('mot');
    c.xp = TRAITS.keep - 0.05;
    traitMonth(g, c, 0.7);
    expect(c.trait).toBeUndefined();
  });
});

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
function edit(f: (g: Game) => void): void {
  const g = loadGame(TC().save().text)!;
  f(g);
  expect(TC().load(saveGame(g))).not.toBeNull();
}

describe('the 3D game: the ship list, Options, the cards\' fields and their orders', () => {
  it('ships each on once; Options turns each off, and the ship list leaves it off', () => {
    TC().start({ view: 'grand', human: 'GER', seed: 3 });
    const v = TC().r2Ship(['retrainrule', 'owncorpsrule', 'traitsrule']);
    expect([v.retrainCorps, v.ownCorps, v.battleTraits]).toEqual([true, true, true]);
    for (const [id, field] of [['retrainrule', 'retrainCorps'], ['owncorpsrule', 'ownCorps'], ['traitsrule', 'battleTraits']]) {
      const off = TC().act(`${id}:off`);
      expect(off.ok).toBe(true);
      expect(off.view[field]).toBe(false);
      expect(TC().r2Ship([id])).toBeNull();
      expect(TC().act(`${id}:on`).view[field]).toBe(true);
    }
  });

  it('RETRAIN and the specialties on a corps\' card, the sizes on the raise card: each says what it costs and does it', () => {
    TC().start({ view: 'grand', human: 'GER', seed: 3 });
    TC().r2Ship(['retrainrule', 'owncorpsrule', 'traitsrule']);
    let id = -1;
    edit((g) => {
      const c = atCapital(g);
      c.xp = 0.7;
      id = c.id;
      g.nations.GER.pp = 3000;
    });
    const cap = loadGame(TC().save().text)!.nations.GER.capital;
    const card = (TC().view().corps as { id: number; retrainTo?: { kind: string; ok: boolean; cost: number; why: string }[]; traits?: { k: string; ok: boolean }[] }[]).find((c) => c.id === id)!;
    const arm = card.retrainTo!.find((x) => x.kind === 'arm')!;
    expect(arm.ok, arm.why).toBe(true);
    expect(arm.cost).toBeGreaterThan(0);
    expect(card.traits!.map((t) => t.k)).toEqual(Object.keys(TRAITS.list));
    const picked = TC().act(`trait:${id}:river`);
    expect(picked.ok, picked.note).toBe(true);
    expect((picked.view.corps as { id: number; trait?: string }[]).find((c) => c.id === id)!.trait).toBe('river');
    const sent = TC().act(`retrain:${id}:arm`);
    expect(sent.ok, sent.note).toBe(true);
    expect(sent.note).toMatch(/retrains as tanks, ready by /);
    expect(sent.note.length).toBeLessThan(80); // (one line at the top of the screen)
    const back = TC().act(`retrain:back:${id}`);
    expect(back.ok, back.note).toBe(true);
    const p = TC().province(cap);
    const inf = p.raise.find((x: { kind: string }) => x.kind === 'inf');
    expect(inf.sizes.map((x: { divs: number }) => x.divs)).toEqual([1, 2, 3, 4]);
    const four = inf.sizes.find((x: { divs: number }) => x.divs === 4);
    expect(four.ok, four.why).toBe(true);
    expect(four.months).toBeGreaterThan(inf.months);
    const r = TC().raise('inf:4', cap);
    expect(r.ok).toBe(true);
    const g = loadGame(TC().save().text)!;
    expect(g.nations.GER.queue.find((b) => b.name === r.name)?.divs).toBe(4);
  });

  it('the Options rows, the view fields, the ship list and the cards name the same switches and orders', () => {
    const src = (p: string): string => (readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string);
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp'), hud = src('Campaign/CampaignHUD.cpp');
    for (const [row, id, field, flag] of [['retrain', 'retrainrule', 'retrainCorps', 'bRetrainCorps'], ['owncorps', 'owncorpsrule', 'ownCorps', 'bOwnCorps'], ['battletraits', 'traitsrule', 'battleTraits', 'bBattleTraits']]) {
      expect(ship).toMatch(new RegExp(`\\{ TEXT\\("${row}"\\), EKind::CampaignRule, TEXT\\(""\\), TEXT\\(""\\), TEXT\\("${id}"\\), true,`));
      expect(pc).toContain(`Add(TEXT("${id}")`);
      expect(pc).toContain(`Id == TEXT("${id}") ? Now.${flag}`);
      expect(pc).toContain(`|| Id == TEXT("${id}")`);
      expect(cs).toContain(`TryGetBoolField(TEXT("${field}"), Out.${flag})`);
    }
    for (const f of ['retrainTo', 'trait', 'traits', 'sizes']) expect(cs).toContain(`TEXT("${f}")`);
    for (const a of ['retrain:%d:%s', 'retrain:back:%d', 'trait:%d:%s', '%s:%d']) expect(hud + pc).toContain(`TEXT("${a}")`);
  });
});
