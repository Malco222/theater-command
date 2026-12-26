// The launch trim (waste, 25 December 2026). A launch of the 3D game on the MacBook Air mounts 263 of Unreal's plugins
// and loads 250 libraries out of them: some 2.5 s of every launch, and the game's own code links one of them.
// Tools/launch_trim/trimwords.py writes the launch word that leaves the others out (-DisablePlugins=...), on the
// strength of three plugins it always keeps; trimread.py reads what a trial launch saved and whether anything missed
// them; run.sh holds both against made-up launches.
//
// What that check cannot see is the game itself: the day somebody gives the game a new plugin to lean on (a module in
// Build.cs, an asset out of a plugin's folder, a class of a plugin named in a setting or an asset), a launch with the
// word would lose it, and by then nobody remembers the word. So what the game leans on is pinned here, and each check
// says where to add the plugin's name (KEEP in trimwords.py) when it turns red.
// @ts-ignore (node's own module: the test reads the 3D game's files from the tree)
import { existsSync, readFileSync, readdirSync, statSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const game = 'unreal/TheaterCommand';
const tool = `${game}/Tools/launch_trim`;
const words = (): string => readFileSync(`${tool}/trimwords.py`, 'utf8');

/** The names between a Python name's opening and the line that closes it, by a pattern for one name. */
const block = (source: string, opens: string, closes: string): string => {
  expect(source.split(opens).length - 1, opens).toBe(1);
  const from = source.indexOf(opens);
  const till = source.indexOf(closes, from);
  expect(till, opens).toBeGreaterThan(from);
  return source.slice(from + opens.length, till);
};
const keep = (): string[] => [...block(words(), '\nKEEP = {\n', '\n}\n').matchAll(/^ {4}'(\w+)':/gm)].map((m) => m[1]);
const tools = (): string[] => [...block(words(), '\nTOOLS = (\n', '\n).split()').matchAll(/\b[A-Za-z]\w+\b/g)].map((m) => m[0]);
const foreign = (): string[] =>
  [...block(words(), '\nFOREIGN = {\n', '\n}\n').matchAll(/^ {8}'([\w ]+)'/gm)].flatMap((m) => m[1].trim().split(/\s+/));
const mounted = (): string[] =>
  readFileSync(`${tool}/mounted-5.8.4.txt`, 'utf8').split('\n').filter((l: string) => l && !l.startsWith('#')).map((l: string) => l.split('\t')[0]);

/** Every file under a folder, by its path. */
const under = (folder: string): string[] =>
  readdirSync(folder).flatMap((name: string) => {
    const path = `${folder}/${name}`;
    return statSync(path).isDirectory() ? under(path) : [path];
  });

// Unreal's own modules the game is built on (Engine/Source, in every launch whatever is mounted).
const ENGINES_OWN = [
  'Core', 'CoreUObject', 'Engine', 'InputCore', 'Json', 'GeometryCore', 'Slate', 'SlateCore', 'UMG', 'RenderCore', 'RHI',
  'ImageCore', 'MovieSceneCapture', 'MeshDescription', 'StaticMeshDescription', 'AudioMixer',
];

describe('the launch trim: what the game leans on is what the word keeps', () => {
  it('the three places of trimwords.py are read whole and no name stands in two', () => {
    expect(keep()).toEqual(['ProceduralMeshComponent', 'EnhancedInput', 'ACLPlugin']);
    expect(tools().length).toBe(20);
    expect(foreign().length).toBe(139);
    const all = [...keep(), ...tools(), ...foreign()];
    expect(new Set(all).size).toBe(all.length);
    const was = new Set(mounted());
    expect(was.size).toBe(263);
    expect(all.filter((name) => !was.has(name)), 'a sorted name the Mac never mounted: misspelt?').toEqual([]);
  });

  it('every plugin the project file switches on is kept or one of the editor tools', () => {
    const project = JSON.parse(readFileSync(`${game}/TheaterCommand.uproject`, 'utf8'));
    const named: string[] = project.Plugins.filter((p: { Enabled: boolean }) => p.Enabled).map((p: { Name: string }) => p.Name);
    expect(named.length).toBeGreaterThan(10);
    const known = new Set([...keep(), ...tools()]);
    expect(named.filter((name) => !known.has(name)), 'a new plugin in TheaterCommand.uproject: if the RUNNING game needs it, add it to KEEP in Tools/launch_trim/trimwords.py; if only the editor does, to TOOLS').toEqual([]);
    // (the one the game itself needs is switched on for every target, the tools for the editor's alone)
    const forAll = project.Plugins.filter((p: { TargetAllowList?: string[] }) => !p.TargetAllowList).map((p: { Name: string }) => p.Name);
    expect(forAll).toEqual(['ProceduralMeshComponent']);
    expect(project.DisableEnginePluginsByDefault, 'the project file itself leaves the engine\'s plugins as they come: the trim is a launch word').toBeUndefined();
  });

  it('every module the game is built on is the engine\'s own or out of a kept plugin', () => {
    const rules = readFileSync(`${game}/Source/TheaterCommand/TheaterCommand.Build.cs`, 'utf8');
    const lines = rules.split('\n').filter((l: string) => !l.trim().startsWith('//')).join('\n');
    const asked = new Set<string>();
    for (const m of lines.matchAll(/DependencyModuleNames\.(?:AddRange\(new string\[\]\s*\{([^}]*)\}|Add\(([^)]*)\))/g)) {
      for (const q of (m[1] ?? m[2]).matchAll(/"(\w+)"/g)) asked.add(q[1]);
    }
    expect(asked.size).toBeGreaterThan(12);
    const known = new Set([...ENGINES_OWN, ...keep()]);
    expect([...asked].filter((name) => !known.has(name)), 'a new module in TheaterCommand.Build.cs: if it lies in a plugin (Engine/Plugins), add the plugin to KEEP in Tools/launch_trim/trimwords.py; if it is the engine\'s own (Engine/Source), to ENGINES_OWN here').toEqual([]);
    expect(asked.has('ProceduralMeshComponent')).toBe(true);
  });

  it('the game\'s code loads nothing out of a plugin\'s folder and no module by name but the engine\'s', () => {
    const roots = new Set<string>();
    const byName = new Set<string>();
    const scripts = new Set<string>();
    for (const path of under(`${game}/Source`)) {
      if (!/\.(cpp|h|cs)$/.test(path)) continue;
      const text = readFileSync(path, 'utf8');
      // (what a path is looked through for, as Contains(TEXT("/Textures/")), lies inside it and begins none)
      for (const m of text.matchAll(/(?<!Contains\()TEXT\("\/(\w+)\//g)) roots.add(m[1]);
      for (const m of text.matchAll(/(?:LoadModule\w*|GetModule\w*|IsModuleLoaded)(?:<[^>]*>)?\(\s*(?:TEXT\()?"(\w+)"/g)) byName.add(m[1]);
      for (const m of text.matchAll(/\/Script\/(\w+)/g)) scripts.add(m[1]);
    }
    // (/Game is the game's own folder and /Engine the engine's; the other three are places on the Mac's disk)
    expect([...roots].sort(), 'a new folder a path begins with: a plugin\'s (as /Niagara/...) needs the plugin in KEEP').toEqual(['Engine', 'Game', 'System', 'bin', 'usr']);
    expect([...byName].sort(), 'a module loaded by its name: out of a plugin it needs the plugin in KEEP').toEqual(['ImageWrapper']);
    expect([...scripts].sort(), 'a class named by its /Script/ path: out of a plugin it needs the plugin in KEEP').toEqual([]);
  });

  it('the game\'s assets and settings name the engine\'s own classes, and the import notes of three textures', () => {
    const inAssets = new Set<string>();
    let assets = 0;
    for (const path of under(`${game}/Content`)) {
      if (!/\.(uasset|umap)$/.test(path)) continue;
      assets += 1;
      for (const m of readFileSync(path).toString('latin1').matchAll(/\/Script\/(\w+)/g)) inAssets.add(m[1]);
    }
    expect(assets).toBeGreaterThan(10);
    // (Interchange's four are the notes the editor keeps of how a texture was imported: nothing drawn reads them. A
    // launch without the Interchange plugin warns that it cannot find their classes: trimwords.py says so.)
    expect([...inAssets].sort(), 'an asset names a class of a module new here: out of a plugin it needs the plugin in KEEP').toEqual([
      'CoreUObject', 'Engine', 'InterchangeCore', 'InterchangeEngine', 'InterchangeFactoryNodes', 'InterchangePipelines',
      'NavigationSystem', 'UnrealEd',
    ]);
    const inSettings = new Set<string>();
    for (const path of under(`${game}/Config`)) {
      for (const m of readFileSync(path, 'utf8').matchAll(/\/Script\/(\w+)/g)) inSettings.add(m[1]);
    }
    expect([...inSettings].sort(), 'a setting names a class of a module new here: out of a plugin it needs the plugin in KEEP').toEqual([
      'AndroidFileServerEditor', 'Engine', 'EngineSettings', 'HardwareTargeting', 'MacTargetPlatform', 'TP_Blank',
      'TheaterCommand', 'UnrealEd', 'WindowsTargetPlatform',
    ]);
  });

  it('the readers and their own check are there', () => {
    for (const name of ['trimwords.py', 'trimread.py', 'selfcheck.py', 'run.sh', 'mounted-5.8.4.txt']) {
      expect(existsSync(`${tool}/${name}`), name).toBe(true);
    }
    // (no Mac's log is kept in the tree: a log names the folders of the machine it was written on)
    expect(readdirSync(tool).filter((name: string) => name.endsWith('.log'))).toEqual([]);
    expect(readFileSync(`${tool}/trimread.py`, 'utf8')).toContain('THE WORD WAS NOT TAKEN');
  });
});
