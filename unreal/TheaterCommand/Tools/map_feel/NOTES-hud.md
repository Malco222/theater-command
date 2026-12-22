# Screen pieces (release 2, hud/work on f46c4c029)

Brian, 16 December 2026, on his MacBook Air (a 1441 by 878 window): "the UI bars are big and hard to see the map some
times", and "can we hide the world map if we want?". Four pieces. Each one has an Options row of its own (items 1-3), or
a row on the release 2 ship list (item 4).

1. **Screen size**: LARGE (as before), MEDIUM (4/5, as it comes), SMALL (2/3). It is one factor in `FrameScale`, so
   every measure that reads the frame's scale agrees. A change applies at once.
2. **The small map folds**: HIDE beside MAP VIEWS folds the small map and its five buttons to a slim `SMALL MAP` tab at
   the top right. A click on the tab opens it again. Options keeps the choice.
3. **The compass**: a 38 px round brass button beside the small map. It shows only while the view is turned more than 3
   degrees from north. A press turns the view back to north the short way and keeps the tilt.
4. **One panel at a time** (`tc.UI.OnePanel`, ship row `onepanel`, ON): while a town's TROOPS or BUILD board stands, the
   town's card folds into the calm look's tab at the bottom left. The board sits low and wide along the foot, and the
   eye slides so the town stands clear above it. MONEY lies low and wide along the foot too. SHOW TROOPS / SHOW BUILD on
   the board's head switches between the two boards. With the row OFF, every one-panel branch is skipped and the layout
   is today's.

Nothing here was compiled: there is no Unreal compiler in the cloud. Every API was checked against an existing use in
the same file (see "Unsure" below).

## What changed (lines as committed)

`Source/TheaterCommand/Campaign/CampaignPlayerController.h`
- 1231-1261 (after `UntuckTown`): `IsOnePanelStyle`, `GetScreenSize` / `SetScreenSize` / `GetScreenSizeScale` (static),
  `IsSmallMapFolded` / `SetSmallMapFolded`, `GetViewTurn`, `IsCompassShown`, `TurnToNorth`, `FrameTownSoon` /
  `FrameTownTick` (public); `FrameTownClear` and the members `bSmallMapFolded`, `bCompass`, `FrameTown*` (private,
  followed by `public:` again).

`Source/TheaterCommand/Campaign/CampaignPlayerController.cpp`
- 651-661, `GetOptions`: rows `screensize` (LARGE / MEDIUM / SMALL), `smallmap` (OPEN / FOLDED) and `compass` (ON /
  OFF), after `edge`.
- 842-855, `PressOption`: screensize cycles LARGE, MEDIUM, SMALL (and bumps the panel revision so boards are laid out
  again); smallmap and compass toggle. All three fall through to `SaveOptions`.
- 1086-1088, `SaveOptions`: `screenSize`, `smallMapFolded` and `compass` are appended after `scramble`.
- 1157-1164, `LoadOptions`: the same three are read back. `-TheaterScreenSize=` wins over the file.
- 2191-2214: `CVarOnePanel` (`tc.UI.OnePanel`, 0), `GScreenSize`, `ScreenSizeAsked()` (`-TheaterScreenSize=large|medium|small`).
- 2216-2241: `IsOnePanelStyle` (`-TheaterOnePanel` or the CVar), the screen size getters and setters.
- 2243-2283: `SetSmallMapFolded`, `GetViewTurn` (yaw minus its nearest whole turn), `IsCompassShown`, `TurnToNorth`
  (`SetHeading(nearest multiple of 360, GetTilt())`).
- 2285-2446: `FrameTownSoon` / `FrameTownTick` / `FrameTownClear`. FrameTownClear is FrameReach's search for the open
  stretch of screen, done for one town. It waits until the camera is still (the flight to the town comes first), gives
  up after 4 s, and gives up on a drag, a turn, another town, scripted play or watching. It keeps the zoom.
  `PlayerTick` and the input code are untouched; the HUD's Tick drives it.

`Source/TheaterCommand/Campaign/CampaignHUD.cpp`
- 94-102, `FrameScale`: multiplied by `ACampaignPlayerController::GetScreenSizeScale()`.
- 599-614, `SLineIcon` case 34: the compass needle, its point at `Hand` degrees, plus E, S and W ticks.
- 7428-7518, the small map slot: an HBox holding `[Compass()]` and `Edge(SmallMapPiece, SVerticalBox{ panel | tab })`.
  The panel collapses when folded, and `SmallMapPiece` is the box that holds whichever is shown. BoardRight, the BUILD
  board's widening, CardRowsHigh and the lesson note's Home2 therefore get the room back on their own. HIDE is at 7488
  (theatre layout) and 7508 (world layout); the tab is at 7516.
