// A billed flight must draw the game Brian plays, and a trial of leaving hidden things out (25 December 2026).
// Brian, 25 December: "i dont want to compromise the graphics but finding ways to make it run smoother".
//
// 1. THE BILL'S OWN PICTURE. The Mac's logs of 24 December show that every launch with the engine's CSV bill on its
//    command line kept its Saved folder under ~/Library/Application Support/Epic/UnrealEngine/5.8 and not in the
//    game's folder (the profiler starts "a boot time capture" before the engine knows which game it runs). So no
//    billed launch read the game's saved picture levels: it drew bounced light, reflections, lens effects and effects
//    at the engine's own 3 where the game has 1, 1, 2 and 2 (and with them a colour buffer twice as wide and twice
//    the smoke's spawn rate). Every bill until 25 December priced that heavier picture. night-speed.sh's price() now
//    reads the game's saved levels and gives them to the launch by name, in the ONE -TheaterSet word the game reads.
//    Held here: which levels are given and which never (the three the game sets by code, which a value from the
//    command line would outrank), the joining of the words, the saying of it after each flight, and that the game's
//    code still sets only those three.
// 2. speed-hidden-nor: Normandy with the engine's ways of leaving out copies hidden behind others in turns. Nothing
//    of the game is changed by it; held here are its place, its launch words and its guard.
// Nothing here judges a flight.
// @ts-ignore (node's own modules: the test reads the game's sources and runs the Mac's shell functions)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { mkdirSync, mkdtempSync, readdirSync, readFileSync, statSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const source = `${root}/Source/TheaterCommand`;
const night: string = readFileSync(`${root}/Tools/speed_night/night-speed.sh`, 'utf8');
const lines: string[] = night.split('\n');

/** The lines of one shell function of the script, from its first line to the one that ends it. */
function shell(name: string, last: string): string {
  const from: number = lines.findIndex((l: string) => l.startsWith(`${name}() {`));
  expect(from, name).toBeGreaterThan(0);
  const to: number = lines.findIndex((l: string, i: number) => i >= from && l.includes(last));
  expect(to, `${name}'s end`).toBeGreaterThanOrEqual(from);
  return lines.slice(from, to + 1).join('\n');
}

const levels: string = shell('levels', 'paste -s -d, -; return 0; done; }');
const flewat: string = shell('flewat', 'v["EffectsQuality"] }\'; }');
const price: string = shell('price', 'of tree and hedge meshes drawn:');

/** Every .cpp and .h under the game's source. */
function sources(dir: string): string[] {
  const out: string[] = [];
  for (const name of readdirSync(dir) as string[]) {
    const path: string = join(dir, name);
    if (statSync(path).isDirectory()) out.push(...sources(path));
    else if (name.endsWith('.cpp') || name.endsWith('.h')) out.push(path);
  }
  return out;
}

