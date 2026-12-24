// tc.Speed.SpareMen (the 3D game's land battles): work on the men that nothing reads is left out (LandMen::Crowd::
// SetSpare). The men come out the same to the bit only while three things hold, and they are held here: the height asked
// alone is the men's ground's own height; the crowd is told whenever the torn ground changes, before the men are stepped;
// and every way the torn ground changes is counted. That the men are the same is played out on the game's own code by
// unreal/TheaterCommand/Tools/land_spare/run.sh.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readdirSync, readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const source = 'unreal/TheaterCommand/Source/TheaterCommand';
const at = (file: string): string => readFileSync(`${source}/${file}`, 'utf8');
const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  expect(a).toBeGreaterThan(-1);
  const b = text.indexOf(to, a);
  expect(b).toBeGreaterThan(a);
  return text.slice(a, b);
};
const flat = (text: string): string => text.replace(/\s+/g, ' ');

describe('the men\'s spared work leaves every man as he was', () => {
  const land = at('Battle/LandBattle.cpp');
  const men = between(land, 'void ALandBattle::MakeMen()', 'S.Men = std::move(Crowd);');

  it('the height asked alone is the men\'s ground\'s own, hole for hole', () => {
    const ground = flat(between(men, 'const LandMen::GroundFn GroundAt = ', 'Out.Normal = '));
    const spare = flat(between(men, 'Crowd->SetSpare(true, ', 'return Height;'));
    // (the men's ground: the field's height less the river's depth, or a shell hole's face over it or in its cut)
    expect(ground).toContain('const LandField::Surface Under = FieldPtr->At(X, Y);');
    expect(ground).toContain('Out.Height = static_cast<float>(Under.Z - FieldPtr->WadeDepth(X, Y));');
    expect(ground).toContain('if (HolesPtr->TopAt(X, Y, Top) && (Top > Under.Z || HolesPtr->InCut(X, Y)))');
    expect(ground).toContain('Out.Height = static_cast<float>(Top);');
    // (the height alone: the same four steps, the field's height without its slope)
    expect(spare).toContain('const double Z = FieldPtr->HeightAt(X, Y);');
    expect(spare).toContain('float Height = static_cast<float>(Z - FieldPtr->WadeDepth(X, Y));');
    expect(spare).toContain('if (HolesPtr->TopAt(X, Y, Top) && (Top > Z || HolesPtr->InCut(X, Y)))');
    expect(spare).toContain('Height = static_cast<float>(Top);');
    // (and the field's height alone is its surface's: the top, or a bridge's deck)
    const field = at('Battle/LandField.cpp');
    const whole = flat(between(field, 'Surface Ground::At(double X, double Y) const', 'S.What = What;'));
    const alone = flat(between(field, 'double Ground::HeightAt(double X, double Y, Drawn* OutWhat) const', 'return Z;'));
    expect(whole).toContain('S.Z = G.Top(X, Y, &What);');
    expect(whole).toContain('if (G.bRivers && G.DeckAt(X, Y, Deck)) { S.Z = Deck;');
    expect(alone).toContain('double Z = In->Top(X, Y, &What);');
    expect(alone).toContain('if (In->bRivers && In->DeckAt(X, Y, Deck)) { Z = Deck;');
  });

  it('the switch is read once as the battle opens, and off leaves the crowd as before', () => {
    expect(men.match(/SetSpare\(/g)).toHaveLength(1);
    expect(flat(men)).toContain('const bool bSpare = TheaterSpeed::SpareMen(); if (bSpare) { Crowd->SetSpare(true, ');
    const speed = at('Campaign/TheaterSpeed.cpp');
    expect(flat(speed)).toContain('TEXT("tc.Speed.SpareMen"), 1,');
    expect(flat(speed)).toContain('bool SpareMen() { return CVarSpareMen.GetValueOnGameThread() != 0; }');
    // (off by default in the core: only the scene's switch turns it on)
    expect(at('Battle/LandMen.cpp')).toContain('bool bSpare = false;');
  });

  it('the crowd is told of the torn ground before every step of the men', () => {
    expect(land.match(/S\.Men->Update\(/g)).toHaveLength(1);
    expect(flat(land)).toContain('S.Men->SetGroundNo(S.Holes.Edits()); S.Men->Update(Shown);');
  });

  it('every way the torn ground changes is counted', () => {
    const crater = at('Battle/LandCrater.cpp');
    const field = between(crater, 'void Field::Begin(', 'void Ruts::Begin(');
    // (a hole, a breach, a scorch: each kept by Keep, the one place the holes grow; and Begin, which clears them)
    expect(field.match(/Holes\.push_back\(/g)).toHaveLength(1);
    expect(field.match(/Holes\.(clear|erase|pop_back|resize|assign)\(/g)).toHaveLength(1);
    expect(flat(between(field, 'void Field::Keep(', 'std::vector<Field::Place> Field::TakeChanged()'))).toContain('++EditNo; Holes.push_back(H);');
    expect(flat(between(crater, 'void Field::Begin(', 'int64_t Field::SquareOf('))).toContain('++EditNo; Holes.clear();');
    expect(field.match(/\+\+EditNo;/g)).toHaveLength(2);
    // (the holes' squares, which TopAt and InCut look through, grow only there too)
    expect(field.match(/Squares\[/g)).toHaveLength(1);
    // (and the drawn field's own height never changes in a battle: its one changing call lays burnt colour)
    const header = at('Battle/LandField.h');
    const groundClass = between(header, '\tclass Ground\n', '\n\t};');
    const changing = groundClass.split('\n').filter((l) => /^\t\t(void|bool|int|double) \w+\(.*\);\s*$/.test(l) && !/\) const;/.test(l));
    expect(changing.map((l) => l.trim())).toEqual(['void AddBurn(double X, double Y, double Core, double Outer);']);
  });

  it('the camera\'s questions ask a man\'s head and chest alone, so his other bones are not laid for them', () => {
    const points = between(land, 'static bool ManPoints(', 'static void PlaceMovers(');
    expect(points).not.toContain('FramesOf(');
    expect(points.match(/S\.Men->BoneFrame\(Man, /g)).toHaveLength(2);
    // (nothing else in the scene asks for all of a man's bones every frame)
    const scene = (readdirSync(`${source}/Battle`) as string[]).filter((f) => f.endsWith('.cpp') && f !== 'LandMen.cpp');
    expect(scene.length).toBeGreaterThan(50);
    for (const file of scene) expect(at(`Battle/${file}`), file).not.toContain('FramesOf(');
  });
});
