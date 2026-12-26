#!/usr/bin/env python3
"""trimwords.py: the launch word that leaves out the engine's add-ons (plugins) this game never touches.

Why (25 December 2026). A launch of the game on the MacBook Air mounts 263 of Unreal's plugins and loads 250 libraries
out of 142 of them (and 173 of the engine's own). The game's own code links one (ProceduralMeshComponent); its 17
assets name Unreal's own classes and the import notes of three textures. In the Mac's 46 full logs of 23 December the
214 of those libraries that are loaded after the log has its stamps cost a launch 2.5 s (2.46 to 2.75; 7.2 s in the
one slow launch of 28.7 s), about 13 ms a library and no big one among them (the largest, Interchange's twelve,
0.3 s), so only leaving nearly all of them out pays. The search through the engine's asset files at a launch's end
(13,577 files, 0.55 or 2.1 s) reads the mounted plugins' folders too.

Nothing of the game changes: this is a word on the launch line, read by Unreal's plugin manager before any plugin is
mounted (-DisablePlugins=A,B,C; seen in the plugin manager's source of 5.4 as "CommandLine DisablePlugins=", NOT yet
seen to work on this Mac's 5.8.4: the first trial's log says, and trimread.py reads it). The editor and the project
file stay as they are. As that plugin manager is written, a plugin that is asked off while one still mounted names
it as needed is mounted all the same, so a list should only ever be too short; what a list can still break is
something that asks for a plugin's module by name without naming the plugin, and that is what the trial is for.

    python3 -I trimwords.py [--list A|B] [--lean] [--keep-tools] [--also Name,Name] [<a launch's log> | <a list>]

Prints the word alone on its first line (so a script can take it: W=$(python3 -I trimwords.py --list B | head -1)),
then what it left in and out. With no file it reads mounted-5.8.4.txt beside it (the 263 names of 23 December, each
with its libraries and their cost); given a launch's own log it reads that launch's "Mounting Engine plugin" and
"InternalLoadLibrary" lines, which is right after an engine update. The names stand in the word dearest first, those
that load no library last, so a word an engine should cut short loses least. --lean leaves the names that load no
library out of the word altogether (they stay mounted and their folders are still searched): list B is 4,335 letters
long without it and 2,212 with it, should the long word not be taken whole.

The two lists:
  A  what is foreign to a running Mac game by its kind: other machines' parts (Android, iOS, Windows, Linux), the
     programmers' editors and source control, the editor's own windows and tools, telemetry and tracing, work shared
     between several editors, online services. And the project's own 17 editor tools (the toolsets the threads drive
     the EDITOR with), unless --keep-tools.
  B  everything but KEEP below: the ceiling. It also drops what a game could use and this one does not (Niagara, PCG,
     Water, hair, Metasound, the media players, Interchange, Control Rig and so on).
Names nobody has sorted (a later engine's new plugins) are left IN by list A and taken out by list B.

What a trial must show before either is used for good (trimread.py beside this says the first three and the sixth):
  1. the launch stands ("Engine is initialized") and its log has no new complaint;
  2. the plugins asked off are really gone, and how many libraries and seconds went with them;
  3. the asset search reads fewer files;
  4. the pictures of the same scene are the same as without the word (the three textures' import notes name
     Interchange's classes: with list B a warning about them is expected and changes no picture);
  5. no tool of the night's flights talks to the RUNNING game through a plugin that went (--keep-tools if one does);
  6. the FIRST launch with a new set of plugins is not judged: a material's shaders are kept under a name that takes
     in the kinds of mesh the engine knows, plugins bring such kinds (Niagara's, hair's), so that launch can make
     some shaders anew, once, and show unfinished materials meanwhile. Fly each list once to throw away, then judge.
The permanent home of a list that passes is the launch line of the game's own start (the Mac update manager's), not
this tool. The project file has a key for the same end ("DisableEnginePluginsByDefault": true, with what is needed
named one by one), but it trims the editor too, where the tools the threads use live.
Run with python3 -I. Standard library only.
"""
import os
import re
import sys

