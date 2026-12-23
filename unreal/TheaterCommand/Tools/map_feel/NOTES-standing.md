# Each town's standing (release 2, tc.Map.TownStanding)

Brian, 16 December 2026: "also its hard to see the size or value of a city, should we do a number which represents
size". He was offered "A 1 to 9 worth tag on every city, with notches for its factories" (against showing the monthly
income) and said yes. Background: the campaign audit, section 6 "City size and value".

Switch: `tc.Map.TownStanding` (default 0), launch word `-TheaterTownStanding`, ship row `townstanding` (ON, right after
`smoothmonth`). With it off, nothing is drawn or asked differently. "Before" pictures: the same run with
`-TheaterR2Without=townstanding`.

## The rule, for a reader who is not a programmer

Every town gets one number from 1 to 9. Take what the town pays its own country each month. If you know the town is
damaged, take off the damaged share. Add 40 for each of its victory points. Then count how many of these eight marks the
total reaches: 25, 60, 120, 200, 300, 450, 650 and 850. The standing is 1 plus that count. A factory pays 100 a month
and a seat of government 200, so factories and the capital are already in the pay. The marks are fixed. A 5 in Sweden
means the same as a 5 in the Ukraine, in 1939 and in 1944, and the number moves only when the town itself changes: it
builds up, gets bombed, or loses its government. The hover line gives the figures it comes from.

The rule lives in one header, `Source/TheaterCommand/Campaign/TownStanding.h`. It is plain C++ with no engine types.
It was built with g++ and clang (`-Wall -Wextra -Wshadow -Werror`) and checked against a throwaway script's figures for
all 375 provinces of the 1939 chart: no mismatches.

### Why this rule and not the audit's

