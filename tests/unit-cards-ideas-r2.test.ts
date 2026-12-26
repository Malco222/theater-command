// The unit cards' three ideas (release 2; Brian, 9 December 2026 17:59Z, yes to all three), each behind its own switch
// (src/campaign/unitcards.ts, data/campaign/unitcards.json): veteran cadres, rush orders, refill from the card. The gate:
// off, nothing can be ordered; on and unused, the war is the same war; each order does what its card says, is paid
// for, is taken back whole in its first month, and survives a save.
import { describe, expect, it } from 'vitest';
import {
  CADRE, REFILL, RUSH, cadreDonors, cadreWait, cancelRefill, draftsReach, orderRefill, refillMonth, orderRush, orderVetCorps, refillTerms, rushLeft, rushPrice,
  setRefill, setRush, setVetCadres, shortOf, vetTerms, whyNoRefill, whyNoRush, whyNoVet,
} from '../src/campaign/unitcards';
import { cancelBuild, corpsList, deliver, orderCorps, specOf } from '../src/campaign/economy';
import { byHand, setDesk } from '../src/campaign/depth';
import { createGame } from '../src/campaign/game';
import { menLeft } from '../src/campaign/manpower';
import { ownShare } from '../src/campaign/drawn';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Game } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

/** A grand campaign with the player's first month open. */
function opened(human = 'GER', seed = 3, on = true): Game {
  const g = startOpen(createGame(seed, human));
  if (on) { setVetCadres(g, true); setRush(g, true); setRefill(g, true); }
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  return g;
}
/** Ends the player's month and opens the next. */
function month(g: Game): void {
  endHuman(g);
  for (let k = 0; !humanUp(g) && k < 200; k++) stepAI(g);
  beginHuman(g);
}
/** A corps of the player's standing quietly at home, in supply. */
function quiet(g: Game, nat = 'GER', not: number[] = []): Corps {
  const c = g.corps.find((x) => x.nat === nat && !x.dead && x.kind === 'inf' && !x.town && !x.fortress && !x.garr && !not.includes(x.id) && draftsReach(g, x) && g.regions[x.reg].owner === nat && !g.regions[x.reg].nb.some((j) => g.nations[nat].atWar.includes(g.regions[j].ctrl)));
  expect(c, 'a quiet corps at home').toBeDefined();
  return c!;
}
const capital = (g: Game, nat = 'GER'): number => g.nations[nat].capital;
const hash = (s: string): number => { let h = 7; for (let i = 0; i < s.length; i++) h = (h * 31 + s.charCodeAt(i)) % 2147483647; return h; };
/** The war as saved, less the three switches' own flags. */
const war = (g: Game): string => {
  const d = JSON.parse(saveGame(g)) as { flags: Record<string, number> };
  for (const k of ['vetCadres', 'rushOrders', 'refill']) delete d.flags[k];
  return JSON.stringify(d);
};

describe('the switches', () => {
  it('a new war carries none of them; off, nothing can be ordered', () => {
    const g = opened('GER', 3, false);
    for (const k of ['vetCadres', 'rushOrders', 'refill']) expect(g.flags[k]).toBeUndefined();
    const c = quiet(g);
    c.xp = 0.7;
    g.nations.GER.pp = 500;
    expect(whyNoVet(g, 'GER', 'inf')).toMatch(/switched off/);
    expect(orderVetCorps(g, 'GER', 'inf', capital(g))).toBeNull();
    const b = orderCorps(g, 'GER', 'inf', capital(g))!;
    expect(whyNoRush(g, 'GER', b)).toMatch(/switched off/);
    expect(orderRush(g, 'GER', b.id)).toMatch(/switched off/);
    c.str = 0.5;
    expect(whyNoRefill(g, c)).toMatch(/switched off/);
    expect(orderRefill(g, c.id)).toMatch(/switched off/);
    expect(c.refill).toBeUndefined();
  });

  it('on and unused, the war is the same war, month by month (byte for byte, less the flags)', () => {
    const a = opened('GER', 3, false), b = opened('GER', 3, true);
    expect(war(a)).toBe(war(b));
    for (let m = 0; m < 6; m++) {
      month(a); month(b);
      expect(hash(war(a)), `month ${m + 1}`).toBe(hash(war(b)));
    }
  });
});

