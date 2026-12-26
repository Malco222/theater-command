# The smooth end to the month (release 2, month/work)

Brian, 16 December 2026: "i want the overall campaign game play to be world class and easy, intuitive, and fun. right
now its very choppy, clunky, and hard to navigate and get really emouresed in it". The campaign audit
(campaign-revamp/audit.md, section 1) counted 6 to 8 beats in up to about 45 s after END THE MONTH: a frozen wait, a
hurried tour of the moves near him, a notice line, a 30 s sea film that starts by itself, a READY plate that stands 11
to 17 s, and a blocking question card when front armies have no orders (Enter on it is SHOW ME, so ending the month
takes a click). The aim: one Enter, about 8 seconds of calm, then he can act.

Behind `tc.UI.SmoothMonth` (default 0; `-TheaterSmoothMonth` for a run; ship row `smoothmonth`, Variable, ON, directly
after `trackpad` in Release2Ship.cpp:197-198). Off: every behaviour exactly as before (each new branch tests
`IsSmoothMonthStyle()` or a member that only the switch ever sets).

Nothing here was compiled: there is no Unreal compiler in the cloud. No picture has been seen.

## What changed (file:line on month/work)

PC = Source/TheaterCommand/Campaign/CampaignPlayerController.cpp, PCH = its .h, HUD = Campaign/CampaignHUD.cpp.

- **The switch.** `CVarSmoothMonth`, the tour's constants (`SmoothTourGlide` 3.75, `SmoothTourStops` 3,
  `SmoothStopLeast` 2.6 s, `SmoothTourSeconds` 8 s) and `IsSmoothMonthStyle()` at PC:2288-2312, in the pattern of
  tc.UI.SeaWaits just above; `EndSmoothGlide()` PC:2314. Declarations PCH:891-905 (public: `IsSmoothMonthStyle`,
  `SayMonthReady`, `IsEndNudged`, `GetEndNudgeCount`) and PCH:2169-2189 (private helpers and members).
- **Ship row** `smoothmonth`, Release2Ship.cpp:197-198.

### 1. Night falls at once
- `EndMonth`, PC:15286-15299: with the switch on, `SetMonthsEnd(true)` over `TActorIterator<ACampaignEnvironment>` right
  after `bMonthTurning = true;`, before `Session->EndMonthAside(...)`. Also clears the nudge.
- Every way out reaches morning: `MonthPlayed` -> `MonthAnswered` -> either the tour (whose end is `FinishMonth`) or
  `FinishMonth` at once (no steps, his country fallen: FinishMonth handles `Month.Fallen`). A scramble card
  (`OfferScramble`) leaves the dusk standing while it waits (that reads as evening, deliberately); every answer to it
  (`AnswerScramble` -> `LeaveScramble`/`ScrambleHandBack` -> `TakeScrambleAnswer`) comes back through `MonthAnswered`.
  The two exits that do not reach FinishMonth: a war begun or read in before the answer lands, and
  `TakeScrambleAnswer`'s early return when there is no session or no map. For both, `EnterCampaign` now (switch on)
  calls `SetMonthsEnd(false)` (PC:1850-1867).
- A run that takes pictures plays the month inside the press: dusk and morning fall in the same call, nothing to see.

