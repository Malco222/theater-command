// tc.Speed.QuickField (the speed thread, 25 December 2026): what is done on more than one core between the click on a land
// battle and its field, the one long frame of 3 to 8 s in which the campaign's map stands still on the Mac. The sum of
// 1 the soldiers' files read ahead (Battle/LandSoldiers), 2 the ground shaped by many hands (LandField::Field::Share),
// 4 its meshes and its things' worked out over the cores, 8 the vehicles' models read over them. Held here: 0 as it comes with no row on the ship list, the old way
// whole behind each part, nothing of the engine's objects touched from another core, and the words the night's reader goes
// by. That the ground, the meshes and the men come out the same to the bit: Tools/quick_field/run.sh.
// @ts-ignore (node's own modules)
import { execFileSync } from 'node:child_process';
// @ts-ignore
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const game = 'unreal/TheaterCommand';
const source = (path: string): string => readFileSync(`${game}/Source/TheaterCommand/${path}`, 'utf8');
const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  expect(a, from).toBeGreaterThan(-1);
  const b = text.indexOf(to, a + from.length);
  expect(b, to).toBeGreaterThan(a);
  return text.slice(a, b);
};
const speed = source('Campaign/TheaterSpeed.cpp');
const battle = source('Battle/LandBattle.cpp');
const soldiers = source('Battle/LandSoldiers.cpp');
const field = between(battle, '\nvoid ALandBattle::LayField()\n', '\nvoid ALandBattle::LayThings()\n');
const things = between(battle, '\nvoid ALandBattle::LayThings()\n', '\nvoid ALandBattle::');
const men = between(battle, '\nvoid ALandBattle::MakeMen()\n', '\nvoid ALandBattle::');
const armour = between(battle, '\nvoid ALandBattle::MakeArmour()\n', '\nvoid ALandBattle::');
const kit = source('Battle/LandKit.cpp');
const night: string = readFileSync(`${game}/Tools/speed_night/night-speed.sh`, 'utf8');
/** The bodies of a text's ParallelFor calls, each to the line that closes it. */
const aside = (text: string): string[] => text.split('ParallelFor(').slice(1).map((rest) => rest.slice(0, rest.search(/\n\t+\}, |\}, EParallel/) + 1));