# Never asked off. A name and why.
KEEP = {
    'ProceduralMeshComponent': "the game's own module links it (TheaterCommand.Build.cs)",
    'EnhancedInput': "the engine's own settings name its classes as every player's input (BaseInput.ini)",
    'ACLPlugin': "the engine's own settings name its asset as the default animation codec",
}

# The project's own editor tools (TheaterCommand.uproject enables them for the editor target, and a -game launch of
# the editor's program mounts them too), with the three they bring along.
TOOLS = (
    'PythonScriptPlugin EditorScriptingUtilities ModelContextProtocol EditorToolset AutomationTestToolset '
    'SlateInspectorToolset UMGToolSet ConfigSettingsToolset PluginToolset GameplayTagsToolset NiagaraToolsets '
    'PCGToolset AnimationAssistantToolset AIModuleToolset PhysicsToolsets SemanticSearchToolset MCPClientToolset '
    'ToolsetRegistry SemanticSearch MeshLODToolset'
).split()

# Foreign to a running Mac game by its kind (list A).
FOREIGN = {
    "other machines' parts": (
        'AndroidDeviceProfileSelector AndroidFileServer AndroidMedia AndroidMoviePlayer AndroidPermission '
        'GoogleCloudMessaging GooglePAD IOSDeviceProfileSelector LinuxDeviceProfileSelector '
        'WindowsDeviceProfileSelector WindowsMoviePlayer WmfMedia XInputDevice PixWinPlugin RenderDocPlugin '
        'GPUReshape OnlineSubsystemGooglePlay OnlineSubsystemIOS MobileLauncherProfileWizard MobilePatchingUtils '
        'LauncherChunkInstaller ChunkDownloader ExampleDeviceProfileSelector MacGraphicsSwitching'),
    "programmers' editors and source control": (
        'CLionSourceCodeAccess CodeLiteSourceCodeAccess KDevelopSourceCodeAccess N10XSourceCodeAccess '
        'NullSourceCodeAccess RiderSourceCodeAccess VisualStudioCodeSourceCodeAccess VisualStudioSourceCodeAccess '
        'XCodeSourceCodeAccess GitSourceControl PerforceSourceControl PlasticSourceControl SubversionSourceControl '
        'ChangelistReview UObjectPlugin PluginBrowser PluginUtils ProjectLauncher CryptoKeys'),
    "the editor's own windows and tools": (
        'AdvancedRenamer AlembicImporter AnimationModifierLibrary AnimatorKit AssetManagerEditor '
        'BaseCharacterFXEditor BlendSpaceMotionAnalysis BlueprintHeaderView BlueprintMaterialTextureNodes Bridge '
        'CameraShakePreviewer Cascade ChaosEditor ColorGrading ConsoleVariables ContentBrowserAssetDataSource '
        'ContentBrowserClassDataSource ContentBrowserFileDataSource CurveEditorTools DataValidation EaseCurveTool '
        'EditorDebugTools EditorTRSGizmo EngineAssetDefinitions EnvironmentQueryEditor Fab GLTFExporter '
        'GameplayTagsEditor GeometryMode LevelSequenceEditor LevelSequenceNavigatorBridge LightMixer '
        'MaterialAnalyzer MaterialAssetWizard MediaPlayerEditor MeshModelingToolset MeshModelingToolsetExp '
        'MeshPainting ModelingToolsEditorMode ObjectMixer PortableObjectFileDataSource PropertyAccessEditor '
        'SequenceNavigator SequenceValidator SequencerAnimTools SkeletalMeshModelingTools SpeedTreeImporter '
        'StylusInput ToolPresets UMGWidgetPreview UVEditor VariantManager WorldPartitionHLODUtilities'),
    'telemetry, tracing and test benches': (
        'EditorTelemetry EditorPerformance RuntimeTelemetry AudioInsights AudioInsightsRuntime '
        'AudioModulationInsights ChaosInsights ChaosVD GameplayInsights HttpInsights IoStoreInsights MassInsights '
        'NiagaraInsights RenderGraphInsights RenderTraceInsights LowLevelNetTrace TraceUtilities '
        'AutomatedPerfTestTools AutomationUtils InputDebugging DumpGPUServices WorldMetrics CmdLinkServer'),
    'work shared between several editors or machines': (
        'ConcertMain ConcertSharedSlate ConcertSyncClient ConcertSyncCore Takes UdpMessaging TcpMessaging '
        'BackChannel UbaController XGEController DerivedDataBuildController MsQuic'),
    'online services': (
        'EOSShared OnlineBase OnlineServices OnlineSubsystem OnlineSubsystemNull OnlineSubsystemUtils OodleNetwork '
        'LocationServicesBPLibrary'),
}