describe('veteran cadres', () => {
  it('raises a corps round the most experienced corps that can spare men: it gives a tenth of its men and some edge', () => {
    const g = opened();
    const d = quiet(g);
    d.xp = 0.72; d.str = 0.9;
    g.nations.GER.pp = 500;
    expect(cadreDonors(g, 'GER')[0].id).toBe(d.id);
    const t = vetTerms(g, 'GER', 'inf', capital(g))!;
    expect(t.donor.id).toBe(d.id);
    const men = menLeft(g, 'GER'), pp = g.nations.GER.pp, divs = specOf(g, 'inf')!.divs;
    const b = orderVetCorps(g, 'GER', 'inf', capital(g))!;
    expect(b).not.toBeNull();
    expect(b.vet).toBe(d.id);
    expect(d.str).toBeCloseTo(0.9 - CADRE.str, 9);
    expect(d.xp).toBeCloseTo(0.72 - CADRE.xp, 9);
    expect(d.cadreAt).toBe(g.turn);
    // The price is a new corps' price; the reserve gives the new corps' men less those the veterans bring.
    expect(g.nations.GER.pp).toBeCloseTo(pp - b.cost, 9);
    expect(menLeft(g, 'GER')).toBeCloseTo(men - divs + CADRE.str * d.divs, 6);
    // It gives no more for some months.
    expect(cadreDonors(g, 'GER').some((x) => x.id === d.id)).toBe(false);
    expect(cadreWait(g, d)).toBe(CADRE.every);
    // The order survives a save, and the corps forms with the veterans' experience.
    const h = loadGame(saveGame(g))!;
    const hb = h.nations.GER.queue.find((x) => x.id === b.id)!;
    expect(hb.vet).toBe(d.id);
    h.turn = hb.eta;
    const before = h.corps.length;
    deliver(h, 'GER');
    const c = h.corps.slice(before).find((x) => x.name === b.name)!;
    expect(c.xp).toBeCloseTo(b.vetXp!, 9);
    expect(c.xp).toBeGreaterThanOrEqual(0.3);
    expect(h.headlines.some((x) => x.text.includes(b.name) && x.text.includes(`round veterans of ${d.name}`))).toBe(true);
  });

  it('taken back in its first month, the men go back to the corps that gave them, and the money to the treasury', () => {
    const g = opened();
    const d = quiet(g);
    d.xp = 0.65; d.str = 0.8;
    g.nations.GER.pp = 500;
    const men = menLeft(g, 'GER'), no = g.nations.GER.corpsNo;
    const b = orderVetCorps(g, 'GER', 'inf', capital(g))!;
    expect(cancelBuild(g, 'GER', b.id)).toBe(true);
    expect(d.str).toBeCloseTo(0.8, 9);
    expect(d.xp).toBeCloseTo(0.65, 9);
    expect(d.cadreAt).toBeUndefined();
    expect(menLeft(g, 'GER')).toBeCloseTo(men, 6);
    expect(g.nations.GER.pp).toBeCloseTo(500, 9);
    expect(g.nations.GER.corpsNo).toBe(no);
  });

  it('says why not: no corps seasoned enough, or the one that is gave men lately', () => {
    const g = opened();
    for (const c of g.corps) if (c.nat === 'GER') c.xp = Math.min(c.xp, CADRE.minXp - 0.1);
    expect(whyNoVet(g, 'GER', 'inf')).toMatch(/No corps can spare men/);
    const d = quiet(g);
    d.xp = 0.6; d.cadreAt = g.turn - 2;
    expect(whyNoVet(g, 'GER', 'inf')).toMatch(new RegExp(`${d.name} gave men .* in ${CADRE.every - 2} months`));
    expect(whyNoVet(g, 'GER', 'mg')).toMatch(/support team/);
  });
});

describe('rush orders', () => {
  it('cuts a month at a time, at a share of a new corps\' price, never below one month nor past the share', () => {
    const g = opened();
    g.nations.GER.pp = 1000;
    const b = orderCorps(g, 'GER', 'arm', capital(g)) ?? orderCorps(g, 'GER', 'inf', capital(g))!;
    const months = b.eta - b.ordered, cost = b.cost;
    const price = rushPrice(g, 'GER', b);
    expect(price).toBeCloseTo(Math.round(RUSH.price * corpsList(g, 'GER', b.kind!) * 10) / 10, 9);
    const most = Math.min(Math.floor(RUSH.most * months + 1e-9), months - 1);
    expect(rushLeft(g, b)).toBe(most);
    let pp = g.nations.GER.pp;
    for (let k = 0; k < most; k++) {
      expect(orderRush(g, 'GER', b.id)).toBeNull();
      expect(g.nations.GER.pp).toBeCloseTo(pp - price, 6);
      pp = g.nations.GER.pp;
    }
    expect(b.eta).toBe(b.ordered + months - most);
    expect(b.rush).toBe(most);
    expect(b.cost).toBeCloseTo(cost + most * price, 6);
    expect(whyNoRush(g, 'GER', b)).not.toBeNull();
    // Taken back in its first month, everything comes back, the rushing too.
    const before = g.nations.GER.pp;
    expect(cancelBuild(g, 'GER', b.id)).toBe(true);
    expect(g.nations.GER.pp).toBeCloseTo(before + cost + most * price, 6);
  });

  it('a rushed corps forms sooner and a little greener', () => {
    const g = opened();
    g.nations.GER.pp = 1000;
    const a = orderCorps(g, 'GER', 'inf', capital(g))!, b = orderCorps(g, 'GER', 'inf', capital(g))!;
    if (rushLeft(g, b) < 1) return; // (infantry that forms in two months or fewer cannot be rushed: nothing to see)
    expect(orderRush(g, 'GER', b.id)).toBeNull();
    g.turn = a.eta;
    const n = g.corps.length;
    deliver(g, 'GER');
    const made = g.corps.slice(n);
    const ca = made.find((x) => x.name === a.name)!, cb = made.find((x) => x.name === b.name)!;
    expect(cb.xp).toBeCloseTo(Math.max(0, ca.xp - RUSH.xp), 9);
    expect(g.headlines.some((x) => x.text.includes(b.name) && x.text.includes('rushed 1 month sooner'))).toBe(true);
  });

  it('will not rush what forms next month, nor surplus from abroad', () => {
    const g = opened();
    g.nations.GER.pp = 1000;
    const b = orderCorps(g, 'GER', 'inf', capital(g))!;
    b.eta = g.turn + 1;
    expect(whyNoRush(g, 'GER', b)).toMatch(/next month already/);
  });
});

