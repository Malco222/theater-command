// Bread trains (release 2, bread.ts; Brian, 23 December 2026 03:45Z, "keep going" to the idea "send your own food to
// calm an angry province or win over a hungry neutral"): who is hungry, what it costs, what it does, and when nothing
// leaves. The same for every country. Behind its own switch.
import { describe, expect, it } from 'vitest';
import { BREAD, aiBread, breadBill, breadMonth, byShip, feedFolk, feedLand, folkCost, folkPull, folkRun, givingOf, hungerOf, hungryNeutrals, landCost, landRun, runsOf, setBread, spare, stopBread, waysOpen, wayTo, whyNotFeedFolk, whyNotFeedLand } from '../src/campaign/bread';
import { partisansAt } from '../src/campaign/columns';
import { DIPLOMACY, court } from '../src/campaign/diplomacy';
import { createGame } from '../src/campaign/game';
import { stores, storesOf } from '../src/campaign/resources';
import { loadGame, saveGame } from '../src/campaign/save';
import { SQUEEZE, angerOf, setSqueeze, squeezeLand, squeezeMonth, squeezed } from '../src/campaign/squeeze';
import { startOpen } from '../src/campaign/staff';
import { runTurnAI } from '../src/campaign/turn';
import type { Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

/** A war with Warsaw in German hands for a year, its people angry, and full depots. */
function held(seed = 4, anger = 50): { g: Game; r: Region } {
  const g = startOpen(createGame(seed, null));
  setSqueeze(g, true); setBread(g, true);
  const r = g.regions.find((x) => x.owner === 'POL' && x.fac > 0 && x.ctrl === 'POL')!;
  r.units = []; r.ctrl = 'GER'; r.since = 1; g.turn = 13;
  if (anger) g.occ = { [r.id]: { by: 'GER', anger } };
  fill(g, 'GER'); fill(g, 'UK');
  return { g, r };
}
const fill = (g: Game, nat: string): void => { storesOf(g, nat)!.sup = stores(g, nat)!.sup.cap; };

describe('the switch', () => {
  it('off, a war of computers is the war without it, to the byte', () => {
    const run = (touch: boolean): string => {
      const g = startOpen(createGame(7, null));
      if (touch) { setBread(g, true); g.bread = [{ by: 'GER', nat: 'SUI', since: 1 }]; setBread(g, false); }
      while (g.turn < 6) runTurnAI(g);
      return saveGame(g);
    };
    expect(run(true)).toBe(run(false));
  });
  it('is kept in a saved war', () => {
    const { g, r } = held();
    feedLand(g, 'GER', r.id); breadMonth(g);
    const h = loadGame(saveGame(g))!;
    expect(h.bread).toEqual(g.bread);
    expect(landRun(h, h.regions[r.id])!.got).toBe(1);
    setBread(h, false);
    expect(saveGame(h)).not.toContain('"bread"');
  });
});

describe('an angry province', () => {
  it('is calmed month by month, and the trains stop by themselves when it is quiet', () => {
    const { g, r } = held();
    expect(whyNotFeedLand(g, 'GER', r.id)).toBeNull();
    expect(feedLand(g, 'GER', r.id)).toBeNull();
    expect(whyNotFeedLand(g, 'GER', r.id)).toMatch(/already/);
    const before = storesOf(g, 'GER')!.sup;
    squeezeMonth(g); breadMonth(g);
    expect(angerOf(g, r)).toBe(50 - SQUEEZE.ease - BREAD.calm);
    expect(before - storesOf(g, 'GER')!.sup).toBeCloseTo(landCost(g, r));
    let n = 1;
    while (landRun(g, r) && n < 20) { squeezeMonth(g); breadMonth(g); n++; }
    expect(n).toBe(Math.ceil(50 / (SQUEEZE.ease + BREAD.calm)));
    expect(angerOf(g, r)).toBe(0);
    expect(g.occ).toBeUndefined();
    expect(g.bread).toBeUndefined();
  });
  it('hides fewer partisans on its roads while the bread comes', () => {
    const { g, r } = held();
    feedLand(g, 'GER', r.id);
    const before = partisansAt(g, 'GER', r.id);
    expect(before).toBeGreaterThan(0);
    g.bread![0].got = 1;
    expect(partisansAt(g, 'GER', r.id)).toBeCloseTo(before * (1 - BREAD.quiet));
    g.bread![0].got = 0;
    expect(partisansAt(g, 'GER', r.id)).toBeCloseTo(before);
  });
  it('is squeezed or fed, never both', () => {
    const { g, r } = held();
    squeezeLand(g, 'GER', r.id);
    feedLand(g, 'GER', r.id);
    expect(squeezed(g, r)).toBe(false);
    squeezeLand(g, 'GER', r.id);
    expect(landRun(g, r)).toBeUndefined();
  });
  it('is no way to make supplies: what a month of taking more brings costs more to calm again', () => {
    const { g, r } = held(4, 0);
    const taken = SQUEEZE.supplies * (landCost(g, r) / BREAD.ration), months = SQUEEZE.month / (SQUEEZE.ease + BREAD.calm);
    expect(landCost(g, r) * months).toBeGreaterThan(taken * 1.5);
  });
  it('must be his, foreign, in reach, and have something to calm', () => {
    const { g, r } = held();
    expect(whyNotFeedLand(g, 'UK', r.id)).toMatch(/do not hold/);
    expect(whyNotFeedLand(g, 'GER', g.nations.GER.capital)).toMatch(/are your own/);
    const nb = r.nb.map((j) => [j, g.regions[j].ctrl, g.regions[j].owner] as const);
    for (const [j] of nb) { g.regions[j].ctrl = 'SOV'; }
    const port = r.port; r.port = false;
    expect(whyNotFeedLand(g, 'GER', r.id)).toMatch(/cut off/);
    for (const [j, c] of nb) g.regions[j].ctrl = c;
    r.port = port;
    delete g.occ; r.since = g.turn;
    expect(whyNotFeedLand(g, 'GER', r.id)).toMatch(/They need no bread/);
  });
});

describe('a hungry neutral', () => {
  /** Switzerland with the war on every side of it. */
  const alps = (): Game => { const { g } = held(); for (const id of ['ITA', 'FRA', 'GER']) if (!g.nations[id].atWar.length) g.nations[id].atWar.push('POL'); return g; };
  it('is one the war has cut off from the food it buys, and not one that feeds itself', () => {
    const g = startOpen(createGame(4, null)); setBread(g, true);
    for (const n of Object.values(g.nations)) n.atWar = [];
    expect(waysOpen(g, 'SUI').open).toBe(1);
    expect(hungerOf(g, 'SUI')).toBe(0);
    expect(hungerOf(g, 'ESP')).toBeCloseTo(BREAD.ruined.ESP);
    const h = alps();
    expect(hungerOf(h, 'SUI')).toBeCloseTo(BREAD.needs.SUI * (1 - BREAD.through));
    expect(hungerOf(h, 'ROM')).toBe(0);
    expect(whyNotFeedFolk(h, 'GER', 'ROM')).toMatch(/enough to eat/);
  });
  it('with no harbour on the map still has its fishing ports, as in trade: Ireland is fed by sea until the sea is shut', () => {
    const g = startOpen(createGame(4, null)); setBread(g, true);
    expect(g.regions.some((r) => r.owner === 'IRL' && r.port)).toBe(false);
    for (const n of Object.values(g.nations)) n.atWar = [];
    expect(waysOpen(g, 'IRL').sea).toBe(1);
    // (Its one neighbour at war lets less through, and the sea makes it good.)
    g.nations.UK.atWar = ['POR']; g.nations.POR.atWar = ['UK'];
    expect(waysOpen(g, 'IRL').land).toBeCloseTo(BREAD.through);
    expect(hungerOf(g, 'IRL')).toBeLessThan(BREAD.needs.IRL * (1 - BREAD.through));
    expect(byShip(g, 'UK', 'IRL')).toBe(false);
  });
  it('turns toward the side that feeds it, for what the missing food costs, as far as friendship goes', () => {
    const g = alps(), T = g.nations.SUI;
    T.opinion = 0;
    expect(feedFolk(g, 'GER', 'SUI')).toBeNull();
    const cost = folkCost(g, 'GER', 'SUI'), pull = folkPull(g, 'GER', 'SUI'), before = storesOf(g, 'GER')!.sup;
    expect(wayTo(g, 'GER', 'SUI').way).toBe('land');
    breadMonth(g);
    expect(before - storesOf(g, 'GER')!.sup).toBeCloseTo(cost);
    expect(T.opinion).toBeCloseTo(pull);
    for (let k = 0; k < 40; k++) { fill(g, 'GER'); breadMonth(g); }
    expect(T.opinion).toBe(BREAD.upto);
    expect(BREAD.upto).toBeLessThan(DIPLOMACY.joinAt);
    T.opinion = BREAD.upto + 5; fill(g, 'GER'); breadMonth(g);
    expect(T.opinion).toBe(BREAD.upto + 5); // (never pulled back by its friend's bread)
    // Envoys do the rest.
    g.nations.GER.pc = 30;
    expect(court(g, 'GER', 'SUI')).toBe(true);
    expect(T.opinion).toBeGreaterThan(BREAD.upto + 5);
  });
  it('fed by both sides, each pays its part and they pull against each other', () => {
    const g = alps(), T = g.nations.ESP;
    T.opinion = T.home = 0;
    const alone = folkCost(g, 'UK', 'ESP');
    feedFolk(g, 'UK', 'ESP');
    expect(folkCost(g, 'UK', 'ESP')).toBeCloseTo(alone);
    if (wayTo(g, 'GER', 'ESP').way === 'none') g.bread!.push({ by: 'GER', nat: 'ESP', since: g.turn }); else feedFolk(g, 'GER', 'ESP');
    expect(folkCost(g, 'UK', 'ESP')).toBeCloseTo(alone / 2);
    expect(hungryNeutrals(g, 'UK').find((r) => r.nat === 'ESP')!.others).toEqual(['GER']);
  });
  it('is out of reach of a country outside both alliances, and turns away one it cannot bear', () => {
    const g = alps();
    expect(whyNotFeedFolk(g, 'SWE', 'SUI')).toMatch(/Only a member/);
    expect(whyNotFeedFolk(g, 'GER', 'UK')).toMatch(/not open/);
    g.nations.SUI.opinion = -90;
    expect(whyNotFeedFolk(g, 'GER', 'SUI')).toMatch(/turn your bread away/);
  });
  it('is one of three at the most', () => {
    const g = alps();
    g.bread = ['A', 'B', 'C'].map((nat) => ({ by: 'GER', nat, since: 1 }));
    expect(whyNotFeedFolk(g, 'GER', 'SUI')).toMatch(/Stop one first/);
  });
  it('stops when its giver says so, when it takes a side, or when it can eat again', () => {
    const g = alps();
    feedFolk(g, 'GER', 'SUI');
    expect(stopBread(g, 'GER', 'SUI')).toBeNull();
    expect(stopBread(g, 'GER', 'SUI')).toMatch(/No bread/);
    feedFolk(g, 'GER', 'SUI');
    g.nations.SUI.align = 'axis'; breadMonth(g);
    expect(folkRun(g, 'GER', 'SUI')).toBeUndefined();
    g.nations.SUI.align = 'independent'; feedFolk(g, 'GER', 'SUI');
    for (const n of Object.values(g.nations)) n.atWar = [];
    breadMonth(g);
    expect(g.bread).toBeUndefined();
  });
  it('is never dropped without a word to a player who feeds it', () => {
    const said = (change: (g: Game) => void): string => {
      const g = alps(); g.human = 'GER';
      feedFolk(g, 'GER', 'SUI'); change(g); breadMonth(g);
      expect(folkRun(g, 'GER', 'SUI')).toBeUndefined();
      return g.headlines.map((h) => h.text).join(' ');
    };
    expect(said((g) => { g.nations.SUI.align = 'axis'; })).toMatch(/Switzerland stands on your side now, and your bread helped\. No more is sent\./);
    expect(said((g) => { g.nations.SUI.alive = false; })).toMatch(/Switzerland has fallen\. No more of your bread goes there\./);
    expect(said((g) => { g.nations.SUI.atWar = ['SOV']; g.nations.SOV.atWar.push('SUI'); })).toMatch(/Switzerland is at war now\. No more of your bread goes there\./);
  });
});

describe('the giver', () => {
  it('sends nothing in a month that would leave its own armies short, and the order stands', () => {
    const { g, r } = held();
    feedLand(g, 'GER', r.id);
    storesOf(g, 'GER')!.sup = 0.01;
    expect(spare(g, 'GER')).toBeLessThan(landCost(g, r));
    squeezeMonth(g); breadMonth(g);
    expect(storesOf(g, 'GER')!.sup).toBe(0.01);
    expect(angerOf(g, r)).toBe(50 - SQUEEZE.ease);
    expect(runsOf(g, 'GER')).toHaveLength(1);
    expect(runsOf(g, 'GER')[0].why).toBe('short');
    fill(g, 'GER'); breadMonth(g);
    expect(runsOf(g, 'GER')[0].why).toBeUndefined();
  });
  it('without stores of its own pays in money', () => {
    const { g, r } = held();
    r.ctrl = 'HUN'; g.occ = { [r.id]: { by: 'HUN', anger: 50 } };
    g.regions[r.nb[0]].ctrl = 'HUN'; g.regions[r.nb[0]].owner = 'HUN'; g.nations.HUN.pp = 20;
    expect(feedLand(g, 'HUN', r.id)).toBeNull();
    const cost = breadBill(g, 'HUN');
    breadMonth(g);
    expect(g.nations.HUN.pp).toBeCloseTo(20 - cost * BREAD.price);
  });
});

describe('the computer', () => {
  it('gives by the same rules, each as open-handed as this war made it', () => {
    const p = [1, 2, 3, 4, 5].map((s) => givingOf(createGame(s, null), 'UK'));
    expect(new Set(p.map((x) => x.toFixed(3))).size).toBeGreaterThan(3);
    for (const x of p) { expect(x).toBeGreaterThanOrEqual(BREAD.ai.least); expect(x).toBeLessThanOrEqual(BREAD.ai.most); }
  });
  it('feeds the angry with full depots, stops with empty ones, and leaves the player\'s bread to the player', () => {
    const { g, r } = held();
    for (let k = 0; k < 12 && !landRun(g, r); k++) { g.turn++; aiBread(g, 'GER'); }
    expect(landRun(g, r)!.calms).toBe(1);
    storesOf(g, 'GER')!.sup = 1; aiBread(g, 'GER');
    expect(runsOf(g, 'GER')).toHaveLength(0);
    fill(g, 'GER'); g.human = 'GER';
    for (let k = 0; k < 12; k++) { g.turn++; aiBread(g, 'GER'); }
    expect(g.bread).toBeUndefined();
  });
});
