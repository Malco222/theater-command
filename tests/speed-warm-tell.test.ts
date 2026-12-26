// tc.Speed.WarmTell (the 3D game's land battles): a measurement's tool, 0 as it comes and never on the ship list.
// tc.Speed.WarmField took the second of standing picture out of a fight's first moment (the Mac, 24 December 2026);
// two short stalls stayed at the film's first close cuts, each with one paint drawn for the first time, and nothing
// gave their names: the engine's own account of pipelines made late is not in the editor's binary the game is run
// from. So at 1 the game names each kind of mesh and paint the Mac draws for the first time after a battle's opening,
// from the renderer's own stamps on every part, and the night's reader sets the names under the bursts. At 2 it also
// takes one still while the opening's shelf hangs, to show that nothing of the shelf is in the picture.
// Held here: off by default and not on the ship list; with it off nothing is looked at; it makes, moves and changes
// nothing; the opening's kinds are counted and not named; a line says where the kind was drawn and whether it was on
// the field since the opening; the still is asked once, only at 2, only while the shelf hangs; the reader reads the
// game's own lines; and the Mac's list asks for the names in its three pipeline pieces and for the still in the last.
// @ts-ignore (node's own modules: the test reads the 3D game's sources from the tree and runs the reader)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const source = `${root}/Source/TheaterCommand`;
const speed = readFileSync(`${source}/Campaign/TheaterSpeed.cpp`, 'utf8');
const head = readFileSync(`${source}/Campaign/TheaterSpeed.h`, 'utf8');
const battle = readFileSync(`${source}/Battle/LandBattle.cpp`, 'utf8');
const battleHead = readFileSync(`${source}/Battle/LandBattle.h`, 'utf8');
const warm = readFileSync(`${source}/Battle/LandBattleWarm.cpp`, 'utf8');
const tell = readFileSync(`${source}/Battle/LandBattleTell.cpp`, 'utf8');
const tool = `${root}/Tools/speed_night/pipes.py`;
const reader = readFileSync(tool, 'utf8');
const night = readFileSync(`${root}/Tools/speed_night/night-speed.sh`, 'utf8');
const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  expect(a, from).toBeGreaterThan(-1);
  const b = text.indexOf(to, a + from.length);
  expect(b, to).toBeGreaterThan(a);
  return text.slice(a, b);
};
const begin = between(tell, 'void ALandBattle::BeginWarmTell()', '\n}\n');
const look = between(tell, 'void ALandBattle::WarmTell()', '\n}\n');
const still = between(tell, 'void ALandBattle::WarmStill()', '\n}\n');