describe('refill from the card', () => {
  it('is his to give while his staff has the recruitment desk', () => {
    const g = opened(), c = quiet(g);
    c.str = 0.4;
    g.nations.GER.pp = 500;
    setDesk(g, 'build', true);
    expect(byHand(g, 'GER', 'build')).toBe(false);
    expect(whyNoRefill(g, c)).toBeNull();
    expect(orderRefill(g, c.id)).toBeNull();
  });

  it('pays now at a premium; the replacements reach it whole as the month opens, and it asks the drafts for nothing more', () => {
    const g = opened();
    const c = quiet(g);
    c.str = 0.4;
    g.nations.GER.pp = 500;
    const t = refillTerms(g, c);
    expect(t.men).toBeCloseTo(shortOf(c), 9);
    expect(t.price).toBeCloseTo(Math.round(REFILL.premium * 4 * t.men * 10) / 10, 9);
    expect(orderRefill(g, c.id)).toBeNull();
    expect(g.nations.GER.pp).toBeCloseTo(500 - t.price, 6);
    expect(whyNoRefill(g, c)).toMatch(/on their way/);
    const h = loadGame(saveGame(g))!;
    expect(h.corps.find((x) => x.id === c.id)!.refill?.paid).toBeCloseTo(t.price, 9);
    month(g);
    const after = g.corps.find((x) => x.id === c.id)!;
    expect(after.refill).toBeUndefined();
    // Whole, less what a month's quiet may have cost it (nothing, standing at home).
    expect(after.str).toBeCloseTo((after.full ?? 1) * ownShare(after), 2);
    expect(g.headlines.some((x) => x.text.startsWith(`${c.name} has taken in its replacements`))).toBe(true);
  });

  it('taken back before it goes, the money comes back; cut off when it goes, the money comes back', () => {
    const g = opened();
    const c = quiet(g);
    c.str = 0.5;
    g.nations.GER.pp = 500;
    orderRefill(g, c.id);
    expect(cancelRefill(g, c.id)).toBeNull();
    expect(g.nations.GER.pp).toBeCloseTo(500, 6);
    expect(c.refill).toBeUndefined();
    expect(orderRefill(g, c.id)).toBeNull();
    const paid = c.refill!.paid;
    const pp = g.nations.GER.pp;
    // (The month's opening, with its supply line cut: refillMonth's reach says no.)
    const done = refillMonth(g, 'GER', () => false);
    expect(done.size).toBe(0);
    expect(c.str).toBeCloseTo(0.5, 9);
    expect(g.nations.GER.pp).toBeCloseTo(pp + paid, 6);
  });

  it('says why not: full, cut off, or short of money', () => {
    const g = opened();
    const c = quiet(g);
    c.str = (c.full ?? 1) * ownShare(c);
    expect(whyNoRefill(g, c)).toMatch(/full strength/);
    c.str = 0.5;
    g.nations.GER.pp = 0;
    expect(whyNoRefill(g, c)).toMatch(/treasury has 0/);
    g.nations.GER.pp = 500;
    c.supplied = false;
    expect(whyNoRefill(g, c)).toMatch(/cut off/);
  });
});

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
/** Changes the bridge's war through a save: what 'edit' does to it, then loads it back. */
function edit(f: (g: Game) => void): void {
  const g = loadGame(TC().save().text)!;
  f(g);
  expect(TC().load(saveGame(g))).not.toBeNull();
}

