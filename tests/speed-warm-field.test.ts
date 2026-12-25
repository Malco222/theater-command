// tc.Speed.WarmField (the 3D game's land battles): the paints of the battle's own meshes drawn once as the field comes
// up, outside the picture. The Mac makes a paint's shaders and pipelines the first time a mesh in it is drawn; Unreal
// asks for them ahead for its own kinds of mesh, and the game's procedural meshes (a vehicle's body and tracks, a man
// near the eye, the smoke, the marks of tracks) are not of those kinds, so theirs were made in the fight: on the Mac,
// 24 December 2026, Vinnitsa stood for about a second as the fight began and for 0.4 s at the film's first close
// shot. With the switch on a small sheet in each such paint hangs round the eye while the opening's picture stands.
// The Mac timed it once, 24 December 2026 (the freeze at the fight's start gone), and Brian's card of that day puts it
// on the ship list for the update of 26 December. Held here: the variable comes 0 and the ship list's row sets it on,
// with words for OPTIONS that say what off is; with it off nothing is made or moved; the two places of a sheet lie behind and above the lens in the eye's own frame with the eye between
// them, so that no picture of any width holds either; a sheet is hung as the mesh it stands for is drawn (its paint,
// its shadow, its custom depth) and a fallen copy as a knock-down makes one; the shelf goes with the eye and is taken
// down; the night's reader reads the game's own line of it; and the Mac's list flies the same billed run without it
// (off by name, now that it ships on) and with it, one after the other.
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
const topple = readFileSync(`${source}/Battle/LandBattleTopple.cpp`, 'utf8');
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
const begin = between(warm, 'void ALandBattle::BeginWarmField()', 'bool ALandBattle::WarmSheet(');
const sheet = between(warm, 'bool ALandBattle::WarmSheet(', 'bool ALandBattle::WarmCopy(');
const copy = between(warm, 'bool ALandBattle::WarmCopy(', 'bool ALandBattle::WarmTwin(');
// (tc.Speed.WarmTwins' maker, held by speed-warm-twins.test.ts)
const twin = between(warm, 'bool ALandBattle::WarmTwin(', 'void ALandBattle::WarmLook()');
const look = between(warm, 'void ALandBattle::WarmLook()', 'void ALandBattle::WarmField(');
const field = between(warm, 'void ALandBattle::WarmField(', 'void ALandBattle::WarmFieldDone(');
const done = warm.slice(warm.indexOf('void ALandBattle::WarmFieldDone('));
// (a place in the eye's own frame, metres: forward, right, up)
const place = (name: string): number[] => {
  const found = warm.match(new RegExp(`const FVector ${name}\\((-?[\\d.]+), (-?[\\d.]+), (-?[\\d.]+)\\);`));
  expect(found, name).not.toBeNull();
  return found!.slice(1).map(Number);
};
const number = (name: string): number => {
  const found = warm.match(new RegExp(`constexpr (?:double|int32) ${name} = ([\\d.e-]+);`));
  expect(found, name).not.toBeNull();
  return Number(found![1]);
};

