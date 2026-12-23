// The enemy retools (release 2; Brian, 15 December 2026 13:54Z, "do all 3": the computer opponent plans like a general
// with what December added; piece 5 of five). src/campaign/staffretools.ts, data/campaign/staffretools.json, behind the
// switch g.flags.staffRetools. The gate: off, no computer staff retrains a corps and no computer country buys from a
// great power's old stocks, as before. On: between campaigns a great power's staff sends one seasoned infantry corps
// to retrain as tanks while its striking arm is thin (the player's Retrain a corps rule and price); a threatened
// smaller country buys older tanks or fighters (his Surplus arms rule and price). Never for the player's country. The
// 3D game's switch, ship row and Options row name the same thing.
import { describe, expect, it } from 'vitest';
import { STAFF_RETOOLS, betweenCampaigns, retoolWatch, retoolsHelp, retrainPick, setStaffRetools, staffRetoolsOn, staffRetrains, staffSurplus, strikingArmShort, surplusPick, threatTo } from '../src/campaign/staffretools';
import { orderRetrain, retrainTerms, setRetrain, whyNoRetrain } from '../src/campaign/unitcards';
import { SURPLUS, orderSurplus, setSurplus, surplusPrice, surplusSellers, whyNoSurplus } from '../src/campaign/surplus';
import { atWar, createGame, declareWar } from '../src/campaign/game';
import { majorsOf } from '../src/campaign/diplomacy';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Game } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const R = STAFF_RETOOLS.retrain, S = STAFF_RETOOLS.surplus;

/** A grand campaign the player leads (seed 3), his first month open, his own Retrain a corps and Surplus arms rules on. */
function opened(me = 'FRA', on = true): Game {
  const g = startOpen(createGame(3, me));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  setRetrain(g, true);
  setSurplus(g, true);
  if (on) setStaffRetools(g, true);
  return g;
}
const clone = (g: Game): Game => loadGame(saveGame(g))!;
/** What the staffs ordered under this rule while `run` ran. */
function heard<T>(run: () => T): { out: T; told: string[] } {
  const told: string[] = [];
  retoolWatch.tell = (e) => told.push(e.what === 'retrain' ? `retrain:${e.nat}:${e.corps?.id}:${e.paid.toFixed(1)}` : `surplus:${e.nat}:${e.kind}:${e.seller}:${e.paid.toFixed(1)}`);
  try { return { out: run(), told }; } finally { retoolWatch.tell = null; }
}
const news = (g: Game, from = 0): string[] => g.headlines.slice(from).map((h) => h.text);
const kinds = (g: Game, nat: string): Record<string, number> => {
  const by: Record<string, number> = {};
  for (const c of g.corps) if (c.nat === nat && !c.dead) by[c.kind] = (by[c.kind] ?? 0) + 1;
  return by;
};
/** One whole month: the player ends his, every computer country plays, and his next month opens. */
function month(g: Game, me = 'FRA'): void {
  endHuman(g);
  for (let k = 0; !humanUp(g) && k < 400 && g.nations[me]?.alive; k++) stepAI(g);
  if (g.nations[me]?.alive) beginHuman(g);
}

