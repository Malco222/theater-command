// America's patience (release 2, src/campaign/roused.ts, data/campaign/roused.json; Brian's choice of 15 December
// 2026, 14:09Z: "Events on the map decide" what brings America into the war when Japan never attacks it). Until now
// the entry was December 1941 at every stop of the dial, whatever stood on the map. Behind its switch, at the stops
// that keep no book, the entry comes the month America's patience is used up: by the ground the aggressors hold that
// is not theirs, by American ships sunk on the convoys, and at once by war the Axis makes on America. Off, and at the
// book's stops, every war is what it was. Played here on the wider world's chart; the far side has its own file.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { beforeAll, describe, expect, it } from 'vitest';
import { DIPLOMACY, closeDiplomacy, monthlyDiplomacy } from '../src/campaign/diplomacy';
import { atWar, bloc, createGame, declareWar, setWar } from '../src/campaign/game';
import { ROUSED, rousedAt, rousedDue, rousedOn, rousedSet, rousedShips, rousedThreat, rousedView, rousedWarLine, setRoused } from '../src/campaign/roused';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import type { ConvoyMonth, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type TCApi = { load: (t: string) => unknown; act: (a: string) => { ok: boolean; note: string; view: { roused?: boolean } }; diplomacy: () => { wind: string; roused: { at: number; months: number; lines: string[]; parts: { nat: string }[] } | null } | null; warPlan: (on: string) => { ok: boolean; lines: string[] }; r2Ship: (ids: string[]) => unknown };
const TC = (globalThis as unknown as { TC: TCApi }).TC;

const DEC_41 = 28, K = 'roused:USA';
/** A month's events: its opening, and its close. */
const month = (g: Game): void => { monthlyDiplomacy(g); closeDiplomacy(g); };
const said = (g: Game, re: RegExp): number => g.headlines.filter((h) => re.test(h.text)).length;
const rousedKeys = (g: Game): string[] => Object.keys(g.flags).filter((k) => k.startsWith('roused'));
/** Germany is given ground of France's worth at least this many victory points, and what it came to. */
function conquer(g: Game, by: string, of: string, vp: number): number {
  let got = 0;
  for (const r of g.regions) {
    if (got >= vp) break;
    if (r.owner !== of || r.ctrl !== of || !r.vp) continue;
    r.ctrl = by;
    got += r.vp;
  }
  return got;
}
const sunk = (g: Game, tons: number): void => { g.convoys.atlantic = { turn: g.turn - 1, raid: 1, guard: 1, tons, total: tons, share: 0.1, loss: 0.1, subsLost: 0, escortsLost: 0 } as ConvoyMonth; };

let base: string;
beforeAll(() => {
  // A grand campaign nobody plays in which Germany and Italy are at war with Britain, as they were by 1941.
  const g = startOpen(createGame(3, null));
  setWar(g, 'GER', 'UK');
  setWar(g, 'ITA', 'UK');
  base = saveGame(g);
}, 120000);
const war = (on = true, turn = 2): Game => { const g = loadGame(base)!; g.turn = turn; setRoused(g, on); return g; };

describe('the switch, and where the rule reads', () => {
  it('is off in a new war, and off the entry is December 1941 with nothing counted', () => {
    const g = loadGame(base)!;
    expect(rousedSet(g)).toBe(false);
    expect(rousedOn(g)).toBe(false);
    conquer(g, 'GER', 'FRA', 40);
    for (g.turn = 2; g.turn < DEC_41; g.turn++) month(g);
    expect(bloc(g.nations.USA)).toBeNull();
    g.turn = DEC_41;
    month(g);
    expect(g.flags['event:pearl-harbor-world']).toBe(DEC_41);
    expect(atWar(g, 'USA', 'GER')).toBe(true);
    expect(rousedKeys(g)).toEqual([]);
    expect(rousedView(g)).toBeNull();
    expect(said(g, /patience/)).toBe(0);
  });

  it('is written on the events whose date is the entry, and they keep their dates in the data', () => {
    for (const id of ['pearl-harbor', 'pearl-harbor-world', 'cuba-war', 'isthmus-war', 'usa-italy']) {
      const rows = DIPLOMACY.events.filter((x) => x.id === id);
      expect(rows.length, id).toBeGreaterThan(0);
      for (const e of rows) { expect(e.roused, id).toBe('USA'); expect(e.from, id).toBe(DEC_41); }
    }
    expect(ROUSED.stops).toEqual([3, 4, 5]);
    expect(ROUSED.calm / ROUSED.perVP).toBeCloseTo(15, 5);
  });

  it('keeps history\'s date at the stops that keep the book, switch or no switch', () => {
    for (const stop of [1, 2]) {
      const g = war(true);
      g.flags.hist = stop;
      expect(rousedSet(g)).toBe(true);
      expect(rousedOn(g)).toBe(false);
      expect(rousedDue(g, 'USA')).toBeNull();
      conquer(g, 'GER', 'FRA', 40);
      g.turn = DEC_41 - 1;
      month(g);
      expect(atWar(g, 'USA', 'GER')).toBe(false);
      g.turn = DEC_41;
      month(g);
      expect(g.flags['event:pearl-harbor-world'], `stop ${stop}`).toBe(DEC_41);
      expect(rousedKeys(g)).toEqual(['roused']);
    }
  });

  it('is saved with the campaign, switched from the options, and shown in the war\'s picture', () => {
    const g = war(true);
    g.flags[K] = 41.5;
    const back = loadGame(saveGame(g))!;
    expect(back.flags.roused).toBe(1);
    expect(rousedAt(back)).toBe(41.5);
    const h = startOpen(createGame(3, 'UK'));
    TC.load(saveGame(h));
    const off = TC.act('rousedrule:off');
    expect(off.ok).toBe(true);
    expect(off.note).toMatch(/December 1941/);
    expect(off.view.roused).toBe(false);
    const on = TC.act('rousedrule:on');
    expect(on.note).toMatch(/America's patience is on/);
    expect(on.view.roused).toBe(true);
  }, 120000);
});

describe('patience wears by what the aggressors hold', () => {
  it('a quiet Axis never brings America in: December 1941 passes, and so do the years after', () => {
    const g = war();
    for (g.turn = 2; g.turn <= 60; g.turn++) month(g);
    expect(rousedThreat(g)).toEqual({});
    expect(rousedAt(g)).toBe(0);
    expect(bloc(g.nations.USA)).toBeNull();
    expect(atWar(g, 'USA', 'GER')).toBe(false);
    expect(g.flags['event:pearl-harbor-world']).toBeUndefined();
    expect(g.flags['event:cuba-war']).toBeUndefined();
    expect(rousedView(g)!.months).toBe(-1);
    expect(rousedView(g)!.lines.join(' ')).toMatch(/America stays out of the war/);
  });

  it('each month adds a share of every victory point held and mends a little, never below nothing', () => {
    const g = war();
    const small = conquer(g, 'GER', 'POL', 5);
    expect(small).toBeLessThan(ROUSED.calm / ROUSED.perVP);
    month(g);
    expect(rousedAt(g)).toBe(0);
    const vp = small + conquer(g, 'GER', 'FRA', 30);
    expect(rousedThreat(g)).toEqual({ GER: vp });
    g.turn = 3;
    month(g);
    const rise = vp * ROUSED.perVP - ROUSED.calm;
    expect(rousedAt(g)).toBeCloseTo(rise, 2);
    g.turn = 4;
    month(g);
    expect(rousedAt(g)).toBeCloseTo(2 * rise, 2);
    const v = rousedView(g)!;
    expect(v.rise).toBeCloseTo(rise, 1);
    expect(v.parts.map((p) => p.nat)).toEqual(['GER']);
    expect(v.months).toBe(Math.ceil((100 - rousedAt(g)) / rise));
    expect(v.lines[0]).toMatch(/^America's patience: \d+ of 100 used up\.$/);
    expect(v.lines.join(' ')).toMatch(/wearing away by about [\d.]+ a month: Germany's conquests/);
    expect(v.lines.join(' ')).not.toMatch(/undefined|NaN|roused|\{/);
  });

  it('ground taken back mends the pace: with the Axis driven out, patience comes back', () => {
    const g = war();
    conquer(g, 'GER', 'FRA', 30);
    g.flags[K] = 50; g.flags[`${K}:at`] = 2;
    for (const r of g.regions) if (r.ctrl === 'GER' && r.owner === 'FRA') r.ctrl = 'FRA';
    g.turn = 10;
    month(g);
    expect(rousedAt(g)).toBeCloseTo(50 - ROUSED.calm, 2);
  });

  it('a war that takes the switch late begins with what its map would have used up at half today\'s pace', () => {
    const g = war(true, 20);
    const vp = conquer(g, 'GER', 'FRA', 40);
    const pace = vp * ROUSED.perVP - ROUSED.calm;
    month(g);
    expect(g.flags[`${K}:at`]).toBe(20);
    expect(rousedAt(g)).toBeCloseTo(Math.min(ROUSED.late.most, pace * 18 * ROUSED.late.share) + pace, 1);
  });
});

describe('the entry comes the month patience is used up', () => {
  it('whatever the calendar says: in 1940, with the countries that follow America, and in true words', () => {
    const g = war(true, 12);
    conquer(g, 'GER', 'FRA', 40);
    g.flags[K] = 99.5; g.flags[`${K}:at`] = 2; g.flags[`${K}:by:GER`] = 80; g.flags[`${K}:ships`] = 3;
    month(g);
    expect(g.flags[`${K}:full`]).toBe(12);
    expect(g.flags['event:pearl-harbor-world']).toBe(12);
    expect(g.nations.USA.align).toBe('allies');
    expect(atWar(g, 'USA', 'GER')).toBe(true);
    expect(atWar(g, 'USA', 'ITA')).toBe(true);
    expect(atWar(g, 'CUB', 'GER')).toBe(true);
    expect(atWar(g, 'PAN', 'GER')).toBe(true);
    expect(said(g, /America's patience is at an end after Germany's conquests and the sinking of 3 American ships\. The United States joins the Allies/)).toBe(1);
    expect(said(g, /Pearl Harbor/)).toBe(0);
    expect(said(g, /The United States declares war on Germany\./)).toBe(1);
    // Once in, nothing more is counted or shown.
    expect(rousedView(g)).toBeNull();
    g.turn = 13;
    month(g);
    expect(said(g, /patience/)).toBe(1);
  });

  it('and not in December 1941 where it is not used up', () => {
    const g = war(true, DEC_41);
    conquer(g, 'GER', 'FRA', 20);
    g.flags[K] = 30; g.flags[`${K}:at`] = 2;
    month(g);
    expect(g.flags['event:pearl-harbor-world']).toBeUndefined();
    expect(bloc(g.nations.USA)).toBeNull();
  });

  it('war made on America by a member of the Axis uses it up at once', () => {
    const g = war(true, 9);
    month(g);
    expect(rousedAt(g)).toBe(0);
    expect(rousedWarLine(g, 'GER', 'USA')).toMatch(/uses America's patience up at once/);
    expect(rousedWarLine(g, 'GER', 'UK')).toBeNull();
    declareWar(g, 'GER', 'USA');
    expect(g.flags[`${K}:full`]).toBe(9);
    expect(rousedAt(g)).toBe(100);
    g.turn = 10;
    month(g);
    expect(g.flags['event:pearl-harbor-world']).toBe(10);
    expect(atWar(g, 'USA', 'ITA')).toBe(true);
    expect(said(g, /Germany is at war with the United States, and America's patience is at an end/)).toBe(1);
    expect(said(g, /Pearl Harbor/)).toBe(0);
  });
});

describe('American ships sunk on the convoys', () => {
  it('a share of the tons sunk sailed under its flag, and each ship costs patience and is told', () => {
    const g = war();
    const S = ROUSED.ships;
    month(g);
    g.turn = 3;
    sunk(g, S.tons / S.share / 2);          // half a ship: carried, not told
    month(g);
    expect(rousedShips(g)).toBe(0);
    expect(g.flags[`${K}:tons`]).toBe(S.tons / 2);
    g.turn = 4;
    sunk(g, S.tons / S.share / 2);          // and the other half
    month(g);
    expect(rousedShips(g)).toBe(1);
    expect(rousedAt(g)).toBe(S.jolt);
    expect(said(g, /^(German|Italian) (submarines|raiders) have sunk an American ship bound for Britain\. Washington protests/)).toBe(1);
    g.turn = 5;
    sunk(g, (S.tons / S.share) * 3);
    month(g);
    expect(rousedShips(g)).toBe(4);
    expect(said(g, /have sunk 3 American ships bound for Britain/)).toBe(1);
    expect(rousedView(g)!.lines.join(' ')).toMatch(/American ships sunk so far: 4\./);
  });

  it('four times as many once America escorts the convoys, and none from a month already counted', () => {
    const g = war();
    const S = ROUSED.ships;
    month(g);
    g.flags[`${K}:mark:escort`] = 2;
    g.turn = 3;
    sunk(g, S.tons / S.share);
    month(g);
    expect(rousedShips(g)).toBe(S.escorted);
    g.turn = 4;                              // (the record is still last month's: nothing new)
    g.convoys.atlantic.turn = 2;
    month(g);
    expect(rousedShips(g)).toBe(S.escorted);
  });

  it('none while nobody America fears is at war with Britain', () => {
    const g = loadGame(base)!;
    g.nations.GER.atWar = []; g.nations.ITA.atWar = []; g.nations.UK.atWar = [];
    g.turn = 2; setRoused(g, true);
    month(g);
    g.turn = 3;
    sunk(g, 5_000_000);
    month(g);
    expect(rousedShips(g)).toBe(0);
  });
});

describe('the marks are told once each', () => {
  it('Washington protests, America escorts the convoys, America arms', () => {
    const g = war();
    conquer(g, 'GER', 'FRA', 40);
    g.flags[`${K}:at`] = 2;
    for (const [at, re] of [[24.9, /Washington protests at Germany's conquests/], [49.9, /America's warships begin to escort the convoys bound for Britain/], [74.9, /America is arming in earnest\. Its patience with Germany is nearly gone/]] as [number, RegExp][]) {
      g.flags[K] = at;
      g.turn++;
      month(g);
      expect(said(g, re), String(re)).toBe(1);
      g.turn++;
      month(g);
      expect(said(g, re), String(re)).toBe(1);
    }
    const v = rousedView(g)!;
    expect(v.marks.map((m) => m.at)).toEqual([100]);
  });
});

describe('what every player is shown', () => {
  it('the foreign office: a sentence at its head, the whole of it in lines, and the declare card\'s warning', () => {
    // (Seated as Germany, whose month opens the round: a load then plays nobody's month before the page is read.)
    const h = startOpen(createGame(3, 'GER'));
    setRoused(h, true);
    setWar(h, 'GER', 'FRA');
    expect(conquer(h, 'GER', 'FRA', 30)).toBeGreaterThanOrEqual(30);
    // (And a foothold beside America's own ground, so that the card to declare war on America can be asked for.)
    const beside = h.regions.find((r) => r.ctrl !== 'USA' && r.ctrl !== 'GER' && r.nb.some((j) => h.regions[j].ctrl === 'USA'))!;
    beside.ctrl = 'GER';
    const held = rousedThreat(h).GER;
    h.flags[K] = 62; h.flags[`${K}:at`] = 2;
    TC.load(saveGame(h));
    const d = TC.diplomacy()!;
    expect(d.roused).not.toBeNull();
    expect(d.roused!.at).toBe(62);
    expect(d.roused!.parts.map((x) => x.nat)).toEqual(['GER']);
    expect(d.roused!.months).toBe(Math.ceil(38 / (held * ROUSED.perVP - ROUSED.calm)));
    expect(d.roused!.lines[0]).toBe("America's patience: 62 of 100 used up.");
    expect(d.wind).toMatch(/America's patience: 62 of 100 used up, about \d+ months? left at this pace\.$/);
    expect(d.roused!.lines.join(' ')).toMatch(/Still ahead: at 75 it arms in earnest; at 100 it joins the Allies\./);
    expect(TC.warPlan('USA').lines.join(' ')).toMatch(/uses America's patience up at once/);
    TC.act('rousedrule:off');
    expect(TC.diplomacy()!.roused).toBeNull();
    expect(TC.diplomacy()!.wind).not.toMatch(/patience/);
    expect(TC.warPlan('USA').lines.join(' ')).not.toMatch(/patience/);
  }, 120000);
  it('the Options row, the view field and the ship list name the same switch, and it ships OFF until the many-wars test', () => {
    const src = (p: string): string => (readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string);
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp'), cv = src('Campaign/CampaignView.h');
    expect(ship).toMatch(/\{ TEXT\("roused"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("rousedrule"\), false, TEXT\("America's patience [^"]*OFF until the many-wars test/);
    expect(pc).toContain('Add(TEXT("rousedrule"), TEXT("America\'s patience")');
    expect(pc).toContain('Id == TEXT("rousedrule") ? Now.bRoused');
    expect(pc).toContain('|| Id == TEXT("rousedrule")');
    expect(cs).toContain('TryGetBoolField(TEXT("roused"), Out.bRoused)');
    expect(cv).toContain('bool bRoused = false;');
    // (The ship list's own road: named there, the rule is switched on for a new war.)
    const h = startOpen(createGame(3, 'GER'));
    TC.load(saveGame(h));
    expect(TC.act('rousedrule:off').view.roused).toBe(false);
    TC.r2Ship(['rousedrule']);
    expect(TC.act('nosuchact').view.roused).toBe(true);
  }, 120000);
});
