# Cards that say why (release 2, tc.UI.CardWhy)

Brian, 16 December 2026: "i still dont find an easy place to build units? also how do you build tanks and planes?"
(and, same day: "can cities with factories start building multiple factories so 2+ units can be made at a time?").

Switch: `tc.UI.CardWhy` (default 0), `-TheaterCardWhy` for a run, ship row `cardwhy` (Release2Ship.cpp:202, right
after `battleportraits`, EKind::Variable, ON). Off: every screen is exactly as before (each new widget, line and call
sits behind `IsCardWhyStyle()`; the arsenal head slot is collapsed; `LayOutBoardFrame`'s new `Leads` is empty and
`BoardLeadHigh` stays 0).

Rules files changed: **no**. C++ only. The one data read is `data/campaign/arsenal.json` (read-only, at first use).

## What changed (file:line, in the worktree as committed)

Source/TheaterCommand/
- Campaign/CampaignView.h:2007 `FArsenalOffer::At`, `Where` (the bridge already sent `at`, `where`; never parsed).
  :2448 `FProvinceInfo::Industry` (the bridge already sent `industry`).
- Campaign/CampaignSession.cpp:3934 Province() keeps `industry`; :4333 Arsenal() keeps `at`, `where`.
- Campaign/CampaignPlayerController.h:72 `FRegionPanelInfo::Industry`; :80 `ECardGo`, :90 `FCardFix`;
  :1311 public: `IsCardWhyStyle`, `CardFixFor`, `CardFamilyLine`, `GoCardFix`, `OpenTroopsBoard`, `RaiseSeveral`,
  `OrderFromArsenalTimes`, `Get/SetCardWhyLit`; :1344 private caches.
- Campaign/CampaignPlayerController.cpp:2540-3048 the whole block: cvar, `CardWhyBook` (arsenal.json), sentences,
  caches, `CardWhyTowns`, `CardFixFor`, `CardFamilyLine`, `GoCardFix`, `OpenTroopsBoard`, `RaiseSeveral`,
  `OrderFromArsenalTimes`. :17095 RefreshRegionPanel copies Industry.
- Campaign/CampaignHUD.cpp: 8628 arsenal head line slot; 10284 clears the lit works card when another province is
  picked; 11588/11645 `LayOutBoardFrame(..., Leads)` lines under the rule; 11853/11861 `BoardShelvesHigh` minus
  `BoardLeadHigh`; 11936-12032 `CardTimes`, `CardWhyLandSign`, `CardTimesRow`, `CardGoButton`; 12055 board setup;
  12325-12441 the TROOPS card (line, GO, x1 x2 x3, price times count, press through `RaiseSeveral`); 12469 board head
  lines; 12805/12976 BUILD board: factory works card in a brass frame; 14627-14775 `MakeOffer` (terms times count,
  plain line + GO instead of the italic line, x1 x2 x3 under corps cards); 14795 `LayOutArsenal` head lines;
  24947 members.
- Release2Ship.cpp:201-202 the row.

Tools/map_feel/cards.steps.txt (Sweden), cards-ger.steps.txt (Germany), this file.

## Decisions

- Factories a kind needs are not in the view. They are read from arsenal.json (`needs`; `air.ftr/bmr.factories`;
  `plans.great`), never from the rules' English. Unreadable file: the rules' own sentence, no button.
- This town's factories: the province's `industry` (Province()). The other town: the arsenal offer's `at` (where the
  rules would raise it). The country's best town: home towns ordered by map factories + works built, the first asked
  for its real `industry`.
- The factory works town: the first of up to eight home towns (most factories first) whose BUILD board has a
  `work:factory` card not on the NOT HERE shelf; its months from that card. No such town: no button.
- GO cases. Real: RAISE IT IN <TOWN> (offer `at` is another town), BUILD A FACTORY WORKS IN <TOWN> · N MONTHS (verified
  on its BUILD board), OPEN RESEARCH (the rules' sentence begins "Needs the technology"), BUY ABROAD (smaller power's
  fighter, only when the abroad page is offered and has a `surplus:buy:*:ftr` button). Everything else (men, siege,
  overseas, a small power's own works' month, money): the line only, no button. Money short: the saving line, no button.
- x1 x2 x3: the existing order pressed N times (`OrderInProvince` / `OrderArsenal`), stopping at the first refusal;
  the notice says how many. Men cannot be counted from the view, so x2/x3 are lit by money only. One card's count at a
  time (picking another resets it); a re-laid board starts at x1. Corps only on the arsenal (not air or ships).
