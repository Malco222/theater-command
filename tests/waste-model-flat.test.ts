// tc.Speed.ModelFlat (the 3D game's model files; waste, 25 December 2026). A model's file is megabytes of JSON, and
// all but a few score kilobytes of an aircraft's or a ship's are twelve long lists of plain numbers in its two forms.
// The engine's reader built the whole text into a tree, a string on the heap for every number, before the model's
// builder took each out again: a quarter of a second for one bomber on the Mac, under every start, every battle's
// opening black and the first opening of the BUILD screen. With the switch on those lists are lifted straight out of
// the text as numbers (Battle/ModelText) and only the rest is built into a tree. The model made is the same.
//
// Whether it is the same is tried elsewhere: unreal/TheaterCommand/Tools/model_text/run.sh builds the reader's own
// lines (cut out of Campaign/CampaignMiniatures.cpp) on stand-ins of the engine beside the same lines as they stood
// before the switch, and holds every model file in the build, and a row of made-up ones, old way against new to the
// last bit; and it holds every number written in every model file against strtod. Here stands what that trial rests
// on: that the switch is off as it comes and read on the game's thread only, that off is the old reading, that the
// builder reads each lifted list through the one type that knows where it is, and that the plain reader keeps nothing
// between calls. A list of the twelve read past that type would be found empty with the switch on, and fails here.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { existsSync, readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const game = 'unreal/TheaterCommand';
const root = `${game}/Source/TheaterCommand`;
const models = (): string => readFileSync(`${root}/Campaign/CampaignMiniatures.cpp`, 'utf8');

/** One of the reader's own functions in the file's unnamed namespace, whole: from its first line to its closing brace. */
const part = (source: string, opening: string): string => {
  const from = source.indexOf(`\n\t${opening}`);
  expect(from, opening).toBeGreaterThan(0);
  expect(source.indexOf(`\n\t${opening}`, from + 1), `${opening} stands twice`).toBe(-1);
  const till = source.indexOf('\n\t}\n', from);
  expect(till, opening).toBeGreaterThan(from);
  return source.slice(from, till);
};

const twelve = ['points', 'facings', 'paints', 'triangles', 'shade', 'part', 'camo_a', 'camo_b', 'wear', 'blend', 'soot', 'salt'];

