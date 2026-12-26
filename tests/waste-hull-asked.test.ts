// tc.Speed.HullAsked (the 3D game's air battles; waste, 25 December 2026). With the row flyB17New on, every air battle
// read the new B-17's pack (19 MB of file) and loaded her six painted sheets (about 100 MB on the graphics chip) as it
// opened, whether a B-17 flew in it or not: a fight of fighters over the Channel paid for her as a raid on Bremen does.
// With the switch on a battle's opening only looks that the pack and the sheets are in the build, and they are read when
// her meshes are first made (HullReady), which is asked only for a battle a B-17 flies in (HullFlies) or the first time
// one is drawn close to. What is drawn is the same.
//
// Here stands what that rests on: that the switch is off as it comes and off is the old reading word for word; that with
// it on the opening reads nothing of hers; that her sheets are in her inks before any ink is copied; and that no other
// reader of her pack in the air battle's files can be reached in a battle without her.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand/Source/TheaterCommand';
const read = (name: string): string => readFileSync(`${root}/Battle/${name}`, 'utf8');
const hull = (): string => read('AirBattleHull.inl');

/** One of the air battle's functions, whole: from its first line to the closing brace at the line's start. */
const body = (source: string, head: string): string => {
  const from = source.indexOf(`\n${head}`);
  expect(from, head).toBeGreaterThan(0);
  const till = source.indexOf('\n}\n', from);
  expect(till, head).toBeGreaterThan(from);
  return source.slice(from, till);
};

/** Where each of some words first stands in a text, each of them there. */
const places = (text: string, words: string[]): number[] => words.map((word) => {
  const at = text.indexOf(word);
  expect(at, word).toBeGreaterThanOrEqual(0);
  return at;
});

const rising = (at: number[]): boolean => at.every((each, k) => k === 0 || at[k - 1] < each);

