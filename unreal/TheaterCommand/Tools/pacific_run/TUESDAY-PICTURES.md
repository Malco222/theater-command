# Pacific pictures that need no rebuild (22 December 2026)

For whoever holds the Mac on Tuesday evening, **after** that evening's own build and pictures are done, on the Play that
build leaves behind. About 25 minutes. Drop it, whole or in part, if the owner wants his Mac, the battery is under 40%
off the charger, or the time runs out: nothing waits on it but two decisions about looks.

**What it is for.** The first Pacific run (15 December) showed two faults. It settles both before the Pacific's rebuild:

1. Land the player cannot see reads as grey asphalt in the tropics (Manila, Singapore, Rangoon), where China and Manchuria,
   which he does see, look right. The likely cause is the fog-of-war haze: it was tuned on France, and on green jungle
   under a warm country's colour it leaves no colour at all.
2. The island battle's ground is snow-white. The warm sand look exists and was not switched on in that run.

**Rules.** Nothing here builds, changes the checkout, a setting or a file of the game. Picture runs keep their own saves
(`Saved/Campaign/campaign-pictures*.json`). **Never copy anything back over `Saved/Campaign`**: the owner's own wars,
`campaign.json` and `campaign-whole.json`, are newer than any backup. Hold the job lock while it runs. If the owner starts
his game, stop at once.

```bash
P="$HOME/Total War WW2/unreal/TheaterCommand"          # (or wherever the Play checkout's project stands)
W="$HOME/TC-mac-work/pacific-1222"; OUT="$HOME/Claude Game/pacific-1222"
E="/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
LOG="$HOME/Library/Logs/TheaterCommand/TheaterCommand.log"
mkdir -p "$W/logs" "$W/shots" "$W/tickets" "$OUT"
```

## 1. The haze, five ways (about 8 minutes)

The same eight places each time. The first five are hidden from Japan at the start of the war, the last three are seen.
`-TheaterHaze=` is darkness, how much colour is drained, and how thick the wisps are.

```bash
cd "$P"; F="-TheaterWorld -TheaterFar -TheaterSpeedLog -TheaterGrand=JAP,0 -TheaterHazeTravel=0"
LOOK="-TheaterLook=Manila:0.45;Singapore:0.45;Rangoon:0.45;Pearl Harbor:0.15;Sydney:0.45;Tokyo:0.45;Mukden:0.45;Chungking:0.45"
haze() { local n="$1"; shift; caffeinate -dimsu Tools/take_pictures.sh "$W/shots/H-$n/" $F "$LOOK" "$@"; cp "$LOG" "$W/logs/H-$n.log"; }
haze 1-now
haze 2-half    -TheaterHaze=0.40,0.25,0.26
haze 3-colour  -TheaterHaze=0.46,0.00,0.20
haze 4-thin    -TheaterLandScalar=FogStrength:0.6
haze 5-none    -TheaterLandScalar=FogStrength:0
# and Europe's own unseen ground under the two mends, so that a cure for Manila does not spoil Paris
EU="-TheaterLook=Paris:0.45;Kiev:0.45;Rome:0.45;Berlin:0.45"
for n in "1-now" "2-half -TheaterHaze=0.40,0.25,0.26" "3-colour -TheaterHaze=0.46,0.00,0.20"; do set -- $n; k="$1"; shift
  caffeinate -dimsu Tools/take_pictures.sh "$W/shots/HE-$k/" -TheaterSpeedLog -TheaterGrand=GER,0 -TheaterHazeTravel=0 "$EU" "$@"; cp "$LOG" "$W/logs/HE-$k.log"; done
```

What answers the question: in `5-none` Manila, Singapore and Rangoon turn green. If they stay grey with no haze at all, the
ground's own paint is at fault and the haze is not. Of 2, 3 and 4, the wanted one still reads at a glance as "I cannot see
here", and yet shows jungle as jungle.

## 2. The island on warm sand (about 13 minutes)

Make the island ticket as `MAC-RUN-PACIFIC.md`, E1, does (its three-ticket script; only `island-guadalcanal-1942` is used),
with this `$W`. Then, from any log of tonight's own picture runs:

```bash
TRIAL="$(grep -o -- '-TheaterLandTrial=[^ ]*' "$W/logs/H-1-now.log" | tail -1 | cut -d= -f2)"; echo "trial words: $TRIAL"
land() { local n="$1" t="$2"; shift 2; mkdir -p "$W/shots/E-$n/"
  caffeinate -dimsu "$E" "$P/TheaterCommand.uproject" -game -windowed -TheaterWindow=1441x878 -nosound -TheaterLandTicket="$W/tickets/$t.json" \
    -TheaterLandSide=att -TheaterLandSeed=11 -TheaterLandScript="$W/shots/E-$n/" -TheaterSpeedLog -abslog="$W/logs/E-$n.log" "$@"; }
land isl-warm island-guadalcanal-1942 -TheaterLandRuleIsland -TheaterLandRuleJapan "-TheaterLandTrial=${TRIAL:+$TRIAL,}islandsand,islandstop"
```

Set it beside `E-isl-japan-field-general-*.jpg` of the first run (`~/Claude Game/pacific-1215/E-land/`): the same battle, same
seed, same moments. Wanted: warm sand, not white, palms no darker than before, and the frame rate within 3 of that run's
48.5. Then open it once more by hand (the same words without `-TheaterLandScript=...`), take the eye to one of the field's long
sides, look outward and keep a still of the beach, the wet band and the reef. If the camera will not go that far, say so.

## 3. If there is time left (about 5 minutes)

Pearl Harbor from the air was never run on this Mac's build:

```bash
caffeinate -dimsu Tools/take_pictures.sh "$W/shots/E-air-unused/" -TheaterSpeedLog -TheaterAirBattle=oahu -TheaterAirBattleShots="$W/shots/E-air-oahu/"; cp "$LOG" "$W/logs/E-air-oahu.log"
```

## After

JPEGs into `$OUT` as the sheet's F1 does (82 quality, one folder a run), the logs' `Speed:` lines beside them, and a short
NOTES.md: what ran, on which Play head, on the charger or not, and anything odd. Then tell the Pacific thread.