The audit suggested rank (0 to 5) + up to 2 for industry + 1 + 1 for a capital. I tried it on the September 1939 data
(the grand campaign's pay, `budget.json`). It failed in three ways:
- No town came out at 3. One factory pays 100, which jumps the rank by two, and then the industry bonus adds one more.
- Victory points did not count at all. Narvik (2 VP) and Ankara (2 VP) came out at 1, the same as an empty forest.
- The capital was counted twice, because its pay already includes the seat's 200. Stockholm came out at 7.

Adding 40 per victory point to the pay and using eight fixed marks fixes all three. It also needs no data the 3D game
lacks. The building levels the audit wanted are not in the view for every town, so factories (already in the pay) stand
in for them.

Spread on the 1939 chart (375 provinces): 1: 188, 2: 50, 3: 35, 4: 33, 5: 29, 6: 24, 7: 10, 8: 2, 9: 4.
- 9: Berlin, Moscow, Paris, London. 8: Essen, Warsaw.
- Small countries' capitals: 5 or 6.
- Within each country the numbers differ. Germany has 1 to 9, the Soviet Union 1 to 9, France 1 to 9, Britain up to 9,
  Italy 1 to 7, Sweden 1, 2, 3, 4, 6, Norway 1, 2, 3, 6, Finland 1, 2, 3, 6, Turkey 1, 2, 3, 6.

### Example towns (September 1939, grand campaign pay)

My script worked out the pay from `regions.mjs` and `budget.json`. The rules' own figures on the world chart can differ
by a few points: the rules apply cuts of land and the far-side shares, and my script does not.

| Town (province) | Owner | Size | Pays | Factories | VP | Pay + 40·VP | Standing |
|---|---|---|---|---|---|---|---|
| Berlin | GER | capital | 630 | 4 | 6 | 870 | **9** |
| Moscow | SOV | capital | 830 | 6 | 8 | 1150 | **9** |
| Paris | FRA | capital | 630 | 4 | 8 | 950 | **9** |
| London | UK | capital | 642 | 4 | 8 | 962 | **9** |
| Essen (Ruhr) | GER | city | 530 | 5 | 4 | 690 | **8** |
| Warsaw | POL | capital | 430 | 2 | 6 | 670 | **8** |
| Rome | ITA | capital | 330 | 1 | 6 | 570 | **7** |
| Gorky | SOV | city | 430 | 4 | 3 | 550 | **7** |
| Stalingrad | SOV | city | 330 | 3 | 3 | 450 | **7** |
| Leningrad | SOV | city | 324 | 3 | 4 | 484 | **7** |
| Hamburg | GER | city | 242 | 2 | 2 | 322 | **6** |
| Prague (Bohemia) | GER | city | 310 | 3 | 1 | 350 | **6** |
| Milan (Lombardy) | ITA | city | 330 | 3 | 2 | 410 | **6** |
| Birmingham (Midlands) | UK | city | 330 | 3 | 2 | 410 | **6** |
| Stockholm | SWE | capital | 318 | 1 | 3 | 438 | **6** |
| Oslo | NOR | capital | 222 | 0 | 3 | 342 | **6** |
| Helsinki | FIN | capital | 212 | 0 | 3 | 332 | **6** |
| Istanbul | TUR | capital | 210 | 0 | 3 | 330 | **6** |
| Cologne (Rhineland) | GER | city | 218 | 2 | 2 | 298 | **5** |
| Maikop | SOV | town | 160 | 0 | 1 | 200 | **5** |
| Gothenburg | SWE | town | 118 | 1 | 1 | 158 | **4** |
| Lulea (Norrbotten) | SWE | town | 112 | 1 | 1 | 152 | **4** |
| Bielefeld (Westphalia) | GER | town | 118 | 1 | 0 | 118 | **3** |
| Gavle | SWE | town | 112 | 1 | 0 | 112 | **3** |
| Narvik | NOR | city | 18 | 0 | 2 | 98 | **3** |
| Ankara | TUR | city | 10 | 0 | 2 | 90 | **3** |
| Petsamo | FIN | town | 22 | 0 | 1 | 62 | **3** |
| Malmo (Scania) | SWE | town | 18 | 0 | 1 | 58 | **2** |
| Bergen | NOR | town | 18 | 0 | 1 | 58 | **2** |
| Izmir | TUR | town | 10 | 0 | 1 | 50 | **2** |
| Falun (Dalarna) | SWE | village | 12 | 0 | 0 | 12 | **1** |
| Turku | FIN | village | 12 | 0 | 0 | 12 | **1** |

Damage moves the number. Essen at 50% damage drops to 6, and at 80% to 5.

In a history scenario (not the grand campaign), the rules' pay is factories × 100 only, so every number is lower. The
marks stay the same.

## What changed (file:line, at the commit)

- `Source/TheaterCommand/Campaign/TownStanding.h` (new): `TheaterTownStanding::Of`, `Hollow`, `Points`, the marks, and
  the limits `MostNotches` 6, `BareFrom` 5 and `BareMost` 40.
- `Campaign/CampaignView.h:2376`: `FTownInfo` gains `Factories` and `VictoryPoints`, both -1 where unknown.
- `Campaign/CampaignSession.cpp:4219`: `Towns()` reads the rules' `factories` and `vp`. The rules' `TownView` already
  sends them. No rules change.
- `Campaign/CampaignPlayerController.h:546`: `FTownPlate` gains `Standing`, `StandingMove`, `StandingMetal`,
  `StandingFactories`, `StandingHollow` and `bStandingBare`. `:562` adds the new struct `FTownStandingRow`. `:1342`
  declares `IsTownStandingStyle()` and `TownStandingLine()`. `:2550` declares `NoteTownStanding`, `ForgetTownStanding`,
  `PutTownStanding`, `TownStandingRows`, `TownStandingTurn` and `TownStandingHuman`.
- `Campaign/CampaignPlayerController.cpp`:
  - `:2609`: the CVar and `IsTownStandingStyle()`, in the pattern of `tc.UI.OnePanel`.
  - `:1830`: `EnterCampaign` starts the standings afresh.
  - `:14341`: `ShowWarRest` calls `NoteTownStanding`.
  - `:4786` to `:4880`: `GetTownPlates` fills each plate's tag and gathers the bare tags.
  - `:5108` to `:5250`: `ForgetTownStanding`, `NoteTownStanding`, `PutTownStanding` and `TownStandingLine`.
  - `:9609`: the hover tip's line.
- `Campaign/CampaignHUD.cpp`:
  - `:4409` to `:4531`: the tag's tools (`StandingTagSize`, `DrawStandingTag`, `DrawBareTag`).
  - `:4907`: the bare-tag branch.
  - `:5120`: the tag's room on the plate.
  - `:5172`: a crowded plate keeps a bare tag.
  - `:5190`: the tag is drawn.
- `Source/TheaterCommand/Release2Ship.cpp:199`: the `townstanding` row, right after `smoothmonth`.
- `Tools/map_feel/standing.steps.txt` and this file.

## Design decisions

1. **One number, fixed marks.** See above. The marks are fixed rather than percentiles of what is on screen, so the
   number means the same everywhere and only moves when the town changes.
2. **Data and how often it is asked.** The rules' `towns` list is asked once a month: in `NoteTownStanding`, from
   `ShowWarRest`, at the first picture of a new month or of a war. It is never asked per frame. The map's own `Towns`
   (set once, `Map->SetTowns`) is left alone. Every picture of the war then works the 2,000-odd standings out again from
   the cached rows and the view's damage. That is a plain loop with no allocation and no rules call. The plates read
   `TownStandingRows[Region]` as they are gathered: O(1) per plate.
3. **Whose towns.** Every town gets a tag: his own, his allies', his enemies' and neutrals'.
   - Pay, factories and victory points are public in the rules. The rules list every town's worth, and today's hover tip
     and wealth view already show them for any town.
   - Damage is the exception. The rules' list holds every town's damage, but another country's ruins are only shown to
     him through his intelligence. So the damage the tag uses is taken from the view's `Glance` (his own towns and
     spied ones), exactly as the plate's wrench shows it. A foreign town he has no eyes on shows its full standing and
     all-solid notches.
