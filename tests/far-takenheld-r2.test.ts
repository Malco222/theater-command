// Taken ground must be held (release 2, src/campaign/takenheld.ts; built on 22 December 2026 and shipped
// on since Brian chose it that day). Found by playing Japan on the whole-world map: a player sent his whole army forward, left Peking, Tientsin
// and Shanghai without a soldier near them, and overran China in a year. With the switch on, a province inside another
// people's own country with none of the holder's side's troops in it or beside it for three months goes back to them.
// Here: the switch and where it reads; what holds ground and what does not; the months, the return and the railway;
// what the player is told, on his list, on the page and in the news; that it is nothing while off; that the computer's
// Japan already keeps its ground by it; and the C++ rows, shipping ON.
import { vi, beforeAll, describe, expect, it } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { atWar, setWar } from '../src/campaign/game';
import { railCut } from '../src/campaign/rails';
import { loadGame, saveGame } from '../src/campaign/save';
import { TAKEN, heldNow, mustHold, placesOf, setTaken, takenCard, takenLeft, takenMonth, takenOn, takenRow, takenView } from '../src/campaign/takenheld';
import { runTurnAI } from '../src/campaign/turn';
import type { Corps, Game, Region } from '../src/campaign/types';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
let base: Game, text = '';
beforeAll(() => {
  TC().start({ human: 'JAP', view: 'grand', seed: 7, world: true, ship: [] });
  text = (TC().save() as { text: string }).text;
  base = loadGame(text)! as Game;
}, 180000);

/** Japan's war in China on the first day with the switch on, and no Japanese or friendly troops within two provinces of `bare`. */
const war = (bare: string[] = []): Game => {
  const g = structuredClone(base);
  setTaken(g, true);
  for (const n of bare) {
    const near = new Set([g.byName[n].id, ...g.byName[n].nb]);
    const gone = new Set(g.corps.filter((c) => near.has(c.reg) && c.nat !== 'CHN').map((c) => c.id));
    g.corps = g.corps.filter((c) => !gone.has(c.id));
    for (const r of g.regions) { r.units = r.units.filter((c) => !gone.has(c.id)); if (r.garr) r.garr = r.garr.filter((c) => !gone.has(c.id)); }
  }
  return g;
};
const at = (g: Game, n: string): Region => g.byName[n];
const put = (g: Game, nat: string, n: string): Corps => {
  const c = { ...structuredClone(base.corps.find((x) => x.nat === nat && x.kind === 'inf')!), id: 900000 + g.corps.length, reg: at(g, n).id } as Corps;
  g.corps.push(c); at(g, n).units.push(c);
  return c;
};

describe('the switch and where it reads', () => {
  it('is off in a new war, goes on and off by its act, and the picture says so', () => {
    TC().load(text);
    expect(TC().view().takenHeld).toBe(false);
    const on = TC().act('takenheldrule:on');
    expect([on.ok, on.view.takenHeld]).toEqual([true, true]);
    expect(on.note).toContain('for three months');
    const off = TC().act('takenheldrule:off');
    expect([off.ok, off.view.takenHeld]).toEqual([true, false]);
    expect(TC().save().text).toBe(text);
  });
  it('is switched on by the ship list and strikes its months when switched off', () => {
    TC().load(text); TC().r2Ship(['takenheldrule']);
    expect(TC().view().takenHeld).toBe(true);
    const g = war(['Tsinan']);
    takenMonth(g);
    expect(Object.keys(g.flags).some((k) => k.startsWith('th:'))).toBe(true);
    setTaken(g, false);
    expect(Object.keys(g.flags).filter((k) => k.startsWith('th:') || k === 'takenheld')).toEqual([]);
  });
  it('reads at the stops that keep no book, on the chart that reaches the far side', () => {
    const g = war();
    expect(takenOn(g)).toBe(true);
    expect([1, 2, 3, 4, 5].map((stop) => { const h = war(); h.flags.hist = stop; return takenOn(h); })).toEqual([false, false, true, true, true]);
    delete g.flags.open;
    expect(takenOn(g)).toBe(false);
  });
});

