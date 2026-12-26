// Fighters join the bombers from other airfields (release 2; the computer opponent thread's find of 26 December
// 2026, on a lead of the air battle tester's: a computer country's air staff weighs each raid by day with the fighter
// groups on the bombers' own airfield and no others, and its basing rules hardly ever put the two on one field, so
// in the last months of four saved wars Germany's, Britain's and the Soviet Union's bombers went out by day alone).
// src/campaign/escorts.ts (the switch g.flags.escortsjoin) and one hook in air.ts raidStaff. The gate: off, nothing
// is read and a month is flown as before. On, a computer staff weighs a raid by day a second time with a few fighter
// groups from other fields of its own in reach, the nearest and strongest first, and flies the better forecast.
// Never for the player's own country, never against ground he holds, his troops or his aircraft, never by night.
// And no fighter group leaves a sky the enemy has come to by day this month or in the two before: in four wars in
// which only Germany, Italy and Japan had the rule, Germany fell one to three months sooner for using it.
// The position is the first late war in March 1949 (tests/far-quay/soviet-union-march-1949.save.gz, nobody playing),
// with the fog on raids lifted and the fighters of the Soviet Union's enemies at a quarter: there a raid on London's
// factories pays with an escort from Flanders and does not pay without one.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { AIRWAR, airAI, airFleetsOf, homeOf, whyNotMission } from '../src/campaign/air';
import { staffWeigh } from '../src/campaign/airfog';
import { ESCORTS, escortsJoinFor, escortsJoinHelp, escortsJoinSet, guardsStruck, joinedEscorts, setEscortsJoin, struckLately } from '../src/campaign/escorts';
import { atWar, createGame } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import type { AirFleet, AirMission, AirReport, Game, Region } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const SAVE: string = gunzipSync(readFileSync(new URL('./far-quay/soviet-union-march-1949.save.gz', import.meta.url))).toString();
/** That war in March 1949 with nobody playing, the fog on raids lifted and the enemy's fighters at a quarter; 'on' throws the switch. */
const late = (on: boolean): Game => {
  const g = loadGame(SAVE)!;
  g.human = null;
  delete g.flags.rfog;
  for (const f of g.airFleets) if (atWar(g, 'SOV', f.nat) && f.ftr > 0) f.ftr = Math.max(1, Math.round(f.ftr * 0.25));
  if (on) expect(setEscortsJoin(g, true)).toBe(true);
  return g;
};
const at = (g: Game, name: string): Region => { const r = g.byName[name]; if (!r) throw new Error(`no ${name}`); return r; };
const group = (g: Game, id: number): AirFleet => { const f = g.airFleets.find((x) => x.id === id); if (!f) throw new Error(`no group ${id}`); return f; };
/** A group the raid staff may still send this month, as it reads it itself. */
const fit = (g: Game) => (f: AirFleet): boolean => f.flew !== g.turn && f.mission === 'support' && !f.close;
/** The Soviet raids by day flown since report 'last', each with the fighters that came from another field than its bombers'. */
const dayRaids = (g: Game, last: number, home: Map<number, number>): { r: AirReport; far: number[] }[] => g.airReports
  .filter((r) => r.id > last && r.attNat === 'SOV' && ['bomb', 'airfield', 'ground', 'line', 'town'].includes(r.mission))
  .map((r) => {
    const lead = r.att.find((a) => a.bmr > 0);
    return { r, far: r.att.filter((a) => a.ftr > 0 && a.bmr <= 0 && home.get(a.id ?? -1) !== home.get(lead?.id ?? -1)).map((a) => a.id ?? -1) };
  });
/** The Soviet air staff's month, and what it flew by day. */
const month = (g: Game): { r: AirReport; far: number[] }[] => {
  const home = new Map<number, number>(g.airFleets.map((f) => [f.id, homeOf(f)]));
  const last = Math.max(0, ...g.airReports.map((r) => r.id));
  airAI(g, 'SOV');
  return dayRaids(g, last, home);
};