- 7522: the dispatch strip is now `Edge(DispatchPiece, ...)`, so a one-panel board can keep short of it.
- 7603: the bottom-left row collapses while the one-panel MONEY board is up.
- 7613-7637: TownTab is visible on `TownFolded()` (tucked, or folded for a board). Its click calls UntuckTown, or
  `SetProvinceTab(3)` for a board fold (the card shows on AT A GLANCE or PROVINCE, and the board goes).
- 7680 and 24645: the province card and its ease follow `!TownFolded()`.
- 7970: the "?" corner collapses while a one-panel board stands.
- 8694-8716: the ledger. With one panel: a clear brush instead of the scrim, a box `OnePanelLedgerSize()` (frame width
  minus 48, 45% of the height, clamped to 300-760), and padding that sets it 24 above the foot. Off: ScrimBrush,
  `FMargin(2)`, 1120 by 760, as before.
- 10193, Tick: `UpdateOnePanelEye()` after `SetFrameOnScreen`.
- 11558-11590, `LayOutBoardFrame`: optional `OtherWord` / `OtherTab`, and a SHOW BUILD / SHOW TROOPS button on the
  head, visible only with one panel.
- 11662-11736: `TownBoardWanted`, `TownFoldedForBoard`, `TownFolded`, `BoardBeside` (406 off; the tab's width, at least
  260, plus 16 on), `OnePanelLedgerUp`, `OnePanelLedgerSize`, `UpdateOnePanelEye`.
- 11744-11758, `BoardRight`: with one panel the board runs to the right margin, unless the small map (or its tab) or
  the dispatch strip reach below the board's top (55% of the height, minus 24).
- 11770-11775, `BoardShelvesHigh`: with one panel, shelves are at most 45% of the height minus the board's chrome.
- 12224 and 12774: `406` becomes `BoardBeside()` in the TROOPS columns and the BUILD board's Beside.
- 12240-12244 and 12819-12832: which other board a town has (BUILD: `bPlotsMine` and Boards; TROOPS: any option that is
  not a fort or a work, and UnitBoard).
- 13946: the lesson note reckons the one-panel ledger's width as the screen's.
- 14229-14312: `SmallMapFoldButton`, `SmallMapTab`, `CompassNeedle`, `Compass`.
- 24813: `DispatchPiece`, `OnePanelEyeFor`.

`Source/TheaterCommand/Release2Ship.cpp:196`: the `onepanel` row (EKind::Variable, ON, `tc.UI.OnePanel`), after calmlook.

`Source/TheaterCommand/Campaign/CampaignStepPlayer.cpp:1123-1131`: `key e` / `key q` turn the view 45 degrees
(`RotateBy`, as a held E or Q does), so a picture can show the compass.

`Tools/map_feel/screen.steps.txt`: the pictures below.

## Unsure (check on the first Mac build)

- `SBorder`'s default padding is `FMargin(2.0f)` from memory. The one-panel OFF branch of the ledger's
  `Padding_Lambda` returns that, to keep today's layout. If 5.8's default differs, the OFF ledger moves by a pixel or two.
- `SBorder::BorderImage_Lambda` (precedent at HUD 6887), `SBorder::Padding_Lambda` (7798),
  `SBox::Width/HeightOverride_Lambda` (8808), `SButton::ToolTipText_Lambda` (8457 and later), and
  `SOverlay::Slot().Padding(TAttribute<FMargin>::CreateLambda)` (7043) are each copied from those uses.
- `GetPawn()` called inside a const member (`GetViewTurn`), with `Cast<ACampaignCameraPawn>` assigned to a const
  pointer. `AController::GetPawn() const` should allow it.
- `FParse::Value(..., FString&)` with its default `bShouldStopOnSeparator`.
- `TownTab->GetDesiredSize().X` while the tab is collapsed. It reads 0 or a stale value, so `BoardBeside` takes at
  least 260.
- `static constexpr float` locals (`Across`, `Ring`) used inside a `[this]` lambda without being captured.
- The compass needle's sign: `-GetViewTurn()`, on the reading that E (positive yaw) turns the view right, so north
  moves left on the screen. If the needle points the wrong way in picture 036, flip the sign in `CompassNeedle` (HUD
  14271) only.
