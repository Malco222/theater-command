# Soldiers on the cards as in battle (release 2, portrait/work)

Brian, 16 December 2026, with his picture of the army tray (grey blocky figures on black): "make the units look more
like how they do in the game during a battle". Behind `tc.UI.BattlePortraits` (default 0; `-TheaterBattlePortraits`
for a run; ship row `battleportraits`, ON), the studio's pictures of foot soldiers (`Soldier:`, `Rider:`, `Pioneer:`)
are the land battle's own man: his army's soldier file, posed and skinned by the battle's own crowd, painted by his
army's row of armies.json. He stands on a patch of meadow, with the far ground, the haze and a pale sky behind him.
That covers the tray's division cards, the turning picture beside the tray, the bigger card's large picture and the
TROOPS board's cards. Off: the painted figure on black, exactly as before.

Nothing here was compiled: there is no Unreal compiler or engine in the cloud. Every engine call was copied from a use
already in the tree where one exists (see "Unsure" below). No picture has been seen.

## What one battle soldier is made of (read, not changed)

- **The body**: a soldier file, `Content/Models/Soldiers/soldier_<ARMY>.json` (9 to 16 MB of JSON each). Each file holds
  one skeleton, three levels of detail (near about 9.5k to 11k points and 16.5k to 17.9k triangles), the clips (idle,
  walk, splice_kneel, fire_kneel, kneel_down and more), the faces, the helmet triangles and the pack triangles. Files
  exist for CHN, FRA, GER, ITA, JAP, POL, SOV, UK and USA, plus variants (`_lmg`, `_panzer`, `_tanker`, `_winter` and
  others). `-TheaterLandDetailMen` reads `Detail/soldier_<ARMY>.json` first.
  Read by `LandMen::Soldier::Load`, `Battle/LandMen.cpp:710`. The battle's loading loop is `Battle/LandBattle.cpp:3793-3990`.
- **The paint**: `Content/Data/LandBattles/armies.json`, one row per army (its 15 paints: tunic, trousers, boots, lower,
  straps, helmet, pack, skin, wood, steel, coat, coat_dark, leather, blanket, hoof, `Battle/LandMen.cpp:676`) and the
  `standIn` file of an army that has none. Read by `Crowd::ReadArmies`, `LandMen.cpp:5169` (battle:
  `LandBattle.cpp:3782-3791`). There is no POL or SWE row.
- **The pose and the skin**: plain C++, `LandMen::Crowd`. `AddSoldier` is at `LandMen.cpp:5089` and `Build` at `:5197`.
  A single man outside the recording is a rider: `AddRider` (`:6356`; the battle's riders are at `LandBattle.cpp:4847`,
  `:5385` and `:5607`). His place is `SetRide` (`:6410`) with `WorldOf` (`:1385`). Then `Update` (`:5626`),
  `Skin` (`:6179`, run on the pool in the battle, `LandBattle.cpp:4429`) and `LookOf` (`:6164`).
- **The draw**: `ALandBattle::DrawMen` (`LandBattle.cpp:4122`). It copies the skin into a `UProceduralMeshComponent`
  per near man (`:4440-4510`), swapping field (x east, y north, metres) to Unreal (x north, y east, cm):
  `P = (y, x, z) * 100`, `N = (y, x, z)`. Each vertex colour is the look's sRGB, with alpha `Look::Alpha` (255 except
  under tc.Look.Worn). The material is `ManInk = WholeLook::MenInk(Ink(0.85, 0.2, 0))` (`LandBattle.cpp:1311`,
  `Look/WholeLook.cpp:1107`), which is M_MapSurface at the same roughness and specular as the studio's own
  `SceneryMaterial` (`CampaignMapActor.cpp:2818`).

The studio calls exactly these. It copies none of them.

## What changed (lines as committed)

`Source/TheaterCommand/Campaign/CampaignBattlePortraits.cpp` (new, 879 lines)
- 58-67: the CVar `tc.UI.BattlePortraits` and `ACampaignMapActor::IsBattlePortraitStyle()` (the switch, or the
  `-TheaterBattlePortraits` flag). It has the same shape as `IsCalmLookStyle`.
- 105 `Inks`: the backdrop's colours. Grass, lush, rough and earth come from LandField.cpp's pasture tones (4708, 4709,
  4733 and the earth beside them; they are not callable, so they are copied as numbers with the citation). The haze is
  `LandScape::AirOf(Look::Bocage, 0).HazeInk`. Sky and zenith are the haze made bluer.
- 137 `LayPatch`: the patch of ground on his stage, 1.25 m across in radius. It is mottled pasture, with a footprint
  shade painted under him (nothing in the studio casts a shadow), and its rim fades to the plain grass.
- 190 `LayBackdrop`: a photographer's sweep, laid toward the cameras' own way in. The floor runs from 4.5 m in front of
  him, then a 0.6 m cove curves up 1.7 m to 2.3 m behind him, then a 7 m wall, 14 m wide. It is coloured by height: grass,
  then far ground, then haze at 0.25 m, then sky at 0.7 m, deepening by 3.2 m. Every normal is +Z.