describe('the switch', () => {
  it('is kept with the campaign, and only the grand campaign has it', () => {
    const g = opened('FRA', false);
    expect(staffRetoolsOn(g)).toBe(false);
    expect(g.flags.staffRetools).toBeUndefined();
    expect(setStaffRetools(g, true)).toBe(true);
    expect(staffRetoolsOn(clone(g))).toBe(true);
    expect(setStaffRetools(g, false)).toBe(true);
    expect(g.flags.staffRetools).toBeUndefined();
    const small = createGame(3, 'FRA');
    expect(setStaffRetools(small, true)).toBe(false);
    expect(staffRetoolsOn(small)).toBe(false);
  });

  it('off, no staff retrains and no country buys, and the save is as it was', () => {
    const g = opened('FRA', false);
    g.nations.USA.pp = 120;
    g.nations.CAN.pp = 60;
    const before = saveGame(g);
    const { told } = heard(() => {
      expect(retrainPick(g, 'USA')).toBeNull();
      expect(staffRetrains(g, 'USA')).toBeNull();
      expect(surplusPick(g, 'CAN')).toBeNull();
      expect(staffSurplus(g, 'CAN')).toBeNull();
    });
    expect(told).toEqual([]);
    expect(saveGame(g)).toBe(before);
    // Nobody but the player gives the orders themselves.
    const usa = g.corps.find((c) => c.nat === 'USA' && !c.dead && c.kind === 'inf')!;
    expect(whyNoRetrain(g, usa, 'arm')).toBe('Only your own corps can be retrained.');
    expect(orderRetrain(g, usa.id, 'arm')).toBe('Only your own corps can be retrained.');
    expect(whyNoSurplus(g, 'CAN', 'USA', 'arm')).toMatch(/^Only a smaller country buys/);
    expect(orderSurplus(g, 'CAN', 'USA', 'arm')).toMatch(/^Only a smaller country buys/);
    expect(saveGame(g)).toBe(before);
  });

  it('each part waits on his own rule, and says so', () => {
    const g = opened();
    g.nations.USA.pp = 120;
    g.nations.CAN.pp = 60;
    expect(retoolsHelp(g)).toBe('');
    expect(retrainPick(g, 'USA')).not.toBeNull();
    expect(surplusPick(g, 'CAN')).not.toBeNull();
    setRetrain(g, false);
    expect(retrainPick(g, 'USA')).toBeNull();
    expect(surplusPick(g, 'CAN')).not.toBeNull();
    expect(retoolsHelp(g)).toBe(' Each part works only while your own rule is switched on too: Retrain a corps is off now.');
    setSurplus(g, false);
    expect(surplusPick(g, 'CAN')).toBeNull();
    expect(retoolsHelp(g)).toBe(' Each part works only while your own rule is switched on too: Retrain a corps and Surplus arms are off now.');
  });
});

describe('a great power retrains infantry as tanks between campaigns', () => {
  it('wants one tank or motorised corps to every five on foot', () => {
    const g = opened();
    expect(R.per).toBe(5);
    // America opens the war with six infantry corps and no tanks: two short. Germany has its striking arm.
    expect(kinds(g, 'USA')).toMatchObject({ inf: 6 });
    expect(kinds(g, 'USA').arm).toBeUndefined();
    expect(strikingArmShort(g, 'USA')).toBe(2);
    expect(strikingArmShort(g, 'GER')).toBe(0);
  });

  it('only between campaigns: at peace, or two quiet months with every enemy, and nobody near the capital', () => {
    const g = opened();
    expect(R.quiet).toBe(2);
    expect(betweenCampaigns(g, 'USA')).toBe(true);
    // Germany is in Poland this month; France has just been attacked in the Saar or has the war one month old.
    expect(betweenCampaigns(g, 'GER')).toBe(false);
    declareWar(g, 'GER', 'USA');
    expect(betweenCampaigns(g, 'USA')).toBe(false);
    g.turn += 1;
    expect(betweenCampaigns(g, 'USA')).toBe(false);
    g.turn += 1;
    expect(betweenCampaigns(g, 'USA')).toBe(true);
  });

  it('sends its most seasoned idle infantry corps, by his rule and at his price, one at a time', () => {
    const g = opened();
    g.nations.USA.pp = 120;
    const c = retrainPick(g, 'USA')!;
    expect(c).not.toBeNull();
    expect(c.kind).toBe('inf');
    expect(c.hold).toBeFalsy();
    expect(g.regions[c.reg].owner).toBe('USA');
    // Nobody the rule would allow, out of the staff's hold, is more seasoned.
    const t = retrainTerms(g, c, 'arm')!;
    expect(t.price).toBeGreaterThan(0);
    const { out, told } = heard(() => staffRetrains(g, 'USA'));
    expect(out).toBe(c);
    expect(told).toEqual([`retrain:USA:${c.id}:${t.price.toFixed(1)}`]);
    expect(c.retrain).toEqual({ to: 'arm', eta: g.turn + t.months, paid: t.price, from: g.turn });
    expect(c.ap).toBe(0);
    expect(g.nations.USA.pp).toBeCloseTo(120 - t.price, 6);
    // One at a time; and the corps in training counts with the striking arm already.
    expect(strikingArmShort(g, 'USA')).toBe(0);
    expect(retrainPick(g, 'USA')).toBeNull();
    expect(heard(() => staffRetrains(g, 'USA')).told).toEqual([]);
    // No headline: it is not the player's corps.
    expect(news(g).some((x) => /retrain/i.test(x))).toBe(false);
  });

  it('keeps its reserve in the treasury', () => {
    const g = opened();
    g.nations.USA.pp = 120;
    const c = retrainPick(g, 'USA')!;
    const price = retrainTerms(g, c, 'arm')!.price;
    expect(S.keep).toBe(8);
    // Short of the price and the reserve for every corps it could send: nobody goes.
    g.nations.USA.pp = price + R.keep - 0.1;
    const cheaper = retrainPick(g, 'USA');
    expect(cheaper === null || retrainTerms(g, cheaper, 'arm')!.price < price).toBe(true);
    g.nations.USA.pp = R.keep - 0.1;
    expect(retrainPick(g, 'USA')).toBeNull();
    g.nations.USA.pp = price + R.keep;
    expect(retrainPick(g, 'USA')).not.toBeNull();
  });

  it('not the player\'s own corps, not a smaller country, not a staff whose striking arm is whole', () => {
    const mine = opened('USA');
    mine.nations.USA.pp = 120;
    expect(retrainPick(mine, 'USA')).toBeNull();
    expect(staffRetrains(mine, 'USA')).toBeNull();
    const g = opened();
    for (const nat of ['GER', 'CAN', 'BEL']) g.nations[nat].pp = 120;
    expect(majorsOf(g)).not.toContain('CAN');
    expect(retrainPick(g, 'CAN')).toBeNull();
    expect(retrainPick(g, 'BEL')).toBeNull();
    expect(retrainPick(g, 'GER')).toBeNull();
  });

  it('the corps comes back as tanks, where it stood, with its name', () => {
    const g = opened();
    g.nations.USA.pp = 120;
    const c = staffRetrains(g, 'USA')!;
    const id = c.id, name = c.name, reg = c.reg, months = retrainTerms(g, c, 'arm')!.months;
    for (let m = 0; m < months; m++) {
      const now = g.corps.find((x) => x.id === id)!;
      expect(now.kind).toBe('inf');
      expect(now.retrain?.to).toBe('arm');
      expect(now.reg).toBe(reg);
      month(g);
    }
    month(g);
    const done = g.corps.find((x) => x.id === id) as Corps;
    expect(done.dead).toBeFalsy();
    expect(done.kind).toBe('arm');
    expect(done.retrain).toBeUndefined();
    expect(done.name).toBe(name);
    expect(kinds(g, 'USA').arm).toBeGreaterThanOrEqual(1);
  }, 120000);
});