describe('the new B-17 is read only for a battle she flies in (tc.Speed.HullAsked)', () => {
  it('the switch is off as it comes and is asked once, as a battle opens', () => {
    const source = hull();
    expect(source).toMatch(/static TAutoConsoleVariable<int32> CVarHullAsked\(\s*TEXT\("tc\.Speed\.HullAsked"\), 0,/);
    expect(source.match(/CVarHullAsked\./g)).toHaveLength(1);
    expect(body(source, 'void AAirBattle::B17NewRead()')).toContain('bHullAsked = AirParts::CVarHullAsked.GetValueOnGameThread() != 0;');
    // (a battle begins with neither: the last battle's word does not stand over into this one)
    const opening = body(source, 'void AAirBattle::B17NewRead()');
    expect(rising(places(opening, ['bHullAsked = false;', 'bHullSheets = false;', 'if (!State)']))).toBe(true);
  });

  it('with the switch off the opening reads her pack and loads her six sheets, as it always did', () => {
    const opening = body(hull(), 'void AAirBattle::B17NewRead()');
    expect(opening).toMatch(/else\s*\{\s*Pack = AirHull::Read\(Why\);\s*if \(!Pack\.IsValid\(\)\)\s*\{\s*Refuse\(Why\);\s*return;\s*\}\s*\}/);
    const sheets = opening.slice(opening.indexOf('for (const TCHAR* Kind :'), opening.indexOf('HullInks.Add(Ink);'));
    expect(sheets).toMatch(/UTexture2D\* Picture = LoadObject<UTexture2D>\(nullptr, \*FString::Printf\(TEXT\("\/Game\/Campaign\/Textures\/Air\/%s\.%s"\), \*Sheet, \*Sheet\), nullptr, LOAD_NoWarn \| LOAD_Quiet\);\s*if \(!Picture\)\s*\{\s*Refuse\(/);
    expect(sheets).toContain('Ink->SetTextureParameterValue(Kind, Picture);');
    // (and they are then in her inks, so HullSheets has nothing to do)
    expect(opening).toContain('bHullSheets = !bHullAsked;');
    // (her body's triangles are still told from the pack)
    expect(opening).toContain('Pack->Hull.Find("body")');
  });

  it('with it on the opening only looks: no pack read, no sheet loaded', () => {
    const opening = body(hull(), 'void AAirBattle::B17NewRead()');
    // (the pack: looked for as a file, where the old way read it)
    const pack = opening.slice(opening.indexOf('if (bHullAsked)'), opening.indexOf('for (int32 K = 0; K < AirParts::HullGlass; ++K)'));
    const looked = pack.slice(0, pack.indexOf('else'));
    expect(looked).toContain('FPaths::FileExists(');
    expect(looked).toContain('TEXT(".hull")');
    expect(looked).not.toContain('AirHull::Read');
    expect(opening.match(/AirHull::Read\(/g)).toHaveLength(1);
    // (the sheets: looked for as packages, and the loop goes on before the load)
    const sheets = opening.slice(opening.indexOf('for (const TCHAR* Kind :'), opening.indexOf('HullInks.Add(Ink);'));
    expect(rising(places(sheets, ['if (bHullAsked)', 'FPackageName::DoesPackageExist(', 'continue;', 'LoadObject<UTexture2D>']))).toBe(true);
    expect(sheets.match(/LoadObject<UTexture2D>/g)).toHaveLength(1);
    // (and what it says of her pack's triangles, which needs the pack, is left unsaid)
    expect(rising(places(opening, ['State->TornOffOn = ', 'if (bHullAsked)\n\t{\n\t\tUE_LOG(', 'return;\n\t}\n\tconst AirHullPack::Group* Body = Pack->Hull.Find("body");']))).toBe(true);
  });

  it('her sheets are put in her inks, and her pack read, before any ink is copied or any mesh made', () => {
    const source = hull();
    const ready = body(source, 'bool AAirBattle::HullReady()');
    expect(rising(places(ready, ['bHullTried = true;', 'if (!HullSheets())', 'HullFinish(*HullInks[K]', 'HullShade(*HullInks[K]', 'AirHull::MeshOf(']))).toBe(true);
    const sheets = body(source, 'bool AAirBattle::HullSheets()');
    expect(sheets).toMatch(/^\nbool AAirBattle::HullSheets\(\)\s*\{\s*if \(bHullSheets\)\s*\{\s*return true;\s*\}/);
    expect(rising(places(sheets, ['AirParts::HullSheetOf(K, Kind)', 'LoadObject<UTexture2D>', 'HullInks[K]->SetTextureParameterValue(Kind, Picture);', 'AirHull::Read(Why)', 'bHullSheets = true;']))).toBe(true);
    // (the same six names the opening looks for)
    expect(source).toContain('static FString HullSheetOf(int32 K, const TCHAR* Kind) { return FString::Printf(TEXT("T_B17New_%s_%s"), K % 2 == 0 ? TEXT("A") : TEXT("B"), Kind); }');
    // (and HullSheets is asked nowhere else)
    expect(source.match(/HullSheets\(\)/g)).toHaveLength(2);
  });

  it('her meshes are asked under the opening\'s black only where a B-17 flies', () => {
    const battle = read('AirBattle.cpp');
    expect(battle).toMatch(/if \(HullFlies\(\)\)\s*\{\s*HullTearBegin\(\);/);
    const warm = battle.slice(battle.indexOf('\nbool AAirBattle::HullFlies() const'));
    expect(warm).toMatch(/if \(HullFlies\(\)\)\s*\{[^}]*HullReady\(\)/);
  });

  it('no other reader of her pack is reached in a battle without her', () => {
    const source = hull();
    // (every reader in her own file, by the function it stands in: a new one must be thought through and named here)
    const heads = [...source.matchAll(/\n([A-Za-z_:<>*& ,0-9]+ AAirBattle::(\w+)\([^\n]*\))\n\{/g)];
    const readers: Record<string, number> = {};
    for (let k = 0; k < heads.length; ++k) {
      const from = heads[k].index ?? 0;
      const till = k + 1 < heads.length ? heads[k + 1].index ?? source.length : source.length;
      const many = (source.slice(from, till).match(/AirHull::Read\(/g) ?? []).length;
      if (many > 0) {
        readers[heads[k][2]] = many;
      }
    }
    expect(readers).toEqual({ B17NewRead: 1, HullSheets: 1, HullReady: 1, HullPaint: 1, HullOwnBegin: 1, HullTearBegin: 1, HullSootOf: 1 });
    // HullPaint is told every aircraft's shape: hers is found first, and any other leaves before the pack is read.
    const paint = body(source, 'void AAirBattle::HullPaint(const FString& Shape)');
    expect(rising(places(paint, ['AirParts::HullShapeOf(Shape)', 'if (!Near)\n\t{\n\t\treturn;\n\t}', 'AirHull::Read(Why)']))).toBe(true);
    // HullOwnBegin reads it for a want that is not a painted type's: only one of hers drawn on her meshes leaves such a want.
    const own = body(source, 'void AAirBattle::HullOwnBegin()');
    expect(rising(places(own, ['if (!Want.Painted.IsEmpty())', 'continue;', 'AirHull::Read(Why)']))).toBe(true);
    // HullTearBegin is asked by the opening under HullFlies (above) and by HullTearReady, which needs her meshes.
    expect(source.match(/HullTearBegin\(\);/g)).toHaveLength(1);
    expect(body(source, 'void AAirBattle::HullTearReady()')).toMatch(/HullMeshes\.Num\(\) == 0[^\n]*\)\s*\{\s*return;\s*\}[\s\S]*HullTearBegin\(\);/);
    // An aircraft with no skin of its own is given her pack (HullPackOf): asked only for one that is on her meshes.
    expect(read('AirBattleSkins.inl')).toMatch(/return Made\.Skin\.IsValid\(\) \? Made\.Skin->Of->Pack : AirHull::Read\(Why\);/);
    for (const head of ['bool AAirBattle::HullStrikes(FPlaneMade& Made, const TArray<int32>& Loose)', 'void AAirBattle::HullAround(const FPlaneMade& Made, const FVector& At, double Reach, TArray<FVector>& Into) const']) {
      const text = body(source, head);
      expect(text, head).toContain('const AirHull::FPackRef Pack = Near ? HullPackOf(Made) : AirHull::FPackRef();');
      expect(text.match(/HullPackOf\(Made\)/g), head).toHaveLength(1);
    }
    // The far paint reads it for her alone, and after her meshes are ready.
    const far = read('AirBattleFar.inl');
    expect(rising(places(far, ['if (bNewB17 ? !HullReady() : !Skin.IsValid())', 'const AirHull::FPackRef Close = bNewB17 ? AirHull::Read(Why) : Skin->Of->Pack;']))).toBe(true);
    expect(far.match(/AirHull::Read\(/g)).toHaveLength(1);
  });

  it('M_AirHull can be made again without bringing every aircraft\'s sheets in again', () => {
    const tool = readFileSync('unreal/TheaterCommand/Tools/build_content.py', 'utf8');
    expect(tool).toMatch(/def hull_sheet_or_keep\(name, sheet, kind\):[\s\S]*?if os\.environ\.get\("TC_AIR_SHEETS", ""\) == "keep" and eal\.does_asset_exist\(f"\{AIR_TEXTURES\}\/T_\{name\}_\{sheet\}_\{kind\}"\):\s*return\s*hull_texture\(name, sheet, kind\)/);
    // (the stand-ins the materials name are brought in when missing, whatever that word says)
    expect(tool).toMatch(/for each in HULL_BLANKS:\s*if not eal\.does_asset_exist\(f"\{AIR_TEXTURES\}\/T_\{'_'\.join\(each\)\}"\):\s*hull_texture\(\*each\)/);
    expect(tool).toMatch(/for each in HULL_SHEETS:\s*hull_sheet_or_keep\(\*each\)\s*other_hulls_or_tell\(\)/);
  });
});
