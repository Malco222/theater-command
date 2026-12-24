// Release 2: HOLD THIS LINE, an order to an army that lasts (src/campaign/round.ts).
//
// Brian, 16 December 2026, of the campaign: "i want the overall campaign game play to be world class and easy,
// intuitive, and fun. right now its very choppy, clunky". The plan he answered "yes to all" (its part 5): "'Hold this
// line' orders that last. Armies you've posted stay posted and stop asking for orders every month."
//
// 1. An army told to hold leaves the round of armies in every month, not this month alone, until he gives it another
//    order (it leaves the province, or is given work or a kept march) or takes the order back.
// 2. One thing ends it for him: an army posted where no enemy stood next door asks for orders again in the month an
//    enemy comes there, and the chief's list says why, once. An army told to hold beside the enemy goes on holding;
//    when the front has moved away its order is a rear order, and wakes if the enemy comes back.
// 3. A spent month is no bar (he marches an army to its post and tells it to hold there); a fortress and a town's
//    garrison have no such order.
// 4. It is the player's book-keeping, as STAND THIS MONTH is: no rule reads it, no computer country uses it, and it is
//    kept with the saved game. A war with the order given is the war without it.
// 5. In the 3D game it is a second button beside STAND THIS MONTH, behind the switch tc.UI.HoldOrder (row holdorder).
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { addCorps, createGame, removeCorps } from '../src/campaign/game';
import { orderMarch, planMarch } from '../src/campaign/marches';
import { armyHolds, armyRound, armyStands, atFront, holdArmy, holdsLine, roundCount, settleStands, standArmy, wokenArmies } from '../src/campaign/round';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, canOrder, endHuman, humanUp, orderMove, reach, stepAI } from '../src/campaign/turn';
import type { Corps, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const ME = 'FRA';
const FOE = 'GER';
const others = (g: Game): void => { let guard = 0; while (!humanUp(g) && guard++ < 400) stepAI(g); };
/** September 1939 on the wider world, France's player up with his first month in front of him. */
const START = ((): string => {
  const g = startOpen(createGame(25, ME));
  others(g);
  beginHuman(g);
  return saveGame(g);
})();
const game = (): Game => loadGame(START)!;
const field = (g: Game, reg: number): Corps[] => g.regions[reg].units.filter((c) => canOrder(g, c) && c.kind !== 'fort');
const marks = (g: Game, word: string): string[] => Object.keys(g.flags).filter((k) => k.startsWith(`${word}:`));
const inRound = (g: Game, reg: number): boolean => armyRound(g).some((a) => a.reg === reg);
function nextMonth(g: Game): number[] {
  endHuman(g);
  others(g);
  beginHuman(g);
  return settleStands(g);
}
/** An army in the rear with no front one province further on either: it stays the rear for some months. */
const deepRear = (g: Game): { reg: number; corps: number[] } => armyRound(g).find((a) => !a.front && g.regions[a.reg].nb.every((j) => !atFront(g, j)))!;
/** The enemy comes next door: a neighbouring province changes hands (staged). Returns it, and puts it back. */
function enemyBeside(g: Game, reg: number): { back: () => void } {
  const r = g.regions[g.regions[reg].nb.find((j) => g.regions[j].ctrl === ME)!];
  const was = r.ctrl;
  // (With nobody of his side left in it: a town his own army still stood round would be no enemy next door, round.ts atFront.)
  for (const u of [...r.units]) removeCorps(g, u);
  r.ctrl = FOE;
  return { back: () => { r.ctrl = was; } };
}

describe('an order that lasts', () => {
  it('takes the army out of the round in every month, until the order is taken back', () => {
    const g = game();
    const a = deepRear(g);
    const n = armyRound(g).length;
    expect(armyHolds(g, a.reg)).toBe('none');
    expect(holdArmy(g, a.reg, true)).toBe(a.corps.length);
    expect(armyHolds(g, a.reg)).toBe('all');
    expect(armyRound(g).length).toBe(n - 1);
    expect(inRound(g, a.reg)).toBe(false);
    for (const id of a.corps) expect(holdsLine(g, g.corps.find((c) => c.id === id)!)).toBe(true);
    // The order to stand this month is another order, and is not given by it.
    expect(armyStands(g, a.reg)).toBe('none');
    // A second press of the same order changes nothing.
    expect(holdArmy(g, a.reg, true)).toBe(0);
    for (let month = 0; month < 3; month++) {
      expect(nextMonth(g)).toEqual([]);
      expect(atFront(g, a.reg)).toBe(false);
      expect(armyHolds(g, a.reg)).toBe('all');
      expect(inRound(g, a.reg)).toBe(false);
    }
    // Taken back: it waits for orders again, and nothing is left written down.
    expect(holdArmy(g, a.reg, false)).toBe(a.corps.length);
    expect(armyHolds(g, a.reg)).toBe('none');
    expect(inRound(g, a.reg)).toBe(true);
    expect(marks(g, 'held')).toEqual([]);
    expect(marks(g, 'woke')).toEqual([]);
  });

  it('an army told to hold beside the enemy goes on holding beside the enemy', () => {
    const g = game();
    const a = armyRound(g).find((x) => x.front)!;
    const bright = roundCount(g).bright;
    expect(holdArmy(g, a.reg, true)).toBe(a.corps.length);
    // It no longer holds the light from END THE MONTH.
    expect(roundCount(g).bright).toBe(bright - 1);
    expect(settleStands(g)).toEqual([]);
    expect(armyHolds(g, a.reg)).toBe('all');
    nextMonth(g);
    // (Whatever the month did to it, the corps still on that ground still hold, and none of them asks.)
    const still = a.corps.map((id) => g.corps.find((c) => c.id === id)!).filter((c) => !c.dead && c.reg === a.reg && canOrder(g, c));
    for (const c of still) expect(holdsLine(g, c)).toBe(true);
    if (atFront(g, a.reg)) expect(wokenArmies(g)).not.toContain(a.reg);
    expect(armyRound(g).find((x) => x.reg === a.reg)?.corps.some((id) => still.some((c) => c.id === id)) ?? false).toBe(false);
  });

  it('is ended by any other order: a march away, a kept march, work for its engineers', () => {
    const g = game();
    const a = deepRear(g);
    holdArmy(g, a.reg, true);
    const c = g.corps.find((x) => x.id === a.corps[0])!;
    // Work in hand (staged): the corps holds no longer, and the order is forgotten as the next month opens.
    c.job = { what: 'rail', reg: c.reg, eta: g.turn + 2 };
    expect(holdsLine(g, c)).toBe(false);
    settleStands(g);
    expect(g.flags[`held:${c.id}`]).toBeUndefined();
    delete c.job;
    expect(holdsLine(g, c)).toBe(false);
    // A march to the next province: it is no longer where it was told to hold, and coming back does not bring the order back.
    holdArmy(g, a.reg, true);
    expect(holdsLine(g, c)).toBe(true);
    const step = [...reach(g, c)].filter(([k, v]) => !v.attack && k !== c.reg).sort((p, q) => p[1].cost - q[1].cost)[0];
    expect(step).toBeDefined();
    const from = c.reg;
    expect(orderMove(g, c, step[0])).toBeTruthy();
    expect(holdsLine(g, c)).toBe(false);
    settleStands(g);
    expect(g.flags[`held:${c.id}`]).toBeUndefined();
    g.regions[c.reg].units.splice(g.regions[c.reg].units.indexOf(c), 1);
    c.reg = from;
    g.regions[from].units.push(c);
    expect(holdsLine(g, c)).toBe(false);
  });

  it('a kept march is another standing order', () => {
    const g = game();
    let done = false;
    for (const a of armyRound(g).filter((x) => !x.front)) {
      const c = g.corps.find((x) => x.id === a.corps[0])!;
      const far = g.regions.find((r) => r.ctrl === ME && r.id !== c.reg && !reach(g, c).has(r.id) && planMarch(g, c, r.id).ok && !planMarch(g, c, r.id).now);
      if (!far) continue;
      holdArmy(g, a.reg, true);
      expect(holdsLine(g, c)).toBe(true);
      const order = orderMarch(g, c, far.id);
      expect(order.kept).toBe(true);
      expect(holdsLine(g, c)).toBe(false);
      settleStands(g);
      expect(g.flags[`held:${c.id}`]).toBeUndefined();
      done = true;
      break;
    }
    expect(done).toBe(true);
  });

  it('is open to an army that has spent its month, and never to a fortress or a town garrison', () => {
    const g = game();
    const a = deepRear(g);
    for (const c of field(g, a.reg)) c.ap = 0;
    // Nothing there could be told to stand this month, but he may post it.
    expect(armyStands(g, a.reg)).toBeNull();
    expect(armyHolds(g, a.reg)).toBe('none');
    expect(holdArmy(g, a.reg, true)).toBe(a.corps.length);
    expect(armyHolds(g, a.reg)).toBe('all');
    const fort = g.corps.find((c) => c.nat === ME && !c.dead && c.kind === 'fort' && g.regions[c.reg].units.every((u) => u.kind === 'fort' || u.nat !== ME));
    if (fort) { expect(armyHolds(g, fort.reg)).toBeNull(); expect(holdArmy(g, fort.reg, true)).toBe(0); }
    const town = g.regions.find((r) => r.ctrl === ME && (r.garr?.length ?? 0) > 0 && !field(g, r.id).length);
    if (town) { expect(armyHolds(g, town.id)).toBeNull(); expect(holdArmy(g, town.id, true)).toBe(0); }
    expect(armyHolds(g, 99999)).toBeNull();
    expect(holdArmy(g, 99999, true)).toBe(0);
  });

  it('a corps that joins a posted army asks for its own orders, and one press posts the whole army', () => {
    const g = game();
    const a = deepRear(g);
    holdArmy(g, a.reg, true);
    const c = addCorps(g, ME, 'XXX Corps', 'inf', 2, a.reg, {});
    expect(armyHolds(g, a.reg)).toBe('some');
    expect(armyRound(g).find((x) => x.reg === a.reg)?.corps).toEqual([c.id]);
    expect(holdArmy(g, a.reg, true)).toBe(1);
    expect(armyHolds(g, a.reg)).toBe('all');
    expect(inRound(g, a.reg)).toBe(false);
  });
});

describe('the enemy comes next door', () => {
  it('wakes an army posted in a quiet rear, in that month, and names it once', () => {
    const g = game();
    const a = deepRear(g);
    holdArmy(g, a.reg, true);
    expect(g.flags[`held:${a.corps[0]}`] & 1).toBe(0);
    expect(settleStands(g)).toEqual([]);
    expect(wokenArmies(g)).toEqual([]);
    enemyBeside(g, a.reg);
    expect(atFront(g, a.reg)).toBe(true);
    // The order stands until the month opens: it is as the month opens that he is told.
    expect(armyHolds(g, a.reg)).toBe('all');
    expect(settleStands(g)).toEqual([a.reg]);
    expect(armyHolds(g, a.reg)).toBe('none');
    expect(marks(g, 'held')).toEqual([]);
    expect(wokenArmies(g)).toEqual([a.reg]);
    // It is in the round again, bright: untouched, at the front.
    expect(armyRound(g).find((x) => x.reg === a.reg)).toMatchObject({ front: true, untouched: true, bright: true });
    // Settled twice in a month, it is not woken twice.
    expect(settleStands(g)).toEqual([]);
    expect(wokenArmies(g)).toEqual([a.reg]);
    // Told to stand this month, it has had its order and is named no longer; taken back, it is named again.
    standArmy(g, a.reg, true);
    expect(wokenArmies(g)).toEqual([]);
    standArmy(g, a.reg, false);
    expect(wokenArmies(g)).toEqual([a.reg]);
    // The month after, the mark is forgotten: it is one more army at the front.
    g.turn += 1;
    expect(settleStands(g)).toEqual([]);
    expect(marks(g, 'woke')).toEqual([]);
    expect(wokenArmies(g)).toEqual([]);
  });

  it('told to hold again beside the enemy, it holds there and is not woken again', () => {
    const g = game();
    const a = deepRear(g);
    holdArmy(g, a.reg, true);
    const beside = enemyBeside(g, a.reg);
    expect(settleStands(g)).toEqual([a.reg]);
    expect(holdArmy(g, a.reg, true)).toBe(a.corps.length);
    expect(g.flags[`held:${a.corps[0]}`] & 1).toBe(1);
    expect(wokenArmies(g)).toEqual([]);
    expect(marks(g, 'woke')).toEqual([]);
    g.turn += 1;
    expect(settleStands(g)).toEqual([]);
    expect(armyHolds(g, a.reg)).toBe('all');
    // The front moves away: the order is a rear order now, and still stands.
    beside.back();
    g.turn += 1;
    expect(settleStands(g)).toEqual([]);
    expect(armyHolds(g, a.reg)).toBe('all');
    expect(g.flags[`held:${a.corps[0]}`] & 1).toBe(0);
    // And the enemy comes back: it wakes.
    enemyBeside(g, a.reg);
    g.turn += 1;
    expect(settleStands(g)).toEqual([a.reg]);
    expect(wokenArmies(g)).toEqual([a.reg]);
  });

  it('forgets the order of a corps that is gone', () => {
    const g = game();
    const a = deepRear(g);
    holdArmy(g, a.reg, true);
    const c = g.corps.find((x) => x.id === a.corps[0])!;
    c.dead = true;
    g.flags['held:987654'] = 7;
    settleStands(g);
    expect(g.flags[`held:${c.id}`]).toBeUndefined();
    expect(g.flags['held:987654']).toBeUndefined();
  });
});

describe('it is the player\'s book-keeping', () => {
  it('changes no corps, makes no news, and is kept with the saved game', () => {
    const g = game();
    const a = deepRear(g);
    const state = (): string => JSON.stringify([g.corps.map((c) => [c.id, c.reg, c.ap, c.digs, c.dug, c.yields, c.str]), g.headlines.length]);
    const before = state();
    holdArmy(g, a.reg, true);
    expect(state()).toBe(before);
    const h = loadGame(saveGame(g))!;
    expect(armyHolds(h, a.reg)).toBe('all');
    expect(armyRound(h).some((x) => x.reg === a.reg)).toBe(false);
  });

  it('a war with armies posted is the war without them, flag for flag but its own', () => {
    const plain = game(), posted = game();
    const round = armyRound(posted);
    for (const a of [...round.filter((x) => x.front).slice(0, 3), ...round.filter((x) => !x.front).slice(0, 4)]) holdArmy(posted, a.reg, true);
    expect(marks(posted, 'held').length).toBeGreaterThan(4);
    for (let month = 0; month < 3; month++) { nextMonth(plain); nextMonth(posted); }
    const bare = (g: Game): string => {
      const h = loadGame(saveGame(g))!;
      for (const k of Object.keys(h.flags)) if (/^(held|woke|stood):/.test(k)) delete h.flags[k];
      return saveGame(h);
    };
    expect(bare(posted)).toBe(bare(plain));
  }, 120000);
});

describe('through the doorway, as the 3D game asks', () => {
  type Call = (...a: unknown[]) => unknown;
  const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;
  interface Held { changed: number; holds: string; stands: string; note: string; view: { round: { bright: number; all: number } } }
  interface Todo { k: string; t: string; tip: string; tone?: number }
  const todo = (): Todo[] => (TC.view() as { todo: Todo[] }).todo;
  const saved = (): Game => loadGame((TC.save() as { text: string }).text)!;

  it('HOLD THIS LINE answers with what the order means where it was given', () => {
    const g = game();
    const rear = deepRear(g), front = armyRound(g).find((x) => x.front)!;
    TC.load(saveGame(g));
    const all = (TC.view() as { round: { all: number; bright: number } }).round;
    expect(TC.stands(rear.reg)).toEqual({ stands: 'none', holds: 'none' });
    const a = TC.hold(rear.reg, true) as Held;
    expect(a).toMatchObject({ changed: rear.corps.length, holds: 'all', stands: 'none' });
    expect(a.note).toBe('This army holds its line. It asks for no more orders until you give it one, or an enemy comes next door.');
    expect(a.view.round.all).toBe(all.all - 1);
    expect(TC.stands(rear.reg)).toEqual({ stands: 'none', holds: 'all' });
    const b = TC.hold(front.reg, true) as Held;
    expect(b.note).toBe('This army holds its line. It asks for no more orders until you give it one or take this back.');
    // (Find 10 of the campaign playtest of 24 December 2026: the bright count is of armies with something worth doing. No
    // attack from France's line looks fair in September 1939, so it was 0 before the order; the round itself loses the army.)
    expect(all.bright).toBe(0);
    expect(b.view.round).toMatchObject({ bright: 0, all: all.all - 2 });
    // Pressed where it already holds, nothing is said.
    expect(TC.hold(front.reg, true)).toMatchObject({ changed: 0, holds: 'all', note: '' });
    // The order is in the save the 3D game writes.
    expect(armyHolds(saved(), rear.reg)).toBe('all');
    expect(armyHolds(saved(), front.reg)).toBe('all');
    const c = TC.hold(rear.reg, false) as Held;
    expect(c).toMatchObject({ changed: rear.corps.length, holds: 'none' });
    expect(c.note).toBe('The order to hold is taken back: this army waits for orders again.');
    // STAND THIS MONTH answers with both, so the card's two buttons are set from one answer.
    expect(TC.stand(rear.reg, true)).toMatchObject({ stands: 'all', holds: 'none' });
    expect(TC.hold(99999, true)).toMatchObject({ changed: 0, holds: '', note: '' });
  });

  it('the chief\'s list names an army whose line the enemy has reached, and a press takes it in hand', () => {
    const g = game();
    const a = deepRear(g);
    holdArmy(g, a.reg, true);
    TC.load(saveGame(g));
    expect(todo().some((r) => /LINE|IS BESIDE/.test(r.t))).toBe(false);
    enemyBeside(g, a.reg);
    expect(settleStands(g)).toEqual([a.reg]);
    TC.load(saveGame(g));
    const name = g.regions[a.reg].name;
    const row = todo().find((r) => r.k === `siege:${a.reg}` && /ENEMY/.test(r.t))!;
    expect(row, todo().map((r) => r.t).join(' | ')).toBeDefined();
    expect([`THE ENEMY IS BESIDE ${name.toUpperCase()}`, 'THE ENEMY HAS REACHED A LINE']).toContain(row.t);
    expect(row.t.length).toBeLessThanOrEqual(34);
    expect(row.tone).toBe(1);
    expect(row.tip).toContain(`to hold its line while no enemy stood next door. One does now, so the order has ended and the army waits for you again.`);
    expect(row.tip).toContain(name);
    expect(row.tip).toContain('HOLD THIS LINE to keep it where it is.');
    expect(todo().indexOf(row)).toBeLessThan(5);
    // Told to hold again, it is no longer on the list.
    TC.hold(a.reg, true);
    expect(todo().some((r) => /ENEMY IS BESIDE|REACHED A LINE/.test(r.t))).toBe(false);
  });

  it('two woken armies are one row', () => {
    const g = game();
    const rear = armyRound(g).filter((x) => !x.front && g.regions[x.reg].nb.every((j) => !atFront(g, j)));
    const a = rear[0], b = rear.find((x) => x.reg !== a.reg && !g.regions[a.reg].nb.includes(x.reg))!;
    expect(b).toBeDefined();
    holdArmy(g, a.reg, true);
    holdArmy(g, b.reg, true);
    enemyBeside(g, a.reg);
    enemyBeside(g, b.reg);
    const woke = settleStands(g);
    expect(woke).toEqual(expect.arrayContaining([a.reg, b.reg]));
    TC.load(saveGame(g));
    const row = todo().find((r) => /^THE ENEMY HAS REACHED \d+ LINES$/.test(r.t))!;
    expect(row, todo().map((r) => r.t).join(' | ')).toBeDefined();
    expect(row.t).toBe(`THE ENEMY HAS REACHED ${woke.length} LINES`);
    expect(row.k).toBe(`siege:${woke[0]}`);
    expect(row.tip).toContain('to hold their lines while no enemy stood next door.');
    expect(row.tip).toContain('A press takes the first in hand');
  });

  it('the 3D game has the button, the calls and the switch', () => {
    const src = (f: string): string => readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${f}`, import.meta.url), 'utf8') as string;
    const ship = src('Release2Ship.cpp');
    expect(ship).toMatch(/\{ TEXT\("holdorder"\), EKind::Variable, TEXT\("Map: HOLD THIS LINE on an army's card"\), TEXT\("[^"]+"\), TEXT\("tc\.UI\.HoldOrder"\), true,/);
    const pc = src('Campaign/CampaignPlayerController.cpp');
    expect(pc).toContain('TEXT("tc.UI.HoldOrder"), 0,');
    expect(pc).toContain('FParse::Param(FCommandLine::Get(), TEXT("TheaterHoldOrder"))');
    expect(pc).toContain('bHandHolds = Session->Hold(ArmyRegion, !bWas, HoldNote) == TEXT("all");');
    expect(pc).toContain('bHandHolds = ArmyRegion != INDEX_NONE && Session && Session->Holds(ArmyRegion) == TEXT("all");');
    const session = src('Campaign/CampaignSession.cpp');
    expect(session).toContain('CallRules(TEXT("hold"), FString::Printf(TEXT("[%d,%s]"), RegionId, bOn ? TEXT("true") : TEXT("false")), Object)');
    expect(session).toContain('Object->TryGetStringField(TEXT("holds"), Now);');
    const hud = src('Campaign/CampaignHUD.cpp');
    expect(hud).toContain('TEXT("HOLD THIS LINE")');
    expect(hud).toContain('TEXT("HOLDING THIS LINE")');
    // The lit button stands wherever an army holds, switch or no switch: an order given can always be taken back.
    expect(hud).toContain('.Visibility_Lambda([this]() { return Controller.IsValid() && Controller->IsHoldingLine() ? EVisibility::Visible : EVisibility::Collapsed; })');
    expect(hud).toContain('ACampaignPlayerController::IsHoldOrderStyle() && !Controller->IsHoldingLine()');
    // Each new call of the header is defined once.
    for (const [file, name] of [['Campaign/CampaignPlayerController.cpp', 'ACampaignPlayerController::HoldThisLine()'], ['Campaign/CampaignPlayerController.cpp', 'ACampaignPlayerController::IsHoldingLine() const'], ['Campaign/CampaignPlayerController.cpp', 'ACampaignPlayerController::IsHoldOrderStyle()'], ['Campaign/CampaignSession.cpp', 'FCampaignSession::Hold(int32 RegionId, bool bOn, FString& OutNote)'], ['Campaign/CampaignSession.cpp', 'FCampaignSession::Holds(int32 RegionId)']] as const) {
      expect(src(file).split(name).length - 1, name).toBe(1);
    }
  });
});
