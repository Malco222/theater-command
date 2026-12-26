// tc.Speed.SunMarch (the 3D game's campaign ground; waste, 25 December 2026). A fine sheet of ground beyond Europe
// works out its thrown shadows by a march toward the sun from nine points of every cell, up to 17 steps each, and
// read the world's height at every step through the sixteen heights round it: about 160 such readings a point, three
// quarters of the sheet's painting by a profile of the game's own painter. The light's line climbs some 89 m of
// ground a step, so over sea, plains and low hills nothing on the way can stand above it.
//
// With the switch on the terrain keeps one height for each block of four by four cells of the world's heights that
// the ground there is not above, and a step whose test already fails with that height is passed over unread; a whole
// cell's nine marches are passed over at once where nothing in the box they cross can stand above the line at its
// first step. The shadows are the same only while what stands here holds: the old march is untouched when the switch
// is off; the test never falls as the height rises; a point's own height is nought or more; the sun stands above the
// map; the kept height covers every height a cell of its block can read and the most a smooth surface through them
// can overshoot; and "no bound" is answered exactly where the heights are the map's own. The bytes themselves are
// held against each other by Tools/ground_rivers/run.sh, and the kept heights against the true ones by its "tops".
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand/Source/TheaterCommand';
const tools = 'unreal/TheaterCommand/Tools/ground_rivers';
const ground = (): string => readFileSync(`${root}/Campaign/CampaignGround.cpp`, 'utf8');
const terrain = (): string => readFileSync(`${root}/Campaign/CampaignTerrain.cpp`, 'utf8');
const terrainHeader = (): string => readFileSync(`${root}/Campaign/CampaignTerrain.h`, 'utf8');
const map = (): string => readFileSync(`${root}/Campaign/CampaignMapActor.cpp`, 'utf8');

/** A source without its comment lines, each line without its indent. */
const bare = (source: string): string => source.split('\n').map((line) => line.trim()).filter((line) => line !== '' && !line.startsWith('//')).join('\n');

/** The painter's Build, whole. */
const build = (): string => {
  const source = ground();
  const from = source.indexOf('\nvoid FCampaignGround::Build(');
  expect(from).toBeGreaterThan(0);
  const till = source.indexOf('\n}\n', from);
  expect(till).toBeGreaterThan(from);
  return source.slice(from, till);
};

/** A function of the terrain's file, from the line that opens it to the first line that closes one at its own depth. */
const body = (source: string, firstLine: string, close: string): string => {
  const from = source.indexOf(firstLine);
  expect(from, firstLine).toBeGreaterThan(0);
  const till = source.indexOf(close, from);
  expect(till, firstLine).toBeGreaterThan(from);
  return source.slice(from, till);
};

