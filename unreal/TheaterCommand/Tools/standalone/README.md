# The stand-alone trial (25 December 2026)

Every Mac build of this game so far runs inside Unreal's editor program: the Play icon starts
`UnrealEditor TheaterCommand.uproject -game`, and so does every test flight. That is the car driven with the
workshop's tool bench still bolted on. Unreal's other way is a program of its own ("packaged", with its assets
"cooked" once instead of prepared at every launch). This folder is a kit to **try** that on the MacBook Air,
beside the Play icon's game and without touching it. Nothing here changes how the game is played today, and
nothing should until a trial has passed and Brian has said yes.

## What the editor's program costs today (the Mac's own logs)

From the 47 launches of 23 December that carry the engine's lines, and 102 logs with the speed log's memory line:

| | inside the editor's program |
|---|---|
| a launch, to "Engine is initialized" | 12.9 s at the median (9.3 to 28.7) |
| libraries loaded | 424, of them 250 out of 142 plugins (2.5 s) |
| the local cache store (zenserver) | started afresh at every launch, 1.2 s |
| the asset search | 13,577 files in 1,896 folders, 0.5 to 1.8 s, at every launch |
| shader compiler | five worker programs readied at every launch |
| the engine's cube | "Waiting on static mesh /Engine/BasicShapes/Cube.Cube being ready before playing" in 46 of 47 |
| background work | "Abandoning remaining async distance field tasks" at exit in 24 of 47: the editor was still preparing meshes |
| memory the game holds | 7.1 GB at its first reading (5.9 to 8.5), 8.8 GB at its most (to 10.9) |

A program of its own loads one binary, starts no cache store and no shader workers, reads its asset list from one
prepared file and has its assets ready. **How much of the table that gives back is not known**: published reports
differ on frame rates (some packaged games ran no faster than the editor's `-game`), and how much of the 7 GB is the
editor's own nobody has measured here. The trial is the measurement.

## What a stand-alone game needs (read in the cloud: `reaches.py`)

A stand-alone game has only what was put into it. The game's code asks for its assets **by name** from C++ (the start
map refers to almost none), and reads most of what it shows from **plain files** no cook takes:

- 79 asset names in 10 folders of `/Game` (most are made on the Mac by the Play icon's first run: materials, music,
  sounds) and 5 of the engine's own (`/Engine/BasicShapes/Cube`, `Cylinder`, `Sphere`,
  `/Engine/EngineMaterials/UnlitText`, `/Engine/MapTemplates/Sky/DaylightAmbientCubemap`). The cook is told
  `-CookAll` and the engine's five by name; `package.sh` then looks whether each came out.
