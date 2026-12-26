#!/usr/bin/env python3
"""selfcheck.py: the stand-alone kit held against a made-up game, a stand-in for Unreal's tools and made-up logs.

No Unreal and no Mac: a small repository is made in a temporary folder (sources that reach for files the ways the
game's do, a Content with loose files and assets, the repository's data), the kit is copied into it, and a stand-in
engine (two shell scripts that do what Build.sh and RunUAT.sh would leave behind) lets package.sh and run.sh run
whole. What it cannot show is the trial itself: that Unreal 5.8.4 compiles, cooks and stages this game, and what the
stand-alone game then saves. check.sh runs this. python3 -I, standard library only.
"""
import os
import shutil
import stat
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.dont_write_bytecode = True
import reaches  # noqa: E402

FAILED = []
COUNT = [0]


def check(what, ok, shown=''):
    COUNT[0] += 1
    if not ok:
        FAILED.append(what)
        print('FAIL  %s%s' % (what, ('\n      ' + str(shown)[:1200]) if shown else ''))


def write(path, text, mode=None):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w') as f:
        f.write(text)
    if mode:
        os.chmod(path, mode)


def run(words, env=None, cwd=None):
    e = dict(os.environ)
    e.update(env or {})
    done = subprocess.run(words, capture_output=True, text=True, env=e, cwd=cwd)
    return done.returncode, done.stdout + done.stderr


GOOD_CPP = r'''
#include "Thing.h"
// a path in a sentence: TEXT("/Game/Campaign/Materials/M_Land is missing or older than this build")
void Load()
{
	LoadObject<UMaterial>(nullptr, TEXT("/Game/Campaign/Materials/M_Land.M_Land"));
	LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	const FString Sound = FString::Printf(TEXT("/Game/Campaign/Sounds/%s.%s"), *Name, *Name);
	const FString Models = FPaths::ProjectContentDir() / TEXT("Models") / (Kind + TEXT(".json"));
	const FString Mix = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Data/Sound/mix.json"));
	const FString Saves = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Campaign"), bPictures ? TEXT("Saves-pictures") : TEXT("Saves"));
	const FString Map = FCampaignMapData::ResolveDataFile(bFar ? TEXT("world-whole.json") : TEXT("world-americas.json"), TEXT("src/generated"));
	const FString Nations = FCampaignMapData::ResolveDataFile(TEXT("nations.json"), TEXT("data/campaign"));
	const FString Table = FCampaignMapData::ResolveDataFile(TEXT("unit-table.json"), TEXT("data/campaign"));
	if (FPaths::FileExists(Mix) && FPlatformProcess::ExecProcess(TEXT("/usr/bin/say"), TEXT("-v ?"), &Code, &Out, &Err)) {}
#if !WITH_EDITOR
	NeverCompiledSoFar();
#endif
}
'''
DATA_CPP = r'''
FString FCampaignMapData::ResolveDataFile(const FString& FileName, const FString& RepoRelativeDir)
{
	const FString Repo = FPaths::Combine(FPaths::ProjectDir(), TEXT("../.."), RepoRelativeDir, FileName);
	return Repo;
}
'''
HUD_CPP = r'''
void Credits() { FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Sounds/Real/credits.json"))); }
'''