describe('the game\'s own names of what the Mac draws for the first time in a land battle', () => {
  it('is a measurement\'s tool: 0 as it comes, 0 to 2, and never on the ship list', () => {
    expect(speed).toMatch(/CVarWarmTell\(\s*TEXT\("tc\.Speed\.WarmTell"\), 0,/);
    expect(speed).toMatch(/int32 WarmTell\(\)\s*\{\s*return FMath::Clamp\(CVarWarmTell\.GetValueOnGameThread\(\), 0, 2\);\s*\}/);
    expect(between(head, 'tc.Speed.WarmTell     0 (default)', 'And the census\'s line')).toContain('A measurement\'s tool and never a look of the game\'s');
    expect(head).toMatch(/int32 WarmTell\(\); \/\/ \(tc\.Speed\.WarmTell; a measurement's tool\)/);
    expect(readFileSync(`${source}/Release2Ship.cpp`, 'utf8')).not.toContain('tc.Speed.WarmTell');
  });

  it('is begun as a battle opens and asked once a frame, right after the opening\'s shelf', () => {
    expect(battle.match(/\bBeginWarmTell\(\);/g)).toHaveLength(1);
    expect(battle).toMatch(/\n\tBeginWarmField\(\);\n\tBeginWarmTell\(\);\n/);
    expect(battle.match(/\bWarmTell\(\);/g)).toHaveLength(1);
    // (after the shelf's own frame, whose sheets it counts among the opening's kinds)
    expect(battle).toMatch(/\n\tWarmField\(DeltaSeconds\);[^\n]*\n\tWarmTell\(\);/);
    expect(begin).toContain('WarmTelling = -1;');
    for (const kept of ['WarmThere', 'WarmDrawn', 'WarmSeen']) {
      expect(begin).toContain(`${kept}.Reset();`);
      expect(battleHead).toMatch(new RegExp(`TSet<uint64> [^;]*\\b${kept}\\b[^;]*;`));
    }
  });

  it('reads the switch on the battle\'s first frame, and with it off looks at nothing', () => {
    expect(look).toMatch(/if \(WarmTelling < 0\)\s*\{\s*WarmTelling = TheaterSpeed::WarmTell\(\);/);
    const out = look.indexOf('if (WarmTelling <= 0 || !Field || !State.IsValid())');
    expect(out).toBeGreaterThan(0);
    expect(look.slice(out, out + 80)).toMatch(/\{\s*return;\s*\}/);
    expect(look.match(/TheaterSpeed::WarmTell\(\)/g)).toHaveLength(1);
    expect(out).toBeLessThan(look.indexOf('TObjectIterator<UPrimitiveComponent>'));
    expect(out).toBeLessThan(look.indexOf('THEATER_SPEED_SCOPE(LandWarmTell);'));
  });

  it('makes, moves and changes nothing', () => {
    for (const never of ['NewObject<', 'SetMaterial', 'SetVisibility', 'SetHiddenInGame', 'RegisterComponent', 'DestroyComponent', 'SetWorld', 'SetRelative', 'MarkRender', 'AddInstance', 'CreateMeshSection', '->Set(']) {
      expect(tell, never).not.toContain(never);
    }
    // (the one thing it asks of the engine beside reading: the still, at 2)
    expect(tell.match(/FScreenshotRequest::RequestScreenshot\(/g)).toHaveLength(1);
    expect(still).toContain('FScreenshotRequest::RequestScreenshot(File, true, false);');
  });

  it('takes a part for drawn by the renderer\'s own stamps since the battle began, in the picture or at all', () => {
    // (the stamps the speed census reads: the world's seconds)
    expect(speed).toContain('Part->GetLastRenderTimeOnScreen()');
    expect(look).toContain('WarmTellSince = Field ? Field->GetTimeSeconds() - 1.0 : 0.0;');
    expect(look).toContain('const bool bInPicture = static_cast<double>(Part->GetLastRenderTimeOnScreen()) >= WarmTellSince;');
    expect(look).toContain('const bool bAtAll = bInPicture || static_cast<double>(Part->GetLastRenderTime()) >= WarmTellSince;');
    // (only shown parts of the battle's own world)
    expect(look).toContain('if (!Part || Part->GetWorld() != Field || !Part->IsRegistered() || !Part->IsVisible())');
    // (a kind as the shelf tells its sheets apart: the paint whose shaders draw it, the shadow, the custom depth; and the part's class)
    expect(look).toContain('HashCombine(PointerHash(Part->GetClass()), (bShade ? 1u : 0u) | (bDepth ? 2u : 0u))');
    expect(look).toContain('LandTell::PaintOf(Part->GetMaterial(K))');
    expect(between(tell, 'static const UMaterialInterface* PaintOf(', '\n\t}\n')).toMatch(/while \(const UMaterialInstanceDynamic\* Own = Cast<const UMaterialInstanceDynamic>\(Ink\)\)\s*\{\s*Ink = Own->Parent\.Get\(\);/);
    // (a part that is no procedural mesh is asked how many paints it has, and never for one past them)
    expect(look).toContain('const int32 Last = bProbe ? LandTell::Places : FMath::Min(Part->GetNumMaterials(), LandTell::Places);');
  });

  it('counts the opening\'s kinds without a line each, the shelf\'s among them, and ends the opening once', () => {
    expect(tell).toMatch(/constexpr double Opening = 5\.0;/);
    expect(look).toContain('const bool bShelfHangs = bWarmBegun && !bWarmDone;');
    expect(look).toContain('const bool bEnding = bWarmTellOpening && !bShelfHangs && Clock - WarmTellBegan >= LandTell::Opening;');
    expect(look).toMatch(/if \(bWarmTellOpening \|\| !\(bFirstAtAll \|\| bFirstInPicture\) \|\| WarmTold >= LandTell::Most\)\s*\{\s*return;\s*\}/);
    expect(look).toMatch(/if \(bWarmTellOpening\)\s*\{\s*WarmThere\.Add\(Mark\);\s*\}/);
    const ending = look.slice(look.lastIndexOf('if (bEnding)'));
    expect(ending).toContain('bWarmTellOpening = false;');
    expect(ending).toContain('TEXT("Land battle: as it opened, %d kinds of mesh and paint were on the field, %d of them drawn and %d in the picture (%d frames, %.1f s);');
    // (the look that ends the opening still only counts: the line of it comes after the parts)
    expect(look.lastIndexOf('if (bEnding)')).toBeGreaterThan(look.indexOf('Note(nullptr);'));
    expect(tell.match(/UE_LOG\(/g)).toHaveLength(3);
  });

  it('looks every frame at first and then twice a second, under its own name in the speed log', () => {
    expect(tell).toMatch(/constexpr int32 EachFrame = 12;\s*constexpr double Every = 0\.5;/);
    expect(look).toMatch(/if \(WarmTellFrames > LandTell::EachFrame && Clock < WarmTellNext\)\s*\{\s*return;\s*\}/);
    expect(look).toContain('WarmTellNext = Clock + LandTell::Every;');
    expect(look).toContain('THEATER_SPEED_SCOPE(LandWarmTell);');
  });

  it('takes the still once, only at 2, in a frame with every sheet hung and the shelf still up', () => {
    expect(still).toMatch(/if \(bWarmStillTaken \|\| WarmTelling < 2\)\s*\{\s*return;\s*\}\s*bWarmStillTaken = true;/);
    expect(still).toContain('FString::Printf(TEXT("%s-warm-shelf.png"), *Key)');
    // (where a placed eye's stills go: LandBattle.cpp)
    expect(still).toContain('if (Folder.IsEmpty() && !FParse::Value(FCommandLine::Get(), TEXT("TheaterShots="), Folder))');
    expect(battle).toContain('if (Folder.IsEmpty() && !FParse::Value(FCommandLine::Get(), TEXT("TheaterShots="), Folder))');
    const field = between(warm, 'void ALandBattle::WarmField(float DeltaSeconds)', '\n}\n');
    expect(warm.match(/\bWarmStill\(\);/g)).toHaveLength(1);
    expect(field).toMatch(/if \(!bWarmDone && WarmFrames == LandWarm::Moves \+ 1\)\s*\{\s*WarmStill\(\);\s*\}/);
    // (after the last look for paints, and before the shelf may come down for quick frames)
    const looks = warm.match(/constexpr int32 Looks\[\] = \{ ([\d, ]+) \};/);
    const moves = warm.match(/constexpr int32 Moves = (\d+);/);
    expect(looks).not.toBeNull();
    expect(moves).not.toBeNull();
    expect(Math.max(...looks![1].split(',').map(Number))).toBeLessThan(Number(moves![1]) + 1);
    // (the shelf steps to WarmStepTo, which is never under Moves: speed-warm-field.test.ts)
    expect(field).toContain('else if (WarmFrames > WarmStepTo + 2 && WarmQuick >= LandWarm::QuickWanted && Hung >= LandWarm::Least)');
    expect(field.indexOf('WarmStill();')).toBeGreaterThan(field.indexOf('WarmFieldDone(TEXT("the frames quick again"));'));
  });
});

// (the game's own words for a line, filled as its UE_LOG would fill them)
const written = (opening: string, values: (number | string)[]): string => {
  const at = tell.indexOf(`TEXT("${opening}`);
  expect(at, opening).toBeGreaterThan(0);
  const format = tell.slice(at + 6, tell.indexOf('")', at));
  let next = 0;
  const line = format.replace(/%(?:\.(\d)f|d|s)/g, (_whole: string, places?: string) => {
    const value = values[next++];
    expect(value, `value ${next}`).toBeDefined();
    return places === undefined ? String(value) : Number(value).toFixed(Number(places));
  });
  expect(next).toBe(values.length);
  return line;
};
const pattern = (name: string): RegExp => {
  const found = reader.match(new RegExp(`^${name} = re\\.compile\\(r"(.+)"\\)$`, 'm'));
  expect(found, name).not.toBeNull();
  return new RegExp(found![1]);
};
const inPicture = 'in the picture';
const outside = 'outside the picture (a shadow, or past its edge)';
const there = 'a kind on the field since the opening';
const made = 'a kind made since the opening';
const drawnLine = (battleSecond: number, part: string, kind: string, paint: string, shade: string, depth: string, where: string, since: string, told: number): string =>
  written('Land battle: first drawn at', [battleSecond, part.split('.')[0], part.split('.')[1], kind, paint, shade, depth, where, since, told, 80]);
const countedLine = written('Land battle: as it opened,', [212, 180, 96, 40, 5.31, 80]);
const stillLine = written('Land battle: a still of the picture while', [6, 2, 13, '/Users/x/Claude Game/shots/vinnitsa-1944-warm-shelf.png']);

describe('the night\'s reader knows the game\'s own names', () => {
  it('reads each of the three lines as the game writes it', () => {
    const tracks = drawnLine(9.14, 'LandBattle.LandTracks_12', 'LandTrackMesh', 'M_LandSteel', ' (no shadow)', '', inPicture, made, 1);
    expect(tracks).toBe('Land battle: first drawn at 9.1 s of battle: LandBattle.LandTracks_12 (LandTrackMesh) wears M_LandSteel (no shadow), in the picture; a kind made since the opening (1 of at most 80 lines)');
    expect(tracks.match(pattern('DRAWN'))?.slice(1)).toEqual(['9.1', 'LandBattle.LandTracks_12', 'LandTrackMesh', 'M_LandSteel (no shadow)', inPicture, 'made', '80']);
    const plates = drawnLine(26.9, 'LandBattle.LandRootPlates', 'InstancedStaticMeshComponent', 'M_LandThing', '', ' (custom depth)', outside, there, 2);
    expect(plates.match(pattern('DRAWN'))?.slice(1)).toEqual(['26.9', 'LandBattle.LandRootPlates', 'InstancedStaticMeshComponent', 'M_LandThing (custom depth)', outside, 'on the field', '80']);
    // (the two places and the two pasts are the game's own words)
    for (const words of [inPicture, outside, there, made]) {
      expect(tell).toContain(`TEXT("${words}")`);
    }
    expect(countedLine).toBe('Land battle: as it opened, 212 kinds of mesh and paint were on the field, 180 of them drawn and 96 in the picture (40 frames, 5.3 s); from now on each kind the Mac draws for the first time is named as it comes, 80 lines at most. (tc.Speed.WarmTell 0: none of this, as before)');
    expect(countedLine.match(pattern('COUNTED'))?.slice(1)).toEqual(['212', '180', '96', '40', '5.3']);
    expect(stillLine.match(pattern('STILL'))?.slice(1)).toEqual(['6', '2', '13', '/Users/x/Claude Game/shots/vinnitsa-1944-warm-shelf.png']);
    // (no line of one kind is taken for another)
    expect(pattern('DRAWN').test(countedLine)).toBe(false);
    expect(pattern('COUNTED').test(tracks)).toBe(false);
    expect(pattern('STILL').test(tracks)).toBe(false);
  });
});

const python = spawnSync('python3', ['--version']).status === 0;

describe.runIf(python)('the night\'s reader sets each name under the burst it came with', () => {
  // A made-up profile, its header row at the end as Unreal writes it: the field opens at row 100 (its own pipelines at
  // 102 to 104); the film's first close cut makes pipelines at rows 300 and 301, a later cut at row 500.
  const columns = ['FrameTime', 'PSO/PSOMisses', 'PSO/PSOComputeMisses', 'PSO/GraphicsPSOHitch', 'PSO/GraphicsPSOHitchTime', 'Shaders/NumShadersCreated', 'Shaders/NumShaderMapsUsedForRendering'];
  const late: Record<number, [number, number, number, number]> = {
    102: [240, 4, 5, 2], 103: [180, 1, 2, 1], 104: [120, 1, 1, 0],
    300: [140, 6, 6, 1], 301: [90, 4, 4, 0],
    500: [120, 8, 8, 1],
  };
  const rows: string[] = [];
  let shaders = 50;
  let paints = 20;
  for (let row = 0; row < 600; ++row) {
    const [ms, pipes, madeNow, drawn] = late[row] ?? [16.7, 0, 0, 0];
    shaders += madeNow;
    paints += drawn;
    rows.push([ms, pipes, 0, ms > 100 ? 1 : 0, ms > 100 ? ms - 16.7 : 0, shaders, paints].join(','));
  }
  const tag = (frame: number, text: string): string => `[2026.12.26-21.40.${String(10 + Math.floor(frame / 60)).padStart(2, '0')}:000][${String(frame % 1000).padStart(3, ' ')}]LogTheater: Display: ${text}`;
  const lines = (told: boolean): string[] => [
    `[2026.12.26-21.40.10:000][  0]LogCsvProfiler: Display: CSVEvent "GC" [Frame 0]`,
    tag(100, 'Land battle: field opened: the ground built in 0.60 s and laid in 2.03 s, the men in 0.29 s (0), the tanks in 0.54 s (0)'),
    ...(told ? [tag(113, stillLine), tag(260, countedLine)] : []),
    tag(298, 'Land battle: the film cuts at 9.11 s of battle: a track shot of 43'),
    ...(told ? [
      // (told a third of a second after the burst: the game looks twice a second)
      tag(322, drawnLine(9.5, 'LandBattle.LandTracks_12', 'LandTrackMesh', 'M_LandSteel', ' (no shadow)', '', inPicture, made, 1)),
      // (drawn with no pipeline made: ready, as the shelf had stood for it)
      tag(410, drawnLine(12.0, 'BattleEffects.Puffs', 'TheaterPuffMesh', 'M_BattlePuffsSoft', ' (no shadow)', ' (custom depth)', inPicture, there, 2)),
      tag(531, drawnLine(26.9, 'LandBattle.LandRootPlates', 'InstancedStaticMeshComponent', 'M_LandThing', '', '', outside, there, 3)),
    ] : []),
  ];
  const read = (told: boolean): string => {
    const folder = mkdtempSync(join(tmpdir(), 'tell-'));
    const csv = join(folder, 'run.csv');
    const log = join(folder, 'run.log');
    writeFileSync(csv, [...rows, columns.join(',')].join('\n') + '\n');
    writeFileSync(log, lines(told).join('\n') + '\n');
    const out = spawnSync('python3', ['-I', tool, csv, log], { encoding: 'utf8' });
    expect(out.status, out.stderr).toBe(0);
    return out.stdout;
  };

  it('a run flown without the tool says so and reads as before', () => {
    const out = read(false);
    expect(out).toContain('In the battle after that (what a player sees as freezes): 18 pipelines in 2 bursts');
    expect(out).toContain('(no names from the game: flown without tc.Speed.WarmTell, or a game without it)');
    expect(out).not.toContain('first drawn:');
    expect(out).not.toContain('The shelf\'s still');
  });

  it('a run flown with it has each name under its burst, the others listed, and the still\'s file', () => {
    const out = read(true).split('\n');
    const at = (start: RegExp): number => out.findIndex((line) => start.test(line));
    const cut = at(/^\s+300-301\s/);
    expect(cut).toBeGreaterThan(0);
    expect(out[cut + 1]).toBe('              first drawn: LandBattle.LandTracks_12 (LandTrackMesh) in M_LandSteel (no shadow), in the picture, made since the opening (battle 9.5 s, told 21 frames after)');
    const tank = at(/^\s+500-500\s/);
    expect(out[tank + 1]).toBe('              first drawn: LandBattle.LandRootPlates (InstancedStaticMeshComponent) in M_LandThing, outside the picture, there since the opening (battle 26.9 s, told 31 frames after)');
    // (the field's own burst has no name: the opening's kinds are counted, not named)
    expect(out[at(/^\s+102-104\s/) + 1]).not.toContain('first drawn:');
    const sum = out.find((line) => line.includes('The game\'s own names (tc.Speed.WarmTell)'));
    expect(sum).toContain('as the battle opened 212 kinds of mesh and paint were on the field, 180 of them drawn and 96 in the picture (40 frames, 5.3 s); after it 3 kinds were drawn for the first time, 2 of them at a burst above');
    expect(sum).not.toContain('the game stopped at its most lines');
    const loose = at(/First drawn at no burst/);
    expect(loose).toBeGreaterThan(0);
    expect(out[loose + 1]).toBe('    row   410  BattleEffects.Puffs (TheaterPuffMesh) in M_BattlePuffsSoft (no shadow) (custom depth), in the picture, there since the opening (battle 12.0 s)');
    expect(out.find((line) => line.includes('The shelf\'s still'))).toBe('  The shelf\'s still (tc.Speed.WarmTell 2): taken in the shelf\'s frame 13 with 6 sheets and 2 fallen copies hung: vinnitsa-1944-warm-shelf.png');
  });
});

describe('the Mac\'s list asks for the names, and for the still once', () => {
  it('only of a game that has the tool, in the one word -TheaterSet reads', () => {
    expect(night).toMatch(/^TELL=""; TELLSTILL=""; if grep -q "tc\.Speed\.WarmTell" "\$P\/Source\/TheaterCommand\/Campaign\/TheaterSpeed\.cpp" 2>\/dev\/null; then TELL=",tc\.Speed\.WarmTell=1"; TELLSTILL=",tc\.Speed\.WarmTell=2"; fi$/m);
    // (the pair whose openings are timed against each other take no still; the third flight does)
    expect(night).toContain('pipes "$n" "-TheaterSet=tc.Speed.WarmField=0$TELL"');
    expect(night).toContain('pipes "$n" "-TheaterSet=tc.Speed.WarmField=1$TELL"');
    expect(night).toContain('pipes "$n" "-TheaterSet=tc.Speed.WarmField=1$TELLSTILL,$LEANALL"');
    // (and once more by speed-landopen, flown by its name only: the title card as Slate draws it, tc.Speed.BattleCard)
    expect(night.match(/\$TELLSTILL/g)).toHaveLength(2);
    expect(night).toContain('tc.Speed.BattleCard=1$TELLSTILL"');
    // (and no longer for the engine's own account, which the editor's binary does not have)
    expect(night).not.toContain('-dpcvars=');
    expect(night).toContain('kinds of mesh and paint first drawn after the opening, named by the game');
    expect(night).toContain('a still of the picture while the opening\'s shelf hangs');
  });
});