- 290 `SoldierAt`: reads a file and keeps the last three, under a lock.
- 337 `MakeFigure` (works on any thread). It builds its own crowd: armies.json, plus a made-up row where the nation has
  none, then `AddSoldier`, then `Build` of an empty header (`{"seed":1,"date":"June 1943","blocks":[],"men":[]}`), then
  `AddRider(file, row, seed, row)`, then `SetRide` (standing on flat ground, facing pi, so his front is toward -X as
  every studio model's is), then `Update(0)`, then `Skin` and `LookOf` at `Near`, then the DrawMen swap to centimetres.
- 462 `ReadArmiesOnce`, 522 `OwnRowFor`: for a nation armies.json has no row for (Sweden), a row `TC_<TAG>` is made.
  The first seven paints come from that nation's campaign kit (`FMiniatureMesh::FigureKit`), the coats are the tunic
  darkened, and the rest come from armies.json's `_default`.
- 561-671: `ArmyOf` (campaign tag to battle army), `BodyForHead`, `PoseOf`, `OrderFor` and `AtOnce`. The file is picked
  in this order: the army's own file; else armies.json's stand-in; else the file whose helmet is the nation's head
  (stahl GER, brodie UK, soviet SOV, adrian FRA, pot USA, cap/eastern JAP); else POL, which is the battle's own stand-in.
  The poses are: Soldier, idle at 1.2 s; Rider, walk at 0.3 s; Pioneer, splice_kneel at 1.0 s.
- 689 `AreBattlePortraitsComing`, 695 `BattleBackdropColour`, 702 `StageBattleFigure`, 757 `SetStudioBackdrop` (two
  backdrop components made lazily, one per stage, shown only to that stage's camera), 799 `UpdateBattlePortraits` (one
  man at a time made on the thread pool; one model's pictures taken again per frame), 862 `RetakePortrait` (renders
  into the same render targets, so every Slate brush already pointing at them changes).

`Source/TheaterCommand/Campaign/CampaignMapActor.h`
- 475-488 (public, after `ModelFor`): `IsBattlePortraitStyle`, `AreBattlePortraitsComing`.
- 925-948 (private, after `AimStudioCamera`): `ShootPortrait`, the two UPROPERTY backdrops `PortraitBackdrop` and
  `ShowBackdrop`, `StageBattleFigure`, `SetStudioBackdrop`, `BattleBackdropColour`, `UpdateBattlePortraits`,
  `RetakePortrait`, `BattlePortraitsWere`, `PortraitsToRetake`.

`Source/TheaterCommand/Campaign/CampaignMapActor.cpp`
- `StageModel`, 14889-14903: the figure branch tries `StageBattleFigure` first (only when the switch is on) and falls
  back to the painted Rider/Pioneer/Soldier. Lines 15053-15090: the picture is framed on `Framing` (the man, not his
  patch), and the stage's backdrop is shown or put away at his feet.
- `GetPortrait`, 15184-15187: the clear colour is the horizon for a battle figure. Taking the picture moved, unchanged, into
  `ShootPortrait`, 15193-15252, so that a kept picture can be taken again.
- `UpdateForCamera`, 18232: `UpdateBattlePortraits()` is called once a frame, just before the showpiece turns.

`Source/TheaterCommand/Campaign/CampaignMiniatures.h` 344-351 and `CampaignSoldiers.cpp` 579-590:
`FMiniatureMesh::FigureKit(Tag, OutPaints)` returns the nation's head name and its seven kit colours. It reads
`SoldierParts::KitFor` and builds nothing.

`Source/TheaterCommand/Campaign/CampaignStepPlayer.cpp` 2125-2127: after a step, a step run waits, up to 20 s, while a
battle man is still being made or retaken. It does this as it already does for the fine sheets, but not for air or
land steps.

`Source/TheaterCommand/Release2Ship.cpp` 199-200: the row `battleportraits`, EKind::Variable, "Map: soldiers on cards
as in battle", `tc.UI.BattlePortraits`, ON, next to calmlook and onepanel.

## What each picture should show

Run the three step files (`portraits.steps.txt` for Sweden, `portraits-ger.steps.txt`, `portraits-uk.steps.txt`) with
the ship list, then again with `-TheaterR2Without=battleportraits` for side by side.

- **Every foot soldier's card**: a man as the battle draws him, standing at ease with his rifle. He is on a green patch
  that fades into hazy far ground, with a pale blue-grey sky over his shoulders. No black anywhere. Small cards cut him
  at the knee and the helmet, as the painted figure was cut (the framing rule is unchanged). Here is the geometry worked
  out by hand for a 1.77 m man:
  - The small and turning pictures look down 21 degrees from about 5.7 m.
  - The sweep puts the haze line at about 60% of the picture's height, behind his belt, and sky above it.
  - The large picture is set back about 10 m, with the whole man and a tenth of margin. Its haze line is near his hips,
    with sky behind his chest and head.
- **Sweden (portraits.steps.txt, steps 003 and 005)**: Sweden has no soldier file and no armies.json row. He is the
  Pole's body, which is the battle's own stand-in for an army with no file. He wears Sweden's own cloth from the figures'
  kit (767C78 grey) and his file's own helmet. The log line names the file and the row. **For the art director**:
  rulings 78/79 ("no country shows another country's soldier") may object to the Polish helmet's shape. The remedy is a
  Swedish soldier file from the soldiers thread; until then OFF is one row away.
- **Germany (portraits-ger)**: soldier_GER.json, armies.json's GER row (field grey, the German helmet).
- **Britain (portraits-uk)**: soldier_UK.json, the UK row (khaki, the British helmet).
- **Rider cards**: the same man walking with his rifle (the battle has no horses). **Pioneer cards**: kneeling at his work
  (splice_kneel), rifle slung. The clip times are guesses for the art director.
- **The bigger card** (pointer resting on a tray card): no step plays it. Rest the pointer by hand.

## Unsure (check on the first Mac compile)

1. The runtime components in `SetStudioBackdrop`: `NewObject<UProceduralMeshComponent>(this, Name)`, `SetupAttachment`
   then `RegisterComponent`, as the seam twins do (`CampaignMapActor.cpp:677-684`). Then
   `SetVisibleInSceneCaptureOnly(true)` and `ShowOnlyComponents.Add(Made)` after the camera already exists. The stages
   do both in the constructor (`:317`, `:325`). Whether a capture with `PRM_UseShowOnlyList` picks up a component
   added to its list later is the thing to confirm in the first picture.
2. The JSON calls in `ReadArmiesOnce`: `TryGetObjectField(TEXT(...), const TSharedPtr<FJsonObject>*&)`,
   `TryGetField(FString)`, `TryGetStringField`, `FJsonValue::Type` and `AsObject()`. In 5.8 their argument types are
   `FStringView`, so deprecation warnings are possible.
3. `Async(EAsyncExecution::ThreadPool, [Order = MoveTemp(Next), Into = ...]() { ... })` into a `TFuture<void>`, read with
   `IsValid`/`IsReady` and reset by assigning `TFuture<void>()`. This is the same pattern as `AirBattle.cpp:1949/4183`.
   The only new part is the init-capture of a struct holding `std::string`s.
4. Warnings treated as errors: no shadowed names and no unused captures were found by reading, and the bitwise tests are
   parenthesised. `std::shared_ptr`, `std::vector` and `std::string` are used in a UE file, as LandBattle.cpp does.
   `FMath::Lerp` is called on `FLinearColor`.
5. The includes: `Battle/LandMen.h`, `Battle/LandScape.h` (`AirOf`, `Smooth`, `Hash`, `Unit`, `Clamp01`),
   `Async/Async.h`, `HAL/CriticalSection.h`, `Misc/ScopeLock.h`, `Dom/JsonObject.h`, `Serialization/JsonSerializer.h`.
   The module already has Json and ProceduralMeshComponent.

## Risks

- **Speed**: a soldier file is 10 to 16 MB of text. Its parse (my guess: 0.3 to 0.6 s) runs on the thread pool, one at
  a time, so the press's frame never pays for it. A card shows its patch and sky first, and the man pops in when he is
  made. After that, one model's pictures are retaken per frame. That cost is the same as one `TakeOwedPortrait`
  (tc.Speed.PicturesAside), plus staging a ~17k-triangle mesh. A run that only takes pictures (`PictureRun`), or one
  with `tc.Speed.PicturesAside 0`, makes him at once in that frame, and that frame hitches. The man is made once per
  model and kept for the session. Turning the switch on OPTIONS retakes every kept foot-soldier picture, one a frame.
- **Memory**: the last three soldier files stay parsed (several MB each, all levels of detail). Each made man keeps
  about 10k points of mesh (about 1 MB). While a file parses it holds its text and the parse tree; that is likely tens of
  MB for a moment. There are two backdrop meshes, about 170 points each.
- **Look**: the backdrop colours, the exposure against the studio's card bias and the haze line's height are untuned
  numbers for the art director. If the sky looks too bright beside the man, lower `Inks()`'s Horizon, Sky and Zenith
  factors.
  The patch floats 3 mm over the floor, and the floor is 2 cm under his feet. Some z-fighting is possible at the patch
  rim, but the colours are equal there. All normals face up, so the wall takes the floor's light.
- **Stage**: the sweep stands 2.3 m behind him and 4.5 m in front, so any foot pose stays inside it. The cameras stand
  outside it, on its open side.
- **Rulings**: Sweden (and any nation without a file) wears another army's body (the Pole's). A Rider shows no horse.
