// tc.Speed.LanesSpread (the 3D game's campaign map; 25 December 2026, from the Mac's logs of 23 and 24 December): the
// bargains' trade lanes and border tints are laid again on each 8.5% of the eye's height, and that took 13 to 26 ms
// of the one frame, at every such step of a zoom. With the switch the shapes are worked out in the frame that asks,
// their points are put on the ground over the frames that follow, so many ms a frame, and the three sections are made
// together once all stand. Held here: 0 as it comes, and at 0 the laying is the old one; which layings may go over
// frames and which never do; that a laying under way is finished or dropped before anything else lays the mesh; and,
// written out as the C++ has it, that a laying over frames ends in the very points, triangles and sections of a laying
// at once, whatever the frames' ms, moves on in every frame, and makes nothing before all points stand.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const source = 'unreal/TheaterCommand/Source/TheaterCommand';
const layer: string = readFileSync(`${source}/Campaign/BargainLayer.cpp`, 'utf8');
const speed: string = readFileSync(`${source}/Campaign/TheaterSpeed.cpp`, 'utf8');
const speedHead: string = readFileSync(`${source}/Campaign/TheaterSpeed.h`, 'utf8');
const count = (text: string, piece: string): number => text.split(piece).length - 1;
const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  expect(a, from).toBeGreaterThan(-1);
  const b = text.indexOf(to, a);
  expect(b, from).toBeGreaterThan(a);
  return text.slice(a, b);
};
const body = (signature: string): string => between(layer, signature, '\n\t\t}\n');
const begin = body('bool BeginSpread(FState& S, ACampaignMapActor* Map, double Eye)');
const step = body('void StepSpread(FState& S, ACampaignMapActor* Map, double Budget)');
const meshes = body('void LayMeshes(FState& S, ACampaignMapActor* Map, double Eye)');
const tintsAgain = body('void LayTintsAgain(FState& S, ACampaignMapActor* Map)');

