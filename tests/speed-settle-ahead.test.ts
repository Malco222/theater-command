// tc.Speed.SettleAhead (the 3D game's land battles): a piece of torn ground (shell holes, vehicles' marks, dug earth) that
// has settled is worked out for its static mesh on another core, and the game's own thread only lays it. Settling was the
// commonest stutter of all on the Mac: the worst job in seven of ten five-second windows with a long frame (24 December
// 2026). That the same ground is laid, to the bit, and each piece drawn once in every frame, Tools/settle_ahead/run.sh plays
// with the game's own code; held here: off as it comes, what the other core may touch, and the Mac's flight that times it.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { execFileSync } from 'node:child_process';
// @ts-ignore
import { existsSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const read = (name: string): string => readFileSync(`${root}/${name}`, 'utf8');
const battle = read('Source/TheaterCommand/Battle/LandBattle.cpp');
const state = read('Source/TheaterCommand/Battle/LandBattleState.h');
const speed = read('Source/TheaterCommand/Campaign/TheaterSpeed.cpp');
const night = read('Tools/speed_night/night-speed.sh');
const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  expect(a, from).toBeGreaterThan(-1);
  const b = text.indexOf(to, a + from.length);
  expect(b, to).toBeGreaterThan(a);
  return text.slice(a, b);
};
const ahead = between(battle, 'ALandBattle::TornMadeAhead(', '\n}\n');
const settle = between(battle, 'void ALandBattle::SettleTorn()', '\n}\n');
const worker = between(ahead, 'Async(EAsyncExecution::ThreadPool, [', '\n\t});');

