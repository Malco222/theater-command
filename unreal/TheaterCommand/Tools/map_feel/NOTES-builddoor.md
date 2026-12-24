# One BUILD door (release 2, tc.UI.BuildDoor)

Brian, 16 December 2026: "i still dont find an easy place to build units? also how do you build tanks and planes?"
Shown the plan "One BUILD door for troops, planes, ships and buildings. Locked cards say why, with a button that takes you
to the fix", and asked "Should the BUILD door replace today's TROOPS and BUILD buttons? I recommend replace": "yes to all".

Switch: `tc.UI.BuildDoor` (default 0), `-TheaterBuildDoor` for a run, ship row `builddoor` (Release2Ship.cpp:206, right
after `cardwhy`, EKind::Variable, ON). Off: every screen is as before; THE HOME FRONT stays off unless `tc.UI.HomeFront` /
`-TheaterHomeFront` is given, exactly as today.

Rules files changed: **no**. C++ and step files only. The rules already had everything: the room `home`
(Rules/campaign-bridge.ts `homeBoard`, `homePage`, act `home:order:<key>`), named only while `globalThis.TC_HOME_FRONT`
is set as the rules load.

## What changed (file:line, as committed)

Source/TheaterCommand/
- Release2Ship.cpp:205-206 the row "builddoor".
- Campaign/CampaignSession.cpp:213-221 the rules are told TC_HOME_FRONT when tc.UI.BuildDoor or -TheaterBuildDoor is set
  (beside the old tc.UI.HomeFront test), so the room "home" is named.
- Campaign/CampaignPlayerController.h:1360-1377 `IsBuildDoorStyle`, `OpenBuildDoor`, `ToggleBuildDoor`, `HomeRaiseFix`,
  `RaiseFromHomeTimes`.
- Campaign/CampaignPlayerController.cpp:3113-3237 the block: cvar, `IsBuildDoorStyle`, `OpenBuildDoor` (the fallback),
  `ToggleBuildDoor`, `HomeRaiseFix`, `RaiseFromHomeTimes`. :3600-3602 `IsHomeFrontStyle` is true while BuildDoor is on.
  :6066-6075 `OpenScreen1` (key 1) is the door's under the switch. :7542-7549 lesson 10's pointer on the board's first
  RAISE (named "order") when the door opened the board.
- Campaign/CampaignHUD.cpp: 7253-7254 the HOME FRONT door stays away under BuildDoor; 7267/7274 ARSENAL and TROOPS
  collapsed under BuildDoor; 7280-7292 the one BUILD door (sign 31, Aimed "arsenal" for lesson 10); 7294 the old
  capital-only BUILD collapsed under BuildDoor; 8666-8679 the arsenal's BACK TO BUILD beside CLOSE; 16092-16115
  `OnOrderTip`/`OpenOnOrder` (the two ON ORDER tiles open BUILD under the switch); 16417, 16615 their use;
  18658-18758 `HomeRaiseCard`; 18782-18789 `bDoor`/`bCardWhy`, the board's counts reset; 18816-18826 ALL FORCES on the
  board's head; 19002 and 19153 the two column titles; 19015-19034 the family head lines over the RAISE list; 19055-19063
  the RAISE cards through `HomeRaiseCard`.
- Campaign/CampaignStepPlayer.cpp:1068 `open-page builddoor`; :1133-1139 `key 1` (the door's round button has no words, so
  `press` cannot find it).

Tools/map_feel/builddoor.steps.txt (Sweden), builddoor-ger.steps.txt (Germany), this file.

## Every place IsHomeFrontStyle is read, and what was done