- `-Wshadow` (UE's shadow-variable errors on clang): I checked the new local names against the class members and the
  namespace globals. No clash found, but the check was done by eye and grep.
- The ▲ / ▼ on HIDE and the tab use `▲` / `▼` in Font Bold 9, as the HUD already does at 10000.
- DoorStyle's 23 px rounded brush on a 38 px button: it should read as a circle, but it may read as a rounded square.

## The pictures (`Tools/map_feel/screen.steps.txt`, Sweden September 1939, seed 1, 1441 by 878)

Run with the release 2 ship list, or `-TheaterOnePanel -TheaterBoards -TheaterUnitBoard`, plus
`-TheaterShots=<folder> -TheaterSteps=<file>`. A picture run starts at MEDIUM with the small map open and the compass
on. `-TheaterR2Without=onepanel` gives the before pictures.

- 001-002: the opening, then the flight skipped.
- 003: the bare map at MEDIUM. The top bar, small map, buttons and date card are all 4/5 of before. HIDE stands beside MAP VIEWS.
- 004-006: BUILD for Stockholm. The board is low and wide between the margins, at most ~45% of the height, and its
  shelves scroll. The STOCKHOLM … OPEN tab is at the bottom left and the card is hidden. The map slides until
  Stockholm stands clear above the board (by 005 or 006). SHOW TROOPS is on the board's head.
- 007-008: SHOW TROOPS. Stockholm's TROOPS board is in the same place, with SHOW BUILD on its head and the card still folded.
- 009: MONEY. The ledger lies low along the foot with no grey veil over the map, and the bottom-left tab is gone.
- 010-011: the ledger closed, then the town let go.
- 012: HIDE pressed. Only a ~150x26 (at LARGE; ~120x21 at MEDIUM) `SMALL MAP ▼` tab is at the top right, and the
  five buttons are gone.
- 013: the tab pressed. The small map and its buttons are back.
- 014-016: MENU, OPTIONS, scrolled to Screen size MEDIUM, The small map in the corner OPEN, The compass ON.
- 017: Screen size reads SMALL and the menu itself is at 2/3.
- 018-020: back on the map at SMALL, with BUILD open and the town slid clear.
- 021-027: the same at LARGE. It should match today's pictures except for the low board.
- 028-034: the same at MEDIUM again.
- 035: the board and the town put away.
- 036: the view turned 45 degrees right. The compass stands left of the small map's top with its needle and N pointing north.
- 037: the compass pressed. The view is back at north, the tilt is unchanged, and the compass is gone.

## Layout risks a Mac picture must check

- MEDIUM and SMALL legibility: SmallCaps at 2/3 on the Air's retina. Check the town tab's OWNER line and the board's
  card prices at SMALL.
- The bargain seals (`BargainLayer`, `Local.Y/900`) and the edge news measure their own scale. They do not follow
  Screen size; see whether they now look big beside a MEDIUM frame.
- One-panel board top: `BoardShelvesHigh` caps the shelves at 45% minus 120 frame units of chrome. If the board's own
  padding differs, the board may stand a little over 45%. It must not reach the top bar or the dispatch strip.
- BoardRight with one panel runs to the right margin when the small map ends above the board's top. At SMALL with the
  small map open, check that the board does not slide under the small map's buttons.
- The eye slide (`FrameTownClear`) acts only when the town lies under a panel, and only within 4 s of the board opening.
  If the flight is slow, it may not happen: compare 005 with 006.
- The lesson note (`PlaceLessonNote`) may stand over the low board. Lesson pointers aimed at the card's TROOPS / BUILD
  tabs point at a folded card.
- The one-panel MONEY board's clear area above it: (joined in the thread's merge) a click there now puts the board
  away, as a paper is set aside (the ledger's full-screen SBorder's OnMouseButtonDown, below the board's top: the
  board's own clicks stop at it as before). The map is not live while the board stands (IsTableBusy), so the click
  only closes it. Check on the Mac: a click above the board closes it, a click on the board does not.
- With the small map folded, its pulsing rings (the enemy's month near you) and corner pings are not shown. The tab
  carries no sign of them.
- With one panel OFF and a town's board beside the small map, the compass hides so that it does not sit on the board.
- The "?" help corner hides while a one-panel board stands.
- HIDE narrows MAP VIEWS (theatre layout) and CAPITAL / MAP VIEWS (world layout) by ~60. Their words must not be cut.
- A Screen size change bumps the panel revision, so the boards are laid out again. Other measured layouts (army tray
  rows, the options grid) settle a frame later: watch for a one-frame jump in 017.

## Memory

None used.