describe('a model\'s long lists of numbers are read straight out of its file\'s text (tc.Speed.ModelFlat)', () => {
  it('the switch is off as it comes and is read in one place, on the game\'s thread', () => {
    const source = models();
    expect(source).toMatch(/\n\tTAutoConsoleVariable<int32> CVarModelFlat\(\s*TEXT\("tc\.Speed\.ModelFlat"\), 0,/);
    expect(source.match(/CVarModelFlat\./g)).toHaveLength(1);
    expect(source).toMatch(/\n\tint32 ModelFlat\(\)\s*\{\s*return CVarModelFlat\.GetValueOnGameThread\(\);\s*\}/);
  });

  it('a file\'s read has three beginnings, and each is handed the switch as the game\'s thread read it', () => {
    const source = models();
    // (its own line, and the three: the read in the frame that asks, the one warmed aside, the many read together)
    expect(source.match(/\bModelFlat\(\)/g)).toHaveLength(4);
    expect(source.match(/\bReadModelFile\(/g)).toHaveLength(4);
    expect(source).toMatch(/\n\t\t\tReadModelFile\(Name, OldVehiclesFlag\(\), bTorpedoLoad, ModelFlat\(\), Job, !bFar, bFar\);/);
    // (the two that read on another thread: read before the work is handed over, and carried in by value)
    expect(source).toMatch(/\n\tconst int32 Flat = ModelFlat\(\);[^\n]*\n(?:[^\n]*\n){0,6}?\tWarmFuture = TheaterSpeed::ModelAside\([^\n]*\[Job, bOld, Flat\]\(\)\n\t\{\n\t\tReadModelFile\(Job->Name, bOld, false, Flat, \*Job\);/);
    expect(source).toMatch(/\n\t\tconst int32 Flat = ModelFlat\(\);[^\n]*\n(?:[^\n]*\n){0,6}?\t\t\tAsyncThread\(\[Jobs, Next, bOld, Flat, bTorpedo, bWantNear\]\(\)\n(?:[^\n]*\n){0,6}?\t\t\t\t\tReadModelFile\(Jobs\[K\]->Job\.Name, bOld, bTorpedo, Flat, Jobs\[K\]->Job, bWantNear\);/);
    // (and nothing that may run on another thread asks the switch itself)
    for (const opening of ['TSharedPtr<FRaw> BuildRaw(', 'void BuildForms(', 'bool ReadFlat(', 'void ReadModelFile(', 'bool NumbersOf(']) {
      expect(part(source, opening), opening).not.toMatch(/ModelFlat\(\)|CVarModelFlat/);
    }
  });

  it('with the switch off a file is read as it always was', () => {
    const read = part(models(), 'void ReadModelFile(');
    // (the short way only at 1; otherwise, and wherever the short way declines, the whole text into the engine's tree)
    expect(read).toMatch(/bool bShort = false;\s*if \(Flat == 1\)\s*\{[^}]*if \(ReadFlat\(Path, File, Lifted\)\)\s*\{\s*BuildForms\(File, &Lifted, bTorpedo, Out, bWantNear, bWantFar\);\s*bShort = true;\s*\}\s*\}/);
    expect(read).toMatch(/if \(!bShort\)\s*\{\s*FString Text;\s*TSharedPtr<FJsonObject> File;\s*if \(FFileHelper::LoadFileToString\(Text, \*Path\) && FJsonSerializer::Deserialize\(TJsonReaderFactory<>::Create\(Text\), File\) && File\.IsValid\(\)\)\s*\{\s*BuildForms\(File, nullptr, bTorpedo, Out, bWantNear, bWantFar\);\s*\}\s*\}\s*Out\.Seconds = FPlatformTime::Seconds\(\) - Began;/);
    // (a null for the lifted lists is the tree alone, down to the builder)
    const forms = part(models(), 'void BuildForms(');
    expect(forms).toContain('Out.Near = BuildRaw(File, false, bTorpedo, Lifted != nullptr ? &Lifted->Of[0] : nullptr);');
    expect(forms).toContain('Out.Far = BuildRaw(File, true, bTorpedo, Lifted != nullptr ? &Lifted->Of[1] : nullptr);');
    expect(part(models(), 'bool ReadFlat(')).toMatch(/static const char\* const Forms\[\] = \{ "near", "far" \};/);
  });

  it('at 2 the old way\'s model is the one used, and the log says of every file whether the short way agrees', () => {
    const read = part(models(), 'void ReadModelFile(');
    const proof = read.slice(read.indexOf('if (Flat == 2)'));
    expect(proof.length).toBeGreaterThan(100);
    // (the second read fills a job of its own and never the caller's)
    expect(proof).toMatch(/FWarmJob Twin;/);
    expect(proof).toContain('BuildForms(File, &Lifted, bTorpedo, Twin, bWantNear, bWantFar);');
    expect(proof).not.toMatch(/\bOut\.(?:Near|Far|NearHash|FarHash|Seconds)\s*=[^=]/);
    expect(proof).toContain('Twin.Near.IsValid() != Out.Near.IsValid() || Twin.Far.IsValid() != Out.Far.IsValid() || Twin.NearHash != Out.NearHash || Twin.FarHash != Out.FarHash');
    // (the three lines a Mac night is read by)
    expect(proof).toContain('TEXT("Speed: model %s is not read the short way (tc.Speed.ModelFlat): it would be read whole, as before")');
    expect(proof).toContain('TEXT("Speed: model %s reads DIFFERENTLY the short way (tc.Speed.ModelFlat): near hash %08x against %08x, far %08x against %08x")');
    expect(proof).toContain('TEXT("Speed: model %s reads the same the short way (tc.Speed.ModelFlat): %d numbers in %d lists lifted, whole %.1f ms, short %.1f ms")');
  });

  it('the builder reads each of the twelve lists through the one type that knows where it is, and never from the tree itself', () => {
    const source = models();
    const named = source.match(/\n\tconst char\* const FlatLists\[\] = \{ ([^}]*) \};/);
    expect(named).not.toBeNull();
    expect(named![1].split(', ').map((name: string) => name.replace(/"/g, ''))).toEqual(twelve);
    const build = part(source, 'TSharedPtr<FRaw> BuildRaw(');
    // (a form is asked for its lists by NumbersOf alone: nothing else takes an array, a value or a field out of it)
    expect(build).not.toMatch(/\(\*Part\)->/);
    expect(build.match(/\*Part\b/g)!.length).toBe(build.match(/NumbersOf\(\*Part, Lifted, /g)!.length);
    // (no list that the file, a clip or a mark is asked for by name is one of the twelve)
    const asked = [...build.matchAll(/(?:TryGetArrayField|GetArrayField|HasTypedField<EJson::Array>)\(\s*TEXT\("([^"]*)"\)/g)].map((found) => found[1]);
    expect(asked.length).toBeGreaterThan(10);
    for (const name of twelve) {
      expect(asked, name).not.toContain(name);
    }
    // (every one of the twelve is asked of the form through the type: nine by name here, three by the aircraft's own helper)
    const byName = [...build.matchAll(/NumbersOf\(\*Part, Lifted, TEXT\("([^"]*)"\), /g)].map((found) => found[1]);
    expect([...new Set(byName)].sort()).toEqual(['camo_a', 'camo_b', 'facings', 'paints', 'part', 'points', 'shade', 'triangles']);
    const byHelper = [...build.matchAll(/\b(?:Numbers|Whole)\(TEXT\("([^"]*)"\), /g)].map((found) => found[1]);
    for (const name of ['wear', 'blend', 'soot', 'salt']) {
      expect(byHelper, name).toContain(name);
    }
    expect(build.match(/NumbersOf\(\*Part, Lifted, Field, List\)/g)!.length).toBeGreaterThanOrEqual(3);
    // (the type answers from the lifted numbers only where the form has such a list at all, as the tree would say)
    const of = part(source, 'bool NumbersOf(');
    expect(of).toMatch(/Out = FNumberList\(\);\s*if \(!Part->TryGetArrayField\(Field, Out\.Tree\)\)\s*\{\s*return false;\s*\}/);
  });

  it('the plain reader keeps nothing between calls, so any thread may ask it', () => {
    const plain = readFileSync(`${root}/Battle/ModelText.cpp`, 'utf8');
    expect(plain).not.toMatch(/\bstatic\b(?!_cast)/);
    expect(plain).not.toMatch(/\bthread_local\b|\bstd::atomic\b|\bstd::mutex\b|\bstd::once_flag\b/);
    // (its short way with a number is taken only where this very build's sums are exact, tried at each call)
    expect(plain).toMatch(/const bool bQuick = SumsAreExact\(\);/);
    expect(plain).toMatch(/#if defined\(FLT_EVAL_METHOD\) && FLT_EVAL_METHOD == 0/);
    expect(plain).toMatch(/MODELTEXT_NOINLINE double Quotient\(double \w+, double \w+\)/);
    expect(plain).toMatch(/MODELTEXT_NOINLINE double Product\(double \w+, double \w+\)/);
    // (and it knows nothing of the engine)
    expect(plain.match(/#include "[^"]*"/g)).toEqual(['#include "Battle/ModelText.h"']);
    expect(readFileSync(`${root}/Battle/ModelText.h`, 'utf8')).not.toMatch(/#include "/);
  });

  it('the trial that holds old against new is in the tree, with the reader as it stood before the switch', () => {
    const tools = `${game}/Tools/model_text`;
    for (const file of ['run.sh', 'raw_test.cpp', 'raw_shim.h', 'raw_before.inl', 'model_text_test.cpp']) {
      expect(existsSync(`${tools}/${file}`), file).toBe(true);
    }
    const run = readFileSync(`${tools}/run.sh`, 'utf8');
    expect(run).toContain('/^\\tint32 SchemeMonth\\(const FString& From\\)$/');
    expect(run).toContain('/^\\tstruct FRaw$/');
    expect(run).toContain('/^\\tvoid ReadModelFile\\(/');
    // (the lines the trial cuts out still open as it expects, once each)
    const source = models();
    expect(source.match(/\n\tint32 SchemeMonth\(const FString& From\)\n/g)).toHaveLength(1);
    expect(source.match(/\n\tstruct FRaw\n/g)).toHaveLength(1);
    expect(source.match(/\n\tvoid ReadModelFile\(/g)).toHaveLength(1);
    // (the old reader kept for the comparison asks the tree for every list, and knows no switch)
    const before = readFileSync(`${tools}/raw_before.inl`, 'utf8').replace(/^\/\/[^\n]*\n/gm, ''); // (less its heading)
    expect(before).not.toMatch(/ModelFlat|NumbersOf|ModelText::/);
    expect(before).toContain('TryGetArrayField(TEXT("points")');
  });
});
