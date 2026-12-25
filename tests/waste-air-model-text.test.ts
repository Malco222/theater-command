// tc.Speed.AirFileOnce (the 3D game's air battles; waste, 25 December 2026). As an air battle's shapes are made under
// its opening's black, each reader of an aircraft's parts (airscrews, blur discs, glass, guns, the bay) read her whole
// model file for itself, megabytes of it up to seven times a shape, and the bay's reader built the whole text into a
// tree for two small fields. With the switch on the file's text is read once a shape and the bay's two fields are found
// in it (Battle/ModelText). The shapes made are the same.
//
// Whether they are the same is tried elsewhere: unreal/TheaterCommand/Tools/model_text/run.sh builds ModelText and
// the air battle's own lines (cut out of Battle/AirBattle.cpp) on stand-ins of the engine and compares switch off
// with switch on over every model file in the build. Here stands what that trial rests on: that the switch is off as it
// comes, that off is the old reading, who asks for a kept text and that it is let go with the shape, and that every
// model file with a bay is strict JSON (the one thing the short way cannot see is a fault elsewhere in a file).
// @ts-ignore (node's own module: the test reads the 3D game's sources and model files from the tree)
import { existsSync, readdirSync, readFileSync, statSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const game = 'unreal/TheaterCommand';
const root = `${game}/Source/TheaterCommand`;
const air = (): string => readFileSync(`${root}/Battle/AirBattle.cpp`, 'utf8');

/** A reader's whole text in the air battle's file: from its first line to its closing brace. */
const reader = (source: string, name: string): string => {
  const from = source.search(new RegExp(`\\n\\tstatic (?:void|bool|std::shared_ptr<const std::string>) ${name}\\(`));
  expect(from, name).toBeGreaterThan(0);
  const till = source.indexOf('\n\t}\n', from);
  expect(till, name).toBeGreaterThan(from);
  return source.slice(from, till);
};

const textReaders = ['TakeScrews', 'TakeBlurOnly', 'TakeFarScrews', 'TakePanes', 'TakeGuns'];

describe('an air battle reads each aircraft\'s model file once a shape (tc.Speed.AirFileOnce)', () => {
  it('the switch is off as it comes and is asked in two places only', () => {
    const source = air();
    expect(source).toMatch(/static TAutoConsoleVariable<int32> CVarAirFileOnce\(\s*TEXT\("tc\.Speed\.AirFileOnce"\), 0,/);
    expect(source.match(/CVarAirFileOnce\./g)).toHaveLength(1);
    expect(source).toMatch(/static bool AirFileOnce\(\)\s*\{\s*return CVarAirFileOnce\.GetValueOnGameThread\(\) != 0;\s*\}/);
    // (its own line, the text's keeper and the bay's reader)
    expect(source.match(/AirFileOnce\(\)/g)).toHaveLength(3);
    expect(reader(source, 'ModelFileText')).toContain('if (!AirFileOnce())');
    expect(reader(source, 'BayOf')).toContain('if (AirFileOnce())');
  });

  it('with the switch off a reader is given the file as it always read it, and nothing is kept', () => {
    const keeper = reader(air(), 'ModelFileText');
    const off = keeper.slice(keeper.indexOf('if (!AirFileOnce())'), keeper.indexOf('FModelFileTexts& Kept = ModelFileTexts();'));
    expect(off).toMatch(/FString Text;\s*if \(!FFileHelper::LoadFileToString\(Text, \*Path\)\)\s*\{\s*return nullptr;\s*\}\s*return std::make_shared<const std::string>\(TCHAR_TO_UTF8\(\*Text\)\);/);
    expect(off).not.toContain('Kept');
  });

  it('with it on, a file that is not plain letters and figures all through is read the old way too', () => {
    const source = air();
    const plain = reader(source, 'PlainFileText');
    expect(plain).toContain('bOutPlain = (Bits & 0x80) == 0 && !bNought;');
    const keeper = reader(source, 'ModelFileText');
    const on = keeper.slice(keeper.indexOf('FModelFileTexts& Kept = ModelFileTexts();'));
    expect(on).toMatch(/if \(bPlain\)\s*\{\s*Read = std::make_shared<const std::string>\(MoveTemp\(Plain\)\);\s*\}\s*else\s*\{\s*FString Text;\s*if \(!FFileHelper::LoadFileToString\(Text, \*Path\)\)\s*\{\s*return nullptr;\s*\}\s*Read = std::make_shared<const std::string>\(TCHAR_TO_UTF8\(\*Text\)\);/);
  });

  it('the five readers of a file\'s text ask the keeper, and the bay\'s reader asks BayOf', () => {
    const source = air();
    for (const name of textReaders) {
      const body = reader(source, name);
      expect(body.match(/ModelFileText\(/g), name).toHaveLength(1);
      expect(body, name).not.toContain('LoadFileToString');
      expect(body, name).not.toContain('LoadFileToArray');
    }
    const bay = reader(source, 'TakeBay');
    expect(bay).toMatch(/if \(!BayOf\(Kind, File, Parts, PartOfPoint\)\s*\|\| PartOfPoint\.Num\(\) == 0 \|\| PartOfPoint\.Num\(\) > Made\.Vertices\.Num\(\) \|\| Shape\.Points\.Num\(\) != Made\.Vertices\.Num\(\)\)/);
    // (the list of each point's part is not called Part: the loop over the file's parts below has a Part of its own, and
    // the Mac's compiler refuses a name that hides another, -Wshadow -Werror; the cloud's trial does not build this reader)
    expect(bay).not.toMatch(/TArray<int32> Part\b/);
    expect(bay.match(/const TSharedPtr<FJsonObject> Part = /g)).toHaveLength(1);
    expect(bay).not.toContain('LoadFileToString');
    expect(bay).not.toContain('FJsonSerializer::Deserialize');
    // (the keeper's own line, the five and the bay's reader: nobody else is handed a kept text)
    expect(source.match(/ModelFileText\(/g)).toHaveLength(7);
    expect(source.match(/[^a-zA-Z]BayOf\(/g)).toHaveLength(2);
  });

  it('the bay\'s long way, and its only way with the switch off, is its reader as it was', () => {
    const bay = reader(air(), 'BayOf');
    const long = bay.slice(bay.indexOf('// The long way, as the bay\'s reader was.'));
    expect(long.length).toBeGreaterThan(100);
    expect(long).toMatch(
      /if \(!FFileHelper::LoadFileToString\(Text, \*Path\)\s*\|\| !FJsonSerializer::Deserialize\(TJsonReaderFactory<>::Create\(Text\), OutHeld\) \|\| !OutHeld\.IsValid\(\)\s*\|\| !OutHeld->TryGetArrayField\(TEXT\("parts"\), OutParts\) \|\| !OutHeld->TryGetObjectField\(TEXT\("near"\), Near\) \|\| !\(\*Near\)->TryGetArrayField\(TEXT\("part"\), PartOf\)\)\s*\{\s*return false;\s*\}/,
    );
    expect(long).toMatch(/OutPart\.Add\(static_cast<int32>\(Value->AsNumber\(\)\)\);/);
    // (the short way answers only where all three fields are surely found; a field surely missing gives no bay, as the tree gave none)
    const short = bay.slice(bay.indexOf('if (AirFileOnce())'), bay.indexOf('// The long way, as the bay\'s reader was.'));
    expect(short).toContain('if (HasParts == ModelText::Found::None || HasNear == ModelText::Found::None || HasPart == ModelText::Found::None)');
    expect(short).toContain('if (HasPart == ModelText::Found::One)');
    expect(short).toContain('// (Unsure: the long way)');
  });

  it('the texts are kept only while one shape is made', () => {
    const source = air();
    const shape = source.indexOf('\nFString AAirBattle::ShapeFor(');
    expect(shape).toBeGreaterThan(0);
    const end = source.indexOf('\n}\n', shape);
    const body = source.slice(shape, end);
    const making = body.indexOf('if (!Shapes.Contains(ShapeKey))');
    expect(making).toBeGreaterThan(0);
    // (the first thing in the making of a shape: whatever way it ends, the texts go with it)
    expect(body.slice(making)).toMatch(/^if \(!Shapes\.Contains\(ShapeKey\)\)\s*\{\s*(?:\/\/[^\n]*\s*)*ON_SCOPE_EXIT\s*\{\s*AirParts::ForgetModelFileTexts\(\);\s*\};/);
    expect(source.match(/ForgetModelFileTexts\(\)/g)).toHaveLength(2);
    // (and every reader that is handed a kept text is called from there, after it, and from nowhere else)
    const calls = [...source.matchAll(/AirParts::Take(?:Screws|BlurOnly|FarScrews|Panes|Bay|Guns)\(/g)].map((call) => call.index as number);
    expect(calls.length).toBeGreaterThanOrEqual(8);
    for (const call of calls) {
      expect(call).toBeGreaterThan(shape + making);
      expect(call).toBeLessThan(end);
    }
    // (the kill slots are read in the middle of a battle, outside the making of a shape: they keep to their own reading)
    expect(reader(source, 'TakeTally')).not.toContain('ModelFileText(');
  });

  it('the finder of a field is plain C++ with no engine in it, and answers only for the very letters asked', () => {
    const header = readFileSync(`${root}/Battle/ModelText.h`, 'utf8');
    const body = readFileSync(`${root}/Battle/ModelText.cpp`, 'utf8');
    for (const text of [header, body]) {
      expect(text).not.toMatch(/CoreMinimal|FString|TArray|UE_LOG/);
    }
    expect([...header.matchAll(/#include [<"]([^>"]+)[>"]/g)].map((line) => line[1])).toEqual(['cstddef', 'string', 'vector']);
    // (the standard library's own, for the numbers of tc.Speed.ModelFlat: tests/waste-model-flat.test.ts)
    expect([...body.matchAll(/#include [<"]([^>"]+)[>"]/g)].map((line) => line[1])).toEqual(['Battle/ModelText.h', 'cfloat', 'cstdint', 'cstdlib', 'cstring']);
    expect(body).toContain('return Times == 1 && Exact == 1 ? Found::One : Found::Unsure;');
    expect(body).toContain('bExact = bExact && C == Key[K];');
  });

  it('its cloud trials are in the tree, and find the air battle\'s lines they cut out', () => {
    for (const file of ['run.sh', 'model_text_test.cpp', 'bay_test.cpp', 'bay_shim.h']) {
      expect(existsSync(`${game}/Tools/model_text/${file}`), file).toBe(true);
    }
    const run = readFileSync(`${game}/Tools/model_text/run.sh`, 'utf8');
    expect(run).toContain('static TAutoConsoleVariable<int32> CVarAirFileOnce\\(');
    expect(run).toContain('static bool BayOf\\(');
    // (a stand-in is hand-written: no engine header is asked for)
    for (const file of ['bay_test.cpp', 'bay_shim.h', 'model_text_test.cpp']) {
      const text = readFileSync(`${game}/Tools/model_text/${file}`, 'utf8');
      expect(text, file).not.toMatch(/#include "(CoreMinimal|Misc\/|Dom\/|Serialization\/|HAL\/)/);
    }
  });

  it('every model file with a bay is strict JSON, so the engine\'s tree never refused one that the short way now takes', () => {
    const models = `${game}/Content/Models`;
    const files: string[] = [];
    const walk = (folder: string): void => {
      for (const name of readdirSync(folder)) {
        const path = `${folder}/${name}`;
        if (statSync(path).isDirectory()) {
          walk(path);
        } else if (name.endsWith('.json')) {
          files.push(path);
        }
      }
    };
    walk(models);
    expect(files.length).toBeGreaterThan(100);
    let bays = 0;
    const broken: string[] = [];
    for (const path of files) {
      const text = readFileSync(path, 'utf8');
      if (!text.includes('"parts"')) {
        continue; // (no bay either way: a file without the field gives none whether it is whole or not)
      }
      ++bays;
      try {
        JSON.parse(text);
      } catch {
        broken.push(path);
      }
    }
    expect(broken).toEqual([]);
    expect(bays).toBeGreaterThan(40);
  }, 240_000);
});