describe('a threatened smaller country buys from a great power\'s old stocks', () => {
  it('threatened means at war, or an army at war on its border', () => {
    const g = opened('GER');
    expect(S.least).toBe(2);
    expect(atWar(g, 'CAN', 'GER')).toBe(true);
    expect(threatTo(g, 'CAN')).toEqual({ why: 'war' });
    // The Netherlands, at peace, sees German corps across its border; Brazil sees nobody.
    const ned = threatTo(g, 'NED');
    expect(ned).toMatchObject({ why: 'border', by: 'GER' });
    expect((ned as { corps: number }).corps).toBeGreaterThanOrEqual(S.least);
    expect(threatTo(g, 'BRA')).toBeNull();
  });

  it('tanks while it has none, then fighters while it has an airfield and none, by his rule and price', () => {
    const g = opened();
    g.nations.CAN.pp = 60;
    expect(surplusSellers(g, 'CAN')).toEqual(['USA', 'SOV']);
    expect(surplusPick(g, 'CAN')).toMatchObject({ seller: 'USA', kind: 'arm', why: { why: 'war' } });
    const price = surplusPrice(g, 'CAN', 'arm');
    const n0 = g.headlines.length;
    const one = heard(() => staffSurplus(g, 'CAN'));
    expect(one.out).toEqual({ seller: 'USA', kind: 'arm' });
    expect(one.told).toEqual([`surplus:CAN:arm:USA:${price.toFixed(1)}`]);
    expect(g.nations.CAN.pp).toBeCloseTo(60 - price, 6);
    const tanks = g.nations.CAN.queue.find((b) => b.surplus === 'USA' && b.what === 'corps')!;
    expect(tanks).toMatchObject({ kind: 'arm', eta: g.turn + SURPLUS.months.arm, cost: price, region: g.nations.CAN.capital });
    // The fighters next, while the reserve allows; then nothing more while both are on the way.
    const two = heard(() => staffSurplus(g, 'CAN'));
    expect(two.out).toEqual({ seller: 'USA', kind: 'ftr' });
    expect(g.nations.CAN.queue.some((b) => b.surplus === 'USA' && b.what === 'air')).toBe(true);
    expect(heard(() => staffSurplus(g, 'CAN')).told).toEqual([]);
    expect(surplusPick(g, 'CAN')).toBeNull();
    // France is not Canada's enemy, and it is not her army that frightened it: she hears nothing.
    expect(news(g, n0)).toEqual([]);
  });

  it('keeps its reserve, and never buys from the player\'s own stocks', () => {
    const g = opened();
    const tanks = surplusPrice(g, 'CAN', 'arm'), wing = surplusPrice(g, 'CAN', 'ftr');
    g.nations.CAN.pp = tanks + S.keep - 0.1;
    expect(surplusPick(g, 'CAN')).toMatchObject({ kind: 'ftr' });
    g.nations.CAN.pp = wing + S.keep - 0.1;
    expect(surplusPick(g, 'CAN')).toBeNull();
    g.nations.CAN.pp = tanks + S.keep;
    expect(surplusPick(g, 'CAN')).toMatchObject({ kind: 'arm', seller: 'USA' });
    const mine = opened('USA');
    mine.nations.CAN.pp = 60;
    expect(surplusSellers(mine, 'CAN')).toEqual(['USA', 'SOV']);
    expect(surplusPick(mine, 'CAN')).toMatchObject({ kind: 'arm', seller: 'SOV' });
  });

  it('not a great power, not a country nobody threatens, not the player\'s own country', () => {
    const g = opened();
    for (const nat of ['ITA', 'BRA']) g.nations[nat].pp = 60;
    expect(surplusPick(g, 'ITA')).toBeNull();
    expect(surplusPick(g, 'BRA')).toBeNull();
    const mine = opened('CAN');
    mine.nations.CAN.pp = 60;
    expect(surplusPick(mine, 'CAN')).toBeNull();
    expect(staffSurplus(mine, 'CAN')).toBeNull();
  });

  it('the player is told when it arms against him, or because of his army on its border', () => {
    const g = opened('GER');
    g.nations.CAN.pp = 60;
    g.nations.NED.pp = 60;
    const n0 = g.headlines.length;
    expect(staffSurplus(g, 'CAN')).toEqual({ seller: 'USA', kind: 'arm' });
    expect(news(g, n0).length).toBe(1);
    expect(news(g, n0)[0]).toMatch(/^Canada has bought a corps' worth of older tanks from the old stocks of the United States, to arrive in \w+ \d{4}\. It is arming against you with what it can get\.$/);
    const n1 = g.headlines.length;
    const ned = staffSurplus(g, 'NED')!;
    expect(ned.kind).toBe('arm');
    expect(news(g, n1).length).toBe(1);
    expect(news(g, n1)[0]).toMatch(/^The Netherlands has bought a corps' worth of older tanks from the old stocks of [\w ]+, to arrive in \w+ \d{4}\. Your army on its border did not go unnoticed\.$/);
    expect(g.headlines[g.headlines.length - 1]).toMatchObject({ kind: 'info', nat: 'GER', region: g.nations.NED.capital });
  });
});

describe('the 3D game: the ship list and Options', () => {
  it('ships on once; Options turns it off, and the ship list leaves it off', () => {
    TC().start({ view: 'grand', human: 'UK', seed: 3 });
    const v = TC().r2Ship(['retoolsrule']);
    expect(v.staffRetools).toBe(true);
    const off = TC().act('retoolsrule:off');
    expect(off.ok).toBe(true);
    expect(off.note).toBe("The enemy retools is off: no computer-led staff retrains a corps, and no computer-led country buys from a great power's old stocks.");
    expect(off.view.staffRetools).toBe(false);
    expect(TC().r2Ship(['retoolsrule'])).toBeNull();
    const on = TC().act('retoolsrule:on');
    expect(on.ok).toBe(true);
    expect(on.note).toMatch(/^The enemy retools: between campaigns a great power's staff turns a seasoned infantry corps into tanks/);
    expect(on.note).toMatch(/ Each part works only while your own rule is switched on too: Retrain a corps and Surplus arms are off now\.$/);
    expect(on.view.staffRetools).toBe(true);
  });

  it('the Options row, the view field and the ship list name the same switch', () => {
    const src = (p: string): string => (readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string);
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp'), vh = src('Campaign/CampaignView.h');
    expect(ship).toMatch(/\{ TEXT\("staffretools"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("retoolsrule"\), true,/);
    expect(ship).not.toContain('PROOF_AND_COUNTS');
    expect(pc).toContain('Add(TEXT("retoolsrule"), TEXT("The enemy retools")');
    expect(pc).toContain('Now.bStaffRetools ? TEXT("ON") : TEXT("OFF"), Now.bStaffRetools');
    expect(pc).toContain('else if (Id == TEXT("retoolsrule"))');
    expect(cs).toContain('TryGetBoolField(TEXT("staffRetools"), Out.bStaffRetools)');
    expect(vh).toContain('bool bStaffRetools = false;');
  });
});