BUILD_SH = r'''#!/bin/bash
# stand-in for Unreal's Build.sh
if [ "${FAKE_COMPILE_FAILS:-0}" = 1 ]; then
  echo "/Users/x/proj/Source/TheaterCommand/Battle/StraightMesh.cpp:115:7: error: no member named 'bDoFastBuild' in 'UStaticMesh'"
  echo "/Users/x/proj/Source/TheaterCommand/Battle/StraightMesh.cpp:127:17: error: use of undeclared identifier 'IsRayTracingAllowed'"
  echo "/Users/x/proj/Source/TheaterCommand/Battle/Other.cpp:12:3: error: use of undeclared identifier 'IsRayTracingAllowed'"
  exit 6
fi
echo "Building TheaterCommand..."; echo "Total execution time: 61.20 seconds"
'''
UAT_SH = r'''#!/bin/bash
# stand-in for Unreal's RunUAT.sh: leaves behind what a cook and a stage would
STAGE=""; PROJECT=""; COOK=0
for A in "$@"; do
  case "$A" in
    -stagingdirectory=*) STAGE="${A#-stagingdirectory=}" ;;
    -project=*) PROJECT="${A#-project=}" ;;
    -cook) COOK=1 ;;
  esac
done
echo "words: $*"
[ "${FAKE_PACK_FAILS:-0}" = 1 ] && { echo "LogCook: Error: something broke"; echo "BUILD FAILED"; echo "AutomationTool exiting with ExitCode=25 (Error_UnknownCookFailure)"; exit 25; }
P="$(dirname "$PROJECT")"
if [ "$COOK" = 1 ]; then
  C="$P/Saved/Cooked/Mac"
  mkdir -p "$C/Engine/Content/BasicShapes" "$C/TheaterCommand/Content/Campaign/Materials"
  : > "$C/Engine/Content/BasicShapes/Cube.uasset"
  [ "${FAKE_COOK_HOLE:-0}" = 1 ] || : > "$C/Engine/Content/BasicShapes/Sphere.uasset"
  : > "$C/TheaterCommand/Content/Campaign/Materials/M_Land.uasset"
  echo "LogCook: Display: Cooked packages 412 Packages Remain 0 Total 412"
  echo "Cook command time: 512.22 s"
fi
A="$STAGE/Mac/TheaterCommand.app/Contents"
mkdir -p "$A/MacOS" "$A/UE/TheaterCommand/Content/Paks" "$A/UE/Engine"
: > "$A/UE/TheaterCommand/Content/Paks/TheaterCommand-Mac.pak"
cat > "$A/MacOS/TheaterCommand" <<'GAME'
#!/bin/bash
LOG=""; USERDIR=""
for A in "$@"; do
  case "$A" in
    -abslog=*) LOG="${A#-abslog=}" ;;
    -userdir=*) USERDIR="${A#-userdir=}" ;;
  esac
done
HERE="$(cd "$(dirname "$0")/.." && pwd)"
{
  echo "LogPakFile: Display: Mounted Pak file"
  echo "LogInit: Command Line: $*"
  echo "LogTheater: Display: Rules: running in the Mac's own JavaScript shell, compiled as they run (helper process 7)"
  echo "LogInit: Display: Engine is initialized. Leaving FEngineLoop::Init()"
  echo "LogLoad: (Engine Initialization) Total time: 3.21 seconds"
} > "$LOG"
mkdir -p "$USERDIR/Saved/Campaign/Saves" "$HERE/UE/TheaterCommand/Intermediate/Rules"
echo "a war of the trial's" > "$USERDIR/Saved/Campaign/Saves/trial.json"
: > "$HERE/UE/TheaterCommand/Intermediate/Rules/doorway.js"
exit 0
GAME
chmod +x "$A/MacOS/TheaterCommand"
echo "Stage command time: 40.01 s"; echo "BUILD SUCCESSFUL"; echo "AutomationTool exiting with ExitCode=0 (Success)"
'''

