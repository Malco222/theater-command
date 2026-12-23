# Less on the map: a slim top bar, a small province card, and three faults

Brian, 16 December 2026: "the UI bars are big and hard to see the map some times", "its still very big and cluttered".
Nothing here has been compiled or seen on a Mac yet.

| Switch | Ship row | For a run | Off |
|---|---|---|---|
| `tc.UI.SlimBar` | `slimbar`, ON | `-TheaterSlimBar` | the tall round doors, GUIDE and MENU, as before |
| `tc.UI.SmallCard` | `smallcard`, ON | `-TheaterSmallCard` | the whole province panel every time, as before |

The three faults have no switch. Rules and data: not touched. Before pictures: `-TheaterR2Without=slimbar,smallcard`.

## What each picture must show

It stands over each step in `slim.steps.txt` (Sweden) and `slim-ger.steps.txt` (Germany). In short:

| Subject | Sweden | Germany |
|---|---|---|
| The slim bar | 002 | 002 |
| Its MENU open | 003 | 003 |
| YOUR GENERALS on FORCES | 005-006 | |
| The small card | 009-010, 017, 019 | 005-006 |
| MORE, and LESS on the panel | 011-012 | 007-008 |
| The BUILD board and the tips | 013-016 | 009-012 |
| THE HOME FRONT's town lines | 021 | 013 |
| CAN BE BROUGHT DOWN on its button | 025 | |

## How it behaves

- The bar's MENU folds at a click anywhere, at Esc, and when a screen opens over the map. Its tally adds the secret
  service's news and the lessons put off. The keys (1, 2, 3, 4, 5, L, H) are as they were.
- A newly picked province opens small. MORE opens the whole panel; so does anything that asks for one of its tabs. LESS
  folds it back. The panels of fleets and air fleets are always whole.
- The chief's tips step aside while a panel along the foot (small card, whole panel, town board, town bar, tray) would lie
  over them, or a room is open in the middle, and come back after. The tips are hidden, not moved.

## Older step files

`press MENU` then `press OPTIONS` still reach OPTIONS. A file that presses a tab of the province's panel by a word the small
card has not (PROVINCE, AT A GLANCE) needs `press MORE` first, or `-TheaterR2Without=smallcard`.
The slim doors carry words, the round ones did not: `press BUILD` now finds the top bar's BUILD first, `BUILD#2` the card's.

No step shows the two new rows on OPTIONS ("Map: a slim top bar", "Map: a small card for a province"): `scroll-to` finds
only words on buttons, and theirs say ON.

## Calls these files did not use before, or used differently

No new `#include`. All in Campaign/CampaignHUD.cpp:

- `PlaceLessonPointer`: an `if` with an initialiser holding a `TSharedPtr` (C++17). The least usual line here.
- `SlimMenu`'s slot: `SBorder.Padding_Lambda` returning an `FMargin` from a member (`SlimMenuPlace`).
- `SlimRow`: a ternary slot, `StaticCastSharedRef<SWidget>(SNew(SLineIcon)...)` or `SNullWidget::NullWidget`.
- `SlimTally`: a `TFunction<int32()>` that may be null, tested before it is called.
- `LayOutSmallCard`: `(test ? ToBuild : ToRaise) += 1`.
- The province's panel: its content now stands in an `SOverlay`, for LESS.
- The options button: `Justification(Center)` with `WrapTextAt(126)`.
- `AdviserCovered`: `FBox2D::Intersect` in a const member that keeps the box's last height in a mutable double.

## Layout risks to look for

- At LARGE (about 1297 wide) the slim row and the date card are closest. Reckoned about 540 wide against 648 before.
- LESS lies over the top right of the town's picture; a long province name could run under it.
- The tips are 360 wide. Tall tips and the whole panel overlap at LARGE, so there the tips are away whenever the panel is up.
- `WrapTextAt(126)` applies to every options button: other long words may take two lines and make their row taller.
- THE HOME FRONT: a town with `pays` on its second line has a taller row. The measure is 203 of the column's 214.
- The tips may take one frame to go after a board opens.
