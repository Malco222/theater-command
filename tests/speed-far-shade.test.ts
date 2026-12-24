// tc.Speed.FarShade (the 3D game's land battles): a far vehicle's shadow thrown by a coarse copy of her far piece.
// Past 140 m a vehicle is drawn as instances of her model's far pieces, which have one level of detail (5,000 to 8,000
// triangles a hull), and the engine draws a part that moved into its shadow pages again, whole, every frame. On the
// warm Mac of 24 December 2026 shadows cost 4.3 ms a frame in Vinnitsa's high view while the tanks drove and under 0.6
// while the same tanks stood. The switch ships OFF until the Mac has timed it and pictured it; held here: off by
// default, nothing but one read of the switch a frame while it is off, the copy never drawn and the piece drawn as
// ever, and the piece's own shadow wherever a copy is not ready or not made. What the copies' shadows look like is
// held by Tools/far_shade/run.sh on every model (three known shapes, and each far piece's shadow from twelve suns).
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { existsSync, readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const source = 'unreal/TheaterCommand/Source/TheaterCommand';
const speed = readFileSync(`${source}/Campaign/TheaterSpeed.cpp`, 'utf8');
const crowd = readFileSync(`${source}/Battle/LandCrowd.cpp`, 'utf8');
const shape = readFileSync(`${source}/Battle/FarShade.h`, 'utf8');
const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  expect(a).toBeGreaterThan(-1);
  const b = text.indexOf(to, a);
  expect(b).toBeGreaterThan(a);
  return text.slice(a, b);
};
const twins = between(crowd, 'void FLandCrowd::ShadeTwins(bool bFrame)', 'void FLandCrowd::Tell(int32 Shown)');
const take = between(crowd, 'void FLandCrowd::TakeTwin(', 'bool FLandCrowd::HeldTick(');
const held = between(crowd, 'bool FLandCrowd::HeldTick(', 'void FLandCrowd::ShadeTwins(bool bFrame)');

