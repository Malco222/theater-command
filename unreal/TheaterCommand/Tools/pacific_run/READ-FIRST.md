# The Pacific Mac run of 15 December 2026: read this first

The full sheet is `MAC-RUN-PACIFIC.md` beside this file. It was written before four more pieces of work were joined to
the branch, so where this page and the sheet differ, this page wins. Use the sheet's section 0 (names) and its commands.

## What the branch now holds (origin/claude/project-thread-2id1ft)

The Play line, plus: the front door (OPTIONS row "The map: the whole world", Japan on the picker, a save per map);
America's patience (America enters the war by events on the map, row `roused`); the rules mends from a play of Japan
(weather by place, true words, refusals that say why, Asian armies' looks); the door's mends (the ship list's `far` row
is the one default switch, test runs never read the player's map choice, the snow line and the seasons on the far side);
and the air raid's ground by climate. **None of the C++ has ever been compiled.** Files to expect errors in first:
Campaign/CampaignMapData.cpp and .h, CampaignGameMode.cpp, CampaignPlayerController.cpp, CampaignSession.cpp,
CampaignHUD.cpp, CampaignEnvironment.cpp, CampaignMapActor.cpp, Campaign/SnowLine.h, CampaignView.h, Release2Ship.cpp,
Battle/AirLandClimate.cpp and .h, Battle/WorldClimate.h, Battle/AirLand.cpp, Battle/AirBattle.cpp, Battle/LandScape.cpp,
Battle/LandBattle.cpp, Battle/LandMen.cpp.

## If the build fails (this replaces the sheet's A8 "put Play back and stop")

Mend it on the Mac, with these limits:
- Only what the compiler asks for: a shadowed name renamed, a missing include, an unused variable, a sign compare, a
  const, a wrong signature against today's header. No change to what the code does. If an error needs a real decision,
  stop.
- One small commit per mend on `r2-pacific-door`, with a plain message. Then `Tools/build.sh` again.
- At most four failed builds. After the fourth, put Play back as the sheet's A8 says, release the lock and report.
- Save every mend for the cloud: `git format-patch -o "$OUT/patches/" origin/claude/project-thread-2id1ft..HEAD -- unreal/TheaterCommand/Source`
  (FETCH_HEAD if that ref is not set), and list them in NOTES.md.
- The build must end with no errors and no warnings from our own files.

## Changes to the sheet's steps

- **A9 and B.** The ship list's log should name `far` as OFF with its new note, and `roused` as the branch ships it.
  A step run, a picture run and a kept-options run no longer read or write `Saved/Campaign/chart.json` at all, so B1
  shows the row's press for that run only (as the sheet expects) and B4 (by hand) is the only way to see the kept choice.
- **OPTIONS rows that ship OFF can still be pressed in a test run.** A step run shows every row (unless
  `-TheaterR2RowsAsShipped`). Find a row in the log line `Options page: N rows: id "title" STATE | ...` and press its
  button as `ON#n` or `OFF#n` by counting. This is how to turn on `carrierstrike` (id `carrierstrikerule`) or
  America's patience (id `rousedrule`) for one run if it ships OFF.
- **D1 (a war as Japan).** Add after the six months: open the foreign office or diplomacy screen by its button (read the
  buttons from the step's `words`; the `open-page` verb may serve) and keep a still. With America's patience on, its
  opening sentence carries "America's patience: N of 100 used up". If two tries do not find it, skip it and say so.
- **New D2 (Pearl Harbor can be struck).** A second step run as Japan, seed 7, with `carrierstrike` and America's
  patience both on: end 16 months, then look for the headline "ordered to stay at Pearl Harbor" in the news (grep the
  log and steps.jsonl), declare war on the United States as in D1, open the Mobile Fleet's page (select the fleet at
  Kure) and keep a still of its section ENEMY HARBOURS TO STRIKE. Pass: Pearl Harbor is listed once the fleet is there.
  Report the 16 month-end times. If the fleet's page cannot be opened by a step, say what the steps saw.
- **New D0 (Europe is unharmed).** `start GER 1939-09 seed 1`, three `end-month`, on the default map (no -TheaterFar).
  Pass: every step DOES, no ERROR, and the map is Europe and the Americas.
- **E.** As the sheet. The land rows `japan` and `island` and the trial words stay OFF in the build and are forced by
  their launch words.
- **New E4 (the air raid's ground by climate).** `-TheaterAirBattle=bremen-b17 -TheaterAirBattleShots=<dir>` six times:
  plain, then with one of `-TheaterAirGroundAt=1.29,103.85` (Singapore), `29.56,106.55` (Chungking), `-12.46,130.84`
  (Darwin), `35.68,139.69` (Tokyo), `16.84,96.17` (Rangoon). Keep the first and the middle picture of each and the log
  line with "is painted as". The plain run must look exactly as Play's Bremen does.
- **New C3 (winter and the south).** One picture run on the whole world with `-TheaterSeason=5` (January) and
  `-TheaterLook=Sapporo:0.45;Hsinking:0.45;Tokyo:0.45;Shanghai:0.45;Manila:0.45;Midway:1.0;Pearl Harbor:1.0;Sydney:0.45;Port Moresby:0.45`.
  Pass: snow and whitewashed armies in Hokkaido and Manchuria only; none at Tokyo, Shanghai, Manila, Midway, Oahu,
  Sydney or Port Moresby; the southern places in summer light. Use a province name from src/generated/world-whole.json
  where one of these is not on the chart.
  (Corrected 22 December: no army stands at Sapporo in September 1939, and only vehicles are whitewashed, never men. Look
  for the whitewash at `Szepingkai:0.15;Mutankiang:0.15;Mukden:0.15`, where Japan's tanks stand. The log says what was
  laid: "Snow beyond Europe:" and, under each picture, "the ground:".)

## Order, and when to stop

1. **First (about an hour):** A (build), D0, B1, B2, B3, C2 (the whole map and Tokyo only), D1.
2. **Second (about an hour and a half):** C1-day (one run), C3, D2, E1 and E2's island field (isl-base, isl-island,
   isl-japan) and rice-off and rice-on, E3's oahu recording, E4.
   (Corrected 22 December: isl-island alone has near-white coral ground, which is not a fault of the run. For the warm
   sand run `land isl-warm island-guadalcanal-1942 -TheaterLandRuleIsland -TheaterLandNoJapan
   "-TheaterLandTrial=$TRIAL,islandsand,islandstop"`. The beach and the reef lie outside the field, past its edges.)
3. **Third, only if the owner is not waiting for his Mac:** the rest of the sheet (B4 by hand, C1 night, the other E runs).

After each group copy the JPEGs to `$OUT` (the sheet's F1) and write or extend `$OUT/NOTES.md`, so a cut-off session
still leaves its pictures.

## What becomes of Play (this replaces the sheet's F2)

- **Install** `r2-pacific-door` as Play (leave the checkout on it with its built Binaries) if all of these hold: the
  build is clean; D0 passes; B2 shows the Europe opening as A4's "before" pictures do, apart from the one new line; D1
  runs with no ERROR. The whole world stays OFF by default, so the owner's game opens on Europe as before and he
  switches the map in OPTIONS. Keep `$W/backup/binaries-$PLAY/` and say in NOTES.md that Play is now r2-pacific-door at
  its head, built on which Play branch.
- **Otherwise put Play back** exactly as the sheet's F2 says, and run `Tools/build.sh` once on the old branch so his
  next start is quick.
- Either way put the owner's `Saved/Campaign/` and `Saved/Config/` back from the A5 backup, release the lock, and end
  with the short report: installed or not, build rounds and mends, each group's passes and failures, the month-end
  times and frame rates with the heat word, and where the pictures are.
- If the owner starts his game at any time, stop at the end of the current step, put Play back and report.
