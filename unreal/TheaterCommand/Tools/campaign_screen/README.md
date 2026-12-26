# campaign_screen: the campaign's screens without the Mac

Draws the campaign's real screens in the cloud and presses their buttons. `CampaignHUD.cpp`, `CampaignPlayerController.cpp`,
`CampaignSession.cpp` and the rest of the campaign's own code are compiled as they stand, over the real rules
(`Content/Rules/campaign-rules.js`, run by node), and a small Slate (`shim/`) lays them out and paints them with the game's own
fonts and pictures. Lines, places and sizes agreed with the Mac's own pictures to within a dot or two where the two were compared.

    run.sh OUT build
    run.sh OUT SCRIPT [WxH] [-Theater... switches]

The first build takes about a minute, one after a change of `CampaignHUD.cpp` about 40 seconds, and a war opens in about ten
seconds. `OUT/<the script's name>/` then holds `NN.png` (the window's real size), `NN.jpg` (1920 wide, to look at), `NN.txt`
(every line of words with its place, every button and every tip) and `log`. Needs g++ 13, node, `libfreetype-dev`, `libpng-dev`
and Pillow.

- **The window that counts is 2880x1756**, the MacBook Air's (it is the size taken when none is given).
- **`-TheaterWorld`** is the map that the Play icon lays. Add `-TheaterFar` for the whole world (Japan is there; the starts of
  1941 and 1942 are not).
- `WAR=<folder>` begins with a copy of that `Saved` folder, so a long war need not be played again: CONTINUE opens it.
- `MOST=<seconds>` is the longest a script may take (110). Several scripts can run at once; only one of them builds.

## A script

A line each; `#` begins a remark.

| Step | What it does |
| --- | --- |
| `wait S` | S seconds of the game go by |
| `shot NAME` | a picture and its words |
| `words NAME` | the words alone |
| `press WORDS` | clicks the button that says so (`press-right`: with the right button) |
| `press-twice WORDS` | a double click on it, as the Mac makes one: 0.2 s apart on the same spot, whatever lies there by then. Two `click X Y` steps on one spot do the same; two `press` steps lie further apart and stay two clicks |
| `hover WORDS` | lays the pointer on it |
| `move X Y`, `click X Y [right]`, `wheel N` | the pointer, in the window's real pixels |
| `key NAME` | a key, by Unreal's name for it: `Enter`, `Escape`, `SpaceBar`, `R` |
| `buttons` | writes every button in sight to the log |
| `say` | writes the notice the game shows now |
| `end` | stops here |

A new war as Germany, its BUILD page, and the first month's report:

    wait 1
    press FIRST COMMAND
    wait 6
    key Escape
    wait 1
    press GIVE ORDERS
    wait 1
    press BUILD
    wait 1
    shot 01
    key Escape
    wait 1
    key Enter
    wait 0.8
    key Enter
    wait 26
    key R
    wait 1
    shot 02

END THE MONTH asks twice, and the second press counts only half a second after the first.

## What it does not show

The 3D map and what stands on it (the ground is an empty table, so a province can say "No troops here."), the portraits of
units, the small map's picture and flags that move. Tips are not painted: they stand in the `.txt`. What a script presses is
real: money, orders and saves go through the game's own code and the real rules.

## How it is made

- `shim/` is written by hand for this tool: just enough of Unreal's names for the campaign's code to compile. Nothing in it is
  copied from Unreal's headers. It is more forgiving than Unreal's compiler, so code that builds here still owes a test build.
- `gen.py` writes the small headers that Unreal's own tool would (`*.generated.h`) and the headers' forwarding names.
- `stand_ins.py` answers whatever the linker still misses (battles, sounds, the 3D table) with functions that do nothing.
- `CloudRules.cpp` and `rules-child.mjs` keep the rules in a node process and hand it the session's calls.
- `Stage.*` lays the window, `Painter.*` paints it, `campaign_screen.cpp` is the hand that plays the script.