EDITOR_LOG = '''LogInit: Display: Running engine for game: TheaterCommand
LogModuleManager: InternalLoadLibrary: 'Core' ('/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/libUnrealEditor-Core.dylib')
LogModuleManager: InternalLoadLibrary: 'Niagara' ('/Users/Shared/Epic Games/UE_5.8/Engine/Plugins/FX/Niagara/Binaries/Mac/libUnrealEditor-Niagara.dylib')
LogInit: Command Line: -windowed -TheaterWorld -TheaterSpeedLog -game
[2026.12.23-13.14.50:100][  0]LogPluginManager: Mounting Engine plugin Niagara
[2026.12.23-13.14.50:200][  0]LogPluginManager: Mounting Engine plugin Water
[2026.12.23-13.14.56:472][  0]LogZenServiceInstance: No current process using the data dir found, launching a new instance
[2026.12.23-13.14.56:616][  0]LogShaderCompilers: Display: Using 5 local workers for shader compilation
[2026.12.23-13.15.03:100][  0]LogTheater: Display: Rules: running in the Mac's own JavaScript shell, compiled as they run (helper process 65217)
[2026.12.23-13.15.05:750][  0]LogTheater: Campaign table built in 2.69 s: 0 labels, 0 army pieces
[2026.12.23-13.15.06:000][  0]LogWorld: Bringing up level for play took: 2.944348
[2026.12.23-13.15.07:567][  0]LogAssetRegistry: AssetRegistryGather time 1.0269s: AssetDataDiscovery 0.0000s
[2026.12.23-13.15.07:621][  0]LogInit: Display: Engine is initialized. Leaving FEngineLoop::Init()
[2026.12.23-13.15.07:621][  0]LogLoad: (Engine Initialization) Total time: 13.38 seconds
[2026.12.23-13.15.12:000][300]LogTheater: Display: Speed: 5.0 s, 46.5 frames a second (worst frame 400.0 ms; 7 of 233 over 33 ms, 0 of those beside the step player's look); game 18.7 ms, draw 21.9 ms, graphics chip 15.8 ms
[2026.12.23-13.15.12:000][300]LogTheater: Display: Speed: a long frame, 400 ms (game 380.0, draw 36.3, graphics chip 14.3 ms); its jobs in ms: LayOutWar 300.0
[2026.12.23-13.15.12:000][300]LogTheater: Display: Speed: made: nothing; fine sheets now: 0 standing; the game holds 8585 MB of memory
[2026.12.23-13.15.17:000][600]LogTheater: Display: Speed: 5.0 s, 59.6 frames a second (worst frame 33.2 ms; 0 of 298 over 33 ms, 0 of those beside the step player's look); game 3.3 ms, draw 16.5 ms, graphics chip 15.0 ms
[2026.12.23-13.15.17:000][600]LogTheater: Display: Speed: made: nothing; fine sheets now: 0 standing; the game holds 8612 MB of memory
[2026.12.23-13.15.18:000][700]LogEditorDataStorageUI: Warning: something only the editor says 12
'''
ALONE_LOG = '''LogPakFile: Display: Mounted Pak file '../../../TheaterCommand/Content/Paks/TheaterCommand-Mac.pak', mount point: '../../../'
LogInit: Command Line: -windowed -TheaterWorld -TheaterSpeedLog
[2026.12.27-13.14.50:100][  0]LogPluginManager: Mounting Engine plugin Niagara
[2026.12.27-13.14.51:100][  0]LogTheater: Display: Rules: running in the Mac's own JavaScript shell, compiled as they run (helper process 811)
[2026.12.27-13.14.52:750][  0]LogTheater: Campaign table built in 2.10 s: 0 labels, 0 army pieces
[2026.12.27-13.14.53:000][  0]LogWorld: Bringing up level for play took: 2.300000
[2026.12.27-13.14.53:621][  0]LogInit: Display: Engine is initialized. Leaving FEngineLoop::Init()
[2026.12.27-13.14.53:621][  0]LogLoad: (Engine Initialization) Total time: 4.02 seconds
[2026.12.27-13.14.58:000][300]LogTheater: Display: Speed: 5.0 s, 52.0 frames a second (worst frame 200.0 ms; 3 of 260 over 33 ms, 0 of those beside the step player's look); game 12.1 ms, draw 20.0 ms, graphics chip 15.9 ms
[2026.12.27-13.14.58:000][300]LogTheater: Display: Speed: made: nothing; fine sheets now: 0 standing; the game holds 3100 MB of memory
[2026.12.27-13.15.03:000][600]LogTheater: Display: Speed: 5.0 s, 60.0 frames a second (worst frame 20.0 ms; 0 of 300 over 33 ms, 0 of those beside the step player's look); game 3.0 ms, draw 16.4 ms, graphics chip 15.1 ms
[2026.12.27-13.15.03:000][600]LogTheater: Display: Speed: made: nothing; fine sheets now: 0 standing; the game holds 3150 MB of memory
'''
BROKEN_EXTRA = '''[2026.12.27-13.15.04:000][700]LogMaterial: Warning: Material /Game/Campaign/Materials/M_LandGrass.M_LandGrass missing bUsedWithInstancedStaticMeshes=True! Default Material will be used in game.
[2026.12.27-13.15.04:100][700]LogTheater: Warning: could not read the model Content/Models/Battle/tank-42.json
'''


