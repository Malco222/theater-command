// tc.Speed.RiversNear (the 3D game's campaign ground; waste, 25 December 2026). On the whole-world map the rules cross
// 145 rivers of the wider chart, in 8,257 stretches, and the heights give 3,228 painted courses. To know which painted
// course is a ruled river itself, FCampaignGround::Build holds every point of a course against every stretch. A sheet
// did that for every course in its own rows of the world, whether any turn of the world brought the course onto the
// sheet or not: Europe's own sheet for the rivers of North America and Asia. On the Mac the ground took 2.4 s to paint
// on the whole world against 0.8 to 1.1 s on the smaller map, on the game's own thread at every launch.
//
// With the switch on a course that no turn brings onto the sheet is passed over before the work, and a place is held
// against the ruled stretches within 32 units of it alone. The pictures are the same only while what stands here
// holds: the old matching is untouched when the switch is off; the short way weighs a stretch line for line as the old
// one does and in the old order; nothing asks more of it than "under 25" or "under 30"; the pass-over makes the very
// test the laying makes. The bytes themselves are held against each other by Tools/ground_rivers/run.sh.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { existsSync, readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand/Source/TheaterCommand';
const tools = 'unreal/TheaterCommand/Tools/ground_rivers';
const ground = (): string => readFileSync(`${root}/Campaign/CampaignGround.cpp`, 'utf8');
const header = (): string => readFileSync(`${root}/Campaign/CampaignGround.h`, 'utf8');
const map = (): string => readFileSync(`${root}/Campaign/CampaignMapActor.cpp`, 'utf8');

/** The painter's Build, whole. */
const build = (): string => {
  const source = ground();
  const from = source.indexOf('\nvoid FCampaignGround::Build(');
  expect(from).toBeGreaterThan(0);
  const till = source.indexOf('\n}\n', from);
  expect(till).toBeGreaterThan(from);
  return source.slice(from, till);
};

/** A lambda of Build, from its first line to the line that closes it. */
const lambda = (source: string, firstLine: string): string => {
  const from = source.indexOf(firstLine);
  expect(from, firstLine).toBeGreaterThan(0);
  const till = source.indexOf('\n\t\t};\n', from);
  expect(till, firstLine).toBeGreaterThan(from);
  return source.slice(from, till);
};

/** How one ruled stretch is weighed: the lines from "Along" to the taking of a nearer one, without their indent. */
const weighing = (body: string): string[] => {
  const lines = body.split('\n').map((line) => line.trim());
  const from = lines.indexOf('const FVector2D Along = Stretch.B - Stretch.A;');
  const till = lines.indexOf('OutNearest = Nearest;');
  expect(from).toBeGreaterThan(0);
  expect(till).toBeGreaterThan(from);
  return lines.slice(from, till + 2);
};