describe('a land battle\'s field made ready over the cores', () => {
  it('is off unless asked for, with no row on the ship list until the Mac has timed it', () => {
    expect(speed).toMatch(/CVarQuickField\(\s*TEXT\("tc\.Speed\.QuickField"\), 0,/);
    expect(speed).toMatch(/int32 QuickField\(\)\s*\{\s*return CVarQuickField\.GetValueOnGameThread\(\);/);
    expect(source('Release2Ship.cpp')).not.toContain('tc.Speed.QuickField');
    expect(source('Campaign/TheaterSpeed.h')).toContain(' *   tc.Speed.QuickField   0 (default).');
  });

  it('does each of its four parts under its own figure, and all of them where they stood', () => {
    expect(battle).toMatch(/if \(QuickField & 1\)\s*\{/);
    expect(battle).toMatch(/if \(QuickField & 2\)\s*\{\s*Lay\.Share = /);
    expect(field).toMatch(/if \(bStaticTiles && \(TheaterSpeed::QuickField\(\) & 4\)\)/);
    expect(things).toContain('const bool bQuick = (TheaterSpeed::QuickField() & 4) != 0;');
    expect(armour).toContain('const bool bQuick = (TheaterSpeed::QuickField() & 8) != 0;');
    expect(battle.match(/TheaterSpeed::QuickField\(\)/g)).toHaveLength(4);
    // (nobody else shares the ground out, so without the figure it is one hand's as before)
    expect(battle.match(/\.Share = /g)).toHaveLength(1);
    // (on one core the same loop runs in its own order on the game thread)
    expect(things).toContain('EParallelForFlags::ForceSingleThread');
  });

  it('reads a soldier\'s file by one function whether ahead or not, and here where none was read ahead', () => {
    expect(men).toContain('S.SoldiersAhead && S.SoldiersAhead->Fits(How) ? std::move(S.SoldiersAhead) : nullptr;');
    expect(men).toContain('const LandSoldiers::FMan Man = Early ? MoveTemp(*Early) : LandSoldiers::Read(Army, How);');
    expect(men).toContain('Early ? MoveTemp(*Early) : LandSoldiers::ReadTwin(Army, How, *Own, DetailArmies.Contains(Army));');
    expect(men.indexOf('Ahead->Wait();')).toBeLessThan(men.indexOf('Ahead->Man(Army)'));
    const task = between(soldiers, 'UE::Tasks::Launch(', '\n\t\t});');
    expect(task).toContain('LandSoldiers::Read(To->Army, As)');
    expect(task).toContain('LandSoldiers::ReadTwin(To->Army, As, *To->Man->File, To->Man->bDetail)');
    // (never left running behind a battle that is gone)
    expect(soldiers).toMatch(/LandSoldiers::FAhead::~FAhead\(\)\s*\{\s*Wait\(\);\s*\}/);
    expect(source('Battle/LandBattleState.h')).toContain('std::unique_ptr<LandSoldiers::FAhead> SoldiersAhead;');
  });

  it('reads the vehicles\' models over the cores only while the battle opens, and asks the engine for their sheets before', () => {
    const run = armour.indexOf('Armour->SetRun([]'), load = armour.indexOf('Armour->Load(S.RecText'), back = armour.indexOf('Armour->SetRun(LandKit::Battle::RunFn());');
    expect(armour.slice(run - 40, run)).toMatch(/if \(bQuick\)\s*\{\s*$/);
    expect(load).toBeGreaterThan(run);
    expect(back).toBeGreaterThan(load);
    // (LoadLook, on the caller's thread, asks for the text, the sheet and the coat, and only notes the rest; one that turns
    // up in the fight it reads itself, as before)
    const look = between(kit, 'bool Battle::LoadLook(', 'bool Battle::ReadAsked(');
    expect(look.indexOf('Skins(File, SkinBytes)')).toBeLessThan(look.indexOf('if (Asking)'));
    expect(look).toMatch(/if \(!Look\.Load\(Text, D, Why, bHasSkin \? &SkinBytes : nullptr(, bHasFar \? &FarBytes : nullptr)?\)\)/);
    // (a second picture of hers, the far paint's, goes to the cores with the first)
    if (look.includes('&FarBytes')) expect(look).toContain('Its.Far = std::move(FarBytes);');
    const read = between(kit, 'bool Battle::ReadAsked(', 'bool ReadFireOdds(');
    for (const word of ['Skins(', 'OwnCoat', 'OwnMachine', 'Reader(']) expect(read, word).not.toContain(word);
    expect(kit).toContain('Asking = Run ? &Ahead : nullptr;');
  });

  it('touches no object of the engine\'s from another core', () => {
    // (a file's bytes and the clock are all the soldiers' reading asks of the engine: no switch, no log, no object)
    for (const word of ['UE_LOG', 'NewObject', 'LoadObject', 'FCommandLine', 'TheaterSpeed::', 'WholeLook::', 'LandParts::OnTrial', 'UMaterial']) expect(soldiers, word).not.toContain(word);
    // (the kinds are sorted by a function with a name, between the sample and its call)
    const sort = between(things, 'const auto SortKind = ', 'ParallelFor(Kinds, SortKind, Hands);');
    expect(sort).toContain('FKindSorted& Its = Sorted[Kind];');
    const loops = [...aside(field), ...aside(things), sort];
    expect(loops.filter((l) => l.includes('StraightMesh::Prepare('))).toHaveLength(2);
    expect(loops.length).toBeGreaterThanOrEqual(6); // (the thin paint, the ground's meshes, the clutter, the kinds' call and what it calls, their meshes)
    for (const loop of loops) {
      for (const word of ['NewObject', 'UE_LOG', 'StraightMesh::Finish', 'StraightMesh::Build', 'TheaterSpeed::', 'SetStaticMesh', 'AddInstance', 'RegisterComponent', 'CreateDynamicMaterialInstance']) {
        expect(loop, word).not.toContain(word);
      }
    }
  });

  it('hands a mesh filled ahead to the one that asks for it, once, and makes the rest as before', () => {
    expect(field).toContain('FilledAt.Find(&M)');
    expect(things).toMatch(/LandParts::ThingMesh\([^;]*Filled/);
    expect(field).toMatch(/LandParts::GroundMeshOf\([^;]*Filled/);
    // (a thing's, a piece of ground's, and since tc.Speed.SettleAhead a piece of ground's with a far level)
    expect(battle.match(/StraightMesh::Finish\(\*Made, MoveTemp\(\*Filled\)\)/g)).toHaveLength(3);
  });
});

describe('the night\'s launch that times it', () => {
  const piece = between(night, '\nlandopen() {', '\n# every picture of the project made ready once');

  it('is one more way of speed-landopen, in a game that has the switch', () => {
    expect(piece).toContain('has "tc.Speed.QuickField" Campaign/TheaterSpeed.cpp && quick=tc.Speed.StraightCloth=1,tc.Speed.BattleCard=0,tc.Speed.QuickField=15;');
    expect(piece).toContain('$TELLSTILL" $quick "$bare"; do');
    expect(piece).toContain('*QuickField=15) told+=("$n-$i=the field over the cores");;');
  });

  it('is read by the words the game writes', () => {
    const said: [string, string][] = [
      ['Land battle: %d soldier files and their gore twins read while the ground was shaped (tc.Speed.QuickField): %.2f s of work on the other cores, %.2f s waited for',
        'Land battle: 10 soldier files and their gore twins read while the ground was shaped (tc.Speed.QuickField): 1.61 s of work on the other cores, 0.12 s waited for'],
      ['Land battle: %d of those meshes were filled over the cores first, in %.2f of those seconds (tc.Speed.QuickField)',
        'Land battle: 462 of those meshes were filled over the cores first, in 0.21 of those seconds (tc.Speed.QuickField)'],
      ["Land battle: the ground's things by their parts, ms: the clutter sampled %.0f, before those seconds; in them the kinds sorted %.0f, the meshes' buffers filled ahead %.0f%s, the meshes %.0f, their copies' places %.0f, the copies handed over %.0f, the rest %.0f",
        "Land battle: the ground's things by their parts, ms: the clutter sampled 31, before those seconds; in them the kinds sorted 12, the meshes' buffers filled ahead 44 over the cores (tc.Speed.QuickField), the meshes 90, their copies' places 60, the copies handed over 300, the rest 15"],
      ['Land battle: %s opened: the ground built in %.2f s and laid in %.2f s, the men in %.2f s (%d), the tanks in %.2f s (%d)%s',
        'Land battle: normandy-1944 opened: the ground built in 0.61 s and laid in 1.02 s, the men in 0.31 s (412), the tanks in 0.40 s (11)'],
      ['Land battle: %d models of tanks, guns and lorries read and painted in %.0f ms%s',
        'Land battle: 9 models of tanks, guns and lorries read and painted in 118 ms over the cores (tc.Speed.QuickField)'],
    ];
    said.push(said.splice(3, 1)[0]); // (the opened line is the last of them)
    for (const [words] of said) expect(battle, words).toContain(words);
    const out = mkdtempSync(join(tmpdir(), 'quick-'));
    const say = (s: string, words: string): string => `[2026.12.25-04.17.${s}][  1]LogTheater: Display: ${words}\n`;
    writeFileSync(join(out, 'q.log'), say('10:000', 'Land battle (live): normandy-1944: the rules are opening it') + said.map(([, line]) => say('13:100', line)).join('')
      + say('13:110', 'Speed: a long frame, 3100 ms (game 3100.0, draw 1.0, graphics chip 1.0 ms)') + say('24:000', 'the end'));
    try {
      const read: string = execFileSync('python3', ['-I', `${game}/Tools/speed_night/landopen.py`, out, 'q=the field over the cores'], { encoding: 'utf8' });
      expect(read).toMatch(/the field over the cores +3\.1 s /);
      expect(read).toContain('before the field: the ground shaped 0.61 s, the men 0.31, the tanks 0.40 (9 models in 118 ms), the field laid 1.02');
      expect(read).toContain("of the laying, ms: the clutter sampled 31, the things' kinds sorted 12, their buffers filled ahead 44, their meshes 90, the copies' places 60, the copies handed over 300, the rest 15");
      expect(read).toContain('over the cores (tc.Speed.QuickField): 10 soldier files read while the ground was shaped, 1.61 s of work, 0.12 s waited for; 462 ground meshes filled in 0.21 s');
    } finally {
      rmSync(out, { recursive: true, force: true });
    }
  });
});