def made_up(root):
    """A small repository with the kit in it, and a stand-in engine. Returns (repo, project, kit, engine)."""
    repo = os.path.join(root, 'repo')
    project = os.path.join(repo, 'unreal', 'TheaterCommand')
    src = os.path.join(project, 'Source', 'TheaterCommand')
    write(os.path.join(src, 'Battle', 'Thing.cpp'), GOOD_CPP)
    write(os.path.join(src, 'Campaign', 'CampaignMapData.cpp'), DATA_CPP)
    write(os.path.join(src, 'Campaign', 'CampaignHUD.cpp'), HUD_CPP)
    write(os.path.join(project, 'TheaterCommand.uproject'), '{}')
    write(os.path.join(project, 'Content', 'Models', 'tank.json'), '{"a": 1}')
    write(os.path.join(project, 'Content', 'Models', 'Battle', 'deep', 'gun.shp'), 'x' * 5000)
    write(os.path.join(project, 'Content', 'Data', 'Sound', 'mix.json'), '{}')
    write(os.path.join(project, 'Content', 'Data', 'Campaign', 'unit-table.json'), "the project's own copy")
    write(os.path.join(project, 'Content', 'Campaign', 'Materials', 'M_Land.uasset'), 'asset')
    write(os.path.join(project, 'Content', 'Campaign', 'Maps', 'CampaignMap.umap'), 'map')
    write(os.path.join(project, 'Content', 'Rules', 'campaign-rules.js'), 'rules')
    write(os.path.join(project, 'Sounds', 'Real', 'credits.json'), '[]')
    write(os.path.join(project, 'Saved', 'Campaign', 'Saves', 'mine.json'), "the player's own war")
    write(os.path.join(project, 'Saved', 'Config', 'MacEditor', 'GameUserSettings.ini'), '[TheaterCommand.Release2]\nfar=True\n')
    write(os.path.join(repo, 'src', 'generated', 'world-whole.json'), '{"w": 1}')
    write(os.path.join(repo, 'src', 'generated', 'world-americas.json'), '{"w": 2}')
    write(os.path.join(repo, 'data', 'campaign', 'nations.json'), '{"n": 1}')
    write(os.path.join(repo, 'data', 'campaign', 'unit-table.json'), "the repository's copy")
    kit = os.path.join(project, 'Tools', 'standalone')
    os.makedirs(kit)
    for name in os.listdir(HERE):
        if name.endswith(('.py', '.sh')):
            shutil.copy2(os.path.join(HERE, name), os.path.join(kit, name))
    engine = os.path.join(root, 'engine with a space')
    x = stat.S_IRWXU
    write(os.path.join(engine, 'Engine', 'Build', 'BatchFiles', 'Mac', 'Build.sh'), BUILD_SH, x)
    write(os.path.join(engine, 'Engine', 'Build', 'BatchFiles', 'RunUAT.sh'), UAT_SH, x)
    write(os.path.join(engine, 'Engine', 'Content', 'BasicShapes', 'Cube.uasset'), 'cube')
    write(os.path.join(engine, 'Engine', 'Content', 'BasicShapes', 'Sphere.uasset'), 'sphere')
    return repo, project, kit, engine