describe('the paints of a land battle\'s own meshes drawn once as the field comes up', () => {
  it('comes 0 as a variable, and ships on by its row of the ship list, with a switch on OPTIONS', () => {
    expect(speed).toMatch(/CVarWarmField\(\s*TEXT\("tc\.Speed\.WarmField"\), 0,/);
    expect(speed).toMatch(/bool WarmField\(\)\s*\{\s*return CVarWarmField\.GetValueOnGameThread\(\) != 0;\s*\}/);
    expect(head).toContain('tc.Speed.WarmField    0 (default)');
    expect(between(head, 'tc.Speed.WarmField    0 (default)', 'tc.Speed.WarmTwins ')).toContain('the ship list\'s row "warmfield" sets it on');
    expect(head).toMatch(/bool WarmField\(\); \/\/ \(tc\.Speed\.WarmField\)/);
    // (Brian's card of 24 December 2026, "Add the fix on Saturday": on only while the Mac's night shows the freeze gone)
    const rows = readFileSync(`${source}/Release2Ship.cpp`, 'utf8').split('\n').filter((line: string) => line.includes('tc.Speed.WarmField'));
    expect(rows).toHaveLength(1);
    expect(rows[0]).toMatch(/^\t\t\{ TEXT\("warmfield"\), EKind::Variable, TEXT\("Speed: [^"]+"\), TEXT\("[^"]{80,}Off: [^"]+"\), TEXT\("tc\.Speed\.WarmField"\), true, TEXT\("ON by Brian's card of 24 Dec 2026 19:46Z, /);
    expect(rows[0]).toContain('else back to false and he is told');
  });

  it('is begun as a battle opens and asked once a frame, after the eye is aimed and before the men and vehicles are drawn', () => {
    const open = between(battle, 'bool ALandBattle::Open()', 'TEXT("Land battle: %s opened:');
    expect(open.match(/BeginWarmField\(\);/g)).toHaveLength(1);
    expect(open.indexOf('BeginWarmField();')).toBeLessThan(open.lastIndexOf('ShowScreen();'));
    expect(battle.match(/\bWarmField\(DeltaSeconds\);/g)).toHaveLength(1);
    const tick = between(battle, 'void ALandBattle::Tick(float DeltaSeconds)', '\nvoid ALandBattle::');
    const at = tick.indexOf('WarmField(DeltaSeconds);');
    expect(at).toBeGreaterThan(tick.indexOf('AimEye('));
    expect(at).toBeGreaterThan(tick.indexOf('TurnStillLeaves();'));
    // (the frame's own time, as the speed log has it: not the battle's clamped step)
    expect(tick.slice(at - 400, at)).not.toMatch(/WarmField\(Real\)/);
  });

  it('makes and moves nothing with the switch off', () => {
    // (the way out stands before anything is counted, looked through or placed, and a battle once out stays out)
    const out = field.indexOf('if (!TheaterSpeed::WarmField() || !Eye || !Root)');
    expect(out).toBeGreaterThan(-1);
    expect(field.slice(out, out + 120)).toMatch(/\{\s*bWarmDone = true;\s*return;\s*\}/);
    for (const later of ['++WarmFrames;', 'WarmLook();', 'SetWorldLocationAndRotation(', 'UpdateInstanceTransform(', 'WarmFieldDone(']) {
      expect(field.indexOf(later), later).toBeGreaterThan(out);
    }
    expect(field.indexOf('if (bWarmDone)')).toBeLessThan(out);
    // (and components are made in the makers alone, all reached only through WarmLook)
    expect(begin + look + field + done).not.toContain('NewObject<');
    expect(warm.match(/\bWarmSheet\(/g)!.length).toBe(1 + (look.match(/\bWarmSheet\(/g) ?? []).length);
    expect(warm.match(/\bWarmCopy\(/g)!.length).toBe(1 + (look.match(/\bWarmCopy\(/g) ?? []).length);
    expect(warm.match(/\bWarmTwin\(/g)!.length).toBe(1 + (look.match(/\bWarmTwin\(/g) ?? []).length);
    expect(warm.match(/\bWarmLook\(\);/g)).toHaveLength(1);
    // (no log line of it either: the lines are the taking down's, the shelf's and, with tc.Speed.WarmTwins, the twins')
    expect(warm.match(/UE_LOG\(/g)).toHaveLength(2);
    expect(done.match(/UE_LOG\(/g)).toHaveLength(2);
  });

  it('hangs a sheet where no picture holds it, with the eye inside its bounds', () => {
    const behind = place('Behind');
    const over = place('Over');
    // (one triangle behind the lens, by more than a vehicle's length)
    expect(behind[0]).toBeLessThanOrEqual(-10);
    // (the other so steeply over it that only a picture wider than 160 degrees corner to corner could hold it)
    const off = (Math.acos(over[0] / Math.hypot(over[0], over[1], over[2])) * 180) / Math.PI;
    expect(off).toBeGreaterThan(80);
    // (the box round the two holds the eye on every axis: Unreal draws what its eye stands in, and asks nothing)
    for (let axis = 0; axis < 3; ++axis) {
      expect(Math.min(behind[axis], over[axis]), `axis ${axis}`).toBeLessThan(-1);
      expect(Math.max(behind[axis], over[axis]), `axis ${axis}`).toBeGreaterThan(1);
    }
    // (2 mm: a twentieth of a picture's point at 20 m, were it ever before the lens)
    expect(number('Size')).toBeLessThanOrEqual(0.002);
    expect(number('CopySize')).toBeLessThanOrEqual(0.001);
    // (both triangles of a sheet and both copies of a fallen thing stand at those two places and no third)
    expect(sheet).toContain('for (const FVector& Where : { LandWarm::Behind, LandWarm::Over })');
    expect(copy).toContain('for (const FVector& Where : { LandWarm::Behind, LandWarm::Over })');
    expect(twin).toContain('for (const FVector& Where : { LandWarm::Behind, LandWarm::Over })');
    // (moved to them again in two ways: with the place a frame before for a twin that keeps one, without for the rest)
    expect(field.split('for (const FVector& Where : { LandWarm::Behind, LandWarm::Over })')).toHaveLength(3);
    expect(warm.match(/LandWarm::(Behind|Over)\b/g)).toHaveLength(10);
  });

  it('hangs a sheet as the mesh it stands for is drawn: its paint, its shadow, its custom depth, once each', () => {
    // (every procedural mesh the battle has made by then, a body's or the smoke kit's or a track's)
    expect(look).toMatch(/TArray<UProceduralMeshComponent\*> Meshes;\s*GetComponents\(Meshes\);/);
    expect(look).toContain('WarmSheet(Ink, Mesh->CastShadow, Mesh->bRenderCustomDepth);');
    // (and by name those made only later)
    for (const ink of ['ManInk', 'GroundInk', 'SteelInk']) {
      expect(look, ink).toContain(`WarmSheet(${ink}, true, false);`);
    }
    // (a procedural mesh of Unreal's own, as theirs are, with the mesh's own paint on it)
    expect(sheet).toContain('NewObject<UProceduralMeshComponent>(');
    expect(sheet).toContain('Mesh->SetCastShadow(bShade);');
    expect(sheet).toContain('Mesh->SetRenderCustomDepth(bDepth);');
    expect(sheet).toContain('Mesh->SetMaterial(0, Ink);');
    expect(sheet.indexOf('Mesh->RegisterComponent();')).toBeGreaterThan(sheet.indexOf('Mesh->SetRenderCustomDepth(bDepth);'));
    // (told apart by the paint whose shaders draw it: a dynamic instance draws by its parent's)
    expect(warm).toMatch(/while \(const UMaterialInstanceDynamic\* Own = Cast<const UMaterialInstanceDynamic>\(Ink\)\)\s*\{\s*Ink = Own->Parent\.Get\(\);\s*\}/);
    expect(sheet).toContain('if (Had.Paint == Paint && Had.bShade == bShade && Had.bDepth == bDepth)');
    expect(sheet.indexOf('WarmPaints.Add(')).toBeLessThan(sheet.indexOf('NewObject<'));
    // (the address is kept to tell paints apart by and never read through, so it needs no keeping alive)
    expect(battleHead).toMatch(/struct FWarmPaint\s*\{\s*const void\* Paint = nullptr;/);
  });

  it('hangs a fallen copy as a knock-down makes one, and a plate of roots', () => {
    const calls = (text: string): string[] => [...text.matchAll(/\bOwn->(\w+)\(/g)].map((m) => m[1]);
    const raise = between(topple, 'void ALandBattle::RaiseFelled(', 'Own->RegisterComponent();') + 'Own->RegisterComponent();';
    const made = calls(raise.slice(raise.indexOf('NewObject<UInstancedStaticMeshComponent>')));
    const twin = calls(copy.slice(copy.indexOf('NewObject<UInstancedStaticMeshComponent>'), copy.indexOf('Own->RegisterComponent();') + 30));
    expect(made).toEqual(['SetupAttachment', 'SetStaticMesh', 'SetMaterial', 'SetCollisionEnabled', 'SetCanEverAffectNavigation', 'SetEvaluateWorldPositionOffset', 'SetCastShadow', 'SetCullDistances', 'RegisterComponent']);
    expect(twin).toEqual(made);
    // (the wind's offset is off on a fallen thing alone: the plates of roots keep theirs, as LayThings makes them)
    expect(copy).toMatch(/if \(bFelled\)\s*\{\s*Own->SetEvaluateWorldPositionOffset\(false\);\s*\}/);
    expect(look).toMatch(/for \(const TWeakObjectPtr<UInstancedStaticMeshComponent>& Standing : ToppleStanding\)\s*\{\s*WarmCopy\(Standing\.Get\(\), true\);\s*\}/);
    expect(look).toContain('WarmCopy(RootPlates, false);');
    // (the field's own copies are only read: a pointer they cannot be changed by)
    expect(copy.startsWith('bool ALandBattle::WarmCopy(const UInstancedStaticMeshComponent* Like, bool bFelled)')).toBe(true);
    expect(battleHead).toContain('bool WarmCopy(const UInstancedStaticMeshComponent* Like, bool bFelled);');
    // (moved as KnockDown moves a thing going over)
    expect(field).toMatch(/Copies->UpdateInstanceTransform\(K\+\+, FTransform\([^;]+\), true, false, true\);/);
    expect(topple.slice(topple.indexOf('void ALandBattle::KnockDown()'))).toMatch(/UpdateInstanceTransform\([^;]+, true, false, true\);/);
    // (never more of them than a field has kinds)
    expect(number('CopiesMost')).toBeLessThanOrEqual(16);
    expect(copy).toContain('WarmCopies.Num() >= LandWarm::CopiesMost');
  });

  it('goes with the eye, steps for its first frames, and is taken down once the frames are quick again or at its longest', () => {
    // (placed whenever the eye has moved or turned, so that what hangs behind the lens stays behind it)
    expect(field).toContain('const bool bMoved = bStep || bHungNew || !At.Equals(WarmAt, 0.5) || !Turned.Equals(WarmTurned, 0.01);');
    expect(field).toContain('if (bMoved || bWarmTwinsMoving)');
    expect(field).toContain('Mesh->SetWorldLocationAndRotation(At, Turned);');
    // (the step is 4 cm: the bounds hold the eye by metres)
    expect(field).toMatch(/\(\(WarmFrames & 1\) \? 0\.04 : -0\.04\) \* UnitsPerMetre/);
    expect(number('Moves')).toBeGreaterThanOrEqual(8);
    // (the air battle's own bar for an opening's end)
    expect([number('Least'), number('Most'), number('QuickWanted'), number('QuickMs')]).toEqual([1, 8, 8, 80]);
    expect(field).toContain('if (Hung >= LandWarm::Most)');
    // (it steps to its twelfth frame: WarmStepTo is Moves from the battle's opening and the shelf's first frame, and only a
    // twin hung late, with tc.Speed.WarmTwins, sets it further on)
    expect(field).toContain('const bool bStep = WarmFrames <= WarmStepTo;');
    expect(field).toContain('WarmFrames > WarmStepTo + 2 && WarmQuick >= LandWarm::QuickWanted && Hung >= LandWarm::Least');
    expect(begin).toContain('WarmStepTo = LandWarm::Moves;');
    expect(warm.match(/\bWarmStepTo = [^;]+;/g)).toEqual(['WarmStepTo = LandWarm::Moves;', 'WarmStepTo = LandWarm::Moves;', 'WarmStepTo = WarmFrames + LandWarm::Moves;']);
    // (taken down whole, here and before a new battle on the same actor)
    for (const part of [done, begin]) {
      expect(part.match(/->DestroyComponent\(\);/g)).toHaveLength(3);
      expect(part).toContain('WarmSheets.Reset();');
      expect(part).toContain('WarmCopies.Reset();');
      expect(part).toContain('WarmTwins.Reset();');
    }
    // (the lists are the collector's to see while they hang)
    expect(battleHead).toMatch(/UPROPERTY\(\)\s*TArray<TObjectPtr<UProceduralMeshComponent>> WarmSheets;/);
    expect(battleHead).toMatch(/UPROPERTY\(\)\s*TArray<TObjectPtr<UInstancedStaticMeshComponent>> WarmCopies;/);
  });
});

// (the game's own words for its line, filled as its UE_LOG would fill them)
const written = (values: (number | string)[]): string => {
  const at = warm.indexOf('TEXT("Land battle: the opening hung');
  expect(at).toBeGreaterThan(0);
  const format = warm.slice(at + 6, warm.indexOf('")', at));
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
const hungLine = written([7, 3, 1.418, 61, 484.2, 'the frames quick again', 'M_LandArmour, M_BattlePuffsSoft (no shadow) (custom depth), M_LandMen']);

describe('the night\'s reader of pipelines made late knows the opening\'s shelf', () => {
  it('reads the game\'s own line of it', () => {
    expect(hungLine).toBe('Land battle: the opening hung 7 sheets and 3 fallen copies round the eye for 1.42 s (61 frames, the slowest 484 ms; the frames quick again), so that the fight finds their paints ready: M_LandArmour, M_BattlePuffsSoft (no shadow) (custom depth), M_LandMen. (tc.Speed.WarmField 0: none, as before)');
    expect(hungLine.match(pattern('HUNG'))?.slice(1)).toEqual(['7', '3', '1.42', '61', '484', 'the frames quick again', 'M_LandArmour, M_BattlePuffsSoft (no shadow) (custom depth), M_LandMen']);
    // (the two ends the game gives it, and a shelf with nothing on it)
    expect(done).toContain('WarmNames.IsEmpty() ? TEXT("none") : *WarmNames');
    expect(field.match(/WarmFieldDone\(TEXT\("([^"]+)"\)\);/g)).toEqual(['WarmFieldDone(TEXT("hung its longest"));', 'WarmFieldDone(TEXT("the frames quick again"));']);
    expect(pattern('HUNG').test(written([0, 0, 8.0, 412, 96, 'hung its longest', 'none']))).toBe(true);
    // (the field's own opening line is no shelf, and the shelf's no opening)
    const opened = 'Land battle: field opened: the ground built in 0.60 s and laid in 2.03 s, the men in 0.29 s (0), the tanks in 0.54 s (0)';
    expect(pattern('HUNG').test(opened)).toBe(false);
    expect(pattern('OPENED').test(hungLine)).toBe(false);
    expect(pattern('OPENED').test(opened)).toBe(true);
    expect(battle).toContain('TEXT("Land battle: %s opened: the ground built in %.2f s and laid in %.2f s');
  });
});

const python = spawnSync('python3', ['--version']).status === 0;

describe.runIf(python)('the night\'s reader counts what the shelf took out of the fight', () => {
  // A made-up profile, its header row at the end as Unreal writes it: the field opens at row 100; pipelines are made
  // at rows 102 to 104 (the field's own), 140 and 141 (a second after) and 300 and 301 (in the fight).
  const columns = ['FrameTime', 'PSO/PSOMisses', 'PSO/PSOComputeMisses', 'PSO/GraphicsPSOHitch', 'PSO/GraphicsPSOHitchTime', 'Shaders/NumShadersCreated', 'Shaders/NumShaderMapsUsedForRendering'];
  const late: Record<number, [number, number, number, number]> = {
    102: [120, 3, 4, 2], 103: [90, 2, 3, 1], 104: [60, 1, 1, 0],
    140: [220, 4, 5, 2], 141: [180, 2, 2, 0],
    300: [150, 2, 3, 1], 301: [70, 1, 0, 0],
  };
  const rows: string[] = [];
  let shaders = 50;
  let paints = 20;
  for (let row = 0; row < 400; ++row) {
    const [ms, pipes, made, drawn] = late[row] ?? [16.7, 0, 0, 0];
    shaders += made;
    paints += drawn;
    rows.push([ms, pipes, 0, ms > 100 ? 1 : 0, ms > 100 ? ms - 16.7 : 0, shaders, paints].join(','));
  }
  const tag = (frame: number, text: string): string => `[2026.12.24-13.40.${String(10 + Math.floor(frame / 60)).padStart(2, '0')}:000][${String(frame % 1000).padStart(3, ' ')}]${text}`;
  const lines = (shelf: boolean): string[] => [
    tag(0, 'LogCsvProfiler: Display: CSVEvent "GC" [Frame 0]'),
    tag(100, 'LogTheater: Display: Land battle: field opened: the ground built in 0.60 s and laid in 2.03 s, the men in 0.29 s (0), the tanks in 0.54 s (0)'),
    ...(shelf ? [tag(160, `LogTheater: Display: ${hungLine}`)] : []),
    tag(298, 'LogTheater: Display: Land battle: the film cuts at 9.74 s of battle: a track shot of 43'),
  ];
  const read = (shelf: boolean): string => {
    const folder = mkdtempSync(join(tmpdir(), 'warm-'));
    const csv = join(folder, 'run.csv');
    const log = join(folder, 'run.log');
    writeFileSync(csv, [...rows, columns.join(',')].join('\n') + '\n');
    writeFileSync(log, lines(shelf).join('\n') + '\n');
    const out = spawnSync('python3', ['-I', tool, csv, log], { encoding: 'utf8' });
    expect(out.status, out.stderr).toBe(0);
    return out.stdout;
  };

  it('without a shelf, what came a second after the field is the fight\'s', () => {
    const out = read(false);
    expect(out).toContain('As the field came up (its first 30 frames, after the load): 6 pipelines');
    expect(out).toContain('In the battle after that (what a player sees as freezes): 9 pipelines in 2 bursts (10 shaders made, 3 materials first drawn)');
    expect(out).toContain('(no shelf hung at the opening: tc.Speed.WarmField off, or a game without it)');
    // (each burst with the shaders made and the materials first drawn in it)
    expect(out).toMatch(/102-104\s.*\s8\/3\s+the field opened \(2\)/);
    expect(out).toMatch(/140-141\s.*\s7\/2\s+the field opened \(40\)/);
    expect(out).toMatch(/300-301\s.*\s3\/1\s+the film's cut to a track shot of 43 \(battle 9\.74 s\) \(2\)/);
  });

  it('with a shelf, every burst until it came down is the opening\'s, and the line of it is printed', () => {
    const out = read(true);
    expect(out).toContain('As the field came up (its first 30 frames, after the load, and until the opening\'s shelf came down at row 160): 12 pipelines');
    expect(out).toContain('In the battle after that (what a player sees as freezes): 3 pipelines in 1 bursts (3 shaders made, 1 materials first drawn)');
    expect(out).toContain('The opening\'s shelf (tc.Speed.WarmField): 7 sheets and 3 fallen copies hung 1.42 s, 61 frames, the slowest 484 ms (the frames quick again): M_LandArmour, M_BattlePuffsSoft (no shadow) (custom depth), M_LandMen');
  });
});

describe('the Mac\'s list times the cure beside the run without it', () => {
  it('flies the same billed step run with the switch on, right after the run without, and only in a game that has it', () => {
    // (one launch for both pieces: the name first, then any words more)
    expect(night).toMatch(/^pipes\(\) \{ local c b n="\$1" G=\(/m);
    expect(night).toContain('price "$n" "-TheaterSteps=$S/vinnitsa.steps.txt" "$@"; c=$?');
    // (the run without it says so by name: the ship list sets the switch on, and a word on the command line outranks it)
    expect(night).toContain('speed-pipes-vin) if has "tc.Speed.WarmField" Campaign/TheaterSpeed.cpp; then once "$NOW$n" pipes "$n" "-TheaterSet=tc.Speed.WarmField=0$TELL"; else once "$NOW$n" pipes "$n"; fi;;');
    expect(night).toContain('speed-warm-vin) if has "tc.Speed.WarmField" Campaign/TheaterSpeed.cpp; then once "$NOW$n" pipes "$n" "-TheaterSet=tc.Speed.WarmField=1$TELL"');
    expect(speed).toContain('Variable->Set(*Value, ECVF_SetByConsole);');
    expect(readFileSync(`${source}/Release2Ship.cpp`, 'utf8')).toContain('Variable->Set(bOn ? 1 : 0, ECVF_SetByCode);');
    expect(night).toMatch(/else out "\$n" "this game has no tc\.Speed\.WarmField yet"; fi;;/);
    const order = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m);
    expect(order).not.toBeNull();
    const names = order![1].split(' ');
    expect(names[names.indexOf('speed-pipes-vin') + 1]).toBe('speed-warm-vin');
    // (and says in its head what the piece is for)
    expect(night).toMatch(/^#   speed-warm-vin +5 min +DOES THE CURE WORK/m);
    expect(names).toHaveLength(37);
    expect(night).toContain('thirty-seven pieces');
  });

  it('flies it once more with the lean ways on, whose own proxies a plain sheet may not cover', () => {
    // (the lean ways as the game at hand has them, in the one word -TheaterSet reads)
    expect(night).toMatch(/^LEAN="-TheaterLookTime=base\|leantracks:tc\.Speed\.LeanTracks=1"; LEANALL="tc\.Speed\.LeanTracks=1"$/m);
    expect(night).toContain('once "$NOW$n" pipes "$n" "-TheaterSet=tc.Speed.WarmField=1$TELLSTILL,$LEANALL"');
    expect(night).toMatch(/speed-warmlean-vin\) if ! has "tc\.Speed\.WarmField" Campaign\/TheaterSpeed\.cpp; then out "\$n" "this game has no tc\.Speed\.WarmField yet"\n +elif has "tc\.Speed\.LeanTracks" Campaign\/TheaterSpeed\.cpp; then once /);
    const names = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m)![1].split(' ');
    // (after the lean ways' own pieces, which say whether they are worth switching on at all)
    expect(names.indexOf('speed-warmlean-vin')).toBeGreaterThan(names.indexOf('speed-lean-gen'));
    expect(names.indexOf('speed-warmlean-vin')).toBeGreaterThan(names.indexOf('speed-warm-vin'));
    expect(night).toMatch(/^#   speed-warmlean-vin 5 min DOES THE CURE HOLD WITH THE LEAN WAYS/m);
  });
});