4. **The tag.** It is a small rounded plate of metal, left of the name plate, its top 3 units below the plate's top, on
   a short cord from a punched hole at its top right to the plate's left end beside the holder's stripe. This is our own
   design: an inventory tag on a crate, not a banner.
   - Metal: iron `#55595C` for a village, steel `#A3ABB0` for a town, the HUD's `Brass` for a city, and its
     `BrightBrass` for gilt on the capital, whose cord is red `#9C2B22`.
   - Numeral: the typewriter's bold (`Typed`), dark on light metal and cream on iron.
   - Sheen: a light line along the top.
   - Notches: dark cuts in the foot. Hollow ones (an outline with metal inside) stand for factories out of use: the
     damaged share of them, rounded, and at least one if the town is damaged at all. They are counted from the right.
     More than six factories show as six and a small cross.
   - No victory-point mark: the hover line says it, and it would clutter.
5. **Room.** The plate's crowding box and its army-flag stepping both reach over the tag, so no other name, badge or
   army flag lands on it. The order badge (above, from the plate's left edge) and the city-at-a-glance plate (below, from
   the plate's left edge) are both right of the tag, so the damage, garrison, works and order marks are never covered.
   Airfield, harbour and seal badges keep today's behaviour: they check only the frame.
6. **Bare tags from far off.** A town of standing 5 or more keeps its tag alone, on a short cord to a pin in its
   holder's colour, in two cases:
   - It is not named at this height. `GetTownPlates` tiers it out (beyond 12,500 only capitals; 5,500 to 12,500 no
     tier-2 places).
   - Its name plate is crowded out on the screen.

   At most 40 show at once. `GetTownPlates` hands over the 40 highest of those in view: all the 9s, then the 8s, and so
   on, with ties at the cut in the map's own order. The HUD counts every bare tag it draws, including the crowded-out
   ones, against the same 40. A bare tag is never drawn over a name, a badge, an army's colours or the frame, and it is
   handed over after the name plates so a name always wins the room. 40 is enough for all of Europe's 5+ towns that are
   not capitals: about 35 on the 1939 chart.
7. **Rise and fall.** At each new month, what each town stood at as the last month ended is kept on the controller
   (`FTownStandingRow::Last`).
   - In the month it rose, the numeral is green (`#245C20` on light metal, the HUD's `Gain` on iron) with a small
     up-chevron over the tag. In the month it fell, it is red (`#8C2F22` on light metal, or `Alarm` on iron) with a
     down-chevron.
   - It resets with a war begun or read in (`EnterCampaign` calls `ForgetTownStanding`), with a month that does not
     follow the last, or with another country's war. No mark shows in the first month.
8. **Hover.** Plates take no hover today: the tip follows the province under the pointer, and `TownPlateBoxes` only
   keeps the paper card clear of its plate. So the line goes into the province's tip, as its second line, in place of
   the old "pays N · factories · oil · harbour" line. Example: "Gothenburg · standing 4 · town · pays 118 a month ·
   1 factory · 1 victory point". It adds "(up from 3 this month)" when the standing moved, ", 20% of it wrecked" and
   "(1 out of use)" where damage is known, and oil and harbour where the province has them. Where the paper card shows,
   the existing code folds that line into the card's foot. The bare tags join `TownPlateBoxes`, so the paper card also
   stands clear of them.
9. **Sizes.** The numeral's size in the frame's units is `clamp(9.7 / Geometry.Scale, 11, 16)`. Courier Prime's
   figures are about 0.93 of the size tall, so the figure stays at about 9 of the window's pixels or more. At
   MEDIUM/SMALL in Brian's 878-high window (Scale about 0.72 and 0.60) the size is about 13.4 and 16. At LARGE it is
   the floor, 11. The notches scale with it (2.4 × 3 units at size 11). The tag is 9 units wider than a figure, or wider
   where six notches need it: about 18 to 30 units.

## Frame rate (the fanless MacBook Air)

- **Gathering the plates (per frame).**
  - One bool, and an O(1) row lookup per plate.
  - The bare candidates live in a `TInlineAllocator<160>` array on the stack, as `FarKept` does. They are projected
    once, already in the plate loop, only for spots that were skipped and are standing 5 or more.
  - The top 40 are picked with a 10-bucket count, with no sort.
  - Up to 40 extra `FTownPlate` go into the `Out` array the plates already use.
- **Painting (per frame).**
  - One font measure of "8" per paint.
  - Per tag: 4 boxes, 1 text, 1 line, plus 1 box per notch. That is about 10 draw elements, against the plate's 3 to 5
    and the glance plate's 10+.
  - The cords and marks reuse one `TArray<FVector2D>` per paint. `MakeLines` copies it, as every existing line does.
    That is one small allocation per frame for that array, then no growth.
- **Not per frame.** One rules call (`towns`) a month. One loop over the regions per picture of the war.
- **Switch off.** One CVar read in `GetTownPlates` and one in the HUD paint. No measure, no rows, no rules call.

## Calls I am least sure compile first time

- `CampaignHUD.cpp:4419`: `const double StandingUnit = StandingSize / 11.0f;` (a float into a double: fine, but
  noted).
- `CampaignHUD.cpp:4421`: `FVector2D(Measure->Measure(TEXT("8"), StandingFont))`. The same form is used elsewhere in
  this file.
- `CampaignHUD.cpp:4422`: `static const FSlateColorBrush StandingSolid(FLinearColor::White);` inside the plates'
  `OnPaint`. The same form is used in this file's other `OnPaint`s.
- `CampaignHUD.cpp:4455`: `(Face + (FLinearColor::White - Face) * 0.35f).CopyWithNewOpacity(0.8f)`, which relies on
  `FLinearColor`'s `+`, `-` and `* float`.
- `CampaignHUD.cpp:4458`: the chained ternary of `const FLinearColor` names (`Gain`, `Alarm`) and `FLinearColor`
  temporaries.
- `CampaignPlayerController.cpp:4791`: `TArray<TPair<const ACampaignMapActor::FPlateSpot*, FVector2D>,
  TInlineAllocator<160>>`, with `.Add(TPair<...>(&Spot, BareAt))`.
- `CampaignPlayerController.cpp:5154`: `Town.Size.Equals(TEXT("capital"), ESearchCase::IgnoreCase)`.
- `TownStanding.h`: `constexpr` functions with nested ternaries and an `inline` loop. They pass g++ and clang with
  `-Wall -Wextra -Wshadow -Wconversion -Werror`.

## What each picture must show (standing.steps.txt)

- **001 to 003.** Germany, September 1939. The opening is skipped and nothing is in hand.
- **004.** Germany from high up (about 14,000 away). Capitals named with tags: Berlin a gilt 9 with four notches and a
  red cord, Warsaw a gilt 8. Bare tags where no name shows: Essen 8 (brass, five notches), Hamburg, Prague and Vienna 6,
  Cologne, Frankfurt, Munich, Leipzig and Stuttgart 5. No bare tag under 5. None over a name or the frame. At most 40.
- **005.** The Ruhr close to. Essen 8 with five notches, Cologne 5 with two, the Saar 4, Bielefeld a steel 3 with one.
  Tags left of each name, never over the glance plate's marks, the order badge or another name.
- **006.** The tip on the Ruhr, second line "Essen · standing 8 · city · pays 530 a month · 5 factories · 4 victory
  points". The pay may differ a little: the rules' figure stands.
- **007 and 008.** Berlin close to: the gilt 9, the red cord, the star and the name. The tip says "Berlin · standing 9
  · capital · pays 630 a month · 4 factories · 6 victory points".
- **009.** Sweden from the working height:
  - Stockholm: gilt 6, one notch.
  - Gothenburg and Lulea: steel 4, one notch each.
  - Gavle: steel 3, one notch.
  - Malmo: steel 2.
  - The forest villages: iron 1 with a cream numeral and no notch.
  - Oslo: a gilt 6, if in view.
- **010 and 011.** Gothenburg close to, and its tip: "Gothenburg · standing 4 · town · pays 118 a month · 1 factory ·
  1 victory point".
- **012 and 013.** Vienna, and Newcastle in Northumbria, close to: the two places where the Mac's pictures of 22
  December 2026 showed a town's tag across an airfield's badge. The badge whole, the town's plate with its tag beside
  or under it, neither over the other; no tag over a harbour's badge. They come before the month ends, so that
  nothing of October lies over them.
- **014 to 016.** The month ends on the second press: a run of steps is asked as the player is, so 014 shows "11
  ARMIES WAIT" on END THE MONTH, still in September. 016 is October 1939 from high up. Any town whose standing moved
  has a green numeral with an up-chevron, or a red one with a down-chevron. Most will not have moved, and none moving
  is also right if nothing grew or was ruined. Note that Warsaw changing hands does not change its pay or points, so
  its number does not move just for being taken. It loses the gilt (and the seat's 200) only if the rules stop
  calling it a capital.
- **SMALL and LARGE.** The same file once more with `-TheaterScreenSize=small`, and with `=large`: no step can press
  the Screen size row (OPTIONS inside a war shows eight rows and pages the rest). At SMALL the numerals in 005 are
  still at least about 9 pixels high: measure one on the picture; the tags are still clear of the plates' marks. At
  LARGE the tags are at their smallest in the frame (numeral size 11).
- **Before pictures.** The same file with `-TheaterR2Without=townstanding`: names alone and the old "pays N ·
  factories" tip line.

## Left out, and why

- **The building levels in the number.** They are not in the view for every town. The factories are already counted
  in the pay.
- **A victory-point mark on the tag.** It would clutter. The hover line says it.
- **Hover on the tag itself.** The tip follows the province under the pointer. Making plate boxes catch the pointer
  would make the tip and the click disagree (the click goes to the 3D ray's province). So the line is in the province's
  tip instead.
- **Sorting the TOWNS list and the BUILD board by standing.** That is in the audit, but not asked for here.
- **A switch turned on in the middle of a war.** The tags appear at the next picture of the war, the next order or
  month, because the rows are filled in `ShowWarRest`.