describe('torn ground settled ahead on another core', () => {
  it('is off unless asked for, with no row on the ship list until the Mac has timed it', () => {
    expect(speed).toMatch(/CVarSettleAhead\(\s*TEXT\("tc\.Speed\.SettleAhead"\), 0,/);
    expect(speed).toMatch(/bool SettleAhead\(\)\s*\{\s*return CVarSettleAhead\.GetValueOnGameThread\(\) != 0;/);
    expect(read('Source/TheaterCommand/Release2Ship.cpp')).not.toContain('SettleAhead');
    // (asked once a frame, and nothing asked of the other cores but behind it)
    expect(battle.match(/TheaterSpeed::SettleAhead\(\)/g)).toHaveLength(1);
    expect(battle.match(/TornMadeAhead\(/g)).toHaveLength(2);
    expect(settle).toMatch(/if \(bAhead && M && Proc && !M->Empty\(\)\)\s*\{\s*Ahead = TornMadeAhead\(\*Piece, PieceKey, \*M\);/);
  });

  it('gives the other core copies of its own, and nothing of the battle, the engine or the switches', () => {
    expect(worker).toMatch(/^Async\(EAsyncExecution::ThreadPool, \[Of = Asked, U = UnitsPerMetre\]\(\)/);
    for (const word of ['this', 'State', 'S.', 'Piece', 'ThinOf', 'LooseFaces', 'TheaterSpeed::', 'NewObject', 'UE_LOG', 'StraightMesh::Finish', 'StraightMesh::Build']) {
      expect(worker, word).not.toContain(word);
    }
    // (the same makers as the way before it, so the same mesh)
    for (const word of ['LandCraterFar::Bare(', 'StraightMesh::Prepare(', 'LandParts::GroundLevelsFar(', 'LandParts::GroundLevels(']) expect(worker, word).toContain(word);
    const record = between(state, 'struct FLandTornAhead', '\n};');
    expect(record).toContain('LandField::Mesh Whole, Bare;');
    expect(record).toContain('LandField::ThinPaint WholePaint, BarePaint;');
    // (held by both, so a battle that ends first leaves it to finish)
    expect(state).toContain('TArray<TSharedPtr<FLandTornAhead, ESPMode::ThreadSafe>> TornAhead;');
  });

  it('lets go what is torn again meanwhile, asks two pieces at once, and draws a piece as it was sent until it is laid', () => {
    expect(settle).toMatch(/return !bAhead \|\| !Of \|\| !Of->bHot \|\| Of->ChangedAt != Asked->Of;/);
    expect(settle.indexOf('S.TornAhead.RemoveAllSwap(')).toBeLessThan(settle.indexOf('TornMadeAhead('));
    expect(ahead).toMatch(/constexpr int32 AtOnce = 2;[^\n]*\n\s*if \(S\.TornAhead\.Num\(\) >= AtOnce\)\s*\{\s*return nullptr;/);
    // (left hot, its procedural section with it, until its buffers are there)
    expect(settle).toMatch(/if \(!Ahead\.IsValid\(\)\)\s*\{\s*\+\+I;\s*continue;[^\n]*\n\s*\}\s*\}\s*Piece->bHot = false;/);
  });

  it('has its cloud test, which plays the settling as it stands', () => {
    for (const name of ['run.sh', 'settle_cut.py', 'settle_stub.h', 'settle_test.cpp']) expect(existsSync(`${root}/Tools/settle_ahead/${name}`), name).toBe(true);
    const cut = read('Tools/settle_ahead/settle_cut.py');
    for (const word of ['ALandBattle::TornMadeAhead(', 'ALandBattle::SettleTorn()', 'struct FLandTornAhead']) expect(cut, word).toContain(word);
  });
});

describe('a mirrored picture\'s side in the straight way\'s points', () => {
  it('is 1 unless its maker says otherwise, and turns the third way alone', () => {
    expect(read('Source/TheaterCommand/Battle/StraightMesh.h')).toContain('float Side = 1.0f;');
    expect(read('Source/TheaterCommand/Battle/StraightMesh.cpp')).toContain('Ways.SetVertexTangents(I, P.Along, FVector3f::CrossProduct(P.Normal, P.Along).GetSafeNormal() * P.Side, P.Normal);');
  });
});

describe('the Mac\'s flight that times it', () => {
  it('takes a third turn in speed-straight-nor, in a game that has the switch', () => {
    const piece = between(night, '\nstraight() {', '\n# things wholly hidden');
    expect(piece).toContain('turns="base|old:tc.Speed.StraightMesh=0"; has "tc.Speed.SettleAhead" Campaign/TheaterSpeed.cpp && turns="$turns|ahead:tc.Speed.SettleAhead=1";');
    // (and a fourth: the battle's news over the cores, the next commonest hitch)
    expect(piece).toContain('has "tc.Speed.NewsCores" Campaign/TheaterSpeed.cpp && turns="$turns|news:tc.Speed.NewsCores=1";');
    expect(piece).toContain('-TheaterSet=tc.Speed.StraightMesh=1 "-TheaterLookTime=$turns"');
  });

  it('is read by setting: the frames held up, and what the settling cost in the windows wholly inside a setting\'s turns', () => {
    const at = (s: number): string => `[2026.12.27-04.${String(Math.floor(s / 60)).padStart(2, '0')}.${String(Math.floor(s % 60)).padStart(2, '0')}:000][  1]LogTheater: Display: `;
    const jobs = (mean: string, worst: string): string => `Speed: ms a frame (jobs inside others are counted in both): PlayerTick 8.00 (worst 30.0), LandSettleTorn ${mean} (worst ${worst}), LandPumpLive 0.30 (worst 14.2), Slate 0.10 (worst 1.0)`;
    const lines = [
      [0, 'Whole look timing: begun, 3 settings'],
      [6, jobs('0.20', '1.5')], // (wholly in base's turn)
      [10, 'Whole look timing: window 1, base: 50.0 frames a second'],
      [11, jobs('9.00', '99.0')], // (half in each: nobody's)
      [14, 'Speed: a long frame, 45 ms (game thread 44 ms): LandSettleTorn 21.5, PlayerTick 30.0'],
      [16, jobs('1.40', '21.5')],
      [20, 'Whole look timing: window 2, old: 45.0 frames a second'],
      [26, jobs('0.05', '0.4')],
      [29, 'Land battle: torn ground settled ahead (tc.Speed.SettleAhead): 12 of 12 pieces made ready on another core, 1.10 ms each there (the longest 2.0); the game\'s own thread at most 0.40 ms a frame on laying pieces'],
      [30, 'Whole look timing: window 3, ahead: 51.0 frames a second'],
    ] as const;
    const folder = mkdtempSync(join(tmpdir(), 'settle-'));
    try {
      const log = join(folder, 'speed-straight-nor.log');
      writeFileSync(log, lines.map(([s, said]) => at(s) + said).join('\n') + '\n');
      const out = execFileSync('python3', ['-I', `${root}/Tools/speed_night/settle.py`, log], { encoding: 'utf8' });
      expect(out).toMatch(/\n {4}base +settling none in 10 s; in all 0\.20 ms a frame, worst frame 1\.5 at the middle of 1 windows, 1\.5 of all\n/);
      expect(out).toMatch(/\n {4}old +settling 1 in 10 s \(6\.0 a minute\), mean 21\.5 ms, worst 21\.5; in all 1\.40 ms a frame, worst frame 21\.5 /);
      expect(out).toMatch(/\n {4}ahead +settling none in 10 s; in all 0\.05 ms a frame, worst frame 0\.4 /);
      expect(out).toMatch(/\n {4}ahead +the news none in 10 s; in all 0\.30 ms a frame, worst frame 14\.2 /);
      expect(out).toContain('ahead: 1 lines of it; the last: 12 of 12 pieces made ready on another core');
    } finally {
      rmSync(folder, { recursive: true, force: true });
    }
  });
});