describe('a fine sheet reads no height where no ground can stand in the light\'s way (tc.Speed.SunMarch)', () => {
  it('the switch is off as it comes, is read on the game\'s own thread and handed to the painter by value', () => {
    const actor = map();
    expect(actor).toMatch(/TAutoConsoleVariable<int32> CVarSunMarch\(\s*TEXT\("tc\.Speed\.SunMarch"\), 0,/);
    // (two painters, and what tc.Speed.GroundAhead made is held against: waste-ground-ahead.test.ts)
    expect(actor.match(/CVarSunMarch\./g)).toHaveLength(3);
    expect(actor.match(/CVarSunMarch\.GetValueOnGameThread\(\)/g)).toHaveLength(3);
    expect(actor).toContain('\t\tAsked.SunMarch = CVarSunMarch.GetValueOnGameThread();');
    expect(actor).toMatch(/\tPaint\.Build\(Data, Terrain, VerticalScale, CVarRiversNear\.GetValueOnGameThread\(\), CVarSunMarch\.GetValueOnGameThread\(\)\);/);
    expect(actor).toMatch(/const int32 SunMarchThen = CVarSunMarch\.GetValueOnGameThread\(\);\s*const int32 HeightsOnceThen = CVarHeightsOnce\.GetValueOnGameThread\(\);\s*Sheet->Building = TheaterSpeed::ModelAside\(Quiet, \[[^\]]*\bSunMarchThen\b[^\]]*\]\(\)/);
    expect(actor).toMatch(/Sheet->Paint\.Build\(\*Map, Sheet->Shape, Scale, RiversNearThen, SunMarchThen\);/);
    // (the painter itself reads no console variable: it runs on other threads, and is built in the cloud on stand-ins)
    expect(ground()).not.toMatch(/TAutoConsoleVariable|IConsoleManager|GetValueOn(Game|Any|Render)Thread/);
    expect(terrain()).not.toMatch(/CVarSunMarch|tc\.Speed\.SunMarch"/);
  });

  it('the switch is looked at once, only for a fine sheet beyond Europe, and what it answers from is made before the rows are shared out', () => {
    const code = bare(build());
    expect(code.match(/(?<![.\w])SunMarch\b/g)).toHaveLength(2); // (its name among Build's arguments, and the one look)
    expect(code).toContain('const bool bSunMarch = SunMarch != 0 && bFineBeyond;\nif (bSunMarch)\n{\nTerrain.ReadyMetresAtMost();\n}');
    // (made on the calling thread, before the march's rows go to many)
    const ready = code.indexOf('Terrain.ReadyMetresAtMost();');
    const shared = code.indexOf('ParallelFor(NY, [&](int32 J)', ready);
    expect(shared).toBeGreaterThan(ready);
    expect(code.slice(ready, shared)).not.toContain('ParallelFor');
    expect(code.match(/\bbSunMarch\b/g)).toHaveLength(4); // (made, the making of the kept heights, the cell's question, the march)
    expect(code.match(/MetresAtMost(Over)?\(/g)).toHaveLength(3); // (ReadyMetresAtMost, a cell's question, a step's)
  });

  it('with the switch off the old march stands to the letter', () => {
    const code = bare(build());
    expect(code).toContain([
      'const float Mine = FMath::Max(Terrain.MetresAt(From.X, From.Y), 0.0f) * Tall;',
      'for (int32 K = 1; K <= Steps; ++K)',
      '{',
      'const FVector2D Over = From + FVector2D(Step.X, Step.Y) * (K * Terrain.Cell);',
      'if (FMath::Max(Terrain.MetresAt(Over.X, Over.Y), 0.0f) * Tall - K * Drop > Mine + 0.15f)',
      '{',
      '++Dark;',
      'break;',
      '}',
      '}',
      '}',
      'Thrown[Idx] = Dark / 9.0f;',
      'continue;',
    ].join('\n'));
    // (the nine points of a cell, as they were)
    expect(code).toContain('for (int32 Sub = 0; Sub < 9; ++Sub)\n{\nconst FVector2D From = Middle + FVector2D((Sub % 3 - 1) / 3.0, (Sub / 3 - 1) / 3.0) * Terrain.Cell;\nif (bSunMarch)\n{');
  });

  it('a step is passed over only where the old test fails with a height the ground is not above, and is read and tested as ever where it does not', () => {
    const code = bare(build());
    expect(code).toContain([
      'if (bSunMarch)',
      '{',
      'bool bMineRead = false;',
      'float MineLate = 0.0f;',
      'for (int32 K = 1; K <= Steps; ++K)',
      '{',
      'const FVector2D Over = From + FVector2D(Step.X, Step.Y) * (K * Terrain.Cell);',
      // (the old test's left side, word for word, with the kept height for the read one)
      'const float AtMost = FMath::Max(Terrain.MetresAtMost(Over.X, Over.Y), 0.0f) * Tall - K * Drop;',
      // (a point's own height is nought or more: failing against 0.15f alone is failing for any point)
      'if (!(AtMost > 0.15f))',
      '{',
      'continue;',
      '}',
      'if (!bMineRead)',
      '{',
      // (the point's own height, as the old march reads it, once a step could matter)
      'MineLate = FMath::Max(Terrain.MetresAt(From.X, From.Y), 0.0f) * Tall;',
      'bMineRead = true;',
      '}',
      'if (!(AtMost > MineLate + 0.15f))',
      '{',
      'continue;',
      '}',
      // (the old test itself)
      'if (FMath::Max(Terrain.MetresAt(Over.X, Over.Y), 0.0f) * Tall - K * Drop > MineLate + 0.15f)',
      '{',
      '++Dark;',
      'break;',
      '}',
      '}',
      'continue;',
      '}',
      'const float Mine = FMath::Max(Terrain.MetresAt(From.X, From.Y), 0.0f) * Tall;',
    ].join('\n'));
    // (the point's own height is nought or more because it is held there, in both marches)
    expect(code.match(/FMath::Max\(Terrain\.MetresAt\(From\.X, From\.Y\), 0\.0f\) \* Tall;/g)).toHaveLength(2);
  });

  it('a cell\'s nine marches are passed over together only where nothing in the box they cross stands above the line at its first step', () => {
    const code = bare(build());
    // (the sun stands above the map, so the light's line climbs with every step and the first step is its lowest)
    const sun = /const FVector3f ToSun = FVector3f\((-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f\)\.GetSafeNormal\(\);/.exec(code);
    expect(sun).not.toBeNull();
    expect(Number(sun![3])).toBeGreaterThan(0);
    expect(code).toContain('const float Drop = ToSun.Z / Flat.Size() * Step.Size() * static_cast<float>(Terrain.Cell);');
    expect(code).toContain('const float Tall = 0.014f;');
    // (the box: the nine points lie a third of a cell from the middle, the steps run from the first to the last)
    expect(code).toContain([
      'const double MarchFirst = Terrain.Cell, MarchLast = Steps * Terrain.Cell, MarchSlack = Terrain.Cell / 3.0 + 1.0 / 64.0;',
      'const FVector2D MarchLow(FMath::Min(Step.X * MarchFirst, Step.X * MarchLast) - MarchSlack, FMath::Min(Step.Y * MarchFirst, Step.Y * MarchLast) - MarchSlack);',
      'const FVector2D MarchHigh(FMath::Max(Step.X * MarchFirst, Step.X * MarchLast) + MarchSlack, FMath::Max(Step.Y * MarchFirst, Step.Y * MarchLast) + MarchSlack);',
    ].join('\n'));
    expect(code).toContain([
      'const FVector2D Middle = Terrain.PointAt(I, J);',
      'int32 Dark = 0;',
      'if (bSunMarch && !(FMath::Max(Terrain.MetresAtMostOver(Middle.X + MarchLow.X, Middle.Y + MarchLow.Y, Middle.X + MarchHigh.X, Middle.Y + MarchHigh.Y), 0.0f) * Tall - 1 * Drop > 0.15f))',
      '{',
      'Thrown[Idx] = Dark / 9.0f;',
      'continue;',
      '}',
      'for (int32 Sub = 0; Sub < 9; ++Sub)',
    ].join('\n'));
  });

  it('the kept height covers every height a cell of its block can read, and the most a smooth surface through them overshoots', () => {
    const source = terrain();
    const made = bare(body(source, '\tconst FWorldTops& WorldTops()\n', '\n\t}\n'));
    // (made once by whoever asks first, with nothing inside the making that hands work to other threads)
    expect(made).toContain('static const FWorldTops Made = []()');
    expect(made).not.toMatch(/ParallelFor|bLooked/);
    expect(bare(source)).toContain('const int32 WorldTopSide = 4;\nconst double WorldTopSlack = 4.0;');
    // (a cell reads the rows and columns from one before it to two after: rows held inside the file, columns round the world)
    expect(made).toContain('const int32 RowFrom = FMath::Max(BlockY * WorldTopSide - 1, 0);');
    expect(made).toContain('const int32 RowTo = FMath::Min(BlockY * WorldTopSide + WorldTopSide - 1 + 2, WorldHigh - 1);');
    expect(made).toContain('for (int32 Column = BlockX * WorldTopSide - 1; Column <= BlockX * WorldTopSide + WorldTopSide - 1 + 2; ++Column)');
    expect(made).toContain('const int32 Height = Heights[((Column % WorldWide) + WorldWide) % WorldWide];');
    // (the blocks cover a world whose sides do not divide by the block's side)
    expect(made).toContain('Fresh.Wide = (WorldWide + WorldTopSide - 1) / WorldTopSide;');
    expect(made).toContain('Fresh.High = (WorldHigh + WorldTopSide - 1) / WorldTopSide;');
    // (the overshoot: 1/8 + 1/8 + 1/32 of the spread; nought where nothing is above the sea; the slack; rounded up)
    expect(1 / 8 + 1 / 8 + 2 / 64).toBe(0.28125);
    expect(made).toContain('const double Top = (Most > 0 ? Most + 0.28125 * (Most - Least) : 0.0) + WorldTopSlack;');
    expect(made).toContain('Fresh.Tops[BlockY * Fresh.Wide + BlockX] = Top >= WorldTopNone ? WorldTopNone : static_cast<int16>(FMath::CeilToInt32(Top));');
    // (the surface is the Catmull-Rom curve the bound was worked out for, kept the same side of the sea as the flat reading)
    const read = bare(body(source, '\tfloat WorldMetresAt(double X, double Y)\n', '\n\t}\n'));
    expect(read).toContain('return B + 0.5f * T * (C - A + T * (2.0f * A - 5.0f * B + 4.0f * C - D + T * (3.0f * (B - C) + D - A)));');
    expect(read).toContain('return (Flat > 0.0f) == (Smooth > 0.0f) ? Smooth : Flat;');
    expect(read).toContain('const int16* Row = WorldHeights.GetData() + FMath::Clamp(Y0 + J - 1, 0, WorldHigh - 1) * WorldWide;');
    expect(read).toContain('Taps[I] = static_cast<float>(Row[(((X0 + I - 1) % WorldWide) + WorldWide) % WorldWide]);');
  });

  it('a place\'s block is found from its cell exactly as the reading finds the cell', () => {
    const source = terrain();
    const read = bare(body(source, '\tfloat WorldMetresAt(double X, double Y)\n', '\n\t}\n'));
    const most = bare(body(source, '\tfloat WorldMetresAtMost(double X, double Y)\n', '\n\t}\n'));
    const cell = [
      'const double Gx = X / WorldStep, Gy = FMath::Clamp(Y / WorldStep, 0.0, static_cast<double>(WorldHigh - 1));',
      'const int32 X0 = FMath::FloorToInt32(Gx), Y0 = FMath::Min(FMath::FloorToInt32(Gy), WorldHigh - 2);',
    ].join('\n');
    expect(read).toContain(cell);
    expect(most).toContain(cell);
    // (the column wrapped first and divided after)
    expect(most).toContain('int32 Column = X0 % WorldWide;\nif (Column < 0)\n{\nColumn += WorldWide;\n}\nconst int16 Top = Kept.Tops[(Y0 / WorldTopSide) * Kept.Wide + Column / WorldTopSide];');
    expect(most).toContain('return Top == WorldTopNone ? TNumericLimits<float>::Max() : static_cast<float>(Top);');
    // (a box: the cells of its two corners found the same way, and every block from the one to the other)
    const over = bare(body(source, '\tfloat WorldMetresAtMostOver(double MinX, double MinY, double MaxX, double MaxY)\n', '\n\t}\n'));
    expect(over).toContain('const int32 FirstX = FMath::FloorToInt32(MinX / WorldStep), LastX = FMath::FloorToInt32(MaxX / WorldStep);');
    expect(over).toContain('const int32 FirstY = FMath::Min(FMath::FloorToInt32(FMath::Clamp(MinY / WorldStep, 0.0, static_cast<double>(WorldHigh - 1))), WorldHigh - 2);');
    expect(over).toContain('const int32 LastY = FMath::Min(FMath::FloorToInt32(FMath::Clamp(MaxY / WorldStep, 0.0, static_cast<double>(WorldHigh - 1))), WorldHigh - 2);');
    expect(over).toContain('if (Kept.Wide <= 0 || LastX < FirstX || LastY < FirstY || LastX - FirstX >= WorldWide)\n{\nreturn TNumericLimits<float>::Max();');
    expect(over).toContain('for (int32 BlockY = FirstY / WorldTopSide; BlockY <= LastY / WorldTopSide; ++BlockY)\n{\nTop = FMath::Max(Top, Kept.Tops[BlockY * Kept.Wide + BlockX]);\n}');
    expect(over).toContain('CellX += FMath::Min(WorldTopSide - Column % WorldTopSide, WorldWide - Column);');
  });

  it('no bound is answered wherever the heights are the map\'s own, by the reading\'s own test', () => {
    const source = bare(terrain());
    const world = 'if (WorldShiftX >= 0.0 && (ElevationWidth <= 1 || X < 0.0 || Y < 0.0 || X > ElevationWidth - 1 || Y > ElevationHeight - 1))';
    // (the reading's test, and the kept height's: the same words)
    expect(source).toContain(`float FCampaignTerrain::MetresAt(double X, double Y) const\n{\n${world}\n{\nreturn WorldMetresAt(X + WorldShiftX, Y);\n}`);
    expect(source).toContain(`float FCampaignTerrain::MetresAtMost(double X, double Y) const\n{\n${world}\n{\nreturn WorldMetresAtMost(X + WorldShiftX, Y);\n}\nreturn TNumericLimits<float>::Max();`);
    // (a box: only where every place of it passes that test, which is the test asked of the box's own edges)
    expect(source).toContain([
      'float FCampaignTerrain::MetresAtMostOver(double MinX, double MinY, double MaxX, double MaxY) const',
      '{',
      'if (WorldShiftX >= 0.0 && (ElevationWidth <= 1 || MaxX < 0.0 || MaxY < 0.0 || MinX > ElevationWidth - 1 || MinY > ElevationHeight - 1))',
      '{',
      'return WorldMetresAtMostOver(MinX + WorldShiftX, MinY, MaxX + WorldShiftX, MaxY);',
      '}',
      'return TNumericLimits<float>::Max();',
    ].join('\n'));
    // (made only where this terrain reads the world's heights and they are there)
    expect(source).toContain('void FCampaignTerrain::ReadyMetresAtMost() const\n{\nif (WorldShiftX >= 0.0 && WorldWide > 1)\n{\nWorldTops();\n}\n}');
    for (const name of ['float MetresAtMost(double X, double Y) const;', 'float MetresAtMostOver(double MinX, double MinY, double MaxX, double MaxY) const;', 'void ReadyMetresAtMost() const;']) {
      expect(terrainHeader(), name).toContain(`\t${name}\n`);
    }
  });

  it('the proof holds the kept heights against the true ones, and the painter with this switch alone, with the rivers\' alone, and with both', () => {
    const proof = readFileSync(`${tools}/rivers_proof.cpp`, 'utf8');
    expect(proof).toContain('TOPS HOLD');
    expect(proof).toContain('TOPS FAIL');
    expect(proof).toMatch(/Ground\.Build\(Data, Shape, 1\.0f, Switches & 1, \(Switches >> 1\) & 1\);/);
    const run = readFileSync(`${tools}/run.sh`, 'utf8');
    expect(run).toContain('build "$AFTER" after "-DPROOF_HAS_SWITCH -DPROOF_HAS_SUN -DPROOF_HAS_HEIGHTS" || exit 1');
    expect(run).toMatch(/"\$OUT\/after" "\$AFTER" 0 tops -TheaterWorld -TheaterFar > \/dev\/null 2> "\$OUT\/tops\.txt" && grep -q "\^TOPS HOLD" "\$OUT\/tops\.txt"/);
    expect(run).toContain('for Switch in 7 0; do');
    expect(run).toContain('for Switch in 1 2 4; do');
  });
});