describe('tc.Speed.LanesSpread: off as it comes, and off the old laying', () => {
  it('is 0 until the Mac has timed it, a number of ms read on the game thread', () => {
    expect(speed).toContain('TAutoConsoleVariable<float> CVarLanesSpread(\n\t\tTEXT("tc.Speed.LanesSpread"), 0.0f,');
    expect(speed).toContain('double LanesSpread()\n\t{\n\t\treturn FMath::Clamp(static_cast<double>(CVarLanesSpread.GetValueOnGameThread()), 0.0, 1000.0);\n\t}');
    expect(speedHead).toContain('double LanesSpread(); // (tc.Speed.LanesSpread)');
    expect(speedHead).toContain(' *   tc.Speed.LanesSpread  0 (default, until the Mac has timed it;');
    // (read in three places of the layer: whether a laying may go over frames, a frame's ms, and the log's line)
    expect(count(layer, 'TheaterSpeed::LanesSpread()')).toBe(3);
  });

  it('with the switch at 0 the eye\'s step lays the ribbons at once, by the function that always did', () => {
    // (nothing done and false before anything is touched: the switch, a run that only takes pictures, no mesh yet, nothing to draw)
    const refusal = 'if (TheaterSpeed::LanesSpread() <= 0.0 || TheaterSpeed::PictureRun() || !Map || !bAny || S.MeshMap.Get() != Map || !S.Mesh.IsValid())\n\t\t\t{\n\t\t\t\treturn false;\n\t\t\t}';
    expect(begin).toContain(refusal);
    for (const touched of ['THEATER_SPEED_SCOPE(', 'DropSpread(', 'S.LaidAt = ', 'FillTints(', 'ShapeLanes(', 'S.Spread.bOn = true']) {
      expect(begin.indexOf(touched), touched).toBeGreaterThan(begin.indexOf(refusal));
    }
    // (the tick: only the zoom's own re-lay asks, and falls back to LayMeshes)
    expect(layer).toContain('else if (!S.Spread.bOn && Bargains::Relay(S.LaidAt, S.Eye))');
    expect(layer).toMatch(/if \(!BeginSpread\(S, Map, S\.Eye\)\)\s*\{\s*LayMeshes\(S, Map, S\.Eye\);\s*\}\s*\}\s*StepSpread\(S, Map, TheaterSpeed::LanesSpread\(\) \* 0\.001\);/);
    expect(count(layer, 'BeginSpread(S, ')).toBe(1);
    // (and a step with no laying under way does nothing at all)
    expect(step).toMatch(/^[^\n]*\n\t\t\{\n\t\t\tFState::FSpread& Laying = S\.Spread;\n\t\t\tif \(!Laying\.bOn\)\n\t\t\t\{\n\t\t\t\treturn;\n\t\t\t\}/);
    expect(between(layer, 'struct FSpread', '};')).toContain('bool bOn = false;');
  });

  it('the laying at once is the old one: the same shapes, strips and sections in the old order', () => {
    expect(body('void LayTints(FState& S, ACampaignMapActor* Map, UProceduralMeshComponent* Mesh, double Pixel)'))
      .toMatch(/\{\s*FillTints\(S, Map, Pixel, S\.Build\);\s*Commit\(S, \*Map, Mesh, 0\);$/);
    expect(body('void LayLanes(FState& S, ACampaignMapActor* Map, UProceduralMeshComponent* Mesh, double Pixel)'))
      .toMatch(/\{\s*ShapeLanes\(S, Map, Pixel\);\s*FillCasings\(S, S\.Build\);\s*Commit\(S, \*Map, Mesh, 1\);\s*FillDashes\(S, Pixel, S\.Build\);\s*Commit\(S, \*Map, Mesh, 2\);$/);
    expect(meshes).toMatch(/Mesh->ClearAllMeshSections\(\);\s*LayTints\(S, Map, Mesh, Pixel\);\s*LayLanes\(S, Map, Mesh, Pixel\);/);
    // (each filler begins from nothing, as each section's build always did)
    for (const filler of ['void FillTints(FState& S, ACampaignMapActor* Map, double Pixel, FMeshBuild& Build)', 'void FillCasings(FState& S, FMeshBuild& Build)', 'void FillDashes(FState& S, double Pixel, FMeshBuild& Build)']) {
      expect(count(body(filler), 'Build.Reset();'), filler).toBe(1);
    }
  });
});

describe('a laying over frames', () => {
  it('works the shapes out in the frame that asks, in the order of a laying at once, one build a section', () => {
    const order = ['FillTints(S, Map, Pixel, S.Spread.Builds[0]);', 'ShapeLanes(S, Map, Pixel);', 'FillCasings(S, S.Spread.Builds[1]);', 'FillDashes(S, Pixel, S.Spread.Builds[2]);', 'S.Spread.bOn = true;'];
    let at = -1;
    for (const piece of order) {
      expect(begin.indexOf(piece), piece).toBeGreaterThan(at);
      at = begin.indexOf(piece);
    }
    expect(begin).toContain('const double Pixel = Bargains::PixelOf(Eye, Map->UnitScale, 1.0, PictureTick);');
    expect(meshes).toContain('const double Pixel = Bargains::PixelOf(Eye, Map->UnitScale, 1.0, PictureTick);');
    expect(begin).not.toContain('CreateMeshSection');
    expect(begin).not.toContain('ClearAllMeshSections');
    expect(begin).not.toContain('StandPoints');
  });

  it('puts the points on the ground while the frame\'s ms last, a run of 256 at the least, and makes the sections together once all stand', () => {
    expect(step).toContain('const int32 To = FMath::Min(Laying.At + 256, Count);\n\t\t\t\t\t\tStandPoints(Build, *Map, Laying.At, To);\n\t\t\t\t\t\tLaying.At = To;\n\t\t\t\t\t\tbSpent = Budget > 0.0 && FPlatformTime::Seconds() - Began >= Budget;');
    expect(step).toContain('for (; Laying.Section < 3 && !bSpent; ++Laying.Section, Laying.At = 0)');
    expect(step).toContain('while (Laying.At < Count && !bSpent)');
    const waits = 'if (Laying.Section < 3 || bSpent)\n\t\t\t{\n\t\t\t\treturn;';
    expect(step).toContain(waits);
    // (nothing of the mesh is touched before that: the ribbons laid before are shown until all points stand)
    for (const made of ['Mesh->ClearAllMeshSections();', 'Faces(Build);', 'MakeSection(S, Build, Mesh, Section);', 'Laying.bOn = false;']) {
      expect(count(step, made), made).toBe(1);
      expect(step.indexOf(made), made).toBeGreaterThan(step.indexOf(waits));
    }
    expect(step).toContain('for (int32 Section = 0; Section < 3; ++Section)');
    expect(step).toContain('if (Build.Triangles.Num() > 0)\n\t\t\t\t{\n\t\t\t\t\tMakeSection(S, Build, Mesh, Section);\n\t\t\t\t}');
    expect(step.indexOf('Mesh->ClearAllMeshSections();')).toBeLessThan(step.indexOf('for (int32 Section = 0; Section < 3; ++Section)'));
    // (timed under the old names, so the readers of the log read both ways alike)
    expect(step).toContain('THEATER_SPEED_SCOPE(BargainMeshes);');
    expect(step).toContain('THEATER_SPEED_SCOPE(BargainGround);');
  });

  it('is finished or dropped before anything else lays the mesh, and falls back to a laying at once on another map', () => {
    // (all of it laid afresh: what was under way is dropped first)
    expect(meshes.indexOf('DropSpread(S);')).toBeGreaterThan(-1);
    expect(meshes.indexOf('DropSpread(S);')).toBeLessThan(meshes.indexOf('S.LaidAt = Eye;'));
    // (the tints alone laid again: the laying under way is finished first, with no limit of ms, so the lanes stand for S.LaidAt)
    expect(tintsAgain.indexOf('StepSpread(S, Map, 0.0);')).toBeGreaterThan(-1);
    expect(tintsAgain.indexOf('StepSpread(S, Map, 0.0);')).toBeLessThan(tintsAgain.indexOf('Mesh->ClearMeshSection(0);'));
    expect(step).toContain('if (!Map || !Mesh || S.MeshMap.Get() != Map)\n\t\t\t{\n\t\t\t\tLayMeshes(S, Map, S.LaidAt);');
    // (and while one is under way the eye's next step waits for it: Relay, which moves LaidAt, is not asked)
    expect(layer).toContain('else if (!S.Spread.bOn && Bargains::Relay(S.LaidAt, S.Eye))');
    expect(count(layer, 'Bargains::Relay(')).toBe(1);
  });

  it('ends in the very points, triangles and sections of a laying at once, whatever the frames\' ms', () => {
    // The two ways written out as the C++ has them. A build is a section's points (place and lift) with its strips' runs.
    type P = [number, number, number];
    type Build = { v: P[]; runs: { first: number; pairs: number }[]; tri: number[] };
    const ground = (p: P): P => [p[0] * 2 + 1, 7 - p[1] * 3, Math.sin(p[0] * 12.9898 + p[1] * 78.233) * 40 + p[2]];
    const faces = (b: Build): void => {
      for (const r of b.runs) {
        for (let pair = 1; pair < r.pairs; pair++) {
          const lo = r.first + 2 * (pair - 1), li = lo + 1, o = lo + 2, i = lo + 3;
          for (const [a, bb, c] of [[lo, li, o], [li, o, i]]) {
            const up = (b.v[bb][0] - b.v[c][0]) * (b.v[a][1] - b.v[c][1]) - (b.v[bb][1] - b.v[c][1]) * (b.v[a][0] - b.v[c][0]);
            b.tri.push(a, up >= 0 ? bb : c, up >= 0 ? c : bb);
          }
        }
      }
      b.runs = [];
    };
    let seed = 11;
    const rnd = (): number => { seed = (seed * 1103515245 + 12345) & 0x7fffffff; return seed / 0x7fffffff; };
    const fill = (strips: number[]): Build => {
      const b: Build = { v: [], runs: [], tri: [] };
      for (const pairs of strips) {
        if (pairs === 0) continue;
        b.runs.push({ first: b.v.length, pairs });
        for (let k = 0; k < 2 * pairs; k++) b.v.push([rnd() * 100, rnd() * 60, 0.3]);
      }
      return b;
    };
    const copy = (b: Build): Build => ({ v: b.v.map((p: P): P => [p[0], p[1], p[2]]), runs: b.runs.map((r) => ({ ...r })), tri: [] });
    // (the tints: none in one case; the casings; the dashes, many short strips)
    for (const shape of [[[300, 1, 40], [200, 180], new Array(150).fill(2)], [[], [700], [2, 2, 2]], [[], [], []], [[1], [], [1, 1]]]) {
      const laid = shape.map((strips) => fill(strips as number[]));
      // at once: each section stood and made in turn, a section with no triangle not made
      const once: (Build | null)[] = laid.map(copy).map((b: Build) => {
        for (const r of b.runs) for (let e = r.first; e < r.first + 2 * r.pairs; e++) b.v[e] = ground(b.v[e]);
        faces(b);
        return b.tri.length > 0 ? b : null;
      });
      // over frames: StepSpread, with a clock that each 256 points move on by `cost`, under a frame's `budget`
      for (const [budget, cost] of [[3, 1], [3, 0.4], [1, 5], [0, 1], [2.5, 2.5]]) {
        const builds = laid.map(copy);
        const mesh: (Build | null)[] = ['before', 'before', 'before'] as unknown as (Build | null)[];
        const lay = { on: true, section: 0, at: 0, frames: 0 };
        let stoodBefore = 0;
        const points = builds.reduce((sum, b) => sum + b.v.length, 0);
        while (lay.on) {
          lay.frames += 1;
          expect(lay.frames).toBeLessThan(10000);
          let clock = 0, spent = false, stood = 0;
          for (; lay.section < 3 && !spent; lay.section += 1, lay.at = 0) {
            const b = builds[lay.section];
            while (lay.at < b.v.length && !spent) {
              const to = Math.min(lay.at + 256, b.v.length);
              for (let e = lay.at; e < to; e++) b.v[e] = ground(b.v[e]);
              stood += to - lay.at;
              lay.at = to;
              clock += cost;
              spent = budget > 0 && clock >= budget;
            }
            if (lay.at < b.v.length) break;
          }
          stoodBefore += stood;
          if (lay.section < 3 || spent) {
            // (a frame that does not finish moves on where any point is left, by 256 or by what was left of a section, and
            // leaves the mesh as it was)
            expect(stood > 0 || stoodBefore === points).toBe(true);
            expect(mesh).toEqual(['before', 'before', 'before']);
            continue;
          }
          for (let section = 0; section < 3; section++) mesh[section] = null; // ClearAllMeshSections
          for (let section = 0; section < 3; section++) {
            faces(builds[section]);
            if (builds[section].tri.length > 0) mesh[section] = builds[section];
          }
          lay.on = false;
        }
        expect(stoodBefore).toBe(points);
        expect(mesh.map((b) => b && b.v)).toEqual(once.map((b) => b && b.v));
        expect(mesh.map((b) => b && b.tri)).toEqual(once.map((b) => b && b.tri));
        // (no limit: one frame; a limit: as many frames as the ground's ms ask, and one more only where the last ms were spent)
        if (budget === 0) expect(lay.frames).toBe(1);
        else expect(lay.frames).toBeLessThanOrEqual(Math.ceil((Math.ceil(points / 256) + 3) * cost / budget) + 2);
      }
    }
  });
});
