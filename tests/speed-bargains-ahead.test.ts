// tc.Speed.BargainsAhead (the 3D game's campaign map; 25 December 2026, a lead of the thread "Make the whole game run
// faster" from the Mac's logs of 23 and 24 December): the frame that shows the war again after an order asked the rules
// for the map's look at the bargains (TC.bargainsLook), 4.3 ms of that frame on average and 37.9 at worst, the first
// after a month's end. With the switch the look is asked together with the order (on the rules' own thread with an
// order answered there, inside the press's own long frame with a month ended at once) and kept as tc.Speed.RulesMemo
// keeps a question's answer, so that frame finds it answered. Held here: off as it comes, and off nothing is asked
// ahead; the look is asked once an order, as before, only sooner (the rules keep each bargain's last sea way from one
// look to the next); and in the rules themselves the look asked straight after an order is the look asked later, and
// asking it changes nothing of the war.
// And the trade lanes laid again as the eye moves (BargainMeshes, 13 to 26 ms in 110 long frames of those logs): the
// ground under their points and the mesh's sections are timed apart, the very points and triangles as before.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { startBargains } from '../src/campaign/bargains';
import { createGame } from '../src/campaign/game';
import { setStop, stopOf } from '../src/campaign/history';
import { startLegions } from '../src/campaign/legions';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const source = 'unreal/TheaterCommand/Source/TheaterCommand';
const session = readFileSync(`${source}/Campaign/CampaignSession.cpp`, 'utf8');
const sessionHead = readFileSync(`${source}/Campaign/CampaignSession.h`, 'utf8');
const calls = readFileSync(`${source}/Campaign/BargainCalls.cpp`, 'utf8');
const layer = readFileSync(`${source}/Campaign/BargainLayer.cpp`, 'utf8');
const speed = readFileSync(`${source}/Campaign/TheaterSpeed.cpp`, 'utf8');
const speedHead = readFileSync(`${source}/Campaign/TheaterSpeed.h`, 'utf8');
const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  expect(a, from).toBeGreaterThan(-1);
  const b = text.indexOf(to, a);
  expect(b, from).toBeGreaterThan(a);
  return text.slice(a, b);
};
const of = (name: string): string => between(session, `FCampaignSession::${name}(`, '\n}\n');
const order = of('Order');
const settle = of('SettleOrder');
const month = between(session, 'FMonthResult FCampaignSession::EndMonth()', '\n}\n');
const look = between(calls, 'bool FCampaignSession::BargainsLook(FString& OutJson)', '\n}\n');
const count = (text: string, piece: string): number => text.split(piece).length - 1;