### 2. A calm, short tour of the moves near you (bWatchNear only)
- `MonthAnswered`, PC:15384-15450: `PickNearStops()` (switch on) before the stop loop; the loop now runs by index and
  counts/places only `IsShownNearStep(i)` stops, so `NearCount`, `NearStopPlaces` and `NearStopInks` (the "1 OF 3"
  heading, the corner pings, TAKE ME THERE's ink) match the stops shown. The eye: `SetHurry(false)` and
  `SetGlide(3.75)` for the near tour; any other tour keeps `SetHurry(true)` (and first ends a calm glide still running).
- `IsShownNearStep`, `NearStopRank`, `NearStopPause`, `PickNearStops`, PC:15936-16063.
  - Rank: 0 ground of his lost (an arrow Kind 1 with bTaken, not an ally's), 1 an attack on him (Kind 1) or his own
    corps falling back (Kind 2), 2 `Step.bMine` with raids or sinkings, 3 anything else (armies coming near, allies'
    battles). The 3 best by rank, earlier first among equals, then sorted back into the month's order.
  - Seconds: each stop's own reckoning (`NearStopPause` repeats WatchNextStep's formula and `TheaterEnemyMoves::Pause`),
    at least 2.6 s (1.8 s to read + about 0.8 s travel at the glide). If the stops' extra over 2.6 s exceeds what is
    left of 8 s, every extra is scaled by the same share. Logged: "Smooth month: N of M stops near him shown ...".
  - **Decision (the raid exception):** a stop with a raid on his own sky (`Step.bMine && Raids.Num() > 0`) keeps its
    6.0 s and is not scaled. `ACampaignMapActor::FlySortie` flights last 11 s (`FlightLasts`, CampaignMapActor.cpp
    ~15529) and strike over the target at about 0.49 of the flight (`Out` 0.44 plus 0.4 of the 0.12 turn), about 5.4 s;
    they are not cleared when the tour ends, so cutting the stop would not break them, but the eye would leave the
    bombers in mid-air and they would strike off screen while it glides home. The other stops then share what is left,
    each still at least 2.6 s, so a month with such a raid can run 6 + 2 x 2.6 = 11.2 s.
- `WatchNextStep`, PC:15717-15718: the skip loop uses `IsShownNearStep(WatchIndex)`; the steps passed over happened all
  the same (armies are seen where they were left when the next stop is shown; FinishMonth lays the table).
  (Since 26 December 2026, with `tc.Map.TrueFight` and `tc.Map.TrueFightMonth`: a month with an attack on him over land has at
  most two stops, the worst attack's first in rank, seen being fought for 3.8 s and then read for 2.2 s, and no raid on his
  own sky beside it: `NOTES-truefight.md`.)
  PC:15904-15909: the stop's pause is the picked stop's share (`NearPauses[NearShown - 1]`).
- `GetWatchHeading`, PC:16250-16255: with stops left out, "MOVES NEAR YOU · GERMANY · 2 OF 3 · 4 MORE ON THE MONTH'S
  CARD". HUD:7118-7133: the heading's text block folds at the notice gap less the plate's margins (52) and the flag (29),
  switch on only (WrapTextAt 0, no fold, with it off). It had no fold before: a heading wider than the gap was clipped.
- The glide home: `FinishMonth`, PC:16350-16360 starts a 1.5 s timer (`SmoothGlideUntil`) after its `GoTo` home;
  `PlayerTick`, PC:7870-7876 ends the glide then, or as soon as a mouse button is held or the map dragged.
  `EndSmoothGlide` never clears a glide while a moment at the front owns it (`bMomentOn` / `MomentGlideUntil`, the only
  other SetGlide user, StartMoment/EndMoment). The double click's `OpenGroundGlide` uses no SetGlide and is untouched.
  `WatchAgain` (PC:16287-16291) ends a calm glide still running before its hurried tour.
- Space / SKIP: unchanged (`SkipWatching` -> `FinishMonth`), so they end the tour at once; the eye then glides home.
  TAKE ME THERE (`SkipWatching` then a GoTo) also glides there calmly for 1.5 s.

### 3. The month at sea never starts by itself
- PCH:880-885: `HoldsMonthSea()` is also true whenever the switch is on, so `AMonthSeaScene::Tick` holds every month's
  scene behind THE MONTH AT SEA · WATCH. `IsMonthSeaOffered()` also hides the chip while the world plays the next month
  (`bMonthTurning`), as it already did during the tour (`bWatching`).
- The chip's life is unchanged (Battle/MonthSeaScene.cpp:64-75, 118-129, comment added at :121-123): offered each tick
  while a recording waits, taken down when `Waiting` is empty, reset as soon as the view's turn is not the recording's
  (the next month's end), and on a new war. One bool: it cannot pile up. A month with no scene has nothing waiting, so no
  chip. The seawaits row is not changed.

### 4. The armies-without-orders question no longer blocks
- `EndMonth`, PC:15210-15246: with the switch on, the first press (Enter or a click on the pill) does not raise the card.
  It puts down whatever is in hand, arms `EndNudgeSince` / `EndNudgeCount` and plays a soft click (`click` at 0.4).
  The next press, after a 0.5 s guard (held or doubled keys), ends the month. Still once a month (`EndAskedTurn`), still
  off with Options' "ask at the month's end" (`bAskAtMonthsEnd`). The nudge is not in `IsTableBusy`,
  `IsBusyForSteps` or any `EndAsk.bVisible` test: the map stays live.
- Lapse, `PlayerTick` PC:7877-7889: after 6 s, or on a watch, the month turning, any card/page (`IsTableBusy`), an order
  being answered, anything in hand, a new turn, the count of idle front armies changing, or the switch turned off.
- Tab: `NextArmy` PC:7449-7452 clears the nudge (it then goes to the first army that waits, as AnswerEndAsk(true) did);
  `TabKey` PC:5393-5395 starts the key guard (`KeyShutAt`) as it does for the card, so Tab then a hurried Enter does
  not end the month.
- The pill, HUD:15000-15046: the big line reads "3 ARMIES WAIT" (or "1 ARMY WAITS"); the small line "without orders. ENTER again ends the month, TAB shows
  them" folds at 172 inside the 246-wide pill (the ENTER key cap steps aside). The pill grows a line taller for the 6 s.
- **Decision:** the brief's single line "3 ARMIES WITHOUT ORDERS · ENTER AGAIN TO END · TAB TO SEE THEM" cannot fit the
  246-point pill at Serif 14 / Typed 9, so it is split across the pill's two lines.
- `-TheaterMonthNudge` (with the switch on) lets a run that takes pictures arm the nudge (PC:15222), in the manner of
  `-TheaterEndAsk` / `-TheaterWatchNear`: picture runs are never asked otherwise.

### 5. One plate as the month opens
- `FinishMonth`, PC:16504-16515: with the switch on, units ready (`bReadyDue`), a nation led, no scramble note, and
  nothing holding the screen (newsreel or year card, announcements, a battle, a face-off, the war prompt, the door, a
  page, or a month's card that will open), `SayMonthReady(View.Date, Warning)` replaces the "<date>. Your orders." line.
  Otherwise everything is as before (the month's line, then `SayReady` from PlayerTick). ScrambleNote's branch and
  sentence are untouched; seals, month card and newsreels untouched.
- `SayMonthReady`, PC:16151-16180: heading "OCTOBER 1939 · READY FOR ORDERS" ("· N NEW" for several); lines: the stock
  warning and alerts first, then up to 3 units, then "And N more"; stands 6 s + 1.5 s a line, at most 10 s; sets
  `ReadySaid`, so `CanShowReady` holds, the SHOW ME · G button shows and G walks the units (`ShowReady`, unchanged).
  `bReadyDue` goes false, so PlayerTick's `SayReady` and the picture-run `SayReady` at the end of FinishMonth do not
  repeat it. The siren for low stocks still sounds.
- **Decision:** a picture run gets the single plate too (FinishMonth says it at once there), so step 009 can prove it.

## Calls least sure to compile
- PC:16512 `Warning.TrimStart()` on a non-const local FString passed as `const FString&` (UE5's `TrimStart() const&`).
- HUD:7124-7133 and HUD:15021 `.WrapTextAt_Lambda(...)` returning `0.0f` / a float on an `STextBlock` in an AutoWidth
  slot (precedent: HUD:7142's notice line).
- PC:16025 `NearPicked.Sort()` on `TArray<int32>`; PC:16032 `TArray<bool>`; `NearPicked.Contains`.
- PC:15222 `FParse::Param(FCommandLine::Get(), TEXT("TheaterMonthNudge"))` inside an `else if` condition.
- PC:15239-15241 `PutDownAgent()` from EndMonth (private member, used in EnterCampaign).
- Inline PCH:881/885 use `IsSmoothMonthStyle()` and `bMonthTurning`, both declared later in the class (legal in a
  member function body).

## What each picture must show (month.steps.txt)
Run: `-TheaterShots=<folder> -TheaterSteps=Tools/map_feel/month.steps.txt -TheaterMonthNudge -TheaterSubScene=all`
with the ship list (or `-TheaterSmoothMonth`), at 1441 by 878.
- 008: no question card; the pill reads "N ARMIES WAIT" over "without orders. ENTER again ends the month, TAB shows them.", no ENTER
  cap, no grey over the map.
- 009: one plate, heading "<MONTH YEAR> · READY FOR ORDERS", unit lines, SHOW ME · G; no separate "Your orders." line
  (in a month with no units: the month's line as before; 016 and 018 give more months a chance).
- 010-011: THE MONTH AT SEA · WATCH under NEXT ARMY in a month with a scene, the scene not started; no chip without one.
- 012: the nudge again (a new month asks once). 013: Tab: the first idle army in hand, the pill back to END THE MONTH.
- 015: Enter ends the month at once (asked already this month).
- Before pictures: the same file with `-TheaterR2Without=smoothmonth`.

## By hand (unscripted play; these cannot show in a step run)
A step run is `bScripted`: the world's month is played inside the press and no tour is watched, and the step player
waits for any watch to end before its picture.
- **Dusk in the wait:** whole-world map, Germany 1941, END THE MONTH: the table should darken at once and stay evening
  through the 1 to 1.7 s wait, the tour and until the eye is home; then morning. Off: grey pill, light unchanged until
  the tour starts.
- **Calm tour:** Germany in a busy month (many neighbours): at most 3 stops, the heading "... 1 OF 3 · N MORE ON THE
  MONTH'S CARD", the eye easing (about a second) and never whipping; stops 2.6 s or more; about 8 s in all (the log line
  "Smooth month: ... s in all"); Space and SKIP end it at once; the glide home as calm. Sweden: one stop or none, short.
  A raid on his own sky: its bombers seen over the target before the eye moves on.
- **Nudge by hand:** a click on the pill within half a second of the first Enter does nothing; after it, ends the month.
  Give an order within 6 s: the nudge lapses and END THE MONTH returns.
- The photographer's `watch` shots with `-TheaterWatchNear` still tour (now with the calm pick when the switch is on).

## Risks
- The pill grows by a line while the nudge stands, nudging NEXT ARMY and the chips below it down for up to 6 s.
- Two raids on his own sky in one month keep 12 s; the 8 s budget is then exceeded (rare).
- Every other `Notify` wipes the single plate as it wiped the old one (`ReadySaid == NoticesSaid`).
- The calm glide (3.75) lags keyboard panning for up to 1.5 s after the tour (mouse drag ends it at once).
- `NearStopPause` duplicates WatchNextStep's pause formula: a later change to one must be made to the other.
- The heading's fold uses the same gap as the notice line; on a very narrow window it folds onto two lines.

## Seen in the existing code, not changed
- `EnterCampaign` sets `bWatching = false` but neither ends the dusk nor `SetHurry(false)` when a war is begun or read
  in during a watch (switch off); nor resets `bMonthTurning`.
- `TakeScrambleAnswer` returns without `FinishMonth` when the session or the map is gone, so the month is never laid
  (with the switch on the dusk would stand until EnterCampaign).
- The watch heading had no fold or clip guard (HUD:7120); `GetWatchHeading` was already near the gap's width for long
  names ("MOVES NEAR YOU · SOVIET UNION · 10 OF 12").
- `CanShowReady` depends on no other Notify coming: any later line takes away SHOW ME and the plate.

## 26 December 2026: never longer than nine seconds

Every raid on his own sky keeps its six seconds, so three of them made the tour eighteen, month after month, in Germany's
and the Soviet Union's long wars (found by the campaign map thread with Tools/map_fight). `PickNearStops` leaves a stop that
would bring the sum over `SmoothTourMost` (9.0) to the month's card, so one such raid is watched a month, the heaviest.
Tools/map_fight/run.sh, six whole wars, Germany's of 66 months the longest: 8.6 seconds at most (18.1 before), 6.0 in the
middle; its check "the watch is longer than nine seconds" stands for it.