def reaches_checks(root):
    repo, project, kit, engine = made_up(root)
    src = os.path.join(project, 'Source')
    found = reaches.read(src)
    check('the made-up game: every reach known', reaches.problems(found, repo, project) == [], reaches.problems(found, repo, project))
    check('a path in a sentence is no asset', all(' ' not in p for p in found['game']), found['game'])
    check("the engine's assets, by package", reaches.packages(found['engine']) == ['/Engine/BasicShapes/Cube', '/Engine/BasicShapes/Sphere'], reaches.packages(found['engine']))
    check("a name finished as the game runs is no package", reaches.packages(found['game']) == ['/Game/Campaign/Materials/M_Land'], reaches.packages(found['game']))
    check('both sides of a choice of data files', ('src/generated', 'world-whole.json') in found['data'] and ('src/generated', 'world-americas.json') in found['data'], found['data'])
    check('the definition of ResolveDataFile names no file', all(name.endswith('.json') for _f, name in found['data']), found['data'])
    check('code never compiled inside the editor is named', found['never_compiled'] and found['never_compiled'][0][0] == 'Battle/Thing.cpp', found['never_compiled'])
    check('kept things are listed', any(k.startswith('Campaign') for k in found['saved']), found['saved'])
    check('on this disk: nothing missing', reaches.on_disk(found, project, engine) == [], reaches.on_disk(found, project, engine))
    os.remove(os.path.join(engine, 'Engine', 'Content', 'BasicShapes', 'Sphere.uasset'))
    check("on this disk: an engine asset that is not there", reaches.on_disk(found, project, engine) == ['/Engine/BasicShapes/Sphere'])
    # planted mistakes, each alone
    planted = [
        ('a root nobody knows', 'Battle/New.cpp', 'FString A = FPaths::EngineDir() / TEXT("Binaries");', 'NEW ROOT'),
        ('the project folder reached from a new file', 'Battle/New.cpp', 'FString A = FPaths::ProjectDir() / TEXT("Tools/x.json");', 'NEW REACH'),
        ('one more reach in a known file', 'Campaign/CampaignHUD.cpp', HUD_CPP + 'FString B = FPaths::ProjectDir() / TEXT("Music/list.json");', 'NEW REACH'),
        ('the intermediate folder from a new file', 'Battle/New.cpp', 'FString A = FPaths::ProjectIntermediateDir() / TEXT("x");', 'NEW REACH'),
        ('a system file nobody knows', 'Battle/New.cpp', 'FString A = TEXT("/usr/bin/afplay");', 'NEW SYSTEM FILE'),
        ('a module loaded by a name nobody knows', 'Battle/New.cpp', '(void)FModuleManager::Get().LoadModule(TEXT("Niagara"));', 'NEW MODULE BY NAME'),
        ('a data file that is not in the repository', 'Battle/New.cpp', 'FString A = FCampaignMapData::ResolveDataFile(TEXT("gone.json"), TEXT("data/campaign"));', 'NOT IN THE REPOSITORY'),
        ('two data files of one name', 'Battle/New.cpp', 'FString A = FCampaignMapData::ResolveDataFile(TEXT("nations.json"), TEXT("src/generated"));', 'TWO FILES OF ONE NAME'),
    ]
    for what, name, text, word in planted:
        path = os.path.join(src, 'TheaterCommand', name)
        old = open(path).read() if os.path.exists(path) else None
        write(path, text)
        wrong = reaches.problems(reaches.read(src), repo, project)
        check('planted: %s is caught' % what, any(line.startswith(word) for line in wrong), wrong)
        code, _out = run([sys.executable, '-I', os.path.join(kit, 'reaches.py'), '--check'])
        check('planted: %s fails --check' % what, code == 1, code)
        if old is None:
            os.remove(path)
        else:
            write(path, old)
    os.remove(os.path.join(project, 'Sounds', 'Real', 'credits.json'))
    check('the credits file gone from the project is caught', any(line.startswith('NOT IN THE PROJECT') for line in reaches.problems(reaches.read(src), repo, project)))
    code, out = run([sys.executable, '-I', os.path.join(kit, 'reaches.py')])
    check('without --check the list is only read (exit 0)', code == 0 and 'NOT IN THE PROJECT' in out, out[-400:])