describe('the map\'s look at the bargains, asked together with the order', () => {
  it('is off as it comes', () => {
    expect(speed).toMatch(/CVarBargainsAhead\(\s*TEXT\("tc\.Speed\.BargainsAhead"\), 0,/);
    expect(speed).toContain('bool BargainsAhead()\n\t{\n\t\treturn CVarBargainsAhead.GetValueOnGameThread() != 0;\n\t}');
    expect(speedHead).toContain(' *   tc.Speed.BargainsAhead 0 (default, until the Mac has timed it');
    expect(speedHead).toContain('bool BargainsAhead(); // (tc.Speed.BargainsAhead)');
    // (read in two places only, each on the game thread, each beside the kept answers it needs)
    expect(count(session, 'TheaterSpeed::BargainsAhead()')).toBe(2);
    expect(count(order, 'bLookSeen && TheaterSpeed::BargainsAhead() && TheaterSpeed::RulesMemo()')).toBe(1);
    expect(count(month, 'TheaterSpeed::BargainsAhead() && TheaterSpeed::RulesMemo()')).toBe(1);
    for (const other of [calls, layer]) {
      expect(other).not.toContain('BargainsAhead()');
    }
  });

  it('with an order answered on the rules\' thread: set as the order is given, asked after the hand\'s questions, kept as they are', () => {
    // (only an order that changes a war being played, and only where the map has read the look before)
    const given = between(order, 'Job->Then = MoveTemp(InThen);', 'Aside = Job;');
    expect(given).toContain('if (!IsQuestion(Function) && !IsWrittenOut(Function) && !IsBeforeAnyWar(Function) && bRunning && bLookSeen && TheaterSpeed::BargainsAhead() && TheaterSpeed::RulesMemo())\n\t{\n\t\tJob->bLook = true;\n\t\tbLookSeen = false;\n\t}');
    expect(count(session, 'Job->bLook = true;')).toBe(1);
    // (above bDone, which is set last: only the page asked ahead, tc.Speed.PressAside, stands between them)
    expect(session).toMatch(/\tbool bLook = false;\n\t\/\*\* \(tc\.Speed\.PressAside\)[^\n]*\*\/\n\tTArray<FAskedAhead> Ahead;\n\tstd::atomic<bool> bDone\{ false \};/);
    // (the order given at once, the step player's and a picture run's, asks nothing ahead: it is all one thread there)
    const atOnce = between(order, 'Deliver(true);', 'RulesMemo.Reset(); // (an order: nothing asked before it holds');
    expect(atOnce).not.toContain('bLook');
    expect(atOnce).not.toContain('bargainsLook');
    // (on the thread: the last thing asked, of the rules alone, before the answer is said to be in)
    const thread = between(order, 'AsideRun = AsyncThread(', '8 * 1024 * 1024);');
    const asked = 'if (Job->bLook)\n\t\t\t{\n\t\t\t\tAsk(TEXT("bargainsLook"), TEXT("[]"));';
    expect(count(thread, asked)).toBe(1);
    expect(thread.indexOf('Ask(TEXT("province"), RegionArgs(Next.Selected));')).toBeLessThan(thread.indexOf(asked));
    expect(thread.indexOf(asked)).toBeLessThan(thread.indexOf('Job->bDone.store(true, std::memory_order_release);'));
    for (const never of ['bLookSeen', 'RulesMemo', 'TheaterSpeed::']) {
      expect(thread, never).not.toContain(never);
    }
    // (kept with the hand's answers once the order has forgotten the old ones: it is one of the questions)
    expect(between(session, 'static const TSet<FString> Questions = {', '};')).toContain('TEXT("bargainsLook")');
    expect(settle.indexOf('RulesMemo.Reset(); // (the order changed the war; what was asked ahead after it holds)')).toBeLessThan(settle.indexOf('RulesMemo.Add(Kept.Function + TEXT("|") + Kept.Arguments, MoveTemp(Kept.Json));'));
    expect(settle).toContain('Speed: the bargains\' look was asked ahead with %s, in %.1f ms on the rules\' own thread (tc.Speed.BargainsAhead)');
    // (and the map finds it by the very key it is kept under)
    expect(look).toContain('const FString Key = TheaterSpeed::RulesMemo() ? FString(TEXT("bargainsLook|[]")) : FString();');
    expect(look).toContain('if (const FString* Known = Key.IsEmpty() ? nullptr : RulesMemo.Find(Key))');
  });

  it('with a month ended at once: asked inside the press\'s own frame, after the month\'s picture is taken', () => {
    const asked = 'if (bLookSeen && bRunning && TheaterSpeed::BargainsAhead() && TheaterSpeed::RulesMemo())';
    expect(count(month, asked)).toBe(1);
    expect(month.indexOf('TakeView(Object);')).toBeLessThan(month.indexOf(asked));
    expect(month.indexOf(asked)).toBeLessThan(month.indexOf('return Out;'));
    const inside = between(month, asked, 'return Out;');
    expect(inside).toContain('const bool bLooked = BargainsLook(Look);\n\t\tbLookSeen = false;');
    expect(inside).toContain('Speed: the bargains\' look was asked ahead with endMonth, in %.1f ms of the press\'s own frame (tc.Speed.BargainsAhead)');
    // (the month given to the rules' thread, tc.Speed.MonthAside, goes by Order and is asked there)
    expect(of('EndMonthAside')).toContain('Order(TEXT("endMonth"), TEXT("[]"), true,');
  });

  it('is asked once an order, as before: ahead only where the map has read the look since the last one asked ahead', () => {
    expect(sessionHead).toContain('\tbool bLookSeen = false;');
    // (the map's own asking says so, once it knows a war is being played, whether the answer was kept or not)
    expect(count(look, 'bLookSeen = true;')).toBe(1);
    expect(look.indexOf('if (!bRunning)\n\t{\n\t\treturn false;\n\t}')).toBeLessThan(look.indexOf('bLookSeen = true;'));
    expect(look.indexOf('bLookSeen = true;')).toBeLessThan(look.indexOf('RulesMemo.Find(Key)'));
    // (nothing else sets it, and each asking ahead clears it)
    expect(count(session + calls + layer, 'bLookSeen = true;')).toBe(1);
    expect(count(session + calls + layer, 'bLookSeen = false;')).toBe(2);
    // (the map does not ask while an order is being answered: the look kept with the answer is read in the frame after)
    const shown = between(layer, 'void ShowOnMap(ACampaignPlayerController* Player)', 'const FTCHARToUTF8 Bytes(*Json);');
    expect(shown.indexOf('if (Session && Session->IsAnswering())')).toBeLessThan(shown.indexOf('Session->BargainsLook(Json)'));
  });
});

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const saved = (): string => (TC().save() as { text: string }).text;
const lookNow = (): string => JSON.stringify(TC().bargainsLook());

/** A grand campaign with this country at the table, at its first month of orders, with the bargains and the legions on. */
function playing(nat: string, seed = 1): Game {
  const g = startOpen(createGame(seed, nat));
  if (stopOf(g) !== 1) setStop(g, 1, true);
  startBargains(g);
  startLegions(g);
  let guard = 0;
  while (!humanUp(g) && guard++ < 200) stepAI(g);
  beginHuman(g);
  return g;
}

interface Corps { id: number; region: number; nat: string; canOrder?: boolean }
interface Reach { regions?: { id: number; attack?: boolean; war?: string }[] }
/** What the hand asks of the rules after an order (FCampaignSession::Order's thread, the controller's RefreshOrders). */
function handAsks(view: { human: string; corps: Corps[] }): void {
  const own = view.corps.filter((c) => c.nat === view.human && c.canOrder !== false).slice(0, 6);
  for (const c of own) {
    TC().stands(c.region);
    TC().reach([c.id]);
    TC().province(c.region);
  }
}

describe('in the rules, the look asked straight after an order is the look asked later', () => {
  for (const nat of ['UK', 'SWE']) {
    it(`${nat}: after a month's end, before or after the hand's questions, and asking changes nothing`, () => {
      const text = saveGame(playing(nat));
      // Ahead: the month, the look at once, then what the hand asks, then the look as the map would ask it.
      TC().load(text);
      const first = TC().endMonth() as { view: { human: string; corps: Corps[] } };
      const after = saved();
      const ahead = lookNow();
      expect(JSON.parse(ahead).on).toBe(true);
      expect(saved()).toBe(after);
      handAsks(first.view);
      expect(lookNow()).toBe(ahead);
      expect(saved()).toBe(after);
      // As before: the same month from the same war, the hand's questions first, the look after them.
      TC().load(text);
      const second = TC().endMonth() as { view: { human: string; corps: Corps[] } };
      expect(saved()).toBe(after);
      handAsks(second.view);
      expect(lookNow()).toBe(ahead);
      expect(saved()).toBe(after);
    }, 120000);
  }

  it('after a march: the same, with the army marched', () => {
    const text = saveGame(playing('UK'));
    TC().load(text);
    const view = TC().view() as { human: string; corps: Corps[] };
    // (an army of his that can walk to friendly ground: the first that has somewhere to go)
    let marched: { id: number; to: number } | null = null;
    for (const c of view.corps.filter((u) => u.nat === view.human && u.canOrder !== false)) {
      const reach = TC().reach([c.id]) as Reach | null;
      const to = reach?.regions?.find((r) => !r.attack && !r.war && r.id !== c.region);
      if (to) { marched = { id: c.id, to: to.id }; break; }
    }
    expect(marched).not.toBeNull();
    const before = lookNow();
    TC().load(text);
    const moved = TC().move([marched!.id], marched!.to) as { view?: { human: string; corps: Corps[] } };
    const after = saved();
    expect(after).not.toBe(text);
    const ahead = lookNow();
    expect(saved()).toBe(after);
    handAsks(moved.view ?? (TC().view() as { human: string; corps: Corps[] }));
    expect(lookNow()).toBe(ahead);
    TC().load(text);
    TC().move([marched!.id], marched!.to);
    expect(saved()).toBe(after);
    handAsks(TC().view() as { human: string; corps: Corps[] });
    expect(lookNow()).toBe(ahead);
    expect(saved()).toBe(after);
    expect(typeof before).toBe('string');
  }, 120000);
});

describe('the trade lanes laid again: the ground and the sections timed apart, the same mesh', () => {
  const strip = between(layer, 'void AddStrip(FMeshBuild& Build, const Bargains::FStrip& Strip, double Lift, const FColor& OuterInk, const FColor& InnerInk)', '\n\t\t}\n');
  const points = between(layer, 'void StandPoints(FMeshBuild& Build, const ACampaignMapActor& Map, int32 From, int32 To)', '\n\t\t}\n');
  const faces = between(layer, 'void Faces(FMeshBuild& Build)', '\n\t\t}\n');
  const stand = between(layer, 'double Stand(FMeshBuild& Build, const ACampaignMapActor& Map)', '\n\t\t}\n');
  const make = between(layer, 'void MakeSection(FState& S, const FMeshBuild& Build, UProceduralMeshComponent* Mesh, int32 Section)', '\n\t\t}\n');
  const commit = between(layer, 'void Commit(FState& S, const ACampaignMapActor& Map, UProceduralMeshComponent* Mesh, int32 Section)', '\n\t\t}\n');

  it('a strip lays its points in the old order, outer then inner, by their place on the map and their lift', () => {
    expect(strip).toContain('Run.First = Build.Vertices.Num();\n\t\t\tRun.Pairs = static_cast<int32>(Count);');
    expect(strip).toContain('Build.Add(FVector(Strip.Outer[K].X, Strip.Outer[K].Y, Lift), OuterInk);\n\t\t\t\tBuild.Add(FVector(Strip.Inner[K].X, Strip.Inner[K].Y, Lift), InnerInk);');
    expect(strip).not.toContain('SurfacePointOver');
    expect(strip).not.toContain('Face(');
  });

  it('every point is put on the ground by the old question, once, and the triangles made strip by strip as before', () => {
    // (one place in the file asks the ground, for a laying at once and for one over frames alike)
    expect(count(layer, 'SurfacePointOver(')).toBe(1);
    expect(points).toContain('for (int32 Each = From; Each < To; ++Each)');
    expect(points).toContain('const FVector Flat = Build.Vertices[Each];\n\t\t\t\tBuild.Vertices[Each] = Map.SurfacePointOver(Flat.X, Flat.Y, Flat.Z);');
    expect(stand).toContain('THEATER_SPEED_SCOPE(BargainGround);');
    expect(stand).toContain('for (const FMeshBuild::FRun& Run : Build.Runs)\n\t\t\t\t{\n\t\t\t\t\tStandPoints(Build, Map, Run.First, Run.First + 2 * Run.Pairs);');
    // (the pair before and this pair: the two triangles AddStrip made as it came to each pair)
    expect(faces).toContain('const int32 LastOuter = Run.First + 2 * (Pair - 1), LastInner = LastOuter + 1, Outer = LastOuter + 2, Inner = LastOuter + 3;\n\t\t\t\t\tBuild.Face(LastOuter, LastInner, Outer);\n\t\t\t\t\tBuild.Face(LastInner, Outer, Inner);');
    expect(faces).toContain('Build.Runs.Reset();');
    expect(stand.indexOf('StandPoints(')).toBeLessThan(stand.indexOf('Faces(Build);'));
    expect(between(layer, 'struct FMeshBuild', 'int32 Add(')).toContain('Runs.Reset();');
  });

  it('a section stands its points before it asks whether there is anything to make, and its making is timed', () => {
    expect(commit.indexOf('Stand(S.Build, Map);')).toBeGreaterThan(-1);
    expect(commit.indexOf('Stand(S.Build, Map);')).toBeLessThan(commit.indexOf('if (S.Build.Triangles.Num() == 0)'));
    expect(commit.indexOf('if (S.Build.Triangles.Num() == 0)')).toBeLessThan(commit.indexOf('MakeSection(S, S.Build, Mesh, Section);'));
    expect(make.indexOf('THEATER_SPEED_SCOPE(BargainSections);')).toBeGreaterThan(-1);
    expect(make.indexOf('THEATER_SPEED_SCOPE(BargainSections);')).toBeLessThan(make.indexOf('Mesh->CreateMeshSection(Section, Build.Vertices, Build.Triangles, Build.Normals, Build.UVs, Build.Colors, Build.Tangents, false);'));
    expect(count(layer, 'Stand(S.Build, Map);')).toBe(1);
    expect(count(layer, 'CreateMeshSection(')).toBe(1);
    // (the three sections, each built from nothing and committed, in the old order)
    for (const section of ['Commit(S, *Map, Mesh, 0);', 'Commit(S, *Map, Mesh, 1);', 'Commit(S, *Map, Mesh, 2);']) {
      expect(count(layer, section)).toBe(1);
    }
    expect(count(layer, 'AddStrip(Build, ')).toBe(4);
    expect(layer).not.toContain('AddStrip(S.Build, ');
  });

  it('the old strip by strip making and the new one give the same points and triangles', () => {
    // The two ways, written out here as the C++ has them, over strips of every length (none, one pair, many).
    type P = [number, number, number];
    const ground = (x: number, y: number, lift: number): P => [x * 2 + 1, 7 - y * 3, Math.sin(x * 12.9898 + y * 78.233) * 40 + lift];
    const face = (v: P[], tri: number[], a: number, b: number, c: number): void => {
      const up = (v[b][0] - v[c][0]) * (v[a][1] - v[c][1]) - (v[b][1] - v[c][1]) * (v[a][0] - v[c][0]);
      tri.push(a, up >= 0 ? b : c, up >= 0 ? c : b);
    };
    let seed = 7;
    const rnd = (): number => { seed = (seed * 1103515245 + 12345) & 0x7fffffff; return seed / 0x7fffffff; };
    const strips: { outer: [number, number][]; inner: [number, number][]; lift: number }[] = [];
    for (const n of [0, 1, 2, 3, 9, 1, 0, 40, 2]) {
      const outer: [number, number][] = [], inner: [number, number][] = [];
      for (let k = 0; k < n; k++) { outer.push([rnd() * 100, rnd() * 60]); inner.push([rnd() * 100, rnd() * 60]); }
      if (n === 9) inner.pop(); // (the shorter side rules, as FMath::Min(Outer, Inner))
      strips.push({ outer, inner, lift: 0.2 + rnd() });
    }
    const oldV: P[] = [], oldT: number[] = [];
    for (const s of strips) {
      let lastOuter = -1, lastInner = -1;
      for (let k = 0; k < Math.min(s.outer.length, s.inner.length); k++) {
        const o = oldV.push(ground(s.outer[k][0], s.outer[k][1], s.lift)) - 1;
        const i = oldV.push(ground(s.inner[k][0], s.inner[k][1], s.lift)) - 1;
        if (lastOuter !== -1) { face(oldV, oldT, lastOuter, lastInner, o); face(oldV, oldT, lastInner, o, i); }
        lastOuter = o; lastInner = i;
      }
    }
    const newV: P[] = [], newT: number[] = [], runs: { first: number; pairs: number }[] = [];
    for (const s of strips) {
      const n = Math.min(s.outer.length, s.inner.length);
      if (n === 0) continue;
      runs.push({ first: newV.length, pairs: n });
      for (let k = 0; k < n; k++) { newV.push([s.outer[k][0], s.outer[k][1], s.lift]); newV.push([s.inner[k][0], s.inner[k][1], s.lift]); }
    }
    for (const r of runs) for (let e = r.first; e < r.first + 2 * r.pairs; e++) newV[e] = ground(newV[e][0], newV[e][1], newV[e][2]);
    for (const r of runs) {
      for (let pair = 1; pair < r.pairs; pair++) {
        const lastOuter = r.first + 2 * (pair - 1), lastInner = lastOuter + 1, o = lastOuter + 2, i = lastOuter + 3;
        face(newV, newT, lastOuter, lastInner, o); face(newV, newT, lastInner, o, i);
      }
    }
    expect(newV).toEqual(oldV);
    expect(newT).toEqual(oldT);
    expect(oldT.length).toBe(3 * 2 * (1 + 2 + 7 + 39 + 1));
  });
});
