# Mac run sheet: the Pacific half of the whole world (15 Dec 2026)

One session on the owner's MacBook Air. The cloud wrote this sheet from the code at
**origin/claude/project-thread-2id1ft = b519bae2** (the Play line at f46c4c02 plus the front door's 11 commits) and from the
notes named at the end. Nothing here was compiled or run in the cloud.

Read this first:
- Every launch word below comes with the place in the code that reads it (file:line, paths under
  `unreal/TheaterCommand/Source/TheaterCommand/` unless the path says otherwise). Where no word exists, the sheet says so.
- Parts marked **BY HAND** cannot be done by the photographer or a step file. They need a launch without `-TheaterShots=`,
  which the other jobs read as the owner playing. That is fine here, because this job holds the lock. Take those pictures
  with `screencapture -x <file>.png`.
- Lid open, Mac on power, screen lit, the game window in front. Prefix every game run with `caffeinate -dimsu`.
- If the owner opens his game while this runs, stop at the end of the current step, put Play back (Part F) and report.

## 0. Names used in every command

Paste once into the shell that runs the session:

```bash
G="$HOME/Total War WW2"                       # the owner's checkout
P="$G/unreal/TheaterCommand"                  # the project
E="/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
W="$HOME/TC-mac-work/pacific-1215"            # this session's work folder
OUT="$HOME/Claude Game/pacific-1215"          # the JPEGs the cloud reads
LOG="$HOME/Library/Logs/TheaterCommand/TheaterCommand.log"   # the game's default log (Tools/take_pictures.sh greps it)
mkdir -p "$W/logs/" "$W/shots/" "$W/steps/" "$W/tickets/" "$W/backup/" "$OUT/"
```

After each game run, keep its log before the next run writes over it: `cp "$LOG" "$W/logs/<run>.log"`. A run started
with `-abslog=` writes its log there instead.

Picture runs use `Tools/take_pictures.sh <folder> <words>`. That script adds `-game -windowed -TheaterWindow=1600x1000
-TheaterShots=<folder> -unattended -nosplash -nosound`, waits for the game to quit, and prints the `Photographer:` lines
(Tools/take_pictures.sh:16 and :32). `-TheaterWindow=` is read at Campaign/CampaignGameMode.cpp:83.

## A. Build

1. **Take the lock.** If this session runs in one long shell:
   ```bash
   until mkdir ~/TC-mac-work/joblock 2>/dev/null; do sleep 20; done; trap 'rmdir ~/TC-mac-work/joblock 2>/dev/null' EXIT
   ```
   If your commands run as separate shells (one per tool call), do **not** use the trap, because it would release the lock
   at the end of the first call. Run the `until mkdir` loop alone, and release the lock yourself in F4.
2. **Make sure nobody is playing, and close any editor:** `pgrep -fl "UnrealEditor.*TheaterCommand"`. If this shows a
   game window without `-TheaterShots=`, the owner is playing: wait for him (release the lock while you wait).
3. **Note which local branch is Play:**
   ```bash
   cd "$G" && PLAY="$(git rev-parse --abbrev-ref HEAD)" && PLAYHEAD="$(git rev-parse HEAD)"
   echo "$PLAY $PLAYHEAD" | tee "$W/play-branch.txt"; git status --short | tee "$W/play-status-before.txt"
   ```
   Expect `r2-air-fixes` or `r2-air-fixes-2` and a clean status. If the status is not clean, stop and report it. Do not
   stash the owner's changes.
4. **The "before" pictures on the Play build, before anything is built:**
   ```bash
   cd "$P" && caffeinate -dimsu Tools/take_pictures.sh "$W/shots/A4-play-opening/" -TheaterWorld -TheaterOnly=00-opening-screen,00c-opening-scenarios
   cp "$LOG" "$W/logs/A4-play-opening.log"
   ```
   (`-TheaterOnly=` is read at Campaign/CampaignPhotographer.cpp:916. It keeps the shots whose names begin with the
   words given. The shot names are at Campaign/CampaignPhotographer.cpp:48, :57 and :63.) These are what B2 is held against.
5. **Back up Binaries and the owner's Saved folders:**
   ```bash
   rsync -a "$P/Binaries/" "$W/backup/binaries-$PLAY/"
   rsync -a "$P/Saved/Campaign/" "$W/backup/saved-campaign/"
   rsync -a "$P/Saved/Config/" "$W/backup/saved-config/"
   ```
6. **The new branch, and the merge:**
   ```bash
   cd "$G" && git fetch origin claude/project-thread-2id1ft
   git checkout -b r2-pacific-door
   git merge --no-edit FETCH_HEAD 2>&1 | tee "$W/logs/A6-merge.txt"
   ```
   - The merge is clean: go on.
   - The only conflict is `unreal/TheaterCommand/Content/Rules/campaign-rules.js` (a built file, and the door rebuilt it):
     `git checkout --theirs unreal/TheaterCommand/Content/Rules/campaign-rules.js && git add unreal/TheaterCommand/Content/Rules/campaign-rules.js && git commit --no-edit`.
     Step 7 builds it again from the merged sources anyway.
   - Any other conflict: `git merge --abort; git checkout "$PLAY"; git branch -D r2-pacific-door`. Report
     `git diff --name-only --diff-filter=U` (taken before the abort), release the lock, and stop.
7. **Build the rules:** `cd "$P" && Tools/build_rules.sh 2>&1 | tee "$W/logs/A7-rules.txt"`. It must end
   `Rules bundled: N bytes, from <stamp>`. Write down `git status --short`. campaign-rules.js may now show as modified:
   leave it, and F1 puts it back.
8. **Build the game** (about 16 minutes): `cd "$P" && caffeinate -dimsu Tools/build.sh 2>&1 | tee "$W/logs/A8-build.txt"`. It
   must end `Built: libUnrealEditor-TheaterCommand....dylib`.
   - **If the build fails:** run `grep -n "error" "$W/logs/A8-build.txt" | head -20` and keep those first error lines for
     the report. Then put Play back: `cd "$G" && git checkout -- . && git checkout "$PLAY" && rsync -a --delete "$W/backup/binaries-$PLAY/" "$P/Binaries/"`.
     Leave the branch r2-pacific-door for the cloud to read. Release the lock and stop. The front door's NOTES (Mac step 1) say where to
     look first: CampaignGameMode.cpp 394-496, 498-551, 553-603 and 894-949; CampaignMapData.cpp 129-133 and 197-221;
     CampaignPlayerController.cpp 530-552 and 705-728; CampaignHUD.cpp near 18325. Those line numbers are the door
     branch's own, so after the merge they may have moved a little.
9. **First launch, and the ship list:**
   ```bash
   cd "$P" && caffeinate -dimsu Tools/take_pictures.sh "$W/shots/A9-first/" -TheaterWorld -TheaterOnly=00-opening-screen
   cp "$LOG" "$W/logs/A9-first.log"
   grep "Release 2 ship list:" "$W/logs/A9-first.log" > "$W/logs/A9-shiplist.txt"
   TRIAL="$(grep -o -- '-TheaterLandTrial=[^ ]*' "$W/logs/A9-shiplist.txt" | tail -1 | cut -d= -f2)"; echo "$TRIAL" > "$W/trial-words.txt"
   ```
   The three lines are written at Release2Ship.cpp:465-469. `$TRIAL` is the ship list's own trial words, and Part E
   needs them. kunai, rice, islandsand and islandstop ship OFF, at Release2Ship.cpp:37, :38, :44 and :54, so they should
   **not** be in it. The far side (`far`, Release2Ship.cpp:179) also ships OFF.

**Pass for A:** the build ends with `Built:`, and A9's picture shows the opening screen.

## B. The front door

What the code allows, and why part of B is by hand:
- A run with `-TheaterShots=` ignores the player's kept choice (Saved/Campaign/chart.json). See TakesPictures at
  Campaign/CampaignMapData.cpp:109-113 and the guard at :170. A press of the map row in such a run is remembered for that
  run only (:200-204). So a picture run **cannot** show "press, quit, start again, the whole world laid".
- A picture run also never shows the line beside CONTINUE. SettleAutosaves returns early (Campaign/CampaignGameMode.cpp:471-474).
- A picture run reads `Saved/Campaign/Saves-pictures` for SAVED WARS, not the owner's `Saves` (Campaign/CampaignGameMode.cpp:688-690).
- No photographer shot presses the map row. The one OPTIONS shot, 14b2-options, presses `narrator,loud` only
  (Campaign/CampaignPhotographer.cpp:182-187), and no shot picks Japan. Every opening shot picks GER or SOV.
- A step file can press buttons by their words: the `press` verb (Campaign/CampaignStepPlayer.cpp:1082). The format is
  tab-separated `verb<TAB>target<TAB>expect` (:446). Each step writes `step-NNN.png` (:1725) and a line of steps.jsonl
  (:1749). The OPTIONS row's title is not a button. Its button reads only ON or OFF (Campaign/CampaignHUD.cpp:22056-22062),
  so the map row is pressed as `OFF#n`, where n counts the OFF buttons on the page. The page writes its rows in order to
  the log as `Options page: N rows: id "title" STATE | ...` (Campaign/CampaignHUD.cpp:22031). The row's id is `wholeworld`
  (Campaign/CampaignPlayerController.cpp:718, pressed at :928).
- `-TheaterWorld -TheaterFar` forces the whole world for one run in a development build (Campaign/CampaignMapData.cpp:154
  and :159, inside `#if !UE_BUILD_SHIPPING`). The log then says `The map: the whole world was wished for this run
  (-TheaterFar), and the table laid it.` (:598-600).

So B is in two halves: a picture run for the stills that a picture run can make (B1 to B3), and one **BY HAND** session on
the owner's real Saved folder for the kept choice (B4). The owner's folder was backed up in A5 and is put back in B4.9.

### B1. The OPTIONS row before and after a press (step file, Europe and the Americas)

```bash
printf 'press\tOPTIONS\tdoes\npress\tOFF\tdoes\n' > "$W/steps/b1-door-row.steps.txt"
cd "$P" && caffeinate -dimsu Tools/take_pictures.sh "$W/shots/B1-row/" -TheaterWorld -TheaterSteps="$W/steps/b1-door-row.steps.txt"
cp "$LOG" "$W/logs/B1-row.log"; grep "Options page:" "$W/logs/B1-row.log" | head -1
```
(`-TheaterSteps=` is read at Campaign/CampaignPhotographer.cpp:2183. OPTIONS is a tab of the opening screen, at
Campaign/CampaignHUD.cpp:21789.) Check the `Options page:` line first. If `wholeworld` is not the first row whose state is
OFF, count where it falls among the OFF rows, put `OFF#n` in the second line of the step file, and run again.

| Picture | Folder | Must show to pass |
|---|---|---|
| step-001.png | `$W/shots/B1-row/` | OPTIONS with "The map: the whole world" as the first of the game's rows, button OFF, words "The map is Europe and the Americas. Switch this ON to add Asia, the Pacific and Japan: ..." |
| step-002.png | `$W/shots/B1-row/` | The same row, button ON, words ending "You have switched this ON. Quit and start the game again, and the whole world is on the table." |

### B2. The opening screen on Europe and the Americas, unchanged

```bash
cd "$P" && caffeinate -dimsu Tools/take_pictures.sh "$W/shots/B2-opening-europe/" -TheaterWorld -TheaterOnly=00-opening-screen,00c-opening-scenarios
cp "$LOG" "$W/logs/B2.log"; grep -c "The map: the whole world was wished" "$W/logs/B2.log"
```
| Picture | Folder | Must show to pass |
|---|---|---|
| 00-opening-screen.png, 00c-opening-scenarios.png | `$W/shots/B2-opening-europe/` | Line for line what A4's pictures from the Play build show, except the one line under the countries that the door adds by design: "Japan, China and the Pacific are on the whole-world map. To lead them, switch 'The map: the whole world' ON in OPTIONS and start the game again." No bold "The rules and the map do not agree" line. The grep prints 0. |

### B3. The whole world laid, and the picker with Japan (forced with -TheaterFar, a picture run)

```bash
printf 'press\tJapan\tdoes\n' > "$W/steps/b3-picker.steps.txt"
cd "$P" && caffeinate -dimsu Tools/take_pictures.sh "$W/shots/B3-picker/" -TheaterWorld -TheaterFar -TheaterSteps="$W/steps/b3-picker.steps.txt"
cp "$LOG" "$W/logs/B3.log"
grep "The map: the whole world was wished\|The wider chart:\|The far side:\|Campaign data:\|The rules know\|Grand campaign from month" "$W/logs/B3.log"
```
If `press Japan` is MISSING in steps.jsonl (the country's button may carry a longer name), read the button words from that
line's `words` field and use them. This is uncertain: the picker's button words were not read in the code.

| Picture | Folder | Must show to pass |
|---|---|---|
| step-001.png | `$W/shots/B3-picker/` | The grand campaign page on the whole world: one year only, with "On the whole-world map the war begins in September 1939." under it; eight great powers in one row, with Japan last; Japan picked, and its summary. |
| (log) | `$W/logs/B3.log` | "The map: the whole world was wished for this run (-TheaterFar), and the table laid it."; "The wider chart: ..." from world-whole.json; no line beginning "The rules know". |

### B4. BY HAND: the kept choice, the line beside CONTINUE, and SAVED WARS (the owner's own Saved folder)

The launch is the Play icon's own (from `unreal/Play Theater Command.command`), without its build steps:
```bash
cd "$P" && caffeinate -dimsu "$E" "$P/TheaterCommand.uproject" -game -windowed -TheaterWorld -TheaterSpeedLog -abslog="$W/logs/B4-<n>.log"
```
1. `ls "$P/Saved/Campaign/chart.json"` must say it is not there. Launch (B4-1). On the opening screen:
   `screencapture -x "$W/shots/B4/01-opening.png"`. It must look like B2 (Europe and the Americas, the CONTINUE it had before).
2. Open OPTIONS: `02-options-off.png`. The row reads OFF, "The map is Europe and the Americas. Switch this ON ...".
3. Press the row's OFF button: `03-options-on.png`. It must read ON, "... You have switched this ON. Quit and start the game
   again ...". Then `cat "$P/Saved/Campaign/chart.json"` must print `{"whole":true}`. Quit (Cmd+Q).
4. Launch again (B4-2). The log must hold "The map: the whole world was wished for this run (the choice kept under OPTIONS,
   the game's default or stage.json), and the table laid it." `04-opening-whole.png`: the opening screen with the whole world behind it.
5. On the opening screen, at the right under the pages' row, in italics: `05-continue-line.png`. Where campaign.json holds
   the owner's Europe-and-Americas war, it must read "A war on the map of Europe and the Americas is kept. To go on with it,
   switch 'The map: the whole world' OFF in OPTIONS and start the game again." If there is no such line, run
   `ls -la "$P/Saved/Campaign/"` and report it: with no campaign.json there is nothing to say.
6. THE GRAND CAMPAIGN page, pick Japan: `06-picker-japan.png`. Eight great powers, Japan last, Japan's summary, one year.
7. LOAD (top right; it opens SAVED WARS, at Campaign/CampaignHUD.cpp:9749-9757): `07-saved-wars.png`. The owner's wars
   from the other map must be listed with LOAD greyed and the second line "This war was saved on the map of Europe and the
   Americas. To continue it, switch 'The map: the whole world' OFF in OPTIONS and start the game again." If his Saves folder is
   empty, say so: there is then nothing to grey.
8. OPTIONS, press the row OFF, then go back to THE GRAND CAMPAIGN: `08-continue-after-off.png`. The line now reads "... is
   kept. Quit and start the game again to go on with it." Quit. **Begin no war and end no month in B4.**
9. Put the owner's Saved folders back exactly:
   `rsync -a --delete "$W/backup/saved-campaign/" "$P/Saved/Campaign/" && rsync -a --delete "$W/backup/saved-config/" "$P/Saved/Config/"`,
   then `ls "$P/Saved/Campaign/chart.json"` must say it is not there.

## C. The far side of the map

The launch for every C run is `-TheaterWorld -TheaterFar -TheaterGrand=JAP,0 -TheaterSpeedLog`. `-TheaterGrand=` is read at
Campaign/CampaignPhotographer.cpp:258: it begins the grand campaign as that country on the n-th day of the list, and the
whole world has only September 1939. Japan's tag is JAP and China's is CHN (src/generated/world-whole.json).
`-TheaterLook=Region:zoom:yaw:tilt;...` (read at :728-771) takes one picture per place and names it
`lookN-<Region>-<zoom>.png`. Zoom runs 0 (close) to 1 (far), and up to 1.45 for pictures (:1190). Zoom is the
photographer's scale, not metres. This sheet uses near = 0.15, working = 0.45 and top = 1.0. If the art director's "near"
(under 90 m) is not met at 0.15, go down to 0.10 (the Channel shot uses 0.12, at :75). `-TheaterNight` is read at
Campaign/CampaignEnvironment.cpp:128. `-TheaterSeason=5` holds the table at January (turn 5): the turn is read at
Campaign/CampaignMapActor.cpp:13685, and the month is worked out at :13690. Every province name below is in
src/generated/world-whole.json.

### C1. The art director's pictures (art-director/pacific-3d/pictures-list.md)

```bash
cd "$P"
F="-TheaterWorld -TheaterFar -TheaterGrand=JAP,0 -TheaterSpeedLog"
caffeinate -dimsu Tools/take_pictures.sh "$W/shots/C1-day/" $F "-TheaterLook=Tokyo:0.45;Tokyo:1.0;Hsinking:0.45;Vladivostok:0.45;Seoul:0.45;Shanghai:0.45;Manila:0.45;Manila:0.15;Singapore:0.45;Port Moresby:0.45;Hollandia:0.45;Soerabaja:1.0;Koepang:1.0;Rangoon:0.45;Calcutta:0.45;Lhasa:0.45;Pearl Harbor:0.15;Pearl Harbor:0.45;Pearl Harbor:1.0;Okinawa:1.0;Samoa:1.0;Midway:0.15;Midway:0.45;Midway:1.0;Wake:0.15;Wake:0.45;Wake:1.0;Truk:0.45;Truk:1.0;Saipan:0.45;Saipan:1.0;Anchorage:1.0;Anchorage:0.45;Whitehorse:0.45;San Diego:1.0;Hawaii:1.0;Sydney:0.45;Darwin:0.45;Chungking:0.15;Mukden:0.45;Batavia:0.45;Honolulu:0.45"
cp "$LOG" "$W/logs/C1-day.log"
caffeinate -dimsu Tools/take_pictures.sh "$W/shots/C1-night/" $F -TheaterNight "-TheaterLook=Singapore:0.45;San Diego:1.0;Pearl Harbor:1.0"
cp "$LOG" "$W/logs/C1-night.log"
caffeinate -dimsu Tools/take_pictures.sh "$W/shots/C1-winter/" $F -TheaterSeason=5 "-TheaterLook=Irkutsk:0.45"
cp "$LOG" "$W/logs/C1-winter.log"
grep "The wider chart:\|The far side:\|Campaign data:\|Terrain: .* mounds\|The rules know" "$W/logs/C1-day.log" > "$W/logs/C1-AD-section-A.txt"
```
The art director wants the frame rate written on each picture. It is in the log as `Photographer: lookN-... at X frames a
second (WxH; game, draw, graphics chip ms)` (Campaign/CampaignPhotographer.cpp:2301). Keep that list beside the pictures.

The files are named `look<N>-<Region with dashes>-<zoom>.png`, with N the place's position in the list (look1-Tokyo-0.45,
look2-Tokyo-1.0, ...). The table leaves out N.

| AD row | Picture(s) in `$W/shots/C1-day/` unless named | Must show to pass |
|---|---|---|
| A (log) | `$W/logs/C1-AD-section-A.txt` | "The wider chart: ... from ...world-whole.json"; "The far side: N countries in all, ..."; no line "The rules know" |
| 1 Japan | look-Tokyo-0.45, look-Tokyo-1.0 | Japan in crimson on rice country and forest from Kyushu to Hokkaido; coast and province lines clean |
| 2 Manchuria | look-Hsinking-0.45, look-Vladivostok-0.45 | Japan, Manchukuo and the Soviets each read apart along the frontier |
| 3 Korea | look-Seoul-0.45, look-Shanghai-0.45 | Walled towns on Korea's ground under Japan's red; China's jade beside it |
| 4 Luzon | look-Manila-0.45, look-Manila-0.15 | Philippines ground, thatch-and-tin towns, American olive on jungle |
| 5 Malaya | look-Singapore-0.45; `C1-night/` look-Singapore-0.45 | Jungle canopy under the British and Dutch stains; night lights |
| 6 New Guinea | look-Port-Moresby-0.45, look-Hollandia-0.45 | Australia's gold against the Dutch orange, each readable |
| 7 Indies | look-Soerabaja-1.0, look-Koepang-1.0 | Java to Timor reads as islands from the top |
| 8 Burma | look-Rangoon-0.45, look-Calcutta-0.45 | The Indian town; British India's paint on paddy and jungle |
| 9 Siberia | `C1-winter/` look-Irkutsk-0.45 | Railway towns, snow, the Soviet stain on taiga |
| 10 Tibet | look-Lhasa-0.45 | Tibet's brown reads as held ground |
| 11 Oahu | look-Pearl-Harbor-0.15, -0.45 | The island's shape, harbour water, the town, the fleet's paint |
| 11b, 12 | look-Pearl-Harbor-1.0, look-Okinawa-1.0, look-Samoa-1.0, look-Midway-1.0 | Each a speck of land with its town; Midway a speck about 15 units across. The click on each speck is BY HAND (see below) |
| 13 | look-Midway-0.15/0.45/1.0, look-Wake-0.15/0.45/1.0 | An atoll with a piece on it, at its own size close and as a speck from the top |
| 14 | look-Truk-0.45/1.0, look-Saipan-0.45/1.0 | Japan's mandate islands in crimson; both still show from the top |
| 15 seam | look-Anchorage-1.0, -0.45, look-Whitehorse-0.45, look-San-Diego-1.0, look-Hawaii-1.0 | Ground, sea, paint, towns and names run across 141 W with no line and no margin; nothing drawn twice. The seam lies between Anchorage and Whitehorse on the chart |
| 15f / 15i night | `C1-night/` look-San-Diego-1.0, look-Pearl-Harbor-1.0 | Lit windows on the far side of the line as on the near side |
| 17-23 towns | look-Tokyo-0.45, look-Chungking-0.15, look-Mukden-0.45, look-Manila-0.45, look-Batavia-0.45, look-Honolulu-0.45, look-Calcutta-0.45, look-Vladivostok-0.45, look-Sydney-0.45, look-Darwin-0.45 | Each town in its own kit (timber, walled, thatch and tin, Indian, railway, New World) |
| 16b | `$W/shots/C2-whole/` 30-grand-whole-map (from C2) | The first whole-map view looks at Tokyo, not at Europe's middle |

Not covered by a launch word, and left **BY HAND** or out:
- Clicking the specks (rows 11b and 13). Do this in B4-2's window if time allows: begin no war there, or use the C1 run's
  window. Say which.
- Looking west or east from the top in row 15: `-TheaterLook`'s third part turns the view by degrees (:741), but the code
  does not say which heading is west. Try `San Diego:1.0:-90` and `San Diego:1.0:90` and keep the one that looks out to sea.
  This is uncertain.
- Panning slowly over 141 W to see whether anything jumps: by hand only.
- Over 180 and mid-ocean between Hawaii and California: no province stands there. `@x,y` takes a point in map units
  (:1075-1080), but the cloud could not tell how map units relate to the chart's x, so no such point is given.
- Rows 15b, 15c, 15d, 15g to 15l, 15e (fleets sailing, raids across the line): out of this session's scope, except 15e,
  which is C2's OverSeam timing below.

### C2. Frame rates: the whole map and three closer views

`-TheaterTime=name:var=value,...|name:...` (Campaign/CampaignPhotographer.cpp:2153) holds the **first** picture's view
and times each setting in turn: 2 s to settle and 4 s measured (:2465). `-TheaterTimeRounds=` sets the rounds, from 1 to 8
(:2177). Then the run quits (:2282-2286). So it is one view per run. The game writes one picture of each setting,
`time-<name>.png` (:2503), and the log lines:
- `Timing: round N, <name>: X frames a second (game G ms, draw D ms, graphics chip C ms), S of F frames over 33 ms` (:2516)
- `Timing: MIDDLE OF R ROUNDS, <name>: X frames a second (...)`. This is the line to report (:2532).

`-TheaterSpeedLog` (Campaign/TheaterSpeed.cpp:1101; console `tc.Speed.Log 1`, :43) adds every 5 s:
- `Speed: T s, X frames a second (worst frame W ms; S of F over 33 ms, ...); game ..., draw ..., graphics chip ... ms` (:1281)
- `Speed: the machine: heat <word>` (:1299/:1304). Report the heat word with each timing.

`tc.Far.OverSeam` (Campaign/CampaignMapActor.cpp:136) is the art director's row 15e switch. Let the Mac cool between runs
(5 minutes, or until the heat word is nominal).

```bash
cd "$P"; F="-TheaterWorld -TheaterFar -TheaterGrand=JAP,0 -TheaterSpeedLog -TheaterTimeRounds=3"
caffeinate -dimsu Tools/take_pictures.sh "$W/shots/C2-whole/"  $F -TheaterOnly=30-grand-whole-map "-TheaterTime=as"; cp "$LOG" "$W/logs/C2-whole.log"
caffeinate -dimsu Tools/take_pictures.sh "$W/shots/C2-tokyo/"  $F "-TheaterLook=Tokyo:0.45" "-TheaterTime=as"; cp "$LOG" "$W/logs/C2-tokyo.log"
caffeinate -dimsu Tools/take_pictures.sh "$W/shots/C2-manila/" $F "-TheaterLook=Manila:0.15" "-TheaterTime=as"; cp "$LOG" "$W/logs/C2-manila.log"
caffeinate -dimsu Tools/take_pictures.sh "$W/shots/C2-pearl-seam/" $F "-TheaterLook=Pearl Harbor:1.0" "-TheaterTime=seam:tc.Far.OverSeam=1|bare:tc.Far.OverSeam=0"; cp "$LOG" "$W/logs/C2-pearl-seam.log"
grep -h "Timing: MIDDLE\|Speed: the machine: heat" "$W"/logs/C2-*.log
```
(30-grand-whole-map is the shot at Campaign/CampaignPhotographer.cpp:270. A set with no `:` has no settings, so `as` times the
game as it stands.) Optionally repeat the Tokyo run with `-TheaterTimePan` (:2478), which carries the eye round a small
loop as a hand drags the map.

| Picture | Folder | Must show to pass |
|---|---|---|
| time-as.png | `$W/shots/C2-whole/` | The whole world in one view; MIDDLE line 45 frames a second or better (the campaign map's bar) |
| time-as.png | `$W/shots/C2-tokyo/`, `$W/shots/C2-manila/` | Japan at working height, Luzon close; 45 or better |
| time-seam.png, time-bare.png | `$W/shots/C2-pearl-seam/` | With the seam on, California stands in the east; with it off, the far side is bare; both rates reported (what the second side costs) |

## D. A war as Japan: six months, timed, then at war with America

The step verbs: `start` (Campaign/CampaignStepPlayer.cpp:690; "TAG yyyy-mm seed n", nation by tag), `end-month` (:1129),
`ask-war` (:912; it opens the WAR question for that country), and `press` (:1082). The month's end is the rules call
`endMonth` (Campaign/CampaignSession.cpp:3168 at once, :3186 on the rules' thread). With `-TheaterSpeedLog` every call over
15 ms is logged as **`Speed: the rules took N ms over endMonth`** (Campaign/TheaterSpeed.cpp:773). That is the month end's
own time. `Speed: rules calls: ... endMonth C (M from memo) X ms each, worst Y` (:1361) sums it. In steps.jsonl each
end-month line also carries `wait_ms` and `settled_ms` (Campaign/CampaignStepPlayer.cpp:1743): the time the player waits
until the table is still.

```bash
printf 'start\tJAP 1939-09 seed 7\tdoes\n' > "$W/steps/d1-japan.steps.txt"
for i in 1 2 3 4 5 6; do printf 'end-month\t\tdoes\n' >> "$W/steps/d1-japan.steps.txt"; done
printf 'ask-war\tUSA\tcard\npress\tDECLARE WAR\tdoes\nend-month\t\tdoes\nend-month\t\tdoes\n' >> "$W/steps/d1-japan.steps.txt"
cd "$P" && caffeinate -dimsu Tools/take_pictures.sh "$W/shots/D1-japan/" -TheaterWorld -TheaterFar -TheaterSpeedLog -TheaterSteps="$W/steps/d1-japan.steps.txt"
cp "$LOG" "$W/logs/D1.log"
grep "Speed: the rules took .* over endMonth\|Grand campaign from month\|Speed: the machine: heat" "$W/logs/D1.log"
grep '"end-month"' "$W/shots/D1-japan/steps.jsonl" | sed 's/.*"settled_ms":\([0-9a-z]*\),"wait_ms":\([0-9]*\).*/settled \1 ms, wait \2 ms/'
```

A picture run keeps its own campaign (`campaign-pictures-whole.json`, Campaign/CampaignGameMode.cpp:413-421), so the
owner's wars are not touched. Japan at war with America comes from the player's own declaration in step 8: no launch word
starts a war already under way, and the cloud knows of no saved war of Japan in 1941. "DECLARE WAR" as the card's button
words comes from the comment at Campaign/CampaignStepPlayer.cpp:914-915. If that step is MISSING, read the card's buttons
from the step's `words` field and press those.

| Picture | Folder | Must show to pass |
|---|---|---|
| step-001.png | `$W/shots/D1-japan/` | Seated as Japan on the whole world, September 1939, Tokyo in view |
| step-002 to step-007.png | same | Each month's end done (DOES, no ERROR); months October 1939 to March 1940 |
| (log) | `$W/logs/D1.log` | Six `Speed: the rules took N ms over endMonth` lines: report all six N, each one's wait_ms and settled_ms, and the heat |
| step-008, step-009.png | same | The war question for the United States, then war declared |
| step-010, step-011.png | same | Two months at war with America; their two endMonth times in the log |

## E. Pacific battles

### E0. Which launch words exist (and which do not)

- `-TheaterLandTicket=<file>`: a campaign battle's ticket, fought live (Battle/LandBattleLive.cpp:105; started at
  Campaign/CampaignGameMode.cpp:254-262). This is the only way to get a Pacific field: no ticket of an island, a jungle or
  rice country is in the tree, so E1 makes them.
- `-TheaterLandSide=att|def|none` (Battle/LandBattleLive.cpp:83), `-TheaterLandSeed=` (:87) and `-TheaterLandNoDeploy` (:88).
- `-TheaterLandScript=<folder>` (Battle/LandBattleLive.cpp:174): the general's steps pressed in code, a still of each named
  `field-general-<step>.png` (Battle/LandBattleCommand.cpp:1693-1706). Then 3 minutes at the battle's own pace (frame
  times in the log every 10 s), the rest at x4, the after card's still, and the game quits. It needs a side (att or def).
- `-TheaterLandLive=<key>` (Battle/LandBattleLive.cpp:77): the set pieces only (normandy-1944). It does not help here.
- `-TheaterLandBattle=<key>` with `-TheaterLandBattleShots=<folder>` (Battle/LandBattle.cpp:1134, :1146): recordings only,
  and no Pacific recording exists.
- **There is no `-TheaterLandShow` word.** `Tools/land_show/` is a folder of cloud tests. "LandLive" is the rules' thread
  (FLandLive, Battle/LandLive.cpp), not a launch word.
- Rows of the Battle rules card: `-TheaterLandRule<Name>` turns a row on for a run and `-TheaterLandNo<Name>` off,
  whatever the card says (Battle/LandLive.cpp:552). Island: `-TheaterLandRuleIsland` / `-TheaterLandNoIsland` (:463).
  Japan: `-TheaterLandRuleJapan` / `-TheaterLandNoJapan` (:458). Both ship OFF (Release2Ship.cpp:107-108).
- Trial words: `-TheaterLandTrial=a,b,c` (Battle/LandBattle.cpp:194). **A typed `-TheaterLandTrial=` replaces the ship
  list's whole trial for that run** (Release2Ship.cpp:443 and :376-394). So an ON run must type `$TRIAL` plus the word,
  and the OFF run must type nothing. The words are read at kunai (Battle/LandTropic.cpp:212), islandsand
  (Battle/LandTropic.cpp:213, island ground only), islandstop (Battle/LandScape.cpp:523, island look only) and rice
  (Battle/LandScape.cpp:219, by climate, never on island or beach ground).
- Ground follows the ticket's place only with the island row ON. The ticket's `look` and `latLon` reach the 3D only then
  (src/battle/land/live.ts:704-705 and :716; opt passed at unreal/TheaterCommand/Rules/land-bridge.ts:119). With island
  OFF, every campaign battle is drawn at 49 N 0 E (Normandy). **So kunai, islandsand, islandstop and rice are compared
  with island ON**, and island itself OFF against ON.
- A ticket run must **not** carry `-TheaterShots=`: `-TheaterLandTicket=` is not among the scenes that send the
  photographer home (Campaign/CampaignGameMode.cpp:196-201), so the photographer would start its own shots over the
  battle. So E's land runs launch the engine directly, and they count as the owner playing (this job holds the lock).

### E1. Make the three tickets (from the tree's own sample ticket)

```bash
cd "$P" && /usr/bin/python3 - "$P/Tools/land_live/campaign-look-sample.json" "$W/tickets/" <<'PY'
import json, sys, copy
src, out = sys.argv[1], sys.argv[2]
base = json.load(open(src))
def make(name, title, date, place, terrain, look, latlon, att, defn):
    d = copy.deepcopy(base); t = d["ticket"]
    t["title"], t["date"] = title, date
    t["place"].update({"name": place, "terrain": terrain, "town": place, "townSize": "village"})
    if look: t["look"] = look
    else: t.pop("look", None)
    t["latLon"] = latlon
    for side, (nat, adj, color) in (("att", att), ("def", defn)):
        t[side].update({"nat": nat, "adj": adj, "color": color})
        for f in t[side]["forces"]: f["nat"] = nat
    json.dump(d, open(out + name + ".json", "w"))
    print("wrote", out + name + ".json")
USA = ("USA", "American", "#6b7a4a"); JAP = ("JAP", "Japanese", "#b03a2e"); CHN = ("CHN", "Chinese", "#4f7f6a")
make("island-guadalcanal-1942", "The beach at Lunga Point", "August 1942", "Guadalcanal", "island", "island", [-9.43, 160.0], USA, JAP)
make("jungle-buna-1942", "The track to Buna", "November 1942", "Buna", "forest", "jungle", [-8.66, 148.4], USA, JAP)
make("rice-changsha-1941", "The paddies before Changsha", "September 1941", "Changsha", "hills", "", [28.2, 112.97], JAP, CHN)
PY
```
The ticket keys `look` and `latLon` are the ones live.ts reads (above). The rice ticket names no look, so the climate and
the rice word decide (Battle/LandScape.cpp:213-221). If Changsha's climate box is not "monsoon", no paddies come with rice
ON. Then try `[37.57, 126.98]` (Seoul, the Korea and Japan box at :220) and say so. The sample's forces are Normandy's
corps relabelled: the looks are what is judged here, not the order of battle.

### E2. The land runs (each OFF against ON, same seed)

```bash
TRIAL="$(cat "$W/trial-words.txt")"
land() { # land <run-name> <ticket> <words...>
  local n="$1" t="$2"; shift 2; mkdir -p "$W/shots/E-$n/"
  ( cd "$P" && caffeinate -dimsu "$E" "$P/TheaterCommand.uproject" -game -windowed -TheaterWindow=1441x878 -nosound \
      -TheaterLandTicket="$W/tickets/$t.json" -TheaterLandSide=att -TheaterLandSeed=11 \
      -TheaterLandScript="$W/shots/E-$n/" -TheaterSpeedLog -abslog="$W/logs/E-$n.log" "$@" )
}
# the island field
land isl-base      island-guadalcanal-1942 -TheaterLandNoIsland -TheaterLandNoJapan
land isl-island    island-guadalcanal-1942 -TheaterLandRuleIsland -TheaterLandNoJapan
land isl-japan     island-guadalcanal-1942 -TheaterLandRuleIsland -TheaterLandRuleJapan
land isl-kunai     island-guadalcanal-1942 -TheaterLandRuleIsland -TheaterLandNoJapan "-TheaterLandTrial=$TRIAL,kunai"
land isl-sand      island-guadalcanal-1942 -TheaterLandRuleIsland -TheaterLandNoJapan "-TheaterLandTrial=$TRIAL,islandsand"
land isl-stop      island-guadalcanal-1942 -TheaterLandRuleIsland -TheaterLandNoJapan "-TheaterLandTrial=$TRIAL,islandstop"
# the jungle field
land jng-base      jungle-buna-1942 -TheaterLandNoIsland -TheaterLandNoJapan
land jng-island    jungle-buna-1942 -TheaterLandRuleIsland -TheaterLandNoJapan
land jng-japan     jungle-buna-1942 -TheaterLandRuleIsland -TheaterLandRuleJapan
land jng-kunai     jungle-buna-1942 -TheaterLandRuleIsland -TheaterLandNoJapan "-TheaterLandTrial=$TRIAL,kunai"
# rice country
land rice-off      rice-changsha-1941 -TheaterLandRuleIsland -TheaterLandNoJapan
land rice-on       rice-changsha-1941 -TheaterLandRuleIsland -TheaterLandNoJapan "-TheaterLandTrial=$TRIAL,rice"
land rice-japan    rice-changsha-1941 -TheaterLandRuleIsland -TheaterLandRuleJapan "-TheaterLandTrial=$TRIAL,rice"
grep -h "Speed: [0-9.]* s, \|Speed: the machine: heat\|Land battle (script): still" "$W"/logs/E-*.log > "$W/logs/E-summary.txt"
```
If `$TRIAL` is empty, drop the `$TRIAL,` from the words. Each run takes about 6 to 10 minutes, about 1.5 hours for all 13.
If time is short, run the island field first, then rice-off and rice-on. Warm the shaders once on any field before the
first timed run, and let the Mac cool between runs.

For every pair, use the same still from each run (the same `field-general-<step>.png`; the script makes the same choices
each time with the same seed). Must show to pass:

| Run (folder `$W/shots/E-<run>/`) | Against | Must show |
|---|---|---|
| isl-base | (the "before") | Normandy-like ground: the island row OFF draws the field at 49 N 0 E |
| isl-island | isl-base | Beach, reef and palms under a tropical sun |
| isl-japan | isl-island | The Japanese side in its own Type 97 tank and 75 mm gun, khaki broken with earth brown, not the generic light tank and a German howitzer |
| isl-kunai | isl-island | Kunai clumps with plumes; rate at 20, 40 and 60 s within 3 of isl-island and its worst second 45 or better (the AD's gate, Release2Ship.cpp:37) |
| isl-sand | isl-island | Warm coral sand, not snow-white, with a darker, wider wet band at the water |
| isl-stop | isl-island | The field a third of a stop darker: sunlit sand about L 185 to 200, the darkest tenth L 20 or more (Battle/LandScape.cpp:517-519) |
| jng-base / jng-island | each other | OFF Normandy; ON Papua's jungle with its clay ground (Battle/LandTropic.cpp:214) |
| jng-japan, jng-kunai | jng-island | As for the island field |
| rice-on | rice-off | Paddies behind their low banks; rice-off ordinary fields; both rates (no Mac field ever drew rice: Release2Ship.cpp:38) |

### E3. The Oahu (Pearl Harbor) and Midway air stages

The air battle recordings are `-TheaterAirBattle=<key>` with `-TheaterAirBattleShots=<folder>` (Battle/AirBattle.cpp:717
and :1044). Content/Data/AirBattles holds `oahu` and `midway-fleet` (there is no `midway` air recording). The stage alone
is `-TheaterStage=oahu|midway|midway-fleet` with `-TheaterStageShots=<folder>` (Battle/AirStage.cpp:2677 and :2821;
stages in Content/Data/Stages: oahu.json and midway.json). These scenes send the photographer home, so take_pictures.sh's
`-TheaterShots=` only keeps the run a picture run (Campaign/CampaignGameMode.cpp:192-201).

```bash
cd "$P"
caffeinate -dimsu Tools/take_pictures.sh "$W/shots/E-air-unused/" -TheaterSpeedLog -TheaterAirBattle=oahu -TheaterAirBattleShots="$W/shots/E-air-oahu/";          cp "$LOG" "$W/logs/E-air-oahu.log"
caffeinate -dimsu Tools/take_pictures.sh "$W/shots/E-air-unused/" -TheaterSpeedLog -TheaterAirBattle=midway-fleet -TheaterAirBattleShots="$W/shots/E-air-midway/"; cp "$LOG" "$W/logs/E-air-midway.log"
caffeinate -dimsu Tools/take_pictures.sh "$W/shots/E-air-unused/" -TheaterSpeedLog -TheaterStage=oahu -TheaterStageShots="$W/shots/E-stage-oahu/";               cp "$LOG" "$W/logs/E-stage-oahu.log"
caffeinate -dimsu Tools/take_pictures.sh "$W/shots/E-air-unused/" -TheaterSpeedLog -TheaterStage=midway -TheaterStageShots="$W/shots/E-stage-midway/";           cp "$LOG" "$W/logs/E-stage-midway.log"
grep -h "Air battle: .* pictures taken\|Stage test:\|Speed: [0-9.]* s, \|Speed: the machine: heat" "$W"/logs/E-air-*.log "$W"/logs/E-stage-*.log
```
| Pictures | Folder | Must show to pass |
|---|---|---|
| the oahu pictures | `$W/shots/E-air-oahu/` | Harbour, fleet and island under the raid; the ships' guns as strings of small red-orange dots, with no line across the screen (air-fix-1211 p2-gunfire Mac check 2); 38 to 45 frames a second in the Speed lines |
| the midway-fleet pictures | `$W/shots/E-air-midway/` | The Japanese carriers seen from far off, with no cream bar over the deck and a rising string of sparks (the same NOTES, check 4) |
| `oahu-*.png`, `midway-*.png` (Battle/AirStage.cpp:3077) | `$W/shots/E-stage-oahu/`, `$W/shots/E-stage-midway/` | The stage raised ("Stage test: <key>, N ships, M pictures"); island, reef and ships in place |

## F. After

1. **The JPEGs for the cloud** (PNG to JPEG with the Mac's own sips), one folder per group:
   ```bash
   jpg() { mkdir -p "$OUT/$2/"; find "$1" -name '*.png' | while read -r f; do sips -s format jpeg -s formatOptions 82 "$f" --out "$OUT/$2/$(basename "$(dirname "$f")")-$(basename "${f%.png}").jpg" >/dev/null; done; }
   jpg "$W/shots/A4-play-opening/" A-build; jpg "$W/shots/A9-first/" A-build
   for d in B1-row B2-opening-europe B3-picker B4; do jpg "$W/shots/$d/" B-door; done
   for d in C1-day C1-night C1-winter; do jpg "$W/shots/$d/" C-farside; done
   for d in "$W"/shots/C2-*/; do jpg "$d" C-fps; done
   jpg "$W/shots/D1-japan/" D-japan-war
   for d in "$W"/shots/E-isl-* "$W"/shots/E-jng-* "$W"/shots/E-rice-*; do jpg "$d/" E-land; done
   for d in E-air-oahu E-air-midway E-stage-oahu E-stage-midway; do jpg "$W/shots/$d/" E-air; done
   mkdir -p "$OUT/logs/" && cp "$W"/logs/*.txt "$OUT/logs/" && cp "$W/shots/D1-japan/steps.jsonl" "$OUT/logs/D1-steps.jsonl" && cp "$W/shots/B1-row/steps.jsonl" "$OUT/logs/B1-steps.jsonl" && cp "$W/shots/B3-picker/steps.jsonl" "$OUT/logs/B3-steps.jsonl"
   ```
   Also write `$OUT/NOTES.md`: the Play branch and its head (from `$W/play-branch.txt`), the merge result, the head built
   (`git -C "$G" rev-parse r2-pacific-door`), the three ship-list lines, each step above as PASS or FAIL with its line, every
   MISSING or ERROR from steps.jsonl, every `Timing: MIDDLE`, endMonth and heat line, and what was done by hand.
2. **Leave Play as it was**, unless the owner said otherwise:
   ```bash
   cd "$G" && git checkout -- . && git checkout "$PLAY"
   rsync -a --delete "$W/backup/binaries-$PLAY/" "$P/Binaries/"
   rsync -a --delete "$W/backup/saved-campaign/" "$P/Saved/Campaign/"
   git rev-parse HEAD   # must equal $PLAYHEAD; git status --short must match play-status-before.txt
   ```
   The picture runs wrote `Saved/Campaign/campaign-pictures*.json` and `Saves-pictures`. The last rsync takes those away
   too, back to the folder as it was in A5. Keep the local branch r2-pacific-door: the cloud may want it.
   The Play icon runs `Tools/build.sh` at every launch. Because the checkout touched the sources, his next double-click
   may recompile for some minutes even with the old Binaries back. If there is time, run `Tools/build.sh` once now on
   `$PLAY` (about 16 minutes), so his next start is quick.
3. **Saved/Config** was put back in B4.9. Do it again here if any run after B4 changed it:
   `rsync -a --delete "$W/backup/saved-config/" "$P/Saved/Config/"`.
4. **Release the lock:** `rmdir ~/TC-mac-work/joblock` (or let the trap do it when the shell ends).

## What the cloud could not settle (read before the run)

- The door's C++ has never been through clang (the front door NOTES say STILL NOT COMPILED). A8 may be its first compile.
- `press Japan` (B3) and `press DECLARE WAR` (D) rely on button words that were inferred from the code, not seen on screen.
- `OFF#n` for the map row (B1) depends on the order the `Options page:` line shows.
- The headings for "looking west/east" (C1 row 15), the zoom for the art director's "near", and the map-unit points over
  180 and mid-ocean were not worked out.
- The rice ticket's climate at Changsha is not checked: E1 gives Seoul as the fallback.
- No launch word starts a war already under way, and no saved war of Japan at war with America is known. D gets there by
  the player's own declaration.

## Sources read

Code at b519bae2: the files named above. Notes: joins/42h725-front-door-onto-r2-head-1125k-NOTES.md (Mac check steps 1-19
and the words the player reads), art-director/pacific-3d/pictures-list.md, pacific-japan/battles-3d-findings-1125.md,
r2-assembly/RUN-SHEET.md (the shape of earlier Mac passes), air-fix-1211/BRIEF-COMMON.md and the Mac check list in
air-fix-1211/p2-gunfire/NOTES.md.
