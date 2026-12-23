# Pacific pictures that need no rebuild (Tuesday 22 December 2026)

Item 9 of Tuesday's brief: last in line, the first to be dropped, started only before 9:05 PM Boston. Four steps, about
23 minutes, **in order of worth: stop after any of them**. Steps 1 and 2 alone answer both questions.

| Step | Runs | Minutes | Answers |
|---|---|---|---|
| 1 | 2 | 5 | Is the grey far-side land the fog-of-war haze? |
| 2 | 1 | 6.5 | Does warm sand cure the snow-white island? |
| 3 | 3 | 7 | Which lighter haze still says "I cannot see here"? |
| 4 | 2 | 4.5 | Does that lighter haze spoil Europe? |

(A land run took 6 min 15 s on 15 December. A map run's time is reckoned: 42 pictures took 5 minutes then.)

**This file stands alone.** Nothing else of this branch is needed, no save is loaded, nothing is built, checked out or
changed. The words used are all in Play as of the front door's build (checked at 4d8cf7e9). No console values
(`-TheaterSet`) are set: none is needed. Picture runs write `Saved/Campaign/campaign-pictures*.json` only. **Never copy
anything over `Saved/Campaign`.** Hold the job lock. If the owner starts his game, stop at once.

```bash
P="$HOME/Total War WW2/unreal/TheaterCommand"     # (or wherever the Play checkout's project stands: the brief says)
W="$HOME/TC-mac-work/pacific-pictures"; OUT="$HOME/Claude Game/pacific-1222"
E="/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
LOG="$HOME/Library/Logs/TheaterCommand/TheaterCommand.log"
mkdir -p "$W/logs" "$W/shots" "$W/tickets" "$OUT"; cd "$P"; export THEATER_WINDOW=1441x878
FAR="-TheaterLook=Manila:0.45;Singapore:0.45;Rangoon:0.45;Pearl Harbor:0.15;Sydney:0.45;Tokyo:0.45;Mukden:0.45;Chungking:0.45"
haze() { local n="$1"; shift
  caffeinate -dimsu Tools/take_pictures.sh "$W/shots/H-$n/" -TheaterWorld -TheaterFar -TheaterSpeedLog -TheaterGrand=JAP,0 -TheaterHazeTravel=0 "$FAR" "$@"
  cp "$LOG" "$W/logs/H-$n.log"; }
```

## 1. The haze on, and off

Japan's chair, September 1939. The first five places are hidden from Japan, the last three it sees.

```bash
haze 1-now
haze 2-none -TheaterLandScalar=FogStrength:0
```

**Reads as:** if Manila, Singapore, Rangoon and Sydney turn from grey to green or tan in `2-none`, the haze was the fault.
If they stay grey, the ground's own paint is. Tokyo, Mukden and Chungking should hardly change.

## 2. The island on warm sand

The same battle, seed and moments as `E-isl-japan` of 15 December, with the two sand looks added. A typed
`-TheaterLandTrial=` replaces the ship list's own words, so they are read from step 1's log and typed too.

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
TRIAL="$(grep -o -- '-TheaterLandTrial=[^ "]*' "$W/logs/H-1-now.log" | tail -1 | cut -d= -f2)"
[ -n "$TRIAL" ] || TRIAL="houses,church,walltop,spruce,edge,plain,america,runs,wetlook,wornlook,capturedlook"   # (Play's list on 15 December)
echo "trial words: $TRIAL"; mkdir -p "$W/shots/E-isl-warm"
caffeinate -dimsu "$E" "$P/TheaterCommand.uproject" -game -windowed -TheaterWindow=1441x878 -nosound \
  -TheaterLandTicket="$W/tickets/island-guadalcanal-1942.json" -TheaterLandSide=att -TheaterLandSeed=11 \
  -TheaterLandScript="$W/shots/E-isl-warm/" -TheaterSpeedLog -abslog="$W/logs/E-isl-warm.log" \
  -TheaterLandRuleIsland -TheaterLandRuleJapan "-TheaterLandTrial=$TRIAL,islandsand,islandstop"
```

This run carries no `-TheaterShots=`, on purpose (the map's photographer would shoot over the battle), so to any other
script it looks like the owner playing.

**Wanted:** warm sand, not white; palms no darker than in `~/Claude Game/pacific-1215/E-land/`; an average frame rate within
3 of that run's 48.5. (The land fixes in tonight's build may move the fighting itself: only the ground is judged.)

## 3. Three lighter hazes

`-TheaterHaze=` is darkness, colour drained, thickness of the wisps. Play's own is `0.33,0.5,0.34`.

```bash
haze 3-half   -TheaterHaze=0.40,0.25,0.26
haze 4-colour -TheaterHaze=0.46,0.00,0.20
haze 5-thin   -TheaterLandScalar=FogStrength:0.6
```

**Wanted:** the one where jungle reads as jungle and it is still plain at a glance which land Japan cannot see.

## 4. The same on Europe

```bash
EU="-TheaterLook=Kiev:0.45;Moscow:0.45;Madrid:0.45;Berlin:0.45"
eu() { local n="$1"; shift; caffeinate -dimsu Tools/take_pictures.sh "$W/shots/HE-$n/" -TheaterSpeedLog -TheaterGrand=GER,0 -TheaterHazeTravel=0 "$EU" "$@"; cp "$LOG" "$W/logs/HE-$n.log"; }
eu 1-now
eu 4-colour -TheaterHaze=0.46,0.00,0.20
```

## After

```bash
for d in "$W"/shots/*/; do n="$(basename "$d")"; mkdir -p "$OUT/$n"
  find "$d" -name '*.png' | while read -r f; do sips -s format jpeg -s formatOptions 82 "$f" --out "$OUT/$n/$(basename "${f%.png}").jpg" >/dev/null; done; done
grep -h "Speed: [0-9.]* s, \|LogTheater: Error" "$W"/logs/*.log > "$OUT/speed-and-errors.txt"
```

A short `$OUT/NOTES.md`: which steps ran, Play's head, on the charger or not, the trial words, anything odd. Then tell the
Pacific thread that the folder is there.