describe('Fighters join the bombers from other airfields: the switch', () => {
  it('is off in a new campaign, changes nothing by being thrown and thrown back, and says what it does in plain words', () => {
    const g = startOpen(createGame(3, null));
    expect(escortsJoinSet(g)).toBe(false);
    const plain = saveGame(g), quiet = escortsJoinHelp(g);
    expect(setEscortsJoin(g, false)).toBe(false);
    expect(setEscortsJoin(g, true)).toBe(true);
    expect(setEscortsJoin(g, true)).toBe(false);
    expect(escortsJoinSet(g)).toBe(true);
    const loud = escortsJoinHelp(g);
    expect(loud).not.toBe(quiet);
    expect(loud).toMatch(/other airfields/);
    expect(loud).toMatch(/Never on a raid against your own ground or troops/);
    expect(quiet + loud).not.toMatch(/—|flag|staff/);
    expect(setEscortsJoin(g, false)).toBe(true);
    expect(saveGame(g)).toBe(plain);
  });

  it('is in the ship list switched on (Brian\'s pick of 26 December 2026), on the Options shelf of the rivals, and answers its act', () => {
    const src = (f: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${f}`, 'utf8') as string;
    expect(src('Release2Ship.cpp')).toMatch(/\{ TEXT\("escortsjoin"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("escortsjoinrule"\), true, TEXT\("ON for the update after Saturday 26 December's by Brian's own pick/);
    expect(src('Campaign/CampaignOptionShelves.h')).toContain('{ TEXT("escortsjoinrule"), TEXT("rivals") }');
    expect(src('Campaign/CampaignPlayerController.cpp').split('escortsjoinrule').length - 1).toBe(2);
    expect(src('Campaign/CampaignSession.cpp')).toContain('TryGetBoolField(TEXT("escortsjoin"), Out.bEscortsJoin)');
    expect(src('Campaign/CampaignView.h')).toContain('bool bEscortsJoin = false;');
    TC().start({ human: 'GER', view: 'grand', seed: 3, world: true });
    expect(TC().view().escortsjoin).toBe(false);
    expect(TC().act('escortsjoinrule:on').ok).toBe(true);
    expect(TC().view().escortsjoin).toBe(true);
    expect(TC().act('escortsjoinrule:off').ok).toBe(true);
    expect(TC().view().escortsjoin).toBe(false);
    TC().r2Ship(['escortsjoinrule']);
    expect(TC().view().escortsjoin).toBe(true);
  });

  it('serves a living computer country and nobody else', () => {
    const g = late(true);
    expect(escortsJoinFor(g, 'SOV')).toBe(true);
    g.human = 'SOV';
    expect(escortsJoinFor(g, 'SOV')).toBe(false);
    g.human = null;
    g.nations.SOV.alive = false;
    expect(escortsJoinFor(g, 'SOV')).toBe(false);
    expect(escortsJoinFor(late(false), 'SOV')).toBe(false);
  });
});

describe('Fighters join the bombers from other airfields: what the staff is offered', () => {
  // The 32nd Bomber Aviation Division, 200 bombers at Hamburg with no fighter on its field, and London's factories.
  const LEAD = 391;

  it('off, nothing is offered; on, the same raid comes back with one more fighter group each time, from other fields, the strongest in reach first', () => {
    const off = late(false);
    expect(joinedEscorts(off, 'SOV', airFleetsOf(off, 'SOV'), fit(off), [group(off, LEAD)], 'bomb', at(off, 'London').id)).toEqual([]);

    const g = late(true), mine = airFleetsOf(g, 'SOV'), lead = group(g, LEAD), london = at(g, 'London');
    expect([lead.kind === 'ftr', lead.bmr, g.regions[lead.base].name]).toEqual([false, 200, 'Hamburg']);
    expect(mine.filter((f) => f.kind === 'ftr' && f.ftr > 0 && homeOf(f) === homeOf(lead))).toEqual([]);
    const more = joinedEscorts(g, 'SOV', mine, fit(g), [lead], 'bomb', london.id);
    expect(more.length).toBe(ESCORTS.join.most);
    expect(more.map((x) => x.length)).toEqual([2, 3, 4]);
    for (const [k, x] of more.entries()) {
      expect(x[0]).toBe(lead);
      // (Each answer is the one before it and one group more.)
      if (k) expect(x.slice(0, -1)).toEqual(more[k - 1]);
      const joined = x[x.length - 1];
      expect(joined.kind).toBe('ftr');
      expect(joined.nat).toBe('SOV');
      expect(homeOf(joined)).not.toBe(homeOf(lead));
      expect(joined.ready).toBeGreaterThanOrEqual(AIRWAR.ai.escortReady);
      expect(whyNotMission(g, joined, 'bomb', london.id)).toBeNull();
    }
    expect(more[2].slice(1).map((f) => [f.id, g.regions[f.base].name])).toEqual([[69, 'Flanders'], [56, 'Flanders'], [171, 'Lille']]);

    // The forecast the staff reads: alone the bombers lose more than half of what two groups of fighters save them.
    const alone = staffWeigh(g, 'SOV', [lead], 'bomb', london.id).fc!, two = staffWeigh(g, 'SOV', more[1], 'bomb', london.id).fc!, three = staffWeigh(g, 'SOV', more[2], 'bomb', london.id).fc!;
    expect(alone.bomberLoss).toBeGreaterThan(0.5);
    expect(two.bomberLoss).toBeLessThan(alone.bomberLoss / 2);
    expect(three.bomberLoss).toBeLessThan(two.bomberLoss);
    expect(two.success).toBeGreaterThan(alone.success + 0.3);
    expect(three.success).toBeGreaterThan(two.success);
  });

  it('never by night, never for the player\'s own country, and never against ground he holds', () => {
    const g = late(true), mine = airFleetsOf(g, 'SOV'), lead = group(g, LEAD), london = at(g, 'London');
    expect(joinedEscorts(g, 'SOV', mine, fit(g), [lead], 'night', london.id)).toEqual([]);
    expect(joinedEscorts(g, 'SOV', mine, fit(g), [lead], 'superiority', london.id)).toEqual([]);
    expect(joinedEscorts(g, 'SOV', mine, fit(g), [], 'bomb', london.id)).toEqual([]);
    g.human = 'SOV';
    expect(joinedEscorts(g, 'SOV', mine, fit(g), [lead], 'bomb', london.id)).toEqual([]);
    // (London is Britain's: a player's Britain meets the raids on it by its own rules.)
    expect(london.ctrl).toBe('UK');
    g.human = 'UK';
    expect(joinedEscorts(g, 'SOV', mine, fit(g), [lead], 'bomb', london.id)).toEqual([]);
    // (A player elsewhere, with no troops or aircraft there: the raid on another computer country is weighed with them.)
    g.human = 'USA';
    expect(london.units.some((u) => u.nat === 'USA') || g.airFleets.some((f) => f.nat === 'USA' && f.base === london.id)).toBe(false);
    expect(joinedEscorts(g, 'SOV', mine, fit(g), [lead], 'bomb', london.id).length).toBe(ESCORTS.join.most);
    // (His troops there: his to meet.)
    const his = g.corps.find((c) => c.nat === 'USA' && !c.dead)!;
    london.units.push(his);
    expect(joinedEscorts(g, 'SOV', mine, fit(g), [lead], 'bomb', london.id)).toEqual([]);
  });

  it('takes no group that has flown or flies over the army, none from the bombers\' own field, and no more than the month\'s share', () => {
    const g = late(true), mine = airFleetsOf(g, 'SOV'), lead = group(g, LEAD), london = at(g, 'London');
    const ids = (x: AirFleet[][]): number[] => (x.length ? x[x.length - 1].slice(1).map((f) => f.id) : []);
    expect(ids(joinedEscorts(g, 'SOV', mine, fit(g), [lead], 'bomb', london.id))).toEqual([69, 56, 171]);
    // A group on ground support, and one that has flown this month, are passed over for the next in reach.
    group(g, 69).close = true;
    const second = ids(joinedEscorts(g, 'SOV', mine, fit(g), [lead], 'bomb', london.id));
    expect(second.slice(0, 2)).toEqual([56, 171]);
    expect(second).not.toContain(69);
    delete group(g, 69).close;
    group(g, 56).flew = g.turn;
    group(g, 56).mission = 'superiority';
    const third = ids(joinedEscorts(g, 'SOV', mine, fit(g), [lead], 'bomb', london.id));
    expect(third.slice(0, 2)).toEqual([69, 171]);
    expect(third).not.toContain(56);
    group(g, 56).flew = undefined;
    group(g, 56).mission = 'support';

    // The 13th Guards Bomber Aviation Division at Lille has six fighter groups on its own field: they go as before,
    // and only the two groups at Flanders can join, since the third in reach stands on its own field already.
    const lille = group(g, 389);
    const own = mine.filter((f) => f.kind === 'ftr' && f.ftr > 0 && homeOf(f) === homeOf(lille) && whyNotMission(g, f, 'bomb', london.id) === null);
    expect(own.length).toBe(6);
    expect(own.map((f) => f.id)).toContain(171);
    expect(ids(joinedEscorts(g, 'SOV', mine, fit(g), [lille, ...own], 'bomb', london.id)).slice(own.length)).toEqual([69, 56]);

    // The month's share: with so many of its fighter groups away with the bombers already, no more are offered.
    const fighters = mine.filter((f) => f.kind === 'ftr' && f.ftr > 0);
    const share = Math.floor(fighters.length * ESCORTS.join.share);
    expect(share).toBeGreaterThan(ESCORTS.join.most);
    const spare = fighters.filter((f) => ![69, 56, 171].includes(f.id));
    for (const f of spare.slice(0, share - 1)) { f.flew = g.turn; f.mission = 'bomb'; }
    expect(ids(joinedEscorts(g, 'SOV', mine, fit(g), [lead], 'bomb', london.id))).toEqual([69]);
    spare[share - 1].flew = g.turn;
    spare[share - 1].mission = 'ground';
    expect(joinedEscorts(g, 'SOV', mine, fit(g), [lead], 'bomb', london.id)).toEqual([]);
    // (Fighters that flew for the sky or by night with nobody are not counted as away with the bombers.)
    spare[share - 1].mission = 'superiority';
    expect(ids(joinedEscorts(g, 'SOV', mine, fit(g), [lead], 'bomb', london.id))).toEqual([69]);
  });

  it('leaves the fighters that guard a sky the enemy has come to by day lately where they are', () => {
    const g = late(true), mine = airFleetsOf(g, 'SOV'), lead = group(g, LEAD), london = at(g, 'London');
    const ids = (x: AirFleet[][]): number[] => (x.length ? x[x.length - 1].slice(1).map((f) => f.id) : []);
    const flanders = g.regions[homeOf(group(g, 69))], foe = london.ctrl, moscow = at(g, 'Moscow');
    expect(flanders.name).toBe('Flanders');
    expect(atWar(g, 'SOV', foe)).toBe(true);
    /** An air report of a raid in that month, by the enemy on Soviet ground unless said otherwise. */
    const raid = (turn: number, mission: AirMission, region: number, attNat = foe, defNat = 'SOV'): AirReport =>
      ({ id: 900000 + g.airReports.length, turn, mission, region, zone: region < 0 ? 1 : -1, place: '', attNat, defNat, att: [], def: [], lines: [], odds: 1, level: 'draw', won: false, sky: false, hold: 0, result: '' } as unknown as AirReport);
    const kept = g.airReports.length;
    /** The fighter groups offered for the raid on London with those reports added to the save's own. */
    const offered = (...r: AirReport[]): number[] => { g.airReports.length = kept; g.airReports.push(...r); return ids(joinedEscorts(g, 'SOV', mine, fit(g), [lead], 'bomb', london.id)); };

    // As the save stands the enemy has bombed Ankara in these months and nothing near the Channel: nobody is held back.
    expect(struckLately(g, 'SOV').map((t) => g.regions[t].name)).toEqual(['Ankara']);
    expect(offered()).toEqual([69, 56, 171]);

    // A raid by day on Flanders this month: the two groups based there and the one at Lille next door would rise
    // over it, so all three stay, and no other fighter of the Soviet Union's reaches London.
    expect(offered(raid(g.turn, 'ground', flanders.id))).toEqual([]);
    expect(struckLately(g, 'SOV')).toContain(flanders.id);
    for (const id of [69, 56, 171]) expect(guardsStruck(g, group(g, id), [flanders.id])).toBe(true);
    // A fight for the sky there counts as much, and so does a raid of 'calm' months ago.
    expect(offered(raid(g.turn, 'superiority', flanders.id))).toEqual([]);
    expect(offered(raid(g.turn - ESCORTS.join.calm, 'bomb', flanders.id))).toEqual([]);

    // Not counted: a raid one month older than that, a raid by night, a strike at sea, the Soviet Union's own raid
    // on the enemy, and a raid on Soviet ground these groups do not reach.
    expect(offered(raid(g.turn - ESCORTS.join.calm - 1, 'bomb', flanders.id))).toEqual([69, 56, 171]);
    expect(offered(raid(g.turn, 'night', flanders.id))).toEqual([69, 56, 171]);
    expect(offered(raid(g.turn, 'strike', -1))).toEqual([69, 56, 171]);
    expect(offered(raid(g.turn, 'bomb', flanders.id, 'SOV', foe))).toEqual([69, 56, 171]);
    expect(moscow.ctrl).toBe('SOV');
    expect(offered(raid(g.turn, 'bomb', moscow.id))).toEqual([69, 56, 171]);
    expect(struckLately(g, 'SOV')).toContain(moscow.id);
    expect(guardsStruck(g, group(g, 69), [moscow.id])).toBe(false);
  });
});

describe('Fighters join the bombers from other airfields: the month', () => {
  it('off, the Soviet bombers at Hamburg stay home; on, they bomb London with the fighters from Flanders, and the raid is fought as any other', () => {
    const off = late(false);
    const before = month(off);
    expect(before.some((x) => x.far.length > 0)).toBe(false);
    expect(before.some((x) => x.r.mission === 'bomb' && x.r.place === 'London')).toBe(false);

    const g = late(true);
    const flown = month(g);
    const raid = flown.find((x) => x.r.mission === 'bomb' && x.r.place === 'London');
    expect(raid).toBeTruthy();
    expect(raid!.r.att.find((a) => a.bmr > 0)?.id).toBe(391);
    expect(raid!.far.length).toBeGreaterThan(0);
    expect(raid!.far.length).toBeLessThanOrEqual(ESCORTS.join.most);
    expect(raid!.far).toContain(69);
    // The fighters that went fought: the defenders lost aircraft to them, and they flew this month and no more.
    expect(raid!.r.def.reduce((n, a) => n + a.lostFtr, 0)).toBeGreaterThan(0);
    for (const id of [391, ...raid!.far]) { expect(group(g, id).flew).toBe(g.turn); expect(group(g, id).mission).toBe('bomb'); }
    // Every other raid by day of the month is flown in both: the rule adds, it does not take away.
    for (const x of before) expect(flown.some((y) => y.r.mission === x.r.mission && y.r.region === x.r.region)).toBe(true);

    // The same month after an enemy raid by day on Flanders: its fighters stay over it, and London is not bombed.
    const struck = late(true);
    const template = struck.airReports[struck.airReports.length - 1];
    struck.airReports.push({ ...template, id: template.id + 1, turn: struck.turn, mission: 'ground', region: homeOf(group(struck, 69)), zone: -1, attNat: 'UK', defNat: 'SOV', att: [], def: [] });
    const quiet = month(struck);
    expect(quiet.some((x) => x.far.length > 0)).toBe(false);
    expect(quiet.some((x) => x.r.mission === 'bomb' && x.r.place === 'London')).toBe(false);
    expect(quiet.map((x) => [x.r.mission, x.r.place])).toEqual(before.map((x) => [x.r.mission, x.r.place]));
  });

  it('thrown and thrown back before the month, the month is the one flown without it, to the last word of the save', () => {
    const plain = late(false);
    airAI(plain, 'SOV');
    const g = late(true);
    expect(setEscortsJoin(g, false)).toBe(true);
    airAI(g, 'SOV');
    expect(saveGame(g)).toBe(saveGame(plain));
  });

  it('a player\'s Britain is raided as before: no raid on ground it holds takes a fighter from another field', () => {
    const play = (on: boolean): { r: AirReport; far: number[] }[] => {
      const g = late(on);
      g.human = 'UK';
      return month(g);
    };
    const off = play(false), on = play(true);
    const mine = (x: { r: AirReport; far: number[] }): boolean => x.r.defNat === 'UK';
    expect(on.filter(mine).some((x) => x.far.length > 0)).toBe(false);
    expect(on.filter(mine).map((x) => [x.r.mission, x.r.place, x.r.att.map((a) => a.id)])).toEqual(off.filter(mine).map((x) => [x.r.mission, x.r.place, x.r.att.map((a) => a.id)]));
  });
});