/** price() run in a scratch folder with a stand-in for the flight: what words the launch got, and what was said. */
function fly(saved: string | null, words: string[], gear: string, before: string = ''): { words: string[]; said: string } {
  const dir: string = mkdtempSync(join(tmpdir(), 'speed-bill-'));
  const game: string = join(dir, 'game');
  mkdirSync(join(game, 'Saved', 'Config', 'MacEditor'), { recursive: true });
  mkdirSync(join(game, 'Saved', 'Profiling', 'CSV'), { recursive: true });
  mkdirSync(join(dir, 'out', 'gpu'), { recursive: true });
  mkdirSync(join(dir, 'kit', 'logs'), { recursive: true });
  if (saved !== null) writeFileSync(join(game, 'Saved', 'Config', 'MacEditor', 'GameUserSettings.ini'), saved);
  const script: string = [
    `P='${game}'; O='${dir}/out'; D='${dir}/kit'; HOME='${dir}'`,
    // the flight's stand-in: its words one a line, a log that says what a billed launch's log says, and a CSV
    'fly() { shift; local n="$1"; shift 3; printf "%s\\n" "$@" > "$O/words"',
    '  { echo "LogConfig: Applying CVar settings from Section [PostProcessQuality@3] File [Scalability]"',
    '    echo "LogConfig: Applying CVar settings from Section [EffectsQuality@3] File [Scalability]"',
    '    echo "LogConfig: Applying CVar settings from Section [GlobalIlluminationQuality@3] File [Scalability]"',
    '    echo "LogConfig: Applying CVar settings from Section [ReflectionQuality@3] File [Scalability]"',
    '    case "$*" in *sg.PostProcessQuality=2*) echo "LogConfig: Applying CVar settings from Section [PostProcessQuality@2] File [Scalability]";; esac',
    '    case "$*" in *sg.EffectsQuality=2*) echo "LogConfig: Applying CVar settings from Section [EffectsQuality@2] File [Scalability]";; esac',
    '    case "$*" in *sg.GlobalIlluminationQuality=1*) echo "LogConfig: Applying CVar settings from Section [GlobalIlluminationQuality@1] File [Scalability]";; esac',
    '    case "$*" in *sg.ReflectionQuality=1*) echo "LogConfig: Applying CVar settings from Section [ReflectionQuality@1] File [Scalability]";; esac',
    '  } > "$D/logs/$n.log"; sleep 1; echo "GPU/Total,GPU/Shadows" > "$P/Saved/Profiling/CSV/Profile(1).csv"; }',
    levels, flewat, price,
    `G=(${gear})`,
    `${before} price a-flight ${words.map((w: string) => `'${w}'`).join(' ')}`,
  ].join('\n');
  const ran = spawnSync('bash', ['-c', script], { encoding: 'utf8' });
  expect(ran.status, String(ran.stderr)).toBe(0);
  expect(String(ran.stderr)).toBe('');
  return { words: String(readFileSync(join(dir, 'out', 'words'), 'utf8')).trim().split('\n'), said: String(ran.stdout) };
}

const SAVED: string = [
  '[ScalabilityGroups]', 'sg.ResolutionQuality=100', 'sg.ViewDistanceQuality=3', 'sg.AntiAliasingQuality=2', 'sg.ShadowQuality=2',
  'sg.GlobalIlluminationQuality=1', 'sg.ReflectionQuality=1', 'sg.PostProcessQuality=2', 'sg.TextureQuality=3', 'sg.EffectsQuality=2',
  'sg.FoliageQuality=3', 'sg.ShadingQuality=3', 'sg.LandscapeQuality=3', '', '[/Script/Engine.GameUserSettings]', 'bUseVSync=False', '',
].join('\r\n');

