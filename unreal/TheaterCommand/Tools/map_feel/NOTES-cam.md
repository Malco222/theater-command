# cam/work: the map under the hand (tc.Map.Trackpad)

Brian, 16 December 2026, playing on his MacBook Air's trackpad: "not easy to move around the map". Everything here sits
behind one switch, `tc.Map.Trackpad` (Release 2 ship row `trackpad`, ON; `-TheaterTrackpad` for a run without the list;
`-TheaterR2Without=trackpad` or `-TheaterR2Off` for exactly the old behaviour). No key was added or changed. CampaignHUD.cpp
was not touched. Written without an Unreal compiler: nothing here has been built.

## What changed (paths under unreal/TheaterCommand/Source/TheaterCommand)

- `Campaign/CampaignPlayerController.h`
  - :16-27 `class IInputProcessor;` and `enum class ETableFingers { Slide, Pinch, Twist }` (plain enum, as Battle/SeaBattle.h has).
  - :1240-1261 public: `IsTrackpadStyle()`, `TakeTrackpad(Kind, Delta, bAlt, At)`, `WheelAt(Notches, At)`, `DoubleClickAt(At, OutWhy)`, `IsSlideZooms()`.
  - :1763-1783 private: `IsTableFreeToMove`, `TableUnder`, `ZoomToward`, `SlideTable`, `PixelsPerPoint`, `OpenGroundGlide`; members `Fingers` (the pre-processor), the gathered deltas, `bSlideZooms`, `LastClickSpot`, `bLastClickOpen`.