MOUNT = re.compile(r'LogPluginManager: Mounting (?:Engine|Project) plugin ([A-Za-z0-9_]+)')
LIBRARY = re.compile(r"InternalLoadLibrary: '([^']+)' \('([^']+)'\)")
STAMP = re.compile(r'^\[(\d{4})\.(\d\d)\.(\d\d)-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]')
ROW = re.compile(r'^([A-Za-z0-9_]+)(?:\t(\d+)\t(\d+))?$')
LONG = 4000  # (older engines read a launch word into 4,096 letters; said when a word is longer, never cut here)
# Four plugins whose folder is not called as they are (the folder of a library's path, the plugin's name).
FOLDER = {'Assets': 'InterchangeAxfAssets', 'PropertyAccess': 'PropertyAccessEditor',
          'ConsoleVariablesEditor': 'ConsoleVariables', 'PlanarCutPlugin': 'PlanarCut'}


def foreign():
    """Every name of list A's kinds, and the kind of each."""
    kind = {}
    for what, names in FOREIGN.items():
        for name in names.split():
            kind[name] = what
    return kind


def seconds(m):
    """A stamp as seconds (a launch over midnight still subtracts right)."""
    y, mo, d, h, mi, sec, ms = (int(x) for x in m.groups())
    return ((y * 372 + mo * 31 + d) * 86400) + h * 3600 + mi * 60 + sec + ms / 1000.0


def plugin_of(path, names):
    """The plugin a library's path lies in: None for the engine's own and the game's, '?folder' where no mounted
    plugin is called as any folder of the path."""
    m = re.search(r'/Plugins/(.+)/Binaries/', path)
    if not m:
        return None
    folders = m.group(1).split('/')
    for folder in reversed(folders):
        if folder in names:
            return folder
    return FOLDER.get(folders[-1], '?' + folders[-1])


def libraries(lines, names):
    """Every library a launch's log names, in order: (its module, its plugin or None, the seconds to the next
    stamped line or None where the log has no stamps yet)."""
    stamps = []
    for line in lines:
        m = STAMP.match(line)
        stamps.append(seconds(m) if m else None)
    out = []
    for i, line in enumerate(lines):
        m = LIBRARY.search(line)
        if not m:
            continue
        took = None
        if stamps[i] is not None:
            j = i + 1
            while j < len(lines) and stamps[j] is None:
                j += 1
            if j < len(lines):
                took = max(0.0, stamps[j] - stamps[i])
        out.append((m.group(1), plugin_of(m.group(2), names), took))
    return out


def mounted(path):
    """The plugins a launch mounted, in order, with the libraries each loaded and their cost in ms: out of the
    launch's own log, or out of a list (a name, or a name, its libraries and their ms, tabs between)."""
    with open(path, errors='replace') as f:
        lines = f.read().split('\n')
    names, libs, cost = [], {}, {}
    for line in lines:
        m = MOUNT.search(line)
        if m and m.group(1) not in libs:
            names.append(m.group(1))
            libs[m.group(1)] = 0
            cost[m.group(1)] = 0
    if names:
        known = set(names)
        for _, plugin, took in libraries(lines, known):
            if plugin in libs:
                libs[plugin] += 1
                cost[plugin] += int(round(1000 * (took or 0.0)))
        return names, libs, cost
    for line in lines:
        m = ROW.match(line.strip())
        if m and m.group(1) not in libs:
            names.append(m.group(1))
            libs[m.group(1)] = int(m.group(2) or 0)
            cost[m.group(1)] = int(m.group(3) or 0)
    return names, libs, cost