describe('what has to be held', () => {
  it('is a province inside another people\'s own country, held by its enemy, where people live', () => {
    const g = war();
    expect(['Peiping', 'Shanghai', 'Hankow', 'Yochow'].map((n) => mustHold(g, at(g, n)))).toEqual([true, true, true, true]);
    // His own, a friend's, China's own, a desert, an overseas colony: none of them.
    expect(['Tokyo', 'Mukden', 'Chungking'].map((n) => mustHold(g, at(g, n)))).toEqual([false, false, false]);
    at(g, 'Hami').ctrl = 'JAP';
    expect(mustHold(g, at(g, 'Hami'))).toBe(false);
    if (!atWar(g, 'JAP', 'UK')) setWar(g, 'JAP', 'UK');
    at(g, 'Singapore').ctrl = 'JAP';
    expect(mustHold(g, at(g, 'Singapore'))).toBe(false);
  });
  it('asks nothing in Europe, of ground a peace gave away, or of a country that has fallen', () => {
    const g = war();
    at(g, 'Warsaw').ctrl = 'GER';
    expect(mustHold(g, at(g, 'Warsaw'))).toBe(false);
    g.nations.CHN.alive = false;
    expect(mustHold(g, at(g, 'Peiping'))).toBe(false);
    g.nations.CHN.alive = true; at(g, 'Peiping').owner = 'JAP';
    expect(mustHold(g, at(g, 'Peiping'))).toBe(false);
  });
  it('is held by one corps in it or next door, his own or a friend\'s, and by nobody further off', () => {
    const g = war(['Tsinan']), tsinan = at(g, 'Tsinan');
    expect(heldNow(g, tsinan)).toBe(false);
    const c = put(g, 'JAP', 'Tsinan');
    expect([heldNow(g, tsinan), heldNow(g, tsinan, { id: c.id, to: at(g, 'Hankow').id }), heldNow(g, tsinan, { id: c.id, to: tsinan.nb[0] })]).toEqual([true, false, true]);
    c.dead = true;
    expect(heldNow(g, tsinan)).toBe(false);
    put(g, 'MAN', g.regions[tsinan.nb[0]].name);
    expect(heldNow(g, tsinan)).toBe(true);
    const h = war(['Tsinan']);
    put(h, 'CHN', h.regions[tsinan.nb[0]].name);
    expect(heldNow(h, at(h, 'Tsinan')), 'the enemy\'s troops hold nothing for him').toBe(false);
  });
});

describe('month by month', () => {
  it('counts the months and gives the ground back at the opening of the third, its railway blown, with the news', () => {
    const g = war(['Tsinan']), tsinan = at(g, 'Tsinan');
    takenMonth(g);
    expect([tsinan.ctrl, takenLeft(g, tsinan)]).toEqual(['JAP', 2]);
    takenMonth(g);
    expect([tsinan.ctrl, takenLeft(g, tsinan)]).toEqual(['JAP', 1]);
    const news = g.headlines.length;
    takenMonth(g);
    expect([tsinan.ctrl, railCut(g, tsinan.id), takenLeft(g, tsinan)]).toEqual(['CHN', true, null]);
    expect(Object.keys(g.flags).filter((k) => k === `th:${tsinan.id}`)).toEqual([]);
    const said = g.headlines.slice(news).map((n) => n.text).filter((t) => /guerrillas/.test(t));
    expect(said).toHaveLength(1);
    expect(said[0]).toMatch(/^Chinese guerrillas take back .*Tsinan.*: none of your troops had stood there or next door for three months\. The railways? there (is|are) blown\.$/);
  });
  it('starts afresh once troops have been near', () => {
    const g = war(['Tsinan']), tsinan = at(g, 'Tsinan');
    takenMonth(g); takenMonth(g);
    const c = put(g, 'JAP', 'Tsinan');
    takenMonth(g);
    expect([tsinan.ctrl, takenLeft(g, tsinan)]).toEqual(['JAP', null]);
    c.dead = true;
    takenMonth(g);
    expect([tsinan.ctrl, takenLeft(g, tsinan)]).toEqual(['JAP', 2]);
  });
  it('is nothing while the switch is off', () => {
    const g = war(['Tsinan']);
    setTaken(g, false);
    const was = saveGame(g);
    for (let k = 0; k < 4; k++) takenMonth(g);
    expect(saveGame(g)).toBe(was);
    expect([takenView(g), takenRow(g), takenCard(g, at(g, 'Tsinan'))]).toEqual([null, null, '']);
  });
  it('leaves the computer\'s Japan alone, whose staff keeps garrisons already: a half-year of war is the same war', () => {
    const run = (on: boolean): string => {
      const g = loadGame(text)! as Game; g.human = null; setTaken(g, on);
      for (let k = 0; k < 6; k++) runTurnAI(g);
      delete g.flags.takenheld;
      return saveGame(g);
    };
    expect(run(true) === run(false)).toBe(true);
  }, 120000);
});

