// How a land battle the player fights opens (the speed thread, 25 December 2026). In the Mac's logs of 24 December 26 of
// them: from the click the campaign's map stood still 3 to 8 s, the field showed for a third of a second and stood still
// again three to seven times. Two switches go at it, both 0 as they come and set on by their rows of the ship list
// (Brian's card of 25 December, "Show the name and date"): tc.Speed.StraightCloth makes the dressed men's
// meshes over all the cores (shorter), tc.Speed.BattleCard stands a title card before it until the picture runs (hidden,
// and the first of these switches the player sees). Held here: each on by its row alone, the old ways whole behind them,
// nothing of the battle lost behind the card, its rule played over the Mac's own openings, and the night's piece that
// times them. The meshes point by point: Tools/straight_cloth/run.sh. The card drawn: Tools/battle_card/run.sh.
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
const cloth = source('Battle/LandCloth.cpp');
const card = source('Battle/LandBattleCard.cpp');
const live = source('Battle/LandBattleLive.cpp');
const battle = source('Battle/LandBattle.cpp');
const night: string = readFileSync(`${game}/Tools/speed_night/night-speed.sh`, 'utf8');
const compiler = ['g++', 'clang++'].find((c) => {
  try { execFileSync(c, ['--version'], { stdio: 'ignore' }); return true; } catch { return false; }
});

describe('a land battle\'s opening', () => {
  it('has both switches off as they come, and each set on by one row of the ship list, by Brian\'s card', () => {
    const rows = source('Release2Ship.cpp').split('\n');
    for (const [name, id] of [['StraightCloth', 'straightcloth'], ['BattleCard', 'battlecard']]) {
      expect(speed).toMatch(new RegExp(`CVar${name}\\(\\s*TEXT\\("tc\\.Speed\\.${name}"\\), 0,`));
      expect(speed).toMatch(new RegExp(`bool ${name}\\(\\)\\s*\\{\\s*return CVar${name}\\.GetValueOnGameThread\\(\\) != 0;`));
      const own = rows.filter((line) => line.includes(`tc.Speed.${name}`));
      expect(own).toHaveLength(1);
      expect(own[0]).toMatch(new RegExp(`^\\t\\t\\{ TEXT\\("${id}"\\), EKind::Variable, TEXT\\("Speed: [^"]+"\\), TEXT\\("[^"]{80,}Off: [^"]+"\\), TEXT\\("tc\\.Speed\\.${name}"\\), true, TEXT\\("ON by `));
      expect(own[0]).toContain('card of 25 Dec 2026 15:09Z');
      const entry = between(source('Campaign/TheaterSpeed.h'), ` *   tc.Speed.${name} `, name === 'BattleCard' ? ' *   tc.Speed.QuickField ' : ' *   tc.Speed.BattleCard ');
      expect(entry).toContain(`the ship list's row "${id}" sets it on`);
    }
  });
});

