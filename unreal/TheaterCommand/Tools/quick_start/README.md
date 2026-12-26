# Quick start: the seconds before the game's own start

25 December 2026, thread "Make the whole game faster". A kit and a patch that is NOT laid on: the Play icon is as it
was, and changes only when Brian says so.

## What it is about

Double-clicking the Play icon does four things before Unreal is started at all, every time:

| What the Play icon does | What it costs where nothing changed |
|---|---|
| `Tools/build.sh`: asks Unreal's build tool whether the game's code is built | "Total execution time: 2.96 seconds" on the MacBook Air (23 Dec, a build with nothing to compile), and the tool's own start on top |
| `Tools/build_rules.sh`: bundles the campaign rules again | 0.6 s in the cloud (502 files into 14.5 MB) |
| `Tools/build_music.sh --stamp`: what the music was made from | 0.03 s |
| `Tools/build_sounds.sh --stamp`: what the sound effects were made from | 1.0 s in the cloud, 7.3 s the first time after the machine woke: it reads all 4,475 recordings, 301 MB |

After that comes the engine's own start, 12.9 s at the median on the Mac. So of some 17 to 18 seconds from the
double-click to the map, 4 to 5 are spent learning that nothing has changed. Only the build tool's figure is the
Mac's; `time.sh` gives the others there.

Brian does not change the game's files. They change when an update is installed, and the update's own scripts build
it. So on nearly every start the four end as they began.

## What the kit does

`fresh.sh` keeps a short note (`Saved/QuickStart/made-from.txt`) of what the four last ran on, and says in under a
fifth of a second (0.19 s in the cloud) whether that still holds. It says "fresh" only when all of this is so:

- the checkout's commit holds the same folders the four are made from: `Source`, the project file, `Plugins`, `Rules`
  with `src` and `data`, `Tools`, `Sounds`, `Music`, the Play icon itself, and the bundler's version
  (`package.json`, `package-lock.json`, `tsconfig.json`);
- not one file in those differs from the commit and none has been added (the Finder's `.DS_Store` aside);
- Unreal is the same Unreal (its version file and its editor program, by size and time);
- the built code is the very file the note was written for, and the build tool's record names it;
- the rules' bundle is that same file; the music and the sound effects are in place and made from the same;
- no build is running on the Mac now.

Any doubt is a full start, which is what every start is today. The note is written only after all four ran clean, and
a refused note takes the old one away.

`play.patch` is the change to the Play icon: one question before the four, one line after them. Nothing else of the
icon moves. With it, a start where nothing changed prints "Nothing has changed since the last start." and goes
straight to "Starting Theater Command...".

Off again without editing anything: `TC_FULL_START=1`, or an empty file `Saved/QuickStart/off`. Why a start was a
full one stands in `/tmp/theater-command-fresh.log`.

## The trial on the Mac, in order

1. `Tools/quick_start/fresh.sh key` on the tree the Play icon starts. It only reads. Either it prints the note it would
   write, or it says what stands in the way (for one: files in `Tools` or `Sounds` that are not in the commit). If
   something stands in the way there for good, the quick start never comes on, and nothing is lost.
2. `Tools/quick_start/time.sh --with-build`, after a start of the game, on that tree. It prices the four and the quick
   look, three runs. It changes nothing of the game (the rules are bundled into a temporary file). `--with-build`
   asks the build tool as the Play icon does: on a built tree that is seconds, on one that is not built it compiles.
3. Only with Brian's yes: lay `play.patch` on the Play icon (`git apply unreal/TheaterCommand/Tools/quick_start/play.patch`
   from the checkout's top) and commit it, as an update's join does. The Play icon is one of the files the note
   covers, so a patch laid on and not committed is itself a change, and every start stays a full one. Then start
   twice and read `/tmp/theater-command-fresh.log`: the first start is a full one and writes the note, the second
   must say "fresh".

An update's own script can spare even that first full start: after it has built the code, bundled the rules and made
the music and sounds, `Tools/quick_start/fresh.sh mark` writes the note (it works the two stamps out itself).

## What it does not do

- It does not shorten the engine's own start. That is the launch trim (`Tools/launch_trim`), tc.Speed.AssetsAhead and
  tc.Speed.GroundAhead, and the stand-alone trial (`Tools/standalone`).
- It does not rebuild after a change of Xcode alone, where the build tool would compile everything again while the
  Play icon's window waits. The code that is built still fits the Unreal that is installed, so the game starts with
  it, and the next update builds as updates do.
- It does not look inside files that git does not track. Nothing the four are made from is of that kind today
  (`node_modules` holds the bundler, and its version is in `package-lock.json`).

## The kit's files

- `fresh.sh`: `check`, `mark`, `why`, `key`, `forget`. The Mac's own bash (3.2) runs it.
- `time.sh`: the four and the quick look, timed.
- `play.patch`: the Play icon's change, to be laid on with `git apply`.
- `check.sh`: 78 checks on a made-up game in a checkout of its own, with stand-ins for Unreal and the four that write
  down each call: every kind of change sends the next start the full way, and the real Play icon with the patch laid
  on is started again and again (a first start, starts at once, an update, a new recording, a bundle that failed,
  a build that failed).
- `tests/waste-quick-start.test.ts` (the repository's tests): the kit is whole, its check passes, the patch still lies
  on the Play icon, the Play icon is untouched, and `time.sh` bundles with the words `build_rules.sh` has.
