# The Pacific Mac run, second turn (written 16 December 2026, brought up to date 23 December)

**For the update of 23 December 2026 the Mac's list is `TONIGHT.md` beside this page** (one launch of 72 steps in
`pacific-tonight.steps.txt`, then January's snow and the island's sand; no build of its own). This page is kept for the
background of each piece; its build, branch and install steps are not for that evening.

For a Mac turn **after** the first run of 15 December has sent its closing report and released the lock. The names
and commands are the sheet's (`MAC-RUN-PACIFIC.md` section 0); the mend limits and what becomes of Play are
`READ-FIRST.md`'s. Where this page differs from either, this page wins for this turn. Nothing here was compiled or
run on a Mac. Use a work folder of its own:

```bash
W="$HOME/TC-mac-work/pacific-turn2"; OUT="$HOME/Claude Game/pacific-turn2"
mkdir -p "$W/logs/" "$W/shots/" "$W/steps/" "$W/backup/" "$OUT/"
```

**No picture, log or report goes through GitHub.** The repository is public. Everything comes back as JPEGs and notes
in `$OUT`, which the thread reads from the approved folder. Compile mends come back the same way, as patches in
`$OUT/patches/`; nothing is pushed from the Mac.

This page waits for two things: the owner's own yes for the Pacific's rebuild, on a day he picks, and the head to
build, which the Pacific thread sends after it has joined Play (as the big update of 23 December leaves it) in the cloud.