describe('A billed flight draws the game as Brian plays it', () => {
  it('reads the saved levels in the folder of the game that is flown', () => {
    expect(levels).toContain('"$P/Saved/Config/MacEditor/GameUserSettings.ini"');
    expect(levels).toContain('"$P/Saved/Config/Mac/GameUserSettings.ini"');
    // read only: nothing is written, moved or copied into either Saved folder
    expect(levels).not.toMatch(/\b(cp|mv|rm|tee|sed -i)\b|>/);
  });

  it('never gives a level that the game sets itself by code, nor the picture size', () => {
    const given: string = (levels.match(/\^sg\\\.\(([A-Za-z|]+)\)Quality=/) ?? ['', ''])[1];
    const groups: string[] = given.split('|');
    expect(groups).toEqual(['ViewDistance', 'GlobalIllumination', 'Reflection', 'PostProcess', 'Texture', 'Effects', 'Foliage', 'Shading', 'Landscape']);
    // what the game's code sets: a value from the command line would outrank it (ECVF_SetByConsole over SetByCode),
    // and a battle's own shadow level would never be taken
    const set = new Set<string>();
    for (const path of sources(source)) {
      const text: string = readFileSync(path, 'utf8');
      for (const m of text.matchAll(/TEXT\("sg\.([A-Za-z]+)Quality"\)/g)) set.add(m[1]);
    }
    expect([...set].sort()).toEqual(['AntiAliasing', 'Shadow']);
    for (const byCode of set) expect(groups).not.toContain(byCode);
    expect(groups).not.toContain('Resolution');
  });

  it('gives them in the one -TheaterSet word, joined with the words of the piece and of the gear', () => {
    const { words, said } = fly(SAVED, ['-TheaterSteps=a.txt', '-TheaterSet=tc.Speed.WarmField=0,tc.Speed.WarmTell=1'],
      '-csvGpuStats -csvCaptureFrames=8500 "-TheaterSet=rhi.Metal.SampleComputeEncoderTimings=1"');
    const sets: string[] = words.filter((w: string) => w.startsWith('-TheaterSet='));
    expect(sets).toHaveLength(1);
    expect(sets[0]).toBe('-TheaterSet=tc.Speed.WarmField=0,tc.Speed.WarmTell=1,rhi.Metal.SampleComputeEncoderTimings=1,'
      + 'sg.EffectsQuality=2,sg.FoliageQuality=3,sg.GlobalIlluminationQuality=1,sg.LandscapeQuality=3,sg.PostProcessQuality=2,'
      + 'sg.ReflectionQuality=1,sg.ShadingQuality=3,sg.TextureQuality=3,sg.ViewDistanceQuality=3');
    expect(sets[0]).not.toMatch(/sg\.(Shadow|AntiAliasing|Resolution)Quality/);
    // the other words as before, in their order
    expect(words.filter((w: string) => !w.startsWith('-TheaterSet='))).toEqual(['-TheaterSteps=a.txt', '-TheaterFightEveryLook', '-csvGpuStats', '-csvCaptureFrames=8500']);
    expect(said).toContain("billed at the game's own saved picture levels, given by name (EffectsQuality=2".replace('Quality', ''));
    expect(said).toContain("the log's last word: bounced light 1, reflections 1, lens effects 2, effects 2");
    expect(said).toContain('1 rows; 2 parts priced');
  });

  it('makes the word where neither the piece nor the gear has one', () => {
    const { words } = fly(SAVED, ['-TheaterLandLive=normandy-1944'], '-csvGpuStats');
    const sets: string[] = words.filter((w: string) => w.startsWith('-TheaterSet='));
    expect(sets).toHaveLength(1);
    expect(sets[0].startsWith('-TheaterSet=sg.EffectsQuality=2,')).toBe(true);
  });

  it('flies as before when asked to, and says which picture that is', () => {
    const { words, said } = fly(SAVED, ['-TheaterSet=tc.Speed.WarmField=1'], '-csvGpuStats', 'BILLLEVELS=engine');
    expect(words.filter((w: string) => w.startsWith('-TheaterSet='))).toEqual(['-TheaterSet=tc.Speed.WarmField=1']);
    expect(said).toContain("BILLED AT THE ENGINE'S OWN PICTURE LEVELS, as every bill until 25 Dec (BILLLEVELS=engine)");
    expect(said).toContain("the log's last word: bounced light 3, reflections 3, lens effects 3, effects 3");
  });

  it('says so loudly where the game has no saved levels to give', () => {
    const { words, said } = fly(null, ['-TheaterSteps=a.txt'], '-csvGpuStats');
    expect(words.filter((w: string) => w.startsWith('-TheaterSet='))).toEqual([]);
    expect(said).toContain('NO SAVED PICTURE LEVELS FOUND under');
    expect(said).toContain("BILLED AT THE ENGINE'S OWN, a heavier picture than the game Brian plays");
    expect(said).toContain('Tell the speed thread');
  });

  it('takes nothing but whole levels from the saved file', () => {
    const odd: string = ['[ScalabilityGroups]', 'sg.PostProcessQuality=2', 'sg.EffectsQuality=2; rm -rf x', 'sg.ReflectionQuality=$(id)', 'sg.GlobalIlluminationQuality=1.5',
      ' sg.TextureQuality=3', 'sg.FoliageQuality=3', ''].join('\n');
    const { words } = fly(odd, ['-TheaterSteps=a.txt'], '-csvGpuStats');
    expect(words.filter((w: string) => w.startsWith('-TheaterSet='))).toEqual(['-TheaterSet=sg.FoliageQuality=3,sg.PostProcessQuality=2']);
  });

  it('keeps the head honest about the older bills', () => {
    expect(night).toContain('CORRECTED 25 Dec: those two launches did not draw the same picture.');
    expect(night).toContain("THE BILL'S LAUNCH DREW ANOTHER GAME THAN BRIAN PLAYS");
    expect(night).toContain('Bills of 24 and 25 Dec compare with each other, not with a bill flown from here on.');
  });
});