- `Campaign/CampaignPlayerController.cpp`
  - :27-31 includes: `Framework/Application/IInputProcessor.h`, `Engine/Engine.h`, `Engine/GameViewportClient.h`, `Widgets/SViewport.h`, `Widgets/SWindow.h`.
  - :46-141 `CVarTrackpad` (`tc.Map.Trackpad`, default 0); `OnOpenTable` (the event's point is in the game window, on the game viewport, under no `SCampaignOverlay` and no battle screen); `FCampaignFingers : IInputProcessor` (`HandleMouseWheelOrGestureEvent`: only gesture events; Scroll/Magnify/Rotate to `TakeTrackpad`; returns true only when the table takes it, so the wheel Slate makes of the same gesture does not zoom as well; a plain mouse wheel is never taken).
  - :753-759 OPTIONS row `trackpadslide` "Two-finger slide on a trackpad": MOVES THE MAP (default) / ZOOMS; shown only with the switch on. :940 press; :1175 saved as `"slideZooms":true` only once set to ZOOMS (as `scramble` is); :1222 loaded.
  - :1896-1904 EndPlay unregisters; :1952-1958 BeginPlay registers (after SetInputMode).
  - :2044-2063 WheelUp/WheelDown: with the switch on, `WheelAt(-1/+1)`: the same notch, aimed at the table under the pointer.
  - :2273-2446 the doors: `IsTrackpadStyle`, `IsTableFreeToMove` (no script, watching, newsreel, opening, announcement, face-off, war prompt, moment, scramble card, live battle; table out; a page or card beside the table does not hold it, as for the left drag), `TableUnder`, `PixelsPerPoint` (window DPI, 2 on Brian's Mac), `TakeTrackpad` (gathers; Slide with ZOOMS set is left alone), `ZoomToward` (the rule: after ZoomBy, focus moves toward the pointer's table point by `1 - newDistance/oldDistance`, i.e. `1 - (Max/Min)^(dZoom)`), `SlideTable` (the left drag's own maths), `WheelAt`, `OpenGroundGlide`, `DoubleClickAt` (a step's double click: both clicks through `ClickOnTable`, then the same glide; switch off: the old province-centre rule).
  - :4852 How to play, THE TABLE: names two fingers, pinch, twist, Option and the double click (switch on only).
  - :7938-7967 PlayerTick applies the gathered fingers once a frame: slide (points times DPI) as a left drag; Option+slide tilts (screen height = 120 degrees) and turns (width = 180), signs as the land battle; pinch `-Delta*10` notches through `ZoomToward`; twist `RotateBy(degrees)`.
  - :8205-8232 left release: with the switch on, a second click on open ground (no piece under it, hands free, no panel, same province, under 0.38 s, within 8 points) glides to the point clicked, zoom kept minus 0.06. A second click on a flag, or with something in hand, is as before.
- `Release2Ship.cpp` :195-196 row `trackpad`, `EKind::Variable`, "Map: moves with your fingers", `tc.Map.Trackpad`, ON.
- `Campaign/CampaignStepPlayer.h/.cpp`: verbs `wheel in N|out N`, `gesture slide DX DY|alt-slide DX DY|pinch A|twist D`, `double-click PLACE`; they call `WheelAt`, `TakeTrackpad` (12 events), `DoubleClickAt` at the spot where the last `point-at` place stood (`.cpp` :996-1004, :1153-1170, :1689-1845). Expect words `view` (the eye moved) and `stays` (and the pointed place is within 6 points of the pointer). The picture waits as for look-at (`bLook`).
- `../../Tools/map_feel/trackpad.steps.txt`: Sweden Sept 1939 seed 1, space, look-at Oslo far, point-at Stockholm, wheel in 3 (stays), slide 360 0, pinch 0.3, twist 30, alt-slide 0 -150, wheel out 3, double-click Gothenburg.

ApplicationCore does not need to join Build.cs: only virtual overrides and Slate calls, no ApplicationCore symbol is linked (`ICursor` is only named in the `Tick` signature).

## Engine APIs I am not sure of (UE 5.8)

1. `IInputProcessor::Tick(const float, FSlateApplication&, TSharedRef<ICursor>)` is pure virtual with exactly that signature; `ICursor` only forward-declared by IInputProcessor.h.
2. `IInputProcessor::HandleMouseWheelOrGestureEvent(FSlateApplication&, const FPointerEvent&, const FPointerEvent*)` still exists and true stops both the wheel and the gesture.
3. `FSlateApplication::RegisterInputPreProcessor(TSharedPtr<IInputProcessor>)` (one argument, default index/type, no ambiguous overload) and `UnregisterInputPreProcessor(TSharedPtr<IInputProcessor>)`.
4. `FPointerEvent::GetGestureType()`, `GetGestureDelta()`, `GetScreenSpacePosition()` (FDeprecateVector2DResult to FVector2D), `IsAltDown()`; `FSlateApplication::GetModifierKeys()`.
5. `UGameViewportClient::GetGameViewportWidget()` / `GetWindow()` (copied from SeaBattleScreen.cpp:275 and PlayerTick).
6. `FSlateApplication::LocateWindowUnderMouse(FVector2D, GetInteractiveTopLevelWindows(), true)` (copied from PlayerTick).
7. `APlayerController::DeprojectScreenPositionToWorld(float, float, FVector&, FVector&)`; `ProjectWorldLocationToScreen` (2-arg form).
8. `TSharedPtr<IInputProcessor>` as a UCLASS member with the type only forward-declared (destruction of an incomplete type).
9. The Mac's gesture deltas: Scroll in points (I multiply by DPI); Magnify as a fraction; Rotate in degrees, + = counter-clockwise; signs as the land battle reads them (LandBattleScreen.cpp ~2169).
10. `FCString::Atod`; `FMath::Pow(double, double)`.

## What the Mac picture run should show (trackpad.steps.txt, Brian's window 1441 by 878)

- 003-004: high over Oslo, Stockholm right of the middle, its slip under the pointer.
- 005: closer; Stockholm's slip still under the pointer (note: "Stockholm lies N px from the pointer", N at most 12; pass true).
- 006: the table moved right by about a quarter of the window, no zoom change (zoom before = after in the note).
- 007: closer again, the ground under the pointer held. 008: the view turned 30 degrees. 009: steeper (tilt down about 20).
- 010: farther out. 011: Gothenburg glides to the screen's middle, slightly closer; its card open.
- With `-TheaterR2Without=trackpad`: 005 fails `stays` (zoom on the middle), 006-009 "not taken by the table", 011 centres the province at zoom 0.34 or closer.
- By hand: two fingers slide the map (no zoom), pinch zooms at the pointer, twist turns, Option+slide tilts and turns; the lists in panels (OPTIONS, ledger) still scroll with two fingers; the land/air/sea battle screens unchanged; OPTIONS shows the new row and ZOOMS gives the old slide back.

## Risks

- Scroll delta in pixels rather than points: the map would run twice as fast as the fingers. Fix: drop `* Fine` at PlayerTick :7946.
- Sign of slide/twist on Brian's Mac (natural scrolling): follows the land battle's reading; if the table goes against the fingers, flip there.
- The slide's glide after the fingers lift (momentum) keeps panning the table; if the pointer crosses onto a panel mid-glide, the rest goes to the panel.
- Zoom at the pointer drifts a little far from the middle (the view's slant changes with height), and a fast run of notches aims from the eased view, not the target.
- Step 011: if a Swedish army stands in Gothenburg the first click takes it up and there is no glide (the same as the left button; the note says "something is in hand"); if Gothenburg is off screen after step 010, the note says so. The map's scale was guessed.
- A Magic Mouse's surface sends the same Scroll gestures: its owner gets panning; OPTIONS ZOOMS gives the old way.
- While watching a replay, a newsreel, or with an announcement up, the gesture is left alone and the old one-notch-per-step zoom still happens there.
- The gesture is taken only on the bare viewport: a land battle, air or sea screen, or any SCampaignOverlay panel keeps it.

## Joined (the thread's merge, 16 December 2026)

Both helpers' work (cam/work, hud/work) is joined on claude/project-thread-30j7n6. The two Options rows, the two ship
list rows and options.json's saved words (slideZooms; screenSize, smallMapFolded, compass) sit side by side. These notes
moved here from the repository's root.