describe('a sheet of ground matches only the rivers that lie on it (tc.Speed.RiversNear)', () => {
  it('the switch is off as it comes, is read on the game\'s own thread and handed to the painter by value', () => {
    const actor = map();
    expect(actor).toMatch(/TAutoConsoleVariable<int32> CVarRiversNear\(\s*TEXT\("tc\.Speed\.RiversNear"\), 0,/);
    // (two painters, and what tc.Speed.GroundAhead made is held against: waste-ground-ahead.test.ts)
    expect(actor.match(/CVarRiversNear\./g)).toHaveLength(3);
    expect(actor.match(/CVarRiversNear\.GetValueOnGameThread\(\)/g)).toHaveLength(3);
    expect(actor).toContain('\t\tAsked.RiversNear = CVarRiversNear.GetValueOnGameThread();');
    // (Europe's own sheet is painted on the game's thread)
    expect(actor).toMatch(/\tPaint\.Build\(Data, Terrain, VerticalScale, CVarRiversNear\.GetValueOnGameThread\(\), CVarSunMarch\.GetValueOnGameThread\(\)\);/);
    // (a fine sheet is painted on another: the switch is read before the job is made and goes into it by value)
    expect(actor).toMatch(/const int32 RiversNearThen = CVarRiversNear\.GetValueOnGameThread\(\);\s*const int32 SunMarchThen = CVarSunMarch\.GetValueOnGameThread\(\);\s*const int32 HeightsOnceThen = CVarHeightsOnce\.GetValueOnGameThread\(\);\s*Sheet->Building = TheaterSpeed::ModelAside\(Quiet, \[Sheet, Map, Box, Scale, bAside, Quiet, Hard, SouthHard, RiversNearThen, SunMarchThen, HeightsOnceThen, HazeThen = MoveTemp\(Haze\)\]\(\)/);
    expect(actor).toMatch(/Sheet->Paint\.Build\(\*Map, Sheet->Shape, Scale, RiversNearThen, SunMarchThen\);/);
    // (the world's coarse sheet lays no ruled river and every course reaches it: it is handed nothing, which is off)
    expect(actor).toMatch(/\tWorldPaint\.Build\(Data, WorldTerrain, VerticalScale\);/);
    expect(header()).toMatch(/void Build\(const FCampaignMapData& Data, const FCampaignTerrain& Terrain, float VerticalScale, int32 RiversNear = 0, int32 SunMarch = 0\);/);
  });

  it('the painter itself reads no console variable: it runs on other threads and is built in the cloud on stand-ins', () => {
    const source = ground();
    expect(source).not.toMatch(/TAutoConsoleVariable|IConsoleManager|GetValueOn(Game|Any|Render)Thread/);
    expect(source).toMatch(/void FCampaignGround::Build\(const FCampaignMapData& Data, const FCampaignTerrain& Terrain, float VerticalScale, int32 RiversNear, int32 SunMarch\)/);
    // (the switch is looked at in two places only: whether the near ruling is made, and whether a course is passed over)
    const code = build().split('\n').filter((line) => !line.trim().startsWith('//')).join('\n');
    expect(code.match(/(?<![.\w])RiversNear\b/g)).toHaveLength(3); // (its name among Build's arguments, and the two looks)
    expect(code.match(/(?<![.\w])RiversNear != 0/g)).toHaveLength(2);
    expect(build()).toMatch(/const bool bRuledNear = RiversNear != 0 && Ruled\.Num\(\) > 0;/);
  });

  it('with the switch off the old matching stands to the letter', () => {
    const body = build();
    const old = lambda(body, '\t\tauto ToRuled = [&Ruled](const FVector2D& P, FVector2D& OutNearest) -> double\n');
    expect(old.split('\n').map((line) => line.trim())).toEqual([
      'auto ToRuled = [&Ruled](const FVector2D& P, FVector2D& OutNearest) -> double',
      '{',
      'double Best = 1.0e9;',
      'for (const FRuledStretch& Stretch : Ruled)',
      '{',
      'const FVector2D Along = Stretch.B - Stretch.A;',
      'const double T = ((P - Stretch.A) | Along) / FMath::Max(Along.SizeSquared(), 1.0e-9);',
      'const FVector2D Nearest = Stretch.A + Along * FMath::Clamp(T, 0.0, 1.0);',
      'double Off = FVector2D::Distance(P, Nearest);',
      'if (((T < 0.0 && Stretch.bSource) || (T > 1.0 && Stretch.bMouth)) && Off > 1.2)',
      '{',
      'Off += 100.0;',
      '}',
      'if (Off < Best)',
      '{',
      'Best = Off;',
      'OutNearest = Nearest;',
      '}',
      '}',
      'return Best;',
    ]);
    // (and each asker keeps its old lines for the switch off, in a branch of their own)
    expect(body).toMatch(/else\s*\{\s*FVector2D Unused;\s*for \(const FVector2f& Point : Of\.Points\)\s*\{\s*Near \+= ToRuled\(FVector2D\(Point\.X \+ Offset, Point\.Y\), Unused\) < 25\.0 \? 1 : 0;\s*\}\s*\}/);
    expect(body).toMatch(/else\s*\{\s*for \(int32 K = 0; K <= LaidTo && First == INDEX_NONE; \+\+K\)\s*\{\s*if \(ToRuled\(CourseLine\[K\] \+ FVector2D\(Offset, 0\.0\), Nearest\) < 25\.0\)\s*\{\s*First = K;\s*\}\s*\}\s*\}/);
  });

  it('the short way weighs a stretch line for line as the old way does, and takes them in the order they are kept', () => {
    const body = build();
    const old = lambda(body, '\t\tauto ToRuled = [&Ruled](const FVector2D& P, FVector2D& OutNearest) -> double\n');
    const near = lambda(body, '\t\tauto ToRuledNear = [&Ruled, &NearStart, &NearItems, NearSide, NearMinX, NearMinY, NearWide, NearHigh](const FVector2D& P, FVector2D& OutNearest) -> double\n');
    expect(weighing(near)).toEqual(weighing(old));
    expect(weighing(old)).toHaveLength(13);
    expect(near).toMatch(/for \(int32 Item = NearStart\[InSquare\]; Item < NearStart\[InSquare \+ 1\]; \+\+Item\)\s*\{\s*\/\/[^\n]*\n\s*const FRuledStretch& Stretch = Ruled\[NearItems\[Item\]\];/);
    // (entered stretch by stretch from the first to the last, so each square's list rises)
    expect(body).toMatch(/for \(int32 Which = 0; Which < Ruled\.Num\(\); \+\+Which\)/);
    expect(body).toMatch(/NearItems\[NearFilled\[Down \* NearWide \+ Across\]\+\+\] = Which;/);
    // (a stretch goes into every square its own box touches once widened, both ends of it: its far end is not wrapped)
    for (const [edge, least, sign, from] of [['Across0', 'Min', '-', 'X'], ['Across1', 'Max', '+', 'X'], ['Down0', 'Min', '-', 'Y'], ['Down1', 'Max', '+', 'Y']]) {
      const size = from === 'X' ? 'NearWide' : 'NearHigh';
      expect(body).toContain(`const int32 ${edge} = FMath::Clamp(FMath::FloorToInt32((FMath::${least}(Stretch.A.${from}, Stretch.B.${from}) ${sign} NearWiden - NearMin${from}) / NearSide), 0, ${size} - 1);`);
    }
    expect(body).toMatch(/const double NearMinX = RuledBox\.Min\.X - NearWiden, NearMinY = RuledBox\.Min\.Y - NearWiden;/);
    // (a place off the ruling is far from every stretch: it is not pushed into a square at the edge)
    expect(near).toMatch(/const double AcrossAt = \(P\.X - NearMinX\) \/ NearSide, DownAt = \(P\.Y - NearMinY\) \/ NearSide;\s*if \(!\(AcrossAt >= 0\.0 && DownAt >= 0\.0 && AcrossAt < NearWide && DownAt < NearHigh\)\)\s*\{\s*return Best;/);
    expect(near).not.toMatch(/Clamp\((AcrossAt|DownAt)/);
  });

  it('nothing asks for more than the widening covers: every ask is "under 25" or "under 30", and the widening is 32', () => {
    const body = build();
    expect(body).toMatch(/const double NearSide = 64\.0, NearWiden = 32\.0;/);
    for (const name of ['ToRuled', 'ToRuledNear']) {
      const asks = body.split(new RegExp(`\\b${name}\\(`)).slice(1).map((rest) => {
        // (the words after the call's own closing bracket)
        let depth = 1;
        let at = 0;
        for (; at < rest.length && depth > 0; ++at) {
          depth += rest[at] === '(' ? 1 : rest[at] === ')' ? -1 : 0;
        }
        return rest.slice(at, at + 12);
      });
      expect(asks, name).toHaveLength(4);
      const bounds = asks.map((after) => (/^\)? < 25\.0/.test(after) ? 25 : /^\)? < 30\.0/.test(after) ? 30 : /^ : ToRuled\(/.test(after) ? -1 : /^;/.test(after) ? 0 : NaN));
      // (the count of a course's points, the search down a course, the tributary's end; and the one ask with no
      // bound, which asks again of the place just found under 30)
      expect(bounds.filter((bound) => bound !== -1).sort(), name).toEqual(name === 'ToRuled' ? [0, 25, 25, 30] : [0, 25, 25]);
    }
    // (the short way's ask of the tributary's end is bounded by the same "under 30" as the old way's beside it)
    expect(body).toMatch(/\(bRuledNear \? ToRuledNear\(CourseLine\[LaidTo\] \+ FVector2D\(Offset, 0\.0\), Nearest\) : ToRuled\(CourseLine\[LaidTo\] \+ FVector2D\(Offset, 0\.0\), Nearest\)\) < 30\.0\)/);
    // (the ask with no bound: only where nothing was crossed, so the place is the one found under 30 just above)
    expect(body).toMatch(/if \(!bCrossed\)\s*\{(?:\s*\/\/[^\n]*\n)+\s*if \(bRuledNear\)\s*\{\s*ToRuledNear\(CourseLine\[LaidTo\] \+ FVector2D\(Offset, 0\.0\), Nearest\);\s*\}\s*else\s*\{\s*ToRuled\(CourseLine\[LaidTo\] \+ FVector2D\(Offset, 0\.0\), Nearest\);\s*\}\s*CourseLine\[LaidTo\] = Nearest - FVector2D\(Offset, 0\.0\);/);
  });

  it('a course is passed over by the very test its laying makes, before any work on it', () => {
    const body = build();
    const loop = body.slice(body.indexOf('\t\tfor (const FCampaignWorldRivers::FCourse& Course : WorldRivers.Courses)\n'));
    // (first the rows, as always; then, with the switch on, the turns; then the work)
    expect(loop).toMatch(/^\t\tfor \(const FCampaignWorldRivers::FCourse& Course : WorldRivers\.Courses\)\s*\{\s*if \(Course\.MaxY < BoxMinY \|\| Course\.MinY > BoxMaxY\)\s*\{\s*continue;\s*\}\s*if \(RiversNear != 0\)\s*\{/);
    expect(loop).toMatch(/bool bLaidSomewhere = false;\s*for \(int32 Turn = -2; Turn <= 2 && !bLaidSomewhere; \+\+Turn\)\s*\{\s*const double Shift = Turn \* Data\.WorldWidth - Data\.ShiftX;\s*bLaidSomewhere = !\(Course\.MaxX \+ Shift < BoxMinX \|\| Course\.MinX \+ Shift > BoxMaxX\);\s*\}\s*if \(!bLaidSomewhere\)\s*\{\s*continue;\s*\}\s*\}\s*const int32 Last = Course\.Points\.Num\(\) - 1;/);
    // (the laying at the loop's foot: the same turns, the same shift, the same box)
    expect(loop).toMatch(/for \(int32 Turn = -2; Turn <= 2; \+\+Turn\)\s*\{(?:\s*\/\/[^\n]*\n)+\s*const double Shift = Turn \* Data\.WorldWidth - Data\.ShiftX;\s*if \(Course\.MaxX \+ Shift < BoxMinX \|\| Course\.MinX \+ Shift > BoxMaxX\)\s*\{\s*continue;\s*\}/);
    expect(body.match(/const double Shift = Turn \* Data\.WorldWidth - Data\.ShiftX;/g)).toHaveLength(2);
    expect(body.match(/Course\.MaxX \+ Shift < BoxMinX \|\| Course\.MinX \+ Shift > BoxMaxX/g)).toHaveLength(2);
    // (what a course that is passed over would have left behind: only whether it is a ruled river itself, which is
    // worked out from the course alone whenever it is asked, and kept for this one painting)
    expect(body).toMatch(/TArray<int8> SameRiver;\s*SameRiver\.Init\(-1, WorldRivers\.Courses\.Num\(\)\);/);
    expect(body.match(/SameRiver\[Index\] = /g)).toHaveLength(1);
  });

  it('the proof holds every picture and list the painter keeps', () => {
    for (const file of ['run.sh', 'rivers_proof.cpp']) {
      expect(existsSync(`${tools}/${file}`), file).toBe(true);
    }
    const proof = readFileSync(`${tools}/rivers_proof.cpp`, 'utf8');
    // (every list the painter's class keeps, but what is handed to it: a picture added to the painter is added to the proof)
    const kept = [...header().matchAll(/^\tTArray<(?:FColor|float|int16|uint8|int32)> ([A-Za-z, ]+);/gm)].flatMap((found) => found[1].split(', '));
    expect(kept.length).toBeGreaterThanOrEqual(16);
    for (const name of kept) {
      expect(proof, name).toContain(`PutList(Ground.${name});`);
    }
    const run = readFileSync(`${tools}/run.sh`, 'utf8');
    // (before against all switches on and all off, byte for byte as they are painted; one on and the others off by each sheet's sum)
    expect(run).toMatch(/\( cmp "\$Log\.pipe" <\("\$OUT\/after" "\$AFTER" "\$Switch" "\$Which" "\$Part" "\$@" 2> "\$Log\.after\.txt"\) > "\$Log\.cmp\.txt" 2>&1; echo \$\? > "\$Log\.status" \) &/);
    expect(run).toMatch(/"\$OUT\/before" "\$BEFORE" 0 "\$Which" "\$Part" "\$@" 2> "\$OUT\/\$Name\.before\.txt" \| tee -p "\$OUT\/\$Name-switch7\.pipe" > "\$OUT\/\$Name-switch0\.pipe"/);
    expect(run).toMatch(/if \[ "\$\(cat "\$Log\.status"\)" = 0 \] \\\n/);
    expect(run).toContain('for Switch in 7 0; do');
    expect(run).toContain('for Switch in 1 2 4; do');
    expect(run).toContain('for Chart in whole americas none; do');
  });
});