def carry_checks(root):
    repo, project, kit, _engine = made_up(root)
    into = os.path.join(root, 'app', 'UE', 'TheaterCommand')
    os.makedirs(os.path.join(into, 'Content', 'Paks'))
    carry = [sys.executable, '-I', os.path.join(kit, 'carry.py')]
    code, out = run(carry + ['--into', into, '--dry'])
    check('carry --dry lays nothing', code == 0 and 'would lay' in out and not os.path.exists(os.path.join(into, 'Content', 'Models')), out)
    code, out = run(carry + ['--into', into, '--list', os.path.join(root, 'carried.txt')])
    check('carry lays everything', code == 0 and 'laid 9 of 9 files' in out, out)
    at = lambda *p: os.path.join(into, *p)  # noqa: E731
    check('a loose file deep under Content is laid', os.path.isfile(at('Content', 'Models', 'Battle', 'deep', 'gun.shp')) and os.path.getsize(at('Content', 'Models', 'Battle', 'deep', 'gun.shp')) == 5000)
    check('no Unreal asset is laid', not os.path.exists(at('Content', 'Campaign', 'Materials', 'M_Land.uasset')) and not os.path.exists(at('Content', 'Campaign', 'Maps')))
    check("the repository's data lies in Content/Data/Campaign", open(at('Content', 'Data', 'Campaign', 'world-whole.json')).read() == '{"w": 1}' and os.path.isfile(at('Content', 'Data', 'Campaign', 'nations.json')))
    check("the project's own copy of a data file wins, as it does today", open(at('Content', 'Data', 'Campaign', 'unit-table.json')).read() == "the project's own copy")
    check('the credits lie beside Content', os.path.isfile(at('Sounds', 'Real', 'credits.json')))
    check('what was in the app stays', os.path.isdir(at('Content', 'Paks')))
    check('the list of what was laid', len(open(os.path.join(root, 'carried.txt')).read().split('\n')) == 10)
    code, out = run(carry + ['--into', os.path.join(project, 'Content')])
    check('carry refuses to lay into the project itself', code == 2 and 'nothing laid' in out, out)
    code, out = run(carry + ['--into', os.path.join(root, 'nowhere')])
    check('carry refuses a folder that is not there', code == 1 and 'nothing laid' in out, out)
    os.remove(os.path.join(repo, 'data', 'campaign', 'nations.json'))
    code, out = run(carry + ['--into', into])
    check('carry lays nothing while a reach has no answer', code == 1 and 'nothing laid' in out, out)