**Two things about the step files.** Where armies stand without orders the map first says "ARMIES WAIT, without
orders. ENTER again ends the month": write the `end-month` line twice in a row there, and read in the log that one month
passed and not two. And a saved war stops showing its scene when a rule far from the scene changes: every save below
was opened in the cloud on the tree of 23 December 2026 (that day's big update and this branch); opened on any later
tree, they are read again in the cloud first and the words below brought up to date.

## What the branch gained since the first run was built

The first run built `r2-pacific-door` from the branch as it stood before these three joined it:

1. **The release 2 rules line, joined.** Nine C++ files both lines changed (`CampaignAircraft.cpp`, `CampaignHUD.cpp`,
   `CampaignMapActor.cpp` and `.h`, `CampaignMiniatures.cpp`, `CampaignPlayerController.cpp` (the one joined by hand),
   `CampaignSession.cpp`, `CampaignVehicles.cpp`, `CampaignView.h`); new files `CampaignSeasonTurn.cpp`,
   `SeasonTurn.cpp`, `SeasonTurn.h`, `FleetBerths.h`; and two commits that say NOT COMPILED in their own message
   (China's rifle store on the arsenal card, the OPTIONS row `fromwaitrule`).
2. **Peace by asking** (rule `parley`, ship row ON since 22 December, Brian's choice): `Release2Ship.cpp` row, `CampaignPlayerController.cpp` OPTIONS
   row `parleyrule` and both id lists, `CampaignSession.cpp` (`parley`), `CampaignView.h` (`bParley`).
3. **Pacific landings by your own ships** (rule `shorefree`, ship row ON since 22 December, Brian's choice): the same four places (`shorefreerule`,
   `shoreFree`, `bShoreFree`).

4. **Japan's war plans differ from war to war** (rule `roads`, added 16 December; ship row ON since 23 December, Brian's ask of 16 December): the same four
   places (`roadsrule`, `roads`, `bRoads`), and rule code in `src/campaign/roads.ts`.

5. **Japan's landing forces gather by cause** (22 December; rules only, inside the rule `roads`): the computer's
   Japan can strike in any month, no longer only from November 1941.
6. **THE SOUTHERN ARMY** (22 December; rules only but for the words of the Options row, `CampaignPlayerController.cpp`):
   a player's Japan with `roads` on has a room of that name, and its landing forces come on his order.
7. **January's snow beyond Europe** (22 December): `CampaignMapActor.cpp` `MakeSnowMasksBeyond` and `LaySnowBeyond`,
   `Campaign/SnowLine.h`; and log lines for the grey far side and the white island.
8. **Ships in harbour** (rule `berths`, ship row ON since 23 December by Brian's pick, added 22 December): the same four places (`berthsrule`,
   `berths`, `bBerths`), and rule code in `src/campaign/berths.ts` and `berthsea.ts`.
9. **A wider call-up** (rule `wider`, ship row ON since 23 December by Brian's pick, added 22 December): the same four
   places (`widerrule`, `widerCall`, `bWiderCall`), and rule code in `src/campaign/wider.ts`.

10. **Fight on from the colonies** (rule `exile`, ship row ON since 23 December by Brian's pick, added 22 December): the same four places (`exilerule`,
    `exile`, `bExile`), and rule code in `src/campaign/exile.ts`.

11. **Taken ground must be held** (rule `takenheld`, ship row ON since 22 December, Brian's choice): the same four
    places (`takenheldrule`, `takenHeld`, `bTakenHeld`), and rule code in `src/campaign/takenheld.ts`. Beside it, with
    no C++: how far an army is fed inside China (`data/campaign/cutoff.json`).

12. **The eight rows' headings in OPTIONS** (23 December): lines in `Campaign/CampaignOptionShelves.h`, a header only.

**A cloud test build compiled items 1 to 7** joined to Play as it stood on 22 December before that evening's update
(156 files, one error, mended since; it cannot see code inside `#if PLATFORM_MAC`, nor whether the game runs). Items 8
to 11 and the join with the newer Play are checked the same way before this turn; the Pacific thread says so with the head.

Play has moved several times since this page was first written. Build on whatever Play is when the lock comes to
you, and only the head the Pacific thread names: it says which of the computer-opponent thread's commits are in it.

## T1. Build

Do the sheet's A1 to A5 afresh in the new `$W` (the lock, nobody playing, which branch is Play, its Binaries and the
owner's Saved folders backed up). Name the Play folder by its full path in every step. Then:

```bash
cd "$G" && git fetch origin claude/project-thread-2id1ft
git checkout -B r2-pacific-door-2 "$PLAY" && git merge --no-edit FETCH_HEAD 2>&1 | tee "$W/logs/T1-merge.txt"
cd "$P" && Tools/build_rules.sh 2>&1 | tee "$W/logs/T1-rules.txt"
caffeinate -dimsu Tools/build.sh 2>&1 | tee "$W/logs/T1-build.txt"
```

A conflict in `Content/Rules/campaign-rules.js` only: take theirs, as the sheet's A6 says. Any other conflict: abort,
go back to `$PLAY`, report the files, release the lock, stop. The first run's compile mend is in the branch. A
failed build is mended under READ-FIRST's limits (only
what the compiler asks for, one small commit a mend, four failed builds at most, every mend saved with
`git format-patch -o "$OUT/patches/"`).

**Pass:** the build ends `Built:` with no errors and no warnings from our own files.

## T2. Europe is unharmed (READ-FIRST's D0, again on this build)

`start GER 1939-09 seed 1`, three `end-month`, on the default map. Pass: every step DOES, no ERROR.

## T3. The eight new OPTIONS rows

Since the update of 23 December OPTIONS stands under headings: bars with one open, and only that heading's rows on the
page. A row's title is not a button and `scroll-to` never reached one; a step presses the heading's bar instead (its
words exactly), then `press MORE` where the row stands far down. The page opens on THIS WAR.

One step run on the opening screen, as the sheet's B1, with `-TheaterWorld -TheaterFar`: `press OPTIONS`, then
`press THIS WAR`, `press ARMIES`, `press THE SEA`, `press COMPUTER COUNTRIES`, a still after each (and after `press MORE`
where the row is not yet in view). Keep the log line `Options page: N rows: ...`: it names every row, whatever is open.

| Row id | Title | Heading | Ships |
|---|---|---|---|
| `parleyrule` | Peace by asking | THIS WAR | shows in a normal run too, ON |
| `exilerule` | Fight on from the colonies | THIS WAR | shows in a normal run too, ON (since 23 December) |
| `fromwaitrule` | Arrivals wait while their corps are at the front | ARMIES | shows in a normal run too (it has no ship row), OFF |
| `takenheldrule` | Taken ground must be held | ARMIES | shows in a normal run too, ON |
| `widerrule` | A wider call-up | ARMIES | shows in a normal run too, ON (since 23 December) |
| `shorefreerule` | Pacific landings by your own ships | THE SEA | shows in a normal run too, ON |
| `berthsrule` | Ships in harbour | THE SEA | shows in a normal run too, ON (since 23 December) |
| `roadsrule` | Japan's war plans differ from war to war | COMPUTER COUNTRIES | shows in a normal run too, ON (since 23 December) |

With THIS WAR open press `parleyrule` off and on once (`ON#n` then `OFF#n`, n counted among the buttons of the open
heading). Pass: the eight rows stand under their headings with their words whole, no bar reads OTHER RULES, and the
press turns the row off and on. Then one run with `-TheaterR2RowsAsShipped`: the rows marked hidden must **not** be on
the page, and the three marked ON must be there and read ON. If the Pacific thread's note with the head says a row now
ships ON, that row must be there and read ON in both runs.

## T4. PEACE TALKS, seated as Japan

The saved war `saves/jap-1939-10-peace-on.json.gz` beside this page is Japan in October 1939 on the whole world,
history dial at stop 3, with Peace by asking already on (made in the cloud by the rules' own save).

```bash
gunzip -kc "$P/Tools/pacific_run/saves/jap-1939-10-peace-on.json.gz" > "$W/steps/jap-peace.json"
printf 'load\tjap-peace.json\tdoes\nopen-page\tpeace\tdoes\npress\tASK FOR PEACE\tdoes\nopen-page\tpowers\tdoes\n' > "$W/steps/t4-peace.steps.txt"
cd "$P" && caffeinate -dimsu Tools/take_pictures.sh "$W/shots/T4-peace/" -TheaterWorld -TheaterFar -TheaterSteps="$W/steps/t4-peace.steps.txt"
cp "$LOG" "$W/logs/T4.log"
```

| Picture | Must show to pass |
|---|---|
| step-002 | The room PEACE TALKS, headline "Nobody you are fighting will talk yet.", one row for China under AT WAR WITH YOU: six lines (the label, by sea "Yes", by land "Not yet" and how strong it is where the armies meet, ground "Not yet. You are 5 short." and the places that count most, "0 of 6 months.", "China will not talk yet."), a bar, the button ASK FOR PEACE. Nothing cut off, nothing over another line. |
| step-003 | After the press: China's refusal shown as the act's note, saying why. |
| step-004 | The foreign office: China's row ends with the peace line "(0 of 6 months)". |

If the save does not open ("no saved game could be opened from that file"), say so with the log's lines around it,
and make the war by hand instead: `start JAP 1939-09 seed 7`, the OPTIONS row `parleyrule` pressed on, one
`end-month`.

## T4b. A peace that was earned, seated as Japan (short, three pictures; the best one for Brian)

`saves/jap-1941-02-china-offers-peace.json.gz` is Japan in February 1941, played there from September 1939 in the
cloud (whole world, stop 3, seed 23): Chungking has fallen, China's army is broken, and China has just offered peace.

```bash
gunzip -kc "$P/Tools/pacific_run/saves/jap-1941-02-china-offers-peace.json.gz" > "$W/steps/jap-offer.json"
printf 'load\tjap-offer.json\tdoes\nopen-page\tpeace\tdoes\npress\tACCEPT\tdoes\nend-month\t\tdoes\n' > "$W/steps/t4b-offer.steps.txt"
cd "$P" && caffeinate -dimsu Tools/take_pictures.sh "$W/shots/T4b-offer/" -TheaterWorld -TheaterFar -TheaterSpeedLog -TheaterSteps="$W/steps/t4b-offer.steps.txt"
cp "$LOG" "$W/logs/T4b.log"
```

Pass: under END THE MONTH the to-do row CHINA OFFERS PEACE; the room's headline "China has offered you peace. The offer
stands while all three hold.", three conditions at "Yes", "6 of 6 months.", "You would keep Nanking, Shanghai, Canton and
96 more.", the button ACCEPT; after the press "Japan makes peace with China and keeps Nanking, Shanghai, Canton and 96
more.", and the room shows the truce, 24 of 24 months. The month then ends with no ERROR and no fighting in China.

## T4c. Two places with no troops near, seated as Japan (short, two pictures)

`saves/jap-1940-09-two-places-bare.json.gz` is Japan in September 1940 with Taken ground must be held already on. Foochow and Wenchow have stood two months with none of its troops in them or next door.

```bash
gunzip -kc "$P/Tools/pacific_run/saves/jap-1940-09-two-places-bare.json.gz" > "$W/steps/jap-bare.json"
printf 'load\tjap-bare.json\tdoes\npress\t2 PLACES HAVE NO TROOPS NEAR\tdoes\nend-month\t\tdoes\nopen-page\tnews\tdoes\n' > "$W/steps/t4c-bare.steps.txt"
cd "$P" && caffeinate -dimsu Tools/take_pictures.sh "$W/shots/T4c-bare/" -TheaterWorld -TheaterFar -TheaterSteps="$W/steps/t4c-bare.steps.txt"
cp "$LOG" "$W/logs/T4c.log"
```

Pass: the to-do row 2 PLACES HAVE NO TROOPS NEAR in red; pressed, the camera goes to Foochow and its page says how long
it has; after the month the news reads "Chinese guerrillas take back Foochow and Wenchow: none of your troops had stood
there or next door for three months." and both are in China's colour on the map.

## T5. A landing with the landings switch on, seated as America

`saves/usa-1942-03-landings-on.json.gz` is America in March 1942 (whole world, stop 3, seed 48), at war with Japan
after the raid on Pearl Harbor, with Pacific landings by your own ships already on. The 24th Infantry Division
stands at Pearl Harbor.

```bash
gunzip -kc "$P/Tools/pacific_run/saves/usa-1942-03-landings-on.json.gz" > "$W/steps/usa-landings.json"
printf 'load\tusa-landings.json\tdoes\nselect-unit\t24th Infantry Division\tdoes\norder-province\tWake\tcard\n' > "$W/steps/t5-landing.steps.txt"
cd "$P" && caffeinate -dimsu Tools/take_pictures.sh "$W/shots/T5-landing/" -TheaterWorld -TheaterFar -TheaterSpeedLog -TheaterSteps="$W/steps/t5-landing.steps.txt"
cp "$LOG" "$W/logs/T5.log"
```

Pass: step 3 opens the landing's card for Wake (the crossing, what is known of the defenders, the odds) and does
**not** say "There are no landing ships in these waters for American troops yet." Read the card's buttons from the
step's `words`, add a fourth step that presses the one that orders the landing, add one `end-month`, and keep the
stills of the battle's report. In the cloud this landing took Wake (23 December 2026, on the game of 22 December and
on Saturday's rehearsal). Luck decides land battles as often as it did in reality since 22 December, so the same landing
on another war's dice is thrown back about 5 times in 16: a defeat here is a picture to keep, not a fault. Report the
month end's time and the heat word.

Then the same three steps on the same save with the row `shorefreerule` pressed OFF first (or on
`usa-landings.json` with the text `"shorefree":1,` taken out of a copy): the card must refuse with the June 1942
sentence. That is the before picture.

## T5b. Japan's blow in the news, seated as America

`saves/usa-1942-02-before-japans-blow.json.gz` is America in February 1942 (whole world, stop 3, seed 29), at
peace, with Japan's war plans already on. In the cloud the next month's news read: "Japan declares war on the
United States. Japan has chosen to strike America first: its blow falls on the American fleet and the American islands
of the Pacific ..."

```bash
gunzip -kc "$P/Tools/pacific_run/saves/usa-1942-02-before-japans-blow.json.gz" > "$W/steps/usa-before-blow.json"
printf 'load\tusa-before-blow.json\tdoes\nend-month\t\tdoes\nopen-page\tnews\tdoes\n' > "$W/steps/t5b-blow.steps.txt"
cd "$P" && caffeinate -dimsu Tools/take_pictures.sh "$W/shots/T5b-blow/" -TheaterWorld -TheaterFar -TheaterSpeedLog -TheaterSteps="$W/steps/t5b-blow.steps.txt"
cp "$LOG" "$W/logs/T5b.log"
```

Pass: the month ends with no ERROR, and the month's report or the news page carries the sentence that names the
road Japan took and why, whole and readable. Keep the still that shows it best and the month end's time.

## T5c. THE SOUTHERN ARMY, seated as Japan

Two saves, both Japan on the whole world, stop 3, seed 17, with Japan's war plans on:
`saves/jap-1939-10-southern-army.json.gz` (October 1939, nothing ordered) and
`saves/jap-1940-03-southern-army-gathered.json.gz` (March 1940, the forces gathered at Hainan, Formosa, Okinawa,
Palau, Chichi Jima and Kwajalein).

```bash
gunzip -kc "$P/Tools/pacific_run/saves/jap-1939-10-southern-army.json.gz" > "$W/steps/jap-south.json"
gunzip -kc "$P/Tools/pacific_run/saves/jap-1940-03-southern-army-gathered.json.gz" > "$W/steps/jap-south-gathered.json"
printf 'load\tjap-south.json\tdoes\nopen-page\tsouth\tdoes\npress\tGATHER THE SOUTHERN ARMY\tdoes\nend-month\t\tdoes\nopen-page\tsouth\tdoes\nload\tjap-south-gathered.json\tdoes\nopen-page\tsouth\tdoes\n' > "$W/steps/t5c-south.steps.txt"
cd "$P" && caffeinate -dimsu Tools/take_pictures.sh "$W/shots/T5c-south/" -TheaterWorld -TheaterFar -TheaterSpeedLog -TheaterSteps="$W/steps/t5c-south.steps.txt"
cp "$LOG" "$W/logs/T5c.log"
```

| Picture | Must show to pass |
|---|---|
| step-002 | The room THE SOUTHERN ARMY: "Still to gather: 24 forces", the button GATHER THE SOUTHERN ARMY, the ships' bar about a third full, and the forces in groups (Malaya and Borneo, the Philippines, Guam and Wake, To follow them), each group with CALL THESE FIRST. Nothing cut off, and the last group can be scrolled to. |
| step-003 | The order's note: "The order is given. The first forces and ships come together as next month opens." |
| step-005 | "The southern army is gathering.", the first forces said to be formed. |
| step-007 | "The southern army is gathered.", the ships' bar full, the button STOP, SHIPS BACK TO TRADE. |

Then one picture run of the map on the second save with `-TheaterLook=Hainan:0.15;Palau:0.15;Formosa:0.15`, to see the
gathered forces standing at their ports.

## T5c2. A raid on Pearl Harbor that does not find the carriers, seated as America

`saves/usa-1941-11-before-pearl-harbor.json.gz` is America in November 1941 (whole world, stop 3, seed 5), at peace,
with Japan's war plans and Ships in harbour already on. In the cloud the next month's news read: "The Mobile Fleet's
strike wing and carrier fighters raid Pearl Harbor without warning. Six battleships, 2 cruisers and 5 destroyers of
the Pacific Fleet are sunk at anchor. 9 aircraft lost, 4 American fighters shot down." and "The Pacific Carrier Fleet
was at sea when Pearl Harbor was raided, off Midway. The raid did not find it."

```bash
gunzip -kc "$P/Tools/pacific_run/saves/usa-1941-11-before-pearl-harbor.json.gz" > "$W/steps/usa-pearl.json"
printf 'load\tusa-pearl.json\tdoes\nend-month\t\tdoes\nopen-page\tnews\tdoes\n' > "$W/steps/t5c2-pearl.steps.txt"
cd "$P" && caffeinate -dimsu Tools/take_pictures.sh "$W/shots/T5c2-pearl/" -TheaterWorld -TheaterFar -TheaterSpeedLog -TheaterSteps="$W/steps/t5c2-pearl.steps.txt"
cp "$LOG" "$W/logs/T5c2.log"
```

Pass: the month ends with no ERROR and both sentences can be read whole, in the month's report or on the news page.
A second picture of the map at Pearl Harbor (`-TheaterLook=Pearl Harbor:0.15` on the save made after the month, if the
step player offers one) is worth having: the battleship row thinner than before, and no carrier in the harbour.

## T5c3. China is told it may join the Allies, seated as China (short, two pictures)

`saves/chn-1942-03-alone.json.gz` is China in March 1942 (whole world, stop 3, seed 5), at war with Japan beside nobody
while Britain and the United States fight Japan too. The first month's end brings the news and a row in the to-do list
(src/campaign/commoncause.ts); pressing the row opens DIPLOMACY, which is the one new line of C++ here (PressToDo).

```bash
gunzip -kc "$P/Tools/pacific_run/saves/chn-1942-03-alone.json.gz" > "$W/steps/chn-alone.json"
printf 'load\tchn-alone.json\tdoes\nend-month\t\tdoes\npress\tTHE ALLIES WOULD TAKE YOU IN\tdoes\n' > "$W/steps/t5c3-china.steps.txt"
cd "$P" && caffeinate -dimsu Tools/take_pictures.sh "$W/shots/T5c3-china/" -TheaterWorld -TheaterFar -TheaterSpeedLog -TheaterSteps="$W/steps/t5c3-china.steps.txt"
cp "$LOG" "$W/logs/T5c3.log"
```

Pass: the row reads whole under END THE MONTH, and the press opens DIPLOMACY with YOUR COUNTRY'S PATH saying "Britain
and the United States are at war with Japan, as you are."

## T5c4. A wider call-up, seated as Manchukuo (short, three pictures)

`saves/man-1939-09-wider.json.gz` is Manchukuo in September 1939 (whole world, stop 3, seed 7) with the switch
already on. Its reserve holds 14,190 men, too few for any division.

```bash
gunzip -kc "$P/Tools/pacific_run/saves/man-1939-09-wider.json.gz" > "$W/steps/man-wider.json"
printf 'load\tman-wider.json\tdoes\nopen-page\tmen\tdoes\npress\tCALL UP MORE\tdoes\npress\tCALL UP MORE\tdoes\n' > "$W/steps/t5c4-wider.steps.txt"
cd "$P" && caffeinate -dimsu Tools/take_pictures.sh "$W/shots/T5c4-wider/" -TheaterWorld -TheaterFar -TheaterSteps="$W/steps/t5c4-wider.steps.txt"
cp "$LOG" "$W/logs/T5c4.log"
```

Pass: THE RESERVE OF MEN shows the row "A wider call-up" with its two sentences whole and the button CALL UP MORE; the
first press only asks (what it brings and costs, "Press it again to call them up."); after the second the headline
reads 44,190 men in reserve and the button is dark, with "The last call is still being gathered in. The next can go
out in December 1939."

## T5c5. The government sails for Batavia, seated as the Netherlands (short, three pictures)

`saves/ned-1940-05-exile-on.json.gz` is the Netherlands in May 1940 (whole world, stop 3, seed 23) with the switch
already on and German troops a march from Amsterdam. In the cloud the month's end took it, and the month card's first red band read
"The Netherlands is lost, but the war is not", with the government at Batavia and twelve corps still in the Indies.

```bash
gunzip -kc "$P/Tools/pacific_run/saves/ned-1940-05-exile-on.json.gz" > "$W/steps/ned-exile.json"
printf 'load\tned-exile.json\tdoes\nend-month\t\tdoes\nopen-page\tnews\tdoes\nopen-page\tmen\tdoes\n' > "$W/steps/t5c5-exile.steps.txt"
cd "$P" && caffeinate -dimsu Tools/take_pictures.sh "$W/shots/T5c5-exile/" -TheaterWorld -TheaterFar -TheaterSpeedLog -TheaterSteps="$W/steps/t5c5-exile.steps.txt"
cp "$LOG" "$W/logs/T5c5.log"
```

Pass: the campaign goes on (June 1940, no end screen), the band and its two sentences read whole, and the crown or star
that marks the capital stands at Batavia on the map. Note where the camera is as the month opens: over the Indies is
right, over Holland is a fault to report, not to mend.

## T5d. January beyond Europe

READ-FIRST's C3 again on this build: `-TheaterSeason=5` with
`-TheaterLook=Sapporo:0.45;Hsinking:0.45;Tokyo:0.45;Shanghai:0.45;Manila:0.45;Sydney:0.45;Szepingkai:0.15`. Pass: snow lies
in Hokkaido and Manchuria and nowhere else in the list; the vehicles at Szepingkai are whitewashed. Keep the log's
"Snow beyond Europe:" line and the "the ground:" line under each picture, and one map speed reading at Hsinking with
the heat word, since the snow is a new texture layer.

## T5e. The island's sand, with and without the battlefield grime

TUESDAY-PICTURES.md's section 2 (the ticket `island-guadalcanal-1942`, 1441x878, no `-TheaterShots=`) on this build. The
trees thread's row `gritty` (23 December; the owner decides on it for 26 December) dirties the island too: by its own
measure the sand comes out at about 0.64 of its brightness, jungle 0.72, rice 0.75. `islandstop` takes a third of a stop
off the whole picture on top. So take the trial words from the log first and look whether `gritty` is among them:

- `gritty` there: two runs, `$TRIAL,islandsand` and `$TRIAL,islandsand,islandstop`. Expected: the first is the keeper, and
  `islandstop` stays OFF in the list. Sand or jungle still too dark in the first: say so in the notes, the trees thread
  offered to lighten the island.
- `gritty` not there: one run, `$TRIAL,islandsand,islandstop`, as before.

Wanted either way: warm sand, neither white nor brown mud; men and tanks plain from the general's height; an average
frame rate within 3 of the last island run's 48.5. The keeper's words are what `island` goes ON with.

## T6. The join's looks (only if the owner is not waiting for his Mac)

From the join's notes: the map with `-TheaterSet=tc.Map.SeasonTurn=1` and with `-TheaterSet=tc.Map.FleetBerths=1`
(one word, comma-separated if both); British, Canadian and Latvian units and RAF aircraft on the map; the arsenal
card with China seated on the whole world (the rifle store's lines); a raid card on a town with its guns line
("Level 2 guns ring Essen").

## After

JPEGs to `$OUT` by group (the sheet's F1 `jpg` function: `T3-options`, `T4-peace`, `T5-landing`, `T5b-blow`, `T5c-south`, `T5c2-pearl`, `T5c3-china`, `T5c4-wider`, `T5c5-exile`, `T5d-january`, `T5e-island`, `T6-looks`),
`$OUT/NOTES.md` with each step as PASS or FAIL and its line, the build rounds and mends, the month-end times and
the heat word. Install `r2-pacific-door-2` as Play only if the build is clean, T2 passes and T3's as-shipped run
shows OPTIONS as the owner saw it before plus the one row `fromwaitrule`; otherwise put Play back as the sheet's F2
says. Put the owner's Saved folders back, release the lock, and report. If the owner starts his game at any time,
stop at the end of the current step, put Play back and report.