describe('what the player is told', () => {
  it('sees a row on his list, soonest first, that opens where one corps would hold the most', () => {
    const g = war(['Tsinan']);
    takenMonth(g);
    const v = takenView(g)!, row = takenRow(g)!;
    expect(v.bare.map((x) => x.r.name)).toContain('Tsinan');
    expect(v.best.n).toBeGreaterThanOrEqual(1);
    expect(row).toMatchObject({ reg: v.best.r.id, tone: 1 });
    expect(row.tip).toContain('back when next month ends.');
    takenMonth(g);
    expect(takenRow(g)!).toMatchObject({ tone: 2 });
    expect(takenRow(g)!.tip).toContain('back when this month ends.');
    expect(takenCard(g, at(g, 'Tsinan'))).toBe('None of your troops stands here or next door: its people take it back when this month ends.');
    // One more corps where the row says, and what it said it would hold is held.
    put(g, 'JAP', v.best.r.name);
    expect((takenView(g)?.bare.length ?? 0)).toBe(v.bare.length - v.best.n);
  });
  it('through the bridge: the list, the province\'s page and the months of a real war', () => {
    const g = war(['Tsinan']);
    takenMonth(g);
    TC().load(saveGame(g));
    const row = (TC().view().todo as { k: string; t: string; tip: string }[]).find((x) => /NO TROOPS NEAR/.test(x.t))!;
    // (Where a corps can be there in time the row opens the page whose press sends it: moves-held.ts, hold-what-you-took-r2.)
    expect([row.k, /MOVE THE ARMY has a press that sends .+\.$/.test(row.tip)]).toEqual(['page:moves', true]);
    expect(row.t.length).toBeLessThanOrEqual(34);
    expect((TC().province(at(g, 'Tsinan').id).country as string[]).join(' ')).toContain('its people take it back when next month ends.');
  });
  it('names four places at most, or three and how many more', () => {
    const rs = ['Peiping', 'Tientsin', 'Tsinan', 'Nanking', 'Hankow'].map((n) => at(base, n));
    expect([placesOf(rs.slice(0, 1)), placesOf(rs.slice(0, 2)), placesOf(rs.slice(0, 4)), placesOf(rs)])
      .toEqual(['Peiping', 'Peiping and Tientsin', 'Peiping, Tientsin, Tsinan and Nanking', 'Peiping, Tientsin, Tsinan and 2 other places']);
  });
});

describe('the C++ that names it', () => {
  const src = (f: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${f}`, 'utf8') as string;
  it('has its ship list row ON, its options row, and the picture\'s field read', () => {
    expect(src('Release2Ship.cpp')).toMatch(/TEXT\("takenheld"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("takenheldrule"\), true,/);
    const pc = src('Campaign/CampaignPlayerController.cpp');
    expect(pc.split('TEXT("takenheldrule")').length - 1).toBe(3);
    expect(pc).toContain('Id == TEXT("takenheldrule") ? Now.bTakenHeld');
    expect(src('Campaign/CampaignSession.cpp')).toContain('TEXT("takenHeld"), Out.bTakenHeld');
    expect(TAKEN.months).toBe(3);
  });
});