def pack_checks(root):
    repo, project, kit, engine = made_up(root)
    out_dir = os.path.join(root, 'out')
    env = {'UE_ROOT': engine, 'TC_STANDALONE_TEST': '1', 'TC_STANDALONE_OUT': out_dir, 'TC_STANDALONE_NEED_MB': '10', 'TC_STANDALONE_COMPILE_MB': '10'}
    pack = ['/bin/bash', os.path.join(kit, 'package.sh')]
    start = ['/bin/bash', os.path.join(kit, 'run.sh')]

    code, out = run(pack + ['--out', os.path.join(repo, 'inside')], env)
    check('an out folder inside the repository is refused', code == 1 and 'inside the repository' in out, out)
    os.makedirs(os.path.join(root, 'somebody'))
    code, out = run(pack + ['--out', os.path.join(root, 'somebody')], env)
    check("a folder that is not the kit's is refused", code == 1 and "not this kit's" in out, out)
    code, out = run(pack + ['--need-mb', '999999999'], env)
    check('too little room stops the pack before anything is built', code == 1 and 'STOPPED' in out and 'MB free' in out and not os.path.exists(os.path.join(project, 'Saved', 'Cooked')), out)

    code, out = run(pack + ['--compile-only'], dict(env, FAKE_COMPILE_FAILS='1'))
    check('a compile that fails stops it and names what the game does not know',
          code == 1 and "bDoFastBuild (of UStaticMesh)" in out and 'IsRayTracingAllowed' in out and 'StraightMesh.cpp' in out and 'did not compile' in out, out)
    code, out = run(pack + ['--compile-only'], env)
    check('compile only: says so and cooks nothing', code == 0 and 'COMPILES AS A GAME' in out and not os.path.exists(os.path.join(out_dir, 'stage')), out)

    code, out = run(pack, dict(env, FAKE_PACK_FAILS='1'))
    check("a cook that fails stops it with the tool's own words", code == 1 and 'BUILD FAILED' in out and 'something broke' in out, out)
    code, out = run(pack, dict(env, FAKE_COOK_HOLE='1'))
    check('an asset the cook left out is named', code == 3 and 'NOT COOKED  /Engine/BasicShapes/Sphere' in out and 'PACKED WITH HOLES' in out, out)
    code, out = run(pack, env)
    check('the whole pack', code == 0 and out.rstrip().split('\n')[-1].startswith('package.sh: PACKED.'), out)
    words = open(os.path.join(out_dir, 'logs', 'pack.log')).read()
    check("the cook is told all of the game's assets and the engine's named ones",
          '-CookAll' in words and '-map=/Game/Campaign/Maps/CampaignMap+/Engine/BasicShapes/Cube+/Engine/BasicShapes/Sphere' in words and '-nocompileeditor' in words, words[:600])
    into = os.path.join(out_dir, 'stage', 'Mac', 'TheaterCommand.app', 'Contents', 'UE', 'TheaterCommand')
    check('the loose files lie in the app', os.path.isfile(os.path.join(into, 'Content', 'Models', 'tank.json')) and os.path.isfile(os.path.join(into, 'Content', 'Data', 'Campaign', 'nations.json')))
    manifest = open(os.path.join(out_dir, 'manifest.txt')).read()
    check('the manifest says what each step took', 'compiled in' in manifest and 'cook and stage' in manifest and 'carry.py: laid' in manifest and 'free at the end' in manifest, manifest)
    check('the cook is marked as the kit\'s own', os.path.isfile(os.path.join(project, 'Saved', 'Cooked', 'standalone-kit.txt')))
    code, out = run(pack + ['--from-stage'], env)
    check('staging again from the cook that is there', code == 0 and '-skipcook' in open(os.path.join(out_dir, 'logs', 'pack.log')).read() and 'PACKED.' in out, out)

    code, out = run(start + ['--print'], env)
    lines = out.strip().split('\n')
    check('run --print: the program, then the words', code == 0 and lines[0].endswith('Contents/MacOS/TheaterCommand') and '-TheaterWorld' in lines and '-game' not in lines
          and any(w.startswith('-userdir=') for w in lines) and any(w.startswith('-abslog=') for w in lines), out)
    code, out = run(start + ['--with-my-saves', '--', '-TheaterSet=tc.Speed.GroundAhead=1'], env)
    user = os.path.join(out_dir, 'user', 'Saved')
    check('run: starts it and says it started', code == 0 and 'it started: (Engine Initialization) Total time: 3.21 seconds' in out, out)
    check("run: the trial got a copy of the player's wars and settings",
          open(os.path.join(user, 'Campaign', 'Saves', 'mine.json')).read() == "the player's own war" and os.path.isfile(os.path.join(user, 'Config', 'Mac', 'GameUserSettings.ini')), out)
    check("run: what the trial wrote stays in the trial's folder", os.path.isfile(os.path.join(user, 'Campaign', 'Saves', 'trial.json'))
          and sorted(os.listdir(os.path.join(project, 'Saved', 'Campaign', 'Saves'))) == ['mine.json'], os.listdir(os.path.join(project, 'Saved', 'Campaign', 'Saves')))
    check('run: more launch words are passed on', any('-TheaterSet=tc.Speed.GroundAhead=1' in open(os.path.join(out_dir, 'logs', n)).read() for n in os.listdir(os.path.join(out_dir, 'logs')) if n.startswith('standalone-')), out)
    check("run: says where the rules' helper file was written", 'doorway.js' in out and "in the Mac's own JavaScript shell" in out, out)
    write(os.path.join(project, 'Saved', 'Campaign', 'Saves', 'mine.json'), 'played on since')
    code, out = run(start + ['--with-my-saves'], env)
    check("run: a second start does not write over the trial's own wars", open(os.path.join(user, 'Campaign', 'Saves', 'mine.json')).read() == "the player's own war", out)

    write(os.path.join(project, 'Binaries', 'Mac', 'UnrealEditor.modules'), '{}')
    code, out = run(pack + ['--clean'], env)
    check("clean: the kit's folders go and nothing else", code == 0 and not os.path.exists(out_dir) and not os.path.exists(os.path.join(project, 'Saved', 'Cooked'))
          and os.path.isfile(os.path.join(project, 'Saved', 'Campaign', 'Saves', 'mine.json')) and os.path.isfile(os.path.join(project, 'Binaries', 'Mac', 'UnrealEditor.modules'))
          and os.path.isdir(os.path.join(root, 'somebody')), out)
    code, out = run(start, env)
    check('run: says so where there is no build', code == 1 and 'no stand-alone build' in out, out)
    os.makedirs(os.path.join(project, 'Saved', 'Cooked', 'Mac'))
    code, out = run(pack + ['--clean'], env)
    check("clean: a cook that was there before the kit's is left", os.path.isdir(os.path.join(project, 'Saved', 'Cooked', 'Mac')) and 'left' in out, out)


