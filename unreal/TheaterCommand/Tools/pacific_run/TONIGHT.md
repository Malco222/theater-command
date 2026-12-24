# The Pacific in the update of 23 December 2026: the Mac's list

For the Mac update manager's one build of tonight (8 PM Boston). **This page has no build, branch, lock or install step
of its own**: it runs on tonight's build, in the manager's order and under its house rules (personal MacBook Air only,
charger in, lid open, the owner's own game always first, no picture or log through GitHub). At most 60 minutes. Where
it differs from `TURN-2.md`, this page wins; that one is kept for the background of each piece. Nothing here has run on
a Mac.

## What tonight's tree holds for the Pacific

| Ship list row | In the tree | Why | If its picture fails |
|---|---|---|---|
| `parley` Peace by asking | ON | Brian's pick, 22 Dec ("Ask the enemy for peace") | OFF, one word |
| `shorefree` Pacific landings by your own ships | ON | Brian's pick, 22 Dec ("Ships you built decide") | OFF, one word |
| `takenheld` Taken ground must be held | ON | Brian's pick, 22 Dec ("Yes, leave troops behind") | OFF, one word |
| `roused` America's patience | ON since 15 Dec | Brian's pick, 15 Dec ("Events on the map decide") | not judged tonight |
| `roads` Japan's war plans differ from war to war | **ON since tonight** | Brian's ask, 16 Dec ("make sure japan attacks east and west and it changes game to game") | OFF, one word |
| `berths` Ships in harbour | **ON since tonight** | Brian's pick on a card, 23 Dec 22:18Z ("Yes, turn on all three") | OFF, one word |
| `exile` Fight on from the colonies | **ON since tonight** | the same pick | OFF, one word |
| `wider` A wider call-up | **ON since tonight** | the same pick | OFF, one word |
| looks `island`, `islandsand`, `islandstop`, `japan`, `rice`, `kunai` | OFF | never seen with tonight's `gritty` | stay OFF |
| `far` Map: the whole world | OFF, always | he switches the whole world on himself in OPTIONS | |

No switch: January's snow beyond Europe (C++), the news that the Allies would take a lone China in, and the four new
orders on the whole-world map (rules).

**The three rows of Brian's card** (`berths`, `exile`, `wider`) are ON by his own pick of 23 Dec 22:18Z ("Yes, turn on
all three"). The card said: each is turned on only if it also works on his MacBook Air tonight, and each can be turned
off in OPTIONS. Parts 7, 8 and 9 below decide that; their saved wars carry the rule switched on, so the picture shows it
whatever the ship list says. The switch is one word in the row's line of `Release2Ship.cpp`. In the Pacific thread's
head the three words read `true` since that pick; a part that fails, or never ran, turns its row back to `false`. If
tonight's tree was closed before that head reached it, the rows read `false` there, and whether the three words are set
on the Mac once parts 7, 8 and 9 have passed, or wait for the next update, is the manager's call.

**Materials for `build_content.py`: none.** The snow beyond Europe is painted into the map's own sheets as the game
runs, and no look of the Pacific's is switched on.

## Before the runs

```bash
P="<the Play checkout>/unreal/TheaterCommand"; W="$HOME/TC-mac-work/pacific-tonight"; OUT="$HOME/Claude Game/pacific-tonight"
mkdir -p "$W/steps/" "$W/shots/" "$W/logs/" "$W/tickets/" "$OUT/"; export THEATER_WINDOW=1441x878
E="/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
LOG="$HOME/Library/Logs/TheaterCommand/TheaterCommand.log"
cp "$P/Tools/pacific_run/pacific-tonight.steps.txt" "$W/steps/"
for f in "$P"/Tools/pacific_run/saves/*.json.gz; do gunzip -kc "$f" > "$W/steps/$(basename "${f%.gz}")"; done
```

All eleven saved wars are used. `load` reads a file by its name beside the step file, so they must lie in `$W/steps/`.

## Run A. The scenes, ONE launch, 73 steps, about 13 minutes (first, on a rested Mac: it opens with the frame rates)

```bash
cd "$P" && caffeinate -dimsu Tools/take_pictures.sh "$W/shots/A-scenes/" -TheaterWorld -TheaterFar -TheaterSpeedLog \
  -TheaterScreenSize=medium -TheaterSteps="$W/steps/pacific-tonight.steps.txt"
cp "$LOG" "$W/logs/A-scenes.log"
```

(Or as every other step file is launched tonight, with `-TheaterWorld -TheaterFar -TheaterSpeedLog` added.) The step
file's own notes say what each picture must show, word for word as read in the cloud on tonight's tree.

| Part | Steps | Decides | Passes when | Minutes |
|---|---|---|---|---|
| 1 | 001 to 005 | Is the whole-world map smooth enough to play? | the bars under "Speed" below | 1.5 |
| 2 | 006 to 010 | `parley` stays ON | the offer, ACCEPT, the truce, and the month ends with no ERROR | 1 |
| 3 | 011 to 017 | `takenheld` stays ON | the news names Foochow and Wenchow, and both change colour | 1 |
| 4 | 018 to 026 | `shorefree` stays ON | the card "Land at Wake?" opens whole and never says "no landing ships"; the month ends with no ERROR (won or thrown back: both pass) | 1.5 |
| 5 | 027 to 039 | `roads` stays ON (a player's Japan) | THE SOUTHERN ARMY reads whole in its three states, the order is taken | 1.5 |
| 6 | 040 to 043 | `roads` stays ON (the computer's Japan) | the month ends with no ERROR and the news names the plan Japan chose | 1 |
| 7 | 044 to 048 | `berths` stays ON | both sentences of the raid read whole | 1 |
| 8 | 049 to 054 | `exile` stays ON | June 1940 opens with no end screen, the red band reads whole, the capital's mark stands at Batavia | 1 |
| 9 | 055 to 059 | `wider` stays ON | the row, the question and 44,190 men after the second press | 0.5 |
| 10 | 060 to 065 | the Allies' offer to China (no switch) | DIPLOMACY says Britain and the United States fight Japan as you do | 1 |
| 11 | 066 to 073 | the first look at PEACE TALKS; land Japan cannot see under the lighter haze (`softfog`, the map look thread's row: 070 to 073 are its far-side pictures) | the room whole; Manila, Singapore and Sydney keep their colour, not flat grey | 1 |

**An ERROR line or a crash inside a part** turns that part's row OFF and goes to the top of the report. A crash at
step 001 (a whole-world war does not open at all): stop the run, change no row (they read only on the whole world, which
he must switch on himself), and say at the top of the report that the whole world is not fit to play tonight.
A press that reads MISSING on a to-do row (012, 063) is no fault of the rule: go by the next picture.

**The OPTIONS rows cost no launch of their own.** In the log of the manager's own OPTIONS run as shipped
(`-TheaterR2RowsAsShipped`), the line `Options page: N rows: ...` must name `parleyrule` (THIS WAR), `takenheldrule` and
`fromwaitrule` (ARMIES), `shorefreerule` (THE SEA) and `roadsrule` (COMPUTER COUNTRIES); and, where the tree holds
Brian's pick of 22:18Z, also `exilerule` (THIS WAR), `widerrule` (ARMIES) and `berthsrule` (THE SEA). Where it does
not, those three must be absent. No bar may read OTHER RULES for any of them.

## Run B. January beyond Europe, one launch, about 5 minutes

```bash
cd "$P" && caffeinate -dimsu Tools/take_pictures.sh "$W/shots/B-january/" -TheaterWorld -TheaterFar -TheaterGrand=JAP,0 \
  -TheaterSpeedLog -TheaterScreenSize=medium -TheaterSeason=5 \
  "-TheaterLook=Sapporo:0.45;Hsinking:0.45;Tokyo:0.45;Shanghai:0.45;Manila:0.45;Sydney:0.45;Szepingkai:0.15"
cp "$LOG" "$W/logs/B-january.log"
```

Pass: snow lies in Hokkaido (Sapporo) and Manchuria (Hsinking) and nowhere else in the list; the vehicles at Szepingkai
are whitewashed (never the men); Sydney stands in summer light. Keep the log's `Snow beyond Europe:` line. On 15
December there was no snow anywhere beyond Europe. It has no switch: if it looks wrong (snow on Manila, a hard edge, a
white sea) say so at the top of the report with the picture, and the Pacific thread mends it for the next update. Read
the frame rate at Hsinking beside step 002's: the snow is one more layer to draw, and more than 3 frames below it is a
finding for the speed thread.

## Run C. The island's sand under tonight's grime, two launches, about 13 minutes (dropped first)

Tonight's `gritty` (worn, muddy battlefields) dirties island ground too, and no island has been seen with it. Nothing
is switched on by this run: it decides, with the art director, which words the look `island` goes on with later.

```bash
/usr/bin/python3 - "$P/Tools/land_live/campaign-look-sample.json" "$W/tickets/island-guadalcanal-1942.json" <<'PY'
import json, sys
d = json.load(open(sys.argv[1])); t = d["ticket"]
t["title"], t["date"], t["look"], t["latLon"] = "The beach at Lunga Point", "August 1942", "island", [-9.43, 160.0]
t["place"].update({"name": "Guadalcanal", "terrain": "island", "town": "Guadalcanal", "townSize": "village"})
for side, nat, adj, color in (("att", "USA", "American", "#6b7a4a"), ("def", "JAP", "Japanese", "#b03a2e")):
    t[side].update({"nat": nat, "adj": adj, "color": color})
    for f in t[side]["forces"]: f["nat"] = nat
json.dump(d, open(sys.argv[2], "w")); print("wrote", sys.argv[2])
PY
TRIAL="$(grep -o -- '-TheaterLandTrial=[^ "]*' "$W/logs/A-scenes.log" | tail -1 | cut -d= -f2)"; echo "trial words: $TRIAL"
island() { mkdir -p "$W/shots/C-$1"; caffeinate -dimsu "$E" "$P/TheaterCommand.uproject" -game -windowed -TheaterWindow=1441x878 -nosound \
  -TheaterLandTicket="$W/tickets/island-guadalcanal-1942.json" -TheaterLandSide=att -TheaterLandSeed=11 \
  -TheaterLandScript="$W/shots/C-$1/" -TheaterSpeedLog -abslog="$W/logs/C-$1.log" \
  -TheaterLandRuleIsland -TheaterLandRuleJapan "-TheaterLandTrial=$2"; }
island sand "$TRIAL,islandsand"
island sand-stopped "$TRIAL,islandsand,islandstop"
```

If `$TRIAL` comes out empty, take the trial words from any
land battle's log of tonight's build, and look that `gritty` is among them. These runs carry no `-TheaterShots=` on
purpose, so to any other script they look like the owner playing. If only one fits, run the first.

Wanted: warm sand, neither white nor brown mud; palms and jungle not black; men and tanks plain from the general's
height; Japan's own Type 97 tank on the field. The average frame rate within 3 of the island run of 15 December (48.5).

## Speed: what to write down, and the bars

Every number with the log's own heat line beside it, charger in.

| What | Where | Stands beside | Bar |
|---|---|---|---|
| The whole-world map, four places | run A, steps 002 to 005, the frame rate and its low | Europe's map on today's build: 52. The whole world on 15 December, on battery in low power: whole map 32, Tokyo 34, Manila 35, Pearl Harbor 40 | 45 or more at each: smooth. 40 to 45: passes, named in the report. Under 40 at any: top of the report, the log to the speed thread |
| The end of a month, six times | run A, steps 010, 014, 024, 032, 041, 045: seconds from the press to the new month | The cloud's reckoning alone for these months: 4 to 6 s for Japan's, 10 to 15 s for America's in 1942. The Mac on 15 December: 0.8 to 4.9 s in 1939 and 1940 | Japan's months (010, 014, 032) under 10 s, America's (024, 041, 045) under 25 s, and the map never frozen for more than a second where the smooth month end is on. Over: reported, the log to the speed thread |
| January's snow | run B at Hsinking | step 002 | within 3 frames |
| The island battle | run C, the average | 48.5 on 15 December | within 3 |

No row is turned off for a speed number alone: the whole world is his own switch and is OFF until he presses it. A
number under its bar is said plainly at the top of the report ("the Pacific plays, but not smoothly: ...").

## If the hour runs short

Dropped first, in this order: run C's second launch, run C, run B, then parts 11 and 10 of run A (a step file cut
after step 059). Parts 1 to 9 are what must be known before the game is handed back. A row whose part never ran:
`roads`, `berths`, `exile` and `wider` go OFF (they are new tonight); `parley`, `shorefree` and `takenheld` stay ON
only if another run of the evening played a whole-world month without a fault.

## What comes back

JPEGs to `$OUT` by run (`A-scenes`, `B-january`, `C-sand`, `C-sand-stopped`), the three logs' lines
`Speed:`, `Snow beyond Europe:`, `Options page:` and every `LogTheater: Error`, and a short `$OUT/NOTES.md`: each part
as PASS or FAIL with its line, the frame rates and month-end times with the heat word, which rows were turned off, and
what was dropped. Then tell the Pacific thread the folder is there. Pictures for Brian, best first: 006, 021, 028,
051, 046, and one of run B at Sapporo.