- Builders-or-soldiers amber line: shown when the rule is on in this war and this month's land corps at the town
  (still cancellable ones) plus the count reach 2.
- SMALL screen size: only the first head line on the TROOPS board.

## Sentences (exact) and where their numbers come from

- "Needs %s here. %s has %d." (arsenal.json needs; Province().industry)
- "Needs a town with %s. Your best, %s, has %d." (needs; best home town's industry)
- "Short by %s: about %d month(s) of saving at +%s a month." / "Short by %s, and the treasury is not growing."
  (card cost - Treasury.Money; Treasury.Net in the grand campaign, else Gross)
- Buttons: "RAISE IT IN %s", "BUILD A FACTORY WORKS IN %s · %d MONTHS", "OPEN RESEARCH", "BUY ABROAD"; tooltip on the
  lit works card: "This is the factory works the locked card asked for."
- Heads: "Tanks need a town with %s." (or, 22 December, "Tanks need the technology %s and a town with %s." where the tank card is held by its technology as well, so head and card agree) / "Fighters need a town with %s, bombers %d." then " Your best is %s with %d"
  + ": build a factory works there." | ": build a factory works in %s." | "."; or " None of your towns has a factory"
  + ":" works part. Smaller power, both wings locked: the rules' own sentence(s).
- Stepper: "×1 ×2 ×3", "They form side by side.", "2 or more here this month delay this town's buildings a month."
  (board) / "2 or more at one town this month delay its buildings a month." (arsenal); notices "%d ordered, to form
  side by side. ...", "Only %d of %d could be ordered. ...", "Ordered, to form side by side: %s.",
  "Only %d of %d could be ordered: %s.", "That cannot be ordered now."

## Compile calls I am least sure of (no compiler here)

- CampaignHUD.cpp:14634 `TAttribute<FText>::CreateLambda` assigned over a constructed TAttribute.
- CampaignHUD.cpp:12338/12375 `SAssignNew(CardColumn, SVerticalBox) + SVerticalBox::Slot()...` inside a slot, then
  `AddSlot` after the card is built.
- CampaignHUD.cpp:11967 `const TFunction<int32()>&` / `TFunction<bool()>` params captured by value in `IsEnabled_Lambda`.
- CampaignHUD.cpp:12029 `STextBlock::Justification(ETextJustify::Center)` with AutoWrapText on a 100px card.
- CampaignSession.cpp:4333 `TryGetNumberField(TEXT("at"), int32&)` (null `at` leaves -1).
- CampaignPlayerController.cpp:2587 `FJsonValue::TryGetNumber(double&)`; :2601 `TryGetObjectField(const TCHAR*, ...)`.
- CampaignPlayerController.cpp:2575 `ResolveDataFile`: a packaged build may not carry data/campaign (then: rules'
  sentence only; the log says so).

## What each picture must show

See the comments in cards.steps.txt and cards-ger.steps.txt, step by step. In short: Stockholm TROOPS — locked armour
card with its line and a GO button, head line on tanks, x1 x2 x3 under orderable cards; the GO press lands on the BUILD
board with the factory works card framed in brass (or on the other town's TROOPS); the arsenal — head lines in cream,
locked cards' plain lines with GO buttons, x1 x2 x3 under corps; Berlin — no head lines, x2 doubling a price, two
engineers forming side by side. Before pictures: the same files with `-TheaterR2Without=cardwhy`.

## Layout risks

- TROOPS cards are 100px wide: a GO label such as "BUILD A FACTORY WORKS IN STOCKHOLM · 8 MONTHS" wraps to 3-4 lines
  and makes that card (and its row) taller; the shelves scroll, but at SMALL it may push the RAISE row past the fold.
- The x1 x2 x3 row is three buttons in 100px: tight at LARGE font sizes.
- Head lines take 20px each from the shelves (estimate; a wrapped line is taller than 20px and the board grows).
- Arsenal: the head line slot adds height above the columns; the 220px stepper under corps cards lengthens the army
  column.

## Not certain / to check on the Mac

- Which Swedish town (if any) has 2 factories in September 1939: decides RAISE IT IN vs BUILD A FACTORY WORKS.
- Whether "×2" on the first card is affordable for Germany in September 1939 (see cards-ger step 006).
- Bridge calls per refresh: up to 8 BuildBoard + Province calls when the stamp (human, turn, money, works going,
  orders, up) changes; cached otherwise.