| Where | What it does | Under BuildDoor |
|---|---|---|
| PC.cpp:3597 the definition | | now also true with BuildDoor |
| PC.h:1046 `IsHomeFrontOpen` | the board is open | unchanged: true for the board the door opened (used by the toggle and lesson 10) |
| PC.cpp:3622 `OpenHomeFront` | the old HOME FRONT door's press | unchanged (its door is hidden) |
| HUD:7254 the HOME FRONT door | a door on the top bar | **hidden** (`&& !IsBuildDoorStyle()`): no second door |
| HUD:18365 `IsHomeBoard` | the card 1380 by 888, its head | unchanged: wanted |
| HUD:19199 `LayOutPage` | the board in place of the page | unchanged: wanted |
| CampaignSession.cpp:212 (by the cvar's name, not the function) | TC_HOME_FRONT to the rules | BuildDoor added |

What TC_HOME_FRONT also brings, from the rules, and is left as it is (part of the board, not of a door): the to-do chip
under END THE MONTH "N TOWNS CAN BUILD" (press: the board); THE HOME FRONT among the rooms in DIPLOMACY's row of doors;
THE HOME FRONT on a town plan page's head (the way back to the board).

## Decisions

- **One door.** BUILD, sign 31 (the old BUILD's and HOME FRONT's), first in the row where ARSENAL/TROOPS stood; ARSENAL,
  TROOPS, the old BUILD and HOME FRONT are collapsed (zero width), so the strip closes up. It does not need tc.UI.Boards:
  MONEY shows with Boards, LEDGER without, as before.
- **Keys.** Key 1 toggles it (`ToggleBuildDoor`): the board open -> shut; the arsenal open (fallen back, or reached by ALL
  FORCES) -> shut, as key 1 always shut the arsenal; else open. The old BUILD door had no key, so there is none to move.
  A click on the door toggles too, though the board's scrim covers the bar while it stands.
- **Never a dead end.** `OpenBuildDoor`: nobody playing or the table busy -> nothing, as every door. The room not named
  (switch set after the campaign was begun or loaded; his country fallen: the rules drop the room when he is not alive or
  has no capital town) or the page without its board -> a Warning in the log ("Build door: ...") and the arsenal. If the
  arsenal cannot open either: "Nothing can be built or raised now."
- **What the arsenal orders and the board cannot:** (1) the WORKS column (factory works and the other works a province
  takes; on the board they are only on each town's BUILD board, which GO opens); (2) a corps, wing or ship raised in the
  province he has picked (the board's RAISE is the arsenal's own offer list with no province in mind, `arsenalOffers(s,
  -1)`, raised where the rules pick, `o.at`). Every army, air and navy key the arsenal offers with no province in mind is
  on the board (same list, works left out). Hence the head link **ALL FORCES** (the arsenal), and BACK TO BUILD on the
  arsenal. The old arsenal is kept; only the door went.
- **Words.** The board keeps its title THE HOME FRONT (the rules'), reads "Build in your towns, best value first" on the left
  and "Raise corps, wings and ships" on the right, "On order" below them. Layout unchanged.
- **Locked RAISE cards** (with tc.UI.CardWhy): `HomeRaiseFix` looks the key up in `CardWhyArsenal(INDEX_NONE)` (the same
  list the board is built from, so the keys match: "corps:arm", "air:ftr", "ship:dd", "cadre:..."), takes its `bPoor`
  (only in his month), and asks `CardFixFor(Key, INDEX_NONE, Why, bPoor, Cost, -1)`: the arsenal's line and button (BUILD
  A FACTORY WORKS IN <TOWN> · N MONTHS, OPEN RESEARCH, BUY ABROAD; never RAISE IT IN, the card says where it forms). The
  note stays in italics over the plain line; GO under them (`CardGoButton`, which closes the board: OpenBuildBoard,
  OpenResearch, OpenPage("abroad") all close the page). Family head lines (`CardFamilyLine`) in cream over THE ARMY,
  inside the scrolling list.
- **x1 x2 x3** on corps cards that can be given only (as on the arsenal), counted in the HUD's `ArsenalCount` under keys
  "home|<key>" (the board and the arsenal are never open together; each resets it as it is laid out). RAISE at x2/x3 is
  `RaiseFromHomeTimes`: `Session->Act("home:order:<key>")` N times, the first refusal ends it, then once ShowWar,
  RefreshOrders, the board read again, and one notice: "%d ordered, to form side by side. ..." / "Only %d of %d could be
  ordered. ..." (as RaiseSeveral). At x1 it is the board's own PressPage, as before. The amber builders line uses the
  arsenal's wording (the rules pick the town).
- **Where it forms:** "Forms in <town>." (navy: "Built in <town>.") under the name, from the board's `where` (the rules'
  `o.at`), unless the note already names the town. No `where`, no line.
- **Province card's TROOPS and BUILD tabs:** untouched.
- **ON ORDER tiles** (month card and AT A GLANCE): under the switch they open the BUILD door and say so; their tip is read
  as the tile is made, so a change on OPTIONS mid-run keeps the old tip until the next start (the click follows at once).

## Words a player can see (new)

- Door: BUILD; tip "Build anything: buildings in every town, and every corps, wing and ship you can raise, each saying
  where it forms and what it needs. (1)"
- Board head: ALL FORCES; tip "The arsenal: every corps, wing and ship with its picture, raised in the province you have
  picked, and the works a province can take, such as factories and forts."
- Columns: "Build in your towns, best value first"; "Raise corps, wings and ships".
- Cards: "Forms in %s." / "Built in %s."; the CardWhy lines, buttons and stepper as in NOTES-cards.md.
- Notices: "%d ordered, to form side by side. <the rules' line>"; "Only %d of %d could be ordered. <the reason>"; "That
  cannot be ordered now."; "Nothing can be built or raised now."
- Arsenal: BACK TO BUILD; tip "Back to BUILD: buildings in every town, and every corps, wing and ship on one board."
- ON ORDER tiles: "... A click opens BUILD, where more is ordered. (1)"
- Options row: "Map: one BUILD door" and its two sentences.

## Calls least sure to compile first time

- HUD:7288 `Aimed(TEXT("arsenal"), MakeDoor(...))` (template deduced as SWidget inside a slot).
- HUD:18822 a `?:` between two calls of the local `Head` lambda, each given a different lambda as TFunction.
- HUD:18754 `bAim ? Aimed(TEXT("order"), Button) : Button` (prvalue against an lvalue TSharedRef<SWidget>).
- HUD:18736 `CardTimesRow(true, HomeKey, [Cost]..., []() { return true; }, -1, bBuilders)` (temporaries bound to
  `const TFunction<...>&`, as the arsenal does).
- HUD:16094 a static member returning `const TCHAR*` from `?:` of two TEXT literals of different lengths.
- PC:3185 `FindByPredicate` on the const `FArsenal&` from `CardWhyArsenal`.
- CampaignStepPlayer.cpp:1136 `ACampaignPlayerController::IsBuildDoorStyle()` and `Player.ToggleBuildDoor()` (public).

## What each picture must show

See the comments in builddoor.steps.txt and builddoor-ger.steps.txt, step by step. In short: the top bar with one BUILD
door and no TROOPS/BUILD/HOME FRONT; the board whole on the window; the armoured card with "Needs a town with 2
factories. Your best, <town>, has 1." and BUILD A FACTORY WORKS IN <TOWN> · 8 MONTHS; after GO, that town's BUILD board
with the works card in brass; a corps card at x2 with its price doubled and two ordered; the arsenal through ALL FORCES
with BACK TO BUILD; Germany with no head lines, OPEN RESEARCH on a locked card, x2.

Before pictures: the same files with `-TheaterR2Without=builddoor` (key 1 opens the arsenal; ALL FORCES, BACK TO BUILD
and builddoor find nothing and say so).

## Layout risks at each screen size

The card is a fixed 1380 by 888 inside a scale box that only shrinks (HUD 8844), and the frame scale is 1000/900 x the
screen size factor (HUD 101). In Brian's 1441 by 878 window, if the frame measures points: MEDIUM (0.889) gives about
1621 by 988, so the board stands whole at full size; SMALL (0.741) about 1945 by 1185, whole; LARGE (1.111) about 1297 by
790, so the board is shrunk to about 0.87 (smaller type, nothing off the window). Everything added sits inside the
board's scrolling lists (the RAISE list, at 0.6 of the right column), so taller cards scroll rather than overflow.
- RAISE cards grow with the plain line, the GO button (it wraps in the ~300 px column) and the stepper: on Sweden's
  board the list scrolls sooner; ORDER AGAIN and "On order" keep their places.
- The board's head: ALL FORCES is about as wide as THE ARSENAL was. The 26 pt headline does not wrap; with TRADE
  AGREEMENTS, ALL FORCES and CLOSE beside it, a long headline may be clipped at LARGE. Check 003.
- The arsenal itself (1320 by 800, no scale box) overflows a LARGE frame of 1297 by 790 by a little: as before, not this
  change's, but ALL FORCES now leads there.

## The Home Front board, never seen on the Mac: check first

- The head row (Page.Top + link + CLOSE) beside a non-wrapping 26 pt headline (above).
- The RAISE list's "Nothing can be raised in this campaign." only shows when the list has no slot at all (now also not
  when the family head lines stand; they need offers, so in practice harmless).
- RAISE takes the rules' own site (`home:order:<key>`, region -1): a corps never forms in the town he has picked. That is
  what "Forms in ..." now says on each card.
- A town row's caret, the sight, SHOW MORE after 40 towns (Germany), and ORDER AGAIN's "Left out" line have no pictures yet.
- The board relies on `Page.Home.bValid` from the rules' page `home`; a campaign begun before the switch was set has no
  room (the door then opens the arsenal and the log says why).