def read_checks(root):
    kit = HERE
    a, b = os.path.join(root, 'editor.log'), os.path.join(root, 'alone.log')
    write(a, EDITOR_LOG)
    write(b, ALONE_LOG)
    read = [sys.executable, '-I', os.path.join(kit, 'standread.py')]
    code, out = run(read + ['in the editor=' + a, 'stand-alone=' + b])
    check('two good launches: figures and no verdict', code == 0 and "written by: the editor's program" in out and 'written by: its own program' in out
          and 'the start 9.36 s less' in out and 'memory 5485 MB less at first' in out and '3.0 more frames a second' in out and 'nothing new in its log' in out
          and 'gone from its log: 1 kinds' in out and 'the asset search not run' in out, out)
    write(os.path.join(root, 'broken.log'), ALONE_LOG.replace("in the Mac's own JavaScript shell, compiled as they run (helper process 811)", 'inside the game, read a line at a time (no helper)') + BROKEN_EXTRA)
    code, out = run(read + ['in the editor=' + a, 'stand-alone=' + os.path.join(root, 'broken.log')])
    check('a material that fell back is called out', code == 1 and 'THE PICTURE MAY DIFFER' in out and 'bUsedWithInstancedStaticMeshes' in out, out)
    check('a file the pack did not carry shows as new', 'NEW IN ITS LOG' in out and 'could not read the model' in out, out)
    check('rules that fell back inside the game are called out', 'THE RULES RUN INSIDE THE GAME' in out, out)
    code, out = run(read + ['in the editor=' + a, 'stand-alone=' + a])
    check("a stand-alone log written by the editor's program is called out", code == 1 and 'NOT A PROGRAM OF ITS OWN' in out, out)
    write(os.path.join(root, 'dead.log'), 'LogInit: Command Line: -windowed\nLogPakFile: Display: Mounted\nLogCore: Error: something\n')
    code, out = run(read + ['in the editor=' + a, 'stand-alone=' + os.path.join(root, 'dead.log')])
    check('a launch that never stood is called out', code == 1 and 'DID NOT START' in out, out)
    code, out = run(read + ['in the editor=' + a, 'stand-alone=' + b, 'stand-alone=' + b])
    check('several launches of a kind', code == 0 and 'stand-alone: 2 launches' in out, out)

    page = [sys.executable, '-I', os.path.join(kit, 'packread.py')]
    write(os.path.join(root, 'c.log'), "/a/b/StraightMesh.cpp:115:7: error: no member named 'bDoFastBuild' in 'UStaticMesh'\n/a/b/X.cpp:9:1: error: unknown type name 'FEditorThing'\n")
    code, out = run(page + ['compile', os.path.join(root, 'c.log')])
    check('the compile page', code == 1 and '2 errors in 2 files' in out and 'bDoFastBuild (of UStaticMesh)' in out and 'FEditorThing' in out, out)
    write(os.path.join(root, 'ok.log'), 'Building 12 actions\nTotal execution time: 61.20 seconds\n')
    code, out = run(page + ['compile', os.path.join(root, 'ok.log')])
    check('a clean compile', code == 0 and 'no error in it' in out, out)
    write(os.path.join(root, 'u.log'), "ERROR: Unknown argument -Bogus\n")
    code, out = run(page + ['compile', os.path.join(root, 'u.log')])
    check("the build tool's own refusal", code == 1 and 'the build tool itself said' in out, out)
    write(os.path.join(root, 'p.log'), 'LogCook: Display: Cooked packages 412 Packages Remain 0 Total 412\nLogCook: Warning: Unable to find package for map /Engine/BasicShapes/Sphere\nCook command time: 512.22 s\nBUILD SUCCESSFUL\n')
    code, out = run(page + ['pack', os.path.join(root, 'p.log')])
    check('the pack page', code == 0 and 'cooked 412 of 412' in out and 'cook: 512.22 s' in out and 'Unable to find package for map' in out, out)


def main():
    for part in (reaches_checks, carry_checks, pack_checks, read_checks):
        root = tempfile.mkdtemp(prefix='standalone-check-')
        try:
            part(root)
        finally:
            shutil.rmtree(root, ignore_errors=True)
    # the real tree
    found = reaches.read()
    wrong = reaches.problems(found)
    check('the game itself: every reach is known to the kit', wrong == [], wrong)
    print('selfcheck: %d checks, %d failed' % (COUNT[0], len(FAILED)))
    return 1 if FAILED else 0


if __name__ == '__main__':
    sys.exit(main())