describe('the dressed men\'s meshes over the cores', () => {
  it('are worked out ahead under the switch only, and what is not there is made the old way', () => {
    expect(cloth).toMatch(/if \(TheaterSpeed::StraightCloth\(\)\)\s*\{\s*MakeReady\(Men\);\s*\}/);
    expect(cloth.match(/MakeReady\(Men\)/g)).toHaveLength(1);
    // (bodies and heads, then helmets: the mesh from what is ready, and where there is none the shape and MeshOf)
    const body = between(cloth, 'UStaticMesh* ClothMesh(', 'struct FLandCloth::FReady');
    expect(body).toMatch(/AheadMesh\(Owner, Ready, Ink\);\s*if \(!Mesh\)\s*\{[\s\S]*ClothShape\([\s\S]*Mesh = MeshOf\(Owner, S, Ink, U\);/);
    const hat = cloth.slice(cloth.indexOf('bool FLandCloth::MakeHat('));
    expect(hat).toMatch(/AheadMesh\(Owner\.Get\(\), Filled, Ink\.Get\(\)\);[\s\S]*if \(!Mesh\)\s*\{[\s\S]*HatShape\([\s\S]*Mesh = MeshOf\(Owner\.Get\(\), S, Ink\.Get\(\), U\);/);
    expect(cloth).toContain('Made->BuildFromMeshDescriptions(Levels, Params);');
  });

  it('come from one function a point whichever way they are made', () => {
    expect(between(cloth, 'StraightMesh::FFilled FilledOf(', 'UStaticMesh* EmptyMesh(')).toContain('ShapePoint(S, I, U)');
    expect(between(cloth, 'UStaticMesh* MeshOf(', 'BuildFromMeshDescriptions(')).toContain('ShapePoint(S, I, U)');
    expect(cloth.match(/GetSafeNormal\(1e-6f, FVector3f::UpVector\)/g)).toHaveLength(1);
  });

  it('touch no object of the engine\'s from a worker, and let go of what was made ahead', () => {
    const aside = between(cloth, 'ParallelFor(Asked.Num()', 'EParallelForFlags::Unbalanced');
    for (const word of ['NewObject', 'Owner', 'Ink', 'DressClock', 'UE_LOG', 'Parts', 'Finish(']) expect(aside, word).not.toContain(word);
    const filled = between(cloth, 'StraightMesh::FPoint ShapePoint(', 'UStaticMesh* EmptyMesh(');
    for (const word of ['NewObject', 'DressClock', 'TheaterSpeed::']) expect(filled, word).not.toContain(word);
    expect(cloth).toMatch(/GrownTo = Men\.Count\(\);\s*Ready\.Reset\(\);/);
  });
});

describe('the title card', () => {
  it('stands before the long frame, and without the switch the field is laid at once', () => {
    const opening = between(live, 'bool ALandBattle::TickLiveOpening(', 'LiveLastPiece = RealT;');
    const raise = opening.indexOf('if (RaiseCard())'), laid = opening.indexOf('if (!Open())');
    expect(raise).toBeGreaterThan(opening.indexOf('LandFeed::ReadRecording('));
    expect(laid).toBeGreaterThan(raise);
    expect(opening.slice(laid)).toContain('S.bOpening = Card.IsValid();');
    expect(card).toMatch(/if \(bLeftOut \|\| !TheaterSpeed::BattleCard\(\) \|\| [^{]*\)\s*\{\s*return false;/);
    expect(card).toContain('TEXT("TheaterNoBattleCard")');
  });

  it('holds the battle\'s clock, the night before, his keys, his steps, the staff\'s notes and a test\'s waits', () => {
    expect(battle).toContain('S.SpeedNow = S.bCard || bNight || S.bOpening ? 0.0 : S.Speed;');
    expect(battle).toContain('S.NightNow = S.Night.Update(S.bOpening ? 0.0 : Real);');
    expect(battle).toContain('S.Real += bNight || S.bOpening ? 0.0 : Real;');
    expect(source('Battle/LandBattleScreen.cpp')).toMatch(/if \(S->bOpening\)\s*\{\s*return FReply::Handled\(\);/);
    expect(source('Battle/LandBattleCommand.cpp')).toMatch(/if \(S\.bOpening\)\s*\{\s*ScriptAt = RealT;[^\n]*\n\s*return;/);
    expect(source('Battle/LandBattleNotes.cpp').match(/F\.bBusy = F\.bBusy \|\| S\.bOpening;/g)).toHaveLength(2);
    expect(source('Campaign/CampaignStepPlayer.cpp')).toMatch(/if \(S->bOpening\)\s*\{\s*return true;/);
  });

  it('never outlives the battle\'s screen, and lifts by itself whatever happens', () => {
    expect(battle).toMatch(/void ALandBattle::HideScreen\(\)\s*\{\s*DropCard\(\);/);
    const drop = card.slice(card.indexOf('void ALandBattle::DropCard()'));
    expect(drop).toContain('RemoveViewportWidgetContent(');
    expect(drop).toContain('State->bOpening = false;');
    const rule = source('Battle/BattleOpening.h');
    expect(rule).toMatch(/if \(Seconds >= Most\)\s*\{\s*return Why::Longest;/);
    expect(rule).toMatch(/constexpr double Most = 12\.0;/);
    expect(card).toContain('!Live.IsValid() || bLiveBroken || S.Rec.bOver || S.bCard || S.Stalled != 0');
  });

  it.skipIf(!compiler)('hides nearly every stop of 25 openings out of the Mac\'s own logs, by the game\'s own rule', () => {
    const out = mkdtempSync(join(tmpdir(), 'card-'));
    try {
      execFileSync(compiler as string, ['-std=c++20', '-O1', `-I${game}/Source/TheaterCommand`, `${game}/Tools/battle_card/card_test.cpp`, '-o', join(out, 'card_test')]);
      // (it ends with an error where one of its checks fails)
      expect(execFileSync(join(out, 'card_test'), [`${game}/Tools/battle_card/openings.txt`], { encoding: 'utf8' })).toMatch(/25 battles/);
    } finally {
      rmSync(out, { recursive: true, force: true });
    }
  }, 60_000);
});

describe('the night\'s piece that times them', () => {
  const piece = between(night, '\nlandopen() {', '\n# every picture of the project made ready once');

  it('is flown by its name only, without either switch first and last, in a game that has both', () => {
    const byDefault = night.split('\n').find((l) => l.startsWith('[ $# -gt 0 ] || set -- ')) ?? '';
    expect(byDefault).not.toBe('');
    expect(byDefault).not.toContain('speed-landopen');
    expect(night).toContain('speed-landopen) if has "tc.Speed.StraightCloth" Campaign/TheaterSpeed.cpp && has "tc.Speed.BattleCard" Campaign/TheaterSpeed.cpp; then once "$NOW$n" landopen "$n"');
    // (the ship list sets both on, so the launches without them say so)
    expect(piece).toContain('bare=tc.Speed.StraightCloth=0,tc.Speed.BattleCard=0;');
    expect(piece).toContain('for way in "$bare" tc.Speed.StraightCloth=1,tc.Speed.BattleCard=0 "tc.Speed.StraightCloth=1,tc.Speed.BattleCard=1$TELLSTILL" $quick "$bare";'); // ($quick: tests/speed-quick-field.test.ts)
    expect(piece).toContain('"-TheaterSet=$way"');
  });

  it('is read by the words the game writes', () => {
    const out = mkdtempSync(join(tmpdir(), 'open-'));
    // (a battle opened as built, one behind the card; the lines as the game's code has them, held to it below)
    const at = (s: number): string => `[2026.12.25-04.17.${s.toFixed(3).replace('.', ':').padStart(6, '0')}][  1]`;
    const say = (s: number, words: string): string => `${at(s)}LogTheater: Display: ${words}\n`;
    const slow = (s: number, ms: number): string => say(s, `Speed: a long frame, ${ms} ms (game ${ms}.0, draw 1.0, graphics chip 1.0 ms)`);
    const start = say(10, 'Land battle (live): normandy-1944: the rules are opening it')
      + say(17, 'Land battle: normandy-1944 opened: the ground built in 1.22 s') + slow(17.01, 7000);
    writeFileSync(join(out, 'a.log'), start + slow(18.4, 1300) + slow(19.5, 200) + slow(24, 150));
    writeFileSync(join(out, 'b.log'), start + slow(17.8, 600)
      + say(17.8, "Land battle: the dressed men's 304 meshes (1390000 points, 900000 triangles) took 90 ms laid into the engine's description and 120 in the engine's build; the parts' components 80, the inks and their pictures 3, the rest 1")
      + say(17.8, 'Land battle: 304 of those 304 meshes were worked out and filled over the cores first (the first of those counts) and only finished on the game thread (the second): tc.Speed.StraightCloth')
      + say(20, "Land battle (live): the opening's title card stood 10.1 s, 3.0 s of it over the laid field: 60 frames, the slowest 600 ms (the frames quick again)")
      + slow(24, 150));
    try {
      const read: string = execFileSync('python3', ['-I', `${game}/Tools/speed_night/landopen.py`, out, 'a=as built', 'b=the card', 'c'], { encoding: 'utf8' });
      const line = (name: string): string => read.split('\n').find((l) => l.startsWith(name)) ?? '';
      expect(line('as built')).toMatch(/7\.0 s .*2, 1\.5 s, the last over at 2\.5 \(\+1\) +9\.5 s$/);
      expect(line('the card')).toMatch(/7\.0 s .*1, 0\.6 s, the last over at 0\.8 \(\+1\) +7\.8 s$/);
      expect(read).toContain("304 of the men's 304 meshes worked out over the cores in 90 ms and finished in 120; their components 80 ms");
      expect(read).toContain('behind the title card for 10.1 s, 3.0 s of it over the laid field (60 frames, the slowest 600 ms; the frames quick again); stops after it lifted: 150 ms');
      expect(line('c ')).toContain('NOT FLOWN');
    } finally {
      rmSync(out, { recursive: true, force: true });
    }
    expect(card).toContain("the opening's title card stood %.1f s, %.1f s of it over the laid field: %d frames, the slowest %.0f ms (%s)");
    expect(cloth).toContain('Land battle: %d of those %d meshes were worked out and filled over the cores first (the first of those counts) and only finished on the game thread (the second): tc.Speed.StraightCloth');
    expect(cloth).toContain("the dressed men's %d meshes (%d points, %d triangles) took %.0f ms laid into the engine's description and %.0f in the engine's build; the parts' components %.0f,");
  });
});