- 1,348 loose files under `Content`, 2.05 GB (Models 1.88 GB, Data, the rules' bundle, cards, fonts). `carry.py` lays
  them into the finished app as **clones** (`cp -c`: no room taken on the Mac's APFS disk).
- 15 files of the repository beside the project (`src/generated`, `data/campaign`): laid as copies into
  `Content/Data/Campaign`, where the game's own `ResolveDataFile` prefers them; and `Sounds/Real/credits.json`.
- one file the game **writes** outside its saved folder: `Intermediate/Rules/doorway.js`, for the rules' helper. If
  a stand-alone game cannot write it, the rules run inside the game and a month's end takes far longer
  (`standread.py` calls that out).
- nothing of the editor: no editor module in `TheaterCommand.Build.cs`, three `WITH_EDITOR` guards, and one stretch
  under `#if !WITH_EDITOR` (`Battle/StraightMesh.cpp`) that **has never been compiled**.

`reaches.py --check` fails on a reach it does not know (a new file root, a new use of the project's folder, a new
module loaded by name), and `package.sh` will not pack past it.

## The trial, in order

Everything runs on the personal MacBook Air only, started by the Mac update manager, when nothing else runs.

1. `Tools/standalone/package.sh --compile-only`. Minutes, about 1 GB. The first question: does the game's code
   compile as a game at all? If not, `packread.py` lists the names the game's build does not know. Stop there and
   report; that list is the result.
2. `Tools/standalone/package.sh`. Wants **6,000 MB free** before it begins (the game target's build, the cook, the
   stage, and room for the shaders' cache; the Air had 1 to 2.5 GB free on 24 and 25 December, so this waits for
   room). Many minutes the first time. It writes `<out>/manifest.txt`: what each step took in seconds and megabytes.
3. `Tools/standalone/run.sh` starts it with the Play icon's words (`-windowed -TheaterWorld -TheaterSpeedLog`), in a
   folder of its own for everything it keeps. `--with-my-saves` gives it a **copy** of the player's saved wars and
   settings; nothing the trial writes reaches the player's own. `--print` hands the program and its words to a test
   flight's own script.
4. One sitting flown both ways (the same steps file, two launches each way at least), then
   `python3 -I Tools/standalone/standread.py "in the editor"=a.log "stand-alone"=b.log`.
5. The sitting's pictures side by side. **The pictures must be the same.** A stand-alone game that draws anything
   differently has failed, whatever it saves.
6. `Tools/standalone/package.sh --clean` gives the kit's folders back.

## How to judge it

In this order: it starts; `standread.py` says nothing is new in its log, no material fell back, the rules run in
their helper; the pictures are the same; then the figures (the start, memory at the first reading and at its most,
frames a second and long frames). A launch's total swings by seconds, so price it over several launches each way.

## Not seen on this Mac's Unreal 5.8.4 (the first trial says)

- that the game target compiles (`Made.bDoFastBuild` in `StraightMesh.cpp` stands outside any guard; whether a
  game's `UStaticMesh` has it was not found in the engine's published pages);
- the packing tool's words as `package.sh` writes them (`-CookAll`, `-map=` taking asset names, `-nocompileeditor`,
  `-stagingdirectory=`, `-NoDebugInfo`), and whether `-CookAll` also cooks the content of the 263 mounted plugins
  (longer, larger; harmless);
- where the stage puts the app and the game's folder in it (`package.sh` looks for `*.app` and `Content/Paks` and
  prints the stage's first folders where it finds neither);
- that the game reads loose files laid beside its pak (a Development build should; a Shipping build may not);
- `-userdir=`, the name of the settings folder (`Saved/Config/Mac` against the editor's `MacEditor`), and where
  `doorway.js` lands: `run.sh` says after each start where things were really written;
- that `cp -c` clones on this disk (`carry.py` measures the room taken and says "THESE WERE NO CLONES" otherwise).

## When the cook leaves something out

`package.sh` ends with "PACKED WITH HOLES" and the list. The engine's standard answer is two kinds of line in
`Config/DefaultGame.ini`, read only by a pack: `[/Script/UnrealEd.ProjectPackagingSettings]` with
`+DirectoriesToAlwaysCook=(Path="/Game")` and one per engine folder (`(Path="/Engine/BasicShapes")` and so on). That
is a change to a file of the repository, so the kit does not make it: whoever runs the trial reports the list.

## What a switch-over would still need (not part of this trial)

Brian's yes. His saved wars and settings carried over (`Saved/Campaign`, and `GameUserSettings.ini` from
`Config/MacEditor` to `Config/Mac`: it holds what he switched on or off under OPTIONS). A pack after every update
(the cook's minutes) in place of the Play icon's compile. `SlowedMacWords.h`, which finds other running copies of the
game by the name `MacOS/UnrealEditor`. The launch lines of the night tools. The launch trim (`Tools/launch_trim`)
would be moot.

## The kit

| | |
|---|---|
| `reaches.py` | every place the code reaches for a file or an asset; `--check`, `--engine-assets`, `--disk`, `--cooked` |
| `package.sh` | compile, cook, stage, lay, check; `--compile-only`, `--from-stage`, `--clean` |
| `carry.py` | lays the loose files into the app (clones) |
| `run.sh` | starts the trial build; `--with-my-saves`, `--print` |
| `standread.py` | reads launches flown both ways |
| `packread.py` | Unreal's tools' logs in a page |
| `check.sh`, `selfcheck.py` | the kit's own check: a made-up game and a stand-in for Unreal's tools, 75 checks, seconds |

The one change outside this folder: `Source/TheaterCommand.Target.cs` (the game's target, which nothing built so far)
leaves the debugging notes out of its object files, as the editor's target does, for the disk's sake.