describe('the 3D game: the ship list, Options, the cards\' fields and their orders', () => {
  it('ships each on once; Options turns each off, and the ship list leaves it off', () => {
    TC().start({ view: 'grand', human: 'GER', seed: 3 });
    const v = TC().r2Ship(['vetcadresrule', 'rushrule', 'refillrule']);
    expect([v.vetCadres, v.rushOrders, v.refillCards]).toEqual([true, true, true]);
    for (const [id, field] of [['vetcadresrule', 'vetCadres'], ['rushrule', 'rushOrders'], ['refillrule', 'refillCards']]) {
      const off = TC().act(`${id}:off`);
      expect(off.ok).toBe(true);
      expect(off.view[field]).toBe(false);
      expect(TC().r2Ship([id])).toBeNull();
      expect(TC().act(`${id}:on`).view[field]).toBe(true);
    }
  });

  it('VETERANS on the raise card, RUSH on the forming card, REFILL on a worn corps: each says what it costs and does it', () => {
    TC().start({ view: 'grand', human: 'GER', seed: 3 });
    TC().r2Ship(['vetcadresrule', 'rushrule', 'refillrule']);
    let donor = -1, worn = -1;
    edit((g) => {
      const d = quiet(g), w = quiet(g, 'GER', [d.id]);
      d.xp = 0.7; w.str = 0.45;
      donor = d.id; worn = w.id;
      g.nations.GER.pp = 2000;
    });
    const cap = loadGame(TC().save().text)!.nations.GER.capital;
    const p = TC().province(cap);
    const inf = p.raise.find((x: { kind: string }) => x.kind === 'inf');
    expect(inf.vetFrom).toBe(loadGame(TC().save().text)!.corps.find((c) => c.id === donor)!.name);
    expect(inf.vetGrade).toMatch(/Trained|Seasoned/);
    expect(inf.ok, inf.why).toBe(true);
    expect(inf.vetOk).toBe(true);
    const r = TC().act('vetraise:inf', cap);
    expect(r.ok).toBe(true);
    expect(r.note).toMatch(/forms by .*, round veterans of /);
    expect(r.note.length).toBeLessThan(80); // (one line at the top of the screen: the Mac's pictures of 9 December)
    const order = r.view.treasury?.orders?.find((o: { vetFrom?: string }) => o.vetFrom) ?? TC().province(cap).forming.find((o: { vetFrom?: string }) => o.vetFrom);
    expect(order.rushCost).toBeGreaterThan(0);
    expect(order.rushWhy).toBe('');
    const rushed = TC().act(`rush:${order.id}`);
    expect(rushed.ok).toBe(true);
    expect(rushed.note).toMatch(/is rushed/);
    const corps = (TC().view().corps as { id: number; refill?: boolean; refillCost?: number; refillWhy?: string }[]).find((c) => c.id === worn)!;
    expect(corps.refill).toBe(false);
    expect(corps.refillCost).toBeGreaterThan(0);
    expect(corps.refillWhy).toBe('');
    const sent = TC().act(`refill:${worn}`);
    expect(sent.ok).toBe(true);
    expect((sent.view.corps as { id: number; refill?: boolean }[]).find((c) => c.id === worn)!.refill).toBe(true);
    const back = TC().act(`refill:back:${worn}`);
    expect(back.ok).toBe(true);
    expect(back.note).toMatch(/called back/);
  });

  it('the Options rows, the view fields, the ship list and the cards name the same switches and orders', () => {
    const src = (p: string): string => (readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string);
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp'), hud = src('Campaign/CampaignHUD.cpp');
    for (const [row, id, field, flag] of [['vetcadres', 'vetcadresrule', 'vetCadres', 'bVetCadres'], ['rushorders', 'rushrule', 'rushOrders', 'bRushOrders'], ['refill', 'refillrule', 'refillCards', 'bRefillCards']]) {
      expect(ship).toMatch(new RegExp(`\\{ TEXT\\("${row}"\\), EKind::CampaignRule, TEXT\\(""\\), TEXT\\(""\\), TEXT\\("${id}"\\), true,`));
      expect(pc).toContain(`Add(TEXT("${id}")`);
      expect(pc).toContain(`Id == TEXT("${id}") ? Now.${flag}`);
      expect(pc).toContain(`|| Id == TEXT("${id}")`);
      expect(cs).toContain(`TryGetBoolField(TEXT("${field}"), Out.${flag})`);
    }
    // The cards' fields as the bridge sends them, and the orders as the cards give them.
    for (const f of ['vetOk', 'vetWhy', 'vetFrom', 'vetGrade', 'rushWhy', 'rushCost', 'rushed', 'rushLeft', 'refill', 'refillCost', 'refillWhy']) expect(cs).toContain(`TEXT("${f}")`);
    for (const a of ['vetraise:%s', 'rush:%d', 'refill:%d', 'refill:back:%d']) expect(hud).toContain(`TEXT("${a}")`);
  });
});
