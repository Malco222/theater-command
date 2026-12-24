// Release 2: several armies in hand and one order (the doorway's marchPlan asked "together", and its move).
//
// Brian, 16 December 2026, of the campaign: "i want the overall campaign game play to be world class and easy,
// intuitive, and fun. right now its very choppy, clunky". The plan he answered "yes to all" (its part 5, for the big
// powers): "Send several armies together. Pick a few, give one order, and they all march."
//
// 1. With an army in hand, Shift and a click takes another of his armies in hand as well. One right-click then sends
//    them all: onto his own ground or a friend's, by this month's road for those it carries there and as a march that
//    carries on for the rest (marches.ts).
// 2. A joint order is a march and nothing else. An attack, a march onto ground that is nobody's friend, or a question
//    of war is ordered army by army, where the odds are shown: the rules refuse it in one sentence, and nobody moves.
// 3. It is the orders given one by one, and no more: the war after it is the war after each army was sent alone.
// 4. One sentence answers the press, of all of them together ("2 armies are on the march to ..."), and an army that
//    could not go is named with the rules' reason: one order never leaves an army behind without a word.
// 5. A single army in hand is ordered and answered as before.
// 6. In the 3D game it stands behind the switch tc.UI.GroupOrder (row grouporder), and is answered on the rules' own
//    thread as a single march is.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { allied, createGame } from '../src/campaign/game';
import { advanceMarches, marchOf, planMarch, settleMarches } from '../src/campaign/marches';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, reach, stepAI } from '../src/campaign/turn';
import type { Corps, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
type Plan = { ok: boolean; spent: boolean; now: boolean; months: number; road: number[]; line: string };
type Moved = { moved: { id: number; path: number[] }[]; note: string };
const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;

const ME = 'GER';
const others = (g: Game): void => { let guard = 0; while (!humanUp(g) && guard++ < 400) stepAI(g); };
/** September 1939 on the wider world, Germany's player up with his first month in front of him. */
const START = ((): string => {
  const g = startOpen(createGame(7, ME));
  others(g);
  beginHuman(g);
  return saveGame(g);
})();
const game = (): Game => loadGame(START)!;
const named = (g: Game, name: string): Corps => g.corps.find((c) => c.name === name && c.nat === ME)!;
const place = (g: Game, name: string): number => g.regions.find((r) => r.name === name)!.id;
const saved = (): Game => loadGame((TC.save() as { text: string }).text)!;
const together = (ids: number[], to: number): Plan => TC.marchPlan(ids, to, '', [], true) as Plan;
const REFUSED = 'Several armies in hand march only onto ground that is yours or a friend\'s. An attack, or a march onto other ground, is ordered army by army, with its odds in front of you: Esc puts the armies down.';

/** Three armies of the quiet west, each alone in its province, and the one in East Prussia, cut off by Poland. */
function hand(g: Game): { a: Corps; b: Corps; c: Corps; east: Corps } {
  return { a: named(g, 'V Corps'), b: named(g, 'IX Corps'), c: named(g, 'VI Corps'), east: named(g, 'XXI Corps') };
}
/** Friendly ground every one of them reaches by this month's road. */
const nearFor = (g: Game, cs: Corps[]): number => g.regions.find((r) => allied(g, ME, r.ctrl) && cs.every((c) => { const e = reach(g, c).get(r.id); return c.reg !== r.id && !!e && !e.attack; }))!.id;
/** Friendly ground none of them reaches this month, and each can march to over the months. */
const farFor = (g: Game, cs: Corps[]): number => g.regions.find((r) => r.ctrl === ME && cs.every((c) => { if (reach(g, c).get(r.id)) return false; const p = planMarch(g, c, r.id); return p.ok && !p.now; }))!.id;

describe('the question: can one order send them all there', () => {
  it('yes onto his own ground in this month\'s reach, and nothing is kept', () => {
    const g = game();
    const { a, b, c } = hand(g);
    TC.load(START);
    const p = together([a.id, b.id, c.id], nearFor(g, [a, b, c]));
    expect(p).toMatchObject({ ok: true, now: true, spent: false, months: 0, line: '' });
  });

  it('yes onto his own ground months away, with the months of the slowest', () => {
    const g = game();
    const { a, b } = hand(g);
    const far = farFor(g, [a, b]);
    TC.load(START);
    const p = together([a.id, b.id], far);
    expect(p).toMatchObject({ ok: true, now: false, spent: false, line: '' });
    expect(p.months).toBe(Math.max(planMarch(g, a, far).months, planMarch(g, b, far).months));
    expect(p.months).toBeGreaterThanOrEqual(1);
  });

  it('no onto an enemy\'s ground or a neutral\'s: an attack and a question of war are ordered army by army', () => {
    const g = game();
    const { a, b } = hand(g);
    TC.load(START);
    for (const name of ['Lorraine', 'Holland', 'Jutland']) {
      expect(allied(g, ME, g.regions[place(g, name)].ctrl), name).toBe(false);
      const p = together([a.id, b.id], place(g, name));
      expect(p.ok, name).toBe(false);
      expect(p.line, name).toBe(REFUSED);
    }
  });

  it('no onto his own ground with an enemy army standing on it', () => {
    const g = game();
    const { a, b } = hand(g);
    // (staged) A French corps has come over the border and stands in the Saar, which is still German.
    const saar = g.regions[place(g, 'Saar')];
    const french = g.corps.find((c) => c.nat === 'FRA' && g.regions[c.reg].name === 'Lorraine')!;
    g.regions[french.reg].units = g.regions[french.reg].units.filter((c) => c !== french);
    french.reg = saar.id;
    saar.units.push(french);
    expect(saar.ctrl).toBe(ME);
    const attack = [a, b].some((c) => reach(g, c).get(saar.id)?.attack);
    TC.load(saveGame(g));
    const p = together([a.id, b.id], saar.id);
    // Where the rules call the march an attack, the joint order is refused in the same words as on enemy ground.
    if (attack) expect(p).toMatchObject({ ok: false, line: REFUSED });
    else expect(p.line).not.toBe(REFUSED);
  });

  it('says so where they are there already, where none takes an order, and where none has a road', () => {
    const g = game();
    const { a, b } = hand(g);
    TC.load(START);
    expect(together([a.id], a.reg)).toMatchObject({ ok: false, line: 'They are there already.' });
    expect(together([], a.reg)).toMatchObject({ ok: false, line: 'None of the armies in hand takes an order this month.' });
    // East Prussia lies beyond Poland: no friendly road leads there from the Rhine. (Since the campaign playtest of 24
    // December 2026, find 11, his ships are the way there on the same order; without a ship the refusal is what it was.)
    expect(together([a.id, b.id], place(g, 'Konigsberg'))).toMatchObject({ ok: true, now: false, line: '' });
    g.nations.GER.sealift = 0;
    TC.load(saveGame(g));
    const none = together([a.id, b.id], place(g, 'Konigsberg'));
    expect(none.ok).toBe(false);
    expect(none.line).toBe(planMarch(g, a, place(g, 'Konigsberg')).line);
    expect(none.line).toContain('no such road to Konigsberg');
  });

  it('is yes where one of them at least can go', () => {
    const g = game();
    const { a, east } = hand(g);
    TC.load(START);
    expect(together([a.id, east.id], place(g, 'Konigsberg'))).toMatchObject({ ok: true, line: '' });
  });

  it('changes nothing by being asked, and the single army\'s question is as it was', () => {
    const g = game();
    const { a, b } = hand(g);
    const far = farFor(g, [a, b]);
    TC.load(START);
    const before = (TC.save() as { text: string }).text;
    together([a.id, b.id], far);
    together([a.id, b.id], place(g, 'Lorraine'));
    together([a.id, b.id], nearFor(g, [a, b]));
    expect((TC.save() as { text: string }).text).toBe(before);
    const one = TC.marchPlan([a.id], far) as Plan;
    expect(one).toMatchObject({ ok: true, now: false });
    expect(one.line).toMatch(/^V Corps marches here over about \d+ months, going on by itself as each month opens\.$/);
    expect(one.road[one.road.length - 1]).toBe(far);
    // (the fifth word false is the single army's question too)
    expect(TC.marchPlan([a.id], far, '', [], false)).toEqual(one);
  });
});

describe('the order: one right-click, and they all march', () => {
  it('three armies arrive together this month, and one sentence says so', () => {
    const g = game();
    const { a, b, c } = hand(g);
    const near = nearFor(g, [a, b, c]);
    TC.load(START);
    const r = TC.move([a.id, b.id, c.id], near) as Moved;
    expect(r.moved.map((m) => m.id).sort()).toEqual([a.id, b.id, c.id].sort());
    for (const m of r.moved) expect(m.path[m.path.length - 1]).toBe(near);
    expect(r.note).toBe(`3 armies have marched to ${g.regions[near].name}.`);
    const now = saved();
    for (const x of [a, b, c]) {
      expect(now.corps.find((k) => k.id === x.id)!.reg).toBe(near);
      expect(marchOf(now, now.corps.find((k) => k.id === x.id)!)).toBe(-1);
    }
  });

  it('two armies set off on a march that carries on, said of together, and arrive in the months after', () => {
    const g = game();
    const { a, b } = hand(g);
    const far = farFor(g, [a, b]);
    TC.load(START);
    const r = TC.move([a.id, b.id], far) as Moved;
    expect(r.note).toMatch(new RegExp(`^2 armies are on the march to ${g.regions[far].name}: about (a month|\\d+ months) more, going on as each month opens\\. Any other order ends the march\\.$`));
    const now = saved();
    const at = (id: number): Corps => now.corps.find((k) => k.id === id)!;
    for (const x of [a, b]) {
      expect(marchOf(now, at(x.id))).toBe(far);
      expect(at(x.id).reg).not.toBe(x.reg); // (each went as far as it could this month)
    }
    // The months after: nothing more is asked of him, and both are there.
    let months = 0;
    while (months++ < 5 && [a, b].some((x) => at(x.id).reg !== far)) {
      // (he hands his month over as the page does, the others play, and his next month opens with its marches)
      settleMarches(now);
      endHuman(now);
      others(now);
      beginHuman(now);
      advanceMarches(now);
    }
    for (const x of [a, b]) {
      expect(at(x.id).reg).toBe(far);
      expect(marchOf(now, at(x.id))).toBe(-1);
    }
    expect(months).toBeLessThanOrEqual(4);
  });

  it('is the orders given one by one, and no more', () => {
    const g = game();
    const { a, b, c } = hand(g);
    for (const to of [nearFor(g, [a, b, c]), farFor(g, [a, b, c])]) {
      TC.load(START);
      TC.move([a.id, b.id, c.id], to);
      const joint = (TC.save() as { text: string }).text;
      TC.load(START);
      for (const x of [a, b, c]) TC.move([x.id], to);
      expect((TC.save() as { text: string }).text, g.regions[to].name).toBe(joint);
    }
  });

  it('names the army that could not go, with the rules\' reason, and sends the other', () => {
    const g = game();
    const { a, east } = hand(g);
    const to = place(g, 'Konigsberg');
    // (Without ships: with them the army on the Rhine goes too, by the Baltic, since find 11 of the campaign playtest of
    // 24 December 2026: march-by-sea-r2.)
    g.nations.GER.sealift = 0;
    TC.load(saveGame(g));
    const r = TC.move([a.id, east.id], to) as Moved;
    expect(r.moved.map((m) => m.id)).toEqual([east.id]);
    expect(r.note).toBe(`One army has marched to Konigsberg. V Corps has stayed where it stood: ${planMarch(g, a, to).line}`);
    const now = saved();
    expect(now.corps.find((k) => k.id === a.id)!.reg).toBe(a.reg);
    expect(now.corps.find((k) => k.id === east.id)!.reg).toBe(to);
  });

  it('armies with no moves left set off as the next month opens', () => {
    const g = game();
    const { a, b } = hand(g);
    const far = farFor(g, [a, b]);
    a.ap = 0;
    b.ap = 0;
    const spent = saveGame(g);
    TC.load(spent);
    expect(together([a.id, b.id], far)).toMatchObject({ ok: true, now: false, spent: true });
    const r = TC.move([a.id, b.id], far) as Moved;
    expect(r.moved).toEqual([]);
    expect(r.note).toMatch(new RegExp(`^2 armies will march to ${g.regions[far].name} from next month, about (a month|\\d+ months)\\. Any other order ends the march\\.$`));
    const now = saved();
    for (const x of [a, b]) {
      expect(now.corps.find((k) => k.id === x.id)!.reg).toBe(x.reg);
      expect(marchOf(now, now.corps.find((k) => k.id === x.id)!)).toBe(far);
    }
  });

  it('a single army is ordered and answered as before', () => {
    const g = game();
    const { a, b } = hand(g);
    TC.load(START);
    // In reach: the piece moving is the answer, and nothing is said.
    expect(TC.move([a.id], nearFor(g, [a, b]))).toMatchObject({ note: '' });
    TC.load(START);
    const far = TC.move([a.id], farFor(g, [a, b])) as Moved;
    expect(far.note).toMatch(/^V Corps is on the march to /);
    expect(far.note).not.toMatch(/arm(y|ies) (has|have) marched|stayed where/);
    // An army of several corps in one province is one army still.
    const silesia = g.regions[place(g, 'Lower Silesia')].units.filter((c) => c.nat === ME).map((c) => c.id);
    expect(silesia.length).toBeGreaterThan(1);
    TC.load(START);
    const many = TC.move(silesia, place(g, 'Berlin')) as Moved;
    expect(many.note).not.toMatch(/armies/);
  });
});

describe('the 3D game', () => {
  const src = (f: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${f}`, import.meta.url), 'utf8') as string;
  const pc = src('Source/TheaterCommand/Campaign/CampaignPlayerController.cpp');
  const head = src('Source/TheaterCommand/Campaign/CampaignPlayerController.h');
  /** One function's body, from its heading to the next line that closes a function. */
  const body = (text: string, heading: string): string => {
    const from = text.indexOf(heading);
    expect(from, heading).toBeGreaterThanOrEqual(0);
    return text.slice(from, text.indexOf('\n}\n', from));
  };

  it('has the switch, ON in the ship list, and off it is one army in hand as before', () => {
    expect(src('Source/TheaterCommand/Release2Ship.cpp')).toMatch(/\{ TEXT\("grouporder"\), EKind::Variable, TEXT\("Map: several armies, one order"\), TEXT\("[^"]+"\), TEXT\("tc\.UI\.GroupOrder"\), true,/);
    expect(pc).toContain('TEXT("tc.UI.GroupOrder"), 0,');
    expect(pc).toContain('FParse::Param(FCommandLine::Get(), TEXT("TheaterGroupOrder"))');
    // The click and the press both ask the switch first: off, Shift changes nothing.
    expect(pc).toContain('if (IsGroupOrderStyle() && ArmyRegion != INDEX_NONE && FleetInHand == INDEX_NONE && (IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift)) && JoinHand(Target))');
    expect(pc).toContain('const bool bJoining = IsGroupOrderStyle() && ArmyRegion != INDEX_NONE && FleetInHand == INDEX_NONE && !bAlreadyInHand');
  });

  it('asks the rules before it orders, orders on the rules\' own thread, and puts every army down after', () => {
    const order = body(pc, 'void ACampaignPlayerController::OrderTogether(int32 RegionId, const FVector* CarriedFrom)');
    const asks = order.indexOf('const FMarchPlan Joint = Session->PlanTogether(Everyone, RegionId);');
    const refuses = order.indexOf('if (!Joint.bOk)');
    const orders = order.indexOf('Session->MoveAside(Everyone, RegionId, FString(), TArray<int32>(), !bScripted,');
    expect(asks).toBeGreaterThan(0);
    expect(refuses).toBeGreaterThan(asks);
    expect(orders).toBeGreaterThan(refuses);
    expect(order).not.toContain('Session->Move(');
    const after = body(pc, 'void ACampaignPlayerController::AfterTogether(');
    expect(after).toContain('Alongside.Reset();');
    expect(after).toContain('ArmyRegion = INDEX_NONE;');
    expect(after).toContain('SelectRegion(RegionId);');
    // A joint order is asked for before any card of the first army's own.
    const one = body(pc, 'void ACampaignPlayerController::OrderTo(int32 RegionId, const FVector* CarriedFrom)');
    expect(one.indexOf('OrderTogether(RegionId, CarriedFrom);')).toBeGreaterThan(0);
    expect(one.indexOf('OrderTogether(RegionId, CarriedFrom);')).toBeLessThan(one.indexOf('GetSession()'));
    // The question is the single march's, asked of them together: no new name among the session's questions.
    expect(src('Source/TheaterCommand/Campaign/CampaignSession.cpp')).toContain('CallRules(TEXT("marchPlan"), FString::Printf(TEXT("[[%s],%d,\\"\\",[],true]"), *IdList(CorpsIds), RegionId), Object)');
  });

  it('puts the armies beside the first down with it, and a new army in hand starts alone', () => {
    const down = body(pc, 'void ACampaignPlayerController::PutDownArmy()');
    expect(down.indexOf('Alongside.Reset();')).toBeGreaterThan(0);
    expect(down.indexOf('Alongside.Reset();')).toBeLessThan(down.indexOf('if (ArmyRegion == INDEX_NONE)'));
    const up = body(pc, 'bool ACampaignPlayerController::PickUpArmyIn(int32 RegionId)');
    expect(up).toContain('Alongside.Reset(); // (release 2, tc.UI.GroupOrder: nor any army in hand beside the last one)');
    expect(head).toContain('bool HasAlongside() const { return Alongside.Num() > 0 && ArmyRegion != INDEX_NONE && ArmyRegion == AlongsideLead; }');
    // A carried flag set down is the same joint order: no question of war and no attack card for several armies.
    const drop = body(pc, 'void ACampaignPlayerController::DropArmy(int32 RegionId, bool bOnTable)');
    expect(drop.indexOf('if (HasAlongside())')).toBeGreaterThan(0);
    expect(drop.indexOf('if (HasAlongside())')).toBeLessThan(drop.indexOf('OfferWar(RegionId);'));
    // A town's garrison in hand takes no army beside it.
    expect(body(pc, 'bool ACampaignPlayerController::JoinHand(int32 RegionId)')).toContain('if (!GarrisonSays().IsEmpty())');
  });

  it('declares no local that the Mac\'s compiler would refuse as hiding a member', () => {
    for (const heading of ['bool ACampaignPlayerController::JoinHand(int32 RegionId)', 'TArray<int32> ACampaignPlayerController::AlongsideCorps() const', 'void ACampaignPlayerController::RingAlongside()',
      'void ACampaignPlayerController::OrderTogether(int32 RegionId, const FVector* CarriedFrom)', 'void ACampaignPlayerController::AfterTogether(']) {
      const text = body(pc, heading);
      for (const member of ['Month', 'Document', 'Map', 'Tray', 'Reach', 'Alongside', 'PickedCorps', 'ArmyRegion', 'Opening', 'Notice']) {
        expect(text, `${heading}: ${member}`).not.toMatch(new RegExp(`(const |\\(|, )(int32|bool|FString|auto|TArray<[^>]+>|F[A-Za-z]+)[&*]? ${member}\\b( =|;|\\)| :)`));
      }
    }
    // Each new call of the header is defined once.
    for (const name of ['JoinHand', 'AlongsideCorps', 'RingAlongside', 'OrderTogether', 'AfterTogether', 'IsGroupOrderStyle']) {
      expect(pc.split(new RegExp(`\\n[A-Za-z<>0-9 ]+ ACampaignPlayerController::${name}\\(`)).length - 1, name).toBe(1);
      expect(head).toMatch(new RegExp(`\\b${name}\\(`));
    }
  });

  it('has a step for the Mac\'s pictures, and the pictures\' file uses it', () => {
    const steps = src('Source/TheaterCommand/Campaign/CampaignStepPlayer.cpp');
    expect(steps).toContain('else if (Verb == TEXT("also-select-unit"))');
    expect(steps).toContain('!ACampaignPlayerController::IsGroupOrderStyle() || !Player.JoinHand(CorpsRegion)');
    expect(steps).toContain('Step.Verb == TEXT("also-select-unit")');
    const file = src('Tools/map_feel/grouporder.steps.txt');
    expect(file).toMatch(/^select-unit\tV Corps$/m);
    expect(file).toMatch(/^also-select-unit\tIX Corps$/m);
    expect(file).toMatch(/^order-province\tLorraine$/m);
    expect(file).toMatch(/^order-province\tBerlin$/m);
  });
});
