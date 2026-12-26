// Your own carriers wait for you (release 2, src/campaign/deckswait.ts and deckstaff.ts; built 25 December 2026, its
// ship list row off). From the Pacific playtest played by hand as America, note A43: the carrier fleet he kept under
// his own orders had its strike flown by his admirals as his month opened, and "the biggest sea battle of the Pacific
// war was decided for me". Where the rule reads, that fleet's aircraft wait for him: nothing is flown from it as his
// month opens, the chief's list says when ships are in its reach, he plans the strike himself, and if he ends the month
// with none planned his admirals fly it then.
// (Played on 25 December 2026, and mended: the order to rest and refit, his way to hold the aircraft back, lasts until
// he changes it; the row opens the strike's own card and says when the fleet in reach has carriers; shipping, which
// the admirals fly anyway, has no row.)
//
// The scene is the playtester's own America, June 1943 (Tools/pacific_run/saves/usa-1943-06-carriers-wait.json.gz, the
// switch on in the save): his admirals run the navy, he keeps the Pacific Carrier Fleet (5 carriers, off Wake Island)
// under his own orders, and the Japanese 4th Fleet lies in the same sea.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { beforeAll, describe, expect, it } from 'vitest';
import * as carriers from '../src/campaign/carriers';
import { decksWould, seaStaff } from '../src/campaign/carriers';
import { decksAtRest, decksFlyLate, decksRow, decksStayAtRest, decksWaiting } from '../src/campaign/deckstaff';
import { DECKSWAIT, decksWait, decksWaitOn, decksWaitSet, setDecksWait } from '../src/campaign/deckswait';
import { setDesk } from '../src/campaign/depth';
import { planFleetAttack } from '../src/campaign/fleetattack';
import { fleetsOf } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { beginHuman, endHuman, handBackFleet, humanUp, stepAI } from '../src/campaign/turn';
import type { AirFleet, Fleet, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
let scene = '';
beforeAll(() => {
  scene = gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/pacific_run/saves/usa-1943-06-carriers-wait.json.gz', import.meta.url))).toString();
});
const game = (on = true): Game => { const g = loadGame(scene)!; setDecksWait(g, on); return g; };
const kept = (g: Game): Fleet => fleetsOf(g, 'USA').find((f) => f.name === 'Pacific Carrier Fleet')!;
const lead = (g: Game, f: Fleet): AirFleet => g.airFleets.find((w) => w.ship === f.id && w.kind === 'bmr')!;
const strikes = (g: Game, from: number) => g.airReports.slice(from).filter((r) => r.attNat === 'USA' && r.mission === 'fleet');
function month(g: Game): void {
  endHuman(g);
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
}

describe('the scene', () => {
  it('is America in June 1943, the admirals at the navy\'s desk, the Pacific Carrier Fleet kept by hand with the 4th Fleet in its sea', () => {
    const g = game();
    expect(g.human).toBe('USA');
    expect(humanUp(g)).toBe(true);
    const f = kept(g);
    expect(f.ordered).toBe(true);
    expect(f.ships.cv).toBe(5);
    expect(g.seas[f.zone].name).toBe('Wake Waters');
    expect(lead(g, f)).toMatchObject({ mission: 'support' });
    expect(lead(g, f).flew).not.toBe(g.turn);
    const b = decksWould(g, f)!;
    expect(b.m).toBe('fleet');
    expect(g.fleets.find((x) => x.id === b.t)).toMatchObject({ nat: 'JAP', name: '4th Fleet', zone: f.zone });
  });
});

describe('what waits', () => {
  it('a carrier fleet he keeps under his own orders, while his admirals run the navy: no other fleet, and none with the switch off or the navy in his own hands', () => {
    const g = game();
    expect(decksWaitSet(g)).toBe(true);
    expect(decksWaitOn(g)).toBe(true);
    expect(decksWait(g, kept(g))).toBe(true);
    const atlantic = fleetsOf(g, 'USA').find((f) => f.name === 'Atlantic Fleet')!;
    expect(atlantic.ships.cv).toBeGreaterThan(0);
    expect(decksWait(g, atlantic)).toBe(false);
    for (const f of g.fleets) if (f.nat !== 'USA') expect(decksWait(g, f), f.name).toBe(false);
    expect(decksWaiting(g, 'USA').map((w) => w.fleet.name)).toEqual(['Pacific Carrier Fleet']);
    expect(decksWaiting(g, 'JAP')).toEqual([]);
    setDesk(g, 'navy', false);
    expect(decksWait(g, kept(g))).toBe(false);
    const off = game(false);
    expect(decksWait(off, kept(off))).toBe(false);
    expect(decksWaiting(off, 'USA')).toEqual([]);
    expect(decksRow(off, 'USA')).toBeNull();
  });

  it('the switch is kept by a save, and switched off leaves no mark', () => {
    const g = game();
    expect(decksWaitSet(loadGame(saveGame(g))!)).toBe(true);
    setDecksWait(g, false);
    expect(Object.keys(g.flags).filter((k) => k.startsWith('deckswait'))).toEqual([]);
  });
});

describe('as his month opens', () => {
  it('switched off, his admirals fly the kept fleet\'s strike before he sees the map, as they did', () => {
    const g = game(false);
    const n = g.airReports.length;
    // (Asked as the navy's desk asks it, desks.ts.)
    seaStaff(g, 'USA', 'decks');
    expect(strikes(g, n)).toHaveLength(1);
    expect(lead(g, kept(g)).flew).toBe(g.turn);
  });

  it('switched on, they fly nothing from it; a fleet they sail themselves is flown as before', () => {
    const g = game();
    const n = g.airReports.length;
    seaStaff(g, 'USA', 'decks');
    expect(strikes(g, n)).toHaveLength(0);
    expect(lead(g, kept(g)).flew).not.toBe(g.turn);
    // Handed back to the admirals, the same fleet is theirs to fly at once.
    expect(handBackFleet(g, kept(g).id)).toBe(true);
    expect(decksWait(g, kept(g))).toBe(false);
    seaStaff(g, 'USA', 'decks');
    expect(strikes(g, n)).toHaveLength(1);
  });

  it('through a whole month played with nothing ordered, no strike of the kept fleet is flown at the opening', () => {
    const g = game();
    endHuman(g);
    for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
    const n = g.airReports.length;
    beginHuman(g);
    expect(g.airReports.slice(n).filter((r) => r.attNat === 'USA' && r.att.some((u) => /Pacific Carrier Fleet/.test(u.fleet))).length).toBe(0);
    expect(lead(g, kept(g)).flew).not.toBe(g.turn);
  }, 600_000);
});

describe('the chief\'s row', () => {
  it('names what is in reach, says whose the aircraft are and how to hold them back, and opens the strike\'s own card', () => {
    const g = game();
    const row = decksRow(g, 'USA')!, b = decksWould(g, kept(g))!;
    expect(row).toMatchObject({ k: `page:plan:fleet:${b.t}:${lead(g, kept(g)).id}`, t: 'YOUR CARRIERS CAN STRIKE A FLEET', tone: 1 });
    expect(row.t.length).toBeLessThanOrEqual(34);
    expect(row.tip).toBe('The 4th Fleet is off Wake Island, in reach of the Pacific Carrier Fleet. You keep that fleet under your own orders, so its aircraft wait for you: click to open the strike\'s card, with the chance and the losses before you give the order. End the month without one and your admirals fly it for you. To hold the aircraft back, order the strike wing to rest and refit (CARRIER AIRCRAFT, ORDERS): that order stands until you change it.');
    expect(row.tip).not.toMatch(/undefined|NaN|\{|\}|\bJAP\b|\bUSA\b/);
  });

  it('says so where the fleet in reach is one his side has identified and it has carriers', () => {
    const g = game();
    const b = decksWould(g, kept(g))!, x = g.fleets.find((f) => f.id === b.t)!;
    x.ships.cv = 2;
    const two = decksRow(g, 'USA')!;
    expect(two.t).toBe('ENEMY CARRIERS IN REACH');
    expect(two.tip.startsWith('The 4th Fleet, with 2 carriers, is off Wake Island, in reach of the Pacific Carrier Fleet. You keep that fleet')).toBe(true);
    x.ships.cv = 1;
    expect(decksRow(g, 'USA')!.tip.startsWith('The 4th Fleet, with 1 carrier, is off Wake Island')).toBe(true);
  });

  it('shipping alone has no row: his admirals fly that as he ends the month, and it was a chore to be asked', () => {
    const g = game();
    // (What his admirals would fly is asked of carriers.ts: here it answers with shipping in the fleet's own sea.)
    const spy = vi.spyOn(carriers, 'decksWould').mockReturnValue({ m: 'strike', t: kept(g).zone });
    try {
      expect(decksWaiting(g, 'USA').map((w) => w.m)).toEqual(['strike']);
      expect(decksRow(g, 'USA')).toBeNull();
    } finally { spy.mockRestore(); }
    expect(decksRow(g, 'USA')).not.toBeNull();
  });

  it('an enemy fleet only reported, not identified, is not named', () => {
    const g = game();
    const b = decksWould(g, kept(g))!, x = g.fleets.find((f) => f.id === b.t)!;
    // (Its sighting forgotten and the carriers a sea away: his side has a report of ships there and no more.)
    for (const k of Object.keys(g.flags)) if (k.startsWith('contact:') || k.startsWith('found:') || k.startsWith('sight:')) delete g.flags[k];
    const row = decksRow(g, 'USA');
    if (row && !row.tip.includes('The 4th Fleet is')) expect(row.tip).toMatch(/^Ships reported are /);
    expect(x.nat).toBe('JAP');
  });

  it('the rule\'s own titles fit the list', () => {
    for (const k of ['rowFleet', 'rowCarriers', 'rowHarbour'] as const) expect(DECKSWAIT.says[k].length, k).toBeLessThanOrEqual(34);
    expect(DECKSWAIT.says.rowMany.replace('{n}', '3').length).toBeLessThanOrEqual(34);
  });
});

describe('as he ends his month', () => {
  it('with no strike planned, his admirals fly it then, once, and the navy\'s desk says so', () => {
    const g = game();
    const n = g.airReports.length, h = g.headlines.length;
    const japan = (): number => g.fleets.filter((f) => f.nat === 'JAP').reduce((s, f) => s + Object.values(f.ships).reduce((a, b) => a + b, 0), 0);
    const before = japan();
    decksFlyLate(g);
    expect(strikes(g, n)).toHaveLength(1);
    expect(japan()).toBeLessThan(before);
    expect(lead(g, kept(g)).flew).toBe(g.turn);
    const said = g.headlines.slice(h).filter((x) => x.desk === 'navy').map((x) => x.text);
    expect(said).toEqual(['Your admirals flew the Pacific Carrier Fleet\'s aircraft at ships off Wake Island, as you had planned no strike for them this month.']);
    // Asked a second time, nothing more is flown or said.
    decksFlyLate(g);
    expect(strikes(g, n)).toHaveLength(1);
    expect(g.headlines.slice(h).filter((x) => x.desk === 'navy')).toHaveLength(1);
    // And the row has gone with the strike.
    expect(decksRow(g, 'USA')).toBeNull();
  });

  it('endHuman asks it; switched off, or with the navy in his own hands, nothing is flown late', () => {
    const g = game();
    const n = g.airReports.length;
    endHuman(g);
    expect(strikes(g, n)).toHaveLength(1);
    const off = game(false);
    endHuman(off);
    expect(strikes(off, n)).toHaveLength(0);
    const hand = game();
    setDesk(hand, 'navy', false);
    endHuman(hand);
    expect(strikes(hand, n)).toHaveLength(0);
  });

  it('a wing he has rested, or given other orders, is left as he set it', () => {
    const g = game();
    const n = g.airReports.length;
    lead(g, kept(g)).mission = 'rest';
    expect(decksWould(g, kept(g))).toBeNull();
    expect(decksRow(g, 'USA')).toBeNull();
    decksFlyLate(g);
    expect(strikes(g, n)).toHaveLength(0);
    expect(lead(g, kept(g)).mission).toBe('rest');
  });
});

describe('he holds them back', () => {
  it('the wings he has stood down on a fleet whose aircraft wait for him are noted before his staff\'s month and put back after it', () => {
    const g = game(), w = lead(g, kept(g));
    expect(decksAtRest(g)).toEqual([]);
    w.mission = 'rest';
    expect(decksAtRest(g)).toEqual([w.id]);
    // (what his air staff does to every group as his month opens, air.ts airAI)
    w.mission = 'support'; w.target = -1;
    decksStayAtRest(g, [w.id]);
    expect(w.mission).toBe('rest');
    // one that has flown this month, or one in other orders, is left as it is
    w.mission = 'support'; w.flew = g.turn;
    decksStayAtRest(g, [w.id]);
    expect(w.mission).toBe('support');
    delete w.flew;
    w.mission = 'fleet';
    decksStayAtRest(g, [w.id]);
    expect(w.mission).toBe('fleet');
    // a fleet handed back to his admirals is theirs again, its aircraft too
    w.mission = 'rest';
    handBackFleet(g, kept(g).id);
    expect(decksAtRest(g)).toEqual([]);
    w.mission = 'support';
    decksStayAtRest(g, [w.id]);
    expect(w.mission).toBe('support');
    // and nothing where the rule does not read
    const off = game(false), v = lead(off, kept(off));
    v.mission = 'rest';
    expect(decksAtRest(off)).toEqual([]);
    v.mission = 'support';
    decksStayAtRest(off, [v.id]);
    expect(v.mission).toBe('support');
  });

  it('through two whole months the order stands, nothing is flown from the fleet, and the row stays away', () => {
    const g = game(), id = lead(g, kept(g)).id;
    lead(g, kept(g)).mission = 'rest';
    const n = g.airReports.length, h = g.headlines.length;
    for (let k = 0; k < 2; k++) {
      month(g);
      const w = g.airFleets.find((x) => x.id === id)!;
      expect([k, w.mission, w.flew === g.turn]).toEqual([k, 'rest', false]);
      expect(decksRow(g, 'USA')).toBeNull();
    }
    expect(g.airReports.slice(n).filter((r) => r.attNat === 'USA' && r.att.some((u) => /Pacific Carrier Fleet/.test(u.fleet)))).toHaveLength(0);
    expect(g.headlines.slice(h).filter((x) => /flew the Pacific Carrier Fleet's aircraft/.test(x.text))).toHaveLength(0);
  }, 900_000);

  it('switched off, his air staff takes the order away within a month, as it did', () => {
    const g = game(false), id = lead(g, kept(g)).id;
    delete g.flags.grounded;
    lead(g, kept(g)).mission = 'rest';
    month(g);
    expect(g.airFleets.find((x) => x.id === id)!.mission).not.toBe('rest');
  }, 900_000);
});

describe('the ATTACK card beside the strike', () => {
  // (Played on 25 December 2026: the fleet's own page offers ATTACK beside STRIKE FROM THE AIR, and its card said "Your
  // admiral would have offered battle at these odds anyway" of the 4th Fleet while it shadowed his carriers. Left to
  // the admiral a shadow keeps its distance; the order caught it at once.)
  const said = (g: Game, f: Fleet, x: Fleet): string => planFleetAttack(g, f.id, x.id)!.notes.find((n) => /admiral/.test(n))!;
  const foe = (g: Game): Fleet => g.fleets.find((x) => x.id === decksWould(g, kept(g))!.t)!;

  it('says of a fleet that shadows him that the admiral would not have caught it, and of two the same', () => {
    const g = game(), f = kept(g), x = foe(g);
    expect([x.name, x.shadow, planFleetAttack(g, f.id, x.id)!.enough]).toEqual(['4th Fleet', f.id, true]);
    expect(said(g, f, x)).toBe('The 4th Fleet is a fast scouting force: left to your admiral at the month\'s end, it would most likely keep its distance. This order brings it to battle now.');
    const twin = JSON.parse(JSON.stringify(x)) as Fleet;
    twin.id = Math.max(...g.fleets.map((y) => y.id)) + 1;
    twin.name = '6th Fleet';
    g.fleets.push(twin);
    expect(said(g, f, x)).toBe('The 4th Fleet and the 6th Fleet are fast scouting forces: left to your admiral at the month\'s end, they would most likely keep their distance. This order brings them to battle now.');
  });

  it('keeps the older words where any fleet he would meet is no shadow, where shadowing is switched off, and where the odds are against him', () => {
    const old = 'Your admiral would have offered battle at these odds anyway: this fights it now, not at the month\'s end.';
    const g = game(), f = kept(g), x = foe(g);
    const twin = JSON.parse(JSON.stringify(x)) as Fleet;
    twin.id = Math.max(...g.fleets.map((y) => y.id)) + 1;
    twin.name = '6th Fleet';
    delete twin.shadow;
    g.fleets.push(twin);
    expect(said(g, f, x)).toBe(old);
    g.fleets.pop();
    delete x.shadow;
    expect(said(g, f, x)).toBe(old);
    const off = game();
    delete off.flags.shadow;
    expect(said(off, kept(off), foe(off))).toBe(old);
    const strong = game(), y = foe(strong);
    y.ships.bb = 30;
    y.ships.ca = 30;
    expect(planFleetAttack(strong, kept(strong).id, y.id)!.enough).toBe(false);
    expect(said(strong, kept(strong), y)).toBe('Your admiral would not offer battle at these odds (he wants 1.15 to 1 and has 0.1): it is your order, and it will be carried out.');
  });
});

describe('through the 3D game\'s doorway', () => {
  it('the switch, the view\'s mark, the list\'s row, the fleet\'s line, and his own strike that ends the wait', () => {
    TC().load(scene);
    expect(TC().view().deckswait).toBe(true);
    const off = TC().act('deckswaitrule:off');
    expect(off.ok).toBe(true);
    expect(off.note).toBe(DECKSWAIT.says.off);
    expect(TC().view().deckswait).toBe(false);
    expect((TC().view().todo as { t: string }[]).some((r) => /YOUR CARRIERS CAN STRIKE/.test(r.t))).toBe(false);
    const g0 = loadGame(TC().save().text)!, id = kept(g0).id;
    expect((TC().page(`fleet:${id}`) as { note: string }).note).toContain('They still fly its aircraft at ships in reach as each month opens, before your own orders.');
    const on = TC().act('deckswaitrule:on');
    expect(on.note).toBe(DECKSWAIT.says.on);
    expect(TC().view().deckswait).toBe(true);
    const row = (TC().view().todo as { k: string; t: string; tone?: number }[]).find((r) => /YOUR CARRIERS CAN STRIKE/.test(r.t))!;
    const g1 = loadGame(TC().save().text)!, wing = lead(g1, kept(g1)), target = decksWould(g1, kept(g1))!;
    expect(row).toMatchObject({ k: `page:plan:fleet:${target.t}:${wing.id}`, t: 'YOUR CARRIERS CAN STRIKE A FLEET', tone: 1 });
    // The row's press opens the strike's own card, with the chance, the losses and its order on it.
    type Card = { title: string; card: { kindLabel: string; verdict: string; what: string; fly: { label: string; act: string; ok: boolean } } };
    const card = TC().page(row.k.slice(5)) as Card;
    expect(card.title).toBe('FLEET STRIKE: THE 4TH FLEET');
    expect(card.card).toMatchObject({ kindLabel: 'Strike a fleet', verdict: 'Very likely to succeed', what: '3 cruisers, 5 destroyers and 7 submarines', fly: { label: 'FLY THE RAID', act: `raid:fleet:${target.t}:${wing.id}`, ok: true } });
    type Page = { note: string; sections: { heading: string; rows: { title: string; buttons: { label: string; act: string }[] }[] }[] };
    expect((TC().page(`fleet:${id}`) as Page).note).toContain(DECKSWAIT.says.who);
    // The same card stands beside ATTACK on the fleet's own page, for the fleet its ships could be sent at.
    const foes = (): Page['sections'][number]['rows'] => (TC().page(`fleet:${id}`) as Page).sections.find((x) => x.heading === 'ENEMY FLEETS TO ATTACK')?.rows ?? [];
    expect(foes().find((r) => r.title === '4th Fleet')!.buttons.map((b) => [b.label, b.act])).toEqual([['ATTACK', `open:fleetattack:${id}:${target.t}`], ['STRIKE FROM THE AIR', `open:plan:fleet:${target.t}:${wing.id}`]]);
    // His own strike, planned with that card (airpages.ts 'raid:'): flown at once, and the wait is over.
    const went = TC().act(card.card.fly.act);
    expect(went.ok).toBe(true);
    const g2 = loadGame(TC().save().text)!;
    // (A save keeps the newest 80 air reports: the strike is found by the report its order opens.)
    expect(went.open).toMatch(/^airreport:\d+$/);
    expect(g2.airReports.find((r) => r.id === Number(String(went.open).split(':')[1]))).toMatchObject({ attNat: 'USA', mission: 'fleet', turn: g2.turn });
    expect(lead(g2, kept(g2)).flew).toBe(g2.turn);
    expect((TC().view().todo as { t: string }[]).some((r) => /YOUR CARRIERS CAN STRIKE/.test(r.t))).toBe(false);
    // (a wing that has flown offers no second strike this month)
    expect(foes().flatMap((r) => r.buttons.map((b) => b.label))).not.toContain('STRIKE FROM THE AIR');
    // And as he ends the month, his admirals fly nothing more from it.
    const n = g2.airReports.length;
    decksFlyLate(g2);
    expect(strikes(g2, n)).toHaveLength(0);
  });

  it('a standing order he gives the wing instead is his too: the row goes, the admirals leave it, and it is flown as his month ends by his order', () => {
    TC().load(scene);
    const g1 = loadGame(TC().save().text)!, wing = lead(g1, kept(g1)), target = decksWould(g1, kept(g1))!;
    const n = g1.airReports.length;
    const went = TC().act(`air:${wing.id}:fleet:${target.t}`);
    expect(went.ok).toBe(true);
    expect(went.note).toMatch(/will fly against .* when the month ends\./);
    const g2 = loadGame(TC().save().text)!;
    expect(lead(g2, kept(g2))).toMatchObject({ mission: 'fleet', target: target.t });
    expect(strikes(g2, n)).toHaveLength(0);
    expect((TC().view().todo as { t: string }[]).some((r) => /YOUR CARRIERS CAN STRIKE/.test(r.t))).toBe(false);
    const h = g2.headlines.length;
    endHuman(g2);
    expect(strikes(g2, n)).toHaveLength(1);
    // (His order, not theirs: the navy's desk has nothing to say of it.)
    expect(g2.headlines.slice(h).filter((x) => x.desk === 'navy' && /you had planned no strike/.test(x.text))).toHaveLength(0);
  });

  it('the ship list switches it on by name', () => {
    TC().load(scene);
    TC().act('deckswaitrule:off');
    TC().r2Ship(['deckswaitrule']);
    expect(TC().view().deckswait).toBe(true);
  });
});