def sort(names):
    """Each mounted name to its place: kept, a tool, foreign, or the rest."""
    kind = foreign()
    places = {'kept': [], 'tools': [], 'foreign': [], 'rest': []}
    for name in names:
        if name in KEEP:
            places['kept'].append(name)
        elif name in TOOLS:
            places['tools'].append(name)
        elif name in kind:
            places['foreign'].append(name)
        else:
            places['rest'].append(name)
    return places


def word(names, which, keep_tools=False, also=(), libs=None, cost=None, lean=False):
    """The names a list asks off, dearest first, and the launch word."""
    libs, cost = libs or {}, cost or {}
    places = sort(names)
    off = list(places['foreign'])
    if which == 'B':
        off += places['rest']
    if not keep_tools:
        off += places['tools']
    off += [name for name in also if name in names and name not in KEEP]
    if lean:
        off = [name for name in off if libs.get(name, 0) > 0]
    off = sorted(set(off), key=lambda name: (-cost.get(name, 0), -libs.get(name, 0), name.lower()))
    return off, ('-DisablePlugins=' + ','.join(off)) if off else ''


def main(argv):
    which, keep_tools, lean, also, path = 'A', False, False, [], None
    args = list(argv[1:])
    while args:
        a = args.pop(0)
        if a == '--list' and args:
            which = args.pop(0).upper()
        elif a == '--keep-tools':
            keep_tools = True
        elif a == '--lean':
            lean = True
        elif a == '--also' and args:
            also += [n for n in args.pop(0).split(',') if n]
        elif a.startswith('--'):
            print('trimwords.py: not a word of mine: ' + a, file=sys.stderr)
            return 2
        else:
            path = a
    if which not in ('A', 'B'):
        print('trimwords.py: the list is A or B', file=sys.stderr)
        return 2
    if path is None:
        path = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'mounted-5.8.4.txt')
    names, libs, cost = mounted(path)
    if not names:
        print('trimwords.py: no plugin named in ' + path, file=sys.stderr)
        return 1
    places = sort(names)
    off, w = word(names, which, keep_tools, also, libs, cost, lean)
    print(w)
    gone = set(off)
    left = [n for n in names if n not in gone]
    print('list %s%s of %d mounted plugins: %d asked off, %d left in; the word is %d letters long%s' % (
        which, ', lean' if lean else '', len(names), len(off), len(left), len(w),
        ' (LONGER THAN %d: see that the last names went too, or use --lean)' % LONG if len(w) > LONG else ''))
    print('  with them go %d of the plugins\' %d libraries, %.2f of their %.2f s by the stamps' % (
        sum(libs.get(n, 0) for n in off), sum(libs.values()),
        sum(cost.get(n, 0) for n in off) / 1000.0, sum(cost.values()) / 1000.0))
    print('  kept always (%d): %s' % (len(places['kept']), ', '.join(
        '%s (%s)' % (n, KEEP[n]) for n in places['kept'])))
    missing = [n for n in KEEP if n not in names]
    if missing:
        print('  NOT MOUNTED in what was read, though always kept: ' + ', '.join(missing))
    print("  the project's editor tools (%d, %s): %s" % (
        len(places['tools']), 'left in' if keep_tools else 'asked off', ' '.join(places['tools'])))
    print('  foreign by their kind (%d, asked off)' % len(places['foreign']))
    print('  the rest (%d, %s): %s' % (
        len(places['rest']), 'asked off' if which == 'B' else 'left in', ' '.join(places['rest'])))
    if lean:
        print('  left mounted for loading no library (%d)' % len(
            [n for n in names if libs.get(n, 0) == 0 and n not in KEEP]))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