describe('speed-hidden-nor, the trial of leaving out what is hidden behind other things', () => {
  const hidden: string = shell('hidden', 'stills of 12 in hiddenpairs');
  const list: string[] = ((lines.find((l: string) => l.startsWith('[ $# -gt 0 ] || set -- ')) ?? '').replace('[ $# -gt 0 ] || set -- ', '')).trim().split(/\s+/);

  it('stands right after speed-straight-nor, once', () => {
    expect(list.filter((n: string) => n === 'speed-hidden-nor')).toHaveLength(1);
    expect(list[list.indexOf('speed-hidden-nor') - 1]).toBe('speed-straight-nor');
    expect(list).toHaveLength(41);
  });

  it('flies Normandy as built, with the four settings in turns and a still under each', () => {
    expect(hidden).toContain('take -TheaterLandLive=normandy-1944 "-TheaterLandScript={OUT}"');
    expect(hidden).toContain('"-TheaterLookTime=base|hidden:r.InstanceCulling.OcclusionCull=1|both:r.InstanceCulling.OcclusionCull=1,r.InstanceCulling.OcclusionQueries=1|classic:r.AllowOcclusionQueries=1"');
    expect(hidden).toContain('-TheaterLookTimeSettle=2.5 -TheaterLookTimeMeasure=2 -TheaterLookTimeHold=125,305,330 "-TheaterLookTimeStills=$O/hiddenpairs"');
    // nothing of the game is set for the whole launch, and no bill runs beside it
    expect(hidden).not.toContain('-TheaterSet=');
    expect(hidden).not.toContain('-csv');
    expect(hidden).toContain('names no console variable');
  });

  it('is left out, unmarked, by a game that cannot hold a view under each setting', () => {
    const piece: string = lines.find((l: string) => l.startsWith('  speed-hidden-nor)')) ?? '';
    expect(piece).toContain('if has "TheaterLookTimeHold" Look/WholeLook.cpp; then once "$NOW$n" hidden; else out "$n"');
    expect(readFileSync(`${source}/Look/WholeLook.cpp`, 'utf8')).toContain('TheaterLookTimeHold');
  });

  it('is the battle that switches the questions off, so that "classic" is a change', () => {
    const battle: string = readFileSync(`${source}/Battle/LandBattle.cpp`, 'utf8');
    const at: number = battle.indexOf('TEXT("TheaterLandOcclusion=")');
    expect(at).toBeGreaterThan(0);
    const there: string = battle.slice(at, at + 600);
    expect(there).toContain('FindConsoleVariable(TEXT("r.AllowOcclusionQueries"))');
    expect(there).toContain('Variable->Set(TEXT("0"), ECVF_SetByCode);');
    // the head says what the Mac found when the questions were last asked, so that nobody reads "classic" as new
    expect(night).toContain('on 23 November the questions cost the Mac about 4 frames a second');
  });

  it('says in the head what a still can and cannot show', () => {
    expect(night).toContain('#   speed-hidden-nor  7 min  WHAT IS HIDDEN BEHIND OTHER THINGS IS STILL DRAWN');
    expect(night).toContain('still cannot show copies popping in as the eye moves');
  });
});
