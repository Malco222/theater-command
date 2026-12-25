// tc.Speed.AssetsAhead (the 3D game's start; waste, 25 December 2026). A -game run of the editor's build has no ready-made
// list of its assets, and in all 46 launches of 23 December whose logs carry the engine's lines the engine begins to look
// through its 13,577 asset files only at the very last step of its start, and the start stands still for it: 0.5 to 1.8
// seconds. With the switch on the game's module begins the same search as it starts, aside (LaunchAhead.cpp), and what
// is left of it is waited for at that last step.
//
// What the file does when asked in every way a launch can ask is held by Tools/launch_ahead/run.sh, which builds it.
// What stands here is what that run cannot see: where the module calls it, that nothing else of the game's own touches
// the engine's list of assets (so nothing of the game can read it half made), and that the search is never asked to be
// waited for as the module starts.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { existsSync, readFileSync, readdirSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand/Source/TheaterCommand';
const tools = 'unreal/TheaterCommand/Tools/launch_ahead';
const ahead = (): string => readFileSync(`${root}/LaunchAhead.cpp`, 'utf8');
const module = (): string => readFileSync(`${root}/TheaterCommand.cpp`, 'utf8');

/** From the line that opens a function to the first line that closes one at its own depth. */
const body = (source: string, firstLine: string, close = '\n}\n'): string => {
  const from = source.indexOf(firstLine);
  expect(from, firstLine).toBeGreaterThanOrEqual(0);
  const till = source.indexOf(close, from);
  expect(till, firstLine).toBeGreaterThan(from);
  return source.slice(from, till);
};

/** The places of these words in a text, each there once, in the order they are given. */
const inOrder = (text: string, words: string[]): void => {
  let last = -1;
  for (const word of words) {
    expect(text.split(word).length - 1, word).toBe(1);
    const at = text.indexOf(word);
    expect(at, word).toBeGreaterThan(last);
    last = at;
  }
};

describe('the engine\'s search of its asset files is begun as the game starts (tc.Speed.AssetsAhead)', () => {
  it('the switch is off as it comes, and with it off, in the editor or in a tool, the engine is asked nothing', () => {
    expect(ahead()).toMatch(/TAutoConsoleVariable<int32> CVarAssetsAhead\(\s*TEXT\("tc\.Speed\.AssetsAhead"\), 0,/);
    const begin = body(ahead(), '\nvoid LaunchAhead::Begin()\n');
    // (the two ways out stand before the first word to the engine's list)
    inOrder(begin, [
      'if (!IsRunningGame() || IsRunningCommandlet())\n\t{\n\t\treturn;',
      'WishAtStart(TEXT("tc.Speed.AssetsAhead"), CVarAssetsAhead.GetValueOnGameThread()) == 0)\n\t{\n\t\treturn;\n\t}',
      'IAssetRegistry* Registry = IAssetRegistry::Get();',
      'if (!Registry)',
      'if (Registry->IsSearchAllAssets())',
      'Registry->SearchAllAssets(false);',
      'FCoreDelegates::OnFEngineLoopInitComplete.AddStatic(&AssetsAtTheStartsEnd);',
    ]);
    expect(begin.split('IAssetRegistry::Get()').length - 1).toBe(1);
  });

  it('the search is begun aside and never waited for as the module starts; the wait is at the engine\'s last step alone', () => {
    const source = ahead();
    expect(source.match(/->SearchAllAssets\(/g)).toHaveLength(1);
    expect(source).not.toMatch(/->SearchAllAssets\(true\)|ScanPathsSynchronous|ScanFilesSynchronous/);
    expect(source.match(/WaitForCompletion\(/g)).toHaveLength(1);
    const end = body(source, '\tvoid AssetsAtTheStartsEnd()\n', '\n\t}\n');
    // (it waits only where the search was begun here, and once)
    inOrder(end, ['if (!Registry || AssetsBegunAt == 0.0)\n\t\t{\n\t\t\treturn;\n\t\t}', 'Registry->WaitForCompletion();', 'AssetsBegunAt = 0.0;']);
    expect(body(source, '\nvoid LaunchAhead::Begin()\n')).not.toContain('WaitForCompletion');
  });

  it('the module begins it once, after the ship list has set its switch and before the map\'s ground', () => {
    const start = body(module(), 'virtual void StartupModule() override', '\n\t}\n');
    inOrder(start, ['Release2Ship::Apply();', 'LaunchAhead::Begin();', 'GroundAhead::Begin();']);
    expect(module().split('LaunchAhead::').length - 1).toBe(1);
  });

  it('nothing else of the game\'s own touches the engine\'s list of assets, so none of it can read the list half made', () => {
    const files = (readdirSync(root, { recursive: true }) as string[]).filter((name) => /\.(h|cpp)$/.test(name));
    // (the list's own names in the code; the one loader the game uses, the worn cards' UAssetManager::GetStreamableManager, loads by path and asks no list)
    const users = files.filter((name) => /IAssetRegistry|FAssetRegistryModule|AssetRegistry\/|FARFilter|FAssetData\b|GetAssetRegistry\(/.test(readFileSync(`${root}/${name}`, 'utf8'))).map((name) => name.replace(/\\/g, '/')).sort();
    expect(users).toEqual(['LaunchAhead.cpp']);
  });

  it('a launch\'s -TheaterSet word is read as the table reads it: one word, pairs by commas, the last one said counts', () => {
    const wish = body(ahead(), '\nint32 LaunchAhead::WishAtStart(');
    inOrder(wish, ['FParse::Value(FCommandLine::Get(), TEXT("TheaterSet="), Asked, false)', 'Asked.ParseIntoArray(Each, TEXT(","), true);',
      'One.Split(TEXT("="), &Said, &Value)', 'Said.Equals(Name, ESearchCase::IgnoreCase)', 'Wish = FCString::Atoi(*Value);', 'return Wish;']);
    // (the table's own reading, which this one keeps step with)
    const table = readFileSync(`${root}/Campaign/TheaterSpeed.cpp`, 'utf8');
    expect(table).toContain('FParse::Value(FCommandLine::Get(), TEXT("TheaterSet="),');
  });

  it('the proof stands beside it, with stand-ins of its own', () => {
    for (const name of ['run.sh', 'launch_proof.cpp', 'shim/CoreMinimal.h', 'shim/AssetRegistry/IAssetRegistry.h', 'shim/Misc/CoreDelegates.h']) {
      expect(existsSync(`${tools}/${name}`), name).toBe(true);
    }
    const run = readFileSync(`${tools}/run.sh`, 'utf8');
    expect(run).toContain('"$S/LaunchAhead.cpp"');
    expect(run.match(/^ask /gm)!.length).toBeGreaterThanOrEqual(14);
  });
});