describe('far vehicles\' shadows by coarse copies of their pieces', () => {
  it('is off unless asked for, and knows three levels only', () => {
    expect(speed).toMatch(/CVarFarShade\(\s*TEXT\("tc\.Speed\.FarShade"\), 0,/);
    expect(speed).toContain('return Level == 1 || Level == 2 || Level == 9 ? Level : 0;');
    // (no row on the ship list and no Options switch until the Mac has timed and pictured it)
    const ship = readFileSync(`${source}/Release2Ship.cpp`, 'utf8');
    expect(ship).not.toContain('tc.Speed.FarShade');
  });

  it('does nothing while it is off and was never on but read the switch, once a frame, at the end of Draw', () => {
    expect(crowd.match(/ShadeTwins\(true\);/g)).toHaveLength(1);
    expect(crowd.match(/TheaterSpeed::FarShade\(\)/g)).toHaveLength(1);
    const first = twins.slice(0, twins.indexOf('TRACE_CPUPROFILER_EVENT_SCOPE'));
    expect(first).toContain('const int32 Level = TheaterSpeed::FarShade();\n\tif (Level == 0 && !bTwinsEver)\n\t{\n\t\treturn;\n\t}');
    const draw = between(crowd, 'void FLandCrowd::Draw(', 'void FLandCrowd::TakeTwin(');
    expect(draw.indexOf('ShadeTwins(true);')).toBeGreaterThan(draw.indexOf('Copies->SetVisibility(bWanted);'));
  });

  it('gives every copy its places every frame unless told to take turns, and never leaves one owed for good', () => {
    expect(speed).toMatch(/CVarFarShadeTurns\(\s*TEXT\("tc\.Speed\.FarShadeTurns"\), 1,/);
    expect(speed).toContain('return FMath::Clamp(CVarFarShadeTurns.GetValueOnGameThread(), 1, 4);');
    // (all in a held view, and at once for a copy just handed the shadows; a waiting copy stays marked as stale, for the
    // mark is taken off only after the turn is asked)
    expect(twins).toContain('const int32 Turns = bFrame ? TheaterSpeed::FarShadeTurns() : 1;');
    expect(twins).toContain('const bool bHerTurn = bHanded || Turns <= 1 || (TwinTurn + Order) % Turns == 0;');
    expect(twins.indexOf('if (!bHerTurn)')).toBeLessThan(twins.indexOf('Kind.bTwinStale[Piece] = false;'));
    // the rule itself, over copies that go stale every frame: each has its turn once in every round, the shares even
    for (const turns of [1, 2, 3, 4]) {
      for (const copies of [1, 2, 7, 12]) {
        const last = new Array(copies).fill(0);
        for (let frame = 1; frame <= 60; frame += 1) {
          let given = 0;
          for (let order = 0; order < copies; order += 1) {
            if ((frame + order) % turns === 0) {
              given += 1;
              last[order] = frame;
            }
            if (frame >= turns) expect(frame - last[order]).toBeLessThan(turns);
          }
          expect(given).toBeGreaterThanOrEqual(Math.floor(copies / turns));
          expect(given).toBeLessThanOrEqual(Math.ceil(copies / turns));
        }
      }
    }
  });

  it('keeps the copies to the switch while the world is paused, from the engine\'s ticker, and only then', () => {
    // (a paused world ticks no actor, so Draw is not run: a measurement's held view takes its stills paused)
    expect(crowd.match(/ShadeTwins\(false\);/g)).toHaveLength(1);
    expect(held).toContain('if (Around && Around->IsPaused())\n\t{\n\t\tShadeTwins(false);\n\t}\n\treturn true;');
    // (the ticker holds the drawer by a bare pointer: told of it once, told to forget it as the drawer goes, never copied)
    expect(crowd.match(/AddTicker\(FTickerDelegate::CreateRaw\(this, &FLandCrowd::HeldTick\), 0\.0f\)/g)).toHaveLength(1);
    const gone = between(crowd, 'FLandCrowd::~FLandCrowd()', 'UMaterialInterface* FLandCrowd::InkFor(');
    expect(gone).toContain('FTSTicker::GetCoreTicker().RemoveTicker(HeldClock);');
    const head = readFileSync(`${source}/Battle/LandCrowd.h`, 'utf8');
    expect(head).toContain('FLandCrowd(const FLandCrowd&) = delete;');
    expect(head).toContain('FLandCrowd& operator=(const FLandCrowd&) = delete;');
    // (the log's tally counts Draw's frames alone)
    expect(twins).toContain('TwinPlaces += bFrame ? Holding : 0;');
    expect(twins).toContain('TwinFrames += bFrame && bThrown ? 1 : 0;');
  });

  it('makes the copy never drawn, throwing a hidden part\'s shadow, under a name the pieces do not have', () => {
    expect(take).toContain('FName(TEXT("LandFarShade"))');
    expect(take).toContain('Thrower->SetHiddenInGame(true);');
    expect(take).toContain('Thrower->bCastHiddenShadow = true;');
    // (no shadow of its own until it is handed the piece's, with the piece's places)
    expect(take.indexOf('Thrower->SetCastShadow(false);')).toBeLessThan(take.indexOf('Thrower->RegisterComponent();'));
    expect(take).toContain('Kind.bTwinBy[Piece] = false;');
    expect(take).toContain('Kind.bTwinStale[Piece] = true;');
  });

  it('hands the shadow over only to a copy of the level wanted, and back to the piece otherwise', () => {
    expect(twins).toContain('const bool bBy = Level != 0 && Thrower && Kind.TwinLevel[Piece] == Level;');
    expect(twins).toContain('Copies->SetCastShadow(!bBy);');
    expect(twins).toContain('Thrower->SetCastShadow(bBy);');
    // (the stick over a barrel throws no shadow and has no copy)
    expect(twins).toContain('for (int32 Piece = 0; Piece < Stick; ++Piece)');
    // (a shape is made on a worker, asked once a level, and taken only if its level is still the one wanted)
    expect(twins).toContain('Async(EAsyncExecution::ThreadPool, [Filled = Asked]()');
    expect(twins).toContain('Kind.TwinAsked[Piece] != Level && !Kind.Shading[Piece].IsValid()');
    expect(twins).toContain('if (Made->Level == Level)\n\t\t\t\t{\n\t\t\t\t\tTakeTwin(Kind, Piece, *Made);');
  });

  it('gives a copy every place of its piece anew whenever one of them changed', () => {
    // (the three places a piece's place changes: an instance put, one given back, one moved)
    expect(crowd.match(/Kind\.bTwinStale\[Piece\] = true;/g)).toHaveLength(5);
    const put = between(crowd, 'void FLandCrowd::Put(', 'void FLandCrowd::Drop(');
    const drop = between(crowd, 'void FLandCrowd::Drop(', 'void FLandCrowd::Release(');
    expect(put).toContain('Kind.bTwinStale[Piece] = true;');
    expect(drop).toContain('Kind.bTwinStale[Piece] = true;');
    expect(twins).toContain('const FOne& One = Ones[static_cast<size_t>(Holder[Slot])];');
    expect(twins).toContain('const FTransform Place(One.Q[Piece], One.At[Piece], One.S[Piece]);');
    expect(twins).toContain('Thrower->RemoveInstances(Gone, true);');
    expect(twins).toContain('Thrower->MarkRenderInstancesDirty();');
  });

  it('keeps a small piece\'s own shadow, and a shape that saved little', () => {
    expect(shape).toContain('constexpr double Careful = 0.05;');
    expect(shape).toContain('constexpr size_t LeastPiece = 1200;');
    expect(shape).toContain('if ((Level != 1 && Level != 2) || Triangles.size() / 3 < LeastPiece)');
    expect(shape).toContain('OutTriangles.size() * 5 > Triangles.size() * 4');
    // (no engine in the shapes' file: the cloud test builds it with the game's own model reader)
    expect(shape).not.toMatch(/#include "(CoreMinimal|Engine|Components)/);
    expect(existsSync('unreal/TheaterCommand/Tools/far_shade/run.sh')).toBe(true);
    expect(existsSync('unreal/TheaterCommand/Tools/far_shade/far_shade_test.cpp')).toBe(true);
  });
});
