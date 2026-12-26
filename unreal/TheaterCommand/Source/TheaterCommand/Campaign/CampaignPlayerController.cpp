#include "Campaign/CampaignPlayerController.h"
#include "Campaign/TheaterSpeed.h"
#include "Campaign/SlowedMac.h" // (release 2, tc.Speed.Tell: a word when the Mac itself slows the game)
#include "Campaign/CampaignText.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/CampaignSounds.h"
#include "Campaign/CampaignFights.h"

#include "Campaign/ArmyPiece.h"
#include "Campaign/BargainLayer.h" // R2 bargains hook
#include "Campaign/WarTable.h" // war table hook
#include "Campaign/BattleSchool.h"
#include "Campaign/CampaignCameraPawn.h"
#include "Campaign/CampaignEnvironment.h"
#include "Campaign/CampaignGameMode.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignMapAir.h"
#include "Campaign/CampaignMapData.h"
#include "Campaign/CampaignSession.h"
#include "Campaign/EnemyMoves.h" // (release 2, the enemy's month near you)
#include "Campaign/FilmCritic.h" // film critic: the development facts (-FilmCritic)
#include "Campaign/TownStanding.h" // (release 2, tc.Map.TownStanding: the towns' standing tags)
#include "TheaterCommand.h"
#include "Async/Async.h" // (AsyncThread)
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Components/AudioComponent.h" // (the campaign map's background sound keeps its players: TStrongObjectPtr wants the whole class)
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Battle/AirBattle.h"
#include "Battle/FieldNotesStore.h" // (release 2, field notes: FIRST COMMAND arms them again; the Guide's switch is theirs too)
#include "Battle/LandBattle.h"
#include "Battle/LandField.h"
#include "Battle/LandScape.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/IInputProcessor.h" // (release 2, tc.Map.Trackpad: the trackpad's gestures, first)
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/SViewport.h"
#include "Widgets/SWindow.h"
#include "Layout/WidgetPath.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "Dom/JsonObject.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Misc/Parse.h"
#include "Release2Ship.h"
#include "Rules/RulesHost.h" // (release 2, tc.UI.WorldMoves: how many countries have had their month)
#include <atomic>

namespace
{
	// (Release 2; Brian, 16 December 2026, playing on his MacBook Air's trackpad: "not easy to move around the map".) The
	// map under the hand. -TheaterTrackpad for a run; the ship list's row "trackpad" sets it.
	TAutoConsoleVariable<int32> CVarTrackpad(
		TEXT("tc.Map.Trackpad"), 0,
		TEXT("1: on a trackpad two fingers sliding drag the map under them (with Option held they tilt and turn the view), a pinch zooms where the pointer is and a twist turns the view; a mouse's wheel zooms where the pointer is; a double click on open ground glides the view there. 0: as before, a slide zooms a whole notch at each of its steps, the wheel zooms on the screen's middle and a double click centres the province (as -TheaterTrackpad)."));

	/**
	 * (tc.Map.Trackpad) Whether a point of the screen (Slate's own, as an event gives it) lies on the open table: in the
	 * game's window, on its viewport, under none of the frame's panels (whose lists keep their wheel, as bPointerOverPanel
	 * judges them) and no battle's screen (whose own gestures and wheel are its own).
	 */
	bool OnOpenTable(FSlateApplication& Slate, const FVector2D& At)
	{
		if (!GEngine || !GEngine->GameViewport)
		{
			return false;
		}
		const TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow();
		const TSharedPtr<SWidget> Game = TSharedPtr<SWidget>(GEngine->GameViewport->GetGameViewportWidget());
		if (!Window.IsValid() || !Game.IsValid())
		{
			return false;
		}
		const FWidgetPath Under = Slate.LocateWindowUnderMouse(At, Slate.GetInteractiveTopLevelWindows(), true);
		static const FName OverlayType(TEXT("SCampaignOverlay")), LandType(TEXT("SLandBattleScreen")), AirType(TEXT("SAirBattleScreen")),
			SeaType(TEXT("SSeaBattleScreen")), GuardType(TEXT("SSeaKeyGuard"));
		bool bInWindow = false, bOnGame = false;
		for (int32 Index = 0; Under.IsValid() && Index < Under.Widgets.Num(); ++Index)
		{
			const SWidget& Widget = Under.Widgets[Index].Widget.Get();
			bInWindow = bInWindow || &Widget == static_cast<const SWidget*>(Window.Get());
			bOnGame = bOnGame || &Widget == Game.Get();
			const FName Type = Widget.GetType();
			if (Type == OverlayType || Type == LandType || Type == AirType || Type == SeaType || Type == GuardType)
			{
				return false;
			}
		}
		return bInWindow && bOnGame;
	}

	/**
	 * (tc.Map.Trackpad) Slate's own first look at a wheel's or a trackpad's event, before any panel or the viewport has
	 * it (FSlateApplication::RegisterInputPreProcessor). On the Mac a trackpad's gesture (a two-finger slide, a pinch, a
	 * twist) comes with a wheel event made of it, routed only if nothing takes the gesture: every step of a slide, and of
	 * its glide after the fingers lift, was a whole notch of the wheel. Taken here, it is the table's alone. A mouse's
	 * wheel, with no gesture, is left to go on to the panels and the table as before (WheelUp, WheelDown).
	 */
	class FCampaignFingers : public IInputProcessor
	{
	public:
		explicit FCampaignFingers(ACampaignPlayerController* InHand) : Hand(InHand) {}

		virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override
		{
		}

		virtual bool HandleMouseWheelOrGestureEvent(FSlateApplication& SlateApp, const FPointerEvent& InWheelEvent, const FPointerEvent* InGestureEvent) override
		{
			ACampaignPlayerController* Player = Hand.Get();
			if (!InGestureEvent || !Player || !ACampaignPlayerController::IsTrackpadStyle())
			{
				return false;
			}
			ETableFingers Kind = ETableFingers::Slide;
			switch (InGestureEvent->GetGestureType())
			{
			case EGestureEvent::Scroll:
				Kind = ETableFingers::Slide;
				break;
			case EGestureEvent::Magnify:
				Kind = ETableFingers::Pinch;
				break;
			case EGestureEvent::Rotate:
				Kind = ETableFingers::Twist;
				break;
			default:
				return false;
			}
			const FVector2D At = InGestureEvent->GetScreenSpacePosition();
			if (!OnOpenTable(SlateApp, At))
			{
				return false;
			}
			const FVector2D Delta = InGestureEvent->GetGestureDelta();
			// (Option, as the land battle reads it: on the event, or on the keyboard as Slate last saw it)
			const bool bAlt = InGestureEvent->IsAltDown() || SlateApp.GetModifierKeys().IsAltDown();
			return Player->TakeTrackpad(Kind, Delta, bAlt);
		}

	private:
		TWeakObjectPtr<ACampaignPlayerController> Hand;
	};
}

namespace
{
	/**
	 * (Brian, 24 November 2026: "when i have a unit on an allied airfield there is no way to know its there".) On a field
	 * another country holds, how many of the groups based there are the player's: ", 1 of them yours", ", yours" or "".
	 */
	FString YoursAmong(const FViewAirfield& Field)
	{
		if (Field.YourGroups <= 0 || Field.Groups <= 0)
		{
			return FString();
		}
		return Field.YourGroups >= Field.Groups ? FString(Field.Groups == 1 ? TEXT(", yours") : TEXT(", all yours"))
			: FString::Printf(TEXT(", %d of them yours"), Field.YourGroups);
	}

	/** (Speed, b414 mark 1: see ACampaignPlayerController::Afterwards.) */
	TAutoConsoleVariable<int32> CVarPictureFirst(
		TEXT("tc.Speed.PictureFirst"), 1,
		TEXT("1 (default): an order's answer is laid on the table a step a frame: the ground and the armies, then the rest of the table, then the army in hand's orders and the province's card. 0: all in one frame, as before."),
		ECVF_Default);

	/** (Waste, 26 December 2026: see ACampaignPlayerController::ShowRestStep.) */
	TAutoConsoleVariable<int32> CVarRestSpread(
		TEXT("tc.Speed.RestSpread"), 0,
		TEXT("0 (default): after a month's end or an order, everything on the table but the ground and the armies (works, ruins, the front line, supply, the haze, the mud) is laid in one frame. 1: its parts are laid in the same order, as many in a frame as fit in about 8 ms, and the rivers' paints, which a new season and a moved haze each did over, are done once. 2: so are the stops of the month's tour, each of which held the map still as the eye set off. The same table either way, a fraction of a second later."),
		ECVF_Default);
	/** (tc.Speed.RestSpread.) How long a frame goes on taking up parts: one is always laid, and none is begun after this many seconds. */
	constexpr double RestFrame = 0.008;

	/** (Release 2; the speed work of 25 December 2026: see ACampaignPlayerController::AfterPress.) */
	TAutoConsoleVariable<int32> CVarPressAside(
		TEXT("tc.Speed.PressAside"), 0,
		TEXT("0 (default): a button on a page is answered in the frame it is pressed in, which waits for the rules. 1: the rules answer it on their own thread, with what the page and the army in hand ask after it, and the page changes when the answer is in, a few frames later; the map goes on moving meanwhile. 2: as 1, in a run of steps or pictures too, so that it can be timed. Needs tc.Speed.RulesAside."),
		ECVF_Default);

	/**
	 * (Speed, b414 mark 1.) The army in hand after an order that carries the corps that moved into a province, as the
	 * rules' thread is to ask its questions ahead: see FCampaignSession::MoveAside. Selected: the province whose card is
	 * shown after (INDEX_NONE: none).
	 */
	FCampaignSession::FHandNext HandOf(const TArray<FCorpsMove>& Moved, int32 Region, int32 Selected, bool bPlain, const FString& Adjective)
	{
		FCampaignSession::FHandNext Next;
		Next.Region = Region;
		Next.Selected = Selected;
		Next.bPlain = bPlain;
		Next.Adjective = Adjective;
		for (const FCorpsMove& Each : Moved)
		{
			Next.Ids.Add(Each.CorpsId);
		}
		return Next;
	}

	/** Whether the nation Tag is at war with the player (View.Wars holds every pair at war, two by two). */
	bool AtWarWithHuman(const FString& Tag, const FCampaignView& View)
	{
		if (Tag.IsEmpty() || View.Human.IsEmpty() || Tag == View.Human)
		{
			return false;
		}
		for (int32 Index = 0; Index + 1 < View.Wars.Num(); Index += 2)
		{
			if ((View.Wars[Index] == View.Human && View.Wars[Index + 1] == Tag) || (View.Wars[Index + 1] == View.Human && View.Wars[Index] == Tag))
			{
				return true;
			}
		}
		return false;
	}

	/**
	 * (Release 2, carried from the 1.5.1 pre-check of 24 November 20:24Z, r15-151-fleetwar 3e098f1f.) A fleet the player's
	 * fleet in hand may be set on: one of a nation at war with his, as an army is set only on an army he is at war with
	 * (WhyNoAttackOn). An ally's fleet under the pointer is only sea: a drop or a right-click there sails his fleet to it,
	 * as with fleet attacks off. (Release 2; Brian, 26 November 2026 03:51Z) Any other country's goes to
	 * FleetOnFleetAtPeace: the question of war, or why not.
	 */
	bool IsEnemyFleet(const AArmyPiece* Piece, const FCampaignView& View)
	{
		if (!Piece || !Piece->IsFleet() || Piece->GetForceId() == INDEX_NONE || Piece->GetNationTag() == View.Human)
		{
			return false;
		}
		return AtWarWithHuman(Piece->GetNationTag(), View);
	}
}

ACampaignPlayerController::ACampaignPlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = false;
	bEnableMouseOverEvents = false;
	PrimaryActorTick.bCanEverTick = true;
}

ACampaignGameMode* ACampaignPlayerController::GetMode() const
{
	return GetWorld() ? GetWorld()->GetAuthGameMode<ACampaignGameMode>() : nullptr;
}

FCampaignSession* ACampaignPlayerController::GetSession() const
{
	const ACampaignGameMode* Mode = GetMode();
	FCampaignSession* Session = Mode ? Mode->GetSession() : nullptr;
	return Session && Session->IsRunning() ? Session : nullptr;
}

int32 ACampaignPlayerController::NewSeed()
{
	// The development photographer wants the same war every time; a player wants a new one.
	FString Folder;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterShots="), Folder))
	{
		return 1939;
	}
	return static_cast<int32>((FDateTime::Now().GetTicks() / ETimespan::TicksPerMillisecond) % 900000) + 1;
}

void ACampaignPlayerController::RefreshOpening(bool bShow)
{
	ACampaignGameMode* Mode = GetMode();
	FCampaignSession* Rules = Mode ? Mode->GetSession() : nullptr;
	if (!Rules || !Map.IsValid())
	{
		return;
	}
	bool bAskNations = false;
	if (StartGroups.Num() == 0)
	{
		StartGroups = Rules->Starts();
	}
	Opening.Groups.Reset();
	for (const FStartGroup& Group : StartGroups)
	{
		FOpeningGroup& Out = Opening.Groups.AddDefaulted_GetRef();
		Out.Title = FText::FromString(Group.Title);
		for (const FStartSide& Side : Group.Sides)
		{
			FOpeningSide& Choice = Out.Sides.AddDefaulted_GetRef();
			Choice.Name = FText::FromString(Side.Name);
			Choice.Blurb = FText::FromString(Side.Blurb);
			Choice.Aims = FText::FromString(FString::Join(Side.Aims, TEXT("\n")));
			Choice.bWatch = Side.Nation.IsEmpty();
			Choice.Tag = Side.Nation;
			const FCampaignNation* Nation = Map->GetData().FindNation(Side.Nation);
			Choice.Color = Nation ? FLinearColor(Nation->Color) : FLinearColor(0.35f, 0.33f, 0.3f);
		}
	}

	// The grand campaign's days. Rules without one (the stand-in) leave the scenarios as the only page.
	Opening.Years.Reset();
	for (const FGrandYear& Year : Rules->GrandYears())
	{
		FOpeningYear& Out = Opening.Years.AddDefaulted_GetRef();
		Out.Year = FText::FromString(Year.Year);
		Out.Title = FText::FromString(Year.Title);
		Out.Note = FText::FromString(Year.Note);
		Out.From = Year.From;
	}
	Opening.YearsOnly = FText::FromString(Rules->GrandYearsOnly()); // (the front door: on the whole world, the rules' sentence that September 1939 is the one day)
	// How hard it can be made; the fair level is offered unless another was picked before.
	Opening.Levels = Rules->GrandLevels();
	if (!Opening.Levels.IsValidIndex(Opening.LevelIndex))
	{
		Opening.LevelIndex = Opening.Levels.IndexOfByPredicate([Rules](const FGrandLevel& Level) { return Level.Id == Rules->FairLevel(); });
	}
	// (rules version 66) How deep it is played; the depth the rules offer first unless another was picked before.
	Opening.Depths = Rules->GrandDepths();
	Opening.Histories = Rules->HistoryStops();
	if (!Opening.Histories.IsValidIndex(Opening.HistoryIndex))
	{
		Opening.HistoryIndex = Opening.Histories.IndexOfByPredicate([Rules](const FGrandLevel& Stop) { return Stop.Stop == Rules->FirstHistory(); });
	}
	if (!Opening.Depths.IsValidIndex(Opening.DepthIndex))
	{
		Opening.DepthIndex = Opening.Depths.IndexOfByPredicate([Rules](const FGrandLevel& Depth) { return Depth.Id == Rules->FirstDepth(); });
	}
	if (Opening.Years.Num() == 0)
	{
		Opening.Tab = 1;
	}
	else if (bShow && !Opening.bVisible)
	{
		// Each time the screen opens, a new war is on offer: new dice, and the list of countries read afresh.
		GrandSeed = NewSeed();
		Opening.YearIndex = FMath::Clamp(Opening.YearIndex, 0, Opening.Years.Num() - 1);
		bAskNations = true;
	}

	Opening.SavedLine = FText::FromString(Mode->DescribeSavedCampaign());
	// (The front door, 25 November 2026.) Each map keeps its own wars: where the other map has one kept, a line beside
	// CONTINUE says so, and how to go on with it. Empty in a game that has only ever played one map. (Where CONTINUE
	// was pressed and could not continue, the line says why until it is pressed again or a war is begun.)
	if (!Opening.bContinueRefused)
	{
		Opening.ContinueNote = FText::FromString(Mode->OtherMapNote());
	}
	ReadSavedWars(); // (release 1.5.1)
	Opening.Door = Rules->LessonDoor(); // (rules 84.3.3: FIRST COMMAND's words, lit until the ten are done)
	Opening.bCanReturn = Rules->IsRunning();
	if (bShow && !Opening.bVisible)
	{
		DoorSince = FPlatformTime::Seconds();
	}
	Opening.bVisible = bShow;
	++Opening.Revision;
	if (bAskNations)
	{
		// (Asked last: given aside (tc.Speed.NationsAside), anything asked of the rules after it would wait for it.)
		AskGrandNations();
	}
}

FString ACampaignPlayerController::BeyondLine() const
{
	// (The front door; the UI director's mark of 25 November 2026.) The rules' line says to switch the whole world ON
	// and start the game again. Once the player has switched it ON, all that is left to do is the new start, and the
	// line says only that. It is left out of a build that has no chart of the whole world, where OPTIONS cannot switch
	// it on and says so.
	const ACampaignGameMode* Mode = GetMode();
	const FCampaignSession* Rules = Mode ? Mode->GetSession() : nullptr;
	if (!Rules || Rules->GetRulesBeyond().IsEmpty() || !FCampaignMapData::HasWholeChart())
	{
		return FString();
	}
	return FCampaignMapData::ChartKept()
		? FString(TEXT("Japan, China and the Pacific are on the whole-world map. Start the game again to lead them."))
		: Rules->GetRulesBeyond();
}

void ACampaignPlayerController::LoadGrandNations()
{
	ACampaignGameMode* Mode = GetMode();
	FCampaignSession* Rules = Mode ? Mode->GetSession() : nullptr;
	if (!Rules || !Opening.Years.IsValidIndex(Opening.YearIndex))
	{
		return;
	}
	TakeGrandNations(Rules->GrandNations(Opening.Years[Opening.YearIndex].From, GrandSeed));
}

void ACampaignPlayerController::AskGrandNations()
{
	ACampaignGameMode* Mode = GetMode();
	FCampaignSession* Rules = Mode ? Mode->GetSession() : nullptr;
	if (!Rules || !Opening.Years.IsValidIndex(Opening.YearIndex))
	{
		Opening.bWorking = false;
		return;
	}
	if (bScripted || !TheaterSpeed::NationsAside() || TheaterSpeed::PictureRun())
	{
		// At once, as before (and always in a run that only takes pictures, whose opening screen is pictured as it was).
		Opening.bWorking = false;
		LoadGrandNations();
		++Opening.Revision;
		return;
	}
	Opening.bWorking = true;
	++Opening.Revision;
	if (bNationsAsked && Rules->IsAnswering())
	{
		return; // (one is being worked out: once it is in, the year and the dice wanted then are asked for, where they changed)
	}
	bNationsAsked = true;
	const int32 From = Opening.Years[Opening.YearIndex].From;
	const int32 Seed = GrandSeed;
	const TWeakObjectPtr<ACampaignPlayerController> Self(this);
	Rules->GrandNationsAside(From, Seed, true, [Self, From, Seed](TArray<FGrandNation> Listed)
	{
		ACampaignPlayerController* Hand = Self.Get();
		if (!Hand)
		{
			return;
		}
		Hand->bNationsAsked = false;
		FOpening& Screen = Hand->Opening;
		if (Screen.Years.IsValidIndex(Screen.YearIndex) && Screen.Years[Screen.YearIndex].From == From && Hand->GrandSeed == Seed)
		{
			Hand->TakeGrandNations(MoveTemp(Listed));
			Screen.bWorking = false;
			++Screen.Revision;
		}
		else if (Screen.bWorking && Screen.bVisible && !Hand->WarDue && !Hand->bEnterWhenLaid)
		{
			Hand->AskGrandNations(); // (another year, or new dice, were picked while this list was worked out)
		}
		// (With the screen put away, or a war being begun, nothing is asked behind the map: the screen asks afresh when it
		// next opens, its dice new then too. The pre-check's note of 00:15Z.)
	});
}

void ACampaignPlayerController::TakeGrandNations(TArray<FGrandNation>&& Listed)
{
	const FString Chosen = Opening.Nations.IsValidIndex(Opening.NationIndex) ? Opening.Nations[Opening.NationIndex].Tag : FString();
	GrandNations = MoveTemp(Listed);
	Opening.Nations.Reset();
	Opening.NationIndex = INDEX_NONE;
	bool bAmerica = false;
	for (const FGrandNation& Nation : GrandNations)
	{
		FOpeningNation& Out = Opening.Nations.AddDefaulted_GetRef();
		Out.Tag = Nation.Nation;
		Out.Name = FText::FromString(Nation.Name);
		Out.Blurb = FText::FromString(Nation.Blurb);
		Out.DoorLine = FText::FromString(Nation.DoorLine); // (the front door: a far seat's own line)
		Out.Standing = FText::FromString(Nation.Standing);
		// (the UI director, 10:57 on build 1638: provinces, as the brief of round 1 asked, not territories)
		Out.Strength = FText::FromString(FString::Printf(TEXT("%d corps, %d %s"), Nation.Corps, Nation.Regions, Nation.Regions == 1 ? TEXT("province") : TEXT("provinces")));
		Out.bMajor = Nation.bMajor;
		Out.bSmall = Nation.bSmall;
		Out.Abilities = Nation.Abilities;
		bAmerica |= Nation.Nation == TEXT("USA");
		if (Nation.Nation == Chosen)
		{
			Opening.NationIndex = Opening.Nations.Num() - 1; // the same country stays chosen when the year changes
		}
	}
	Opening.GrandNote = bAmerica ? FText::GetEmpty() : FText::FromString(
		TEXT("The United States is not on this map yet, so it is not on the list. When the world map is in, it will be here from the first day."));
	// (The front door, 25 November 2026; Brian: "why can't you play as Japan?") After that note, what the rules
	// themselves say of who is not on the list, a line each. First their line about the map this game is not on: on
	// Europe with the Americas, that Japan, China and the Pacific are on the whole-world map, and that OPTIONS switches
	// it on. It is left out of a build that has no chart of the whole world, where OPTIONS cannot switch it on and says
	// so. Then the great powers that can be led, but not from the year picked ("Poland can be led from 1939."). Where
	// the rules say neither, the note stands exactly as it did.
	const ACampaignGameMode* Mode = GetMode();
	const FCampaignSession* Rules = Mode ? Mode->GetSession() : nullptr;
	TArray<FString> NoteLines;
	if (!Opening.GrandNote.IsEmpty())
	{
		NoteLines.Add(Opening.GrandNote.ToString());
	}
	const int32 OwnLines = NoteLines.Num();
	const FString Beyond = BeyondLine(); // (the rules' line, or "start the game again" where the row is switched ON already)
	if (!Beyond.IsEmpty())
	{
		NoteLines.Add(Beyond);
	}
	if (Rules && Rules->GetRulesAbsent().Num() > 0)
	{
		NoteLines.Add(FString::Join(Rules->GetRulesAbsent(), TEXT(" ")));
	}
	if (NoteLines.Num() > OwnLines)
	{
		Opening.GrandNote = FText::FromString(FString::Join(NoteLines, TEXT("\n")));
	}
	CheckChart(); // (the front door: the rules have just said which map they play)
}

void ACampaignPlayerController::CheckChart()
{
	// (The front door, 25 November 2026.) The table laid its map before the rules loaded, and the rules were told which
	// (FCampaignSession::Prepare). They answer with the map they play each time they list the countries. The two are the
	// same unless the rules' file was built for another map than the one it was told: then a war begun would put armies
	// on ground the table does not have, or leave the table's far ground with nobody on it. So the screen says so, in
	// one sentence under the pages' row, and no grand campaign is begun (AskToBegin, BeginGrandCampaign, BeginFirstCommand).
	// History's own scenarios are fought on Europe's map on any table, and are begun as ever.
	const ACampaignGameMode* Mode = GetMode();
	const FCampaignSession* Rules = Mode ? Mode->GetSession() : nullptr;
	const FString Said = Rules ? Rules->GetRulesChart() : FString();
	const FChartChoice& Table = FCampaignMapData::ChartChoice();
	const bool bRulesWhole = Said == TEXT("whole");
	if (!Table.bWideLaid || (!bRulesWhole && Said != TEXT("americas")) || bRulesWhole == Table.bWholeLaid)
	{
		Opening.ChartFault = FText::GetEmpty();
		return;
	}
	const bool bFirst = Opening.ChartFault.IsEmpty();
	Opening.ChartFault = FText::FromString(FString::Printf(
		TEXT("The rules and the map do not agree: the rules play %s, and the table is laid with %s. A war begun now would be fought on the wrong map, so none is begun. Quit and start the game again. If this line is still here, the game's rules file has to be built again."),
		bRulesWhole ? TEXT("the whole world") : TEXT("Europe and the Americas"), Table.bWholeLaid ? TEXT("the whole world") : TEXT("Europe and the Americas")));
	if (bFirst)
	{
		// (said once, as an error, so that a run that takes pictures stops on it)
		UE_LOG(LogTheater, Error, TEXT("The rules play the %s chart and the table laid the %s chart: no grand campaign is begun. The rules' file (Content/Rules/campaign-rules.js) was not built for the map it was told to play."), *Said, Table.LaidWord());
	}
}

void ACampaignPlayerController::ShowOpeningTab(int32 Tab)
{
	Opening.Tab = Tab == 2 || Tab == 3 || Tab == 4 ? Tab : Opening.Years.Num() == 0 ? 1 : FMath::Clamp(Tab, 0, 1);
	Opening.AskDelete.Empty(); // (a DELETE left unanswered is not carried to another page)
	if (Opening.Tab == 4)
	{
		RefreshCustom(); // (release 2: a battle of your own, page 4 (3 is 1.5.1's saved wars), its page made from the rules' offer)
	}
	MapSavedWars(); // (the front door: the page of saved wars, as it is shown, learns which wars are another map's)
	++Opening.Revision;
}

FString ACampaignPlayerController::OptionsFile()
{
	// (a run that only takes pictures keeps its own, as it keeps its own campaign)
	FString Shots;
	const bool bPictures = FParse::Value(FCommandLine::Get(), TEXT("TheaterShots="), Shots, false);
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Campaign"), bPictures ? TEXT("options-pictures.json") : TEXT("options.json"));
}

TArray<FGameOption> ACampaignPlayerController::GetOptions() const
{
	TArray<FGameOption> Out;
	auto Add = [&Out](const TCHAR* Id, const TCHAR* Name, const TCHAR* Blurb, const TCHAR* State, bool bOn)
	{
		FGameOption& Option = Out.AddDefaulted_GetRef();
		Option.Id = Id;
		Option.Name = FText::FromString(Name);
		Option.Blurb = FText::FromString(Blurb);
		Option.State = FText::FromString(State);
		Option.bOn = bOn;
	};
	const ACampaignGameMode* Mode = GetMode();
	const bool bMusic = Mode && Mode->IsMusicOn();
	const int32 Loud = Mode ? Mode->GetMusicLevel() : 1;
	int32 Keeping = 0;
	if (UWorld* World = GetWorld())
	{
		TActorIterator<ACampaignEnvironment> Room(World);
		Keeping = Room ? Room->GetTimeKeeping() : 0;
	}
	// The war cabinet (the grand campaign): a player who wants the war without the politics switches it off.
	// (This one belongs to the campaign and is saved with it, not with the other options. It stands first, where it
	// is seen without scrolling.)
	if (const FCampaignSession* Session = GetSession())
	{
		if (Session->IsRunning() && Session->GetView().bCabinetCan)
		{
			const bool bSits = !Session->GetView().bCabinetOff;
			Add(TEXT("cabinet"), TEXT("The war cabinet"), TEXT("Ministers, decrees, the cabinet's trust and its directives. Off: none of it, and nothing it moved is moved; what stands open is settled first, and you are shown the bill. It can be switched in any month, and this campaign remembers it."), bSits ? TEXT("ON") : TEXT("OFF"), bSits);
			// (Version 62) Whether the cabinet can bring the player down: a setting of its own, under the cabinet's switch.
			if (bSits)
			{
				const bool bSecure = Session->GetView().bOfficeSecure;
				Add(TEXT("office"), TEXT("Your office"), TEXT("Secure: the cabinet still doubts and withholds, but it never falls and you are never turned out. Otherwise a cabinet left with no trust in you for months running falls."), bSecure ? TEXT("SECURE") : TEXT("CAN BE BROUGHT DOWN"), bSecure);
			}
		}
	}
	// (rules version 66) How deep the campaign is played: the door to the staff's room, where a depth or any one desk is changed.
	if (const FCampaignSession* Session = GetSession())
	{
		if (Session->IsRunning() && !Session->GetView().CommandName.IsEmpty() && !Session->GetView().Human.IsEmpty())
		{
			Add(TEXT("depth"), TEXT("How deep you play"), TEXT("Which parts of the war are on your own desk and which your staff runs for you: research, recruitment, towns and trade, diplomacy, the secret service, the air war and the navy. The armies are always yours. Press to open YOUR STAFF and change the depth, or any one desk, in any month."), *Session->GetView().CommandName.ToUpper(), true);
		}
	}
	// (Release 2) Earned nicknames and supply columns, each its own switch, kept by the campaign (nicknames.ts, columns.ts).
	if (const FCampaignSession* Session = GetSession())
	{
		const FCampaignView& Now = Session->GetView();
		if (Session->IsRunning() && Now.bR2Switches)
		{
			Add(TEXT("nicknames"), TEXT("Earned names"), TEXT("A corps that wins three hard fights (an attack carried at poor odds, a line held against the odds, or a win bought dear) is given a name by its own army, in its country's own way, and the name is lettered over its flag. Every country's corps can earn one. A name changes nothing in the war. It can be switched in any month."),
				Now.bNickFlags ? TEXT("ON") : TEXT("OFF"), Now.bNickFlags);
			// (Release 2, airnames.ts; Brian 25 November 2026) Air units named the way their own air force named them.
			Add(TEXT("airnames"), TEXT("Air units' own names"), TEXT("Each new air group is named the way its own air force numbered and named its units: the numbers it really used, in its own words, and Japan's navy groups by the airfield they form at. Where the name does not say whether a group flies fighters or bombers, its card says so beside it. A name changes nothing in the war, and the groups you have keep theirs. It can be switched in any month."),
				Now.bAirNames ? TEXT("ON") : TEXT("OFF"), Now.bAirNames);
			// (Release 2, fleetattack.ts; Brian 23 November 2026 22:23Z) Fleets dropped on an enemy fleet attack it at once.
			// (Release 2, marked.ts; Brian 24 November 2026 18:01Z) The marked army.
			Add(TEXT("marked"), TEXT("The marked army"), TEXT("An enemy army that takes one of your towns is marked: it wears a red tag on its flagpole, lettered with the town, and its card says what it took, until you beat it (throw back its attack, or drive it off the field). Beating it, or its end, takes the mark off with a line in the month's news. No more than three are marked at once. A mark changes nothing in the war. It can be switched in any month."),
				Now.bMarkedOn ? TEXT("ON") : TEXT("OFF"), Now.bMarkedOn);
			Add(TEXT("fleetattackrule"), TEXT("Fleet attacks"), TEXT("Drop one of your fleets on an enemy fleet in its reach, at sea or in his harbor, and the battle is fought at once, at any odds: the card gives the odds and the likely losses first. A fleet attacks once a month, and stays where the battle leaves it. Off, fleets meet only at the month's end, where an admiral thinks the odds good enough. It can be switched in any month."),
				Now.bFleetAttack ? TEXT("ON") : TEXT("OFF"), Now.bFleetAttack);
			// (Release 2, breakup.ts; Brian 24 November 2026 18:02Z) Divisions split off a corps, and put back.
			Add(TEXT("breakuprule"), TEXT("Break up corps"), TEXT("Pick up an army and every division of each corps is a tile on its card. Click the tiles of the divisions you want apart and press SPLIT OFF: they become a corps of their own where the army stands, and stay behind when the army moves. REJOIN puts a part back into the corps it came from. Nothing is lost or gained, and no corps grows bigger than it was. It can be switched in any month."),
				Now.bBreakUp ? TEXT("ON") : TEXT("OFF"), Now.bBreakUp);
			// (Release 2, taskforce.ts; Brian 24 November 2026 18:24Z) A fleet with a standing job.
			Add(TEXT("taskforcerule"), TEXT("Task forces"), TEXT("Send a fleet out on a job (a patrol, a raid, a submarine hunt or a convoy escort) and press MAKE IT A TASK FORCE on its page: that job becomes its standing order. Each month it comes into harbor to refit when worn, and goes back to the job when fit, until you give it another order. It can be switched in any month."),
				Now.bTaskForce ? TEXT("ON") : TEXT("OFF"), Now.bTaskForce);
			// (Release 2, quickbuild.ts; Brian, 24 December 2026: "maybe it's 1, 2 and 3 turns max?") The BUILD screen and its rules.
			Add(TEXT("quickbuildrule"), TEXT("Quick building"), TEXT("Most units are ready in one to three turns, battleships and carriers in six. Every factory builds one unit at a time, so big cities build several at once. Every country can put up a factory, and machine gun, mortar and anti-tank crews can be raised."),
				Now.bQuickBuild ? TEXT("ON") : TEXT("OFF"), Now.bQuickBuild);
			// (Release 2, teams.ts; Brian 21 November 2026 03:57Z, and his "Both" on 25 November) Machine-gun and mortar brigades.
			Add(TEXT("teamsrule"), TEXT("Machine gun and mortar brigades"), TEXT("You and every other power can raise machine gun and mortar brigades, the way artillery is raised. They fight beside your corps, never alone."),
				Now.bSupportTeams ? TEXT("ON") : TEXT("OFF"), Now.bSupportTeams);
			// (Release 2, arrivalwaits.ts; the UI director's words of 25 November 2026 21:49Z, section 6, its close of 22:13Z) A dated arrival waits while its corps are at the front.
			Add(TEXT("fromwaitrule"), TEXT("Arrivals wait while their corps are at the front"), TEXT("An arrival due on a date and formed from a corps already in the field, yours or any other side's, waits while that corps is at the front, and forms the month after the corps leaves it. Where an arrival is offered to you, you decide instead. Off, the corps is taken wherever it stands, as before. This changes the month some arrivals form. It works only in a grand campaign: from History's shape to Anything goes, and at By the book and Close to history once History's book has closed where the arrival is due. It can be switched on or off in any month."),
				Now.bFromWait ? TEXT("ON") : TEXT("OFF"), Now.bFromWait);
			// (Release 2, fleetwhy.ts) The admirals say why each fleet is where it is.
			// (Release 2, rearguard.ts; Brian 24 November 2026 18:24Z) A small corps holds a province a month.
			Add(TEXT("rearguardrule"), TEXT("Rearguards"), TEXT("A corps of two divisions or fewer (split one off a bigger corps) can be told to HOLD AS REARGUARD from its card: it stays where it stands until your next month while the rest of the army pulls back. An enemy army that attacks it there loses a week or two of its month, so it cannot follow as far, and with Units decide on it shields the troops falling back behind it from the pursuit. It can be switched in any month."),
				Now.bRearguard ? TEXT("ON") : TEXT("OFF"), Now.bRearguard);
			// (Release 2, rearguard.ts; Brian 24 November 2026 19:47Z) A rearguard blows the bridges behind it.
			Add(TEXT("rearbridgesrule"), TEXT("Rearguards blow the bridges"), Now.bRearguard
					? TEXT("A rearguard's engineers lay charges on the bridges behind it as it takes up its position. If the province it holds is lost, the bridges over the rivers between it and your ground beyond go up almost every time, and enemy tanks, trucks and guns wait on the bank until their engineers rebuild them. Held, nothing is blown. Every country's rearguards do the same. It can be switched in any month.")
					: TEXT("A rearguard's engineers lay charges on the bridges behind it, and blow them if its province is lost. It works only with Rearguards on. It can be switched in any month."),
				Now.bRearBridges ? TEXT("ON") : TEXT("OFF"), Now.bRearBridges);
			// (Release 2, shadow.ts; Brian 24 November 2026 19:47Z) A cruiser follows an enemy fleet and reports where it goes.
			Add(TEXT("shadowrule"), TEXT("Shadowing"), TEXT("A fleet of cruisers (destroyers may sail with them, but no battleship or carrier: split the cruisers off) can be set on an enemy fleet in its reach from its page with SHADOW IT. Each month it follows that fleet, keeps it identified for you on the map, and reports where it is. It seeks no battle, and found alone it is usually fast enough to keep its distance. Out of its reach, contact is lost. The computer's admirals shadow your fleets the same way. It can be switched in any month."),
				Now.bShadowRule ? TEXT("ON") : TEXT("OFF"), Now.bShadowRule);
			// (Release 2, voyage.ts; Brian 24 November 2026 19:47Z) Each fleet's log of where it sailed and what it fought.
			Add(TEXT("voyagelogrule"), TEXT("Voyage log"), TEXT("Each fleet writes one line at every month's end: where it was, what it was doing there, and the fleet actions it fought, with the ships sunk and lost. The log is on the fleet's page, newest first, three years of it. It changes nothing in the war. It can be switched in any month."),
				Now.bVoyageLog ? TEXT("ON") : TEXT("OFF"), Now.bVoyageLog);
			// (Release 2, the sea field's sailor rules: battle/sea/ticket.ts) Men in the water, and the call that decides who is saved.
			Add(TEXT("sailorsrule"), TEXT("Sailors"), TEXT("When a ship goes down in a fleet action fought on the sea field, her men go into the water, and after the fight the side left holding the water picks up who it can. It works only in fleet actions fought live; those settled without the sea field are as before. It can be switched in any month."),
				Now.bSailors ? TEXT("ON") : TEXT("OFF"), Now.bSailors);
			// (Release 2, the sea field's own water: battle/sea/ticket.ts; Brian 25 November 2026 12:52Z) Friendly torpedoes.
			Add(TEXT("ownwaterrule"), TEXT("Friendly torpedoes"), TEXT("In a fleet action fought on the sea field, a destroyer holds its torpedoes while one of its own side's ships is in their way, and fires once the way is clear; and every ship keeps out of the way of its own side's torpedoes until they have passed. It works only in fleet actions fought live; those settled without the sea field are as before. It can be switched in any month."),
				Now.bOwnWater ? TEXT("ON") : TEXT("OFF"), Now.bOwnWater);
			// (Release 2, the sea field's admiral: battle/sea/ticket.ts) What the player orders in a fleet action counts.
			Add(TEXT("seaordersrule"), TEXT("Your orders at sea"), TEXT("In a fleet action fought on the sea field, ships you send to a spot, or tell to hold, keep moving and turn side-on, so all their guns can fire. BROADSIDE turns them side-on together, big ships fire at the ship you name, and TURN AWAY can make torpedoes miss. It works only in fleet actions fought live; those settled without the sea field are as before. It can be switched in any month."),
				Now.bSeaOrders ? TEXT("ON") : TEXT("OFF"), Now.bSeaOrders);
			// (Release 2, the sea field by night: battle/sea/ticket.ts) Some fleet actions are fought in the dark.
			Add(TEXT("seanightsrule"), TEXT("Battles at sea by night"), TEXT("Some fleet actions without carriers are fought by night. A ship fires only at what her lookouts or her radar have found, so you can creep close with silent guns, or light the enemy up with star shells. The battle's card tells you of the moon and of whose radar finds the range. It can be switched in any month: off, every fleet action is fought by day."),
				Now.bSeaNights ? TEXT("ON") : TEXT("OFF"), Now.bSeaNights);
			// (Release 2, battle/sea/ticket.ts; the owner 26 December 2026) A gun that is hit is out for good.
			Add(TEXT("seagunsrule"), TEXT("Guns knocked out at sea"), TEXT("In a fleet action fought on the sea field, a gun turret that is hit never fires again in that battle. A ship shoots only with the guns that still work and can turn far enough to reach the enemy, so one that has lost its forward guns has to turn before it can fire. It works only in fleet actions fought live; those settled without the sea field are as before. It can be switched in any month."),
				Now.bSeaGuns ? TEXT("ON") : TEXT("OFF"), Now.bSeaGuns);
			// (Release 2, mines.ts; Brian 24 November 2026 20:38Z) Minefields laid across a narrow sea or off an enemy harbour.
			Add(TEXT("seaminesrule"), TEXT("Mines at sea"), TEXT("A fleet with destroyers, cruisers or submarines can lay a field of mines from its page with LAY MINES, across a narrow sea or off a harbor an enemy fleet sails from. Enemy ships at sea there, or sailing from a harbor on it, may lose a ship each month until their destroyers sweep it, and a field wears down over a few months. The computer's admirals lay fields too. It can be switched in any month: off, every field is gone."),
				Now.bSeaMines ? TEXT("ON") : TEXT("OFF"), Now.bSeaMines);
			// (Release 2, heavyseas.ts; Brian 24 November 2026 20:38Z) Gales at sea slow fleets, delay convoys and lose shadows.
			Add(TEXT("heavyseasrule"), TEXT("Heavy seas"), TEXT("Gales blow at sea under a closed sky, mostly in winter and in the northern oceans. Ships can sail into a sea in a gale but not on through it that month, convoys through one are late with some of their cargoes, and a shadow may lose its quarry in one. The same for every country. It can be switched in any month."),
				Now.bHeavySeas ? TEXT("ON") : TEXT("OFF"), Now.bHeavySeas);
			// (Release 2, shadow.ts; Brian 24 November 2026 20:38Z) A fresh squadron takes over a shadow whose fuel has run out.
			Add(TEXT("shadowrelayrule"), TEXT("Shadow relay"), Now.bShadowRule
					? TEXT("A shadow's fuel lasts three months on station. Then it makes for harbor, and a fresh cruiser fleet of yours lying in harbor takes over the shadow without losing contact, like a relay runner handing on the baton. With none in harbor, contact is lost. The computer's admirals work the same way. It can be switched in any month.")
					: TEXT("A shadow's fuel lasts three months on station, and then a fresh cruiser fleet from harbor takes over without losing contact. It works only with Shadowing on. It can be switched in any month."),
				Now.bShadowRelay ? TEXT("ON") : TEXT("OFF"), Now.bShadowRelay);
			// (Release 2, navy.ts; the design director's ruling of 25 November 2026) A fleet seeks battle once a month.
			Add(TEXT("seekoncerule"), TEXT("One battle sought a month"), TEXT("A fleet that goes after the enemy, by your order or in the fighting at a month's end, seeks no other battle that month, yours and the computer's alike. Without it an allied fleet at sea could seek battle again in each of its allies' months. A fleet that was attacked can still be attacked again, and fights back. It can be switched in any month."),
				Now.bSeekOnce ? TEXT("ON") : TEXT("OFF"), Now.bSeekOnce);
			// (Release 2, navy.ts; the design director's rulings of 25 November 2026 20:02Z and 20:19Z, passed 26 Nov 02:14Z) A moved fleet's beat in reach.
			Add(TEXT("beatreachrule"), TEXT("A moved fleet's beat in reach"), TEXT("Whenever a fleet's base moves, because it withdrew, stood forward or sailed to cover a landing, it patrols a sea it can reach from its new harbor. Off, a moved fleet keeps the beat it had, even a sea it can no longer reach. Every navy works the same way, the computer's too. It can be switched in any month."),
				Now.bBeatReach ? TEXT("ON") : TEXT("OFF"), Now.bBeatReach);
			// (Release 2, atom.ts; Brian 25 November 2026 01:14Z) The atomic project, a moonshot any large industry can attempt.
			Add(TEXT("atomrule"), TEXT("The atomic project"), TEXT("Three steps of the Industry branch, then atomic plants that take a share of your earnings every month for years: a large industry finishes them in about two years, a small one never. Then a bomb or two, each carried by an ordinary raid of four-engined bombers on an enemy city that is not a capital. The city is left in ruins and the country loses much of its will to fight. Spies, bombing and capture set the plants back. Every country plays by the same rules. Off, the atomic rows leave the research tree and nobody builds the bomb. It can be switched in any month."),
				Now.bAtomBomb ? TEXT("ON") : TEXT("OFF"), Now.bAtomBomb);
			// (Release 2, harbourstrike.ts; Brian 24 November 2026 21:45Z, the Pacific resumed) A carrier fleet strikes an enemy harbour in one order.
			Add(TEXT("carrierstrikerule"), TEXT("Carrier strikes on harbors"), TEXT("A carrier fleet's page lists the enemy harbors where warships lie at anchor that its aircraft can reach, and STRIKE FROM THE AIR sails it to the nearest sea in range and sends its wings in with the month's air war. A harbor too far names a base of yours from which they reach it. A strike flown in the month war is declared goes in without warning. Your own order only: the computer's admirals plan their strikes as before. It can be switched in any month."),
				Now.bCarrierStrike ? TEXT("ON") : TEXT("OFF"), Now.bCarrierStrike);
			// (Release 2, roused.ts; Brian 15 December 2026 14:09Z, "Events on the map decide") America enters the war when its patience is used up, not on a date.
			Add(TEXT("rousedrule"), TEXT("America's patience"), TEXT("America enters the war when its patience is used up, not in December 1941 whatever has happened. Every country the Axis or Japan conquers wears it away faster, each American ship sunk on the convoys to Britain costs some more, and war made on America by the Axis ends it at once. A quiet Axis may never bring America in; a greedy one brings it in early. The foreign office shows how much patience is left, who is wearing it away and how many months remain at that pace. It reads at the history dial's stops from History's shape onward: By the book and Close to history keep history's date. It can be switched in any month."),
				Now.bRoused ? TEXT("ON") : TEXT("OFF"), Now.bRoused);
			// (Release 2, parley.ts; built 15 December 2026, on since Brian chose it on 22 December.) A beaten enemy signs a peace for the asking.
			Add(TEXT("parleyrule"), TEXT("Peace by asking"), TEXT("A country you are fighting signs a peace once it cannot come at you by sea, cannot come at you by land, and has lost more ground to you than it has taken from you, for six months running. Ask at any time in the PEACE TALKS room, at no cost: it signs, or says what is not yet true. A beaten enemy offers peace itself. Each side keeps the ground it holds, and a truce of two years follows in which its staff makes no war on you. It reads only a war Japan is in, on the whole-world map, at the history dial's stops from History's shape onward. At Anything goes with nothing scripted it reads every war of yours, a small one too, and asks for four months running. Wars between countries the computer runs are untouched. It can be switched in any month."),
				Now.bParley ? TEXT("ON") : TEXT("OFF"), Now.bParley);
			// (Release 2, labgoals.ts; built 25 December 2026, on since Brian chose it that day.) A goal for the research teams.
			Add(TEXT("labgoalsrule"), TEXT("Goals for your research teams"), TEXT("On the research chart you can choose a technology that is still locked, or one no team is free for. Your teams then work toward it by themselves, step by step, and the news says what they go on with. You can set three goals at once, or one for each team if you have more, and drop one on its card. Off: a team that is done waits for your word. It can be switched in any month."),
				Now.bLabGoals ? TEXT("ON") : TEXT("OFF"), Now.bLabGoals);
			// (Release 2, cedepeace.ts; built 25 December 2026, off until the owner answers. NOT COMPILED where it was written.) An enemy that is not beaten signs a peace for ground.
			Add(TEXT("cederule"), TEXT("Peace at a price"), TEXT("A way out of a war you are not winning. An enemy that will not sign a peace as things stand names its price in the PEACE TALKS room: what you hand back, what you give up and what it keeps. Pay it and the war with that country is over the same day, with a truce of two years. The stronger it is against you, the more it asks, and it asks for more where you began the war. It names no price in a war's first six months, nor once it can finish you. Canada, Australia, New Zealand and South Africa sign when Britain does. And a truce has weight: break one, and for a year no enemy signs with you. It reads where Peace by asking reads, and needs it on. With it off a war you are losing ends only with one side beaten. It can be switched in any month."),
				Now.bCede ? TEXT("ON") : TEXT("OFF"), Now.bCede);
			// (Release 2, parley.ts; built 25 December 2026, off until Brian says yes.) Once the great war is decided a war of his own can be ended too.
			Add(TEXT("afterwarrule"), TEXT("Peace after the great war"), TEXT("Once the war between the alliances is decided, every country you are still fighting will sign a peace. It wants back the ground you took from it and hands back what it took from you. Where its side has taken no ground from you for six months running, or holds more of yours than you hold of its, each side keeps what it holds instead. The PEACE TALKS room says what each one asks, and one button there signs with all of them. A truce of two years follows. Off: a war of your own goes on until one side is beaten. It can be switched in any month."),
				Now.bAfterWar ? TEXT("ON") : TEXT("OFF"), Now.bAfterWar);
			// (Release 2, pacific.ts; built 16 December 2026, on since Brian chose it on 22 December.) A landing in the Pacific waits on the ships a country has, not on history's dates.
			Add(TEXT("shorefreerule"), TEXT("Pacific landings by your own ships"), TEXT("A landing on an enemy shore in the Pacific is limited by the shipping your country has, the troopships you have bought and landing craft included, as it is everywhere else in the world. With it off the Allies put no more troops ashore there than history's landing ships carried: none before June 1942, and a few divisions each half-year to the end of 1943, whatever has been built. It applies to every side, the computer's too. It reads on the whole-world map, at the history dial's stops from History's shape onward: By the book and Close to history keep history's count. It can be switched in any month."),
				Now.bShoreFree ? TEXT("ON") : TEXT("OFF"), Now.bShoreFree);
			// (Release 2, berths.ts; built switched off on 22 December 2026 for Brian to choose. NOT COMPILED where it was written.) A raid on a harbour goes for the big ships, and fleets are not always in harbour.
			Add(TEXT("berthsrule"), TEXT("Ships in harbor"), TEXT("A raid on a harbor goes for the battleships and carriers first and takes only a few cruisers and destroyers, and how well it goes differs from raid to raid. With it off a raid shares its hits among all the ships there by their numbers and can sink up to half of them, much the same every time. A computer's fleet waiting at a forward base in a tense peace also spends some months at sea, carriers more often than battleships, so a raid may find the harbor half empty, and the news says so afterwards. Your own fleets are never moved for you. It applies to every navy and every harbor, the computer's raids and your own. It can be switched in any month."),
				Now.bBerths ? TEXT("ON") : TEXT("OFF"), Now.bBerths);
			// (Release 2, everyhit.ts; the air battle tester's find of 26 December 2026: 190 bombers over one small carrier, and she sailed on. NOT COMPILED where it was written.) No limit over a whole fleet any more, one for each class of ship.
			Add(TEXT("everyhitrule"), TEXT("Every bomber counts against ships"), TEXT("A ship alone at sea can be sunk like any other, and sending more bombers never sinks fewer ships. Battleships and carriers are what the crews go for, and a big enough strike can sink them all; destroyers scatter, and most get away. Off: a strike on a fleet at sea sinks at most about a third of the ships it finds, so a ship alone gets away two times in three, whatever you send. It applies to every navy, the computer's strikes and your own. It can be switched in any month."),
				Now.bEveryHit ? TEXT("ON") : TEXT("OFF"), Now.bEveryHit);
			// (Release 2, neutralports.ts; built 24 December 2026, on since Brian chose it that day. NOT COMPILED where it was written.) A neutral's harbour gives no base against the country it is at peace with.
			Add(TEXT("neutralportsrule"), TEXT("Neutral harbors are closed"), TEXT("A friend's harbor gives your warships and troopships no base against an enemy that friend is at peace with, where that enemy's home coast lies within a landing's reach of it: no fleet may be based there, no landing sails from it, and no corps is shipped into it. So nobody fighting Japan uses Vladivostok until the Soviet Union fights Japan too. Troops already there may still be shipped out. With it off every harbor a friend holds is open to you, whatever wars that friend is in. It binds the computer's navies and armies too. Free play on the whole-world map."),
				Now.bNeutralPorts ? TEXT("ON") : TEXT("OFF"), Now.bNeutralPorts);
			// (Release 2, postroom.ts; built 24 December 2026, on since Brian chose it that day. NOT COMPILED where it was written.) A guard post of a few hundred men takes none of a province's five corps places.
			Add(TEXT("postroomrule"), TEXT("Guard posts take no room"), TEXT("A guard post or a base command, a corps that never has 4,000 men even at its fullest, takes none of the five corps places a province holds, and its men are not counted against an island's room. A city or an island held by a few hundred guards can then take full divisions beside them. With it off every corps takes a place, however few its men: five posts fill a city and keep a relieving army out. Up to six such posts in one place take no room, and any more count as corps again. A division worn down to a few men is still a division and keeps its place, and nobody is ever moved to make room. It is the same for the computer's armies. It reads on the whole-world map, at the history dial's stops from History's shape onward. It can be switched in any month."),
				Now.bPostRoom ? TEXT("ON") : TEXT("OFF"), Now.bPostRoom);
			// (Release 2, cratedair.ts; built 24 December 2026, on since Brian chose it that day. NOT COMPILED where it was written.) More air groups than one cross an ocean in a month.
			Add(TEXT("cratedairrule"), TEXT("More air groups by sea"), TEXT("The first air group of a month crosses an ocean at no cost, and more can follow it the same month, each in the place of a corps in your troopships, up to half of them. The more ships you have, the faster your air force crosses. With it off one air group a month crosses an ocean by sea, however many ships you have. It is the same for the computer's countries. It reads on the whole-world map, at the history dial's stops from History's shape onward. It can be switched in any month."),
				Now.bCratedAir ? TEXT("ON") : TEXT("OFF"), Now.bCratedAir);
			// (Release 2, secondwave.ts; built 24 December 2026, on since Brian chose it that day. NOT COMPILED where it was written.) A coast just taken from the sea takes more troops without a port.
			Add(TEXT("secondwaverule"), TEXT("Follow the first wave ashore"), TEXT("A coast your side has landed on and taken stays open to your troopships for four months, port or no port: press BY SEA and send more corps in behind the first, from a harbor within a landing's reach. Each takes a corps' place in your ships. After that you need a port. With it off more troops can be shipped in only where there is a port, however many are waiting. It is the same for the computer's countries. It reads on the whole-world map, at the history dial's stops from History's shape onward. It can be switched in any month."),
				Now.bSecondWave ? TEXT("ON") : TEXT("OFF"), Now.bSecondWave);
			// (Release 2, cityshore.ts; built 24 December 2026, off until the owner answers. NOT COMPILED where it was written.) A city that enemy troops hold is not stormed from the sea.
			Add(TEXT("cityshorerule"), TEXT("Cities are not stormed from the sea"), TEXT("No force lands from its ships in a city that enemy troops hold: it lands on a shore beside the city and marches in, as armies did. An empty city can still be taken from its quay, an island city with no ground beside it is stormed as before, and airborne troops drop as before. With it off a force with the ships can land straight into any city on a coast, held or not. It is the same for the computer's countries. It reads on the whole-world map, at the history dial's stops from History's shape onward. It can be switched in any month."),
				Now.bCityShore ? TEXT("ON") : TEXT("OFF"), Now.bCityShore);
			// (Release 2, wayover.ts; built 26 December 2026, off until the owner answers. NOT COMPILED where it was written.) His staff names the crossing to an enemy his army cannot march to.
			Add(TEXT("wayoverrule"), TEXT("The way to an enemy overseas"), TEXT("When your army cannot march to a great enemy, MOVE THE ARMY names the crossing your staff would take to get at it: the harbor to gather at, the beach that leads to the enemy's capital, who would go and what is still missing. One button makes it your plan and sends the corps to the harbor. While it is your plan, your admirals keep a fleet off the beach and clear the sea on the way, if they run your navy. The landing itself is always your own order. Off: you find the way yourself, and your admirals keep to their own plans. Needs the grand campaign."),
				Now.bWayOver ? TEXT("ON") : TEXT("OFF"), Now.bWayOver);
			// (Release 2, grounded.ts; built 25 December 2026, off until the owner answers. NOT COMPILED where it was written.) An air group that rests burns a quarter of its oil.
			Add(TEXT("groundedrule"), TEXT("Grounded aircraft burn less"), TEXT("An air group ordered to rest and refit flies nothing at all: no raid, no escort, no defense against raids, and it is not counted over a battle. From the month after the order it burns a quarter of its oil. The OIL page has one order that stands down every group that has had nothing to fly at since last month, and one that puts them all back on patrol. A computer country short of oil does the same. With it off an air group burns the same oil whether it flies or rests."),
				Now.bGrounded ? TEXT("ON") : TEXT("OFF"), Now.bGrounded);
			// (Release 2, deckswait.ts; built 25 December 2026, off until the owner answers. NOT COMPILED where it was written.) The aircraft of a carrier fleet he keeps under his own orders wait for him.
			Add(TEXT("deckswaitrule"), TEXT("Your own carriers wait for you"), TEXT("While your admirals run the navy, a carrier fleet you keep under your own orders flies no strike as the month opens. Its aircraft wait for you: the list says when it has ships in reach, and you plan the strike yourself from CARRIER AIRCRAFT, with the chance and the losses before you give the order. End the month with no strike planned and your admirals fly it then, so nothing is lost by leaving it to them. With it off your admirals fly the aircraft of every carrier fleet as each month opens, before you see the map."),
				Now.bDecksWait ? TEXT("ON") : TEXT("OFF"), Now.bDecksWait);
			// (Release 2, truewatch.ts; built 25 December 2026, ON since the owner's pick of that day. NOT COMPILED where it was written.) The coast watch warns of a landing only where one can sail.
			Add(TEXT("truewatchrule"), TEXT("The coast watch reports real sailings"), TEXT("In the Pacific your coast watch warns you of a landing only where one can sail as things stand: enemy troops free for it in a harbor within reach, a crossing your ships and aircraft do not bar, and a shore whose garrison would not throw them back. You get a card when a shore's way first lies open and a red row for two months; after them it waits among your standing jobs until more troops could sail. Cover the shore and it leaves the list at once. With it off the watch reports any enemy troops left on a quay within reach of your home coast, whether they can cross or not."),
				Now.bTrueWatch ? TEXT("ON") : TEXT("OFF"), Now.bTrueWatch);
			// (Release 2, armclock.ts; built 24 December 2026, on since Brian chose it that day. NOT COMPILED where it was written.) America arms by events, not by the calendar.
			Add(TEXT("armclockrule"), TEXT("America arms as the war comes closer"), TEXT("America's new formations, its factories' turn to war work and its fleets' moves between the oceans follow America's patience and the wars it is in, not the calendar. The more of its patience is used up the sooner its army grows; at war it grows a month's worth every month, and faster while it is behind. Its factories turn to arms when patience reaches two marks, not in June 1940 and March 1941. The ships history sent to the Atlantic in May 1941 leave when patience is nearly half used up and come back the month Japan is at war with America; if Japan strikes first they never leave. It reads only where America's patience is on. With it off all three come on history's dates."),
				Now.bArmClock ? TEXT("ON") : TEXT("OFF"), Now.bArmClock);
			// (Release 2, noscript.ts and sandbox.ts; built 24 December 2026, on since Brian chose it that day. NOT COMPILED where it was written.) At Anything goes nothing comes by the calendar, and a new campaign deals strengths and wars afresh.
			Add(TEXT("noscriptrule"), TEXT("Anything goes has no script"), TEXT("A campaign started at Anything goes, the last stop of the history dial, is a world of its own. Every country opens with factories, an army, a reserve of men and aircraft by one rule for all: a superpower is still the strongest, but the smallest country can build tanks and aircraft too. Two or three wars, picked by chance, are being fought on the first day, and every country's claims, leanings and goals are dealt afresh. After that no army, ship, aircraft, general or event comes by the calendar, no weapon waits for its year, and every country, yours too, grows by what it builds. At the other four stops it changes nothing. Switched on in a campaign already under way at Anything goes, it puts the calendar away and leaves the armies as they are; with it off history's arrivals come on their dates there again."),
				Now.bNoScript ? TEXT("ON") : TEXT("OFF"), Now.bNoScript);
			// (Release 2, noscript.ts rivalOn and sandclaims.ts; built 24 December 2026. Its ship list row ships ON since the owner's pick "Let Japan demand land" of that day, for the update after 26 December's. NOT COMPILED where it was written.) At Anything goes another great power may demand far ground of a great power nobody beside it is a match for.
			Add(TEXT("rivalrule"), TEXT("A rival's demand"), TEXT("At Anything goes, a neighbor about your size may demand a border province in your first year. America and the Soviet Union have no such neighbor, so nobody asked them for anything. With this on, another great power does: it demands an island or a far province of yours, warns you first, and comes for that ground alone, by land where it borders you and by ship where it has the troopships. Your list says how many divisions there would hold it off. If it takes the ground it offers you peace for that ground and nothing more. With it off no great power demands ground of a greater one. It is read on a campaign's first day and in its first ten months, and at the other four stops of the history dial it changes nothing."),
				Now.bRival ? TEXT("ON") : TEXT("OFF"), Now.bRival);
			// (Release 2, takenheld.ts; built on 22 December 2026 and on since Brian chose it that day. NOT COMPILED where it was written.) What a country takes it has to hold.
			Add(TEXT("takenheldrule"), TEXT("Taken ground must be held"), TEXT("Inside another people's country, a province you have taken goes back to them once no troops of yours or your friends' have stood in it, or in a province beside it, for three months, and the railway through it is blown. One corps holds its own province and every one next door, so an army that goes forward has to leave some men behind it. The list of things to see to warns you two months before and says where one corps would hold the most. With it off a province once taken stays taken with nobody near it. It binds the computer's armies as it binds yours; deserts, colonies overseas and countries that have fallen are left out. It reads beyond Europe on the whole-world map, at the history dial's stops from History's shape onward. It can be switched in any month."),
				Now.bTakenHeld ? TEXT("ON") : TEXT("OFF"), Now.bTakenHeld);
			// (Release 2, wider.ts; built switched off on 22 December 2026 until it has been seen on the Mac. NOT COMPILED where it was written.) More men than history's army for a smaller country that wants them.
			Add(TEXT("widerrule"), TEXT("A wider call-up"), TEXT("In a smaller country you may call up more of your people than the yearly classes bring, so that a rich country with a small army can raise a bigger one. Open the reserve of men and press CALL UP MORE: one in a hundred of your people join the reserve at once, 30,000 men at most, and you may do it again every three months. It takes political capital, more at peace than at war, and their work is missed: a share of your income is lost at first and comes back bit by bit as others take their jobs. A country can call up about one in twelve of its people this way in all, from the land it still holds. With it off the reserve never holds more men than it opened with. The great powers' reserves and the computer's countries stay as they are. It can be switched in any month."),
				Now.bWiderCall ? TEXT("ON") : TEXT("OFF"), Now.bWiderCall);
			// (Release 2, exile.ts; built switched off on 22 December 2026 for Brian to choose. NOT COMPILED where it was written.) A home country that falls is not the end of a player's war.
			Add(TEXT("exilerule"), TEXT("Fight on from the colonies"), TEXT("If your home country falls while you still hold colonies overseas, your government sails to the best of them and you play on from there: the Dutch from the East Indies, the French from Africa, the British from the Empire. What stands at home is lost, the army, the aircraft on its fields and half the treasury, so ship out what you want to save while there is time. The colonies are your country from then on: they pay you, though less than home did, and you raise corps in their ports. If the new capital is taken too, the government moves to the next port while you hold half of them, and with less than that you are beaten. The colonies of a country that has no ships for an army feed their own garrisons. If your side frees the old capital your government goes home. With it off your campaign ends when your home country falls. It takes three provinces of your own overseas. It reads on the whole-world map and can be switched in any month."),
				Now.bExile ? TEXT("ON") : TEXT("OFF"), Now.bExile);
			// (Release 2, roads.ts; built switched off on 16 December 2026 for Brian to choose. NOT COMPILED where it was written.) The computer's Japan chooses among several plans of war.
			Add(TEXT("roadsrule"), TEXT("Japan's war plans differ from war to war"), TEXT("When the computer plays Japan it chooses among several plans of war: south and east together, on America, Britain and the Dutch at once; south for Malaya and the oil of the Indies with America left alone; America first; or west, with the weight of its army on the mainland of Asia. Its staff weighs them each month by what it sees on the map, its oil, how tied down Britain and America are elsewhere, how near China is to breaking, and each war leans its own way, so the choice and its month differ from war to war. The news says which plan it took. With it off the computer's Japan keeps to the one plan, on all three together. When you play Japan nothing is chosen for you: your landing forces for the south, and the ships to carry them, gather when you order it in THE SOUTHERN ARMY, and not on a date. It reads on the whole-world map, at the history dial's stops from History's shape onward: By the book and Close to history keep history's plan. It can be switched in any month."),
				Now.bRoads ? TEXT("ON") : TEXT("OFF"), Now.bRoads);
			// (Release 2, carriers.ts; the rider to rulings 189 and 202) A navy's carriers change their mix of aircraft by date.
			Add(TEXT("wingbydaterule"), TEXT("Carrier wings by date"), TEXT("A navy's carriers change their mix of aircraft on the dates the record gives: Britain's carry more fighters from August 1942, and more aircraft a deck in 1944 and 1945. Aircraft over the new room go to the reserve; new room fills as losses are made good, while the carriers lie in harbor. It applies to every side, the computer's too. It can be switched in any month."),
				Now.bWingByDate ? TEXT("ON") : TEXT("OFF"), Now.bWingByDate);
			Add(TEXT("fleetwhyrule"), TEXT("Admirals' reasons"), TEXT("Where your admirals run the navy for you, each fleet they order says on its page and its card why it is where it is: the enemy fleet it is after, the convoys it guards, the landing it covers, or why it waits in harbor. It changes nothing in the war. It can be switched in any month."),
				Now.bFleetWhy ? TEXT("ON") : TEXT("OFF"), Now.bFleetWhy);
			// (Release 2, buildings.ts; Brian 24 November 2026 18:12Z and 18:13Z) Conquered towns settle, after a short wait.
			Add(TEXT("settledtownsrule"), TEXT("Conquered towns settle"), TEXT("A town taken from another country can put up every kind of building once it has been held three months: markets, schools, drill grounds, hospitals, administration, factories, shipyards and forts. Until then it can put up only an administration and a hospital, and its panel says how many months are left. Every country's conquests settle the same way. It can be switched in any month."),
				Now.bSettledTowns ? TEXT("ON") : TEXT("OFF"), Now.bSettledTowns);
			// (Release 2, buildings.ts; Brian 9 December 2026 18:14Z, "yes to 1 and 2") Three ideas for a town's buildings, each its own row.
			Add(TEXT("secondyardrule"), TEXT("Second builders' yards"), TEXT("A city or a capital can be given a second builders' yard, paid for once on its BUILD board. Two of its buildings then go up at the same time, but never two levels of the same kind. A yard stays with its town. It can be switched in any month."),
				Now.bSecondYard ? TEXT("ON") : TEXT("OFF"), Now.bSecondYard);
			Add(TEXT("towntitlesrule"), TEXT("Town titles"), TEXT("A town with all three buildings of one kind earns a title: a market hall, a merchant quarter and an exchange make a market town, and so on for a college town, a garrison town, a farm town, a hospital town and a county town. That kind of building does a fifth more in a town that carries its title. Titles show on the BUILD board. It can be switched in any month."),
				Now.bTownTitles ? TEXT("ON") : TEXT("OFF"), Now.bTownTitles);
			Add(TEXT("bombedbuildingsrule"), TEXT("Bombed buildings"), TEXT("A heavy bombing raid can bring one of a town's buildings down a level, for every country alike. What came down lies in rubble and is rebuilt for half its price, in half the time. Farms lie outside the towns and are never hit. It needs damaged cities. It can be switched in any month."),
				Now.bBombedBuildings ? TEXT("ON") : TEXT("OFF"), Now.bBombedBuildings);
			// (Release 2, buildings.ts; Brian 9 December 2026, "yes to add") Three more ideas for a town, each its own row.
			Add(TEXT("townsgrowrule"), TEXT("Towns that grow"), TEXT("A busy town grows: once every plot is built and its buildings stand at level 2 on average, it opens a new building plot after nine months, up to two more. A town in ruins or held by an enemy does not grow. Every country's towns grow the same way. It can be switched in any month."),
				Now.bTownsGrow ? TEXT("ON") : TEXT("OFF"), Now.bTownsGrow);
			Add(TEXT("governorsrule"), TEXT("Town governors"), TEXT("A town can be given a governor, paid for once on its BUILD board: a builder (its buildings go up in two-thirds of the time), a merchant (its shops and taxes earn 30% more) or a hard-liner (troops there keep their morale when the war goes badly, and a conquered town gives up more). A country keeps one, and one more for every eight home towns. A governor goes when his town changes hands. It can be switched in any month."),
				Now.bGovernors ? TEXT("ON") : TEXT("OFF"), Now.bGovernors);
			Add(TEXT("sheltersrule"), TEXT("Air-raid shelters"), TEXT("A town can dig air-raid shelters, paid for once on its BUILD board: a raid is then half as likely to bring one of its buildings down. It needs bombed buildings. The computer digs them in towns that have been bombed. It can be switched in any month."),
				Now.bShelters ? TEXT("ON") : TEXT("OFF"), Now.bShelters);
			// (Release 2, railtowns.ts; Brian 10 December 2026, "yes to all") Three more ideas for a town, each its own row.
			Add(TEXT("railtownsrule"), TEXT("Rail towns"), TEXT("Towns on a working railway get their materials by train: their town buildings cost 10% less, and at a junction of four lines or more 20% less and a month sooner. Where a town's line is cut, by bombs, saboteurs or retreating troops, new buildings there take half again as long and those going up slip a month each month it stays cut, two at most. Every country alike. It can be switched in any month."),
				Now.bRailTowns ? TEXT("ON") : TEXT("OFF"), Now.bRailTowns);
			Add(TEXT("evacworksrule"), TEXT("Evacuate the works"), TEXT("With the enemy in one of your towns or next door, one of its factories a month can go by train to the safest town your working lines reach, from the town's BUILD board. It earns nothing for three months on the way, then works there; it is lost if that town falls first. The computer does it only when it is outnumbered there. It can be switched in any month."),
				Now.bEvacWorks ? TEXT("ON") : TEXT("OFF"), Now.bEvacWorks);
			Add(TEXT("builderssoldiersrule"), TEXT("Builders or soldiers"), TEXT("Raising two corps or more at one town in the same month takes the men off its building sites: every town building going up there will be a month later. The town's BUILD board warns you before the second. Every country alike. It can be switched in any month."),
				Now.bBuildersSoldiers ? TEXT("ON") : TEXT("OFF"), Now.bBuildersSoldiers);
			// (Release 2, pressed.ts; Brian 27 November 2026 05:23Z) The beaten side's repairable tanks join the winner's armour.
			Add(TEXT("pressedtanksrule"), TEXT("Captured tanks join the army"), TEXT("After a land battle, a quarter of the beaten side's tanks knocked out on the field can be got running again. They join the winner's own armored and motorized corps that fought, up to the strength each is short of, each worth half one of its own: no spare parts, and a crew new to it. Each month a tenth of them break down, twice that out of supply. In battle a few of the corps' tanks are drawn as the captured make in its own colors. Every country's armies work the same way. It can be switched in any month."),
				Now.bPressedTanks ? TEXT("ON") : TEXT("OFF"), Now.bPressedTanks);
			// (Release 2, airpages.ts; Brian 27 November 2026 05:23Z) A bomber group kept by name has a page of its crews.
			Add(TEXT("crewrollrule"), TEXT("Bomber crews by name"), TEXT("A bomber group whose bombers are kept by name has a THE CREWS button on its page: its bombers one by one, the missions each crew has flown and how near it is to the end of its tour, the crews gone home and the bombers lost. There you choose what finished crews do: train new crews, go on a war bond tour, or both in turn. It changes nothing else in the war. It can be switched in any month."),
				Now.bCrewRoll ? TEXT("ON") : TEXT("OFF"), Now.bCrewRoll);
			// (Release 2, diary.ts, heldline.ts, dumpfires.ts; Brian 27 November 2026 13:40Z) Three more of the playtester's ideas.
			Add(TEXT("diaryrule"), TEXT("The war diary"), TEXT("As each of your months opens, one entry is set down for the month gone: its biggest win and its worst loss among your own corps' battles, in the words of the time. It is told in the month's news, and THE WAR DIARY on the month's report keeps them all. It changes nothing in the war. It can be switched in any month."),
				Now.bWarDiary ? TEXT("ON") : TEXT("OFF"), Now.bWarDiary);
			Add(TEXT("heldlinerule"), TEXT("Held the line"), TEXT("A corps that holds its ground when the attack had three chances in four or better of carrying it earns the 'held the line' ribbon, once. The men feel it at once, and for the rest of the war its morale settles a little higher. Every country's corps earn it the same way. It can be switched in any month."),
				Now.bHeldLine ? TEXT("ON") : TEXT("OFF"), Now.bHeldLine);
			// (Release 2, armistice.ts; the campaign playtest's find of 22 December 2026) Vichy France keeps an army at home.
			Add(TEXT("armisticearmyrule"), TEXT("The Armistice Army"), TEXT("If France signs an armistice, the French troops still standing in the south stay under arms for the new government at Vichy: six divisions at most, with no tanks or heavy guns, and one corps guards its capital. A neighbor who wants the south has to fight for it. Off, the armistice disbands every French corps in France and Vichy France keeps only its troops overseas. It acts on the day France signs, so a war where France has already fallen is unchanged. It can be switched in any month."),
				Now.bArmisticeArmy ? TEXT("ON") : TEXT("OFF"), Now.bArmisticeArmy);
			// (Release 2, government.ts; the campaign playtest's find 12 of 24 December 2026) The cabinet asks for no enemy town while the country can fall.
			Add(TEXT("cabinetalarmrule"), TEXT("The cabinet heeds the alarm"), TEXT("While your country can fall next month, the war cabinet asks for no enemy town: it asks you to hold the capital, or for nothing. A town it had asked for already is set aside until the danger has passed, and its clock does not run. Off, the cabinet sets its directives whatever the danger. It can be switched in any month."),
				Now.bCabinetAlarm ? TEXT("ON") : TEXT("OFF"), Now.bCabinetAlarm);
			// (Release 2, aims.ts; the campaign playtest's find 1 of 24 December 2026) One near aim beside the three campaigns.
			Add(TEXT("nextaimrule"), TEXT("The next aim"), TEXT("Beside your three campaigns you always have one near aim with about a year to run: an offer, never a duty. One line of news says when it is set, won or left, and a new one follows the month after. Nothing is won or lost by it but the aim itself. Off, only your three campaigns stand. It can be switched in any month."),
				Now.bNextAim ? TEXT("ON") : TEXT("OFF"), Now.bNextAim);
			// (Release 2, annexasks.ts; the campaign playtest's second look of 24 December 2026, find 6) Land that a dated event would hand him is his cabinet's question first.
			Add(TEXT("annexasksrule"), TEXT("The cabinet asks first"), TEXT("Where the course of the war would hand your country land you gave no order for, such as the Baltic states to the Soviet Union, your war cabinet asks you first: a card, a row on your list and two answers. Nothing happens unless you say yes, and a no stands for the whole war. Computer countries are not asked. Off, such land comes to you unasked, as it does to them. It can be switched in any month."),
				Now.bAnnexAsks ? TEXT("ON") : TEXT("OFF"), Now.bAnnexAsks);
			// (Release 2, staffspends.ts; the campaign playtest's third round of 24 December 2026, find 2) A staff that spends what it is given.
			Add(TEXT("staffspendsrule"), TEXT("The staff spends"), TEXT("With recruitment on your staff's desk it spends its share of each month's money, raises smaller corps where a full one is out of reach, puts the rest into your towns, and says so each month. Off, it spends a share of the treasury as it stands, on corps of full size only, and money can pile up. It can be switched in any month."),
				Now.bStaffSpends ? TEXT("ON") : TEXT("OFF"), Now.bStaffSpends);
			// (Release 2, wish.ts) MAKE IT HAPPEN on the BUILD screen: one press, and his staff takes every step to a unit.
			Add(TEXT("wishrule"), TEXT("One press to any unit"), TEXT("On the BUILD screen, a unit you cannot order yet shows the road to it, with a month for every step, and one button: MAKE IT HAPPEN. Your staff then does the research, builds the factory or the shipyard, saves the money and orders the unit, each in the first turn it can, for up to three units at once. Off, each step is a press of your own. It needs Quick building, and it can be switched in any month."),
				Now.bWish ? TEXT("ON") : TEXT("OFF"), Now.bWish);
			Add(TEXT("forcesrule"), TEXT("A whole force at one press"), TEXT("On the BUILD screen, press how you want to fight and a whole force for it stands ready: tanks, infantry and guns to break a line, fighters and bombers for the sky, a squadron for the sea. Add units, take some away or swap one for another. One button has your staff build them all, and you see the month each one is here. Needs the row One press to any unit."),
				Now.bForces ? TEXT("ON") : TEXT("OFF"), Now.bForces);
			Add(TEXT("dumpfiresrule"), TEXT("Supply dumps that burn"), TEXT("Where enemy aircraft badly bomb a forward dump, it burns: it smokes on the map that month and the next, and in the month after the bombing the corps of its side near it have one move less, for want of the fuel and shells that went up. Every country's dumps burn the same way. It needs the forward dumps, which a war takes only as it opens, so it reaches new wars."),
				Now.bDumpFires ? TEXT("ON") : TEXT("OFF"), Now.bDumpFires);
			// (Release 2, game.ts trueReach; the design director's fairness gate passed 27 November 2026 15:53Z) Ports fed only where an ally's ships truly reach.
			// (The UI director's words, 27 November 2026 16:00Z and 16:03Z: a press in the war's first month changes this war, so the Supply columns forms.)
			Add(TEXT("truereachrule"), TEXT("Supply ships need a way through"), Now.bTrueReachCan
					? TEXT("Supplies by sea reach a port only where the ships carrying them can sail there, by seas open to them the whole way. A sea the enemy has shut to a country is shut to every ship carrying its supplies, its allies' too. A fortress's stores are its holder's: a port that changes hands keeps none of the stores laid in by the last. With the Central Mediterranean shut, Malta is harder to hold. Off: a port is fed while any sea off its harbor is open to one who feeds it, however the ships would get there. It applies to every side, the computer's too. This changes how campaigns turn out. It can be switched in the campaign's first month only.")
					: Now.bTrueReachOn
					? TEXT("Supplies by sea reach a port only where the ships carrying them can sail there, by seas open to them the whole way. A sea the enemy has shut to a country is shut to every ship carrying its supplies, its allies' too. A fortress's stores are its holder's: a port that changes hands keeps none of the stores laid in by the last. With the Central Mediterranean shut, Malta is harder to hold. Off: a port is fed while any sea off its harbor is open to one who feeds it, however the ships would get there. It applies to every side, the computer's too. This changes how campaigns turn out. It stays on in this campaign to the end.")
					: TEXT("Supplies by sea reach a port only where the ships carrying them can sail there, by seas open to them the whole way. A sea the enemy has shut to a country is shut to every ship carrying its supplies, its allies' too. A fortress's stores are its holder's: a port that changes hands keeps none of the stores laid in by the last. With the Central Mediterranean shut, Malta is harder to hold. Off: a port is fed while any sea off its harbor is open to one who feeds it, however the ships would get there. It applies to every side, the computer's too. This changes how campaigns turn out. It stays off in this campaign to the end. A new campaign begun in September 1939 opens with it on."),
				Now.bTrueReachOn ? TEXT("ON") : TEXT("OFF"), Now.bTrueReachOn);
			// (Release 2, wornout.ts, fieldhospitals.ts, intercepts.ts; Brian 27 November 2026 17:10Z) Three of the six ideas of batch 3.
			Add(TEXT("wornoutrule"), TEXT("Worn out in the line"), TEXT("Every month a corps fights, or marches or goes without supply with the enemy next door, it loses a little of its edge, up to 5% weaker. A whole month in supply with no march and no fight brings it all back, even in the line. The corps card and the attack card say it. Every country's corps wear the same way. This changes how campaigns turn out. It can be switched in any month."),
				Now.bWornOut ? TEXT("ON") : TEXT("OFF"), Now.bWornOut);
			Add(TEXT("hospitalsrule"), TEXT("Field hospitals"), TEXT("Many of the men a corps loses in battle are wounded who can come back. While the corps is in supply, some of them rejoin it each month, free, and more where a Medicine building stands in its province or next door. Cut off, they wait, and some never come back. With this on, a Medicine building sends the wounded back faster instead of speeding a resting corps' new drafts; its extra rest stays. Every country's corps alike. This changes how campaigns turn out. It can be switched in any month."),
				Now.bFieldHospitals ? TEXT("ON") : TEXT("OFF"), Now.bFieldHospitals);
			Add(TEXT("interceptsrule"), TEXT("Radio intercepts"), TEXT("When an enemy staff orders a main effort against you or an ally, you may overhear the order in the news, a month before the blow. It is heard where your front touches the place it names, and where you have built more of the Intelligence research than that enemy has of counter-intelligence. An enemy that has turned one of your agents can feed you a false order, and a false one always comes through unusually clear. It changes nothing else in the war. It can be switched in any month."),
				Now.bIntercepts ? TEXT("ON") : TEXT("OFF"), Now.bIntercepts);
			// (Release 2, bargains.ts; Brian's yes of 22 November 2026, switched on for his ask of 8 December 2026 as Sweden.)
			Add(TEXT("bargainsrule"), TEXT("Neutral war sales"), TEXT("A country outside the war sells its goods to the countries at war: Sweden its iron ore, Turkey its chrome, Spain and Portugal their tungsten, Argentina its beef, and every other neutral its exports. Each sale runs for a term and is paid in money every month. When a term ends, the countries at war bid and the seller chooses; where you are the seller, you choose, on the sealed-letter sign at your capital. Selling to one side wins its favor and tries the other side's patience. Every country buys and sells by the same rules. This changes how campaigns turn out. It can be switched in any month."),
				Now.bBargains ? TEXT("ON") : TEXT("OFF"), Now.bBargains);
			// (Release 2, bargains.ts, watch.ts, surplus.ts; Brian 8 December 2026 23:03Z, "do all 3", for the small countries.)
			Add(TEXT("splitsalerule"), TEXT("Split the sale"), TEXT("When both sides of the war bid for a neutral's goods, the seller can sell half to each: each buyer pays half its own bid and takes half the goods, for the year. The seller earns less than from the higher bid alone, but neither side's patience with it falls for the sale. Where you are the seller, SELL HALF TO EACH is on the sealed-letter sign at your capital; a computer neutral splits only when the armies of both sides stand at its border. Every country by the same rules. This changes how campaigns turn out. It can be switched in any month."),
				Now.bSplitSale ? TEXT("ON") : TEXT("OFF"), Now.bSplitSale);
			Add(TEXT("borderwatchrule"), TEXT("Armed watch"), TEXT("A neutral country can keep its army on watch at the border, for a fifth of its income every month. While it keeps the watch, no great power can take it by surprise, and a great power that wants its land must bring twice the usual force to its border before it may press the claim. Order or stand down the watch in the foreign office, in the room ARMS AND THE BORDER. A computer neutral keeps one when it is threatened. Claims on a neutral's land happen only at the history settings Loose and Anything goes. Every country by the same rules. This changes how campaigns turn out. It can be switched in any month."),
				Now.bBorderWatch ? TEXT("ON") : TEXT("OFF"), Now.bBorderWatch);
			Add(TEXT("surplusrule"), TEXT("Surplus arms"), TEXT("A small country can buy a great power's older fighters or tanks for a little over half the new price. A great power at peace and not on the other side of the buyer's enemies sells; the fighters or the tank corps arrive a few months later, a little worn, and the money goes to the seller when they arrive. If the seller goes to war first, the order is canceled and paid back. Order them in the foreign office, in the room ARMS AND THE BORDER. Only the player orders them: the computer's small countries never do. This changes how campaigns turn out. It can be switched in any month."),
				Now.bSurplusArms ? TEXT("ON") : TEXT("OFF"), Now.bSurplusArms);
			// (Release 2, weather.ts, wxstations.ts, squeeze.ts; Brian 22 December 2026 02:54Z, "go"; the weather is his own ask of 16 November.)
			Add(TEXT("weatherrule"), TEXT("Weather over the war"), TEXT("Every month each part of the world has a clear sky, cloud or a closed sky, worse in winter. Under cloud bombers miss more and aircraft count for less over a battle. Under a closed sky nothing flies there at all, for either side, so an army weak in the air can choose its moment. The map shows the clouds, and THE WEATHER in your rooms says what each sky means and what is likely next month. The same sky for every country. This changes how campaigns turn out. It can be switched in any month."),
				Now.bWeatherOver ? TEXT("ON") : TEXT("OFF"), Now.bWeatherOver);
			Add(TEXT("wxstationsrule"), TEXT("Weather stations"), TEXT("Build weather posts on far coasts, or send weather ships to sea, and you know what weather is coming to your front. With a good forecast your bombers go on the clearest days, your landings on the calmest, your attacks on the day that suits your air force, and your fleets slip through between storms. A post falls with its province. A weather ship can be sunk, and the enemy can raid any station it has heard on the radio. You can raid theirs. Order them in the room THE WEATHER. It needs Weather over the war. Every country by the same rules. This changes how campaigns turn out. It can be switched in any month."),
				Now.bWxStations ? TEXT("ON") : TEXT("OFF"), Now.bWxStations);
			Add(TEXT("squeezerule"), TEXT("Squeeze the occupied land"), TEXT("Take more money, food and oil from a province you occupy. Your troops there also eat better when their supply columns are caught. But the people grow angrier every month: they hide more of what they have, they join the partisans on the roads, they blow up railways and factories, and they help the army that comes to free them. The anger lasts long after you ease off, so it is a loan against the future: a few months pay, a year or two cost more than they bring. Order it in the room THE OCCUPIED LAND or on a province's own card. Every country by the same rules. This changes how campaigns turn out. It can be switched in any month."),
				Now.bSqueezeLand ? TEXT("ON") : TEXT("OFF"), Now.bSqueezeLand);
			// (Release 2, stormwait.ts, bread.ts; Brian 23 December 2026 03:45Z, "keep going".)
			Add(TEXT("stormwaitrule"), TEXT("Attack under a storm"), TEXT("Tell an army to hide and wait for a storm: press WAIT FOR A STORM on the attack card. In the month the sky closes over its target no aircraft fly, and the army comes out of the storm at a line that did not see it. The longer it has hidden, the greater the surprise, but the enemy can notice it and then it starts again. It attacks by itself as you end that month, unless you lead it yourself. It needs Weather over the war. Every country by the same rules. This changes how campaigns turn out. It can be switched in any month."),
				Now.bStormWait ? TEXT("ON") : TEXT("OFF"), Now.bStormWait);
			Add(TEXT("breadrule"), TEXT("Bread trains"), TEXT("Send your own supplies to people who go hungry. In a province you occupy, bread calms the anger faster than time does and thins out the partisans. A neutral country that bought its food abroad goes hungry when the war shuts its seas and borders, and bread turns its people toward your side. It does not make them join: your envoys do that. The trains run every month until you stop them, and your own armies eat first. Order them in the room BREAD TRAINS, in THE OCCUPIED LAND or on a province's own card. Every country by the same rules. This changes how campaigns turn out. It can be switched in any month."),
				Now.bBreadTrains ? TEXT("ON") : TEXT("OFF"), Now.bBreadTrains);
			// (Release 2, unitcards.ts; Brian 9 December 2026 17:59Z, yes to all three unit card ideas.)
			Add(TEXT("vetcadresrule"), TEXT("Veteran cadres"), TEXT("A new corps can be raised round men from one of your seasoned corps. Press VETERANS under a corps' card on a town's TROOPS board: the most experienced corps that can spare them gives a tenth of its men and a little of its edge, and the new corps forms with a good share of their experience. A corps gives once in six months. Only you order it: the computer's armies never do. It can be switched in any month."),
				Now.bVetCadres ? TEXT("ON") : TEXT("OFF"), Now.bVetCadres);
			Add(TEXT("rushrule"), TEXT("Rush orders"), TEXT("A corps that is forming can be brought on a month sooner, for a quarter of a new corps' price each month, up to half its months. It starts a little greener for the time it did not spend on the ranges. Press RUSH on its card in IN TOWN NOW on the TROOPS board. Only you order it: the computer's armies never do. It can be switched in any month."),
				Now.bRushOrders ? TEXT("ON") : TEXT("OFF"), Now.bRushOrders);
			Add(TEXT("refillrule"), TEXT("Refill from the card"), TEXT("A worn corps can be sent every man it is short of at once, for twice what the month's drafts cost. Press REFILL on its card in the army tray. The men reach it whole as your next month opens, if its supply line is open; if not, the money comes back. Only you order it: the computer's armies never do. It can be switched in any month."),
				Now.bRefillCards ? TEXT("ON") : TEXT("OFF"), Now.bRefillCards);
			// (Release 2, unitcards.ts; Brian 9 December 2026 20:49Z "yes to add": the second three unit card ideas.)
			Add(TEXT("retrainrule"), TEXT("Retrain a corps"), TEXT("A corps standing quiet at home, in supply, can be retrained as another arm: infantry as tanks or motorized infantry, cavalry as motorized. Press its RETRAIN AS button on its card in the army tray. It keeps its name, its record and its men, and most of its experience; it pays a share of a new corps' price, and takes no orders for a few months. Driven from home or cut off meanwhile, the retraining is cut short and the money lost. Only you order it: the computer's armies never do. It can be switched in any month."),
				Now.bRetrainCorps ? TEXT("ON") : TEXT("OFF"), Now.bRetrainCorps);
			Add(TEXT("owncorpsrule"), TEXT("Build your own corps"), TEXT("Pick a new corps' size on its card on a town's TROOPS board, one division at a time with - and +, from one division to four. Each division costs its share of the price, and a corps bigger than its arm's usual takes a month longer for each extra division. Only you order it: the computer's armies raise theirs at the usual size. It can be switched in any month."),
				Now.bOwnCorps ? TEXT("ON") : TEXT("OFF"), Now.bOwnCorps);
			Add(TEXT("traitsrule"), TEXT("Battle traits"), TEXT("A corps that becomes a veteran learns one specialty: street fighting, river crossing, winter fighting, or rough ground (forest, hills, mountains, marsh). It fights 15% stronger where its trade applies, and keeps it while it stays seasoned. Pick yours on its card in the army tray. Every army's veterans learn one: the computer's by where they stand. This changes how campaigns turn out. It can be switched in any month."),
				Now.bBattleTraits ? TEXT("ON") : TEXT("OFF"), Now.bBattleTraits);
			// (Release 2, unitcards.ts; Brian 10 December 2026 13:26Z "yes to all": the third three unit card ideas.)
			Add(TEXT("habitsrule"), TEXT("Old habits"), TEXT("A corps that has just retrained as another arm fights its first battle the old way, 12% weaker attacking and holding, unless a general who knows its new arm leads it: a leader of fast troops for tanks and motorized infantry, any general for men on foot. One battle and it has learned. Only your corps retrain, so only yours feel it. It can be switched in any month."),
				Now.bOldHabits ? TEXT("ON") : TEXT("OFF"), Now.bOldHabits);
			Add(TEXT("handdownrule"), TEXT("Hand-me-down guns"), TEXT("A corps that retrains leaves its old guns in the depot of the town where it retrained. The next corps of that arm you raise there within a year costs 30% less: OLD GUNS shows on its card on the town's TROOPS board. It can be switched in any month."),
				Now.bHandDownGuns ? TEXT("ON") : TEXT("OFF"), Now.bHandDownGuns);
			Add(TEXT("groupsrule"), TEXT("Battle groups"), TEXT("One of your corps can lend one division to a corps of the other arm in the same province, tanks to men on foot or men on foot to tanks. Press LEND A DIVISION on its card in the army tray. The division fights with its battle group, counts with it for combined arms, and shares its losses; CALL BACK brings it home where both stand. Switched off, every lent division goes home. It can be switched in any month."),
				Now.bBattleGroups ? TEXT("ON") : TEXT("OFF"), Now.bBattleGroups);
			// (Release 2, support.ts; the land playtest of 15 December 2026, ODDS-4: the card's anti-tank guns by research, never the year.)
			Add(TEXT("gunsbyresearchrule"), TEXT("Anti-tank guns by research"), TEXT("A line's own anti-tank guns are the ones its country has researched (Anti-tank guns, then Submachine guns and mortars), never the year's, and attacking tanks are measured against the tanks those guns were made to stop, so the same two armies get the same odds in any year. Off: the guns and the tanks they face go by the year. It can be switched in any month."),
				Now.bGunsByResearch ? TEXT("ON") : TEXT("OFF"), Now.bGunsByResearch);
			// (Release 2, realluck.ts; the land playtest of 15 December 2026, ODDS-6 to ODDS-8; Brian 22 December 2026: "Yes, like real battles".)
			Add(TEXT("realluckrule"), TEXT("Luck like real battles"), TEXT("A land attack wins about as often as attacks at the same odds did in 457 real battles: an even fight a little more than half the time, three to one about 85 times in 100, and no odds make it sure. Each army has its own breaking point, new in every battle, so losses differ too. The chance on the card is the chance you get, whether you fight it or your staff does. Off: a small edge nearly always wins. It can be switched in any month, and holds in a battle of your own."),
				Now.bRealLuck ? TEXT("ON") : TEXT("OFF"), Now.bRealLuck);
			// (Release 2, tankcard.ts; the land playtest of 15 December 2026, ODDS-5 and ODDS-2: tanks on the battle card.)
			Add(TEXT("tankstandrule"), TEXT("Tanks can hold against tanks"), TEXT("A defending tank corps counts for as much against attacking tanks as they do, and a little more for firing from cover, so two equal tank armies meet at about even odds. Against men on foot nothing changes: tanks still hold ground poorly without infantry. Off: a defending tank corps counts for less than half of an attacking one, whatever it meets. It can be switched in any month."),
				Now.bTankStand ? TEXT("ON") : TEXT("OFF"), Now.bTankStand);
			Add(TEXT("tankworthrule"), TEXT("The odds count how good the tanks are"), TEXT("Where tanks meet tanks, the odds before a battle count whose guns get through whose armor, as the battle itself does: Panthers against light tanks read better than light tanks against Panthers. Each country's tanks are the ones it has researched. Off: every tank corps reads the same on the card, and the difference shows only in the battle. It can be switched in any month."),
				Now.bTankWorth ? TEXT("ON") : TEXT("OFF"), Now.bTankWorth);
			// (Release 2, townqueue.ts; Brian 25 November 2026 13:41Z: "easy to manage the cities") What each town builds next, in order.
			Add(TEXT("townqueuerule"), TEXT("Building queues"), TEXT("Each of your towns can be given its next buildings in order. At the opening of your month, once a town's builders are free and the treasury can pay, the next on its list is ordered for you at that day's price, as if you had pressed BUILD yourself. One the treasury cannot pay for yet waits at the head of its town's list. Your staff never touches a queue. It can be switched in any month."),
				Now.bTownQueue ? TEXT("ON") : TEXT("OFF"), Now.bTownQueue);
			// (Release 2, citydefences.ts; Brian 24 November 2026 22:08Z; the design director's ruling of 25 Nov 2026 02:23Z) City defences.
			// The town's guns against tanks ship off behind their own sub-switch, flakGround, with no row (the design director, 25 Nov
			// 22:10Z), so the text ends at the garrison's three months, as the bridge's note does.
			Add(TEXT("citydefencesrule"), TEXT("City defenses"), TEXT("Searchlights to build beside the anti-aircraft guns. By night the guns fire almost blind unless Fighter control's radar lays them; searchlights help the radar-laid guns and the night fighters, and fail under cloud and against very large raids. A garrison digs in to the town it holds, a month at a time for up to three months. Off, the guns are as good by night as by day, and a town is only as strong as its walls and forts. It can be switched in any month."),
				Now.bCityDefences ? TEXT("ON") : TEXT("OFF"), Now.bCityDefences);
			Add(TEXT("columns"), TEXT("Supply columns"), Now.bColumnsCan
					? TEXT("Each month trucks carry the supplies from the railhead to the armies beyond it, and you see them on the roads. Enemy aircraft, and partisans on occupied ground, can catch them, and what burns on the road never reaches the front. It can be switched in the campaign's first month only.")
					: TEXT("Each month trucks carry the supplies from the railhead to the armies beyond it, and you see them on the roads. Enemy aircraft, and partisans on occupied ground, can catch them. It was set as this campaign opened, and stays as it was set."),
				Now.bColumnsOn ? TEXT("ON") : TEXT("OFF"), Now.bColumnsOn);
			// (Release 2, logistics.ts) The three supply orders on top of the columns, each its own switch.
			const TCHAR* const Needs = Now.bColumnsOn ? TEXT("") : TEXT(" It works only with the supply columns on.");
			const TCHAR* const When = Now.bColumnsCan ? TEXT(" It can be switched in the campaign's first month only.") : TEXT(" It was set as this campaign opened, and stays as it was set.");
			Add(TEXT("logistics:lorryShift"), TEXT("Move the trucks"), *FString::Printf(TEXT("A country has as many trucks as its industry builds and its fuel keeps running. Name the front they go to first, on the SUPPLY COLUMNS page; the other fronts share what is left.%s%s"), Needs, When),
				Now.bLorryShiftSet ? TEXT("ON") : TEXT("OFF"), Now.bLorryShiftSet);
			Add(TEXT("logistics:wagons"), TEXT("Horse-drawn wagons"), *FString::Printf(TEXT("What the trucks cannot carry goes by horse and wagon, slower. Mud bogs trucks down worse than horses; snow and the desert are harder on horses. Off, what the trucks cannot carry is left at the railhead.%s%s"), Needs, When),
				Now.bWagonsSet ? TEXT("ON") : TEXT("OFF"), Now.bWagonsSet);
			Add(TEXT("logistics:dumps"), TEXT("Forward dumps"), *FString::Printf(TEXT("Stock a dump of supplies beyond the railhead, on the SUPPLY COLUMNS page: the armies near it are fed by a shorter road. Enemy bombers burn part of it, and if its ground is lost it is burned.%s%s"), Needs, When),
				Now.bDumpsSet ? TEXT("ON") : TEXT("OFF"), Now.bDumpsSet);
			// (Release 2, the spies thread of 24 November 2026: Brian played and saw no spies.) All of release 2's secret war
			// under one switch, in the campaign's first month only.
			Add(TEXT("secretwar"), TEXT("The secret war"), Now.bSecretWarCan
					? TEXT("Your service opens the war with agents already at work on the map: one on guard at home, one hunting enemy agents on your front, and others watching your likeliest enemies. Every country at war with you sends agents of its own, and the ones your hunters uncover stand on the map to be arrested or turned. Agents can steal the enemy's orders. Off, you recruit and send agents as before, and the enemy's saboteurs are only a chance each month. It can be switched in the campaign's first month only.")
					: TEXT("Your service opened the war with agents already at work; every country at war with you sends agents of its own, which your hunters can uncover, arrest or turn; agents can steal the enemy's orders. It was set as this campaign opened, and stays as it was set."),
				Now.bSecretWar ? TEXT("ON") : TEXT("OFF"), Now.bSecretWar);
			// (Release 2, spycraft.ts; Brian 9 December 2026 17:59Z: yes to Night drop, Cover stories and Radio hunters.)
			// Each its own switch, any month; they work with the secret service's agents, so a campaign with none has nothing to show.
			Add(TEXT("spydroprule"), TEXT("Night drops"), *FString::Printf(TEXT("An agent can be dropped by parachute, by night, onto enemy or neutral ground within your bombers' reach of one of your airfields. The agent is at work there the same month instead of a month on the road, for %s, but the landing is the danger: %d%% more chance of being caught in the first month. Pick the agent up, choose NIGHT DROP on the card, and right-click where to drop. It can be switched in any month."), *FText::AsNumber(Now.SpyDropCost).ToString(), Now.SpyDropRisk),
				Now.bSpyDrop ? TEXT("ON") : TEXT("OFF"), Now.bSpyDrop);
			Add(TEXT("spycoverrule"), TEXT("Cover stories"), TEXT("Each agent can work under a cover, chosen on the agent's card. A diplomat is caught half as often in a country at peace with yours and, if caught there, is expelled and comes home rather than being lost, but only watches and reads the books. A journalist reaches a country at peace with yours the same month, and is caught a quarter more often. A businessman reads a government's books in any of its towns with industry, not only its capital, but in a country at war with yours is caught a quarter more often. Abroad, a new cover takes a month. It can be switched in any month."),
				Now.bSpyCover ? TEXT("ON") : TEXT("OFF"), Now.bSpyCover);
			Add(TEXT("spyradiorule"), TEXT("Radio hunters"), TEXT("Each agent abroad reports by radio often, with fresh news, or rarely: caught less often, but the armies the agent watches are known only as last month's report. Radio-detection vans, built in the secret service, help your hunters find enemy agents at home; a country at war with you builds its own once it has met your agents, and an agent there who reports often is in more danger. It can be switched in any month."),
				Now.bSpyRadio ? TEXT("ON") : TEXT("OFF"), Now.bSpyRadio);
			// (Release 2, spyops.ts; Brian 9 December 2026 20:49Z, confirmed 23:02Z: yes to Dummy armies, Arm the resistance and
			// Prisoner swaps.) Each its own switch, any month; all three are worked from the secret service's page.
			Add(TEXT("dummyrule"), TEXT("Dummy armies"), *FString::Printf(TEXT("In the secret service, set out rubber tanks, empty tents and a radio unit playing an army's traffic on a province of yours on the front, for %s. For three months the enemy beside it weighs it as a real army and sends its reserves that way, unless it sees through it, which is likelier where one of its agents watches. Two at a time. It can be switched in any month."), *FText::AsNumber(Now.OpsDummyCost).ToString()),
				Now.bOpsDummy ? TEXT("ON") : TEXT("OFF"), Now.bOpsDummy);
			Add(TEXT("armsrule"), TEXT("Arm the resistance"), *FString::Printf(TEXT("An agent of yours at work in occupied ground can call for rifles to be dropped to the partisans by night, for %s, from an airfield of yours within a bomber's reach. For six months they ambush more of the occupier's supply columns there and beside it. Meeting them brings the agent into the open: more chance of being caught that month and the next. It works only with the supply columns on. It can be switched in any month."), *FText::AsNumber(Now.OpsArmsCost).ToString()),
				Now.bOpsArms ? TEXT("ON") : TEXT("OFF"), Now.bOpsArms);
			Add(TEXT("swaprule"), TEXT("Prisoner swaps"), TEXT("An agent of yours caught abroad is held prisoner instead of being lost, and an enemy agent your hunters arrest is held by you. In the secret service, trade one for one: yours comes home with all its experience. A country at war with you may shoot a prisoner; one at peace sends the agent home after a year. It can be switched in any month."),
				Now.bOpsSwap ? TEXT("ON") : TEXT("OFF"), Now.bOpsSwap);
			// (Release 2, spyreport.ts; Brian 9 December 2026 23:04Z, ghosts picked 10 December 13:00Z.)
			Add(TEXT("liesrule"), TEXT("False reports"), TEXT("Enemy counter-spies feed your agents armies that are not there, more often the stronger their counter-intelligence and the greener your agent. The secret service's INTELLIGENCE REPORT grades each sighting from SURE to DOUBTFUL by the source, never by whether it is true. An army only reported stands on your map as a pale ghost with a question mark and counts in your attack odds until an air photograph, a second agent or a battle checks it. It can be switched in any month."),
				Now.bSpyLies ? TEXT("ON") : TEXT("OFF"), Now.bSpyLies);
			// (Release 2, spychecks.ts; Brian 22 December 2026 02:54Z "go": three ways to check a report.)
			Add(TEXT("prisonersrule"), TEXT("Prisoners talk"), TEXT("After a battle you win, attacking or holding, the prisoners name the enemy armies in the provinces beside it. Those armies are identified for the month, a false report there is found out, and the intelligence report stamps the rest CONFIRMED. Only for your own corps' battles. It can be switched in any month."),
				Now.bSpyPrisoners ? TEXT("ON") : TEXT("OFF"), Now.bSpyPrisoners);
			Add(TEXT("patrolsrule"), TEXT("Night patrols"), TEXT("Look at an enemy army beside your front, or open the intelligence report, and press SEND A PATROL. The corps beside it sends men across by night and keeps its moves. They come back next month with the truth of what stands there, unless they are caught, which is likelier in open country than in woods or hills. The enemy is then on his guard: your attacks there are a little weaker that month and the next. A probe answers at once, but costs moves and more men. It can be switched in any month."),
				Now.bSpyPatrols ? TEXT("ON") : TEXT("OFF"), Now.bSpyPatrols);
			Add(TEXT("papersrule"), TEXT("Neutral newspapers"), TEXT("In the intelligence report, have the Stockholm or Lisbon papers read for a little money each month, while their country is neutral. They write of enemy armies far out of your sight: about half of it is so, the rest is propaganda, and all of it is graded DOUBTFUL. A story stands on your map as a pale army with a question mark until a photograph, an agent, a patrol or prisoners check it. It works only while False reports is on. It can be switched in any month."),
				Now.bSpyPapers ? TEXT("ON") : TEXT("OFF"), Now.bSpyPapers);
			// (Release 2, radiosilence.ts and escapelines.ts; Brian 23 December 2026 "keep going": two more spy ideas.)
			Add(TEXT("silencerule"), TEXT("Radio silence"), TEXT("Pick up an army of yours near the enemy and press RADIO SILENCE. Its radios go off the air for up to three months, and the other countries lose track of it wherever it marches: only its outposts still show. From the next month on its first attack takes the enemy by surprise, though orders sent by dispatch rider make it fight a little less smoothly. An enemy agent, a photograph, your own captured orders or a battle gives it away. Two armies at a time. It works only while The enemy under your fog is on. It can be switched in any month."),
				Now.bRadioSilence ? TEXT("ON") : TEXT("OFF"), Now.bRadioSilence);
			Add(TEXT("escaperule"), TEXT("Escape lines"), TEXT("In the secret service, an agent at work in occupied ground can open an escape line for a little money each month. Families there hide some of your bomber crews and fighter pilots shot down on raids that pass near it, and two months later they are home with all they have learned. The police look for the safe houses, the harder the more men are in them: if the agent is caught, everyone still hidden is taken prisoner. It can be switched in any month."),
				Now.bEscapeLines ? TEXT("ON") : TEXT("OFF"), Now.bEscapeLines);
			// (Release 2, staffcards.ts; Brian 15 December 2026 13:54Z "do all 3": the computer opponent plans like a general.)
			Add(TEXT("preparesrule"), TEXT("The enemy prepares"), TEXT("Computer-led countries use the unit cards as you do, by the same rules and at the same prices. They send replacements at once to the worn corps of an attack, their tank corps in contact take an infantry division from the corps beside them, they rush new units while an enemy stands near their capital, and they raise new corps round veterans. Each only while that order's own switch is on. Your allies' staffs do the same. Switched off, they leave all four to you. It can be switched in any month."),
				Now.bStaffPrepares ? TEXT("ON") : TEXT("OFF"), Now.bStaffPrepares);
			// (Release 2, spystaff.ts; the same ask, piece 2.)
			Add(TEXT("spystaffrule"), TEXT("The enemy's spies serve his general"), TEXT("A computer-led staff that means to attack you sends an agent in behind that sector first: a saboteur for the railway on your home ground, or rifles for the partisans in ground you occupy, and its watchers go to the province it will strike. Your hunters can find these agents and your guards can stop them, and one uncovered just behind your front is a warning of where the blow will fall. A country will not shoot a prisoner it could trade. Switched off, enemy agents strike and watch by chance, as before. It can be switched in any month."),
				Now.bStaffSpies ? TEXT("ON") : TEXT("OFF"), Now.bStaffSpies);
			// (Release 2, staffdummy.ts; the same ask, piece 3.)
			Add(TEXT("enemydummyrule"), TEXT("The enemy's dummy armies"), TEXT("A computer-led staff at war with you sets out dummy armies as you can, by the same rule and at the same price: rubber tanks, empty tents and a radio unit playing an army's traffic. It does it on a quiet sector, to hide a weak place you threaten or to hold your reserves far from where its real blow will fall, and not twice running in the same place. Your forward posts report one as corps not confirmed, and your attack odds count it. An air photograph or a battle there finds it out at once; your forward posts see through it in time, an agent of yours at work there or next door much sooner. It works only while Dummy armies and False reports are on. Switched off, only you set out dummy armies. It can be switched in any month."),
				Now.bStaffDummies ? TEXT("ON") : TEXT("OFF"), Now.bStaffDummies);
			// (Release 2, staffchecks.ts; the same ask, piece 4.)
			Add(TEXT("dummycheckrule"), TEXT("The enemy checks your dummy armies"), TEXT("Your dummy army now does more, and the enemy does more about it. While a computer-led staff believes one, it will not attack that province at odds it would otherwise have taken, and one corps will not walk into an empty province that has one. A staff that wants the ground checks the report first: one corps probes the line, or a patrol goes forward where nobody real stands there; its service sends a watcher to that ground; with Scout before you raid on, its aircraft photograph it; and any battle there shows it what really stands in the province. Each finds the dummy army out, but a probe or a patrol costs it a month before the attack. Once the enemy has seen through a dummy army in a province, no staff of his believes another there for six months, so you cannot set one out there in that time. It works only while Dummy armies is on. Switched off, a dummy army only draws his reserves, as before. It can be switched in any month."),
				Now.bStaffChecks ? TEXT("ON") : TEXT("OFF"), Now.bStaffChecks);
			// (Release 2, staffretools.ts; the same ask, piece 5.)
			Add(TEXT("retoolsrule"), TEXT("The enemy retools"), TEXT("Two of your own orders, given by computer-led countries by your rules and at your prices. Between campaigns, at peace or after two quiet months with nobody near its capital, a great power's staff turns its most seasoned idle infantry corps into tanks while it has fewer than one tank or motorized corps to every five on foot: one corps at a time, where tanks can be trained, well behind the front. It works while Retrain a corps is on. And a smaller country that is at war, or sees two or more corps of an army at war on its border, buys a great power's older tanks, or fighters if it has an airfield and none, from the seller your Surplus arms rule would give it, never from your own stocks. It works while Surplus arms is on. You are told when a country arms against you, or because of your army on its border. Switched off, no computer-led country gives either order. It can be switched in any month."),
				Now.bStaffRetools ? TEXT("ON") : TEXT("OFF"), Now.bStaffRetools);
			// (Release 2, staffknows.ts; Brian 16 December 2026: the computer under the player's own fog of war.)
			Add(TEXT("stafffogrule"), TEXT("The enemy under your fog"), TEXT("Computer-led countries see of your armies only what you could see in their place. An army beside their lines is an estimate, one province behind it a head count, and deeper nothing, unless a battle, an agent or a photograph has identified it. Allies share what they see. What a staff cannot see it has to reckon from the size of an army as anyone may know it, so reserves kept out of sight can surprise it, and a landing can come ashore against more than it reckoned. Their admirals know of your fleets what a search of the sea has found, so a fleet at sea can go unseen. Their air staffs base their fighters by the airfields their side has seen and the groups it has met in the air. Their secret services know of your agents only the ones they have met, send saboteurs only at airfields where they know your aircraft to be, and believe a dummy army only where they can see it. Off, every staff reads the true map, as it did before."),
				Now.bStaffFog ? TEXT("ON") : TEXT("OFF"), Now.bStaffFog);
			// (Release 2, airfog.ts; Brian 24 November 2026: "you should be able to bomb a german city but you dont know what your up against without doing recon".)
			Add(TEXT("raidfogrule"), TEXT("Scout before you raid"), TEXT("Over a place out of your sight, the raid card tells you only what you know of its fighters, its guns and its damage, with the month you last saw them, and gives your losses as a range. Send a group to scout it from the air and you see the place, and the ground beside it, this month and next; what it saw is remembered for a year. You can always raid without looking: the fog hides what is there, it never forbids. Computer-led air staffs live by the same rule: they photograph a target before they bomb it, weigh a raid on what they know, and can be surprised. Off, the raid card shows the fighters and guns of every target in reach as they are, to you and to them."),
				Now.bRaidFog ? TEXT("ON") : TEXT("OFF"), Now.bRaidFog);
			// (Release 2, opening.ts; Brian 16 December 2026: opportunistic countries, a different war each time, allies that help.)
			Add(TEXT("openingsrule"), TEXT("Countries take their chance"), TEXT("A computer-led staff that sees an army taken up in one theater strikes it in another. At war with you, it attacks your thinner front on shorter odds than it would otherwise ask. At peace, a country that stands with your enemies brings its army up to your frontier; you are warned, and it declares war when the army is up unless you have manned that frontier or freed your army. So does a member of an alliance one of whose members you made war on and conquered, to take that country back, for as long as you hold it. Allies, yours too, attack to draw an enemy off a hard-pressed friend, and send spare corps to hold a friend's line where it is thin: you are told when one comes to yours. A country that loses a province of its own across the water comes back for it by sea, and your coast watch reports its shipping even when one corps is all it sends. A staff with ships that sees your army taken up far from a coast it may land on turns its ships there without its usual wait; the landing must still pass every test a landing passes, and the history dial's order of the great landings stands. How sharp each staff's eye is, how much it will risk and how faithful a friend it is are dealt afresh each war, and each goes by what its own side can see. It works from History's shape upward on the history dial. Off, every staff decides as it did before."),
				Now.bOpenings ? TEXT("ON") : TEXT("OFF"), Now.bOpenings);
			// (Release 2, captured.ts; Brian 23 December 2026: captured orders.)
			Add(TEXT("capturedrule"), TEXT("Captured orders"), TEXT("Destroy an enemy corps and take or kill its general, and his orders are yours. Until the end of the month after, your map shows his country's armies round the place as they stand, three provinces deep, any dummy army there is seen through, and where a computer-led staff gave the orders you read its plan: where its blow is to fall, in a sentence and as arrows on the map. The orders are a copy of the month they were given: the staff may change its plan, and the copy does not follow. He can take yours the same way: then his staff sees your armies round the place for as long, and which of them were dummies. Off: a general lost with his corps takes his orders with him."),
				Now.bCaptured ? TEXT("ON") : TEXT("OFF"), Now.bCaptured);
			// (Release 2, foreseen.ts; Brian 23 December 2026: he has read your book.)
			Add(TEXT("foreseenrule"), TEXT("He has read your book"), TEXT("Attack the same province in three of six months and be thrown back each time, and its holder expects you there: his troops defend the place 15% stronger against you while you keep coming, and a computer-led staff keeps a reserve in it. Your attack card warns you one failed attack ahead, and the news says when the enemy waits for you. It works for you too: when an enemy keeps coming at a province of yours, your troops there gain the same. Off: nobody draws a lesson from where he was attacked before."),
				Now.bForeseen ? TEXT("ON") : TEXT("OFF"), Now.bForeseen);
			// (Release 2, frontier.ts; the campaign playtest's find of 24 December 2026: a prepared war came without a word.)
			Add(TEXT("postsrule"), TEXT("Frontier posts"), TEXT("When a country at peace with you brings an army up to your border and your own map shows it, you get a warning with the count: how many corps your posts see, how many they saw before, and how many you have there. It is judged only by what you can see, never by the other side's plans, so an army you cannot see gives no warning, and an army that gathers is not always meant for you. Off: nobody tells you when an army gathers on your border in peacetime."),
				Now.bPosts ? TEXT("ON") : TEXT("OFF"), Now.bPosts);
			// (Release 2, coastheld.ts; the campaign playtest's find of 24 December 2026: the conquered coast stood empty.)
			Add(TEXT("coastheldrule"), TEXT("The conquered coast is watched"), TEXT("A computer country at war with a sea power posts corps in the harbors it has conquered when its own scouts see an army gathering in that enemy's ports: one corps for every three it counts there, first in the harbors its reserves would reach last. The guard stays six months after the count that called for it. Never more than about one corps in eight. Once you are ashore the watch is dropped and every spare corps goes for your landing. Off: a computer country guards only its home harbors, and meets a landing on conquered ground with its reserves."),
				Now.bCoastHeld ? TEXT("ON") : TEXT("OFF"), Now.bCoastHeld);
			// (Release 2, secondfront.ts; the computer opponent thread's find of 25 December 2026: no western army landed in Europe before Germany fell.)
			Add(TEXT("secondfrontrule"), TEXT("The second front comes when the map says so"), TEXT("Computer-run Britain and America may land in France or Italy before history's months, once their staffs see the army that holds that coast tied down elsewhere or a friend hard pressed. A staff that sees it makes a plan and keeps it a year: it gathers a landing force of full-strength corps at its quay, America ships its army across the Atlantic faster, and the allies count each other's forces as one invasion. Their armies overseas sail on too, once no enemy troops are left near them: Britain's army in Egypt down the Red Sea, then for the islands and Italy. Every test of a landing still stands: the crossing, the odds on the beach, the army near it. And computer Britain keeps at home only what covers an invasion force it sees gathering across the water, never more than the fixed share of its army it kept until the end of 1942. Off: no landing of theirs on the Italian mainland before July 1943 or in France before May 1944. Needs Countries take their chance."),
				Now.bSecondFront ? TEXT("ON") : TEXT("OFF"), Now.bSecondFront);
			// (Release 2, ownarmy.ts; the allied meetings thread's find of 25 December 2026: the Red Army's staff opened an offensive in the Libyan desert, where it had nobody.)
			Add(TEXT("ownarmyrule"), TEXT("An offensive needs an army of its own"), TEXT("Where a computer country's only offensive is on a front with no troops of its own, its army is not held to it and fights where it stands. Its plan is named for a front its army is on, and its allies are told of no offensive where it has no troops. Off: a computer country may open its offensive on a front held only by its allies, and while that is its only offensive its own army attacks nowhere."),
				Now.bOwnArmy ? TEXT("ON") : TEXT("OFF"), Now.bOwnArmy);
			// (Release 2, hitback.ts; the computer opponent thread's find of 25 December 2026: the Red Army's great counter-offensive began by accident, or never.)
			Add(TEXT("hitbackrule"), TEXT("Armies under attack hit back"), TEXT("A computer country that has been attacked strikes weak points in the enemy's line at once, up to two a month at good odds, and opens its general offensive when it sees three such places and has the strength to keep one going. Off: on the defensive it waits nine quiet months before it strikes a weak point, and opens a general offensive only on the overall advantage its character asks."),
				Now.bHitBack ? TEXT("ON") : TEXT("OFF"), Now.bHitBack);
			// (Release 2, colonyhelp.ts; the computer opponent thread's find of 25 December 2026: Japan walked through Burma and India while Britain's armies in England and Egypt stood idle.)
			Add(TEXT("colonyhelprule"), TEXT("Help for threatened colonies"), TEXT("When an enemy army marches on a computer country's colonies, that country ships over field armies it can spare, from home or from a front overseas that has gone quiet. Enough stay behind to guard against a landing. Off: the colony fights with the troops that already stand there."),
				Now.bColonyHelp ? TEXT("ON") : TEXT("OFF"), Now.bColonyHelp);
			// (Release 2, sidewar.ts; the computer opponent thread's find of 25 December 2026: a fifth of Germany's army stood in Norway for years beside an empty town.)
			Add(TEXT("sidewarrule"), TEXT("Every front has a commander"), TEXT("A computer country's army across the sea fights its own war, whatever the main army is doing: it attacks when it is strong enough there and takes the empty town in front of it. When its war is won it sails home if the main army needs it. Off, a computer country runs one offensive at a time, and its armies overseas stand still meanwhile."),
				Now.bSideWar ? TEXT("ON") : TEXT("OFF"), Now.bSideWar);
			// (Release 2, isleguard.ts; the Pacific thread's find of 25 December 2026: computer Japan left its home islands almost empty all war long, with men and money for an army it never raised.)
			Add(TEXT("isleguardrule"), TEXT("Island countries guard their home"), TEXT("A computer-run country surrounded by sea, as Japan is, raises an army for its home islands and keeps it there, and more of it the nearer an enemy with troopships comes. Its small island garrisons no longer stop it from raising new armies. Off: Japan's home islands stay almost empty, and one landing can take Tokyo."),
				Now.bIsleGuard ? TEXT("ON") : TEXT("OFF"), Now.bIsleGuard);
			// (Release 2, nextwar.ts; the Pacific thread's find of 25 December 2026: with Germany beaten, a quarter of computer America's army stood idle in Europe for months while the war with Japan went on.)
			Add(TEXT("nextwarrule"), TEXT("Armies sail on to the next war"), TEXT("Once a computer-run country such as America has beaten every enemy across one ocean, its armies there board ship for the war across the other: up to three a month, two months at sea. It keeps troops in every province it holds itself. Off: those armies stay where their war ended until everything is over. Needs the whole world."),
				Now.bNextWar ? TEXT("ON") : TEXT("OFF"), Now.bNextWar);
			// (Release 2, fleetfront.ts; the Pacific thread's find of 25 December 2026: struck once at Pearl Harbor, computer America's battle fleet went to California and never came back.)
			Add(TEXT("fleetfrontrule"), TEXT("Fleets go back to the front"), TEXT("A fleet that withdrew from a bombed harbor returns once the danger has passed, and a fleet the war has left behind moves forward, harbor by harbor. It never goes where enemy bombers could reach it from land, or where enemy carriers near by are the stronger. This goes for every computer-run country, and for your own admirals if they run your navy. Off: a fleet that withdraws stays where it went for good."),
				Now.bFleetFront ? TEXT("ON") : TEXT("OFF"), Now.bFleetFront);
			// (Release 2, islekeep.ts; the Pacific thread's find of 25 December 2026: a landing force sailed on and left 1,000 men, and islands changed hands 40 to 90 times a war.)
			Add(TEXT("islekeeprule"), TEXT("Taken islands keep a guard"), TEXT("A computer-run country's landing force stays on an island it has taken until the men left there could stop the strongest landing the enemy has within reach, and its ships bring more men to an island that is short of them. So islands change hands far less often, and a landing meets real defenders. Your own troops sail when you say. Off: a landing force sails on at once and leaves a small base detachment behind. Needs the whole world map."),
				Now.bIsleKeep ? TEXT("ON") : TEXT("OFF"), Now.bIsleKeep);
			// (Release 2, shipsout.ts; the computer opponent thread's find of 26 December 2026: an empty Spanish island off Africa kept America's whole army at home.)
			Add(TEXT("shipsoutrule"), TEXT("Armies overseas set out"), TEXT("Computer America, Canada and Brazil send their armies across the ocean as soon as ships can take them. An enemy on a far island no longer keeps the whole army at home, and when one harbor across the Atlantic is full they send the next army to another. Off: they wait at home."),
				Now.bShipsOut ? TEXT("ON") : TEXT("OFF"), Now.bShipsOut);
			// (Release 2, farquay.ts; the computer opponent thread's find of 26 December 2026: a Soviet Union that had won its whole continent stood still for years with one troopship.)
			Add(TEXT("farquayrule"), TEXT("Conquerors take to the sea"), TEXT("A computer country with no enemy army left on its own continent sails from the harbors it has taken and builds the troopships it needs, so it can land on other continents. Off: it sails only from its own country's harbors and builds no troopships."),
				Now.bFarQuay ? TEXT("ON") : TEXT("OFF"), Now.bFarQuay);
			// (Release 2, openfront.ts; the computer opponent thread's find of 26 December 2026: a Soviet Union with 410 divisions traded a few provinces a month with a dozen British divisions, its army queued at borders it could not supply an advance across.)
			Add(TEXT("openfrontrule"), TEXT("Armies go where they can advance"), TEXT("A computer country sends its armies to the borders where they can advance or where enemy troops face them. Off: it sends them to the nearest border, even an empty one it cannot supply an advance across."),
				Now.bOpenFront ? TEXT("ON") : TEXT("OFF"), Now.bOpenFront);
			// (Release 2, twooceans.ts; the Pacific playtest's find of 24 December 2026: computer America stopped raising an army in 1941.)
			Add(TEXT("twooceansrule"), TEXT("America raises an army for two oceans"), TEXT("Computer America goes on raising corps through the war and ships them to Europe and the Pacific as fast as its shipping allows. When a sea stays closed to its landing ships for three months it tries another shore. Off: the beaten garrisons that come home from lost islands count as its army, and it stops raising new corps."),
				Now.bTwoOceans ? TEXT("ON") : TEXT("OFF"), Now.bTwoOceans);
			// (Release 2, meeting.ts; Brian, 25 December 2026: "host a meeting with your allies".)
			Add(TEXT("warmeetingrule"), TEXT("War meetings and messages to allies"), TEXT("Write to an ally and ask for one thing, or call your allies to a meeting twice a year: you argue about where to strike, share out who does what, and shake hands. An ally looks after itself. It agrees only when there is something in it for its own side, it weighs its promise again each month and may go back on it, and the game tells you why. Break your own word, and it asks for more next time. Off: allies fight their own war, and nobody asks anybody for anything."),
				Now.bWarMeeting ? TEXT("ON") : TEXT("OFF"), Now.bWarMeeting);
			// (Release 2, joinwar.ts; Brian, 25 December 2026: "so it has to be mutually benificial".)
			Add(TEXT("joinwarrule"), TEXT("Ask an ally to join your war"), TEXT("Ask an ally that is at peace with one of your enemies to declare war on it: SEND WORD under DIPLOMACY, then Join my war. Its staff counts its own troops against his and what it could win, and names what it wants from you. It refuses a war it would lose, and it may go back on its word before the month it named. Works only with war meetings and messages to allies. Off: an ally at peace with your enemy decides alone when to come in."),
				Now.bJoinWar ? TEXT("ON") : TEXT("OFF"), Now.bJoinWar);
			// (Release 2, goodname.ts; Brian, 26 December 2026: "how your actions inpacts how others treat you if you keep your word".)
			Add(TEXT("goodnamerule"), TEXT("Your word follows you"), TEXT("Every country remembers what you do, and sees you as a friend, an enemy or neither: WHERE YOU STAND under DIPLOMACY shows each one and why. Keep your word and allies ask less of you and stand by you; break it and they ask more, and neutrals shut their doors. An ally that is hard pressed calls on you when your army does little; one whose war goes well does not mind. You can leave your alliance with fair warning or overnight, go your own way, and ask an enemy to let you out of the war. Off: only the ally you let down remembers it, and nobody leaves an alliance."),
				Now.bGoodName ? TEXT("ON") : TEXT("OFF"), Now.bGoodName);
		}
	}
	// (The front door, 25 November 2026; Brian: "why can't you play as Japan?") Which map the game lays: the whole world,
	// with Asia, the Pacific and Japan, or the smaller map. It is here with or without a war, the first of the game's own
	// rows. ON and OFF are what the player has KEPT for the next start (FCampaignMapData::ChartKept), in a small file of
	// its own (Saved/Campaign/chart.json): the table is built before these options are read, and is built once, so the
	// choice takes hold the next time the game is started. The words say first which map is on the table now.
	{
		const FChartChoice& Table = FCampaignMapData::ChartChoice();
		const bool bKeptWhole = FCampaignMapData::ChartKept();
		// (The smaller map of this run: Europe with the Americas where the game was started with -TheaterWorld, Europe alone otherwise.)
		const TCHAR* const Smaller = Table.bWideAsked ? TEXT("Europe and the Americas") : TEXT("Europe");
		FString MapWords(Table.bWholeLaid ? TEXT("The map is the whole world: Asia, the Pacific and Japan are on it, and Japan can be led.")
			: Table.bWideLaid ? TEXT("The map is Europe and the Americas.") : TEXT("The map is Europe."));
		if (!FCampaignMapData::HasWholeChart())
		{
			MapWords += TEXT(" The whole-world map is not in this build."); // (and the row cannot be switched ON: PressOption)
		}
		else if (Table.bForced)
		{
			// (Development builds only.)
			MapWords += TEXT(" This run was started with -TheaterFar, which lays the whole world whatever is switched here.");
		}
		else if (bKeptWhole == Table.bWholeLaid)
		{
			// (On a launch of Europe alone the whole world brings the Americas with it, so they are named too: what the
			// switch adds is said as it is.)
			MapWords += bKeptWhole
				? FString::Printf(TEXT(" Switch this OFF to go back to %s. It takes hold the next time the game is started. Each map keeps its own wars."), Smaller)
				: FString::Printf(TEXT(" Switch this ON to add %sAsia, the Pacific and Japan: the whole world, with Japan as an eighth great power you can lead. It takes hold the next time the game is started. Each map keeps its own wars."),
					Table.bWideAsked ? TEXT("") : TEXT("the Americas, "));
		}
		else
		{
			MapWords += bKeptWhole
				? FString(TEXT(" You have switched this ON. Quit and start the game again, and the whole world is on the table."))
				: FString::Printf(TEXT(" You have switched this OFF. Quit and start the game again, and %s."), Table.bWideAsked ? TEXT("Europe and the Americas are on the table") : TEXT("Europe is on the table"));
		}
		if (FCampaignMapData::ChartKeepRefused())
		{
			// (The press was not taken, and the row stays as it was: it says why, where it used to stay silent.)
			MapWords += TEXT(" Your last choice here could not be saved: the game cannot write to its Saved folder.");
		}
		Add(TEXT("wholeworld"), TEXT("The map: the whole world"), *MapWords, bKeptWhole ? TEXT("ON") : TEXT("OFF"), bKeptWhole);
	}
	Add(TEXT("music"), TEXT("Music"), TEXT("The game's own score, which follows the war. Key M."), bMusic ? TEXT("ON") : TEXT("OFF"), bMusic);
	Add(TEXT("loud"), TEXT("How loud the music plays"), TEXT("From soft, under the sounds of the table, to full."), Loud == 0 ? TEXT("SOFT") : Loud == 1 ? TEXT("MIDDLE") : TEXT("FULL"), bMusic);
	Add(TEXT("sounds"), TEXT("Sounds"), TEXT("Boots, engines, guns, aircraft and the click of every button. Key N."), CampaignSounds::IsOn() ? TEXT("ON") : TEXT("OFF"), CampaignSounds::IsOn());
	Add(TEXT("newsreels"), TEXT("Newsreels"), TEXT("A month's great stories shown as film when it ends. Key K; Space skips one."), bNewsreels ? TEXT("ON") : TEXT("OFF"), bNewsreels);
	Add(TEXT("narrator"), TEXT("The narrator"), TEXT("The game's voice: it reads the newsreels and the opening flight aloud, speaks for the adviser, and lets your armies answer."), bNarrator ? TEXT("ON") : TEXT("OFF"), bNarrator);
	// (Release 2, the enemy's month near you; Brian, 24 November 2026)
	Add(TEXT("enemymoves"), TEXT("Enemy moves near you"), TEXT("On: when you end the month, the eye goes to each place where another country's army came up to your land or attacked your troops, draws the moves as arrows (red at war with you, amber at peace, a ring where your troops were attacked) and says what happened, then the month's news comes. Space or SKIP ends it. Off: nothing plays before the news, and the whole tour of the map is a press away on the month's card."), bEnemyMoves ? TEXT("ON") : TEXT("OFF"), bEnemyMoves);
	// (Release 2, the enemy's month near you, round 2; Brian, 24 November 2026 18:01Z: "yes to all")
	Add(TEXT("alliesnear"), TEXT("Allies' battles near you"), TEXT("On: the watch of the enemy's month near you also stops where your allies fought next to your land: a smaller steel ring round the place, a red arrow where an ally was attacked, a blue one where an ally attacked, and a sentence of their own. Off: only what touched you is shown."), bAlliesNear ? TEXT("ON") : TEXT("OFF"), bAlliesNear);
	Add(TEXT("takeme"), TEXT("Take me there"), TEXT("On: each stop of the enemy's month near you has a TAKE ME THERE button (or press G). It ends the watch at that place, keeps the eye on it and puts your nearest army in your hand, ready to answer. The month's news comes as usual."), bTakeMeThere ? TEXT("ON") : TEXT("OFF"), bTakeMeThere);
	// (Release 2, new units ready; Brian, 24 November 2026 18:30Z: "let me know when a unit has been delivered")
	Add(TEXT("readynotice"), TEXT("New units ready"), TEXT("On: when a corps, aircraft or ships you raised or bought are handed over, a brass READY FOR ORDERS plate names them as your month opens. SHOW ME (or press G) takes the eye to each in turn and puts a new army in your hand, and a new army wears a brass NEW tag on its pole for its first month. Off: they are told only in the month's news."), bReadyNotice ? TEXT("ON") : TEXT("OFF"), bReadyNotice);
	// (Release 2, the scramble offer; Brian, 24 November 2026 22:21Z: "i want every air battle playable". Shown only with
	// the Battle rules card's "Scramble your fighters" on: off, his staff meets every raid and there is nothing to choose.)
	if (AAirBattle::DefendOn())
	{
		Add(TEXT("scramble"), TEXT("Scramble offers"), TEXT("When an enemy raid on your ground meets your fighters, the month stops on a SCRAMBLE card and you can fly your fighters against it in the battle in the air. Every raid, the big raids only, or never: your staff meets the rest."),
			ScrambleMode == TEXT("every") ? TEXT("EVERY RAID") : ScrambleMode == TEXT("never") ? TEXT("NEVER") : TEXT("BIG RAIDS ONLY"), ScrambleMode != TEXT("never"));
	}
	Add(TEXT("cornerpings"), TEXT("Corner pings"), TEXT("On: while the enemy's month near you plays, the small map in the corner marks each of its stops: the ones still to come pulse (red where you were attacked, amber or deep red where an army came up to you, steel for your allies' battles), the one on screen stands in a brass ring, the ones seen fade to a dot. Off: the small map stays as it is."), bCornerPings ? TEXT("ON") : TEXT("OFF"), bCornerPings);
	Add(TEXT("showsfirst"), TEXT("Play the month before its card"), TEXT("Off: the month's news comes first when a month ends (as seals along the map's edge, or its card if 'Month report: open by itself' is on), and the tour of the map and the newsreel are a press away on the card. On: the other countries' moves, the newsreel and the great moments play first."), bShowsFirst ? TEXT("ON") : TEXT("OFF"), bShowsFirst);
	// (Release 2, news at the map's edge; ruling 131: merge by hand)
	Add(TEXT("cardself"), TEXT("Month report: open by itself"), TEXT("Off: when a month ends, its news comes as seals along the edge of the map, and only your own battles stop the month. Press a seal to open the month's report at its row, or press R. On: the report opens by itself, as it used to, and the seals are laid as well."), bMonthReportOpens ? TEXT("ON") : TEXT("OFF"), bMonthReportOpens);
	Add(TEXT("briefing"), TEXT("The opening flight"), TEXT("A flight over the situation when a campaign begins, and a title card as each year opens."), bBriefings ? TEXT("ON") : TEXT("OFF"), bBriefings);
	Add(TEXT("moments"), TEXT("Moments at the front"), TEXT("When you take a capital or win a great battle, the eye drops to the place for about three seconds and is handed back. Any key or click ends it sooner."), bMoments ? TEXT("ON") : TEXT("OFF"), bMoments);
	// (Release 2; Brian 24 November 2026 18:13Z: "when i move a navy I want to see the boats sail to it as well".)
	Add(TEXT("sail"), TEXT("Ships sail on the map"), TEXT("A fleet sent to another sea, into harbor or out of it sails there by water, round the land, its bows the way it goes, in two or three seconds. Off, it is simply found where it now is. Fleets only reported, not seen, are never shown sailing."), bShipsSail ? TEXT("ON") : TEXT("OFF"), bShipsSail);
	// (Release 2: fading wakes; Brian 24 November 2026 18:24Z)
	Add(TEXT("wakes"), TEXT("Fading wakes"), TEXT("An enemy fleet you see move leaves a faint trail of foam on the sea, the way it went: brightest where it is now, fading back to where it came from, fainter again the month after, then gone. Your own fleets and your allies' leave none, nor does a fleet only reported."), bWakes ? TEXT("ON") : TEXT("OFF"), bWakes);
	// (Release 2, D1: ruling 241) The month at sea: the month's war at sea staged as it opens. The viewer's own, kept in
	// its own file by the session (Saved/Campaign/subscene.json), not with these options nor in the save. A run that
	// has it "off" reads as NEVER here.
	if (const FCampaignSession* Session = GetSession())
	{
		const FString Sea = Session->GetSubScene();
		Add(TEXT("subscene"), TEXT("The month at sea"), TEXT("As a month opens, a short scene of its war at sea, where it holds one: a convoy attacked, a U-boat hunted. Every such month, only the months you lose ships at sea, or never. Any key or click ends it."), Sea == TEXT("all") ? TEXT("EVERY MONTH") : Sea == TEXT("mine") ? TEXT("MY LOSSES ONLY") : TEXT("NEVER"), Sea == TEXT("all") || Sea == TEXT("mine"));
	}
	Add(TEXT("askend"), TEXT("Ask before a month ends with idle armies"), TEXT("When armies at the front have not moved and have no orders, END THE MONTH asks once before it ends the month. Armies in the rear are never counted."), bAskAtMonthsEnd ? TEXT("ON") : TEXT("OFF"), bAskAtMonthsEnd);
	Add(TEXT("adviser"), TEXT("The adviser"), TEXT("A staff officer who points out the first steps of a campaign."), bAdviserWanted ? TEXT("ON") : TEXT("OFF"), bAdviserWanted);
	Add(TEXT("watch"), TEXT("The other nations' month"), TEXT("At a month's end: watch every nation's moves, or only what touches you. Key V."), bWatchAll ? TEXT("EVERY MOVE") : TEXT("ONLY MINE"), bWatchAll);
	Add(TEXT("day"), TEXT("Day and night in the room"), TEXT("The day passes over the table in twelve minutes, or the hour is held. Key T."), Keeping == 0 ? TEXT("PASSING") : Keeping == 1 ? TEXT("ALWAYS DAY") : TEXT("ALWAYS NIGHT"), Keeping == 0);
	{
		bool bLamp = false;
		if (UWorld* World = GetWorld())
		{
			TActorIterator<ACampaignEnvironment> Room(World);
			bLamp = Room && Room->IsLamplight();
		}
		Add(TEXT("lamp"), TEXT("The night"), TEXT("Moonlight, cool and blue, with the blackout over countries at war. Or the room's own warm lamp."), bLamp ? TEXT("LAMPLIGHT") : TEXT("MOONLIGHT"), !bLamp);
	}
	{
		const int32 Strength = Map.IsValid() ? Map->GetColourStrength() : 1;
		Add(TEXT("colour"), TEXT("How strongly countries are colored"), TEXT("Light shows more of the land itself, strong more of whose it is. Key Y has flat colors."), Strength == 0 ? TEXT("LIGHT") : Strength == 1 ? TEXT("MIDDLE") : TEXT("STRONG"), Strength == 2);
	}
	Add(TEXT("edge"), TEXT("Sliding the map at the window's edge"), TEXT("Rest the pointer at the window's very edge and the table slides that way."), bEdgeScroll ? TEXT("ON") : TEXT("OFF"), bEdgeScroll);
	// (Release 2, tc.Map.Trackpad; Brian, 16 December 2026: "not easy to move around the map".) What two fingers sliding on
	// a trackpad do. (A Magic Mouse's top sends the same slide: its owner may want the old way.)
	if (IsTrackpadStyle())
	{
		Add(TEXT("trackpadslide"), TEXT("Two-finger slide on a trackpad"), TEXT("Moves the map: the table follows two fingers sliding on a trackpad as it follows a drag, and hold Option to tilt and turn the view instead. Zooms: the slide zooms the map, the old way, as a mouse's wheel does (a Magic Mouse's top sends the same slide). Either way a pinch zooms where the pointer is and a twist turns the view."),
			bSlideZooms ? TEXT("ZOOMS") : TEXT("MOVES THE MAP"), !bSlideZooms);
	}
	// (Release 2, screen pieces; Brian, 16 December 2026: "the UI bars are big and hard to see the map some times", and "can
	// we hide the world map if we want?")
	{
		const int32 Size = GetScreenSize();
		Add(TEXT("screensize"), TEXT("Screen size"), TEXT("How big the panels, cards and buttons stand on the screen, all of them together: LARGE as before, MEDIUM four fifths of that, SMALL two thirds. The map itself is not changed. It changes at once."),
			Size == 0 ? TEXT("LARGE") : Size == 2 ? TEXT("SMALL") : TEXT("MEDIUM"), true);
	}
	Add(TEXT("smallmap"), TEXT("The small map in the corner"), TEXT("Open, or folded with its five buttons to a slim SMALL MAP tab at the top right. HIDE under the small map folds it and a click on the tab opens it; L, R, O, C and Y open FORCES, REPORT, GOALS, your capital and the map views either way."),
		bSmallMapFolded ? TEXT("FOLDED") : TEXT("OPEN"), !bSmallMapFolded);
	Add(TEXT("compass"), TEXT("The compass"), TEXT("While the view is turned away from north, a small brass compass stands beside the small map, its needle pointing north. A click on it turns the view back to north the short way round, keeping its tilt."),
		bCompass ? TEXT("ON") : TEXT("OFF"), bCompass);
	// (Release 2 assembly; Brian, 25 November 2026: "turn them on automatically") Release 2's looks, effects and map pieces
	// that have no switch of their own anywhere else: each comes on, and each can be turned off here (Release2Ship.h).
	// (The battle's rules are switched on the Battle rules card, and a grand war's rules in its own rows above.)
	for (const Release2Ship::FRow& Row : Release2Ship::OptionRows())
	{
		Add(*Row.Id, Row.Label, *Row.Tip, Row.bOn ? TEXT("ON") : TEXT("OFF"), Row.bOn);
	}
	// (Release 2 assembly, 26 November 2026; Brian's rule of 25 November: a feature that has not yet passed the Mac and the
	// art director ships off, and is not left for him to switch on.) A grand war's rule row whose feature the ship list
	// holds off is left out, as the list's own launch-word rows are (OptionRows), unless it is on in this war (so it can
	// be turned off) or this is a test run: the step player, a picture run, kept options, or -TheaterR2Rows.
	// -TheaterR2RowsAsShipped keeps the rows left out even in a test run, so a step run can show OPTIONS as Brian sees it.
	{
		const TCHAR* Cmd = FCommandLine::Get();
		FString Run;
		const bool bTestRun = !FParse::Param(Cmd, TEXT("TheaterR2RowsAsShipped"))
			&& (FParse::Param(Cmd, TEXT("TheaterR2Rows")) || FParse::Param(Cmd, TEXT("TheaterKeepOptions"))
				|| FParse::Value(Cmd, TEXT("TheaterSteps="), Run, false) || FParse::Value(Cmd, TEXT("TheaterShots="), Run, false));
		if (!bTestRun)
		{
			Out.RemoveAll([](const FGameOption& Option)
			{
				if (Option.bOn)
				{
					return false;
				}
				for (int32 Index = 0; Index < Release2Ship::Count(); ++Index)
				{
					const Release2Ship::FFeature& Feature = Release2Ship::At(Index);
					if (Feature.Kind == Release2Ship::EKind::CampaignRule && !Feature.bShips && Option.Id.Equals(Feature.Words, ESearchCase::CaseSensitive))
					{
						return true;
					}
				}
				return false;
			});
		}
	}
	return Out;
}

void ACampaignPlayerController::PressOption(const FString& Id)
{
	ACampaignGameMode* Mode = GetMode();
	if (Id == TEXT("music") && Mode && Mode->HasMusic())
	{
		Mode->ToggleMusic();
	}
	else if (Id == TEXT("loud") && Mode)
	{
		Mode->SetMusicLevel((Mode->GetMusicLevel() + 1) % 3);
	}
	else if (Id == TEXT("sounds"))
	{
		CampaignSounds::Toggle();
	}
	else if (Id == TEXT("newsreels"))
	{
		bNewsreels = !bNewsreels;
	}
	else if (Id == TEXT("narrator"))
	{
		bNarrator = !bNarrator;
		if (!bNarrator)
		{
			HushNarrator();
		}
	}
	else if (Id == TEXT("showsfirst"))
	{
		bShowsFirst = !bShowsFirst;
	}
	else if (Id == TEXT("enemymoves")) // (release 2, the enemy's month near you)
	{
		bEnemyMoves = !bEnemyMoves;
	}
	else if (Id.StartsWith(TEXT("r2:"))) // (release 2 assembly: the ship list's rows, kept in GameUserSettings.ini, not options.json)
	{
		Release2Ship::Press(Id);
		if (Id == TEXT("r2:seacommand") && StopsAtSea() && GetSession())
		{
			GetSession()->AskAtSeaAgain(true); // (turned on by hand: a war told "don't ask again" asks again)
		}
		++Opening.Revision;
		return;
	}
	else if (Id == TEXT("alliesnear")) // (release 2, the enemy's month near you, round 2)
	{
		bAlliesNear = !bAlliesNear;
	}
	else if (Id == TEXT("takeme")) // (release 2, the enemy's month near you, round 2)
	{
		bTakeMeThere = !bTakeMeThere;
	}
	else if (Id == TEXT("cornerpings")) // (release 2, the enemy's month near you, round 2)
	{
		bCornerPings = !bCornerPings;
	}
	else if (Id == TEXT("readynotice")) // (release 2, new units ready)
	{
		bReadyNotice = !bReadyNotice;
		AArmyPiece::bReadyTags = bReadyNotice;
		if (FCampaignSession* TagSession = GetSession())
		{
			if (Map.IsValid() && !bWatching)
			{
				ShowWar(TagSession->GetView(), TArray<FCorpsMove>()); // (the NEW tags come or go at once)
			}
		}
	}
	else if (Id == TEXT("scramble")) // (release 2, the scramble offer: every raid, big raids only, never; told to the rules before each month's end)
	{
		ScrambleMode = ScrambleMode == TEXT("every") ? TEXT("big") : ScrambleMode == TEXT("big") ? TEXT("never") : TEXT("every");
	}
	else if (Id == TEXT("cardself")) // (Release 2, news at the map's edge; ruling 131: merge by hand)
	{
		bMonthReportOpens = !bMonthReportOpens;
	}
	else if (Id == TEXT("briefing"))
	{
		bBriefings = !bBriefings;
	}
	else if (Id == TEXT("moments"))
	{
		bMoments = !bMoments;
	}
	else if (Id == TEXT("sail")) // (release 2: ships that sail)
	{
		bShipsSail = !bShipsSail;
		if (Map.IsValid())
		{
			Map->SetShipsSail(bShipsSail);
		}
	}
	else if (Id == TEXT("wakes")) // (release 2: fading wakes)
	{
		bWakes = !bWakes;
		Release2Ship::Keep(Release2Ship::EKind::Option, TEXT("wakes"), bWakes); // (his choice, kept where the ship list reads it)
		if (Map.IsValid())
		{
			Map->SetWakes(bWakes);
		}
	}
	else if (Id == TEXT("askend"))
	{
		bAskAtMonthsEnd = !bAskAtMonthsEnd;
	}
	else if (Id == TEXT("subscene")) // (Release 2, D1: ruling 241)
	{
		if (FCampaignSession* Session = GetSession())
		{
			const FString Sea = Session->GetSubScene();
			Session->SetSubScene(Sea == TEXT("all") ? TEXT("mine") : Sea == TEXT("mine") ? TEXT("never") : TEXT("all"));
		}
		++Opening.Revision;
		return; // (kept by the session in its own file, not with the options)
	}
	else if (Id == TEXT("wholeworld")) // (the front door, 25 November 2026)
	{
		// What is switched is what is KEPT for the next start; the table of this run stays as it was laid. It cannot be
		// switched ON in a build that has no chart of the whole world (the row says so); OFF it always can. Where the
		// file could not be written the choice is not taken at all, and the row stays as it was (KeepChart).
		const bool bKeptWhole = FCampaignMapData::ChartKept();
		const FString BeyondWas = BeyondLine();
		if (bKeptWhole || FCampaignMapData::HasWholeChart())
		{
			FCampaignMapData::KeepChart(!bKeptWhole);
		}
		// (The picker's line about the whole-world map follows the choice just made, as the line beside CONTINUE does:
		// the list of countries is not asked for again for it.)
		const FString BeyondNow = BeyondLine();
		if (!BeyondWas.IsEmpty() && !BeyondNow.IsEmpty() && !BeyondWas.Equals(BeyondNow, ESearchCase::CaseSensitive))
		{
			Opening.GrandNote = FText::FromString(Opening.GrandNote.ToString().Replace(*BeyondWas, *BeyondNow, ESearchCase::CaseSensitive));
		}
		if (Mode)
		{
			// (The line beside CONTINUE about the other map's war tells the player what to do next: it follows the
			// choice just made, so that it never asks him to switch what he has switched. Where there is no such war
			// the line is left as it stands: it may be saying why CONTINUE could not continue.)
			const FString MapNote = Mode->OtherMapNote();
			if (!MapNote.IsEmpty())
			{
				Opening.ContinueNote = FText::FromString(MapNote);
				Opening.bContinueRefused = false; // (what to do now stands in place of why CONTINUE could not continue)
			}
		}
		++Opening.Revision;
		return; // (kept in a file of its own, Saved/Campaign/chart.json, not with the options: it is read before the table is built)
	}
	else if (Id == TEXT("adviser"))
	{
		bAdviserWanted = !bAdviserWanted;
		if (!bAdviserWanted && Adviser.bOn)
		{
			DismissAdviser();
		}
	}
	else if (Id == TEXT("watch"))
	{
		bWatchAll = !bWatchAll;
	}
	else if (Id == TEXT("day"))
	{
		if (UWorld* World = GetWorld())
		{
			TActorIterator<ACampaignEnvironment> Room(World);
			if (Room)
			{
				Room->NextTimeKeeping();
			}
		}
	}
	else if (Id == TEXT("edge"))
	{
		bEdgeScroll = !bEdgeScroll;
	}
	else if (Id == TEXT("trackpadslide"))
	{
		bSlideZooms = !bSlideZooms; // (release 2, tc.Map.Trackpad)
	}
	else if (Id == TEXT("screensize")) // (release 2, screen pieces: LARGE, MEDIUM, SMALL and round again; the frame takes it at once)
	{
		SetScreenSize((GetScreenSize() + 1) % 3);
		RegionPanel.Revision = ++PanelRevision; // (a town's board is laid out again for the room the screen has now)
	}
	else if (Id == TEXT("smallmap")) // (release 2, screen pieces)
	{
		bSmallMapFolded = !bSmallMapFolded;
		RegionPanel.Revision = ++PanelRevision;
	}
	else if (Id == TEXT("compass")) // (release 2, screen pieces)
	{
		bCompass = !bCompass;
	}
	else if (Id == TEXT("lamp"))
	{
		if (UWorld* World = GetWorld())
		{
			TActorIterator<ACampaignEnvironment> Room(World);
			if (Room)
			{
				Room->SetLamplight(!Room->IsLamplight());
			}
		}
	}
	else if (Id == TEXT("colour") && Map.IsValid())
	{
		Map->SetColourStrength((Map->GetColourStrength() + 1) % 3);
	}
	else if (Id == TEXT("depth"))
	{
		CloseMenu();
		OpenStaff();
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("office"))
	{
		if (FCampaignSession* Session = GetSession())
		{
			FString Note;
			Session->Act(Session->GetView().bOfficeSecure ? TEXT("cabinet:office:fall") : TEXT("cabinet:office:secure"), INDEX_NONE, Note);
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("nicknames") || Id == TEXT("labgoalsrule") || Id == TEXT("wayoverrule") || Id == TEXT("columns") || Id == TEXT("fleetattackrule") || Id == TEXT("breakuprule") || Id == TEXT("marked") || Id == TEXT("taskforcerule") || Id == TEXT("fleetwhyrule") || Id == TEXT("rearguardrule") || Id == TEXT("teamsrule") || Id == TEXT("fromwaitrule") || Id == TEXT("settledtownsrule") || Id == TEXT("pressedtanksrule") || Id == TEXT("crewrollrule") || Id == TEXT("diaryrule") || Id == TEXT("heldlinerule") || Id == TEXT("armisticearmyrule") || Id == TEXT("cabinetalarmrule") || Id == TEXT("nextaimrule") || Id == TEXT("annexasksrule") || Id == TEXT("staffspendsrule") || Id == TEXT("wishrule") || Id == TEXT("forcesrule") || Id == TEXT("dumpfiresrule") || Id == TEXT("truereachrule") || Id == TEXT("wornoutrule") || Id == TEXT("hospitalsrule") || Id == TEXT("interceptsrule") || Id == TEXT("townqueuerule") || Id == TEXT("rearbridgesrule") || Id == TEXT("shadowrule") || Id == TEXT("voyagelogrule") || Id == TEXT("sailorsrule") || Id == TEXT("ownwaterrule") || Id == TEXT("seaordersrule") || Id == TEXT("seanightsrule") || Id == TEXT("seagunsrule") || Id == TEXT("seaminesrule") || Id == TEXT("heavyseasrule") || Id == TEXT("shadowrelayrule") || Id == TEXT("seekoncerule") || Id == TEXT("beatreachrule") || Id == TEXT("atomrule") || Id == TEXT("carrierstrikerule") || Id == TEXT("rousedrule") || Id == TEXT("parleyrule") || Id == TEXT("afterwarrule") || Id == TEXT("shorefreerule") || Id == TEXT("takenheldrule") || Id == TEXT("berthsrule") || Id == TEXT("everyhitrule") || Id == TEXT("armclockrule") || Id == TEXT("noscriptrule") || Id == TEXT("rivalrule") || Id == TEXT("cratedairrule") || Id == TEXT("secondwaverule") || Id == TEXT("cityshorerule") || Id == TEXT("groundedrule") || Id == TEXT("cederule") || Id == TEXT("deckswaitrule") || Id == TEXT("truewatchrule") || Id == TEXT("postroomrule") || Id == TEXT("neutralportsrule") || Id == TEXT("widerrule") || Id == TEXT("exilerule") || Id == TEXT("roadsrule") || Id == TEXT("wingbydaterule") || Id == TEXT("airnames") || Id == TEXT("citydefencesrule") || Id == TEXT("bargainsrule") || Id == TEXT("splitsalerule") || Id == TEXT("borderwatchrule") || Id == TEXT("surplusrule") || Id == TEXT("vetcadresrule") || Id == TEXT("rushrule") || Id == TEXT("refillrule") || Id == TEXT("retrainrule") || Id == TEXT("owncorpsrule") || Id == TEXT("traitsrule") || Id == TEXT("habitsrule") || Id == TEXT("handdownrule") || Id == TEXT("groupsrule") || Id == TEXT("gunsbyresearchrule") || Id == TEXT("realluckrule") || Id == TEXT("tankstandrule") || Id == TEXT("tankworthrule") || Id == TEXT("weatherrule") || Id == TEXT("wxstationsrule") || Id == TEXT("squeezerule") || Id == TEXT("stormwaitrule") || Id == TEXT("breadrule") || Id == TEXT("quickbuildrule"))
	{
		// (Release 2) Earned names, fleet attacks and breaking corps up, in any month; supply columns, in the campaign's first month only (the rules say so if not).
		if (FCampaignSession* Session = GetSession())
		{
			FString Note;
			const FCampaignView& Now = Session->GetView();
			const bool bOn = Id == TEXT("nicknames") ? Now.bNickFlags : Id == TEXT("labgoalsrule") ? Now.bLabGoals : Id == TEXT("airnames") ? Now.bAirNames : Id == TEXT("fleetattackrule") ? Now.bFleetAttack : Id == TEXT("breakuprule") ? Now.bBreakUp : Id == TEXT("marked") ? Now.bMarkedOn : Id == TEXT("taskforcerule") ? Now.bTaskForce : Id == TEXT("fleetwhyrule") ? Now.bFleetWhy : Id == TEXT("rearguardrule") ? Now.bRearguard : Id == TEXT("teamsrule") ? Now.bSupportTeams : Id == TEXT("fromwaitrule") ? Now.bFromWait : Id == TEXT("settledtownsrule") ? Now.bSettledTowns : Id == TEXT("pressedtanksrule") ? Now.bPressedTanks : Id == TEXT("crewrollrule") ? Now.bCrewRoll : Id == TEXT("diaryrule") ? Now.bWarDiary : Id == TEXT("heldlinerule") ? Now.bHeldLine : Id == TEXT("armisticearmyrule") ? Now.bArmisticeArmy : Id == TEXT("cabinetalarmrule") ? Now.bCabinetAlarm : Id == TEXT("nextaimrule") ? Now.bNextAim : Id == TEXT("annexasksrule") ? Now.bAnnexAsks : Id == TEXT("quickbuildrule") ? Now.bQuickBuild : Id == TEXT("staffspendsrule") ? Now.bStaffSpends : Id == TEXT("wishrule") ? Now.bWish : Id == TEXT("forcesrule") ? Now.bForces : Id == TEXT("dumpfiresrule") ? Now.bDumpFires : Id == TEXT("truereachrule") ? Now.bTrueReachOn : Id == TEXT("wornoutrule") ? Now.bWornOut : Id == TEXT("hospitalsrule") ? Now.bFieldHospitals : Id == TEXT("interceptsrule") ? Now.bIntercepts : Id == TEXT("townqueuerule") ? Now.bTownQueue
				: Id == TEXT("rearbridgesrule") ? Now.bRearBridges : Id == TEXT("shadowrule") ? Now.bShadowRule : Id == TEXT("voyagelogrule") ? Now.bVoyageLog : Id == TEXT("sailorsrule") ? Now.bSailors : Id == TEXT("ownwaterrule") ? Now.bOwnWater : Id == TEXT("seaordersrule") ? Now.bSeaOrders : Id == TEXT("seanightsrule") ? Now.bSeaNights : Id == TEXT("seagunsrule") ? Now.bSeaGuns
				: Id == TEXT("seaminesrule") ? Now.bSeaMines : Id == TEXT("heavyseasrule") ? Now.bHeavySeas : Id == TEXT("shadowrelayrule") ? Now.bShadowRelay : Id == TEXT("seekoncerule") ? Now.bSeekOnce : Id == TEXT("beatreachrule") ? Now.bBeatReach : Id == TEXT("atomrule") ? Now.bAtomBomb : Id == TEXT("carrierstrikerule") ? Now.bCarrierStrike : Id == TEXT("rousedrule") ? Now.bRoused : Id == TEXT("parleyrule") ? Now.bParley : Id == TEXT("afterwarrule") ? Now.bAfterWar : Id == TEXT("shorefreerule") ? Now.bShoreFree : Id == TEXT("takenheldrule") ? Now.bTakenHeld : Id == TEXT("neutralportsrule") ? Now.bNeutralPorts : Id == TEXT("berthsrule") ? Now.bBerths : Id == TEXT("everyhitrule") ? Now.bEveryHit : Id == TEXT("armclockrule") ? Now.bArmClock : Id == TEXT("noscriptrule") ? Now.bNoScript : Id == TEXT("rivalrule") ? Now.bRival : Id == TEXT("cratedairrule") ? Now.bCratedAir : Id == TEXT("secondwaverule") ? Now.bSecondWave : Id == TEXT("cityshorerule") ? Now.bCityShore : Id == TEXT("groundedrule") ? Now.bGrounded : Id == TEXT("cederule") ? Now.bCede : Id == TEXT("deckswaitrule") ? Now.bDecksWait : Id == TEXT("truewatchrule") ? Now.bTrueWatch : Id == TEXT("wayoverrule") ? Now.bWayOver : Id == TEXT("postroomrule") ? Now.bPostRoom : Id == TEXT("widerrule") ? Now.bWiderCall : Id == TEXT("exilerule") ? Now.bExile : Id == TEXT("roadsrule") ? Now.bRoads : Id == TEXT("wingbydaterule") ? Now.bWingByDate : Id == TEXT("citydefencesrule") ? Now.bCityDefences : Id == TEXT("bargainsrule") ? Now.bBargains : Id == TEXT("splitsalerule") ? Now.bSplitSale : Id == TEXT("borderwatchrule") ? Now.bBorderWatch : Id == TEXT("surplusrule") ? Now.bSurplusArms
				: Id == TEXT("weatherrule") ? Now.bWeatherOver : Id == TEXT("wxstationsrule") ? Now.bWxStations : Id == TEXT("squeezerule") ? Now.bSqueezeLand
				: Id == TEXT("stormwaitrule") ? Now.bStormWait : Id == TEXT("breadrule") ? Now.bBreadTrains
				: Id == TEXT("vetcadresrule") ? Now.bVetCadres : Id == TEXT("rushrule") ? Now.bRushOrders : Id == TEXT("refillrule") ? Now.bRefillCards
				: Id == TEXT("retrainrule") ? Now.bRetrainCorps : Id == TEXT("owncorpsrule") ? Now.bOwnCorps : Id == TEXT("traitsrule") ? Now.bBattleTraits
				: Id == TEXT("habitsrule") ? Now.bOldHabits : Id == TEXT("handdownrule") ? Now.bHandDownGuns : Id == TEXT("groupsrule") ? Now.bBattleGroups : Id == TEXT("gunsbyresearchrule") ? Now.bGunsByResearch : Id == TEXT("realluckrule") ? Now.bRealLuck
				: Id == TEXT("tankstandrule") ? Now.bTankStand : Id == TEXT("tankworthrule") ? Now.bTankWorth : Now.bColumnsOn;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				const bool bBreakUpRow = Id == TEXT("breakuprule");
				if (bBreakUpRow)
				{
					PickedDivisions.Reset();
				}
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
				// (1.5.1, Brian's hand-check list: a fleet still in hand when the row is flipped is laid out afresh, so that its
				// pointer, its "Drop ..." line and its first drop follow the new setting; its copy was refreshed only when it
				// was picked up, and switched back on, its first drop sailed it to the sea instead of opening the ATTACK card.
				// And for "Break up corps": an army still in hand when the row is flipped has its card laid out afresh, its
				// division tiles and SPLIT OFF with it; before, the card kept the old setting until the army was put down and
				// picked up again)
				if (FleetInHand != INDEX_NONE || (bBreakUpRow && ArmyRegion != INDEX_NONE))
				{
					RefreshOrders();
				}
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("retoolsrule"))
	{
		// (Release 2, staffretools.ts; Brian 15 December 2026: the computer opponent plans like a general, piece 5) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bStaffRetools;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("foreseenrule"))
	{
		// (Release 2, foreseen.ts; Brian 23 December 2026: he has read your book) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bForeseen;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("fleetfrontrule"))
	{
		// (Release 2, fleetfront.ts: fleets go back to the front; the Pacific thread's find of 25 December 2026) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bFleetFront;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("islekeeprule"))
	{
		// (Release 2, islekeep.ts: taken islands keep a guard; the Pacific thread's find of 25 December 2026) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bIsleKeep;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("nextwarrule"))
	{
		// (Release 2, nextwar.ts: armies sail on to the next war; the Pacific thread's find of 25 December 2026) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bNextWar;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("isleguardrule"))
	{
		// (Release 2, isleguard.ts: island countries guard their home; the Pacific thread's find of 25 December 2026) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bIsleGuard;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("postsrule"))
	{
		// (Release 2, frontier.ts: frontier posts; the campaign playtest's find of 24 December 2026) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bPosts;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("warmeetingrule") || Id == TEXT("joinwarrule") || Id == TEXT("goodnamerule"))
	{
		// (Release 2, meeting.ts: war meetings and messages to allies; joinwar.ts: asking an ally into a war; goodname.ts: countries remember) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Id == TEXT("goodnamerule") ? Session->GetView().bGoodName : Id == TEXT("joinwarrule") ? Session->GetView().bJoinWar : Session->GetView().bWarMeeting;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("coastheldrule"))
	{
		// (Release 2, coastheld.ts: the conquered coast is watched; the campaign playtest's find of 24 December 2026) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bCoastHeld;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("secondfrontrule"))
	{
		// (Release 2, secondfront.ts: the second front comes when the map says so; the computer opponent thread's find of 25 December 2026) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bSecondFront;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("ownarmyrule"))
	{
		// (Release 2, ownarmy.ts: an offensive needs an army of its own; the allied meetings thread's find of 25 December 2026) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bOwnArmy;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("hitbackrule"))
	{
		// (Release 2, hitback.ts: armies under attack hit back; the computer opponent thread's find of 25 December 2026) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bHitBack;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("colonyhelprule"))
	{
		// (Release 2, colonyhelp.ts: help for threatened colonies; the computer opponent thread's find of 25 December 2026) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bColonyHelp;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("sidewarrule"))
	{
		// (Release 2, sidewar.ts: every front has a commander; the computer opponent thread's find of 25 December 2026) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bSideWar;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("shipsoutrule"))
	{
		// (Release 2, shipsout.ts: armies overseas set out; the computer opponent thread's find of 26 December 2026) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bShipsOut;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("farquayrule"))
	{
		// (Release 2, farquay.ts: conquerors take to the sea; the computer opponent thread's find of 26 December 2026) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bFarQuay;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("openfrontrule"))
	{
		// (Release 2, openfront.ts: fronts that can move; the computer opponent thread's find of 26 December 2026) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bOpenFront;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("twooceansrule"))
	{
		// (Release 2, twooceans.ts: an army for two oceans; the Pacific playtest's find of 24 December 2026) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bTwoOceans;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("capturedrule"))
	{
		// (Release 2, captured.ts; Brian 23 December 2026: captured orders) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bCaptured;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("openingsrule"))
	{
		// (Release 2, opening.ts; Brian 16 December 2026: countries take their chance) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bOpenings;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("stafffogrule"))
	{
		// (Release 2, staffknows.ts; Brian 16 December 2026: the computer under the player's own fog of war) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bStaffFog;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("raidfogrule"))
	{
		// (Release 2, airfog.ts; Brian 24 November 2026: scout before you raid) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bRaidFog;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("dummycheckrule"))
	{
		// (Release 2, staffchecks.ts; Brian 15 December 2026: the computer opponent plans like a general, piece 4) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bStaffChecks;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("enemydummyrule"))
	{
		// (Release 2, staffdummy.ts; Brian 15 December 2026: the computer opponent plans like a general, piece 3) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bStaffDummies;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("spystaffrule"))
	{
		// (Release 2, spystaff.ts; Brian 15 December 2026: the computer opponent plans like a general, piece 2) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bStaffSpies;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("preparesrule"))
	{
		// (Release 2, staffcards.ts; Brian 15 December 2026: the computer opponent plans like a general) In any month.
		if (FCampaignSession* Session = GetSession())
		{
			const bool bOn = Session->GetView().bStaffPrepares;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("dummyrule") || Id == TEXT("armsrule") || Id == TEXT("swaprule") || Id == TEXT("liesrule")
		|| Id == TEXT("prisonersrule") || Id == TEXT("patrolsrule") || Id == TEXT("papersrule")
		|| Id == TEXT("silencerule") || Id == TEXT("escaperule"))
	{
		// (Release 2, spyops.ts; Brian 9 December 2026: yes to Dummy armies, Arm the resistance, Prisoner swaps) Each in any month.
		// (Release 2, spyreport.ts; Brian 10 December 2026) False reports, the same way.
		// (Release 2, spychecks.ts; Brian 22 December 2026) Prisoners talk, Night patrols, Neutral newspapers, the same way.
		// (Release 2, radiosilence.ts and escapelines.ts; Brian 23 December 2026) Radio silence, Escape lines, the same way.
		if (FCampaignSession* Session = GetSession())
		{
			const FCampaignView& Was = Session->GetView();
			const bool bOn = Id == TEXT("dummyrule") ? Was.bOpsDummy : Id == TEXT("armsrule") ? Was.bOpsArms : Id == TEXT("swaprule") ? Was.bOpsSwap
				: Id == TEXT("prisonersrule") ? Was.bSpyPrisoners : Id == TEXT("patrolsrule") ? Was.bSpyPatrols : Id == TEXT("papersrule") ? Was.bSpyPapers
				: Id == TEXT("silencerule") ? Was.bRadioSilence : Id == TEXT("escaperule") ? Was.bEscapeLines : Was.bSpyLies;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("spydroprule") || Id == TEXT("spycoverrule") || Id == TEXT("spyradiorule"))
	{
		// (Release 2, spycraft.ts; Brian 9 December 2026: yes to three spy ideas) Each in any month.
		if (FCampaignSession* Session = GetSession())
		{
			const FCampaignView& Was = Session->GetView();
			const bool bOn = Id == TEXT("spydroprule") ? Was.bSpyDrop : Id == TEXT("spycoverrule") ? Was.bSpyCover : Was.bSpyRadio;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				bAgentDrop = false;
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("secretwar"))
	{
		// (Release 2, the spies thread of 24 November 2026) The secret war, in the campaign's first month only (the rules say so if not).
		if (FCampaignSession* Session = GetSession())
		{
			FString Note;
			if (Session->Act(Session->GetView().bSecretWar ? TEXT("secretwar:off") : TEXT("secretwar:on"), INDEX_NONE, Note))
			{
				PutDownAgent();
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("secondyardrule") || Id == TEXT("towntitlesrule") || Id == TEXT("bombedbuildingsrule") || Id == TEXT("townsgrowrule") || Id == TEXT("governorsrule") || Id == TEXT("sheltersrule")
		|| Id == TEXT("railtownsrule") || Id == TEXT("evacworksrule") || Id == TEXT("builderssoldiersrule"))
	{
		// (Release 2, buildings.ts; Brian 9 December 2026 18:14Z, "yes to 1 and 2") A second builders' yard, town titles and
		// bombed buildings, each its own row, in any month. (Their own branch here, so that the long list above stays as it is.)
		if (FCampaignSession* Session = GetSession())
		{
			FString Note;
			const FCampaignView& Now = Session->GetView();
			const bool bOn = Id == TEXT("secondyardrule") ? Now.bSecondYard : Id == TEXT("towntitlesrule") ? Now.bTownTitles : Id == TEXT("bombedbuildingsrule") ? Now.bBombedBuildings
				: Id == TEXT("townsgrowrule") ? Now.bTownsGrow : Id == TEXT("governorsrule") ? Now.bGovernors : Id == TEXT("sheltersrule") ? Now.bShelters
				: Id == TEXT("railtownsrule") ? Now.bRailTowns : Id == TEXT("evacworksrule") ? Now.bEvacWorks : Now.bBuildersSoldiers;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
				if (SelectedRegion != INDEX_NONE)
				{
					RefreshRegionPanel(SelectedRegion); // (the BUILD board's yard button and titles follow the switch)
				}
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id.StartsWith(TEXT("logistics:")))
	{
		// (Release 2, logistics.ts) The three supply orders, in the campaign's first month only (the rules say so if not).
		if (FCampaignSession* Session = GetSession())
		{
			const FCampaignView& Was = Session->GetView();
			const bool bOn = Id == TEXT("logistics:lorryShift") ? Was.bLorryShiftSet : Id == TEXT("logistics:wagons") ? Was.bWagonsSet : Was.bDumpsSet;
			FString Note;
			if (Session->Act(FString::Printf(TEXT("%s:%s"), *Id, bOn ? TEXT("off") : TEXT("on")), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		++Opening.Revision;
		return; // (kept by the campaign, not with the options)
	}
	else if (Id == TEXT("cabinet"))
	{
		if (FCampaignSession* Session = GetSession())
		{
			FString Note;
			const bool bSwitchOn = Session->GetView().bCabinetOff;
			if (Session->Act(bSwitchOn ? TEXT("cabinet:switch:on") : TEXT("cabinet:switch:off"), INDEX_NONE, Note))
			{
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
				RefreshOrders();
			}
			if (!Note.IsEmpty())
			{
				Notify(Note, 6.0);
			}
		}
		return; // (kept by the campaign, not with the options)
	}
	SaveOptions();
}

void ACampaignPlayerController::SaveOptions() const
{
	const ACampaignGameMode* Mode = GetMode();
	int32 Keeping = 0;
	if (UWorld* World = GetWorld())
	{
		TActorIterator<ACampaignEnvironment> Room(World);
		Keeping = Room ? Room->GetTimeKeeping() : 0;
	}
	auto Word = [](bool bYes) { return bYes ? TEXT("true") : TEXT("false"); };
	bool bLampSaved = false;
	if (UWorld* World = GetWorld())
	{
		TActorIterator<ACampaignEnvironment> Room(World);
		bLampSaved = Room && Room->IsLamplight();
	}
	const FString Text = FString::Printf(
		TEXT("{\"music\":%s,\"loud\":%d,\"sounds\":%s,\"newsreels\":%s,\"narrator\":%s,\"adviser\":%s,\"watchAll\":%s,\"day\":%d,\"edge\":%s,\"briefing\":%s,\"colour\":%d,\"lamp\":%s,\"helped\":%s,\"moments\":%s,\"askEnd\":%s,\"marchSlip\":%s,\"showsFirst\":%s}\n"),
		Word(!Mode || Mode->IsMusicOn()), Mode ? Mode->GetMusicLevel() : 1, Word(CampaignSounds::IsOn()), Word(bNewsreels), Word(bNarrator), Word(bAdviserWanted), Word(bWatchAll), Keeping, Word(bEdgeScroll), Word(bBriefings), Map.IsValid() ? Map->GetColourStrength() : 1, Word(bLampSaved), Word(bHelpSeen), Word(bMoments), Word(bAskAtMonthsEnd), Word(bMarchSlipDone), Word(bShowsFirst));
	// (Release 2, news at the map's edge; ruling 131: merge by hand) "Month report: open by itself", kept with the rest.
	// (Release 2, the enemy's month near you) "Enemy moves near you", kept with the rest; (release 2) "Ships sail on the map", "Fading wakes"
	// and "New units ready" too.
	// (Release 2, the scramble offer) "Scramble offers", kept only once it has been changed from big raids only, so that
	// the file is written as before until then.
	const FString ScrambleKept = ScrambleMode == TEXT("big") ? FString() : FString::Printf(TEXT(",\"scramble\":\"%s\""), *ScrambleMode);
	// (Release 2, tc.Map.Trackpad) "Two-finger slide on a trackpad", kept the same way: only once it zooms.
	const FString SlideKept = bSlideZooms ? FString(TEXT(",\"slideZooms\":true")) : FString();
	// (Release 2, screen pieces) "Screen size", the small map folded and the compass, kept with the rest.
	const FString PiecesKept = FString::Printf(TEXT(",\"screenSize\":%d,\"smallMapFolded\":%s,\"compass\":%s"), GetScreenSize(), Word(bSmallMapFolded), Word(bCompass));
	// (Release 2, tc.UI.BuildDoor) The countries whose note on tanks and planes he has had, kept once there is one.
	const FString ArmsKept = ArmsTold.IsEmpty() ? FString() : FString::Printf(TEXT(",\"armsTold\":\"%s\""), *ArmsTold);
	// (Release 2, tc.UI.SlimTray) The army card's division cards shown, kept only once he has shown them, so that the
	// file is written as before until then.
	const FString TrayKept = bTrayCardsHidden ? FString() : FString(TEXT(",\"trayCardsHidden\":false"));
	FFileHelper::SaveStringToFile(Text.LeftChop(2) + FString::Printf(TEXT(",\"reportOpens\":%s,\"enemyMoves\":%s,\"alliesNear\":%s,\"takeMe\":%s,\"cornerPings\":%s,\"sail\":%s,\"wakes\":%s,\"readyNotice\":%s%s%s%s}\n"), Word(bMonthReportOpens), Word(bEnemyMoves), Word(bAlliesNear), Word(bTakeMeThere), Word(bCornerPings), Word(bShipsSail), Word(bWakes), Word(bReadyNotice), *ScrambleKept, *SlideKept, *(PiecesKept + ArmsKept + TrayKept)), *OptionsFile());
	// (the options page, if it is up, is drawn again)
	++const_cast<ACampaignPlayerController*>(this)->Opening.Revision;
}

void ACampaignPlayerController::LoadOptions()
{
	// (Release 2 assembly; Brian, 25 November 2026: "turn them on automatically") Fading wakes come as the release 2 ship
	// list ships them (on), or as he left them on OPTIONS (kept by the list, Release2Ship::Keep). options.json's own
	// "wakes" is no longer read: release 2 builds before the list wrote their old default (off) there on any save.
	bWakes = Release2Ship::Ships(Release2Ship::EKind::Option, TEXT("wakes"));
	if (Map.IsValid())
	{
		Map->SetWakes(bWakes);
	}
	// (a run that takes pictures starts from the choices as they come, unless told to keep what the last one left)
	FString Pictures;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterShots="), Pictures, false) && !FParse::Param(FCommandLine::Get(), TEXT("TheaterKeepOptions")))
	{
		return;
	}
	FString Text;
	TSharedPtr<FJsonObject> Kept;
	if (!FFileHelper::LoadFileToString(Text, *OptionsFile()) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Kept) || !Kept.IsValid())
	{
		return; // nothing kept yet: everything is as it comes
	}
	auto Yes = [&Kept](const TCHAR* Name, bool bElse) { bool bValue = bElse; Kept->TryGetBoolField(Name, bValue); return bValue; };
	int32 Number = 0;
	if (ACampaignGameMode* Mode = GetMode())
	{
		if (Kept->TryGetNumberField(TEXT("loud"), Number))
		{
			Mode->SetMusicLevel(Number);
		}
		if (Mode->HasMusic() && Mode->IsMusicOn() != Yes(TEXT("music"), true))
		{
			Mode->ToggleMusic();
		}
	}
	CampaignSounds::SetOn(Yes(TEXT("sounds"), true));
	bNewsreels = Yes(TEXT("newsreels"), true);
	bNarrator = Yes(TEXT("narrator"), true);
	bAdviserWanted = Yes(TEXT("adviser"), true);
	bWatchAll = Yes(TEXT("watchAll"), true);
	bEdgeScroll = Yes(TEXT("edge"), true);
	bSlideZooms = Yes(TEXT("slideZooms"), false); // (release 2, tc.Map.Trackpad: the slide moves the map unless it was set to zoom)
	bBriefings = Yes(TEXT("briefing"), true);
	bHelpSeen = Yes(TEXT("helped"), false);
	bMoments = Yes(TEXT("moments"), true);
	bAskAtMonthsEnd = Yes(TEXT("askEnd"), true);
	bMarchSlipDone = Yes(TEXT("marchSlip"), false);
	bShowsFirst = Yes(TEXT("showsFirst"), false);
	Kept->TryGetStringField(TEXT("armsTold"), ArmsTold); // (release 2, tc.UI.BuildDoor: the note on tanks and planes, once for each country)
	bMonthReportOpens = Yes(TEXT("reportOpens"), false); // (Release 2, news at the map's edge; ruling 131: merge by hand)
	bEnemyMoves = Yes(TEXT("enemyMoves"), true); // (Release 2, the enemy's month near you)
	bAlliesNear = Yes(TEXT("alliesNear"), true); // (Release 2, the enemy's month near you, round 2)
	bTakeMeThere = Yes(TEXT("takeMe"), true);
	bCornerPings = Yes(TEXT("cornerPings"), true);
	bShipsSail = Yes(TEXT("sail"), true); // (the 1.5 patch: ships that sail, on unless switched off)
	// (release 2: fading wakes, as set above from the ship list: the file's "wakes" is still written, and not read)
	if (Map.IsValid())
	{
		Map->SetShipsSail(bShipsSail);
		Map->SetWakes(bWakes);
	}
	bReadyNotice = Yes(TEXT("readyNotice"), true); // (Release 2, new units ready)
	AArmyPiece::bReadyTags = bReadyNotice;
	// (Release 2, the scramble offer) "Scramble offers": big raids only unless it was changed.
	FString ScrambleKept;
	ScrambleMode = Kept->TryGetStringField(TEXT("scramble"), ScrambleKept) && (ScrambleKept == TEXT("every") || ScrambleKept == TEXT("never")) ? ScrambleKept : FString(TEXT("big"));
	// (Release 2, screen pieces) "Screen size" as kept, MEDIUM where nothing is (a run's -TheaterScreenSize= keeps its own);
	// the small map folded or not, and the compass.
	if (Kept->TryGetNumberField(TEXT("screenSize"), Number) && !FCString::Strifind(FCommandLine::Get(), TEXT("TheaterScreenSize=")))
	{
		SetScreenSize(Number);
	}
	bSmallMapFolded = Yes(TEXT("smallMapFolded"), false);
	bCompass = Yes(TEXT("compass"), true);
	bTrayCardsHidden = Yes(TEXT("trayCardsHidden"), true); // (release 2, tc.UI.SlimTray: hidden until he has shown them)
	if (UWorld* World = GetWorld())
	{
		TActorIterator<ACampaignEnvironment> Room(World);
		if (Room)
		{
			Room->SetLamplight(Yes(TEXT("lamp"), false));
		}
	}
	if (Kept->TryGetNumberField(TEXT("colour"), Number) && Map.IsValid())
	{
		Map->SetColourStrength(Number);
	}
	if (Kept->TryGetNumberField(TEXT("day"), Number))
	{
		// (a run that takes pictures holds the hour it was asked for, whatever is kept)
		FString Shots;
		if (UWorld* World = GetWorld(); World && !FParse::Value(FCommandLine::Get(), TEXT("TheaterShots="), Shots, false))
		{
			TActorIterator<ACampaignEnvironment> Room(World);
			if (Room)
			{
				Room->SetTimeKeeping(Number);
			}
		}
	}
	++Opening.Revision;
}

void ACampaignPlayerController::PickGrandYear(int32 Index, bool bAtOnce)
{
	if (!Opening.Years.IsValidIndex(Index) || (Index == Opening.YearIndex && !Opening.bWorking))
	{
		return;
	}
	Opening.YearIndex = Index;
	++Opening.Revision;
	if (!bAtOnce && !bScripted && TheaterSpeed::NationsAside() && !TheaterSpeed::PictureRun())
	{
		// (Release 2, tc.Speed.NationsAside) Said at once, and worked out on the rules' own thread: the screen stays live.
		AskGrandNations();
	}
	else if (bAtOnce || Opening.Years[Index].From <= 1)
	{
		Opening.bWorking = false;
		LoadGrandNations();
	}
	else
	{
		// Say that history is being played before playing it: the screen is drawn first, the work done after.
		Opening.bWorking = true;
		WorkingFrames = 0;
	}
}

void ACampaignPlayerController::PickGrandNation(int32 Index)
{
	Opening.NationIndex = Opening.Nations.IsValidIndex(Index) ? Index : INDEX_NONE;
	++Opening.Revision;
}

void ACampaignPlayerController::PickGrandNation(const FString& Tag)
{
	PickGrandNation(Opening.Nations.IndexOfByPredicate([&Tag](const FOpeningNation& Nation) { return Nation.Tag == Tag; }));
}

void ACampaignPlayerController::PickLevel(int32 Index)
{
	if (Opening.Levels.IsValidIndex(Index) && Index != Opening.LevelIndex)
	{
		Opening.LevelIndex = Index;
		++Opening.Revision;
		CampaignSounds::Play(this, TEXT("click"), 0.6f);
	}
}

void ACampaignPlayerController::PickHistory(int32 Index)
{
	if (Opening.Histories.IsValidIndex(Index) && Index != Opening.HistoryIndex)
	{
		Opening.HistoryIndex = Index;
		++Opening.Revision;
		CampaignSounds::Play(this, TEXT("click"), 0.6f);
	}
}

void ACampaignPlayerController::PickDepth(int32 Index)
{
	if (Opening.Depths.IsValidIndex(Index) && Index != Opening.DepthIndex)
	{
		Opening.DepthIndex = Index;
		++Opening.Revision;
		CampaignSounds::Play(this, TEXT("click"), 0.6f);
	}
}

FText ACampaignPlayerController::GetDepthLine() const
{
	const FCampaignSession* Session = GetSession();
	if (!Session || Session->GetView().CommandName.IsEmpty() || Session->GetView().Human.IsEmpty())
	{
		return FText::GetEmpty();
	}
	const FCampaignView& View = Session->GetView();
	return FText::FromString(FString::Printf(TEXT("%s  \u00B7  %s"), *View.CommandName,
		View.Staffed == 0 ? TEXT("every desk is yours") : View.Staffed == 1 ? TEXT("your staff runs 1 desk") : *FString::Printf(TEXT("your staff runs %d desks"), View.Staffed)));
}

void ACampaignPlayerController::OpenStaff()
{
	OpenPage(TEXT("staff"));
}

const FViewDesk* ACampaignPlayerController::FindDesk(const FString& Id) const
{
	const FCampaignSession* Session = GetSession();
	return Session && !Session->GetView().Human.IsEmpty() ? Session->GetView().Desks.FindByPredicate([&Id](const FViewDesk& Desk) { return Desk.Id == Id; }) : nullptr;
}

void ACampaignPlayerController::PressDesk(const FString& Id)
{
	FCampaignSession* Session = GetSession();
	const FViewDesk* Desk = FindDesk(Id);
	if (!Session || !Desk)
	{
		return;
	}
	const FString Action = Desk->Act; // (kept: the desks are read again when the rules answer)
	FString Note;
	const bool bOk = Session->Act(Action, INDEX_NONE, Note);
	CampaignSounds::Play(this, bOk ? TEXT("stamp") : TEXT("click"), 0.6f);
	if (bOk)
	{
		// (a staff handed a desk in the player's own month goes to work at once: the table and the open screen are read again)
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
		RefreshOrders();
		if (bResearchOpen)
		{
			const int32 Revision = Research.Revision + 1;
			Research = Session->Research();
			Research.Revision = Revision;
			bResearchOpen = Research.bValid;
		}
		if (bArsenalOpen)
		{
			const FCampaignView& View = Session->GetView();
			const bool bMine = View.RegionHolder.IsValidIndex(SelectedRegion) && View.RegionHolder[SelectedRegion] == View.Human;
			const int32 Revision = Arsenal.Revision + 1;
			Arsenal = Session->Arsenal(bMine ? SelectedRegion : INDEX_NONE);
			Arsenal.Revision = Revision;
			bArsenalOpen = Arsenal.bValid;
		}
		if (bDiplomacyOpen)
		{
			const int32 Revision = Diplomacy.Revision + 1;
			Diplomacy = Session->Diplomacy();
			Diplomacy.Revision = Revision;
			bDiplomacyOpen = Diplomacy.bValid;
		}
	}
	if (!Note.IsEmpty())
	{
		Notify(Note, 8.0);
	}
}

void ACampaignPlayerController::BeginGrandCampaign(bool bWatch, const FString& DepthWord)
{
	ACampaignGameMode* Mode = GetMode();
	// (The front door: nor where the rules play another map than the table laid; the screen says so. See CheckChart.)
	if (!Mode || Opening.bWorking || !Opening.ChartFault.IsEmpty() || !Opening.Years.IsValidIndex(Opening.YearIndex) || (!bWatch && !Opening.Nations.IsValidIndex(Opening.NationIndex)))
	{
		return;
	}
	const FString Human = bWatch ? FString() : Opening.Nations[Opening.NationIndex].Tag;
	const FString Level = Opening.Levels.IsValidIndex(Opening.LevelIndex) ? Opening.Levels[Opening.LevelIndex].Id : FString();
	FString Depth = !bWatch && Opening.Depths.IsValidIndex(Opening.DepthIndex) ? Opening.Depths[Opening.DepthIndex].Id : FString();
	if (!bWatch && !DepthWord.IsEmpty())
	{
		// (1.5.3, dev only: a step file's start line that names a depth is played at it, in a run that takes pictures too.
		// Before, "start UK 1939-09 seed 4 theatre" played the full game unless the launch said -TheaterDepth=theatre.)
		Depth = DepthWord;
	}
	else if (FCString::Strifind(FCommandLine::Get(), TEXT("TheaterShots=")) != nullptr)
	{
		// (a run that takes pictures plays the full game, with every desk in the player's hands, as it always has:
		// "-TheaterDepth=theatre" asks for another depth)
		Depth.Reset();
		FParse::Value(FCommandLine::Get(), TEXT("TheaterDepth="), Depth);
	}
	// (rules version 70) The history dial: the stop picked, for a watched war too. ("-TheaterHistory=5" asks for one in a picture run.)
	int32 History = Opening.Histories.IsValidIndex(Opening.HistoryIndex) ? Opening.Histories[Opening.HistoryIndex].Stop : 0;
	FParse::Value(FCommandLine::Get(), TEXT("TheaterHistory="), History);
	const int32 From = Opening.Years[Opening.YearIndex].From;
	const int32 Seed = GrandSeed;
	BeginWar([Human, From, Seed, Level, Depth, History](ACampaignGameMode& Laid)
	{
		return Laid.StartCampaign(Human, From, TEXT("grand"), Seed, Level, Depth, History);
	}, true, true);
}

void ACampaignPlayerController::BeginCampaign(int32 GroupIndex, int32 SideIndex)
{
	ACampaignGameMode* Mode = GetMode();
	if (!Mode || !StartGroups.IsValidIndex(GroupIndex) || !StartGroups[GroupIndex].Sides.IsValidIndex(SideIndex))
	{
		return;
	}
	const FStartGroup& Group = StartGroups[GroupIndex];
	const FString Nation = Group.Sides[SideIndex].Nation;
	const FString ViewMode = Group.ViewMode;
	const int32 From = Group.From;
	const int32 Seed = NewSeed();
	BeginWar([Nation, From, ViewMode, Seed](ACampaignGameMode& Laid)
	{
		return Laid.StartCampaign(Nation, From, ViewMode, Seed);
	}, true, false);
}

void ACampaignPlayerController::ContinueCampaign()
{
	if (!GetMode())
	{
		return;
	}
	BeginWar([this](ACampaignGameMode& Laid)
	{
		// (The front door, 25 November 2026.) Where the war cannot be continued the screen says why, beside CONTINUE,
		// where it used to stay silent: it was saved on another map, or it could not be read.
		FString Why;
		if (Laid.ContinueCampaign(Why))
		{
			return true;
		}
		Opening.ContinueNote = FText::FromString(Why);
		Opening.bContinueRefused = true; // (kept on the screen through every refresh until CONTINUE is pressed again or a war is begun)
		++Opening.Revision;
		return false;
	}, false, false);
}

void ACampaignPlayerController::BeginWar(TFunction<bool(ACampaignGameMode&)>&& Start, bool bFresh, bool bBugle)
{
	ACampaignGameMode* Mode = GetMode();
	if (!Mode || WarDue || bEnterWhenLaid)
	{
		return; // (a war is already being begun)
	}
	Opening.bContinueRefused = false; // (CONTINUE pressed again, or a war begun: why the last CONTINUE failed is no longer the news)
	bNationsAsked = false; // (tc.Speed.NationsAside: a war begun or read in drops a list still being worked out; the screen asks again when it next opens)
	if (Map.IsValid())
	{
		Map->ForgetFleetPlaces(); // (release 2: the fleets of the war begun are laid out where they are, not sailed from the last war's places)
	}
	if (!TheaterSpeed::WarSpread() || bScripted || TheaterSpeed::PictureRun())
	{
		// At once, as before (and always in a run that only takes pictures, which looks at the war the moment it is begun).
		if (Start(*Mode))
		{
			if (bFresh)
			{
				bFreshCampaign = true;
			}
			EnterCampaign();
			if (bBugle)
			{
				CampaignSounds::Play(this, TEXT("bugle"), 0.6f);
			}
		}
		return;
	}
	// The plate stands over the opening screen now; the war is begun a few frames on (StepWar).
	WarDue = MoveTemp(Start);
	WarDueFrames = 0;
	bWarFresh = bFresh;
	bWarBugle = bBugle;
	Opening.Laying = FText::FromString(TEXT("The war is being laid out on the map..."));
}

void ACampaignPlayerController::StepWar()
{
	ACampaignGameMode* Mode = GetMode();
	if (WarDue)
	{
		if (++WarDueFrames < 3)
		{
			return; // (the plate is drawn first, as history's line is)
		}
		const TFunction<bool(ACampaignGameMode&)> Start = MoveTemp(WarDue);
		WarDue = nullptr;
		if (Mode)
		{
			Mode->LayNextWarInSteps(true);
		}
		if (!Mode || !Start(*Mode))
		{
			if (Mode)
			{
				Mode->LayNextWarInSteps(false); // (the war did not begin: the next laying is at once again)
			}
			Opening.Laying = FText::GetEmpty();
			return;
		}
		bEnterWhenLaid = true;
		return;
	}
	if (!bEnterWhenLaid || (Mode && Mode->LayNextStep()))
	{
		return; // (nothing being laid, or a step laid this frame: the next one the frame after)
	}
	// The last step is down: the war is entered, in a frame of its own.
	bEnterWhenLaid = false;
	Opening.Laying = FText::GetEmpty();
	if (bWarFresh)
	{
		bFreshCampaign = true;
	}
	EnterCampaign();
	if (bWarBugle)
	{
		CampaignSounds::Play(this, TEXT("bugle"), 0.6f);
	}
}

void ACampaignPlayerController::AskToBegin(int32 Kind, int32 GroupIndex, int32 SideIndex)
{
	// (Ruling 130.) One campaign is kept on this computer. A new war writes over it at its first month's end, when
	// the menu is opened, or when the game is left: so where one is saved (and a campaign under way is saved as the
	// menu opens) the new war waits for the player's answer to a question that names it.
	if (Opening.bWorking && Kind != 3)
	{
		return; // (tc.Speed.NationsAside: the list of countries is still being worked out, and the grand wars wait for it)
	}
	if (!Opening.ChartFault.IsEmpty() && Kind != 3)
	{
		return; // (the front door: the rules play another map than the table laid, and the screen says so: no grand campaign is begun)
	}
	Opening.AskKind = Kind;
	Opening.AskGroup = GroupIndex;
	Opening.AskSide = SideIndex;
	if (Opening.SavedLine.IsEmpty())
	{
		AnswerBegin(true);
		return;
	}
	++Opening.Revision;
}

void ACampaignPlayerController::AnswerBegin(bool bBegin)
{
	const int32 Kind = Opening.AskKind, GroupIndex = Opening.AskGroup, SideIndex = Opening.AskSide;
	Opening.AskKind = 0;
	++Opening.Revision;
	if (!bBegin)
	{
		return;
	}
	if (Kind == 3)
	{
		BeginCampaign(GroupIndex, SideIndex);
	}
	else if (Kind == 1 || Kind == 2)
	{
		BeginGrandCampaign(Kind == 2);
	}
	else if (Kind == 4)
	{
		BeginFirstCommand();
	}
	else if (Kind == 5)
	{
		LoadWar(Opening.AskLoad);
	}
}

void ACampaignPlayerController::ReadSavedWars()
{
	ACampaignGameMode* Mode = GetMode();
	Opening.SavedWars = Mode ? Mode->SavedWars() : TArray<FSavedWar>();
	Opening.SavesBytes = Mode ? Mode->SavedWarsBytes() : 0;
	Opening.FreeBytes = Mode ? Mode->FreeDiskBytes() : -1;
	MapSavedWars(); // (the front door)
}

void ACampaignPlayerController::MapSavedWars()
{
	ACampaignGameMode* Mode = GetMode();
	if (Mode && Opening.Tab == 3)
	{
		Mode->FitSavedWars(Opening.SavedWars);
	}
}

void ACampaignPlayerController::ShowSavedWars()
{
	ReadSavedWars();
	Opening.SavesNote = FText::GetEmpty();
	ShowOpeningTab(3);
}

void ACampaignPlayerController::SaveWar()
{
	// (Release 1.5.1; Brian, 24 November 2026: "yes add save button so i can save multiple games".) A copy of the war
	// as it stands, kept beside the campaign the game keeps by itself; the page of saved wars opens with it at the top.
	ACampaignGameMode* Mode = GetMode();
	FCampaignSession* Rules = GetSession();
	if (!Mode || !Rules || !Rules->IsRunning() || !Opening.bCanReturn)
	{
		return;
	}
	FSavedWar War;
	if (Mode->SaveWarAs(War))
	{
		Opening.JustSaved = War.Id;
		Opening.SavesNote = FText::FromString(FString::Printf(TEXT("Saved: %s."), *War.Line));
		CampaignSounds::Play(this, TEXT("click"), 0.6f);
	}
	else
	{
		Opening.SavesNote = FText::FromString(TEXT("The war could not be saved."));
	}
	ReadSavedWars();
	Opening.AskDelete.Empty();
	Opening.Tab = 3;
	MapSavedWars(); // (the front door: the page is shown now)
	++Opening.Revision;
}

void ACampaignPlayerController::AskToLoadWar(const FString& Id)
{
	ACampaignGameMode* Mode = GetMode();
	if (!Mode || Opening.bWorking)
	{
		return;
	}
	// (The front door, 25 November 2026.) A war of another map than the one on the table is not loaded, and nothing is
	// asked about the campaign kept by itself: its row says why, and so does the note. (Its LOAD is greyed; this is for
	// a press that comes another way.)
	for (const FSavedWar& War : Opening.SavedWars)
	{
		if (War.Id == Id && War.bOther)
		{
			Opening.SavesNote = FText::FromString(War.Why);
			++Opening.Revision;
			return;
		}
	}
	Opening.AskDelete.Empty();
	Opening.AskLoad = Id;
	// (Ruling 130: nothing replaces the campaign kept by itself without asking. Loading lays this war where that one
	// was, and the game keeps this one in its place from then on; where that one is kept as a saved war too, word for
	// word, nothing is lost and nothing is asked.)
	if (Opening.SavedLine.IsEmpty() || Mode->IsAutosaveKept())
	{
		LoadWar(Id);
		return;
	}
	Opening.AskKind = 5;
	++Opening.Revision;
}

void ACampaignPlayerController::AnswerLoadKeeping()
{
	// (the question's third answer: the campaign kept by itself is kept as a saved war, and then the other is loaded)
	ACampaignGameMode* Mode = GetMode();
	if (Opening.AskKind != 5 || !Mode)
	{
		return;
	}
	Opening.AskKind = 0;
	FSavedWar Kept;
	if (!Mode->KeepAutosaveAsWar(Kept))
	{
		Opening.SavesNote = FText::FromString(TEXT("Your campaign could not be kept as a saved war, so the other was not loaded."));
		ReadSavedWars();
		++Opening.Revision;
		return;
	}
	LoadWar(Opening.AskLoad);
}

void ACampaignPlayerController::LoadWar(const FString& Id)
{
	ACampaignGameMode* Mode = GetMode();
	FString Why;
	if (Mode && Mode->LoadSavedWar(Id, Why))
	{
		Opening.SavesNote = FText::GetEmpty();
		Opening.JustSaved.Empty();
		Opening.AskLoad.Empty();
		EnterCampaign();
		CampaignSounds::Play(this, TEXT("click"), 0.6f);
		return;
	}
	Opening.SavesNote = FText::FromString(Why.IsEmpty() ? FString(TEXT("That saved war could not be read.")) : Why);
	ReadSavedWars();
	++Opening.Revision;
}

void ACampaignPlayerController::AskToDeleteWar(const FString& Id)
{
	Opening.AskDelete = Id;
	++Opening.Revision;
}

void ACampaignPlayerController::AnswerDeleteWar(bool bDelete)
{
	ACampaignGameMode* Mode = GetMode();
	if (bDelete && Mode && !Opening.AskDelete.IsEmpty())
	{
		Mode->DeleteSavedWar(Opening.AskDelete);
		if (Opening.JustSaved == Opening.AskDelete)
		{
			Opening.JustSaved.Empty();
			Opening.SavesNote = FText::GetEmpty();
		}
	}
	Opening.AskDelete.Empty();
	ReadSavedWars();
	++Opening.Revision;
}

void ACampaignPlayerController::BeginFirstCommand()
{
	// (Ruling 141; rules 84.3.3.) FIRST COMMAND's campaign is the rules' own (lessons.json: Germany, from its first
	// month, at Cadet and Field command), begun as the door's other wars are, and marked as FIRST COMMAND's: the
	// notes are on, and the ten are armed again if all were done.
	ACampaignGameMode* Mode = GetMode();
	FCampaignSession* Rules = GetSession();
	if (!Mode || !Rules || Opening.bWorking || !Opening.ChartFault.IsEmpty()) // (the front door: nor on the wrong map, see CheckChart)
	{
		return;
	}
	const FLessonDoor Door = Rules->LessonDoor();
	if (!Door.bValid || Door.Nation.IsEmpty())
	{
		return;
	}
	// (release 2, field notes: FIRST COMMAND turns the field's notes on too, and arms all of them again once all were done)
	FieldNotesStore::ArmAgain();
	const int32 Seed = NewSeed();
	BeginWar([Door, Seed](ACampaignGameMode& Laid)
	{
		return Laid.StartCampaign(Door.Nation, Door.From, TEXT("grand"), Seed, Door.Level, Door.Depth, 0, true);
	}, true, true);
}

void ACampaignPlayerController::OpenMenu()
{
	Opening.AskKind = 0; // (a question left unanswered is not carried to the next time the screen opens)
	Opening.AskDelete.Empty();
	Opening.JustSaved.Empty();
	Opening.SavesNote = FText::GetEmpty();
	EndNewsreel(); // (a screen is never opened over a newsreel: the reel gives way to it)
	if (bWatching || FaceOff.bVisible)
	{
		return;
	}
	if (HeldBackSquadron != INDEX_NONE)
	{
		// (the pre-check's read of 24 November: a card left open over the menu is closed first, so the ships left
		// behind for it rejoin their fleet and the save holds the fleet whole)
		ClosePage();
	}
	if (ACampaignGameMode* Mode = GetMode())
	{
		Mode->SaveCampaign();
	}
	RefreshOpening(true);
}

void ACampaignPlayerController::CloseMenu()
{
	if (Opening.bCanReturn && !WarDue && !bEnterWhenLaid) // (never from over a war still being laid)
	{
		Opening.bVisible = false;
	}
}

void ACampaignPlayerController::EnterCampaign()
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid())
	{
		return;
	}
	// (the table has just been laid out for this campaign as it stands: from here on, ground that changes hands from
	// one month to the next is inked over)
	TurnLaid = Session->GetView().Turn;
	HumanLaid = Session->GetView().Human;
	// ---- (release 2, tc.Map.TownStanding; Brian, 16 December 2026: "its hard to see the size or value of a city")
	// (a war begun or read in: the standings start afresh, with no rise or fall in its first month)
	ForgetTownStanding();
	if (WantsTownRows()) // (release 2, tc.Map.FactorySign and tc.Map.BigWorks count the factories from the same rows)
	{
		NoteTownStanding(Session->GetView());
	}
	// ---- (end release 2)
	// A clean table: nothing in hand, nothing picked, no old news.
	Afterwards.Reset(); // (what was left of an order's answer belonged to the war before; the session dropped its own)
	RaidCardDue.Reset(); // (nor the report of a raid flown in the campaign left)
	PendingEnemyReach.Reset();
	RaiseDesk = FRaiseDesk(); // (release 2, Quick building: nor the way of fighting and the unit picked on the BUILD screen of the war left)
	Opening.bVisible = false;
	FaceOff = FFaceOff();
	FightHeld = FFightHeld(); // (release 2, tc.Map.TrueFight: nor a battle that was still being seen)
	Map->EndFights();
	CloseDocument();
	// (The Mac's flights of the night of 24 to 25 December 2026: a war begun with the war before's report open kept that
	// report on top.) No page or screen of the war left, and no card it still owed. (Closed by hand, not by ClosePage,
	// which would join a split made for a card again: its ids are the war left's. See HeldBackSquadron below.)
	bPageOpen = false;
	PageTrail.Reset();
	bMonthCardDue = false;
	CloseArsenal();
	CloseLedger();
	CloseDiplomacy();
	CloseResearch();
	CloseGenerals();
	bWatching = false;
	// ---- (release 2, the enemy's month near you; the 3D pre-check's tidy, 24 Nov 18:14Z) nor a watch's arrows
	ClearStepArrows();
	bWatchNear = false;
	bNearShownThisMonth = false; // (release 2, tc.UI.SeaWaits: a war begun or read in opens with no tour behind it)
	bSeaOffered = false;
	bSeaAsked = false;
	TakeRegion = INDEX_NONE;
	NearStopPlaces.Reset();
	NearStopInks.Reset();
	ReadyUnits.Reset(); // (new units ready: nor a READY plate of the campaign left)
	bReadyDue = false;
	ReadySaid = -1;
	MonthSaid = -1;
	// ---- (end release 2)
	// ---- (release 2, tc.UI.SmoothMonth; Brian, 16 December 2026: "right now its very choppy, clunky") Nor the stops
	// picked for a tour, the nudge on END THE MONTH or the eye's calm travel of the war just left; and where the war left
	// was ending its month (evening falls as END THE MONTH is pressed), it is morning in this one.
	NearPicked.Reset();
	NearPauses.Reset();
	NearLeftOut = 0;
	EndNudgeSince = -1.0;
	if (bSmoothGlide || SmoothGlideUntil > 0.0)
	{
		EndSmoothGlide();
	}
	if (IsSmoothMonthStyle())
	{
		for (TActorIterator<ACampaignEnvironment> Room(GetWorld()); Room; ++Room)
		{
			Room->SetMonthsEnd(false);
		}
	}
	// ---- (end release 2)
	ArmyRegion = INDEX_NONE;
	PickedCorps.Reset();
	// (The code checker, 17 November.) Nor is anything of the campaign just left carried into this one: a fleet or an
	// agent in hand, a question half asked, the round of armies already seen.
	PickedBeforeMass.Reset();
	PutDownFleet();
	PutDownAgent();
	PickedDivisions.Reset(); // (nor divisions picked on a card of the war before)
	// (Nor a split made for a card in the war before: its ids are that war's, never to be joined in this one.)
	HeldBackSquadron = HeldBackFrom = INDEX_NONE;
	HeldBackCard.Reset();
	WarPrompt = FWarPrompt();
	EndAsk.bVisible = false;
	// (Release 2, tc.UI.QuietMonths: nor a run of quiet months, nor the card it owed. The rules drop theirs as a war is begun or read in.)
	QuietRun = FQuietRun();
	bQuietCardOwed = false;
	QuietStopLine.Reset();
	ForgetScramble(); // (release 2, the scramble offer: nor a SCRAMBLE card, nor the month it held; the reviewer, 25 November)
	ForgetSea(); // (release 2, the row seacommand: nor the card where his fleet has met the enemy)
	RoundSeen.Reset();
	ToDoSeen.Reset();
	// (The code checker, 17 November.) The last month's newsreel and the first night's word belong to the campaign just
	// left too: a loaded game has no reel to play again until its own month ends, and tells its own first night.
	LastReel.Reset();
	LastReelDate.Reset();
	EdgeNews.Clear(); // (Release 2, news at the map's edge; ruling 131: merge by hand) (nor its seals)
	bEdgeNewsDue = false;
	BargainLayer::EnterWar(this); // (release 2, a neutral's bargains: the war before's card and lanes put away, and this war's book read)
	WarTable::EnterWar(); // (war table hook: the war before's meeting is forgotten)
	bNightTold = false;
	AlarmShown = 0;
	RefreshOrders();
	SelectRegion(INDEX_NONE);
	DispatchText.Reset();
	DispatchUntil = 0.0;

	// Open on the player's capital, or stay where the view is when nobody is being led.
	const FCampaignView& View = Session->GetView();
	const FCampaignMapData& Data = Map->GetData();
	const FCampaignNation* Nation = Data.FindNation(View.Human);
	if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
	{
		for (const FCampaignRegion& Region : Data.Regions)
		{
			if (Region.bCapital && Region.Owner == View.Human)
			{
				Eye->GoTo(Map->MapToWorld(Region.Center.X, Region.Center.Y), 0.5f);
				break;
			}
		}
	}
	// (Rules 84.3.3) FIRST COMMAND: the staff's notes start afresh with the campaign. A war played from its first
	// month has no month card until its second (trap 1), so where lesson 1 is due the card it lies on is owed, and
	// is opened once the opening flight is over; until then no note stands on the desk.
	ResetLessons();
	bool bNotesOn = false;
	{
		FLessonDesk Probe;
		if (Nation && Session->LessonNow(true, TArray<int32>(), Probe))
		{
			bNotesOn = Probe.bOn;
			bOpeningCardOwed = Probe.bLaid && View.Turn == 1;
		}
	}
	// The adviser stands by for the first months of a campaign with somebody at the table: while the staff's notes
	// are on, they teach in his place, at his place under the date card.
	{
		const int32 Next = Adviser.Revision + 1; // (so that the screen writes his list afresh)
		Adviser = FAdviser();
		bAdviserSpoke = false;
		Adviser.Revision = Next;
		Adviser.bOn = Nation != nullptr && View.Turn <= 2 && !bScripted && bAdviserWanted && !bNotesOn;
	}
	KeptNotices.Reset(); // (release 2, tc.UI.DispatchLog: no notice of the war before; this war's first is the line below)
	Notify(Nation
		? FString::Printf(TEXT("%s. You lead %s.%s"), *View.Date, *WithThe(Nation->Name), View.bEve ? TEXT(" Place your army, then end the month.") : TEXT(""))
		: FString::Printf(TEXT("%s. End the month to watch the war."), *View.Date), 7.0);
	// A campaign just begun opens with a flight over the situation, a moment after the table is laid.
	BriefingAt = bFreshCampaign && Nation && bBriefings && !bScripted ? FPlatformTime::Seconds() + 1.4 : 0.0;
	// (Release 2.) Its first month keeps the frame open; a campaign picked up from a save does not know it, and folds.
	SeatTurn = bFreshCampaign ? View.Turn : INDEX_NONE;
	bFreshCampaign = false;
	LastYear = FYearCard();
	WaitingReel.Reset();
	ForgetMoments(); // (release 2, tc.UI.MomentBanner: nor a banner of the war before)
}

void ACampaignPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (FilmCritic::On()) { FilmCritic::Shutdown(); } // film critic: the last facts written, the strips' grabber put away
	if (Fingers.IsValid())
	{
		// (release 2, tc.Map.Trackpad: Slate's first look at the trackpad is given back)
		if (FSlateApplication::IsInitialized())
		{
			FSlateApplication::Get().UnregisterInputPreProcessor(Fingers);
		}
		Fingers.Reset();
	}
	HushNarrator();
	MapHeard.Reset(); // (release 2, row mapair)
	// Leaving the game keeps the campaign.
	if (ACampaignGameMode* Mode = GetMode())
	{
		Mode->SaveCampaign();
	}
	Super::EndPlay(EndPlayReason);
}

void ACampaignPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// (Brian, 17 November 2026: "how do we make the game run more smooth". The art director's speed brief, group A,
	// all at once: a map seen from above needs one sun, one soft fill, the relief shade already painted into the
	// ground and the table lamp. Bounced light worked out each frame, mirror reflections, fine contact shade and the
	// lens's blurs are given up; shadows are softer; the map is drawn at two thirds of the window each way and
	// sharpened up, with the frame, the cards and the plates drawn after at full size. Timed inside one running game
	// on his Mac, over New York and Louisiana at playing height: the graphics chip's share of a frame falls from
	// 22.8 ms to 15.9, and the picture's light stays within one part in a hundred. "-TheaterOldLight" keeps the
	// old settings, for a picture to set beside the new.)
	if (!FParse::Param(FCommandLine::Get(), TEXT("TheaterOldLight")))
	{
		static const TPair<const TCHAR*, const TCHAR*> Trims[] = {
			{ TEXT("r.DynamicGlobalIlluminationMethod"), TEXT("0") },
			{ TEXT("r.ReflectionMethod"), TEXT("0") },
			{ TEXT("r.AmbientOcclusionLevels"), TEXT("0") },
			{ TEXT("r.ContactShadows"), TEXT("0") },
			{ TEXT("sg.ShadowQuality"), TEXT("2") },
			{ TEXT("r.DepthOfFieldQuality"), TEXT("0") },
			{ TEXT("r.LensFlareQuality"), TEXT("0") },
			{ TEXT("r.LightShaftQuality"), TEXT("0") },
		};
		for (const TPair<const TCHAR*, const TCHAR*>& Trim : Trims)
		{
			if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Trim.Key))
			{
				Variable->Set(Trim.Value, ECVF_SetByCode);
			}
		}
	}

	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);

	// (Release 2, tc.Map.Trackpad.) A trackpad's gestures are seen first here, before any panel or the viewport: taken
	// only with the switch on and the pointer on the open table (FCampaignFingers), and left alone otherwise.
	if (FSlateApplication::IsInitialized() && !Fingers.IsValid())
	{
		Fingers = MakeShared<FCampaignFingers>(this);
		FSlateApplication::Get().RegisterInputPreProcessor(Fingers);
	}

	if (TActorIterator<ACampaignMapActor> It(GetWorld()); It)
	{
		Map = *It;
	}

	if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
	{
		if (Map.IsValid() && Map->GetData().IsLoaded())
		{
			Eye->SetBounds(Map->GetWorldHalfExtent());
			if (Map->GetData().bWorld)
			{
				// (the whole-world map: the eye may go wherever the world goes, from its north-west corner to its south-east)
				const FCampaignMapData& World = Map->GetData();
				const FVector NorthWest = Map->MapToWorld(World.WorldMinX, World.WorldMinY), SouthEast = Map->MapToWorld(World.WorldMinX + World.WorldWidth, World.WorldMinY + World.WorldHeight);
				Eye->SetBoundsBox(FVector2D(SouthEast.X, NorthWest.Y), FVector2D(NorthWest.X, SouthEast.Y));
				// (and from west to east it runs right round: the eye's place is kept within half a world of the map's own middle)
				const double HalfWorld = World.WorldWidth * 0.5 * Map->UnitScale;
				Eye->SetWrap(-HalfWorld, HalfWorld);
				if (World.bFar && World.Charted.bIsValid)
				{
					// (Release 2, the far side.) The whole world's chart has its own seam, at 141 W in the Yukon, and lays
					// Hawaii and Alaska at its east end, beyond Japan. Everything laid once at its place on the chart (a
					// town, a plate, an army, a fleet) is under the eye only while the eye is counted in the chart's own
					// turn of the world; half a world either side of Europe stops at about 162 W, and over Pearl Harbor
					// the eye stood a whole world west of the town. So the eye comes round at the chart's seam.
					const double West = Map->MapToWorld(World.Charted.Min.X, 0.0).Y;
					Eye->SetWrap(West, West + World.WorldWidth * Map->UnitScale);
					// (Seam-2: and what the table shows on the eye's side of that seam, its pieces and the screen's
					// names, comes round in the very frame the eye does.)
					Eye->CameRound = [Table = Map, Eye]()
					{
						if (Table.IsValid())
						{
							Table->EyeCameRound(Eye->GetFocus());
						}
					};
				}
				// (and at the chart's north and south edges the table beyond it fills no more than about a fifth of the screen)
				Eye->SetEdgeHold(0.2f, 0.2f);
			}
			// Open on central Europe, with Germany, Poland and France all in view.
			const int32* Start = Map->GetData().RegionByName.Find(TEXT("Frankfurt"));
			const FVector2D At = Start ? Map->GetData().Regions[*Start].Center : FVector2D(Map->GetData().Width * 0.42, Map->GetData().Height * 0.46);
			Eye->GoTo(Map->MapToWorld(At.X + 60.0, At.Y + 10.0), 0.56f, true);
		}
	}

	// The opening screen asks which campaign to play, unless one was started from the command line.
	RefreshOpening(GetSession() == nullptr);
}

void ACampaignPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &ACampaignPlayerController::WheelUp);
	InputComponent->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &ACampaignPlayerController::WheelDown);
	InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ACampaignPlayerController::EscapeKey);
	InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ACampaignPlayerController::EnterKey);
	InputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ACampaignPlayerController::SpaceKey);
	InputComponent->BindKey(EKeys::M, IE_Pressed, this, &ACampaignPlayerController::ToggleMusic);
	InputComponent->BindKey(EKeys::H, IE_Pressed, this, &ACampaignPlayerController::OpenGuide);
	InputComponent->BindKey(EKeys::J, IE_Pressed, this, &ACampaignPlayerController::OpenDispatches); // (release 2, tc.UI.DispatchLog: nothing with the switch off)
	InputComponent->BindKey(EKeys::N, IE_Pressed, this, &ACampaignPlayerController::ToggleEffects);
	InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ACampaignPlayerController::TabKey); // (rules 84.3.2: through the key guard)
	InputComponent->BindKey(EKeys::L, IE_Pressed, this, &ACampaignPlayerController::OpenForces);
	InputComponent->BindKey(EKeys::R, IE_Pressed, this, &ACampaignPlayerController::OpenReports);
	InputComponent->BindKey(EKeys::O, IE_Pressed, this, &ACampaignPlayerController::OpenGoals);
	InputComponent->BindKey(EKeys::Y, IE_Pressed, this, &ACampaignPlayerController::ToggleWealth);
	InputComponent->BindKey(EKeys::G, IE_Pressed, this, &ACampaignPlayerController::PressGo); // (release 2: the enemy's month near you, TAKE ME THERE; new units ready, SHOW ME)
	InputComponent->BindKey(EKeys::T, IE_Pressed, this, &ACampaignPlayerController::ToggleDayNight);
	InputComponent->BindKey(EKeys::F, IE_Pressed, this, &ACampaignPlayerController::ToggleFrame);
	InputComponent->BindKey(EKeys::K, IE_Pressed, this, &ACampaignPlayerController::KeyMoment); // (release 2, tc.UI.MomentBanner: the banner's film or card while one stands; else ToggleNewsreels, as before)
	InputComponent->BindKey(EKeys::Home, IE_Pressed, this, &ACampaignPlayerController::GoToCapital);
	InputComponent->BindKey(EKeys::C, IE_Pressed, this, &ACampaignPlayerController::GoToCapital);
	InputComponent->BindKey(EKeys::V, IE_Pressed, this, &ACampaignPlayerController::ToggleWatchAll);
	InputComponent->BindKey(EKeys::One, IE_Pressed, this, &ACampaignPlayerController::OpenScreen1);
	InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ACampaignPlayerController::OpenScreen2);
	InputComponent->BindKey(EKeys::Three, IE_Pressed, this, &ACampaignPlayerController::OpenScreen3);
	InputComponent->BindKey(EKeys::Four, IE_Pressed, this, &ACampaignPlayerController::OpenScreen4);
	InputComponent->BindKey(EKeys::Five, IE_Pressed, this, &ACampaignPlayerController::OpenScreen5);
}

void ACampaignPlayerController::WheelUp()
{
	if (IsTrackpadStyle())
	{
		WheelAt(-1.0f); // (release 2, tc.Map.Trackpad: the same notch, toward the table under the pointer)
		return;
	}
	if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
	{
		Eye->ZoomBy(-1.0f);
	}
}

void ACampaignPlayerController::WheelDown()
{
	if (IsTrackpadStyle())
	{
		WheelAt(1.0f);
		return;
	}
	if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
	{
		Eye->ZoomBy(1.0f);
	}
}

void ACampaignPlayerController::SetStance(const FString& Posture)
{
	FCampaignSession* Session = GetSession();
	if (!Session || ArmyRegion == INDEX_NONE || PickedCorps.Num() == 0)
	{
		return;
	}
	Session->SetStance(PickedCorps, Posture);
	RefreshOrders();
	Notify(Posture == TEXT("dig") ? TEXT("They will dig in. After a whole month on this ground they defend a quarter stronger.")
		: Posture == TEXT("back") ? (IsAutoDig() ? TEXT("They will fall back whole if they are attacked at odds they cannot hold. An army told to give ground leaves its fieldworks.") : TEXT("They will fall back whole if they are attacked at odds they cannot hold."))
		: IsAutoDig() ? TEXT("They will stand and fight where they are. Left there for the whole month, without marching or attacking, they dig in: a line that is dug in and fed is hard to break.")
		: TEXT("They will stand and fight where they are."), IsAutoDig() ? 6.0 : 4.0);
}

void ACampaignPlayerController::ToggleRail()
{
	if (ArmyRegion == INDEX_NONE)
	{
		return;
	}
	bByRail = !bByRail;
	bBySea = false;
	RefreshOrders();
	if (bByRail)
	{
		// (The 1.5.3 review.) A hand that is all garrison is told the rules' reason by rail, judged for the hand as a whole
		// (GarrisonByRail), as BY SEA tells it the reason by sea; the march's line only where the rules give none.
		const FString Garrison = GarrisonSays();
		if (!Garrison.IsEmpty())
		{
			const FString Train = GarrisonByRail(ArmyRegion);
			Notify(Train.IsEmpty() ? Garrison + GarrisonWhere() : Train, 8.0);
			return;
		}
		Notify(Reach.Num() > 0 ? TEXT("By rail: right-click any ground tinted blue. It takes the corps' whole month.")
			: TEXT("None of these corps can go by rail this month: it takes a whole month's moves."), 5.0);
	}
}

void ACampaignPlayerController::ToggleSea()
{
	if (ArmyRegion == INDEX_NONE)
	{
		return;
	}
	bBySea = !bBySea;
	bByRail = false;
	RefreshOrders();
	if (bBySea)
	{
		// (The 1.5.3 review; the playtest's find 17.) A garrison in hand takes no ship. A hand that is all garrison is told
		// the rules' reason (bySeaWhy), not that it must stand in a port with its whole month before it; one beside the
		// army in the field is told which of its corps stay in the town.
		const FString Aboard = GarrisonSays().IsEmpty() ? FString() : GarrisonAboard();
		const FString Staying = Reach.Num() > 0 ? StaysAshore() : FString();
		const FString Sea = Reach.Num() > 0 ? FString(TEXT("By sea: ground tinted blue is a friendly port they can be shipped to, or an enemy coast they can land on. It takes the corps' whole month."))
			: FString(TEXT("None of these corps can go by sea this month: they must stand in a port, with their whole month before them, and there must be shipping."));
		Notify(!Aboard.IsEmpty() ? Aboard : Staying.IsEmpty() ? Sea : Sea + TEXT(" ") + Staying, Staying.IsEmpty() ? 6.0 : 9.0);
	}
}

void ACampaignPlayerController::ProvinceAction(const FString& Action)
{
	// An order to a fleet or an air fleet, from its panel.
	if (Action.StartsWith(TEXT("fleet:")) || Action.StartsWith(TEXT("air:")) || Action.StartsWith(TEXT("airbase:")))
	{
		if (FCampaignSession* Navy = GetSession())
		{
			FString Said;
			const bool bGiven = Navy->OrderForce(Action, Said);
			ShowWar(Navy->GetView(), TArray<FCorpsMove>());
			ShowForce(bShownFleet, ShownForce);
			Notify(Said, 4.0);
			if (bGiven)
			{
				CampaignSounds::Play(this, TEXT("stamp"), 0.7f);
				const bool bRaid = Action.Contains(TEXT(":bomb:")) || Action.Contains(TEXT(":night:"));
				CampaignSounds::PlayLater(this, Action.StartsWith(TEXT("fleet:")) ? TEXT("ship_guns") : CampaignSounds::OfAircraft(bRaid, MyCountry(), bRaid), 0.3f, 0.3f);
			}
		}
		return;
	}
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || Map->GetSelectedRegion() == INDEX_NONE)
	{
		return;
	}
	if (Action == TEXT("work:storm"))
	{
		// (Ruling 182: no storm is fought without its card.)
		OpenStormCard(Map->GetSelectedRegion(), true);
		return;
	}
	if (Action == TEXT("work:sally"))
	{
		// (The design director, 17 November: no press fights a battle whose odds have not been shown. The sortie has
		// the attack card, under its own title, with SALLY OUT and a way to call it off.)
		OpenSortieCard(Map->GetSelectedRegion());
		return;
	}
	FString Note;
	TArray<FSortie> Sorties;
	const bool bDone = Session->OrderInProvince(Action, Map->GetSelectedRegion(), Note, &Sorties);
	if (bDone && Action.StartsWith(TEXT("work:")))
	{
		// The table shows it at once: the bridge down, the line cut; and it is heard.
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
		RefreshOrders();
		// A reconnaissance flight is seen to go out and come back.
		for (const FSortie& Sortie : Sorties)
		{
			Map->FlySortie(Sortie);
		}
		const bool bAssault = Action.StartsWith(TEXT("work:storm")) || Action.StartsWith(TEXT("work:sally"));
		if (bAssault)
		{
			// An assault on a town, or its garrison's sortie: the guns are seen and heard, and the march plays.
			Map->AddBattleSmoke(Map->GetSelectedRegion());
			BattleMusicUntil = FPlatformTime::Seconds() + 14.0;
			CampaignSounds::PlayLater(this, TEXT("field_gun"), 0.5f, 0.55f);
		}
		CampaignSounds::Play(this, Sorties.Num() > 0 ? TEXT("fighter_pass") : (bAssault || Action.StartsWith(TEXT("work:blow"))) ? TEXT("explosion") : TEXT("hammer"), 0.6f);
	}
	RefreshRegionPanel(Map->GetSelectedRegion());
	Notify(Note, 5.0);
}

void ACampaignPlayerController::OpenTownPlan()
{
	if (IsTownCardStyle())
	{
		OpenTownCard();
		return;
	}
	if (Map.IsValid() && Map->GetSelectedRegion() != INDEX_NONE)
	{
		OpenPage(FString::Printf(TEXT("town:%d"), Map->GetSelectedRegion()));
	}
}

namespace
{
	// (Release 2; Brian, 24 November 2026, of the province panel and the build plots: "lets improve these graphics and
	// UI. its very underwhelming".) The new province panel and the town card, off until the art director has passed the
	// Mac's stills of them; -TheaterTownCard turns them on for a run.
	TAutoConsoleVariable<int32> CVarTownCard(
		TEXT("tc.UI.TownCard"), 0,
		TEXT("1 shows the new province panel (the town's street at its head, its figures as tiles) and the town card (the street with its plots, what can go up on each, a picture of each building); 0 the panel and the bar of plots as before (as -TheaterTownCard)."));
}

namespace
{
	// (Release 2; Brian's card, 25 November 2026, on the month's opening: "waits behind a button".) The month's scene at
	// sea waits behind a button in a month whose enemy's moves near him were shown, off until the art director has passed
	// the Mac's stills; -TheaterSeaWaits turns it on for a run.
	TAutoConsoleVariable<int32> CVarSeaWaits(
		TEXT("tc.UI.SeaWaits"), 0,
		TEXT("1: in a month that opened with the enemy's moves near you, the month's scene at sea waits behind THE MONTH AT SEA, a press away, instead of following the moves by itself; 0 it plays by itself as before (as -TheaterSeaWaits)."));
}

bool ACampaignPlayerController::IsSeaWaitsStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterSeaWaits"));
	return bAsked || CVarSeaWaits.GetValueOnGameThread() != 0;
}

// ---- (release 2, tc.UI.SmoothMonth; Brian, 16 December 2026: "right now its very choppy, clunky")
namespace
{
	// (Release 2; Brian, 16 December 2026: "i want the overall campaign game play to be world class and easy, intuitive,
	// and fun. right now its very choppy, clunky, and hard to navigate".) The smooth end to the month: one press, about
	// eight seconds of calm, and he can act. -TheaterSmoothMonth for a run; the ship list's row "smoothmonth" sets it.
	TAutoConsoleVariable<int32> CVarSmoothMonth(
		TEXT("tc.UI.SmoothMonth"), 0,
		TEXT("1 ends the month smoothly: evening falls at once while the world plays its month, the moves near you are at most three calm stops in about eight seconds, the month at sea always waits behind THE MONTH AT SEA, armies without orders are a nudge on END THE MONTH (Enter again ends the month) instead of a question card, and the new month opens with one plate (the date, READY FOR ORDERS and the new units); 0 as before (as -TheaterSmoothMonth)."));

	/** The calm tour's travel: the camera's interpolation speed (the usual 9, hurried 26); about 3.75 arrives in a second. */
	constexpr float SmoothTourGlide = 3.75f;
	/** The calm tour's stops: at most this many, the most that matter to him. */
	constexpr int32 SmoothTourStops = 3;
	/** The least a stop stands: its sentence read (about 1.8 s) and the eye's travel to it (about 0.8 s at the glide). */
	constexpr double SmoothStopLeast = 2.6;
	/** What the stops share between them; the longer ones are cut down to fit. */
	constexpr double SmoothTourSeconds = 8.0;
}

bool ACampaignPlayerController::IsSmoothMonthStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterSmoothMonth"));
	return bAsked || CVarSmoothMonth.GetValueOnGameThread() != 0;
}

// ---- (release 2, tc.UI.WorldMoves) The wait at a month's end, counted.
namespace
{
	// Late in a war on the whole world the rules need 5 to 20 seconds for a month (cloud, 25 December 2026), and all the
	// table said meanwhile was evening. END THE MONTH, the button he has just pressed, tells how far the world has come:
	// its dial's hand goes from this month to the next, and its words count the countries that have moved. The hand and
	// the line go by the wait's share, not by the count: a great power's month takes ten times a small country's.
	// -TheaterWorldMoves for a run. Off as it comes until Brian has seen it.
	TAutoConsoleVariable<int32> CVarWorldMoves(
		TEXT("tc.UI.WorldMoves"), 0,
		TEXT("1 counts the other countries on END THE MONTH while they play their month (\"31 of 62 countries\"), the hand of its dial and a line under the words going with them; 0 shows the button as it always was. Read as a war's rules start."));
}

bool ACampaignPlayerController::IsWorldMovesStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterWorldMoves"));
	return bAsked || CVarWorldMoves.GetValueOnGameThread() != 0;
}

bool ACampaignPlayerController::GetWorldMoved(int32& OutMoved, int32& OutOf, float& OutShare) const
{
	OutMoved = OutOf = 0;
	OutShare = 0.0f;
	return bMonthTurning && IsWorldMovesStyle() && FRulesHost::GetMonthProgress(OutMoved, OutOf, OutShare);
}
// ---- (end release 2)

void ACampaignPlayerController::EndSmoothGlide()
{
	SmoothGlideUntil = 0.0;
	bSmoothGlide = false;
	// (a moment at the front keeps its own slow travel, and gives it back itself: MomentGlideUntil)
	if (!bMomentOn && MomentGlideUntil <= 0.0)
	{
		if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
		{
			Eye->SetGlide(0.0f);
		}
	}
}
// ---- (end release 2)

bool ACampaignPlayerController::IsTownCardStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterTownCard"));
	return bAsked || CVarTownCard.GetValueOnGameThread() != 0;
}

namespace
{
	// (Release 2; Brian, 8 December 2026: "the building units UI could be a lot more user friendly. I like this UI for when
	// you click on an army and can see each of the units"; his pick of the mockups, 22:04Z: "Build it as drawn".) One card
	// for each unit, the same for troops to raise and for the army in hand: a town's TROOPS tab opens a board of cards at
	// the screen's foot, and the army tray's divisions are cards in rows under their corps. -TheaterUnitBoard for a run.
	TAutoConsoleVariable<int32> CVarUnitBoard(
		TEXT("tc.UI.UnitBoard"), 0,
		TEXT("1 shows the unit cards: a town's TROOPS tab opens a board at the screen's foot (what stands and forms there, and a card for each kind of corps to raise), and the army tray's divisions are cards in rows under their corps; 0 the ORDER list and the tray's single row as before (as -TheaterUnitBoard)."));
}

bool ACampaignPlayerController::IsUnitBoardStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterUnitBoard"));
	return bAsked || CVarUnitBoard.GetValueOnGameThread() != 0;
}

namespace
{
	// (Release 2; Brian, 11 December 2026 04:55Z, of the look at a German army with three reported corps beside Berlin's
	// town card: "the user interface in #2 picture is very overwhelming and cluttered"; the sketch sent after it.) A calm
	// look at another country's army. -TheaterCalmLook for a run; the ship list's row "calmlook" sets it.
	TAutoConsoleVariable<int32> CVarCalmLook(
		TEXT("tc.UI.CalmLook"), 0,
		TEXT("1 looks calmly at another country's army: the province's card folds to a tab at the screen's foot while it is looked at on ground not yours (a click opens it), every corps only reported is one card with its source and how sure, and one line says what is seen and what is reported; 0 the card stays open, a card for each reported corps and the figures count them (as -TheaterCalmLook)."));
}

bool ACampaignPlayerController::IsCalmLookStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterCalmLook"));
	return bAsked || CVarCalmLook.GetValueOnGameThread() != 0;
}

bool ACampaignPlayerController::IsTrackpadStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterTrackpad"));
	return bAsked || CVarTrackpad.GetValueOnGameThread() != 0;
}

bool ACampaignPlayerController::IsTableFreeToMove() const
{
	// (A card or a page open beside the table does not hold it: the left button drags the table under them too, and the
	// pointer on one of them is on a panel, which the gesture is left to.)
	return !bScripted && !bWatching && !Newsreel.bOn && !Opening.bVisible && Announcements.Num() == 0 && !FaceOff.bVisible && !WarPrompt.bVisible
		&& !bMomentOn && !Scramble.bVisible && !SeaCard.bVisible && !IsFightingLive() && Map.IsValid() && !Map->IsPutAway() && GetSession() != nullptr;
}

bool ACampaignPlayerController::TableUnder(const FVector2D* At, FVector& OutWorld)
{
	if (!At)
	{
		return PointerOnTable(OutWorld);
	}
	FVector Origin, Direction;
	return Map.IsValid() && DeprojectScreenPositionToWorld(static_cast<float>(At->X), static_cast<float>(At->Y), Origin, Direction) && RayOnTable(Origin, Direction, OutWorld);
}

float ACampaignPlayerController::PixelsPerPoint()
{
	if (GEngine && GEngine->GameViewport)
	{
		const TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow();
		if (Window.IsValid())
		{
			return FMath::Max(Window->GetDPIScaleFactor(), 1.0f);
		}
	}
	return 1.0f;
}

bool ACampaignPlayerController::TakeTrackpad(ETableFingers Kind, const FVector2D& Delta, bool bAlt, const FVector2D* At)
{
	if (!IsTrackpadStyle() || !IsTableFreeToMove() || !Cast<ACampaignCameraPawn>(GetPawn()))
	{
		return false;
	}
	if (Kind == ETableFingers::Slide && bSlideZooms)
	{
		return false; // (OPTIONS: the slide zooms, the old way: the wheel made of it goes on)
	}
	if (Kind == ETableFingers::Slide)
	{
		(bAlt ? FingersTurn : FingersSlide) += Delta;
	}
	else if (Kind == ETableFingers::Pinch)
	{
		FingersPinch += static_cast<float>(Delta.X);
	}
	else
	{
		FingersTwist += static_cast<float>(Delta.X);
	}
	bFingersAt = At != nullptr;
	FingersAt = At ? *At : FVector2D::ZeroVector;
	return true;
}

void ACampaignPlayerController::ZoomToward(ACampaignCameraPawn& Eye, float Notches, const FVector* Toward)
{
	const float Was = Eye.GetZoom();
	Eye.ZoomBy(Notches);
	const float Now = Eye.GetZoom();
	if (!Toward || Now == Was || Eye.MinDistance <= 0.0f)
	{
		return;
	}
	// The point under the pointer is held where it is on the screen: the eye's distance is scaled about it, as about the
	// middle before, so the place looked at moves toward it by the share of the distance given up (away, zooming out).
	// (The view's slant changes a little with its height, so a point far from the middle drifts a little: the rule.)
	const double Kept = FMath::Pow(static_cast<double>(Eye.MaxDistance) / Eye.MinDistance, static_cast<double>(Now - Was)); // (the new distance over the old)
	const FVector From = Eye.GetFocus();
	Eye.GoTo(From + FVector(Toward->X - From.X, Toward->Y - From.Y, 0.0) * (1.0 - Kept));
}

void ACampaignPlayerController::SlideTable(ACampaignCameraPawn& Eye, const FVector2D& Pixels, int32 ViewWidth) const
{
	if (ViewWidth <= 0)
	{
		return;
	}
	// (the left button's drag, to the letter: the ground under the hand goes with it)
	const double PerPixel = 2.0 * Eye.GetDistance() * FMath::Tan(FMath::DegreesToRadians(Eye.GetHorizontalFov() * 0.5)) / ViewWidth;
	const FRotator Heading(0.0f, Eye.GetYaw(), 0.0f);
	const FVector Forward = Heading.Vector();
	const FVector Right = FRotationMatrix(Heading).GetUnitAxis(EAxis::Y);
	const double Foreshorten = 1.0 / FMath::Max(0.3, FMath::Sin(FMath::DegreesToRadians(-Eye.GetPitch())));
	Eye.PanWorld(-Right * Pixels.X * PerPixel + Forward * Pixels.Y * PerPixel * Foreshorten);
}

void ACampaignPlayerController::WheelAt(float Notches, const FVector2D* At)
{
	ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn());
	if (!Eye)
	{
		return;
	}
	// (over a panel the wheel no list took zooms on the middle, as it did; so it does while the eye is not his, and with
	// the switch off, as a step plays it)
	FVector Under;
	const bool bAim = IsTrackpadStyle() && IsTableFreeToMove() && (At || !bPointerOverPanel) && TableUnder(At, Under);
	ZoomToward(*Eye, Notches, bAim ? &Under : nullptr);
}

bool ACampaignPlayerController::OpenGroundGlide(ACampaignCameraPawn& Eye, const FVector2D& Spot, const FVector* OnTable, int32 Ground, bool bFreeNow, double ClickedAt)
{
	// (both clicks on open table with nothing in hand and no panel over it, the second straight after the first, on the
	// same ground and within a few points of it: the first picked the ground, the second takes the eye there, the zoom
	// kept but for a touch closer)
	if (!bLastClickOpen || !bFreeNow || !OnTable || Ground != LastClickRegion || ClickedAt - LastClickAt >= 0.38
		|| FVector2D::Distance(Spot, LastClickSpot) > 8.0 * PixelsPerPoint())
	{
		return false;
	}
	Eye.GoTo(*OnTable, FMath::Max(Eye.GetZoom() - 0.06f, 0.0f), false);
	LastClickRegion = INDEX_NONE;
	bLastClickOpen = false;
	return true;
}

bool ACampaignPlayerController::DoubleClickAt(const FVector2D& At, FString& OutWhy)
{
	ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn());
	if (!Eye || !Map.IsValid())
	{
		OutWhy = TEXT("no table");
		return false;
	}
	if (IsTableBusy() || IsAnswering())
	{
		OutWhy = TEXT("a card or a page lies over the table, or an order is being answered: the click does not reach it");
		return false;
	}
	FVector OnTable;
	const bool bTable = TableUnder(&At, OnTable);
	const int32 Ground = bTable ? Map->RegionAtWorld(OnTable) : INDEX_NONE;
	// The first click, as the left button's release gives it on open table (ClickRegion's: never the airfield the real
	// pointer rests by).
	const double First = FPlatformTime::Seconds();
	LastClickRegion = Ground;
	LastClickAt = First;
	LastClickSpot = At;
	bLastClickOpen = bTable && ArmyRegion == INDEX_NONE && FleetInHand == INDEX_NONE && AgentInHand == INDEX_NONE;
	PointedField = INDEX_NONE;
	ClickOnTable(nullptr, Ground);
	// The second, on the same spot straight after.
	const double Second = FPlatformTime::Seconds();
	const bool bFreeNow = ArmyRegion == INDEX_NONE && FleetInHand == INDEX_NONE && AgentInHand == INDEX_NONE;
	if (IsTrackpadStyle())
	{
		if (OpenGroundGlide(*Eye, At, bTable ? &OnTable : nullptr, Ground, bFreeNow, Second))
		{
			return true;
		}
		OutWhy = !bTable ? TEXT("the point is not on the table") : !bFreeNow ? TEXT("something is in hand: a second click is an order") : TEXT("the two clicks were not taken for one double click");
		return false;
	}
	// (the switch off: the left button's second click as it always was, on the province's middle)
	if (ArmyRegion == INDEX_NONE && FleetInHand == INDEX_NONE && Ground != INDEX_NONE && Ground == LastClickRegion && Second - LastClickAt < 0.38 && Map->GetData().Regions.IsValidIndex(Ground))
	{
		const FVector2D Middle = Map->GetData().Regions[Ground].Center;
		Eye->GoTo(Map->MapToWorld(Middle.X, Middle.Y), FMath::Min(Eye->GetZoom(), 0.34f), false);
		LastClickRegion = INDEX_NONE;
		return true;
	}
	OutWhy = Ground == INDEX_NONE ? TEXT("no province there: a double click on the sea does nothing") : TEXT("the two clicks were not taken for one double click");
	return false;
}

bool ACampaignPlayerController::IsTownTucked() const
{
	if (!IsCalmLookStyle() || bTownUntucked || LookRegion == INDEX_NONE || LookRegion != SelectedRegion || !RegionPanel.bVisible)
	{
		return false;
	}
	const FCampaignSession* Session = GetSession();
	if (!Session)
	{
		return false;
	}
	// His own armies, and any army on his own ground, keep the card open: there is his town to see to.
	const FCampaignView& View = Session->GetView();
	const FString Stand = View.RegionStanding.IsValidIndex(LookRegion) ? View.RegionStanding[LookRegion] : FString();
	return LookNation != View.Human && Stand != TEXT("own");
}

void ACampaignPlayerController::UntuckTown()
{
	if (IsTownTucked())
	{
		CampaignSounds::Play(this, TEXT("click"), 0.6f);
		bTownUntucked = true;
	}
}

namespace
{
	// (Release 2, screen pieces; Brian, 16 December 2026, of his MacBook Air's 1441 by 878 window: "not easy to move around
	// the map and the UI bars are big and hard to see the map some times".) One panel at a time. -TheaterOnePanel for a
	// run; the ship list's row "onepanel" sets it.
	TAutoConsoleVariable<int32> CVarOnePanel(
		TEXT("tc.UI.OnePanel"), 0,
		TEXT("1 shows one panel at a time: while a town's TROOPS or BUILD board stands, the town's card folds to a tab at the screen's foot (a click opens the card), the board sits low and wide along the bottom, no taller than 45 hundredths of the screen with its shelves scrolling, and the eye slides so the town stands clear above it; the MONEY board sits low and wide along the bottom too; 0 the card and the board side by side, and the MONEY board in the middle, as before (as -TheaterOnePanel)."));

	/** (Release 2, screen pieces) Options' "Screen size": 0 LARGE, 1 MEDIUM, 2 SMALL; -1 until first read. */
	int32 GScreenSize = -1;

	/** -TheaterScreenSize=large, medium or small: the size a run starts at, whatever options.json holds; -1 where not asked. */
	int32 ScreenSizeAsked()
	{
		FString Asked;
		if (!FParse::Value(FCommandLine::Get(), TEXT("TheaterScreenSize="), Asked))
		{
			return -1;
		}
		Asked = Asked.ToLower();
		return Asked == TEXT("large") || Asked == TEXT("0") ? 0 : Asked == TEXT("small") || Asked == TEXT("2") ? 2 : 1;
	}
}

bool ACampaignPlayerController::IsOnePanelStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterOnePanel"));
	return bAsked || CVarOnePanel.GetValueOnGameThread() != 0;
}

// ---- (release 2, tc.Map.TownStanding; Brian, 16 December 2026: "its hard to see the size or value of a city")
namespace
{
	// (Release 2; Brian, 16 December 2026: "also its hard to see the size or value of a city, should we do a number which
	// represents size", and yes to "a 1 to 9 worth tag on every city, with notches for its factories".) Every town's name
	// plate wears a small stamped tag at its left end with its standing, 1 to 9 (TownStanding.h). -TheaterTownStanding for
	// a run; the ship list's row "townstanding" sets it.
	TAutoConsoleVariable<int32> CVarTownStanding(
		TEXT("tc.Map.TownStanding"), 0,
		TEXT("1: every town's name plate wears a small metal tag at its left end with one numeral, 1 to 9, for what the town is worth (what it pays a month, what is left of it where it is known to be damaged, and 40 for each victory point, against fixed steps), the tag's metal for its size (iron a village, steel a town, brass a city, gilt the capital), a notch along its foot for each factory (hollow where it is known to be out of use), the numeral green with a mark in the month it rose and red in the month it fell; from far off a town of standing 5 or more keeps its tag where its name is hidden (at most 40 at once); the pointer's tip says it in one line; 0 the name alone, as before (as -TheaterTownStanding)."));
}

bool ACampaignPlayerController::IsTownStandingStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterTownStanding"));
	return bAsked || CVarTownStanding.GetValueOnGameThread() != 0;
}
// ---- (end release 2)

// ---- (release 2, tc.Map.FactorySign; Brian, 24 December 2026: "Make factories more noticeable on the map because they are
// strategic assets to attack or try to capture"; that day's pick: "Factory signs and smoking factories")
namespace
{
	TAutoConsoleVariable<int32> CVarFactorySign(
		TEXT("tc.Map.FactorySign"), 0,
		TEXT("1: a town with factories wears a small stamped plate to the right of its name, a works and how many (\"3/5\" where two of five are known to be out of use): brass for the player's own, dark red for a country's at war with him, steel for the rest; it takes the place of the notches on the standing tag, and from far off a town of two factories or more keeps it where its name is hidden; 0 the notches alone, as before (as -TheaterFactorySign)."));
}

bool ACampaignPlayerController::IsFactorySignStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterFactorySign"));
	return bAsked || CVarFactorySign.GetValueOnGameThread() != 0;
}

bool ACampaignPlayerController::WantsTownRows()
{
	return IsTownStandingStyle() || IsFactorySignStyle() || ACampaignMapActor::BigWorksWanted();
}
// ---- (end release 2)

// ---- (release 2, tc.UI.CardWhy; Brian, 16 December 2026: "i still dont find an easy place to build units? also how do you build tanks and planes?")
namespace
{
	// (Release 2; Brian, 16 December 2026: "i still dont find an easy place to build units? also how do you build tanks
	// and planes?", and "can cities with factories start building multiple factories so 2+ units can be made at a
	// time?") Locked cards say why, with a GO button to the fix, and x1 x2 x3 on the cards that can be ordered.
	// -TheaterCardWhy for a run; the ship list's row "cardwhy" sets it.
	TAutoConsoleVariable<int32> CVarCardWhy(
		TEXT("tc.UI.CardWhy"), 0,
		TEXT("1: a locked card on a town's TROOPS board or on the arsenal says what is missing in one plain line on its face (the factories here and in his best town, the money and the months of saving), with a GO button to the fix where there is one (RAISE IT IN another town, BUILD A FACTORY WORKS in the town that gets there soonest, OPEN RESEARCH, BUY ABROAD); a card that can be ordered has x1 x2 x3, the corps formed side by side; the board's head says how the country gets tanks and aircraft while they are locked everywhere; 0 the reason in the tip and the italic line as before (as -TheaterCardWhy)."));

	/**
	 * (tc.UI.CardWhy) The arsenal's own numbers, read once from data/campaign/arsenal.json, the file the rules bundle is
	 * built from and the 3D game reads its stage and nations beside: how many factories the province a corps is raised in
	 * must have ('needs'), and a great power's fighter and bomber wing ('air', 'factories'); and the great powers, whose
	 * wings need that industry (the rest build on their own works' timetable). Nothing is known where the file cannot be
	 * read, and every card then says the rules' own sentence.
	 */
	struct FCardWhyBook
	{
		TMap<FString, int32> Needs; // "arm" 2, "mot" 1; "air:ftr" 2, "air:bmr" 3
		TArray<FString> Great;
	};

	const FCardWhyBook& CardWhyBook()
	{
		static FCardWhyBook Book;
		static bool bTried = false;
		if (bTried)
		{
			return Book;
		}
		bTried = true;
		FString Text;
		TSharedPtr<FJsonObject> Root;
		const FString Path = FCampaignMapData::ResolveDataFile(TEXT("arsenal.json"), TEXT("data/campaign"));
		if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
		{
			UE_LOG(LogTheater, Warning, TEXT("Card why: %s could not be read: locked cards say the rules' own sentence"), *Path);
			return Book;
		}
		const TSharedPtr<FJsonObject>* Needs = nullptr;
		if (Root->TryGetObjectField(TEXT("needs"), Needs))
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Each : (*Needs)->Values)
			{
				double Count = 0.0;
				if (Each.Value.IsValid() && Each.Value->TryGetNumber(Count))
				{
					Book.Needs.Add(Each.Key, FMath::RoundToInt32(Count));
				}
			}
		}
		const TSharedPtr<FJsonObject>* Air = nullptr;
		if (Root->TryGetObjectField(TEXT("air"), Air))
		{
			static const TCHAR* const Wings[] = { TEXT("ftr"), TEXT("bmr") };
			for (const TCHAR* Wing : Wings)
			{
				const TSharedPtr<FJsonObject>* Spec = nullptr;
				int32 Factories = 0;
				if ((*Air)->TryGetObjectField(Wing, Spec) && (*Spec)->TryGetNumberField(TEXT("factories"), Factories))
				{
					Book.Needs.Add(FString(TEXT("air:")) + Wing, Factories);
				}
			}
		}
		const TSharedPtr<FJsonObject>* Plans = nullptr;
		if (Root->TryGetObjectField(TEXT("plans"), Plans))
		{
			(*Plans)->TryGetStringArrayField(TEXT("great"), Book.Great);
		}
		return Book;
	}

	/** (tc.UI.CardWhy) "1 factory", "2 factories". */
	FString CardWhyFactories(int32 Count)
	{
		return Count == 1 ? FString(TEXT("1 factory")) : FString::Printf(TEXT("%d factories"), Count);
	}

	/**
	 * (tc.UI.CardWhy) Money short: by how much, and the months of saving at what the treasury gains a month, as the BUILD
	 * board's "the month your savings reach its price" reckons it (the rules' savedBy: what is short over the month's net).
	 */
	FString CardWhySaving(const FTreasury& Treasury, int32 Cost, const FString& Why)
	{
		const int32 Short = Cost - Treasury.Money;
		if (!Treasury.bValid || Short <= 0)
		{
			return Why;
		}
		const int32 Month = Treasury.bBudget ? Treasury.Net : Treasury.Gross;
		const FString ShortWords = FText::AsNumber(Short).ToString();
		if (Month <= 0)
		{
			return FString::Printf(TEXT("Short by %s, and the treasury is not growing."), *ShortWords);
		}
		const int32 Months = (Short + Month - 1) / Month;
		return FString::Printf(TEXT("Short by %s: about %d month%s of saving at +%s a month."), *ShortWords, Months, Months == 1 ? TEXT("") : TEXT("s"), *FText::AsNumber(Month).ToString());
	}
}

bool ACampaignPlayerController::IsCardWhyStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterCardWhy"));
	return bAsked || CVarCardWhy.GetValueOnGameThread() != 0;
}

FString ACampaignPlayerController::CardWhyStamp() const
{
	const FCampaignSession* Session = GetSession();
	if (!Session)
	{
		return FString();
	}
	const FCampaignView& View = Session->GetView();
	return FString::Printf(TEXT("%s|%d|%d|%d|%d|%d"), *View.Human, View.Turn, View.Treasury.Money, View.Going.Num(), View.Treasury.Orders.Num(), View.bHumanUp ? 1 : 0);
}

const FArsenal& ACampaignPlayerController::CardWhyArsenal(int32 Here)
{
	const FString Stamp = CardWhyStamp();
	if (Stamp != CardWhyArsenalStamp || Here != CardWhyArsenalHere)
	{
		CardWhyArsenalStamp = Stamp;
		CardWhyArsenalHere = Here;
		FCampaignSession* Session = GetSession();
		CardWhyStock = Session ? Session->Arsenal(Here) : FArsenal();
	}
	return CardWhyStock;
}

void ACampaignPlayerController::CardWhyTowns()
{
	const FString Stamp = CardWhyStamp();
	if (Stamp == CardWhyTownsStamp)
	{
		return;
	}
	CardWhyTownsStamp = Stamp;
	CardWhyBest = INDEX_NONE;
	CardWhyBestHas = -1;
	CardWhyWorks = INDEX_NONE;
	CardWhyWorksHas = -1;
	CardWhyWorksMonths = 0;
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid())
	{
		return;
	}
	const FCampaignView& View = Session->GetView();
	// His home towns (held, his by right, not a colony), by the factories each has: the map's first-day count and the
	// works built since. Only the order is guessed so: the town named is then asked of the rules themselves.
	struct FCardTown
	{
		int32 Id = INDEX_NONE;
		int32 Guess = 0;
		bool bCapital = false;
	};
	TArray<FCardTown> Towns;
	for (const FCampaignRegion& Region : Map->GetData().Regions)
	{
		const int32 Id = Region.Id;
		if (Region.bColony || !View.RegionHolder.IsValidIndex(Id) || View.RegionHolder[Id] != View.Human
			|| (View.RegionOwner.IsValidIndex(Id) && !View.RegionOwner[Id].IsEmpty() && View.RegionOwner[Id] != View.Human))
		{
			continue;
		}
		FCardTown& Town = Towns.AddDefaulted_GetRef();
		Town.Id = Id;
		Town.Guess = Region.Factories + (View.RegionWorks.IsValidIndex(Id) ? View.RegionWorks[Id].X : 0);
		Town.bCapital = Region.bCapital;
	}
	if (Towns.Num() == 0)
	{
		return;
	}
	Towns.Sort([](const FCardTown& A, const FCardTown& B)
	{
		if (A.Guess != B.Guess)
		{
			return A.Guess > B.Guess;
		}
		if (A.bCapital != B.bCapital)
		{
			return A.bCapital;
		}
		return A.Id < B.Id;
	});
	auto Has = [Session](const FCardTown& Town)
	{
		const int32 Told = Session->Province(Town.Id).Industry;
		return Told >= 0 ? Told : Town.Guess;
	};
	CardWhyBest = Towns[0].Id;
	CardWhyBestHas = Has(Towns[0]);
	// The town that gets there soonest: the one with the most factories whose BUILD board still takes a factory works
	// (its card off the NOT HERE shelf: a city with room for one more, under a smaller power's ceiling). At most eight are asked.
	const int32 Asked = FMath::Min(Towns.Num(), 8);
	for (int32 Index = 0; Index < Asked; ++Index)
	{
		const FBuildBoard Board = Session->BuildBoard(Towns[Index].Id);
		if (!Board.bValid || Board.Region != Towns[Index].Id)
		{
			continue;
		}
		const FBoardCard* Works = Board.Cards.FindByPredicate([](const FBoardCard& Card) { return Card.Key == TEXT("work:factory") && Card.Shelf != TEXT("not"); });
		if (Works)
		{
			CardWhyWorks = Towns[Index].Id;
			CardWhyWorksHas = Index == 0 ? CardWhyBestHas : Has(Towns[Index]);
			CardWhyWorksMonths = Works->Months;
			break;
		}
	}
}

FCardFix ACampaignPlayerController::CardFixFor(const FString& Key, int32 Here, const FString& Why, bool bPoor, int32 Cost, int32 HereIndustry)
{
	FCardFix Fix;
	Fix.Line = Why;
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid())
	{
		return Fix;
	}
	const FCampaignView& View = Session->GetView();
	if (bPoor)
	{
		Fix.Line = CardWhySaving(View.Treasury, Cost, Why);
		return Fix;
	}
	if (!View.bHumanUp)
	{
		return Fix;
	}
	// The design offices hold it back: the rules' sentence names the technology, and RESEARCH is a press away. (The one
	// place the rules' words are read: the arsenal's gate says it so, and the game is sent no other mark of it.)
	if (Why.StartsWith(TEXT("Needs the technology")))
	{
		Fix.Button = TEXT("OPEN RESEARCH");
		Fix.Go = ECardGo::Research;
		return Fix;
	}
	FString Group, Kind;
	if (!Key.Split(TEXT(":"), &Group, &Kind) || (Group != TEXT("corps") && Group != TEXT("air")))
	{
		return Fix;
	}
	const bool bAir = Group == TEXT("air");
	const FCardWhyBook& Book = CardWhyBook();
	if (bAir && !Book.Great.Contains(View.Human))
	{
		// A smaller power builds aircraft on its own works' timetable, and the rules' sentence says when. Where his foreign
		// office sells older fighters from a great power's stocks (ARMS AND THE BORDER), that is a press away.
		if (Kind == TEXT("ftr") && View.PageIds.Contains(TEXT("abroad")))
		{
			const FOfficePage Abroad = Session->Page(TEXT("abroad"), INDEX_NONE);
			bool bSells = false;
			for (const FPageSection& Section : Abroad.Sections)
			{
				for (const FPageRow& Row : Section.Rows)
				{
					bSells |= Row.Buttons.ContainsByPredicate([](const FPageButton& Button) { return Button.Act.StartsWith(TEXT("surplus:buy:")) && Button.Act.EndsWith(TEXT(":ftr")); });
				}
			}
			if (bSells)
			{
				Fix.Button = TEXT("BUY ABROAD");
				Fix.Go = ECardGo::Abroad;
			}
		}
		return Fix;
	}
	const int32* Needed = Book.Needs.Find(bAir ? Key : Kind);
	const int32 Need = Needed ? *Needed : 0;
	if (Need <= 0 || !Map->GetData().Regions.IsValidIndex(0))
	{
		return Fix;
	}
	const TArray<FCampaignRegion>& Regions = Map->GetData().Regions;
	auto NameOf = [&Regions](int32 Id) { return Regions.IsValidIndex(Id) ? Regions[Id].Name : FString(); };
	CardWhyTowns();
	if (!bAir && Here != INDEX_NONE && HereIndustry >= 0)
	{
		// On a town's TROOPS board: this town's factories against the kind's.
		if (HereIndustry >= Need || !Regions.IsValidIndex(Here))
		{
			return Fix; // (it has them: something else holds it, and the rules' sentence says what)
		}
		Fix.Line = FString::Printf(TEXT("Needs %s here. %s has %d."), *CardWhyFactories(Need), *NameOf(Here), HereIndustry);
		// Another town of his has them: where the rules would raise it (the arsenal's 'at', this town not doing).
		const FArsenalOffer* Offer = CardWhyArsenal(Here).Offers.FindByPredicate([&Key](const FArsenalOffer& Each) { return Each.Key == Key; });
		if (Offer && Offer->At != INDEX_NONE && Offer->At != Here && Regions.IsValidIndex(Offer->At))
		{
			Fix.Button = FString::Printf(TEXT("RAISE IT IN %s"), *NameOf(Offer->At).ToUpper());
			Fix.Go = ECardGo::Troops;
			Fix.Region = Offer->At;
			return Fix;
		}
	}
	else
	{
		// On the arsenal: the whole country's best town against the kind's (a great power's wing, or a corps nowhere to form).
		if (CardWhyBest == INDEX_NONE || CardWhyBestHas >= Need)
		{
			return Fix;
		}
		Fix.Line = FString::Printf(TEXT("Needs a town with %s. Your best, %s, has %d."), *CardWhyFactories(Need), *NameOf(CardWhyBest), CardWhyBestHas);
	}
	// No town has them yet: a factory works where one can still go up, the town with the most factories first.
	if (CardWhyWorks != INDEX_NONE && CardWhyWorksMonths > 0)
	{
		Fix.Button = FString::Printf(TEXT("BUILD A FACTORY WORKS IN %s  \u00B7  %d %s"), *NameOf(CardWhyWorks).ToUpper(), CardWhyWorksMonths, CardWhyWorksMonths == 1 ? TEXT("MONTH") : TEXT("MONTHS"));
		Fix.Go = ECardGo::Build;
		Fix.Region = CardWhyWorks;
	}
	return Fix;
}

FString ACampaignPlayerController::CardFamilyLine(bool bAir, int32 Here)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || !Session->GetView().bHumanUp)
	{
		return FString();
	}
	const FString Human = Session->GetView().Human;
	const FArsenal& Stock = CardWhyArsenal(Here);
	if (!Stock.bValid || !Stock.bBudget)
	{
		return FString();
	}
	const FCardWhyBook& Book = CardWhyBook();
	const FArsenalOffer* Tanks = Stock.Offers.FindByPredicate([](const FArsenalOffer& Each) { return Each.Key == TEXT("corps:arm"); });
	const FArsenalOffer* Fighters = Stock.Offers.FindByPredicate([](const FArsenalOffer& Each) { return Each.Key == TEXT("air:ftr"); });
	const FArsenalOffer* Bombers = Stock.Offers.FindByPredicate([](const FArsenalOffer& Each) { return Each.Key == TEXT("air:bmr"); });
	FString Head;
	int32 Need = 0;
	if (!bAir)
	{
		// Tanks: nowhere at home has the factories (the rules would raise them nowhere).
		const int32* Needed = Book.Needs.Find(TEXT("arm"));
		if (!Tanks || !Needed || Tanks->At != INDEX_NONE)
		{
			return FString();
		}
		Need = *Needed;
		// (The Mac's pictures of 22 December 2026: Sweden's head said "a town with 2 factories" and its tank card "Needs
		// the technology Tank arm": two reasons, and nowhere a word that both hold. Where the design offices hold the card
		// as well, the head names both, the technology first as the card does, so the card's line is the head's first
		// step. The technology's name is read from the rules' own sentence, as CardFixFor reads it.)
		FString TechHeld;
		const FString TechWords(TEXT("Needs the technology "));
		if (Tanks->Why.StartsWith(TechWords))
		{
			TechHeld = Tanks->Why.RightChop(TechWords.Len());
			int32 TechStop = TechHeld.Find(TEXT(". Open Research"));
			if (TechStop == INDEX_NONE)
			{
				TechStop = TechHeld.Find(TEXT("."));
			}
			TechHeld = (TechStop == INDEX_NONE ? TechHeld : TechHeld.Left(TechStop)).TrimStartAndEnd();
		}
		Head = TechHeld.IsEmpty() ? FString::Printf(TEXT("Tanks need a town with %s."), *CardWhyFactories(Need))
			: FString::Printf(TEXT("Tanks need the technology %s and a town with %s."), *TechHeld, *CardWhyFactories(Need));
	}
	else
	{
		// Aircraft: neither wing can be ordered, and not for the money.
		if (!Fighters || !Bombers || Fighters->Why.IsEmpty() || Bombers->Why.IsEmpty() || Fighters->bPoor || Bombers->bPoor)
		{
			return FString();
		}
		if (!Book.Great.Contains(Human))
		{
			// (a smaller power: its works' timetable, in the rules' own sentence, said once)
			return Fighters->Why == Bombers->Why ? Fighters->Why : FString::Printf(TEXT("%s %s"), *Fighters->Why, *Bombers->Why);
		}
		const int32* NeedFighters = Book.Needs.Find(TEXT("air:ftr"));
		const int32* NeedBombers = Book.Needs.Find(TEXT("air:bmr"));
		CardWhyTowns();
		if (!NeedFighters || !NeedBombers || CardWhyBestHas >= *NeedFighters)
		{
			return FString(); // (the industry is there: the cards say what else holds them)
		}
		Need = *NeedFighters;
		Head = FString::Printf(TEXT("Fighters need a town with %s, bombers %d."), *CardWhyFactories(Need), *NeedBombers);
	}
	CardWhyTowns();
	const TArray<FCampaignRegion>& Regions = Map->GetData().Regions;
	if (!Regions.IsValidIndex(CardWhyBest))
	{
		return Head;
	}
	const FString Works = Regions.IsValidIndex(CardWhyWorks) ? Regions[CardWhyWorks].Name : FString();
	const FString Way = Works.IsEmpty() ? FString(TEXT("."))
		: CardWhyWorks == CardWhyBest ? FString(TEXT(": build a factory works there."))
		: FString::Printf(TEXT(": build a factory works in %s."), *Works);
	if (CardWhyBestHas <= 0)
	{
		return Works.IsEmpty() ? FString::Printf(TEXT("%s None of your towns has a factory."), *Head)
			: FString::Printf(TEXT("%s None of your towns has a factory: build a factory works in %s."), *Head, *Works);
	}
	return FString::Printf(TEXT("%s Your best is %s with %d%s"), *Head, *Regions[CardWhyBest].Name, CardWhyBestHas, *Way);
}

void ACampaignPlayerController::GoCardFix(const FCardFix& Fix)
{
	switch (Fix.Go)
	{
	case ECardGo::Troops:
		OpenTroopsBoard(Fix.Region);
		break;
	case ECardGo::Build:
		OpenBuildBoard(Fix.Region);
		CardWhyLit = Fix.Region; // (its factory card lit, until another province is picked)
		break;
	case ECardGo::Research:
		OpenResearch();
		break;
	case ECardGo::Abroad:
		OpenPage(TEXT("abroad"));
		break;
	default:
		break;
	}
}

void ACampaignPlayerController::OpenTroopsBoard(int32 RegionId)
{
	FCampaignSession* Session = GetSession();
	if (!Session || RegionId == INDEX_NONE || IsPageBarred() || Session->GetView().Human.IsEmpty())
	{
		return;
	}
	ClosePage();
	CloseArsenal();
	CloseDiplomacy();
	CloseResearch();
	CloseGenerals();
	CampaignSounds::Play(this, TEXT("click"), 0.6f);
	ShowProvince(RegionId); // (closes the ledger, picks the town and flies to it)
	SetProvinceTab(1);
}

void ACampaignPlayerController::RaiseSeveral(const FString& Action, int32 Count)
{
	if (Count <= 1)
	{
		ProvinceAction(Action);
		return;
	}
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || Map->GetSelectedRegion() == INDEX_NONE)
	{
		return;
	}
	// The same order Count times, as one press each would give it (the rules take any number of corps at one town in a
	// month: money, men and the town's industry are the only bounds); the first the rules refuse ends it.
	const int32 Where = Map->GetSelectedRegion();
	TArray<FString> Notes;
	FString Refused; // (the rules' own reason for the first they refuse, said as one press would say it)
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FString Note;
		if (!Session->OrderInProvince(Action, Where, Note))
		{
			Refused = Note;
			break;
		}
		Notes.Add(Note);
	}
	RefreshRegionPanel(Where);
	if (Notes.Num() == 0)
	{
		Notify(Refused.IsEmpty() ? FString(TEXT("That cannot be ordered now.")) : Refused, 5.0);
		return;
	}
	CampaignSounds::Play(this, TEXT("stamp"), 0.6f);
	// (the count first; then why the next was refused, in the rules' words, or the last order's own line)
	Notify(Notes.Num() < Count
		? FString::Printf(TEXT("Only %d of %d could be ordered. %s"), Notes.Num(), Count, Refused.IsEmpty() ? *Notes.Last() : *Refused)
		: FString::Printf(TEXT("%d ordered, to form side by side. %s"), Notes.Num(), *Notes.Last()), 7.0);
}

void ACampaignPlayerController::OrderFromArsenalTimes(const FString& Key, int32 Count)
{
	if (Count <= 1)
	{
		OrderFromArsenal(Key);
		return;
	}
	FCampaignSession* Session = GetSession();
	if (!Session || !bArsenalOpen)
	{
		return;
	}
	const FCampaignView& View = Session->GetView();
	const bool bMine = View.RegionHolder.IsValidIndex(SelectedRegion) && View.RegionHolder[SelectedRegion] == View.Human;
	TArray<FString> Names;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FString Name;
		if (!Session->OrderArsenal(Key, bMine ? SelectedRegion : INDEX_NONE, Name))
		{
			break;
		}
		Names.Add(Name);
	}
	if (Names.Num() == 0)
	{
		Notify(TEXT("That could not be ordered."), 4.0);
	}
	else
	{
		Notify(Names.Num() < Count
			? FString::Printf(TEXT("Only %d of %d could be ordered: %s."), Names.Num(), Count, *FString::Join(Names, TEXT(", ")))
			: FString::Printf(TEXT("Ordered, to form side by side: %s."), *FString::Join(Names, TEXT(", "))), 6.0);
		CampaignSounds::Play(this, TEXT("coins"), 0.6f);
		CampaignSounds::PlayLater(this, CampaignSounds::OfOrder(Key, MyCountry()), 0.35f, 0.35f);
	}
	const int32 Revision = Arsenal.Revision + 1;
	Arsenal = Session->Arsenal(bMine ? SelectedRegion : INDEX_NONE);
	Arsenal.Revision = Revision;
	RefreshRegionPanel(SelectedRegion);
}
// ---- (end release 2)

// ---- (release 2, tc.UI.BuildDoor; Brian, 16 December 2026: "i still dont find an easy place to build units?")
namespace
{
	// (Release 2; Brian, 16 December 2026: "i still dont find an easy place to build units? also how do you build tanks
	// and planes?"; shown one BUILD door for troops, planes, ships and buildings in place of TROOPS and BUILD, he answered
	// "yes to all".) One BUILD door on the top bar that opens THE HOME FRONT. -TheaterBuildDoor for a run; the ship list's
	// row "builddoor" sets it. The rules name the board's room only when told so as they load (CampaignSession.cpp), so a
	// change on OPTIONS counts from the next campaign begun or loaded: until then the door opens the arsenal.
	TAutoConsoleVariable<int32> CVarBuildDoor(
		TEXT("tc.UI.BuildDoor"), 0,
		TEXT("1 shows one BUILD door on the top bar in place of TROOPS and BUILD: it and the key 1 open THE HOME FRONT, every town's buildings and every corps, wing and ship on one board, with the arsenal a link on its head (the arsenal where the rules give no board); 0 TROOPS and BUILD as before (as -TheaterBuildDoor). The board's room is named by the rules when a campaign's rules are loaded, so set it before the campaign is begun or loaded."));
}

bool ACampaignPlayerController::IsBuildDoorStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterBuildDoor"));
	return bAsked || CVarBuildDoor.GetValueOnGameThread() != 0;
}

// ---- (release 2, tc.UI.SlimBar; Brian, 16 December 2026: "the UI bars are big and hard to see the map some times")
namespace
{
	// (Release 2; the campaign audit's fix C1.) Five doors in one low row and one MENU for the rest. -TheaterSlimBar for a
	// run; the ship list's row "slimbar" sets it.
	TAutoConsoleVariable<int32> CVarSlimBar(
		TEXT("tc.UI.SlimBar"), 0,
		TEXT("1 shows a slim top bar: BUILD, FORCES, MONEY, RESEARCH and DIPLOMACY in one low row, and one MENU that holds GENERALS, SPIES, HONOURS, GUIDE, OPTIONS and the game's menu; 0 the tall round doors with GUIDE and MENU beside them, as before (as -TheaterSlimBar)."));
}

bool ACampaignPlayerController::IsSlimBarStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterSlimBar"));
	return bAsked || CVarSlimBar.GetValueOnGameThread() != 0;
}

// ---- (release 2, tc.UI.SmallCard; Brian, 16 December 2026: "its still very big and cluttered")
namespace
{
	// (Release 2; the campaign audit's fix C3.) The province picked as a small card, its whole panel on MORE.
	// -TheaterSmallCard for a run; the ship list's row "smallcard" sets it.
	TAutoConsoleVariable<int32> CVarSmallCard(
		TEXT("tc.UI.SmallCard"), 0,
		TEXT("1 shows a small card for the province picked (its name, its town's standing, whose it is, what it pays, who stands there, BUILD and TROOPS), with MORE for the whole panel; 0 the whole panel every time, as before (as -TheaterSmallCard)."));
}

bool ACampaignPlayerController::IsSmallCardStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterSmallCard"));
	return bAsked || CVarSmallCard.GetValueOnGameThread() != 0;
}

int32 ACampaignPlayerController::GetTownStanding(int32 RegionId) const
{
	return IsTownStandingStyle() && TownStandingRows.IsValidIndex(RegionId) && TownStandingRows[RegionId].bKnown ? TownStandingRows[RegionId].Now : 0;
}
// ---- (end release 2)

void ACampaignPlayerController::ToggleSlimMenu()
{
	bSlimMenuOpen = !bSlimMenuOpen;
	CampaignSounds::Play(this, TEXT("click"), 0.6f);
}

// ---- (release 2, tc.UI.MomentBanner)
namespace
{
	// (Release 2, the immersion audit's rank 8; Brian, 16 December 2026: "very choppy, clunky, and hard to navigate and get
	// really immersed in it".) The month's big moments as a slim banner over the map. -TheaterMomentBanner for a run; the
	// ship list's row "momentbanner" sets it.
	TAutoConsoleVariable<int32> CVarMomentBanner(
		TEXT("tc.UI.MomentBanner"), 0,
		TEXT("1 tells the month's big moments (a capital falls, a country enters or leaves the war, a great power falls, a new year) on a slim banner at the top of the map, one at a time and three at most, K for its newsreel or card and G for the place; 0 on the month's card only, as before (as -TheaterMomentBanner)."));
}

bool ACampaignPlayerController::IsMomentBannerStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterMomentBanner"));
	return bAsked || CVarMomentBanner.GetValueOnGameThread() != 0;
}

// ---- (release 2, tc.UI.HoldOrder)
namespace
{
	// (Release 2; Brian, 16 December 2026: "i want the overall campaign game play to be world class and easy, intuitive,
	// and fun. right now its very choppy, clunky"; the plan he answered "yes to all": "'Hold this line' orders that last.
	// Armies you've posted stay posted and stop asking for orders every month".) HOLD THIS LINE on an army's card, beside
	// STAND THIS MONTH. -TheaterHoldOrder for a run; the ship list's row "holdorder" sets it.
	TAutoConsoleVariable<int32> CVarHoldOrder(
		TEXT("tc.UI.HoldOrder"), 0,
		TEXT("1 offers HOLD THIS LINE on an army's card beside STAND THIS MONTH: the army leaves the round of armies in every month until it is given another order, the order is taken back, or an enemy comes next door to a line posted in the rear; 0 STAND THIS MONTH alone, as before (as -TheaterHoldOrder). An order already given can be taken back either way."));
}

bool ACampaignPlayerController::IsHoldOrderStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterHoldOrder"));
	return bAsked || CVarHoldOrder.GetValueOnGameThread() != 0;
}

// ---- (release 2, tc.UI.QuietMonths)
namespace
{
	// (Release 2; the campaign playtest of 24 December 2026, finding 1: "Small countries: years with nothing to decide".
	// Greece, Turkey and Hungary had 196 months with no battle and 53 without any order, and no press ended months until
	// something needed the player.) RUN QUIET MONTHS under END THE MONTH. -TheaterQuietMonths for a run; the ship list's
	// row "quietmonths" sets it.
	TAutoConsoleVariable<int32> CVarQuietMonths(
		TEXT("tc.UI.QuietMonths"), 0,
		TEXT("1 offers RUN QUIET MONTHS under END THE MONTH: it ends the month as ENTER does and, while the rules say nothing needs the player (TC.needsYou), each month after it, twelve at most for a press, and stops on the card of the month in which something needs him; any key or click stops it after the month in hand; 0 END THE MONTH alone, as before (as -TheaterQuietMonths)."));

	/** A run ends at most this many months for one press. (The rules hold the same number, QUIET_MOST in quiet.ts, and say when it is reached: this is the screen's own stop beside theirs.) */
	constexpr int32 QuietRunMost = 12;
	/** The breath between two months of a run, in seconds: the table is seen to move, and a key can be read. */
	constexpr double QuietRunBreath = 0.35;
}

bool ACampaignPlayerController::IsQuietMonthsStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterQuietMonths"));
	return bAsked || CVarQuietMonths.GetValueOnGameThread() != 0;
}

bool ACampaignPlayerController::CanRunQuietMonths() const
{
	const FCampaignSession* QuietWarNow = GetSession();
	return QuietWarNow && QuietWarNow->GetView().bHumanUp && !QuietWarNow->GetView().Human.IsEmpty()
		&& !bWatching && !bMonthTurning && !IsTableBusy() && !IsAnswering() && !Scramble.bVisible && !EndAsk.bVisible;
}

void ACampaignPlayerController::RunQuietMonths()
{
	if (QuietRun.bOn)
	{
		// (The button pressed again while a run is on: the run stops once the month in hand is in.)
		QuietRun.bStopAsked = true;
		return;
	}
	if (!IsQuietMonthsStyle() || !CanRunQuietMonths())
	{
		return;
	}
	FCampaignSession* QuietWarBegun = GetSession();
	if (!QuietWarBegun || !QuietWarBegun->QuietBegin())
	{
		// (rules without the call, or nobody at the controls: nothing is ended, and he is told)
		Notify(TEXT("The quiet months cannot be run in this war. END THE MONTH ends one month at a time."), 6.0);
		return;
	}
	QuietRun = FQuietRun();
	QuietRun.bOn = true;
	QuietRun.Since = FPlatformTime::Seconds();
	bQuietCardOwed = false;
	QuietStopLine.Reset();
	// (The first month is ended at once, as ENTER would end it, but for the question about armies without orders: an
	// army that waits does not hold a run.)
	bQuietPressTaken = false;
	QuietRun.bStepping = true;
	EndMonth();
	QuietRun.bStepping = false;
	// (In a run that takes pictures the month is played inside that call, and the run may already have gone on or
	// stopped: so what is asked is whether the press ended a month, not how the run stands now.)
	if (QuietRun.bOn && !bQuietPressTaken)
	{
		EndQuietRun(TEXT("held")); // (something held the month's end: no month was ended, and nothing is said of a run)
	}
}

bool ACampaignPlayerController::QuietMonthGoesOn()
{
	// (Asked once for each month the run ended: a scramble's later answers come through MonthAnswered again.)
	QuietRun.bSent = false;
	++QuietRun.Months;
	FCampaignSession* QuietWarAsked = GetSession();
	bool bQuietNeeds = true;
	bool bQuietFull = false;
	FString QuietWhy;
	const bool bQuietKnown = QuietWarAsked && QuietWarAsked->NeedsYou(bQuietNeeds, bQuietFull, QuietWhy);
	bool bQuietEnding = false;
	for (const FAnnouncement& QuietTold : Month.Announcements)
	{
		bQuietEnding = bQuietEnding || QuietTold.bEnding; // (a campaign of his own decided: its screen comes before any card)
	}
	const TCHAR* QuietCause = nullptr;
	if (!Month.Fallen.IsEmpty() || QuietRun.bCardCame || bQuietEnding || (bQuietKnown && bQuietNeeds))
	{
		QuietCause = TEXT("need");
	}
	else if (!bQuietKnown)
	{
		QuietCause = TEXT("held"); // (the rules gave no answer: the run stops rather than run on blind)
	}
	else if (QuietRun.bStopAsked)
	{
		QuietCause = TEXT("asked");
	}
	else if (bQuietFull || QuietRun.Months >= QuietRunMost)
	{
		QuietCause = TEXT("most");
	}
	if (QuietCause)
	{
		EndQuietRun(QuietCause);
		return false;
	}
	return true;
}

void ACampaignPlayerController::EndQuietRun(const TCHAR* Cause)
{
	const int32 QuietEnded = QuietRun.Months;
	QuietRun = FQuietRun();
	FString QuietSaid;
	FCampaignSession* QuietWarEnded = GetSession();
	if (QuietWarEnded && QuietWarEnded->QuietEnd(Cause, QuietSaid) && QuietEnded > 0)
	{
		// (the rules have laid the line on the month's card: the card opens by itself this once, and the notice line says it)
		QuietStopLine = QuietSaid;
		bQuietCardOwed = true;
	}
}

void ACampaignPlayerController::TickQuietRun()
{
	if (!QuietRun.bOn)
	{
		return;
	}
	const double QuietNow = FPlatformTime::Seconds();
	// Any key at all, or a button of the mouse, asks the run to stop (not in its first moment: the press that began it).
	if (!QuietRun.bStopAsked && QuietNow - QuietRun.Since > 0.4)
	{
		static TArray<FKey> QuietKeys;
		if (QuietKeys.Num() == 0)
		{
			EKeys::GetAllKeys(QuietKeys);
			QuietKeys.RemoveAll([](const FKey& QuietEach) { return QuietEach.IsAxis1D() || QuietEach.IsAxis2D() || QuietEach.IsAxis3D() || QuietEach.IsGamepadKey() || QuietEach.IsTouch() || QuietEach == EKeys::AnyKey; });
		}
		for (const FKey& QuietKey : QuietKeys)
		{
			if (WasInputKeyJustPressed(QuietKey))
			{
				QuietRun.bStopAsked = true;
				break;
			}
		}
	}
	if (bMonthTurning || QuietRun.bSent || QuietRun.NextAt <= 0.0)
	{
		return; // (a month is being played, or its answer weighed: the run waits for it)
	}
	if (Afterwards.Num() > 0 || IsAnswering())
	{
		return; // (the last month's table and its save are finished first: the rules are asked nothing while they answer)
	}
	if (QuietRun.bStopAsked)
	{
		// (between two months: the run stops here, and the card of the month just closed opens)
		EndQuietRun(TEXT("asked"));
		bMonthCardDue = bQuietCardOwed;
		return;
	}
	if (QuietNow < QuietRun.NextAt)
	{
		return; // (the breath between two months)
	}
	// (A card, a question or a film over the table: the run's press would answer it in his place. The run stops there
	// instead, with the months it has ended, and the screen is his.)
	if (Newsreel.bOn || Announcements.Num() > 0 || IsTableBusy() || Scramble.bVisible || EndAsk.bVisible)
	{
		EndQuietRun(TEXT("held"));
		bQuietCardOwed = false;
		return;
	}
	QuietRun.NextAt = 0.0;
	bQuietPressTaken = false;
	QuietRun.bStepping = true;
	EndMonth();
	QuietRun.bStepping = false;
	if (QuietRun.bOn && !bQuietPressTaken)
	{
		// (the month's end was held all the same: the run stops, and the card of the last month it ended opens)
		EndQuietRun(TEXT("held"));
		bMonthCardDue = bQuietCardOwed;
	}
}

// ---- (release 2, tc.UI.DispatchLog)
namespace
{
	// (Release 2, the campaign audit's feedback find: a notice stands a few seconds at the top of the map and is gone for
	// good; Brian, 16 December 2026: "very choppy, clunky, and hard to navigate".) DISPATCHES, a page of what the notice
	// line has said lately. -TheaterDispatchLog for a run; the ship list's row "dispatchlog" sets it.
	TAutoConsoleVariable<int32> CVarDispatchLog(
		TEXT("tc.UI.DispatchLog"), 0,
		TEXT("1 offers DISPATCHES (J, or in the MENU): the last thirty notices said at the top of the map, newest first under the month each was said in; 0 a notice is gone once it has left the screen, as before (as -TheaterDispatchLog)."));
}

bool ACampaignPlayerController::IsDispatchLogStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterDispatchLog"));
	return bAsked || CVarDispatchLog.GetValueOnGameThread() != 0;
}

// ---- (release 2, tc.UI.GroupOrder)
namespace
{
	// (Release 2; Brian, 16 December 2026: "i want the overall campaign game play to be world class and easy, intuitive,
	// and fun. right now its very choppy, clunky"; the plan he answered "yes to all": "Send several armies together. Pick
	// a few, give one order, and they all march".) Shift and a click takes another army in hand beside the one in hand;
	// one right-click marches them all. -TheaterGroupOrder for a run; the ship list's row "grouporder" sets it.
	TAutoConsoleVariable<int32> CVarGroupOrder(
		TEXT("tc.UI.GroupOrder"), 0,
		TEXT("1 with an army in hand, Shift and a click on another of your armies takes it in hand as well (each wears the ring), and a right-click on ground of yours or a friend's marches them all there, this month or as marches that carry on; an attack is still ordered army by army; 0 one army in hand at a time, as before (as -TheaterGroupOrder)."));
}

bool ACampaignPlayerController::IsGroupOrderStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterGroupOrder"));
	return bAsked || CVarGroupOrder.GetValueOnGameThread() != 0;
}

// ---- (release 2, tc.UI.ResultRibbon)
namespace
{
	// (Release 2; Brian, 16 December 2026: "very choppy, clunky, and hard to navigate and get really immersed in it"; the
	// campaign audit's G5: every attack ended on a card that held the screen until a key put it down, ten times in a great
	// power's month.) After SEND THEM IN the card puts itself down and the result stands as a ribbon at the top of the map.
	// -TheaterResultRibbon for a run; the ship list's row "resultribbon" sets it.
	TAutoConsoleVariable<int32> CVarResultRibbon(
		TEXT("tc.UI.ResultRibbon"), 0,
		TEXT("1 after SEND THEM IN the attack card puts itself down and the battle's result stands as a ribbon at the top of the map (who won, where, the losses): K opens the whole card again, Enter, Esc or Space put the ribbon away, clicks go to the map; needs tc.UI.MomentBanner; a battle fought by hand keeps its card; 0 the result stands on the card until CONTINUE, as before (as -TheaterResultRibbon)."));
}

bool ACampaignPlayerController::IsResultRibbonStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterResultRibbon"));
	return bAsked || CVarResultRibbon.GetValueOnGameThread() != 0;
}

// ---- (release 2, tc.UI.OptionShelves)
namespace
{
	// (Release 2; Brian, 16 December 2026, of the campaign's screens: "its still very big and cluttered"; the Mac's pictures
	// of 22 December 2026: OPTIONS inside a war showed 8 rows and a plate reading "158 MORE", one list with no
	// headings.) The OPTIONS page's rows on shelves by subject, one shelf open at a time (CampaignOptionShelves.h).
	// -TheaterOptionShelves for a run; the ship list's row "optionshelves" sets it.
	TAutoConsoleVariable<int32> CVarOptionShelves(
		TEXT("tc.UI.OptionShelves"), 0,
		TEXT("1 sorts the OPTIONS page's rows onto shelves by subject (THIS WAR, THE SCREEN, ARMIES, THE SEA, THE SECRET WAR and the rest): the shelves stand as bars under the page's opening line, one of them open, and only its rows are listed; 0 every row in one long list, as before (as -TheaterOptionShelves)."));
}

bool ACampaignPlayerController::IsOptionShelvesStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterOptionShelves"));
	return bAsked || CVarOptionShelves.GetValueOnGameThread() != 0;
}
// ---- (end release 2)

// ---- (release 2, tc.UI.OptionBrief)
namespace
{
	// (Release 2; Brian, 16 December 2026, of the campaign's screens: "its still very big and cluttered"; the Mac's pictures
	// of 23 December 2026: under a heading the OPTIONS page showed four switch cards, each ten to thirteen lines of small
	// type, and a plate "8 MORE" for a shelf of twelve.) Under the headings a switch's card says its name and one line,
	// the beginning of its words; the words in full are its tip. -TheaterOptionBrief for a run; the ship list's row
	// "optionbrief" sets it. It shows only where the headings do (tc.UI.OptionShelves).
	TAutoConsoleVariable<int32> CVarOptionBrief(
		TEXT("tc.UI.OptionBrief"), 0,
		TEXT("1 keeps each switch card on the OPTIONS page's shelves to its name and one line, the beginning of what it does; the whole of it is read by resting the pointer on the card. Only with tc.UI.OptionShelves. 0 shows every card's words in full, as before (as -TheaterOptionBrief)."));
}

bool ACampaignPlayerController::IsOptionBriefStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterOptionBrief"));
	return bAsked || CVarOptionBrief.GetValueOnGameThread() != 0;
}
// ---- (end release 2)

// ---- (release 2, tc.UI.SlimTray)
namespace
{
	// (Release 2; Brian, 16 December 2026: "the UI bars are big and hard to see the map some times", "its still very big
	// and cluttered"; the Mac's pictures of 23 December 2026: a Soviet army of four corps in hand, its card 1,125 by 550
	// of a window 1,441 by 878, over the very map he must right-click on to send it.) His own army's card stands slim:
	// its name, its orders and one line of corps; the division cards come with SHOW DIVISIONS on the card and go with
	// HIDE DIVISIONS, and that choice is kept. -TheaterSlimTray for a run; the ship list's row "slimtray" sets it.
	TAutoConsoleVariable<int32> CVarSlimTray(
		TEXT("tc.UI.SlimTray"), 0,
		TEXT("1 lets the card of his own army in hand stand slim: under its orders one line, SHOW DIVISIONS and a small plate for each corps (its name, divisions, men and mood; lit where it goes with the army; a click takes it along or leaves it), in place of the rows of division cards, so that the map stays in sight. SHOW DIVISIONS opens the cards as before and HIDE DIVISIONS puts them away; the choice is kept in options.json. No order, card or rule is changed. 0: the cards always, as before (as -TheaterSlimTray)."));

	/** A step file's run (-TheaterSteps=<file>): the division cards start shown, for the step files that press their buttons. */
	bool SlimTrayStepRun()
	{
		static const bool bRun = FCString::Strifind(FCommandLine::Get(), TEXT("TheaterSteps=")) != nullptr;
		return bRun;
	}
}

bool ACampaignPlayerController::IsSlimTrayStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterSlimTray"));
	return bAsked || CVarSlimTray.GetValueOnGameThread() != 0;
}

bool ACampaignPlayerController::AreTrayCardsHidden() const
{
	return SlimTrayStepRun() ? bTrayCardsHiddenInRun : bTrayCardsHidden;
}

void ACampaignPlayerController::SetTrayCardsHidden(bool bHide)
{
	if (AreTrayCardsHidden() == bHide)
	{
		return;
	}
	CampaignSounds::Play(this, TEXT("click"), 0.6f);
	if (SlimTrayStepRun())
	{
		bTrayCardsHiddenInRun = bHide; // (a step file's run keeps nothing: the next run starts with the cards shown again)
		return;
	}
	bTrayCardsHidden = bHide;
	SaveOptions();
}
// ---- (end release 2)

void ACampaignPlayerController::OpenBuildDoor()
{
	FCampaignSession* Session = GetSession();
	if (!Session || IsPageBarred() || Session->GetView().Human.IsEmpty())
	{
		return; // (as every door: nobody playing, or the table busy)
	}
	// Never a dead end: where the rules give no board (the room not named, his country fallen, a campaign begun before the
	// switch was set) or it comes back without its board, the arsenal opens instead, so there is always a way to build.
	if (Session->GetView().PageIds.Contains(TEXT("home")))
	{
		OpenPage(TEXT("home"));
		if (bPageOpen && Page.Home.bValid)
		{
			return;
		}
		UE_LOG(LogTheater, Warning, TEXT("Build door: the rules' room \"home\" came back without its board: the arsenal opens instead"));
	}
	else
	{
		UE_LOG(LogTheater, Warning, TEXT("Build door: the rules offer no room \"home\" (tc.UI.BuildDoor set after the campaign was begun or loaded, or no capital to build in): the arsenal opens instead"));
	}
	OpenArsenal();
	if (!bArsenalOpen)
	{
		Notify(TEXT("Nothing can be built or raised now."), 4.0);
	}
}

void ACampaignPlayerController::ToggleBuildDoor()
{
	if (IsHomeFrontOpen())
	{
		ClosePage();
	}
	else if (bArsenalOpen)
	{
		CloseArsenal(); // (the arsenal the door fell back to, or reached from the board's head: the key 1 shuts it, as before)
	}
	else
	{
		OpenBuildDoor();
	}
}

FCardFix ACampaignPlayerController::HomeRaiseFix(const FHomeRaise& Offer)
{
	// The board's RAISE list is the arsenal's own offers with no province in mind (the rules' homeBoard: arsenalOffers(s,
	// -1), works left out), by the same keys ("corps:arm", "air:ftr", "ship:dd"). Whether money alone is in the way is the
	// arsenal's to say: the board sends only its sentence.
	bool bPoor = false;
	if (Page.Home.bValid && Page.Home.bUp)
	{
		const FArsenalOffer* Same = CardWhyArsenal(INDEX_NONE).Offers.FindByPredicate([&Offer](const FArsenalOffer& Each) { return Each.Key == Offer.Key; });
		bPoor = Same && Same->bPoor;
	}
	return CardFixFor(Offer.Key, INDEX_NONE, Offer.Why, bPoor, Offer.Cost, -1);
}

void ACampaignPlayerController::RaiseFromHomeTimes(const FString& Act, int32 Count)
{
	if (Count <= 1)
	{
		PressPage(Act);
		return;
	}
	FCampaignSession* Session = GetSession();
	if (!Session || !bPageOpen || !Page.Home.bValid || Act.IsEmpty())
	{
		return;
	}
	// The board's own order ("home:order:<key>", raised where the rules raise it) Count times, as one press each would give
	// it; the first the rules refuse ends it. The board is read again once, at the end.
	const FString Id = Page.Id;
	TArray<FString> Notes;
	FString Refused;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FString Note;
		if (!Session->Act(Act, PageRegion(Id), Note))
		{
			Refused = Note;
			break;
		}
		Notes.Add(Note);
	}
	CampaignSounds::Play(this, Notes.Num() > 0 ? TEXT("stamp") : TEXT("click"), 0.6f);
	if (Notes.Num() > 0)
	{
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
		RefreshOrders();
		Notify(Notes.Num() < Count
			? FString::Printf(TEXT("Only %d of %d could be ordered. %s"), Notes.Num(), Count, Refused.IsEmpty() ? *Notes.Last() : *Refused)
			: FString::Printf(TEXT("%d ordered, to form side by side. %s"), Notes.Num(), *Notes.Last()), 7.0);
	}
	else
	{
		Notify(Refused.IsEmpty() ? FString(TEXT("That cannot be ordered now.")) : Refused, 5.0);
	}
	const int32 Revision = Page.Revision + 1;
	Page = Session->Page(Id, PageRegion(Id));
	Page.Revision = Revision;
	bPageOpen = Page.bValid;
	LessonPageChanged();
}
// ---- (end release 2)

// ---- (release 2, tc.UI.BuildDoor; Brian, 16 December 2026: "also how do you build tanks and planes?") The lesson on tanks
// and planes for his own country: the arsenal's own answer for each kind, where it would form and what holds it back
// (CardWhyArsenal, CardFixFor and CardFamilyLine, as the locked cards say it), in three lines.

FString ACampaignPlayerController::ArmsHeading() const
{
	const FCampaignSession* Session = GetSession();
	const FCampaignNation* Nation = Session && Map.IsValid() ? Map->GetData().FindNation(Session->GetView().Human) : nullptr;
	return Nation ? TEXT("TANKS AND PLANES FOR ") + WithThe(Nation->Name).ToUpper() : FString(TEXT("TANKS AND PLANES"));
}

FString ACampaignPlayerController::ArmsLesson(bool bWhole)
{
	const FCampaignSession* Session = GetSession();
	if (!IsBuildDoorStyle() || !Session || !Map.IsValid() || Session->GetView().Human.IsEmpty() || !Session->GetView().bHumanUp)
	{
		return FString();
	}
	const FArsenal Stock = CardWhyArsenal(INDEX_NONE); // (a copy: the lines below ask the arsenal again)
	if (!Stock.bValid || !Stock.bBudget)
	{
		return FString(); // (a historical scenario buys neither: its corps and air fleets come by its own dates)
	}
	const FTreasury& Treasury = Session->GetView().Treasury;
	static const TCHAR* const Keys[3] = { TEXT("corps:arm"), TEXT("air:ftr"), TEXT("air:bmr") };
	static const TCHAR* const Names[3] = { TEXT("Tanks"), TEXT("Fighters"), TEXT("Bombers") };
	TArray<FString> Lines;
	FString HeldLast;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const FString Key = Keys[Index];
		const FArsenalOffer* Offer = Stock.Offers.FindByPredicate([&Key](const FArsenalOffer& Each) { return Each.Key == Key; });
		if (!Offer)
		{
			continue;
		}
		if ((Offer->Why.IsEmpty() || Offer->bPoor) && !Offer->Where.IsEmpty())
		{
			// A town of his takes the order: now, or once he has the money. A wing his works do not build is bought abroad.
			const FString When = Offer->bPoor ? FString::Printf(TEXT("once you have %s"), *FText::AsNumber(Offer->Cost).ToString()) : FString(TEXT("now"));
			const FString Months = FString::Printf(TEXT("%d month%s"), Offer->Months, Offer->Months == 1 ? TEXT("") : TEXT("s"));
			const FString Bought(TEXT("Bought from "));
			const int32 Stop = Offer->Note.StartsWith(Bought) ? Offer->Note.Find(TEXT(".")) : INDEX_NONE;
			FString Said = Stop != INDEX_NONE
				? FString::Printf(TEXT("%s: %s will sell them %s, and they reach %s in %s."), Names[Index], *HeadThe(Offer->Note.Mid(Bought.Len(), Stop - Bought.Len())), *When, *Offer->Where, *Months)
				: FString::Printf(TEXT("%s: %s can build them %s, ready in %s."), Names[Index], *Offer->Where, *When, *Months);
			if (bWhole && Offer->bPoor)
			{
				Said += TEXT(" ") + CardWhySaving(Treasury, Offer->Cost, FString());
			}
			Lines.Add(Said);
			continue;
		}
		// Something comes first: a technology, a factory works, or an order abroad.
		const FString Family = Index == 0 ? CardFamilyLine(false, INDEX_NONE) : FString();
		const FCardFix Fix = CardFixFor(Key, INDEX_NONE, Offer->Why, Offer->bPoor, Offer->Cost, -1);
		FString Held = Family.IsEmpty() ? Fix.Line : Family;
		if (Held.IsEmpty())
		{
			continue;
		}
		if (Fix.Go == ECardGo::Research && !Family.IsEmpty())
		{
			Held += TEXT(" RESEARCH on the top bar begins the technology.");
		}
		else if (Fix.Go == ECardGo::Build && Family.IsEmpty() && Map->GetData().Regions.IsValidIndex(Fix.Region))
		{
			Held += FString::Printf(TEXT(" Build a factory works in %s first."), *Map->GetData().Regions[Fix.Region].Name);
		}
		else if (Fix.Go == ECardGo::Abroad)
		{
			Held += TEXT(" Or buy older ones: BUY ABROAD on their card.");
		}
		if (Index == 2 && Held == HeldLast && Lines.Num() > 0)
		{
			Lines.Last() = TEXT("Fighters and bombers: ") + Held; // (one reason for both, said once)
			continue;
		}
		HeldLast = Index == 1 ? Held : FString();
		Lines.Add(Family.IsEmpty() ? FString(Names[Index]) + TEXT(": ") + Held : Held);
	}
	if (Lines.Num() == 0)
	{
		return FString();
	}
	Lines.Add(TEXT("Order them all under BUILD on the top bar, or press 1."));
	return FString::Join(Lines, bWhole ? TEXT("\n") : TEXT(" "));
}

bool ACampaignPlayerController::ShowArmsLesson()
{
	const FString Words = ArmsLesson(false);
	if (Words.IsEmpty())
	{
		return false;
	}
	ArmsNote = FLessonNote();
	ArmsNote.Kind = TEXT("closing"); // (a note with a heading, its sentences and CLOSE, and no deed)
	ArmsNote.Id = TEXT("game:arms");
	ArmsNote.Head = ArmsHeading();
	ArmsNote.Text = Words;
	bArmsNote = true;
	ShowDeskNote(FPlatformTime::Seconds());
	return true;
}

void ACampaignPlayerController::OfferArmsLesson()
{
	// Once for each country he leads, from his second month there, when no other note is on the desk and the map is his.
	const FCampaignSession* Session = GetSession();
	if (bScripted || !Session || !IsBuildDoorStyle() || !bAdviserWanted || bArmsNote || bLessonNote || Lessons.bNote || bLessonLaid || bLessonStampOwed || LessonStampUntil > 0.0
		|| !bOptionsRead || IsLessonQuiet() || !IsMomentBannerFree() || IsAnswering() || GetMomentBanner())
	{
		return;
	}
	const FCampaignView& View = Session->GetView();
	if (View.Human.IsEmpty() || !View.bHumanUp || View.Turn == SeatTurn || View.Turn == ArmsTriedTurn)
	{
		return;
	}
	TArray<FString> Told;
	ArmsTold.ParseIntoArray(Told, TEXT(" "));
	if (Told.Contains(View.Human))
	{
		return;
	}
	ArmsTriedTurn = View.Turn; // (asked once a month at most, where the arsenal has nothing to say)
	const FString Tag = View.Human;
	if (ShowArmsLesson())
	{
		ArmsTold += (ArmsTold.IsEmpty() ? FString() : FString(TEXT(" "))) + Tag;
		SaveOptions();
	}
}
// ---- (end release 2)

int32 ACampaignPlayerController::GetScreenSize()
{
	if (GScreenSize < 0)
	{
		const int32 Asked = ScreenSizeAsked();
		GScreenSize = Asked >= 0 ? Asked : 1; // (MEDIUM as it comes: Brian's ask of 16 December 2026)
	}
	return GScreenSize;
}

void ACampaignPlayerController::SetScreenSize(int32 Size)
{
	GScreenSize = FMath::Clamp(Size, 0, 2);
}

float ACampaignPlayerController::GetScreenSizeScale()
{
	const int32 Size = GetScreenSize();
	return Size == 0 ? 1.0f : Size == 2 ? 2.0f / 3.0f : 0.8f;
}

void ACampaignPlayerController::SetSmallMapFolded(bool bFold)
{
	if (bSmallMapFolded == bFold)
	{
		return;
	}
	CampaignSounds::Play(this, TEXT("click"), 0.6f);
	bSmallMapFolded = bFold;
	RegionPanel.Revision = ++PanelRevision; // (a town's board laid out short of the small map is laid out again for the room it has now)
	SaveOptions();
}

float ACampaignPlayerController::GetViewTurn() const
{
	const ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn());
	if (!Eye)
	{
		return 0.0f;
	}
	// (the yaw runs on past a whole turn as the view is turned round and round: north is its nearest whole turn)
	const float Yaw = Eye->GetYaw();
	return Yaw - 360.0f * FMath::RoundToFloat(Yaw / 360.0f);
}

bool ACampaignPlayerController::IsCompassShown() const
{
	return bCompass && !bWatching && IsMapShown() && FMath::Abs(GetViewTurn()) > 3.0f;
}

void ACampaignPlayerController::TurnToNorth()
{
	ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn());
	if (!Eye)
	{
		return;
	}
	CampaignSounds::Play(this, TEXT("click"), 0.6f);
	// (the nearest whole turn is never more than half a turn away: the short way round; the tilt asked for is kept)
	const float Yaw = Eye->GetYaw();
	Eye->SetHeading(360.0f * FMath::RoundToFloat(Yaw / 360.0f), Eye->GetTilt());
}

void ACampaignPlayerController::FrameTownSoon(int32 RegionId)
{
	if (bScripted || bWatching || RegionId == INDEX_NONE)
	{
		FrameTownFor = INDEX_NONE;
		return;
	}
	FrameTownFor = RegionId;
	FrameTownFrom = FPlatformTime::Seconds() + 0.3; // (the board is laid out, and its place on the screen taken, a frame or two after it opens)
	FrameTownUntil = FPlatformTime::Seconds() + 4.0; // (the flight to the town that opened it comes first)
}

void ACampaignPlayerController::FrameTownTick()
{
	if (FrameTownFor == INDEX_NONE)
	{
		return;
	}
	const FVector CameraSpot = PlayerCameraManager ? PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	const bool bViewStill = FVector::DistSquared(CameraSpot, FrameTownSpot) < 1.0;
	FrameTownSpot = CameraSpot;
	const double Now = FPlatformTime::Seconds();
	// (a turn or a drag of the view, another town, or the month played out: the map stays where the player put it)
	if (!Map.IsValid() || Map->GetSelectedRegion() != FrameTownFor || bScripted || bWatching || bDragging || bTurning || Now > FrameTownUntil)
	{
		FrameTownFor = INDEX_NONE;
		return;
	}
	if (Now < FrameTownFrom || !bViewStill || bLeftHeld || bRightHeld)
	{
		return;
	}
	const int32 Town = FrameTownFor;
	FrameTownFor = INDEX_NONE;
	FrameTownClear(Town);
}

void ACampaignPlayerController::FrameTownClear(int32 RegionId)
{
	// (as FrameReach frames an army's reach, for one town: its board along the foot, its tab, the date card and the corner)
	ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn());
	int32 Width = 0, Height = 0;
	GetViewportSize(Width, Height);
	if (!Eye || !Map.IsValid() || !Map->GetData().Regions.IsValidIndex(RegionId) || Width <= 0 || Height <= 0 || FrameOnScreen.Num() == 0)
	{
		return;
	}
	const FVector2D Screen(Width, Height);
	const double Gap = 0.01 * Screen.Y;
	TArray<FBox2D> Panels;
	for (const FBox2D& Each : FrameOnScreen)
	{
		Panels.Add(FBox2D(Each.Min - FVector2D(Gap, Gap), Each.Max + FVector2D(Gap, Gap)));
	}
	const FVector2D Place = Map->GetData().Regions[RegionId].Center;
	FVector2D Spot;
	if (!ProjectWorldLocationToScreen(Map->MapToWorld(Place.X, Place.Y), Spot) || Spot.X < -Screen.X || Spot.X > 2.0 * Screen.X || Spot.Y < -Screen.Y || Spot.Y > 2.0 * Screen.Y)
	{
		return; // (behind the eye, or round the world's seam: not framed)
	}
	// The town, its pieces over it and its name plate under it: a box round its middle, a tenth of the screen's height each
	// way (in the viewport's own pixels, which are the Mac's fine ones).
	const double Room = 0.1 * Screen.Y;
	const FBox2D Ground(Spot - FVector2D(Room, Room), Spot + FVector2D(Room, Room));
	bool bHidden = Spot.X < 0.0 || Spot.Y < 0.0 || Spot.X > Screen.X || Spot.Y > Screen.Y;
	for (const FBox2D& Panel : Panels)
	{
		bHidden |= Panel.Intersect(Ground);
	}
	if (!bHidden)
	{
		return; // (it stands clear already: the map stays where it is)
	}
	TArray<double> Xs = { 0.0, Screen.X }, Ys = { 0.0, Screen.Y };
	for (const FBox2D& Panel : Panels)
	{
		Xs.AddUnique(FMath::Clamp(Panel.Min.X, 0.0, Screen.X));
		Xs.AddUnique(FMath::Clamp(Panel.Max.X, 0.0, Screen.X));
		Ys.AddUnique(FMath::Clamp(Panel.Min.Y, 0.0, Screen.Y));
		Ys.AddUnique(FMath::Clamp(Panel.Max.Y, 0.0, Screen.Y));
	}
	Xs.Sort();
	Ys.Sort();
	const FVector2D Need = Ground.GetSize(), Middle = Ground.GetCenter();
	auto ShiftInto = [&Need, &Middle](const FBox2D& Open, bool bFits) -> FVector2D
	{
		if (!bFits)
		{
			return Open.GetCenter() - Middle;
		}
		const FVector2D Low = Open.Min + Need * 0.5, High = Open.Max - Need * 0.5;
		return FVector2D(FMath::Clamp(Middle.X, Low.X, High.X), FMath::Clamp(Middle.Y, Low.Y, High.Y)) - Middle;
	};
	FBox2D Best(ForceInit);
	double BestFit = 0.0, BestTravel = 0.0;
	for (int32 Left = 0; Left < Xs.Num(); ++Left)
	{
		for (int32 Right = Left + 1; Right < Xs.Num(); ++Right)
		{
			for (int32 Top = 0; Top < Ys.Num(); ++Top)
			{
				for (int32 Bottom = Top + 1; Bottom < Ys.Num(); ++Bottom)
				{
					const FBox2D Open(FVector2D(Xs[Left], Ys[Top]), FVector2D(Xs[Right], Ys[Bottom]));
					const FVector2D Size = Open.GetSize();
					if (Size.X < Need.X * 0.5 || Size.Y < Need.Y * 0.5)
					{
						continue;
					}
					bool bClear = true;
					for (const FBox2D& Panel : Panels)
					{
						if (Panel.Min.X < Open.Max.X - 0.5 && Panel.Max.X > Open.Min.X + 0.5 && Panel.Min.Y < Open.Max.Y - 0.5 && Panel.Max.Y > Open.Min.Y + 0.5)
						{
							bClear = false;
							break;
						}
					}
					if (!bClear)
					{
						continue;
					}
					const double Fit = FMath::Min(1.0, FMath::Min(Size.X / FMath::Max(Need.X, 1.0), Size.Y / FMath::Max(Need.Y, 1.0)));
					const double Travel = ShiftInto(Open, Fit >= 0.999).Size();
					if (Fit > BestFit + 0.01 || (Fit > BestFit - 0.01 && Travel < BestTravel))
					{
						Best = Open;
						BestFit = Fit;
						BestTravel = Travel;
					}
				}
			}
		}
	}
	if (!Best.bIsValid || BestFit <= 0.0)
	{
		return;
	}
	// (the eye keeps its height: only the table slides under it)
	const FVector2D Shift = ShiftInto(Best, BestFit >= 0.999);
	auto OnTable = [this](const FVector2D& At, FVector& Out) -> bool
	{
		FVector Origin, Direction;
		return DeprojectScreenPositionToWorld(static_cast<float>(At.X), static_cast<float>(At.Y), Origin, Direction) && RayOnTable(Origin, Direction, Out);
	};
	FVector GroundAt, GoalAt;
	if (!OnTable(Middle, GroundAt) || !OnTable(Middle + Shift, GoalAt))
	{
		return;
	}
	const FVector Focus = Eye->GetFocus();
	const FVector Goal = GroundAt - (GoalAt - Focus);
	if (FVector::Dist2D(Goal, Focus) < 1.0)
	{
		return;
	}
	Eye->GoTo(FVector(Goal.X, Goal.Y, 0.0), -1.0f, false);
	// (as FrameReach: the view moved under a pointer that did not)
	float PointerX = 0.0f, PointerY = 0.0f;
	TipHushedAt = GetMousePosition(PointerX, PointerY) ? FVector2D(PointerX, PointerY) : LastMouse;
	bTipHushed = true;
}

namespace
{
	// (Release 2; Brian, 8 December 2026, 22:03Z: "i didnt see any options to further build new buildings in stockholm to
	// increase the monthly income"; 22:23Z, of the mockups: "Build the three boards".) One place each for raising troops,
	// putting up buildings and seeing the money. -TheaterBoards for a run; the ship list's row "boards" sets it.
	TAutoConsoleVariable<int32> CVarBoards(
		TEXT("tc.UI.Boards"), 0,
		TEXT("1 shows the three boards: TROOPS, BUILD and MONEY doors on the top bar, a town's BUILD tab as a board of its buildings and works with what each earns a month and when the savings reach its price, and the ledger as the MONEY board (ways to earn more, what the savings buy); 0 ARSENAL, LEDGER and the BUILD list as before (as -TheaterBoards)."));
}

bool ACampaignPlayerController::IsBoardsStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterBoards"));
	return bAsked || CVarBoards.GetValueOnGameThread() != 0;
}

void ACampaignPlayerController::OpenBuildBoard(int32 RegionId)
{
	FCampaignSession* Session = GetSession();
	if (!Session || IsPageBarred() || Session->GetView().Human.IsEmpty())
	{
		return;
	}
	const int32 Town = RegionId != INDEX_NONE ? RegionId : Session->BuildBoard(INDEX_NONE).Region;
	if (Town == INDEX_NONE)
	{
		Notify(TEXT("There is no town of yours to build in."), 4.0);
		return;
	}
	ClosePage();
	CloseArsenal();
	CloseDiplomacy();
	CloseResearch();
	CloseGenerals();
	CampaignSounds::Play(this, TEXT("click"), 0.6f);
	ShowProvince(Town); // (closes the ledger, picks the town and flies to it)
	SetProvinceTab(2);
}

void ACampaignPlayerController::OrderOnBuildBoard(const FString& Act)
{
	FCampaignSession* Session = GetSession();
	if (!Session || Act.IsEmpty() || SelectedRegion == INDEX_NONE)
	{
		return;
	}
	if (!Act.StartsWith(TEXT("civic:")))
	{
		OrderHere(Act); // (the arsenal's works, in the town picked: the arsenal's own press)
		return;
	}
	FString Note;
	const int32 Where = SelectedRegion;
	if (Session->Act(Act, Where, Note))
	{
		// The builders are seen to start at once, at the town's edge, and heard.
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
		CampaignSounds::Play(this, TEXT("stamp"), 0.6f);
		CampaignSounds::PlayLater(this, TEXT("hammer"), 0.25f, 0.6f);
	}
	RefreshRegionPanel(Where);
	Notify(Note.IsEmpty() ? FString(TEXT("That cannot be built now.")) : Note, 5.0);
}

namespace
{
	// (Release 2; the UI director's seamless plan for Brian's 25 November ask, fix 4: one NEXT.) Tab past the armies
	// goes round the month's list; off until the art director has passed the Mac's stills; -TheaterNextAll for a run.
	TAutoConsoleVariable<int32> CVarNextAll(
		TEXT("tc.UI.NextAll"), 0,
		TEXT("1: once every army has its orders, Tab (NEXT ARMY) goes on round the month's list under END THE MONTH, opening each row's screen once; 0 as before (as -TheaterNextAll)."));
}

bool ACampaignPlayerController::IsNextAllStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterNextAll"));
	return bAsked || CVarNextAll.GetValueOnGameThread() != 0;
}

int32 ACampaignPlayerController::NextToDoIndex() const
{
	const FCampaignSession* Session = GetSession();
	if (!IsNextAllStyle() || !Session || !Session->GetView().bHumanUp || bWatching || Opening.bVisible)
	{
		return INDEX_NONE;
	}
	const TArray<FCampaignView::FToDo>& List = Session->GetView().ToDo;
	for (int32 Index = 0; Index < List.Num(); ++Index)
	{
		if (!List[Index].Screen.IsEmpty() && !ToDoSeen.Contains(List[Index].Screen))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

bool ACampaignPlayerController::StepToDo()
{
	const FCampaignSession* Session = GetSession();
	if (!IsNextAllStyle() || !Session)
	{
		return false;
	}
	const int32 Index = NextToDoIndex();
	if (Index == INDEX_NONE)
	{
		if (ToDoSeen.Num() == 0)
		{
			return false; // (nothing on the list: Tab says what it always said)
		}
		// (round them all: the next Tab begins the list again)
		ToDoSeen.Reset();
		Notify(TEXT("Every army has its orders, and you have been round this month's list. Press Enter to end the month."), 4.0);
		return true;
	}
	// (a row's screen is opened once a round: two rows that open the same screen are one stop)
	ToDoSeen.Add(Session->GetView().ToDo[Index].Screen);
	PressToDo(Index);
	return true;
}

namespace
{
	// (Release 2; Brian, 25 November 2026: "lets make the campaign map and playing of that feel less choppy and hard to
	// manage. I want the UI and user experience to feel seamless and easy to manage the cities, recruitment, ect".) THE
	// HOME FRONT, off until the art director has passed the Mac's stills of it; -TheaterHomeFront turns it on for a run.
	TAutoConsoleVariable<int32> CVarHomeFront(
		TEXT("tc.UI.HomeFront"), 0,
		TEXT("1 shows THE HOME FRONT: a door on the top bar to one board for every town, raising forces and everything on order; 0 the game as before (as -TheaterHomeFront). The door is named by the rules when a campaign's rules are loaded, so set it before the campaign is begun or loaded."));
}

bool ACampaignPlayerController::IsHomeFrontStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterHomeFront"));
	// (release 2, tc.UI.BuildDoor: the one BUILD door opens this board, so the board is on with it; its own HOME FRONT door
	// on the top bar stays away while the BUILD door stands in its place)
	return bAsked || CVarHomeFront.GetValueOnGameThread() != 0 || IsBuildDoorStyle();
}

namespace
{
	// (Release 2; Brian, 25 November 2026: "lets make the campaign map and playing of that feel less choppy".) Screens
	// that ease in and out, off until the art director has passed the Mac's stills of them; -TheaterEase turns it on.
	TAutoConsoleVariable<int32> CVarEase(
		TEXT("tc.UI.Ease"), 0,
		TEXT("1 eases the rooms (the arsenal, the ledger, the generals, research, diplomacy, the guide and every page) in and out over about an eighth of a second, and fades and slides the province panel in; 0 they appear and vanish at once, as before (as -TheaterEase)."));
}

bool ACampaignPlayerController::IsEaseStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterEase"));
	return bAsked || CVarEase.GetValueOnGameThread() != 0;
}

void ACampaignPlayerController::OpenHomeFront()
{
	if (IsHomeFrontStyle())
	{
		OpenPage(TEXT("home"));
	}
}

void ACampaignPlayerController::SetHomeFilter(int32 Filter)
{
	if (bPageOpen && Page.Home.bValid && Filter != HomeFilter)
	{
		CampaignSounds::Play(this, TEXT("click"), 0.5f);
		HomeFilter = FMath::Clamp(Filter, 0, 2);
		HomeUnfolded = INDEX_NONE;
		HomeRows = 40;
		++Page.Revision; // (the board is laid out again as it stands: nothing is asked of the rules)
	}
}

// ---- (release 2, Quick building: the BUILD screen on the board) ----

void ACampaignPlayerController::SetRaiseTab(int32 Tab)
{
	if (IsRaiseScreen() && Tab != RaiseDesk.Tab)
	{
		CampaignSounds::Play(this, TEXT("click"), 0.5f);
		RaiseDesk.Tab = FMath::Clamp(Tab, 0, 2);
		++Page.Revision; // (laid out again as it stands: nothing is asked of the rules)
	}
}

void ACampaignPlayerController::PickRaisePlan(const FString& Plan)
{
	if (IsRaiseScreen())
	{
		CampaignSounds::Play(this, TEXT("click"), 0.5f);
		RaiseDesk.Plan = RaiseDesk.Plan == Plan ? FString() : Plan;
		if (!RaiseDesk.Plan.IsEmpty() && Page.Home.Raising.Forces.Num() > 0)
		{
			RaiseDesk.Unit.Reset(); // (release 2, forces.ts: the panel shows the force that goes with it, and not the unit looked at before)
		}
		++Page.Revision;
	}
}

void ACampaignPlayerController::DraftForce(const FString& Action)
{
	// (Release 2, forces.ts.) One more or one fewer of a unit in the force he is looking at, or another in its place: nothing
	// on the map is another for it, so the units' page alone is read again, as for a city picked.
	FCampaignSession* Session = GetSession();
	if (!Session || !IsRaiseScreen() || Action.IsEmpty() || bPressOut)
	{
		return;
	}
	CampaignSounds::Play(this, TEXT("click"), 0.5f);
	FString Note;
	Session->Act(Action, INDEX_NONE, Note);
	if (!Note.IsEmpty())
	{
		Notify(Note, 8.0);
	}
	Session->RaiseBoard(RaiseDesk.City, Page.Home.Raising);
	++Page.Revision;
}

void ACampaignPlayerController::PickRaiseUnit(const FString& Key)
{
	if (IsRaiseScreen() && Key != RaiseDesk.Unit)
	{
		CampaignSounds::Play(this, TEXT("click"), 0.5f);
		RaiseDesk.Unit = Key;
		++Page.Revision;
	}
}

void ACampaignPlayerController::PickRaiseCity(int32 Region)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !IsRaiseScreen())
	{
		return;
	}
	CampaignSounds::Play(this, TEXT("click"), 0.5f);
	RaiseDesk.City = RaiseDesk.City == Region ? INDEX_NONE : Region;
	Session->RaiseBoard(RaiseDesk.City, Page.Home.Raising); // (each unit's turns and its place, for that city)
	++Page.Revision;
}

void ACampaignPlayerController::OrderRaise(const FString& Key, int32 Count)
{
	if (IsRaiseScreen())
	{
		RaiseDesk.Unit = Key;
		PressPage(FString::Printf(TEXT("raise:order:%d:%d:%s"), FMath::Clamp(Count, 1, 9), RaiseDesk.City, *Key));
	}
}

void ACampaignPlayerController::RingRaise(const FString& Action) const
{
	// What was ordered is heard after the stamp, as in the arsenal after the coins: engines, guns, marching boots, and the
	// hammer for a building. (Ships answer with sounds of their own, row shipanswers: see PressPage.)
	if (!IsRaiseScreen())
	{
		return;
	}
	if (Action.StartsWith(TEXT("raise:factory:")) || Action.StartsWith(TEXT("raise:yard:")) || Action.StartsWith(TEXT("civic:")))
	{
		CampaignSounds::PlayLater(this, TEXT("hammer"), 0.25f, 0.6f);
		return;
	}
	if (Action.StartsWith(TEXT("force:build:")))
	{
		// (release 2, forces.ts: a whole force answers with its first two arms, one after the other)
		const FRaiseForce* const Force = Page.Home.Raising.Forces.FindByPredicate([Plan = Action.Mid(12)](const FRaiseForce& Each) { return Each.Plan == Plan; });
		int32 Heard = 0;
		for (int32 Index = 0; Force && Index < Force->Rows.Num() && Heard < 2; ++Index)
		{
			const TCHAR* const Sound = Force->Rows[Index].Count > 0 ? CampaignSounds::OfUnit(Force->Rows[Index].Id, MyCountry()) : nullptr;
			if (Sound)
			{
				CampaignSounds::PlayLater(this, Sound, 0.35f + 0.9f * Heard++, 0.35f);
			}
		}
		return;
	}
	if (!Action.StartsWith(TEXT("raise:order:")))
	{
		return;
	}
	for (const FRaiseUnit& Unit : Page.Home.Raising.Units)
	{
		if (Action.EndsWith(TEXT(":") + Unit.Key))
		{
			if (const TCHAR* const Sound = CampaignSounds::OfUnit(Unit.Id, MyCountry()))
			{
				CampaignSounds::PlayLater(this, Sound, 0.35f, 0.35f);
			}
			return;
		}
	}
}
// ---- (end release 2)

void ACampaignPlayerController::ShowMoreHomeTowns()
{
	if (bPageOpen && Page.Home.bValid)
	{
		CampaignSounds::Play(this, TEXT("click"), 0.5f);
		HomeRows += 40;
		++Page.Revision;
	}
}

void ACampaignPlayerController::OpenTownFromHome(int32 Region)
{
	if (!bPageOpen || !Page.Home.bValid)
	{
		return;
	}
	if (IsTownCardStyle())
	{
		// (tc.UI.TownCard) The town's card stands on the map: the board is put away, the view goes to the town, and its
		// card is opened.
		ClosePage();
		ShowProvince(Region);
		OpenTownCard();
		TownFromHomeRegion = IsEaseStyle() && IsTownCardOpen() ? Region : INDEX_NONE; // (release 2, tc.UI.Ease: Esc goes back to the board)
		return;
	}
	PressPage(FString::Printf(TEXT("open:town:%d"), Region));
}

void ACampaignPlayerController::UnfoldHomeTown(int32 Region)
{
	if (bPageOpen && Page.Home.bValid)
	{
		CampaignSounds::Play(this, TEXT("click"), 0.5f);
		HomeUnfolded = HomeUnfolded == Region ? INDEX_NONE : Region;
		++Page.Revision;
	}
}

void ACampaignPlayerController::BuildFromHome(int32 Region, const FString& Act)
{
	if (bPageOpen && Page.Home.bValid)
	{
		// (the town keeps its row, now with what is going up and TAKE IT BACK, until the board is put away)
		HomeKept.Add(Region);
		HomeUnfolded = INDEX_NONE;
		PressPage(Act);
	}
}

void ACampaignPlayerController::OpenTownCard()
{
	if (Map.IsValid() && Map->GetSelectedRegion() != INDEX_NONE && Map->GetSelectedRegion() == TownBar.Region && TownBar.Plots.Num() > 0)
	{
		bTownCardOpen = true;
		if (!TownBar.Plots.IsValidIndex(TownBar.Picked))
		{
			// (the first free plot is picked, or the first plot where none is free)
			const int32 Free = TownBar.Plots.IndexOfByPredicate([](const FTownPlot& Plot) { return Plot.Line.IsEmpty(); });
			TownBar.Picked = Free != INDEX_NONE ? Free : 0;
		}
		++TownBar.Revision;
		CampaignSounds::Play(this, TEXT("click"), 0.5f);
	}
}

void ACampaignPlayerController::CloseTownCard()
{
	TownFromHomeRegion = INDEX_NONE; // (release 2, tc.UI.Ease)
	if (bTownCardOpen)
	{
		bTownCardOpen = false;
		++TownBar.Revision;
	}
}

void ACampaignPlayerController::CancelOrder(int32 OrderId)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid())
	{
		return;
	}
	FString Said;
	const bool bTaken = Session->CancelOrder(OrderId, &Said);
	if (Said.IsEmpty())
	{
		Said = bTaken ? TEXT("The order is taken back and the money returned.") : TEXT("An order can only be taken back in the month it was placed.");
	}
	Notify(Said, Said.Len() > 70 ? 7.0 : 4.0);
	RefreshRegionPanel(Map->GetSelectedRegion());
}

namespace
{
	/** Money with its thousands marked off, and a sign in front when asked for. */
	FString Money(int32 Amount, bool bSigned = false)
	{
		const FString Figure = FText::AsNumber(FMath::Abs(Amount)).ToString();
		return Amount < 0 ? TEXT("\u2212") + Figure : (bSigned && Amount > 0 ? TEXT("+") + Figure : Figure);
	}
}

FText ACampaignPlayerController::GetTreasuryText() const
{
	const FCampaignSession* Session = GetSession();
	if (!Session || !Session->GetView().Treasury.bValid)
	{
		return FText::GetEmpty();
	}
	const FTreasury& Treasury = Session->GetView().Treasury;
	FString Line = FString::Printf(TEXT("Treasury %s"), *Money(Treasury.Money));
	if (!Treasury.bBudget)
	{
		Line += FString::Printf(TEXT("   %s a month"), *Money(Treasury.Gross, true));
	}
	if (Treasury.Orders.Num() > 0)
	{
		Line += FString::Printf(TEXT("  \u00B7  %d on order"), Treasury.Orders.Num());
	}
	return FText::FromString(Line);
}

FText ACampaignPlayerController::GetBudgetText() const
{
	const FCampaignSession* Session = GetSession();
	if (!Session || !Session->GetView().Treasury.bValid || !Session->GetView().Treasury.bBudget)
	{
		return FText::GetEmpty();
	}
	const FTreasury& Treasury = Session->GetView().Treasury;
	return FText::FromString(FString::Printf(TEXT("Each month: %s in, %s upkeep, %s left"),
		*Money(Treasury.Gross), *Money(Treasury.Upkeep), *Money(Treasury.Net, true)));
}

bool ACampaignPlayerController::IsInDebt() const
{
	const FCampaignSession* Session = GetSession();
	return Session && Session->GetView().Treasury.bValid && Session->GetView().Treasury.Money < 0;
}

void ACampaignPlayerController::OpenLedger()
{
	EndNewsreel(); // (a screen is never opened over a newsreel: the reel gives way to it)
	FCampaignSession* Session = GetSession();
	if (!Session || IsPageBarred() || Session->GetView().Human.IsEmpty())
	{
		return;
	}
	ClosePage();
	CampaignSounds::Play(this, TEXT("click"), 0.6f);
	CloseArsenal();
	CloseDiplomacy();
	CloseResearch();
	CloseGenerals();
	const int32 Revision = Ledger.Revision + 1;
	Ledger = Session->Ledger();
	Ledger.Revision = Revision;
	bLedgerOpen = Ledger.bValid;
}

FString ACampaignPlayerController::GetLedgerNationTag() const
{
	const FCampaignSession* Session = GetSession();
	return Session ? Session->GetView().Human : FString();
}

void ACampaignPlayerController::CloseLedger()
{
	bLedgerOpen = false;
}

namespace
{
	/** Another page begins at its top; a raid's plan, whose id changes with every group picked on it, keeps its place. */
	EPagePlace PlaceAfter(const FString& Left, const FString& Into)
	{
		const bool bSamePlan = (Left.StartsWith(TEXT("plan:")) && Into.StartsWith(TEXT("plan:"))) || (Left.StartsWith(TEXT("raid:")) && Into.StartsWith(TEXT("raid:")));
		return Left == Into || bSamePlan ? EPagePlace::Keep : EPagePlace::Top;
	}
}

void ACampaignPlayerController::OpenPage(const FString& Id)
{
	FinishPress(); // (tc.Speed.PressAside)
	EndNewsreel(); // (a screen is never opened over a newsreel: the reel gives way to it)
	FCampaignSession* Session = GetSession();
	if (!Session || IsPageBarred() || Session->GetView().Human.IsEmpty())
	{
		return;
	}
	CampaignSounds::Play(this, TEXT("click"), 0.6f);
	if (HeldBackSquadron != INDEX_NONE && Id != HeldBackCard)
	{
		RejoinHeldBack(); // (another card in place of the one the split was made for)
	}
	CloseArsenal();
	CloseLedger();
	CloseDiplomacy();
	CloseResearch();
	CloseGenerals();
	if (Id.StartsWith(TEXT("table:")))
	{
		ClosePage();
		WarTable::Press(this, Id); // (war table hook: the doors to the meeting, to a message and to the book are no pages)
		return;
	}
	RaiseDesk.City = INDEX_NONE; // (release 2, Quick building: the BUILD screen opens with no city picked)
	const int32 Revision = Page.Revision + 1;
	if (Id.StartsWith(TEXT("fleetattack:")))
	{
		Session->TellSeaMode(StopsAtSea()); // (release 2, the row seacommand: whether the card offers COMMAND THE FLEET)
	}
	Page = Session->Page(Id, PageRegion(Id));
	Page.Revision = Revision;
	Page.Place = EPagePlace::Top; // (the same page opened again in the same month stands where it was: KeepPagePlace)
	bPageOpen = Page.bValid;
	PageTrail.Reset(); // (release 2, tc.UI.Ease: a page opened from outside its rooms begins a new way back)
	TownFromHomeRegion = INDEX_NONE;
	if (Id == TEXT("home"))
	{
		RaiseDesk.Tab = 0; // (release 2, Quick building: the units first)
		// (Release 2, THE HOME FRONT) Opened afresh: the towns that can take a building, none unfolded, none kept.
		HomeFilter = 0;
		HomeUnfolded = INDEX_NONE;
		HomeRows = 40;
		++HomeOpenings;
		HomeKept.Reset();
	}
	if (bPageOpen && Id == TEXT("atom"))
	{
		// (Release 2, atom.ts; the UI director's marks.) THE ATOMIC PROJECT opened with a bomb in hand: the chip under END
		// THE MONTH has done its work, and the view is taken again at once so that it goes now, not at the next order.
		FString SeenNote;
		Session->Act(TEXT("atom:seen"), SelectedRegion, SeenNote);
	}
	if (bPageOpen && Id == TEXT("airfield"))
	{
		AdviserSaw(3);
	}
	LessonPageChanged();
}

void ACampaignPlayerController::ClosePage()
{
	FinishPress(); // (tc.Speed.PressAside: a button's answer still to come is laid on the page it was pressed on)
	if (HeldBackSquadron != INDEX_NONE)
	{
		RejoinHeldBack(); // (closed without its order)
	}
	bPageOpen = false;
	PageTrail.Reset(); // (release 2, tc.UI.Ease)
	LessonPageChanged();
}

bool ACampaignPlayerController::StepBackPage()
{
	FinishPress(); // (tc.Speed.PressAside)
	FCampaignSession* Session = GetSession();
	if (!IsEaseStyle() || !Session || !bPageOpen || PageTrail.Num() == 0)
	{
		return false;
	}
	// (Release 2, tc.UI.Ease) Back through the door it came in by: the room it was reached from, read afresh. A room
	// that no longer reads (what it was of has gone) is passed by for the one before it.
	while (PageTrail.Num() > 0)
	{
		const FString Back = PageTrail.Pop();
		FOfficePage Was = Session->Page(Back, PageRegion(Back));
		if (Was.bValid)
		{
			if (HeldBackSquadron != INDEX_NONE && Back != HeldBackCard)
			{
				RejoinHeldBack(); // (as a room's own door does: the split was for the card being left)
			}
			CampaignSounds::Play(this, TEXT("click"), 0.6f);
			Was.Revision = Page.Revision + 1;
			Was.Place = EPagePlace::AsLeft;
			Page = MoveTemp(Was);
			LessonPageChanged();
			return true;
		}
	}
	return false;
}

void ACampaignPlayerController::ReturnToHomeFront()
{
	// (Release 2, tc.UI.Ease) As OpenPage("home"), which begins the board afresh, but kept as he left it.
	const int32 Filter = HomeFilter, Unfolded = HomeUnfolded, Rows = HomeRows, Openings = HomeOpenings, Tab = RaiseDesk.Tab;
	const TSet<int32> Kept = HomeKept;
	OpenPage(TEXT("home"));
	if (bPageOpen && Page.Home.bValid)
	{
		HomeFilter = Filter;
		HomeUnfolded = Unfolded;
		HomeRows = Rows;
		HomeOpenings = Openings; // (the same opening: each list keeps its place)
		HomeKept = Kept;
		RaiseDesk.Tab = Tab;
		++Page.Revision;
	}
}

void ACampaignPlayerController::ShowSeaFight(const FActExtras& Extras, bool bGuns)
{
	if (!Map.IsValid() || !Map->GetData().Seas.IsValidIndex(Extras.SeaFight))
	{
		return;
	}
	if (Extras.Outcome == TEXT("fought"))
	{
		Map->AddSeaBattle(Extras.SeaFight);
		static const TCHAR* Order[] = { TEXT("bb"), TEXT("cv"), TEXT("ca"), TEXT("dd"), TEXT("ss") };
		int32 Shown = 0;
		for (const TCHAR* Class : Order)
		{
			for (const FSinking& Sinking : Extras.Sinkings)
			{
				for (int32 Each = 0; Sinking.Zone >= 0 && Sinking.Class == Class && Each < FMath::Min(Sinking.Count, 2) && Shown < 6; ++Each)
				{
					Map->AddSinking(Sinking.Zone, Sinking.Nation, Sinking.Class, Shown++);
				}
			}
		}
		Remember(Extras.Sinkings); // (Brian's memorial card: the battleships and carriers among them, by name)
		if (bGuns)
		{
			CampaignSounds::Play(this, TEXT("ship_guns"), 0.6f);
			CampaignSounds::PlayLater(this, TEXT("explosion"), 0.9f, 0.4f);
			BattleMusicUntil = FPlatformTime::Seconds() + 10.0;
		}
	}
	if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
	{
		const FVector2D At = Map->GetData().Seas[Extras.SeaFight].Center;
		Eye->GoTo(Map->MapToWorld(At.X, At.Y), FMath::Clamp(Eye->GetZoom(), 0.42f, 0.6f));
	}
}

void ACampaignPlayerController::FinishPress()
{
	if (bPressOut)
	{
		bPressOut = false; // (its Then says so too: here for a press whose war was put away before it was answered)
		if (FCampaignSession* Session = GetSession())
		{
			Session->Deliver(true);
		}
	}
}

void ACampaignPlayerController::PressPage(const FString& Action)
{
	if (bPressOut)
	{
		// (tc.Speed.PressAside) The button before this one is answered first, and its page laid. A button of a page that
		// is gone by then is pressed no more. (Copied first: it may be a word of the page about to be read again.)
		const FString Again = Action, On = Page.Id;
		FinishPress();
		if (bPageOpen && Page.Id == On)
		{
			PressPage(Again);
		}
		return;
	}
	FCampaignSession* Session = GetSession();
	if (!Session || !bPageOpen)
	{
		return;
	}
	if (Action.StartsWith(TEXT("table:")))
	{
		OpenPage(Action); // (war table hook: ASK AN ALLY TO JOIN on a row of the attacks worth making)
		return;
	}
	if (Action.StartsWith(TEXT("goto:")))
	{
		// (Rules 84.3.3) A line of the month card followed by its pin: lesson 6's deed, which only the screen sees.
		if (Page.Month.bValid)
		{
			LessonDeedsOwed.Emplace(TEXT("line"), true);
		}
		// A way from the list of forces to one of them on the table: the view goes there, and it is picked up or opened.
		TArray<FString> Parts;
		Action.ParseIntoArray(Parts, TEXT(":"));
		const int32 Number = Parts.Num() >= 3 ? FCString::Atoi(*Parts[2]) : INDEX_NONE;
		ClosePage();
		if (Parts.Num() >= 3 && Parts[1] == TEXT("alarm"))
		{
			// (Rules 84.2.6; the words of ruling 211, section 2.) SHOW ON MAP on the month card's warning does what a press
			// on the alarm's row does, from its first alarm (the one the warning's help names): the nearest help in hand and
			// the town centred. Without an alarm it shows the place.
			AlarmShown = 0;
			if (GetAlarm())
			{
				PressAlarm();
				return;
			}
			Parts[1] = TEXT("region");
		}
		ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn());
		if (Parts.Num() >= 3 && Parts[1] == TEXT("fleet") && Map.IsValid())
		{
			PickUpFleet(Number);
			const FVector2D At = Map->FleetPlace(Number);
			if (Eye)
			{
				Eye->GoTo(Map->MapToWorld(At.X, At.Y), FMath::Clamp(Eye->GetZoom(), 0.4f, 0.6f), false);
			}
		}
		else if (Parts.Num() >= 3 && Parts[1] == TEXT("sea") && Map.IsValid())
		{
			// (the month's card: news from the sea has its place on the chart)
			if (Eye && Map->GetData().Seas.IsValidIndex(Number))
			{
				const FVector2D At = Map->GetData().Seas[Number].Center;
				Eye->GoTo(Map->MapToWorld(At.X, At.Y), FMath::Clamp(Eye->GetZoom(), 0.4f, 0.6f), false);
			}
		}
		else if (Parts.Num() >= 3 && Map.IsValid() && Map->GetData().Regions.IsValidIndex(Number))
		{
			const FVector2D At = Map->GetData().Regions[Number].Center;
			if (Eye)
			{
				Eye->GoTo(Map->MapToWorld(At.X, At.Y), FMath::Min(Eye->GetZoom(), 0.4f), false);
			}
			PutDownFleet();
			SelectRegion(Number);
			if (Parts[1] == TEXT("field"))
			{
				OpenPage(TEXT("airfield"));
			}
			else if (Parts[1] == TEXT("army") && PickUpArmyIn(Number))
			{
				CampaignSounds::Play(this, TEXT("pickup"), 0.5f);
			}
			else if (Parts[1] == TEXT("attack") && Parts.Num() >= 5 && PickUpArmyIn(Number))
			{
				// (release 2, the campaign's sixth round: a row of MOVE THE ARMY, "goto:attack:<where the army stands>:<the
				// enemy province>:<corps>.<corps>".) The card of that attack with the row's own corps on it: an army he told to
				// hold, and the guard the row leaves behind, are not brought in by the staff.
				const int32 Enemy = FCString::Atoi(*Parts[3]);
				const FReachRegion* There = FindReach(Enemy);
				TArray<FString> Named;
				Parts[4].ParseIntoArray(Named, TEXT("."));
				if (There && There->bAttack && Named.Num() > 0)
				{
					PickedCorps.Reset();
					for (const FString& One : Named)
					{
						PickedCorps.Add(FCString::Atoi(*One));
					}
					OpenFaceOffAside(Enemy, false);
				}
				else
				{
					CampaignSounds::Play(this, TEXT("pickup"), 0.5f); // (no longer in its reach: the army is in hand, and the map shows where it can go)
				}
			}
		}
		return;
	}
	if (Action == TEXT("open:research"))
	{
		// (Release 2, 24 December 2026: advice on a page has a button to the screen it speaks of. These two are screens of
		// their own and no pages: opening one puts the page away.)
		OpenResearch();
		return;
	}
	if (Action == TEXT("open:diplomacy"))
	{
		OpenDiplomacy();
		return;
	}
	if (Action.StartsWith(TEXT("open:")))
	{
		// A door from one room to another: the raid planner from the airfield, and back.
		CampaignSounds::Play(this, TEXT("click"), 0.6f);
		const int32 Opened = Page.Revision + 1;
		const FString Left = Page.Id, Into = Action.Mid(5);
		if (Into.StartsWith(TEXT("fleetattack:")))
		{
			Session->TellSeaMode(StopsAtSea()); // (as in OpenPage)
		}
		Page = Session->Page(Into, PageRegion(Into));
		Page.Revision = Opened;
		Page.Place = PlaceAfter(Left, Into);
		bPageOpen = Page.bValid;
		if (IsEaseStyle() && bPageOpen && Left != Into)
		{
			// (Release 2, tc.UI.Ease) The way back for Esc: a room's own BACK takes the last step off it, any other door adds one.
			if (PageTrail.Num() > 0 && PageTrail.Last() == Into)
			{
				PageTrail.Pop();
				Page.Place = EPagePlace::AsLeft;
			}
			else if (!Left.IsEmpty())
			{
				PageTrail.Add(Left);
				if (PageTrail.Num() > 16)
				{
					PageTrail.RemoveAt(0);
				}
			}
		}
		LessonPageChanged();
		return;
	}
	if (Action.StartsWith(TEXT("fleetcommand:")))
	{
		CommandAttack(Action.Mid(13)); // (release 2, the row seacommand; Campaign/CampaignSeaOffer.cpp)
		return;
	}
	if (const int32 Aside = CVarPressAside.GetValueOnGameThread(); Aside >= 2 || (Aside == 1 && !bScripted))
	{
		// (Release 2, tc.Speed.PressAside.) Measured on the MacBook Air's campaign logs of the night of 24 December 2026: a
		// button's order costs the rules 66 ms on average and 162 at worst, its page read again 50 and 197, all in the frame
		// of the press. Here the rules answer on their own thread (FCampaignSession::ActAside), with what follows below asked
		// ahead there in the same order, and AfterPress lays it. The words of the press are copied: a button may be a word of
		// the page that is about to be read again.
		const FString Pressed = Action, Room = Page.Id;
		Session->Deliver(true); // (an army's order still being answered comes first, and may have a page of its own)
		if (!bPageOpen || Page.Id != Room)
		{
			return;
		}
		bPressOut = true;
		const TWeakObjectPtr<ACampaignPlayerController> Self(this);
		Session->ActAside(Pressed, PageRegion(Room), true,
			[Room, City = RaiseDesk.City, Selected = SelectedRegion, Army = ArmyRegion, Hand = PickedCorps, bPlain = !bByRail && !bBySea,
				Adjective = HandAdjective(), Fleet = FleetInHand](const FCampaignSession::FActAnswer& Answer)
			{
				// (on the rules' thread: what AfterPress will ask, as it asks it)
				FCampaignSession::FHandNext Ask;
				if (Answer.bOk)
				{
					Ask.Region = Army;
					Ask.Ids = Hand;
					Ask.bPlain = bPlain;
					Ask.Adjective = Adjective;
					Ask.Fleet = Army != INDEX_NONE || Fleet == INDEX_NONE ? INDEX_NONE : Answer.Extras.Joined != INDEX_NONE ? Answer.Extras.Joined : Fleet;
					if (Answer.Extras.Shell != INDEX_NONE || Answer.Extras.SeaFight != INDEX_NONE || Answer.Sorties.Num() > 0 || Answer.Open == TEXT("close"))
					{
						return Ask; // (the page is put away: none is read)
					}
					if (!Answer.Open.IsEmpty() && Answer.Open != Room)
					{
						Ask.Rooms.Emplace(Answer.Open, RegionOfPage(Answer.Open, City, Selected, Army));
					}
				}
				Ask.Rooms.Emplace(Room, RegionOfPage(Room, City, Selected, Army));
				return Ask;
			},
			[Self, Pressed](const FCampaignSession::FActAnswer& Answer)
			{
				if (ACampaignPlayerController* Me = Self.Get())
				{
					Me->bPressOut = false;
					Me->AfterPress(Pressed, Answer.bOk, Answer.Note, Answer.Open, Answer.Sorties, Answer.Extras);
				}
			});
		return;
	}
	FString Note, Next;
	TArray<FSortie> Sorties;
	FActExtras Extras;
	const bool bOk = Session->Act(Action, PageRegion(Page.Id), Note, &Sorties, &Next, &Extras);
	AfterPress(Action, bOk, Note, Next, Sorties, Extras);
}

void ACampaignPlayerController::AfterPress(const FString& Action, bool bOk, const FString& Note, const FString& Next, const TArray<FSortie>& Sorties, const FActExtras& Extras)
{
	FCampaignSession* Session = GetSession();
	if (!Session)
	{
		return;
	}
	// (the attack card's order is its own id, or that with ":staff"; the shelling card "shell:F:R" gives "fleetshell:F:R:troops" or ":city")
	if (bOk && HeldBackSquadron != INDEX_NONE && (Action == HeldBackCard || Action == HeldBackCard + TEXT(":staff") || Action.StartsWith(TEXT("fleet") + HeldBackCard + TEXT(":"))))
	{
		// The card's own order went ahead: the split it was made for stands.
		HeldBackSquadron = HeldBackFrom = INDEX_NONE;
		HeldBackCard.Reset();
	}
	if (bOk && Extras.Joined != INDEX_NONE && FleetInHand != INDEX_NONE)
	{
		FleetInHand = Extras.Joined; // the fleet in hand is part of another now: that one is in hand
	}
	CampaignSounds::Play(this, bOk ? TEXT("stamp") : TEXT("click"), 0.6f);
	// (row shipanswers: a ship ordered on the BUILD screen, "raise:order:1:-1:ship:dd", answers after the stamp, as one
	// ordered in the arsenal does after the coins)
	const int32 ShipOrdered = bOk && Action.StartsWith(TEXT("raise:order:")) ? Action.Find(TEXT(":ship:")) : INDEX_NONE;
	if (ShipOrdered != INDEX_NONE)
	{
		CampaignSounds::PlayLater(this, CampaignSounds::OfOrder(Action.Mid(ShipOrdered + 1)), 0.35f, 0.35f);
	}
	if (bOk)
	{
		// Whatever it was may have changed the table: the fog lifted, the world at war.
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
		RefreshOrders();
		RingRaise(Action);
	}
	if (bOk && Action.StartsWith(TEXT("annex:")))
	{
		DropAnsweredBanner();
	}
	if (!Note.IsEmpty())
	{
		Notify(Note, Sorties.Num() > 0 ? 12.0 : 8.0);
	}
	if (bOk && Extras.Shell != INDEX_NONE && Map.IsValid() && Map->GetData().Regions.IsValidIndex(Extras.Shell))
	{
		// The fleet stands in and opens fire: the room is put away, and the shells are seen to fall on the coast.
		Map->AddBattleSmoke(Extras.Shell);
		CampaignSounds::Play(this, TEXT("ship_guns"), 0.6f);
		CampaignSounds::PlayLater(this, TEXT("explosion"), 0.9f, 0.4f);
		BattleMusicUntil = FPlatformTime::Seconds() + 8.0;
		if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
		{
			const FVector2D At = Map->GetData().Regions[Extras.Shell].Center;
			Eye->GoTo(Map->MapToWorld(At.X, At.Y), FMath::Clamp(Eye->GetZoom(), 0.3f, 0.45f));
		}
		ClosePage();
		return;
	}
	if (bOk && Extras.SeaFight != INDEX_NONE && Map.IsValid() && Map->GetData().Seas.IsValidIndex(Extras.SeaFight))
	{
		// (Release 2, fleetattack.ts) A fleet sent straight at the enemy: the room is put away, and where it was fought the
		// guns are seen and heard over the water, with the ships that went down, as in the month's own fights at sea.
		ShowSeaFight(Extras, true);
		ClosePage();
		return;
	}
	if (bOk && Sorties.Num() > 0 && Map.IsValid())
	{
		BattleMusicUntil = FPlatformTime::Seconds() + 13.0;
		// A raid is flown the moment it is ordered: the room is put away, and the player watches every group
		// take off from its own airfield, meet over the target and come home again.
		bool bBombers = false;
		FVector2D Middle = FVector2D::ZeroVector;
		for (const FSortie& Sortie : Sorties)
		{
			Map->FlySortie(Sortie);
			bBombers |= Sortie.bBombers;
			Middle += Map->SortieStart(Sortie);
		}
		Middle = (Middle / Sorties.Num() + Sorties[0].To) * 0.5;
		CampaignSounds::Play(this, CampaignSounds::OfAircraft(bBombers, Sorties[0].Nation, bBombers), 0.45f);
		if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
		{
			// Far enough back to hold the airfields and the target in one look.
			double Spread = 0.0;
			for (const FSortie& Sortie : Sorties)
			{
				Spread = FMath::Max(Spread, FVector2D::Distance(Map->SortieStart(Sortie), Sortie.To));
			}
			Eye->GoTo(Map->MapToWorld(Middle.X, Middle.Y), FMath::Clamp(static_cast<float>(0.3 + Spread / 420.0), 0.4f, 0.85f));
			// (release 2, tc.Map.TrueRaid; a run of pictures or steps only where it asks for it: the runs there are were framed without it)
			FString RunAsked;
			const bool bPictures = FParse::Value(FCommandLine::Get(), TEXT("TheaterShots="), RunAsked, false) || FParse::Value(FCommandLine::Get(), TEXT("TheaterSteps="), RunAsked, false);
			if (bBombers && ACampaignMapActor::TrueRaidAsked() && (!bPictures || FParse::Param(FCommandLine::Get(), TEXT("TheaterRaidLook"))))
			{
				// (a little short of the town, the way they come in, so that the formation is in the picture as its bombs fall)
				const FVector2D Way = (Middle - Sorties[0].To).GetSafeNormal();
				const FVector2D Look = Sorties[0].To + Way * 11.0;
				RaidLook = FRaidLook();
				RaidLook.Stage = 1;
				RaidLook.Since = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) + 1.9;
				RaidLook.Place = Map->MapToWorld(Look.X, Look.Y);
				RaidLook.Zoom = FMath::Min(Eye->GetZoom(), 0.33f);
				RaidLook.Moves = Eye->GetMoves();
			}
		}
		// (Brian, 24 November 2026: a raid "didnt't tell me the results of the battle".) The rules name the raid's report
		// as the page that comes next. It opens once the aircraft have been seen to fly the raid (PlayerTick), half a
		// second after the last of them is home: the flight over the map lasts eleven seconds (CampaignMapActor,
		// FlightLasts). A run of pictures or of steps has it only when it asks for it by name ("-TheaterRaidCard"):
		// the runs there are were timed without it, and a page opening by itself would lie over their pictures.
		FString Asked;
		const bool bRun = FParse::Value(FCommandLine::Get(), TEXT("TheaterShots="), Asked, false) || FParse::Value(FCommandLine::Get(), TEXT("TheaterSteps="), Asked, false);
		if (Next.StartsWith(TEXT("airreport:")) && (!bRun || FParse::Param(FCommandLine::Get(), TEXT("TheaterRaidCard"))))
		{
			RaidCardDue = Next;
			RaidCardAt = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) + 11.5;
			RaidCardTurn = Session->GetView().Turn;
		}
		ClosePage();
		return;
	}
	if (bOk && Next == TEXT("close"))
	{
		// (Version 64) Two corps folded into one: the card is put away, and the army is in hand again as it now is.
		ClosePage();
		if (ArmyRegion != INDEX_NONE)
		{
			PickUpArmyIn(ArmyRegion);
		}
		return;
	}
	if (bOk && !Next.IsEmpty() && Next != Page.Id)
	{
		// The rules say which room comes next: back to the group once it has its orders.
		const int32 Opened = Page.Revision + 1;
		const FOfficePage Then = Session->Page(Next, PageRegion(Next));
		if (Then.bValid)
		{
			const FString Left = Page.Id;
			Page = Then;
			Page.Revision = Opened;
			Page.Place = PlaceAfter(Left, Next);
			return;
		}
	}
	const FString Id = Page.Id;
	const int32 Revision = Page.Revision + 1;
	Page = Session->Page(Id, PageRegion(Id));
	Page.Revision = Revision;
	bPageOpen = Page.bValid;
	LessonPageChanged();
}

void ACampaignPlayerController::GetPageLinks(TArray<FString>& OutIds, TArray<FString>& OutLabels) const
{
	if (const FCampaignSession* Session = GetSession())
	{
		OutIds = Session->GetView().PageIds;
		OutLabels = Session->GetView().PageLabels;
	}
}

void ACampaignPlayerController::OpenGenerals()
{
	EndNewsreel(); // (a screen is never opened over a newsreel: the reel gives way to it)
	FCampaignSession* Session = GetSession();
	if (!Session || IsPageBarred() || Session->GetView().Human.IsEmpty())
	{
		return;
	}
	ClosePage();
	CampaignSounds::Play(this, TEXT("click"), 0.6f);
	CloseArsenal();
	CloseLedger();
	CloseDiplomacy();
	CloseResearch();
	const int32 Revision = Staff.Revision + 1;
	Staff = Session->Generals();
	Staff.Revision = Revision;
	bGeneralsOpen = Staff.bValid;
}

void ACampaignPlayerController::CloseGenerals()
{
	bGeneralsOpen = false;
}

void ACampaignPlayerController::RefreshGenerals(bool bArmiesChanged)
{
	FCampaignSession* Session = GetSession();
	if (!Session)
	{
		return;
	}
	if (bArmiesChanged)
	{
		// The army in hand and the territory panel name their generals: set them out again.
		RefreshOrders();
		RefreshRegionPanel(SelectedRegion);
	}
	const int32 Revision = Staff.Revision + 1;
	Staff = Session->Generals();
	Staff.Revision = Revision;
	bGeneralsOpen = Staff.bValid;
}

void ACampaignPlayerController::AssignGeneral(int32 GeneralId, int32 CorpsId)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !bGeneralsOpen)
	{
		return;
	}
	const bool bOk = Session->AssignGeneral(GeneralId, CorpsId);
	if (bOk)
	{
		CampaignSounds::Play(this, TEXT("stamp"), 0.6f);
	}
	else
	{
		Notify(TEXT("He cannot take that command this month."));
	}
	RefreshGenerals(bOk);
}

void ACampaignPlayerController::PromoteOfficer(int32 CorpsId)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !bGeneralsOpen)
	{
		return;
	}
	FString Name;
	const bool bOk = Session->PromoteOfficer(CorpsId, Name);
	if (bOk)
	{
		CampaignSounds::Play(this, TEXT("stamp"), 0.6f);
		Notify(FString::Printf(TEXT("%s is promoted from the ranks to command the corps."), *Name), 6.0);
	}
	else
	{
		Notify(TEXT("No officer could be promoted there this month."));
	}
	RefreshGenerals(bOk);
}

void ACampaignPlayerController::SackGeneral(int32 GeneralId)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !bGeneralsOpen)
	{
		return;
	}
	if (SackAsked != GeneralId)
	{
		// The first press asks; the second does it.
		SackAsked = GeneralId;
		CampaignSounds::Play(this, TEXT("click"), 0.6f);
		RefreshGenerals(false);
		return;
	}
	SackAsked = INDEX_NONE;
	FString Note;
	const bool bOk = Session->SackGeneral(GeneralId, Note);
	CampaignSounds::Play(this, bOk ? TEXT("stamp") : TEXT("click"), 0.6f);
	if (!Note.IsEmpty())
	{
		Notify(Note, 7.0);
	}
	RefreshGenerals(bOk);
}

void ACampaignPlayerController::ToggleDrafts()
{
	FCampaignSession* Session = GetSession();
	if (!Session || ArmyRegion == INDEX_NONE || PickedCorps.Num() == 0)
	{
		return;
	}
	FString Note;
	const bool bOk = Session->SetDrafts(PickedCorps, Tray.bLean, Note); // (lean now: so take them; taking now: so take none)
	CampaignSounds::Play(this, bOk ? TEXT("stamp") : TEXT("click"), 0.5f);
	RefreshOrders();
	Notify(Note, 6.0);
}

// ---- (Release 2: the battle schools.) The corps card's button, and its press. -----------------------------------------
namespace
{
	/** Sets a corps card's school button from what the rules' view says of the corps (Campaign/BattleSchool decides). */
	void SchoolButtonOnCard(FTrayCard& Card, const FViewCorps& Unit, const FCampaignView& View)
	{
		BattleSchool::FCorpsFacts Facts;
		Facts.bKnown = Unit.bSchoolKnown;
		Facts.bOwn = Unit.Nation == View.Human && Unit.Ally.IsEmpty();
		Facts.bGrand = View.bOpen; // (the rules' own test: the schools are open where the war is open play)
		Facts.bFort = Unit.Kind == TEXT("fort");
		Facts.bHisMonth = View.bHumanUp;
		Facts.bAtSchool = Unit.bSchool;
		Facts.To = std::string(TCHAR_TO_UTF8(*Unit.SchoolTo));
		Facts.Why = std::string(TCHAR_TO_UTF8(*Unit.SchoolWhy));
		const BattleSchool::FButton Button = BattleSchool::ButtonFor(Facts);
		Card.SchoolLabel = FString(UTF8_TO_TCHAR(Button.Label.c_str()));
		Card.SchoolTip = FString(UTF8_TO_TCHAR(Button.Tip.c_str()));
		Card.bSchoolLit = Button.bLit;
		Card.bAtSchool = Button.Face == BattleSchool::EFace::Back;
		if (Card.bAtSchool && Card.bLook && Card.NoOrders.IsEmpty())
		{
			// (a whole army at the schools is only looked at: its tray says why it takes no orders, in the rules' sentence)
			Card.NoOrders = Unit.NoOrders;
		}
		// (Release 2, unitcards.ts: refill from the card.) Only where the rules sent it: the switch on, and his own corps.
		// A corps at full strength shows no button at all; one the rules refuse shows it unlit, with their reason.
		Card.RefillLabel.Reset();
		Card.RefillTip.Reset();
		Card.bRefillLit = false;
		Card.bRefillSent = false;
		if (Unit.bRefillKnown && !Card.bLook && !Unit.RefillWhy.StartsWith(TEXT("It is at full strength")))
		{
			const FString Price = FText::AsNumber(Unit.RefillCost).ToString();
			Card.bRefillSent = Unit.bRefill;
			Card.bRefillLit = Unit.bRefill || Unit.RefillWhy.IsEmpty();
			Card.RefillLabel = Unit.bRefill ? FString(TEXT("TAKE BACK")) : FString::Printf(TEXT("REFILL %s"), *Price);
			Card.RefillTip = Unit.bRefill
				? FString::Printf(TEXT("Its replacements are on their way and reach it whole as your next month opens. Take them back: the %s comes back to the treasury."), *Price)
				: Unit.RefillWhy.IsEmpty()
					? FString::Printf(TEXT("Send it every man it is short of now, for %s: twice what the month's drafts cost, but all at once and over their monthly limit. They reach it as your next month opens, if its supply line is still open; if not, the money comes back. New men thin out what it has learned, as drafts do."), *Price)
					: Unit.RefillWhy;
		}
		// (Release 2, unitcards.ts: retrain a corps.) Only where the rules sent it: the switch on, his own corps of an arm that
		// can be retrained. RETRAIN AS buttons only where one can be ordered now (a quiet month at home), so that a card in the
		// line is not crowded with unlit ones; while it retrains, its line, and CALL BACK in the month it was sent.
		Card.RetrainPicks.Reset();
		Card.RetrainLine.Reset();
		Card.bRetraining = Unit.bRetraining;
		Card.bRetrainBack = false;
		if (Unit.bRetrainKnown && !Card.bLook)
		{
			if (Unit.bRetraining)
			{
				Card.RetrainLine = FString::Printf(TEXT("Retraining as %s: ready %s"), *Unit.RetrainWord, *Unit.RetrainDue);
				Card.bRetrainBack = Unit.bRetrainBack;
				if (Card.NoOrders.IsEmpty())
				{
					Card.NoOrders = Unit.NoOrders;
				}
			}
			else if (Unit.RetrainTo.ContainsByPredicate([](const FCorpsChoice& Arm) { return Arm.bOk; }))
			{
				for (const FCorpsChoice& Arm : Unit.RetrainTo)
				{
					FCardPick& Pick = Card.RetrainPicks.AddDefaulted_GetRef();
					const FString Price = FText::AsNumber(Arm.Cost).ToString();
					Pick.Label = FString::Printf(TEXT("%s %s"), Arm.Card.IsEmpty() ? *Arm.Word.ToUpper() : *Arm.Card, *Price);
					Pick.Action = FString::Printf(TEXT("retrain:%d:%s"), Unit.Id, *Arm.Key);
					Pick.bLit = Arm.bOk;
					Pick.Tip = Arm.bOk
						? FString::Printf(TEXT("Retrain it here as %s, for %s: %d month%s out of the line, taking no orders. It keeps its name, its record and its men, and comes back %s. Driven from home or cut off before then, the retraining is cut short and the money lost. Called back this month, the money comes back."), *Arm.Word, *Price, Arm.Months, Arm.Months == 1 ? TEXT("") : TEXT("s"), *Arm.Grade.ToLower())
						: Arm.Why;
				}
			}
		}
		// (Release 2, unitcards.ts: battle traits.) The specialty it fights with, as a tag; the four to pick from for a veteran of his.
		Card.TraitPicks.Reset();
		Card.TraitTag = Unit.TraitName.ToUpper();
		Card.TraitTip = Unit.TraitText;
		if (!Card.bLook)
		{
			for (const FCorpsChoice& Trade : Unit.Traits)
			{
				FCardPick& Pick = Card.TraitPicks.AddDefaulted_GetRef();
				Pick.Label = Trade.bOn ? FString::Printf(TEXT("\u2713 %s"), *Trade.Card) : Trade.Card;
				Pick.Action = FString::Printf(TEXT("trait:%d:%s"), Unit.Id, *Trade.Key);
				Pick.bLit = Trade.bOk;
				Pick.bOn = Trade.bOn;
				Pick.Tip = Trade.bOn ? FString::Printf(TEXT("%s: %s It can be changed until your month ends."), *Trade.Word, *Trade.Text)
					: Trade.bOk ? FString::Printf(TEXT("%s: %s A corps learns one trade, and keeps it while it stays seasoned."), *Trade.Word, *Trade.Text) : Trade.Why;
			}
		}
		// (Release 2, unitcards.ts: old habits, battle groups.) Only where the rules sent them: the switches on, his own corps.
		Card.HabitLine = Card.bLook ? FString() : Unit.Habit;
		Card.GroupLine.Reset();
		Card.bGroupBack = false;
		Card.GroupBackTip.Reset();
		Card.LendPicks.Reset();
		if (Unit.bGroupKnown && !Card.bLook)
		{
			Card.GroupLine = Unit.Group;
			Card.bGroupBack = Unit.bGroupBack;
			Card.GroupBackTip = Unit.bGroupBack ? FString(TEXT("Call the lent division back to its own corps: the two stand together here.")) : Unit.GroupBackWhy;
			for (const FCorpsChoice& Mate : Unit.LendTo)
			{
				FCardPick& Pick = Card.LendPicks.AddDefaulted_GetRef();
				Pick.Label = Mate.Word.ToUpper();
				Pick.Action = FString::Printf(TEXT("lend:%d:%s"), Unit.Id, *Mate.Key);
				Pick.bLit = true;
				Pick.Tip = FString::Printf(TEXT("Lend one %s division to %s, beside it here. They fight as a battle group, stronger together where both arms help; the division shares its battle group's losses, and comes back with CALL BACK where both stand."), *Mate.Card, *Mate.Word);
			}
		}
	}
}

void ACampaignPlayerController::UnitCardOrder(const FString& Action)
{
	FCampaignSession* Session = GetSession();
	if (!Session || IsAnswering())
	{
		return;
	}
	// (a raise card's VETERANS is given in the town in view; RUSH and REFILL name their order or corps)
	const int32 Region = Map.IsValid() ? Map->GetSelectedRegion() : SelectedRegion;
	FString Note;
	const bool bOk = Session->Act(Action, Action.StartsWith(TEXT("vetraise:")) ? Region : INDEX_NONE, Note);
	CampaignSounds::Play(this, bOk ? TEXT("stamp") : TEXT("click"), 0.6f);
	bool bTakenUp = false;
	if (bOk && Action.StartsWith(TEXT("retrain:back:")))
	{
		// (Release 2, 'Retrain a corps'; the Mac's pictures of 10 December: after CALL BACK the corps came back "staying
		// behind" and the army's GARRISON button went.) Called back, it is ready for orders again: it rejoins the army in
		// hand as a corps back from the battle schools does (Campaign/BattleSchool decides which side of the walls).
		const int32 BackId = FCString::Atoi(*Action.Mid(13));
		if (const FViewCorps* Back = Session->GetView().Corps.FindByPredicate([BackId](const FViewCorps& Each) { return Each.Id == BackId; }))
		{
			BattleSchool::FHandFacts HandBack;
			HandBack.bNoHand = ArmyRegion == INDEX_NONE;
			HandBack.bHandHere = ArmyRegion == Back->Region;
			HandBack.bBackInTown = Back->bInTown;
			for (const int32 HeldId : PickedCorps)
			{
				if (const FViewCorps* Held = Session->GetView().Corps.FindByPredicate([HeldId](const FViewCorps& Each) { return Each.Id == HeldId; }))
				{
					(Held->bInTown ? HandBack.bHandInTown : HandBack.bHandInField) = true;
				}
			}
			const BattleSchool::EBackInHand BackStep = BattleSchool::HandOnBack(HandBack);
			if (BackStep == BattleSchool::EBackInHand::Join)
			{
				PickedCorps.AddUnique(BackId);
			}
			else if (BackStep == BattleSchool::EBackInHand::PickUp)
			{
				const int32 BackRegion = Back->Region;
				ShowWar(Session->GetView(), TArray<FCorpsMove>());
				bTakenUp = PickUpArmyIn(BackRegion); // (it prefers the army in the field, and deals the cards itself)
			}
		}
	}
	if (bOk && !bTakenUp)
	{
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
		RefreshOrders(); // (the cards dealt again: REFILL turns to TAKE BACK, the forming card's months go down)
	}
	RefreshRegionPanel(Region);
	if (!Note.IsEmpty())
	{
		Notify(Note, 7.0);
	}
}

void ACampaignPlayerController::SchoolCorps(int32 CorpsId)
{
	FCampaignSession* Session = GetSession();
	if (!Session || IsAnswering())
	{
		return;
	}
	bool bGo = true;
	bool bBackInTown = false;
	int32 Where = INDEX_NONE;
	{
		// (read before the press: the view is laid afresh once the rules have answered)
		const FViewCorps* Unit = Session->GetView().Corps.FindByPredicate([CorpsId](const FViewCorps& Each) { return Each.Id == CorpsId; });
		if (!Unit || !Unit->bSchoolKnown)
		{
			return;
		}
		bGo = !Unit->bSchool;
		bBackInTown = Unit->bInTown; // (the order moves nobody through a town's walls: it holds after the press)
		Where = Unit->Region;
	}
	TArray<int32> Ids;
	Ids.Add(CorpsId);
	FString Note;
	const bool bOk = Session->SendToSchool(Ids, bGo, Note);
	CampaignSounds::Play(this, bOk ? TEXT("stamp") : TEXT("click"), 0.6f);
	bool bTakenUp = false;
	bool bKeptOut = false;
	if (bOk)
	{
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
		if (bGo)
		{
			PickedCorps.Remove(CorpsId); // (it takes no orders until it is back)
		}
		else
		{
			// Back, and ready for orders. The army in hand stays on one side of the town's walls (the code checker's rule
			// of 17 November; Campaign/BattleSchool decides): it comes along, or the field army is picked up afresh, or a
			// garrison stays out of the field army's hand and its card says why.
			BattleSchool::FHandFacts HandNow;
			HandNow.bNoHand = ArmyRegion == INDEX_NONE;
			HandNow.bHandHere = ArmyRegion == Where;
			HandNow.bBackInTown = bBackInTown;
			for (const int32 PickedId : PickedCorps)
			{
				if (const FViewCorps* InHand = Session->GetView().Corps.FindByPredicate([PickedId](const FViewCorps& Each) { return Each.Id == PickedId; }))
				{
					(InHand->bInTown ? HandNow.bHandInTown : HandNow.bHandInField) = true;
				}
			}
			const BattleSchool::EBackInHand Step = BattleSchool::HandOnBack(HandNow);
			if (Step == BattleSchool::EBackInHand::Join)
			{
				PickedCorps.AddUnique(CorpsId);
			}
			else if (Step == BattleSchool::EBackInHand::PickUp)
			{
				bTakenUp = PickUpArmyIn(Where); // (it prefers the army in the field, and deals the cards itself)
			}
			bKeptOut = Step == BattleSchool::EBackInHand::KeepOut;
		}
	}
	if (!bTakenUp)
	{
		RefreshOrders(); // (the cards dealt again: its button turns over, and a corps at the schools drops out of the hand)
	}
	if (bKeptOut)
	{
		// (the garrison's card is greyed with the rules' reason, 84.2.4: the same words are said with the note)
		if (const FTrayCard* KeptOut = Tray.Cards.FindByPredicate([CorpsId](const FTrayCard& Each) { return Each.CorpsId == CorpsId; }))
		{
			if (!KeptOut->Apart.IsEmpty())
			{
				Note = Note.IsEmpty() ? KeptOut->Apart : Note + TEXT(" ") + KeptOut->Apart;
			}
		}
	}
	RefreshRegionPanel(SelectedRegion);
	if (!Note.IsEmpty())
	{
		Notify(Note, 7.0);
	}
}
// ---- (end of the battle schools)

bool ACampaignPlayerController::HasEvePlan() const
{
	const FCampaignSession* Session = GetSession();
	return Session && Session->GetView().bEvePlan && Session->GetView().bHumanUp && !bWatching && !Opening.bVisible;
}

void ACampaignPlayerController::PlaceByPlan()
{
	FCampaignSession* Session = GetSession();
	if (!Session || !HasEvePlan())
	{
		return;
	}
	PutDownArmy();
	FString Note;
	const bool bOk = Session->PlaceByPlan(Note);
	CampaignSounds::Play(this, bOk ? TEXT("train") : TEXT("click"), 0.6f);
	ShowWar(Session->GetView(), TArray<FCorpsMove>());
	RefreshOrders();
	Notify(Note, 7.0);
}

void ACampaignPlayerController::OpenHeroes()
{
	CloseDocument();
	OpenPage(TEXT("heroes"));
}

void ACampaignPlayerController::RelieveGeneral(int32 GeneralId)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !bGeneralsOpen)
	{
		return;
	}
	const bool bOk = Session->RelieveGeneral(GeneralId);
	if (bOk)
	{
		CampaignSounds::Play(this, TEXT("click"), 0.6f);
	}
	RefreshGenerals(bOk);
}

void ACampaignPlayerController::SpendSkill(int32 GeneralId, const FString& Skill)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !bGeneralsOpen)
	{
		return;
	}
	if (Session->SpendSkill(GeneralId, Skill))
	{
		CampaignSounds::Play(this, TEXT("click"), 0.6f);
	}
	RefreshGenerals(false);
}

void ACampaignPlayerController::OpenResearch()
{
	EndNewsreel(); // (a screen is never opened over a newsreel: the reel gives way to it)
	FCampaignSession* Session = GetSession();
	if (!Session || IsPageBarred() || Session->GetView().Human.IsEmpty())
	{
		return;
	}
	ClosePage();
	CampaignSounds::Play(this, TEXT("click"), 0.6f);
	CloseArsenal();
	CloseLedger();
	CloseDiplomacy();
	CloseGenerals();
	const int32 Revision = Research.Revision + 1;
	Research = Session->Research();
	Research.Revision = Revision;
	bResearchOpen = Research.bValid;
}

void ACampaignPlayerController::CloseResearch()
{
	bResearchOpen = false;
}

void ACampaignPlayerController::SetResearchTeams(const FString& Field, int32 Teams)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !bResearchOpen)
	{
		return;
	}
	if (Session->SetTeams(Field, Teams))
	{
		CampaignSounds::Play(this, TEXT("click"), 0.6f);
	}
	const int32 Revision = Research.Revision + 1;
	Research = Session->Research();
	Research.Revision = Revision;
	bResearchOpen = Research.bValid;
}

void ACampaignPlayerController::StartTech(const FString& Id)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !bResearchOpen)
	{
		return;
	}
	FString Why;
	if (Session->StartTech(Id, Why))
	{
		CampaignSounds::Play(this, TEXT("stamp"), 0.6f);
		if (!Why.IsEmpty())
		{
			Notify(Why, 6.0); // (release 2, labgoals.ts: what the teams do about the goal he set or dropped)
		}
	}
	else if (!Why.IsEmpty())
	{
		Notify(Why, 6.0);
	}
	const int32 Revision = Research.Revision + 1;
	Research = Session->Research();
	Research.Revision = Revision;
	bResearchOpen = Research.bValid;
}

void ACampaignPlayerController::StopTech(const FString& Id)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !bResearchOpen)
	{
		return;
	}
	if (Session->StopTech(Id))
	{
		CampaignSounds::Play(this, TEXT("click"), 0.6f);
	}
	const int32 Revision = Research.Revision + 1;
	Research = Session->Research();
	Research.Revision = Revision;
	bResearchOpen = Research.bValid;
}

const FViewStock* ACampaignPlayerController::GetMen() const
{
	const FCampaignSession* Session = GetSession();
	return Session && Session->GetView().bMen && !Session->GetView().Human.IsEmpty() ? &Session->GetView().Men : nullptr;
}

bool ACampaignPlayerController::IsAutoDig() const
{
	const FCampaignSession* Session = GetSession();
	return Session && Session->GetView().bAutoDig;
}

float ACampaignPlayerController::GetPaper() const
{
	return Map.IsValid() ? Map->GetPaper() : 0.0f;
}

float ACampaignPlayerController::GetMoonlight() const
{
	return Map.IsValid() ? Map->GetMoonlight() : 0.0f;
}

void ACampaignPlayerController::GetMapLetters(TArray<FMapLetter>& Out) const
{
	THEATER_SPEED_SCOPE(GetMapLetters);
	Out.Reset();
	const ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn());
	if (!Map.IsValid() || !GetSession() || !Eye || Opening.bVisible || Newsreel.bOn)
	{
		return;
	}
	// Countries' names are for the view from high up, and fade out on the way down. The seas' are there, faint, at
	// working height and above; just below it they begin to go, and by the close view they are gone (the art
	// director's ruling: close to, one letter of a sea's name was a pale patch on the water beside a ship).
	const float Distance = Eye->GetDistance();
	const float Countries = FMath::GetMappedRangeValueClamped(FVector2f(10500.0f, 12500.0f), FVector2f(0.0f, 0.92f), Distance);
	const float Seas = FMath::GetMappedRangeValueClamped(FVector2f(2100.0f, 4400.0f), FVector2f(0.0f, 0.6f), Distance);
	int32 Width = 0, Height = 0;
	GetViewportSize(Width, Height);
	const TheaterSpeed::FEye OneView(this); // (the view worked out once for every letter: see TheaterSpeed)
	// (every letter of a word, and both its axes, in the one turn of the world its middle is nearest the eye in: a name
	// half a world away was torn between two turns, and one stroke of it lay as a bright line right across the screen)
	FVector WordMiddle = FVector::ZeroVector;
	auto OnScreen = [this, &OneView, &WordMiddle](const FVector2D& MapPoint, double Lift, FVector2D& OutScreen)
	{
		return OneView.ProjectWith(WordMiddle, Map->SurfacePoint(MapPoint.X, MapPoint.Y, Lift), OutScreen);
	};
	const float Provinces = FMath::GetMappedRangeValueClamped(FVector2f(6500.0f, 8500.0f), FVector2f(0.8f, 0.0f), Distance);
	// (release 2, tc.Map.NamesUnder: under an army that has come to stand on it a province's name sinks back, and is there again when it marches)
	TArray<FVector> Armies;
	if (Provinces > 0.01f && ACampaignMapActor::NamesUnderWanted())
	{
		Map->ArmyRounds(Armies);
	}
	for (const ACampaignMapActor::FMapWord& Word : Map->GetMapWords())
	{
		WordMiddle = Map->MapToWorld((Word.From.X + Word.To.X) * 0.5, (Word.From.Y + Word.To.Y) * 0.5);
		if (Word.bRegion)
		{
			// A province's name: one piece of lettering lying on the ground, read from wherever the table is seen.
			FVector2D Screen, East, North;
			if (Provinces <= 0.01f || !OnScreen(Word.From, 0.3, Screen) || Screen.X < -80.0 || Screen.X > Width + 80.0 || Screen.Y < -40.0 || Screen.Y > Height + 40.0
				|| !OnScreen(Word.From + FVector2D(Word.Height, 0.0), 0.3, East) || !OnScreen(Word.From - FVector2D(0.0, Word.Height), 0.3, North))
			{
				continue;
			}
			FMapLetter& Name = Out.AddDefaulted_GetRef();
			Name.Whole = Word.Text;
			Name.At = Screen;
			Name.Along = East - Screen;
			Name.Up = North - Screen;
			if (Name.Along.X < 0.0)
			{
				// (the table has been turned right round: the name is turned with it, so it still reads)
				Name.Along = -Name.Along;
				Name.Up = -Name.Up;
			}
			Name.Alpha = Provinces * (ACampaignMapActor::ArmyOnWord(Armies, Word.From, 0.55 * Word.Height * Word.Text.Len(), Word.Height) ? 0.22f : 1.0f);
			Name.bShadowed = Word.bOverRoofs;
			continue;
		}
		const float Alpha = Word.bSea ? Seas : Countries;
		const int32 Count = Word.Text.Len();
		if (Alpha <= 0.01f || Count == 0)
		{
			continue;
		}
		FVector2D Run = Word.To - Word.From;
		const double Long = Run.Size();
		if (Long < 0.01)
		{
			continue;
		}
		Run /= Long;
		// If the table has been turned so that the word would read backwards, it is lettered the other way round.
		FVector2D First, Last;
		if (!OnScreen(Word.From, 0.3, First) || !OnScreen(Word.To, 0.3, Last))
		{
			continue;
		}
		if (FMath::Max(First.X, Last.X) < -200.0 || FMath::Min(First.X, Last.X) > Width + 200.0 || FMath::Max(First.Y, Last.Y) < -200.0 || FMath::Min(First.Y, Last.Y) > Height + 200.0)
		{
			continue;
		}
		const bool bTurned = Last.X < First.X;
		const FVector2D Start = bTurned ? Word.To : Word.From;
		const FVector2D Way = bTurned ? -Run : Run;
		const FVector2D Top(Way.Y, -Way.X);
		for (int32 K = 0; K < Count; ++K)
		{
			const TCHAR Char = Word.Text[K];
			if (Char == TEXT(' '))
			{
				continue;
			}
			const double T = Count > 1 ? static_cast<double>(K) / (Count - 1) : 0.5;
			// Along a slight arc: the middle of the word stands off the straight line, and each letter leans with it.
			const FVector2D Place = Start + Way * (Long * T) + Top * (Word.Bulge * 4.0 * T * (1.0 - T));
			const double Lean = Word.Bulge * 4.0 * (1.0 - 2.0 * T) / Long;
			const FVector2D Tangent = (Way + Top * Lean).GetSafeNormal();
			const FVector2D Above(Tangent.Y, -Tangent.X);
			FVector2D Screen, ScreenAlong, ScreenUp;
			if (!OnScreen(Place, 0.3, Screen) || !OnScreen(Place + Tangent * Word.Height, 0.3, ScreenAlong) || !OnScreen(Place + Above * Word.Height, 0.3, ScreenUp))
			{
				continue;
			}
			FMapLetter& Letter = Out.AddDefaulted_GetRef();
			Letter.Char = Char;
			Letter.At = Screen;
			Letter.Along = ScreenAlong - Screen;
			Letter.Up = ScreenUp - Screen;
			Letter.Alpha = Alpha;
			Letter.bSea = Word.bSea;
			if (Word.bSea && Map->ChartLevelOf(Word.Sea) < 2)
			{
				Letter.bInk = true;
				Letter.Alpha = FMath::Min(Alpha * 1.5f, 0.92f);
			}
		}
	}
}

void ACampaignPlayerController::GetColoursOnScreen(TArray<FBox2D>& Out) const
{
	THEATER_SPEED_SCOPE(GetColoursOnScreen);
	Out.Reset();
	if (!Map.IsValid() || !PlayerCameraManager || Opening.bVisible || Newsreel.bOn)
	{
		return;
	}
	const TheaterSpeed::FEye OneView(this); // (the view worked out once for every point: see TheaterSpeed)
	int32 Width = 0, Height = 0;
	GetViewportSize(Width, Height);
	const FVector Up = PlayerCameraManager->GetCameraRotation().Quaternion().GetUpVector();
	for (const TObjectPtr<AArmyPiece>& Piece : Map->GetPieces())
	{
		FVector Middle;
		double Radius = 0.0;
		FVector2D At, Top;
		if (Piece && Piece->GetColours(Middle, Radius) && OneView.Project(Middle, At) && OneView.ProjectWith(Middle, Middle + Up * Radius, Top)
			&& At.X > -60.0 && At.X < Width + 60.0 && At.Y > -60.0 && At.Y < Height + 60.0)
		{
			// (the cloth, and the strength plate that hangs under it)
			const double Half = FMath::Clamp(FVector2D::Distance(At, Top) * 0.8, 6.0, 90.0);
			Out.Add(FBox2D(At - FVector2D(Half, Half * 0.75), At + FVector2D(Half, Half * 1.35)));
		}
	}
}

void ACampaignPlayerController::GetTownPlates(TArray<FTownPlate>& Out) const
{
	THEATER_SPEED_SCOPE(GetTownPlates);
	Out.Reset();
	const FCampaignSession* Session = GetSession();
	const ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn());
	if (!Map.IsValid() || !Session || !Eye || !PlayerCameraManager || Opening.bVisible || Newsreel.bOn)
	{
		return;
	}
	const TheaterSpeed::FEye OneView(this); // (the view worked out once for every point: see TheaterSpeed)
	// Capitals from any distance, towns from the middle distance, every place worth having closer in, and what
	// each place is worth only close up: the table is never papered over with plates.
	const float Distance = Eye->GetDistance();
	const int32 State = Distance > 12500.0f ? 0 : (Distance > 5500.0f ? 1 : 2);
	const bool bWorth = Distance <= 4200.0f;
	FVector Toward = -PlayerCameraManager->GetCameraRotation().Vector();
	Toward.Z = 0.0;
	Toward = Toward.GetSafeNormal();
	int32 Width = 0, Height = 0;
	GetViewportSize(Width, Height);
	const FCampaignView& View = Session->GetView();
	const FCampaignMapData& Data = Map->GetData();
	// (Release 2, the art director's read of run 2, 22 November: mend 5. At 0.8 New York wore three marks and still went
	// with the thinned names.) A town with something on order, works going up or damage keeps its name, and so its dots,
	// from any height: only a town with nothing of that to say is thinned out with the rest.
	TSet<int32, DefaultKeyFuncs<int32>, TInlineSetAllocator<64>> FarKept; // (on the stack: this runs every frame)
	if (State < 2)
	{
		for (const FCityGlance& Marked : View.Glance)
		{
			if (!Marked.OrderFigure.IsEmpty() || !Marked.UpFigure.IsEmpty() || !Marked.DamageFigure.IsEmpty())
			{
				FarKept.Add(Marked.Region);
			}
		}
		// (Release 2, the art director's read of run 4, 22 November: "At 0.9 the picked town loses its name (Pittsburgh is
		// ringed but unnamed).") The town the player has picked keeps its name from any height as a town with marks does,
		// on the same plate as theirs, and so its dots.
		if (SelectedRegion != INDEX_NONE)
		{
			FarKept.Add(SelectedRegion);
		}
	}
	// ---- (release 2, tc.Map.TownStanding; Brian, 16 December 2026: "its hard to see the size or value of a city")
	// Every plate wears its town's standing tag; and from far off a town of standing 5 or more whose name is not shown at
	// this height keeps its tag alone, so that the whole map reads as where the value is. Those are gathered here (on the
	// stack: this runs every frame), and at most the 40 highest on the screen handed over, after the name plates.
	const bool bStanding = IsTownStandingStyle() && TownStandingRows.Num() > 0;
	// (release 2, tc.Map.FactorySign; Brian, 24 December 2026: a town of two factories or more keeps its sign where its
	// name is hidden too, from the middle distance a town of one as well; they go before others of the same standing)
	const bool bFactorySigns = IsFactorySignStyle() && TownStandingRows.Num() > 0;
	const int32 FewestShown = State == 0 ? 2 : 1;
	auto BareLevel = [this, bStanding, bFactorySigns, FewestShown](int32 RegionId) -> int32 // (0: nothing of the town is shown without its name)
	{
		const FTownStandingRow& Row = TownStandingRows[RegionId];
		const int32 Tagged = bStanding && Row.Now >= TheaterTownStanding::BareFrom ? Row.Now : 0;
		const int32 Signed = bFactorySigns && Row.bKnown && Row.Factories >= FewestShown ? (Row.Factories == 1 ? 1 : FMath::Min(4 + Row.Factories, 9)) : 0;
		return FMath::Clamp(FMath::Max(Tagged, Signed), 0, 9);
	};
	TArray<TPair<const ACampaignMapActor::FPlateSpot*, FVector2D>, TInlineAllocator<160>> BareTags;
	// ---- (end release 2)
	for (const ACampaignMapActor::FPlateSpot& Spot : Map->GetPlateSpots())
	{
		// ---- (release 2, exile.ts; the Mac's pictures of 24 December 2026: Holland fought on from Batavia and Batavia wore
		// no capital's mark) A government that has sailed to its colonies: the town it sits in wears the capital's star and
		// plate and is named from any height as a capital is, and the capital it left wears neither while it is away. The
		// towns' own models are as the map's file has them.
		bool bSeatHere = false, bSeatGone = false;
		for (const FIntPoint& Moved : View.SeatsMoved)
		{
			bSeatGone = bSeatGone || Moved.X == Spot.Region;
			bSeatHere = bSeatHere || Moved.Y == Spot.Region;
		}
		// ---- (end release 2)
		if (Spot.Tier > State && !bSeatHere && !FarKept.Contains(Spot.Region))
		{
			// ---- (release 2, tc.Map.TownStanding)
			FVector2D BareAt;
			if ((bStanding || bFactorySigns) && TownStandingRows.IsValidIndex(Spot.Region) && BareLevel(Spot.Region) > 0
				&& OneView.Project(Spot.World + Toward * Spot.Reach, BareAt)
				&& BareAt.X > -40.0 && BareAt.X < Width + 40.0 && BareAt.Y > -20.0 && BareAt.Y < Height + 20.0)
			{
				BareTags.Add(TPair<const ACampaignMapActor::FPlateSpot*, FVector2D>(&Spot, BareAt));
			}
			// ---- (end release 2)
			continue;
		}
		FVector2D Screen;
		if (!OneView.Project(Spot.World + Toward * Spot.Reach, Screen)
			|| Screen.X < -120.0 || Screen.X > Width + 120.0 || Screen.Y < -20.0 || Screen.Y > Height + 20.0)
		{
			continue;
		}
		FTownPlate& Plate = Out.AddDefaulted_GetRef();
		Plate.At = Screen;
		Plate.Name = Spot.Name;
		Plate.Line = bWorth && Map->IsWealthShown() ? Spot.Line : FString(); // (what a place pays is on the pointer's tip, and on its plate only in the wealth view)
		Plate.bCapital = (Spot.Tier == 0 && !bSeatGone) || bSeatHere; // (release 2, exile.ts: the mark is the seat of government's)
		Plate.bFar = State == 0;
		Plate.Rank = Spot.Rank + (bSeatHere && Spot.Tier != 0 ? 1000 : 0); // (a seat of government ranks as a capital among the plates)
		Plate.Region = Spot.Region;
		const FString Holder = View.RegionHolder.IsValidIndex(Spot.Region) ? View.RegionHolder[Spot.Region] : (Data.Regions.IsValidIndex(Spot.Region) ? Data.Regions[Spot.Region].Owner : FString());
		if (const FCampaignNation* Nation = Data.FindNation(Holder))
		{
			Plate.Colour = FLinearColor(Nation->Color);
		}
		if (bStanding)
		{
			PutTownStanding(Plate); // (release 2, tc.Map.TownStanding: the tag at the plate's left end)
		}
		if (bFactorySigns)
		{
			PutFactorySign(Plate, Holder, View); // (release 2, tc.Map.FactorySign: the sign at its right end)
		}
	}
	// (The same read of run 4.) The plates are laid down in this order and a plate that would overlap one already down is
	// left out, so the picked town's goes first: where it and a neighbour's would overlap, it is the neighbour's that goes.
	const int32 Picked = SelectedRegion;
	Out.Sort([Picked](const FTownPlate& A, const FTownPlate& B)
	{
		if ((A.Region == Picked) != (B.Region == Picked))
		{
			return A.Region == Picked;
		}
		return A.Rank > B.Rank;
	});
	// ---- (release 2, tc.Map.TownStanding; Brian, 16 December 2026: "its hard to see the size or value of a city")
	// The bare tags, after the name plates so that a name always wins the room: the highest standings first, at most 40
	// (where more stand on the screen, those of the lowest standing taken are the ones left out, in the map's own order).
	if (BareTags.Num() > 0)
	{
		int32 Room[10] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
		for (const TPair<const ACampaignMapActor::FPlateSpot*, FVector2D>& Bare : BareTags)
		{
			++Room[BareLevel(Bare.Key->Region)];
		}
		int32 Left = TheaterTownStanding::BareMost;
		for (int32 Level = 9; Level >= 0; --Level)
		{
			Room[Level] = FMath::Min(Room[Level], Left);
			Left -= Room[Level];
		}
		for (const TPair<const ACampaignMapActor::FPlateSpot*, FVector2D>& Bare : BareTags)
		{
			const int32 Level = BareLevel(Bare.Key->Region);
			if (Room[Level] <= 0)
			{
				continue;
			}
			--Room[Level];
			FTownPlate& Tag = Out.AddDefaulted_GetRef();
			Tag.At = Bare.Value;
			Tag.Region = Bare.Key->Region;
			Tag.bStandingBare = true;
			Tag.Rank = Bare.Key->Rank;
			const FString BareHolder = View.RegionHolder.IsValidIndex(Tag.Region) ? View.RegionHolder[Tag.Region] : (Data.Regions.IsValidIndex(Tag.Region) ? Data.Regions[Tag.Region].Owner : FString());
			if (const FCampaignNation* Nation = Data.FindNation(BareHolder))
			{
				Tag.Colour = FLinearColor(Nation->Color);
			}
			if (bStanding && TownStandingRows[Tag.Region].Now >= TheaterTownStanding::BareFrom)
			{
				PutTownStanding(Tag);
			}
			if (bFactorySigns)
			{
				PutFactorySign(Tag, BareHolder, View); // (release 2, tc.Map.FactorySign)
			}
		}
	}
	// ---- (end release 2)
	// The town a directive of the war cabinet names wears a small brass seal with the months left on it, at any height;
	// and the town the player has promised the cabinet wears one in wax red. (Where they are the same town, side by side.)
	for (int32 Which = 0; Which < 2; ++Which)
	{
		const int32 SealAt = Which == 0 ? View.SealRegion : View.VowRegion;
		if (SealAt == INDEX_NONE || !Data.Regions.IsValidIndex(SealAt))
		{
			continue;
		}
		const FVector2D Place = Data.Regions[SealAt].Center;
		FVector2D Screen;
		if (OneView.Project(Map->MapToWorld(Place.X, Place.Y, 0.0) + FVector(0.0, 0.0, 3.0 * Map->UnitScale), Screen)
			&& Screen.X > -40.0 && Screen.X < Width + 40.0 && Screen.Y > -20.0 && Screen.Y < Height + 20.0)
		{
			FTownPlate& Seal = Out.AddDefaulted_GetRef();
			Seal.At = Screen - FVector2D(Which == 1 && View.SealRegion == View.VowRegion ? -52.0 : 0.0, 44.0);
			Seal.Name = FString::FromInt(FMath::Max(Which == 0 ? View.SealLeft : View.VowLeft, 0));
			Seal.bSeal = true;
			Seal.bVow = Which == 1;
			Seal.Rank = 1000; // (before any name plate: nothing crowds it out)
		}
	}
	// (Brian's ask of 15 November 2026; rulings 46 and 57.) A city of the player's with a unit on order wears one
	// badge, directly above its name plate: the sign of the unit ready soonest, how many of it are on order there,
	// a plus where other kinds are too, and the months to go in a brass disc. Pulling back it loses the count, then
	// all but the sign, and from far off it is put away, as the harbour badge is.
	if (State >= 1)
	{
		const int32 Stage = Distance <= 5500.0f ? 0 : Distance <= 8500.0f ? 1 : 2;
		for (const FCityOrders& City : View.CityOrders)
		{
			if (!Data.Regions.IsValidIndex(City.Region) || City.Sign.IsEmpty())
			{
				continue;
			}
			FTownPlate* Wears = Out.FindByPredicate([&City](const FTownPlate& Each) { return Each.Region == City.Region && !Each.Name.IsEmpty(); });
			if (!Wears)
			{
				// (The art director's round 35: a badge hung where its city's name plate is not shown floated alone, and
				// Bielefeld's fighter read as an airfield. A badge goes away with its plate.)
				continue;
			}
			Wears->bOrders = true;
			Wears->Sign = City.Sign;
			Wears->bStar = City.bStar;
			Wears->bSpied = City.bSpied;
			Wears->OrderCount = City.Count;
			Wears->bPlus = City.bPlus;
			Wears->Months = City.Months;
			Wears->Stage = Stage;
		}
	}
	// (Release 2, Brian's ask of 22 November 2026: which units are being built in each city, which are garrisoned in
	// it, and which buildings are going up or being repaired.) Each town with something to say wears one plate under
	// its name: the garrison, the order badge (moved down into it), what is going up, what is damaged. His own towns,
	// and his enemies' as far as his intelligence reaches; an ally's town keeps its name alone. From far off, where
	// capitals alone are named, the plate is four dots in fixed places.
	{
		const int32 GlanceStage = Distance <= 5500.0f ? 0 : Distance <= 8500.0f ? 1 : 2;
		for (const FCityGlance& Town : View.Glance)
		{
			// (The art director's read of run 2, ruling 1.) A town held by its guard alone, out of the enemy's reach this
			// month, has nothing new to say: no plate, unless it has something else on it, and then no "guard" in it.
			// The guard stays in the hover card and the panel.
			if (!Data.Regions.IsValidIndex(Town.Region)
				|| (Town.bQuiet && Town.OrderFigure.IsEmpty() && Town.UpFigure.IsEmpty() && Town.DamageFigure.IsEmpty()))
			{
				continue;
			}
			FTownPlate* Wears = Out.FindByPredicate([&Town](const FTownPlate& Each)
			{
				return Each.Region == Town.Region && !Each.Name.IsEmpty() && !Each.bGate && !Each.bSeal && !Each.bCrowd && !Each.bAirfield && !Each.bHarbour;
			});
			if (!Wears)
			{
				continue; // (the plate goes away with its name, as the order badge does)
			}
			Wears->bGlance = true;
			Wears->GlanceStage = GlanceStage;
			Wears->bGlanceSpied = Town.bSpied;
			Wears->GlanceAgo = Town.Ago;
			Wears->GarrisonFigure = Town.bGuardOnly ? (Town.bQuiet ? FString() : FString(TEXT("guard"))) : Town.Garrison > 0 ? FString::FromInt(Town.Garrison) : FString();
			Wears->UpMonths = Town.UpFigure.IsEmpty() ? -1 : FMath::Max(Town.UpMonths, 0);
			Wears->Damage = Town.DamageFigure.IsEmpty() ? 0 : FMath::Max(Town.Damage, 1);
			Wears->bGlanceOrders = !Town.OrderFigure.IsEmpty();
			Wears->bPicked = Town.Region == SelectedRegion;
		}
	}
	// An airfield with air groups based on it wears a small badge: an aircraft and how many groups fly from it, on
	// its holder's colour. From working height and closer; from far off the map is left clear. (The groups
	// themselves are seen by clicking the airfield: no aircraft piece stands on the map for them.)
	if (State >= 1)
	{
		for (const FViewAirfield& Field : View.Airfields)
		{
			FVector World;
			FVector2D Screen;
			if (Field.Groups <= 0 || !Map->GetAirfieldWorld(Field.Region, World) || !OneView.Project(World, Screen)
				|| Screen.X < -40.0 || Screen.X > Width + 40.0 || Screen.Y < -20.0 || Screen.Y > Height + 20.0)
			{
				continue;
			}
			FTownPlate& Badge = Out.AddDefaulted_GetRef();
			Badge.At = Screen - FVector2D(0.0, 30.0);
			Badge.Name = FString::FromInt(Field.Groups);
			Badge.bAirfield = true;
			Badge.Region = Field.Region; // (the UI director's HUD read, 22 November: mend 1: whose airfield it is, for the pointer)
			Badge.Rank = -1;
			if (const FCampaignNation* Nation = Data.FindNation(Field.Nation))
			{
				Badge.Colour = FLinearColor(Nation->Color);
			}
		}
		// Ships lying in harbour wear a small badge on their port in the same way: an anchor and how many ships
		// are in, all the fleets of one nation in that port together. (The ships themselves lie small at anchor
		// beside it, and a click on them takes that fleet in hand.)
		TMap<FString, FTownPlate> Harbours;
		for (const TPair<int32, TObjectPtr<AArmyPiece>>& Pair : Map->GetFleetPieces())
		{
			const AArmyPiece* Fleet = Pair.Value;
			FVector2D Screen;
			if (!Fleet || !Fleet->IsAtAnchor() || Fleet->IsHidden() || !OneView.Project(Fleet->GetRestLocation(), Screen)
				|| Screen.X < -40.0 || Screen.X > Width + 40.0 || Screen.Y < -20.0 || Screen.Y > Height + 20.0)
			{
				continue;
			}
			const FString Key = FString::Printf(TEXT("%d|%s"), Fleet->GetFleetBase(), *Fleet->GetNationTag());
			if (FTownPlate* Known = Harbours.Find(Key))
			{
				Known->Rank += Fleet->GetFleetShips(); // (kept here until the badges are handed over)
				Known->At.Y = FMath::Min(Known->At.Y, Screen.Y - 30.0);
				continue;
			}
			FTownPlate& Badge = Harbours.Add(Key);
			Badge.At = Screen - FVector2D(0.0, 30.0);
			Badge.bHarbour = true;
			Badge.Rank = Fleet->GetFleetShips();
			if (const FCampaignNation* Nation = Data.FindNation(Fleet->GetNationTag()))
			{
				Badge.Colour = FLinearColor(Nation->Color);
			}
		}
		for (TPair<FString, FTownPlate>& Pair : Harbours)
		{
			Pair.Value.Name = FString::FromInt(Pair.Value.Rank);
			Pair.Value.Rank = -1;
			Out.Add(Pair.Value);
		}
	}
	// (Ruling 86; the art director's brief.) The sea gates: the Panama Canal and the three straits. One mark each,
	// on the water at its narrowest: the holder's flag and a lamp, green where the player's ships may pass and red
	// where they may not. Close up, where names show, it has its name; from far up it is the lamp alone. They are
	// handed over last, so that they step clear of everything else.
	{
		const int32 GateStage = Distance <= 5500.0f ? 0 : Distance <= 12500.0f ? 1 : 2;
		for (const FViewGate& Gate : View.Gates)
		{
			FVector2D Screen;
			if (!OneView.Project(Map->MapToWorld(Gate.At.X, Gate.At.Y, 0.0), Screen)
				|| Screen.X < -40.0 || Screen.X > Width + 40.0 || Screen.Y < -20.0 || Screen.Y > Height + 20.0)
			{
				continue;
			}
			FTownPlate& Mark = Out.AddDefaulted_GetRef();
			Mark.At = Screen;
			Mark.Name = Gate.Name;
			Mark.bGate = true;
			Mark.bGateOpen = Gate.bOpen;
			Mark.Gate = Gate.Id;
			Mark.Flag = Gate.Holder;
			Mark.Stage = GateStage;
			Mark.Rank = -2;
		}
	}
	// A crowded province shows one flag: beside it, a small count of the armies put away behind it. (Point at the
	// province and they fan out.) At any height, since the armies it stands for are hidden at any height.
	{
		TArray<TPair<AArmyPiece*, int32>> Crowds;
		Map->GetCrowds(Crowds);
		const FVector Right = PlayerCameraManager->GetCameraRotation().Quaternion().GetRightVector();
		for (const TPair<AArmyPiece*, int32>& Crowd : Crowds)
		{
			FVector Middle;
			double Radius = 0.0;
			FVector2D Screen;
			if (Crowd.Key->GetColours(Middle, Radius) && OneView.Project(Middle + Right * Radius * 0.95, Screen)
				&& Screen.X > -40.0 && Screen.X < Width + 40.0 && Screen.Y > -20.0 && Screen.Y < Height + 20.0)
			{
				FTownPlate& Count = Out.AddDefaulted_GetRef();
				Count.At = Screen + FVector2D(16.0, -9.0);
				Count.Name = FString::Printf(TEXT("+%d"), Crowd.Value);
				Count.bCrowd = true;
				Count.Rank = 900;
			}
		}
	}
	// (Release 2; Brian, 8 December 2026: "i want a country icon over a spy so you can see them better and know which
	// country they are from".) Each agent on the map wears his country's flag: over his hat from where he plays, over his
	// sign from high up, at any height his piece or sign is shown. Handed over last, so that it lies over the names: the
	// flag is small, and an agent stands clear of his town's roofs and plate already.
	if (IsAgentFlagStyle())
	{
		TArray<ACampaignMapActor::FAgentFlagSpot> Spies;
		Map->GetAgentFlags(Spies);
		for (const ACampaignMapActor::FAgentFlagSpot& Spy : Spies)
		{
			FVector2D Screen;
			if (!OneView.Project(Spy.At, Screen) || Screen.X < -40.0 || Screen.X > Width + 40.0 || Screen.Y < -20.0 || Screen.Y > Height + 60.0)
			{
				continue;
			}
			FTownPlate& Flag = Out.AddDefaulted_GetRef();
			Flag.At = Screen;
			Flag.bAgentFlag = true;
			Flag.bAgentSign = Spy.bSign;
			Flag.bAgentFoe = Spy.bFoe;
			Flag.Agent = Spy.Id;
			Flag.Flag = Spy.Tag;
			Flag.Rank = 1100;
			if (const FCampaignNation* Nation = Data.FindNation(Spy.Tag))
			{
				Flag.Colour = FLinearColor(Nation->Color);
			}
		}
	}
}

// ---- (release 2, tc.Map.TownStanding; Brian, 16 December 2026: "its hard to see the size or value of a city")
void ACampaignPlayerController::ForgetTownStanding()
{
	TownStandingRows.Reset();
	TownStandingTurn = -1;
	TownStandingHuman.Reset();
}

void ACampaignPlayerController::NoteTownStanding(const FCampaignView& View)
{
	THEATER_SPEED_SCOPE(NoteTownStanding);
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid())
	{
		return;
	}
	const FCampaignMapData& Data = Map->GetData();
	const int32 RegionCount = Data.Regions.Num();
	if (View.Turn != TownStandingTurn || View.Human != TownStandingHuman || TownStandingRows.Num() != RegionCount)
	{
		// A new month (or the first picture of a war): the rules' list of towns is asked again, once, for what each town
		// pays and its factories and victory points as they are now. What each stood at as the last month ended is kept
		// for the rise and the fall; where this month does not follow that one in the same war, nothing is kept.
		const bool bFollows = TownStandingTurn >= 0 && View.Turn == TownStandingTurn + 1 && View.Human == TownStandingHuman && TownStandingRows.Num() == RegionCount;
		TownStandingRows.SetNum(RegionCount);
		for (FTownStandingRow& Row : TownStandingRows)
		{
			Row.Last = bFollows ? Row.Now : 0;
			Row.bKnown = false;
			Row.Now = 0;
		}
		TownStandingTurn = View.Turn;
		TownStandingHuman = View.Human;
		const TArray<FTownInfo> Listed = Session->Towns();
		for (const FTownInfo& Town : Listed)
		{
			if (!TownStandingRows.IsValidIndex(Town.Region) || !Data.Regions.IsValidIndex(Town.Region))
			{
				continue;
			}
			const FCampaignRegion& Region = Data.Regions[Town.Region];
			FTownStandingRow& Row = TownStandingRows[Town.Region];
			Row.bKnown = true;
			Row.Worth = FMath::Max(Town.Worth, 0);
			Row.VictoryPoints = FMath::Max(Town.VictoryPoints >= 0 ? Town.VictoryPoints : Region.VictoryPoints, 0);
			Row.Factories = FMath::Max(Town.Factories >= 0 ? Town.Factories : Region.Factories, 0);
			Row.Metal = Town.Size.Equals(TEXT("capital"), ESearchCase::IgnoreCase) ? 3
				: Town.Size.Equals(TEXT("city"), ESearchCase::IgnoreCase) ? 2
				: Town.Size.Equals(TEXT("town"), ESearchCase::IgnoreCase) ? 1 : 0;
		}
	}
	// ---- (release 2, tc.Map.BigWorks: the great works beside the towns stand one hall for each, by the same count)
	{
		TMap<int32, int32> Counted;
		for (int32 Region = 0; Region < TownStandingRows.Num(); ++Region)
		{
			if (TownStandingRows[Region].bKnown)
			{
				Counted.Add(Region, TownStandingRows[Region].Factories);
			}
		}
		Map->ShowFactories(Counted);
	}
	// (tc.Map.FactorySign: and whom he is at war with, for the red of their signs; View.Wars holds every pair at war, two by two)
	FactoryFoes.Reset();
	for (int32 Index = 0; Index + 1 < View.Wars.Num(); Index += 2)
	{
		if (View.Wars[Index] == View.Human)
		{
			FactoryFoes.Add(View.Wars[Index + 1]);
		}
		else if (View.Wars[Index + 1] == View.Human)
		{
			FactoryFoes.Add(View.Wars[Index]);
		}
	}
	// ---- (end release 2)
	// The damage he knows of: his own towns' and those his intelligence reaches, as their plates under the name say it
	// (the rules' list has every town's, but another country's ruins are not his to see unless his eyes are there).
	for (FTownStandingRow& Row : TownStandingRows)
	{
		Row.Damage = 0;
	}
	for (const FCityGlance& Town : View.Glance)
	{
		if (TownStandingRows.IsValidIndex(Town.Region) && !Town.DamageFigure.IsEmpty())
		{
			TownStandingRows[Town.Region].Damage = FMath::Clamp(Town.Damage, 0, 100);
		}
	}
	for (FTownStandingRow& Row : TownStandingRows)
	{
		Row.Now = Row.bKnown ? TheaterTownStanding::Of(Row.Worth, Row.VictoryPoints, Row.Damage) : 0;
		Row.Hollow = Row.bKnown ? TheaterTownStanding::Hollow(Row.Factories, Row.Damage) : 0;
	}
}

void ACampaignPlayerController::PutTownStanding(FTownPlate& Plate) const
{
	if (!TownStandingRows.IsValidIndex(Plate.Region))
	{
		return;
	}
	const FTownStandingRow& Row = TownStandingRows[Plate.Region];
	if (!Row.bKnown || Row.Now <= 0)
	{
		return;
	}
	Plate.Standing = Row.Now;
	Plate.StandingMove = Row.Last <= 0 || Row.Last == Row.Now ? 0 : Row.Now > Row.Last ? 1 : -1;
	Plate.StandingMetal = Row.Metal;
	Plate.StandingFactories = Row.Factories;
	Plate.StandingHollow = Row.Hollow;
}

// ---- (release 2, tc.Map.FactorySign; Brian, 24 December 2026: "Make factories more noticeable on the map")
void ACampaignPlayerController::PutFactorySign(FTownPlate& Plate, const FString& Holder, const FCampaignView& View) const
{
	if (!TownStandingRows.IsValidIndex(Plate.Region) || !TownStandingRows[Plate.Region].bKnown || !Map.IsValid())
	{
		return;
	}
	Plate.Factories = TownStandingRows[Plate.Region].Factories;
	Plate.FactoriesOut = FMath::Min(Map->FactoriesLostAt(Plate.Region), Plate.Factories);
	Plate.FactoriesOf = Holder == View.Human ? 1 : FactoryFoes.Contains(Holder) ? 2 : 0;
}
// ---- (end release 2)

bool ACampaignPlayerController::HasHarbour(int32 RegionId) const
{
	if (Map.IsValid() && Map->GetData().Regions.IsValidIndex(RegionId) && Map->GetData().Regions[RegionId].bPort)
	{
		return true;
	}
	const FCampaignSession* Session = GetSession();
	const TArray<FIntVector4>* Works = Session ? &Session->GetView().RegionWorks : nullptr;
	return Works && Works->IsValidIndex(RegionId) && (*Works)[RegionId].Y > 0; // (the shipyard's level)
}

FString ACampaignPlayerController::TownStandingLine(int32 RegionId) const
{
	if (!IsTownStandingStyle() || !TownStandingRows.IsValidIndex(RegionId) || !Map.IsValid() || !Map->GetData().Regions.IsValidIndex(RegionId))
	{
		return FString();
	}
	const FTownStandingRow& Row = TownStandingRows[RegionId];
	if (!Row.bKnown || Row.Now <= 0)
	{
		return FString();
	}
	// "Gothenburg  ·  standing 4  ·  town  ·  pays 118 a month  ·  1 factory  ·  1 victory point": the same figures the tag
	// is worked out from, in the order the tag shows them (the numeral, the metal, the notches), then the rest.
	const FTownInfo* Town = Map->TownOf(RegionId);
	const FCampaignRegion& Region = Map->GetData().Regions[RegionId];
	TArray<FString> Parts;
	Parts.Add(Town && !Town->Name.IsEmpty() ? Town->Name : Region.Name);
	FString Said = FString::Printf(TEXT("standing %d"), Row.Now);
	if (Row.Last > 0 && Row.Last != Row.Now)
	{
		Said += FString::Printf(TEXT(" (%s from %d this month)"), Row.Now > Row.Last ? TEXT("up") : TEXT("down"), Row.Last);
	}
	Parts.Add(Said);
	static const TCHAR* const Sizes[4] = { TEXT("village"), TEXT("town"), TEXT("city"), TEXT("capital") };
	Parts.Add(Sizes[FMath::Clamp(Row.Metal, 0, 3)]);
	if (Row.Worth > 0)
	{
		Parts.Add(Row.Damage > 0 ? FString::Printf(TEXT("pays %d a month, %d%% of it wrecked"), Row.Worth, Row.Damage) : FString::Printf(TEXT("pays %d a month"), Row.Worth));
	}
	if (Row.Factories > 0)
	{
		FString Works = FString::Printf(TEXT("%d %s"), Row.Factories, Row.Factories == 1 ? TEXT("factory") : TEXT("factories"));
		const int32 OutOfUse = IsFactorySignStyle() ? Map->FactoriesLostAt(RegionId) : Row.Hollow; // (release 2, tc.Map.FactorySign: the same count as its sign)
		if (OutOfUse > 0)
		{
			Works += FString::Printf(TEXT(" (%d out of use)"), OutOfUse);
		}
		Parts.Add(Works);
	}
	if (Region.bOil)
	{
		Parts.Add(TEXT("oil"));
	}
	if (HasHarbour(RegionId))
	{
		Parts.Add(TEXT("harbor"));
	}
	if (Row.VictoryPoints > 0)
	{
		Parts.Add(FString::Printf(TEXT("%d %s"), Row.VictoryPoints, Row.VictoryPoints == 1 ? TEXT("victory point") : TEXT("victory points")));
	}
	return FString::Join(Parts, TEXT("  \u00B7  "));
}
// ---- (end release 2)

int32 ACampaignPlayerController::GateUnder(const FVector2D& Pointer) const
{
	for (const TPair<int32, FBox2D>& Mark : GateMarks)
	{
		if (Mark.Value.ExpandBy(3.0).IsInside(Pointer))
		{
			return Mark.Key;
		}
	}
	return INDEX_NONE;
}

void ACampaignPlayerController::StageSea(const FString& NameBegins)
{
	StagedSea = INDEX_NONE;
	if (Map.IsValid() && !NameBegins.IsEmpty())
	{
		const TArray<FCampaignSeaZone>& Seas = Map->GetData().Seas;
		for (int32 Zone = 0; Zone < Seas.Num(); ++Zone)
		{
			if (Seas[Zone].Name.StartsWith(NameBegins))
			{
				StagedSea = Zone;
				break;
			}
		}
	}
}

void ACampaignPlayerController::StageGate(const FString& NameBegins)
{
	StagedGate = INDEX_NONE;
	if (const FCampaignSession* Session = GetSession())
	{
		for (const FViewGate& Gate : Session->GetView().Gates)
		{
			if (!NameBegins.IsEmpty() && Gate.Name.StartsWith(NameBegins))
			{
				StagedGate = Gate.Id;
			}
		}
	}
}

FString ACampaignPlayerController::GetToDoText(int32 Index) const
{
	const FCampaignSession* Session = GetSession();
	const bool bShown = Session && Session->GetView().bHumanUp && !bWatching && !Opening.bVisible && Session->GetView().ToDo.IsValidIndex(Index);
	return bShown ? Session->GetView().ToDo[Index].Text : FString();
}

FString ACampaignPlayerController::GetToDoTip(int32 Index) const
{
	const FCampaignSession* Session = GetSession();
	return Session && Session->GetView().ToDo.IsValidIndex(Index) ? Session->GetView().ToDo[Index].Tip : FString();
}

void ACampaignPlayerController::PressToDo(int32 Index)
{
	const FCampaignSession* Session = GetSession();
	if (!Session || !Session->GetView().ToDo.IsValidIndex(Index))
	{
		return;
	}
	const FString Screen = Session->GetView().ToDo[Index].Screen;
	if (Screen.StartsWith(TEXT("page:")))
	{
		OpenPage(Screen.Mid(5));
	}
	else if (Screen.StartsWith(TEXT("goto:")) && Map.IsValid())
	{
		// (a place on the map: the view goes there and the province is picked)
		const int32 Where = FCString::Atoi(*Screen.Mid(5));
		if (Map->GetData().Regions.IsValidIndex(Where))
		{
			if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
			{
				const FVector2D At = Map->GetData().Regions[Where].Center;
				Eye->GoTo(Map->MapToWorld(At.X, At.Y), 0.3f);
			}
			SelectRegion(Where);
			SetProvinceTab(2);
		}
	}
	else if (Screen.StartsWith(TEXT("siege:")) && Map.IsValid())
	{
		// (Brian, 18 November 2026.) A town he besieges: the view goes there and the army round it is taken in hand,
		// so that its tray, with STORM lit on it, is what he sees. With no army to take up, the province's orders.
		const int32 Where = FCString::Atoi(*Screen.Mid(6));
		if (Map->GetData().Regions.IsValidIndex(Where))
		{
			if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
			{
				const FVector2D At = Map->GetData().Regions[Where].Center;
				Eye->GoTo(Map->MapToWorld(At.X, At.Y), 0.3f);
			}
			PutDownFleet();
			SelectRegion(Where);
			if (PickUpArmyIn(Where))
			{
				CampaignSounds::Play(this, TEXT("pickup"), 0.5f);
			}
			else
			{
				SetProvinceTab(2);
			}
		}
	}
	else if (Screen.StartsWith(TEXT("field:")) && Map.IsValid())
	{
		// (Version 86: a crowded airfield's row. The view goes to the field and its page is opened, as OPEN THE AIRFIELD does.)
		const int32 Where = FCString::Atoi(*Screen.Mid(6));
		if (Map->GetData().Regions.IsValidIndex(Where))
		{
			if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
			{
				const FVector2D At = Map->GetData().Regions[Where].Center;
				Eye->GoTo(Map->MapToWorld(At.X, At.Y), FMath::Min(Eye->GetZoom(), 0.4f), false);
			}
			PutDownFleet();
			SelectRegion(Where);
			OpenPage(TEXT("airfield"));
		}
	}
	else if (Screen == TEXT("generals"))
	{
		OpenGenerals();
	}
	else if (Screen == TEXT("research"))
	{
		OpenResearch();
	}
	else if (Screen == TEXT("arsenal"))
	{
		OpenArsenal();
	}
	else if (Screen == TEXT("diplomacy"))
	{
		// (Release 2: a bloc that fights his small country's enemy would take it in. YOUR COUNTRY'S PATH heads the page.)
		OpenDiplomacy();
	}
}

const FHomeAlarm* ACampaignPlayerController::GetAlarm() const
{
	const FCampaignSession* Session = GetSession();
	const bool bShown = Session && Session->GetView().bHumanUp && !bWatching && !Opening.bVisible && Session->GetView().Alarms.Num() > 0;
	return bShown ? &Session->GetView().Alarms[AlarmShown % Session->GetView().Alarms.Num()] : nullptr;
}

int32 ACampaignPlayerController::GetAlarmCount() const
{
	return GetAlarm() ? GetSession()->GetView().Alarms.Num() : 0;
}

int32 ACampaignPlayerController::GetAlarmPlace() const
{
	const int32 Count = GetAlarmCount();
	return Count > 0 ? AlarmShown % Count + 1 : 0;
}

void ACampaignPlayerController::PressAlarm()
{
	FCampaignSession* Session = GetSession();
	const FHomeAlarm* Shown = GetAlarm();
	if (!Session || !Map.IsValid() || !Shown || FaceOff.bVisible || WarPrompt.bVisible)
	{
		return;
	}
	// (a copy: putting an army in hand reads the view again)
	const FHomeAlarm Alarm = *Shown;
	const int32 Count = Session->GetView().Alarms.Num();
	AlarmShown = Count > 0 ? (AlarmShown % Count + 1) % Count : 0; // (several at once: each press goes on to the next)
	CampaignSounds::Play(this, TEXT("click"), 0.5f);
	// (The words of ruling 211, section 1.) A press picks up that army, and the paper says the cure in one line, in the
	// rules' words. Where no army can come a press centres the town, and nothing more. No new mark is drawn on the map.
	if (Alarm.HelpRegion != INDEX_NONE && PickUpArmyIn(Alarm.HelpRegion))
	{
		// (the rules name the corps a press picks up: the hand is those of them that can take orders now)
		if (Alarm.HelpCorps.Num() > 0 && PickedCorps.ContainsByPredicate([&Alarm](int32 Id) { return Alarm.HelpCorps.Contains(Id); }))
		{
			PickedCorps.RemoveAll([&Alarm](int32 Id) { return !Alarm.HelpCorps.Contains(Id); });
			RefreshOrders();
		}
		CampaignSounds::Play(this, TEXT("pickup"), 0.5f);
		if (!Alarm.Hand.IsEmpty())
		{
			Notify(Alarm.Hand, 9.0);
		}
	}
	if (Map->GetData().Regions.IsValidIndex(Alarm.Region))
	{
		if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
		{
			// (Rules 84.3; the second Playtester's 84.2.6 find.) The place and where the paper says to right-click are
			// both in view: the camera stands between them.
			const FVector2D Place = Map->GetData().Regions[Alarm.Region].Center;
			const FVector2D Click = Alarm.HelpRegion != INDEX_NONE && Map->GetData().Regions.IsValidIndex(Alarm.SendTo) ? Map->GetData().Regions[Alarm.SendTo].Center : Place;
			const FVector2D At = (Place + Click) * 0.5;
			Eye->GoTo(Map->MapToWorld(At.X, At.Y), FMath::Min(Eye->GetZoom(), 0.4f), false);
		}
	}
}

const FGunsAlone* ACampaignPlayerController::GetGunsAlone(int32 Index) const
{
	const FCampaignSession* Session = GetSession();
	const bool bShown = Session && Session->GetView().bHumanUp && !bWatching && !Opening.bVisible && Session->GetView().Alone.IsValidIndex(Index);
	return bShown ? &Session->GetView().Alone[Index] : nullptr;
}

void ACampaignPlayerController::PressGunsAlone(int32 Index)
{
	const FGunsAlone* Shown = GetGunsAlone(Index);
	FCampaignSession* Session = GetSession();
	if (!Session || !Shown || !Map.IsValid() || !Map->GetData().Regions.IsValidIndex(Shown->Region) || FaceOff.bVisible || WarPrompt.bVisible)
	{
		return;
	}
	const FGunsAlone Row = *Shown; // (a copy: putting an army in hand reads the view again)
	const FCampaignMapData& Data = Map->GetData();
	// (Ruling 211(a) as passed at 16:54 UTC: a press centres the town.)
	CampaignSounds::Play(this, TEXT("click"), 0.5f);
	// (Rules 84.3; the Playtester's 84.2.6 find.) On a red row a press picks up the infantry or tanks of his that can
	// reach the guns this month, not the guns, and the paper says the cure in one line, as the red home alarm does.
	int32 Other = Row.Region;
	if (Row.bRed && Data.Regions.IsValidIndex(Row.From) && PickUpArmyIn(Row.From))
	{
		Other = Row.From;
		if (Row.HelpCorps.Num() > 0 && PickedCorps.ContainsByPredicate([&Row](int32 Id) { return Row.HelpCorps.Contains(Id); }))
		{
			PickedCorps.RemoveAll([&Row](int32 Id) { return !Row.HelpCorps.Contains(Id); });
			RefreshOrders();
		}
		CampaignSounds::Play(this, TEXT("pickup"), 0.5f);
		// (the browser's words: a lone corps by its name, more than one as the army where they stand)
		FString Who = FString::Printf(TEXT("The army at %s"), *Data.Regions[Row.From].Name);
		if (PickedCorps.Num() == 1)
		{
			for (const FViewCorps& Unit : Session->GetView().Corps)
			{
				if (Unit.Id == PickedCorps[0])
				{
					Who = Unit.Name;
					break;
				}
			}
		}
		Notify(FString::Printf(TEXT("%s is in hand. Right-click %s to send it."), *Who, *Data.Regions[Row.Region].Name), 9.0);
	}
	if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
	{
		// (Both the town and the army in hand are in view: the second Playtester's 84.2.6 find.)
		const FVector2D At = (Data.Regions[Row.Region].Center + Data.Regions[Other].Center) * 0.5;
		Eye->GoTo(Map->MapToWorld(At.X, At.Y), FMath::Min(Eye->GetZoom(), 0.4f), false);
	}
}

int32 ACampaignPlayerController::GetIdleTeams() const
{
	const FCampaignSession* Session = GetSession();
	return Session && Session->GetView().bHumanUp ? Session->GetView().IdleTeams : 0;
}

int32 ACampaignPlayerController::GetSpiesWaiting() const
{
	const FCampaignSession* Session = GetSession();
	return Session && Session->GetView().bHumanUp ? Session->GetView().SpiesWaiting : 0;
}

const FViewStock* ACampaignPlayerController::GetStock(bool bOil) const
{
	const FCampaignSession* Session = GetSession();
	if (!Session || !Session->GetView().bStores || Session->GetView().Human.IsEmpty())
	{
		return nullptr;
	}
	return bOil ? &Session->GetView().Oil : &Session->GetView().Supplies;
}

void ACampaignPlayerController::FoundResearchBureau()
{
	FCampaignSession* Session = GetSession();
	if (!Session || !bResearchOpen)
	{
		return;
	}
	if (Session->FoundBureau())
	{
		CampaignSounds::Play(this, TEXT("coins"), 0.6f);
		Notify(TEXT("A new design team is founded. Put it on a branch with a + button."), 6.0);
		ShowWar(Session->GetView(), TArray<FCorpsMove>()); // the treasury has paid for it
	}
	const int32 Revision = Research.Revision + 1;
	Research = Session->Research();
	Research.Revision = Revision;
	bResearchOpen = Research.bValid;
}

void ACampaignPlayerController::OpenDiplomacy()
{
	EndNewsreel(); // (a screen is never opened over a newsreel: the reel gives way to it)
	FCampaignSession* Session = GetSession();
	if (!Session || IsPageBarred() || Session->GetView().Human.IsEmpty())
	{
		return;
	}
	ClosePage();
	CampaignSounds::Play(this, TEXT("click"), 0.6f);
	CloseArsenal();
	CloseLedger();
	CloseResearch();
	CloseGenerals();
	PathAsked.Reset();
	const int32 Revision = Diplomacy.Revision + 1;
	Diplomacy = Session->Diplomacy();
	Diplomacy.Revision = Revision;
	bDiplomacyOpen = Diplomacy.bValid;
}

void ACampaignPlayerController::CloseDiplomacy()
{
	bDiplomacyOpen = false;
}

void ACampaignPlayerController::CourtNation(const FString& Tag)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !bDiplomacyOpen)
	{
		return;
	}
	FString Note;
	const bool bOk = Session->Court(Tag, Note);
	if (bOk)
	{
		CampaignSounds::Play(this, TEXT("stamp"), 0.6f);
		// A country that is won over changes sides: the table is set out again as it now stands.
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
	}
	if (!Note.IsEmpty())
	{
		Notify(Note, 8.0);
	}
	const int32 Revision = Diplomacy.Revision + 1;
	Diplomacy = Session->Diplomacy();
	Diplomacy.Revision = Revision;
	bDiplomacyOpen = Diplomacy.bValid;
}

void ACampaignPlayerController::PressPath(const FString& Id, const FString& Partner)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !bDiplomacyOpen)
	{
		return;
	}
	const FString Key = Partner.IsEmpty() ? Id : Id + TEXT(":") + Partner;
	if (Id.IsEmpty() || PathAsked != Key)
	{
		// The first press only asks: an alliance, once joined, is not left.
		PathAsked = Id.IsEmpty() ? FString() : Key;
		CampaignSounds::Play(this, TEXT("click"), 0.6f);
		++Diplomacy.Revision;
		return;
	}
	PathAsked.Reset();
	FString Note;
	if (Session->TakePath(Id, Partner, Note))
	{
		CampaignSounds::Play(this, TEXT("stamp"), 0.7f);
		CampaignSounds::PlayLater(this, TEXT("bell"), 0.5f, 0.5f);
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
		RefreshOrders();
	}
	if (!Note.IsEmpty())
	{
		Notify(Note, 9.0);
	}
	const int32 Revision = Diplomacy.Revision + 1;
	Diplomacy = Session->Diplomacy();
	Diplomacy.Revision = Revision;
	bDiplomacyOpen = Diplomacy.bValid;
}

void ACampaignPlayerController::InviteToLeague(const FString& Tag)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !bDiplomacyOpen)
	{
		return;
	}
	FString Note;
	if (Session->InviteToLeague(Tag, Note))
	{
		CampaignSounds::Play(this, TEXT("stamp"), 0.6f);
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
	}
	if (!Note.IsEmpty())
	{
		Notify(Note, 8.0);
	}
	const int32 Revision = Diplomacy.Revision + 1;
	Diplomacy = Session->Diplomacy();
	Diplomacy.Revision = Revision;
	bDiplomacyOpen = Diplomacy.bValid;
}

void ACampaignPlayerController::AskWarOn(const FString& Tag)
{
	if (!bDiplomacyOpen)
	{
		return;
	}
	CloseDiplomacy();
	if (OfferWarOn(Tag, INDEX_NONE))
	{
		WarPrompt.bFromOffice = true;
	}
	else
	{
		Notify(TEXT("War cannot be declared on them this month."));
		OpenDiplomacy();
	}
}

void ACampaignPlayerController::OpenArsenal()
{
	EndNewsreel(); // (a screen is never opened over a newsreel: the reel gives way to it)
	FCampaignSession* Session = GetSession();
	if (!Session || IsPageBarred() || Session->GetView().Human.IsEmpty())
	{
		return;
	}
	ClosePage();
	CampaignSounds::Play(this, TEXT("click"), 0.6f);
	CloseLedger();
	CloseDiplomacy();
	CloseResearch();
	CloseGenerals();
	// The province in mind is the one selected, if it is the player's own; works are built there and corps form there.
	const FCampaignView& View = Session->GetView();
	const bool bMine = View.RegionHolder.IsValidIndex(SelectedRegion) && View.RegionHolder[SelectedRegion] == View.Human;
	const int32 Revision = Arsenal.Revision + 1;
	Arsenal = Session->Arsenal(bMine ? SelectedRegion : INDEX_NONE);
	Arsenal.Revision = Revision;
	bArsenalOpen = Arsenal.bValid;
}

void ACampaignPlayerController::CloseArsenal()
{
	bArsenalOpen = false;
}

void ACampaignPlayerController::OrderFromArsenal(const FString& Key)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !bArsenalOpen)
	{
		return;
	}
	const FCampaignView& View = Session->GetView();
	const bool bMine = View.RegionHolder.IsValidIndex(SelectedRegion) && View.RegionHolder[SelectedRegion] == View.Human;
	FString Name;
	if (Session->OrderArsenal(Key, bMine ? SelectedRegion : INDEX_NONE, Name))
	{
		Notify(FString::Printf(TEXT("Ordered: %s."), *Name), 5.0);
		CampaignSounds::Play(this, TEXT("coins"), 0.6f);
		CampaignSounds::PlayLater(this, CampaignSounds::OfOrder(Key, MyCountry()), 0.35f, 0.35f);
	}
	else
	{
		Notify(TEXT("That could not be ordered."), 4.0);
	}
	// The prices, the treasury and what is on order have all moved: read the arsenal again.
	const int32 Revision = Arsenal.Revision + 1;
	Arsenal = Session->Arsenal(bMine ? SelectedRegion : INDEX_NONE);
	Arsenal.Revision = Revision;
	RefreshRegionPanel(SelectedRegion);
}

void ACampaignPlayerController::OrderHere(const FString& Key)
{
	// (Release 2; Brian, 23 November: "what units that city can build". The city panel's own press, with no arsenal
	// open: the order is the arsenal's, placed in the town the panel shows, which must be his.)
	FCampaignSession* Session = GetSession();
	if (!Session || Key.IsEmpty())
	{
		return;
	}
	const FCampaignView& View = Session->GetView();
	if (!View.RegionHolder.IsValidIndex(SelectedRegion) || View.RegionHolder[SelectedRegion] != View.Human)
	{
		return;
	}
	FString Name;
	if (Session->OrderArsenal(Key, SelectedRegion, Name))
	{
		Notify(FString::Printf(TEXT("Ordered: %s."), *Name), 5.0);
		CampaignSounds::Play(this, TEXT("coins"), 0.6f);
		CampaignSounds::PlayLater(this, CampaignSounds::OfOrder(Key, MyCountry()), 0.35f, 0.35f);
	}
	else
	{
		Notify(TEXT("That could not be ordered."), 4.0);
	}
	if (bArsenalOpen)
	{
		const int32 Revision = Arsenal.Revision + 1;
		Arsenal = Session->Arsenal(SelectedRegion);
		Arsenal.Revision = Revision;
	}
	RefreshRegionPanel(SelectedRegion);
}

void ACampaignPlayerController::ShowProvince(int32 RegionId)
{
	CloseLedger();
	if (!Map.IsValid() || !Map->GetData().Regions.IsValidIndex(RegionId))
	{
		return;
	}
	PutDownArmy();
	SelectRegion(RegionId);
	if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
	{
		const FVector2D At = Map->GetData().Regions[RegionId].Center;
		Eye->GoTo(Map->MapToWorld(At.X, At.Y), FMath::Min(Eye->GetZoom(), 0.3f), false);
	}
}

void ACampaignPlayerController::OpenRecord(int32 CorpsId)
{
	EndNewsreel(); // (a screen is never opened over a newsreel: the reel gives way to it)
	if (FCampaignSession* Session = GetSession())
	{
		Document = Session->Record(CorpsId);
		++DocumentRevision;
		if (!Document.bValid)
		{
			Notify(TEXT("No record is kept of that corps."));
		}
	}
}

void ACampaignPlayerController::OpenRoll()
{
	EndNewsreel(); // (a screen is never opened over a newsreel: the reel gives way to it)
	if (bWatching || FaceOff.bVisible || Opening.bVisible)
	{
		return;
	}
	if (FCampaignSession* Session = GetSession())
	{
		Document = Session->Roll();
		// From the roll, the way to what can be made of the honours at home.
		if (!Session->GetView().Human.IsEmpty())
		{
			Document.Door = TEXT("heroes");
			Document.DoorLabel = TEXT("BOND TOURS AND INSTRUCTORS");
		}
		++DocumentRevision;
	}
}

void ACampaignPlayerController::OpenGuide()
{
	EndNewsreel(); // (a screen is never opened over a newsreel: the reel gives way to it)
	if (bWatching || FaceOff.bVisible || WarPrompt.bVisible || Opening.bVisible)
	{
		return;
	}
	// The same key puts away whichever of the Guide's pages is open.
	if (bLessonGuideOpen)
	{
		CloseLessonGuide();
		return;
	}
	if (Document.bValid && Document.Title == TEXT("How to play"))
	{
		CloseDocument();
		return;
	}
	if (IsAnswering())
	{
		return; // (Speed, b414 mark 1, as Enter: opening either page asks the rules, and an order is still being answered)
	}
	// (Rules 84.3.3; ruling 147.) In a war he leads, the Guide opens on its list of the ten lessons: the typed page of
	// rules is its second, behind "How a month works".
	if (!OpenLessonGuide())
	{
		OpenHowToPlay();
	}
}

// (Release 2, tc.UI.DispatchLog.) DISPATCHES: what the notice line has said lately, on the same kind of page as "How to
// play". Newest first, one heading for each month; the same key or Esc puts it away. It asks the rules nothing.
void ACampaignPlayerController::OpenDispatches()
{
	if (!IsDispatchLogStyle())
	{
		return;
	}
	EndNewsreel(); // (a screen is never opened over a newsreel: the reel gives way to it)
	if (bWatching || FaceOff.bVisible || WarPrompt.bVisible || Opening.bVisible)
	{
		return;
	}
	if (Document.bValid && Document.Title == TEXT("Dispatches"))
	{
		CloseDocument();
		return;
	}
	if (bLessonGuideOpen)
	{
		bLessonGuideOpen = false; // (the list of lessons gives way, as it does to "How to play")
		++LessonGuideRevision;
	}
	CampaignSounds::Play(this, TEXT("click"), 0.6f);
	CloseArsenal();
	CloseLedger();
	CloseDiplomacy();
	CloseResearch();
	CloseGenerals();
	FDocumentPage Sheet;
	Sheet.bValid = true;
	Sheet.Title = TEXT("Dispatches");
	Sheet.Subtitle = TEXT("What your staff has told you at the top of the map, newest first. The last thirty are kept. Esc, or J again, closes this page.");
	for (int32 Index = KeptNotices.Num() - 1; Index >= 0; --Index)
	{
		const FKeptNotice& Kept = KeptNotices[Index];
		const FString SaidIn = Kept.When.IsEmpty() ? FString(TEXT("Before the war")) : Kept.When;
		if (Sheet.Sections.Num() == 0 || Sheet.Sections.Last().Heading != SaidIn)
		{
			Sheet.Sections.AddDefaulted_GetRef().Heading = SaidIn;
		}
		FString& Told = Sheet.Sections.Last().Body;
		if (!Told.IsEmpty())
		{
			Told += TEXT("\n");
		}
		Told += Kept.Text;
	}
	if (Sheet.Sections.Num() == 0)
	{
		FDocumentSection& Blank = Sheet.Sections.AddDefaulted_GetRef();
		Blank.Heading = TEXT("Nothing yet");
		Blank.Body = TEXT("Nothing has been said in this war so far. What your staff tells you at the top of the map is kept here as it is said.");
	}
	Document = Sheet;
	++DocumentRevision;
}

bool ACampaignPlayerController::OpenLessonGuide()
{
	FCampaignSession* Session = GetSession();
	if (!Session || Session->GetView().Human.IsEmpty())
	{
		return false;
	}
	FLessonGuide Guide = Session->LessonGuide(LessonCardOpen(), PickedCorps);
	if (!Guide.bValid)
	{
		return false;
	}
	CampaignSounds::Play(this, TEXT("click"), 0.6f);
	CloseArsenal();
	CloseLedger();
	CloseDiplomacy();
	CloseResearch();
	CloseGenerals();
	CloseDocument();
	LessonGuidePage = MoveTemp(Guide);
	bLessonGuideOpen = true;
	++LessonGuideRevision;
	GuideOverPage = bPageOpen ? Page.Id : FString(); // (a card open under it stays; another opened after takes its place)
	return true;
}

void ACampaignPlayerController::RefreshLessonGuide()
{
	FCampaignSession* Session = GetSession();
	if (!bLessonGuideOpen || !Session)
	{
		return;
	}
	FLessonGuide Guide = Session->LessonGuide(LessonCardOpen(), PickedCorps);
	if (Guide.bValid)
	{
		LessonGuidePage = MoveTemp(Guide);
		++LessonGuideRevision;
	}
}

void ACampaignPlayerController::PressGuide(const FString& Action)
{
	if (!bLessonGuideOpen)
	{
		return;
	}
	CampaignSounds::Play(this, TEXT("click"), 0.5f);
	if (Action == TEXT("on") || Action == TEXT("off"))
	{
		// (release 2, field notes: the Guide's staff notes are the field's too; NOTES OFF in a battle says so)
		FieldNotesStore::SetOn(Action == TEXT("on"));
	}
	if (Action.StartsWith(TEXT("back:")))
	{
		// (a row waiting for him: its note comes back, and the Guide closes on it, as the browser's does)
		bLessonGuideOpen = false;
		++LessonGuideRevision;
	}
	// (Asked as the note's own presses are: at once where no order is being answered, else once it is. The list is
	// read again with the answer.)
	LessonActsOwed.Add(Action);
	bLessonsDue = true;
	if (Afterwards.Num() == 0 && !IsAnswering())
	{
		AskLessons();
	}
}

void ACampaignPlayerController::CloseLessonGuide()
{
	if (!bLessonGuideOpen)
	{
		return;
	}
	bLessonGuideOpen = false;
	++LessonGuideRevision;
	CampaignSounds::Play(this, TEXT("click"), 0.5f);
	bLessonsDue = true; // (the notes stood aside while it was open: the desk is asked again)
}

void ACampaignPlayerController::OpenHowToPlay()
{
	EndNewsreel();
	if (bWatching || FaceOff.bVisible || WarPrompt.bVisible || Opening.bVisible)
	{
		return;
	}
	if (bLessonGuideOpen)
	{
		bLessonGuideOpen = false; // (from the list's "How a month works": the typed page takes its place)
		++LessonGuideRevision;
	}
	CampaignSounds::Play(this, TEXT("click"), 0.6f);
	CloseArsenal();
	CloseLedger();
	CloseDiplomacy();
	CloseResearch();
	CloseGenerals();
	FDocumentPage Guide;
	Guide.bValid = true;
	Guide.Title = TEXT("How to play");
	Guide.Subtitle = TEXT("Theater Command, 1939 to 1945. Esc, or H again, closes this page.");
	auto Add = [&Guide](const TCHAR* Heading, const TCHAR* Body)
	{
		FDocumentSection& Section = Guide.Sections.AddDefaulted_GetRef();
		Section.Heading = Heading;
		Section.Body = Body;
	};
	// (Release 2, tc.Map.Trackpad: the trackpad's fingers named where the switch is on)
	Add(TEXT("THE TABLE"), IsTrackpadStyle()
		? TEXT("You are looking down at a map table. Drag it, or slide two fingers on a trackpad, to move across it; scroll or pinch to zoom in where the pointer is; ")
		  TEXT("right-drag, twist two fingers or press Q and E to turn the view, and hold Option as you slide to tilt it. Double-click open ground to glide there. ")
		  TEXT("(OPTIONS can make the two-finger slide zoom instead.) ")
		  TEXT("Every flag is an army, a fleet or an air fleet, and the number under it is its strength. Click any province to see who holds it and what it has.")
		: TEXT("You are looking down at a map table. Drag to move across it, scroll to zoom, and right-drag (or press Q and E) to turn the view. ")
		  TEXT("Every flag is an army, a fleet or an air fleet, and the number under it is its strength. Click any province to see who holds it and what it has."));
	Add(TEXT("A MONTH"),
		TEXT("Each turn is one month. Give your orders, then press END THE MONTH, or Enter. The other nations move, and the month's news is shown at the top right. ")
		TEXT("Every corps has a few moves each month: marching through friendly ground costs one, and entering enemy ground costs more."));
	// (The guided start's December pass: country goals, a town's number and the secret service had a clause or an old line here.)
	Add(TEXT("WHAT WINNING MEANS"),
		TEXT("GOALS (O), under the small map, shows what your country plays for. Every country has a short campaign and a long one, each with its own list and its own date, and many have a bold one beside them: an offer, never a duty. ")
		TEXT("A tick marks what is done, and GO THERE looks at a place on the list.\n")
		TEXT("Goals only judge the war, they never steer it. Win one or miss one, and you can play on."));
	Add(TEXT("MOVING AND ATTACKING"),
		TEXT("Click one of your flags to pick the army up. Ground it can march to lightens, ground it can attack turns red, and a neutral country's ground beside it turns amber. A dashed amber line marks how deep the enemy you can see could strike next month, fainter and finer round an ally's or a neutral's ground. ")
		TEXT("Click where it should go and click again to send it, or drag the flag there. An attack first shows both armies and the odds: SEND THEM IN fights it, CALL IT OFF does not. Esc puts the army down.\n")
		TEXT("NEXT ARMY (Tab), under END THE MONTH, goes round every army that still waits for an order, so that none is missed; STAND THIS MONTH on an army's card tells it to wait where it is. ")
		TEXT("Right-click friendly ground too far for this month and the army marches there by itself over the months, halting if the enemy comes near. An army with no moves left can be sent on the same way: it sets off as the next month opens.\n")
		TEXT("In the army's tray you can leave some corps behind, say what it does if attacked (stand, dig in or fall back), and send it BY SEA from a port. Beyond its march, a right-click on a place with a station dot sends it by rail along the lit lines, which takes its whole month.\n")
		TEXT("What stands round an army's base says what it is about: sandbags and wire when it is dug in behind its fieldworks (a short row while it is still digging), tents and a fire when it is in camp and resting, ")
		TEXT("a truck and crates while supply reaches it, and a red barred board when it is cut off. The dotted line to where an army would go has a ring for each province on the way, and ends in red where there would be a battle."));
	if (IsTrackpadStyle())
	{
		// (release 2, tc.Map.Trackpad: a slide that begins on a flag moves the map; a short hold takes the flag in hand)
		Guide.Sections.Last().Body = Guide.Sections.Last().Body.Replace(TEXT("or drag the flag there."), TEXT("or hold the flag a moment and drag it there."));
	}
	if (IsHoldOrderStyle())
	{
		// (release 2, tc.UI.HoldOrder: the order that lasts, said where STAND THIS MONTH is said)
		Guide.Sections.Last().Body = Guide.Sections.Last().Body.Replace(TEXT("tells it to wait where it is. "), TEXT("tells it to wait where it is, and HOLD THIS LINE keeps it there in every month until you order it again. "));
	}
	if (IsGroupOrderStyle())
	{
		// (release 2, tc.UI.GroupOrder: several armies and one order, said at the end of MOVING AND ATTACKING)
		Guide.Sections.Last().Body += TEXT(" To send several armies with one order, pick one up, hold Shift and click the others: each wears the ring. A right-click on ground of yours or a friend's then marches them all there, this month or over the months. An attack is still ordered army by army, with its odds in front of you.");
	}
	if (IsResultRibbonStyle() && IsMomentBannerStyle())
	{
		// (release 2, tc.UI.ResultRibbon: where a battle's result is told, said where SEND THEM IN is said)
		Guide.Sections.Last().Body = Guide.Sections.Last().Body.Replace(TEXT("SEND THEM IN fights it, CALL IT OFF does not."),
			TEXT("SEND THEM IN fights it, CALL IT OFF does not. Once it is fought the card puts itself down: the smoke rises where they fought, and a ribbon at the top of the map says who won and what it cost. K opens the battle's whole card again, and Enter puts the ribbon away."));
	}
	Add(TEXT("WAR AND PEACE"),
		TEXT("Marching onto amber ground means declaring war. The game first tells you who that country's friends are and what will follow, and nothing happens unless you say yes.\n")
		TEXT("DIPLOMACY shows who is at war, where every neutral stands between the Axis and the Allies, and lets you court a neutral with political capital. ")
		TEXT("A small country chooses its own path there: join a side, stand alone, or found the League with a willing neighbor."));
	{
		// (Each of the service's newer tools is named only where its switch is on, as the war stands.)
		const FCampaignSession* Told = GetSession();
		const bool bReports = Told && Told->GetView().bSpyLies, bDrops = Told && Told->GetView().bSpyDrop, bDummies = Told && Told->GetView().bOpsDummy;
		FString Spies = IsSlimBarStyle()
			? TEXT("In the grand campaign your agents see where your armies cannot. SPIES, in the MENU on the top bar, opens THE SECRET SERVICE: ")
			: TEXT("In the grand campaign your agents see where your armies cannot. SPIES, on the top bar, opens THE SECRET SERVICE: ");
		Spies += TEXT("recruit agents there, and give each its work: watching, reading a government's books, sabotage, or guarding at home.\n")
			TEXT("Your agents stand on the map. Click one to pick it up, then right-click the province it should go to: it is at work there next month.");
		Spies += bDrops ? TEXT(" A night drop by parachute, for a price, has it there at once, with more danger.") : TEXT("");
		if (bReports)
		{
			Spies += TEXT("\nNot all they hear is true, because the enemy plants false news. The INTELLIGENCE REPORT, a button in the same room, says of every army they report how sure it is. ")
				TEXT("One that nobody has checked stands on the map with a question mark and a REPORTED tag. Before you march on it, PHOTOGRAPH IT sends aircraft to look now, or SEND A PATROL sends men across from your front by night, back next month.");
		}
		Spies += bDummies ? TEXT("\nYou can fool the enemy the same way: a DUMMY ARMY of rubber tanks, set out from that room on your own front, draws the enemy's reserves toward it for a few months, or until it is seen through.") : TEXT("");
		FDocumentSection& Section = Guide.Sections.AddDefaulted_GetRef();
		Section.Heading = TEXT("YOUR SPIES");
		Section.Body = Spies;
	}
	Add(TEXT("THE FOG OF WAR AND THE LAST ACT"),
		TEXT("In the grand campaign you see only what your armies and your agents can see. A foreign army far off shows as a flag with a question mark, or not at all. ")
		TEXT("If you would rather see everything, the fog can be lifted in THE SECRET SERVICE.\n")
		TEXT("When the war between the alliances is decided, DIPLOMACY gains a door to THE LAST ACT. You can take the victory and keep the peace, or choose World Domination, where every nation still standing fights every other."));
	// (Release 2, tc.UI.BuildDoor; the campaign playtest of 22 December 2026: the Guide named the ARSENAL, a door the
	// one BUILD door hides. Each sentence is said whole for either case, as THE TABLE's is for the trackpad.)
	Add(TEXT("MONEY AND BUILDING"), IsBuildDoorStyle()
		? TEXT("Every province you hold pays into your treasury each month. The treasury is at the top left: click it, or LEDGER, for the books.\n")
		  TEXT("BUILD on the top bar (key 1) is the one place to order: corps, aircraft and ships to raise, and in each town works such as factories, shipyards, airfields and anti-aircraft guns. A card you cannot order yet says why, with a button to the fix. Works you build stand on the map.")
		: TEXT("Every province you hold pays into your treasury each month. The treasury is at the top left: click it, or LEDGER, for the books.\n")
		  TEXT("The ARSENAL sells corps, aircraft, ships and works such as factories, shipyards, airfields and anti-aircraft guns. Click one of your own provinces first, so the game knows where to build. Works you build stand on the map."));
	// (Release 2, tc.UI.BuildDoor: one set of words.) With the one BUILD door on, the Guide never names a door it retired:
	// the few words of the section just added are changed here, and with it off every section stands as it was written.
	auto Door = [&Guide](const TCHAR* Old, const TCHAR* New)
	{
		if (IsBuildDoorStyle())
		{
			Guide.Sections.Last().Body = Guide.Sections.Last().Body.Replace(Old, New);
		}
	};
	if (IsBoardsStyle())
	{
		Door(TEXT("click it, or LEDGER, for the books."), TEXT("click it, or MONEY on the top bar, for the books and the quickest ways to earn more."));
	}
	// And how his own country comes by tanks and planes, as things stand this month.
	const FString Arms = ArmsLesson(true);
	if (!Arms.IsEmpty())
	{
		FDocumentSection& Section = Guide.Sections.AddDefaulted_GetRef();
		Section.Heading = ArmsHeading();
		Section.Body = Arms;
	}
	if (IsTownStandingStyle() || IsFactorySignStyle() || IsBuildDoorStyle())
	{
		FDocumentSection& Section = Guide.Sections.AddDefaulted_GetRef();
		Section.Heading = TEXT("YOUR TOWNS");
		Section.Body = IsTownStandingStyle()
			? TEXT("The number on the tag by a town's name, 1 to 9, says what the town is worth: what it pays its country each month, and how much it counts toward winning the war. Each notch at the tag's foot is a factory.")
			: TEXT("");
		// ---- (release 2, tc.Map.FactorySign and tc.Map.BigWorks)
		if (IsFactorySignStyle())
		{
			Section.Body = IsTownStandingStyle() ? Section.Body.Replace(TEXT(" Each notch at the tag's foot is a factory."), TEXT("\n")) : FString();
			Section.Body += TEXT("The plate with a factory on it says how many factories a town has: gold for yours, red for a country at war with you, gray for everyone else. Tanks, planes and guns are built in them, so they are worth guarding, bombing and capturing. \"3/5\" means that two of the five are known to be out of use.");
			if (ACampaignMapActor::BigWorksWanted())
			{
				Section.Body += TEXT(" Beside the town stands a brick hall with a tall chimney for each.");
			}
		}
		// ---- (end release 2)
		if (IsBuildDoorStyle())
		{
			Section.Body += Section.Body.IsEmpty() ? TEXT("") : TEXT("\n");
			Section.Body += TEXT("BUILD lists every town you hold with the building your staff would choose there, what it costs and what it does; the arrow at the end of a town's row shows the others. ")
				TEXT("A town puts up one building at a time. In a city or a capital you can pay once for a second builders' yard, and two go up together.");
		}
	}
	Add(TEXT("OIL AND SUPPLIES"),
		TEXT("In the grand campaign a great power keeps stocks of oil and of supplies. The two gauges under the treasury show how full the depots are and how many months they will last; rest the mouse on one to read where it comes from and where it goes. ")
		TEXT("Tanks, aircraft and ships burn oil, and the people at home and the army eat supplies. Much of both comes by sea along the dashed lanes on the map: pale where cargoes get through, amber where raiders are at them, red where the lane is cut. The game warns you when a stock has six months left."));
	Add(TEXT("RESEARCH AND GENERALS"),
		TEXT("RESEARCH is where your research teams get their work. In the grand campaign it is a tree of technologies: pick one for each idle team, because a team never chooses for itself, and the button at the top says when some are idle. ")
		TEXT("Some technologies unlock orders in the arsenal, and medium and heavy tanks, long-range fighters and heavy bombers change the models on your pieces. In a historical scenario research keeps to history's dates, and you move design teams between branches instead.\n")
		TEXT("GENERALS lists your commanders. Give a waiting general a corps, promote an officer from the ranks, and spend the skill points your generals earn in battle. A corps with no general fights by the book."));
	Door(TEXT("unlock orders in the arsenal"), TEXT("unlock new orders under BUILD"));
	Add(TEXT("RIVERS, RAILWAYS AND ENGINEERS"),
		TEXT("The great rivers are crossed at bridges. Blow the bridges and nothing on wheels or tracks can cross until engineers rebuild them. ")
		TEXT("Armies are fed along the railways, and troops beyond a cut line fight weaker until engineers relay it. Click a province to see the work that can be ordered there."));
	Add(TEXT("FINDING YOUR WAY ABOUT"),
		TEXT("The small map in the corner shows every country in its color, your armies in white, your allies' in blue and the enemy's in red. Click or drag on it to look somewhere else. ")
		TEXT("Under it: FORCES (L) lists every army, fleet and airfield you command with a way to each; REPORT (R) is what every nation did last month; GOALS (O) is what winning means and how far you have got; ")
		TEXT("CAPITAL (C) looks at your capital; and MAP VIEWS (Y) steps through the map as it is, the wealth view (gold by what a province pays, so you can see what is worth taking) and friend and foe (your ground green, your allies' blue, your enemies' red). ")
		TEXT("Click a province to see its chief town and THE PRIZE: what taking it would be worth to you. Its RECRUIT and WORKS tabs hold what can be ordered there. ")
		TEXT("The line beside END THE MONTH says how many armies can still move: click it, or press Tab, to go to the next. ")
		TEXT("The room's day goes slowly by, and at night the towns on the map light their windows; T holds it at day or at night. ")
		TEXT("The date plate says when the weather is against you: in the mud of the eastern spring and autumn the ground there turns brown and every army on it is slowed, and in the eastern winter armies without winter kit fight and march badly. ")
		TEXT("In the grand campaign, ground under a shadow is ground you have no eyes on: what stands there is not known until your troops, your allies, an agent or a reconnaissance flight come near."));
	Door(TEXT("Its RECRUIT and WORKS tabs hold what can be ordered there."), TEXT("What can be ordered there, and in every other town, is under BUILD on the top bar."));
	if (IsDispatchLogStyle())
	{
		// (release 2, tc.UI.DispatchLog: where a notice can be read again once it has left the screen)
		Guide.Sections.Last().Body += TEXT(" What your staff tells you at the top of the map stands only a few seconds: DISPATCHES (J, or in the MENU) keeps the last thirty, newest first.");
	}
	Add(TEXT("YOUR ARMIES' CARDS"),
		TEXT("Pick an army up and each corps is a card, with a small card for each of its divisions: its name, its strength and its stripes of experience. ")
		TEXT("Two bars belong to the whole corps. MORALE rises with victories, on home soil, with friends near and with rest, and falls with defeats, hunger and want of pay; it is worth up to fifteen parts in a hundred in battle. ")
		TEXT("Where an ally's corps stand beside your army, the tray offers to ASK them TO JOIN: they march and attack under your orders, keep their own flag, and go home when you SEND them BACK or leave them a month without your troops. ")
		TEXT("REST is spent by marching and fighting. A corps that neither moves nor fights for a whole month rests: it takes replacements half as fast again, and its morale and rest rise. Point at the bars to read why they stand where they do."));
	Add(TEXT("FLEETS"),
		TEXT("A fleet is picked up like an army: click its flag, and its ships are dealt as cards. The seas it can reach this month are ringed in brass. Right-click a ringed sea to send it there, or its own harbor to bring it home. ")
		TEXT("PATROL seeks out the enemy's warships and guards your convoys; RAID SHIPPING goes for merchant ships and keeps clear of a fight; HUNT SUBMARINES sweeps a sea with the fleet's destroyers. ")
		TEXT("In the grand campaign a fleet with heavy guns can shell an enemy coast: the coasts it can reach turn red, and a right-click on one shows what the guns would do to the troops there or to the city before you give the word. ")
		TEXT("ORDERS opens everything else: every sea in reach with the enemy known there, the shipping lanes it could escort and what that would save, and the way to split ships off as a fleet of their own or join another fleet. ")
		TEXT("Heavy ships want destroyers round them: a thinly screened fleet risks a torpedo. ")
		TEXT("A corps in a port can go BY SEA to a friendly port or land on an enemy coast. Before a landing the game tells you what it will meet, and asks."));
	Add(TEXT("THE AIR WAR"),
		TEXT("Aircraft belong to airfields, which stand on the map: a landing ground, an airfield, an air base. Click an airfield to open it and see the air groups based there. ")
		TEXT("A fighter group patrols its own sky, sticks with a bomber group as escort, or rests. Any group can fly one raid a month. To plan a raid you pick its kind and its target, and you are shown the chance of success and the losses to expect. ")
		TEXT("Then you choose which groups fly it, from one airfield or several: bombers that meet up lose fewer of their number. The raid is flown at once, and you watch it go. ")
		TEXT("When a month with great events ends, a newsreel tells them over the map: Space skips it, and K turns newsreels off or on. ")
		TEXT("Engineers lay out new airfields and enlarge old ones; "));
	// (Release 2, tc.UI.BuildDoor: the door that builds bigger airfields, as the top bar names it.)
	Guide.Sections.Last().Body += IsBuildDoorStyle()
		? TEXT("BUILD orders bigger ones. In a historical scenario air fleets are given a mission for the month instead.")
		: TEXT("the ARSENAL builds bigger ones. In a historical scenario air fleets are given a mission for the month instead.");
	// ---- (release 2, tc.UI.MomentBanner: how the month's great events are told with the banners on)
	if (IsMomentBannerStyle())
	{
		Guide.Sections.Last().Body = Guide.Sections.Last().Body.Replace(TEXT("When a month with great events ends, a newsreel tells them over the map: Space skips it, and K turns newsreels off or on. "),
			TEXT("When a month brings great events, a banner at the top of the map tells each for a few seconds: K plays its newsreel or opens its card, and G goes to the place. Space skips a newsreel, and with no banner up K turns newsreels off or on. "));
	}
	// ---- (end release 2)
	if (FCampaignSession* Session = GetSession())
	{
		// What the player's own country does in its own way, from the rules.
		bool bActive = false;
		const TArray<FString> Lines = Session->Abilities(bActive);
		if (Lines.Num() > 0)
		{
			FDocumentSection& Section = Guide.Sections.AddDefaulted_GetRef();
			Section.Heading = TEXT("YOUR NATION'S ABILITIES");
			Section.Body = FString::Join(Lines, TEXT("\n"));
			if (!bActive)
			{
				Section.Body += TEXT("\nThese count in the grand campaign only: a historical scenario is fought as history fought it.");
			}
		}
	}
	Add(TEXT("SAVING, MUSIC AND SOUND"),
		TEXT("The game saves itself every month and when you leave. MENU lets you continue or begin another campaign. M turns the music on and off, and N the sound effects."));
	Document = Guide;
	++DocumentRevision;
}

void ACampaignPlayerController::CloseDocument()
{
	Document = FDocumentPage();
	++DocumentRevision;
}

void ACampaignPlayerController::ToggleMusic()
{
	if (ACampaignGameMode* Mode = GetMode())
	{
		if (Mode->HasMusic())
		{
			Notify(Mode->ToggleMusic() ? TEXT("Music on.") : TEXT("Music off. Press M to bring it back."), 3.0);
			SaveOptions();
		}
	}
}

void ACampaignPlayerController::ToggleEffects()
{
	Notify(CampaignSounds::Toggle() ? TEXT("Sound effects on.") : TEXT("Sound effects off. Press N to bring them back."), 3.0);
	SaveOptions();
}

FString ACampaignPlayerController::SafeAnswerOnPage() const
{
	// (A page of the rules' own only: the month's card and a raid's card have their own lit answers.)
	if (bPageOpen && !Page.Month.bValid && !Page.Card.bValid)
	{
		for (const FPageButton& Button : Page.Top)
		{
			if (Button.bSafe && Button.bOk && !Button.Act.IsEmpty())
			{
				return Button.Act;
			}
		}
	}
	return FString();
}

void ACampaignPlayerController::EnterKey()
{
	FinishPress(); // (tc.Speed.PressAside: a key pressed after a page's button finds that button answered)
	if (IsAnswering())
	{
		return; // (Speed, b414 mark 1: an order is still being answered, and a hurried second press is not another order)
	}
	if (PutAwayResult())
	{
		return; // (release 2, tc.UI.ResultRibbon: Enter put the result's card down before, and now puts its ribbon away; it ends no month)
	}
	// (Rules 84.3.1; the second playtester's check of 84.3.) The map's own Enter never takes the press that put a card
	// down, nor one hurried after it: Enter on CALL IT OFF or Esc, and a second Enter at once, opened the question
	// before the month's end. A card put down by the mouse leaves it free.
	const bool bCardUp = IsCardUp();
	if (!bCardUp && !bScripted && FPlatformTime::Seconds() - KeyShutAt < 0.5)
	{
		return;
	}
	bEnterByKey = true;
	EndMonth();
	bEnterByKey = false;
	if (bCardUp)
	{
		KeyShutAt = FPlatformTime::Seconds();
	}
}

void ACampaignPlayerController::EscapeKey()
{
	if (SeaCard.bVisible)
	{
		// (release 2, the row seacommand: Esc on the card is LEAVE IT TO THE STAFF; Enter is neither button)
		AnswerSea(false);
		KeyShutAt = FPlatformTime::Seconds();
		return;
	}
	if (Scramble.bVisible)
	{
		// (and so it is on the SCRAMBLE card, the row flyDefend)
		AnswerScramble(false);
		KeyShutAt = FPlatformTime::Seconds();
		return;
	}
	FinishPress(); // (tc.Speed.PressAside)
	if (IsAnswering())
	{
		return; // (as Enter)
	}
	if (PutAwayResult())
	{
		return; // (release 2, tc.UI.ResultRibbon: as Enter)
	}
	const bool bCardUp = IsCardUp();
	Escape();
	if (bCardUp)
	{
		KeyShutAt = FPlatformTime::Seconds(); // (the map's Enter waits the key guard after it)
	}
}

void ACampaignPlayerController::SpaceKey()
{
	FinishPress(); // (tc.Speed.PressAside: a key pressed after a page's button finds that button answered)
	if (IsAnswering())
	{
		return; // (as Enter)
	}
	if (PutAwayResult())
	{
		return; // (release 2, tc.UI.ResultRibbon: as Enter)
	}
	const bool bCardUp = IsCardUp();
	SpaceBar();
	if (bCardUp)
	{
		KeyShutAt = FPlatformTime::Seconds(); // (the map's Enter waits the key guard after it)
	}
}

void ACampaignPlayerController::TabKey()
{
	FinishPress(); // (tc.Speed.PressAside: a key pressed after a page's button finds that button answered)
	if (IsAnswering())
	{
		return; // (as Enter)
	}
	// (Rules 84.3.2; the second playtester's check of 84.3.1.) Tab on the question before the month's end is its SHOW ME
	// and puts the question down by a key: the map's own Enter then waits the guard's half second, so Tab and a hurried
	// Enter never end the month the question was asked about.
	const bool bCardUp = IsCardUp();
	const bool bNudged = IsEndNudged(); // (release 2, tc.UI.SmoothMonth: so is the nudge on END THE MONTH, Tab its "see them")
	NextArmy();
	if ((bCardUp && !IsCardUp()) || (bNudged && !IsEndNudged()))
	{
		KeyShutAt = FPlatformTime::Seconds();
	}
}

void ACampaignPlayerController::SpaceBar()
{
	if (FaceOff.bVisible && FaceOff.bResolved && !bScripted)
	{
		if (FPlatformTime::Seconds() - FaceOffSince > 0.5)
		{
			CloseFaceOff(); // CONTINUE
		}
		return;
	}
	if (Newsreel.bOn)
	{
		EndNewsreel();
		return;
	}
	if (Announcements.Num() > 0)
	{
		DismissAnnouncement();
		return;
	}
	SkipWatching();
}

// The number keys open the screens of the top bar, and the same key puts one away again.
void ACampaignPlayerController::OpenScreen1()
{
	// (release 2, tc.UI.BuildDoor: the key 1 is the BUILD door's)
	if (IsBuildDoorStyle())
	{
		ToggleBuildDoor();
		return;
	}
	if (bArsenalOpen) { CloseArsenal(); } else { OpenArsenal(); }
}
void ACampaignPlayerController::OpenScreen2() { if (bGeneralsOpen) { CloseGenerals(); } else { OpenGenerals(); } }
void ACampaignPlayerController::OpenScreen3() { if (bResearchOpen) { CloseResearch(); } else { OpenResearch(); } }
void ACampaignPlayerController::OpenScreen4() { if (bDiplomacyOpen) { CloseDiplomacy(); } else { OpenDiplomacy(); } }
void ACampaignPlayerController::OpenScreen5() { if (bLedgerOpen) { CloseLedger(); } else { OpenLedger(); } }

const FArmNote* ACampaignPlayerController::FindArm(const FString& Kind) const
{
	const FCampaignSession* Session = GetSession();
	return Session ? Session->GetView().FindArm(Kind) : nullptr;
}

void ACampaignPlayerController::ReadKeptViews()
{
	if (bKeptViewsRead)
	{
		return;
	}
	bKeptViewsRead = true;
	// (kept in the game's own settings file, so that they are there again the next time it is opened)
	for (int32 Slot = 0; Slot < 4; ++Slot)
	{
		FString Line;
		TArray<FString> Parts;
		if (GConfig && GConfig->GetString(TEXT("TheaterCommand.Views"), *FString::Printf(TEXT("View%d"), Slot + 6), Line, GGameUserSettingsIni) && Line.ParseIntoArray(Parts, TEXT(",")) == 5)
		{
			FKeptView& View = KeptViews[Slot];
			View.bKept = true;
			View.Focus = FVector(FCString::Atod(*Parts[0]), FCString::Atod(*Parts[1]), 0.0);
			View.Zoom = FCString::Atof(*Parts[2]);
			View.Yaw = FCString::Atof(*Parts[3]);
			View.Tilt = FCString::Atof(*Parts[4]);
		}
	}
}

void ACampaignPlayerController::KeepView(int32 Slot)
{
	const ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn());
	if (!Eye || Slot < 0 || Slot >= 4)
	{
		return;
	}
	ReadKeptViews();
	FKeptView& View = KeptViews[Slot];
	View.bKept = true;
	View.Focus = Eye->GetFocus();
	View.Zoom = Eye->GetZoom();
	View.Yaw = Eye->GetYaw();
	View.Tilt = Eye->GetTilt();
	if (GConfig)
	{
		GConfig->SetString(TEXT("TheaterCommand.Views"), *FString::Printf(TEXT("View%d"), Slot + 6),
			*FString::Printf(TEXT("%.1f,%.1f,%.4f,%.2f,%.2f"), View.Focus.X, View.Focus.Y, View.Zoom, View.Yaw, View.Tilt), GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	CampaignSounds::Play(this, TEXT("stamp"), 0.4f);
	Notify(FString::Printf(TEXT("This view is kept under %d. Press %d to come back to it."), Slot + 6, Slot + 6), 4.0);
}

void ACampaignPlayerController::GoToKeptView(int32 Slot)
{
	ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn());
	if (!Eye || Slot < 0 || Slot >= 4)
	{
		return;
	}
	ReadKeptViews();
	const FKeptView& View = KeptViews[Slot];
	if (!View.bKept)
	{
		Notify(FString::Printf(TEXT("No view is kept under %d. Hold Shift and press %d to keep this one."), Slot + 6, Slot + 6), 5.0);
		return;
	}
	Eye->SetHeading(View.Yaw, View.Tilt);
	Eye->GoTo(View.Focus, View.Zoom);
}

int32 ACampaignPlayerController::ArmiesYetToMove() const
{
	// (Ruling 102(b).) Every number of the round is the rules' own, so that both builds count alike.
	const FCampaignSession* Session = GetSession();
	return Session && !bWatching && !Opening.bVisible ? Session->GetView().Round.All : 0;
}

int32 ACampaignPlayerController::ArmiesIdleAtFront() const
{
	const FCampaignSession* Session = GetSession();
	return Session && !bWatching && !Opening.bVisible ? Session->GetView().Round.Bright : 0;
}

int32 ACampaignPlayerController::ArmiesInRear() const
{
	const FCampaignSession* Session = GetSession();
	return Session && !bWatching && !Opening.bVisible ? Session->GetView().Round.Quiet : 0;
}

bool ACampaignPlayerController::IsRoundNewlyRaised() const
{
	const FCampaignSession* Session = GetSession();
	return Session && Session->GetView().Round.Bright > 0 && Session->GetView().Round.Front <= 0;
}

FString ACampaignPlayerController::GetRoundWords() const
{
	const FCampaignSession* Session = GetSession();
	return Session ? Session->GetView().Round.Words : FString();
}

FString ACampaignPlayerController::GetRoundQuestion() const
{
	const FCampaignSession* Session = GetSession();
	return Session ? Session->GetView().Round.Question : FString();
}

bool ACampaignPlayerController::IsRoundMixed() const
{
	const FCampaignSession* Session = GetSession();
	return Session && Session->GetView().Round.Front > 0 && Session->GetView().Round.Bright > Session->GetView().Round.Front;
}

void ACampaignPlayerController::StageGuns(int32 RegionId, int32 Level)
{
	if (FCampaignSession* Session = GetSession())
	{
		Session->StageGuns(RegionId, Level);
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
	}
}

FString ACampaignPlayerController::StageRecon(int32 RegionId)
{
	FString Said;
	if (FCampaignSession* Session = GetSession())
	{
		Said = Session->StageRecon(RegionId);
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
	}
	return Said;
}

void ACampaignPlayerController::StageCut(int32 RegionId, const FString& Cause, const FString& How)
{
	if (FCampaignSession* Session = GetSession())
	{
		Session->StageCut(RegionId, Cause, How);
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
	}
}

void ACampaignPlayerController::StageAgent(int32 RegionId, const FString& Mission)
{
	if (FCampaignSession* Session = GetSession())
	{
		Session->StageAgent(RegionId, Mission);
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
	}
}

void ACampaignPlayerController::StageCaught(int32 RegionId)
{
	if (FCampaignSession* Session = GetSession())
	{
		Session->StageCaught(RegionId);
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
	}
}

namespace
{
	// (Release 2; Brian, 8 December 2026 22:36Z: "i want a country icon over a spy so you can see them better and know which
	// country they are from".) Each agent on the map wears his country's flag over his hat: the player's own in a brass
	// frame, an enemy agent his hunters uncovered in its country's colour, as their bases' rims are. -TheaterAgentFlags for
	// a run.
	TAutoConsoleVariable<int32> CVarAgentFlags(
		TEXT("tc.Map.AgentFlags"), 0,
		TEXT("1 hangs each agent's country flag over his piece on the map (over his sign from high up), and the flag picks him up like his piece; 0 no flag, as before (as -TheaterAgentFlags)."));
}

bool ACampaignPlayerController::IsAgentFlagStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterAgentFlags"));
	return bAsked || CVarAgentFlags.GetValueOnGameThread() != 0;
}

const FViewAgent* ACampaignPlayerController::GetAgentInHand() const
{
	const FCampaignSession* Session = GetSession();
	return Session && AgentInHand != INDEX_NONE ? Session->GetView().Agents.FindByPredicate([this](const FViewAgent& Each) { return Each.Id == AgentInHand; }) : nullptr;
}

FString ACampaignPlayerController::GetAgentHint() const
{
	const FViewAgent* Agent = GetAgentInHand();
	if (!Agent)
	{
		return FString();
	}
	// (Ruling 169(a).) How he is sent, in the army card's own words with his time added; while he cannot be sent, the
	// rules' own reason stands there instead. (The UI director's HUD read, 22 November: the line names the piece, not a
	// man; "drag him there ... Esc puts him down" fixed the agent as one.)
	if (!Agent->Stuck.IsEmpty())
	{
		return Agent->Stuck;
	}
	// (Release 2, spycraft.ts: with GO BY NIGHT DROP chosen on the card, the right-click drops him.)
	return IsAgentDrop()
		? FString(TEXT("Right-click where the agent should be dropped tonight: at work there this month. Esc puts the piece down."))
		: FString(TEXT("Right-click where the agent should go, or drag the piece there: a month on the road. Esc puts the piece down."));
}

void ACampaignPlayerController::SetAgentDrop(bool bDrop)
{
	if (bAgentDrop != bDrop && AgentInHand != INDEX_NONE)
	{
		CampaignSounds::Play(this, TEXT("click"), 0.6f);
	}
	bAgentDrop = bDrop && CanAgentDrop();
}

bool ACampaignPlayerController::PressAgentCraft(const FString& Words)
{
	const FViewAgent* Agent = GetAgentInHand();
	if (!Agent)
	{
		return false;
	}
	const FString Want = Words.TrimStartAndEnd().ToUpper();
	if (Want == TEXT("ROAD") || Want.StartsWith(TEXT("NIGHT DROP")))
	{
		if (!CanAgentDrop())
		{
			return false;
		}
		SetAgentDrop(Want != TEXT("ROAD"));
		return true;
	}
	for (const TArray<FAgentCraft>* Chips : { &Agent->Covers, &Agent->Radios })
	{
		for (const FAgentCraft& Craft : *Chips)
		{
			if (Craft.Label.ToUpper() == Want && Craft.bOk && !Craft.bNow)
			{
				const FString Act = Craft.Act; // (kept: the order lays the view out afresh)
				SetAgentWork(Act);
				return true;
			}
		}
	}
	return false;
}

bool ACampaignPlayerController::CanAgentDrop() const
{
	const FCampaignSession* Session = GetSession();
	const FViewAgent* Agent = GetAgentInHand();
	return Session && Agent && Session->GetView().bSpyDrop && Agent->bAtWork && Agent->Stuck.IsEmpty();
}

bool ACampaignPlayerController::GetAgentInHandBox(FBox2D& OutBox) const
{
	FVector Foot = FVector::ZeroVector;
	double High = 0.0;
	FVector2D Low, Crown;
	if (AgentInHand == INDEX_NONE || !Map.IsValid() || !Map->GetAgentInHandStand(Foot, High)
		|| !ProjectWorldLocationToScreen(Foot, Low) || !ProjectWorldLocationToScreen(Foot + FVector(0.0, 0.0, High), Crown))
	{
		return false;
	}
	// (his base is about half as wide on the screen as he is tall, and the near half of it lies under his feet)
	const double Tall = FMath::Abs(Low.Y - Crown.Y);
	OutBox = FBox2D(FVector2D(Low.X - 0.5 * Tall - 6.0, FMath::Min(Low.Y, Crown.Y) - 6.0), FVector2D(Low.X + 0.5 * Tall + 6.0, FMath::Max(Low.Y, Crown.Y) + 0.3 * Tall + 6.0));
	return true;
}

bool ACampaignPlayerController::PickUpAgent(int32 AgentId)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || !Session->GetView().Agents.ContainsByPredicate([AgentId](const FViewAgent& Each) { return Each.Id == AgentId; }))
	{
		return false;
	}
	// Whatever else was in hand is put down, and no territory is being looked at: the card is his.
	PutDownArmy();
	PutDownFleet();
	StopLooking();
	SelectRegion(INDEX_NONE);
	RegionPanel.bVisible = false;
	RegionPanel.Revision = ++PanelRevision;
	AgentInHand = AgentId;
	bAgentDrop = false;
	Map->SetAgentInHand(AgentId);
	return true;
}

bool ACampaignPlayerController::PickUpAgentIn(int32 RegionId)
{
	const FCampaignSession* Session = GetSession();
	const FViewAgent* There = Session ? Session->GetView().Agents.FindByPredicate([RegionId](const FViewAgent& Each) { return Each.Region == RegionId; }) : nullptr;
	return There && PickUpAgent(There->Id);
}

void ACampaignPlayerController::PutDownAgent()
{
	if (AgentInHand == INDEX_NONE)
	{
		return;
	}
	AgentInHand = INDEX_NONE;
	bAgentHeld = false;
	bAgentDrop = false;
	if (Map.IsValid())
	{
		Map->SetAgentInHand(INDEX_NONE);
		Map->SetWatchEdge(INDEX_NONE);
	}
}

void ACampaignPlayerController::SendAgentTo(int32 RegionId)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || AgentInHand == INDEX_NONE || !Map->GetData().Regions.IsValidIndex(RegionId))
	{
		return;
	}
	Map->ReturnAgent();
	// (Release 2, spycraft.ts: with GO BY NIGHT DROP chosen on his card, he is dropped by parachute, and the rules' own
	// refusals for a drop are said, and he stays in hand.)
	const bool bDrop = IsAgentDrop();
	FString Refused;
	if (bDrop)
	{
		int32 Cost = 0, Risk = 0;
		Session->WhyNotDropAgent(AgentInHand, RegionId, Refused, Cost, Risk);
	}
	else
	{
		// (Ruling 163: an agent may go anywhere but his own province and a dormant country's ground. Where the rules
		// refuse, the reason is theirs, and he stays in hand.)
		Refused = Session->WhyNotSendAgent(AgentInHand, RegionId);
	}
	if (!Refused.IsEmpty())
	{
		Notify(Refused, 6.0);
		return;
	}
	FString Note;
	if (Session->Act(bDrop ? FString::Printf(TEXT("spy:drop:%d"), AgentInHand) : FString::Printf(TEXT("spy:send:%d"), AgentInHand), RegionId, Note))
	{
		bAgentDrop = false;
		// (Release 2, the spies thread, 22 November: he stays in hand once sent, so his card stays up with the work that
		// can be chosen where he is going: pick up, right-click, choose, in one sitting. Esc or a click puts him down. A
		// second right-click meets the rules' own refusal: he is on the road.)
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
		RefreshOrders();
	}
	if (!Note.IsEmpty())
	{
		Notify(Note, 6.0);
	}
}

void ACampaignPlayerController::SetAgentWork(const FString& Act)
{
	FCampaignSession* Session = GetSession();
	if (!Session || AgentInHand == INDEX_NONE || Act.IsEmpty())
	{
		return;
	}
	FString Note;
	if (Session->Act(Act, INDEX_NONE, Note))
	{
		ShowWar(Session->GetView(), TArray<FCorpsMove>()); // (his work changes what he sees, and so what the map shows)
	}
	if (!Note.IsEmpty())
	{
		Notify(Note, 6.0);
	}
}

void ACampaignPlayerController::StandThisMonth()
{
	FCampaignSession* Session = GetSession();
	if (!Session || ArmyRegion == INDEX_NONE || PickedCorps.Num() == 0)
	{
		return;
	}
	// (The order is the rules' own, kept in the game and so in its saves: a save moves between the two builds.)
	const bool bWas = bHandStands;
	bHandStands = Session->Stand(ArmyRegion, !bWas) == TEXT("all");
	++Tray.Revision;
	CampaignSounds::Play(this, TEXT("click"), 0.6f);
	Notify(bWas ? TEXT("The order to stand is taken back: this army waits for orders again.") : TEXT("This army stands where it is this month. NEXT ARMY passes it by until the next."), 5.0);
}

bool ACampaignPlayerController::IsStandingThisMonth() const
{
	return bHandStands && ArmyRegion != INDEX_NONE;
}

// ---- (release 2, tc.UI.HoldOrder)
void ACampaignPlayerController::HoldThisLine()
{
	FCampaignSession* Session = GetSession();
	if (!Session || ArmyRegion == INDEX_NONE || PickedCorps.Num() == 0)
	{
		return;
	}
	// (The order is the rules' own, kept in the game and so in its saves, as the order to stand is. The notice is the
	// rules' sentence: it says what ends the order where it was given.)
	const bool bWas = bHandHolds;
	FString HoldNote;
	bHandHolds = Session->Hold(ArmyRegion, !bWas, HoldNote) == TEXT("all");
	bHandStands = Session->Stands(ArmyRegion) == TEXT("all");
	++Tray.Revision;
	CampaignSounds::Play(this, TEXT("click"), 0.6f);
	if (!HoldNote.IsEmpty())
	{
		Notify(HoldNote, 6.0);
	}
}

bool ACampaignPlayerController::IsHoldingLine() const
{
	return bHandHolds && ArmyRegion != INDEX_NONE;
}
// ---- (end release 2)

void ACampaignPlayerController::AnswerEndAsk(bool bShowMe)
{
	if (!EndAsk.bVisible)
	{
		return;
	}
	EndAsk.bVisible = false;
	if (bShowMe)
	{
		NextArmy();
	}
	else
	{
		EndMonth();
	}
}

void ACampaignPlayerController::ToggleEndAskWanted()
{
	bAskAtMonthsEnd = !bAskAtMonthsEnd;
	SaveOptions();
}

void ACampaignPlayerController::ShowEndAsk()
{
	EndAsk.bVisible = true;
	EndAsk.Count = FMath::Max(GetSession() ? GetSession()->GetView().Round.Bright : 0, 1);
	EndAsk.Raised = GetSession() ? FMath::Max(GetSession()->GetView().Round.Bright - GetSession()->GetView().Round.Front, 0) : 0;
	EndAsk.Since = FPlatformTime::Seconds();
}

bool ACampaignPlayerController::IsMarchSlipShown() const
{
	// (One voice after a press.) The first lesson for an army picked up with no moves left: never the result of an
	// order, and any order to that army puts it away.
	// (not for corps inside a town: they march nowhere, this month or next, until they take the field)
	return bHandSpent && !bHandOrdered && !bMarchSlipDone && ArmyRegion != INDEX_NONE && !bBySea && !bByRail && Tray.bVisible && !Tray.bFleet && !Tray.bLook && Tray.FieldButton.IsEmpty();
}

void ACampaignPlayerController::DismissMarchSlip()
{
	if (!bMarchSlipDone)
	{
		bMarchSlipDone = true;
		SaveOptions();
		CampaignSounds::Play(this, TEXT("click"), 0.5f);
	}
}

const FMarchPlan& ACampaignPlayerController::PlanFor(int32 RegionId)
{
	if (RegionId != KeptPlanRegion)
	{
		KeptPlanRegion = RegionId;
		FCampaignSession* Session = GetSession();
		KeptPlan = (Session && RegionId != INDEX_NONE && ArmyRegion != INDEX_NONE && RegionId != ArmyRegion) ? Session->PlanMarch(PickedCorps, RegionId, HandArmy, HandArmyIds) : FMarchPlan();
	}
	return KeptPlan;
}

void ACampaignPlayerController::OpenForces()
{
	if (bPageOpen && Page.Id == TEXT("forces"))
	{
		ClosePage();
		return;
	}
	OpenPage(TEXT("forces"));
}

namespace
{
	/**
	 * The voices this computer has, by name: asked of it once, on a thread of its own, and never let go. Null until the
	 * answer is in. (Asked in the frame that first had something to say, the map stood still for as long as the speaking
	 * program took to list them: 485 to 556 ms on the Mac in the 29 runs of 23 December 2026 that opened a war, once in
	 * each, some seconds in; 365 to 829 in the player's own of November.)
	 */
	std::atomic<const TSet<FString>*> VoicesHere{ nullptr };

	void AskVoices()
	{
		static bool bAsked = false; // (the game thread's own)
		if (bAsked)
		{
			return;
		}
		bAsked = true;
		AsyncThread([]()
		{
			TSet<FString>* const Names = new TSet<FString>();
			FString Listed, Errors;
			int32 Code = 0;
			if (PLATFORM_MAC && FPlatformProcess::ExecProcess(TEXT("/usr/bin/say"), TEXT("-v ?"), &Code, &Listed, &Errors))
			{
				TArray<FString> Lines;
				Listed.ParseIntoArrayLines(Lines);
				for (const FString& Line : Lines)
				{
					// A line reads "Anna                de_DE    # Hallo! Ich heisse Anna.": the name is what stands before the language.
					int32 Hash = INDEX_NONE;
					FString Left = Line.FindChar(TEXT('#'), Hash) ? Line.Left(Hash) : Line;
					Left.TrimEndInline();
					int32 Space = INDEX_NONE;
					if (Left.FindLastChar(TEXT(' '), Space))
					{
						Names->Add(Left.Left(Space).TrimEnd());
					}
				}
			}
			VoicesHere.store(Names);
		}, 0, TPri_Lowest);
	}

	/** True if the computer has this voice. (It lists some by a longer name: "Daniel (English (UK))".) */
	bool HasVoice(const FString& Name)
	{
		const TSet<FString>* const Here = VoicesHere.load();
		if (!Here)
		{
			return false;
		}
		const FString Longer = Name + TEXT(" (");
		for (const FString& Had : *Here)
		{
			if (Had == Name || Had.StartsWith(Longer))
			{
				return true;
			}
		}
		return false;
	}

	/** A card's heading as it is said aloud: not shouted in capitals, and its dots read as pauses. */
	FString HeadingAloud(const FString& Heading)
	{
		FString Said = Heading;
		Said.ReplaceInline(TEXT("\u00B7"), TEXT(","));
		Said.ReplaceInline(TEXT("  ,"), TEXT(","));
		Said.ReplaceInline(TEXT(" ,"), TEXT(","));
		if (Said.Equals(Said.ToUpper(), ESearchCase::CaseSensitive) && Said.Len() > 1)
		{
			Said = Said.Left(1) + Said.Mid(1).ToLower();
		}
		return Said;
	}

	/** The voice an army of this country answers in: one that speaks its language, where the computer has one. */
	FString VoiceOfNation(const FString& Tag)
	{
		static const TMap<FString, FString> ByNation = {
			{ TEXT("GER"), TEXT("Anna") }, { TEXT("FRA"), TEXT("Jacques") }, { TEXT("VIC"), TEXT("Jacques") }, { TEXT("ITA"), TEXT("Alice") },
			{ TEXT("SOV"), TEXT("Milena") }, { TEXT("POL"), TEXT("Zosia") }, { TEXT("NED"), TEXT("Xander") }, { TEXT("BEL"), TEXT("Ellen") },
			{ TEXT("SWE"), TEXT("Alva") }, { TEXT("NOR"), TEXT("Nora") }, { TEXT("DEN"), TEXT("Sara") }, { TEXT("FIN"), TEXT("Satu") },
			{ TEXT("HUN"), TEXT("Tünde") }, { TEXT("ROM"), TEXT("Ioana") }, { TEXT("YUG"), TEXT("Lana") }, { TEXT("BUL"), TEXT("Daria") },
			{ TEXT("GRE"), TEXT("Melina") }, { TEXT("TUR"), TEXT("Yelda") }, { TEXT("ESP"), TEXT("Mónica") }, { TEXT("POR"), TEXT("Joana") },
			{ TEXT("USA"), TEXT("Samantha") },
		};
		const FString* Found = ByNation.Find(Tag);
		return Found ? *Found : FString(TEXT("Daniel"));
	}

	/** A year as it is said aloud: "nineteen forty". */
	FString YearAloud(const FString& Year)
	{
		static const TCHAR* Ones[] = { TEXT(""), TEXT("-one"), TEXT("-two"), TEXT("-three"), TEXT("-four"), TEXT("-five"), TEXT("-six"), TEXT("-seven"), TEXT("-eight"), TEXT("-nine") };
		const int32 Number = FCString::Atoi(*Year);
		if (Number >= 1930 && Number <= 1949)
		{
			return FString::Printf(TEXT("Nineteen %s%s"), Number < 1940 ? TEXT("thirty") : TEXT("forty"), Ones[Number % 10]);
		}
		return Year;
	}
}

void ACampaignPlayerController::PlayBriefing()
{
	FCampaignSession* Session = GetSession();
	if (!Session)
	{
		return;
	}
	FString Nation, Date;
	const TArray<FNewsCard> Stops = Session->Briefing(Nation, Date);
	if (Stops.Num() > 0)
	{
		PlayNewsreel(Date, Stops, 1);
	}
}

void ACampaignPlayerController::PlayYearCard(const FYearCard& Year)
{
	if (!Year.bValid)
	{
		return;
	}
	PlayNewsreel(Year.Year, TArray<FNewsCard>(), 2);
	Newsreel.Year = Year;
	Speak(YearAloud(Year.Year) + TEXT(". ") + HeadingAloud(Year.Title), TEXT("Daniel"), 160, 2);
}

/**
 * Where a view of "the whole map" looks. Europe's own middle, as it always has; but on the whole world with the far side
 * (release 2) the map has no one middle, and Japan's month is not told over Europe: there it is the player's own capital.
 */
static FVector2D WideViewMiddle(const FCampaignMapData& Data, const FString& Human)
{
	if (Data.bFar && !Human.IsEmpty())
	{
		for (const FCampaignRegion& Region : Data.Regions)
		{
			if (Region.bCapital && Region.Owner == Human)
			{
				return Region.Center;
			}
		}
	}
	return FVector2D(Data.Width * 0.5, Data.Height * 0.48);
}

void ACampaignPlayerController::PlayNewsreel(const FString& Date, const TArray<FNewsCard>& Cards, int32 Kind)
{
	ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn());
	if (!Eye || !Map.IsValid() || (Cards.Num() == 0 && Kind != 2))
	{
		return;
	}
	PutDownArmy();
	PutDownFleet();
	SelectRegion(INDEX_NONE);
	Newsreel = FNewsreelShow();
	Newsreel.bOn = true;
	Newsreel.Date = Date;
	Newsreel.Cards = Cards;
	Newsreel.Index = -1;
	Newsreel.Kind = Kind;
	Newsreel.Until = FPlatformTime::Seconds() + (Kind == 2 ? 7.0 : Kind == 1 ? 3.0 : 3.4); // the title, while the band plays
	// The great moments are told when the reel is over.
	HeldAnnouncements = Announcements;
	Announcements.Reset();
	ReelReturnFocus = Eye->GetFocus();
	ReelReturnZoom = Eye->GetZoom();
	ReelReturnYaw = Eye->GetYaw();
	if (Kind == 0)
	{
		// The month's newsreel is film: black and white, and its title is shown over the whole map.
		Eye->SetNewsreel(true);
		const FCampaignMapData& Data = Map->GetData();
		const FVector2D Wide = WideViewMiddle(Data, GetPlayerTag());
		Eye->GoTo(Map->MapToWorld(Wide.X, Wide.Y), 0.92f);
		CampaignSounds::Play(this, TEXT("newsreel"), 0.6f);
	}
	else if (Kind == 1)
	{
		// The opening flight is in colour, and begins by rising from where the view stands.
		Eye->GoTo(ReelReturnFocus, FMath::Min(ReelReturnZoom + 0.16f, 0.9f));
	}
	else
	{
		CampaignSounds::Play(this, TEXT("stamp"), 0.5f);
	}
}

void ACampaignPlayerController::NextNewsCard()
{
	if (!Newsreel.bOn)
	{
		return;
	}
	++Newsreel.Index;
	if (!Newsreel.Cards.IsValidIndex(Newsreel.Index))
	{
		EndNewsreel();
		return;
	}
	const FNewsCard& Card = Newsreel.Cards[Newsreel.Index];
	// Long enough to be read out, and never rushed. (And a card stays until the voice has finished it: PlayerTick.)
	Newsreel.Until = FPlatformTime::Seconds() + (Newsreel.Kind == 1 ? FMath::Clamp(2.6 + Card.Text.Len() / 15.0, 5.5, 13.0) : FMath::Clamp(2.2 + Card.Text.Len() / 13.5, 5.5, 16.0));
	if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
	{
		const FCampaignMapData& Data = Map->GetData();
		if (Newsreel.Kind == 1)
		{
			Eye->SetHeading(Card.Turn);
		}
		if (Data.Regions.IsValidIndex(Card.Region))
		{
			const FVector2D At = Data.Regions[Card.Region].Center;
			Eye->GoTo(Map->MapToWorld(At.X, At.Y), Newsreel.Kind == 1 ? Card.Zoom : 0.36f);
		}
		else
		{
			const FVector2D Wide = WideViewMiddle(Data, GetPlayerTag());
			Eye->GoTo(Map->MapToWorld(Wide.X, Wide.Y), 0.8f);
		}
	}
	if (Newsreel.Kind == 0)
	{
		CampaignSounds::Play(this, TEXT("projector"), 0.35f);
		Narrate(Card.Text);
	}
	else
	{
		CampaignSounds::Play(this, TEXT("tick"), 0.5f, 0.8f);
		// The opening flight is told by a radio voice, a little slower than the newsreels.
		Speak(Card.Title.IsEmpty() ? Card.Text : HeadingAloud(Card.Title) + TEXT(". ") + Card.Text, TEXT("Daniel"), 172, 2);
	}
}

void ACampaignPlayerController::EndNewsreel()
{
	if (!Newsreel.bOn)
	{
		return;
	}
	Newsreel.bOn = false;
	HushNarrator();
	if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
	{
		Eye->SetNewsreel(false);
		if (Newsreel.Kind == 1)
		{
			Eye->SetHeading(ReelReturnYaw);
		}
		else
		{
			Eye->RotateBy(ReelReturnYaw - Eye->GetYaw()); // back the way the player was facing
		}
		Eye->GoTo(ReelReturnFocus, ReelReturnZoom);
	}
	Announcements = HeldAnnouncements;
	HeldAnnouncements.Reset();
	if (Newsreel.Kind == 2 && WaitingReel.Num() > 0)
	{
		// The year's title card has gone by: now the month's newsreel that waited behind it.
		const TArray<FNewsCard> Reel = MoveTemp(WaitingReel);
		WaitingReel.Reset();
		PlayNewsreel(WaitingReelDate, Reel);
		return;
	}
	if (Announcements.Num() > 0)
	{
		CampaignSounds::Play(this, Announcements[0].bGood ? TEXT("victory") : TEXT("defeat"), 0.55f);
	}
}

void ACampaignPlayerController::ToggleNewsreels()
{
	bNewsreels = !bNewsreels;
	if (!bNewsreels)
	{
		EndNewsreel();
	}
	Notify(bNewsreels ? TEXT("Newsreels on: the month's great stories are shown when it ends.") : TEXT("Newsreels off. Press K to bring them back."), 4.0);
	SaveOptions();
}

void ACampaignPlayerController::Narrate(const FString& Words)
{
	// The stories are read by the computer's own voice, and a new story cuts the last one short.
	Speak(Words, TEXT("Daniel"), 182, 2);
}

void ACampaignPlayerController::Speak(const FString& Words, const FString& Voice, int32 Rate, int32 Cut)
{
	if (Cut >= 2)
	{
		HushNarrator();
	}
	// Not while pictures are being taken, nor with the voice or the sound off. ("-TheaterVoiceTo=<folder>" has every
	// line written there as a sound file instead of spoken, pictures or no: a way to check the voice in silence.)
	FString ToFolder;
	const bool bToFiles = FParse::Value(FCommandLine::Get(), TEXT("TheaterVoiceTo="), ToFolder);
	if (!bNarrator || Words.TrimStartAndEnd().IsEmpty() || FParse::Param(FCommandLine::Get(), TEXT("TheaterQuiet")) || (!bToFiles && (bScripted || !CampaignSounds::IsOn())))
	{
		return;
	}
	FVoiceLine Line;
	Line.Words = Words;
	Line.Voice = Voice;
	Line.Rate = Rate;
	if (Cut == 1)
	{
		StopSpeaking();
		VoiceQueue.Insert(Line, 0);
	}
	else
	{
		VoiceQueue.Add(Line);
	}
	// (nobody waits for a long queue of old remarks)
	while (VoiceQueue.Num() > 4)
	{
		VoiceQueue.RemoveAt(Cut == 1 ? 1 : 0);
	}
	PumpVoice();
}

void ACampaignPlayerController::PumpVoice()
{
	// (The voices are asked for with the first frame, well before the first word; a word that comes sooner waits for them.)
	if (bNarrator)
	{
		AskVoices();
	}
	if (VoiceQueue.Num() == 0 || IsSpeaking() || !VoicesHere.load())
	{
		return;
	}
	const FVoiceLine Line = VoiceQueue[0];
	VoiceQueue.RemoveAt(0);
#if PLATFORM_MAC
	// The words go by way of a file, so that nothing in them can be taken for an instruction to the program.
	const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Voice"));
	IFileManager::Get().MakeDirectory(*Folder, true);
	const FString File = Folder / TEXT("line.txt");
	FString Said = Line.Words;
	Said.ReplaceInline(TEXT("\n"), TEXT(" "));
	Said.ReplaceInline(TEXT("[["), TEXT(" ")); // (the speaking program reads double brackets as commands to itself)
	Said.ReplaceInline(TEXT("]]"), TEXT(" "));
	if (!FFileHelper::SaveStringToFile(Said, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		return;
	}
	// A voice the computer has not got is replaced by the narrator's, and failing that by whatever it speaks with.
	const FString Voice = HasVoice(Line.Voice) ? Line.Voice : HasVoice(TEXT("Daniel")) ? FString(TEXT("Daniel")) : FString();
	FString Arguments = FString::Printf(TEXT("%s-r %d -f \"%s\""), Voice.IsEmpty() ? TEXT("") : *FString::Printf(TEXT("-v \"%s\" "), *Voice), Line.Rate, *File);
	FString ToFolder;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterVoiceTo="), ToFolder))
	{
		IFileManager::Get().MakeDirectory(*ToFolder, true);
		Arguments += FString::Printf(TEXT(" -o \"%s\""), *(ToFolder / FString::Printf(TEXT("%02d-%s.aiff"), ++VoiceCount, Voice.IsEmpty() ? TEXT("voice") : *Voice)));
		UE_LOG(LogTheater, Display, TEXT("Voice %d (%s, %d words a minute): %s"), VoiceCount, *Voice, Line.Rate, *Said.Left(120));
	}
	Narrator = FPlatformProcess::CreateProc(TEXT("/usr/bin/say"), *Arguments, true, true, true, nullptr, 0, nullptr, nullptr);
#endif
}

bool ACampaignPlayerController::IsSpeaking()
{
	return Narrator.IsValid() && FPlatformProcess::IsProcRunning(Narrator);
}

void ACampaignPlayerController::StopSpeaking()
{
	if (Narrator.IsValid())
	{
		if (FPlatformProcess::IsProcRunning(Narrator))
		{
			FPlatformProcess::TerminateProc(Narrator);
		}
		FPlatformProcess::CloseProc(Narrator);
		Narrator.Reset();
	}
}

void ACampaignPlayerController::HushNarrator()
{
	VoiceQueue.Reset();
	StopSpeaking();
}

void ACampaignPlayerController::SpeakAdviser()
{
	// The staff officer says the next of his first steps aloud, as it is written on his card.
	static const TCHAR* Steps[5] = {
		TEXT("Pick up an army. Click one of your flags."),
		TEXT("Now send it. Right-click where it should go."),
		TEXT("Look at a province. Click any ground to see what it holds."),
		TEXT("Open an airfield or a fleet. Click one to see your air groups and your ships."),
		TEXT("When your orders are given, end the month."),
	};
	if (!Adviser.bOn || Newsreel.bOn)
	{
		return;
	}
	for (int32 Step = 0; Step < 5; ++Step)
	{
		if (!Adviser.bDone[Step])
		{
			Speak(Steps[Step], TEXT("Daniel"), 176, 0);
			return;
		}
	}
}

void ACampaignPlayerController::SpeakLesson(const FLessonNote& Note)
{
	// (Rules 84.3.3; the design director's brief: "the same notes in the 3D game from the same list, read aloud by the
	// built-in voice when the voice is on". The deed line is read last.) A tip is its one line; the closing note its
	// heading and sentences. Each part ends as a sentence does, so that the voice stops between them.
	FString Words;
	auto Add = [&Words](const FString& Part)
	{
		const FString Said = Part.TrimStartAndEnd();
		if (Said.IsEmpty())
		{
			return;
		}
		Words += (Words.IsEmpty() ? TEXT("") : TEXT(" ")) + Said;
		if (!Said.EndsWith(TEXT(".")) && !Said.EndsWith(TEXT("?")) && !Said.EndsWith(TEXT("!")) && !Said.EndsWith(TEXT(":")))
		{
			Words += TEXT(".");
		}
	};
	if (Note.Kind != TEXT("tip"))
	{
		Add(Note.Head);
	}
	Add(Note.Text);
	if (Note.Kind == TEXT("lesson"))
	{
		Add(Note.Deed);
	}
	// (A note is said at once, cutting short whatever was being said; the lines waiting keep their turn after it.)
	Speak(Words, TEXT("Daniel"), 176, 1);
}

bool ACampaignPlayerController::IsFrameHidden() const
{
	// ("-TheaterNoFrame" takes a run's pictures with the frame put away)
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterNoFrame"));
	return bFrameHidden || bAsked;
}

void ACampaignPlayerController::ToggleFrame()
{
	// (only over the table itself: a page, the face-off or a newsreel is not put away)
	if (!bFrameHidden && (!IsMapShown() || FaceOff.bVisible || bWatching || SeaCard.bVisible))
	{
		return;
	}
	bFrameHidden = !bFrameHidden;
	FrameHintUntil = bFrameHidden ? FPlatformTime::Seconds() + 3.0 : 0.0;
}

void ACampaignPlayerController::EndRaidLook()
{
	const bool bGlides = RaidLook.Stage >= 2;
	RaidLook.Stage = 0;
	// (a moment at the front, and the tour of a month, have their own slow travel and give it back themselves)
	if (bGlides && !bMomentOn && MomentGlideUntil <= 0.0 && !bSmoothGlide)
	{
		if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
		{
			Eye->SetGlide(0.0f);
		}
	}
}

void ACampaignPlayerController::EyeOnRaid()
{
	if (RaidLook.Stage == 0)
	{
		return;
	}
	ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn());
	const double Since = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) - RaidLook.Since;
	// His own hand on the map, a page, or another moment that sends the eye elsewhere: it is theirs from then on.
	if (!Eye || Eye->GetMoves() != RaidLook.Moves || bWatching || bMomentOn || IsCardUp() || Since > 9.0)
	{
		EndRaidLook();
		return;
	}
	if (Since < 0.0)
	{
		return;
	}
	// (release 2, tc.Map.TrueFight) Its result has been told: the eye goes back to where he had it.
	if (RaidLook.Stage == 3)
	{
		if (Since > 2.8)
		{
			EndRaidLook();
			return;
		}
		Eye->SetGlide(static_cast<float>(FMath::Lerp(0.2, 2.2, FMath::SmoothStep(0.0, 1.2, Since))));
		Eye->GoTo(RaidLook.Home, RaidLook.HomeZoom);
		RaidLook.Moves = Eye->GetMoves();
		return;
	}
	if (RaidLook.bFight)
	{
		// (a battle is on already: there in little more than a second, off softly all the same)
		Eye->SetGlide(static_cast<float>(FMath::Lerp(0.4, 2.8, FMath::SmoothStep(0.0, 0.9, Since))));
		Eye->GoTo(RaidLook.Place, RaidLook.Zoom);
		RaidLook.Moves = Eye->GetMoves();
		return;
	}
	// It sets off slowly and settles slowly, and is there about a second before the first bombs strike.
	RaidLook.Stage = 2;
	Eye->SetGlide(static_cast<float>(FMath::Lerp(0.15, 1.9, FMath::SmoothStep(0.0, 1.5, Since))));
	// (sent again every frame: near the map's north and south edges the eye may go only as far as its height allows)
	Eye->GoTo(RaidLook.Place, RaidLook.Zoom);
	RaidLook.Moves = Eye->GetMoves();
}

void ACampaignPlayerController::StartMoment(int32 RegionId)
{
	ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn());
	if (!Eye || !Map.IsValid() || !Map->GetData().Regions.IsValidIndex(RegionId) || bMomentOn)
	{
		return;
	}
	bMomentOn = true;
	MomentHome = Eye->GetFocus();
	MomentHomeZoom = Eye->GetZoom();
	MomentUntil = FPlatformTime::Seconds() + 3.2;
	const FVector2D Place = Map->GetData().Regions[RegionId].Center;
	// Down to the front: low over the place, where the smoke of the battle is still rising. It goes down in about a
	// second, not at the snap of an ordinary move.
	Eye->SetGlide(2.6f);
	MomentGlideUntil = 0.0;
	Eye->GoTo(Map->MapToWorld(Place.X, Place.Y, 0.0), FMath::Min(Eye->GetZoom(), 0.2f));
}

void ACampaignPlayerController::EndMoment()
{
	if (!bMomentOn)
	{
		return;
	}
	bMomentOn = false;
	// The eye is handed back where it was, and as high, at the same unhurried pace; then it is quick again.
	if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
	{
		Eye->GoTo(MomentHome, MomentHomeZoom);
		MomentGlideUntil = FPlatformTime::Seconds() + 1.5;
	}
}

void ACampaignPlayerController::ToggleDayNight()
{
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ACampaignEnvironment> It(World); It; ++It)
		{
			const int32 Now = It->NextTimeKeeping();
			Notify(Now == 0 ? TEXT("Day and night go by in the room again.") : Now == 1 ? TEXT("Held at day. Press T again for night.") : TEXT("Held at night, by lamplight. Press T again to let the day run."), 4.0);
		}
	}
	SaveOptions();
}

bool ACampaignPlayerController::IsWealthShown() const
{
	return Map.IsValid() && Map->IsWealthShown();
}

void ACampaignPlayerController::ToggleWealth()
{
	FCampaignSession* Session = GetSession();
	if (!Map.IsValid() || !Session)
	{
		return;
	}
	// One key steps through the views of the map: as it is, the countries in flat colour, by wealth, by friend and
	// foe, and (release 1) the admiral's chart.
	const int32 Now = bChartView ? 4 : Map->IsWealthShown() ? 2 : Map->AreSidesShown() ? 3 : Map->AreColoursFlat() ? 1 : 0;
	const int32 Next = (Now + 1) % 5;
	Map->SetFlatColours(Next == 1);
	Map->ShowWealth(Next == 2);
	Map->ShowSides(Next == 3, Session->GetView().RegionStanding);
	bChartView = Next == 4;
	CampaignSounds::Play(this, TEXT("click"), 0.5f);
	// (where this game keeps no fog at sea, every sea is in full view and the chart has nothing to veil)
	const bool bFogAtSea = Session->GetView().SeaSearch.ContainsByPredicate([](int32 Level) { return Level < 3; });
	Notify(Next == 1 ? TEXT("Flat colors: every country painted whole in its own color. Press Y for the wealth view.")
		: Next == 2 ? TEXT("The wealth view: the deeper the gold, the more a province pays. Press Y for friend and foe.")
		: Next == 3 ? TEXT("Friend and foe: your own ground green, your allies' blue, your enemies' red. Press Y for the admiral's chart.")
		: Next == 4 ? (bFogAtSea ? TEXT("The admiral's chart: a sea you have not searched lies under a veil, a lighter one where the search is thin, and a red ring marks where enemy ships were last seen. Press Y to put it away.")
			: TEXT("The admiral's chart: every sea is in full view in this campaign, so there is nothing to veil. Press Y to put it away."))
		: TEXT("The map as it is: each country's color a stain over its own ground."), 6.0);
}

// ---- (Rules 84.3.3) FIRST COMMAND: the staff's notes ---------------------------------------------------------------
// The rules say which note is on the desk, and stamp the lessons his deeds earn (campaign-bridge.ts, lessonNow): the
// game keeps only what is on the screen. A note comes, slides in, and stays where it came until it goes; when its
// deed is done the DONE stamp lands on it and it stays two seconds at most (a click sends it at once); then the next
// comes. A deed done while another note is up earns its stamp quietly, as in the browser.

void ACampaignPlayerController::ResetLessons()
{
	Lessons = FLessonDesk();
	LessonNote = LessonGone = LessonLaid = FLessonNote();
	bArmsNote = false; // (release 2, tc.UI.BuildDoor: the note on tanks and planes)
	ArmsTriedTurn = INDEX_NONE;
	bLessonNote = bLessonLaid = bLessonsDue = bOpeningCardOwed = bLessonStampOwed = bLessonGoneStamped = bLessonNoteHidden = bArsenalStrip = bArsenalStripPutAway = false;
	bLessonLaidSpoken = false;
	if (bLessonGuideOpen)
	{
		bLessonGuideOpen = false;
		++LessonGuideRevision;
	}
	++LessonArrival;
	LessonCameAt = 0.0;
	LessonGoneAt = LessonStampAt = -1.0;
	LessonStampUntil = 0.0;
	LessonMomentKey = 0;
	LessonDeedsOwed.Reset();
	LessonActsOwed.Reset();
	LessonAim = FLessonAim();
	if (!GroundAimLaid.IsEmpty() && Map.IsValid())
	{
		Map->ShowPointer(TArray<FVector>(), TArray<FColor>());
	}
	GroundAimLaid.Reset();
}

bool ACampaignPlayerController::IsLessonQuiet() const
{
	// (the browser's quiet(): nothing while the other nations move, a film runs, the map is not his to look at, the
	// GUIDE is open, or the card lesson 1 lies on is still to open)
	return !IsMapShown() || bWatching || Announcements.Num() > 0 || WarPrompt.bVisible || bMomentOn || bOpeningCardOwed || BriefingAt > 0.0
		|| bLessonGuideOpen || (Document.bValid && Document.Title == TEXT("How to play"));
}

bool ACampaignPlayerController::HasLessonNote() const
{
	return bLessonNote && !IsLessonQuiet() && FPlatformTime::Seconds() >= LessonCameAt;
}

double ACampaignPlayerController::GetLessonAge() const
{
	return FPlatformTime::Seconds() - LessonCameAt;
}

double ACampaignPlayerController::GetLessonStampAge() const
{
	return LessonStampAt < 0.0 ? -1.0 : FPlatformTime::Seconds() - LessonStampAt;
}

bool ACampaignPlayerController::GetLessonLeaving(FLessonNote& Out, float& Faded) const
{
	const double Since = FPlatformTime::Seconds() - LessonGoneAt;
	if (LessonGoneAt < 0.0 || Since >= 0.11 || IsLessonQuiet())
	{
		return false;
	}
	Out = LessonGone;
	Faded = static_cast<float>(FMath::Clamp(Since / 0.11, 0.0, 1.0));
	return true;
}

void ACampaignPlayerController::LessonPageChanged()
{
	// (Lesson 1's deed is the card it lay on put down: by GIVE ORDERS, Enter, TOUR THE MAP or a line's pin, trap 7.)
	if (bLessonLaid && !LessonCardOpen())
	{
		bLessonLaid = false;
		LessonDeedsOwed.Emplace(TEXT("card"), true);
	}
	bLessonsDue = true;
	// (Asked at once where no order is being answered, so that lesson 1 is on the month card as it first opens.)
	if (Afterwards.Num() == 0 && !IsAnswering() && !Opening.bVisible)
	{
		AskLessons();
	}
}

void ACampaignPlayerController::AskLessons()
{
	bLessonsDue = false;
	FCampaignSession* Session = GetSession();
	if (!Session || Session->GetView().Human.IsEmpty())
	{
		LessonDeedsOwed.Reset();
		LessonActsOwed.Reset();
		if (bLessonNote)
		{
			LessonGone = LessonNote;
			bLessonGoneStamped = false;
			LessonGoneAt = FPlatformTime::Seconds();
			bLessonNote = false;
		}
		return;
	}
	// (release 2, field notes: NOTES OFF pressed in a battle turned the staff notes off; one switch, so the map's go too,
	// and the Guide shows them off and turns both on again)
	if (FieldNotesStore::TakeOffAsked())
	{
		LessonActsOwed.Insert(FString(TEXT("off")), 0);
	}
	// (and the practice battle's STAFF NOTES FROM THE FIRST turned them on from the first: the map's on too)
	else if (FieldNotesStore::TakeOnAsked())
	{
		// ("field": notes he had switched off are on again; an ordinary war of his is not taught from the first lesson for it)
		LessonActsOwed.Insert(FString(TEXT("field")), 0);
	}
	// What is owed first, in the order it was done; then the desk as the screen stands now. Every lesson stamped on
	// the way is gathered, for the note on the screen to take its stamp. (Lesson 10's note says its words for the
	// ARSENAL while the ARSENAL is open: the UI director, build 1640. Behind the one BUILD door, tc.UI.BuildDoor, that room
	// is THE HOME FRONT.)
	Session->SetLessonPageOpen(bArsenalOpen || (IsBuildDoorStyle() && IsHomeFrontOpen()));
	TArray<FString> Stamped;
	FLessonDesk Desk;
	for (const TPair<FString, bool>& Deed : LessonDeedsOwed)
	{
		if (Session->LessonDeed(Deed.Key, Deed.Value, Desk))
		{
			Stamped.Append(Desk.Stamped);
		}
	}
	LessonDeedsOwed.Reset();
	for (const FString& Act : LessonActsOwed)
	{
		if (Session->LessonAct(Act, LessonCardOpen(), PickedCorps, Desk))
		{
			Stamped.Append(Desk.Stamped);
		}
	}
	LessonActsOwed.Reset();
	if (!Session->LessonNow(LessonCardOpen(), PickedCorps, Desk))
	{
		return;
	}
	Stamped.Append(Desk.Stamped);
	Desk.Stamped = MoveTemp(Stamped);
	TakeLessons(Desk);
	RefreshLessonGuide(); // (the Guide's list, if it is open, as the notebook now stands)
}

void ACampaignPlayerController::TakeLessons(const FLessonDesk& Desk)
{
	const double Now = FPlatformTime::Seconds();
	Lessons = Desk;
	// Lesson 1 lies on the month card while it is open, and nowhere else.
	bLessonLaid = Desk.bLaid && LessonCardOpen();
	if (bLessonLaid)
	{
		LessonLaid = Desk.Laid;
	}
	// The stamp lands on the note he is reading, if its deed is the one done. One earned while the screen is not his
	// (END THE MONTH's, read once the others have moved: trap 2) waits with its note until his month is back.
	if (bLessonNote && LessonStampUntil <= 0.0 && LessonNote.Kind == TEXT("lesson") && Desk.Stamped.Contains(LessonNote.Id))
	{
		bLessonStampOwed = true;
	}
	if (bLessonStampOwed)
	{
		if (IsLessonQuiet() || bLessonNoteHidden)
		{
			return;
		}
		bLessonStampOwed = false;
		LessonStampAt = Now;
		LessonStampUntil = Now + 2.0;
		CampaignSounds::Play(this, TEXT("stamp"), 0.6f);
		return;
	}
	if (LessonStampUntil > 0.0)
	{
		return; // (the stamped note stays until its two seconds are up or it is clicked away; the next waits)
	}
	ShowDeskNote(Now);
}

void ACampaignPlayerController::ShowDeskNote(double Now, bool bWasStamped)
{
	// (Release 2, tc.UI.BuildDoor: the note on tanks and planes stands where the rules have no note of their own on the desk.)
	const bool bNext = Lessons.bNote || bArmsNote;
	const FLessonNote& Next = Lessons.bNote ? Lessons.Note : ArmsNote;
	const bool bSame = bLessonNote && bNext && Next.Kind == LessonNote.Kind && Next.Id == LessonNote.Id;
	if (bSame)
	{
		LessonNote = Next; // (its words may name another place now; it stays where it stands)
		return;
	}
	if (bLessonNote)
	{
		// The note on the desk fades out over 110 ms, and the next slides in after it: a stamped one with its stamp.
		LessonGone = LessonNote;
		bLessonGoneStamped = bWasStamped && LessonNote.Kind == TEXT("lesson");
		LessonGoneAt = Now;
		bLessonNote = false;
	}
	if (bNext)
	{
		LessonNote = Next;
		bLessonNote = true;
		++LessonArrival;
		LessonCameAt = LessonGoneAt >= 0.0 && Now - LessonGoneAt < 0.11 ? LessonGoneAt + 0.11 : Now;
	}
}

void ACampaignPlayerController::PressLesson(const FString& Action)
{
	CampaignSounds::Play(this, TEXT("click"), 0.5f);
	if (Action == TEXT("send"))
	{
		// (Ruling 147: a click on a stamped note sends it at once.)
		if (LessonStampUntil > 0.0)
		{
			LessonStampUntil = FPlatformTime::Seconds();
		}
		return;
	}
	// (Release 2, tc.UI.BuildDoor) The note on tanks and planes is the game's own, not one of the rules' ten: CLOSE puts it
	// away here, and nothing is sent.
	if (bArmsNote && bLessonNote && LessonNote.Id == ArmsNote.Id)
	{
		bArmsNote = false;
		ShowDeskNote(FPlatformTime::Seconds());
		return;
	}
	LessonActsOwed.Add(Action);
	bLessonsDue = true;
	if (IsArsenalStrip() && (Action == TEXT("later") || Action == TEXT("close") || Action == TEXT("tip")))
	{
		// (he asked: the arsenal closes up)
		bArsenalStrip = false;
		bArsenalStripPutAway = true;
	}
	if (Afterwards.Num() == 0 && !IsAnswering())
	{
		AskLessons();
	}
}

void ACampaignPlayerController::GetLessonKeepClear(TArray<FBox2D>& Out) const
{
	Out.Reset();
	const FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid())
	{
		return;
	}
	// A flag of his on the screen, cloth and plate, as GetColoursOnScreen boxes every flag; where none stands, the
	// middle of its province.
	auto FlagIn = [this, Session, &Out](int32 Region)
	{
		if (!Map->GetData().Regions.IsValidIndex(Region))
		{
			return;
		}
		FVector Middle;
		double Radius = 0.0;
		FVector2D At, Top;
		const AArmyPiece* Piece = Map->FindPiece(Region, Session->GetView().Human);
		if (Piece && Piece->GetColours(Middle, Radius) && PlayerCameraManager && ProjectWorldLocationToScreen(Middle, At)
			&& ProjectWorldLocationToScreen(Middle + PlayerCameraManager->GetCameraRotation().Quaternion().GetUpVector() * Radius, Top))
		{
			const double Half = FMath::Clamp(FVector2D::Distance(At, Top) * 0.8, 6.0, 90.0) + 6.0;
			Out.Add(FBox2D(At - FVector2D(Half, Half * 0.75 + 12.0), At + FVector2D(Half, Half * 1.35)));
			return;
		}
		const FVector2D Center = Map->GetData().Regions[Region].Center;
		if (ProjectWorldLocationToScreen(Map->MapToWorld(Center.X, Center.Y), At))
		{
			Out.Add(FBox2D(At - FVector2D(30.0, 40.0), At + FVector2D(30.0, 30.0)));
		}
	};
	if (ArmyRegion != INDEX_NONE)
	{
		FlagIn(ArmyRegion);
	}
	if (bLessonNote && LessonNote.Region != INDEX_NONE)
	{
		FlagIn(LessonNote.Region);
	}
	// (and what the pointer frames on the ground, which the note must never cover either)
	if (LessonAim.Kind == FLessonAim::Ground)
	{
		Out.Add(LessonAim.Box);
	}
}

// ---- (Rules 84.3.3; the art director's first-hour brief, section 3) The pointer -----------------------------------
// The one thing the note points at, for the lesson on the desk and where he stands now (firsthour.ts, target()): on a
// card only the card's own way to the deed, never a thing the card covers (trap 9); otherwise a button by its name,
// a flag of his, or the lit ground nearest the army in hand. On the map it is laid on the ground (ShowPointer).

namespace
{
	/** (lessons.ts, BOMBING) The raids that earn lesson 9: "Fight for the sky" is not one of them (trap 8). */
	bool IsBombingRaid(const FString& Kind)
	{
		static const TCHAR* const Bombing[] = { TEXT("bomb"), TEXT("night"), TEXT("ground"), TEXT("line"), TEXT("town"), TEXT("harbour"), TEXT("strike"), TEXT("fleet") };
		for (const TCHAR* Each : Bombing)
		{
			if (Kind == Each)
			{
				return true;
			}
		}
		return false;
	}
}

bool ACampaignPlayerController::PieceBoxOnScreen(const AArmyPiece* Piece, FBox2D& Out) const
{
	Out = FBox2D(ForceInit);
	if (!Piece || Piece->IsHidden() || !PlayerCameraManager)
	{
		return false;
	}
	// The whole piece, from the pole's tip to the base (the brief): the base's round on the ground, and the flag over
	// it where it flies one.
	const FQuat Eye = PlayerCameraManager->GetCameraRotation().Quaternion();
	const FVector Right = Eye.GetRightVector(), Up = Eye.GetUpVector();
	const FVector Along = FVector::CrossProduct(Right, FVector::UpVector).GetSafeNormal();
	const FVector Base = Piece->GetActorLocation();
	const double Round = FMath::Max(Piece->GetBaseRadius() * Piece->GetActorScale3D().X, 1.0);
	TArray<FVector, TInlineAllocator<8>> Points;
	Points.Add(Base + Right * Round);
	Points.Add(Base - Right * Round);
	Points.Add(Base + Along * Round);
	Points.Add(Base - Along * Round);
	FVector Middle;
	double Cloth = 0.0;
	if (Piece->GetColours(Middle, Cloth))
	{
		Points.Add(Middle + Up * (Cloth * 0.8) + Right * (Cloth * 0.7));
		Points.Add(Middle + Up * (Cloth * 0.8) - Right * (Cloth * 0.7));
	}
	else
	{
		Points.Add(Base + FVector::UpVector * (Round * 2.0));
	}
	for (const FVector& Point : Points)
	{
		FVector2D At;
		if (!ProjectWorldLocationToScreen(Point, At))
		{
			Out = FBox2D(ForceInit);
			return false;
		}
		Out += At;
	}
	return Out.bIsValid;
}

bool ACampaignPlayerController::GroundSpotOnScreen(int32 Region, FVector2D& Out, FVector& Foot) const
{
	if (!Map.IsValid() || !Map->GetData().Regions.IsValidIndex(Region))
	{
		return false;
	}
	const FVector2D Center = Map->GetData().Regions[Region].Center;
	Foot = Map->SurfacePointOver(Center.X, Center.Y, 0.0);
	if (!ProjectWorldLocationToScreen(Foot, Out))
	{
		return false;
	}
	int32 Width = 0, Height = 0;
	GetViewportSize(Width, Height);
	const double Half = 22.0 * Height / 1000.0;
	const FBox2D Frame(Out - FVector2D(Half, Half), Out + FVector2D(Half, Half));
	if (Frame.Min.X < 0.0 || Frame.Min.Y < 0.0 || Frame.Max.X > Width || Frame.Max.Y > Height)
	{
		return false;
	}
	// (A spot he can see and click: not under a panel of the frame, nor under the note.)
	for (const FBox2D& Panel : FrameOnScreen)
	{
		if (Panel.Intersect(Frame))
		{
			return false;
		}
	}
	return !(LessonNoteOnScreen.bIsValid && LessonNoteOnScreen.Intersect(Frame));
}

void ACampaignPlayerController::AimLesson()
{
	THEATER_SPEED_SCOPE(AimLesson);
	FLessonAim Aim;
	const FCampaignSession* Session = GetSession();
	int32 Width = 0, Height = 0;
	GetViewportSize(Width, Height);
	const double S = Height / 1000.0; // (the brief's pixels, of the 1600 by 1000 frame, in the viewport's)
	auto OnScreen = [&Aim](const FName& Name)
	{
		Aim.Kind = FLessonAim::Screen;
		Aim.Name = Name;
	};
	// A piece of his framed whole, 6 px clear of it.
	auto FramePiece = [&](const AArmyPiece* Piece) -> bool
	{
		FBox2D Box;
		if (!PieceBoxOnScreen(Piece, Box))
		{
			return false;
		}
		Box = Box.ExpandBy(6.0 * S);
		if (Box.Max.X < 0.0 || Box.Max.Y < 0.0 || Box.Min.X > Width || Box.Min.Y > Height)
		{
			return false;
		}
		Aim.Kind = FLessonAim::Ground;
		Aim.Box = Box;
		Aim.Foot = Piece->GetActorLocation();
		return true;
	};
	auto FrameFlag = [&](int32 Region) -> bool
	{
		return Map.IsValid() && Session && FramePiece(Map->FindPiece(Region, Session->GetView().Human));
	};
	// Of the provinces lit on the ground, the one nearest the army in hand that he can see: a frame 44 square at its middle.
	auto FrameGround = [&](const TArray<int32>& Lit) -> bool
	{
		FVector2D From(Width * 0.5, Height * 0.5);
		FBox2D Hand;
		if (RingedPiece.IsValid() && PieceBoxOnScreen(RingedPiece.Get(), Hand))
		{
			From = Hand.GetCenter();
		}
		double Best = TNumericLimits<double>::Max();
		for (const int32 Region : Lit)
		{
			FVector2D At;
			FVector Foot;
			if (Region == ArmyRegion || !GroundSpotOnScreen(Region, At, Foot))
			{
				continue;
			}
			const double Far = FVector2D::DistSquared(At, From);
			if (Far < Best)
			{
				Best = Far;
				Aim.Kind = FLessonAim::Ground;
				Aim.Box = FBox2D(At - FVector2D(22.0 * S, 22.0 * S), At + FVector2D(22.0 * S, 22.0 * S));
				Aim.Foot = Foot;
			}
		}
		return Aim.Kind == FLessonAim::Ground;
	};
	// (Release 2, the guided start: the note on agents.) An agent of his framed whole: the one in that province first.
	auto FrameAgent = [&](int32 Region) -> bool
	{
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			for (const FViewAgent& Agent : Session->GetView().Agents)
			{
				FVector Foot = FVector::ZeroVector;
				double High = 0.0;
				FVector2D Low, Crown;
				if ((Pass == 0) != (Agent.Region == Region) || !Map->GetAgentStandOf(Agent.Id, Foot, High)
					|| !ProjectWorldLocationToScreen(Foot, Low) || !ProjectWorldLocationToScreen(Foot + FVector(0.0, 0.0, High), Crown))
				{
					continue;
				}
				// (as GetAgentInHandBox: about half as wide on the screen as he is tall, the near half of his base under his feet)
				const double Tall = FMath::Abs(Low.Y - Crown.Y);
				const FBox2D Box = FBox2D(FVector2D(Low.X - 0.4 * Tall, FMath::Min(Low.Y, Crown.Y)), FVector2D(Low.X + 0.4 * Tall, FMath::Max(Low.Y, Crown.Y) + 0.2 * Tall)).ExpandBy(6.0 * S);
				if (Box.Min.X < 0.0 || Box.Min.Y < 0.0 || Box.Max.X > Width || Box.Max.Y > Height
					|| FrameOnScreen.ContainsByPredicate([&Box](const FBox2D& Panel) { return Panel.Intersect(Box); })
					|| (LessonNoteOnScreen.bIsValid && LessonNoteOnScreen.Intersect(Box)))
				{
					continue; // (one he can see and click)
				}
				Aim.Kind = FLessonAim::Ground;
				Aim.Box = Box;
				Aim.Foot = Foot;
				return true;
			}
		}
		return false;
	};
	// The first of the report's checks that can be ordered now, as its button's act; empty where none can.
	auto FirstCheckOnPage = [&]() -> FString
	{
		for (const FPageSection& Section : Page.Sections)
		{
			for (const FPageRow& Row : Section.Rows)
			{
				for (const FPageButton& Button : Row.Buttons)
				{
					if (Button.bOk && (Button.Act.StartsWith(TEXT("spyrep:photo:")) || Button.Act.StartsWith(TEXT("spyrep:patrol:"))))
					{
						return Button.Act;
					}
				}
			}
		}
		return FString();
	};
	if (Session && Map.IsValid() && !IsLessonQuiet() && !Session->GetView().Human.IsEmpty())
	{
		const FString& Human = Session->GetView().Human;
		if (IsLessonLaid())
		{
			OnScreen(TEXT("giveorders")); // (lesson 1: the card put down is its deed; its pointer only while its card is up, trap 7)
		}
		else if (bLessonNote && !IsLessonStamped() && LessonNote.Kind == TEXT("lesson"))
		{
			const FString& Id = LessonNote.Id;
			const FViewDesk* Build = FindDesk(TEXT("build"));
			const bool bInHand = PickedCorps.Num() > 0 && ArmyRegion != INDEX_NONE;
			if (IsLessonBesideCard())
			{
				const bool bFace = FaceOff.bVisible && !FaceOff.bResolved;
				if (Id == TEXT("card") && LessonCardOpen())
				{
					OnScreen(TEXT("line"));
				}
				else if (Id == TEXT("attack") && bFace && !FaceOff.bMarch && !FaceOff.bStorm)
				{
					OnScreen(TEXT("send"));
				}
				else if (Id == TEXT("city") && bFace && (FaceOff.bMarch || FaceOff.bStorm))
				{
					OnScreen(TEXT("siege"));
				}
				else if (Id == TEXT("raid") && bPageOpen && Page.Card.bValid)
				{
					OnScreen(IsBombingRaid(Page.Card.Kind) ? TEXT("fly") : TEXT("otherraid")); // (trap 8: back to a bombing raid)
				}
				else if (Id == TEXT("build") && bPageOpen && Page.Id == TEXT("staff"))
				{
					if (Build && Build->bStaff && !Build->Act.IsEmpty())
					{
						OnScreen(FName(*(TEXT("act:") + Build->Act)));
					}
				}
				else if (Id == TEXT("build") && bArsenalOpen)
				{
					// (Through the arsenal's door the clamps leave its button (the art director's brief, section 10): on
					// LET MY STAFF's row while the staff has the desk, else on the first thing he can order, as the browser.)
					OnScreen(Build && Build->bStaff ? TEXT("deskbar:build") : TEXT("order"));
				}
				// ---- (release 2, tc.UI.BuildDoor; Brian, 16 December 2026: "i still dont find an easy place to build units?")
				// Through the BUILD door the board stands where the arsenal stood: the pointer is on its first RAISE that can be
				// given (the board names it "order"). (While the staff has the desk too: what he orders there by hand goes out.)
				else if (Id == TEXT("build") && IsBuildDoorStyle() && IsHomeFrontOpen())
				{
					OnScreen(TEXT("order"));
				}
				// ---- (end release 2)
				// ---- (release 2, the guided start: the four notes after the ten)
				else if (Id == TEXT("town") && IsHomeFrontOpen())
				{
					OnScreen(TEXT("townbuild")); // (the first BUILD on the board that can be pressed)
				}
				else if (Id == TEXT("report") && bPageOpen && Page.Id == TEXT("spies"))
				{
					OnScreen(TEXT("act:open:spyreport"));
				}
				else if (Id == TEXT("report") && bPageOpen && Page.Id == TEXT("spyreport"))
				{
					// (PHOTOGRAPH IT or SEND A PATROL, whichever comes first on the page and can be given)
					const FString First = FirstCheckOnPage();
					if (!First.IsEmpty())
					{
						OnScreen(FName(*(TEXT("act:") + First)));
					}
				}
				// ---- (end release 2)
			}
			else if (Id == TEXT("pickup") || Id == TEXT("city"))
			{
				FrameFlag(LessonNote.Region);
			}
			else if (Id == TEXT("march") && bInHand)
			{
				TArray<int32> Lit;
				for (const FReachRegion& Step : Reach)
				{
					if (!Step.bAttack && !Step.IsWar())
					{
						Lit.Add(Step.Region);
					}
				}
				FrameGround(Lit);
			}
			else if (Id == TEXT("attack"))
			{
				TArray<int32> Lit;
				for (const FReachRegion& Step : Reach)
				{
					if (Step.bAttack && !Step.IsWar() && bInHand)
					{
						Lit.Add(Step.Region);
					}
				}
				// (The ground the note names, once an army that can attack it is in hand; until then the flag of the army it names.
				// The newcomer's playtest of 26 December 2026: it framed whatever enemy ground lay nearest, on the Saar the French line.)
				if (LessonNote.Target != INDEX_NONE)
				{
					Lit.RemoveAll([this](int32 Region) { return Region != LessonNote.Target; });
				}
				if (!FrameGround(Lit))
				{
					FrameFlag(LessonNote.Region);
				}
			}
			else if (Id == TEXT("rail"))
			{
				// (With an army in hand that can ride, the lit ground; with none, the flag of the army of the rear the note names.)
				if (!bInHand || LessonNote.Region != INDEX_NONE || !FrameGround(RailBeyond.Array()))
				{
					FrameFlag(LessonNote.Region);
				}
			}
			else if (Id == TEXT("end"))
			{
				OnScreen(TEXT("end"));
			}
			else if (Id == TEXT("raid"))
			{
				// "Click your bombers at Berlin on the map": the airfield the note names, else the first of his with bombers that he
				// can see, else any aircraft of his. (Until 26 December 2026 the pointer stood on YOUR STAFF while the staff had the
				// air war. A raid he orders by hand flies all the same, so nothing has to be taken from it.)
				bool bFramed = false;
				for (int32 Pass = 0; Pass < 3 && !bFramed; ++Pass)
				{
					for (const FViewAirFleet& Wing : Session->GetView().AirFleets)
					{
						if (Wing.Nation == Human && (Pass == 0 ? Wing.Base == LessonNote.Region : Pass == 2 || Wing.Bombers > 0) && FramePiece(Map->FindAirPiece(Wing.Id)))
						{
							bFramed = true;
							break;
						}
					}
				}
			}
			else if (Id == TEXT("build"))
			{
				// (Behind the one BUILD door his own orders go out while the staff has the desk: the door itself, then.)
				OnScreen(Build && Build->bStaff && !IsBuildDoorStyle() ? TEXT("depth") : TEXT("arsenal"));
			}
			// ---- (release 2, the guided start: the four notes after the ten)
			else if (Id == TEXT("goals"))
			{
				OnScreen(TEXT("goals"));
			}
			else if (Id == TEXT("town"))
			{
				OnScreen(TEXT("arsenal"));
			}
			else if (Id == TEXT("agent"))
			{
				// "Click one on the map": the agent in the province the note names, or the first of his that he can see; with one
				// in his hand the ground is his to choose; and where none can be seen, the room that lists them all.
				if (AgentInHand == INDEX_NONE && !FrameAgent(LessonNote.Region))
				{
					OnScreen(IsSlimBarStyle() && !bSlimMenuOpen ? TEXT("slimmenu") : TEXT("spies"));
				}
			}
			else if (Id == TEXT("report"))
			{
				OnScreen(IsSlimBarStyle() && !bSlimMenuOpen ? TEXT("slimmenu") : TEXT("spies"));
			}
			// ---- (end release 2)
		}
		else if (bLessonNote && LessonNote.Kind == TEXT("tip") && LessonNote.Region != INDEX_NONE && !IsLessonBesideCard())
		{
			FrameGround({ LessonNote.Region }); // (the tip on a line that was cut: the province it names)
		}
	}
	LessonAim = Aim;
	if (Aim.Kind == FLessonAim::Ground)
	{
		LayGroundPointer(Aim);
	}
	else if (!GroundAimLaid.IsEmpty())
	{
		GroundAimLaid.Reset();
		if (Map.IsValid())
		{
			Map->ShowPointer(TArray<FVector>(), TArray<FColor>());
		}
	}
}

void ACampaignPlayerController::LayGroundPointer(const FLessonAim& Aim)
{
	if (!Map.IsValid() || !PlayerCameraManager)
	{
		return;
	}
	// Laid again only when the frame or the eye has moved.
	const FVector Eye = PlayerCameraManager->GetCameraLocation();
	const FRotator Facing = PlayerCameraManager->GetCameraRotation();
	const FString Key = FString::Printf(TEXT("%.0f %.0f %.0f %.0f|%.1f %.1f %.1f|%.2f %.2f %.2f"), Aim.Box.Min.X, Aim.Box.Min.Y, Aim.Box.Max.X, Aim.Box.Max.Y,
		Eye.X, Eye.Y, Eye.Z, Facing.Pitch, Facing.Yaw, Facing.Roll);
	if (Key == GroundAimLaid)
	{
		return;
	}
	GroundAimLaid = Key;
	int32 Width = 0, Height = 0;
	GetViewportSize(Width, Height);
	const double S = Height / 1000.0;
	const FVector2D A = Aim.Box.Min, B = Aim.Box.Max;
	const double Arm = ((B.X - A.X) < 60.0 * S ? 12.0 : 16.0) * S;
	TArray<FVector> Corners;
	TArray<FColor> Inks;
	// A rectangle of the screen laid on the ground: each corner where the eye's ray through it meets the ground at the
	// height of the thing framed, so that from the eye it stands exactly where the screen has it, and a piece in front
	// of it hides it.
	auto Lay = [&](double X0, double Y0, double X1, double Y1, double Lift, const FColor& Ink)
	{
		const FVector2D Points[4] = { FVector2D(FMath::Min(X0, X1), FMath::Min(Y0, Y1)), FVector2D(FMath::Max(X0, X1), FMath::Min(Y0, Y1)),
			FVector2D(FMath::Max(X0, X1), FMath::Max(Y0, Y1)), FVector2D(FMath::Min(X0, X1), FMath::Max(Y0, Y1)) };
		FVector Laid[4];
		for (int32 Each = 0; Each < 4; ++Each)
		{
			FVector From, Way;
			if (!DeprojectScreenPositionToWorld(static_cast<float>(Points[Each].X), static_cast<float>(Points[Each].Y), From, Way) || Way.Z > -0.02)
			{
				return;
			}
			const double Along = (Aim.Foot.Z - From.Z) / Way.Z;
			if (Along <= 0.0)
			{
				return;
			}
			const FVector2D On = Map->WorldToMap(From + Way * Along);
			Laid[Each] = Map->SurfacePointOver(On.X, On.Y, Lift);
		}
		for (const FVector& Corner : Laid)
		{
			Corners.Add(Corner);
		}
		Inks.Add(Ink);
	};
	// The four clamps: a path through each corner of the frame, Thick across with square ends, the arm along the edge
	// taking the corner's square and the arm down the side the rest (the browser's #fhground, fh-case under fh-arm).
	auto Clamps = [&](double Thick, double Lift, const FColor& Ink)
	{
		const double Half = Thick * 0.5;
		const FVector2D Ends[4] = { A, FVector2D(B.X, A.Y), FVector2D(A.X, B.Y), B };
		const FVector2D Ways[4] = { FVector2D(1.0, 1.0), FVector2D(-1.0, 1.0), FVector2D(1.0, -1.0), FVector2D(-1.0, -1.0) };
		for (int32 Each = 0; Each < 4; ++Each)
		{
			const FVector2D C = Ends[Each], W = Ways[Each];
			Lay(C.X - W.X * Half, C.Y - W.Y * Half, C.X + W.X * (Arm + Half), C.Y + W.Y * Half, Lift, Ink);
			Lay(C.X - W.X * Half, C.Y + W.Y * Half, C.X + W.X * Half, C.Y + W.Y * (Arm + Half), Lift, Ink);
		}
	};
	Clamps(6.0 * S, 0.34, FLinearColor(FColor::FromHex(TEXT("0E0B08"))).CopyWithNewOpacity(0.9f).ToFColor(false)); // (desk-950 at 90%)
	Clamps(3.0 * S, 0.38, FLinearColor(FColor::FromHex(TEXT("E0B872"))).ToFColor(false)); // (brass-300)
	Map->ShowPointer(Corners, Inks);
}

void ACampaignPlayerController::AdviserSaw(int32 Step)
{
	if (!Adviser.bOn || Step < 0 || Step >= 5 || Adviser.bDone[Step])
	{
		return;
	}
	Adviser.bDone[Step] = true;
	++Adviser.Revision;
	CampaignSounds::Play(this, TEXT("stamp"), 0.3f);
	bool bAll = true;
	for (bool bDone : Adviser.bDone)
	{
		bAll &= bDone;
	}
	if (bAll)
	{
		Adviser.bOn = false; // he has no more to say
		Notify(TEXT("That is the whole of it. H opens the guide whenever you want it."), 6.0);
		Speak(TEXT("That is the whole of it."), TEXT("Daniel"), 176, 0);
	}
	else
	{
		SpeakAdviser();
	}
}

void ACampaignPlayerController::AskAlliesToJoin()
{
	FCampaignSession* Session = GetSession();
	if (!Session || ArmyRegion == INDEX_NONE)
	{
		return;
	}
	FString Note;
	const int32 Here = ArmyRegion;
	const bool bJoined = Session->JoinArmy(Here, Note);
	CampaignSounds::Play(this, bJoined ? TEXT("stamp") : TEXT("click"), 0.6f);
	if (bJoined)
	{
		// They are part of the army now: its cards are dealt again with theirs among them.
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
		PickUpArmyIn(Here);
		RefreshRegionPanel(SelectedRegion);
	}
	Notify(Note, 7.0);
}

void ACampaignPlayerController::SendBackCorps(int32 CorpsId)
{
	FCampaignSession* Session = GetSession();
	if (!Session)
	{
		return;
	}
	FString Note;
	const int32 Here = ArmyRegion;
	const bool bSent = Session->SendBack(CorpsId, Note);
	CampaignSounds::Play(this, bSent ? TEXT("stamp") : TEXT("click"), 0.6f);
	if (bSent)
	{
		PickedCorps.Remove(CorpsId);
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
		if (Here != INDEX_NONE && !PickUpArmyIn(Here))
		{
			PutDownArmy();
		}
		RefreshRegionPanel(SelectedRegion);
	}
	Notify(Note, 6.0);
}

FString ACampaignPlayerController::GetPlayerTag() const
{
	const FCampaignSession* Session = GetSession();
	return Session ? Session->GetView().Human : FString();
}

void ACampaignPlayerController::SayWhy(const FString& Why)
{
	CampaignSounds::Play(this, TEXT("click"), 0.4f);
	Notify(Why.IsEmpty() ? FString(TEXT("That cannot be ordered now.")) : Why, 5.0);
}

FText ACampaignPlayerController::GetWeatherText() const
{
	const FCampaignSession* Session = GetSession();
	return Session && !Opening.bVisible ? FText::FromString(Session->GetView().WeatherText) : FText::GetEmpty();
}

void ACampaignPlayerController::OpenGoals()
{
	if (bPageOpen && Page.Id == TEXT("goals"))
	{
		ClosePage();
		return;
	}
	OpenPage(TEXT("goals"));
	if (!bPageOpen && !IsPageBarred())
	{
		Notify(TEXT("This country has no set objectives: the war is yours to make of what you will."), 5.0);
	}
}

void ACampaignPlayerController::OpenReports()
{
	if (bPageOpen && Page.Id == TEXT("reports"))
	{
		ClosePage();
		return;
	}
	OpenPage(TEXT("reports"));
	if (!bPageOpen && !IsPageBarred())
	{
		Notify(TEXT("There is no report yet: end a month first."), 4.0);
	}
}

void ACampaignPlayerController::GoToCapital()
{
	const FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || bWatching)
	{
		return;
	}
	const FString& Mine = Session->GetView().Human;
	for (const FCampaignRegion& Region : Map->GetData().Regions)
	{
		if (Region.bCapital && Region.Owner == Mine)
		{
			if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
			{
				Eye->GoTo(Map->MapToWorld(Region.Center.X, Region.Center.Y), FMath::Min(Eye->GetZoom(), 0.45f), false);
			}
			SelectRegion(Region.Id);
			CampaignSounds::Play(this, TEXT("click"), 0.5f);
			return;
		}
	}
}

void ACampaignPlayerController::GetWatchOrder(TArray<FString>& OutTags, int32& OutNow) const
{
	OutTags.Reset();
	OutNow = INDEX_NONE;
	if (!bWatching)
	{
		return;
	}
	// The nations whose moves are being shown, in the order they made them; the one on the table now is marked.
	for (int32 Index = 0; Index < Month.Steps.Num(); ++Index)
	{
		const FString& Tag = Month.Steps[Index].Nation;
		if (OutTags.Num() == 0 || OutTags.Last() != Tag)
		{
			OutTags.Add(Tag);
		}
		if (Index == WatchIndex - 1)
		{
			OutNow = OutTags.Num() - 1;
		}
	}
}

void ACampaignPlayerController::ToggleWatchAll()
{
	bWatchAll = !bWatchAll;
	Notify(bWatchAll ? TEXT("At the end of a month you will watch every nation's moves and battles.") : TEXT("Quick months: you will be shown only what touches you. The rest is in the news."), 5.0);
	SaveOptions();
}

void ACampaignPlayerController::ShowCorpsModel(int32 CorpsId)
{
	if (CorpsId == ShowCorps || !Map.IsValid())
	{
		return;
	}
	const FTrayCard* Card = Tray.Cards.FindByPredicate([CorpsId](const FTrayCard& Each) { return Each.CorpsId == CorpsId; });
	if (!Card)
	{
		ShowCorps = INDEX_NONE;
		ShowTitle = FText::GetEmpty();
		Map->SetShowpiece(FString());
		return;
	}
	ShowCorps = CorpsId;
	const FString Model = ACampaignMapActor::ModelFor(Tray.Tag, Card->KindId);
	Map->SetShowpiece(Model);
	FString Title = Model.StartsWith(TEXT("Soldier:")) ? FString(TEXT("Infantry")) : Model.StartsWith(TEXT("Rider:")) ? FString(TEXT("Cavalry")) : Model.StartsWith(TEXT("Pioneer:")) ? FString(TEXT("Engineers")) : Model.StartsWith(TEXT("Team:")) ? FString(Card->Kind.ToString()) : FMiniatureMesh::VehicleTitle(Model);
	if (Title.IsEmpty())
	{
		Title = Card->Kind.ToString();
	}
	// (The UI director, check 19.) The arm stands on its own line under the name, with no dot: a dot at a fold
	// began the line ("· Infantry").
	ShowTitle = FText::FromString(FString::Printf(TEXT("%s\n%s"), *Card->Name.ToString(), *Title));
}

void ACampaignPlayerController::DismissAnnouncement()
{
	if (Announcements.Num() > 0)
	{
		// The view goes to the country's capital, so the player sees where it happened.
		const int32 Capital = Announcements[0].Region;
		if (Map.IsValid() && Map->GetData().Regions.IsValidIndex(Capital) && !bWatching)
		{
			if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
			{
				const FVector2D At = Map->GetData().Regions[Capital].Center;
				Eye->GoTo(Map->MapToWorld(At.X, At.Y), FMath::Clamp(Eye->GetZoom(), 0.4f, 0.6f), false);
			}
		}
		Announcements.RemoveAt(0);
		if (Announcements.Num() > 0)
		{
			CampaignSounds::Play(this, Announcements[0].bGood ? TEXT("victory") : TEXT("defeat"), 0.55f);
		}
	}
}

void ACampaignPlayerController::FrameReachSoon()
{
	if (bScripted || bWatching || ArmyRegion == INDEX_NONE)
	{
		FrameReachFor = INDEX_NONE;
		return;
	}
	FrameReachFor = ArmyRegion;
	FrameReachFrom = FPlatformTime::Seconds() + 0.15; // (the tray is laid out a frame after the army is in hand)
	FrameReachUntil = FPlatformTime::Seconds() + 3.0;
}

void ACampaignPlayerController::FrameReach()
{
	THEATER_SPEED_SCOPE(FrameReach); // (the code checker's pre-check: the search below grows with the panels, four loops deep)
	ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn());
	int32 Width = 0, Height = 0;
	GetViewportSize(Width, Height);
	if (!Eye || !Map.IsValid() || !Map->GetData().Regions.IsValidIndex(ArmyRegion) || Width <= 0 || Height <= 0 || FrameOnScreen.Num() == 0)
	{
		return;
	}
	const FCampaignMapData& Data = Map->GetData();
	const FVector2D Screen(Width, Height);
	TArray<FBox2D> Panels;
	for (const FBox2D& Each : FrameOnScreen)
	{
		Panels.Add(FBox2D(Each.Min - FVector2D(8.0, 8.0), Each.Max + FVector2D(8.0, 8.0)));
	}

	// The ground in question, on the screen: the army's own province and every one it can reach, each with room round it.
	TArray<int32> Places;
	Places.Add(ArmyRegion);
	for (const FReachRegion& Each : Reach)
	{
		Places.AddUnique(Each.Region);
	}
	const double Room = 56.0, Touch = 20.0;
	FBox2D Ground(ForceInit);
	bool bHidden = false;
	for (const int32 Place : Places)
	{
		if (!Data.Regions.IsValidIndex(Place))
		{
			continue;
		}
		const FVector2D At = Data.Regions[Place].Center;
		FVector2D Spot;
		if (!ProjectWorldLocationToScreen(Map->MapToWorld(At.X, At.Y), Spot) || Spot.X < -Screen.X || Spot.X > 2.0 * Screen.X || Spot.Y < -Screen.Y || Spot.Y > 2.0 * Screen.Y)
		{
			continue; // (behind the eye, or round the world's seam: not framed)
		}
		Ground += FBox2D(Spot - FVector2D(Room, Room), Spot + FVector2D(Room, Room));
		const FBox2D Near(Spot - FVector2D(Touch, Touch), Spot + FVector2D(Touch, Touch));
		for (const FBox2D& Panel : Panels)
		{
			if (Panel.Intersect(Near))
			{
				bHidden = true; // (under a panel)
			}
		}
	}
	if (!Ground.bIsValid || !bHidden)
	{
		return; // (none of it is under a panel: the map stays where the player put it)
	}

	// The open map: of the stretches of the screen no panel covers, the one the ground fits best, and of those that
	// fit, the one it need travel least to reach.
	TArray<double> Xs = { 0.0, Screen.X }, Ys = { 0.0, Screen.Y };
	for (const FBox2D& Panel : Panels)
	{
		Xs.AddUnique(FMath::Clamp(Panel.Min.X, 0.0, Screen.X));
		Xs.AddUnique(FMath::Clamp(Panel.Max.X, 0.0, Screen.X));
		Ys.AddUnique(FMath::Clamp(Panel.Min.Y, 0.0, Screen.Y));
		Ys.AddUnique(FMath::Clamp(Panel.Max.Y, 0.0, Screen.Y));
	}
	Xs.Sort();
	Ys.Sort();
	const FVector2D Need = Ground.GetSize(), Middle = Ground.GetCenter();
	// (how far the ground's middle must move to lie in an open stretch: nowhere, if it is inside already)
	auto ShiftInto = [&Need, &Middle](const FBox2D& Open, bool bFits) -> FVector2D
	{
		if (!bFits)
		{
			return Open.GetCenter() - Middle;
		}
		const FVector2D Low = Open.Min + Need * 0.5, High = Open.Max - Need * 0.5;
		return FVector2D(FMath::Clamp(Middle.X, Low.X, High.X), FMath::Clamp(Middle.Y, Low.Y, High.Y)) - Middle;
	};
	FBox2D Best(ForceInit);
	double BestFit = 0.0, BestTravel = 0.0;
	for (int32 Left = 0; Left < Xs.Num(); ++Left)
	{
		for (int32 Right = Left + 1; Right < Xs.Num(); ++Right)
		{
			for (int32 Top = 0; Top < Ys.Num(); ++Top)
			{
				for (int32 Bottom = Top + 1; Bottom < Ys.Num(); ++Bottom)
				{
					const FBox2D Open(FVector2D(Xs[Left], Ys[Top]), FVector2D(Xs[Right], Ys[Bottom]));
					const FVector2D Size = Open.GetSize();
					if (Size.X < 160.0 || Size.Y < 160.0)
					{
						continue;
					}
					bool bClear = true;
					for (const FBox2D& Panel : Panels)
					{
						if (Panel.Min.X < Open.Max.X - 0.5 && Panel.Max.X > Open.Min.X + 0.5 && Panel.Min.Y < Open.Max.Y - 0.5 && Panel.Max.Y > Open.Min.Y + 0.5)
						{
							bClear = false;
							break;
						}
					}
					if (!bClear)
					{
						continue;
					}
					const double Fit = FMath::Min(1.0, FMath::Min(Size.X / FMath::Max(Need.X, 1.0), Size.Y / FMath::Max(Need.Y, 1.0)));
					const double Travel = ShiftInto(Open, Fit >= 0.999).Size();
					if (Fit > BestFit + 0.01 || (Fit > BestFit - 0.01 && Travel < BestTravel))
					{
						Best = Open;
						BestFit = Fit;
						BestTravel = Travel;
					}
				}
			}
		}
	}
	if (!Best.bIsValid || BestFit <= 0.0)
	{
		return;
	}

	// Where the ground would rest: inside the open stretch, moved no further than it must be. Where it does not fit,
	// the eye goes back a little (never past the height a campaign opens at), and the ground is centred there.
	const double Ratio = Eye->MaxDistance / FMath::Max(Eye->MinDistance, 1.0f);
	const float Zoom = Eye->GetZoom();
	float NewZoom = Zoom;
	if (BestFit < 0.999)
	{
		NewZoom = FMath::Min(Zoom + static_cast<float>(FMath::Loge(FMath::Min(1.0 / BestFit, 1.6)) / FMath::Loge(Ratio)), FMath::Max(Zoom, 0.62f));
	}
	const double Scale = FMath::Pow(Ratio, static_cast<double>(NewZoom - Zoom)); // (how much further every pixel reaches on the table)
	const FVector2D Shift = ShiftInto(Best, BestFit >= 0.999); // (where the ground's middle should come to, from where it is, on the screen)
	auto OnTable = [this](const FVector2D& At, FVector& Out) -> bool
	{
		FVector Origin, Direction;
		return DeprojectScreenPositionToWorld(static_cast<float>(At.X), static_cast<float>(At.Y), Origin, Direction) && RayOnTable(Origin, Direction, Out);
	};
	FVector GroundAt, GoalAt;
	if (!OnTable(Middle, GroundAt) || !OnTable(Middle + Shift, GoalAt))
	{
		return;
	}
	// (The table under the screen's middle is the eye's focus. A point the ground should come to lies, after the move,
	// at the focus plus its old offset from the focus, stretched by however far the eye went back.)
	const FVector Focus = Eye->GetFocus();
	const FVector Goal = GroundAt - (GoalAt - Focus) * Scale;
	if (FVector::Dist2D(Goal, Focus) < 1.0 && NewZoom == Zoom)
	{
		return;
	}
	Eye->GoTo(FVector(Goal.X, Goal.Y, 0.0), NewZoom, false);
	// (item 4: the view moved under a pointer that did not)
	float PointerX = 0.0f, PointerY = 0.0f;
	TipHushedAt = GetMousePosition(PointerX, PointerY) ? FVector2D(PointerX, PointerY) : LastMouse;
	bTipHushed = true;
}

void ACampaignPlayerController::NextArmy()
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || bWatching || FaceOff.bVisible || WarPrompt.bVisible || Opening.bVisible)
	{
		return;
	}
	// (the question at the month's end: this key is its SHOW ME, once it has been up for half a second)
	if (EndAsk.bVisible)
	{
		if (FPlatformTime::Seconds() - EndAsk.Since < 0.5)
		{
			return;
		}
		EndAsk.bVisible = false;
	}
	// ---- (release 2, tc.UI.SmoothMonth) The nudge on END THE MONTH: Tab is its "see them", as SHOW ME was the card's,
	// and the first army that waits is put in his hand below. The nudge lapses: the next Enter asks nothing more this month.
	EndNudgeSince = -1.0;
	// ---- (end release 2)
	// (Rulings 88, 101 and 102.) The round is the rules' own: the front first, then the rear; in each, those not yet
	// touched before the others, then the nearest; each is shown once before any is shown again.
	if (Session->GetView().Round.All <= 0)
	{
		if (StepToDo())
		{
			return;
		}
		Notify(TEXT("Every army has its orders. Press Enter to end the month."), 4.0);
		return;
	}
	// (where the round is measured from: the army in hand, or else what the eye is on)
	FVector2D From = FVector2D::ZeroVector;
	if (Map->GetData().Regions.IsValidIndex(ArmyRegion))
	{
		From = Map->GetData().Regions[ArmyRegion].Center;
		RoundSeen.AddUnique(ArmyRegion); // (the army in hand has been seen: Tab goes on from it)
	}
	else if (const ACampaignCameraPawn* Looking = Cast<ACampaignCameraPawn>(GetPawn()))
	{
		From = Map->WorldToMap(Looking->GetFocus());
	}
	const int32 Next = Session->NextArmy(RoundSeen, From);
	if (!Map->GetData().Regions.IsValidIndex(Next))
	{
		if (StepToDo())
		{
			return;
		}
		Notify(TEXT("Every army has its orders. Press Enter to end the month."), 4.0);
		return;
	}
	SelectRegion(Next);
	PickUpArmyIn(Next);
	CampaignSounds::Play(this, TEXT("pickup"), 0.5f);
	if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
	{
		const FVector2D At = Map->GetData().Regions[Next].Center;
		Eye->GoTo(Map->MapToWorld(At.X, At.Y), FMath::Min(Eye->GetZoom(), 0.4f), false);
		// (The UI director's 84.3 check, item 4.) The view moves under a pointer that has not: the hover box goes until
		// the pointer moves again, so it never names a place the pointer was not put on.
		float PointerX = 0.0f, PointerY = 0.0f;
		TipHushedAt = GetMousePosition(PointerX, PointerY) ? FVector2D(PointerX, PointerY) : LastMouse;
		bTipHushed = true;
	}
	FrameReachSoon(); // (item 3: once the view has come to rest)
}

void ACampaignPlayerController::Escape()
{
	// Esc backs out one step: the watching, the face-off, the army in hand, then the territory.
	if (bFrameHidden)
	{
		ToggleFrame(); // (and first of all it brings back a frame that was put away)
		return;
	}
	if (IsSlimMenuOpen())
	{
		CloseSlimMenu(); // (release 2, tc.UI.SlimBar: the top bar's menu first)
		return;
	}
	if (Newsreel.bOn)
	{
		EndNewsreel();
	}
	else if (Announcements.Num() > 0)
	{
		DismissAnnouncement();
	}
	else if (bLessonGuideOpen)
	{
		CloseLessonGuide();
	}
	else if (Document.bValid)
	{
		CloseDocument();
	}
	else if (Opening.bVisible && Opening.AskKind != 0)
	{
		AnswerBegin(false); // (ruling 134(f): the safe answer is the default. Esc keeps the saved campaign.)
	}
	else if (Opening.bVisible && !Opening.AskDelete.IsEmpty())
	{
		AnswerDeleteWar(false); // (release 1.5.1, ruling 134(f): Esc keeps the saved war)
	}
	else if (Opening.bVisible)
	{
		CloseMenu();
	}
	else if (EndAsk.bVisible)
	{
		EndAsk.bVisible = false; // (the question at the month's end is put away: nothing is ended)
	}
	else if (bWatching)
	{
		SkipWatching();
	}
	else if (bArsenalOpen)
	{
		CloseArsenal();
	}
	else if (bLedgerOpen)
	{
		CloseLedger();
	}
	else if (bDiplomacyOpen)
	{
		CloseDiplomacy();
	}
	else if (bResearchOpen)
	{
		CloseResearch();
	}
	else if (bGeneralsOpen)
	{
		CloseGenerals();
	}
	else if (bPageOpen)
	{
		if (Page.Card.bValid && Page.Card.bBomb)
		{
			AtomBackAt = FPlatformTime::Seconds();
			PressPage(Page.Card.Back.Act); // (release 2, atom.ts: Esc, as Enter, is BACK on a bomb raid's card: the bomb is kept)
		}
		else if (const FString Safe = SafeAnswerOnPage(); !Safe.IsEmpty())
		{
			SafeBackAt = FPlatformTime::Seconds();
			PressPage(Safe); // (release 2, formations offered; ruling 134(f): Esc, as Enter, is GO BACK on a question asked on the page's head, and the page stays open)
		}
		else if (!StepBackPage()) // (release 2, tc.UI.Ease: back to the room it was reached from, where there is one)
		{
			ClosePage();
		}
	}
	else if (WarPrompt.bVisible)
	{
		CloseWarPrompt();
	}
	else if (FaceOff.bVisible)
	{
		CloseFaceOff();
	}
	else if (WarTable::StepBack(this))
	{
		// (war table hook: a step back in the meeting, or away from the table)
	}
	else if (BargainLayer::CloseCard())
	{
		// (release 2, a neutral's bargains: the bid card is put away; its seal opens it again)
	}
	else if (IsTownCardOpen())
	{
		// (release 2, tc.UI.Ease: a town opened from THE HOME FRONT goes back to the board, as he left it)
		const bool bToBoard = IsEaseStyle() && TownFromHomeRegion != INDEX_NONE && TownFromHomeRegion == TownBar.Region;
		CloseTownCard(); // (tc.UI.TownCard: Esc goes back one card, to the province)
		if (bToBoard)
		{
			ReturnToHomeFront();
		}
	}
	else if (AgentInHand != INDEX_NONE)
	{
		PutDownAgent(); // (ruling 169: Esc puts him down)
	}
	else if (ArmyRegion != INDEX_NONE)
	{
		PutDownArmy();
	}
	else if (FleetInHand != INDEX_NONE)
	{
		PutDownFleet();
	}
	else if (LookRegion != INDEX_NONE)
	{
		StopLooking();
	}
	else
	{
		SelectRegion(INDEX_NONE);
	}
}

bool ACampaignPlayerController::PointerOnTable(FVector& OutWorld) const
{
	FVector Origin, Direction;
	return Map.IsValid() && DeprojectMousePositionToWorld(Origin, Direction) && RayOnTable(Origin, Direction, OutWorld);
}

int32 ACampaignPlayerController::AimedOf(const AArmyPiece* Piece, int32 Ground) const
{
	// (Brian, 17 November 2026: "if an enemy army is out of a city i couldnt attack them".) With an army in hand, an
	// army's figure, flag and counters stand for the ground that army stands on, for the right button as they always
	// have for the left: the order, the lit province, the road and the tip all go to that army's province, never to
	// whatever ground shows behind the figure.
	return (ArmyRegion != INDEX_NONE && Piece && Piece->IsArmy() && Piece->GetRegionId() != INDEX_NONE) ? Piece->GetRegionId() : Ground;
}

bool ACampaignPlayerController::RightClickOnFigure(int32 CorpsId, int32& OutAimed, int32& OutGround)
{
	OutAimed = OutGround = INDEX_NONE;
	const AArmyPiece* Figure = Map.IsValid() ? Map->FindPieceOfCorps(CorpsId) : nullptr;
	FVector Colours;
	double Radius = 0.0;
	if (!Figure || !PlayerCameraManager || !Figure->GetColours(Colours, Radius))
	{
		return false;
	}
	// The pointer on the middle of its colours: the line from the eye through them, as the mouse would give it.
	const FVector Origin = PlayerCameraManager->GetCameraLocation();
	const FVector Direction = (Colours - Origin).GetSafeNormal();
	FVector OnGround;
	const bool bOnTable = RayOnTable(Origin, Direction, OnGround);
	OutGround = bOnTable ? Map->RegionAtWorld(OnGround) : INDEX_NONE;
	OutAimed = AimedOf(Map->PieceAtRay(Origin, Direction), OutGround);
	if (!IsTableBusy())
	{
		RightClickOn(OutAimed, INDEX_NONE, bOnTable);
	}
	return true;
}

bool ACampaignPlayerController::RayOnTable(const FVector& Origin, const FVector& Direction, FVector& OutWorld) const
{
	if (!Map.IsValid() || Direction.Z > -0.01)
	{
		return false;
	}
	// Meet the water level first, then step down onto the ground that is actually there.
	double PlaneZ = 0.0;
	for (int32 Pass = 0; Pass < 3; ++Pass)
	{
		const double T = (PlaneZ - Origin.Z) / Direction.Z;
		OutWorld = Origin + Direction * T;
		const FVector2D P = Map->WorldToMap(OutWorld);
		PlaneZ = FMath::Max(0.0, static_cast<double>(Map->GetTerrain().HeightAt(P.X, P.Y))) * Map->UnitScale * Map->VerticalScale;
	}
	return true;
}

namespace
{
	// (Release 2; the art director's airfield spec of 24 November.) What an airfield is called on its card and its row: a
	// strip where the rules say so (or, where they keep no tiers, a landing ground), and an airfield otherwise.
	FString AirfieldTitle(const FViewAirfield& Field)
	{
		return Field.Tier == TEXT("strip") || (Field.Tier.IsEmpty() && Field.Size <= 1) ? FString(TEXT("Strip")) : FString(TEXT("Airfield"));
	}
	// And what flies from it, in a few words.
	FString AirfieldStands(const FViewAirfield& Field)
	{
		return Field.Groups < 0 ? FString(TEXT("what flies from it is not known"))
			: Field.Groups == 0 ? FString(TEXT("no aircraft based here"))
			: FString::Printf(TEXT("%d air group%s based here%s"), Field.Groups, Field.Groups == 1 ? TEXT("") : TEXT("s"), *YoursAmong(Field));
	}
}

void ACampaignPlayerController::PlayerTick(float DeltaTime)
{
	// (release 2, tc.Speed.Waste) What is watched with no hand on it: a battle or a raid (its own camera is the view), the
	// month being played or shown, an order being answered, a war being laid, and any run the step player drives.
	const bool bUnderWay = GetViewTarget() != GetPawn() || IsFightingLive() || IsBusyForSteps() || bMonthTurning || Afterwards.Num() > 0 || !Opening.Laying.IsEmpty() || bScripted;
	TheaterSpeed::NoteTable(Opening.bVisible, bUnderWay);
	if (const ACampaignCameraPawn* const TableEye = Cast<ACampaignCameraPawn>(GetPawn()))
	{
		// (release 2, tc.Speed.HighMap)
		const bool bScene = GetViewTarget() != TableEye;
		TheaterSpeed::TrimHighMap(TableEye->GetDistance(), bScene, bScene && TActorIterator<ALandBattle>(GetWorld()));
	}
	TheaterSpeed::NoteFrame(DeltaTime, GetWorld()); // ("-TheaterSpeedLog": what the frame costs)
	TellMonthLaid(); // (tc.Speed.RestSpread: a month's end, frame by frame, in one line of the log)
	{
		// (release 2, tc.Speed.Tell) The Mac's own reasons for a slow game: on the start screen the title band says them
		// while they stand (SlowedMac::Words), on the map the news line once, when it has nothing else to say.
		const bool bInFront = FSlateApplication::IsInitialized() && FSlateApplication::Get().IsActive();
		SlowedMac::Tick(FPlatformTime::Seconds(), bInFront && !bUnderWay, Opening.bVisible);
		FString Slowed;
		if (bInFront && !bUnderWay && IsMapShown() && !IsCardUp() && GetNotice().IsEmpty() && SlowedMac::TakeNews(Slowed))
		{
			Notify(Slowed, 12.0);
		}
	}
	if (FilmCritic::On()) { FilmCritic::Frame(*this, DeltaTime); } // film critic: the map's camera and fleets, the strips, the facts file
	THEATER_SPEED_SCOPE(PlayerTick);
	Super::PlayerTick(DeltaTime);
	PumpVoice();
	LookSouthLight(); // (the front door's mends: the light's season where the camera looks, on the whole world)
	if (Map.IsValid())
	{
		// (Release 2, weather.ts) The zones' plates over the map while the sky is what he is reading: THE WEATHER, an airfield, a raid.
		Map->SetSkyView(bPageOpen && (Page.Id == TEXT("weather") || Page.Id == TEXT("airfield") || Page.Id == TEXT("raids")
			|| Page.Id.StartsWith(TEXT("raid:")) || Page.Id.StartsWith(TEXT("plan:"))));
		// ---- (Release 2, row mapair) What is heard of the ground the camera looks at, while the map is what he sees.
		if (const ACampaignCameraPawn* const Ear = Cast<ACampaignCameraPawn>(GetPawn()))
		{
			if (!MapHeard.IsValid())
			{
				MapHeard = MakeShared<FCampaignMapAir>();
			}
			const bool bMapSeen = IsMapShown() && !IsFightingLive() && GetViewTarget() == Ear && !Map->IsPutAway();
			MapHeard->Tick(this, *Map, Ear->GetFocus(), Ear->GetDistance(), bMapSeen && CampaignSounds::IsOn(), DeltaTime);
		}
		// ---- (end release 2)
	}
	// (Speed, b414 mark 1.) An order the rules answered on their own thread: its answer is taken once it is in, and what
	// follows it is laid on the table a step a frame.
	if (Afterwards.Num() > 0)
	{
		THEATER_SPEED_SCOPE(AnswerStep);
		const TFunction<void()> Step = MoveTemp(Afterwards[0]);
		Afterwards.RemoveAt(0);
		Step();
	}
	else if (ACampaignGameMode* AnsweringMode = GetMode())
	{
		// (Release 2, tc.Speed.NationsAside; the R2 Mac pass of 25 November 2026.) The rules' own session, not
		// GetSession(), which is null until a war runs: the opening screen's countries are asked before any war, and
		// with no war their answer sat unread until the next order (50 s on a warm launch, 576 s on the first).
		if (FCampaignSession* Answering = AnsweringMode->GetSession())
		{
			Answering->Deliver();
		}
	}
	// (Rules 84.3.3, trap 1.) The card lesson 1 lies on, once the opening flight is over and nothing else has the screen.
	if (bOpeningCardOwed && BriefingAt <= 0.0 && !bWatching && !Newsreel.bOn && Announcements.Num() == 0 && !FaceOff.bVisible && !WarPrompt.bVisible && !Opening.bVisible && !IsAnswering())
	{
		bOpeningCardOwed = false;
		if (FCampaignSession* Owed = GetSession())
		{
			bMonthCardDue = Owed->OpenOpeningCard();
		}
	}
	// ---- (release 2, tc.UI.QuietMonths; the campaign playtest of 24 December 2026, finding 1) A run of quiet months:
	// a key or a click asks it to stop, and the next month's end is pressed when it falls due.
	TickQuietRun();
	// ---- (end release 2)
	// The month's own note (its date, the stores and the men that run short, the units ready) waits while the report lies
	// open, which it had covered at its foot, and stands for what was left of its time, four seconds at least, once it is
	// put away. Any sentence said since, an answer to a press on the report among them, is shown over it as before.
	if (IsMonthNoticeHeld())
	{
		const double HeldNow = FPlatformTime::Seconds();
		MonthNoticeLeft = MonthNoticeLeft > 0.0 ? MonthNoticeLeft : FMath::Max(NoticeUntil - HeldNow, 4.0);
		NoticeUntil = HeldNow + MonthNoticeLeft;
	}
	else
	{
		MonthNoticeLeft = 0.0;
	}
	// (Ruling 64.) The month's card, once nothing else has the screen.
	if (bMonthCardDue && !Newsreel.bOn && Announcements.Num() == 0 && !IsPageBarred())
	{
		bMonthCardDue = false;
		// (Release 2, news at the map's edge; ruling 131: merge by hand) A month just resolved lays its rows as seals
		// on the map's edge, and the card opens by itself only where the option asks for it. The card coming back from
		// the tour or the newsreel, and the opening card, open as before.
		const bool bLay = bEdgeNewsDue;
		bEdgeNewsDue = false;
		// (Release 2, tc.UI.QuietMonths: the card of the month a run of quiet months stopped at opens by itself, once,
		// whatever the option says: its first line is why the run stopped.)
		const bool bQuietOpens = bQuietCardOwed;
		bQuietCardOwed = false;
		if (!bLay || bMonthReportOpens || bQuietOpens)
		{
			OpenPage(TEXT("reports"));
		}
		if (bLay)
		{
			LayEdgeNews(bPageOpen && Page.Month.bValid ? &Page.Month : nullptr);
		}
	}
	TickFightHeld(); // (release 2, tc.Map.TrueFight)
	EyeOnRaid(); // (release 2, tc.Map.TrueRaid)
	// (Brian, 24 November 2026: a raid "didnt't tell me the results of the battle".) The report of a raid his crews
	// flew, once its aircraft have been seen to fly it, nothing else has the screen and no button of the mouse is held
	// (a drag of the map, or of a fleet, is let finish). It is dropped when the month moves on, or when something else
	// has held the screen for twenty seconds: it is still to be read from the airfield, in THE MONTH'S RAIDS.
	if (!RaidCardDue.IsEmpty())
	{
		const double RaidNow = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		const FCampaignSession* Told = GetSession();
		if (!Told || bWatching || bMonthCardDue || Told->GetView().Turn != RaidCardTurn || RaidNow >= RaidCardAt + 20.0)
		{
			RaidCardDue.Reset();
		}
		else if (RaidNow >= RaidCardAt && !IsCardUp() && !IsAnswering() && !bLeftHeld && !bRightHeld)
		{
			const FString Due = RaidCardDue;
			RaidCardDue.Reset();
			OpenPage(Due);
		}
	}
	// ---- (Release 2, new units ready) The READY plate, once nothing else holds the screen (no battle being fought, nor,
	// once 1.5's flown raids are merged in, a raid: IsFightingLive; the 3D pre-check, 19:19Z) and the month's own notice
	// ("June 1941. Your orders.") has gone.
	if (bReadyDue && !bMonthCardDue && !bWatching && !IsFightingLive() && !Newsreel.bOn && Announcements.Num() == 0 && !FaceOff.bVisible && !WarPrompt.bVisible && !Opening.bVisible && !bPageOpen && FPlatformTime::Seconds() >= NoticeUntil)
	{
		SayReady();
	}
	// ---- (end release 2)
	TickMoments(DeltaTime); // (release 2, tc.UI.MomentBanner)
	// (Rules 84.3.3) FIRST COMMAND. The DONE stamp stands two seconds at most, then the next note comes. The notes are
	// asked again whenever what only the screen sees has changed (the card open, the ARSENAL open, the army in hand, his
	// month or the others'), or an order of his has been answered; and only once no order is being answered.
	{
		const double Now = FPlatformTime::Seconds();
		if (LessonStampUntil > 0.0 && Now >= LessonStampUntil)
		{
			LessonStampUntil = 0.0;
			LessonStampAt = -1.0;
			ShowDeskNote(Now, true);
			bLessonsDue = true;
		}
		// (A stamp earned while the screen was not his lands once it is again, whatever ended last: an announcement,
		// a question of war, a moment at the front, the briefing or the newsreel; or a room with no margin for the note.)
		if (bLessonStampOwed && !IsLessonQuiet() && !bLessonNoteHidden)
		{
			bLessonsDue = true;
		}
		// (The art director's brief, section 10.) Lesson 10's deed is done in the arsenal: while the arsenal is open its
		// note is laid across it, and the strip keeps its room until the room closes, for what comes next (the closing
		// note) to take; unless he puts the note away himself.
		if (!bArsenalOpen)
		{
			bArsenalStrip = bArsenalStripPutAway = false;
		}
		else if (!bArsenalStrip && !bArsenalStripPutAway && HasLessonNote() && LessonNote.Kind == TEXT("lesson") && LessonNote.Id == TEXT("build"))
		{
			bArsenalStrip = true;
		}
		if (const FCampaignSession* Seen = GetSession())
		{
			uint32 Key = (LessonCardOpen() ? 1u : 0u) | (bWatching ? 2u : 0u) | (Seen->GetView().bHumanUp ? 4u : 0u) | (bArsenalOpen ? 8u : 0u) | (IsHomeFrontOpen() ? 16u : 0u);
			Key = HashCombine(Key, GetTypeHash(Seen->GetView().Turn));
			for (const int32 Id : PickedCorps)
			{
				Key = HashCombine(Key, GetTypeHash(Id));
			}
			if (Key != LessonMomentKey)
			{
				LessonMomentKey = Key;
				bLessonsDue = true;
			}
		}
		if (bLessonsDue && Afterwards.Num() == 0 && !IsAnswering() && !Opening.bVisible)
		{
			AskLessons();
		}
		OfferArmsLesson(); // (release 2, tc.UI.BuildDoor: how his country gets tanks and planes, once)
		// What the note points at this frame (the screen draws a button's; the ground's is laid here).
		AimLesson();
		// (The Guide's list is a card over the war: whatever else is opened, the others' turn, or a reel (the briefing's
		// flight plays as one), takes its place.)
		if (bLessonGuideOpen && (Opening.bVisible || bWatching || Newsreel.bOn || FaceOff.bVisible || WarPrompt.bVisible || Document.bValid || bArsenalOpen || bLedgerOpen
			|| bDiplomacyOpen || bResearchOpen || bGeneralsOpen || (bPageOpen ? Page.Id : FString()) != GuideOverPage))
		{
			bLessonGuideOpen = false;
			++LessonGuideRevision;
			bLessonsDue = true;
		}
		// (The brief.) The note is read aloud as it comes, when the voice is on: its heading, its sentences, and its
		// deed line last; lesson 1 as it is laid on the card. Never while the screen hides it: the screen places a note
		// after this tick, so a new one is read from the next tick on, once the screen has said whether it shows.
		if (HasLessonNote() && LessonSpokenArrival != LessonArrival)
		{
			if (LessonPlacedArrival != LessonArrival)
			{
				LessonPlacedArrival = LessonArrival;
			}
			else if (!bLessonNoteHidden)
			{
				LessonSpokenArrival = LessonArrival;
				SpeakLesson(LessonNote);
			}
		}
		if (IsLessonLaid() && !IsLessonQuiet())
		{
			if (!bLessonLaidSpoken)
			{
				bLessonLaidSpoken = true;
				SpeakLesson(LessonLaid);
			}
		}
		else
		{
			bLessonLaidSpoken = false;
		}
	}
	if (MomentGlideUntil > 0.0 && FPlatformTime::Seconds() >= MomentGlideUntil)
	{
		MomentGlideUntil = 0.0;
		if (ACampaignCameraPawn* Back = Cast<ACampaignCameraPawn>(GetPawn()))
		{
			Back->SetGlide(0.0f);
		}
	}
	// ---- (release 2, tc.UI.SmoothMonth; Brian, 16 December 2026: "right now its very choppy, clunky") The eye's calm
	// travel of the tour near him is kept until it is back where he left it (about a second and a half after the tour
	// ends), or until he takes the map in hand; then it is quick again.
	// (Speed: tc.Speed.SteadyGlide. With it the second and a half is of travel: what a long frame did not move the eye
	// by is given back, or the frames that lay the month would use the calm way home up before the eye had set off.)
	if (SmoothGlideUntil > 0.0)
	{
		SmoothGlideUntil += DeltaTime - TheaterSpeed::GlideStep(DeltaTime);
	}
	if (SmoothGlideUntil > 0.0 && (FPlatformTime::Seconds() >= SmoothGlideUntil || bLeftHeld || bRightHeld || bDragging))
	{
		EndSmoothGlide();
	}
	// The nudge on END THE MONTH lapses after six seconds, or as soon as he does anything else: an order given (the count
	// of armies that wait changes), something taken in hand, a card, page or watch over the table, or the month gone.
	if (EndNudgeSince >= 0.0)
	{
		const FCampaignSession* Nudged = GetSession();
		const bool bLapsed = !Nudged || !IsSmoothMonthStyle() || FPlatformTime::Seconds() - EndNudgeSince >= 6.0 || bWatching || bMonthTurning || IsTableBusy() || IsAnswering()
			|| EndAsk.bVisible || ArmyRegion != INDEX_NONE || FleetInHand != INDEX_NONE || AgentInHand != INDEX_NONE
			|| Nudged->GetView().Turn != EndAskedTurn || Nudged->GetView().Round.Bright != EndNudgeCount;
		if (bLapsed)
		{
			EndNudgeSince = -1.0;
		}
	}
	// ---- (end release 2)
	// A moment at the front is over after about three seconds, or as soon as the player touches anything.
	if (bMomentOn)
	{
		bool bTouched = FPlatformTime::Seconds() >= MomentUntil;
		if (!bTouched)
		{
			// (any key at all, any button of the mouse, or its wheel)
			static TArray<FKey> Every;
			if (Every.Num() == 0)
			{
				EKeys::GetAllKeys(Every);
				Every.RemoveAll([](const FKey& Key) { return Key.IsAxis1D() || Key.IsAxis2D() || Key.IsAxis3D() || Key.IsGamepadKey() || Key.IsTouch() || Key == EKeys::AnyKey; });
			}
			for (const FKey& Key : Every)
			{
				if (WasInputKeyJustPressed(Key))
				{
					bTouched = true;
					break;
				}
			}
		}
		if (bTouched)
		{
			EndMoment();
		}
	}
	if (Adviser.bOn && !bAdviserSpoke && !Newsreel.bOn && BriefingAt <= 0.0 && !Opening.bVisible && Announcements.Num() == 0 && !bWatching)
	{
		bAdviserSpoke = true;
		SpeakAdviser();
	}

	ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn());
	if (!Eye || !Map.IsValid())
	{
		return;
	}

	// The pointer crossing onto a button is heard: the lightest tick, once for each button.
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication& Slate = FSlateApplication::Get();
		const FWidgetPath Under = Slate.LocateWindowUnderMouse(Slate.GetCursorPos(), Slate.GetInteractiveTopLevelWindows(), true);
		const void* Button = nullptr;
		static const FName ButtonType(TEXT("SButton")), OverlayType(TEXT("SCampaignOverlay"));
		// (the game's own screen lets the mouse through to the map, so it is in the way only when one of its panels is)
		bPointerOverPanel = false;
		for (int32 Index = Under.Widgets.Num() - 1; Index >= 0; --Index)
		{
			const TSharedRef<SWidget>& Widget = Under.Widgets[Index].Widget;
			if (!Button && Widget->GetType() == ButtonType)
			{
				Button = Widget->IsEnabled() ? &Widget.Get() : nullptr;
			}
			if (Widget->GetType() == OverlayType)
			{
				bPointerOverPanel = true;
				break;
			}
		}
		bPointerOverPanel = bPointerOverPanel || WarTable::HoldsPointer(this); // (war table hook: its lists keep their wheel)
		if (Button != HoveredButton)
		{
			HoveredButton = Button;
			if (Button)
			{
				CampaignSounds::Play(this, TEXT("tick"), 0.6f);
			}
		}
		// And every press of a button is felt: a lower, firmer tick as the mouse goes down on one.
		const bool bDown = Slate.GetPressedMouseButtons().Contains(EKeys::LeftMouseButton);
		if (bDown && !bButtonDown && Button)
		{
			CampaignSounds::Play(this, TEXT("tick"), 1.0f, 0.7f);
		}
		bButtonDown = bDown;
		// (The UI director's 84.3 check, item 3.) A right-click that lands on a panel never reaches the map, so it is
		// noted here, as the screen saw it, and answered with a line below.
		const bool bRightDown = Slate.GetPressedMouseButtons().Contains(EKeys::RightMouseButton);
		if (bRightDown && !bSlateRightDown)
		{
			bRightPressOnPanel = bPointerOverPanel;
			RightPanelPress = Slate.GetCursorPos();
		}
		else if (!bRightDown && bSlateRightDown && bRightPressOnPanel)
		{
			bRightPressOnPanel = false;
			bPanelRightClick = bPointerOverPanel && FVector2D::Distance(Slate.GetCursorPos(), RightPanelPress) <= 6.0;
		}
		bSlateRightDown = bRightDown;
	}

	// The standing choices are read once, when everything in the room is there to be told of them.
	if (!bOptionsRead)
	{
		bOptionsRead = true;
		LoadOptions();
	}

	// The music follows the war: the march while there is fighting to watch, the theme for a country at war,
	// the quiet piece for one at peace.
	if (ACampaignGameMode* Mode = GetMode())
	{
		const FCampaignSession* Now = GetSession();
		const bool bFighting = FPlatformTime::Seconds() < BattleMusicUntil || FaceOff.bVisible;
		// (Brian's score, 18 November 2026: the theme is the opening screen's; a country at war has its own two pieces.)
		const bool bInPlay = Now && !Opening.bVisible && !Now->GetView().Human.IsEmpty();
		Mode->SetMusicMood(bFighting ? TEXT("battle") : !bInPlay ? TEXT("theme") : Now->GetView().bAtWar ? TEXT("war") : TEXT("quiet"));
		Mode->DuckMusic(Newsreel.bOn);
		// One of his wars has ended: The Long Walk Home. (Counted from one month to the next of the same chair; a game
		// loaded or begun anew starts the count again.)
		if (bInPlay)
		{
			const FCampaignView& Seen = Now->GetView();
			int32 Mine = 0;
			for (int32 K = 0; K + 1 < Seen.Wars.Num(); K += 2)
			{
				Mine += Seen.Wars[K] == Seen.Human || Seen.Wars[K + 1] == Seen.Human ? 1 : 0;
			}
			if (MusicWarsOf == Seen.Human && Seen.Turn >= MusicWarsTurn && Seen.Turn <= MusicWarsTurn + 1 && Mine < MusicWars)
			{
				Mode->PlayHomecoming();
			}
			MusicWarsOf = Seen.Human;
			MusicWars = Mine;
			MusicWarsTurn = Seen.Turn;
		}
		else
		{
			MusicWarsOf.Reset();
		}
	}

	// The first time evening comes on in the room, it is said what is happening and how to hold the day.
	if (!bToldOfEvening && !bBusyWithScreens() && GetSession())
	{
		for (TActorIterator<ACampaignEnvironment> It(GetWorld()); It; ++It)
		{
			if (It->GetNight() > 0.25f)
			{
				bToldOfEvening = true;
				Notify(It->IsMonthsEnd() ? TEXT("The month is over: evening in the war room while the rest of the world moves. Morning comes with your next month. Press T to hold it at day.")
					: TEXT("Evening in the war room: the lamps are lit, and day will come round again. Press T to hold it at day."), 9.0);
			}
		}
	}

	// The newsreel: the view drifts slowly round the place while its story is told, then the next comes on.
	if (Newsreel.bOn)
	{
		if (Newsreel.Kind != 2)
		{
			Eye->RotateBy(DeltaTime * (Newsreel.Kind == 1 ? 1.2f : 1.8f));
		}
		// (the next card waits for the voice to finish this one, though not for ever)
		if (FPlatformTime::Seconds() >= Newsreel.Until && !(IsSpeaking() && FPlatformTime::Seconds() < Newsreel.Until + 8.0))
		{
			NextNewsCard();
		}
	}
	else if (BriefingAt > 0.0 && FPlatformTime::Seconds() >= BriefingAt)
	{
		BriefingAt = 0.0;
		if (!bBusyWithScreens() && GetSession())
		{
			PlayBriefing();
		}
	}

	// (tc.Speed.ContinueAhead, 0 as it comes.) While the opening screen stands with a saved campaign on offer, its own
	// questions answered and no war being begun, the rules are told what CONTINUE will tell them.
	if (Opening.bVisible && !Opening.bWorking && !Opening.SavedLine.IsEmpty() && !WarDue && !bEnterWhenLaid)
	{
		if (ACampaignGameMode* AheadMode = GetMode())
		{
			AheadMode->ContinueAhead(bScripted || TheaterSpeed::PictureRun());
		}
	}

	// (tc.Speed.WarSpread) A war being begun under the opening's plate: begun, laid a step a frame, then entered.
	StepWar();

	// History being played for the opening screen: the screen has said so for a few frames; now do it. (With
	// tc.Speed.NationsAside it is being worked out on the rules' own thread instead, and laid when it is in.)
	if (Opening.bWorking && !bNationsAsked && (bScripted || !TheaterSpeed::NationsAside() || TheaterSpeed::PictureRun()) && ++WorkingFrames >= 3)
	{
		Opening.bWorking = false;
		LoadGrandNations();
		++Opening.Revision;
	}

	// Keys: W A S D or the arrows slide the view, Q and E turn it, + and - zoom.
	FVector2D Slide = FVector2D::ZeroVector;
	if (IsInputKeyDown(EKeys::W) || IsInputKeyDown(EKeys::Up)) Slide.Y += 1.0;
	if (IsInputKeyDown(EKeys::S) || IsInputKeyDown(EKeys::Down)) Slide.Y -= 1.0;
	if (IsInputKeyDown(EKeys::D) || IsInputKeyDown(EKeys::Right)) Slide.X += 1.0;
	if (IsInputKeyDown(EKeys::A) || IsInputKeyDown(EKeys::Left)) Slide.X -= 1.0;
	Eye->Pan(Slide, DeltaTime);
	if (IsInputKeyDown(EKeys::Q)) Eye->RotateBy(-70.0f * DeltaTime);
	if (IsInputKeyDown(EKeys::E)) Eye->RotateBy(70.0f * DeltaTime);
	if (IsInputKeyDown(EKeys::Equals) || IsInputKeyDown(EKeys::Add)) Eye->ZoomBy(-12.0f * DeltaTime);
	if (IsInputKeyDown(EKeys::Hyphen) || IsInputKeyDown(EKeys::Subtract)) Eye->ZoomBy(12.0f * DeltaTime);

	float MouseX = 0.0f, MouseY = 0.0f;
	const bool bHaveMouse = GetMousePosition(MouseX, MouseY);
	const FVector2D Mouse(MouseX, MouseY);
	const FVector2D MouseDelta = (bHaveMouse && bHaveLastMouse) ? Mouse - LastMouse : FVector2D::ZeroVector;

	int32 ViewWidth = 0, ViewHeight = 0;
	GetViewportSize(ViewWidth, ViewHeight);

	// A bigger window is not allowed to cost more: the picture is drawn at about the same number of
	// points whatever the window's size, and Unreal's upscaler fills in the rest.
	if (ViewWidth != SizedForWidth || ViewHeight != SizedForHeight)
	{
		SizedForWidth = ViewWidth;
		SizedForHeight = ViewHeight;
		if (ViewWidth > 0 && ViewHeight > 0)
		{
			// ("-TheaterMapSize=67": the map drawn at that many hundredths of a 1600 by 1000 window each way, for timing a trim before it is decided.)
			// (The art director's group A, item 5: the map at two thirds of a 1600 by 1000 window each way. It was at
			// about four fifths. "-TheaterOldLight" keeps the old size with the old light.)
			static const double Budget = []
			{
				int32 Hundredths = 0;
				return FParse::Value(FCommandLine::Get(), TEXT("TheaterMapSize="), Hundredths) && Hundredths >= 40 && Hundredths <= 100
					? 1600.0 * 1000.0 * (Hundredths / 100.0) * (Hundredths / 100.0)
					: FParse::Param(FCommandLine::Get(), TEXT("TheaterOldLight")) ? 1250.0 * 780.0 : 1072.0 * 670.0;
			}();
			// (Sharp lettering, 18 November 2026; the UI director's ruling (c). The game is drawn at the panel's own fine
			// pixels, two to a point on Brian's Mac (bAllowHighDPIInGameMode), so that every card and line of type is
			// crisp where it was one soft pixel to a point. The map keeps the size it was drawn at: it is made at half
			// the window's pixels each way, as it was when macOS did the doubling, and only the lettering and the
			// cards are laid over it at all of them. Measured dragged over New York with the frame limit lifted: 94
			// frames a second so, 96 before; with the map upscaled to every fine pixel it was 57. A window that is not
			// that large (a picture run's 1600 by 1000) is drawn as it always was. "-nohighdpi" is Unreal's own switch
			// for one pixel to a point.)
			float Fine = 1.0f;
			if (GEngine && GEngine->GameViewport)
			{
				const TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow();
				Fine = Window.IsValid() ? Window->GetDPIScaleFactor() : 1.0f;
			}
			const bool bFine = Fine >= 1.5f && static_cast<double>(ViewWidth) * ViewHeight > 2400000.0;
			const double Each = bFine ? Fine : 1.0;
			if (IConsoleVariable* Second = IConsoleManager::Get().FindConsoleVariable(TEXT("r.SecondaryScreenPercentage.GameViewport")))
			{
				Second->Set(bFine ? FMath::RoundToInt32(100.0f / Fine) : 100, ECVF_SetByCode);
			}
			const int32 Percent = FMath::Clamp(FMath::RoundToInt32(100.0 * FMath::Sqrt(Budget / ((ViewWidth / Each) * (ViewHeight / Each)))), 50, 100);
			if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage")))
			{
				Variable->Set(Percent, ECVF_SetByCode);
			}
			UE_LOG(LogTheater, Display, TEXT("Window: %d by %d pixels, %.1f to a point; the map is drawn at %d by %d and %s"), ViewWidth, ViewHeight, Fine,
				FMath::RoundToInt32(ViewWidth / Each * Percent / 100.0), FMath::RoundToInt32(ViewHeight / Each * Percent / 100.0),
				bFine ? TEXT("the lettering at every pixel") : TEXT("filled out to the window by Unreal's upscaler"));
		}
	}

	// What the pointer is over: a piece if it is on one (its counters, pole or colours), and the ground behind it.
	FVector PointerWorld;
	const bool bOnTable = bHaveMouse && PointerOnTable(PointerWorld);
	// (The UI director's HUD read, 22 November: mend 1.) An airfield's badge stands for its airfield, as an army's figure
	// stands for its ground: the pointer on it points at that field and its province, for the lit ground, the tip
	// ("6 air groups based here") and a click, which opens the airfield. It is drawn over the table, so no piece behind
	// it is pointed at.
	const int32 OnFieldBadge = bHaveMouse ? FieldBadgeUnder(Mouse) : INDEX_NONE;
	int32 PointedRegion = OnFieldBadge != INDEX_NONE ? OnFieldBadge : bOnTable ? Map->RegionAtWorld(PointerWorld) : INDEX_NONE;
	PointerMap = bOnTable ? Map->WorldToMap(PointerWorld) : FVector2D::ZeroVector;
	bPointerOnWater = bOnTable && PointedRegion == INDEX_NONE;
	// (Brian, 24 November 2026: "its hard to click on an airfield"; the art director's spec, item 1.) With nothing in hand
	// an airfield is pointed at from anywhere in a ring 28 of the screen's units across round the middle of its runway,
	// whatever the height of the eye (FieldInRing). With an army, a fleet or an agent in hand only on the field itself,
	// as before, so that no order is turned into a look at an airfield.
	// (Only where the rules keep airfields, the grand campaign's air war: elsewhere the field spots are works on the
	// ground, and the ring would only steal the province's clicks.) The overlap is judged afresh each frame, and a click's
	// swap lasts until the pointer moves 6 units off, whatever it moves over (the code review of 18:30Z).
	const bool bHandsFree = ArmyRegion == INDEX_NONE && FleetInHand == INDEX_NONE && AgentInHand == INDEX_NONE;
	const bool bFieldsKept = GetSession() && GetSession()->GetView().Airfields.Num() > 0;
	bPointerInOverlap = false;
	if (!bHaveMouse || FVector2D::DistSquared(Mouse, OverlapClickAt) > FMath::Square(6.0 * GateMarkScale))
	{
		bOverlapSwapped = false;
	}
	PointedField = OnFieldBadge != INDEX_NONE ? OnFieldBadge : !bOnTable ? INDEX_NONE : bHandsFree && bFieldsKept && !bScripted ? FieldInRing(Mouse, PointedRegion) : Map->AirfieldNear(PointerMap);
	AArmyPiece* PointedPiece = nullptr;
	AArmyPiece* AimedPiece = nullptr; // (what an order would go to: never the flag that is being carried)
	int32 PointedAgent = INDEX_NONE;
	{
		FVector RayOrigin, RayDirection;
		if (bHaveMouse && !bScripted && OnFieldBadge == INDEX_NONE && DeprojectMousePositionToWorld(RayOrigin, RayDirection))
		{
			PointedPiece = Map->PieceAtRay(RayOrigin, RayDirection);
			AimedPiece = (PointedPiece && (PointedPiece == HeldPiece.Get() || PointedPiece == HeldFleetPiece.Get())) ? Map->PieceAtRay(RayOrigin, RayDirection, nullptr, PointedPiece) : PointedPiece;
			// (Brian, 24 November 2026 21:53Z: "i cant click on the london airfield".) Where another country's corps stands on
			// or beside a field, as an ally's do at London, its pole and counters took the pointer from the field. With nothing
			// in hand, inside an airfield's ring (on the town's turn of an overlap too, so that the next click there is the
			// field's), another country's army keeps the pointer only on its colours; its pole, counters and guns leave it to
			// the field. (A click on another country's flag only looks at the ground it stands on.) The player's own pieces
			// still win, one that stands behind the army giving way too. Fleets are left alone: a fleet at anchor shows no
			// colours. With no nation of his own (his country fallen, a war watched) nothing changes: the airfield's page
			// would not open. And it is judged before the agent is, so that an agent beside such an army is not passed over.
			if (PointedPiece && (PointedField != INDEX_NONE || bPointerInOverlap) && bHandsFree && bFieldsKept && GetSession()
				&& !GetSession()->GetView().Human.IsEmpty())
			{
				const FString& Leads = GetSession()->GetView().Human;
				auto GivesWay = [&Leads, &RayOrigin, &RayDirection](const AArmyPiece* Stander)
				{
					return Stander->IsArmy() && Stander->GetNationTag() != Leads && !Stander->ColoursHitByRay(RayOrigin, RayDirection);
				};
				if (GivesWay(PointedPiece))
				{
					AArmyPiece* Behind = Map->PieceAtRay(RayOrigin, RayDirection, nullptr, PointedPiece);
					PointedPiece = (Behind && !GivesWay(Behind)) ? Behind : nullptr;
					AimedPiece = (PointedPiece == HeldPiece.Get() || PointedPiece == HeldFleetPiece.Get()) ? nullptr : PointedPiece; // (never the flag that is being carried)
				}
			}
			// (Ruling 153; the art director's ruling of 17 November.) An agent's piece: a small thing among large ones.
			// He is taken hold of from a little way round him; but over an army's flag or base the army wins, unless
			// the pointer is on his own body.
			bool bOnHisBody = false;
			PointedAgent = Map->AgentAtRay(RayOrigin, RayDirection, &bOnHisBody);
			if (IsAgentFlagStyle())
			{
				// (Release 2, the flag over a spy.) The flag over him is his as much as his hat is: on it, the pointer is on
				// him, over a flag of an army's too (his is drawn over everything on the table).
				const int32 OnHisFlag = AgentFlagUnder(Mouse);
				if (OnHisFlag != INDEX_NONE)
				{
					PointedAgent = OnHisFlag;
					bOnHisBody = true;
				}
			}
			if (PointedAgent != INDEX_NONE && PointedPiece && !bOnHisBody)
			{
				PointedAgent = INDEX_NONE;
			}
			else if (PointedAgent != INDEX_NONE)
			{
				PointedPiece = nullptr;
			}
		}
	}

	// (The same spec.) Inside its ring the airfield wins over the province and the town's plate: the pointer points at the
	// field's own province, for the lit ground, the tip and the click. A piece or an agent under the pointer still wins
	// (another country's piece only on its colours, above).
	if (OnFieldBadge == INDEX_NONE && (PointedPiece || PointedAgent != INDEX_NONE))
	{
		PointedField = INDEX_NONE; // (a piece or an agent under the pointer takes the click, so neither the tip nor the card is the airfield's)
	}
	if (PointedField != INDEX_NONE && OnFieldBadge == INDEX_NONE && bHandsFree && bFieldsKept)
	{
		PointedRegion = PointedField;
		bPointerOnWater = false;
	}

	// (What an order would go to: the army whose figure is under the pointer, or else the ground. See AimedOf.)
	const int32 AimedRegion = AimedOf(PointedAgent == INDEX_NONE ? AimedPiece : nullptr, PointedRegion);

	// The other nations' month plays itself out, a nation at a time.
	if (bWatching && FPlatformTime::Seconds() >= WatchNext)
	{
		WatchNextStep();
	}
	// ---- (release 2, the enemy's month near you) the step's arrows grow out from where each army came from
	if (bArrowsGrowing && Map.IsValid())
	{
		const double Grow = TheaterEnemyMoves::Grown(FPlatformTime::Seconds() - ArrowsSince);
		if (Grow > 0.0)
		{
			Map->ShowStepArrows(ArrowsShown, static_cast<float>(Grow));
		}
		bArrowsGrowing = Grow < 1.0;
	}
	// ---- (end release 2)
	// ---- (release 2, captured orders; Rules captured.ts) The plans he holds lie on the table through his own month:
	// the arrows of the orders he took with an enemy general, as the rules give them with the view. The watch of the
	// others' month owns the table's arrows while it runs, and these come back when it is over.
	if (Map.IsValid())
	{
		if (bWatching || bArrowsGrowing || ArrowsShown.Num() > 0)
		{
			OrdersDrawn = 0;
		}
		else
		{
			FCampaignSession* Held = GetSession();
			const uint32 Stamp = Held && Held->GetView().bCaptured ? Held->GetView().OrdersStamp : 0;
			if (Stamp != OrdersDrawn)
			{
				TArray<FStepArrow> Plan;
				if (Stamp != 0)
				{
					for (const FOrdersArrow& Arrow : Held->GetView().OrdersArrows)
					{
						FStepArrow Drawn;
						Drawn.From = Arrow.From;
						Drawn.To = Arrow.To;
						Drawn.Nation = Arrow.Nation;
						Drawn.Kind = 0; // (an army coming: the blow has not fallen)
						Drawn.bWar = true;
						Drawn.Corps = Arrow.Corps;
						Plan.Add(MoveTemp(Drawn));
					}
				}
				Map->ShowStepArrows(Plan, Plan.Num() > 0 ? 1.0f : 0.0f);
				OrdersDrawn = Stamp;
			}
		}
	}
	// ---- (end release 2, captured orders)
	const bool bBusy = IsTableBusy();
	// (Speed, b414 mark 1.) An order still being answered: the map takes no other order, and the pointer asks the rules
	// nothing, until it is on the table. (The ground under the pointer stays lit: that asks nothing.) It is asked afresh at
	// each gate, never kept from the top of the tick: a march given by this very tick's release must already hush this
	// tick's road and tip, or their questions would wait out the whole order on the frame of the press.

	// (Speed, tc.Speed.HandAhead; the Mac's campaign logs of 23 December 2026: the frame in which an army was taken in
	// hand was 42 to 72 ms long, 15 to 20 of it the rules' answers.) The pointer resting on one of his flags that is not
	// in hand, or pressed there and waiting to see whether it is a click: what its army will ask of the rules as it is
	// taken up is asked now, beside the table, so that the press finds it answered. The same flag two frames running: a
	// pointer only passing over a flag asks nothing. (Asked once: the rules' session knows what it has kept.)
	{
		AArmyPiece* Rested = !bBusy && !IsAnswering() && !bRightHeld && (!bLeftHeld || WaitingFlag.Get() == PointedPiece) && !bPointerOverPanel
			&& PointedPiece && RingedPiece.Get() != PointedPiece && CanPickUp(PointedPiece) ? PointedPiece : nullptr;
		if (Rested && RestedFlag.Get() == Rested)
		{
			HandAheadIn(Rested->GetRegionId());
		}
		RestedFlag = Rested;
	}
	// (The same, in a run's steps: the press that follows the rest, a quarter of a second on. See PickUpRested.)
	if (RestedPickUp != INDEX_NONE && FPlatformTime::Seconds() >= RestedPickUpAt)
	{
		const int32 RestedDue = RestedPickUp;
		RestedPickUp = INDEX_NONE;
		if (!bBusy && !IsAnswering())
		{
			PickUpArmyIn(RestedDue);
		}
	}

	// (The UI director's 84.3 check, item 3.) An army picked up by a hand: once the view is still and its tray is laid out,
	// the map is framed so the ground it can reach lies clear of the tray, the chips and every other panel. A press that
	// becomes a carry, a turn of the view or an order given first leaves the map where it is.
	{
		const FVector CameraSpot = PlayerCameraManager ? PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
		const bool bViewStill = FVector::DistSquared(CameraSpot, LastCameraSpot) < 1.0;
		LastCameraSpot = CameraSpot;
		if (FrameReachFor != INDEX_NONE)
		{
			const double Now = FPlatformTime::Seconds();
			if (FrameReachFor != ArmyRegion || bHandOrdered || bScripted || bWatching || bDragging || bTurning || Now > FrameReachUntil)
			{
				FrameReachFor = INDEX_NONE;
			}
			else if (!bBusy && !bLeftHeld && !bRightHeld && Now >= FrameReachFrom && bViewStill)
			{
				FrameReachFor = INDEX_NONE;
				FrameReach();
			}
		}
	}

	// (Ruling 205(c).) The first night of a campaign says once, on the paper line, that it is night and which key holds
	// the hour: Brian took the night for the fog of war (17 November 2026).
	if (!bNightTold && !bScripted && !bBusy)
	{
		TActorIterator<ACampaignEnvironment> Room(GetWorld());
		if (Room && Room->GetTimeKeeping() == 0 && Room->GetNight() > 0.55f)
		{
			bNightTold = true;
			Notify(TEXT("Night has fallen and passes in about a minute. Press T to hold the room at day."), 10.0); // (the UI director's words, 17 November)
		}
	}
	// The pointer resting at the very edge of the window slides the table that way, as in any game of the kind.
	// (Only after a moment's rest there, so a pointer on its way out of the window does not tug the map along.)
	{
		FVector2D Push = FVector2D::ZeroVector;
		if (bEdgeScroll && bHaveMouse && !bScripted && !bBusy && !bLeftHeld && !bRightHeld && ViewWidth > 0 && ViewHeight > 0 && FSlateApplication::Get().IsActive())
		{
			const double Margin = 4.0;
			if (Mouse.X <= Margin) Push.X -= 1.0;
			if (Mouse.X >= ViewWidth - 1 - Margin) Push.X += 1.0;
			if (Mouse.Y <= Margin) Push.Y += 1.0;
			if (Mouse.Y >= ViewHeight - 1 - Margin) Push.Y -= 1.0;
		}
		EdgeRest = Push.IsZero() ? 0.0f : EdgeRest + DeltaTime;
		if (EdgeRest > 0.3f)
		{
			Eye->Pan(Push * 0.85, DeltaTime);
		}
	}

	// ---- (Release 2, tc.Map.Trackpad) The fingers on a trackpad since the last frame, as TakeTrackpad gathered them: a
	// slide drags the table under them as the left button does; Option with it tilts and turns the view as in the land
	// battle (a slide the screen's height, 120 degrees; its width, 180); a pinch zooms where the pointer is (a notch for
	// each tenth of the fingers' spread, as in the land battle); a twist turns the view.
	if (!FingersSlide.IsZero() || !FingersTurn.IsZero() || FingersPinch != 0.0f || FingersTwist != 0.0f)
	{
		const float Fine = PixelsPerPoint(); // (the fingers are counted in points, the viewport in its pixels)
		if (!FingersSlide.IsZero())
		{
			SlideTable(*Eye, FingersSlide * Fine, ViewWidth);
		}
		if (!FingersTurn.IsZero() && ViewWidth > 0 && ViewHeight > 0)
		{
			Eye->TiltBy(static_cast<float>(FingersTurn.Y / (ViewHeight / Fine) * 120.0));
			Eye->RotateBy(static_cast<float>(-FingersTurn.X / (ViewWidth / Fine) * 180.0));
		}
		if (FingersPinch != 0.0f)
		{
			FVector Under = bOnTable ? PointerWorld : FVector::ZeroVector;
			const bool bAim = bFingersAt ? TableUnder(&FingersAt, Under) : (bOnTable && !bPointerOverPanel);
			ZoomToward(*Eye, -FingersPinch * 10.0f, bAim ? &Under : nullptr);
		}
		if (FingersTwist != 0.0f)
		{
			Eye->RotateBy(FingersTwist);
		}
		FingersSlide = FingersTurn = FVector2D::ZeroVector;
		FingersPinch = FingersTwist = 0.0f;
		bFingersAt = false;
	}

	// Right button: a press and drag turns and tilts the view; a press and release gives the army in hand its order.
	if (WasInputKeyJustPressed(EKeys::RightMouseButton) && bHaveMouse)
	{
		bRightHeld = true;
		bTurning = false;
		RightPressPosition = Mouse;
		bRightGameOnPanel = bPointerOverPanel; // (item 3: an order never goes through a panel to ground the player cannot see)
	}
	if (bRightHeld && IsInputKeyDown(EKeys::RightMouseButton) && bHaveMouse)
	{
		if (!bTurning && FVector2D::Distance(Mouse, RightPressPosition) > 6.0)
		{
			bTurning = true;
		}
		if (bTurning)
		{
			Eye->RotateBy(static_cast<float>(MouseDelta.X) * 0.3f);
			Eye->TiltBy(static_cast<float>(-MouseDelta.Y) * 0.2f);
		}
	}
	// (The UI director's 84.3 check, item 3.) A right-click on a panel, with something in hand to send: the line names the
	// place beneath, and how to reach it.
	if (bPanelRightClick)
	{
		bPanelRightClick = false;
		if (!bBusy && !bScripted && (ArmyRegion != INDEX_NONE || FleetInHand != INDEX_NONE || AgentInHand != INDEX_NONE))
		{
			const FCampaignMapData& Data = Map->GetData();
			const int32 Sea = (FleetInHand != INDEX_NONE && bOnTable && bPointerOnWater) ? SeaNear(PointerMap) : INDEX_NONE;
			const FString Place = Data.Seas.IsValidIndex(Sea) ? Data.Seas[Sea].Name : Data.Regions.IsValidIndex(AimedRegion) ? Data.Regions[AimedRegion].Name : FString();
			if (!Place.IsEmpty())
			{
				Notify(FString::Printf(TEXT("%s lies under this panel: move the map, then right-click it."), *Place), 6.0);
			}
		}
	}
	if (bRightHeld && !IsInputKeyDown(EKeys::RightMouseButton))
	{
		if (!bTurning && !bBusy && !IsAnswering() && !bRightGameOnPanel)
		{
			// (Release 2, fleetattack.ts) A right-click on an enemy fleet with a fleet in hand is the order to attack it, as on
			// an enemy army with an army in hand: the card, odds first. Where fleet attacks are off it is a sea order, as before.
			// (Release 2; Brian, 26 November 2026 03:51Z) And on a fleet at peace with him: the question of war, as for an army.
			if (!FleetOrderOnFleet(AimedPiece))
			{
				// (the order itself is RightClickOn, so that the playtester's hook gives exactly the order the mouse gives)
				RightClickOn(AimedRegion, (FleetInHand != INDEX_NONE && bOnTable && bPointerOnWater) ? SeaNear(PointerMap) : INDEX_NONE, bOnTable);
			}
		}
		bRightHeld = false;
		bTurning = false;
	}

	// Left button. On one of the player's flags: a press picks the army up and shows how far it can go; dragging
	// carries the flag, and letting go over ground it can reach sends it there. Anywhere else: a click picks a
	// territory (or, with an army in hand, sends the army there if it can reach it), and a drag pulls the map along.
	if (WasInputKeyJustPressed(EKeys::LeftMouseButton) && bHaveMouse)
	{
		bLeftHeld = true;
		bDragging = false;
		PressPosition = Mouse;
		PressGate = HoverGate; // (latched now: while the button is held the hover says no padlock)
		HeldPiece.Reset();
		HeldFleetPiece.Reset();
		WaitingFlag.Reset();
		bHeldWasInHand = false;
		bFleetWasInHand = false;
		bAgentHeld = false;
		if (!bBusy && !IsAnswering() && ACampaignMapActor::IsFoeStand(PointedAgent))
		{
			// (Release 2, the spies thread of 24 November 2026.) An enemy agent his hunters uncovered is never picked up: a
			// press on it opens the secret service, where it is arrested or turned.
			PutDownAgent();
			OpenPage(TEXT("spies"));
			// (the press is the agent's, as a press on his own is: its release picks no ground and moves nothing)
			bAgentWasInHand = false;
			bAgentHeld = true;
		}
		else if (!bBusy && !IsAnswering() && PointedAgent != INDEX_NONE)
		{
			// (Ruling 153.) A press on an agent's piece picks him up, as a press on a flag picks up an army.
			bAgentWasInHand = AgentInHand == PointedAgent;
			bAgentHeld = bAgentWasInHand || PickUpAgent(PointedAgent);
		}
		else if (!bBusy && !IsAnswering() && PointedPiece && PointedPiece->IsFleet() && PointedPiece->GetForceId() != INDEX_NONE
			&& GetSession() && GetSession()->GetView().bFleetAttack && PointedPiece->GetNationTag() == GetSession()->GetView().Human)
		{
			// (Behind the "Fleets attack fleets" row, the pre-check's read of 24 November: switched off, a press on a fleet
			// drags the table as it always did, and a plain click picks the fleet up.)
			// (Release 2; Brian 23 November 2026 22:23Z: "the same way like I do when I'm moving my ground units".) A press on
			// one of the player's fleets takes hold of it, as a press on a flag takes hold of an army: dragged, it is carried;
			// let go over a sea it sails there, and over an enemy fleet it attacks. A plain click picks it up, as before.
			bFleetWasInHand = FleetInHand == PointedPiece->GetForceId();
			StopLooking();
			if (bFleetWasInHand || PickUpFleet(PointedPiece->GetForceId()))
			{
				HeldFleetPiece = PointedPiece;
			}
		}
		else if (!bBusy && !IsAnswering())
		{
			const bool bAlreadyInHand = PointedPiece && ArmyRegion != INDEX_NONE && RingedPiece.Get() == PointedPiece;
			// (Release 2, tc.Map.Trackpad; the owner plays on a trackpad, where a slide with the button down begins wherever the
			// fingers are.) A press on a flag not yet in hand waits: let go, it is a click and takes the army up; held still a
			// quarter of a second, it is taken up and can be carried; slid before that, the map moves. An army in hand is
			// carried at once, as ever.
			// (Release 2, tc.UI.GroupOrder.) Shift held with an army in hand: a press on another of his flags neither takes
			// that army up nor waits to. Let go, it is a click, and the click takes it in hand beside the first (JoinHand).
			const bool bJoining = IsGroupOrderStyle() && ArmyRegion != INDEX_NONE && FleetInHand == INDEX_NONE && !bAlreadyInHand
				&& (IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift)) && CanPickUp(PointedPiece);
			if (bJoining)
			{
				// (nothing at the press: the flag is not held, so a slide from here moves the map)
			}
			else if (IsTrackpadStyle() && !bAlreadyInHand && CanPickUp(PointedPiece))
			{
				WaitingFlag = PointedPiece;
				WaitingFlagSince = FPlatformTime::Seconds();
			}
			else
			{
				bHeldWasInHand = Hold(PointedPiece) && bAlreadyInHand;
			}
		}
	}
	if (bLeftHeld && IsInputKeyDown(EKeys::LeftMouseButton) && bHaveMouse)
	{
		if (!bDragging && FVector2D::Distance(Mouse, PressPosition) > 6.0)
		{
			bDragging = true;
			WaitingFlag.Reset(); // (release 2, tc.Map.Trackpad: a slide that began on a flag is the map's)
		}
		if (WaitingFlag.IsValid() && FPlatformTime::Seconds() - WaitingFlagSince >= 0.25)
		{
			// (release 2, tc.Map.Trackpad: held still: the army is in his hand, and follows it)
			AArmyPiece* Waited = WaitingFlag.Get();
			WaitingFlag.Reset();
			if (!IsTableBusy() && !IsAnswering())
			{
				Hold(Waited);
			}
		}
		if (bDragging && HeldPiece.IsValid())
		{
			// The flag is in the hand: it follows the pointer over the table, and the table slides along when the
			// hand comes to the edge of the view, so an army can be carried farther than the screen shows.
			if (bOnTable)
			{
				HeldPiece->Carry(PointerWorld);
			}
			if (ViewWidth > 0 && ViewHeight > 0)
			{
				const double Margin = 0.045 * ViewHeight;
				FVector2D Push = FVector2D::ZeroVector;
				if (Mouse.X < Margin) Push.X -= 1.0;
				if (Mouse.X > ViewWidth - Margin) Push.X += 1.0;
				if (Mouse.Y < Margin) Push.Y += 1.0;
				if (Mouse.Y > ViewHeight - Margin) Push.Y -= 1.0;
				Eye->Pan(Push * 0.8, DeltaTime);
			}
		}
		else if (bDragging && HeldFleetPiece.IsValid())
		{
			// (Release 2) The fleet is in the hand: it follows the pointer over the table, and the table slides along at the
			// edge of the view, as an army's flag does.
			if (bOnTable)
			{
				HeldFleetPiece->Carry(PointerWorld);
			}
			if (ViewWidth > 0 && ViewHeight > 0)
			{
				const double Margin = 0.045 * ViewHeight;
				FVector2D Push = FVector2D::ZeroVector;
				if (Mouse.X < Margin) Push.X -= 1.0;
				if (Mouse.X > ViewWidth - Margin) Push.X += 1.0;
				if (Mouse.Y < Margin) Push.Y += 1.0;
				if (Mouse.Y > ViewHeight - Margin) Push.Y -= 1.0;
				Eye->Pan(Push * 0.8, DeltaTime);
			}
		}
		else if (bDragging && bAgentHeld && AgentInHand != INDEX_NONE)
		{
			// (Ruling 169: he can be dragged like a flag.) The agent hangs over the pointer, and the table slides along
			// when the hand comes to the edge of the view.
			if (bOnTable)
			{
				Map->CarryAgent(PointerWorld);
			}
			if (ViewWidth > 0 && ViewHeight > 0)
			{
				const double Margin = 0.045 * ViewHeight;
				FVector2D Push = FVector2D::ZeroVector;
				if (Mouse.X < Margin) Push.X -= 1.0;
				if (Mouse.X > ViewWidth - Margin) Push.X += 1.0;
				if (Mouse.Y < Margin) Push.Y += 1.0;
				if (Mouse.Y > ViewHeight - Margin) Push.Y -= 1.0;
				Eye->Pan(Push * 0.8, DeltaTime);
			}
		}
		else if (bDragging && ViewWidth > 0)
		{
			// How much table one pixel covers at the point being looked at.
			const double PerPixel = 2.0 * Eye->GetDistance() * FMath::Tan(FMath::DegreesToRadians(Eye->GetHorizontalFov() * 0.5)) / ViewWidth;
			const FRotator Heading(0.0f, Eye->GetYaw(), 0.0f);
			const FVector Forward = Heading.Vector();
			const FVector Right = FRotationMatrix(Heading).GetUnitAxis(EAxis::Y);
			const double Foreshorten = 1.0 / FMath::Max(0.3, FMath::Sin(FMath::DegreesToRadians(-Eye->GetPitch())));
			Eye->PanWorld(-Right * MouseDelta.X * PerPixel + Forward * MouseDelta.Y * PerPixel * Foreshorten);
		}
	}
	if (bLeftHeld && !IsInputKeyDown(EKeys::LeftMouseButton))
	{
		if (bAgentHeld)
		{
			if (bDragging && AgentInHand != INDEX_NONE)
			{
				// Let go over a province: he is sent there. Let go over the sea, or off the table: he goes back where he stood.
				Map->ReturnAgent();
				if (bOnTable && PointedRegion != INDEX_NONE)
				{
					SendAgentTo(PointedRegion);
				}
			}
			else if (bAgentWasInHand)
			{
				PutDownAgent(); // (a plain click on the agent already in hand puts him down again)
			}
			bAgentHeld = false;
		}
		else if (HeldFleetPiece.IsValid())
		{
			if (bDragging)
			{
				// (Release 2) Let go over an enemy fleet: the attack card, odds first. Anywhere else it is the order a
				// right-click there gives: a sea (it sails there), its own harbour (home), a friendly port (its new home), an
				// enemy coast its guns reach (the shelling card). Off the table it goes back where it lay, still in hand.
				// (The carried piece goes back either way: the map moves it once the order is given.)
				HeldFleetPiece->ReturnToRest();
				// (Release 2; Brian, 26 November 2026 03:51Z: "i can't drag my fleet on top of another fleet to start a battle".)
				// Let go over the fleet of a country at peace with him: the question of war, as an army set down across a
				// frontier at peace asks it, and the attack card after a yes. It was plain sea before, and the drop said nothing.
				if (!FleetOrderOnFleet(AimedPiece) && bOnTable)
				{
					RightClickOn(AimedRegion, bPointerOnWater ? SeaNear(PointerMap) : INDEX_NONE, bOnTable);
				}
			}
			else if (bFleetWasInHand)
			{
				PutDownFleet(); // (a plain click on the fleet already in hand puts it down again)
			}
		}
		else if (WaitingFlag.IsValid())
		{
			// (release 2, tc.Map.Trackpad: a plain click on a flag takes the army up)
			if (!IsTableBusy() && !IsAnswering())
			{
				Hold(WaitingFlag.Get());
			}
		}
		else if (HeldPiece.IsValid())
		{
			if (bDragging)
			{
				DropArmy(AimedRegion, bOnTable); // (set down on an army's figure: set down on that army's ground)
			}
			else if (bHeldWasInHand)
			{
				// A plain click on the flag of the army already in hand puts it down again.
				PutDownArmy();
			}
			// Otherwise a plain click on the flag has already picked the army up.
		}
		else if (!bDragging && !bBusy && !IsAnswering())
		{
			// A second click on the same ground straight after the first goes there: the view centres on it, a little closer.
			const double ClickedAt = FPlatformTime::Seconds();
			const int32 Ground = PointedPiece && PointedPiece->IsArmy() ? PointedPiece->GetRegionId() : PointedRegion;
			// (Release 2, tc.Map.Trackpad: on open ground, no piece under the pointer, the view glides to the point itself,
			// the zoom kept but for a touch closer, and not with anything in hand or a panel over it: OpenGroundGlide. A
			// second click on a flag is as it was.)
			const bool bOpenGround = IsTrackpadStyle() && !PointedPiece;
			if (bOpenGround && OpenGroundGlide(*Eye, Mouse, bOnTable ? &PointerWorld : nullptr, Ground, bHandsFree && !bPointerOverPanel, ClickedAt))
			{
				// (glided)
			}
			// (not with an army or a fleet in hand: there a second click on the same ground is the order to go)
			else if (!bOpenGround && ArmyRegion == INDEX_NONE && FleetInHand == INDEX_NONE && Ground != INDEX_NONE && Ground == LastClickRegion && ClickedAt - LastClickAt < 0.38 && Map->GetData().Regions.IsValidIndex(Ground))
			{
				const FVector2D At = Map->GetData().Regions[Ground].Center;
				Eye->GoTo(Map->MapToWorld(At.X, At.Y), FMath::Min(Eye->GetZoom(), 0.34f), false);
				LastClickRegion = INDEX_NONE;
			}
			else if (PressGate != INDEX_NONE && (GateUnder(Mouse) == PressGate || StagedGate == PressGate) && ArmyRegion == INDEX_NONE && FleetInHand == INDEX_NONE && AgentInHand == INDEX_NONE)
			{
				// (Ruling 178(d).) The padlock is a door, for the holder alone. (The code checker, 17 November: judged on the
				// padlock pressed, still under the pointer as the button is let go, since the hover is blank while it is held.)
				OpenGateBox(PressGate);
			}
			else
			{
				LastClickRegion = Ground;
				LastClickAt = ClickedAt;
				LastClickSpot = Mouse; // (release 2, tc.Map.Trackpad: where it fell, and whether on open table with nothing in hand)
				bLastClickOpen = !PointedPiece && bHandsFree && !bPointerOverPanel && bOnTable;
				ClickOnTable(PointedPiece, PointedRegion);
				// (The art director's airfield spec, item 1.) Where a town's ring and an airfield's overlap, the next click on the
				// same spot takes the other one, and the one after that this one again.
				if (bPointerInOverlap && !PointedPiece)
				{
					bOverlapSwapped = !bOverlapSwapped;
					OverlapClickAt = Mouse;
				}
			}
		}
		bLeftHeld = false;
		bDragging = false;
		PressGate = INDEX_NONE;
		HeldPiece.Reset();
		HeldFleetPiece.Reset();
		WaitingFlag.Reset();
	}

	// A flag the pointer rests on shows it can be picked up.
	AArmyPiece* Offered = (!bBusy && !HeldPiece.IsValid() && CanPickUp(PointedPiece)) ? PointedPiece : nullptr;
	if (HoverPiece.Get() != Offered)
	{
		if (HoverPiece.IsValid())
		{
			HoverPiece->SetHovered(false);
		}
		HoverPiece = Offered;
		if (Offered)
		{
			Offered->SetHovered(true);
		}
	}
	// The pointer itself says what a right-click would do with what is in hand: cross-hairs over ground or a coast
	// that would be attacked, a barred circle over what is out of reach this month.
	EMouseCursor::Type Pointer = HeldPiece.IsValid() && bDragging ? EMouseCursor::GrabHandClosed : (Offered ? EMouseCursor::GrabHand : EMouseCursor::Default);
	// (The art director's airfield spec, item 2, and her ruling of 18:29Z: what lights up is what takes the click.) A click
	// here would open the airfield pointed at: as ClickOnTable judges it, with nothing under the pointer that a click
	// takes first and no army in hand, on a table that takes clicks.
	const bool bFieldTakesClick = PointedField != INDEX_NONE && !PointedPiece && PointedAgent == INDEX_NONE && ArmyRegion == INDEX_NONE && bOnTable
		&& !(FleetInHand != INDEX_NONE && bPointerOnWater) // (the click sails the fleet in hand)
		&& HoverGate == INDEX_NONE && PressGate == INDEX_NONE // (a click on a gate's padlock opens its box)
		&& !bBusy && !bScripted && !bPointerOverPanel && !bDragging && !IsAnswering() && bFieldsKept;
	// (Ruling 153.) An agent the pointer rests on shows that he can be picked up; one being carried is in a closed hand.
	Map->SetAgentHovered(bBusy ? INDEX_NONE : PointedAgent);
	if (bAgentHeld && bDragging)
	{
		Pointer = EMouseCursor::GrabHandClosed;
	}
	else if (!bBusy && PointedAgent != INDEX_NONE)
	{
		// (release 2: an uncovered enemy agent is pressed, not taken up)
		Pointer = ACampaignMapActor::IsFoeStand(PointedAgent) ? EMouseCursor::Hand : EMouseCursor::GrabHand;
	}
	// (Ruling 163.) With an agent in hand no reach is lit: the province under the pointer and its one ring are edged as
	// the ground he would watch from there.
	// (Release 2: not while he cannot be sent, on the road or in training, when a right-click meets the rules' refusal.)
	const FViewAgent* HeldAgent = AgentInHand == INDEX_NONE ? nullptr : GetAgentInHand();
	Map->SetWatchEdge(!HeldAgent || !HeldAgent->Stuck.IsEmpty() || bBusy ? INDEX_NONE : StagedHover != INDEX_NONE ? StagedHover : (bScripted || bPointerOverPanel || !bOnTable) ? INDEX_NONE : PointedRegion);
	if (Pointer == EMouseCursor::Default && !bBusy && !bScripted && !bTurning && !bPointerOverPanel && bOnTable)
	{
		if (ArmyRegion != INDEX_NONE && AimedRegion != INDEX_NONE && AimedRegion != ArmyRegion)
		{
			const FReachRegion* There = FindReach(AimedRegion);
			Pointer = !There ? EMouseCursor::SlashedCircle : (There->bAttack || There->IsWar()) ? EMouseCursor::Crosshairs : EMouseCursor::Default;
		}
		else if (FleetInHand != INDEX_NONE)
		{
			const FCampaignSession* Now = GetSession();
			const FViewFleet* Held = Now ? Now->GetView().Fleets.FindByPredicate([this](const FViewFleet& Each) { return Each.Id == FleetInHand; }) : nullptr;
			if (Held && FleetHand.bFleetAttack && IsEnemyFleet(AimedPiece, Now->GetView()))
			{
				// (Release 2) Over a fleet of a nation at war with his that it can be sent at: the sights. Over one out of reach: the bar.
				Pointer = FleetHand.Attack.Contains(AimedPiece->GetForceId()) ? EMouseCursor::Crosshairs : EMouseCursor::SlashedCircle;
			}
			else if (Held && FleetHand.bFleetAttack && AimedPiece && AimedPiece->IsFleet() && AimedPiece->GetForceId() != INDEX_NONE
				&& AimedPiece->GetForceId() != FleetInHand && !AimedPiece->GetNationTag().IsEmpty() && AimedPiece->GetNationTag() != Now->GetView().Human
				&& !Now->GetView().Allied.Contains(AimedPiece->GetNationTag()))
			{
				// (Release 2; Brian, 26 November 2026 03:51Z) Over the fleet of a country at peace: the sights where war can be
				// declared on it and the fleet in hand could then be sent at it, as over a frontier at peace with an army in
				// hand (let go there, the question of war comes first); the bar where it could not (let go, he is told why).
				// FleetHand.Peace is the rules' quick reading at peace until a drop there has read the war declared, which is
				// kept in its place (FleetOnFleetAtPeace).
				const FString* Why = FleetHand.Peace.Find(AimedPiece->GetForceId());
				Pointer = (Why && Why->IsEmpty()) ? EMouseCursor::Crosshairs : EMouseCursor::SlashedCircle;
			}
			else if (Held && bPointerOnWater)
			{
				Pointer = Held->Reach.Contains(SeaNear(PointerMap)) ? EMouseCursor::Default : EMouseCursor::SlashedCircle;
			}
			else if (Held && PointedRegion != INDEX_NONE)
			{
				const bool bShell = FleetHand.bGrand && !FleetHand.bShelled && FleetHand.Coasts.Contains(PointedRegion);
				// (1.5.2) its own harbour is refused while it is held, or cut off with no harbour on its side
				const bool bHomeShut = !FleetHand.Held.IsEmpty() || (!FleetHand.Cut.IsEmpty() && FleetHand.HomeTip.IsEmpty());
				Pointer = bShell ? EMouseCursor::Crosshairs : ((PointedRegion == Held->Base && !bHomeShut) || Held->Bases.Contains(PointedRegion)) ? EMouseCursor::Default : EMouseCursor::SlashedCircle;
			}
		}
		else if (bHandsFree && bFieldTakesClick)
		{
			// (The art director's airfield spec, item 2.) Over an airfield a click would open: the hand.
			Pointer = EMouseCursor::Hand;
		}
	}
	CurrentMouseCursor = Pointer;
	// (The same, item 2.) That airfield ringed in brass on the screen (CampaignHUD, under the towns' plates), and the one the
	// photographer's pointer is staged on.
	{
		const int32 Ringed = (StagedHover != INDEX_NONE && bStagedField) ? StagedHover : bFieldTakesClick ? PointedField : INDEX_NONE;
		// (kept on the table, and put on the screen as the plates are painted, with the view of that frame)
		if (Ringed == INDEX_NONE || !Map->GetAirfieldOutline(Ringed, FieldOutline))
		{
			FieldOutline.Reset();
		}
	}

	// Whatever the pointer rests on is lit faintly, and with an army in hand the road to it is drawn.
	if (!bScripted && !bTurning && (!bDragging || HeldPiece.IsValid()))
	{
		Map->SetHoveredRegion(bBusy || bPointerOverPanel ? INDEX_NONE : AimedRegion); // (nor is the ground behind a panel lit)
		if (ArmyRegion != INDEX_NONE && !bBusy && !IsAnswering())
		{
			ShowRouteTo(AimedRegion);
		}
	}

	Map->SetShowProvinces(IsInputKeyDown(EKeys::P)); // (held: every province line at full strength)
	// (release 1) Held: every piece is lifted off the table, to read the bare ground under it. ("-TheaterBareGround" holds it for a picture.)
	{
		static const bool bHeldForPicture = FParse::Param(FCommandLine::Get(), TEXT("TheaterBareGround"));
		Map->SetPiecesShown(!(IsInputKeyDown(EKeys::B) || bHeldForPicture));
	}
	// (release 1) The admiral's chart: asked for as a view of the map, or laid out whenever a fleet is in hand. ("-TheaterChart" holds it for a picture.)
	if (const FCampaignSession* Now = GetSession())
	{
		static const bool bChartForPicture = FParse::Param(FCommandLine::Get(), TEXT("TheaterChart"));
		Map->ShowChart(bChartView || FleetInHand != INDEX_NONE || bChartForPicture, Now->GetView().SeaSearch, Now->GetView().OldSightings);
	}
	{
		// ("-TheaterSinking=6:GER:bb,6:UK:ca" sends ships down in a sea for a picture, once the table is laid)
		static bool bSunkForPicture = false;
		FString Asked;
		if (!bSunkForPicture && !Opening.bVisible && GetWorld() && GetWorld()->GetTimeSeconds() > 3.0 && FParse::Value(FCommandLine::Get(), TEXT("TheaterSinking="), Asked, false))
		{
			bSunkForPicture = true;
			TArray<FString> Each;
			Asked.ParseIntoArray(Each, TEXT(","));
			// (and "6:UK:bb:Hood:1418:1415" names her for the memorial plate, with her crew and the men lost; a seventh
			// part "pair" is two light carriers counted as one, and "-" for the name is a ship the record has no name for)
			TArray<FSinking> NamedForPicture;
			for (int32 Nth = 0; Nth < Each.Num(); ++Nth)
			{
				TArray<FString> Parts;
				const int32 Given = Each[Nth].ParseIntoArray(Parts, TEXT(":"));
				if ((Given == 3 || Given >= 6) && !Parts[0].StartsWith(TEXT("r")))
				{
					Map->AddSinking(FCString::Atoi(*Parts[0]), Parts[1], Parts[2], Nth);
				}
				if (Given >= 6)
				{
					FSinking& Sinking = NamedForPicture.AddDefaulted_GetRef();
					Sinking.Zone = Parts[0].StartsWith(TEXT("r")) ? INDEX_NONE : FCString::Atoi(*Parts[0]); // ("r412" for the sea is a harbour: province 412)
					Sinking.Region = Parts[0].StartsWith(TEXT("r")) ? FCString::Atoi(*Parts[0].Mid(1)) : INDEX_NONE;
					Sinking.Nation = Parts[1];
					Sinking.Class = Parts[2];
					FLostHull& Hull = Sinking.Ships.AddDefaulted_GetRef();
					Hull.Name = Parts[3] == TEXT("-") ? FString() : Parts[3];
					Hull.Class = Parts[2];
					Hull.Crew = FCString::Atoi(*Parts[4]);
					Hull.Lost = FCString::Atoi(*Parts[5]);
					Hull.bPair = Parts.IsValidIndex(6) && Parts[6] == TEXT("pair");
					Hull.Type = Parts.IsValidIndex(6) && Parts[6] != TEXT("pair") ? Parts[6] : FString(); // (or her type, as "battlecruiser")
				}
			}
			Remember(NamedForPicture, true);
		}
	}
	// (release 1) The lamp over the army or the fleet in hand.
	Map->SetHandLamp(RingedPiece.IsValid() && ArmyRegion != INDEX_NONE ? RingedPiece.Get() : FleetInHand != INDEX_NONE ? Map->FindFleetPiece(FleetInHand) : nullptr);
	// (release 1) Views kept under 6, 7, 8 and 9: Shift with the key keeps the view, the key alone comes back to it.
	if (!Opening.bVisible && !Newsreel.bOn && !bWatching)
	{
		static const FKey Keys[4] = { EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
		for (int32 Slot = 0; Slot < 4; ++Slot)
		{
			if (WasInputKeyJustPressed(Keys[Slot]))
			{
				if (IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift))
				{
					KeepView(Slot);
				}
				else
				{
					GoToKeptView(Slot);
				}
			}
		}
	}
	// (Release 2, the art director's ruling of 22 November, after run 4.) While an order's result card is up over the
	// table, the ink the order began stands at its start; as the card is put away, by whatever way, its second begins.
	// Read here every frame rather than at each way the card goes, so that none is missed. (Not in the month's replay.)
	Map->HoldInk(FaceOff.bVisible && FaceOff.bResolved && !bWatching);
	const bool bBordersNow = MonthLaid.bOn && Map->DrawsBordersNow();
	const double BordersBegan = FPlatformTime::Seconds();
	Map->UpdateForCamera(Eye->GetDistance(), Eye->GetYaw(), Eye->GetFocus());
	if (bBordersNow)
	{
		NoteMonthPart(TEXT("the borders"), BordersBegan);
	}

	// A tip that follows the pointer: what the province under it is, whose, what it is worth and who stands there.
	// (no tip for the ground behind a panel the pointer is on)
	const bool bStagedTip = StagedHover != INDEX_NONE && Map->GetData().Regions.IsValidIndex(StagedHover);
	if (bStagedTip)
	{
		const FCampaignRegion& Staged = Map->GetData().Regions[StagedHover];
		ProjectWorldLocationToScreen(Map->MapToWorld(Staged.Centroid.X, Staged.Centroid.Y), StagedPointer);
	}
	// (The UI director's 84.3 check, item 4: after Tab has moved the view, no box until the pointer itself moves.)
	if (bTipHushed && bHaveMouse && FVector2D::DistSquared(Mouse, TipHushedAt) > 9.0)
	{
		bTipHushed = false;
	}
	// (while pictures are being taken the real pointer, wherever it happens to lie, says nothing)
	const int32 TipRegion = bStagedTip ? StagedHover : (bScripted || bBusy || IsAnswering() || !bHaveMouse || bLeftHeld || bRightHeld || bPointerOverPanel || bTipHushed) ? INDEX_NONE : AimedRegion;
	const int32 TipField = TipRegion == INDEX_NONE ? INDEX_NONE : bStagedTip ? (bStagedField ? StagedHover : INDEX_NONE) : PointedField;
	const int32 TipHand = ArmyRegion * 4 + (bByRail ? 1 : 0) + (bBySea ? 2 : 0) + (AgentInHand + 1) * 100003;
	if (TipRegion != HoverTipRegion || TipField != HoverTipField || TipHand != HoverTipHand)
	{
		THEATER_SPEED_SCOPE(HoverTip);
		HoverTipRegion = TipRegion;
		HoverTipField = TipField;
		HoverTipHand = TipHand;
		HoverTip = FText::GetEmpty();
		HoverTipMarked = FText::GetEmpty();
		HoverGlance = FHoverGlance();
		FCampaignSession* Session = GetSession();
		if (Session && Map->GetData().Regions.IsValidIndex(TipRegion))
		{
			const FCampaignRegion& Region = Map->GetData().Regions[TipRegion];
			const FCampaignView& View = Session->GetView();
			const FString Holder = View.RegionHolder.IsValidIndex(TipRegion) ? View.RegionHolder[TipRegion] : Region.Owner;
			const FCampaignNation* Nation = Map->GetData().FindNation(Holder);
			const FString Standing = View.RegionStanding.IsValidIndex(TipRegion) ? View.RegionStanding[TipRegion] : FString();
			FString Line = FString::Printf(TEXT("%s  \u00B7  %s%s"), *Region.Name, Nation ? *Nation->Name : *Holder,
				Standing == TEXT("own") ? TEXT(" (yours)") : Standing == TEXT("enemy") ? TEXT(" (enemy)") : Standing == TEXT("ally") ? TEXT(" (ally)") : Standing == TEXT("neutral") ? TEXT(" (at peace)") : TEXT(""));
			// (Release 2, the art director's read of run 2, 22 November: mend 1, two hover tips.) Where the paper card
			// shows, its title and kind say this first line already, and its garrison line says the holder's own army; what
			// is left of the slip is folded into the card's foot (see the end of this), so one tip stands by the pointer.
			const int32 TipHeadEnds = Line.Len();
			FString TipCardSaid;
			bool bFieldCard = false; // (the airfield's paper card: it says what the field's slip says)
			int32 FieldSlipEnds = 0; // (where that slip ends: what is said after it is folded into the card's foot)
			TArray<FString> Worth;
			// What the place pays a month, where the rules have said; its victory points where they have not.
			if (const FTownInfo* Town = Map->TownOf(TipRegion))
			{
				if (Town->Worth > 0) { Worth.Add(FString::Printf(TEXT("pays %d a month"), Town->Worth)); }
			}
			else if (Region.VictoryPoints > 0) { Worth.Add(FString::Printf(TEXT("worth %d"), Region.VictoryPoints)); }
			if (Region.Factories > 0) { Worth.Add(FString::Printf(TEXT("%d %s"), Region.Factories, Region.Factories == 1 ? TEXT("factory") : TEXT("factories"))); }
			if (Region.bOil) { Worth.Add(TEXT("oil")); }
			if (HasHarbour(TipRegion)) { Worth.Add(TEXT("harbor")); }
			// ---- (release 2, tc.Map.TownStanding; Brian, 16 December 2026: "its hard to see the size or value of a city")
			// (the line under the head says the town's standing, and from what: the same figures as its tag)
			const FString StandingSaid = TownStandingLine(TipRegion);
			if (!StandingSaid.IsEmpty())
			{
				Line += TEXT("\n") + StandingSaid;
				Worth.Reset(); // (said in the standing's line)
			}
			// ---- (end release 2)
			if (Worth.Num() > 0)
			{
				Line += TEXT("\n") + FString::Join(Worth, TEXT("  \u00B7  "));
			}
			// (Rulings 112 to 114: a railway known to be cut says so, with its cause and month, in the rules' words.)
			FString CutLine;
			if (const FViewCut* Cut = View.Cuts.FindByPredicate([TipRegion](const FViewCut& Each) { return Each.Region == TipRegion; }))
			{
				if (!Cut->Short.IsEmpty())
				{
					CutLine = Cut->Short.Left(1).ToUpper() + Cut->Short.Mid(1) + (Cut->How == TEXT("now") ? TEXT(": no train runs through") : TEXT(""));
					Line += TEXT("\n") + CutLine;
				}
			}
			// (Release 2, Brian's city at a glance; the art director's spec, section 3.) Over a town that wears a plate, a
			// paper card says its marks in words, a line each, in the plate's order: the garrison, what is on order, what
			// is going up, what is damaged. What it has on order is said there, and not again in the lines below.
			const FCityGlance* GlanceHere = TipField == INDEX_NONE ? View.Glance.FindByPredicate([TipRegion](const FCityGlance& Each) { return Each.Region == TipRegion; }) : nullptr;
			if (GlanceHere)
			{
				const FTownInfo* GlanceTown = Map->TownOf(TipRegion);
				HoverGlance.bValid = true;
				HoverGlance.Title = GlanceTown && !GlanceTown->Name.IsEmpty() ? GlanceTown->Name : Region.Name;
				const FString Size = GlanceTown && !GlanceTown->Size.IsEmpty() ? GlanceTown->Size.ToLower() : FString(TEXT("town"));
				// (whose it is: the slip's first line, which said so, is set aside under the card)
				const FString HeldBy = Nation ? Nation->Name : Holder;
				HoverGlance.Kind = GlanceHere->bOwn ? FString::Printf(TEXT("your %s"), *Size)
					: Standing == TEXT("enemy") ? FString::Printf(TEXT("enemy %s \u00B7 %s"), *Size, *HeldBy)
					: FString::Printf(TEXT("%s at peace \u00B7 %s"), *Size, *HeldBy);
				if (GlanceHere->bSpied)
				{
					HoverGlance.Kind += GlanceHere->Ago <= 0 ? FString(TEXT(" \u00B7 seen this month")) : FString::Printf(TEXT(" \u00B7 seen %d mo ago"), GlanceHere->Ago);
				}
				if (!GlanceHere->GarrisonFigure.IsEmpty())
				{
					FHoverGlanceLine& Said = HoverGlance.Lines.AddDefaulted_GetRef();
					Said.Sign = TEXT("defence");
					Said.Figure = GlanceHere->GarrisonFigure;
					Said.Words = GlanceHere->GarrisonWords;
				}
				if (!GlanceHere->OrderFigure.IsEmpty())
				{
					const FCityOrders* GlanceSigned = View.CityOrders.FindByPredicate([TipRegion](const FCityOrders& Each) { return Each.Region == TipRegion; });
					FHoverGlanceLine& Said = HoverGlance.Lines.AddDefaulted_GetRef();
					Said.bOrderSign = GlanceSigned && !GlanceSigned->Sign.IsEmpty();
					Said.Sign = Said.bOrderSign ? GlanceSigned->Sign : FString(TEXT("hourglass"));
					Said.Figure = GlanceHere->OrderFigure;
					Said.Words = GlanceHere->OrderWords;
				}
				if (!GlanceHere->UpFigure.IsEmpty())
				{
					FHoverGlanceLine& Said = HoverGlance.Lines.AddDefaulted_GetRef();
					Said.Sign = TEXT("scaffold");
					Said.Figure = GlanceHere->UpFigure;
					Said.Words = GlanceHere->UpWords;
				}
				if (!GlanceHere->DamageFigure.IsEmpty())
				{
					FHoverGlanceLine& Said = HoverGlance.Lines.AddDefaulted_GetRef();
					Said.Sign = TEXT("wrench");
					Said.Figure = GlanceHere->DamageFigure;
					Said.Words = GlanceHere->DamageWords;
					Said.bAlarm = true;
				}
				// (With an army in hand the slip always says what a right-click would do here, or why it cannot: folded into
				// this foot as plain words, or standing in the slip in its own colours. The foot does not say it again.)
				HoverGlance.Foot = TEXT("click: open the city");
			}
			// (Ruling 46: pointing at a city lists everything it has on order, the total first.)
			if (const FCityOrders* City = GlanceHere && !GlanceHere->OrderFigure.IsEmpty() ? nullptr : View.CityOrders.FindByPredicate([TipRegion](const FCityOrders& Each) { return Each.Region == TipRegion; }))
			{
				Line += TEXT("\n") + City->Head;
				for (int32 K = 0; K < FMath::Min(City->Lines.Num(), 6); ++K)
				{
					Line += TEXT("\n  ") + City->Lines[K];
				}
				if (City->Lines.Num() > 6)
				{
					Line += FString::Printf(TEXT("\n  and %d more"), City->Lines.Num() - 6);
				}
			}
			TMap<FString, FIntPoint> Forces; // by nation: corps, divisions
			bool bDim = false;
			for (const FViewCorps& Unit : View.Corps)
			{
				if (Unit.Region == TipRegion)
				{
					FIntPoint& Count = Forces.FindOrAdd(Unit.Nation);
					Count.X += 1;
					Count.Y += Unit.Divisions;
					bDim |= Unit.bDim;
				}
			}
			for (const TPair<FString, FIntPoint>& Force : Forces)
			{
				const FCampaignNation* Whose = Map->GetData().FindNation(Force.Key);
				const int32 ForceFrom = Line.Len();
				bool bForceAbout = false;
				// (The UI director's HUD read, 22 November: mend 7.) Over a town's paper card, an army that is not the holder's
				// says where it stands: under the garrison line, "2 div · German L Corps", a bare "Soviet army: ..." read as
				// if both held the town. The slip with no card, and the holder's own line the card folds away, keep their words.
				const TCHAR* ForceWhere = GlanceHere && Force.Key != Holder ? TEXT(" in the province") : TEXT("");
				Line += bDim && Force.Value.Y == 0
					? FString::Printf(TEXT("\n%s army%s: %d corps, strength unknown"), Whose ? *Whose->Adjective : *Force.Key, ForceWhere, Force.Value.X)
					: FString::Printf(TEXT("\n%s army%s: %d corps, %d division%s"), Whose ? *Whose->Adjective : *Force.Key, ForceWhere, Force.Value.X, Force.Value.Y, Force.Value.Y == 1 ? TEXT("") : TEXT("s"));
				// What stands round its base, in words: the same thing the table shows.
				if (const AArmyPiece* Stands = Map->FindPiece(TipRegion, Force.Key))
				{
					TArray<FString> About;
					// (where months of digging are counted, how far its works have got: attacks wear them down)
					float Works = -1.0f;
					for (const FViewCorps& Unit : View.Corps)
					{
						if (Unit.Region == TipRegion && Unit.Nation == Force.Key && Unit.bDug && !Unit.bDim && Unit.Works >= 0.0f)
						{
							Works = Works < 0.0f ? Unit.Works : FMath::Min(Works, Unit.Works);
						}
					}
					if (Works >= 0.0f)
					{
						About.Add(Works >= View.DugFull - 0.05f ? FString(TEXT("dug in, works finished"))
							: Works < 0.05f ? FString(TEXT("dug in, works battered flat"))
							: FString::Printf(TEXT("dug in, works %s of %d months"), *FString::SanitizeFloat(FMath::RoundToFloat(Works * 10.0f) / 10.0f, 0), View.DugFull));
					}
					else if (Stands->GetWorksState() == 2) { About.Add(TEXT("dug in")); }
					else if (Stands->GetWorksState() == 1) { About.Add(TEXT("digging in")); }
					if (Stands->IsInCamp()) { About.Add(TEXT("in camp, resting")); }
					if (Stands->GetSupplyState() == 2) { About.Add(TEXT("cut off from supply")); }
					if (About.Num() > 0)
					{
						Line += FString::Printf(TEXT(": %s"), *FString::Join(About, TEXT(", ")));
						bForceAbout = true;
					}
				}
				// (the holder's own army, said by the card's garrison line; where it is dug in, in camp or cut off, the
				// slip's line says more than the card and is folded in whole)
				if (GlanceHere && !GlanceHere->GarrisonFigure.IsEmpty() && Force.Key == Holder && !bForceAbout)
				{
					TipCardSaid = Line.Mid(ForceFrom);
				}
			}
			// Over an airfield: what it is and what stands on it, and that a click opens it.
			if (const FViewAirfield* Field = View.Airfields.FindByPredicate([TipField](const FViewAirfield& Each) { return Each.Region == TipField; }))
			{
				// (Brian, 17 November 2026: "it says i have planes at an airfield but none are there". Ruling 175: what
				// stands there is said first and plainly, and the field's room is never worded as aircraft.)
				const FString Stands = Field->Groups < 0 ? FString(TEXT("What flies from it is not known."))
					: Field->Groups == 0 ? FString(TEXT("No aircraft are based here."))
					: FString::Printf(TEXT("%d air group%s based here%s: %s aircraft%s."), Field->Groups, Field->Groups == 1 ? TEXT("") : TEXT("s"), *YoursAmong(*Field), *FText::AsNumber(Field->Aircraft).ToString(), Field->bCrowded ? TEXT(" (crowded)") : TEXT(""));
				Line = FString::Printf(TEXT("%s  \u00B7  %s\n%s It has room for %s.\nClick to open the airfield."), *Field->Word.ToUpper(), *Region.Name, *Stands, *FText::AsNumber(Field->Holds).ToString());
				FieldSlipEnds = Line.Len();
				// (Brian, 24 November 2026: "its hard to click on an airfield"; the art director's spec, item 2.) With nothing in
				// hand the paper card says it: "Airfield" or "Strip", where and whose, the groups based there a line each, and
				// "shut, repairing" where its runway is out. (The slip is kept whole under it: it is what the steps read.)
				if (ArmyRegion == INDEX_NONE && FleetInHand == INDEX_NONE && AgentInHand == INDEX_NONE)
				{
					bFieldCard = true;
					HoverGlance.bValid = true;
					HoverGlance.Title = AirfieldTitle(*Field);
					const FCampaignNation* FieldHolder = Map->GetData().FindNation(Field->Nation);
					const FString FieldWhose = Field->Side == TEXT("own") ? FString(TEXT("yours")) : Field->Side == TEXT("ally") ? FString(TEXT("an ally's"))
						: Field->Side == TEXT("foe") ? FString(TEXT("enemy")) : FieldHolder ? FieldHolder->Name : Field->Nation;
					const FString FieldWord = Field->Word.ToLower();
					HoverGlance.Kind = (FieldWord.IsEmpty() || FieldWord == HoverGlance.Title.ToLower() ? FString() : FieldWord + TEXT(" \u00B7 "))
						+ (Map->GetData().Regions.IsValidIndex(Field->Region) ? Map->GetData().Regions[Field->Region].Name : Region.Name) + TEXT(" \u00B7 ") + FieldWhose;
					if (Field->bShut || Field->bMending)
					{
						FHoverGlanceLine& FieldSaid = HoverGlance.Lines.AddDefaulted_GetRef();
						FieldSaid.Sign = TEXT("wrench");
						FieldSaid.Figure = Field->bShut ? TEXT("shut") : TEXT("");
						FieldSaid.Words = Field->bMending ? TEXT("repairing") : TEXT("no repair in hand");
						FieldSaid.bAlarm = Field->bShut;
					}
					TArray<const FViewAirFleet*> BasedHere;
					if (Field->Groups > 0)
					{
						for (const FViewAirFleet& BasedGroup : View.BasedGroups)
						{
							if (BasedGroup.Base == Field->Region)
							{
								BasedHere.Add(&BasedGroup);
							}
						}
						// (Brian, 24 November 2026: "when i have a unit on an allied airfield there is no way to know its there".)
						// On a field another country holds, the player's own groups come first, each said to be his.
						if (Field->YourGroups > 0)
						{
							BasedHere.StableSort([&View](const FViewAirFleet& A, const FViewAirFleet& B) { return A.Nation == View.Human && B.Nation != View.Human; });
						}
					}
					const int32 SlotsLeft = 4 - HoverGlance.Lines.Num();
					for (int32 Slot = 0; Slot < BasedHere.Num(); ++Slot)
					{
						FHoverGlanceLine& FieldSaid = HoverGlance.Lines.AddDefaulted_GetRef();
						if (Slot == SlotsLeft - 1 && BasedHere.Num() > SlotsLeft)
						{
							FieldSaid.Figure = FString::Printf(TEXT("+%d"), BasedHere.Num() - Slot);
							FieldSaid.Words = TEXT("more groups based here");
							break;
						}
						FieldSaid.bOrderSign = true;
						FieldSaid.Sign = BasedHere[Slot]->Bombers > BasedHere[Slot]->Fighters ? TEXT("bmr") : TEXT("ftr");
						FieldSaid.Figure = FText::AsNumber(BasedHere[Slot]->Fighters + BasedHere[Slot]->Bombers).ToString();
						FieldSaid.Words = Field->YourGroups > 0 && BasedHere[Slot]->Nation == View.Human ? BasedHere[Slot]->Name + TEXT(", yours") : BasedHere[Slot]->Name;
					}
					if (BasedHere.Num() == 0)
					{
						HoverGlance.Lines.AddDefaulted_GetRef().Words = AirfieldStands(*Field);
					}
					HoverGlance.Foot = Field->bCrowded ? TEXT("crowded: more aircraft than it has room for\nclick: open the airfield") : TEXT("click: open the airfield");
				}
			}
			// With an army in hand: what a right-click here would do, and what it would cost.
			FString TipMarked;
			const FString GarrisonTip = (ArmyRegion != INDEX_NONE && TipRegion != ArmyRegion) ? GarrisonSays() : FString();
			// (release 2 and the 1.5.1 patch: a garrison that could come out and get here is told what a right-click would
			// do as an army in the field is, the rules looking at it as if out; it comes out only as the order goes)
			const bool bComesOut = !GarrisonTip.IsEmpty() && ComesOutTo(TipRegion);
			// (The 1.5.3 review; the playtest's find 16.) Or an enemy army beyond its reach that it could march up to and
			// attack once out: the march up and the attack are offered as to its field brothers, planned with it as if out.
			const FApproachPlan GarrisonRoad = (!GarrisonTip.IsEmpty() && !bComesOut) ? GarrisonApproach(TipRegion) : FApproachPlan();
			if (!GarrisonTip.IsEmpty() && !bComesOut && !GarrisonRoad.bOk)
			{
				// (a garrison in hand is promised no march; BY SEA or BY RAIL it is told the rules' reason by sea or by rail,
				// as a right-click answers it there: OrderTo, the 1.5.3 review)
				const FString Instead = bBySea ? GarrisonAboard() : bByRail ? GarrisonByRail(TipRegion) : FString();
				Line += TEXT("\n") + (Instead.IsEmpty() ? GarrisonTip + GarrisonWhere() : Instead);
			}
			else if (ArmyRegion != INDEX_NONE && TipRegion != ArmyRegion)
			{
				if (bComesOut || GarrisonRoad.bOk)
				{
					Line += TEXT("\nThey are inside the town, and come out of it as the order goes.");
				}
				else if (FindReach(TipRegion) != nullptr)
				{
					// (The 1.5.3 patch, the playtest's find 14.) Corps of the town's garrison in hand beside the army in the field:
					// they come out of the town as the order goes, and the rest march as they would.
					const FString ComingOut = ComesOutAlong();
					if (!ComingOut.IsEmpty())
					{
						Line += TEXT("\n") + ComingOut;
					}
				}
				// (Rules 84.2.5; ruling 211(a); the code checker, 17 November.) Guns and engineers sent forward alone: the
				// refusal is asked as OrderTo asks it, after the question of war and before anything else is promised.
				const FString Alone = (!bByRail && !bBySea) ? Session->WhyNotLead(PickedCorps, TipRegion) : FString();
				if (const FReachRegion* There = FindReach(TipRegion))
				{
					if (There->IsWar())
					{
						const FCampaignNation* Theirs = Map->GetData().FindNation(There->War);
						Line += FString::Printf(TEXT("\nRight-click: march in, which means war with %s. You are asked first."), Theirs ? *WithThe(Theirs->Name) : *There->War);
					}
					else if (!Alone.IsEmpty())
					{
						Line += TEXT("\n") + Alone;
					}
					else if (There->bAttack)
					{
						if (bBySea)
						{
							Line += TEXT("\nRight-click: land here from the sea. You are shown what it will meet first.");
						}
						else
						{
							// The odds at a glance, before anything is ordered: as the staff reckon them from what is known.
							const FAttackPreview Glance = Session->PreviewAttack(PickedCorps, TipRegion, false, /*bGlance*/ true); // (the odds alone: see PreviewAttack)
							auto Say = [](float Odds) { return Odds >= 1.0f ? FString::Printf(TEXT("%.1f to 1 for you"), Odds) : FString::Printf(TEXT("%.1f to 1 against"), 1.0f / FMath::Max(Odds, 0.01f)); };
							if (!Glance.Refused.IsEmpty())
							{
								Line += TEXT("\n") + Glance.Refused;
							}
							else if (!Glance.bValid)
							{
								Line += TEXT("\nRight-click: attack. You are shown the odds first.");
							}
							else if (Glance.bExact)
							{
								Line += FString::Printf(TEXT("\nRight-click: attack. Odds %s."), *Say(Glance.Odds));
							}
							else
							{
								Line += TEXT("\nRight-click: attack. The staff's estimate: ") + CampaignText::OddsBetween(Glance.OddsLow, Glance.OddsHigh) + TEXT(".");
							}
							if (Glance.bValid && Glance.Even > 1.25f)
							{
								Line += FString::Printf(TEXT(" Here it takes %.1f to 1 for an even chance."), Glance.Even);
							}
							if (Glance.bValid && !Glance.OddsSaid.IsEmpty())
							{
								// (Release 2, the intelligence report: the odds above count corps that are only reported)
								Line += TEXT("\n") + Glance.OddsSaid + TEXT(".");
							}
						}
					}
					else if (bByRail || bBySea)
					{
						Line += bByRail ? TEXT("\nRight-click: send them here by rail.") : TEXT("\nRight-click: send them here by sea.");
						// (Release 2; the Pacific playtest of 24 December 2026, A25: "men are lost on an Atlantic crossing with
						// no warning before the order".) A sailing has no card, so the crossing's danger is said here, in the
						// rules' sentence, before the click that sends them.
						if (bBySea && !bByRail)
						{
							const FString Hunted = Session->CrossingWarn(PickedCorps, TipRegion);
							if (!Hunted.IsEmpty())
							{
								Line += TEXT("\n") + Hunted;
							}
						}
					}
					else if (There->bTake)
					{
						// (Rules 84.1; ruling 175(c); the UI director's sheet 21.) Enemy ground with no army in its field:
						// what stands there, what the march comes to, and the rules' sentence for what it meets.
						const FAttackPreview Meets = Session->PreviewTake(PickedCorps, TipRegion);
						const FString Weeks = FString::Printf(TEXT("%d week%s of the month"), FMath::Max(There->Cost, 1), There->Cost == 1 ? TEXT("") : TEXT("s"));
						if (!Meets.bValid)
						{
							Line += FString::Printf(TEXT("\nRight-click: march here, %s."), *Weeks);
						}
						else
						{
							if (!Meets.Forces.IsEmpty())
							{
								Line += TEXT("\n") + Meets.Forces + TEXT(".");
							}
							if (Meets.Meets == TEXT("guard") && Meets.bForecast)
							{
								auto Say = [](float Odds) { return Odds >= 1.0f ? FString::Printf(TEXT("%.1f to 1 for you"), Odds) : FString::Printf(TEXT("%.1f to 1 against"), 1.0f / FMath::Max(Odds, 0.01f)); };
								Line += FString::Printf(TEXT("\nRight-click: %s. Odds as you arrive: %s. You are shown the card first."), *Meets.OrderWord.ToLower(), *Say(Meets.Odds));
								if (Meets.bLater)
								{
									Line += FString::Printf(TEXT("\nIts guard will fight. Made ready, a month later: %s."), *Say(Meets.LaterOdds));
								}
							}
							else
							{
								Line += FString::Printf(TEXT("\nRight-click: %s, %s."), *(Meets.OrderWord.IsEmpty() ? FString(TEXT("march in")) : Meets.OrderWord.ToLower()), *Weeks);
								if (!Meets.MarchLine.IsEmpty())
								{
									Line += TEXT("\n") + Meets.MarchLine;
								}
							}
						}
						if (EnemyReach.Contains(TipRegion))
						{
							Line += TEXT("\nThe enemy you can see could strike here next month.");
						}
					}
					else
					{
						Line += FString::Printf(TEXT("\nRight-click: march here, %d week%s of the month."), FMath::Max(There->Cost, 1), There->Cost == 1 ? TEXT("") : TEXT("s"));
						if (EnemyReach.Contains(TipRegion))
						{
							Line += TEXT("\nThe enemy you can see could strike here next month.");
						}
					}
				}
				else if (!Alone.IsEmpty())
				{
					// (Rules 84.2.5; ruling 211(a).) Guns sent forward alone: the refusal on the pointer's paper slip, in ink.
					Line += TEXT("\n") + Alone;
				}
				else if (const FApproachPlan Road = GarrisonRoad.bOk ? GarrisonRoad : (!bByRail && !bBySea && !bHandSpent) ? Session->PlanApproach(PickedCorps, TipRegion) : FApproachPlan(); Road.bOk)
				{
					// (The code checker, 17 November.) One test for the tip and the order: the march-up card is promised only
					// where a right-click opens it (OrderTo asks the same plan, in the same place in its order). (Rules 84.5;
					// sheet 34: the slip says the order, and under it the staff's pick and the moves left on arrival.)
					const FApproachRow& Pick = Road.Rows[0];
					const FString Left = Pick.Left <= 0 ? FString(TEXT("no move left")) : FString::Printf(TEXT("%d %s left"), Pick.Left, Pick.Left == 1 ? TEXT("move") : TEXT("moves"));
					Line += FString::Printf(TEXT("\nRight-click \u00B7 march up and attack\nBy %s, %s on arrival"), *Pick.Name, *Left);
				}
				else if (!bByRail && !bBySea && RailBeyond.Contains(TipRegion))
				{
					// (The railway brief, section 8.) A province it can ride to: the rules' one line, in the lit railway's
					// own blue-white; and what engineers can do at a cut they are carried to.
					const FRailTip Train = Session->RailTip(PickedCorps, TipRegion);
					if (!Train.Ride.IsEmpty())
					{
						TipMarked = TEXT("<Rail>") + PlainInMarked(Train.Ride) + TEXT("</>") + (Train.Relay.IsEmpty() ? FString() : TEXT("\n") + PlainInMarked(Train.Relay));
					}
				}
				else if (bHandSpent && !bByRail && !bBySea)
				{
					// (Ruling 87.) An army with no moves left. On friendly ground a right-click is kept, and it sets off
					// as the next month opens; anywhere else the rules say why not. The words are the rules' own.
					const FMarchPlan& KeptWay = PlanFor(TipRegion);
					if (KeptWay.bOk)
					{
						TipMarked = TEXT("<Brass>No moves left this month.</>\nRight-click: ") + PlainInMarked(KeptWay.Line);
					}
					else
					{
						TipMarked = FString::Printf(TEXT("<Red>%s</>"), *PlainInMarked(KeptWay.Line.IsEmpty() ? FString(TEXT("No moves left this month.")) : KeptWay.Line));
					}
				}
				else if (const int32* Months = (!bByRail && !bBySea) ? FarMonths.Find(TipRegion) : nullptr)
				{
					const FString Kept = FString::Printf(TEXT("Out of reach this month. Right-click: march here over about %s. The army goes on by itself as each month opens, and halts if the enemy comes near."),
						*Months == 1 ? TEXT("a month") : *FString::Printf(TEXT("%d months"), *Months));
					// (The railway brief, section 8.) Why no train will take it there. A break he can act on (a cut, a
					// siege, bridges down) comes first, its opening with the box's emphasis, and the kept march's line
					// after it, dim; any other reason is an aside after the march's line. A cut is said once.
					const FRailTip Train = Session->RailTip(PickedCorps, TipRegion);
					if (!Train.Strong.IsEmpty() && Train.No.StartsWith(Train.Strong))
					{
						TipMarked = TEXT("<Strong>") + PlainInMarked(Train.Strong) + TEXT("</>") + PlainInMarked(Train.No.Mid(Train.Strong.Len())) + TEXT("\n<Dim>") + PlainInMarked(Kept) + TEXT("</>");
						if (Train.bCutHere && !CutLine.IsEmpty())
						{
							Line.ReplaceInline(*(TEXT("\n") + CutLine), TEXT(""));
						}
					}
					else
					{
						Line += TEXT("\n") + Kept;
						if (!Train.No.IsEmpty())
						{
							Line += TEXT("\n") + Train.No;
						}
					}
				}
				else
				{
					// (The code checker, 17 November.) What a right-click here would say, as OrderTo says it: the rules'
					// sentence naming the nearest ground beside the enemy, or why no attack goes in, or that it is out of reach.
					const FString Why = (!bByRail && !bBySea) ? (Road.None.IsEmpty() ? WhyNoAttackOn(TipRegion) : Road.None) : FString();
					Line += TEXT("\n") + (Why.IsEmpty() ? FString(TEXT("Out of this army's reach this month.")) : Why);
				}
			}
			if (FleetInHand != INDEX_NONE)
			{
				const FViewFleet* Held = View.Fleets.FindByPredicate([this](const FViewFleet& Each) { return Each.Id == FleetInHand; });
				if (Held && Held->Base == TipRegion)
				{
					// (1.5.2, the release review) Held where this month's battle left it, or cut off beyond a shut strait, its own
					// harbour says what a right-click there does (or why it does nothing), as the tray's RETURN TO HARBOUR does.
					Line += !FleetHand.Held.IsEmpty() ? FString::Printf(TEXT("\n%s"), *FleetHand.Held)
						: !FleetHand.HomeTip.IsEmpty() ? FString::Printf(TEXT("\nRight-click: %s sails for harbor. %s"), *Held->Name, *FleetHand.HomeTip)
						: !FleetHand.Cut.IsEmpty() ? FString::Printf(TEXT("\n%s"), *FleetHand.Cut)
						: FString::Printf(TEXT("\nRight-click: %s returns to harbor here."), *Held->Name);
				}
				else if (Held && FleetHand.bGrand && !FleetHand.bShelled && FleetHand.Coasts.Contains(TipRegion))
				{
					Line += FString::Printf(TEXT("\nRight-click: %s stands in to shell this coast. You are shown what it would do first."), *Held->Name);
				}
				else if (Held && Held->Bases.Contains(TipRegion))
				{
					Line += FString::Printf(TEXT("\nRight-click: %s makes this its home port, and lies in harbor for the month."), *Held->Name);
				}
			}
			// (Ruling 159.) Where one of his agents was caught this month, the mark left there says so, in the rules' sentence.
			for (const FAgentMark& Mark : View.AgentMarks)
			{
				if (Mark.Region == TipRegion)
				{
					Line += TEXT("\n") + Mark.Text;
				}
			}
			// (Release 2, the spies thread of 24 November 2026.) An enemy agent his hunters uncovered here, in the rules' sentence.
			for (const FViewFoeAgent& Foe : View.FoeAgents)
			{
				if (Foe.Region == TipRegion)
				{
					Line += TEXT("\n") + Foe.Text + TEXT(" Click the agent to open the secret service.");
				}
			}
			// (Rulings 163 and 169.) With an agent in hand: what a right-click does here; or, where the rules refuse the
			// journey, their own reason.
			if (AgentInHand != INDEX_NONE)
			{
				if (IsAgentDrop())
				{
					// (Release 2, spycraft.ts: the night drop, its price and the landing's risk, or the rules' refusal.)
					FString Refused;
					int32 Cost = 0, Risk = 0;
					Session->WhyNotDropAgent(AgentInHand, TipRegion, Refused, Cost, Risk);
					Line += TEXT("\n") + (Refused.IsEmpty()
						? FString::Printf(TEXT("Right-click: the agent is dropped here by parachute tonight and is at work this month. Costs %s; the landing adds %d%% to the chance of being caught the first month."), *FText::AsNumber(Cost).ToString(), Risk)
						: Refused);
				}
				else
				{
					const FString Refused = Session->WhyNotSendAgent(AgentInHand, TipRegion);
					Line += TEXT("\n") + (Refused.IsEmpty() ? FString(TEXT("Right-click: the agent goes here, a month on the road.")) : Refused);
				}
			}
			// (Release 2, the art director's read of run 2, 22 November: mend 1.) Under the paper card the dark slip said the
			// city again. Where the card shows, the slip's lines that the card lacks (what the place pays, a cut railway,
			// the other armies there, what a right-click would do) go into the card's foot over its own line, and the screen
			// sets the slip's plain words aside (its marked words, in their colours, stay in the slip). The slip itself is
			// kept whole here: it is what the steps read.
			if (HoverGlance.bValid)
			{
				FString TipFold = Line.Mid(bFieldCard ? FieldSlipEnds : TipHeadEnds);
				if (!TipCardSaid.IsEmpty())
				{
					TipFold.ReplaceInline(*TipCardSaid, TEXT(""));
				}
				if (TipFold.StartsWith(TEXT("\n")))
				{
					TipFold = TipFold.Mid(1);
				}
				if (!TipFold.IsEmpty())
				{
					HoverGlance.Foot = TipFold + TEXT("\n") + HoverGlance.Foot;
				}
			}
			HoverTip = FText::FromString(Line);
			HoverTipMarked = FText::FromString(TipMarked);
		}
	}
	// With a fleet in hand, the sea under the pointer is marked, and what a right-click would do is said.
	{
		// (for the photographer, who has no mouse: the sea the pointer is staged on)
		const bool bStagedSea = StagedSea != INDEX_NONE && FleetInHand != INDEX_NONE && Map->GetData().Seas.IsValidIndex(StagedSea);
		if (bStagedSea)
		{
			const FVector2D Middle = Map->GetData().Seas[StagedSea].Center;
			ProjectWorldLocationToScreen(Map->MapToWorld(Middle.X, Middle.Y), StagedPointer);
		}
		const int32 Sea = bStagedSea ? StagedSea
			: (FleetInHand != INDEX_NONE && !bBusy && bHaveMouse && bPointerOnWater && !bLeftHeld && !bRightHeld && !bPointerOverPanel && !bTipHushed) ? SeaNear(PointerMap) : INDEX_NONE;
		if (Sea != FleetHoverSea)
		{
			FleetHoverSea = Sea;
			FCampaignSession* Session = GetSession();
			const FViewFleet* Held = Session ? Session->GetView().Fleets.FindByPredicate([this](const FViewFleet& Each) { return Each.Id == FleetInHand; }) : nullptr;
			if (Held)
			{
				Map->ShowSeaReach(Held->Reach, Sea, Held->Id);
			}
			if (Held && Map->GetData().Seas.IsValidIndex(Sea))
			{
				const FString& Name = Map->GetData().Seas[Sea].Name;
				// What is known of the enemy there, and what a patrol would come to.
				FString Known;
				if (const FFleetSea* There = FleetHand.Seas.FindByPredicate([Sea](const FFleetSea& Each) { return Each.Zone == Sea; }))
				{
					Known = There->Surface > 0 || There->Subs > 0
						? FString::Printf(TEXT("\nEnemy there: %d surface warship%s, %d submarine%s."), There->Surface, There->Surface == 1 ? TEXT("") : TEXT("s"), There->Subs, There->Subs == 1 ? TEXT("") : TEXT("s"))
						: FString(TEXT("\nNo enemy ships are known there."));
					// (the fog at sea: forces only reported, and how well the sea has been searched)
					if (There->Reported > 0)
					{
						Known += FString::Printf(TEXT(" %d enemy force%s reported there and not identified."), There->Reported, There->Reported == 1 ? TEXT(" is") : TEXT("s are"));
					}
					if (!There->Search.IsEmpty())
					{
						Known += FString::Printf(TEXT(" %s%s."), *There->Search.Left(1).ToUpper(), *There->Search.Mid(1));
					}
					// (release 1) Ships that were found here and are lost again.
					for (const FOldSighting& Seen : Session->GetView().OldSightings)
					{
						if (Seen.Zone == Sea)
						{
							const FCampaignNation* Whose = Map->GetData().FindNation(Seen.Nation);
							Known += FString::Printf(TEXT(" %s ships were last seen here %s ago."), Whose ? *Whose->Adjective : *Seen.Nation, Seen.Months == 1 ? TEXT("a month") : *FString::Printf(TEXT("%d months"), Seen.Months));
						}
					}
					if (There->Meet == TEXT("shy"))
					{
						Known += TEXT(" Too strong for a patrol to face.");
					}
					if (There->Subs > 0 && There->Hunt > 0.005f)
					{
						Known += FString::Printf(TEXT(" Hunting would sink about %d%% of the submarines."), FMath::RoundToInt32(There->Hunt * 100.0f));
					}
					if (There->Torpedo >= 0.01f)
					{
						Known += FString::Printf(TEXT(" Torpedo risk to a heavy ship: %d%%."), FMath::RoundToInt32(There->Torpedo * 100.0f));
					}
				}
				// (Ruling 86.) A sea it would reach but for a gate shut to it: the gate is named, with its reason.
				const int32* BarredBy = Held->Reach.Contains(Sea) ? nullptr : Held->Barred.Find(Sea);
				const FViewGate* Bar = BarredBy ? Session->GetView().Gates.FindByPredicate([BarredBy](const FViewGate& Each) { return Each.Id == *BarredBy; }) : nullptr;
				HoverTipMarked = Bar ? FText::FromString(FString::Printf(TEXT("<Red>%s</>"), *PlainInMarked(Bar->Shut))) : FText::GetEmpty();
				HoverGlance = FHoverGlance();
				// (Release 2, fleetattack.ts) An enemy fleet here it can be sent at: dropped on it, the fleet attacks at once.
				// And a fleet that attacked this month stays where the battle left it.
				FString Attack;
				if (FleetHand.bFleetAttack)
				{
					for (const FViewFleet& Other : Session->GetView().Fleets)
					{
						if (Other.Zone == Sea && FleetHand.Attack.Contains(Other.Id))
						{
							Attack = FString::Printf(TEXT("\nDrop %s on %s to attack it now, odds first."), *Held->Name, *Other.Name);
							break;
						}
					}
					// (Release 2; Brian, 26 November 2026 03:51Z) Or a fleet here of a country at peace with him: set down on it, the
					// fleet does not sail. Where the sights stand over it, war is asked first and the attack card follows; over
					// any other (the bar), he is told why and nothing moves. An ally's fleet is only sea, and is not named.
					const FCampaignView& Seen = Session->GetView();
					for (int32 Pass = 0; Pass < 2 && Attack.IsEmpty(); ++Pass)
					{
						for (const FViewFleet& Other : Seen.Fleets)
						{
							if (Other.Zone != Sea || Other.Id == Held->Id || Other.Nation.IsEmpty() || Other.Nation == Seen.Human || Seen.Allied.Contains(Other.Nation)
								|| AtWarWithHuman(Other.Nation, Seen))
							{
								continue;
							}
							const FString* Why = FleetHand.Peace.Find(Other.Id);
							const bool bSights = Why && Why->IsEmpty();
							if (Pass == 0 && !bSights)
							{
								continue;
							}
							const FCampaignNation* Whose = Map->GetData().FindNation(Other.Nation);
							const FString Country = Whose ? WithThe(Whose->Name) : Other.Nation;
							Attack = bSights
								? FString::Printf(TEXT("\nDrop %s on %s: %s is at peace with you, so war is asked first, then the attack card."), *Held->Name, *Other.Name, *Country)
								: FString::Printf(TEXT("\nSet down on %s, %s does not sail: %s is at peace with you."), *Other.Name, *Held->Name, *Country);
							break;
						}
					}
				}
				// (1.5.3, the 1.5.2 review) A fleet cut off beyond a shut strait is not told a sea is too far: over a sea no gate
				// bars, its line says why, as a right-click there answers it. Over a barred sea the gate's red line says why, as the
				// browser's tip does, and a right-click there gives its cut-off line, as the browser's click does.
				HoverTip = FText::FromString(!FleetHand.Held.IsEmpty() ? FString::Printf(TEXT("%s%s\n%s"), *Name, *Known, *FleetHand.Held)
					: Held->Reach.Contains(Sea)
					? FString::Printf(TEXT("%s%s\nRight-click: %s sails here to %s.%s"), *Name, *Known, *Held->Name, FleetNext == TEXT("raid") ? TEXT("raid merchant shipping") : FleetNext == TEXT("hunt") ? TEXT("hunt submarines") : TEXT("patrol"), *Attack)
					: Bar ? Name
					: !FleetHand.Cut.IsEmpty() ? FString::Printf(TEXT("%s\n%s"), *Name, *FleetHand.Cut)
					: FString::Printf(TEXT("%s\nToo far for %s this month."), *Name, *Held->Name));
			}
			else if (TipRegion == INDEX_NONE)
			{
				HoverTip = FText::GetEmpty();
				HoverGlance = FHoverGlance();
			}
		}
	}

	// (Ruling 86.) The pointer on a gate's mark: who holds it, and whether the player's ships may pass, in the
	// words of that gate's own rule. Its box takes the place of whatever lies under the mark.
	{
		const int32 OnGate = StagedGate != INDEX_NONE ? StagedGate : (bScripted || bBusy || !bHaveMouse || bLeftHeld || bRightHeld || bPointerOverPanel || bTipHushed) ? INDEX_NONE : GateUnder(Mouse);
		const FCampaignSession* Told = GetSession();
		const FViewGate* Shown = (Told && OnGate != INDEX_NONE) ? Told->GetView().Gates.FindByPredicate([OnGate](const FViewGate& Each) { return Each.Id == OnGate; }) : nullptr;
		if (Shown)
		{
			if (HoverGate != OnGate)
			{
				GateTip = FText::FromString(Shown->Name);
				// (Rulings 176(e) and 178(d): nothing on the slip is red. For its holder the last line is the order a click
				// gives; for anyone else, that only the holder can give it.)
				GateTipMarked = FText::FromString(PlainInMarked(Shown->Lead)
					+ (Shown->Mark.IsEmpty() ? FString() : FString::Printf(TEXT("<%s>%s</>"), Shown->bOpen ? TEXT("Brass") : TEXT("Strong"), *PlainInMarked(Shown->Mark)))
					+ PlainInMarked(Shown->Rest)
					+ (Shown->OrderLine.IsEmpty() ? FString() : Shown->Order.IsEmpty() ? TEXT("\n<Dim>") + PlainInMarked(Shown->OrderLine) + TEXT("</>")
						: TEXT("\n<Brass>Click:</> ") + PlainInMarked(Shown->OrderLine)));
			}
			HoverGate = OnGate;
			HoverTip = GateTip;
			HoverTipMarked = GateTipMarked;
			HoverGlance = FHoverGlance(); // (a gate's slip is not a town's card)
			if (StagedGate != INDEX_NONE)
			{
				for (const TPair<int32, FBox2D>& Mark : GateMarks)
				{
					if (Mark.Key == StagedGate)
					{
						StagedPointer = Mark.Value.GetCenter();
					}
				}
			}
		}
		else if (HoverGate != INDEX_NONE)
		{
			HoverGate = INDEX_NONE;
			HoverTip = FText::GetEmpty();
			HoverTipMarked = FText::GetEmpty();
			HoverGlance = FHoverGlance();
			HoverTipRegion = -2; // (and whatever lies under the pointer says its own piece again)
			FleetHoverSea = -2;
		}
	}

	LastMouse = Mouse;
	bHaveLastMouse = bHaveMouse;
}

bool ACampaignPlayerController::CanPickUp(const AArmyPiece* Piece) const
{
	const FCampaignSession* Session = GetSession();
	if (!Piece || !Session || !Piece->IsArmy() || Piece->GetNationTag() != Session->GetView().Human)
	{
		return false; // (fleets and air fleets are given their orders from their panel, not carried)
	}
	// One of the player's, with at least one corps that can be given orders this month.
	for (const FViewCorps& Unit : Session->GetView().Corps)
	{
		if (Unit.Region == Piece->GetRegionId() && Unit.Nation == Piece->GetNationTag() && Unit.bCanOrder)
		{
			return true;
		}
	}
	return false;
}

bool ACampaignPlayerController::Hold(AArmyPiece* Piece)
{
	THEATER_SPEED_SCOPE(HoldArmy);
	if (!CanPickUp(Piece))
	{
		return false;
	}
	const int32 RegionId = Piece->GetRegionId();
	// An army already in hand stays as it is: picking it up afresh would take back the corps told to stay behind.
	if (ArmyRegion != RegionId || RingedPiece.Get() != Piece)
	{
		SelectRegion(RegionId);
		if (!PickUpArmyIn(RegionId))
		{
			return false;
		}
		FrameReachSoon(); // (the UI director's 84.3 check, item 3: a press that becomes a carry never moves the map; see PlayerTick)
		// The army answers: boots, hooves, lorries or tracks.
		const TCHAR* Stir = CampaignSounds::OfArmy(Piece->GetCorps(), MyCountry());
		CampaignSounds::Play(this, Stir, CampaignSounds::ArmiesAnswer() ? 0.35f : FCString::Strcmp(Stir, TEXT("marching")) == 0 || FCString::Strcmp(Stir, TEXT("horses")) == 0 ? 0.6f : 0.3f);
	}
	HeldPiece = RingedPiece.IsValid() ? RingedPiece.Get() : Piece;
	return true;
}

bool ACampaignPlayerController::HoldArmyIn(int32 RegionId)
{
	const FCampaignSession* Session = GetSession();
	return Session && Map.IsValid() && Hold(Map->FindPiece(RegionId, Session->GetView().Human));
}

void ACampaignPlayerController::CarryHeldOver(int32 RegionId)
{
	if (HeldPiece.IsValid() && Map.IsValid() && Map->GetData().Regions.IsValidIndex(RegionId))
	{
		const FVector2D At = Map->GetData().Regions[RegionId].Center;
		HeldPiece->Carry(Map->SurfacePoint(At.X, At.Y));
		Map->SetHoveredRegion(RegionId);
		ShowRouteTo(RegionId);
	}
}

void ACampaignPlayerController::DropHeldOver(int32 RegionId)
{
	DropArmy(RegionId, true);
	HeldPiece.Reset();
}

void ACampaignPlayerController::ShowForce(bool bFleet, int32 Id)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid())
	{
		return;
	}
	const FForcePanel Force = Session->Force(bFleet ? TEXT("fleet") : TEXT("air"), Id);
	if (!Force.bValid)
	{
		return;
	}
	// Whatever army was in hand is put down, and no territory is being looked at: the panel is this force's.
	PutDownArmy();
	SelectRegion(INDEX_NONE);
	ShownForce = Id;
	bShownFleet = bFleet;
	RegionPanel = FRegionPanelInfo();
	RegionPanel.Revision = ++PanelRevision;
	RegionPanel.bVisible = true;
	RegionPanel.Name = FText::FromString(Force.Name);
	RegionPanel.OwnerTag = Force.Nation;
	const FCampaignNation* Nation = Map->GetData().FindNation(Force.Nation);
	RegionPanel.OwnerLine = FText::FromString((Nation ? Nation->Name : Force.Nation) + (Force.bMine ? TEXT("  \u00B7  Yours") : TEXT("")));
	RegionPanel.Details = FText::FromString(bFleet ? TEXT("Fleet") : TEXT("Air fleet"));
	RegionPanel.Forces = FText::FromString(FString::Join(Force.Lines, TEXT("\n")));
	RegionPanel.OptionsTitle = FText::FromString(TEXT("ORDERS"));
	RegionPanel.Holdings = FText::FromString(Force.bMine ? (Force.Options.Num() > 0 ? TEXT("What it can be told to do this month:") : TEXT("")) : TEXT("Not yours to command."));
	RegionPanel.Options = Force.Options;
}

UTexture2D* ACampaignPlayerController::GetMinimapTexture() const
{
	return Map.IsValid() ? Map->GetMinimap() : nullptr;
}

bool ACampaignPlayerController::IsHelpShown() const
{
	// (a run that takes pictures shows the frame as a player who knows the game sees it, unless told otherwise)
	static const bool bPictures = FParse::Param(FCommandLine::Get(), TEXT("TheaterHelp")) ? false : FCString::Strifind(FCommandLine::Get(), TEXT("TheaterShots=")) != nullptr;
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterHelp"));
	return bHelpPinned || bAsked || (!bHelpSeen && !bPictures) || IsInputKeyDown(EKeys::Slash);
}

void ACampaignPlayerController::ToggleHelp()
{
	// Open, it is folded away, and the first month's showing with it; folded, it is kept open.
	const bool bOpen = bHelpPinned || !bHelpSeen;
	bHelpPinned = !bOpen;
	if (!bHelpSeen)
	{
		bHelpSeen = true;
		SaveOptions();
	}
}

bool ACampaignPlayerController::IsMapShown() const
{
	return GetSession() != nullptr && Map.IsValid() && !Opening.bVisible && !Newsreel.bOn;
}

void ACampaignPlayerController::GetMinimapMarks(TArray<FVector>& OutDots, FBox2D& OutLooking) const
{
	OutDots.Reset();
	OutLooking = FBox2D(ForceInit);
	const FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid())
	{
		return;
	}
	const FCampaignMapData& Data = Map->GetData();
	const FCampaignView& View = Session->GetView();
	// (the small map's picture is the map's own box, or the whole world where the world is attached)
	const bool bWhole = Data.bWorld && Data.WorldWidth > 0.0;
	const double FrameX = bWhole ? Data.WorldMinX : 0.0, FrameY = bWhole ? Data.WorldMinY : 0.0;
	const double FrameWide = bWhole ? Data.WorldWidth : Data.Width, FrameHigh = bWhole ? Data.WorldHeight : Data.Height;
	// One mark for each province an army stands in, for each side that has one there.
	TSet<FIntPoint> Marked;
	for (const FViewCorps& Unit : View.Corps)
	{
		if (!Data.Regions.IsValidIndex(Unit.Region))
		{
			continue;
		}
		const bool bMine = Unit.Nation == View.Human;
		const FString Standing = View.RegionStanding.IsValidIndex(Unit.Region) ? View.RegionStanding[Unit.Region] : FString();
		// (whose the army is, as nearly as the map can say: the player's own, or by where it stands)
		const int32 Whose = bMine ? 0 : (Standing == TEXT("enemy") ? 2 : Standing == TEXT("ally") || Standing == TEXT("own") ? 1 : 3);
		bool bAlready = false;
		Marked.Add(FIntPoint(Unit.Region, Whose), &bAlready);
		if (!bAlready)
		{
			const FVector2D At = Data.Regions[Unit.Region].Center;
			OutDots.Add(FVector((At.X - FrameX) / FrameWide, (At.Y - FrameY) / FrameHigh, Whose));
		}
	}
	if (const ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
	{
		// About what the screen takes in: as wide as the view at the point looked at, and three fifths as deep.
		const FVector2D Middle = Map->WorldToMap(Eye->GetFocus());
		const double PerUnit = FVector::Dist(Map->MapToWorld(0.0, 0.0), Map->MapToWorld(1.0, 0.0));
		const double Wide = PerUnit > 0.0 ? 2.0 * Eye->GetDistance() * FMath::Tan(FMath::DegreesToRadians(Eye->GetHorizontalFov() * 0.5)) / PerUnit : 100.0;
		const FVector2D Half(Wide * 0.5 / FrameWide, Wide * 0.3 / FrameHigh);
		const FVector2D Centre((Middle.X - FrameX) / FrameWide, (Middle.Y - FrameY) / FrameHigh);
		OutLooking = FBox2D(Centre - Half, Centre + Half);
	}
}

void ACampaignPlayerController::GetWatchPings(TArray<FWatchPing>& OutPings) const
{
	OutPings.Reset();
	if (!bCornerPings || !bEnemyMoves || !bWatching || !bWatchNear || !Map.IsValid())
	{
		return;
	}
	const FCampaignMapData& Data = Map->GetData();
	// (the small map's frame, as its marks have it: the map's own box, or the whole world where the world is attached)
	const bool bWhole = Data.bWorld && Data.WorldWidth > 0.0;
	const double FrameX = bWhole ? Data.WorldMinX : 0.0, FrameY = bWhole ? Data.WorldMinY : 0.0;
	const double FrameWide = bWhole ? Data.WorldWidth : Data.Width, FrameHigh = bWhole ? Data.WorldHeight : Data.Height;
	if (!(FrameWide > 0.0) || !(FrameHigh > 0.0))
	{
		return;
	}
	for (int32 Stop = 0; Stop < NearStopPlaces.Num() && Stop < NearStopInks.Num(); ++Stop)
	{
		const int32 Place = NearStopPlaces[Stop];
		if (!Data.Regions.IsValidIndex(Place))
		{
			continue;
		}
		FWatchPing& Ping = OutPings.AddDefaulted_GetRef();
		const FVector2D At = Data.Regions[Place].Center;
		Ping.Share = FVector2D((At.X - FrameX) / FrameWide, (At.Y - FrameY) / FrameHigh);
		Ping.Ink = NearStopInks[Stop];
		// (NearShown counts the stop on screen: the first is shown once it is 1)
		Ping.State = static_cast<uint8>(Stop + 1 < NearShown ? 0 : Stop + 1 == NearShown ? 1 : 2);
		Ping.Order = Stop;
	}
}

void ACampaignPlayerController::LookSouthLight()
{
	if (!Map.IsValid() || !Map->GetData().bFar)
	{
		return; // (every map but the whole world: the light is the north's season, as it always was)
	}
	const ACampaignCameraPawn* SeasonEye = Cast<ACampaignCameraPawn>(GetPawn());
	UWorld* SeasonWorld = GetWorld();
	if (!SeasonEye || !SeasonWorld)
	{
		return;
	}
	// The latitude the camera looks at: none of the southern season north of the equator, all of it from 20 S, smoothly
	// between. The room is told only when that has moved by a hundredth, or come to either end.
	const double LookLat = Map->GetData().LatitudeAt(Map->WorldToMap(SeasonEye->GetFocus()).Y);
	const float Wanted = static_cast<float>(FMath::SmoothStep(0.0, 20.0, -LookLat));
	const bool bAtEnd = Wanted == 0.0f || Wanted == 1.0f;
	if (Wanted == SouthLightShare || (!bAtEnd && FMath::Abs(Wanted - SouthLightShare) < 0.01f))
	{
		return;
	}
	SouthLightShare = Wanted;
	for (TActorIterator<ACampaignEnvironment> Room(SeasonWorld); Room; ++Room)
	{
		Room->SetSouthShare(Wanted);
	}
}

bool ACampaignPlayerController::IsMinimapWorld() const
{
	return Map.IsValid() && Map->GetData().bWorld && Map->GetData().WorldWidth > 0.0;
}

double ACampaignPlayerController::GetMinimapCentre() const
{
	if (!IsMinimapWorld())
	{
		return 0.5;
	}
	const ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn());
	if (!Eye)
	{
		return 0.5;
	}
	const FCampaignMapData& Data = Map->GetData();
	const double Share = (Map->WorldToMap(Eye->GetFocus()).X - Data.WorldMinX) / Data.WorldWidth;
	return Share - FMath::FloorToDouble(Share);
}


void ACampaignPlayerController::JumpToMapShare(const FVector2D& Share)
{
	if (!Map.IsValid())
	{
		return;
	}
	if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
	{
		const FCampaignMapData& Data = Map->GetData();
		if (IsMinimapWorld())
		{
			// (round the world a share may run past either end of the picture: the eye takes the short way to it)
			Eye->GoTo(Map->MapToWorld(Data.WorldMinX + Share.X * Data.WorldWidth, Data.WorldMinY + FMath::Clamp(Share.Y, 0.0, 1.0) * Data.WorldHeight));
			return;
		}
		Eye->GoTo(Map->MapToWorld(FMath::Clamp(Share.X, 0.0, 1.0) * Data.Width, FMath::Clamp(Share.Y, 0.0, 1.0) * Data.Height));
	}
}

int32 ACampaignPlayerController::SeaNear(const FVector2D& MapPoint) const
{
	// The rules keep the chart of which sea is where: asked again only when the pointer has moved a little.
	if (FVector2D::DistSquared(MapPoint, SeaAskedAt) < 4.0 && SeaAsked != INDEX_NONE)
	{
		return SeaAsked;
	}
	int32 Best = INDEX_NONE;
	if (FCampaignSession* Session = GetSession())
	{
		Best = Session->SeaAt(MapPoint);
	}
	if (Best == INDEX_NONE && Map.IsValid())
	{
		// (off the chart, or on the shore line: the sea whose middle is nearest)
		double Nearest = TNumericLimits<double>::Max();
		const TArray<FCampaignSeaZone>& Seas = Map->GetData().Seas;
		for (int32 Zone = 0; Zone < Seas.Num(); ++Zone)
		{
			const double Far = FVector2D::DistSquared(Seas[Zone].Center, MapPoint);
			if (Far < Nearest)
			{
				Nearest = Far;
				Best = Zone;
			}
		}
	}
	SeaAskedAt = MapPoint;
	SeaAsked = Best;
	return Best;
}

const FViewFleet* ACampaignPlayerController::FleetNow(int32 FleetId) const
{
	const FCampaignSession* Session = GetSession();
	return Session ? Session->GetView().Fleets.FindByPredicate([FleetId](const FViewFleet& Each) { return Each.Id == FleetId; }) : nullptr;
}

FString ACampaignPlayerController::MyCountry() const
{
	const FCampaignSession* Session = GetSession();
	return Session ? Session->GetView().Human : FString();
}

const TCHAR* ACampaignPlayerController::WingAnswer(int32 WingId) const
{
	const FCampaignSession* Session = GetSession();
	const FViewAirFleet* const Wing = Session ? Session->GetView().AirFleets.FindByPredicate([WingId](const FViewAirFleet& Each) { return Each.Id == WingId; }) : nullptr;
	// (before the row armyanswers every one of them was a fighter)
	return CampaignSounds::OfAircraft(Wing && Wing->Bombers >= Wing->Fighters && Wing->Bombers > 0, Wing ? Wing->Nation : FString(), false);
}

const TCHAR* ACampaignPlayerController::FieldAnswer(int32 RegionId)
{
	const FCampaignSession* Session = GetSession();
	if (!Session || !CampaignSounds::ArmiesAnswer())
	{
		return nullptr;
	}
	// The view holds only the groups the player knows of. His own speak first, on an ally's airfield too; else the largest
	// group's country does. Where fighters and bombers share an airfield, as on most of the big ones, they answer by turns.
	const FCampaignView& View = Session->GetView();
	const bool bHis = View.AirFleets.ContainsByPredicate([RegionId, &View](const FViewAirFleet& Each) { return Each.Base == RegionId && Each.Nation == View.Human; });
	int32 Fighters = 0, Bombers = 0, Largest = 0;
	FString Nation;
	for (const FViewAirFleet& Wing : View.AirFleets)
	{
		if (Wing.Base != RegionId || (bHis && Wing.Nation != View.Human))
		{
			continue;
		}
		Fighters += Wing.Fighters;
		Bombers += Wing.Bombers;
		if (Wing.Fighters + Wing.Bombers > Largest)
		{
			Largest = Wing.Fighters + Wing.Bombers;
			Nation = Wing.Nation;
		}
	}
	if (Largest == 0)
	{
		return nullptr;
	}
	if (Fighters > 0 && Bombers > 0)
	{
		bBombersAnswered = !bBombersAnswered;
	}
	else
	{
		bBombersAnswered = Bombers > 0;
	}
	return CampaignSounds::OfAircraft(bBombersAnswered, Nation, false);
}

bool ACampaignPlayerController::PickUpFleet(int32 FleetId)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid())
	{
		return false;
	}
	const FCampaignView& View = Session->GetView();
	const FViewFleet* Fleet = View.Fleets.FindByPredicate([FleetId](const FViewFleet& Each) { return Each.Id == FleetId; });
	if (!Fleet || Fleet->Nation != View.Human)
	{
		return false;
	}
	PutDownArmy();
	LookRegion = INDEX_NONE;
	SelectRegion(INDEX_NONE);
	RegionPanel.bVisible = false;
	RegionPanel.Revision = ++PanelRevision;
	PutDownAgent(); // (a fleet in hand: the agent is let go)
	FleetInHand = FleetId;
	AdviserSaw(3);
	FleetNext = Fleet->Stance == TEXT("raid") ? TEXT("raid") : Fleet->Stance == TEXT("hunt") ? TEXT("hunt") : TEXT("patrol");
	FleetHoverSea = INDEX_NONE;
	CampaignSounds::Play(this, CampaignSounds::OfFleet(Fleet), 0.35f);
	RefreshOrders();
	return true;
}

bool ACampaignPlayerController::AttackFleetWith(int32 Target, FString* Said)
{
	if (FleetInHand == INDEX_NONE || Target == INDEX_NONE || !FleetHand.bValid || !FleetHand.bFleetAttack)
	{
		return false;
	}
	// (Release 2, fleetattack.ts; Brian 23 November 2026 22:23Z) Set down on an enemy fleet: the card asks first, with the
	// odds and what each side is likely to lose, as an army's face-off does. Where it cannot be sent (out of reach, at
	// peace, already sent this month) the card says why, in a sentence, and SEND THEM IN is shut.
	// (Only the lit ships go in: those left behind in the tray are split off first, and stay where they are.)
	const FString Card = FString::Printf(TEXT("fleetattack:%d:%d"), FleetInHand, Target);
	if (!SplitOffStaying(Card, Said))
	{
		return true;
	}
	CampaignSounds::Play(this, CampaignSounds::OfFleet(FleetNow(FleetInHand)), 0.4f);
	OpenPage(Card);
	return true;
}

bool ACampaignPlayerController::FleetOnFleetAtPeace(const AArmyPiece* Piece)
{
	const FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || !Piece || !Piece->IsFleet() || Piece->GetForceId() == INDEX_NONE || FleetInHand == INDEX_NONE
		|| !FleetHand.bValid || !FleetHand.bFleetAttack)
	{
		return false;
	}
	const FCampaignView& View = Session->GetView();
	const FString& Tag = Piece->GetNationTag();
	// (an ally's fleet is only sea, as the pre-check of 24 November ruled: the fleet sails to it; an enemy's has its card)
	if (Tag.IsEmpty() || View.Human.IsEmpty() || Tag == View.Human || View.Allied.Contains(Tag) || IsEnemyFleet(Piece, View))
	{
		return false;
	}
	const int32 Target = Piece->GetForceId();
	const FCampaignNation* Nation = Map->GetData().FindNation(Tag);
	const FString Name = Nation ? HeadThe(Nation->Name) : Tag;
	// (FleetHand.Peace lists the fleets in sight of the countries war can be declared on this month.)
	const FString* Hint = FleetHand.Peace.Find(Target);
	bool bDeclare = Hint != nullptr;
	FString Why = Hint ? *Hint : FString();
	if (bDeclare)
	{
		// Every ship left behind in the tray: nothing would sail, so no war is put to him for it (the line the split gives).
		FString Staying;
		int32 All = 0;
		const int32 Left = ShipsLeftBehind(Staying, All);
		if (Left > 0 && Left >= All)
		{
			Notify(TEXT("Every ship is left behind: click the cards of the ships that are to sail, or ALL."), 6.0);
			return true;
		}
		// The rules' answer, read on a copy of the war with the war declared as DECLARE WAR declares it and the ships left
		// behind split off as the card splits them: a declaration moves the reach too (straits open or shut with it), so
		// the sights' quick reading at peace is not the answer. Kept for the sights from now on.
		FCampaignSession* Rules = GetSession();
		FString Read;
		bool bCan = false;
		if (Rules && Rules->WarFleetAttack(FleetInHand, Target, Staying, Read, bCan))
		{
			bDeclare = bCan;
			Why = Read;
			FleetHand.Peace.Add(Target, bCan ? Read : FString(TEXT("-")));
		}
	}
	// A country at peace with him that war can be declared on, and ships the lit ones in hand could be sent at once it is
	// declared: as an army set down across its frontier, the question of war first. Nothing moves.
	if (bDeclare && Why.IsEmpty() && OfferWarOn(Tag, INDEX_NONE, Target))
	{
		return true;
	}
	// Otherwise he is told why, and nothing moves either, as an army set down where war cannot be declared: even at war
	// those ships could not be sent at them now (the rules' reason), or war cannot be declared on that country this
	// month (his month not open, or one he neither borders nor can land on). A war is never offered for a battle the
	// card would then refuse.
	Notify(bDeclare && !Why.IsEmpty()
		? FString::Printf(TEXT("%s is at peace with you, and even at war your fleet could not be sent at those ships now. %s"), *Name, *Why)
		: FString::Printf(TEXT("%s is not at war with you, so its fleet cannot be attacked, and war cannot be declared on it this month."), *Name), 9.0);
	return true;
}

bool ACampaignPlayerController::FleetOrderOnFleet(const AArmyPiece* Aimed)
{
	const FCampaignSession* Now = GetSession();
	if (FleetInHand == INDEX_NONE || !Now || !Aimed || !Aimed->IsFleet() || Aimed->GetForceId() == FleetInHand)
	{
		return false;
	}
	// An enemy's fleet: the attack card (false where fleet attacks are off). Any other country's: FleetOnFleetAtPeace.
	return IsEnemyFleet(Aimed, Now->GetView()) ? AttackFleetWith(Aimed->GetForceId()) : FleetOnFleetAtPeace(Aimed);
}

bool ACampaignPlayerController::ClickOnFleetFigure(int32 FleetId)
{
	AArmyPiece* const Figure = Map.IsValid() ? Map->FindFleetPiece(FleetId) : nullptr;
	// (a card over the table takes the click, as for the right button below)
	if (!Figure || IsTableBusy())
	{
		return false;
	}
	ClickOnTable(Figure, INDEX_NONE);
	return true;
}

bool ACampaignPlayerController::ClickOnArmyFigure(int32 RegionId)
{
	if (IsTableBusy() || !HoldArmyIn(RegionId))
	{
		return false;
	}
	HeldPiece.Reset(); // (let go where it stands: a click, not a carry)
	return true;
}

bool ACampaignPlayerController::ClickOnAirfield(int32 RegionId)
{
	const FCampaignSession* Now = GetSession();
	if (IsTableBusy() || ArmyRegion != INDEX_NONE || !Now || !Now->GetView().Airfields.ContainsByPredicate([RegionId](const FViewAirfield& Each) { return Each.Region == RegionId; }))
	{
		return false;
	}
	TGuardValue<int32> Pointing(PointedField, RegionId);
	ClickOnTable(nullptr, RegionId);
	return true;
}

bool ACampaignPlayerController::RightClickOnFleetFigure(int32 FleetId)
{
	const AArmyPiece* Figure = Map.IsValid() ? Map->FindFleetPiece(FleetId) : nullptr;
	const FCampaignSession* Now = GetSession();
	if (!Figure || !Now || FleetInHand == INDEX_NONE || FleetInHand == FleetId)
	{
		return false;
	}
	// (a card already over the table takes no click: the step says so, as order-province does)
	if (IsTableBusy())
	{
		return false;
	}
	if (!FleetOrderOnFleet(Figure))
	{
		// What the mouse gives over a fleet that is only sea: over one in harbour the pointer is on its port, so the port's
		// order; over one at sea the order to that fleet's sea.
		const FViewFleet* There = Now->GetView().Fleets.FindByPredicate([FleetId](const FViewFleet& Each) { return Each.Id == FleetId; });
		if (There && There->Stance == TEXT("port") && There->Base != INDEX_NONE)
		{
			RightClickOn(There->Base, INDEX_NONE, true);
		}
		else
		{
			RightClickOn(INDEX_NONE, There ? There->Zone : INDEX_NONE, true);
		}
	}
	return true;
}

void ACampaignPlayerController::PutDownFleet()
{
	if (FleetInHand == INDEX_NONE)
	{
		return;
	}
	FleetInHand = INDEX_NONE;
	FleetHoverSea = INDEX_NONE;
	HoverTip = FText::GetEmpty();
	HoverGlance = FHoverGlance();
	RefreshOrders();
}

void ACampaignPlayerController::LayOutFleet()
{
	FCampaignSession* Session = GetSession();
	const FCampaignView& View = Session->GetView();
	const FViewFleet* Fleet = View.Fleets.FindByPredicate([this](const FViewFleet& Each) { return Each.Id == FleetInHand; });
	if (!Fleet || Fleet->Nation != View.Human)
	{
		FleetInHand = INDEX_NONE; // sunk, or no longer the player's
		return;
	}
	const FCampaignNation* Nation = Map->GetData().FindNation(View.Human);
	const TArray<FCampaignSeaZone>& Seas = Map->GetData().Seas;
	const FString Sea = Seas.IsValidIndex(Fleet->Zone) ? Seas[Fleet->Zone].Name : FString(TEXT("the sea"));
	// The fleet as the rules describe it: what it is doing, who commands, the seas and coasts in its reach.
	FleetHand = Session->FleetInHand(FleetInHand);
	const FString Doing = FleetHand.bValid && !FleetHand.Doing.IsEmpty() ? FleetHand.Doing
		: Fleet->Stance == TEXT("port") ? FString::Printf(TEXT("In harbor at %s"), *Fleet->Port)
		: Fleet->Stance == TEXT("raid") ? FString::Printf(TEXT("Raiding shipping: %s"), *Sea) : FString::Printf(TEXT("On patrol: %s"), *Sea);
	Tray.bVisible = true;
	Tray.bFleet = true;
	Tray.bFleetGrand = FleetHand.bValid && FleetHand.bGrand;
	Tray.FleetAircraft = Fleet->WingFighters + Fleet->WingStrike;
	Tray.Color = Nation ? FLinearColor(Nation->Color) : FLinearColor::Gray;
	Tray.Tag = View.Human;
	Tray.Title = FText::FromString(Fleet->Name);
	// (1.5.3, the 1.5.2 review) Cut off beyond a shut strait it reaches no sea: its heading says so, not "can reach 0 seas".
	const FString ReachWords = !FleetHand.Cut.IsEmpty() ? FString(TEXT("cut off beyond a shut strait"))
		: FString::Printf(TEXT("can reach %d sea%s"), Fleet->Reach.Num(), Fleet->Reach.Num() == 1 ? TEXT("") : TEXT("s"));
	Tray.Subtitle = FText::FromString(FString::Printf(TEXT("%s  \u00B7  %d ship%s%s  \u00B7  %s"), *Doing, Fleet->Ships(), Fleet->Ships() == 1 ? TEXT("") : TEXT("s"),
		FleetHand.Admiral.IsEmpty() ? TEXT("") : *FString::Printf(TEXT("  \u00B7  %s"), *FleetHand.Admiral), *ReachWords));
	// (Rules version 72: the sea lift is on the fleet's card, since it is the fleet that covers a crossing. It is in
	// the card's plain heading and not on its warning line: it is a fact, not an alarm.)
	if (!View.LiftLine.IsEmpty())
	{
		Tray.Subtitle = FText::FromString(Tray.Subtitle.ToString() + TEXT("  \u00B7  ") + View.LiftLine);
	}
	Tray.FleetWarning = FText::FromString(FleetHand.bShelled ? FString(TEXT("Its guns have spoken this month.")) : FleetHand.Screen);
	Tray.FleetStance = Fleet->Stance;
	if (FleetNext == TEXT("hunt") && !Tray.bFleetGrand)
	{
		FleetNext = TEXT("patrol");
	}
	Tray.FleetNext = FleetNext;
	// (1.5.2) Held where this month's battle left it, all four of its orders are refused with that reason. Cut off beyond
	// a shut strait, its three at sea are refused with its card's line, and its way home only with no harbour on its side.
	Tray.FleetSeaWhy = !FleetHand.Held.IsEmpty() ? FleetHand.Held : FleetHand.Cut;
	Tray.FleetHomeWhy = !FleetHand.Held.IsEmpty() ? FleetHand.Held : FleetHand.HomeTip.IsEmpty() ? FleetHand.Cut : FString();
	Tray.FleetHomeTip = FleetHand.HomeTip;
	Tray.PendingButton = FText::GetEmpty();
	// (1.5.2) A fleet held or cut off is told so, and not told to right-click seas it cannot go to. Its guns can still
	// shell a coast in red, if one is in reach.
	const TCHAR* StillShells = FleetHand.Coasts.Num() > 0 ? TEXT(" A coast in red can still be shelled.") : TEXT("");
	Tray.Hint = FText::FromString(!View.bHumanUp ? TEXT("It is not your month.")
		: !FleetHand.Held.IsEmpty() ? FString::Printf(TEXT("%s%s Esc lets it go."), *FleetHand.Held, StillShells)
		: !FleetHand.Cut.IsEmpty() ? FString::Printf(TEXT("%s%s%s Esc lets it go."), *FleetHand.Cut, FleetHand.HomeTip.IsEmpty() ? TEXT("") : TEXT(" RETURN TO HARBOR takes it to a harbor on its side."), StillShells)
		: Tray.bFleetGrand && FleetHand.Coasts.Num() > 0
		? TEXT("Right-click a ringed sea to send it there, a coast in red to shell it, a port in blue to make it the fleet's home, or its own harbor to bring it in. ORDERS has the rest. Esc lets it go.")
		: TEXT("Right-click a ringed sea to send the fleet there, a port tinted blue to make it the fleet's new home, or its own harbor to bring it in. Esc lets it go."));
	// The friendly ports it could move to are tinted, as the ground an army can reach by rail is; and the enemy
	// coasts its guns could reach are red, as ground an army could attack is.
	{
		TArray<FReachRegion> Ports;
		for (int32 PortRegion : Fleet->Bases)
		{
			FReachRegion Entry;
			Entry.Region = PortRegion;
			Entry.Previous = Fleet->Base;
			Ports.Add(Entry);
		}
		if (!FleetHand.bShelled)
		{
			for (int32 Coast : FleetHand.Coasts)
			{
				FReachRegion Entry;
				Entry.Region = Coast;
				Entry.Previous = Fleet->Base;
				Entry.bAttack = true;
				Ports.Add(Entry);
			}
		}
		Map->SetReach(View.bHumanUp ? Ports : TArray<FReachRegion>(), true);
	}

	// A card for each ship. A great fleet has too many destroyers to show one by one: those are dealt in flotillas.
	struct FClass { int32 Count; const TCHAR* Key; const TCHAR* Model; const TCHAR* One; const TCHAR* Many; const TCHAR* Role; const TCHAR* Brief; bool bCapital; };
	const FClass Classes[] = {
		{ Fleet->Battleships, TEXT("bb"), TEXT("Battleship"), TEXT("Battleship"), TEXT("battleships"), TEXT("The line of battle: its guns decide who holds a sea."), TEXT("Fleet action"), true },
		{ Fleet->Carriers, TEXT("cv"), TEXT("Carrier"), TEXT("Aircraft carrier"), TEXT("carriers"), TEXT("Its aircraft strike before the guns are in range."), TEXT("Aircraft"), true },
		{ Fleet->Cruisers, TEXT("ca"), TEXT("Cruiser"), TEXT("Cruiser"), TEXT("cruisers"), TEXT("Scouts for the fleet, guards convoys and raids shipping."), TEXT("Scout and raider"), false },
		{ Fleet->Destroyers, TEXT("dd"), TEXT("Destroyer"), TEXT("Destroyer"), TEXT("destroyers"), TEXT("Screens the fleet, escorts convoys and hunts submarines."), TEXT("Screen and escort"), false },
		{ Fleet->Submarines, TEXT("ss"), TEXT("Submarine"), TEXT("Submarine"), TEXT("submarines"), TEXT("Sinks merchant ships, and slips away from the fleet."), TEXT("Commerce raider"), false },
	};
	const bool bAll = Fleet->Ships() <= 14;
	// (Release 2: splitting a stack.) The cards left behind hold while the same fleet, with the same ships, is in hand.
	const FString StayingFor = FString::Printf(TEXT("%d:%d.%d.%d.%d.%d"), Fleet->Id, Fleet->Battleships, Fleet->Carriers, Fleet->Cruisers, Fleet->Destroyers, Fleet->Submarines);
	if (StayingFor != FleetStayingFor)
	{
		FleetStaying.Reset();
		FleetStayingFor = StayingFor;
	}
	for (const FClass& Class : Classes)
	{
		if (Class.Count <= 0)
		{
			continue;
		}
		// What the class is for, in the rules' own words where they give them.
		const FFleetShipClass* Told = FleetHand.Classes.FindByPredicate([&Class](const FFleetShipClass& Each) { return Each.Class == Class.Key; });
		const FString Role = Told && !Told->Role.IsEmpty() ? Told->Role + (Told->Lost > 0 ? FString::Printf(TEXT(" %d lost since the war began."), Told->Lost) : FString()) : FString(Class.Role);
		const FString Brief = Told && !Told->Brief.IsEmpty() ? Told->Brief : FString(Class.Brief);
		const int32 CardCount = bAll ? Class.Count : FMath::Min(Class.Count, Class.bCapital ? 4 : 2);
		for (int32 Index = 0; Index < CardCount; ++Index)
		{
			FShipCard& Card = Tray.Ships.AddDefaulted_GetRef();
			Card.Model = FString::Printf(TEXT("%s:%s"), Class.Model, *View.Human);
			Card.Count = Class.Count / CardCount + (Index < Class.Count % CardCount ? 1 : 0);
			Card.Name = FText::FromString(Card.Count == 1 ? FString(Class.One) : FString::Printf(TEXT("%d %s"), Card.Count, Class.Many));
			Card.Role = FText::FromString(Role);
			Card.Brief = FText::FromString(Brief);
			Card.Class = Class.Key;
			Card.Index = Tray.Ships.Num() - 1;
			Card.bStaying = FleetStaying.Contains(Card.Index);
		}
	}
	// (Release 2: splitting a stack, the grand campaign's, where fleets are split.) How many sail with the next order.
	Tray.GoingOf = Tray.bFleetGrand && View.bHumanUp ? Fleet->Ships() : 0;
	Tray.Going = 0;
	for (const FShipCard& Card : Tray.Ships)
	{
		Tray.Going += Card.bStaying ? 0 : Card.Count;
	}
	if (Tray.Ships.Num() > 0)
	{
		ShowCorps = INDEX_NONE;
		ShowShipModel(Tray.Ships[0].Model, Tray.Ships[0].Name);
	}
	Map->ShowSeaReach(View.bHumanUp ? Fleet->Reach : TArray<int32>(), FleetHoverSea, Fleet->Id);
}

void ACampaignPlayerController::OpenFleetOrders()
{
	if (FleetInHand != INDEX_NONE)
	{
		OpenPage(FString::Printf(TEXT("fleet:%d"), FleetInHand));
	}
}

void ACampaignPlayerController::OpenFleetWings()
{
	if (FleetInHand != INDEX_NONE)
	{
		OpenPage(FString::Printf(TEXT("wings:%d"), FleetInHand));
	}
}

void ACampaignPlayerController::ShowShipModel(const FString& Model, const FText& Name)
{
	if (!Map.IsValid())
	{
		return;
	}
	Map->SetShowpiece(Model);
	ShowTitle = FText::FromString(FString::Printf(TEXT("%s\n%s"), *Tray.Title.ToString(), *Name.ToString())); // (check 19: the ship's own line, no dot)
}

void ACampaignPlayerController::OrderFleetTo(int32 Zone)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || !Map->GetData().Seas.IsValidIndex(Zone))
	{
		return;
	}
	const FViewFleet* Fleet = Session->GetView().Fleets.FindByPredicate([this](const FViewFleet& Each) { return Each.Id == FleetInHand; });
	if (!Fleet)
	{
		return;
	}
	const FString Name = Fleet->Name, Sea = Map->GetData().Seas[Zone].Name;
	if (!Fleet->Reach.Contains(Zone))
	{
		CampaignSounds::Play(this, TEXT("click"), 0.5f);
		// (1.5.3, the 1.5.2 review) Held where this month's battle left it, or cut off beyond a shut strait (no sea is ringed
		// for it), it is refused with that reason, held first, as the tray's buttons and the rules give it.
		const FString HeldOrCut = !FleetHand.Held.IsEmpty() ? FleetHand.Held : FleetHand.Cut;
		if (!HeldOrCut.IsEmpty())
		{
			Notify(HeldOrCut, 8.0);
			return;
		}
		// (Ruling 86.) A route refused because a gate is shut says so.
		const int32* BarredBy = Fleet->Barred.Find(Zone);
		const FViewGate* Bar = BarredBy ? Session->GetView().Gates.FindByPredicate([BarredBy](const FViewGate& Each) { return Each.Id == *BarredBy; }) : nullptr;
		Notify(Bar && !Bar->Shut.IsEmpty() ? Bar->Shut : FString::Printf(TEXT("%s cannot reach the %s this month."), *Name, *Sea), Bar ? 8.0 : 5.0);
		return;
	}
	// (Release 2) Ships left behind in the tray stay where they are, as a squadron of their own; the rest sail.
	if (!SplitOffStaying())
	{
		return;
	}
	FString Note;
	if (Session->OrderForce(FString::Printf(TEXT("fleet:%d:%d:%s"), FleetInHand, Zone, *FleetNext), Note))
	{
		CampaignSounds::Play(this, CampaignSounds::OfFleet(FleetNow(FleetInHand)), 0.45f);
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
		RefreshOrders();
		Notify(FString::Printf(TEXT("%s sails for the %s, to %s."), *Name, *Sea, FleetNext == TEXT("raid") ? TEXT("raid merchant shipping") : FleetNext == TEXT("hunt") ? TEXT("hunt submarines") : TEXT("patrol")), 5.0);
	}
	else
	{
		Notify(Note.IsEmpty() ? FString(TEXT("That order cannot be given now.")) : Note, 5.0);
	}
}

void ACampaignPlayerController::SetFleetStance(const FString& Stance)
{
	FCampaignSession* Session = GetSession();
	if (!Session || FleetInHand == INDEX_NONE)
	{
		return;
	}
	FleetNext = Stance == TEXT("raid") ? TEXT("raid") : Stance == TEXT("hunt") ? TEXT("hunt") : TEXT("patrol");
	const FViewFleet* Fleet = Session->GetView().Fleets.FindByPredicate([this](const FViewFleet& Each) { return Each.Id == FleetInHand; });
	CampaignSounds::Play(this, TEXT("click"), 0.6f);
	if (Fleet && Fleet->Stance != TEXT("port") && Fleet->Stance != FleetNext)
	{
		// At sea already: it changes what it is doing where it is.
		FString Note;
		const FString Name = Fleet->Name, Was = Fleet->Stance;
		if (Session->OrderForce(FString::Printf(TEXT("fleet:%d:%d:%s"), FleetInHand, Fleet->Zone, *FleetNext), Note))
		{
			ShowWar(Session->GetView(), TArray<FCorpsMove>());
			Notify(FString::Printf(TEXT("%s: %s."), *Name, FleetNext == TEXT("raid") ? TEXT("raiding merchant shipping, and keeping clear of the enemy fleet")
				: FleetNext == TEXT("hunt") ? TEXT("hunting submarines with its destroyers") : TEXT("on patrol, seeking the enemy's warships and guarding the convoys")), 5.0);
		}
		else
		{
			// (1.5.2) Refused (held where this month's battle left it, or cut off beyond a shut strait): it says why, and
			// the button stays on what the fleet is doing, not on the order it was refused.
			FleetNext = Was == TEXT("raid") || Was == TEXT("hunt") ? Was : FString(TEXT("patrol"));
			Notify(Note.IsEmpty() ? FString(TEXT("That order cannot be given now.")) : Note, 5.0);
		}
	}
	RefreshOrders();
}

void ACampaignPlayerController::FleetToNewBase(int32 RegionId)
{
	FCampaignSession* Session = GetSession();
	const FViewFleet* Fleet = Session ? Session->GetView().Fleets.FindByPredicate([this](const FViewFleet& Each) { return Each.Id == FleetInHand; }) : nullptr;
	if (!Fleet || !Map.IsValid() || !Map->GetData().Regions.IsValidIndex(RegionId))
	{
		return;
	}
	FString Note;
	const FString Name = Fleet->Name, Port = Map->GetData().Regions[RegionId].Name;
	if (!SplitOffStaying()) // (release 2: only the lit ships move)
	{
		return;
	}
	if (Session->OrderForce(FString::Printf(TEXT("fleetbase:%d:%d"), FleetInHand, RegionId), Note))
	{
		CampaignSounds::Play(this, CampaignSounds::OfFleet(FleetNow(FleetInHand)), 0.45f);
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
		RefreshOrders();
		Notify(FString::Printf(TEXT("%s moves its base to %s, and lies in harbor there for the month."), *Name, *Port), 6.0);
	}
	else
	{
		Notify(TEXT("The fleet cannot move its base there now."), 5.0);
	}
}

void ACampaignPlayerController::FleetToHarbour()
{
	FCampaignSession* Session = GetSession();
	const FViewFleet* Fleet = Session ? Session->GetView().Fleets.FindByPredicate([this](const FViewFleet& Each) { return Each.Id == FleetInHand; }) : nullptr;
	if (!Fleet)
	{
		return;
	}
	FString Note;
	const FString Name = Fleet->Name, Port = Fleet->Port;
	const int32 Home = Fleet->Home;
	if (!SplitOffStaying()) // (release 2: only the lit ships come in)
	{
		return;
	}
	if (Session->OrderForce(FString::Printf(TEXT("fleet:%d:%d:port"), FleetInHand, Home), Note))
	{
		CampaignSounds::Play(this, CampaignSounds::OfFleet(FleetNow(FleetInHand)), 0.45f);
		// (1.5.2) Cut off beyond a shut strait it makes for a harbour on its side instead, which becomes its base: the
		// harbour named is the one it is in now.
		const FViewFleet* Now = Session->GetView().Fleets.FindByPredicate([this](const FViewFleet& Each) { return Each.Id == FleetInHand; });
		const FString Into = Now ? Now->Port : Port;
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
		RefreshOrders();
		Notify(Into == Port ? FString::Printf(TEXT("%s returns to harbor at %s."), *Name, *Into)
			: FString::Printf(TEXT("%s cannot reach %s: it makes for %s instead, its new base."), *Name, *Port, *Into), 5.0);
	}
	else
	{
		Notify(Note.IsEmpty() ? FString(TEXT("That order cannot be given now.")) : Note, 5.0);
	}
}

int32 ACampaignPlayerController::FieldInRing(const FVector2D& Mouse, int32 Ground)
{
	THEATER_SPEED_SCOPE(FieldInRing);
	bPointerInOverlap = false;
	// (The art director, 24 November 18:29Z: the trim.) Only from working height down, where the airfields' badges are
	// drawn (GetTownPlates). From the theatre view a click picks the province, and its panel's airfield row is the way in.
	if (const ACampaignCameraPawn* Height = Cast<ACampaignCameraPawn>(GetPawn()))
	{
		if (Height->GetDistance() > 12500.0f)
		{
			return INDEX_NONE;
		}
	}
	// (on the field itself, close to, it is that field, as it always was)
	const int32 OnField = Map->AirfieldNear(PointerMap);
	if (OnField != INDEX_NONE)
	{
		return OnField;
	}
	// The ring: 14 of the screen's units round the middle of the runway, in the window's own pixels (GateMarkScale is the
	// screen's pixels to its unit, as the HUD last painted).
	const double Ring = 14.0 * GateMarkScale;
	const TheaterSpeed::FEye OneView(this);
	FVector2D Here, East, North;
	if (!OneView.Project(Map->SurfacePointOver(PointerMap.X, PointerMap.Y, 0.0), Here)
		|| !OneView.Project(Map->SurfacePointOver(PointerMap.X + 1.0, PointerMap.Y, 0.0), East)
		|| !OneView.Project(Map->SurfacePointOver(PointerMap.X, PointerMap.Y + 1.0, 0.0), North))
	{
		return INDEX_NONE;
	}
	// How many pixels a step of the map is here, the shorter way: every field that might be inside the ring is taken, and
	// each is then measured on the screen.
	// (the smaller stretch of the map onto the screen here, so that a turned and tilted view misses no field)
	const FVector2D AlongX = East - Here, AlongY = North - Here;
	const double XX = AlongX.SizeSquared(), YY = AlongY.SizeSquared(), XY = FVector2D::DotProduct(AlongX, AlongY);
	const double Step = FMath::Max(FMath::Sqrt(FMath::Max(0.5 * (XX + YY - FMath::Sqrt(FMath::Square(XX - YY) + 4.0 * XY * XY)), 0.0)), 0.05);
	TArray<TPair<int32, FVector2D>> Near;
	Map->AirfieldsWithin(PointerMap, FMath::Min(Ring / Step * 1.25 + 1.0, 400.0), Near);
	int32 Best = INDEX_NONE;
	double BestAway = Ring;
	for (const TPair<int32, FVector2D>& Candidate : Near)
	{
		FVector Runway;
		FVector2D Seen;
		if (Map->GetAirfieldWorld(Candidate.Key, Runway) && OneView.Project(Runway, Seen))
		{
			const double Away = FVector2D::Distance(Seen, Mouse);
			if (Away <= BestAway)
			{
				BestAway = Away;
				Best = Candidate.Key;
			}
		}
	}
	if (Best == INDEX_NONE)
	{
		return INDEX_NONE;
	}
	// Where the town of the ground under the pointer is in the same ring round its own middle, the rings overlap: the
	// nearer middle wins, and a click there turns it to the other until the pointer moves off (see the click).
	const FCampaignMapData& Data = Map->GetData();
	if (Data.Regions.IsValidIndex(Ground))
	{
		const FVector2D Middle = Data.Regions[Ground].Center;
		FVector2D Town;
		if (OneView.Project(Map->SurfacePointOver(Middle.X, Middle.Y, 0.0), Town) && FVector2D::Distance(Town, Mouse) <= Ring)
		{
			bPointerInOverlap = true;
			const bool bFieldNearer = BestAway <= FVector2D::Distance(Town, Mouse);
			return bFieldNearer != bOverlapSwapped ? Best : INDEX_NONE;
		}
	}
	return Best;
}

void ACampaignPlayerController::GetFieldOutline(TArray<FVector2D>& Out) const
{
	Out.Reset();
	if (FieldOutline.Num() != 4)
	{
		return;
	}
	const TheaterSpeed::FEye RingView(this);
	for (const FVector& Corner : FieldOutline)
	{
		FVector2D OnScreen;
		if (!RingView.Project(Corner, OnScreen))
		{
			Out.Reset();
			return;
		}
		Out.Add(OnScreen);
	}
}

void ACampaignPlayerController::OpenSelectedAirfield()
{
	if (SelectedRegion == INDEX_NONE || !GetSession() || !GetSession()->GetView().Airfields.ContainsByPredicate([this](const FViewAirfield& Each) { return Each.Region == SelectedRegion; }))
	{
		return;
	}
	PutDownFleet();
	OpenPage(TEXT("airfield"));
	CampaignSounds::Play(this, TEXT("click"), 0.5f);
}

void ACampaignPlayerController::ClickOnTable(AArmyPiece* Piece, int32 RegionId)
{
	THEATER_SPEED_SCOPE(ClickOnTable);
	StopLooking();
	PutDownAgent(); // (a click anywhere else lets the agent in hand go, and looks at what was clicked)
	// A fleet or an air fleet: look at it, and at what it can be told to do.
	if (Piece && !Piece->IsArmy() && Piece->GetForceId() != INDEX_NONE)
	{
		if (!Piece->IsFleet() && Piece->GetBaseRegion() != INDEX_NONE)
		{
			// Aircraft belong to their airfield: a click on them opens it, with every group based there.
			PutDownArmy();
			SelectRegion(Piece->GetBaseRegion());
			OpenPage(TEXT("airfield"));
			CampaignSounds::Play(this, WingAnswer(Piece->GetForceId()), 0.35f);
			return;
		}
		if (Piece->IsFleet())
		{
			// (Release 2) With a fleet in hand, a click on an enemy fleet is the order to attack it: the card, odds first.
			if (FleetInHand != INDEX_NONE && FleetInHand != Piece->GetForceId() && GetSession() && IsEnemyFleet(Piece, GetSession()->GetView())
				&& AttackFleetWith(Piece->GetForceId()))
			{
				return;
			}
			// (Release 2; Brian, 26 November 2026 03:51Z) And on the fleet of a country at peace that the sights stand over:
			// the question of war, as a drop there gives it. (Any other fleet is looked at, as before.)
			const FString* PeaceWhy = FleetInHand != INDEX_NONE && FleetInHand != Piece->GetForceId() ? FleetHand.Peace.Find(Piece->GetForceId()) : nullptr;
			if (PeaceWhy && PeaceWhy->IsEmpty() && FleetOnFleetAtPeace(Piece))
			{
				return;
			}
			// One of the player's fleets is picked up like an army; a click on the fleet in hand puts it down.
			if (FleetInHand == Piece->GetForceId())
			{
				PutDownFleet();
				return;
			}
			if (PickUpFleet(Piece->GetForceId()))
			{
				return;
			}
			PutDownFleet();
		}
		ShowForce(Piece->IsFleet(), Piece->GetForceId());
		CampaignSounds::Play(this, Piece->IsFleet() ? CampaignSounds::OfFleet(FleetNow(Piece->GetForceId())) : WingAnswer(Piece->GetForceId()), 0.35f);
		return;
	}
	if (FleetInHand != INDEX_NONE && !Piece)
	{
		if (bPointerOnWater)
		{
			OrderFleetTo(SeaNear(PointerMap));
			return;
		}
		PutDownFleet(); // a click on the land lets the fleet go, and looks at the land
	}
	// A click on somebody's flag is a click on the ground it stands on.
	const int32 Target = Piece ? Piece->GetRegionId() : RegionId;

	// ---- (release 2, tc.UI.GroupOrder) Shift held, an army in hand, and a click on another of his armies: it is in hand
	// as well, or let go again. Anywhere else the click is an ordinary click.
	if (IsGroupOrderStyle() && ArmyRegion != INDEX_NONE && FleetInHand == INDEX_NONE && (IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift)) && JoinHand(Target))
	{
		return;
	}

	// An airfield with nothing in hand: it opens, with the groups based there and what they can be sent to do.
	if (!Piece && ArmyRegion == INDEX_NONE && PointedField != INDEX_NONE && GetSession() && GetSession()->GetView().Airfields.Num() > 0)
	{
		SelectRegion(PointedField);
		OpenPage(TEXT("airfield"));
		// (release 2, row armyanswers: on the big map aircraft have no figure of their own, so their airfield answers for them)
		const TCHAR* const Aircraft = FieldAnswer(PointedField);
		CampaignSounds::Play(this, Aircraft ? Aircraft : TEXT("click"), Aircraft ? 0.35f : 0.5f);
		return;
	}

	if (ArmyRegion != INDEX_NONE && Target != INDEX_NONE && Target != ArmyRegion && FindReach(Target))
	{
		// With an army in hand, ground it can reach takes two clicks: the first looks at the place and offers it,
		// the second sends the army. A click meant for something else never moves anybody.
		if (PendingTarget == Target)
		{
			ConfirmPending();
		}
		else
		{
			SelectRegion(Target);
			SetPending(Target);
		}
		return;
	}
	if (ArmyRegion != INDEX_NONE && Target == ArmyRegion)
	{
		// A click on the ground the army in hand stands on puts it down.
		PutDownArmy();
		SelectRegion(Target);
		return;
	}
	// (Rules 84.2.3, "no press on an enemy army goes unanswered"; the playtester's cases 4 to 6.) With an army in hand
	// that cannot attack the enemy army clicked: the click still looks at the place, and the paper line says why no
	// attack was planned, in the words the right button gives.
	FString WhyNot;
	if (ArmyRegion != INDEX_NONE && Target != INDEX_NONE && Target != ArmyRegion && !bByRail && !bBySea && !WhyNoAttackOn(Target).IsEmpty())
	{
		WhyNot = ComesOut() ? FString() : GarrisonSays(); // (a garrison that could come out is refused for the place's own reason)
		if (!WhyNot.IsEmpty())
		{
			WhyNot += GarrisonWhere();
		}
		if (WhyNot.IsEmpty() && bHandSpent)
		{
			const FMarchPlan& KeptWay = PlanFor(Target);
			WhyNot = KeptWay.Line.IsEmpty() ? FString(TEXT("No moves left this month.")) : KeptWay.Line;
		}
		if (WhyNot.IsEmpty())
		{
			WhyNot = WhyNoAttackOn(Target);
		}
	}
	// Anywhere else: look at that territory. If one of the player's armies is there it is picked up; if not,
	// whatever was in hand is put down.
	SelectRegion(Target);
	if (!WhyNot.IsEmpty())
	{
		Notify(WhyNot, 9.0);
	}
	if (!PickUpArmyIn(Target))
	{
		PutDownArmy();
		if (Target != INDEX_NONE)
		{
			AdviserSaw(2); // a province looked at
			// Somebody's army stands there that cannot be picked up: its corps are dealt as cards all the same, as far
			// as they are known. The flag that was clicked, or else the first army on that ground.
			FString Whose = Piece && Piece->IsArmy() ? Piece->GetNationTag() : FString();
			if (Whose.IsEmpty() && GetSession())
			{
				for (const FViewCorps& Unit : GetSession()->GetView().Corps)
				{
					if (Unit.Region == Target)
					{
						Whose = Unit.Nation;
						break;
					}
				}
			}
			if (!Whose.IsEmpty())
			{
				LookAtArmy(Target, Whose);
			}
		}
	}
}

void ACampaignPlayerController::LookAtArmy(int32 RegionId, const FString& Nation)
{
	if (ArmyRegion != INDEX_NONE || FleetInHand != INDEX_NONE || RegionId == INDEX_NONE || Nation.IsEmpty())
	{
		return;
	}
	LookRegion = RegionId;
	LookNation = Nation;
	bTownUntucked = false; // (release 2, tc.UI.CalmLook) each new look folds the card of ground not his to its tab
	RefreshOrders();
}

void ACampaignPlayerController::StopLooking()
{
	if (LookRegion != INDEX_NONE)
	{
		LookRegion = INDEX_NONE;
		RefreshOrders();
	}
}

void ACampaignPlayerController::LayOutLook()
{
	FCampaignSession* Session = GetSession();
	const FCampaignView& View = Session->GetView();
	const FCampaignNation* Nation = Map->GetData().FindNation(LookNation);
	const FString Adjective = Nation && !Nation->Adjective.IsEmpty() ? Nation->Adjective : LookNation;
	int32 Known = 0, Unknown = 0, Divisions = 0, Reports = 0, Reported = 0, ReportedDivisions = 0;
	FString General;
	// (Release 2, tc.UI.CalmLook; Brian 11 Dec 2026 04:55Z: "very overwhelming and cluttered".) Every corps only reported
	// goes on one card, laid after those seen: how many, who reported them and how they knew, and how sure (the surest).
	const bool bCalm = IsCalmLookStyle();
	FTrayCard Gathered;
	TSet<FString> Sources;
	for (const FViewCorps& Unit : View.Corps)
	{
		if (Unit.Region != LookRegion || Unit.Nation != LookNation)
		{
			continue;
		}
		if (Unit.bReported && bCalm)
		{
			if (Gathered.ReportedCorps == 0)
			{
				Gathered.CorpsId = Unit.Id;
				Gathered.bLook = true;
				Gathered.bUnknown = true;
				Gathered.Name = FText::FromString(TEXT("Reported, not checked"));
				Gathered.Reported = Unit.ReportedBy;
				Gathered.KindId = Unit.Kind;
				Gathered.ReportedHow = Unit.ReportedHow;
			}
			else
			{
				Gathered.KindId = Gathered.KindId == Unit.Kind ? Gathered.KindId : FString(); // (armour and not: "corps")
				Gathered.ReportedHow = Gathered.ReportedHow == Unit.ReportedHow ? Gathered.ReportedHow : FString();
			}
			if (Unit.ReportedSure > Gathered.ReportedSure)
			{
				Gathered.ReportedSure = Unit.ReportedSure;
				Gathered.ReportedGrade = Unit.ReportedGrade;
			}
			Sources.Add(Unit.ReportedFrom);
			Gathered.ReportedFrom = Sources.Num() > 1 ? FString::Printf(TEXT("%d agents"), Sources.Num()) : Unit.ReportedFrom;
			++Gathered.ReportedCorps;
			Gathered.Divisions += Unit.Divisions;
			++Reported;
			ReportedDivisions += Unit.Divisions;
			continue;
		}
		FTrayCard Card;
		Card.CorpsId = Unit.Id;
		Card.bLook = true;
		if (Unit.bReported)
		{
			// (Release 2, spyreport.ts; Brian 10 December 2026: ghosts on the map and in the odds) A corps only an agent of his
			// reported, which nobody has checked: drawn as one not identified, with what was reported and by whom.
			Card.bUnknown = true;
			Card.Reported = Unit.ReportedBy;
			Card.Name = FText::FromString(TEXT("Reported, not confirmed"));
			Card.Kind = FText::FromString(FCampaignMapData::CorpsKindLabel(Unit.Kind));
			Card.Divisions = Unit.Divisions;
			++Reported;
			ReportedDivisions += Unit.Divisions;
		}
		else if (Unit.bDim)
		{
			Card.bUnknown = true;
			Card.Name = FText::FromString(TEXT("Not identified"));
			Card.Kind = FText::FromString(TEXT("a corps"));
			++Unknown;
		}
		else
		{
			Card.Name = FText::FromString(Unit.Name);
			Card.Kind = FText::FromString(FCampaignMapData::CorpsKindLabel(Unit.Kind));
			Card.Divisions = Unit.Divisions;
			Card.Strength = Unit.Strength;
			Card.Men = Unit.Men;
			Card.KindId = Unit.Elite == TEXT("heavy") ? FString(TEXT("heavy")) : Unit.Kind;
			Card.Ally = Unit.Ally;
			Card.Morale = Unit.Cohesion;
			Card.Experience = Unit.Experience;
			Card.Stale = Unit.Stale;
			Card.Carry = Unit.Carry; // (Version 84: an identified corps' weapons are known with it)
			Card.Nickname = FText::FromString(Unit.Nickname);
			Card.Marked = Unit.Marked; // (release 2, the marked army)
			Card.bNew = Unit.bReady && bReadyNotice; // (release 2, new units ready)
			Card.Grade = FText::FromString(Unit.Grade.IsEmpty() ? FString() : FString::Printf(TEXT("%s, %d"), *Unit.Grade, Unit.Experience));
			Card.Honours = Unit.Honours;
			Card.Parts = Unit.Parts;
			SchoolButtonOnCard(Card, Unit, View); // (release 2: the battle schools: a whole army there is only looked at, and is called back from here)
			if (Unit.Morale >= 0.0f)
			{
				Card.bMood = true;
				Card.Morale = Unit.Morale;
				Card.Rest = Unit.Rest >= 0.0f ? Unit.Rest : Unit.Cohesion;
				Card.MoraleWord = Unit.MoraleWord;
				Card.RestWord = Unit.RestWord;
				Card.Trend = Unit.Trend;
				Card.bResting = Unit.bResting;
				Card.MoodTip = Unit.MoodLine + TEXT("\n") + Unit.RestLine;
			}
			++Known;
			Divisions += Unit.Divisions;
			Reports += Unit.Stale > 0 ? 1 : 0;
			if (General.IsEmpty() && !Unit.General.IsEmpty())
			{
				General = Unit.General;
			}
		}
		Tray.Cards.Add(Card);
	}
	if (Gathered.ReportedCorps > 0)
	{
		Tray.Cards.Add(Gathered);
	}
	if (Tray.Cards.Num() == 0)
	{
		LookRegion = INDEX_NONE; // nobody stands there any more
		return;
	}
	const FString Where = Map->GetData().Regions.IsValidIndex(LookRegion) ? Map->GetData().Regions[LookRegion].Name : FString();
	const FString Standing = View.RegionStanding.IsValidIndex(LookRegion) ? View.RegionStanding[LookRegion] : FString();
	const bool bMine = LookNation == View.Human;
	Tray.bVisible = true;
	Tray.bLook = true;
	Tray.Color = Nation ? FLinearColor(Nation->Color) : FLinearColor::Gray;
	Tray.Tag = LookNation;
	Tray.Title = FText::FromString(General.IsEmpty() ? FString::Printf(TEXT("%s army"), *Adjective) : General);
	const FString Size = (Unknown == 0 ? FString::Printf(TEXT("%d corps, %d division%s%s"), Known, Divisions, Divisions == 1 ? TEXT("") : TEXT("s"), Reports > 0 ? TEXT(" (from reports gone stale)") : TEXT(""))
		: Known == 0 ? FString::Printf(TEXT("%d corps, none identified"), Unknown)
		: FString::Printf(TEXT("%d corps: %d identified, %d not"), Known + Unknown, Known, Unknown))
		// (release 2, spyreport.ts) and what an agent reported beside them, not checked
		+ (Reported > 0 ? FString::Printf(TEXT("; %d more reported (about %d division%s), not checked"), Reported, ReportedDivisions, ReportedDivisions == 1 ? TEXT("") : TEXT("s")) : FString());
	// (Release 2, tc.UI.CalmLook) With corps reported, one short line: what is seen, and what more is reported.
	const int32 Seen = Known + Unknown;
	const FString Calm = Seen == 0 ? FString::Printf(TEXT("%d corps reported, not checked"), Reported)
		: FString::Printf(TEXT("%d corps seen%s  \u00B7  %d more reported, not checked"), Seen, Unknown > 0 ? *FString::Printf(TEXT(" (%d not identified)"), Unknown) : TEXT(""), Reported);
	Tray.Subtitle = FText::FromString(CampaignText::Phrases(FString::Printf(TEXT("%s army at %s  \u00B7  %s"), *Adjective, *Where, bCalm && Reported > 0 ? *Calm : *Size)));
	Tray.PendingButton = FText::GetEmpty();
	Tray.JoinButton = FText::GetEmpty();
	// (Release 2, spychecks.ts 'Night patrols'; Brian 22 December 2026 "go") An enemy army beside his front can be checked by
	// a patrol, from here: the same order as the intelligence report's button.
	Tray.PatrolButton = FText::GetEmpty();
	Tray.PatrolTip = FText::GetEmpty();
	Tray.bPatrolCan = false;
	Tray.PatrolRegion = INDEX_NONE;
	const FPatrolPlace* PatrolHere = View.bSpyPatrols && !bMine && !View.Allied.Contains(LookNation) ? View.PatrolAt.Find(LookRegion) : nullptr;
	if (PatrolHere)
	{
		Tray.PatrolButton = FText::FromString(PatrolHere->bOut ? TEXT("PATROL OUT") : TEXT("SEND A PATROL"));
		Tray.PatrolTip = FText::FromString(PatrolHere->Tip);
		Tray.bPatrolCan = PatrolHere->bCan;
		Tray.PatrolRegion = LookRegion;
	}
	Tray.QuietButton = FText::GetEmpty(); // (release 2, radiosilence.ts: only on an army of his own in hand)
	// (Ruling 176: a unit that takes no orders says why. Fortress troops never march, and the rules' sentence says so.)
	const bool bAllFortress = bMine && !Tray.Cards.ContainsByPredicate([](const FTrayCard& Each) { return Each.KindId != TEXT("fort"); });
	FString RulesSay;
	for (const FTrayCard& Each : Tray.Cards)
	{
		if (bMine && RulesSay.IsEmpty() && !Each.NoOrders.IsEmpty())
		{
			RulesSay = Each.NoOrders;
		}
	}
	Tray.Hint = FText::FromString(!RulesSay.IsEmpty() ? *RulesSay
		: bAllFortress ? TEXT("Fortress troops man their works and do not move.")
		: bMine ? TEXT("This army has used its month, or holds its ground: it can be given no orders now.")
		: Reported > 0 && bCalm ? TEXT("Not yours to command.") // (release 2, tc.UI.CalmLook: the reported card says the rest)
		: Reported > 0 ? TEXT("Not yours to command. Corps marked ? are only reported: an air photo, a second agent or a battle checks them.")
		: Unknown > 0 ? TEXT("Not yours to command. A battle, an agent on watch or a reconnaissance flight would show what the unidentified corps are.")
		: TEXT("Not yours to command."));
	// The model of its first known corps stands beside the cards.
	for (const FTrayCard& Card : Tray.Cards)
	{
		if (!Card.bUnknown)
		{
			ShowCorps = INDEX_NONE;
			ShowCorpsModel(Card.CorpsId);
			break;
		}
	}
}

void ACampaignPlayerController::TrayTownOrder(int32 Which)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || ArmyRegion == INDEX_NONE || PickedCorps.Num() == 0 || IsAnswering())
	{
		return;
	}
	if (Which == 0)
	{
		// (Ruling 182: no storm is fought without its card. The card says why where the storm cannot be made.)
		CampaignSounds::Play(this, TEXT("click"), 0.6f);
		OpenStormCard(ArmyRegion, true);
		return;
	}
	// (copies: the tray is set out again as each order is carried out)
	const TArray<FString> Actions = Which == 1 ? Tray.GarrisonActions : Tray.FieldActions;
	const int32 Here = ArmyRegion;
	FString Said;
	bool bAny = false;
	for (const FString& Action : Actions)
	{
		FString Note;
		if (Session->OrderInProvince(Action, Here, Note))
		{
			bAny = true;
			Said = Note;
		}
		else if (Said.IsEmpty())
		{
			Said = Note;
		}
	}
	if (bAny)
	{
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
		CampaignSounds::Play(this, TEXT("stamp"), 0.7f);
		CampaignSounds::Play(this, TEXT("marching"), 0.5f);
	}
	HandStaysSaid.Reset();
	RefreshOrders();
	RefreshRegionPanel(Here);
	// (The 1.5.3 review.) A corps the order leaves in the town that RefreshOrders took out of the hand: its reason follows
	// the order's own note, which would otherwise hide it.
	const FString Told = HandStaysSaid.IsEmpty() ? Said : Said.IsEmpty() ? HandStaysSaid : Said + TEXT(" ") + HandStaysSaid;
	if (!Told.IsEmpty())
	{
		Notify(Told, HandStaysSaid.IsEmpty() ? 6.0 : 9.0);
	}
}

void ACampaignPlayerController::SetPending(int32 RegionId)
{
	PendingTarget = RegionId;
	Tray.PendingButton = FText::GetEmpty();
	Tray.Hint = FText::FromString(bBySea
		? TEXT("Click a port or a coast tinted blue, then click it again to send them by sea. Esc, or a click on their flag, puts them down.")
		: bByRail
		? TEXT("Click ground tinted blue, then click it again to send them by rail. Esc, or a click on their flag, puts them down.")
		: TEXT("Right-click where they should go, or drag the flag there. Esc puts them down."));
	if (!bBySea && !bByRail && !Tray.StormButton.IsEmpty())
	{
		// (an army that stands round an enemy town is told how the town is attacked)
		// (The UI director's words, 18 November 2026: a line that carries a name keeps the name's own capitals.)
		Tray.Hint = FText::FromString(Tray.StormTown + TEXT(": press its button above, or right-click the town. A right-click elsewhere marches them away. Esc puts them down."));
	}
	{
		const FString Garrison = GarrisonSays();
		if (!Garrison.IsEmpty())
		{
			// (The UI director, 18 November 2026: the card's line above already says whose garrison they are. Where the
			// card carries TAKE THE FIELD, the foot says only what to do. The 1.5.3 patch, the playtest's find 18: where
			// taking the field would leave them no move, as for a garrison that went in this month, the rules' sentence
			// says when they can march.)
			Tray.Hint = FText::FromString(ComesOut()
				? FString(TEXT("Right-click where they should go, or drag the flag there: they come out of the town on the way. Esc puts them down."))
				: !Tray.FieldButton.IsEmpty() && !GarrisonWaits()
				? FString(TEXT("To march, TAKE THE FIELD first. Right-click the town for its orders. Esc puts them down."))
				: Garrison + GarrisonWhere() + TEXT(" Esc puts them down."));
		}
		else if (const FString ComingOut = ComesOutAlong(); !ComingOut.IsEmpty() && Tray.StormButton.IsEmpty())
		{
			// (The 1.5.3 patch, the playtest's find 14.) Corps of the town's garrison in hand beside the army in the field.
			Tray.Hint = FText::FromString(TEXT("Right-click where they should go, or drag the flag there. ") + ComingOut + TEXT(" Esc puts them down."));
		}
	}
	if (FCampaignSession* Rules = GetSession())
	{
		const FString Left = Rules->GateLeft(PickedCorps);
		if (!Left.IsEmpty())
		{
			Tray.Hint = FText::FromString(Left + TEXT(" ") + Tray.Hint.ToString());
		}
	}
	Tray.HintLead = FText::GetEmpty();
	if (bHandSpent && !bHandOrdered && !bBySea && !bByRail)
	{
		// (Ruling 87.) An army with no moves left: its order is kept, and it sets off as the next month opens. (One voice
		// after a press: only before any order is given to it, the one time the foot speaks of next month.)
		Tray.HintLead = FText::FromString(TEXT("No moves left this month."));
		Tray.Hint = FText::FromString(TEXT("Right-click a friendly place and they march there from next month."));
		// (The playtester's run of 17 November: a garrison always reads "no moves", and was promised a march here.)
		const FString Garrison = GarrisonSays();
		if (!Garrison.IsEmpty())
		{
			Tray.HintLead = FText::GetEmpty();
			// (The UI director, 18 November 2026: the card's line above already says whose garrison they are. Where the
			// card carries TAKE THE FIELD, the foot says only what to do.)
			Tray.Hint = FText::FromString(ComesOut()
				? FString(TEXT("Right-click where they should go, or drag the flag there: they come out of the town on the way. Esc puts them down."))
				: !Tray.FieldButton.IsEmpty() && !GarrisonWaits()
				? FString(TEXT("To march, TAKE THE FIELD first. Right-click the town for its orders. Esc puts them down."))
				: Garrison + GarrisonWhere() + TEXT(" Esc puts them down."));
		}
	}
	if (StandingRoad.Num() > 0 && !bBySea && !bByRail)
	{
		// (One voice after a press.) The order is given and the paper line has said so: the foot says only what a press
		// would do now, with no brass lead.
		Tray.HintLead = FText::GetEmpty();
		Tray.Hint = FText::FromString(TEXT("Right-click another place to change the order."));
	}
	const FReachRegion* Target = FindReach(RegionId);
	if (Target && Map.IsValid() && Map->GetData().Regions.IsValidIndex(RegionId))
	{
		const FString Name = Map->GetData().Regions[RegionId].Name;
		Tray.PendingButton = FText::FromString(FString::Printf(TEXT("%s %s"),
			bBySea ? (Target->bAttack ? TEXT("LAND AT") : TEXT("BY SEA TO")) : bByRail ? TEXT("BY RAIL TO") : Target->IsWar() ? TEXT("INVADE") : (Target->bAttack ? TEXT("ATTACK") : TEXT("MARCH TO")), *Name.ToUpper()));
		Tray.HintLead = FText::GetEmpty();
		Tray.Hint = FText::FromString(FString::Printf(TEXT("Click %s again, or press the button above, to %s. Click anywhere else to think again."),
			*Name, Target->IsWar() ? TEXT("be asked whether you mean war") : Target->bAttack ? TEXT("draw up the attack") : TEXT("send them")));
	}
	else
	{
		PendingTarget = INDEX_NONE;
	}
	// ---- (release 2, tc.UI.GroupOrder) Several armies in hand: the foot says how many, and what one order does.
	if (HasAlongside())
	{
		Tray.HintLead = FText::FromString(FString::Printf(TEXT("%d armies in hand."), Alongside.Num() + 1));
		if (PendingTarget != INDEX_NONE && Target && (Target->bAttack || Target->IsWar()))
		{
			// (an attack is ordered army by army, with its odds: no button offers one to several armies at once)
			PendingTarget = INDEX_NONE;
			Tray.PendingButton = FText::GetEmpty();
		}
		if (PendingTarget == INDEX_NONE)
		{
			Tray.Hint = FText::FromString(TEXT("Right-click ground of yours or a friend's and they all march there. Shift and a click adds an army or lets it go. Esc puts them all down."));
		}
	}
	++Tray.Revision;
}

void ACampaignPlayerController::ConfirmPending()
{
	const int32 Target = PendingTarget;
	if (Target != INDEX_NONE && ArmyRegion != INDEX_NONE)
	{
		SetPending(INDEX_NONE);
		OrderTo(Target);
	}
}

void ACampaignPlayerController::DropArmy(int32 RegionId, bool bOnTable)
{
	AArmyPiece* Piece = HeldPiece.Get();
	if (!Piece)
	{
		return;
	}
	// ---- (release 2, tc.UI.GroupOrder) Several armies in hand and the first one's flag carried: set down, it is the
	// joint order to that ground, as a right-click there is. The flag goes back, and the answer draws the marches. No
	// question of war and no attack is asked for several armies at once: the rules' sentence says so.
	if (HasAlongside())
	{
		Piece->ReturnToRest();
		if (bOnTable && RegionId != INDEX_NONE && RegionId != ArmyRegion)
		{
			OrderTo(RegionId);
		}
		return;
	}
	{
		const FString Garrison = GarrisonSays();
		// (a garrison's flag set down where it could go this month once out, or on an enemy army it could march up to
		// and attack once out (the 1.5.3 review, the playtest's find 16): the order goes on, as OrderTo has it)
		if (!Garrison.IsEmpty() && !(bOnTable && (ComesOutTo(RegionId) || GarrisonApproach(RegionId).bOk)))
		{
			// (a garrison's flag set down somewhere: it goes back, and is told how it can be moved)
			Piece->ReturnToRest();
			if (bOnTable && RegionId != INDEX_NONE && RegionId != ArmyRegion)
			{
				Notify(Garrison + GarrisonWhere(), 10.0);
			}
			return;
		}
	}
	const FReachRegion* Target = (bOnTable && RegionId != INDEX_NONE && RegionId != ArmyRegion) ? FindReach(RegionId) : nullptr;
	if (Target && Target->IsWar())
	{
		// Set down across a frontier at peace: the flag goes back, and the game asks whether he means war.
		Piece->ReturnToRest();
		OfferWar(RegionId);
	}
	else if (Target && !Target->bAttack)
	{
		// Set down on ground it can reach: it goes there, settling from where the hand let go.
		const FVector From = Piece->GetActorLocation();
		OrderTo(RegionId, &From);
	}
	else if (Target)
	{
		// Set down on the enemy: the face-off decides whether the attack goes in. The flag goes back meanwhile.
		Piece->ReturnToRest();
		OrderTo(RegionId);
	}
	else if (RegionId != ArmyRegion && RegionId != INDEX_NONE)
	{
		// (The code checker, 17 November.) Set down anywhere out of this month's reach, the flag goes back and the drop
		// is answered as a right-click there is: a kept march (ruling 87), the train, the march up to a far enemy and
		// its attack, the question of war on a country at peace, or the rules' reason why not. One test for both.
		Piece->ReturnToRest();
		OrderTo(RegionId);
	}
	// Whatever is left of the army where it started goes back to its place.
	if (HeldPiece.IsValid())
	{
		HeldPiece->ReturnToRest();
	}
}

void ACampaignPlayerController::SelectRegion(int32 RegionId)
{
	THEATER_SPEED_SCOPE(SelectRegion);
	if (!Map.IsValid())
	{
		return;
	}
	if (RegionId != SelectedRegion)
	{
		ProvinceTab = 3; // (release 2: a town newly picked opens on AT A GLANCE, the art director's spec, section 4)
		bFullCard = false; // (release 2, tc.UI.SmallCard: and as its small card)
	}
	SelectedRegion = RegionId;
	Map->SetSelectedRegion(RegionId);
	// (Release 2: the map gets the screen.) Once the frame folds, a look at an army is put away when other ground is
	// picked (IsTrayShown); it ends then too, so that Esc, a right-click and the screen's description no longer act on
	// an army that is no longer on the screen. (Picking the look's own ground again keeps it.)
	if (Tray.bLook && LookRegion != INDEX_NONE && RegionId != LookRegion && IsFrameFolded())
	{
		StopLooking();
	}
	RefreshRegionPanel(RegionId);
}

void ACampaignPlayerController::OfferWarOnSelected()
{
	OfferWar(SelectedRegion, false); // asked from the panel: no army is on its way there
}

void ACampaignPlayerController::HandAheadIn(int32 RegionId)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || RegionId == INDEX_NONE || RegionId == ArmyRegion)
	{
		return; // (the army in hand has asked already)
	}
	// (the nation's adjective, as RefreshOrders names an army with no general: "the German army")
	const FString& Human = Session->GetView().Human;
	const FCampaignNation* Nation = Map->GetData().FindNation(Human);
	Session->HandAhead(RegionId, Nation && !Nation->Adjective.IsEmpty() ? Nation->Adjective : Human);
}

void ACampaignPlayerController::PickUpRested(int32 RegionId)
{
	HandAheadIn(RegionId);
	RestedPickUp = RegionId;
	RestedPickUpAt = FPlatformTime::Seconds() + 0.25;
}

bool ACampaignPlayerController::PickUpArmyIn(int32 RegionId)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || RegionId == INDEX_NONE)
	{
		return false;
	}
	const FCampaignView& View = Session->GetView();
	TArray<int32> Orderable, Within;
	for (const FViewCorps& Unit : View.Corps)
	{
		if (Unit.Region == RegionId && Unit.Nation == View.Human && Unit.bCanOrder)
		{
			(Unit.bInTown ? Within : Orderable).Add(Unit.Id);
		}
	}
	// (The code checker, 17 November.) The army picked up is the army in the field. The town's garrison stays in its
	// town: it was being handed marches it cannot make, and the order vanished without a word. Where nobody stands in
	// the field the garrison is what is in hand, so that its cards and its orders can still be read. (The 1.5.3 patch:
	// a corps of the garrison that would come out with a move is clicked in among the field army by its card.)
	if (Orderable.Num() == 0)
	{
		Orderable = MoveTemp(Within);
	}
	if (Orderable.Num() == 0)
	{
		return false;
	}
	const bool bNewInHand = ArmyRegion != RegionId;
	PutDownAgent(); // (an army in hand: the agent is let go)
	if (bNewInHand)
	{
		bHandOrdered = false; // (one voice after a press: a new hand, and no order given it yet)
		Alongside.Reset(); // (release 2, tc.UI.GroupOrder: nor any army in hand beside the last one)
		AlongsideLead = INDEX_NONE;
	}
	ArmyRegion = RegionId;
	AdviserSaw(0);
	PickedCorps = MoveTemp(Orderable);
	HandStaysSaid.Reset();
	RefreshOrders();
	if (bNewInHand)
	{
		// (Rules 84.2.4; the playtester's case 2.) A garrison in hand says at once how it comes out of its town. (The 1.5.3
		// review: a corps RefreshOrders took out of the hand, as one that went in this month beside an older garrison, is
		// named after it, as TrayTownOrder says it, so that this notice does not hide it.)
		const FString Garrison = GarrisonSays();
		const FString Stays = HandStaysSaid.IsEmpty() ? FString() : TEXT(" ") + HandStaysSaid;
		if (!Garrison.IsEmpty() && ComesOut())
		{
			// (release 2, Brian, 24 November 2026: no press first; an order to march or attack brings them out)
			Notify(TEXT("They are inside the town. Send them anywhere they can go this month: they come out of it as the order goes.") + Stays, Stays.IsEmpty() ? 8.0 : 10.0);
		}
		else if (!Garrison.IsEmpty())
		{
			Notify(Garrison + GarrisonWhere() + Stays, 10.0);
		}
	}
	if (bNewInHand)
	{
		// It answers, in its own language: a word on the tray for a moment (and one day a voice).
		struct FAnswers { const TCHAR* Tag; const TCHAR* Said[3]; };
		static const FAnswers Answers[] =
		{
			{ TEXT("GER"), { TEXT("Zu Befehl!"), TEXT("Jawohl!"), TEXT("Wird gemacht!") } },
			{ TEXT("UK"), { TEXT("Very good, sir."), TEXT("Right away, sir."), TEXT("Ready to move, sir.") } },
			{ TEXT("USA"), { TEXT("Yes, sir."), TEXT("On our way."), TEXT("Ready to roll.") } },
			{ TEXT("FRA"), { TEXT("\u00C0 vos ordres !"), TEXT("Bien re\u00E7u !"), TEXT("En avant !") } },
			{ TEXT("VIC"), { TEXT("\u00C0 vos ordres !"), TEXT("Bien re\u00E7u !"), TEXT("En avant !") } },
			{ TEXT("ITA"), { TEXT("Agli ordini!"), TEXT("Signors\u00EC!"), TEXT("Avanti!") } },
			{ TEXT("SOV"), { TEXT("\u0415\u0441\u0442\u044C!"), TEXT("\u0422\u0430\u043A \u0442\u043E\u0447\u043D\u043E!"), TEXT("\u0421\u043B\u0443\u0448\u0430\u044E\u0441\u044C!") } },
			{ TEXT("POL"), { TEXT("Rozkaz!"), TEXT("Tak jest!"), TEXT("Naprz\u00F3d!") } },
			{ TEXT("NED"), { TEXT("Tot uw orders!"), TEXT("Jawel!"), TEXT("Voorwaarts!") } },
			{ TEXT("BEL"), { TEXT("\u00C0 vos ordres !"), TEXT("Tot uw orders!"), TEXT("En avant !") } },
			{ TEXT("SWE"), { TEXT("Uppfattat!"), TEXT("Ska bli!"), TEXT("Fram\u00E5t!") } },
			{ TEXT("NOR"), { TEXT("Javel!"), TEXT("Skal bli!"), TEXT("Fremad!") } },
			{ TEXT("DEN"), { TEXT("Javel!"), TEXT("Forst\u00E5et!"), TEXT("Fremad!") } },
			{ TEXT("FIN"), { TEXT("K\u00E4skyst\u00E4!"), TEXT("Selv\u00E4!"), TEXT("Eteenp\u00E4in!") } },
			{ TEXT("HUN"), { TEXT("Igenis!"), TEXT("Parancs!"), TEXT("El\u0151re!") } },
			{ TEXT("ROM"), { TEXT("Am \u00EEn\u021Beles!"), TEXT("S\u0103 tr\u0103i\u021Bi!"), TEXT("\u00CEnainte!") } },
			{ TEXT("YUG"), { TEXT("Razumem!"), TEXT("Na zapovest!"), TEXT("Napred!") } },
			{ TEXT("BUL"), { TEXT("\u0421\u043B\u0443\u0448\u0430\u043C!"), TEXT("\u0422\u044A\u0439 \u0432\u044F\u0440\u043D\u043E!"), TEXT("\u041D\u0430\u043F\u0440\u0435\u0434!") } },
			{ TEXT("GRE"), { TEXT("\u039C\u03AC\u03BB\u03B9\u03C3\u03C4\u03B1!"), TEXT("\u0394\u03B9\u03B1\u03C4\u03AC\u03BE\u03C4\u03B5!"), TEXT("\u0395\u03BC\u03C0\u03C1\u03CC\u03C2!") } },
			{ TEXT("TUR"), { TEXT("Emredersiniz!"), TEXT("Ba\u015F\u00FCst\u00FCne!"), TEXT("\u0130leri!") } },
			{ TEXT("ESP"), { TEXT("\u00A1A la orden!"), TEXT("\u00A1S\u00ED, mi general!"), TEXT("\u00A1Adelante!") } },
			{ TEXT("POR"), { TEXT("\u00C0s ordens!"), TEXT("Sim, meu general!"), TEXT("Em frente!") } },
		};
		const FString Tag = View.Human;
		const FAnswers* Mine = nullptr;
		for (const FAnswers& Each : Answers)
		{
			if (Tag == Each.Tag)
			{
				Mine = &Each;
				break;
			}
		}
		static int32 Turn = 0;
		const FString Answer = Mine ? Mine->Said[Turn++ % 3] : TEXT("Ready.");
		ArmySaid = FText::FromString(FString::Printf(TEXT("\u201C%s\u201D"), *Answer));
		// And aloud, in a voice of its own country where the computer has one. Armies do not chatter: one answer,
		// then quiet for a few seconds; and never over a newsreel.
		if (!Newsreel.bOn && FPlatformTime::Seconds() - AnsweredAt > 3.0)
		{
			AnsweredAt = FPlatformTime::Seconds();
			Speak(Answer, VoiceOfNation(Tag), 190, 1);
		}
		ArmySaidUntil = FPlatformTime::Seconds() + (bScripted ? 30.0 : 2.6); // (held while pictures are taken, so that it is in them)
	}
	return true;
}

void ACampaignPlayerController::PutDownArmy()
{
	// (release 2, tc.UI.GroupOrder) The armies in hand beside it are put down with it.
	if (Alongside.Num() > 0 || AlongsidePieces.Num() > 0)
	{
		Alongside.Reset();
		AlongsideLead = INDEX_NONE;
		RingAlongside();
	}
	if (ArmyRegion == INDEX_NONE)
	{
		return;
	}
	ArmyRegion = INDEX_NONE;
	PickedCorps.Reset();
	PickedDivisions.Reset();
	bHandOrdered = false;
	RefreshOrders();
}

// ---- (release 2, tc.UI.GroupOrder; Brian, 16 December 2026: "very choppy, clunky"; the plan's "Send several armies
// together. Pick a few, give one order, and they all march")

bool ACampaignPlayerController::JoinHand(int32 RegionId)
{
	const FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || ArmyRegion == INDEX_NONE || RegionId == INDEX_NONE || RegionId == ArmyRegion)
	{
		return false;
	}
	const FCampaignView& View = Session->GetView();
	// (as PickUpArmyIn takes it: the army in the field; a town's garrison is never marched by a joint order)
	const bool bStands = View.Corps.ContainsByPredicate([&View, RegionId](const FViewCorps& Each)
	{
		return Each.Region == RegionId && Each.Nation == View.Human && Each.bCanOrder && !Each.bInTown;
	});
	if (!bStands)
	{
		return false;
	}
	if (!GarrisonSays().IsEmpty())
	{
		// (a town's garrison in hand comes out of its town by an order of its own, with its own card: never by a joint one)
		Notify(TEXT("A town's garrison is ordered by itself. Take an army in the field in hand first: Shift and a click then adds the others."), 8.0);
		return true;
	}
	if (!HasAlongside())
	{
		Alongside.Reset(); // (those that joined another army, or this one before it moved, are in hand no longer)
		AlongsideLead = ArmyRegion;
	}
	const FString Where = Map->GetData().Regions.IsValidIndex(RegionId) ? Map->GetData().Regions[RegionId].Name : FString(TEXT("that province"));
	if (Alongside.Contains(RegionId))
	{
		Alongside.Remove(RegionId);
		Notify(Alongside.Num() > 0
			? FString::Printf(TEXT("The army at %s is let go. %d armies are still in hand."), *Where, Alongside.Num() + 1)
			: FString::Printf(TEXT("The army at %s is let go. One army is in hand, as before."), *Where), 6.0);
	}
	else
	{
		Alongside.Add(RegionId);
		Notify(FString::Printf(TEXT("The army at %s is in hand as well: %d armies. Right-click ground of yours or a friend's and they all march there."), *Where, Alongside.Num() + 1), 8.0);
	}
	CampaignSounds::Play(this, TEXT("click"), 0.5f);
	RingAlongside();
	SetPending(INDEX_NONE); // (the card's foot says how many are in hand, and what one order does)
	return true;
}

TArray<int32> ACampaignPlayerController::AlongsideCorps() const
{
	TArray<int32> Out;
	const FCampaignSession* Session = GetSession();
	if (!Session || !HasAlongside())
	{
		return Out;
	}
	const FCampaignView& View = Session->GetView();
	for (const FViewCorps& Each : View.Corps)
	{
		if (Alongside.Contains(Each.Region) && Each.Nation == View.Human && Each.bCanOrder && !Each.bInTown)
		{
			Out.Add(Each.Id);
		}
	}
	return Out;
}

void ACampaignPlayerController::RingAlongside()
{
	for (const TWeakObjectPtr<AArmyPiece>& Worn : AlongsidePieces)
	{
		if (Worn.IsValid())
		{
			Worn->SetSelected(false);
		}
	}
	AlongsidePieces.Reset();
	const FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || !HasAlongside())
	{
		return;
	}
	// An army that has marched off since, or gone into its town, is in hand no longer: the count at the card's foot is
	// of armies that still stand where they were taken up.
	const FCampaignView& View = Session->GetView();
	Alongside.RemoveAll([&View](int32 Gone)
	{
		return !View.Corps.ContainsByPredicate([&View, Gone](const FViewCorps& Each)
		{
			return Each.Region == Gone && Each.Nation == View.Human && Each.bCanOrder && !Each.bInTown;
		});
	});
	for (const int32 Beside : Alongside)
	{
		if (AArmyPiece* Stands = Map->FindPiece(Beside, View.Human))
		{
			Stands->SetSelected(true);
			AlongsidePieces.Add(Stands);
		}
	}
}

void ACampaignPlayerController::OrderTogether(int32 RegionId, const FVector* CarriedFrom)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || !HasAlongside())
	{
		return;
	}
	if (bBySea || bByRail)
	{
		Notify(TEXT("Several armies in hand go by road. To send this one by sea or by rail, put them down first (Esc) and pick it up alone."), 8.0);
		return;
	}
	TArray<int32> Everyone = PickedCorps;
	for (const int32 Joined : AlongsideCorps())
	{
		Everyone.AddUnique(Joined);
	}
	// The rules say first whether one order can take them there: a joint order is a march onto his own ground or a
	// friend's and nothing else. Where it cannot, their sentence is the answer, and nobody has moved.
	const FMarchPlan Joint = Session->PlanTogether(Everyone, RegionId);
	if (!Joint.bOk)
	{
		Notify(Joint.Line.IsEmpty() ? FString(TEXT("One order cannot send them all there.")) : Joint.Line, 10.0);
		return;
	}
	AdviserSaw(1);
	// (Speed, b414 mark 1.) Answered on the rules' own thread, as a single army's march is: see AfterTogether. No hand
	// is worked out ahead, since the armies are put down once the order is given.
	const TOptional<FVector> Carried = CarriedFrom ? TOptional<FVector>(*CarriedFrom) : TOptional<FVector>();
	const TWeakObjectPtr<ACampaignPlayerController> Self(this);
	Session->MoveAside(Everyone, RegionId, FString(), TArray<int32>(), !bScripted,
		TFunction<FCampaignSession::FHandNext(const FCampaignSession::FMoveAnswer&)>(),
		[Self, RegionId, bKept = !Joint.bNow, Carried](const FCampaignSession::FMoveAnswer& Answer)
		{
			if (ACampaignPlayerController* Me = Self.Get())
			{
				Me->AfterTogether(RegionId, Answer.Moved, Answer.Note, bKept, Carried);
			}
		});
}

void ACampaignPlayerController::AfterTogether(int32 RegionId, const TArray<FCorpsMove>& Marches, const FString& Said, bool bKept, const TOptional<FVector>& Carried)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid())
	{
		return;
	}
	if (Marches.Num() == 0 && !bKept)
	{
		// (nobody went and no march is kept: the armies stay in hand, for another place)
		Notify(Said.IsEmpty() ? FString(TEXT("None of them could set off for there this month.")) : Said, 8.0);
		return;
	}
	if (!Said.IsEmpty())
	{
		Notify(Said, 10.0);
	}
	CampaignSounds::Play(this, TEXT("stamp"), 0.7f);
	if (Marches.Num() > 0)
	{
		ShowWar(Session->GetView(), Marches, Carried.IsSet() ? &Carried.GetValue() : nullptr, true);
	}
	// The order is given: every army is put down (the rings come off as the orders are laid afresh), and the place
	// they are bound for is looked at.
	Alongside.Reset();
	AlongsideLead = INDEX_NONE;
	ArmyRegion = INDEX_NONE;
	PickedCorps.Reset();
	PickedDivisions.Reset();
	bHandOrdered = false;
	LaterOrders([this, RegionId]()
	{
		SelectRegion(RegionId);
	});
}

// ---- (end release 2)

void ACampaignPlayerController::ToggleDivision(int32 CorpsId, int32 Slot)
{
	const FTrayCard* Card = Tray.Cards.FindByPredicate([CorpsId](const FTrayCard& C) { return C.CorpsId == CorpsId; });
	if (ArmyRegion == INDEX_NONE || !Card || Slot < 0)
	{
		return;
	}
	if (!Card->bCanBreak)
	{
		if (!Card->BreakWhy.IsEmpty())
		{
			Notify(Card->BreakWhy, 6.0);
		}
		return;
	}
	TSet<int32>& Set = PickedDivisions.FindOrAdd(CorpsId);
	if (Set.Contains(Slot))
	{
		Set.Remove(Slot);
	}
	else
	{
		Set.Add(Slot);
	}
	if (Set.Num() == 0)
	{
		PickedDivisions.Remove(CorpsId);
	}
	CampaignSounds::Play(this, TEXT("click"), 0.4f);
	RefreshOrders();
}

void ACampaignPlayerController::SplitOffDivisions(int32 CorpsId)
{
	FCampaignSession* Session = GetSession();
	const TSet<int32>* Set = PickedDivisions.Find(CorpsId);
	if (!Session || !Set || Set->Num() == 0)
	{
		Notify(TEXT("Click the tiles of the divisions to split off first."), 5.0);
		return;
	}
	TArray<int32> Slots = Set->Array();
	Slots.Sort();
	TArray<FString> Parts;
	for (const int32 Slot : Slots)
	{
		Parts.Add(FString::FromInt(Slot));
	}
	FString Note, Next;
	TArray<FSortie> Sorties;
	FActExtras Extras;
	if (Session->Act(FString::Printf(TEXT("breakup:%d:%s"), CorpsId, *FString::Join(Parts, TEXT(","))), INDEX_NONE, Note, &Sorties, &Next, &Extras))
	{
		// The picks are spent; the new corps stays behind when the army moves (it is not among the corps picked to go).
		PickedDivisions.Remove(CorpsId);
		if (Extras.Made != INDEX_NONE)
		{
			PickedCorps.Remove(Extras.Made);
		}
		CampaignSounds::Play(this, TEXT("stamp"), 0.5f);
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
	}
	// (a refused split keeps the picks, so they can be changed and tried again)
	HandStaysSaid.Reset();
	RefreshOrders();
	// (The 1.5.3 review.) A corps RefreshOrders took out of the hand: its reason follows the note, as TrayTownOrder says it.
	const FString Told = HandStaysSaid.IsEmpty() ? Note : Note.IsEmpty() ? HandStaysSaid : Note + TEXT(" ") + HandStaysSaid;
	if (!Told.IsEmpty())
	{
		Notify(Told, HandStaysSaid.IsEmpty() ? 6.0 : 9.0);
	}
}

void ACampaignPlayerController::HoldAsRearguard(int32 CorpsId, bool bHold)
{
	FCampaignSession* Session = GetSession();
	if (!Session || CorpsId == INDEX_NONE)
	{
		return;
	}
	FString Note;
	if (Session->Act(FString::Printf(TEXT("rearguard:%d:%s"), CorpsId, bHold ? TEXT("on") : TEXT("off")), INDEX_NONE, Note))
	{
		CampaignSounds::Play(this, TEXT("stamp"), 0.5f);
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
	}
	if (!Note.IsEmpty())
	{
		Notify(Note, 6.0);
	}
	RefreshOrders();
}

void ACampaignPlayerController::RejoinCorps(int32 CorpsId, int32 IntoId)
{
	FCampaignSession* Session = GetSession();
	if (!Session || CorpsId == INDEX_NONE || IntoId == INDEX_NONE)
	{
		return;
	}
	FString Note;
	if (Session->Act(FString::Printf(TEXT("rejoin:%d:%d"), CorpsId, IntoId), INDEX_NONE, Note))
	{
		PickedCorps.Remove(CorpsId);
		PickedDivisions.Remove(CorpsId);
		PickedDivisions.Remove(IntoId); // (its tiles are laid out afresh: the old picks no longer point at the same divisions)
		CampaignSounds::Play(this, TEXT("stamp"), 0.5f);
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
	}
	HandStaysSaid.Reset();
	RefreshOrders();
	// (The 1.5.3 review.) A corps RefreshOrders took out of the hand: its reason follows the note, as TrayTownOrder says it.
	const FString Told = HandStaysSaid.IsEmpty() ? Note : Note.IsEmpty() ? HandStaysSaid : Note + TEXT(" ") + HandStaysSaid;
	if (!Told.IsEmpty())
	{
		Notify(Told, HandStaysSaid.IsEmpty() ? 6.0 : 9.0);
	}
}

void ACampaignPlayerController::ToggleCorps(int32 CorpsId)
{
	if (ArmyRegion == INDEX_NONE)
	{
		return;
	}
	if (const FTrayCard* Card = Tray.Cards.FindByPredicate([CorpsId](const FTrayCard& C) { return C.CorpsId == CorpsId; }))
	{
		if (!Card->Apart.IsEmpty())
		{
			Notify(Card->Apart, 7.0); // (the garrison is not slipped into the field army's hand: the code checker, 17 November)
			return;
		}
	}
	const bool bJoins = !PickedCorps.Contains(CorpsId);
	if (!bJoins)
	{
		PickedCorps.Remove(CorpsId);
	}
	else
	{
		PickedCorps.Add(CorpsId);
	}
	RefreshOrders();
	if (bJoins && HandComesOut.Contains(CorpsId))
	{
		// (The 1.5.3 patch, the playtest's find 14.) A corps of the garrison clicked in among the army in the field says
		// once, as it joins, that it comes out of the town as the order goes.
		const FString ComingOut = ComesOutAlong();
		if (!ComingOut.IsEmpty())
		{
			Notify(ComingOut, 6.0);
		}
	}
}

void ACampaignPlayerController::ToggleShip(int32 Index)
{
	if (FleetInHand == INDEX_NONE || !Tray.Ships.IsValidIndex(Index))
	{
		return;
	}
	if (!FleetStaying.Remove(Index))
	{
		FleetStaying.Add(Index);
	}
	CampaignSounds::Play(this, TEXT("click"), 0.5f);
	RefreshOrders();
}

void ACampaignPlayerController::PickGoing(int32 Mode)
{
	CampaignSounds::Play(this, TEXT("click"), 0.5f);
	if (FleetInHand != INDEX_NONE)
	{
		// ALL: every ship sails. NONE: every card is left behind, to be clicked back one by one. HALF: of each class, the
		// back half of its cards stays.
		FleetStaying.Reset();
		if (Mode != 1)
		{
			TMap<FString, int32> OfClass;
			for (const FShipCard& Card : Tray.Ships)
			{
				++OfClass.FindOrAdd(Card.Class);
			}
			TMap<FString, int32> Seen;
			for (const FShipCard& Card : Tray.Ships)
			{
				const int32 Nth = Seen.FindOrAdd(Card.Class)++;
				if (Mode == 0 || Nth >= (OfClass[Card.Class] + 1) / 2)
				{
					FleetStaying.Add(Card.Index);
				}
			}
		}
		RefreshOrders();
		return;
	}
	if (ArmyRegion != INDEX_NONE)
	{
		PickedCorps.Reset();
		if (Mode != 0)
		{
			int32 Nth = 0;
			for (const FTrayCard& Card : Tray.Cards)
			{
				if (Card.bCanOrder && !Card.bAtSchool && Card.Apart.IsEmpty() && (Mode == 1 || Nth++ % 2 == 0))
				{
					PickedCorps.AddUnique(Card.CorpsId);
				}
			}
		}
		RefreshOrders();
	}
}

int32 ACampaignPlayerController::ShipsLeftBehind(FString& OutSpec, int32& OutAll) const
{
	OutSpec.Reset();
	OutAll = 0;
	TMap<FString, int32> Stay;
	int32 Staying = 0;
	for (const FShipCard& Card : Tray.Ships)
	{
		OutAll += Card.Count;
		if (FleetStaying.Contains(Card.Index))
		{
			Stay.FindOrAdd(Card.Class) += Card.Count;
			Staying += Card.Count;
		}
	}
	TArray<FString> Parts;
	for (const TPair<FString, int32>& Each : Stay)
	{
		if (Each.Value > 0)
		{
			Parts.Add(FString::Printf(TEXT("%s.%d"), *Each.Key, Each.Value));
		}
	}
	OutSpec = FString::Join(Parts, TEXT(","));
	return Staying;
}

bool ACampaignPlayerController::SplitOffStaying(const FString& ForCard, FString* Said)
{
	FCampaignSession* Session = GetSession();
	if (!Session || FleetInHand == INDEX_NONE || FleetStaying.Num() == 0)
	{
		return true;
	}
	// (With Said, the line is handed back to be told with the caller's own: ConfirmWar's war declared, for one.)
	const auto Tell = [this, Said](const FString& Line, double Seconds)
	{
		if (Said)
		{
			*Said = Line;
		}
		else
		{
			Notify(Line, Seconds);
		}
	};
	FString Spec;
	int32 All = 0;
	const int32 Staying = ShipsLeftBehind(Spec, All);
	if (Staying <= 0)
	{
		FleetStaying.Reset();
		return true;
	}
	if (Staying >= All)
	{
		Tell(TEXT("Every ship is left behind: click the cards of the ships that are to sail, or ALL."), 6.0);
		return false;
	}
	FString Note, Next;
	TArray<FSortie> Sorties;
	FActExtras Extras;
	const bool bOk = Session->Act(FString::Printf(TEXT("fleetsplitmany:%d:%s"), FleetInHand, *Spec), INDEX_NONE, Note, &Sorties, &Next, &Extras);
	if (!bOk)
	{
		// (the pre-check's read of 24 November: a refused split keeps the picks, so he can change them and try again)
		Tell(Note.IsEmpty() ? FString(TEXT("Those ships cannot be split off now.")) : Note, 6.0);
		return false;
	}
	FleetStaying.Reset();
	if (!ForCard.IsEmpty() && Extras.Made != INDEX_NONE)
	{
		// Made for a card: taken back if the card is closed without its order (RejoinHeldBack).
		HeldBackSquadron = Extras.Made;
		HeldBackFrom = FleetInHand;
		HeldBackCard = ForCard;
	}
	ShowWar(Session->GetView(), TArray<FCorpsMove>());
	if (!Note.IsEmpty())
	{
		Tell(Note, 6.0);
	}
	return true;
}

void ACampaignPlayerController::RejoinHeldBack()
{
	const int32 Squadron = HeldBackSquadron, Into = HeldBackFrom;
	HeldBackSquadron = HeldBackFrom = INDEX_NONE;
	HeldBackCard.Reset();
	FCampaignSession* Session = GetSession();
	if (!Session || Squadron == INDEX_NONE || Into == INDEX_NONE)
	{
		return;
	}
	// The card went unanswered: the ships left behind for it join their fleet again, as they were.
	FString Note;
	if (Session->Act(FString::Printf(TEXT("fleetmerge:%d:%d"), Squadron, Into), INDEX_NONE, Note))
	{
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
		RefreshOrders();
	}
}

const FReachRegion* ACampaignPlayerController::FindReach(int32 RegionId) const
{
	return Reach.FindByPredicate([RegionId](const FReachRegion& R) { return R.Region == RegionId; });
}

void ACampaignPlayerController::RefreshOrders()
{
	THEATER_SPEED_SCOPE(RefreshOrders);
	FCampaignSession* Session = GetSession();
	bLessonsDue = true; // (Rules 84.3.3: an order of his may have done a lesson's deed; the notes are asked once it is all in)
	if (PendingEnemyReach.IsSet())
	{
		// (an enemy's reach put off by LaterOrders and not yet shown: it is shown first, as it was before the steps)
		if (Map.IsValid())
		{
			Map->ShowEnemyReach(PendingEnemyReach.GetValue());
		}
		PendingEnemyReach.Reset();
	}
	++Tray.Revision;
	Tray.bVisible = false;
	if (Map.IsValid() && ArmyRegion == INDEX_NONE)
	{
		Map->SetShowpiece(FString()); // nothing in hand: the studio's camera rests
		ShowCorps = INDEX_NONE;
	}
	Tray.Cards.Reset();
	Tray.Ships.Reset();
	Tray.bFleet = false;
	Tray.bLook = false;
	Tray.Going = Tray.GoingOf = 0; // (release 2: splitting a stack; counted again by whatever is laid out)
	Reach.Reset();
	RouteTarget = INDEX_NONE;
	PendingTarget = INDEX_NONE;
	Tray.PendingButton = FText::GetEmpty();

	if (RingedPiece.IsValid())
	{
		RingedPiece->SetSelected(false);
	}
	RingedPiece.Reset();
	RingAlongside(); // (release 2, tc.UI.GroupOrder: and the armies in hand beside it, as the hand stands now)

	if (!Session || !Map.IsValid())
	{
		return;
	}
	Map->SetRoute(FVector::ZeroVector, TArray<int32>());
	Map->ShowSeaReach(TArray<int32>(), INDEX_NONE, INDEX_NONE);

	if (ArmyRegion == INDEX_NONE)
	{
		bByRail = false;
		bBySea = false;
		Map->SetReach(Reach);
		if (FleetInHand != INDEX_NONE)
		{
			LookRegion = INDEX_NONE;
			LayOutFleet();
		}
		else if (LookRegion != INDEX_NONE)
		{
			LayOutLook();
		}
		return;
	}
	FleetInHand = INDEX_NONE; // an army in hand: the fleet is let go
	LookRegion = INDEX_NONE; // and nothing else is being looked at

	// The army in hand, as the rules see it now.
	const FCampaignView& View = Session->GetView();
	const FCampaignNation* Nation = Map->GetData().FindNation(View.Human);
	FString General;
	int32 Divisions = 0, CorpsCount = 0;
	TMap<FString, int32> Mix;
	for (const FViewCorps& Unit : View.Corps)
	{
		if (Unit.Region != ArmyRegion || Unit.Nation != View.Human)
		{
			continue;
		}
		FTrayCard Card;
		Card.CorpsId = Unit.Id;
		Card.Name = FText::FromString(Unit.Name);
		Card.Kind = FText::FromString(Unit.bInTown ? FCampaignMapData::CorpsKindLabel(Unit.Kind) + TEXT(", in the town") : FCampaignMapData::CorpsKindLabel(Unit.Kind));
		Card.Divisions = Unit.Divisions;
		Card.Strength = Unit.Strength;
		Card.Men = Unit.Men;
		Card.KindId = Unit.Elite == TEXT("heavy") ? FString(TEXT("heavy")) : Unit.Kind;
		Card.Ally = Unit.Ally;
		Card.Morale = Unit.Cohesion;
		if (Unit.Morale >= 0.0f)
		{
			Card.bMood = true;
			Card.Morale = Unit.Morale;
			Card.Rest = Unit.Rest >= 0.0f ? Unit.Rest : Unit.Cohesion;
			Card.MoraleWord = Unit.MoraleWord;
			Card.RestWord = Unit.RestWord;
			Card.Trend = Unit.Trend;
			Card.bResting = Unit.bResting;
			Card.Service = Unit.Service;
			TArray<FString> Tip;
			Tip.Add(Unit.MoodLine);
			Tip.Add(Unit.RestLine);
			if (!Unit.Kit.IsEmpty())
			{
				Tip.Add(Unit.Kit); // (release 2, pressed.ts: captured tanks in its own colours)
			}
			if (Unit.Why.Num() > 0)
			{
				Tip.Add(TEXT("What has moved its morale:"));
				Tip.Append(Unit.Why);
			}
			if (Unit.bResting)
			{
				Tip.Add(TEXT("If it neither marches nor fights this month it rests: it takes replacements faster, and its morale and rest rise."));
			}
			Card.MoodTip = FString::Join(Tip, TEXT("\n"));
		}
		Card.Parts = Unit.Parts;
		// (Release 2, breakup.ts) Its division tiles can be picked and split off, where that is on and it can be done now.
		Card.bCanBreak = Unit.bBreakKnown && Unit.BreakWhy.IsEmpty() && Unit.Divisions >= 2;
		Card.BreakWhy = Unit.BreakWhy;
		Card.RejoinId = Unit.RejoinId;
		Card.RejoinName = Unit.RejoinName;
		// (Release 2, rearguard.ts) HOLD AS REARGUARD where it can be ordered now, STAND DOWN where it holds.
		Card.bCanRear = Unit.bRearKnown && Unit.RearWhy.IsEmpty() && !Unit.bRear;
		Card.bRear = Unit.bRearKnown && Unit.bRear;
		Card.Carry = Unit.Carry; // (Version 84)
		Card.bDigging = Unit.bDigging;
		Card.Experience = Unit.Experience;
		// (The 1.5.3 patch, the playtest's find 15.) A corps of his inside a town has no moves of its own (the rules keep it
		// at none), but an order brings it out with all but one of its month: its card says the moves it will march with.
		Card.Moves = Unit.bInTown && Unit.MovesOut >= 0 ? Unit.MovesOut : Unit.Moves;
		Card.MovesMax = Unit.MovesMax;
		if (Unit.MarchTo != INDEX_NONE && Map.IsValid() && Map->GetData().Regions.IsValidIndex(Unit.MarchTo))
		{
			// (One voice after a press.) The lasting fact is each corps' own line: on its way, or set off from next month.
			Card.Marching = Unit.bMarchNext ? FString::Printf(TEXT("Marches to %s from next month"), *Map->GetData().Regions[Unit.MarchTo].Name)
				: FString::Printf(TEXT("Marching to %s, about %s"), *Map->GetData().Regions[Unit.MarchTo].Name,
				Unit.MarchMonths <= 1 ? TEXT("a month") : *FString::Printf(TEXT("%d months"), Unit.MarchMonths));
		}
		Card.bCanOrder = Unit.bCanOrder;
		Card.NoOrders = Unit.NoOrders;
		Card.bInTown = Unit.bInTown;
		Card.bPicked = PickedCorps.Contains(Unit.Id);
		Card.Nickname = FText::FromString(Unit.Nickname);
		Card.Grade = FText::FromString(Unit.Grade.IsEmpty() ? FString() : FString::Printf(TEXT("%s, %d"), *Unit.Grade, Unit.Experience));
		Card.Honours = Unit.Honours;
		SchoolButtonOnCard(Card, Unit, View); // (release 2: the battle schools)
		Tray.Cards.Add(Card);
		Divisions += Unit.Divisions;
		++CorpsCount;
		// What the army is made of, by its divisions: "4 armoured, 6 infantry".
		if (Unit.Parts.Num() > 0)
		{
			for (const FViewDivision& Part : Unit.Parts)
			{
				++Mix.FindOrAdd(Unit.Elite == TEXT("heavy") ? FString(TEXT("heavy tank")) : FCampaignMapData::CorpsKindLabel(Part.Kind));
			}
		}
		else
		{
			Mix.FindOrAdd(FCampaignMapData::CorpsKindLabel(Unit.Kind)) += Unit.Divisions;
		}
		if (General.IsEmpty() && !Unit.General.IsEmpty())
		{
			General = Unit.General;
		}
	}
	PickedCorps.RemoveAll([this](int32 Id) { return !Tray.Cards.ContainsByPredicate([Id](const FTrayCard& C) { return C.CorpsId == Id && C.bCanOrder; }); });
	if (Tray.Cards.Num() == 0)
	{
		ArmyRegion = INDEX_NONE;
		Map->SetReach(Reach);
		return;
	}
	// (The 1.5.3 patch, the playtest's find 14.) With the army in the field in hand, a corps of the town's garrison is
	// clicked in among them like any corps: the rules bring it out of the town as the order goes (since 1.5.1), and the
	// corps in the field march as they would. Only one that would have no move once out (it went in this month, it is
	// shut in, or the field outside is full) is kept apart, as any order would leave it behind: its card says why, in
	// the rules' sentence that names the town (the UI director, 17 November: no sentence of the 3D game's own). Rules
	// that do not say its moves once out keep every garrison apart, as the code checker's guard of 17 November did.
	if (Tray.Cards.ContainsByPredicate([](const FTrayCard& C) { return C.bPicked && !C.bInTown; }))
	{
		for (FTrayCard& Card : Tray.Cards)
		{
			if (Card.bInTown && !Card.bPicked && Card.bCanOrder)
			{
				const FViewCorps* Inside = View.Corps.FindByPredicate([&Card](const FViewCorps& Each) { return Each.Id == Card.CorpsId; });
				if (!Inside || Inside->MovesOut <= 0)
				{
					Card.Apart = Inside && !Inside->Garrison.IsEmpty() ? Inside->Garrison : Session->GarrisonWhy(ArmyRegion);
				}
			}
		}
	}

	// (Release 2: splitting a stack.) How many of the corps that can be given orders here go with the next one.
	Tray.GoingOf = 0;
	Tray.Going = 0;
	for (const FTrayCard& Card : Tray.Cards)
	{
		if (Card.bCanOrder && !Card.bAtSchool && Card.Apart.IsEmpty())
		{
			++Tray.GoingOf;
			Tray.Going += Card.bPicked ? 1 : 0;
		}
	}

	const FString Adjective = Nation && !Nation->Adjective.IsEmpty() ? Nation->Adjective : View.Human;
	const FString Where = Map->GetData().Regions.IsValidIndex(ArmyRegion) ? Map->GetData().Regions[ArmyRegion].Name : FString();
	Tray.bVisible = true;
	Tray.Color = Nation ? FLinearColor(Nation->Color) : FLinearColor::Gray;
	Tray.Tag = View.Human;
	Tray.Title = FText::FromString(General.IsEmpty() ? FString::Printf(TEXT("%s army"), *Adjective) : General);
	// (One voice after a press.) The army as the tray's head names it, for the rules' sentences, and the corps it has in
	// the field (the town's garrison where nobody stands outside), as an army is picked up.
	HandArmy = General.IsEmpty() ? FString::Printf(TEXT("the %s army"), *Adjective) : FString::Printf(TEXT("%s's army"), *General);
	HandArmyIds.Reset();
	{
		TArray<int32> InTown;
		for (const FViewCorps& Unit : View.Corps)
		{
			if (Unit.Region == ArmyRegion && Unit.Nation == View.Human && Unit.bCanOrder)
			{
				(Unit.bInTown ? InTown : HandArmyIds).Add(Unit.Id);
			}
		}
		if (HandArmyIds.Num() == 0)
		{
			HandArmyIds = MoveTemp(InTown);
		}
	}
	Mix.ValueSort([](int32 A, int32 B) { return A > B; });
	TArray<FString> Made;
	for (const TPair<FString, int32>& Kind : Mix)
	{
		Made.Add(FString::Printf(TEXT("%d %s"), Kind.Value, *Kind.Key));
	}
	Tray.Subtitle = FText::FromString(FString::Printf(TEXT("%s army at %s  ·  %d corps  ·  %s division%s"),
		*Adjective, *Where, CorpsCount, Made.Num() > 0 ? *FString::Join(Made, TEXT(", ")) : *FString::FromInt(Divisions), Divisions == 1 ? TEXT("") : TEXT("s")));

	// The standing order they are under, if they all share one.
	Tray.Posture.Reset();
	bool bFirst = true;
	for (const FViewCorps& Unit : View.Corps)
	{
		if (PickedCorps.Contains(Unit.Id))
		{
			Tray.Posture = bFirst ? Unit.Posture : (Tray.Posture == Unit.Posture ? Tray.Posture : FString());
			bFirst = false;
		}
	}
	Tray.bByRail = bByRail;
	Tray.bBySea = bBySea;
	// Whether the picked corps keep their veterans together and take no drafts (all of them, or it is not lit).
	Tray.bLean = PickedCorps.Num() > 0;
	for (const FViewCorps& Unit : View.Corps)
	{
		if (PickedCorps.Contains(Unit.Id) && !Unit.bLean)
		{
			Tray.bLean = false;
		}
	}
	// Allied corps standing beside the army that could be asked to march with it.
	Tray.JoinButton = FText::GetEmpty();
	Tray.PatrolButton = FText::GetEmpty(); // (release 2, spychecks.ts: only on an army looked at)
	// (Release 2, radiosilence.ts 'Radio silence'; Brian 23 December 2026 "keep going") The army in hand off the air, or back on.
	Tray.QuietButton = FText::GetEmpty();
	Tray.QuietTip = FText::GetEmpty();
	Tray.QuietAction.Reset();
	Tray.bQuietCan = false;
	if (const FQuietPlace* QuietHere = View.bRadioSilence ? View.QuietAt.Find(ArmyRegion) : nullptr)
	{
		Tray.QuietButton = FText::FromString(QuietHere->Label);
		Tray.QuietTip = FText::FromString(QuietHere->Tip);
		Tray.QuietAction = QuietHere->Action;
		Tray.bQuietCan = QuietHere->bCan;
	}
	if (const FString* Could = View.Joins.Find(ArmyRegion))
	{
		Tray.JoinButton = FText::FromString(FString::Printf(TEXT("ASK %s CORPS TO JOIN"), *Could->ToUpper()));
	}
	// The town's orders for the army in hand, on its own tray (Brian, 18 November 2026): storm the town it stands
	// round, go into the town of the province it stands in, or come out of it. They are the province's own orders,
	// offered by the rules; a storm still opens its card first (ruling 182).
	Tray.StormButton = Tray.StormTip = Tray.GarrisonButton = Tray.GarrisonTip = Tray.FieldButton = FText::GetEmpty();
	Tray.StormTown.Reset();
	Tray.bStormFavoured = false;
	Tray.GarrisonActions.Reset();
	Tray.FieldActions.Reset();
	if (ArmyRegion != INDEX_NONE && PickedCorps.Num() > 0 && View.bHumanUp)
	{
		FString Town;
		for (const FProvinceOption& Option : Session->Province(ArmyRegion).Options)
		{
			if (!Option.bEnabled)
			{
				continue;
			}
			if (Option.Action == TEXT("work:storm"))
			{
				Tray.StormButton = FText::FromString(Option.Label.ToUpper()); // ("Storm Panama City")
				Tray.StormTown = Option.Label;
				Tray.StormTip = FText::FromString(Option.Detail + TEXT(" Its card shows the odds first, and KEEP UP THE SIEGE leaves it be."));
			}
			else if (Option.Action.StartsWith(TEXT("work:garrison:")) && PickedCorps.Contains(FCString::Atoi(*Option.Action.Mid(14))))
			{
				Tray.GarrisonActions.Add(Option.Action);
				FString Who;
				Option.Label.Split(TEXT(": into "), &Who, &Town); // ("First Army: into New York")
			}
			else if (Option.Action.StartsWith(TEXT("work:field:")) && PickedCorps.Contains(FCString::Atoi(*Option.Action.Mid(11))))
			{
				Tray.FieldActions.Add(Option.Action);
			}
		}
		if (!Tray.StormButton.IsEmpty())
		{
			// (The UI director, 18 November 2026: one lit button on a card, and the light is the staff's pointer. STORM
			// is lit only while the staff's forecast favours the assault. The forecast is read off a copy of the
			// campaign, so it is asked once for a hand, a place and a month.)
			FString Key = FString::Printf(TEXT("%d:%d:"), View.Turn, ArmyRegion);
			for (const int32 Id : PickedCorps)
			{
				Key += FString::Printf(TEXT("%d,"), Id);
			}
			if (Key != StormFavourKey)
			{
				StormFavourKey = Key;
				const FAttackPreview Storm = Session->PreviewStorm(ArmyRegion);
				bStormFavourKept = Storm.bValid && Storm.Refused.IsEmpty() && Storm.Favours == TEXT("storm");
			}
			Tray.bStormFavoured = bStormFavourKept;
		}
		if (Tray.GarrisonActions.Num() > 0)
		{
			Tray.GarrisonButton = FText::FromString(Town.IsEmpty() ? FString(TEXT("GARRISON THE TOWN")) : TEXT("GARRISON ") + Town.ToUpper());
			Tray.GarrisonTip = FText::FromString(TEXT("The corps in hand go into the town and hold its walls. A town with troops inside does not fall to an army that only marches in: it must be besieged or stormed. Inside, they neither march nor attack until they TAKE THE FIELD again."));
		}
		if (Tray.FieldActions.Num() > 0)
		{
			Tray.FieldButton = FText::FromString(TEXT("TAKE THE FIELD"));
		}
	}
	// (Version 64) Two corps of the army worn thin, which could be folded into one.
	Tray.FoldButton = FText::GetEmpty();
	if (const FString* Worn = View.Folds.Find(ArmyRegion))
	{
		Tray.FoldButton = FText::FromString(TEXT("FOLD WORN CORPS"));
		Tray.FoldTip = FText::FromString(IsBuildDoorStyle() // (release 2: one set of words, the one BUILD door's)
			? FString::Printf(TEXT("%s are worn thin. The men of both can fill one corps, under the better of the two generals; the corps that is emptied goes home as a cadre, to be raised again from BUILD at half the price of a new corps. Nothing is done until you have seen what it makes of them."), **Worn)
			: FString::Printf(TEXT("%s are worn thin. The men of both can fill one corps, under the better of the two generals; the corps that is emptied goes home as a cadre, to be raised again from the arsenal at half the price of a new corps. Nothing is done until you have seen what it makes of them."), **Worn));
	}
	// The model of one of its corps stands beside the cards: the one last pointed at, or the first.
	{
		const bool bStill = Tray.Cards.ContainsByPredicate([this](const FTrayCard& Card) { return Card.CorpsId == ShowCorps; });
		const int32 Wanted = bStill ? ShowCorps : (Tray.Cards.Num() > 0 ? Tray.Cards[0].CorpsId : INDEX_NONE);
		ShowCorps = INDEX_NONE; // so that it is set afresh
		ShowCorpsModel(Wanted);
	}

	TArray<int32> Danger, Road;
	TMap<int32, int32> Far;
	bHandSpent = false;
	HandComesOut.Reset();
	HandStays.Reset();
	bHandStands = ArmyRegion != INDEX_NONE && Session && Session->Stands(ArmyRegion) == TEXT("all");
	bHandHolds = ArmyRegion != INDEX_NONE && Session && Session->Holds(ArmyRegion) == TEXT("all"); // (release 2, tc.UI.HoldOrder)
	KeptPlanRegion = -2; // (whatever was planned was planned for another hand)
	if (bBySea)
	{
		TArray<int32> Ports, Beaches;
		Session->SeaReach(PickedCorps, Ports, Beaches);
		for (int32 RegionId : Ports)
		{
			FReachRegion Entry;
			Entry.Region = RegionId;
			Entry.Previous = ArmyRegion;
			Reach.Add(Entry);
		}
		for (int32 RegionId : Beaches)
		{
			FReachRegion Entry;
			Entry.Region = RegionId;
			Entry.Previous = ArmyRegion;
			Entry.bAttack = true; // a landing
			Reach.Add(Entry);
		}
	}
	else if (bByRail)
	{
		for (int32 RegionId : Session->RailReach(PickedCorps))
		{
			FReachRegion Entry;
			Entry.Region = RegionId;
			Entry.Previous = ArmyRegion;
			Reach.Add(Entry);
		}
	}
	else
	{
		Reach = Session->Reach(PickedCorps, &Danger, &Far, &Road, &bHandSpent, &HandComesOut, &HandStays);
	}
	// (The 1.5.3 review; the playtest's find 14.) Beside the army in the field, a corps of the town's garrison that no
	// order would bring out with a move would be left behind without a word: the rules bring the garrison in hand out
	// all or none (two inside with room outside for one), and one that went in this month has no move once out. Beside
	// older corps of the garrison that come out, such a one would be taken out of the town onto a march kept for next
	// month (LeftInside). It is taken out of the hand, the last picked first, the hand is looked at again without it,
	// and the rules' reason is said once, by the first look.
	if (const int32 Stays = LeftInside(); Stays != INDEX_NONE)
	{
		FString StaysWhy = HandStays;
		if (StaysWhy.IsEmpty())
		{
			const FViewCorps* Inside = View.Corps.FindByPredicate([Stays](const FViewCorps& Each) { return Each.Id == Stays; });
			StaysWhy = Inside ? Inside->Garrison : FString();
		}
		PickedCorps.Remove(Stays);
		++HandStaysDepth;
		RefreshOrders();
		--HandStaysDepth;
		if (HandStaysDepth == 0 && !StaysWhy.IsEmpty())
		{
			HandStaysSaid = StaysWhy; // (for an order of the town's that says its own note after: TrayTownOrder)
			Notify(StaysWhy, 8.0);
		}
		return;
	}
	EnemyReach = TSet<int32>(Danger);
	FarMonths = MoveTemp(Far);
	StandingRoad = MoveTemp(Road);
	Map->SetReach(Reach, bByRail || bBySea, bOrdersInSteps); // (in steps, the enemy's old reach stands until its own step below)
	// (Rulings 110, 112, 118; the art director's railway brief.) The second reach, with no switch to press: where a
	// train would take the army this month beyond its march, shown as light on the railway itself.
	RailBeyond.Reset();
	Tray.bRailCan = false;
	Tray.RailStrong.Reset();
	Tray.RailLine.Reset();
	if (!bBySea && !bByRail && Session && PickedCorps.Num() > 0 && ArmyRegion != INDEX_NONE)
	{
		TArray<int32> Walked;
		for (const FReachRegion& Step : Reach)
		{
			if (!Step.bAttack && !Step.IsWar())
			{
				Walked.Add(Step.Region);
			}
		}
		FRailShow Trains = Session->RailShow(PickedCorps, Walked, HandArmy, HandArmyIds);
		Trains.Light.From = ArmyRegion;
		RailBeyond = TSet<int32>(Trains.Light.Tint);
		Tray.bRailCan = Trains.bCan;
		Tray.RailStrong = Trains.Strong;
		Tray.RailLine = Trains.Line;
		Map->SetRailLight(Trains.Light);
	}
	// (how far the enemy could strike next month: only for an army that marches)
	if (bOrdersInSteps)
	{
		// (Speed, b414 mark 2: after an order's answer, a frame of its own. See LaterOrders.)
		PendingEnemyReach = Danger;
		Later([this]()
		{
			if (PendingEnemyReach.IsSet() && Map.IsValid())
			{
				Map->ShowEnemyReach(PendingEnemyReach.GetValue());
			}
			PendingEnemyReach.Reset();
		});
	}
	else
	{
		Map->ShowEnemyReach(Danger);
	}
	RingedPiece = Map->FindPiece(ArmyRegion, View.Human);
	if (RingedPiece.IsValid())
	{
		RingedPiece->SetSelected(true);
	}
	RingAlongside(); // (release 2, tc.UI.GroupOrder: the rings of the armies in hand beside it, on the pieces as they stand now)
	// (an army on a standing march shows the road still ahead of it while it is in hand: drawn from its flag, so
	// once the flag is known)
	RouteTarget = -2;
	ShowRouteTo(INDEX_NONE);
	SetPending(INDEX_NONE); // sets the line that says what to do next
	--Tray.Revision; // already counted above
}

void ACampaignPlayerController::ShowRouteTo(int32 RegionId)
{
	THEATER_SPEED_SCOPE(ShowRouteTo);
	if (RegionId == RouteTarget || !Map.IsValid())
	{
		return;
	}
	RouteTarget = RegionId;
	// (the railway brief, section 8: the route a train would take to the province under the pointer turns white)
	Map->SetRailRoute(RailBeyond.Contains(RegionId) ? RegionId : INDEX_NONE);
	// (Ruling 132(a): one route under the pointer, the one the right-click will take. Where a train reaches the
	// place this month that is the lit rail route alone; the kept march's dashed road is for ground no train
	// reaches, and for an army that cannot ride this month.)
	if (bByRail || RailBeyond.Contains(RegionId))
	{
		Map->SetRoute(FVector::ZeroVector, TArray<int32>());
		return;
	}
	TArray<int32> Road;
	// Follow the way back from the region pointed at to where the army stands.
	for (const FReachRegion* Step = FindReach(RegionId); Step && Road.Num() < 32; Step = FindReach(Step->Previous))
	{
		Road.Insert(Step->Region, 0);
		if (Step->Previous == ArmyRegion)
		{
			break;
		}
	}
	bool bKeptRoad = false;
	if (Road.Num() == 0 && !bBySea)
	{
		// (Ruling 87.) Friendly ground out of this month's reach, and any friendly ground for an army with no moves
		// left: the road the kept march would take, from the flag to the place.
		if (RegionId != INDEX_NONE && RegionId != ArmyRegion && FarMonths.Contains(RegionId))
		{
			const FMarchPlan& KeptWay = PlanFor(RegionId);
			if (KeptWay.bOk && !KeptWay.bNow)
			{
				Road = KeptWay.Road;
			}
		}
		if (Road.Num() == 0)
		{
			Road = StandingRoad; // (nothing in reach is pointed at: the road of its standing march, if it has one)
		}
		bKeptRoad = Road.Num() > 0;
	}
	const FVector From = RingedPiece.IsValid() ? RingedPiece->GetRestLocation() : FVector::ZeroVector;
	const FReachRegion* Ends = FindReach(RegionId);
	Map->SetRoute(From, RingedPiece.IsValid() ? Road : TArray<int32>(), bKeptRoad ? 3 : Ends && Ends->IsWar() ? 2 : Ends && Ends->bAttack ? 1 : 0);
}

bool ACampaignPlayerController::OpenApproach(int32 RegionId, bool bSayNone)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || ArmyRegion == INDEX_NONE || PickedCorps.Num() == 0)
	{
		return false;
	}
	const FApproachPlan Plan = Session->PlanApproach(PickedCorps, RegionId);
	if (!Plan.bOk)
	{
		if (bSayNone && !Plan.None.IsEmpty())
		{
			Notify(Plan.None, 11.0); // (nothing beside the enemy can be reached this month: the rules say so and name the nearest)
			return true;
		}
		return false;
	}
	const FCampaignView& View = Session->GetView();
	WarPrompt = FWarPrompt();
	WarPrompt.bVisible = true;
	WarPrompt.bApproach = true;
	WarPrompt.ApproachTo = RegionId;
	WarPrompt.Region = RegionId;
	WarPrompt.Ways = Plan.Rows;
	WarPrompt.Way = 0;
	// (whose army is marched on: its flag heads the card)
	if (const FViewCorps* Foe = View.Corps.FindByPredicate([&](const FViewCorps& Each) { return Each.Region == RegionId && Each.Nation != View.Human && !Each.bInTown; }))
	{
		WarPrompt.Tag = Foe->Nation;
	}
	WarPrompt.Name = Plan.Name;
	if (!Plan.Foe.IsEmpty())
	{
		WarPrompt.Tag = Plan.Foe;
	}
	// (Rules 84.5; the UI director's sheet 34.) The card in the landing card's parts: the kicker and the date, the title,
	// the two sides with THE ROAD between them, and the fixed foot, CALL IT OFF and MARCH UP. Its words are the sheet's.
	WarPrompt.Title = FText::FromString(FString::Printf(TEXT("Marching on %s"), *Plan.Name));
	WarPrompt.Kicker = FString::Printf(TEXT("MARCH UP AND ATTACK  \u00B7  %s"), *View.Date.ToUpper());
	WarPrompt.OursTag = View.Human;
	// (One voice after a press: who is named.) The whole army in hand as the tray's head names it, part of it as "2 corps
	// of the American army", and one corps alone by its name without the bracket.
	if (PickedCorps.Num() == 1)
	{
		const FViewCorps* Alone = View.Corps.FindByPredicate([this](const FViewCorps& Each) { return Each.Id == PickedCorps[0]; });
		FString Called = Alone ? Alone->Name : HandArmy;
		int32 Open = INDEX_NONE;
		if (Called.EndsWith(TEXT(")")) && Called.FindLastChar(TEXT('('), Open) && Called.Mid(Open).Contains(TEXT("Division")))
		{
			Called = Called.Left(Open).TrimEnd();
		}
		WarPrompt.OursName = Called;
	}
	else if (PickedCorps.Num() == HandArmyIds.Num() && !PickedCorps.ContainsByPredicate([this](int32 Id) { return !HandArmyIds.Contains(Id); }))
	{
		WarPrompt.OursName = HandArmy;
	}
	else
	{
		WarPrompt.OursName = FString::Printf(TEXT("%d corps of %s"), PickedCorps.Num(), *HandArmy);
	}
	if (!WarPrompt.OursName.IsEmpty())
	{
		WarPrompt.OursName[0] = FChar::ToUpper(WarPrompt.OursName[0]);
	}
	WarPrompt.OursLine = Plan.Ours;
	WarPrompt.FoeName = Plan.FoeName;
	WarPrompt.FoeLine = Plan.FoeLine;
	WarPrompt.From = Plan.From;
	WarPrompt.WaysHead = FText::FromString(TEXT("THE APPROACH"));
	WarPrompt.WaysNote = FText::FromString(Plan.Rows.Num() > 1 ? TEXT("press a row to go another way") : TEXT("the only one in reach this month"));
	WarPrompt.Confirm = FText::FromString(TEXT("MARCH UP"));
	WarPrompt.Cancel = FText::FromString(TEXT("CALL IT OFF"));
	WarPromptSince = FPlatformTime::Seconds();
	DressApproach();
	AdviserSaw(1);
	CampaignSounds::Play(this, TEXT("click"), 0.5f);
	return true;
}

void ACampaignPlayerController::DressApproach()
{
	if (!WarPrompt.bApproach || !WarPrompt.Ways.IsValidIndex(WarPrompt.Way) || !Map.IsValid())
	{
		return;
	}
	const FApproachRow& Way = WarPrompt.Ways[WarPrompt.Way];
	// (Rules 84.5; sheet 34, the words passed at 16:23 UTC.) The headline is what he gets on arrival, bright where he can
	// attack this month and amber where the attack waits; under it the staff's pick and what Enter does.
	const FString Army = WarPrompt.OursName.IsEmpty() ? FString(TEXT("The army")) : WarPrompt.OursName;
	const FString ArmyMid = Army.StartsWith(TEXT("The "), ESearchCase::CaseSensitive) ? TEXT("the") + Army.Mid(3) : Army; // (inside a sentence)
	WarPrompt.Road = FString::Printf(TEXT("from %s to %s, beside the enemy"), *WarPrompt.From, *Way.Name);
	WarPrompt.Headline = FText::FromString(Way.Arrive);
	WarPrompt.bHeadAmber = !Way.bAttack;
	FString Under;
	if (Way.bAttack)
	{
		Under = WarPrompt.Way == 0 ? FString::Printf(TEXT("The staff takes you by %s, the ground beside the enemy that is reached soonest. "), *Way.Name) : FString();
		Under += FString::Printf(TEXT("When %s arrives the attack card opens, with the odds in front of you."), *ArmyMid);
	}
	else
	{
		Under = FString::Printf(TEXT("The march alone is carried out. %s ends the month at %s, beside the enemy."), *Army, *Way.Name);
	}
	WarPrompt.Under = FText::FromString(Under);
	WarPrompt.Body = FText::GetEmpty();
	WarPrompt.Last = FText::GetEmpty();
	// The road is drawn: to the approach, and on to the enemy.
	TArray<int32> Road = Way.Road;
	Road.Add(WarPrompt.ApproachTo);
	const FVector From = RingedPiece.IsValid() ? RingedPiece->GetRestLocation() : FVector::ZeroVector;
	Map->SetRailRoute(INDEX_NONE);
	Map->SetRoute(From, RingedPiece.IsValid() ? Road : TArray<int32>(), 1);
	RouteTarget = -3; // (whatever the pointer rests on next is drawn afresh)
	Map->SetHoveredRegion(Way.Region);
}

void ACampaignPlayerController::PickApproach(int32 Index)
{
	if (WarPrompt.bVisible && WarPrompt.bApproach && WarPrompt.Ways.IsValidIndex(Index) && Index != WarPrompt.Way)
	{
		WarPrompt.Way = Index;
		DressApproach();
		CampaignSounds::Play(this, TEXT("click"), 0.5f);
	}
}

void ACampaignPlayerController::CarryOutApproach(const FWarPrompt& Asked)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || !Asked.Ways.IsValidIndex(Asked.Way) || ArmyRegion == INDEX_NONE)
	{
		return;
	}
	const FApproachRow Way = Asked.Ways[Asked.Way];
	const int32 Enemy = Asked.ApproachTo;
	RouteTarget = -3;
	// (The code checker, 17 November.) Only the corps that can reach that province this month are sent by its row: the
	// rest of the hand stays where it is, and is given no march to a later month.
	if (Way.Going.Num() > 0)
	{
		PickedCorps.RemoveAll([&Way](int32 Id) { return !Way.Going.Contains(Id); });
		if (PickedCorps.Num() == 0)
		{
			PickedCorps = Way.Going;
		}
	}
	TMap<int32, int32> StoodAt;
	for (const FViewCorps& Unit : Session->GetView().Corps)
	{
		if (PickedCorps.Contains(Unit.Id))
		{
			StoodAt.Add(Unit.Id, Unit.Region);
		}
	}
	// (the army as the tray named it when the order was given: the paper names it the same way if it stops short)
	const FString ArmyWas = HandArmy;
	const TArray<int32> ArmyIdsWas = HandArmyIds;
	// The march, as a right-click on the approach would give it (the same order, the same words where it says any).
	RefreshOrders();
	OrderTo(Way.Region);
	if (FaceOff.bVisible || WarPrompt.bVisible)
	{
		return; // (it has a question of its own to ask first)
	}
	{
		// Where the corps set off and none of them got there, the paper says where the army stops, naming it as the rest
		// of "One voice after a press" does (the UI director, 17 November). Where none set off the order has already said
		// why, and where the march goes on by itself next month the kept march's own sentence has said so.
		FString StoppedAt;
		bool bArrived = false, bKept = false;
		TArray<const FViewCorps*> Went;
		for (const FViewCorps& Unit : Session->GetView().Corps)
		{
			const int32* From = StoodAt.Find(Unit.Id);
			if (!From || Unit.Region == *From)
			{
				continue;
			}
			Went.Add(&Unit);
			bArrived = bArrived || Unit.Region == Way.Region;
			bKept = bKept || Unit.MarchTo != INDEX_NONE;
			if (StoppedAt.IsEmpty() && Map->GetData().Regions.IsValidIndex(Unit.Region))
			{
				StoppedAt = Map->GetData().Regions[Unit.Region].Name;
			}
		}
		if (!bArrived)
		{
			if (Went.Num() > 0 && !bKept && !StoppedAt.IsEmpty())
			{
				// Whole army "The American army"; part "2 corps of the American army"; one corps by its name, without the bracket.
				FString Who;
				if (Went.Num() == 1)
				{
					Who = Went[0]->Name;
					int32 Open = INDEX_NONE;
					if (Who.EndsWith(TEXT(")")) && Who.FindLastChar(TEXT('('), Open) && Who.Mid(Open).Contains(TEXT("Division")))
					{
						Who = Who.Left(Open).TrimEnd();
					}
				}
				else if (Went.Num() == ArmyIdsWas.Num() && !Went.ContainsByPredicate([&ArmyIdsWas](const FViewCorps* Each) { return !ArmyIdsWas.Contains(Each->Id); }))
				{
					Who = ArmyWas;
				}
				else
				{
					Who = FString::Printf(TEXT("%d corps of %s"), Went.Num(), *ArmyWas);
				}
				if (!Who.IsEmpty())
				{
					Who[0] = FChar::ToUpper(Who[0]);
					Notify(FString::Printf(TEXT("%s stops at %s this month, short of %s."), *Who, *StoppedAt, *Way.Name), 9.0);
				}
			}
			return;
		}
	}
	if (ArmyRegion != Way.Region)
	{
		return;
	}
	const FReachRegion* There = FindReach(Enemy);
	if (There && There->bAttack)
	{
		OpenFaceOff(Enemy, true); // (the plan he was shown: with a move left the attack card opens on arrival)
		if (FaceOff.bVisible)
		{
			return;
		}
	}
	// (Rules 84.5; sheet 34.) The march alone was carried out: what the paper says after Enter on the amber card.
	Notify(FString::Printf(TEXT("%s has marched to %s. No move is left this month: right-click the army round %s next month to plan the attack."),
		Asked.OursName.IsEmpty() ? TEXT("The army") : *Asked.OursName, *Way.Name, *Asked.Name), 9.0);
}

bool ACampaignPlayerController::ComesOut() const
{
	return ArmyRegion != INDEX_NONE && PickedCorps.Num() > 0 && !bBySea && !bByRail && Reach.Num() > 0
		&& Tray.FieldActions.Num() >= PickedCorps.Num() && !GarrisonSays().IsEmpty();
}

bool ACampaignPlayerController::ComesOutTo(int32 RegionId) const
{
	return RegionId != INDEX_NONE && RegionId != ArmyRegion && FindReach(RegionId) != nullptr && ComesOut();
}

FString ACampaignPlayerController::ComesOutAlong() const
{
	// (The 1.5.3 patch, the playtest's find 14. The rules bring a garrison in hand out of its town inside the order's own
	// call, beside a field army too: comeOut in campaign-bridge.ts. Their reach names those that come out with a move.)
	FCampaignSession* Session = GetSession();
	if (!Session || ArmyRegion == INDEX_NONE || bBySea || bByRail || HandComesOut.Num() == 0)
	{
		return FString();
	}
	const FCampaignView& View = Session->GetView();
	bool bInField = false;
	TArray<FString> Names;
	for (const int32 Id : PickedCorps)
	{
		const FViewCorps* Unit = View.Corps.FindByPredicate([Id](const FViewCorps& Each) { return Each.Id == Id; });
		if (!Unit)
		{
			continue;
		}
		if (!Unit->bInTown)
		{
			bInField = true;
		}
		else if (HandComesOut.Contains(Id))
		{
			Names.Add(Unit->Name);
		}
	}
	if (!bInField || Names.Num() == 0)
	{
		return FString(); // (a hand that is all garrison has its own sentence: GarrisonSays and ComesOut)
	}
	const bool bOne = Names.Num() == 1;
	FString Who = Names.Pop();
	if (!bOne)
	{
		Who = FString::Join(Names, TEXT(", ")) + TEXT(" and ") + Who;
	}
	return FString::Printf(TEXT("%s %s inside the town, and %s out of it as the order goes."), *Who, bOne ? TEXT("is") : TEXT("are"), bOne ? TEXT("comes") : TEXT("come"));
}

bool ACampaignPlayerController::GarrisonWaits() const
{
	FCampaignSession* Session = GetSession();
	if (!Session || ArmyRegion == INDEX_NONE || PickedCorps.Num() == 0 || Tray.FieldActions.Num() < PickedCorps.Num())
	{
		return false;
	}
	const FCampaignView& View = Session->GetView();
	for (const int32 Id : PickedCorps)
	{
		const FViewCorps* Unit = View.Corps.FindByPredicate([Id](const FViewCorps& Each) { return Each.Id == Id; });
		if (!Unit || !Unit->bInTown || Unit->MovesOut != 0)
		{
			return false;
		}
	}
	return true;
}

FApproachPlan ACampaignPlayerController::GarrisonApproach(int32 RegionId) const
{
	// (The 1.5.3 review; the playtest's find 16. The rules plan the march up with the garrison in hand as if out of its
	// town: approach is a look in campaign-bridge.ts, and the march it gives brings the garrison out as it goes.)
	FCampaignSession* Session = GetSession();
	if (!Session || RegionId == INDEX_NONE || RegionId == ArmyRegion || bHandSpent || FindReach(RegionId) != nullptr || !ComesOut())
	{
		return FApproachPlan();
	}
	return Session->PlanApproach(PickedCorps, RegionId);
}

FString ACampaignPlayerController::GarrisonAboard() const
{
	// (The 1.5.3 review; the playtest's find 17. The rules answer a garrison before they ask about the place it is sent
	// to, so its own province is asked: "A garrison does not take ship. Out of the town, it can embark next month.", or
	// that its province has no port, that its harbour is wrecked and for how long, that no ship leaves a siege, or that
	// there is no shipping.)
	FCampaignSession* Session = GetSession();
	if (!Session || ArmyRegion == INDEX_NONE)
	{
		return FString();
	}
	const FCampaignView& View = Session->GetView();
	TArray<int32> InTown;
	for (const int32 Id : PickedCorps)
	{
		const FViewCorps* Unit = View.Corps.FindByPredicate([Id](const FViewCorps& Each) { return Each.Id == Id; });
		if (Unit && Unit->bInTown)
		{
			InTown.Add(Id);
		}
	}
	return InTown.Num() > 0 ? Session->WhyNotBySea(InTown, ArmyRegion) : FString();
}

FString ACampaignPlayerController::GarrisonByRail(int32 RegionId) const
{
	// (The 1.5.3 review. The rules judge the hand as a whole: TAKE THE FIELD only where every corps of it would ride once
	// out, or the reason of one that would not, or its province's own railway: railTip in campaign-bridge.ts.)
	FCampaignSession* Session = GetSession();
	if (!Session || ArmyRegion == INDEX_NONE || RegionId == INDEX_NONE || PickedCorps.Num() == 0)
	{
		return FString();
	}
	return Session->RailTip(PickedCorps, RegionId).No;
}

FString ACampaignPlayerController::StaysAshore() const
{
	FCampaignSession* Session = GetSession();
	if (!Session || ArmyRegion == INDEX_NONE)
	{
		return FString();
	}
	const FCampaignView& View = Session->GetView();
	bool bInField = false;
	TArray<FString> Names;
	for (const int32 Id : PickedCorps)
	{
		const FViewCorps* Unit = View.Corps.FindByPredicate([Id](const FViewCorps& Each) { return Each.Id == Id; });
		if (!Unit)
		{
			continue;
		}
		if (!Unit->bInTown)
		{
			bInField = true;
		}
		else
		{
			Names.Add(Unit->Name);
		}
	}
	if (!bInField || Names.Num() == 0)
	{
		return FString(); // (a hand that is all garrison is told by GarrisonAboard alone)
	}
	const bool bOne = Names.Num() == 1;
	FString Who = Names.Pop();
	if (!bOne)
	{
		Who = FString::Join(Names, TEXT(", ")) + TEXT(" and ") + Who;
	}
	const FString Why = GarrisonAboard();
	return FString::Printf(TEXT("%s %s in the town."), *Who, bOne ? TEXT("stays") : TEXT("stay")) + (Why.IsEmpty() ? FString() : TEXT(" ") + Why);
}

int32 ACampaignPlayerController::LeftInside() const
{
	FCampaignSession* Session = GetSession();
	if (!Session || ArmyRegion == INDEX_NONE || bBySea || bByRail || PickedCorps.Num() < 2)
	{
		return INDEX_NONE;
	}
	const FCampaignView& View = Session->GetView();
	if (!View.bHumanUp)
	{
		return INDEX_NONE;
	}
	bool bInField = false;
	int32 Last = INDEX_NONE;
	for (const int32 Id : PickedCorps)
	{
		const FViewCorps* Unit = View.Corps.FindByPredicate([Id](const FViewCorps& Each) { return Each.Id == Id; });
		if (!Unit)
		{
			continue;
		}
		if (!Unit->bInTown)
		{
			bInField = true;
		}
		else if (Unit->MovesOut != INDEX_NONE && !HandComesOut.Contains(Id))
		{
			Last = Id; // (rules that do not say a garrison's moves once out do not say who comes out either: the hand stays as it was)
		}
	}
	// (The 1.5.3 review.) Or beside corps of the garrison that do come out with a move, in a hand that is all garrison (an
	// older corps and one that went in this month, as GARRISON <TOWN> leaves a hand that held both): the order would take
	// the one that went in this month out of the town onto a march kept for next month, and leave the town empty.
	return (bInField || HandComesOut.Num() > 0) ? Last : INDEX_NONE;
}

FString ACampaignPlayerController::GarrisonWhere() const
{
	// (The design director, 17 November: no hint sends him to a press that does nothing. The sortie and the order to
	// take the field stand under ORDERS on the province's card, and a right-click on the garrison's own town, or on
	// the army round it, opens that card there.)
	return TEXT(" Right-click the town to open its orders.");
}

FString ACampaignPlayerController::GarrisonSays() const
{
	// (The rules builder, 17 November: corps in a town neither march nor attack until they take the field; a garrison
	// shut in attacks by sortie. The code checker: a garrison in hand was being promised marches it would never make.
	// The sentence is the rules' own (whyNotOrderGarrison, rules 84.2.4); the same words stand here for a save or a
	// bundle that has none.)
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || ArmyRegion == INDEX_NONE || PickedCorps.Num() == 0)
	{
		return FString();
	}
	const FCampaignView& View = Session->GetView();
	FString First;
	for (const int32 Id : PickedCorps)
	{
		const FViewCorps* Unit = View.Corps.FindByPredicate([Id](const FViewCorps& Each) { return Each.Id == Id; });
		if (!Unit || !Unit->bInTown)
		{
			return FString();
		}
		if (First.IsEmpty())
		{
			First = Unit->Name;
		}
	}
	{
		// (The 1.5.3 review: the sentence of the corps in hand, not of the whole town. One that went in this month beside an
		// older garrison is told when it can march, as its own card tells it.)
		const FString Rules = Session->GarrisonWhy(ArmyRegion, PickedCorps);
		if (!Rules.IsEmpty())
		{
			return Rules;
		}
	}
	auto AtWarWith = [&View](const FString& Tag)
	{
		for (int32 Index = 0; Index + 1 < View.Wars.Num(); Index += 2)
		{
			if ((View.Wars[Index] == View.Human && View.Wars[Index + 1] == Tag) || (View.Wars[Index + 1] == View.Human && View.Wars[Index] == Tag))
			{
				return true;
			}
		}
		return false;
	};
	const int32 Here = ArmyRegion;
	const bool bShutIn = View.Corps.ContainsByPredicate([&](const FViewCorps& Each) { return Each.Region == Here && !Each.bInTown && Each.Nation != View.Human && AtWarWith(Each.Nation); });
	const FTownInfo* Town = Map->TownOf(ArmyRegion);
	const FString Place = Town && !Town->Name.IsEmpty() ? Town->Name : (Map->GetData().Regions.IsValidIndex(ArmyRegion) ? Map->GetData().Regions[ArmyRegion].Name : FString(TEXT("the town")));
	const bool bOne = PickedCorps.Num() == 1 && !First.IsEmpty();
	const FString Who = bOne ? First + TEXT(" is") : FString(TEXT("They are"));
	return bShutIn
		? FString::Printf(TEXT("%s the garrison of %s, shut in by the army round it. Order a sortie against that army."), *Who, *Place)
		: FString::Printf(TEXT("%s the garrison of %s. Order %s to take the field first."), *Who, *Place, bOne ? TEXT("it") : TEXT("them"));
}

FString ACampaignPlayerController::WhyNoAttackOn(int32 RegionId) const
{
	const FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || ArmyRegion == INDEX_NONE || !Map->GetData().Regions.IsValidIndex(RegionId) || !Map->GetData().Regions.IsValidIndex(ArmyRegion))
	{
		return FString();
	}
	const FCampaignView& View = Session->GetView();
	auto AtWarWith = [&View](const FString& Tag)
	{
		for (int32 Index = 0; Index + 1 < View.Wars.Num(); Index += 2)
		{
			if ((View.Wars[Index] == View.Human && View.Wars[Index + 1] == Tag) || (View.Wars[Index + 1] == View.Human && View.Wars[Index] == Tag))
			{
				return true;
			}
		}
		return false;
	};
	// An enemy army in the field there, as far as he can see.
	if (!View.Corps.ContainsByPredicate([&](const FViewCorps& Each) { return Each.Region == RegionId && Each.Nation != View.Human && AtWarWith(Each.Nation); }))
	{
		return FString();
	}
	const FString& Name = Map->GetData().Regions[RegionId].Name;
	if (View.bEve)
	{
		// (Rules 84.2.3: on the eve of war no attack goes in. The browser game's own sentence.)
		return TEXT("On the eve of war every army stays where it is placed: no attack goes in until the war has opened.");
	}
	if (Map->GetData().Regions[ArmyRegion].Neighbors.Contains(RegionId))
	{
		// Next door, and still no attack: the ground between bars the way (the rules' own bar: rivers.ts).
		return FString::Printf(TEXT("This army cannot attack the enemy at %s from here: the ground between bars its way. A river with its bridges down stops wheels and tracks, and tanks cannot climb the steepest ground."), *Name);
	}
	// The nearest ground beside the enemy that this army can march to this month.
	const FReachRegion* Beside = nullptr;
	for (const FReachRegion& Each : Reach)
	{
		if (!Each.bAttack && !Each.IsWar() && Map->GetData().Regions.IsValidIndex(Each.Region) && Map->GetData().Regions[Each.Region].Neighbors.Contains(RegionId) && (!Beside || Each.Cost < Beside->Cost))
		{
			Beside = &Each;
		}
	}
	if (Beside)
	{
		return FString::Printf(TEXT("An army attacks from the province next door. March to %s first, beside the enemy at %s, then right-click the enemy again."), *Map->GetData().Regions[Beside->Region].Name, *Name);
	}
	// (a train runs only through friendly ground: it is offered where the enemy stands on his own or an ally's ground)
	const FString Standing = View.RegionStanding.IsValidIndex(RegionId) ? View.RegionStanding[RegionId] : FString();
	return FString::Printf(TEXT("An army attacks from the province next door, and %s is too far to come up beside this month. %s"), *Name,
		(Standing == TEXT("own") || Standing == TEXT("ally")) ? TEXT("March toward it, or send the army by train to the province beside it.") : TEXT("March toward it: the army can attack once it stands beside it."));
}

void ACampaignPlayerController::OrderTo(int32 RegionId, const FVector* CarriedFrom)
{
	// ---- (release 2, tc.UI.GroupOrder) Several armies in hand: one order, and they all march. Asked before anything
	// else, so that no card of the first army's own (a storm, a sortie, an attack) is opened for a joint order.
	if (HasAlongside() && RegionId != INDEX_NONE)
	{
		OrderTogether(RegionId, CarriedFrom);
		return;
	}
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || ArmyRegion == INDEX_NONE || RegionId == ArmyRegion)
	{
		if (Session && Map.IsValid() && ArmyRegion != INDEX_NONE && RegionId == ArmyRegion)
		{
			const FString Garrison = GarrisonSays();
			if (!Garrison.IsEmpty())
			{
				// (The rules builder's cases, 17 November; the playtester's case 2.) The garrison in hand and its own
				// town right-clicked: the rules' sentence says how it comes out (the sortie, or taking the field), and
				// the province's card opens on its orders, where that order stands with its odds.
				SelectRegion(RegionId);
				SetProvinceTab(2);
				// (A garrison shut in: the sortie's card, with its odds and a way to call it off. Where the rules will
				// not have a sortie now, as after one this month, their reason is said by the card's own asking.)
				bool bShutIn = false;
				for (const FProvinceOption& Option : Session->Province(RegionId).Options)
				{
					bShutIn = bShutIn || Option.Action.StartsWith(TEXT("work:sally"));
				}
				if (bShutIn)
				{
					OpenSortieCard(RegionId);
					return;
				}
				FString Refused;
				for (const FProvinceOption& Option : Session->Province(RegionId).Options)
				{
					if (Option.Action.StartsWith(TEXT("work:sally")) && !Option.bEnabled && !Option.Why.IsEmpty())
					{
						Refused = Option.Why;
					}
				}
				Notify(Refused.IsEmpty() ? Garrison + TEXT(" The order is under ORDERS on the province's card.") : Refused, 10.0);
				return;
			}
			// (Ruling 182.) A right-click on the town with the army that stands round it in hand: the assault's card.
			OpenStormCard(RegionId, false);
		}
		return;
	}
	if (PickedCorps.Num() == 0)
	{
		Notify(TEXT("Every corps of this army has been told to stay behind."));
		return;
	}
	{
		const FString Garrison = GarrisonSays();
		// (Release 2 and the 1.5.1 patch, Brian, 24 November 2026: a garrison sent where it could go this month once out
		// is ordered as an army in the field is. The rules bring it out of its town inside the order's own call, and
		// only if the order goes: a card's No, the war question's No or a refusal leaves it inside, nothing spent. The 1.5.3
		// review, the playtest's find 16: and one sent at an enemy army beyond its reach that it could march up to and
		// attack once out is given the march up and the attack below, as its field brothers are.)
		if (!Garrison.IsEmpty() && bBySea)
		{
			// (The 1.5.3 review.) BY SEA, no order brings a garrison out (ComesOut), and no ship takes it: a right-click is
			// answered with the rules' reason by sea (GarrisonAboard), the line the BY SEA notice gave, not the march's.
			const FString Aboard = GarrisonAboard();
			Notify(Aboard.IsEmpty() ? Garrison + GarrisonWhere() : Aboard, 10.0);
			return;
		}
		if (!Garrison.IsEmpty() && bByRail)
		{
			// (The 1.5.3 review.) BY RAIL likewise: no train takes a garrison, and a right-click is answered with the rules'
			// reason by rail (GarrisonByRail), the line the pointer gave, not the march's.
			const FString Train = GarrisonByRail(RegionId);
			Notify(Train.IsEmpty() ? Garrison + GarrisonWhere() : Train, 10.0);
			return;
		}
		if (!Garrison.IsEmpty() && !ComesOutTo(RegionId) && !GarrisonApproach(RegionId).bOk)
		{
			Notify(Garrison + GarrisonWhere(), 10.0); // (a garrison in hand: it is told how it can be moved, and promised no march)
			return;
		}
	}
	const FReachRegion* Target = FindReach(RegionId);
	if (bBySea && Target)
	{
		// (The 1.5.3 review; the playtest's finds 14 and 17. Asked before the hand sails: corps of the town's garrison
		// beside the army in the field take no ship, and are named as they stay. The voyage and the landing are the field
		// army's alone, in the rules' reckoning: seaReach and landingPlan in campaign-bridge.ts.)
		const FString Staying = StaysAshore();
		if (Target->bAttack)
		{
			// A landing: say what it will meet, and ask.
			const FLandingPlan Plan = Session->PlanLanding(PickedCorps, RegionId);
			if (!Plan.bOk)
			{
				Notify(Plan.Why.IsEmpty() ? TEXT("They cannot land there.") : Plan.Why, 5.0);
				return;
			}
			WarPrompt = FWarPrompt();
			WarPrompt.bVisible = true;
			WarPrompt.bLanding = true;
			WarPrompt.Region = RegionId;
			WarPrompt.Tag = Session->GetView().Human;
			WarPrompt.Title = FText::FromString(FString::Printf(TEXT("Land at %s?"), *Plan.Name));
			WarPrompt.Body = FText::FromString(FString::Join(Plan.Lines, TEXT("\n")) + (Staying.IsEmpty() ? FString() : TEXT("\n\n") + Staying));
			if (!Plan.AshoreLine.IsEmpty())
			{
				// (set out as the card's other notes are: a heading, and its line marked)
				WarPrompt.Ashore = FText::FromString(Plan.AshoreHead.ToUpper() + TEXT("\n\u00B7 ") + Plan.AshoreLine);
				WarPrompt.AshoreTone = Plan.AshoreTone == TEXT("lost") ? 3 : Plan.AshoreTone == TEXT("even") ? 2 : 0;
			}
			WarPrompt.Last = FText::FromString(TEXT("Once they sail it cannot be taken back."));
			WarPrompt.Warning = FText::FromString(Plan.Warn);
			WarPrompt.Verdict = FText::FromString(Plan.Verdict);
			WarPrompt.VerdictUnder = FText::FromString(Plan.Under);
			WarPrompt.VerdictTone = Plan.Tone == TEXT("red") ? 3 : Plan.Tone == TEXT("amber") ? 2 : Plan.Tone == TEXT("good") ? 1 : 0;
			WarPrompt.UnderTone = Plan.UnderTone == TEXT("amber") ? 2 : 3;
			WarPrompt.Confirm = FText::FromString(TEXT("SEND THEM IN"));
			return;
		}
		// (Release 2; the Pacific playtest of 24 December 2026) The rules answer the order in plain words, ship().said: who
		// went and what the crossing cost, who stayed behind and why. It is shown in the place of the one fixed line, and
		// after an order that went in part; where the rules say nothing the fixed line and the tray's own note stand.
		FString ShipSaid;
		const TArray<FCorpsMove> Convoys = Session->Ship(PickedCorps, RegionId, &ShipSaid);
		if (Convoys.Num() == 0)
		{
			Notify(ShipSaid.IsEmpty() ? FString(TEXT("No corps could sail: there is no room there, or no shipping left this month.")) : ShipSaid, ShipSaid.IsEmpty() ? 5.0 : 9.0);
			return;
		}
		ShowWar(Session->GetView(), Convoys, CarriedFrom);
		CampaignSounds::Play(this, TEXT("stamp"), 0.7f);
		CampaignSounds::Play(this, TEXT("ship_answer_transport"), 0.4f);
		PickedCorps.Reset();
		for (const FCorpsMove& Convoy : Convoys)
		{
			PickedCorps.Add(Convoy.CorpsId);
		}
		ArmyRegion = RegionId;
		bBySea = false;
		RefreshOrders();
		SelectRegion(RegionId);
		if (!ShipSaid.IsEmpty())
		{
			Notify(ShipSaid, 9.0);
		}
		else if (!Staying.IsEmpty())
		{
			Notify(Staying, 8.0);
		}
		return;
	}
	if ((!Target || Target->IsWar()) && OfferWar(RegionId))
	{
		return;
	}
	if (Target && Target->IsWar())
	{
		Notify(TEXT("War cannot be declared on them this month."));
		return;
	}
	if (!bByRail && !bBySea)
	{
		// (Rules 84.2.5; ruling 211(a).) Guns and engineers never go forward alone: no attack, no storm, no march onto
		// enemy-held ground without a fighting corps. The rules' sentence answers the press, and nothing is ordered.
		const FString Alone = Session->WhyNotLead(PickedCorps, RegionId);
		if (!Alone.IsEmpty())
		{
			Notify(Alone, 7.0);
			return;
		}
	}
	if (!Target && !bByRail && !bBySea && !bHandSpent && OpenApproach(RegionId, false))
	{
		// (The design director, 17 November.) An enemy army that is not next door, with ground beside it in this
		// month's reach: the march up and the attack are planned as one order, before any train or kept march is thought of.
		return;
	}
	if (!Target && !bByRail && !bBySea && RailBeyond.Contains(RegionId))
	{
		// (Ruling 118.) Beyond its march a right-click takes the train: there this month, the whole month spent.
		FString Said;
		const TArray<FCorpsMove> Trains = Session->Rail(PickedCorps, RegionId, &Said);
		if (Trains.Num() == 0)
		{
			Notify(TEXT("No corps could go: there is no room there, or they have already used their month."));
			return;
		}
		bHandOrdered = true;
		ShowWar(Session->GetView(), Trains, CarriedFrom);
		CampaignSounds::Play(this, TEXT("stamp"), 0.7f);
		CampaignSounds::Play(this, TEXT("truck_engine"), 0.25f, 0.8f);
		PickedCorps.Reset();
		for (const FCorpsMove& Train : Trains)
		{
			PickedCorps.Add(Train.CorpsId);
		}
		ArmyRegion = RegionId;
		if (!Said.IsEmpty())
		{
			Notify(Said, 8.0);
		}
		RefreshOrders();
		SelectRegion(RegionId);
		return;
	}
	if (!Target && !bByRail && FarMonths.Contains(RegionId))
	{
		// (release 1) Friendly ground too far for this month: a march that carries on. The army sets off at once, as
		// far as it can go, and the rules send it on as each month opens.
		AdviserSaw(1);
		const bool bWasSpent = bHandSpent;
		// (One voice after a press.) The rules' one sentence answers the press, naming the army as the tray's head does.
		// (Speed, b414 mark 1.) Answered on the rules' own thread: see AfterFarMarch.
		const TOptional<FVector> Carried = CarriedFrom ? TOptional<FVector>(*CarriedFrom) : TOptional<FVector>();
		const TWeakObjectPtr<ACampaignPlayerController> Self(this);
		Session->MoveAside(PickedCorps, RegionId, HandArmy, HandArmyIds, !bScripted,
			[Here = ArmyRegion, Hand = PickedCorps, Adjective = HandAdjective()](const FCampaignSession::FMoveAnswer& Answer)
			{
				// (the army goes as far as it can this month, and is in hand where the first march ends)
				const int32 Ends = Answer.Moved.Num() > 0 && Answer.Moved[0].Path.Num() > 0 ? Answer.Moved[0].Path.Last() : Here;
				FCampaignSession::FHandNext Next = HandOf(Answer.Moved, Ends, Ends, true, Adjective);
				if (Answer.Moved.Num() == 0)
				{
					Next.Ids = Hand;
				}
				return Next;
			},
			[Self, bWasSpent, Carried](const FCampaignSession::FMoveAnswer& Answer)
			{
				if (ACampaignPlayerController* Me = Self.Get())
				{
					Me->AfterFarMarch(Answer.Moved, Answer.Note, bWasSpent, Carried);
				}
			});
		return;
	}
	if (!Target)
	{
		if (!bByRail && bHandSpent)
		{
			const FMarchPlan& KeptWay = PlanFor(RegionId);
			Notify(KeptWay.Line.IsEmpty() ? FString(TEXT("No moves left this month.")) : KeptWay.Line, 6.0);
			return;
		}
		if (!bByRail && !bBySea)
		{
			// (Brian, 17 November 2026: "if an enemy army is out of a city i couldnt attack them".) An enemy army he can
			// see and cannot reach: the game says how an attack is made and where to march first, never only "cannot".
			// (The design director, 17 November.) The march up and the attack are planned as one order and shown first.
			if (OpenApproach(RegionId, true))
			{
				return;
			}
			const FString Why = WhyNoAttackOn(RegionId);
			if (!Why.IsEmpty())
			{
				Notify(Why, 10.0);
				return;
			}
			// (Release 2, the Mac's pictures of 23 December 2026.) A coast across the water: "They cannot get there" is
			// untrue where the ships could take them this month, so the line names the button that does it. The one place
			// is asked first, for the whole list is the longer question; an army with no way by sea hears the old line.
			if (Session->WhyNotBySea(PickedCorps, RegionId).IsEmpty())
			{
				TArray<int32> Ports, Beaches;
				Session->SeaReach(PickedCorps, Ports, Beaches);
				if (Ports.Contains(RegionId) || Beaches.Contains(RegionId))
				{
					Notify(TEXT("They cannot march there this month. By sea they can: press BY SEA on the army's bar, then right-click there again."), 9.0);
					return;
				}
			}
		}
		if (bBySea)
		{
			// (The UI director, 18 November 2026; ruling 204.) A refusal by sea says why: the first test the place
			// fails, in the rules' own words, as the browser shows it. ("Leeds has no coast."; "All the shipping is in
			// use this month."; a sea the enemy has closed.)
			const FString Why = Session->WhyNotBySea(PickedCorps, RegionId);
			if (!Why.IsEmpty())
			{
				Notify(Why, 8.0);
				return;
			}
		}
		Notify(bByRail ? TEXT("The railway does not reach there through friendly ground, or the corps have already used their month.") : TEXT("They cannot get there this month."));
		return;
	}
	if (bByRail)
	{
		// (The 1.5.3 review. A corps of the town's garrison beside the army in the field takes no train: the rules' line
		// names it as it stays in the town, and is said where the hand held one. Any other hand is answered as before.)
		const bool bTownInHand = PickedCorps.ContainsByPredicate([Session](int32 Id)
		{
			const FViewCorps* Unit = Session->GetView().Corps.FindByPredicate([Id](const FViewCorps& Each) { return Each.Id == Id; });
			return Unit && Unit->bInTown;
		});
		FString TrainSaid;
		const TArray<FCorpsMove> Trains = Session->Rail(PickedCorps, RegionId, &TrainSaid);
		if (Trains.Num() == 0)
		{
			Notify(TEXT("No corps could go: there is no room there, or they have already used their month."));
			return;
		}
		bHandOrdered = true;
		ShowWar(Session->GetView(), Trains, CarriedFrom);
		CampaignSounds::Play(this, TEXT("stamp"), 0.7f);
		CampaignSounds::Play(this, TEXT("truck_engine"), 0.25f, 0.8f);
		PickedCorps.Reset();
		for (const FCorpsMove& Train : Trains)
		{
			PickedCorps.Add(Train.CorpsId);
		}
		ArmyRegion = RegionId;
		bByRail = false;
		RefreshOrders();
		SelectRegion(RegionId);
		if (bTownInHand && !TrainSaid.IsEmpty())
		{
			Notify(TrainSaid, 8.0);
		}
		return;
	}
	if (Target->bAttack)
	{
		AdviserSaw(1);
		OpenFaceOffAside(RegionId); // (Version 63) the card opens on the best attack to be had
		return;
	}
	// (Rules 84.1; rulings 175(c) and 178. Brian, 17 November 2026: "You should be able to take over a territory if no
	// opposing force is there".) Enemy ground with no army in its field: marching in is the order to take it. Where
	// the town's guard will fight, the attack card comes first, with the guard as the defender. Where nothing is
	// risked the army simply goes, and the rules' sentence says what the march came to.
	FString MarchSays, MarchMeets;
	if (Target->bTake && OpenMarchCard(RegionId, MarchSays, &MarchMeets))
	{
		AdviserSaw(1);
		return;
	}

	AdviserSaw(1);
	// (Speed, the design director's mark 1 for build 414: a press's own work under a tenth of a second.) The march is
	// answered by the rules on their own thread, with what the army in hand will ask next; the answer is laid on the
	// table when it comes, a frame or a few later (AfterMarch).
	const TOptional<FVector> Carried = CarriedFrom ? TOptional<FVector>(*CarriedFrom) : TOptional<FVector>();
	const TWeakObjectPtr<ACampaignPlayerController> Self(this);
	Session->MoveAside(PickedCorps, RegionId, HandArmy, HandArmyIds, !bScripted,
		[RegionId, Adjective = HandAdjective()](const FCampaignSession::FMoveAnswer& Answer)
		{
			return Answer.Moved.Num() > 0 ? HandOf(Answer.Moved, RegionId, RegionId, true, Adjective) : FCampaignSession::FHandNext();
		},
		[Self, RegionId, MarchSays, MarchMeets, Carried](const FCampaignSession::FMoveAnswer& Answer)
		{
			if (ACampaignPlayerController* Me = Self.Get())
			{
				Me->AfterMarch(RegionId, Answer.Moved, Answer.Note, MarchSays, MarchMeets, Carried);
			}
		});
}

void ACampaignPlayerController::AfterMarch(int32 RegionId, const TArray<FCorpsMove>& Marches, FString Said, const FString& MarchSays, const FString& MarchMeets, const TOptional<FVector>& Carried)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid())
	{
		return;
	}
	if (Said.IsEmpty() && Marches.Num() > 0 && Marches.ContainsByPredicate([RegionId](const FCorpsMove& Each) { return Each.Path.Num() > 0 && Each.Path.Last() == RegionId; }))
	{
		Said = MarchSays; // (said once the army is there)
	}
	if (Marches.Num() == 0)
	{
		// (Version 65: where the place is a full province next door, the rules offer to change places with a corps there)
		Notify(Said.IsEmpty() ? FString(TEXT("They cannot get there this month.")) : Said, Said.IsEmpty() ? 5.0 : 9.0);
		return;
	}
	bHandOrdered = true;
	if (!Said.IsEmpty())
	{
		Notify(Said, 7.0);
	}
	ShowWar(Session->GetView(), Marches, Carried.IsSet() ? &Carried.GetValue() : nullptr, true);
	CampaignSounds::Play(this, TEXT("stamp"), 0.7f);

	// The army in hand is now the corps that marched, where they have arrived.
	PickedCorps.Reset();
	for (const FCorpsMove& March : Marches)
	{
		PickedCorps.Add(March.CorpsId);
	}
	ArmyRegion = RegionId;
	const bool bArrived = Marches.ContainsByPredicate([RegionId](const FCorpsMove& Each) { return Each.Path.Num() > 0 && Each.Path.Last() == RegionId; });
	LaterOrders([this, RegionId, bUnseenTown = MarchMeets == TEXT("unknown") && bArrived]()
	{
		FCampaignSession* Now = GetSession();
		SelectRegion(RegionId);
		if (Now && bUnseenTown)
		{
			// (Rulings 207 and 182 as changed, 17 November.) The army has come up to a town its reports could not see into
			// and stands round it. No card opens by itself in the middle of his orders: where only the town guard holds
			// it, the paper line says so, and the storm's card opens when he presses for it.
			const FAttackPreview Found = Now->PreviewStorm(RegionId);
			if (Found.bValid && Found.bForecast && Found.Meets == TEXT("guard"))
			{
				Notify(FString::Printf(TEXT("Only its town guard holds %s. Right-click the town to plan the storm."), *Found.Town), 10.0);
			}
		}
	});
}

void ACampaignPlayerController::AfterFarMarch(const TArray<FCorpsMove>& Marches, const FString& Said, bool bWasSpent, const TOptional<FVector>& Carried)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid())
	{
		return;
	}
	if (Said.IsEmpty() && Marches.Num() == 0)
	{
		Notify(TEXT("They cannot march there."), 5.0);
		return;
	}
	bHandOrdered = true; // (the slip is put away, and the foot says only how to change the order)
	if (bWasSpent && !bMarchSlipDone)
	{
		bMarchSlipDone = true; // (ruling 87: one march kept for a spent army, and the slip has done its work)
		SaveOptions();
	}
	if (!Said.IsEmpty())
	{
		Notify(Said, 10.0);
	}
	CampaignSounds::Play(this, TEXT("stamp"), 0.7f);
	if (Marches.Num() > 0)
	{
		ShowWar(Session->GetView(), Marches, Carried.IsSet() ? &Carried.GetValue() : nullptr, true);
		PickedCorps.Reset();
		for (const FCorpsMove& March : Marches)
		{
			PickedCorps.Add(March.CorpsId);
		}
		if (Marches[0].Path.Num() > 0)
		{
			ArmyRegion = Marches[0].Path.Last();
		}
	}
	LaterOrders([this]()
	{
		SelectRegion(ArmyRegion);
	});
}

bool ACampaignPlayerController::IsTableBusy() const
{
	return IsPaperUp() || WarTable::IsOpen(this); // (war table hook: a war meeting has the whole screen, and the map under it is its own)
}

void ACampaignPlayerController::ShowWarAfterTable()
{
	if (FCampaignSession* Session = GetSession())
	{
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
		RefreshOrders();
	}
}

bool ACampaignPlayerController::IsPaperUp() const
{
	// (Rules 84.3.3: the Guide's list of the ten lessons lies over the table as a paper does. The key guard, the hover
	// and the right button read it here.)
	return bWatching || Newsreel.bOn || FaceOff.bVisible || WarPrompt.bVisible || Opening.bVisible || Document.bValid || bLedgerOpen || bArsenalOpen || bDiplomacyOpen || bResearchOpen || bGeneralsOpen || bPageOpen || bLessonGuideOpen || Announcements.Num() > 0
		|| (Map.IsValid() && Map->IsPutAway()); // (air battle: the table stands idle under a battle's scene)
}

bool ACampaignPlayerController::IsAnswering() const
{
	if (WarDue || bEnterWhenLaid)
	{
		return true; // (tc.Speed.WarSpread: a war is being begun under the opening's plate; no key acts on it until it is entered)
	}
	if (IsFightingLive())
	{
		return true; // (his own battle is open: the map takes no order until it is handed back)
	}
	if (Scramble.bVisible || SeaCard.bVisible)
	{
		return true; // (release 2: the month stands on a SCRAMBLE card, or on his fleet's; no order until he answers it, as with his own raid)
	}
	if (Afterwards.Num() > 0 || FightHeld.bOn)
	{
		return true; // (release 2, tc.Map.TrueFight: or the battle he has sent in is still being fought before his eyes)
	}
	const ACampaignGameMode* Mode = GetMode();
	const FCampaignSession* Session = Mode ? Mode->GetSession() : nullptr;
	return Session && Session->IsAnswering();
}

void ACampaignPlayerController::Later(TFunction<void()>&& Step)
{
	if (bScripted || CVarPictureFirst.GetValueOnGameThread() == 0)
	{
		Step();
		return;
	}
	Afterwards.Add(MoveTemp(Step));
}

void ACampaignPlayerController::LaterOrders(TFunction<void()>&& Then)
{
	Later([this]()
	{
		bOrdersInSteps = true;
		RefreshOrders();
		bOrdersInSteps = false;
	});
	Later(MoveTemp(Then));
}

void ACampaignPlayerController::FinishAnswer()
{
	const ACampaignGameMode* Mode = GetMode();
	if (FCampaignSession* Session = Mode ? Mode->GetSession() : nullptr)
	{
		bNoHolding = true;
		Session->Deliver(true);
		bNoHolding = false;
	}
	TellHeldFight(true); // (release 2, tc.Map.TrueFight)
	while (Afterwards.Num() > 0)
	{
		const TFunction<void()> Step = MoveTemp(Afterwards[0]);
		Afterwards.RemoveAt(0);
		Step();
	}
}

FString ACampaignPlayerController::HandAdjective() const
{
	const FCampaignSession* Session = GetSession();
	const FString Human = Session ? Session->GetView().Human : FString();
	const FCampaignNation* Nation = Map.IsValid() ? Map->GetData().FindNation(Human) : nullptr;
	return Nation && !Nation->Adjective.IsEmpty() ? Nation->Adjective : Human;
}

void ACampaignPlayerController::RightClickOn(int32 RegionId, int32 Sea, bool bOnTheTable)
{
	THEATER_SPEED_SCOPE(RightClickOn);
	if (IsAnswering())
	{
		return; // (Speed, b414 mark 1: the last order is still being answered; the playtester's hook comes here too)
	}
	if (AgentInHand != INDEX_NONE)
	{
		// (Ruling 169.) The agent in hand is sent with a right-click, as an army is. An agent may go anywhere:
		// where the rules refuse, their reason is said.
		if (RegionId != INDEX_NONE)
		{
			SendAgentTo(RegionId);
		}
	}
	else if (ArmyRegion != INDEX_NONE && RegionId != INDEX_NONE)
	{
		OrderTo(RegionId);
	}
	else if (ArmyRegion == INDEX_NONE && FleetInHand == INDEX_NONE && LookRegion != INDEX_NONE && RegionId != INDEX_NONE && RegionId != LookRegion
		&& GetSession() && LookNation == GetSession()->GetView().Human && !Tray.Hint.IsEmpty())
	{
		// (Ruling 176.) His own army that takes no orders, and he has tried to send it: the reason is said.
		Notify(Tray.Hint.ToString(), 6.0);
	}
	else if (FleetInHand != INDEX_NONE && bOnTheTable)
	{
		// A fleet in hand is sent with a right-click, as an army is: to the sea under the pointer, or home
		// if it is its own harbour that is pointed at.
		const FCampaignSession* Now = GetSession();
		const FViewFleet* Held = Now ? Now->GetView().Fleets.FindByPredicate([this](const FViewFleet& Each) { return Each.Id == FleetInHand; }) : nullptr;
		if ((Sea != INDEX_NONE))
		{
			OrderFleetTo(Sea);
		}
		else if (Held && RegionId == Held->Base)
		{
			FleetToHarbour();
		}
		else if (Held && FleetHand.bGrand && !FleetHand.bShelled && FleetHand.Coasts.Contains(RegionId))
		{
			// An enemy coast its guns can reach: the question is put first, with what the shelling would do. (Release 2:
			// only the lit ships stand in; those left behind are split off first.)
			const FString Card = FString::Printf(TEXT("shell:%d:%d"), FleetInHand, RegionId);
			if (SplitOffStaying(Card))
			{
				OpenPage(Card);
			}
		}
		else if (Held && Held->Bases.Contains(RegionId))
		{
			FleetToNewBase(RegionId);
		}
		else
		{
			// (1.5.3, the 1.5.2 review) Held where this month's battle left it, or cut off beyond a shut strait (no sea is ringed
			// for it), it is not told to right-click a ringed sea: its line says why, held first, as the tray's hint and the
			// browser say it, with the way home where a harbour on its side can take it, and the coasts its guns can still shell.
			const TCHAR* ShellsStill = FleetHand.Coasts.Num() > 0 ? TEXT(" A coast in red can still be shelled.") : TEXT("");
			const FString HeldOrCutLand = !FleetHand.Held.IsEmpty() ? FString::Printf(TEXT("%s%s"), *FleetHand.Held, ShellsStill)
				: !FleetHand.Cut.IsEmpty() ? FString::Printf(TEXT("%s%s%s"), *FleetHand.Cut, FleetHand.HomeTip.IsEmpty() ? TEXT("") : TEXT(" RETURN TO HARBOR takes it to a harbor on its side."), ShellsStill)
				: FString();
			Notify(!HeldOrCutLand.IsEmpty() ? HeldOrCutLand
				: FString(TEXT("A fleet keeps to the sea: right-click one of the ringed seas, a friendly port tinted blue to make it the fleet's new home, or its own harbor to bring it in.")), 6.0);
		}
	}
}

bool ACampaignPlayerController::IsBusyForSteps() const
{
	// (an order still being answered, or its picture still being laid, counts as the table moving: see MoveAside)
	// (release 2, the scramble offer: a SCRAMBLE card waits for the step file's own press, SCRAMBLE or LEAVE IT TO THE
	// STAFF, so it does not count as the table moving; the battle it opens does, as his own raid's)
	// (a raid's report still to open is the table moving too: the step that flew the raid ends with its report up.
	// Only a run that asked for the report by name, "-TheaterRaidCard", is ever owed one: see PressPage.)
	// (release 2, tc.UI.QuietMonths: a run of quiet months is the table moving until it has stopped and its card is up)
	return bWatching || Newsreel.bOn || Announcements.Num() > 0 || EndAsk.bVisible || (IsAnswering() && !Scramble.bVisible && !SeaCard.bVisible && !(FightHeld.bOn && Map.IsValid() && Map->AreFightsStopped())) || !RaidCardDue.IsEmpty()
		|| QuietRun.bOn || bQuietCardOwed;
}

void ACampaignPlayerController::StepThroughMonth(bool bLetTourPlay)
{
	if (EndAsk.bVisible)
	{
		AnswerEndAsk(false);
	}
	else if (Newsreel.bOn)
	{
		EndNewsreel();
	}
	else if (Announcements.Num() > 0)
	{
		DismissAnnouncement();
	}
	else if (bWatching && !bLetTourPlay)
	{
		SkipWatching();
	}
}

bool ACampaignPlayerController::RestoreCampaign(const FString& SaveText)
{
	ACampaignGameMode* Mode = GetMode();
	if (!Mode)
	{
		return false;
	}
	FinishAnswer(); // (an order still being answered is laid on the table it was given on, before that table is put away)
	// (whatever is open or in hand belongs to the game being left)
	if (FaceOff.bVisible)
	{
		FaceOff.bResolved = false;
		CloseFaceOff();
	}
	CloseWarPrompt();
	ClosePage();
	CloseArsenal();
	CloseResearch();
	CloseGenerals();
	CloseDiplomacy();
	CloseLedger();
	CloseDocument();
	PutDownArmy();
	PutDownFleet();
	PutDownAgent();
	StopLooking();
	// (release 2, the scramble offer: a SCRAMBLE card and the month it held belong to the game being left)
	ForgetScramble();
	ForgetSea();
	if (!Mode->RestoreCampaign(SaveText))
	{
		return false;
	}
	EnterCampaign();
	return true;
}

bool ACampaignPlayerController::BeginGrandFor(const FString& Tag, int32 FromTurn, int32 Seed, const FString& LevelWord, const FString& DepthWord)
{
	// (1.5.3) The depth asked for, as the rules name it; a depth they do not offer begins nothing, rather than a war at
	// another depth than the step file says.
	const int32 DepthAt = DepthWord.IsEmpty() ? INDEX_NONE
		: Opening.Depths.IndexOfByPredicate([&DepthWord](const FGrandLevel& Each) { return Each.Id.Equals(DepthWord, ESearchCase::IgnoreCase); });
	if (!DepthWord.IsEmpty() && DepthAt == INDEX_NONE)
	{
		return false;
	}
	const FString DepthId = DepthAt != INDEX_NONE ? Opening.Depths[DepthAt].Id : FString();
	int32 Year = INDEX_NONE;
	for (int32 Index = 0; Index < Opening.Years.Num(); ++Index)
	{
		if (Opening.Years[Index].From == FromTurn)
		{
			Year = Index;
		}
	}
	if (Year == INDEX_NONE)
	{
		return false;
	}
	PickGrandYear(Year, true);
	if (Seed > 0)
	{
		GrandSeed = Seed;
		LoadGrandNations();
	}
	PickGrandNation(Tag);
	if (!Opening.Nations.IsValidIndex(Opening.NationIndex) || Opening.Nations[Opening.NationIndex].Tag != Tag)
	{
		return false;
	}
	for (int32 Index = 0; Index < Opening.Levels.Num(); ++Index)
	{
		if (!LevelWord.IsEmpty() && Opening.Levels[Index].Id.Equals(LevelWord, ESearchCase::IgnoreCase))
		{
			PickLevel(Index);
		}
	}
	if (DepthAt != INDEX_NONE)
	{
		PickDepth(DepthAt);
	}
	Opening.AskKind = 0;
	BeginGrandCampaign(false, DepthId);
	return !Opening.bVisible || WarDue || bEnterWhenLaid; // (tc.Speed.WarSpread: a war being laid under the plate is begun; the step player waits for it)
}

FString ACampaignPlayerController::StepState() const
{
	return EndAsk.bVisible ? FString(TEXT("the question at the month's end")) : Scramble.bVisible ? FString(TEXT("the SCRAMBLE card")) : SeaCard.bVisible ? FString(TEXT("the card where his fleet has met the enemy")) : bWatching ? FString(TEXT("the other countries' month"))
		: Newsreel.bOn ? FString(TEXT("a newsreel")) : Announcements.Num() > 0 ? FString(TEXT("an announcement")) : bPageOpen ? Page.Title : FString();
}

bool ACampaignPlayerController::ClickGate(const FString& NameBegins)
{
	const FCampaignSession* Now = GetSession();
	if (!Now)
	{
		return false;
	}
	for (const FViewGate& Each : Now->GetView().Gates)
	{
		if (Each.Name.StartsWith(NameBegins, ESearchCase::IgnoreCase))
		{
			if (ArmyRegion == INDEX_NONE && FleetInHand == INDEX_NONE && AgentInHand == INDEX_NONE)
			{
				OpenGateBox(Each.Id);
			}
			return true;
		}
	}
	return false;
}

void ACampaignPlayerController::DescribeScreen(FString& OutOpen, FString& OutWords, FString& OutHand) const
{
	THEATER_SPEED_SCOPE(HarnessDescribeScreen);
	// The card or page on top, by its title.
	if (FaceOff.bVisible) { OutOpen = FaceOff.Title.ToString() + (FaceOff.bResolved ? TEXT(" (the result)") : TEXT("")); }
	else if (WarPrompt.bVisible) { OutOpen = WarPrompt.Title.ToString(); }
	else if (EndAsk.bVisible) { OutOpen = TEXT("The question at the month's end"); }
	else if (Scramble.bVisible) { OutOpen = TEXT("SCRAMBLE: ") + ScrambleTitle(); } // (release 2, the scramble offer)
	else if (SeaCard.bVisible) { OutOpen = TEXT("YOUR FLEET HAS MET THE ENEMY: ") + SeaCard.Offer.Title; } // (release 2, the row seacommand)
	else if (Document.bValid) { OutOpen = Document.Title; }
	else if (bLessonGuideOpen) { OutOpen = LessonGuidePage.Head.IsEmpty() ? FString(TEXT("THE GUIDE")) : TEXT("THE GUIDE: ") + LessonGuidePage.Head; } // (84.3.3: the ten lessons)
	else if (bPageOpen) { OutOpen = Page.Title; }
	else if (bArsenalOpen) { OutOpen = TEXT("THE ARSENAL"); }
	else if (bResearchOpen) { OutOpen = TEXT("RESEARCH"); }
	else if (bGeneralsOpen) { OutOpen = TEXT("THE GENERALS"); }
	else if (bDiplomacyOpen) { OutOpen = TEXT("THE FOREIGN OFFICE"); }
	else if (bLedgerOpen) { OutOpen = TEXT("THE LEDGER"); }
	else if (Newsreel.bOn) { OutOpen = TEXT("A newsreel"); }
	else if (Opening.bVisible) { OutOpen = TEXT("The opening screen"); }
	else if (RegionPanel.bVisible) { OutOpen = RegionPanel.Name.ToString(); }
	else { OutOpen.Reset(); }
	// The words he is shown: the line under the map, the tray's hint, a card's verdict.
	TArray<FString> Said;
	const FString Notice = GetNotice().ToString();
	if (!Notice.IsEmpty()) { Said.Add(Notice); }
	if (bArmsNote && HasLessonNote()) { Said.Add(TEXT("STAFF NOTE: ") + LessonNote.Head + TEXT(". ") + LessonNote.Text); } // (release 2, tc.UI.BuildDoor: the note on tanks and planes)
	if (const FMomentBanner* Moment = GetMomentBanner()) { Said.Add(FString::Printf(TEXT("BANNER: %s. %s [%s] %s"), *Moment->Head, *Moment->Line, *Moment->Place, *GetMomentBannerKeys())); } // (release 2, tc.UI.MomentBanner)
	if (FaceOff.bVisible)
	{
		if (FaceOff.bResolved) { Said.Add(FaceOff.ResultTitle.ToString() + TEXT(": ") + FaceOff.ResultDetail.ToString()); }
		else { Said.Add(FaceOff.OddsLine.ToString()); }
	}
	else if (WarPrompt.bVisible) { Said.Add(WarPrompt.Body.ToString()); }
	else if (Scramble.bVisible) { Said.Add(ScrambleBody()); } // (release 2, the scramble offer)
	else if (SeaCard.bVisible) { Said.Add(SeaCard.Offer.Words + TEXT(" ") + (SeaCard.Offer.Light.IsEmpty() ? FString() : SeaCard.Offer.Light + TEXT(" ")) + SeaCard.Offer.Mine.Ships + TEXT(" against ") + SeaCard.Offer.Theirs.Ships + TEXT(". ") + SeaCard.Offer.Staff); } // (release 2, the row seacommand)
	else if (bLessonGuideOpen)
	{
		if (!LessonGuidePage.State.IsEmpty()) { Said.Add(LessonGuidePage.State); }
		if (LessonGuidePage.Waiting > 0) { Said.Add(FString::Printf(TEXT("%d waiting"), LessonGuidePage.Waiting)); }
	}
	else if (bPageOpen)
	{
		if (!Page.Headline.IsEmpty()) { Said.Add(Page.Headline); }
		// (1.5.1, the Mac's p7, 25 November 2026: the step player's reading only. A fleet's note runs past 400 letters
		// with its admirals' line last, and a section's own line, "it stays where the battle left it", was not read.)
		if (!Page.Note.IsEmpty()) { Said.Add(Page.Note.Left(1200)); }
		for (const FPageSection& Section : Page.Sections)
		{
			if (!Section.Text.IsEmpty()) { Said.Add(Section.Text.Left(400)); }
		}
	}
	else if (IsTrayShown()) // (release 2: a look folded away is not on the screen to be read)
	{
		Said.Add(Tray.Title.ToString() + TEXT(": ") + Tray.Subtitle.ToString());
		if (!Tray.Hint.IsEmpty()) { Said.Add(Tray.Hint.ToString()); }
	}
	OutWords = FString::Join(Said, TEXT(" | "));
	// What is in hand.
	const ACampaignMapActor* Table = Map.Get();
	auto Place = [Table](int32 RegionId) { return Table && Table->GetData().Regions.IsValidIndex(RegionId) ? Table->GetData().Regions[RegionId].Name : FString(TEXT("?")); };
	if (ArmyRegion != INDEX_NONE)
	{
		TArray<FString> Ids;
		for (const int32 Id : PickedCorps) { Ids.Add(FString::FromInt(Id)); }
		// (1.5.1, the Mac's p7: a division's tile picked or let go on a card is a change in hand the step player can see.)
		// (1.5.3: only the picks the tray shows lit are counted, as MakeCard in CampaignHUD.cpp lights a tile: on a card of
		// the tray in view that can be broken up, among the tiles it lays out, twelve at most. A pick kept from a card that
		// is no longer shown, such as another army's before this one was picked up, is not in hand.)
		int32 Splitting = 0;
		if (Tray.bVisible)
		{
			for (const FTrayCard& Card : Tray.Cards)
			{
				const TSet<int32>* Set = !Card.bLook && Card.bCanBreak ? PickedDivisions.Find(Card.CorpsId) : nullptr;
				const int32 Tiles = Card.Parts.Num() > 0 ? FMath::Min(Card.Parts.Num(), 12) : FMath::Clamp(Card.Divisions, 1, 12);
				for (int32 Slot = 0; Set && Slot < Tiles; ++Slot)
				{
					Splitting += Set->Contains(Slot) ? 1 : 0;
				}
			}
		}
		const FString Split = Splitting > 0 ? FString::Printf(TEXT(", %d division%s picked to split off"), Splitting, Splitting == 1 ? TEXT("") : TEXT("s")) : FString();
		OutHand = FString::Printf(TEXT("army at %s: corps %s%s%s"), *Place(ArmyRegion), *FString::Join(Ids, TEXT(",")), bByRail ? TEXT(" (by rail)") : bBySea ? TEXT(" (by sea)") : TEXT(""), *Split);
	}
	else if (FleetInHand != INDEX_NONE) { OutHand = FString::Printf(TEXT("fleet %d"), FleetInHand); }
	else if (AgentInHand != INDEX_NONE) { OutHand = FString::Printf(TEXT("agent %d"), AgentInHand); }
	else if (LookRegion != INDEX_NONE) { OutHand = FString::Printf(TEXT("looking at the %s army at %s"), *LookNation, *Place(LookRegion)); }
	else { OutHand.Reset(); }
}

bool ACampaignPlayerController::OfferWar(int32 RegionId, bool bMarching)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || !Map->GetData().Regions.IsValidIndex(RegionId))
	{
		return false;
	}
	const FCampaignView& View = Session->GetView();
	const FString Tag = View.RegionHolder.IsValidIndex(RegionId) ? View.RegionHolder[RegionId] : FString();
	// An army in hand that stands on the frontier goes on there once war is declared.
	const FReachRegion* Across = bMarching && ArmyRegion != INDEX_NONE ? FindReach(RegionId) : nullptr;
	if (!OfferWarOn(Tag, Across && Across->IsWar() ? RegionId : INDEX_NONE))
	{
		return false;
	}
	if (bMarching && ArmyRegion != INDEX_NONE && WarPrompt.Region == INDEX_NONE)
	{
		// (The campaign playtest, 24 December 2026, finding 13.) The army in hand was pointed at a neutral's shore it cannot
		// walk to: the rules say what a landing there would be, over the question, before the step that cannot be taken back.
		const FString ShoreSays = Session->PlanLanding(PickedCorps, RegionId).Shore;
		if (!ShoreSays.IsEmpty())
		{
			WarPrompt.Body = FText::FromString(ShoreSays + TEXT("\n\n") + WarPrompt.Body.ToString());
		}
	}
	return true;
}

bool ACampaignPlayerController::OfferWarOn(const FString& Tag, int32 Region, int32 Fleet)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid())
	{
		return false;
	}
	const FCampaignView& View = Session->GetView();
	if (Tag.IsEmpty() || Tag == View.Human || !View.Declarable.Contains(Tag))
	{
		return false;
	}
	const FCampaignNation* Nation = Map->GetData().FindNation(Tag);
	const FString Name = Nation ? WithThe(Nation->Name) : Tag; // (84.2.6: "Declare war on the United States?")
	WarPrompt = FWarPrompt();
	WarPrompt.bVisible = true;
	WarPrompt.Tag = Tag;
	WarPrompt.Region = Region;
	WarPrompt.Fleet = Fleet;
	WarPrompt.Title = FText::FromString(FString::Printf(TEXT("Declare war on %s?"), *Name));
	// What it would mean, as the rules foresee it: where the country stands, its friends, and what follows.
	const FWarPlan Plan = Session->PlanWar(Tag, WarPrompt.Region);
	if (Plan.bOk)
	{
		WarPrompt.Name = Plan.Name;
		WarPrompt.Title = FText::FromString(FString::Printf(TEXT("Declare war on %s?"), *Plan.Name));
		FString Body = Plan.Lead + TEXT("\n\n") + Plan.Friends + TEXT("\n\nWhat follows if you say yes:");
		for (const FString& Line : Plan.Lines)
		{
			Body += TEXT("\n\u2022  ") + Line;
		}
		Body += Region != INDEX_NONE ? TEXT("\n\nThis cannot be taken back. Say no, and your army stays where it is.")
			: Fleet != INDEX_NONE ? TEXT("\n\nThis cannot be taken back. Say yes, and the card to send your fleet at its ships comes next, with the odds. Say no, and your fleet stays where it is.")
			: TEXT("\n\nThis cannot be taken back.");
		WarPrompt.Body = FText::FromString(Body);
	}
	else
	{
		WarPrompt.Body = FText::FromString(FString::Printf(
			TEXT("%s is at peace with you. If you declare war, its army will fight you from this month, and it will throw in its lot with your enemies. ")
			TEXT("Your armies on its border can attack as soon as war is declared.%s\n\nThis cannot be taken back."), *HeadThe(Name),
			Fleet != INDEX_NONE ? TEXT(" Say yes, and the card to send your fleet at its ships comes next, with the odds.") : TEXT("")));
	}
	if (WarPrompt.Region != INDEX_NONE)
	{
		WarPrompt.Confirm = FText::FromString(TEXT("DECLARE WAR AND MARCH"));
	}
	return true;
}

void ACampaignPlayerController::ConfirmWar()
{
	FCampaignSession* Session = GetSession();
	if (!Session || !WarPrompt.bVisible)
	{
		return;
	}
	const FWarPrompt Asked = WarPrompt;
	WarPrompt = FWarPrompt();
	if (Asked.bApproach)
	{
		CarryOutApproach(Asked);
		return;
	}

	if (Asked.bGate)
	{
		// The holder's order: the gate is shut to all ships but his own and his allies', or opened again.
		FString Said;
		const bool bGiven = Session->OrderGate(Asked.Gate, Asked.bGateShut, Said);
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
		HoverGate = INDEX_NONE; // (its slip is read again)
		CampaignSounds::Play(this, bGiven ? TEXT("stamp") : TEXT("click"), 0.7f);
		if (!Said.IsEmpty())
		{
			Notify(Said, 8.0);
		}
		return;
	}
	if (Asked.bLanding)
	{
		// The landing goes in. (The card is down and the guns are heard at once; the rules answer on their own thread,
		// with what the army ashore will ask next: speed, b414 mark 1. See AfterLanding.)
		CampaignSounds::Play(this, TEXT("ship_guns"), 0.6f);
		CampaignSounds::PlayLater(this, TEXT("battle"), 0.8f, 0.7f);
		const int32 Beach = Asked.Region;
		const TWeakObjectPtr<ACampaignPlayerController> Self(this);
		Session->LandAside(PickedCorps, Beach, !bScripted,
			[Beach, Here = ArmyRegion, Hand = PickedCorps, bPlain = !bByRail, Adjective = HandAdjective()](const FLandingResult& Result)
			{
				const bool bAshore = Result.Moved.Num() > 0;
				FCampaignSession::FHandNext Next = HandOf(Result.Moved, bAshore ? Beach : Here, INDEX_NONE, bPlain, Adjective);
				if (!bAshore)
				{
					Next.Ids = Hand;
				}
				Next.Selected = Result.bTaken ? Beach : Next.Region;
				return Next;
			},
			[Self, Beach](const FLandingResult& Result)
			{
				if (ACampaignPlayerController* Me = Self.Get())
				{
					Me->AfterLanding(Beach, Result);
				}
			});
		return;
	}
	const FCampaignNation* Nation = Map.IsValid() ? Map->GetData().FindNation(Asked.Tag) : nullptr;
	const FString Name = !Asked.Name.IsEmpty() ? Asked.Name : Nation ? WithThe(Nation->Name) : Asked.Tag;
	FString Answered;
	if (!Session->Declare(Asked.Tag, &Answered))
	{
		Notify(FString::Printf(TEXT("War could not be declared on %s this month."), *Name));
		return;
	}
	// The table as it stands now: their ground is enemy ground, and the army in hand may be able to reach it.
	ShowWar(Session->GetView(), TArray<FCorpsMove>());
	RefreshOrders();
	// (Rules 84.2.5; the UI director, 17 November: one voice after a press.) A war that brings another at once says so on
	// the same paper, in the rules' words: "Britain stands by Canada. Britain declares war on the United States: ..."
	const FString WarLine = Answered.IsEmpty() ? FString::Printf(TEXT("War is declared on %s."), *Name) : FString::Printf(TEXT("War is declared on %s. %s"), *Name, *Answered);
	const double WarFor = Answered.IsEmpty() ? 6.0 : 11.0;
	// (Release 2) A fleet set down on this country's fleet goes on to the attack card below: its line is told there, on
	// the same paper as what the split of the ships left behind says, so the one does not wipe out the other.
	const bool bFleetNext = Asked.Fleet != INDEX_NONE && FleetInHand != INDEX_NONE && !Asked.bFromOffice;
	if (!bFleetNext)
	{
		Notify(WarLine, WarFor);
	}
	CampaignSounds::Play(this, TEXT("siren"), 0.5f);
	const FReachRegion* Onward = Asked.Region != INDEX_NONE && ArmyRegion != INDEX_NONE ? FindReach(Asked.Region) : nullptr;
	if (Onward && !Onward->IsWar())
	{
		// The army that was being sent there goes on: against a defended place that means the face-off.
		OrderTo(Asked.Region);
	}
	if (!FaceOff.bVisible)
	{
		RefreshRegionPanel(SelectedRegion);
	}
	if (bFleetNext)
	{
		// (Release 2; Brian, 26 November 2026 03:51Z.) The fleet in hand was set down on this country's fleet. Now they are
		// at war, the card a drop on an enemy fleet gives: the odds first, and SEND THEM IN or the rules' reason it cannot.
		FString Split;
		if (!FaceOff.bVisible)
		{
			AttackFleetWith(Asked.Fleet, &Split);
		}
		Notify(Split.IsEmpty() ? WarLine : WarLine + TEXT(" ") + Split, Split.IsEmpty() ? WarFor : FMath::Max(WarFor, 9.0));
	}
	if (Asked.bFromOffice && !FaceOff.bVisible)
	{
		OpenDiplomacy();
	}
}

void ACampaignPlayerController::AfterLanding(int32 RegionId, const FLandingResult& Result)
{
	FCampaignSession* Session = GetSession();
	if (!Session)
	{
		return;
	}
	if (Map.IsValid() && Result.bOk)
	{
		Map->AddBattleSmoke(RegionId);
	}
	ShowWar(Session->GetView(), Result.Moved, nullptr, true);
	if (Result.bOk)
	{
		CampaignSounds::PlayLater(this, Result.bTaken ? TEXT("victory") : TEXT("defeat"), 3.2f, 0.6f);
	}
	if (Result.Moved.Num() > 0)
	{
		PickedCorps.Reset();
		for (const FCorpsMove& Ashore : Result.Moved)
		{
			PickedCorps.Add(Ashore.CorpsId);
		}
		ArmyRegion = RegionId;
	}
	bBySea = false;
	LaterOrders([this, RegionId, bTaken = Result.bTaken, Note = Result.Note]()
	{
		SelectRegion(bTaken ? RegionId : ArmyRegion);
		Notify(Note, 9.0);
	});
}

void ACampaignPlayerController::CloseWarPrompt()
{
	const bool bBack = WarPrompt.bFromOffice;
	if (WarPrompt.bApproach && Map.IsValid())
	{
		// (the planned road goes with the plan)
		Map->SetRoute(FVector::ZeroVector, TArray<int32>());
		RouteTarget = -3;
	}
	WarPrompt = FWarPrompt();
	if (bBack)
	{
		OpenDiplomacy();
	}
}

void ACampaignPlayerController::ShowWar(const FCampaignView& View, const TArray<FCorpsMove>& Marches, const FVector* CarriedFrom, bool bPictureFirst)
{
	StormFavourKey.Reset(); // (something was ordered: the staff's forecast of a storm is asked afresh for the army in hand)
	THEATER_SPEED_SCOPE(ShowWar);
	const double ShowBegan = FPlatformTime::Seconds();
	if (Map.IsValid())
	{
		Map->LayInParts(bPictureFirst && SpreadsRest()); // (tc.Speed.RestSpread: what one part would do and a later one do over waits for the later one)
		if (!Map->HasLand())
		{
			// The rivers and railways the rules know, laid on the table the first time the war is shown.
			if (FCampaignSession* Session = GetSession())
			{
				Map->SetLand(Session->Land());
			}
		}
		if (!Map->HasTowns())
		{
			if (FCampaignSession* Session = GetSession())
			{
				Map->SetTowns(Session->Towns());
			}
		}
		Map->SetTownPlots(View.PageIds.Contains(TEXT("towns"))); // (the cities keep ground open for their owner's buildings only where the rules have such)
		// (Ink that spreads is for ground that changes hands as the months go by. A campaign begun, or a saved one
		// taken up, lays the table out as it stands: with ink, every province that had changed hands since 1939
		// seeped in at once when a campaign of 1941 was opened.)
		Map->SetInkAllowed(TurnLaid >= 0 && HumanLaid == View.Human && (View.Turn == TurnLaid || View.Turn == TurnLaid + 1));
		TurnLaid = View.Turn;
		{
			// (A guard, 18 November 2026. Rules Version 85 read 339 provinces more than the table drew, and an army
			// that marched into one of them was nowhere to be seen; nothing said so. The rules' picture holds one
			// holder for every province they know: if that is more than the table has, it is said once, as an error,
			// so that the picture check stops on it. (Fewer is as it should be: a history scenario's rules know
			// Europe's 375 alone, and the world beyond them is the table's backdrop.)
			// (Release 2, the far side: the Pacific thread's audit, 25 November 2026.) The other way round is said too,
			// when the rules know a wider world than Europe's own and the table draws a wider one still: the far side
			// switched on for the table (stage.json "far") with a rules bundle not built for it draws 2,067 provinces
			// while the rules play 915, and Asia stands painted with nobody in it. A rules picture of Europe's own
			// provinces and no more is still as it should be.)
			static int32 SaidFor = -1;
			const int32 Known = View.RegionHolder.Num(), Drawn = Map->GetData().Regions.Num(), Own = Map->GetData().FirstBeyond;
			if (Known > Drawn && SaidFor != Known)
			{
				SaidFor = Known;
				UE_LOG(LogTheater, Error, TEXT("The rules know %d provinces and the table draws %d: an army in a province the table does not have cannot be seen. The map files the table reads are not the ones the rules were built from."), Known, Drawn);
			}
			else if (Known < Drawn && Own > 0 && Known > Own && SaidFor != Known)
			{
				SaidFor = Known;
				UE_LOG(LogTheater, Error, TEXT("The rules know %d provinces and the table draws %d: the table has a wider world than the rules play, and the ground beyond theirs is painted with nobody on it. The whole world is laid on the table (the map row under OPTIONS, the ship list's default, stage.json far, or -TheaterFar beside -TheaterWorld) and the rules' bundle was not built for it."), Known, Drawn);
			}
		}
		HumanLaid = View.Human;
		Map->SetHolders(View.RegionHolder, View.League, View.RegionOwner, View.SiegePaint);
		// (Speed, 22 December 2026, tc.Speed.MonthQuick: where the rest of the table follows a frame later, a new month's
		// snow, woods and ice have a frame of their own between the armies and the rest. An order changes no month, and adds none.)
		const bool bSeasonApart = bPictureFirst && TheaterSpeed::MonthQuick() && Map->IsSeasonDue(View.Turn);
		if (bSeasonApart)
		{
			Later([this]()
			{
				const FCampaignView* Laid = GetRestView();
				if (Laid && Map.IsValid())
				{
					const double Began = FPlatformTime::Seconds();
					Map->SetSeason(Laid->Turn);
					NoteMonthPart(TEXT("the season"), Began);
				}
			});
		}
		else
		{
			Map->SetSeason(View.Turn);
		}
		Map->ShowArmies(View, Marches, CarriedFrom);
		Map->ShowAgents(View); // (ruling 153: after the armies, whose bases an agent stands clear of)
		if (AgentInHand != INDEX_NONE && !GetAgentInHand())
		{
			PutDownAgent(); // (caught, or retired, while in hand)
		}
	}
	// (Speed, b414 mark 1; the speed detective's "change the picture first".) After an order, the ground's new holders
	// and the armies where they now stand are the press's own picture; the works, the scars, the front line, the haze
	// and the rest follow a frame later.
	NoteMonthPart(TEXT("the ground and the armies"), ShowBegan);
	// (tc.Speed.RestSpread: what an older picture still owes is this one's to lay, from its first part)
	++RestLaying;
	RestNext = 0;
	RestStop = INDEX_NONE;
	if (bPictureFirst)
	{
		Later([this, Laying = RestLaying]() { ShowRestStep(Laying); });
	}
	else
	{
		ShowWarRest(View);
	}
}

void ACampaignPlayerController::ShowWarRest(const FCampaignView& View)
{
	THEATER_SPEED_SCOPE(ShowWarRest);
	for (int32 Part = 0; Part < RestParts; ++Part)
	{
		ShowRestPart(View, Part);
	}
}

bool ACampaignPlayerController::SpreadsRest() const
{
	return CVarRestSpread.GetValueOnGameThread() != 0 && !bScripted && CVarPictureFirst.GetValueOnGameThread() != 0;
}

const FCampaignView* ACampaignPlayerController::GetRestView() const
{
	if (Month.Steps.IsValidIndex(RestStop))
	{
		return &Month.Steps[RestStop].View;
	}
	const FCampaignSession* Now = GetSession();
	return Now ? &Now->GetView() : nullptr;
}

void ACampaignPlayerController::ShowRestStep(uint32 Laying)
{
	const FCampaignView* View = GetRestView();
	if (!View)
	{
		return;
	}
	if (!SpreadsRest())
	{
		// (all of it in this frame, whatever has been laid of it: as before the switch)
		ShowWarRest(*View);
		return;
	}
	if (Laying != RestLaying)
	{
		return; // (a newer picture has been laid since: at once, or with a step of its own to come, after its season)
	}
	// (what is left goes on in the next frame, before anything that was to come after it)
	const auto GoOn = [this, Laying]() { Afterwards.Insert(TFunction<void()>([this, Laying]() { ShowRestStep(Laying); }), 0); };
	if (RestNext < RestParts && Map.IsValid() && Map->DrawsBordersNow() && RestWaited != GFrameCounter)
	{
		// (The borders a month's end put off are drawn later in this very frame, 50 to 75 ms on the whole world: no part
		// beside them. Once in a frame, so that FinishAnswer, which runs the whole list out in one, goes on.)
		RestWaited = GFrameCounter;
		GoOn();
		return;
	}
	THEATER_SPEED_SCOPE(ShowWarRest);
	const double Began = FPlatformTime::Seconds();
	while (RestNext < RestParts)
	{
		const int32 Part = RestNext++;
		ShowRestPart(*View, Part);
		if (RestNext < RestParts && FPlatformTime::Seconds() - Began >= RestFrame)
		{
			GoOn();
			return;
		}
	}
}

void ACampaignPlayerController::ShowRestPart(const FCampaignView& View, int32 Part)
{
	const double Began = FPlatformTime::Seconds();
	const TCHAR* Name = TEXT("");
	if (Part > 0 && !Map.IsValid())
	{
		return;
	}
	switch (Part)
	{
	case 0:
		Name = TEXT("the towns' standing");
		// ---- (release 2, tc.Map.TownStanding; Brian, 16 December 2026: "its hard to see the size or value of a city")
		if (WantsTownRows()) // (release 2, tc.Map.FactorySign and tc.Map.BigWorks count the factories from the same rows)
		{
			NoteTownStanding(View); // (the rules' list of towns once a month; the standings again from it and the view's damage)
		}
		// ---- (end release 2)
		break;
	case 1:
		Name = TEXT("the bridges");
		Map->ShowWorks(View.BridgesDown, View.RailsCut);
		break;
	case 2:
		Name = TEXT("the scars");
		Map->ShowCuts(View.Cuts);
		Map->ShowCivic(View.Civic);
		Map->ShowScars(View.Scars);
		Map->ShowSieges(View.Sieges);
		Map->ShowBombed(View.Bombed);
		Map->ShowWorksLeft(View.WorksLeft);
		break;
	case 3:
		Name = TEXT("the ruins");
		Map->ShowWrecked(View.Wrecked);
		break;
	case 4:
		Name = TEXT("the lights");
		Map->SetWarAtNight(View.Blackout, View.Fronts);
		break;
	case 5:
		Name = TEXT("the front line");
		Map->ShowFrontLine(View.Wars, View.Human);
		break;
	case 6:
	{
		Name = TEXT("the works");
		Map->ShowWrecks(View.Wrecks, View.Turn);
		Map->ShowIdle(View.Cold);
		Map->ShowPrizes(View.Prizes);
		// (Speed, 22 December 2026, tc.Speed.MonthQuick: the works and the airfields are one model of 83,000 points, and in most
		// months it was built twice over or three times: for what is going up, for what stands, and for the fields in use. The
		// first and the last are told before it is built, and it is built once.)
		const bool bStandOnce = TheaterSpeed::MonthQuick() && View.RegionWorks.Num() > 0;
		Map->ShowWorksGoing(View.Going, !bStandOnce);
		if (bStandOnce)
		{
			Map->UseAirfields(View.Airfields, false);
		}
		Map->ShowBuildings(View.RegionWorks);
		Map->ShowAirfieldSigns(View.Airfields);
		break;
	}
	case 7:
		Name = TEXT("the supply");
		Map->ShowLanes(View.Lanes);
		Map->ShowColumns(View.Columns, View.Dumps); // (release 2, columns.ts and logistics.ts: none while the columns are off)
		break;
	case 8:
		Name = TEXT("the bargains");
		BargainLayer::ShowOnMap(this); // R2 bargains hook: a neutral's bargains and the legions, read once for each new picture (nothing while both rules are off)
		Map->ShowFreeCapitals(View.FreeCapitals);
		break;
	case 9:
		Name = TEXT("the haze");
		Map->ShowShroud(View.Unseen, View.Glimpsed);
		break;
	case 10:
		Name = TEXT("the rivers");
		Map->LayRiverInksOwed(); // (tc.Speed.RestSpread: once, for the season's ice and the haze together; nothing with it off)
		break;
	case 11:
		Name = TEXT("the mud");
		Map->ShowMud(View.bMud ? View.WeatherGround : TArray<int32>());
		break;
	case 12:
		Name = TEXT("the sky");
		Map->ShowSkies(View.Skies); // (release 2, weather.ts: none with the weather off)
		if (Map->AreSidesShown())
		{
			Map->ShowSides(true, View.RegionStanding); // ground that has changed sides changes colour
		}
		break;
	default:
		return;
	}
	NoteMonthPart(Name, Began, true);
}

void ACampaignPlayerController::NoteMonthPart(const TCHAR* Name, double Began, bool bRest)
{
	if (!MonthLaid.bOn)
	{
		return;
	}
	const double Took = (FPlatformTime::Seconds() - Began) * 1000.0;
	FMonthFrame& Frame = MonthLaid.Frame;
	Frame.bRest |= bRest;
	if (Frame.Part == nullptr || Took > Frame.PartTook)
	{
		Frame.Part = Name;
		Frame.PartTook = Took;
	}
}

void ACampaignPlayerController::TellMonthLaid()
{
	const double Now = FPlatformTime::Seconds();
	if (MonthLaid.bOn)
	{
		// (the frame just over, from its PlayerTick to this one: what it was held for, whichever thread held it)
		MonthLaid.Frame.Took = (Now - FrameBegan) * 1000.0;
		MonthLaid.Frames.Add(MonthLaid.Frame);
		MonthLaid.Frame = FMonthFrame();
		if (Afterwards.Num() == 0)
		{
			MonthLaid.bOn = false;
			double All = 0.0;
			int32 Rest = 0, Longest = INDEX_NONE;
			FString Each;
			for (int32 Index = 0; Index < MonthLaid.Frames.Num(); ++Index)
			{
				const FMonthFrame& Frame = MonthLaid.Frames[Index];
				All += Frame.Took;
				if (Frame.bRest)
				{
					++Rest;
					if (Longest == INDEX_NONE || Frame.Took > MonthLaid.Frames[Longest].Took)
					{
						Longest = Index;
					}
				}
				Each += FString::Printf(TEXT("%s%.0f (%s %.0f)"), Index > 0 ? TEXT(", ") : TEXT(""), Frame.Took, Frame.Part ? Frame.Part : TEXT("the save"), Frame.PartTook);
			}
			const FMonthFrame Worst = Longest == INDEX_NONE ? FMonthFrame() : MonthLaid.Frames[Longest];
			UE_LOG(LogTheater, Log, TEXT("%s laid on the table, tc.Speed.RestSpread %d: the rest of the table in %d frames, the longest %.0f ms (%s %.0f); all of it %d frames, %.0f ms: %s"),
				MonthLaid.bStop ? TEXT("A stop of the tour") : TEXT("A month"), SpreadsRest() ? CVarRestSpread.GetValueOnGameThread() : 0, Rest, Worst.Took, Worst.Part ? Worst.Part : TEXT("nothing"), Worst.PartTook, MonthLaid.Frames.Num(), All, *Each);
		}
	}
	FrameBegan = Now;
}

namespace
{
	FString Thousands(int32 Number)
	{
		return FText::AsNumber(Number).ToString();
	}

	/**
	 * The corps of one side of a battle: each one's name, and its figures, which never fold. After the battle the
	 * figures say what it cost and what became of them. (The UI director, check 19: the card sets the two on one line
	 * where they fit, and the name over its figures where they do not; the dot stands only between facts on one line.)
	 */
	TArray<FRosterLine> RosterOf(const TArray<FBattleUnit>& Units, bool bAfter)
	{
		TArray<FRosterLine> Roster;
		for (const FBattleUnit& Unit : Units)
		{
			FRosterLine& Row = Roster.AddDefaulted_GetRef();
			Row.Name = Unit.Name;
			// A corps not identified has no arm and no numbers to give.
			TArray<FString> Facts;
			if (!Unit.Kind.IsEmpty())
			{
				Facts.Add(FString::Printf(TEXT("%s, %d division%s"), *FCampaignMapData::CorpsKindLabel(Unit.Kind), Unit.Divisions, Unit.Divisions == 1 ? TEXT("") : TEXT("s")));
			}
			if (bAfter)
			{
				Facts.Add(Unit.Fate.IsEmpty() ? FString::Printf(TEXT("lost %s"), *Thousands(Unit.Lost)) : FString::Printf(TEXT("lost %s, %s"), *Thousands(Unit.Lost), *Unit.Fate));
			}
			else if (Unit.Men > 0)
			{
				Facts.Add(FString::Printf(TEXT("%s men"), *Thousands(Unit.Men)));
			}
			Row.Figures = FString::Join(Facts, TEXT(" \u00B7 "));
		}
		return Roster;
	}

	/** The same corps as plain text, a line each, for anything that reads the card as words. */
	FString ListUnits(const TArray<FRosterLine>& Roster)
	{
		TArray<FString> Lines;
		for (const FRosterLine& Row : Roster)
		{
			Lines.Add(Row.Figures.IsEmpty() ? Row.Name : Row.Name + TEXT(" \u00B7 ") + Row.Figures);
		}
		return FString::Join(Lines, TEXT("\n"));
	}

	FString SeniorGeneral(const TArray<FBattleUnit>& Units)
	{
		for (const FBattleUnit& Unit : Units)
		{
			if (!Unit.General.IsEmpty())
			{
				return Unit.General;
			}
		}
		return FString();
	}

	/**
	 * (The UI director, 17 November, on Version 84.3.) The chance of taking a place, on the card's odds line: at the
	 * ends of the scale in words, never "about 100%" or "about 0%". The bridge says the row of everyone in reach the
	 * same way (chanceTo), and both follow the browser's endSaid (Rules 84.3.1): bNamed where the line has already
	 * named the staff ("The staff's estimate: ...").
	 */
	FString ChanceTo(const FString& Words, const FString& Place, bool bNamed = false)
	{
		if (Words == TEXT("about 100%"))
		{
			return bNamed ? TEXT("they are sure of it") : TEXT("your staff is sure of it");
		}
		if (Words == TEXT("about 0%"))
		{
			return bNamed ? TEXT("they give it no chance") : TEXT("your staff gives it no chance");
		}
		return FString::Printf(TEXT("%s to take %s"), *Words, *Place);
	}

	FString StrengthLine(const TArray<FBattleUnit>& Units)
	{
		int32 Divisions = 0, Men = 0, Unknown = 0;
		for (const FBattleUnit& Unit : Units)
		{
			Divisions += Unit.Divisions;
			Men += Unit.Men;
			Unknown += Unit.Kind.IsEmpty() || Unit.Men <= 0 ? 1 : 0;
		}
		if (Unknown > 0)
		{
			return CampaignText::Phrases(FString::Printf(TEXT("%d corps  \u00B7  strength not known"), Units.Num()));
		}
		return CampaignText::Phrases(FString::Printf(TEXT("%d corps  \u00B7  %d division%s  \u00B7  %s men"), Units.Num(), Divisions, Divisions == 1 ? TEXT("") : TEXT("s"), *Thousands(Men)));
	}
}

namespace
{
	/**
	 * The Battle Ticket as text: every line of it, and the lines that matter most, which a long ticket opens folded to.
	 * (The UI director's review of build 1628: no dashes in the game's words; a line's parts join with the game's own dot.)
	 */
	void WriteTicket(const TArray<FTicketLine>& Ticket, FFaceOff& Out)
	{
		// (He has read your book, release 2, foreseen.ts: its two lines, "Your habit" the warning one failed attack ahead
		// and "Expected" the defence waiting for him, are among the lines that matter most. A warning folded away behind
		// SHOW ALL LINES warns nobody. Neither line is ever on a ticket while that rule is off.)
		// (Release 2, the Mac's pictures of 23 and 24 December 2026.) So are the lines that answer an order of the
		// player's own: radio silence, and the surprise it was kept for or why there is none (radiosilence.ts), the storm an army waited for
		// (stormwait.ts), and after the battle what the prisoners say (spychecks.ts). They were folded away, and the card
		// never told the player that the month's waiting had paid. Each is on a ticket only when its order was given.
		// (The same day, the land battle testers' SCREENS8-1.) And tired troops, which are on it only when a side is tired.
		static const TCHAR* const Key[] = { TEXT("Forces"), TEXT("Troops"), TEXT("Dug in"), TEXT("Supply"), TEXT("Earlier attacks"), TEXT("Weight of attack"), TEXT("Your habit"), TEXT("Expected"),
			TEXT("Radio silence"), TEXT("Surprise"), TEXT("No surprise yet"), TEXT("Under the storm"), TEXT("Prisoners talk"), TEXT("Rest") };
		TArray<FString> Lines, Main;
		for (const FTicketLine& Line : Ticket)
		{
			const FString Text = Line.Effect.IsEmpty()
				? FString::Printf(TEXT("%s:  %s"), *Line.Label, *Line.Value)
				: FString::Printf(TEXT("%s:  %s  \u00B7  %s"), *Line.Label, *Line.Value, *Line.Effect);
			Lines.Add(Text);
			for (const TCHAR* Label : Key)
			{
				if (Line.Label == Label)
				{
					Main.Add(Text);
					break;
				}
			}
		}
		Out.Ticket = FText::FromString(FString::Join(Lines, TEXT("\n")));
		Out.TicketKey = FText::FromString(FString::Join(Main, TEXT("\n")));
		Out.TicketLines = Lines.Num();
		// (a ticket of a few lines is short enough as it is)
		Out.TicketHidden = Lines.Num() > 8 && Main.Num() > 0 ? Lines.Num() - Main.Num() : 0;
	}
}

void ACampaignPlayerController::OpenFaceOff(int32 RegionId, bool bOpening, const FAttackPreview* Given)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid())
	{
		return;
	}
	// (Given: the forecast is already in hand: the assault a march on a guarded town ends in.)
	const FAttackPreview Preview = Given ? *Given : Session->PreviewAttack(PickedCorps, RegionId, bOpening);
	if (Preview.bValid && Preview.Attackers.Num() > 0)
	{
		// the two sides are drawn up (and where the pick cannot go, the card only turns over)
		CampaignSounds::Play(this, Preview.Alone.IsEmpty() ? TEXT("drums") : TEXT("click"), 0.6f);
	}
	if (!Preview.Refused.IsEmpty())
	{
		Notify(Preview.Refused, 8.0); // they stand on a neutral's ground: war must be declared on it first
		return;
	}
	if (!Preview.bValid || Preview.Attackers.Num() == 0)
	{
		Notify(TEXT("None of the corps in hand stands next to that ground with a move left to attack it."));
		return;
	}
	const FCampaignMapData& Data = Map->GetData();
	const FCampaignView& View = Session->GetView();
	const FCampaignNation* Ours = Data.FindNation(View.Human);
	const FString TheirTag = Preview.Defenders.Num() > 0 ? Preview.Defenders[0].Nation : (View.RegionHolder.IsValidIndex(RegionId) ? View.RegionHolder[RegionId] : FString());
	const FCampaignNation* Theirs = Data.FindNation(TheirTag);
	const FString Place = Data.Regions.IsValidIndex(RegionId) ? Data.Regions[RegionId].Name : FString();

	if (bOpening && Preview.PickedIds.Num() > 0 && Preview.Ids.Num() > 0)
	{
		// (Version 63) Everyone the roads will carry makes a better attack of it than the corps in hand: the staff has
		// brought them in. The corps that were in hand are remembered, for the button that goes back to them and for
		// the attack being called off.
		if (PickedBeforeMass.Num() == 0)
		{
			PickedBeforeMass = PickedCorps;
		}
		PickedCorps = Preview.Ids;
	}
	FaceOff = FFaceOff();
	FaceOff.bVisible = true;
	FaceOffSince = FPlatformTime::Seconds();
	FaceOff.Region = RegionId;
	FaceOff.bWidened = PickedBeforeMass.Num() > 0;
	FaceOff.Opened = FText::FromString(!Preview.Opened.IsEmpty() ? Preview.Opened
		: FaceOff.bWidened ? FString(TEXT("Every corps the roads will carry is going in.")) : FString());
	FaceOff.Cost = FText::FromString(FString::Join(Preview.Cost, TEXT("\n")));
	FaceOff.bSoften = Preview.bSoften;
	FaceOff.SoftenHead = FText::FromString(Preview.SoftenHead);
	FaceOff.SoftenDone = FText::FromString(Preview.SoftenDone);
	FaceOff.ProbeLabel = FText::FromString(Preview.ProbeLabel);
	FaceOff.ProbeText = FText::FromString(Preview.ProbeText);
	FaceOff.bProbeOk = Preview.bProbeOk;
	FaceOff.ProbeCorps = Preview.ProbeCorps;
	FaceOff.bBomb = Preview.bBomb;
	FaceOff.bBombOk = Preview.bBombOk;
	FaceOff.BombText = FText::FromString(Preview.BombText);
	FaceOff.BombOpen = Preview.BombOpen;
	FaceOff.bWaitStorm = Preview.bWaitStorm;
	FaceOff.bWaitStormOk = Preview.bWaitStormOk;
	FaceOff.WaitStormLabel = FText::FromString(Preview.WaitStormLabel);
	FaceOff.WaitStormText = FText::FromString(Preview.WaitStormText);
	FaceOff.WaitStormAct = Preview.WaitStormAct;
	FaceOff.Title = FText::FromString(FString::Printf(TEXT("The attack on %s"), *Place));
	{
		// An army with allied corps marching in it is named for all of them: "Germany and Slovakia".
		FString Named = Ours ? Ours->Name : View.Human;
		for (int32 Index = 0; Index < Preview.Allies.Num(); ++Index)
		{
			Named += (Index == Preview.Allies.Num() - 1 ? TEXT(" and ") : TEXT(", ")) + Preview.Allies[Index];
		}
		FaceOff.OurName = FText::FromString(Named);
	}
	FaceOff.TheirName = FText::FromString(Theirs ? Theirs->Name : TheirTag);
	FaceOff.OurColor = Ours ? FLinearColor(Ours->Color) : FLinearColor::Gray;
	FaceOff.TheirColor = Theirs ? FLinearColor(Theirs->Color) : FLinearColor::Gray;
	FaceOff.OurTag = View.Human;
	FaceOff.TheirTag = TheirTag;
	const FString OurGeneral = SeniorGeneral(Preview.Attackers), TheirGeneral = SeniorGeneral(Preview.Defenders);
	// (Ruled by the design director at 16:52 UTC on 17 November.) Where no general is named, the large line carries the
	// force's own name, as the map's flag and the province panel give it ("American army", "Mexican army"). A named
	// general takes the line back.
	auto ForceName = [](const FCampaignNation* Nation, const FString& Tag)
	{
		return FString::Printf(TEXT("%s army"), Nation && !Nation->Adjective.IsEmpty() ? *Nation->Adjective : *Tag);
	};
	FaceOff.OurGeneral = FText::FromString(OurGeneral.IsEmpty() ? ForceName(Ours, View.Human) : OurGeneral);
	FaceOff.TheirGeneral = FText::FromString(TheirGeneral.IsEmpty() ? ForceName(Theirs, TheirTag) : TheirGeneral);
	FaceOff.OurStrength = FText::FromString(StrengthLine(Preview.Attackers));
	FaceOff.TheirStrength = FText::FromString(StrengthLine(Preview.Defenders));
	FaceOff.Alone = FText::FromString(Preview.Alone);
	if (!Preview.Alone.IsEmpty())
	{
		// (The UI director, 17 November.) The corps picked, as they were picked, and the men among them who could take
		// the ground: none.
		int32 Divisions = 0;
		for (const FBattleUnit& Unit : Preview.Attackers)
		{
			Divisions += Unit.Divisions;
		}
		FaceOff.OurStrength = FText::FromString(CampaignText::Phrases(FString::Printf(TEXT("%d corps  \u00B7  %d division%s  \u00B7  0 men taking ground"),
			Preview.Attackers.Num(), Divisions, Divisions == 1 ? TEXT("") : TEXT("s"))));
	}
	FaceOff.OurRoster = RosterOf(Preview.Attackers, false);
	FaceOff.TheirRoster = RosterOf(Preview.Defenders, false);
	FaceOff.OurUnits = FText::FromString(ListUnits(FaceOff.OurRoster));
	FaceOff.TheirUnits = FText::FromString(ListUnits(FaceOff.TheirRoster));
	FaceOff.Balance = Preview.Attack + Preview.Defence > 0.0f ? Preview.Attack / (Preview.Attack + Preview.Defence) : 0.5f;
	FaceOff.Prize = FText::FromString(Preview.Prize);
	if (!Preview.Alone.IsEmpty())
	{
		// (the pick cannot go: there is no forecast, and the foot says why)
	}
	else if (Preview.bExact)
	{
		FString Odds = Preview.Odds >= 1.0f
			? FString::Printf(TEXT("Odds of %.1f to 1 in your favor"), Preview.Odds)
			: FString::Printf(TEXT("Odds of %.1f to 1 against you"), 1.0f / FMath::Max(Preview.Odds, 0.01f));
		// (the chance is "sure" only when the attack cannot fail, and said in words at the ends of the scale)
		if (!Preview.ChanceWords.IsEmpty())
		{
			Odds += TEXT("  \u00B7  ") + ChanceTo(Preview.ChanceWords, Place);
		}
		else if (Preview.ChancePct >= 0)
		{
			Odds += TEXT("  \u00B7  ") + ChanceTo(FString::Printf(TEXT("about %d%%"), Preview.ChancePct), Place);
		}
		FaceOff.OddsLine = FText::FromString(CampaignText::Phrases(Odds));
	}
	else
	{
		// The defenders are not all identified: the staff give the odds as a band that holds the truth.
		FString Odds = TEXT("The staff's estimate: ") + CampaignText::OddsBetween(Preview.OddsLow, Preview.OddsHigh);
		if (!Preview.ChanceWords.IsEmpty())
		{
			// (Version 63: a band too wide to plan on is given as the staff's best guess with its limits)
			Odds += TEXT("  \u00B7  ") + ChanceTo(Preview.ChanceWords, Place, /*bNamed*/ true);
		}
		else if (Preview.ChancePctLow >= 0 && Preview.ChancePctHigh >= 0)
		{
			Odds += TEXT("  \u00B7  ") + (Preview.ChancePctLow == Preview.ChancePctHigh
				? ChanceTo(FString::Printf(TEXT("about %d%%"), Preview.ChancePctLow), Place, /*bNamed*/ true)
				: FString::Printf(TEXT("%d to %d%% to take %s"), Preview.ChancePctLow, Preview.ChancePctHigh, *Place));
		}
		FaceOff.OddsLine = FText::FromString(CampaignText::Phrases(Odds));
		// (Version 84: where WHAT YOU FACE says what is not scouted, it says it once. The staff's longer note stands
		// only on a card with no such block, as in a history campaign.)
		if (!Preview.Note.IsEmpty() && Preview.Face.Num() == 0)
		{
			FaceOff.Prize = FText::FromString(Preview.Note + (Preview.Prize.IsEmpty() ? FString() : TEXT("\n") + Preview.Prize));
		}
	}

	if (Preview.Alone.IsEmpty() && !Preview.OddsSaid.IsEmpty())
	{
		// (Release 2, the intelligence report.) The odds turn on corps that are only reported: both chances, not one.
		FaceOff.OddsLine = FText::FromString(CampaignText::Phrases(Preview.OddsSaid));
	}

	// The Battle Ticket: what the campaign map says about this fight, and what each thing does in it.
	WriteTicket(Preview.Lines, FaceOff);
	// Where more corps stand in reach than were picked: what the attack could be, and a button to make it so.
	FaceOff.Mass = FText::FromString(Preview.Mass);
	FaceOff.Face = Preview.Face; // (Version 84; ruling 174)
	FaceOff.bLongShot = Preview.VerdictTone == TEXT("loss");
	FaceOff.MassIds = Preview.MassIds;
	// (Release 2, leftempty.ts; the campaign playtest of 24 December 2026: Flanders was won and Antwerp, emptied for it,
	// lost the same month.) What this attack would leave empty behind it, in the rules' words, and the guard that could stay.
	FaceOff.Empties = FText::FromString(Preview.Empties);
	FaceOff.bEmptiesRed = Preview.bEmptiesRed;
	FaceOff.EmptiesGuard = FText::FromString(Preview.EmptiesGuard);
	FaceOff.EmptiesLabel = FText::FromString(Preview.EmptiesLabel);
	FaceOff.GuardIds = Preview.GuardIds;
}

void ACampaignPlayerController::RowHandBack()
{
	if (!bRowHand)
	{
		return;
	}
	bRowHand = false;
	if (ArmyRegion != INDEX_NONE)
	{
		PickUpArmyIn(ArmyRegion);
	}
}

void ACampaignPlayerController::OpenFaceOffAside(int32 RegionId, bool bWiden)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid())
	{
		return;
	}
	bRowHand = !bWiden;
	if (bScripted || !TheaterSpeed::CardAside() || IsAnswering() || PickedCorps.Num() == 0)
	{
		OpenFaceOff(RegionId, bWiden); // (at once, as before: a run's steps and pictures, or the rules busy with an order)
		if (!FaceOff.bVisible)
		{
			RowHandBack();
		}
		return;
	}
	// (Speed, the UI director's bar of 22 November 2026: every press answers within a tenth of a second. In map run 7
	// the forecast took 150 ms of the press's frame.) The card stands now, named, in the two sides' colours, the staff
	// at work on the odds; the forecast, with the staff's widening, is worked out on the rules' own thread and fills it
	// a frame or a few later. SEND THEM IN takes no press until it has (the rules are answering), and CALL IT OFF does.
	const FCampaignMapData& Data = Map->GetData();
	const FCampaignView& View = Session->GetView();
	const FCampaignNation* Ours = Data.FindNation(View.Human);
	const FString TheirTag = View.RegionHolder.IsValidIndex(RegionId) ? View.RegionHolder[RegionId] : FString();
	const FCampaignNation* Theirs = Data.FindNation(TheirTag);
	const FString Place = Data.Regions.IsValidIndex(RegionId) ? Data.Regions[RegionId].Name : FString();
	FaceOff = FFaceOff();
	FaceOff.bVisible = true;
	FaceOff.bPending = true;
	FaceOffSince = FPlatformTime::Seconds();
	FaceOff.Region = RegionId;
	FaceOff.Title = FText::FromString(FString::Printf(TEXT("The attack on %s"), *Place));
	FaceOff.OurName = FText::FromString(Ours ? Ours->Name : View.Human);
	FaceOff.TheirName = FText::FromString(Theirs ? Theirs->Name : TheirTag);
	FaceOff.OurColor = Ours ? FLinearColor(Ours->Color) : FLinearColor::Gray;
	FaceOff.TheirColor = Theirs ? FLinearColor(Theirs->Color) : FLinearColor::Gray;
	FaceOff.OurTag = View.Human;
	FaceOff.TheirTag = TheirTag;
	FaceOff.OddsLine = FText::FromString(TEXT("The staff are working out the odds..."));
	const TWeakObjectPtr<ACampaignPlayerController> Self(this);
	const TArray<int32> Hand = PickedCorps;
	Session->PreviewAside(Hand, RegionId, bWiden, true, [Self, RegionId, Hand, bWiden](const FAttackPreview& Preview)
	{
		ACampaignPlayerController* Me = Self.Get();
		if (!Me || !Me->FaceOff.bVisible || !Me->FaceOff.bPending || Me->FaceOff.Region != RegionId)
		{
			return; // (called off, or another card stands: this forecast is not wanted)
		}
		Me->FaceOff.bVisible = false;
		if (Me->PickedCorps != Hand)
		{
			Me->OpenFaceOff(RegionId, bWiden); // (the pick changed under the card: its forecast is asked again, at once)
			return;
		}
		Me->OpenFaceOff(RegionId, bWiden, &Preview); // (and where the forecast refuses, the card goes and the reason is said)
		if (!Me->FaceOff.bVisible)
		{
			Me->RowHandBack();
		}
	});
}

void ACampaignPlayerController::OpenGateBox(int32 GateId)
{
	FCampaignSession* Session = GetSession();
	if (!Session || GateId == INDEX_NONE)
	{
		return;
	}
	const FGateAsk Ask = Session->AskGate(GateId);
	if (!Ask.bOk)
	{
		if (!Ask.Why.IsEmpty())
		{
			Notify(Ask.Why, 6.0); // (only its holder can shut it; or it is not his month)
		}
		return;
	}
	WarPrompt = FWarPrompt();
	WarPrompt.bVisible = true;
	WarPrompt.bGate = true;
	WarPrompt.Gate = GateId;
	WarPrompt.bGateShut = Ask.Order == TEXT("shut");
	WarPrompt.Tag = Ask.Holder;
	WarPrompt.Title = FText::FromString(Ask.Question);
	// The price stands above the button: whose trade stops or goes the long way round, his own first, a row each.
	FString Body = Ask.Lead + TEXT("\n\n") + Ask.Heading.ToUpper();
	if (Ask.Rows.Num() == 0)
	{
		Body += TEXT("\n") + Ask.None;
	}
	for (int32 Index = 0; Index < Ask.Rows.Num(); ++Index)
	{
		// (past six rows, the first five and a count)
		if (Ask.Rows.Num() > 6 && Index >= 5)
		{
			Body += FString::Printf(TEXT("\n\u00B7 and %d more"), Ask.Rows.Num() - 5);
			break;
		}
		Body += TEXT("\n\u00B7 ") + Ask.Rows[Index];
	}
	if (!Ask.Total.IsEmpty())
	{
		Body += TEXT("\n") + Ask.Total;
	}
	if (!Ask.ResentHeading.IsEmpty() && Ask.Resent.Num() > 0)
	{
		// (Ruling 177(a).) The second tally: the countries at peace whose trade it turns back, and what each will think of it.
		Body += TEXT("\n\n") + Ask.ResentHeading.ToUpper();
		for (int32 Index = 0; Index < Ask.Resent.Num(); ++Index)
		{
			if (Ask.Resent.Num() > 6 && Index >= 5)
			{
				Body += FString::Printf(TEXT("\n\u00B7 and %d more"), Ask.Resent.Num() - 5);
				break;
			}
			Body += TEXT("\n\u00B7 ") + Ask.Resent[Index];
		}
		if (!Ask.ResentNote.IsEmpty())
		{
			Body += TEXT("\n") + Ask.ResentNote;
		}
	}
	WarPrompt.Body = FText::FromString(Body);
	WarPrompt.Confirm = FText::FromString(Ask.Yes.ToUpper());
	WarPrompt.Cancel = FText::FromString(Ask.No.ToUpper());
	CampaignSounds::Play(this, TEXT("click"), 0.6f);
}

bool ACampaignPlayerController::OpenMarchCard(int32 RegionId, FString& OutSays, FString* OutMeets)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid())
	{
		return false;
	}
	const FAttackPreview Preview = Session->PreviewTake(PickedCorps, RegionId);
	if (!Preview.bValid)
	{
		return false; // a plain march
	}
	OutSays = Preview.MarchLine;
	if (OutMeets)
	{
		*OutMeets = Preview.Meets;
	}
	if (Preview.Meets != TEXT("guard") || !Preview.bForecast || Preview.Attackers.Num() == 0)
	{
		return false; // (ruling 178(a): a march that risks nothing gets no card and no yes)
	}
	OpenFaceOff(RegionId, false, &Preview);
	if (!FaceOff.bVisible)
	{
		return false;
	}
	DressSiegeCard(Preview, RegionId);
	FaceOff.bMarch = true;
	return true;
}

bool ACampaignPlayerController::OpenSortieCard(int32 RegionId)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || RegionId == INDEX_NONE)
	{
		return false;
	}
	const FAttackPreview Preview = Session->PreviewSally(RegionId);
	if (!Preview.Refused.IsEmpty())
	{
		Notify(Preview.Refused, 8.0); // (one sortie a town a month, nobody fit to go: the rules' own sentence)
		return false;
	}
	if (!Preview.bValid || Preview.Attackers.Num() == 0)
	{
		Notify(TEXT("No garrison of yours is shut in here by an army round its town."), 6.0);
		return false;
	}
	PickedBeforeMass.Reset();
	OpenFaceOff(RegionId, false, &Preview);
	if (!FaceOff.bVisible)
	{
		return false;
	}
	const FString Town = Preview.Town.IsEmpty() ? (Map->GetData().Regions.IsValidIndex(RegionId) ? Map->GetData().Regions[RegionId].Name : FString()) : Preview.Town;
	FaceOff.bSally = true;
	FaceOff.bSoften = false; // (a sortie is not softened first: no probe, no bombers' row)
	FaceOff.bBomb = false;
	FaceOff.bWaitStorm = false; // (and it waits for no storm)
	FaceOff.Title = FText::FromString(FString::Printf(TEXT("The sortie from %s"), *Town));
	// (the forecast's line speaks of the siege, not of taking the town it already holds)
	{
		// (the line is set in phrases that do not break: the words are looked for as they were set)
		const FString Place = Map->GetData().Regions.IsValidIndex(RegionId) ? Map->GetData().Regions[RegionId].Name : Town;
		const FString Taken = FString::Printf(TEXT("to take %s"), *Place), Raised = TEXT("to raise the siege");
		FaceOff.OddsLine = FText::FromString(FaceOff.OddsLine.ToString().Replace(*CampaignText::Phrases(Taken), *CampaignText::Phrases(Raised)).Replace(*Taken, *Raised));
	}
	return true;
}

bool ACampaignPlayerController::OpenStormCard(int32 RegionId, bool bSayWhy, bool bOnArrival)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid())
	{
		return false;
	}
	const FAttackPreview Preview = Session->PreviewStorm(RegionId);
	if (!Preview.Refused.IsEmpty())
	{
		if (!bOnArrival)
		{
			Notify(Preview.Refused, 7.0); // (the rules will not have a storm this month, and say why)
		}
		return false;
	}
	if (!Preview.bValid || !Preview.bForecast || Preview.Attackers.Num() == 0 || (bOnArrival && Preview.Meets != TEXT("guard")))
	{
		if (bSayWhy)
		{
			Notify(TEXT("No army of yours stands round a town here that it could storm this month."), 6.0);
		}
		return false;
	}
	OpenFaceOff(RegionId, false, &Preview);
	if (!FaceOff.bVisible)
	{
		return false;
	}
	DressSiegeCard(Preview, RegionId);
	FaceOff.bStorm = true;
	FaceOff.bArrival = bOnArrival;
	return true;
}

void ACampaignPlayerController::DressSiegeCard(const FAttackPreview& Preview, int32 RegionId)
{
	const FString Town = Preview.Town.IsEmpty() ? (Map.IsValid() && Map->GetData().Regions.IsValidIndex(RegionId) ? Map->GetData().Regions[RegionId].Name : FString()) : Preview.Town;
	auto Odds = [&Town](float At, float Low, float High, bool bExact, const FString& ChanceWords)
	{
		FString Line = bExact ? (At >= 1.0f ? FString::Printf(TEXT("Odds of %.1f to 1 in your favor"), At) : FString::Printf(TEXT("Odds of %.1f to 1 against you"), 1.0f / FMath::Max(At, 0.01f)))
			: TEXT("The staff's estimate: ") + CampaignText::OddsBetween(Low, High);
		if (!ChanceWords.IsEmpty())
		{
			Line += TEXT("  \u00B7  ") + ChanceTo(ChanceWords, Town, /*bNamed*/ !bExact); // (the estimate's line names the staff)
		}
		return FText::FromString(CampaignText::Phrases(Line));
	};
	// (Rulings 177(b), 178(c) and 180: the order its own forecast favours is the lit one; the rules say which.)
	FaceOff.bFavourSiege = Preview.Favours != TEXT("storm");
	FaceOff.Title = FText::FromString(FString::Printf(TEXT("The assault on %s"), *Town));
	// The guard (or the garrison) stands where the enemy general's name stands, under the game's own name for it;
	// its strength under that as an army's is; and who they are.
	FaceOff.TheirGeneral = FText::FromString(Preview.GuardName.IsEmpty() ? FString::Printf(TEXT("Town guard of %s"), *Town) : Preview.GuardName);
	FaceOff.TheirStrength = FText::FromString(Preview.GuardLine);
	FaceOff.TheirUnits = FText::FromString(Preview.GuardWho);
	FaceOff.TheirRoster.Reset(); // (the guard is said in a sentence, not listed corps by corps)
	// Block 1 is SEND THEM IN's forecast (the card's own bar and odds), with its heading and its sentence.
	FaceOff.NowLabel = FText::FromString(Preview.NowLabel.IsEmpty() ? FString(TEXT("SEND THEM IN")) : Preview.NowLabel);
	FaceOff.NowSays = FText::FromString(Preview.NowSays);
	// Block 2 is headed by the no-risk button's words: a second forecast (the same assault a month later, made
	// ready), or the rules' one sentence on what waiting brings, or nothing.
	FaceOff.LaterLabel = FText::FromString(Preview.LaterLabel);
	FaceOff.LaterOdds = Preview.bLater ? Odds(Preview.LaterOdds, Preview.LaterOddsLow, Preview.LaterOddsHigh, Preview.bLaterExact, Preview.LaterChanceWords) : FText::GetEmpty();
	FaceOff.LaterSays = FText::FromString(Preview.bLater ? Preview.LaterSays : Preview.WaitSays);
	FaceOff.LaterBalance = Preview.bLater ? Preview.LaterOdds / (Preview.LaterOdds + 1.0f) : 0.5f;
	FaceOff.Prize = FText::FromString(Preview.Prize);
}

void ACampaignPlayerController::ConfirmMarch(bool bAssault)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || !FaceOff.bVisible || FaceOff.bResolved || IsAnswering() || !(FaceOff.bMarch || FaceOff.bStorm))
	{
		return;
	}
	if (bAssault)
	{
		ResolveAttack(); // the army marches in and goes at the town as it arrives, or the army round it storms
		return;
	}
	if (FaceOff.bStorm)
	{
		CloseFaceOff(); // KEEP UP THE SIEGE: nothing changes (ruling 182)
		return;
	}
	// LAY SIEGE FIRST: the army marches in and closes round the town. Nothing is risked this month. (The card is put
	// away at once; the march is answered on the rules' own thread: speed, b414 mark 1. See AfterSiege.)
	const int32 RegionId = FaceOff.Region;
	PickedBeforeMass.Reset();
	FaceOff.bVisible = false;
	const TWeakObjectPtr<ACampaignPlayerController> Self(this);
	Session->FightAside(TEXT("take"), PickedCorps, RegionId, false, !bScripted,
		[RegionId, bPlain = !bByRail && !bBySea, Adjective = HandAdjective()](const FAttackResult& Result)
		{
			return Result.Moved.Num() > 0 ? HandOf(Result.Moved, RegionId, RegionId, bPlain, Adjective) : FCampaignSession::FHandNext();
		},
		[Self, RegionId](const FAttackResult& Result)
		{
			if (ACampaignPlayerController* Me = Self.Get())
			{
				Me->AfterSiege(RegionId, Result);
			}
		});
}

void ACampaignPlayerController::AfterSiege(int32 RegionId, const FAttackResult& Result)
{
	FCampaignSession* Session = GetSession();
	if (!Session)
	{
		return;
	}
	if (Result.Moved.Num() == 0)
	{
		Notify(Result.Note.IsEmpty() ? FString(TEXT("They cannot get there this month.")) : Result.Note, 6.0);
		return;
	}
	ShowWar(Session->GetView(), Result.Moved, nullptr, true);
	CampaignSounds::Play(this, TEXT("stamp"), 0.7f);
	PickedCorps.Reset();
	for (const FCorpsMove& March : Result.Moved)
	{
		PickedCorps.Add(March.CorpsId);
	}
	ArmyRegion = RegionId;
	if (!Result.Note.IsEmpty())
	{
		Notify(Result.Note, 9.0);
	}
	LaterOrders([this, RegionId]()
	{
		SelectRegion(RegionId);
	});
}

void ACampaignPlayerController::SendEveryone()
{
	if (!FaceOff.bVisible || FaceOff.bResolved || IsAnswering() || FaceOff.MassIds.Num() == 0)
	{
		return;
	}
	// The corps in hand are remembered, and taken up again if the attack is called off.
	if (PickedBeforeMass.Num() == 0)
	{
		PickedBeforeMass = PickedCorps;
	}
	const int32 RegionId = FaceOff.Region;
	PickedCorps = FaceOff.MassIds;
	OpenFaceOff(RegionId);
}

// (Release 2, leftempty.ts; the campaign playtest of 24 December 2026.) LEAVE A GUARD: the corps the rules name stay
// where they stand, and the card is read again for the rest, so the chance he sees is the smaller attack's. The staff
// does not widen it again (the card opens as SEND EVERYONE's does), or it would bring the guard straight back.
void ACampaignPlayerController::LeaveGuard()
{
	if (!FaceOff.bVisible || FaceOff.bResolved || IsAnswering() || FaceOff.GuardIds.Num() == 0)
	{
		return;
	}
	// The corps in hand are remembered, and taken up again if the attack is called off.
	if (PickedBeforeMass.Num() == 0)
	{
		PickedBeforeMass = PickedCorps;
	}
	const int32 GuardedRegion = FaceOff.Region;
	const TArray<int32> GoWithoutGuard = FaceOff.GuardIds; // (a copy: opening the card writes FaceOff afresh)
	PickedCorps = GoWithoutGuard;
	OpenFaceOff(GuardedRegion);
	if (FaceOff.bVisible && FaceOff.bWidened)
	{
		FaceOff.Opened = FText::FromString(TEXT("The guard stays where it stands. The others go in.")); // (it read "Every corps the roads will carry is going in.")
	}
}

void ACampaignPlayerController::ProbeLine()
{
	FCampaignSession* Session = GetSession();
	if (!Session || !FaceOff.bVisible || FaceOff.bResolved || IsAnswering() || !FaceOff.bProbeOk || FaceOff.ProbeCorps == INDEX_NONE)
	{
		return;
	}
	const int32 RegionId = FaceOff.Region;
	FString Note;
	// (the corps in hand go with the order, so that the rules can say what the card read before the probe and after)
	FString Force;
	for (const int32 Id : PickedCorps)
	{
		Force += (Force.IsEmpty() ? TEXT("") : TEXT(".")) + FString::FromInt(Id);
	}
	const bool bProbed = Session->Act(FString::Printf(TEXT("probe:%d:%d:%s"), FaceOff.ProbeCorps, RegionId, *Force), RegionId, Note);
	CampaignSounds::Play(this, bProbed ? TEXT("field_gun") : TEXT("click"), 0.5f);
	if (!Note.IsEmpty())
	{
		Notify(Note, 9.0);
	}
	if (!bProbed)
	{
		return;
	}
	// It cost men and moves, and the corps it found are named now: the table and the card are read again.
	ShowWar(Session->GetView(), TArray<FCorpsMove>());
	// (The code checker, 17 November.) Where the staff has widened the attack the corps going in stand in several
	// provinces, and reading the tray again would cut the hand back to one of them while the card still said everyone goes.
	const TArray<int32> Going = PickedCorps;
	RefreshOrders();
	if (PickedBeforeMass.Num() > 0 || bRowHand)
	{
		PickedCorps = Going;
	}
	FaceOff.bVisible = false;
	OpenFaceOff(RegionId);
	if (!FaceOff.bVisible)
	{
		// (nobody in hand can attack any longer: the corps that were in hand before the staff widened the attack are in hand again)
		if (PickedBeforeMass.Num() > 0)
		{
			PickedCorps = PickedBeforeMass;
		}
		PickedBeforeMass.Reset();
		RowHandBack();
	}
}

void ACampaignPlayerController::BombLine()
{
	if (!FaceOff.bVisible || FaceOff.bResolved || IsAnswering() || !FaceOff.bBombOk || FaceOff.BombOpen.IsEmpty())
	{
		return;
	}
	const FString Door = FaceOff.BombOpen;
	const int32 RegionId = FaceOff.Region;
	CloseFaceOff(); // the attack is put by: it is ordered again when the bombers are back
	SelectRegion(RegionId);
	OpenPage(Door);
}

void ACampaignPlayerController::WaitForStorm()
{
	FCampaignSession* Session = GetSession();
	if (!Session || !FaceOff.bVisible || FaceOff.bResolved || IsAnswering() || !FaceOff.bWaitStormOk || FaceOff.WaitStormAct.IsEmpty())
	{
		return;
	}
	const FString Act = FaceOff.WaitStormAct;
	const int32 RegionId = FaceOff.Region;
	const bool bStop = Act.StartsWith(TEXT("stormwait:stop:"));
	FString Note;
	const bool bDone = Session->Act(Act, RegionId, Note);
	CampaignSounds::Play(this, TEXT("click"), 0.5f);
	if (!Note.IsEmpty())
	{
		Notify(Note, 9.0);
	}
	if (!bDone)
	{
		return;
	}
	// The army has its order: the card is put by, and the table is read again (NEXT ARMY passes it over now). Where the
	// order was taken back the army is in hand still, and the card opens again as it reads without it.
	CloseFaceOff();
	ShowWar(Session->GetView(), TArray<FCorpsMove>());
	RefreshOrders();
	if (bStop && PickedCorps.Num() > 0)
	{
		OpenFaceOff(RegionId);
	}
}

void ACampaignPlayerController::OpenFold()
{
	if (ArmyRegion != INDEX_NONE)
	{
		OpenPage(FString::Printf(TEXT("fold:%d"), ArmyRegion));
	}
}

void ACampaignPlayerController::SendOnlyPicked()
{
	if (!FaceOff.bVisible || FaceOff.bResolved || IsAnswering() || PickedBeforeMass.Num() == 0)
	{
		return;
	}
	const int32 RegionId = FaceOff.Region;
	const TArray<int32> Everyone = PickedCorps, PickedFirst = PickedBeforeMass;
	const double CardSince = FaceOffSince;
	PickedCorps = PickedBeforeMass;
	PickedBeforeMass.Reset();
	// (The UI director, 17 November.) The card turns to exactly the corps picked. Where they cannot go by themselves
	// (guns alone, ruling 211(a)) it still does: it shows them with no men to take the ground, says why at its foot,
	// and offers everyone in reach again.
	OpenFaceOff(RegionId);
	if (FaceOffSince == CardSince)
	{
		// (The rules refused the attack outright and said why on the paper: the card still shows everyone going in, and
		// the hand goes back to match it.)
		PickedCorps = Everyone;
		PickedBeforeMass = PickedFirst;
	}
}

void ACampaignPlayerController::ConfirmAttack()
{
	if (LiveBattle.IsValid())
	{
		return; // (his own battle is open: the card behind it waits for its result)
	}
	// (Rulings 134(f), 138(a) and 177(b).) On the card before a march the key, like the lit button, gives the order
	// the forecast favours.
	if (FaceOff.bVisible && !FaceOff.bResolved && (FaceOff.bMarch || FaceOff.bStorm) && FaceOff.bFavourSiege)
	{
		ConfirmMarch(false);
		return;
	}
	ResolveAttack();
}

void ACampaignPlayerController::ResolveAttack()
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || !FaceOff.bVisible || FaceOff.bResolved || FaceOff.bPending || IsAnswering())
	{
		return;
	}
	if (!FaceOff.Alone.IsEmpty())
	{
		return; // (the UI director, 17 November: SEND THEM IN takes no press and no key while the pick cannot go)
	}
	const int32 RegionId = FaceOff.Region;
	const bool bMarch = FaceOff.bMarch; // (rules 84.1: the army marches in and goes at the town as it arrives)
	const bool bStorm = FaceOff.bStorm; // (ruling 182: the army already round the town storms it)
	const bool bSally = FaceOff.bSally; // (the garrison's sortie against the army round its town)
	// (Speed, the design director's mark 1 for build 414.) The battle is fought by the rules on their own thread, with what
	// the army in hand will ask after it; the card turns to the result when the answer comes, a frame or a few later.
	const TCHAR* const Function = bSally ? TEXT("sally") : bStorm ? TEXT("storm") : bMarch ? TEXT("take") : TEXT("attack");
	SentIn = PickedCorps; // (release 2, tc.Map.TrueFight: whom the map shows going forward)
	const TWeakObjectPtr<ACampaignPlayerController> Self(this);
	Session->FightAside(Function, PickedCorps, RegionId, true, !bScripted,
		[RegionId, bMarch, Here = ArmyRegion, Hand = PickedCorps, HandBefore = PickedBeforeMass, bPlain = !bByRail && !bBySea, Adjective = HandAdjective()](const FAttackResult& Result)
		{
			// (as AfterFight leaves the army in hand, and the card it shows)
			FCampaignSession::FHandNext Next = HandOf(Result.Moved, RegionId, RegionId, bPlain, Adjective);
			if (!Result.bFought)
			{
				if (bMarch && Result.Moved.Num() > 0)
				{
					return Next;
				}
				Next = HandOf(TArray<FCorpsMove>(), HandBefore.Num() > 0 && Result.Moved.Num() == 0 ? Here : INDEX_NONE, INDEX_NONE, bPlain, Adjective);
				Next.Ids = HandBefore;
				return Next;
			}
			if (Result.Moved.Num() == 0)
			{
				Next.Region = Here;
				Next.Ids = Hand;
			}
			return Next;
		},
		[Self, RegionId, bMarch, bStorm, bSally](const FAttackResult& Result)
		{
			if (ACampaignPlayerController* Me = Self.Get())
			{
				Me->AfterFight(RegionId, bMarch, bStorm, bSally, Result);
			}
		});
}

bool ACampaignPlayerController::CanFightLive() const
{
	// (a plain attack on the card, ready to go in: not a march, a storm, or a sortie, and a pick that can go)
	const bool bPlain = ALandBattle::CampaignLiveOn() && !bScripted && FaceOff.bVisible && !FaceOff.bResolved && !FaceOff.bPending && !FaceOff.bMarch && !FaceOff.bStorm
		&& !FaceOff.bSally && FaceOff.Alone.IsEmpty() && PickedCorps.Num() > 0 && !LiveBattle.IsValid();
	if (!bPlain)
	{
		return false;
	}
	// (release 1.5, Brian 23 November 05:18Z: only on a battlefield that has passed, and only where the field can fight it;
	// worked out once a card, the first time it is asked)
	if (FaceOff.FieldOffer < 0 || FaceOff.FieldPicks != PickedCorps)
	{
		const_cast<ACampaignPlayerController*>(this)->WeighFieldOffer();
	}
	return FaceOff.FieldOffer > 0;
}

FString ACampaignPlayerController::FieldLookAt(const FCampaignMapData& Data, int32 RegionId, int32 Turn)
{
	if (!Data.Regions.IsValidIndex(RegionId))
	{
		return FString();
	}
	const FCampaignRegion& R = Data.Regions[RegionId];
	LandField::Field F;
	F.Lat = Data.LatitudeAt(R.Center.Y);
	double Lon = Data.LongitudeAt(R.Center.X);
	while (Lon > 180.0) Lon -= 360.0;
	while (Lon < -180.0) Lon += 360.0;
	F.Lon = Lon;
	F.Terrain = TCHAR_TO_UTF8(*R.Terrain.ToLower());
	F.Month = (8 + FMath::Max(1, Turn) - 1) % 12 + 1; // (turn 1 is September 1939)
	const LandScape::Look L = LandScape::Pick(F);
	FString Word = UTF8_TO_TCHAR(LandScape::NameOf(L));
	if (LandScape::SnowOf(F, L) >= 0.25)
	{
		Word += TEXT("+snow");
	}
	return Word.ToLower();
}

bool ACampaignPlayerController::FieldLookPassed(const FString& Look)
{
	if (FParse::Param(FCommandLine::Get(), TEXT("TheaterFightEveryLook")))
	{
		return true;
	}
	TArray<FString> Lines;
	const FString File = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Rules"), TEXT("fight-yourself-looks.txt"));
	if (!FFileHelper::LoadFileToStringArray(Lines, *File))
	{
		return Look == TEXT("bocage"); // (the list as Brian left it on 23 November: the bocage alone)
	}
	for (FString Line : Lines)
	{
		int32 Hash = INDEX_NONE;
		if (Line.FindChar(TEXT('#'), Hash))
		{
			Line.LeftInline(Hash);
		}
		Line.TrimStartAndEndInline();
		if (!Line.IsEmpty() && (Line == TEXT("*") || Line.Equals(Look, ESearchCase::IgnoreCase)))
		{
			return true;
		}
	}
	return false;
}

void ACampaignPlayerController::WeighFieldOffer()
{
	FaceOff.FieldOffer = 0;
	FaceOff.FieldPicks = PickedCorps;
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || PickedCorps.Num() == 0)
	{
		return;
	}
	if (FaceOff.FieldLook.IsEmpty())
	{
		FaceOff.FieldLook = FieldLookAt(Map->GetData(), FaceOff.Region, Session->GetView().Turn);
	}
	if (!FieldLookPassed(FaceOff.FieldLook))
	{
		UE_LOG(LogTheater, Display, TEXT("Campaign: FIGHT IT YOURSELF not offered at %d: its battlefield (%s) has not passed yet; SEND THEM IN only"), FaceOff.Region, *FaceOff.FieldLook);
		return;
	}
	// (the field must be able to fight this attack: a ticket, and not a kind of place the staff still settles)
	const FString IdsText = FString::JoinBy(PickedCorps, TEXT(","), [](int32 Id) { return FString::FromInt(Id); });
	FString LookText, LookError;
	TSharedPtr<FJsonObject> LookAnswer;
	const TSharedPtr<FJsonObject>* LookTicket = nullptr;
	if (!Session->CallBattle(TEXT("battleLook"), FString::Printf(TEXT("[[%s],%d]"), *IdsText, FaceOff.Region), LookText, LookError)
		|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(LookText), LookAnswer) || !LookAnswer.IsValid()
		|| !LookAnswer->TryGetObjectField(TEXT("ticket"), LookTicket) || !LookTicket || !LookTicket->IsValid())
	{
		UE_LOG(LogTheater, Display, TEXT("Campaign: FIGHT IT YOURSELF not offered at %d (%s): no field battle to fight here %s"), FaceOff.Region, *FaceOff.FieldLook, *LookError);
		return;
	}
	FaceOff.FieldOffer = 1;
	UE_LOG(LogTheater, Display, TEXT("Campaign: FIGHT IT YOURSELF offered at %d (%s)"), FaceOff.Region, *FaceOff.FieldLook);
}

void ACampaignPlayerController::FightLive()
{
	FCampaignSession* Session = GetSession();
	UWorld* Here = GetWorld();
	if (!Session || !Map.IsValid() || !Here || !CanFightLive() || IsAnswering() || TActorIterator<ALandBattle>(Here))
	{
		return;
	}
	const int32 RegionId = FaceOff.Region;
	const TArray<int32> CorpsIds = PickedCorps;
	const FString IdsText = FString::JoinBy(CorpsIds, TEXT(","), [](int32 Id) { return FString::FromInt(Id); });
	FString LookText, LookError;
	if (!Session->CallBattle(TEXT("battleLook"), FString::Printf(TEXT("[[%s],%d]"), *IdsText, RegionId), LookText, LookError))
	{
		UE_LOG(LogTheater, Warning, TEXT("Campaign: TC.battleLook failed: %s"), *LookError);
		Notify(TEXT("This battle cannot be fought in the field: SEND THEM IN lets your generals fight it."), 6.0);
		return;
	}
	TSharedPtr<FJsonObject> LookAnswer;
	const TSharedRef<TJsonReader<>> LookReader = TJsonReaderFactory<>::Create(LookText);
	const bool bLookRead = FJsonSerializer::Deserialize(LookReader, LookAnswer) && LookAnswer.IsValid();
	const TSharedPtr<FJsonObject>* LookTicket = nullptr;
	if (!bLookRead || !LookAnswer->TryGetObjectField(TEXT("ticket"), LookTicket) || !LookTicket || !LookTicket->IsValid())
	{
		FString Why;
		if (bLookRead && LookAnswer->TryGetStringField(TEXT("why"), Why) && !Why.IsEmpty())
		{
			// (a kind of place the staff still settles: the card stays, and SEND THEM IN with it)
			Notify(Why, 7.0);
			return;
		}
		// (no field battle here at all: the generals' answer is the only one there is)
		Notify(TEXT("There is no field battle to fight here: your generals send them in."), 5.0);
		ResolveAttack();
		return;
	}
	double TicketSeed = 0.0;
	(*LookTicket)->TryGetNumberField(TEXT("seed"), TicketSeed);
	// (release 1.5) The place on the earth, for the land rules' sky: the battle is laid on the look the card weighed
	// (LandScape::Pick from its latitude and longitude) under that latitude's sun, not Normandy's.
	if (Map->GetData().Regions.IsValidIndex(RegionId))
	{
		const FCampaignMapData& Data = Map->GetData();
		const FVector2D At = Data.Regions[RegionId].Center;
		double Lon = Data.LongitudeAt(At.X);
		while (Lon > 180.0) Lon -= 360.0;
		while (Lon < -180.0) Lon += 360.0;
		const TSharedPtr<FJsonObject>* Live = nullptr;
		TSharedPtr<FJsonObject> LiveObject = LookAnswer->TryGetObjectField(TEXT("live"), Live) && Live && Live->IsValid() ? *Live : MakeShared<FJsonObject>();
		TArray<TSharedPtr<FJsonValue>> LatLon;
		LatLon.Add(MakeShared<FJsonValueNumber>(FMath::RoundToDouble(Data.LatitudeAt(At.Y) * 100.0) / 100.0));
		LatLon.Add(MakeShared<FJsonValueNumber>(FMath::RoundToDouble(Lon * 100.0) / 100.0));
		LiveObject->SetArrayField(TEXT("latLon"), LatLon);
		LookAnswer->SetObjectField(TEXT("live"), LiveObject);
		FString Placed;
		const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Placed);
		if (FJsonSerializer::Serialize(LookAnswer.ToSharedRef(), Writer))
		{
			LookText = Placed;
		}
	}
	ALandBattle* Field = Here->SpawnActor<ALandBattle>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!Field)
	{
		return;
	}
	UE_LOG(LogTheater, Display, TEXT("Campaign: FIGHT IT YOURSELF, the attack on %d by [%s] opened live (seed %.0f)"), RegionId, *IdsText, TicketSeed);
	LiveBattle = Field;
	const TWeakObjectPtr<ACampaignPlayerController> Self(this);
	Field->HandBack = [Self, RegionId, CorpsIds, TicketSeed](const FString& ResultJson)
	{
		if (ACampaignPlayerController* Me = Self.Get())
		{
			Me->LiveHandBack(RegionId, CorpsIds, TicketSeed, ResultJson);
		}
	};
	Field->OnOver = [Self, RegionId, CorpsIds, TicketSeed](const FString& ResultJson)
	{
		if (ACampaignPlayerController* Me = Self.Get())
		{
			Me->LiveBook(RegionId, CorpsIds, TicketSeed, ResultJson);
		}
	};
	Field->LiveTicketWhenReady(LookText, TEXT("att"), true);
}

void ACampaignPlayerController::LiveBook(int32 RegionId, const TArray<int32>& CorpsIds, double TicketSeed, const FString& ResultJson)
{
	// (Asked of the rules alone: what the map shows is not brought up to date before CONTINUE, when LiveHandBack asks for
	// the same battle again and the rules give this same answer, nothing booked twice.)
	FCampaignSession* Session = GetSession();
	if (!Session || ResultJson.IsEmpty())
	{
		return;
	}
	const FString Ids = FString::JoinBy(CorpsIds, TEXT(","), [](int32 Id) { return FString::FromInt(Id); });
	FString Answer, Error;
	if (Session->CallBattle(TEXT("battleSettleLand"), FString::Printf(TEXT("[[%s],%d,%s,%.0f]"), *Ids, RegionId, *ResultJson, TicketSeed), Answer, Error))
	{
		UE_LOG(LogTheater, Display, TEXT("Campaign: the battle for %d told to the rules as it ended (%d bytes answered)"), RegionId, Answer.Len());
	}
	else
	{
		UE_LOG(LogTheater, Warning, TEXT("Campaign: the battle for %d not told to the rules as it ended (%s): CONTINUE asks again"), RegionId, *Error);
	}
}

void ACampaignPlayerController::LiveHandBack(int32 RegionId, const TArray<int32>& CorpsIds, double TicketSeed, const FString& ResultJson)
{
	LiveBattle.Reset();
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid())
	{
		return;
	}
	if (ResultJson.IsEmpty())
	{
		// (the field closed with no result: the attack card is as he left it, SEND THEM IN and CALL IT OFF still on it)
		UE_LOG(LogTheater, Warning, TEXT("Campaign: the battle for %d closed with no result; nothing booked"), RegionId);
		Notify(TEXT("The battle could not be fought to its end, so nothing was booked: SEND THEM IN lets your generals fight it."), 7.0);
		return;
	}
	const FAttackResult Result = Session->SettleLandLive(CorpsIds, RegionId, ResultJson, TicketSeed);
	UE_LOG(LogTheater, Display, TEXT("Campaign: the battle for %d booked (%s)"), RegionId, Result.bFought ? TEXT("fought") : TEXT("not booked"));
	if (!Result.bFought)
	{
		// (SCREEN-9: a battle fought to its end that the campaign would not take, its rules' own reason "The attack the
		// campaign would make now is not the battle that was fought": said so, the attack card as he left it, never "The
		// attack could not go in" after a battle he fought)
		Notify(Result.Note.IsEmpty() ? FString(TEXT("Nothing was booked: the campaign could not take this battle's result, as the attack it would make now is not the one you fought. SEND THEM IN lets your generals fight it."))
			: Result.Note, 8.0);
		return;
	}
	FaceOffSince = FPlatformTime::Seconds(); // (the result card's half second before Enter, as after SEND THEM IN)
	bOwnFight = true; // (release 2, tc.UI.ResultRibbon: he fought it himself, and its result keeps its card)
	AfterFight(RegionId, false, false, false, Result);
	bOwnFight = false;
}

namespace
{
	/** (Release 1.6) The raid card's fly act, "raid:<kind>:<target>:<id>.<id>..." (the rules' raid card), read: false where it is not one. */
	bool ReadFlyAct(const FString& Act, FString& OutKind, int32& OutTarget, TArray<int32>& OutIds)
	{
		TArray<FString> Parts;
		Act.ParseIntoArray(Parts, TEXT(":"), false);
		if (Parts.Num() != 4 || Parts[0] != TEXT("raid") || Parts[1].IsEmpty() || !Parts[2].IsNumeric())
		{
			return false;
		}
		OutKind = Parts[1];
		OutTarget = FCString::Atoi(*Parts[2]);
		OutIds.Reset();
		TArray<FString> Picked;
		Parts[3].ParseIntoArray(Picked, TEXT("."), true);
		for (const FString& Id : Picked)
		{
			if (!Id.IsNumeric())
			{
				return false;
			}
			OutIds.Add(FCString::Atoi(*Id));
		}
		return OutIds.Num() > 0;
	}

	/**
	 * (Release 1.6) The raids he may fly himself: a bombing raid by day and a fight for the sky (the rules' FOUGHT_KINDS).
	 * (Release 2) A raid on troops ("ground") too (Brian, 24 November 2026: "if a bomber group is bombing troops instead of
	 * a factory or town and they get intercepted than i want that playable"), but each kind only while its own switch on
	 * the Battle rules card is on (AAirBattle::CampaignLiveOn(Kind): "ground" reads "Fly raids on troops yourself", off
	 * until it passes), and still only where TC.airLook gives the raid a ticket (CanFlyLive). With that row off a raid on
	 * troops is never offered, as before. And a raid by night ("night": Brian, 25 December 2026, "Fly the night raid"),
	 * behind "Fly night raids yourself"; and strikes on ships ("fleet", "harbour": the owner, 24 November 2026, "i want every
	 * air battle playable"), behind "Fly strikes on ships yourself".
	 */
	bool IsFlownKind(const FString& Kind)
	{
		return (Kind == TEXT("bomb") || Kind == TEXT("superiority") || Kind == TEXT("ground") || Kind == TEXT("night") || Kind == TEXT("fleet") || Kind == TEXT("harbour")) && AAirBattle::CampaignLiveOn(Kind);
	}

	/**
	 * (Release 2) The raids beyond the release 1.6 pair that he flies himself, told to the rules before they are asked
	 * for a raid's battle in the air (the air rules thread's switch, raid-troops-ticket.md: "TC.airKinds([...]) on the
	 * battle bridge; default none"; the reviewer, 25 November: the row had been read on this side only, so the rules were
	 * never told that a raid on troops is flown). Each kind whose own row is on: "ground" ("Fly raids on troops
	 * yourself"), "night" ("Fly night raids yourself"), "fleet" and "harbour" ("Fly strikes on ships yourself"). The pair are the rules' own FOUGHT_KINDS and are not named. Sent only while one of those rows is on,
	 * and once more, with none, after the last goes off: with every such row off (as it ships) nothing is sent, and the
	 * calls to the rules are as before. False where the rules could not be told (this base's rules have no TC.airKinds
	 * yet, and answer "The rules have no function called airKinds"): a raid of such a kind is then not offered.
	 */
	bool TellFlownKinds(FCampaignSession& Session)
	{
		static FString Told; // (what the rules were last told: empty, their default, none)
		TArray<FString> Flown;
		for (const TCHAR* Kind : { TEXT("ground"), TEXT("night"), TEXT("fleet"), TEXT("harbour") })
		{
			if (AAirBattle::CampaignLiveOn(Kind))
			{
				Flown.Add(FString::Printf(TEXT("\"%s\""), Kind));
			}
		}
		const FString Kinds = FString::Join(Flown, TEXT(","));
		if (Kinds.IsEmpty() && Told.IsEmpty())
		{
			return true;
		}
		FString Reply, Error;
		if (!Session.CallBattle(TEXT("airKinds"), TEXT("[[") + Kinds + TEXT("]]"), Reply, Error))
		{
			UE_LOG(LogTheater, Warning, TEXT("Campaign: the rules were not told which raids he flies himself ([%s]): %s"), *Kinds, *Error);
			return false;
		}
		Told = Kinds;
		return true;
	}

	/** (Release 2) A raid of a kind the rules fight out only when told (TellFlownKinds): any but the release 1.6 pair. */
	bool IsToldKind(const FString& Kind)
	{
		return Kind != TEXT("bomb") && Kind != TEXT("superiority");
	}
}

bool ACampaignPlayerController::CanFlyLive() const
{
	// (the raid card up, a raid by day or for the sky (or, release 2, on troops, by night or on ships) that can go as picked, and no battle of his
	// already open; each kind behind its own switch, read again in IsFlownKind)
	if ((!AAirBattle::CampaignLiveOn() && !AAirBattle::CampaignLiveOn(TEXT("ground")) && !AAirBattle::CampaignLiveOn(TEXT("night")) && !AAirBattle::CampaignLiveOn(TEXT("fleet"))) || bScripted || !bPageOpen || !Page.Card.bValid || !Page.Card.Fly.bOk || LiveRaid.IsValid() || LiveBattle.IsValid())
	{
		return false;
	}
	FString Kind;
	int32 Target = INDEX_NONE;
	TArray<int32> Ids;
	if (!ReadFlyAct(Page.Card.Fly.Act, Kind, Target, Ids) || !IsFlownKind(Kind))
	{
		return false;
	}
	if (FlyOfferAct != Page.Card.Fly.Act)
	{
		// (weighed once a pick, the first time it is asked: the rules must have a battle in the air for this raid)
		FlyOfferAct = Page.Card.Fly.Act;
		FlyOffer = 0;
		FCampaignSession* Session = GetSession();
		FString LookText, LookError;
		TSharedPtr<FJsonObject> LookAnswer;
		const TSharedPtr<FJsonObject>* LookTicket = nullptr;
		const FString IdsText = FString::JoinBy(Ids, TEXT(","), [](int32 Id) { return FString::FromInt(Id); });
		// (release 2: the rules first told which raids beyond these two he flies himself; one of those not offered where
		// they could not be told. With "Fly raids on troops yourself" off nothing is sent here)
		if (Session && !TellFlownKinds(*Session) && IsToldKind(Kind))
		{
			UE_LOG(LogTheater, Display, TEXT("Campaign: FLY IT YOURSELF not offered for %s: the rules could not be told that a raid of this kind is flown (TC.airKinds); FLY THE RAID only"), *FlyOfferAct);
			return false;
		}
		if (!Session || !Session->CallBattle(TEXT("airLook"), FString::Printf(TEXT("[\"%s\",%d,[%s]]"), *Kind, Target, *IdsText), LookText, LookError)
			|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(LookText), LookAnswer) || !LookAnswer.IsValid()
			|| !LookAnswer->TryGetObjectField(TEXT("ticket"), LookTicket) || !LookTicket || !LookTicket->IsValid())
		{
			FString Why = LookError;
			if (LookAnswer.IsValid())
			{
				LookAnswer->TryGetStringField(TEXT("why"), Why);
			}
			UE_LOG(LogTheater, Display, TEXT("Campaign: FLY IT YOURSELF not offered for %s: no battle in the air for it (%s); FLY THE RAID only"), *FlyOfferAct, *Why);
			return false;
		}
		FlyOffer = 1;
		UE_LOG(LogTheater, Display, TEXT("Campaign: FLY IT YOURSELF offered for %s"), *FlyOfferAct);
	}
	return FlyOffer > 0;
}

void ACampaignPlayerController::FlyLive()
{
	FCampaignSession* Session = GetSession();
	UWorld* Here = GetWorld();
	if (!Session || !Map.IsValid() || !Here || !CanFlyLive() || IsAnswering() || TActorIterator<AAirBattle>(Here) || TActorIterator<ALandBattle>(Here))
	{
		return;
	}
	FString Kind;
	int32 Target = INDEX_NONE;
	TArray<int32> Ids;
	if (!ReadFlyAct(Page.Card.Fly.Act, Kind, Target, Ids))
	{
		return;
	}
	if (!TellFlownKinds(*Session) && IsToldKind(Kind))
	{
		// (release 2: told again as the battle opens; a raid of a kind the rules could not be told of is not opened)
		Notify(TEXT("This raid cannot be flown in the air battle: FLY THE RAID sends your crews."), 6.0);
		return;
	}
	CampaignSounds::Play(this, TEXT("stamp"), 0.6f);
	AAirBattle* Sky = Here->SpawnActor<AAirBattle>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!Sky)
	{
		return;
	}
	const TWeakObjectPtr<ACampaignPlayerController> Self(this);
	Sky->HandBack = [Self, Kind, Target](const FString& EndJson)
	{
		if (ACampaignPlayerController* Me = Self.Get())
		{
			Me->AirHandBack(Kind, Target, EndJson);
		}
	};
	if (!Sky->BeginLive(Session, Kind, Target, Ids))
	{
		// (the rules would not open it after all: the card stays, FLY THE RAID with it, and the offer is not made again for this pick)
		Sky->HandBack = nullptr;
		Sky->Destroy();
		FlyOffer = 0;
		Notify(TEXT("This raid cannot be flown in the air battle: FLY THE RAID sends your crews."), 6.0);
		return;
	}
	LiveRaid = Sky;
	UE_LOG(LogTheater, Display, TEXT("Campaign: FLY IT YOURSELF, %s on %d by [%s] opened live"), *Kind, Target, *FString::JoinBy(Ids, TEXT(","), [](int32 Id) { return FString::FromInt(Id); }));
	FlyLivePage = Page.Id;
	FlyLiveAct = Page.Card.Fly.Act;
	ClosePage();
}

void ACampaignPlayerController::AirHandBack(const FString& Kind, int32 Target, const FString& EndJson)
{
	LiveRaid.Reset();
	FlyOfferAct.Reset();
	FlyOffer = -1;
	const FString FlownPage = FlyLivePage, FlownAct = FlyLiveAct;
	FlyLivePage.Reset();
	FlyLiveAct.Reset();
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid())
	{
		return;
	}
	FString Note;
	TArray<FSortie> Sorties;
	const bool bBooked = !EndJson.IsEmpty() && Session->SettleAirLive(EndJson, Note, &Sorties);
	// (whatever came of it, the table is brought up to the rules' picture of the war: the groups away, the target hit)
	ShowWar(Session->GetView(), TArray<FCorpsMove>());
	RefreshOrders();
	if (EndJson.IsEmpty())
	{
		UE_LOG(LogTheater, Warning, TEXT("Campaign: the raid (%s on %d) closed with no result; nothing booked"), *Kind, Target);
		// (release 1.5: nothing booked, so the raid card comes back as he left it, FLY THE RAID on it; FLY IT YOURSELF is not
		// offered again for that pick, whose rules have just failed, as when BeginLive cannot open it)
		if (!FlownPage.IsEmpty())
		{
			OpenPage(FlownPage);
			if (bPageOpen)
			{
				FlyOfferAct = FlownAct;
				FlyOffer = 0;
			}
		}
		Notify(TEXT("The raid could not be flown to its end, so nothing was booked: FLY THE RAID on its card still sends your crews."), 7.0);
		return;
	}
	UE_LOG(LogTheater, Display, TEXT("Campaign: the raid (%s on %d) flown live, booked: %s"), *Kind, Target, bBooked ? TEXT("yes") : TEXT("no"));
	if (!Note.IsEmpty())
	{
		Notify(Note, 12.0);
	}
	// The eye goes to the target, where the map now shows what came of it. (Not in a run that takes pictures.)
	FString Shots;
	const bool bPictures = FParse::Value(FCommandLine::Get(), TEXT("TheaterShots="), Shots, false);
	if (Sorties.Num() > 0 && !bPictures)
	{
		if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
		{
			Eye->GoTo(Map->MapToWorld(Sorties[0].To.X, Sorties[0].To.Y), FMath::Clamp(Eye->GetZoom(), 0.3f, 0.45f));
		}
	}
}

void ACampaignPlayerController::AfterFight(int32 RegionId, bool bMarch, bool bStorm, bool bSally, const FAttackResult& Result)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid())
	{
		return;
	}
	const TArray<int32> HandBefore = PickedBeforeMass;
	PickedBeforeMass.Reset();
	if (!Result.bFought)
	{
		FaceOff.bVisible = false;
		if (HandBefore.Num() > 0 && Result.Moved.Num() == 0)
		{
			// (The code checker, 17 November.) Refused after the staff had widened the attack: the corps that were in
			// hand are in hand again, and the next order moves nobody else's.
			PickedCorps = HandBefore;
			RefreshOrders();
		}
		if (Result.Moved.Num() == 0)
		{
			RowHandBack(); // (and after the card of a row of MOVE THE ARMY, whose corps may stand in several provinces)
		}
		if (bStorm || bSally)
		{
			Notify(Result.Note.IsEmpty() ? FString(bSally ? TEXT("The sortie could not go out.") : TEXT("The assault could not go in.")) : Result.Note, 7.0);
			return;
		}
		if (bMarch && Result.Moved.Num() > 0)
		{
			// (the march met no fight after all: the place fell as the army came, or the army stands round the town)
			ShowWar(Session->GetView(), Result.Moved, nullptr, true);
			CampaignSounds::Play(this, TEXT("stamp"), 0.7f);
			PickedCorps.Reset();
			for (const FCorpsMove& March : Result.Moved)
			{
				PickedCorps.Add(March.CorpsId);
			}
			ArmyRegion = RegionId;
			if (!Result.Note.IsEmpty())
			{
				Notify(Result.Note, 9.0);
			}
			LaterOrders([this, RegionId]()
			{
				SelectRegion(RegionId);
			});
			return;
		}
		Notify(bMarch ? TEXT("They cannot get there this month.") : TEXT("The attack could not go in."));
		return;
	}

	if (!HoldFight(RegionId, bMarch, bStorm, bSally, Result)) // (release 2, tc.Map.TrueFight)
	{
		TellFight(RegionId, bMarch, bStorm, bSally, Result, false);
	}
}

// ---- (release 2, tc.Map.TrueFight; Campaign/CampaignFights.h)

bool ACampaignPlayerController::HoldFight(int32 RegionId, bool bMarch, bool bStorm, bool bSally, const FAttackResult& Result)
{
	// (A battle he fought himself has been seen. A run of pictures or steps has this only where it asks for it: the runs
	// there are were timed without it.)
	static const bool bLook = FParse::Param(FCommandLine::Get(), TEXT("TheaterFightLook"));
	if (!ACampaignMapActor::TrueFightAsked() || bNoHolding || bOwnFight || FightHeld.bOn || !Map.IsValid() || (bScripted && !bLook))
	{
		return false;
	}
	FMapFightAsk Ask;
	Ask.Region = RegionId;
	Ask.Corps = SentIn;
	for (const FCorpsMove& March : Result.Moved)
	{
		Ask.Onward.Add(March.CorpsId);
	}
	Ask.Attackers = Result.Attackers;
	Ask.Defenders = Result.Defenders;
	Ask.bWon = bMarch || bStorm ? Result.bTaken || Result.bFell : Result.bTaken || Result.bSiege;
	Ask.bYielded = Result.bYielded;
	Ask.bTown = bMarch || bStorm;
	auto ShareOf = [](const TArray<FBattleUnit>& Units, int32 Lost)
	{
		double Men = 0.0;
		for (const FBattleUnit& Unit : Units)
		{
			Men += Unit.Men;
		}
		return Men > 0.0 ? FMath::Clamp(Lost / Men, 0.0, 0.6) : 0.1;
	};
	Ask.Loss = ShareOf(Result.Attackers, Result.AttackerLost);
	Ask.TheirLoss = ShareOf(Result.Defenders, Result.DefenderLost);
	if (!Map->StageFight(Ask))
	{
		return false; // (nobody to be seen going forward: over the sea, or out of a fort)
	}
	FightHeld.bOn = true;
	FightHeld.Region = RegionId;
	FightHeld.bMarch = bMarch;
	FightHeld.bStorm = bStorm;
	FightHeld.bSally = bSally;
	FightHeld.Since = FPlatformTime::Seconds();
	FightHeld.Result = Result;
	FightHeld.Card = FaceOff;
	FaceOff.bVisible = false;
	BattleMusicUntil = FPlatformTime::Seconds() + 9.0;

	// The eye goes down to it, unless he has it before him already; and never up from where he is.
	ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn());
	FVector Middle;
	double Wide = 0.0;
	if (Eye && Map->FightSeen(Middle, Wide))
	{
		// (the view is about three fifths as wide as the eye is far, and the zoom goes by the logarithm of that)
		const double Across = 0.592, Far = FMath::Max(Wide * 1.25 / Across, 800.0);
		const float Zoom = static_cast<float>(FMath::Clamp(FMath::Loge(Far / Eye->MinDistance) / FMath::Loge(static_cast<double>(Eye->MaxDistance / Eye->MinDistance)), 0.12, 0.36));
		if (Eye->GetZoom() > Zoom + 0.05f || FVector::Dist2D(Eye->GetFocus(), Middle) > 0.25 * Across * Eye->GetDistance())
		{
			RaidLook = FRaidLook();
			RaidLook.Stage = 2;
			RaidLook.bFight = true;
			RaidLook.Since = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
			RaidLook.Place = Middle;
			RaidLook.Zoom = FMath::Min(Eye->GetZoom(), Zoom);
			RaidLook.Home = Eye->GetFocus();
			RaidLook.HomeZoom = Eye->GetZoom();
			RaidLook.Moves = Eye->GetMoves();
		}
	}
	return true;
}

void ACampaignPlayerController::TickFightHeld()
{
	if (!FightHeld.bOn)
	{
		return;
	}
	if (!Map.IsValid() || Map->IsFightDecided() || IsCardUp())
	{
		TellHeldFight(false);
		return;
	}
	if (FPlatformTime::Seconds() - FightHeld.Since < 0.25)
	{
		return; // (the press that sent them in)
	}
	// ("it is just a waste of time", he said of a wait before a battle: any key, or a click, and the result is there. The keys and
	// the drags that move the eye leave the battle to go on.)
	bool bEnough = false;
	static TArray<FKey> Every;
	if (Every.Num() == 0)
	{
		EKeys::GetAllKeys(Every);
		static const FKey ForTheEye[] = { EKeys::W, EKeys::A, EKeys::S, EKeys::D, EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right, EKeys::Q, EKeys::E, EKeys::Equals, EKeys::Hyphen, EKeys::Add, EKeys::Subtract,
			EKeys::LeftShift, EKeys::RightShift, EKeys::LeftControl, EKeys::RightControl, EKeys::LeftAlt, EKeys::RightAlt, EKeys::LeftCommand, EKeys::RightCommand, EKeys::AnyKey };
		Every.RemoveAll([](const FKey& Key)
		{
			for (const FKey& Kept : ForTheEye)
			{
				if (Key == Kept) { return true; }
			}
			return Key.IsAxis1D() || Key.IsAxis2D() || Key.IsAxis3D() || Key.IsGamepadKey() || Key.IsTouch() || Key.IsMouseButton() || Key.IsModifierKey();
		});
	}
	for (const FKey& Key : Every)
	{
		if (WasInputKeyJustPressed(Key))
		{
			bEnough = true;
			KeyShutAt = FPlatformTime::Seconds(); // (and a hurried Enter after it ends no month)
			break;
		}
	}
	// (a click is let go where it was pressed; it is spent on this, and picks nothing up)
	if (bLeftHeld && !bDragging && !IsInputKeyDown(EKeys::LeftMouseButton))
	{
		bEnough = true;
		bLeftHeld = false;
		PressGate = INDEX_NONE;
		WaitingFlag.Reset();
	}
	if (bRightHeld && !bTurning && !IsInputKeyDown(EKeys::RightMouseButton))
	{
		bEnough = true;
		bRightHeld = false;
	}
	if (bEnough)
	{
		TellHeldFight(true);
	}
}

void ACampaignPlayerController::TellHeldFight(bool bAtOnce)
{
	if (!FightHeld.bOn)
	{
		return;
	}
	const FFightHeld Told = FightHeld;
	FightHeld = FFightHeld();
	FaceOff = Told.Card;
	FaceOff.bVisible = true;
	if (RaidLook.Stage == 2 && RaidLook.bFight)
	{
		// (the eye stays a moment longer, to see them go on into the ground they have won; not where he would have it over)
		RaidLook.Stage = 3;
		RaidLook.Since = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) + (bAtOnce ? 0.1 : 1.6);
	}
	const bool bSeen = Map.IsValid() && Map->IsFightBegun();
	TellFight(Told.Region, Told.bMarch, Told.bStorm, Told.bSally, Told.Result, bSeen);
}
// ---- (end release 2)

void ACampaignPlayerController::TellFight(int32 RegionId, bool bMarch, bool bStorm, bool bSally, const FAttackResult& Result, bool bSeen)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid())
	{
		return;
	}
	// The fight is seen and heard, and then how it went.
	if (!bSeen)
	{
		Map->AddBattleSmoke(RegionId);
		CampaignSounds::Play(this, TEXT("battle"), 0.8f);
		if (!Result.bYielded)
		{
			CampaignSounds::PlayLater(this, TEXT("field_gun"), 0.9f, 0.5f);
		}
	}
	CampaignSounds::PlayLater(this, Result.bTaken || Result.bSiege ? TEXT("victory") : TEXT("defeat"), bSeen ? 0.2f : 2.8f, 0.6f);

	FaceOff.bResolved = true;
	FaceOffSince = FPlatformTime::Seconds(); // (the result takes no key for its first half second either)
	{
		// A capital taken, or a great battle won outright (a hundred thousand men and more lost between the two
		// sides): when its result has been read, the eye drops to the place for a moment. Not in a run that takes pictures.
		FString Shots;
		const bool bPictures = FParse::Value(FCommandLine::Get(), TEXT("TheaterShots="), Shots, false);
		const bool bCapital = Map->GetData().Regions.IsValidIndex(RegionId) && Map->GetData().Regions[RegionId].bCapital;
		const bool bGreat = !Result.bYielded && Result.Level.Contains(TEXT("Decisive victory")) && Result.AttackerLost + Result.DefenderLost >= 100000;
		bMomentDue = bMoments && !bPictures && !bScripted && !bSeen && ((Result.bTaken && bCapital) || bGreat); // (bSeen: he was there)
	}
	FaceOff.ResultTitle = FText::FromString(Result.bYielded ? FString(TEXT("They fell back without a fight")) : Result.Level);
	const FString Outcome = bSally ? FString(Result.bTaken ? TEXT("The ring is broken: the siege is raised.") : TEXT("The sortie was driven back in. The siege goes on."))
		: (bMarch || bStorm) ? (Result.bTaken || Result.bFell ? TEXT("The town is stormed. The ground is yours.")
			: TEXT("The assault was thrown back. Your army stands round the town: the siege goes on, and the assault can go in again next month, made ready."))
		: Result.bSiege ? TEXT("The country is yours, but the town holds. It is now besieged: starve it out, or pick the province and storm it.")
		: Result.bTaken ? TEXT("The ground is yours.") : TEXT("The attack was held. The ground is still theirs.");
	FString Cost = FString::Printf(TEXT("You lost %s men; they lost %s"), *Thousands(Result.AttackerLost), *Thousands(Result.DefenderLost));
	if (Result.Prisoners > 0)
	{
		Cost += FString::Printf(TEXT(", %s of them taken prisoner"), *Thousands(Result.Prisoners));
	}
	Cost += TEXT(".");
	if (!Result.Price.IsEmpty())
	{
		// (Version 63) The price as the rules state it: men lost on each side, and the share of those sent in.
		Cost = Result.Price;
		if (Result.Prisoners > 0)
		{
			Cost += FString::Printf(TEXT(" %s of theirs were taken prisoner."), *Thousands(Result.Prisoners));
		}
	}
	// ---- (release 2, the rule "Captured orders") A general's orders taken in this battle are told with its result, on
	// the card and on the ribbon that stands for it: the map draws them from this moment, and the news comes a month late.
	if (!Result.OrdersWon.IsEmpty())
	{
		Cost += TEXT("  ") + Result.OrdersWon;
	}
	// ---- (end release 2)
	FaceOff.ResultDetail = FText::FromString(Outcome + TEXT("  ") + Cost);
	// (Version 84) Who paid, and to what: the rules' sentence, under the price.
	FaceOff.Paid = Result.bYielded ? FString() : Result.Paid;
	FaceOff.PaidSign = Result.PaidSign;
	if (Result.Lines.Num() > 0)
	{
		WriteTicket(Result.Lines, FaceOff); // the ticket as it was on the day, read in the past
	}
	if (Result.Odds > 0.0f && !Result.bYielded)
	{
		// (and the odds as they stood on the day, in place of the forecast)
		FaceOff.OddsLine = FText::FromString(Result.Odds >= 1.0f
			? FString::Printf(TEXT("The odds on the day were %.1f to 1 in your favor"), Result.Odds)
			: FString::Printf(TEXT("The odds on the day were %.1f to 1 against you"), 1.0f / FMath::Max(Result.Odds, 0.01f)));
	}
	FaceOff.OurRoster = RosterOf(Result.Attackers, true);
	FaceOff.TheirRoster = RosterOf(Result.Defenders, true);
	FaceOff.OurUnits = FText::FromString(ListUnits(FaceOff.OurRoster));
	FaceOff.TheirUnits = FText::FromString(ListUnits(FaceOff.TheirRoster));

	// Show the result on the table: ground repainted if it changed hands, and the corps that followed up carried in.
	ShowWar(Session->GetView(), Result.Moved, nullptr, true);
	if (Result.Moved.Num() > 0)
	{
		PickedCorps.Reset();
		for (const FCorpsMove& March : Result.Moved)
		{
			PickedCorps.Add(March.CorpsId);
		}
		ArmyRegion = RegionId;
	}
	LaterOrders([this, RegionId]()
	{
		SelectRegion(RegionId);
	});

	// ---- (release 2, tc.UI.ResultRibbon) The battle was sent in, not fought by hand: its card puts itself down and the
	// result is told on the map. A run that takes pictures keeps the card (its steps press CONTINUE) unless it asks.
	static const bool bRibbonAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterResultRibbon"));
	if (IsResultRibbonStyle() && IsMomentBannerStyle() && !bOwnFight && (!bScripted || bRibbonAsked))
	{
		ShowResultRibbon(Result.bTaken || Result.bSiege || Result.bFell);
	}
	// ---- (end release 2)
}

// ---- (release 2, tc.UI.ResultRibbon)

void ACampaignPlayerController::ShowResultRibbon(bool bWon)
{
	const FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || !FaceOff.bVisible || !FaceOff.bResolved)
	{
		return;
	}
	const FString Where = Map->GetData().Regions.IsValidIndex(FaceOff.Region) ? Map->GetData().Regions[FaceOff.Region].Name : FString();
	const FString Title = FaceOff.ResultTitle.ToString();
	const FString Detail = FaceOff.ResultDetail.ToString().Replace(TEXT("  "), TEXT(" "));

	// The whole card is kept as it stands, for K; and the result in a sentence, for DISPATCHES (as a notice is kept).
	ResultCard = FaceOff;
	ResultWhen = Session->GetView().Date;
	{
		FKeptNotice& Kept = KeptNotices.AddDefaulted_GetRef();
		Kept.Text = (Where.IsEmpty() ? Title : Title + TEXT(" at ") + Where) + TEXT(". ") + Detail;
		Kept.When = ResultWhen;
		if (KeptNotices.Num() > 30)
		{
			KeptNotices.RemoveAt(0);
		}
	}

	// The ribbon: the winner's flag, the result and the place, and the outcome with its price. It goes before any moment
	// of the month still waiting, and takes the place of an earlier battle's ribbon (that one is in DISPATCHES).
	FMomentBanner Strip;
	Strip.bResult = true;
	Strip.Tag = bWon ? FaceOff.OurTag : FaceOff.TheirTag;
	Strip.Head = (Where.IsEmpty() ? Title : Title + TEXT(" at ") + Where).ToUpper();
	Strip.Line = Detail;
	Strip.Region = FaceOff.Region;
	Strip.bGood = bWon;
	MomentBanners.RemoveAll([](const FMomentBanner& Old) { return Old.bResult; });
	MomentBanners.Insert(Strip, 0);
	MomentBannerAge = 0.0f;
	MomentBannerLeft = 0.0;

	// The card goes down as CONTINUE put it down (CloseFaceOff), the second smoke apart: the field has only now begun to smoke.
	BattleMusicUntil = FPlatformTime::Seconds() + 6.0;
	const bool bMoment = bMomentDue;
	bMomentDue = false;
	FaceOff.bVisible = false;
	if (bMoment)
	{
		StartMoment(FaceOff.Region); // (a capital taken, a great battle won: the eye drops to the place, and the ribbon stands once it is handed back)
	}
}

bool ACampaignPlayerController::IsResultUp() const
{
	const FMomentBanner* Moment = GetMomentBanner();
	return Moment && Moment->bResult;
}

bool ACampaignPlayerController::PutAwayResult()
{
	if (!IsResultUp())
	{
		return false;
	}
	MomentBannerLast = MomentBanners[0]; // (K just after it still opens the battle's card)
	MomentBannerLeft = FPlatformTime::Seconds();
	MomentBanners.RemoveAt(0);
	MomentBannerAge = 0.0f;
	KeyShutAt = FPlatformTime::Seconds(); // (the map's own Enter waits its half second, as after a card put down by a key)
	return true;
}
// ---- (end release 2)

void ACampaignPlayerController::CloseFaceOff()
{
	if (LiveBattle.IsValid())
	{
		return; // (his own battle is open: the card behind it waits for its result)
	}
	if (FaceOff.bVisible && !FaceOff.bResolved && !FaceOff.bPending && IsAnswering())
	{
		return; // (the attack has been sent in and its answer is on its way: the card is not called off under it)
	}
	if (FaceOff.bVisible && FaceOff.bResolved && Map.IsValid())
	{
		BattleMusicUntil = FPlatformTime::Seconds() + 6.0; // the march plays on a little after the result
		// The result has been read: the field is still smoking when the eye goes back to the table.
		Map->AddBattleSmoke(FaceOff.Region);
	}
	if (FaceOff.bVisible && !FaceOff.bResolved && PickedBeforeMass.Num() > 0)
	{
		PickedCorps = PickedBeforeMass; // called off after "send everyone": the corps that were in hand are in hand again
	}
	PickedBeforeMass.Reset();
	const bool bMoment = FaceOff.bVisible && FaceOff.bResolved && bMomentDue;
	const bool bRowOff = FaceOff.bVisible && !FaceOff.bResolved;
	bMomentDue = false;
	FaceOff.bVisible = false;
	if (bRowOff)
	{
		RowHandBack(); // (called off: the row's corps may stand in several provinces, and the hand is one army again)
	}
	bRowHand = false;
	if (bMoment)
	{
		StartMoment(FaceOff.Region);
	}
}

namespace
{
	/** (Release 2, the enemy's month near you, round 2) A stop's arrows as the watch draws them: his allies' battles only with their switch on. */
	TArray<FStepArrow> NearStopArrows(const FMonthStep& Step, bool bAllies)
	{
		TArray<FStepArrow> Drawn = Step.Arrows;
		if (!bAllies)
		{
			Drawn.RemoveAll([](const FStepArrow& Arrow) { return Arrow.bAlly; });
		}
		return Drawn;
	}

	/** Their kinds, for TheaterEnemyMoves::Worst and PingInk (where they lie is not needed there). */
	std::vector<TheaterEnemyMoves::FArrow> NearStopKinds(const TArray<FStepArrow>& Arrows)
	{
		std::vector<TheaterEnemyMoves::FArrow> Kinds;
		Kinds.reserve(static_cast<size_t>(Arrows.Num()));
		for (const FStepArrow& Arrow : Arrows)
		{
			TheaterEnemyMoves::FArrow Kind;
			Kind.Kind = Arrow.Kind == 1 ? TheaterEnemyMoves::EKind::Attack : Arrow.Kind == 2 ? TheaterEnemyMoves::EKind::Fell : TheaterEnemyMoves::EKind::Move;
			Kind.bWar = Arrow.bWar;
			Kind.bAway = Arrow.bAway;
			Kind.bTaken = Arrow.bTaken;
			Kind.bSiege = Arrow.bSiege;
			Kind.bAlly = Arrow.bAlly;
			Kind.bOurs = Arrow.bOurs;
			Kinds.push_back(Kind);
		}
		return Kinds;
	}
}

void ACampaignPlayerController::EndMonth()
{
	if (IsFightingLive() || Scramble.bVisible || SeaCard.bVisible)
	{
		return; // (his own battle is open, or the month stands on a SCRAMBLE card or his fleet's: no key reaches the map behind it)
	}
	// ---- (release 2, tc.UI.QuietMonths; the campaign playtest of 24 December 2026, finding 1) While a run of quiet
	// months is on, ENTER or a click on END THE MONTH ends no month of its own: it asks the run to stop, which it does
	// once the month in hand is in. (The run's own presses come through with bStepping.)
	if (QuietRun.bOn && !QuietRun.bStepping)
	{
		QuietRun.bStopAsked = true;
		return;
	}
	// ---- (end release 2)
	// (Release 2, tc.Speed.MonthAside) The others' months are still being played on the rules' thread: a second press
	// (the END THE MONTH button is not gated as the keys are) ends nothing more and waits for nothing.
	if (bMonthTurning)
	{
		const FCampaignSession* Turning = GetSession();
		if (Turning && Turning->IsAnswering())
		{
			return;
		}
		bMonthTurning = false; // (its answer went with the war it belonged to: a war begun or read in since drops it)
	}
	// (Speed, b414 mark 1.) An order still being answered is finished, and its picture laid, before anything else: the
	// END THE MONTH button is not gated as the keys are, and the answer's follow-up must not land on the next month's table.
	FinishAnswer();
	FCampaignSession* Session = GetSession();
	// (Rulings 134(f) and 138(1): before a saved campaign is replaced, Enter keeps the campaign. And with a card up
	// the key never ends the month behind it: it presses the card's lit button, below.)
	if (Opening.bVisible && Opening.AskKind != 0)
	{
		AnswerBegin(false);
		return;
	}
	if (Opening.bVisible && !Opening.AskDelete.IsEmpty())
	{
		AnswerDeleteWar(false); // (release 1.5.1: Enter keeps the saved war, as KEEP IT)
		return;
	}
	// (The UI director's 84.3 check, item 6.) On the door Enter is BEGIN AS ..., its lit button, once the door has been
	// up for half a second. Where a campaign is saved, that asks first, and the question's lit answer keeps it.
	if (Opening.bVisible && bEnterByKey && !bScripted)
	{
		if (CanBeginByKey() && FPlatformTime::Seconds() - DoorSince > 0.5)
		{
			AskToBegin(1);
		}
		return;
	}
	// (A paper laid over the map has no lit button: Enter never ends the month behind it. Esc puts it away. The Guide's
	// list of the ten lessons is such a paper.)
	if ((Document.bValid || bLessonGuideOpen || WarTable::IsOpen(this)) && bEnterByKey && !bScripted) // (war table hook: nor the month behind a meeting)
	{
		return;
	}
	if (WarPrompt.bVisible && !bScripted)
	{
		if (!WarPrompt.IsWarQuestion())
		{
			// (The design director, 17 November: Enter marches. He asked for the card himself; not in its first half second.)
			// (The UI director, 17 November, in place of ruling 138(1)'s words: as in the browser, Enter gives the lit
			// order on the landing and the gate cards too, and Esc puts them away. Those orders can be changed again before
			// the month ends. Before a declaration of war, which cannot be taken back, Enter is NOT NOW, below.)
			if (FPlatformTime::Seconds() - WarPromptSince > 0.5)
			{
				ConfirmWar();
			}
			return;
		}
		CloseWarPrompt();
		return;
	}
	if (FaceOff.bVisible && !bScripted)
	{
		// (Ruling 203; "Questions and keys".) On the attack card Enter is the lit button: he opened the card himself.
		// Not in the card's first half second, nor in the result's; and never on a card that opened by itself (ruling 183).
		if (FPlatformTime::Seconds() - FaceOffSince > 0.5)
		{
			if (FaceOff.bResolved)
			{
				CloseFaceOff(); // (the UI director, 17 November: CONTINUE takes Enter and Space)
			}
			else if (FaceOff.CallOffLit() && !FaceOff.bMarch && !FaceOff.bStorm)
			{
				// (the verdict is a long shot or worse, or the pick cannot go: Enter is CALL IT OFF, and the paper line says so)
				const FString Title = FaceOff.Title.ToString();
				CloseFaceOff();
				Notify(FString::Printf(TEXT("%s is called off. Nothing was spent."), *Title), 5.0);
			}
			else if (!FaceOff.bArrival)
			{
				ConfirmAttack();
			}
		}
		return;
	}
	if (!Session || !Map.IsValid() || bWatching || FaceOff.bVisible || Opening.bVisible)
	{
		return;
	}
	// With a newsreel running or a great moment on the screen, the key that ends the month goes on to the next
	// thing instead: it must not end another month unseen.
	if (Newsreel.bOn || Announcements.Num() > 0)
	{
		if (!bScripted)
		{
			if (Newsreel.bOn)
			{
				EndNewsreel();
			}
			else
			{
				DismissAnnouncement();
			}
			return;
		}
		EndNewsreel();
		Announcements.Reset();
	}
	// (Ruling 64.) With the month's card up, the key that ends the month is GIVE ORDERS: it puts the card away, and
	// must not end another month unseen.
	if (!bScripted && bPageOpen && Page.Month.bValid)
	{
		ClosePage();
		return;
	}
	// (Release 2, atom.ts; the UI director under ruling 134(f).) On the raid card of a raid that carries the atomic bomb,
	// Enter is BACK, the lit answer: the bomb is kept, and the raid takes a click. (END THE MONTH clicked goes on as ever.)
	if (bEnterByKey && !bScripted && bPageOpen && Page.Card.bValid && Page.Card.bBomb)
	{
		AtomBackAt = FPlatformTime::Seconds();
		PressPage(Page.Card.Back.Act);
		return;
	}
	// (BACK opens THE ATOMIC PROJECT again: a held or doubled Enter takes no key for its first half second, so that it
	// cannot end the month the bomb was kept in before he has seen the page.)
	if (bEnterByKey && !bScripted && FPlatformTime::Seconds() - AtomBackAt < 0.5)
	{
		return;
	}
	// (Release 2, formations offered; the UI director's marks of 25 November 2026 under ruling 134(f).) A question asked
	// in place on a page's head (form them all, decline them all): Enter is GO BACK, the lit answer, and nothing is
	// formed or declined. The other answer takes a click. (END THE MONTH clicked goes on as ever.)
	if (bEnterByKey && !bScripted)
	{
		const FString Safe = SafeAnswerOnPage();
		if (!Safe.IsEmpty())
		{
			SafeBackAt = FPlatformTime::Seconds();
			PressPage(Safe);
			return;
		}
		// (The page is as it was before the question: a held or doubled Enter takes no key for its first half second,
		// so that it cannot end the month he was still answering in.)
		if (FPlatformTime::Seconds() - SafeBackAt < 0.5)
		{
			return;
		}
	}
	// ---- (release 2, tc.UI.QuietMonths; the campaign playtest of 24 December 2026, finding 1) A month a run of quiet
	// months ends is not asked about armies without orders, by the card or by the nudge: an army that waits, or holds
	// its line, does not hold a run. (What does hold one is the rules' to say, TC.needsYou, once the month is in.)
	if (QuietRun.bOn && QuietRun.bStepping)
	{
		EndAsk.bVisible = false;
		EndNudgeSince = -1.0;
		EndAskedTurn = Session->GetView().Turn;
	}
	// ---- (end release 2)
	// (Rulings 88 and 90.) Armies at the front that have not been touched and have no orders: the month is never
	// barred, but he is asked once, and may tick not to be asked. With the question up, this key is its END THE
	// MONTH: but the question takes no key for its first half second, so that a held or doubled Enter cannot end a
	// month before he has seen it.
	if (EndAsk.bVisible)
	{
		if (FPlatformTime::Seconds() - EndAsk.Since < 0.5)
		{
			return;
		}
		if (bEnterByKey)
		{
			// (Rules 84.3.1; the UI director's ruling of 17 November, one rule for every card: Enter presses the lit
			// button, and the lit button is the safe one.) On the question Enter is SHOW ME, as Tab is: a double Enter
			// shows the armies and never ends the month. END THE MONTH takes a click.
			AnswerEndAsk(true);
			return;
		}
		EndAsk.bVisible = false;
	}
	// ---- (release 2, tc.UI.SmoothMonth; Brian, 16 December 2026: "right now its very choppy, clunky") The nudge stands on
	// END THE MONTH: this press, a second Enter or a click on the pill, ends the month; but not in the nudge's first half
	// second, so that a held or doubled Enter cannot end a month before he has seen it.
	else if (EndNudgeSince >= 0.0 && IsSmoothMonthStyle())
	{
		if (FPlatformTime::Seconds() - EndNudgeSince < 0.5)
		{
			return;
		}
		EndNudgeSince = -1.0;
	}
	// ---- (end release 2)
	else if ((!bScripted || (IsSmoothMonthStyle() && FParse::Param(FCommandLine::Get(), TEXT("TheaterMonthNudge")))) && bAskAtMonthsEnd && EndAskedTurn != Session->GetView().Turn)
	{
		// (Ruling 111(4): the question's number is the button's number.)
		const int32 Idle = Session->GetView().Round.Bright;
		EndAsk.Raised = FMath::Max(Session->GetView().Round.Bright - Session->GetView().Round.Front, 0);
		if (Idle > 0)
		{
			EndAskedTurn = Session->GetView().Turn;
			// ---- (release 2, tc.UI.SmoothMonth; Brian, 16 December 2026: "right now its very choppy, clunky") No card: the
			// first press arms a nudge on END THE MONTH itself for six seconds ("3 ARMIES WITHOUT ORDERS", Enter again to
			// end, Tab to see them), with a soft click, and the map stays live under it. Nothing lit is unsafe (the UI
			// director's ruling of 17 November: Enter presses the lit button, and the lit button is the safe one), because
			// there is no card: only a second, deliberate press ends the month. Asked once a month, as the card was; the
			// Options tick "ask at the month's end" still turns it off. "-TheaterMonthNudge" lets a run that takes pictures
			// arm it, for the picture of the pill.
			if (IsSmoothMonthStyle())
			{
				PutDownArmy(); // (whatever was in hand is let go, as the month's end would: a thing in hand is an order begun, and would let the nudge lapse)
				PutDownFleet();
				PutDownAgent();
				EndNudgeSince = FPlatformTime::Seconds();
				EndNudgeCount = Idle;
				CampaignSounds::Play(this, TEXT("click"), 0.4f);
				return;
			}
			// ---- (end release 2)
			EndAsk.bVisible = true;
			EndAsk.Count = Idle;
			EndAsk.Since = FPlatformTime::Seconds();
			CampaignSounds::Play(this, TEXT("click"), 0.6f);
			return;
		}
	}
	PutDownArmy();
	PutDownFleet();
	ClosePage();
	AdviserSaw(4);
	CampaignSounds::Play(this, TEXT("bell"), 0.5f);
	// Where every corps stands as the month ends, so that the others' marches can be seen from there.
	WatchStood.Reset();
	for (const FViewCorps& Unit : Session->GetView().Corps)
	{
		WatchStood.Add(Unit.Id, Unit.Region);
	}
	// ---- (release 2, tc.UI.MomentBanner) Last month's banners go; and who holds each province, and who is at war, as he
	// ends the month: what changes from here is the month's own.
	bArmsNote = false; // (release 2, tc.UI.BuildDoor: the note on tanks and planes was this month's; the Guide keeps it)
	ForgetMoments();
	MomentHolders = Session->GetView().RegionHolder;
	MomentAtWar = Session->GetView().Blackout;
	// ---- (end release 2)
	// ---- (Release 2, the scramble offer; Brian, 24 November 2026 22:21Z: "i want every air battle playable".) The rules
	// are told before every month's end whether the month may stop on an enemy raid he meets himself: his OPTIONS setting
	// with the Battle rules card's "Scramble your fighters" on, "never" with it off (and in a run that takes pictures).
	// (The reviewer, 25 November: with the switch off the rules are asked nothing new. The rules start at "never" at every
	// load, so "never" is only sent where this load of them was told something else before, the switch since turned off;
	// FCampaignSession::TellScrambleMode keeps what was sent.) Rules without the call are harmless: the session asks them
	// once and logs it. A new month: no scramble answered yet.
	bScrambleRest = false;
	ScrambleRound = 0;
	ScrambleFlown.Reset();
	ScrambleNote.Reset();
	bScrambleWatch = bAlwaysWatch; // (as bWatchAsked below: END THE MONTH AND WATCH holds it for this press only, and MonthAnswered reads it)
	Session->TellScrambleMode(AAirBattle::DefendOn() && !bScripted ? ScrambleMode : FString(TEXT("never")));
	SeaStops = 0;
	Session->TellSeaMode(StopsAtSea()); // (release 2, the row seacommand: and whether the month may stop where his fleet meets the enemy)
	// ---- (end release 2)
	// (Release 2, tc.Speed.MonthAside; the map-speed lane, the whole-world map's month end.) The others' months are
	// played and read on the rules' own thread, so the table's frames go on while they are (1.0 to 1.7 s on the
	// whole-world map in a cloud run); the table takes no order meanwhile (IsAnswering), and the watch or the month's
	// card follows once they are in. The switch off, or a run that takes pictures: at once, as before, inside this call.
	const bool bWatchAsked = bAlwaysWatch; // (END THE MONTH AND WATCH holds it for this press only)
	bMonthTurning = true;
	// ---- (release 2, tc.UI.SmoothMonth; Brian, 16 December 2026: "right now its very choppy, clunky") Evening comes over
	// the table at once, while the rules play the world's month (1.0 to 1.7 s): the wait reads as the day ending, not as a
	// table frozen. Every way out of the month comes back to morning: FinishMonth (the tour's end, a month with nothing to
	// watch, his country fallen, a scramble's answer through MonthAnswered), and EnterCampaign for a war begun or read in
	// before the answer came. (In a run that takes pictures the month is played inside this call, and morning follows in it.)
	if (IsSmoothMonthStyle())
	{
		EndNudgeSince = -1.0;
		for (TActorIterator<ACampaignEnvironment> Room(GetWorld()); Room; ++Room)
		{
			Room->SetMonthsEnd(true);
		}
	}
	// ---- (end release 2)
	// (Release 2, tc.UI.QuietMonths: from here the month is ended. A run that pressed for it weighs its answer in MonthAnswered.)
	QuietRun.bSent = QuietRun.bOn && QuietRun.bStepping;
	bQuietPressTaken = QuietRun.bSent;
	const TWeakObjectPtr<ACampaignPlayerController> Self(this);
	Session->EndMonthAside(!bScripted, [Self, bWatchAsked](FMonthResult&& Played)
	{
		if (ACampaignPlayerController* Me = Self.Get())
		{
			Me->bMonthTurning = false;
			Me->Month = MoveTemp(Played);
			Me->MonthPlayed(bWatchAsked);
		}
	});
}

void ACampaignPlayerController::MonthPlayed(bool bWatchAsked)
{
	bScrambleWatch = bWatchAsked; // (the join: what this press asked, read by MonthAnswered now and after each scramble)
	// ---- (Release 2, the scramble offer) "-TheaterAirScrambleDemo": until the warplanes thread's month stop lands, the
	// bridge's stand-in is asked once, after the month's answer has come, for an enemy raid on him now; where it has one,
	// the month is treated as having stopped there (the month's real answer kept aside, and shown when the scramble ends).
	// The stand-in books nothing. With the switch off it is not asked.
	static const bool bScrambleDemo = FParse::Param(FCommandLine::Get(), TEXT("TheaterAirScrambleDemo"));
	if (bScrambleDemo && !Month.Scramble.bValid && Month.Steps.Num() > 0 && Month.Fallen.IsEmpty() && AAirBattle::DefendOn() && !bScripted)
	{
		// (the join's review mend: this runs from EndMonthAside's callback, where EndMonth's Session is not in scope, and
		// perhaps frames after it; the session is fetched again here, and asked nothing where the war is no longer running)
		FCampaignSession* Session = GetSession();
		FScrambleOffer Demo;
		if (Session && Session->ScrambleDemo(Demo))
		{
			Month.Scramble = Demo;
			UE_LOG(LogTheater, Display, TEXT("Scramble (demonstration): TC.scrambleDemo offers %s, a %s raid on %s (%d)"), *Demo.Id, *Demo.Adjective, *Demo.Name, Demo.Target);
		}
		else
		{
			UE_LOG(LogTheater, Display, TEXT("Scramble (demonstration): TC.scrambleDemo has no enemy raid on him now"));
		}
	}
	// ---- (end release 2)
	if (!bHelpSeen)
	{
		bHelpSeen = true; // a month has been played: the reminder of the keys folds away into its mark
		SaveOptions();
	}
	WatchIndex = 0;
	if (const ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
	{
		WatchReturnFocus = Eye->GetFocus();
		WatchReturnZoom = Eye->GetZoom();
	}
	MonthAnswered();
}

void ACampaignPlayerController::MonthAnswered()
{
	// ---- (Release 2, the scramble offer) The month stopped where an enemy raid meets his fighters: its card first, and
	// the rest of the month waits on his answer (which comes back here, through TakeScrambleAnswer). With the switch off
	// a scramble that still comes is left to his staff at once, and the month goes on below as it always has.
	// (Release 2, tc.UI.QuietMonths: an enemy raid that meets his fighters is a battle of his. Its card comes as ever, and
	// a run of quiet months stops with this month whatever he answers.)
	if (QuietRun.bOn && Month.Scramble.bValid)
	{
		QuietRun.bCardCame = true;
	}
	// (And so it does where a fleet of his has met the enemy.)
	if (QuietRun.bOn && Month.Sea.bValid)
	{
		QuietRun.bCardCame = true;
	}
	// (And before anything of the month: where a fleet of his has met the enemy it has not been played yet, and all of it
	// waits on that card; Campaign/CampaignSeaOffer.cpp.)
	if ((Month.Sea.bValid && OfferSea()) || (Month.Scramble.bValid && OfferScramble()))
	{
		return;
	}
	// ---- (end release 2)
	// ---- (release 2, tc.UI.QuietMonths; the campaign playtest of 24 December 2026, finding 1) A month a run of quiet
	// months ended: the rules are asked whether the month now open needs him. While it does not, and the run has months
	// left, the month is closed as every month is (FinishMonth: the table, the new holders, the save), but without the
	// others' moves, the seals or the card, and the next month's end follows from PlayerTick. Where it stops, the month
	// is shown as any month is, below, and its card opens with the rules' line at its head.
	if (QuietRun.bOn && QuietRun.bSent && QuietMonthGoesOn())
	{
		QuietRun.bPassing = true;
		FinishMonth();
		QuietRun.bPassing = false;
		QuietRun.NextAt = FPlatformTime::Seconds() + QuietRunBreath;
		return;
	}
	// ---- (end release 2)
	// (the join: e5e793c3 plays the month aside and passes MonthPlayed whether this press asked to watch; scramble's later
	// answers come back here too, so the press's ask is read from what END THE MONTH kept for the month)
	const bool bWatchAsked = bScrambleWatch;
	// (Ruling 203.) The month's card is the first thing he sees: the other countries' moves play first only where he
	// has asked for that (Options, or END THE MONTH AND WATCH), and are TOUR THE MAP on the card otherwise.
	// ---- (release 2, the enemy's month near you; Brian, 24 November 2026: "when the AI nations are doing their turn,
	// show movements around my territories or if my units are attacked so i know whats going on".) With the option on
	// (it is, unless he turns it off), the eye goes first to each of the others' months that came near his ground or
	// touched him, draws its moves, and comes back; the card follows. "-TheaterWatchNear" has a run that takes
	// pictures watch the month so where it would have watched every move.
	static const bool bNearPictures = FParse::Param(FCommandLine::Get(), TEXT("TheaterWatchNear"));
	const bool bWatchEvery = (bWatchAsked && !(bNearPictures && bEnemyMoves)) || (bShowsFirst && !bScripted);
	NearCount = 0;
	NearShown = 0;
	NearStopPlaces.Reset();
	NearStopInks.Reset();
	// (the 3D pre-check, 24 Nov 18:44Z: "Allies' battles near you" as it stands now holds for this whole watch, so that a
	// switch made while it plays cannot put its stops and pings out of step)
	bAlliesThisWatch = bAlliesNear;
	// (new units ready: last month's plate goes with it)
	ReadyUnits.Reset();
	bReadyDue = false;
	ReadySaid = -1;
	// ---- (release 2, tc.UI.SmoothMonth; Brian, 16 December 2026: "right now its very choppy, clunky") The stops picked
	// for a calm tour: none yet (all near stops are shown where none are picked).
	NearPicked.Reset();
	NearPauses.Reset();
	NearLeftOut = 0;
	// ---- (end release 2)
	if (bEnemyMoves && !bWatchEvery && (!bScripted || (bWatchAsked && bNearPictures)))
	{
		// ---- (release 2, tc.UI.SmoothMonth) At most three stops, the three that matter most to him, in their own order;
		// the rest happened all the same (WatchNextStep), and are on the month's card (TOUR THE MAP).
		if (IsSmoothMonthStyle())
		{
			PickNearStops();
		}
		// ---- (end release 2)
		for (int32 StepIndex = 0; StepIndex < Month.Steps.Num(); ++StepIndex)
		{
			const FMonthStep& Step = Month.Steps[StepIndex];
			if (IsShownNearStep(StepIndex))
			{
				++NearCount;
				// (round 2: each stop's place and ink, for TAKE ME THERE and the corner pings)
				const TArray<FStepArrow> Drawn = NearStopArrows(Step, bAlliesThisWatch);
				const std::vector<TheaterEnemyMoves::FArrow> Kinds = NearStopKinds(Drawn);
				const int32 Pick = TheaterEnemyMoves::Worst(Kinds);
				const TheaterEnemyMoves::FInk Ink = Pick >= 0 ? TheaterEnemyMoves::PingInk(Kinds[static_cast<size_t>(Pick)]) : TheaterEnemyMoves::FInk();
				NearStopPlaces.Add(Pick >= 0 ? Drawn[Pick].To : INDEX_NONE);
				NearStopInks.Add(FColor(Ink.R, Ink.G, Ink.B, 255));
			}
		}
	}
	bWatchNear = NearCount > 0;
	bNearShownThisMonth = bWatchNear && Month.Steps.Num() > 0; // (release 2, tc.UI.SeaWaits: kept until the next month's end)
	if (Month.Steps.Num() > 0 && (bWatchEvery || bWatchNear))
	// ---- (end release 2)
	{
		// Other nations did things: go and look at each in turn, quickly.
		bWatching = true;
		WatchNext = 0.0;
		// (Dusk when the month ends: evening comes over the table while the rest of the world moves.)
		for (TActorIterator<ACampaignEnvironment> Room(GetWorld()); Room; ++Room)
		{
			Room->SetMonthsEnd(true);
		}
		if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
		{
			// ---- (release 2, tc.UI.SmoothMonth; Brian, 16 December 2026: "right now its very choppy, clunky") The tour
			// near him is not hurried: the eye eases from stop to stop, arriving in about a second, and comes home as
			// calmly (FinishMonth, PlayerTick). The whole month's tour keeps its hurried rate.
			if (IsSmoothMonthStyle() && bWatchNear && !bWatchEvery)
			{
				Eye->SetHurry(false);
				Eye->SetGlide(SmoothTourGlide);
				SmoothGlideUntil = 0.0;
				bSmoothGlide = true;
			}
			else
			{
				if (bSmoothGlide || SmoothGlideUntil > 0.0)
				{
					EndSmoothGlide(); // (a calm travel still running from the last month's tour gives way to the hurried one)
				}
				Eye->SetHurry(true);
			}
			// ---- (end release 2)
		}
	}
	else
	{
		FinishMonth();
	}
}

// ---- (Release 2, the scramble offer; Brian, 24 November 2026 22:21Z: "i want every air battle playable".) In the enemy's
// month the campaign stops where an enemy raid on his ground meets his fighters (TC.endMonth's answer carries scramble in
// place of the month's card; air-battles/every-kind/CONTRACT.md section 7). The eye goes to the place and a card offers
// SCRAMBLE: taken, he flies his fighters against the raid in the battle in the air (AAirBattle, his side the defender);
// the rules keep his result at TC.battleEnd, and TC.endMonth once more plays the month from the same moment with it in
// place of the staff's dice (Rules/scramble-offer.ts, as the month that stops at sea: Campaign/CampaignSeaOffer.cpp). Left
// to the staff, TC.scrambleLeave's answer is the month as they fought it. Every answer comes back through MonthAnswered,
// the one handler of the month's answer: another scramble, or the month's watch and card as ever. The demonstration
// (-TheaterAirScrambleDemo) books nothing: when it ends, the month's answer in hand is shown.

namespace
{
	/** A scramble's cards a month: past this many, the month's other raids are left to his staff (the card's tick, ticked). */
	constexpr int32 ScrambleCardsAMonth = 3;
	/** And past this many stops at all the rules are told to stop none and the month is ended again; the log says so. */
	constexpr int32 ScrambleStopsAMonth = 8;
}

bool ACampaignPlayerController::OfferScramble()
{
	++ScrambleRound;
	const FScrambleOffer Offer = Month.Scramble;
	Month.Scramble = FScrambleOffer();
	ScrambleMonth = Month; // (the month's answer in hand, shown where the next answer is not a month's)
	if (ScrambleRound > ScrambleStopsAMonth)
	{
		UE_LOG(LogTheater, Warning, TEXT("Scramble: the month has stopped %d times; %s is not answered, and the rules are told to stop no more this month"), ScrambleRound, *Offer.Id);
		FCampaignSession* Session = GetSession();
		if (ScrambleRound > ScrambleStopsAMonth + 1 || ScrambleMonth.Steps.Num() > 0 || !Session)
		{
			return false; // (told once already, or the demonstration's: the month's answer in hand is shown)
		}
		Session->TellScrambleMode(TEXT("never")); // (told again as the next month is ended)
		EndMonthAgain();
		return true;
	}
	const bool bSwitchOn = AAirBattle::DefendOn();
	// (The reviewer, 25 November: OPTIONS' "Scramble offers: NEVER" holds too, though the rules were told and still stop.)
	const bool bNever = ScrambleMode == TEXT("never");
	if (!bSwitchOn || bScripted || bNever || bScrambleRest || ScrambleRound > ScrambleCardsAMonth)
	{
		// (the switch off, a run that takes pictures, Scramble offers NEVER, the card's tick, or enough cards this month:
		// his staff meet it, and every raid left this month, at once)
		UE_LOG(LogTheater, Display, TEXT("Scramble: %s left to the staff at once (%s)"), *Offer.Id,
			!bSwitchOn ? TEXT("Scramble your fighters is off") : bScripted ? TEXT("a run that takes pictures") : bNever ? TEXT("Scramble offers is NEVER")
			: bScrambleRest ? TEXT("the rest of the month is settled") : TEXT("enough cards this month"));
		LeaveScramble(Offer.Id, true);
		return true;
	}
	if (bFrameHidden)
	{
		ToggleFrame(); // (the card stands in the frame)
	}
	// The eye goes to the place the raid is heading for, as it does after a raid of his. (Not in a run that takes pictures.)
	FString Shots;
	const bool bPictures = FParse::Value(FCommandLine::Get(), TEXT("TheaterShots="), Shots, false);
	if (Map.IsValid() && Map->GetData().Regions.IsValidIndex(Offer.Target) && !bPictures)
	{
		if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
		{
			const FVector2D At = Map->GetData().Regions[Offer.Target].Center;
			Eye->GoTo(Map->MapToWorld(At.X, At.Y), FMath::Clamp(Eye->GetZoom(), 0.3f, 0.45f));
		}
	}
	Scramble = FScrambleCard();
	Scramble.bVisible = true;
	Scramble.Offer = Offer;
	Scramble.Since = FPlatformTime::Seconds();
	if (ScrambleRound > 1)
	{
		// (a later stop in the month rings for itself; the first comes in the same moment as END THE MONTH's own bell,
		// which is enough: two bells at once, the reviewer, 25 November)
		CampaignSounds::Play(this, TEXT("bell"), 0.6f);
	}
	UE_LOG(LogTheater, Display, TEXT("Scramble: the month stops on %s, a %s raid on %s (%d)%s"), *Offer.Id, *Offer.Adjective, *Offer.Name, Offer.Target, Offer.bDemo ? TEXT(", the bridge's demonstration") : TEXT(""));
	return true;
}

void ACampaignPlayerController::AnswerScramble(bool bFly)
{
	if (!Scramble.bVisible || FPlatformTime::Seconds() - Scramble.Since < 0.5)
	{
		return; // (no card, or a doubled press in its first half second)
	}
	const FScrambleOffer Offer = Scramble.Offer;
	bScrambleRest = Scramble.bRest;
	Scramble = FScrambleCard();
	FCampaignSession* Session = GetSession();
	UWorld* Here = GetWorld();
	if (!bFly || !Session || !Here)
	{
		CampaignSounds::Play(this, TEXT("click"), 0.6f);
		LeaveScramble(Offer.Id, bScrambleRest);
		return;
	}
	if (!Map.IsValid() || TActorIterator<AAirBattle>(Here) || TActorIterator<ALandBattle>(Here))
	{
		// (FlyLive's guards: no table, or a battle already up, a set piece's or a land battle's. Two scenes never run at
		// once: his staff meet the raid, and the month goes on. The reviewer, 25 November.)
		UE_LOG(LogTheater, Warning, TEXT("Scramble: %s cannot open (no table, or a battle is already up); left to the staff"), *Offer.Id);
		CampaignSounds::Play(this, TEXT("click"), 0.6f);
		LeaveScramble(Offer.Id, bScrambleRest);
		return;
	}
	CampaignSounds::Play(this, TEXT("stamp"), 0.6f);
	AAirBattle* Sky = Here->SpawnActor<AAirBattle>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!Sky)
	{
		LeaveScramble(Offer.Id, bScrambleRest);
		return;
	}
	const TWeakObjectPtr<ACampaignPlayerController> Self(this);
	Sky->HandBack = [Self](const FString& EndJson)
	{
		if (ACampaignPlayerController* Me = Self.Get())
		{
			Me->ScrambleHandBack(EndJson);
		}
	};
	if (!Sky->BeginLiveCall(Session, TEXT("scrambleStart"), FCampaignSession::ScrambleArgs(Offer.Id)))
	{
		// (the rules would not open it after all: his staff meet the raid, and the month goes on. The words are kept to be
		// said with the month's first line too, which takes the line under the map: see ScrambleNote.)
		Sky->HandBack = nullptr;
		Sky->Destroy();
		const FString Cannot = TEXT("This raid cannot be flown in the battle in the air: your staff meets it.");
		Notify(Cannot, 6.0);
		ScrambleNote = ScrambleNote.IsEmpty() ? Cannot : ScrambleNote + TEXT(" ") + Cannot;
		LeaveScramble(Offer.Id, bScrambleRest);
		return;
	}
	LiveRaid = Sky;
	ScrambleFlown = Offer.Id;
	UE_LOG(LogTheater, Display, TEXT("Scramble: %s opened live, his side the defence"), *Offer.Id);
}

void ACampaignPlayerController::ForgetScramble()
{
	Scramble = FScrambleCard();
	ScrambleMonth = FMonthResult();
	ScrambleRound = 0;
	bScrambleRest = false;
	ScrambleFlown.Reset();
	ScrambleNote.Reset();
}

void ACampaignPlayerController::ToggleScrambleRest()
{
	if (Scramble.bVisible)
	{
		Scramble.bRest = !Scramble.bRest;
	}
}

void ACampaignPlayerController::LeaveScramble(const FString& Id, bool bRest)
{
	FCampaignSession* Session = GetSession();
	if (!Session)
	{
		return;
	}
	if (ScrambleMonth.Steps.Num() > 0)
	{
		// (the demonstration: the month has been played, and its answer is in hand)
		FString Json;
		if (!Session->ScrambleLeave(Id, bRest, Json))
		{
			Json.Reset(); // (the call failed: the month's answer in hand is shown, and the log says so)
		}
		TakeScrambleAnswer(Json);
		return;
	}
	// The month waits on his word: its answer is a whole month's, and is read on the rules' thread as END THE MONTH's is.
	ScrambleMonth = FMonthResult();
	bMonthTurning = true;
	const TWeakObjectPtr<ACampaignPlayerController> Self(this);
	Session->ScrambleLeaveAside(Id, bRest, !bScripted, [Self, Id](bool bAnswered, FMonthResult&& Played)
	{
		ACampaignPlayerController* Me = Self.Get();
		if (!Me)
		{
			return;
		}
		Me->bMonthTurning = false;
		if (!bAnswered)
		{
			UE_LOG(LogTheater, Warning, TEXT("Scramble: the rules have no month waiting on %s; the month is ended again"), *Id);
			Me->EndMonthAgain();
			return;
		}
		Me->Month = MoveTemp(Played);
		Me->SeaAnswered();
	});
}

void ACampaignPlayerController::ScrambleHandBack(const FString& EndJson)
{
	LiveRaid.Reset();
	const FString Id = ScrambleFlown;
	ScrambleFlown.Reset();
	if (Id.IsEmpty())
	{
		return; // (the war it belonged to has gone from the table: ForgetScramble)
	}
	if (EndJson.IsEmpty() || EndJson == TEXT("null"))
	{
		// The way out: the battle closed with no result (its rules failed, or it was taken down), so nothing of it is
		// booked, and his staff meet the raid as they would have.
		UE_LOG(LogTheater, Warning, TEXT("Scramble: the battle for %s closed with no result; left to the staff (TC.scrambleLeave)"), *Id);
		LeaveScramble(Id, bScrambleRest);
		return;
	}
	TakeScrambleAnswer(EndJson);
}

void ACampaignPlayerController::TakeScrambleAnswer(const FString& Json)
{
	FCampaignSession* Session = GetSession();
	FMonthResult Next;
	FString Note;
	if (Session && Session->ReadMonthAnswer(Json, Next, Note))
	{
		Month = MoveTemp(Next);
	}
	else
	{
		if (ScrambleMonth.Steps.Num() == 0)
		{
			// The month waited on this raid, and nothing of it has been played: the rules have kept what he fought
			// ("again": true), and it is ended once more from the same moment, with his result in place of the dice. (The
			// month tells of the raid itself, so the answer's note is only logged.)
			UE_LOG(LogTheater, Display, TEXT("Scramble: the raid is met (%s); the month is ended again with it"), *Note);
			EndMonthAgain();
			return;
		}
		// (not a month's answer: the stand-in's, which books nothing, or a call that failed; the month in hand is shown)
		if (Json.IsEmpty())
		{
			UE_LOG(LogTheater, Warning, TEXT("Scramble: no answer from the rules; the month's answer in hand is shown"));
		}
		else
		{
			UE_LOG(LogTheater, Display, TEXT("Scramble: the answer is not a month's (%s); the month's answer in hand is shown"), *Json.Left(160));
		}
		Month = ScrambleMonth;
	}
	ScrambleMonth = FMonthResult();
	if (!Note.IsEmpty())
	{
		// (said now, under a next card or over the month's watch; and kept, to be said again with the month's first line,
		// which would otherwise take its place at once: FinishMonth)
		Notify(Note, 9.0);
		ScrambleNote = ScrambleNote.IsEmpty() ? Note : ScrambleNote + TEXT(" ") + Note;
	}
	if (!Session || !Map.IsValid())
	{
		return;
	}
	// (the month runs on from here as it does from TC.endMonth's answer; every move watched where it was ended to be watched)
	WatchIndex = 0;
	const bool bWasWatching = bAlwaysWatch;
	bAlwaysWatch = bScrambleWatch;
	MonthAnswered();
	bAlwaysWatch = bWasWatching;
}

FString ACampaignPlayerController::ScrambleTitle() const
{
	const FScrambleOffer& Offer = Scramble.Offer;
	const FString Who = Offer.Adjective.IsEmpty() ? FString(TEXT("An enemy")) : (FString(TEXT("AEIOU")).Contains(Offer.Adjective.Left(1)) ? TEXT("An ") : TEXT("A ")) + Offer.Adjective;
	return Offer.Name.IsEmpty() ? Who + TEXT(" raid is coming") : FString::Printf(TEXT("%s raid on %s"), *Who, *Offer.Name);
}

FString ACampaignPlayerController::ScrambleBody() const
{
	const FScrambleOffer& Offer = Scramble.Offer;
	if (!Offer.Words.IsEmpty())
	{
		return Offer.Words; // (the rules' own words: who is coming, about how many, what he has to meet them)
	}
	// (rules that give no words: the figures they do give)
	TArray<FString> Said;
	if (Offer.Bombers >= 0)
	{
		Said.Add(Offer.Escorts > 0 ? FString::Printf(TEXT("About %d bombers are coming, with %d fighters as escort."), Offer.Bombers, Offer.Escorts)
			: FString::Printf(TEXT("About %d bombers are coming."), Offer.Bombers));
	}
	if (Offer.Fighters >= 0)
	{
		Said.Add(FString::Printf(TEXT("About %d of your fighters can rise to meet them."), Offer.Fighters));
	}
	return Said.Num() > 0 ? FString::Join(Said, TEXT(" ")) : FString(TEXT("Your fighters can rise to meet it."));
}
// ---- (end release 2, the scramble offer)

void ACampaignPlayerController::PlayLastReel()
{
	if (LastReel.Num() == 0 || Newsreel.bOn)
	{
		return;
	}
	ClosePage();
	bMonthCardDue = true; // (the month's card comes back when the film is over)
	PlayNewsreel(LastReelDate, LastReel);
}

void ACampaignPlayerController::EndMonthAndWatch()
{
	bAlwaysWatch = true;
	EndMonth();
	bAlwaysWatch = false;
}

void ACampaignPlayerController::WatchNextStep()
{
	// ---- (release 2, the enemy's month near you) Only the others' months that came near him; what is passed over
	// happened all the same: its armies are seen where it left them when the next one is shown.
	// (release 2, tc.UI.SmoothMonth: and of those, only the stops picked for the calm tour, where any were: IsShownNearStep)
	while (bWatchNear && Month.Steps.IsValidIndex(WatchIndex) && !IsShownNearStep(WatchIndex))
	{
		++WatchIndex;
	}
	// ---- (end release 2)
	// Unless he has asked to watch everything (V), the player is shown only the moves that touch him; the rest
	// have happened all the same, and are in the month's news.
	while (!bWatchNear && !bWatchAll && Month.Steps.IsValidIndex(WatchIndex) && !Month.Steps[WatchIndex].bMine)
	{
		++WatchIndex;
	}
	if (!Month.Steps.IsValidIndex(WatchIndex))
	{
		FinishMonth();
		return;
	}
	const FMonthStep& Step = Month.Steps[WatchIndex++];
	// ---- (release 2, the enemy's month near you) Its arrows, grown from nothing once the eye is on its way (PlayerTick).
	NearShown += bWatchNear ? 1 : 0;
	if (bWatchNear)
	{
		// (Speed, tc.Speed.SteadyGlide: the tour's stops by name in the log, so that the long frame each one's laying
		// makes and the eye's step after it can be read from a flight and from a played month alike)
		UE_LOG(LogTheater, Display, TEXT("Tour near him: stop %d of %d (%s), the war as it stood then laid and the eye sent on, %s"), NearShown, NearCount, *Step.Nation, bSmoothGlide ? TEXT("calmly") : TEXT("in a hurry"));
	}
	WatchNation = Step.Nation;
	ClearStepArrows();
	TakeRegion = INDEX_NONE;
	if (bEnemyMoves && Step.Arrows.Num() > 0 && Map.IsValid())
	{
		ArrowsShown = NearStopArrows(Step, bAlliesThisWatch); // (round 2: his allies' battles only with their switch on)
		// (round 2, TAKE ME THERE: the stop's place is where its worst arrow ends: an attack on him, then an army
		// coming at him, then whatever else is drawn)
		const int32 Pick = TheaterEnemyMoves::Worst(NearStopKinds(ArrowsShown));
		TakeRegion = Pick >= 0 ? ArrowsShown[Pick].To : INDEX_NONE;
		if (bWatchNear)
		{
			ArrowsSince = FPlatformTime::Seconds() + 0.3; // (the eye sets off first)
			bArrowsGrowing = true;
		}
		else
		{
			// (the 3D pre-check, 24 Nov 18:14Z: the whole month's tour stays at a step under a second, too short to watch
			// an arrow grow: there they are laid whole at once)
			Map->ShowStepArrows(ArrowsShown, 1.0f);
		}
	}
	// ---- (end release 2)
	// The armies are seen to march: every corps that stands somewhere new since the last step goes there on the table.
	TArray<FCorpsMove> Marches;
	for (const FViewCorps& Unit : Step.View.Corps)
	{
		const int32* Was = WatchStood.Find(Unit.Id);
		if (Was && *Was != Unit.Region)
		{
			FCorpsMove& March = Marches.AddDefaulted_GetRef();
			March.CorpsId = Unit.Id;
			March.Path.Add(Unit.Region);
		}
	}
	WatchStood.Reset();
	for (const FViewCorps& Unit : Step.View.Corps)
	{
		WatchStood.Add(Unit.Id, Unit.Region);
	}
	// (Waste, 26 December 2026, tc.Speed.RestSpread 2.) Each stop held the map still for the whole of its war just as the
	// eye set off, some 0.4 s on the map of the whole world, up to three times a month. As at the month's end, the ground
	// and the armies now, the season and the rest in the frames after. A stop that comes before the last one's parts are
	// all laid lays its own from the first.
	const bool bRestLater = SpreadsRest() && CVarRestSpread.GetValueOnGameThread() >= 2;
	MonthLaid = FMonthLaid();
	MonthLaid.bOn = !bScripted;
	MonthLaid.bStop = true;
	ShowWar(Step.View, Marches, nullptr, bRestLater);
	RestStop = bRestLater ? WatchIndex - 1 : INDEX_NONE;
	// Where there was fighting, the field smokes.
	for (int32 RegionId : Step.Battles)
	{
		Map->AddBattleSmoke(RegionId);
	}
	if (Step.Battles.Num() > 0 && !Step.bMine)
	{
		CampaignSounds::Play(this, TEXT("field_gun"), 0.25f);
	}
	if (Step.Battles.Num() > 0 || Step.Raids.Num() > 0 || Step.SeaFights.Num() > 0)
	{
		BattleMusicUntil = FPlatformTime::Seconds() + (Step.bMine ? 9.0 : 5.0);
	}
	// A coast shelled from the sea smokes, and the guns are heard.
	for (int32 Coast : Step.Shelled)
	{
		Map->AddBattleSmoke(Coast);
	}
	if (Step.Shelled.Num() > 0)
	{
		CampaignSounds::Play(this, TEXT("ship_guns"), Step.bMine ? 0.5f : 0.3f);
		BattleMusicUntil = FPlatformTime::Seconds() + (Step.bMine ? 8.0 : 4.0);
	}
	// Where fleets fought, the guns are seen and heard over the water.
	for (int32 Zone : Step.SeaFights)
	{
		Map->AddSeaBattle(Zone);
	}
	// (release 1) And the ships that went down in them are seen to go: the biggest first, no more than six of a month's fight.
	{
		static const TCHAR* Order[] = { TEXT("bb"), TEXT("cv"), TEXT("ca"), TEXT("dd"), TEXT("ss") };
		int32 Shown = 0;
		for (const TCHAR* Class : Order)
		{
			for (const FSinking& Sinking : Step.Sinkings)
			{
				// (a ship sunk at her moorings by a raid on a harbour has no sea, zone -1: she is not counted among the six
				// the chart shows going down. The pre-check, 19:36Z on 19 November 2026.)
				for (int32 Each = 0; Sinking.Zone >= 0 && Sinking.Class == Class && Each < FMath::Min(Sinking.Count, 2) && Shown < 6; ++Each)
				{
					Map->AddSinking(Sinking.Zone, Sinking.Nation, Sinking.Class, Shown++);
				}
			}
		}
	}
	Remember(Step.Sinkings); // (Brian's memorial card: the battleships and carriers among them, by name)
	if (Step.SeaFights.Num() > 0)
	{
		CampaignSounds::Play(this, TEXT("ship_guns"), Step.bMine ? 0.5f : 0.3f);
	}
	// The raids of the month are flown again, each group from its own airfield.
	for (const FSortie& Raid : Step.Raids)
	{
		Map->FlySortie(Raid);
	}
	if (Step.Raids.Num() > 0)
	{
		CampaignSounds::Play(this, Step.Raids[0].bBombers ? TEXT("bomber_drone") : TEXT("fighter_pass"), 0.35f);
	}

	// Travel to where it happened.
	if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
	{
		FVector2D Middle = FVector2D::ZeroVector;
		int32 Count = 0;
		for (int32 RegionId : Step.Focus)
		{
			if (Map->GetData().Regions.IsValidIndex(RegionId))
			{
				Middle += Map->GetData().Regions[RegionId].Center;
				++Count;
			}
		}
		if (Count == 0)
		{
			// Nothing on land: a fight at sea is looked at where it was.
			for (int32 Zone : Step.SeaFights)
			{
				if (Map->GetData().Seas.IsValidIndex(Zone))
				{
					Middle += Map->GetData().Seas[Zone].Center;
					++Count;
				}
			}
		}
		// ---- (release 2, the enemy's month near you) Where the step has arrows, the eye takes them all in: their middle,
		// as far back as their farthest end needs (Campaign/EnemyMoves, within the watch's own range).
		FVector2D ArrowsMiddle = FVector2D::ZeroVector;
		double ArrowsReach = 0.0;
		if (ArrowsShown.Num() > 0 && Map->FrameStepArrows(ArrowsShown, ArrowsMiddle, ArrowsReach))
		{
			const double Zoom = TheaterEnemyMoves::ZoomFor(ArrowsReach, Map->UnitScale, Eye->MinDistance, Eye->MaxDistance);
			Eye->GoTo(Map->MapToWorld(ArrowsMiddle.X, ArrowsMiddle.Y), static_cast<float>(Zoom));
			Count = 0; // (looked at already)
		}
		// ---- (end release 2)
		if (Count > 0)
		{
			Middle /= Count;
			Eye->GoTo(Map->MapToWorld(Middle.X, Middle.Y), FMath::Clamp(WatchReturnZoom, 0.42f, 0.6f));
		}
	}
	// Brian asked for this to go by very fast: about half a second a nation, a little longer when it is
	// the player's own ground or troops that were hit.
	if (Step.bMine)
	{
		CampaignSounds::Play(this, TEXT("explosion"), 0.3f);
	}
	// (a raid takes its time to fly: long enough to see it reach the target when it is the player's sky)
	double Pause = Step.Raids.Num() > 0 ? (Step.bMine ? 6.0 : 2.2) : Step.Sinkings.Num() > 0 ? 6.4 : Step.SeaFights.Num() > 0 && Step.Battles.Num() == 0 ? (Step.bMine ? 2.4 : 1.4) : Step.bMine ? 1.3 : Step.bMarchOnly ? 0.55 : 0.8;
	// ---- (release 2, the enemy's month near you) Watching only what came near him, each stop is long enough to read
	// its sentence, which is told in his side's words.
	if (bWatchNear)
	{
		int32 Attacks = 0, Lost = 0, Moves = 0;
		for (const FStepArrow& Arrow : Step.Arrows)
		{
			if (Arrow.bAlly && !bAlliesThisWatch)
			{
				continue;
			}
			Attacks += Arrow.Kind == 1 ? 1 : 0;
			Lost += Arrow.Kind == 1 && Arrow.bTaken && !Arrow.bAlly ? 1 : 0;
			Moves += Arrow.Kind == 0 ? 1 : 0;
		}
		Pause = TheaterEnemyMoves::Pause(Attacks, Lost, Moves, Step.Raids.Num() > 0 ? Pause : 0.0, Step.Sinkings.Num() > 0 ? Pause : 0.0);
		// ---- (release 2, tc.UI.SmoothMonth) The calm tour's stops share about eight seconds (PickNearStops)
		if (NearPicked.Num() > 0 && NearPauses.IsValidIndex(NearShown - 1))
		{
			Pause = NearPauses[NearShown - 1];
		}
		// ---- (end release 2)
	}
	// (round 2: his allies' battles have a sentence of their own, after his)
	FString NearSaid = Step.NearNote;
	if (bAlliesThisWatch && !Step.AllyNote.IsEmpty())
	{
		NearSaid = NearSaid.IsEmpty() ? Step.AllyNote : NearSaid + TEXT(" ") + Step.AllyNote;
	}
	Notify(bWatchNear && !NearSaid.IsEmpty() ? NearSaid : Step.Note, Pause + 0.3);
	// ---- (end release 2)
	WatchNext = FPlatformTime::Seconds() + Pause;
	// ---- (release 2, the front you can read: the ink of this step's ground runs within the step, so the next step never cuts it short)
	if (Map.IsValid())
	{
		Map->FitInk(Pause);
	}
	// ---- (end release 2)
}

// ---- (release 2, the enemy's month near you; Brian, 24 November 2026)
bool ACampaignPlayerController::IsNearStep(const FMonthStep& Step) const
{
	const FCampaignSession* Session = GetSession();
	const FString Human = Session ? Session->GetView().Human : FString();
	return (Step.bNear || (bAlliesThisWatch && Step.bNearAllies)) && !Human.IsEmpty() && Step.Nation != Human;
}

// ---- (release 2, tc.UI.SmoothMonth; Brian, 16 December 2026: "right now its very choppy, clunky")
bool ACampaignPlayerController::IsShownNearStep(int32 StepIndex) const
{
	if (!Month.Steps.IsValidIndex(StepIndex) || !IsNearStep(Month.Steps[StepIndex]))
	{
		return false;
	}
	// (with no stops picked, every near stop is shown, as before)
	return NearPicked.Num() == 0 || NearPicked.Contains(StepIndex);
}

int32 ACampaignPlayerController::NearStopRank(const FMonthStep& Step) const
{
	// What matters most to him first: ground of his lost, then an attack on him (or his own corps falling back), then a
	// raid or a sinking that touched him, then armies only coming near (and his allies' battles near him).
	bool bLost = false, bAttacked = false;
	for (const FStepArrow& Arrow : Step.Arrows)
	{
		if (Arrow.bAlly)
		{
			continue;
		}
		if (Arrow.Kind == 1 || Arrow.Kind == 2)
		{
			bAttacked = true;
			bLost = bLost || (Arrow.Kind == 1 && Arrow.bTaken);
		}
	}
	if (bLost)
	{
		return 0;
	}
	if (bAttacked)
	{
		return 1;
	}
	if (Step.bMine && (Step.Raids.Num() > 0 || Step.Sinkings.Num() > 0))
	{
		return 2;
	}
	return 3;
}

double ACampaignPlayerController::NearStopPause(const FMonthStep& Step) const
{
	// (as WatchNextStep times a stop of the tour near him, before the calm tour shares its seconds out)
	const double Flown = Step.Raids.Num() > 0 ? (Step.bMine ? 6.0 : 2.2) : Step.Sinkings.Num() > 0 ? 6.4 : Step.SeaFights.Num() > 0 && Step.Battles.Num() == 0 ? (Step.bMine ? 2.4 : 1.4) : Step.bMine ? 1.3 : Step.bMarchOnly ? 0.55 : 0.8;
	int32 Attacks = 0, Lost = 0, Moves = 0;
	for (const FStepArrow& Arrow : Step.Arrows)
	{
		if (Arrow.bAlly && !bAlliesThisWatch)
		{
			continue;
		}
		Attacks += Arrow.Kind == 1 ? 1 : 0;
		Lost += Arrow.Kind == 1 && Arrow.bTaken && !Arrow.bAlly ? 1 : 0;
		Moves += Arrow.Kind == 0 ? 1 : 0;
	}
	return TheaterEnemyMoves::Pause(Attacks, Lost, Moves, Step.Raids.Num() > 0 ? Flown : 0.0, Step.Sinkings.Num() > 0 ? Flown : 0.0);
}

void ACampaignPlayerController::PickNearStops()
{
	NearPicked.Reset();
	NearPauses.Reset();
	NearLeftOut = 0;
	TArray<int32> Near;
	for (int32 StepIndex = 0; StepIndex < Month.Steps.Num(); ++StepIndex)
	{
		if (IsNearStep(Month.Steps[StepIndex]))
		{
			Near.Add(StepIndex);
		}
	}
	if (Near.Num() == 0)
	{
		return;
	}
	// The three that matter most, the worst first; among the same, the earlier. Then back in the month's own order.
	for (int32 Rank = 0; Rank <= 3 && NearPicked.Num() < SmoothTourStops; ++Rank)
	{
		for (const int32 StepIndex : Near)
		{
			if (NearPicked.Num() < SmoothTourStops && NearStopRank(Month.Steps[StepIndex]) == Rank)
			{
				NearPicked.Add(StepIndex);
			}
		}
	}
	NearPicked.Sort();
	NearLeftOut = Near.Num() - NearPicked.Num();
	// The seconds: each stop at least long enough to reach and read; together about eight, the longer ones cut down in
	// proportion. A raid on his own sky keeps its six seconds, so that its bombers are seen over their target (the flight
	// lasts eleven and strikes at about five and a half: CampaignMapActor's FlightLasts; cut short, the eye would leave
	// them in mid-air, and they would strike off screen while the eye goes home).
	TArray<double> Raw;
	TArray<bool> Kept;
	double KeptSeconds = 0.0, Over = 0.0;
	int32 Shared = 0;
	for (const int32 StepIndex : NearPicked)
	{
		const FMonthStep& Step = Month.Steps[StepIndex];
		const bool bOwnSky = Step.bMine && Step.Raids.Num() > 0;
		const double Seconds = FMath::Max(NearStopPause(Step), SmoothStopLeast);
		Raw.Add(Seconds);
		Kept.Add(bOwnSky);
		if (bOwnSky)
		{
			KeptSeconds += Seconds;
		}
		else
		{
			++Shared;
			Over += Seconds - SmoothStopLeast;
		}
	}
	const double Spare = FMath::Max(SmoothTourSeconds - KeptSeconds - Shared * SmoothStopLeast, 0.0);
	const double Share = Over > Spare && Over > 0.0 ? Spare / Over : 1.0;
	double InAll = 0.0;
	for (int32 Stop = 0; Stop < Raw.Num(); ++Stop)
	{
		NearPauses.Add(Kept[Stop] ? Raw[Stop] : SmoothStopLeast + (Raw[Stop] - SmoothStopLeast) * Share);
		InAll += NearPauses.Last();
	}
	UE_LOG(LogTheater, Display, TEXT("Smooth month: %d of %d stops near him shown (%d on the month's card), %.1f s in all"), NearPicked.Num(), Near.Num(), NearLeftOut, InAll);
}
// ---- (end release 2)

void ACampaignPlayerController::ClearStepArrows()
{
	const bool bWere = ArrowsShown.Num() > 0;
	ArrowsShown.Reset();
	bArrowsGrowing = false;
	if (bWere && Map.IsValid())
	{
		Map->ShowStepArrows(ArrowsShown, 0.0f);
	}
}

void ACampaignPlayerController::TakeMeThere()
{
	FCampaignSession* Session = GetSession();
	if (!CanTakeMeThere() || !Session || !Map.IsValid() || !Map->GetData().Regions.IsValidIndex(TakeRegion))
	{
		return;
	}
	const int32 Place = TakeRegion;
	SkipWatching(); // (the rest of the month is laid at once, and its news comes as usual)
	const FCampaignView& View = Session->GetView();
	const TArray<FCampaignRegion>& Regions = Map->GetData().Regions;
	const FVector2D At = Regions[Place].Center;
	// His nearest army that can take an order (the field before a town's garrison, as a pick-up has it).
	int32 Nearest = INDEX_NONE;
	double NearestSquared = TNumericLimits<double>::Max();
	for (const FViewCorps& Unit : View.Corps)
	{
		if (Unit.Nation != View.Human || !Unit.bCanOrder || !Regions.IsValidIndex(Unit.Region))
		{
			continue;
		}
		const double Squared = FVector2D::DistSquared(Regions[Unit.Region].Center, At) + (Unit.bInTown ? 1.0 : 0.0);
		if (Squared < NearestSquared)
		{
			NearestSquared = Squared;
			Nearest = Unit.Region;
		}
	}
	// The eye takes in the place and the army together.
	std::vector<TheaterEnemyMoves::FPoint> Ends{ TheaterEnemyMoves::FPoint{ At.X, At.Y } };
	if (Nearest != INDEX_NONE)
	{
		Ends.push_back(TheaterEnemyMoves::FPoint{ Regions[Nearest].Center.X, Regions[Nearest].Center.Y });
	}
	const TheaterEnemyMoves::FFrame Seen = TheaterEnemyMoves::Frame(Ends);
	if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
	{
		const double TakeZoom = TheaterEnemyMoves::ZoomFor(Seen.Reach, Map->UnitScale, Eye->MinDistance, Eye->MaxDistance);
		Eye->GoTo(Map->MapToWorld(Seen.Middle.X, Seen.Middle.Y), static_cast<float>(FMath::Min(TakeZoom, 0.5)));
	}
	if (Nearest != INDEX_NONE)
	{
		SelectRegion(Nearest);
		PickUpArmyIn(Nearest);
		CampaignSounds::Play(this, TEXT("pickup"), 0.5f);
	}
	else
	{
		SelectRegion(Place);
	}
}

// ---- (Release 2, new units ready; Brian, 24 November 2026 18:30Z: "let me know when a unit has been delivered")
void ACampaignPlayerController::SayReady()
{
	bReadyDue = false;
	if (!bReadyNotice || ReadyUnits.Num() == 0)
	{
		return;
	}
	// Each unit in the rules' own line ("XXXI Corps has finished forming at Paris and is ready for orders."), three at most.
	TArray<FString> Lines;
	for (int32 K = 0; K < ReadyUnits.Num() && K < 3; ++K)
	{
		Lines.Add(ReadyUnits[K].Text);
	}
	if (ReadyUnits.Num() > 3)
	{
		Lines.Add(FString::Printf(TEXT("And %d more: press R for the month's report."), ReadyUnits.Num() - 3));
	}
	ReadyHeading = ReadyUnits.Num() == 1 ? FString(TEXT("READY FOR ORDERS")) : FString::Printf(TEXT("READY FOR ORDERS  \u00B7  %d NEW"), ReadyUnits.Num());
	Notify(FString::Join(Lines, TEXT("\n")), 8.0 + 3.0 * FMath::Min(ReadyUnits.Num(), 3));
	ReadySaid = NoticesSaid;
	MonthSaid = NoticesSaid;
	ReadyNext = 0;
}

// ---- (release 2, tc.UI.SmoothMonth; Brian, 16 December 2026: "right now its very choppy, clunky")
void ACampaignPlayerController::SayMonthReady(const FString& Date, const FString& Warning)
{
	bReadyDue = false;
	if (!bReadyNotice || ReadyUnits.Num() == 0)
	{
		return;
	}
	// The stock warning first (it takes months to do anything about it), then each unit in the rules' own line, three at most.
	TArray<FString> Lines;
	if (!Warning.IsEmpty())
	{
		Lines.Add(Warning);
	}
	for (int32 K = 0; K < ReadyUnits.Num() && K < 3; ++K)
	{
		Lines.Add(ReadyUnits[K].Text);
	}
	if (ReadyUnits.Num() > 3)
	{
		Lines.Add(FString::Printf(TEXT("And %d more: press R for the month's report."), ReadyUnits.Num() - 3));
	}
	const FString When = Date.ToUpper();
	ReadyHeading = ReadyUnits.Num() == 1 ? FString::Printf(TEXT("%s  \u00B7  READY FOR ORDERS"), *When)
		: FString::Printf(TEXT("%s  \u00B7  READY FOR ORDERS  \u00B7  %d NEW"), *When, ReadyUnits.Num());
	Notify(FString::Join(Lines, TEXT("\n")), FMath::Min(6.0 + 1.5 * Lines.Num(), 10.0));
	ReadySaid = NoticesSaid;
	ReadyNext = 0;
}
// ---- (end release 2)

void ACampaignPlayerController::ShowReady()
{
	if (!CanShowReady() || !Map.IsValid())
	{
		return;
	}
	const TArray<FCampaignRegion>& Regions = Map->GetData().Regions;
	const int32 Count = ReadyUnits.Num();
	const int32 Index = ReadyNext % Count;
	ReadyNext = Index + 1;
	const FReadyUnit& Unit = ReadyUnits[Index];
	// (a corps is looked for where it stands now: it may have been moved since)
	int32 Place = Unit.Region;
	if (const FCampaignSession* ReadySession = GetSession(); ReadySession && Unit.Corps != INDEX_NONE)
	{
		for (const FViewCorps& Corps : ReadySession->GetView().Corps)
		{
			if (Corps.Id == Unit.Corps)
			{
				Place = Corps.Region;
				break;
			}
		}
	}
	if (Regions.IsValidIndex(Place))
	{
		if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
		{
			Eye->GoTo(Map->MapToWorld(Regions[Place].Center.X, Regions[Place].Center.Y), 0.42f);
		}
		// (as TAKE ME THERE: the place picked, and a new army there put in his hand)
		SelectRegion(Place);
		if (Unit.Corps != INDEX_NONE && PickUpArmyIn(Place))
		{
			CampaignSounds::Play(this, TEXT("pickup"), 0.5f);
		}
	}
	// The plate says the one looked at, and stands a while longer.
	ReadyHeading = Count == 1 ? FString(TEXT("READY FOR ORDERS")) : FString::Printf(TEXT("READY FOR ORDERS  \u00B7  %d OF %d"), Index + 1, Count);
	Notify(Unit.Text, 10.0);
	ReadySaid = NoticesSaid;
}

void ACampaignPlayerController::PressGo()
{
	if (CanTakeMeThere())
	{
		TakeMeThere();
	}
	else if (CanShowReady())
	{
		ShowReady();
	}
	else if (IsMomentGoFree())
	{
		GoToMoment(); // (release 2, tc.UI.MomentBanner: the banner's own place, where nothing else asks for G)
	}
}
// ---- (end release 2)

FString ACampaignPlayerController::GetWatchHeading() const
{
	if (CanShowReady())
	{
		return ReadyHeading; // (release 2, new units ready)
	}
	if (!bWatching || !bWatchNear || NearShown <= 0 || !Map.IsValid())
	{
		return FString();
	}
	const FCampaignNation* Nation = Map->GetData().FindNation(WatchNation);
	const FString Name = Nation ? Nation->Name : WatchNation;
	// ---- (release 2, tc.UI.SmoothMonth) Where the calm tour left stops out, the heading says so, and where they are
	if (NearLeftOut > 0)
	{
		return FString::Printf(TEXT("MOVES NEAR YOU  \u00B7  %s  \u00B7  %d OF %d  \u00B7  %d MORE ON THE MONTH'S CARD"), *Name.ToUpper(), FMath::Min(NearShown, NearCount), NearCount, NearLeftOut);
	}
	// ---- (end release 2)
	return FString::Printf(TEXT("MOVES NEAR YOU  \u00B7  %s  \u00B7  %d OF %d"), *Name.ToUpper(), FMath::Min(NearShown, NearCount), NearCount);
}
// ---- (end release 2)

void ACampaignPlayerController::WatchAgain()
{
	// (tc.Speed.MonthAside: while the others' months are being played, Month still holds last month's: nothing to watch again yet)
	if (bWatching || bMonthTurning || Month.Steps.Num() == 0 || !Map.IsValid())
	{
		return;
	}
	ClosePage();
	bRewatching = true;
	bWatchNear = false; // (release 2: the tour from the card is the whole month, every move)
	WatchStood.Reset();
	for (const FViewCorps& Unit : Month.Steps[0].View.Corps)
	{
		WatchStood.Add(Unit.Id, Unit.Region);
	}
	WatchIndex = 0;
	if (const ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
	{
		WatchReturnFocus = Eye->GetFocus();
		WatchReturnZoom = Eye->GetZoom();
	}
	bWatching = true;
	WatchNext = 0.0;
	for (TActorIterator<ACampaignEnvironment> Room(GetWorld()); Room; ++Room)
	{
		Room->SetMonthsEnd(true);
	}
	// (release 2, tc.UI.SmoothMonth: a calm travel still running from the tour near him gives way to the whole month's hurried one)
	if (bSmoothGlide || SmoothGlideUntil > 0.0)
	{
		EndSmoothGlide();
	}
	if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
	{
		Eye->SetHurry(true);
	}
}

void ACampaignPlayerController::SkipWatching()
{
	if (bWatching)
	{
		// ---- (release 2, the front you can read: skipped, the month's last changes of ground are laid at once, no ink)
		if (Map.IsValid())
		{
			Map->SkipInk();
		}
		// ---- (end release 2)
		FinishMonth();
	}
}

void ACampaignPlayerController::FinishMonth()
{
	THEATER_SPEED_SCOPE(FinishMonth);
	FCampaignSession* Session = GetSession();
	if (bWatchNear && NearShown > 0)
	{
		UE_LOG(LogTheater, Display, TEXT("Tour near him: over after %d of %d stops, the month's last picture laid and the eye sent home, %s"), NearShown, NearCount, bSmoothGlide ? TEXT("calmly") : TEXT("in a hurry"));
	}
	bWatching = false;
	// ---- (release 2, the enemy's month near you) the last step's arrows go with the watch
	ClearStepArrows();
	bWatchNear = false;
	TakeRegion = INDEX_NONE;
	NearStopPlaces.Reset();
	NearStopInks.Reset();
	// ---- (end release 2)
	// (and with the new month it is morning again)
	for (TActorIterator<ACampaignEnvironment> Room(GetWorld()); Room; ++Room)
	{
		Room->SetMonthsEnd(false);
	}
	if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
	{
		Eye->SetHurry(false);
	}
	if (!Session || !Map.IsValid())
	{
		return;
	}
	const FCampaignView& View = Session->GetView();
	RoundSeen.Reset(); // (the code checker, 17 November: a new month, and Tab's round of the armies begins again)
	ToDoSeen.Reset(); // (release 2, tc.UI.NextAll: and its round of the month's list)
	// (Release 2, map run 7: tc.Speed.MonthSpread. The new holders and the armies in the month's frame; the rest of the
	// table a frame after, as an order's answer has it.)
	MonthLaid = FMonthLaid();
	MonthLaid.bOn = !bScripted;
	ShowWar(View, TArray<FCorpsMove>(), nullptr, TheaterSpeed::MonthSpread());
	if (Month.Steps.Num() > 0)
	{
		if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
		{
			Eye->GoTo(WatchReturnFocus, WatchReturnZoom);
		}
	}
	// ---- (release 2, tc.UI.SmoothMonth; Brian, 16 December 2026: "right now its very choppy, clunky") After the calm tour
	// the eye goes home as calmly, and is quick again once it is there (PlayerTick: about a second and a half).
	NearPicked.Reset();
	NearPauses.Reset();
	NearLeftOut = 0;
	if (bSmoothGlide)
	{
		bSmoothGlide = false;
		SmoothGlideUntil = FPlatformTime::Seconds() + 1.5;
	}
	// ---- (end release 2)
	RefreshOrders();
	RefreshRegionPanel(Map->GetSelectedRegion());
	if (bRewatching)
	{
		// (watched again from the month's card: nothing is kept or told twice, and the card comes back)
		bRewatching = false;
		bMonthCardDue = true;
		return;
	}
	// ---- (Release 2, new units ready; Brian, 24 November 2026 18:30Z: "let me know when a unit has been delivered".)
	// The units handed over to him as his month opened are named on a brass plate once nothing else holds the screen
	// (PlayerTick); while pictures are taken, at once (below).
	ReadyUnits = Month.Fallen.IsEmpty() && !View.Human.IsEmpty() ? Month.Ready : TArray<FReadyUnit>();
	ReadyNext = 0;
	ReadySaid = -1;
	ReadyNation = View.Human;
	bReadyDue = bReadyNotice && ReadyUnits.Num() > 0;
	// ---- (end release 2)

	// The campaign is kept every month, so it can be continued another day.
	// (Release 2, map run 7: tc.Speed.MonthSpread. Kept a frame after the rest of the table, so that the month's frame
	// does not also carry the whole war written out. Nothing can be ordered in between: an order waits while these
	// steps are owed, and the next month's end finishes them first.)
	if (TheaterSpeed::MonthSpread())
	{
		Later([this]()
		{
			if (ACampaignGameMode* Mode = GetMode())
			{
				Mode->SaveCampaign(!bScripted); // (release 2, tc.Speed.SaveAside: written out off the game thread; a run that takes pictures keeps it at once)
			}
		});
	}
	else if (ACampaignGameMode* Mode = GetMode())
	{
		Mode->SaveCampaign();
	}

	// (Ruling 203.) The month's card comes first: the great moments are its bands, and the newsreel is a press away on
	// it. They play before it only where he has asked for that in Options, and where there is no card to come (his
	// country has fallen, or nobody is playing).
	// (Release 2, tc.UI.MomentBanner: nobody playing, the great moments are banners too, and no film starts by itself.)
	// (Release 2, tc.UI.QuietMonths: nor on a month a run of quiet months passes: no screen, film or year card stands in its way.)
	const bool bShowsNow = !QuietRun.bPassing && ((bShowsFirst && !bScripted) || !Month.Fallen.IsEmpty() || (View.Human.IsEmpty() && !IsMomentBannerStyle()));
	LastReel = Month.Reel;
	LastReelDate = Month.ReelDate;
	// The great moments of the month are told one at a time, each on a screen of its own. (Ruling 204(3): unasked,
	// only the campaign's ending may come before the card.)
	Announcements.Reset();
	for (const FAnnouncement& Told : Month.Announcements)
	{
		if (bShowsNow || Told.bEnding)
		{
			Announcements.Add(Told);
		}
	}
	// (not while pictures are being taken: the newsreel has a picture of its own)
	const bool bReel = bNewsreels && bShowsNow && !bScripted && Month.Reel.Num() > 0 && Month.Fallen.IsEmpty();
	if (Announcements.Num() > 0 && !bReel)
	{
		CampaignSounds::PlayLater(this, Announcements[0].bGood ? TEXT("victory") : TEXT("defeat"), 0.4f, 0.55f);
	}

	// A January opens with the year's title card; then the newsreel, if the month had stories worth one. The
	// great moments wait until both are over.
	LastYear = Month.Year.bValid ? Month.Year : LastYear;
	if (Month.Year.bValid && bBriefings && bShowsNow && !bScripted && Month.Fallen.IsEmpty())
	{
		WaitingReel = bReel ? Month.Reel : TArray<FNewsCard>();
		WaitingReelDate = Month.ReelDate;
		PlayYearCard(Month.Year);
	}
	else if (bReel)
	{
		PlayNewsreel(Month.ReelDate, Month.Reel);
	}

	// ---- (release 2, tc.UI.MomentBanner) The month's big moments wait as banners, and come one at a time once nothing else
	// has the screen (TickMoments). Not where they have just been told whole: he asked for that in OPTIONS, or his country fell.
	if (IsMomentBannerStyle() && !bShowsNow && !QuietRun.bPassing) // (release 2, tc.UI.QuietMonths: a month a run passes shows no banner; the card it stops at lists the world's news)
	{
		GatherMoments();
	}
	// ---- (end release 2)

	// The month's news stays up for a while.
	TArray<FString> Lines;
	for (int32 i = 0; i < Month.Headlines.Num() && i < 5; ++i)
	{
		// Each in a sentence or two: the rest is in the month's report (R).
		FString Line = Month.Headlines[i];
		if (Line.Len() > 150)
		{
			const int32 Stop = Line.Find(TEXT(". "), ESearchCase::CaseSensitive, ESearchDir::FromStart, 70);
			Line = Stop != INDEX_NONE && Stop < 170 ? Line.Left(Stop + 1) : Line.Left(150) + TEXT("...");
		}
		Lines.Add(Line);
	}
	if (Month.Headlines.Num() > 5)
	{
		Lines.Add(FString::Printf(TEXT("And %d more: press R for the month's report."), Month.Headlines.Num() - 5));
	}
	DispatchText = FString::Join(Lines, TEXT("\n\n"));
	// (Ruling 64; Brian, 16 November 2026: "i dont love the turn update UI telling you what happend. its very plain
	// and hard to read".) The month's card takes the typed strip's place: it opens once the newsreel and the great
	// moments are over (see PlayerTick). The strip is kept only where there is no card, which is when the
	// player's country has fallen. While pictures are being taken the card is opened by asking for it.
	const bool bCard = Month.Fallen.IsEmpty() && !View.Human.IsEmpty();
	DispatchUntil = bCard ? 0.0 : FPlatformTime::Seconds() + 25.0;
	bMonthCardDue = bCard && !bScripted;
	// ---- (release 2, tc.UI.QuietMonths; the campaign playtest of 24 December 2026, finding 1) A month a run of quiet
	// months passes has no card and no seals: the next month's end follows. The month it stops at has its card, which
	// opens by itself this once (PlayerTick), in a run that takes pictures too.
	if (QuietRun.bPassing)
	{
		bMonthCardDue = false;
	}
	else if (bQuietCardOwed && bCard)
	{
		bMonthCardDue = true;
	}
	else
	{
		bQuietCardOwed = false; // (no card this month: his country has fallen, and that is told in its own way)
	}
	// ---- (end release 2)
	// (Release 2, news at the map's edge; ruling 131: merge by hand) Last month's seals go as this one resolves; this
	// month's are laid where its card falls due (PlayerTick). While pictures are being taken they are laid at once,
	// from the card the rules give.
	EdgeNews.Clear();
	bEdgeNewsDue = bMonthCardDue;
	if (bCard && bScripted && !QuietRun.bPassing)
	{
		LayEdgeNews(nullptr);
	}

	if (!Month.Fallen.IsEmpty())
	{
		const FCampaignNation* Nation = Map->GetData().FindNation(Month.Fallen);
		Notify(FString::Printf(TEXT("%s has fallen. The war goes on without you."), Nation ? *HeadThe(Nation->Name) : *Month.Fallen), 12.0);
	}
	else
	{
		// A stock that has run dry, or will within six months, is said at once: it takes that long to do anything about it.
		FString Warning;
		if (View.bStores)
		{
			auto Warn = [&Warning](const FViewStock& Stock, const TCHAR* Word)
			{
				if (Stock.bShort || Stock.Months == 0)
				{
					Warning += FString::Printf(TEXT(" The %s depots are empty."), Word);
				}
				else if (Stock.Months > 0 && Stock.Months <= 6)
				{
					Warning += FString::Printf(TEXT(" %s runs out in %d month%s."), *FString(Word).Left(1).ToUpper().Append(FString(Word).Mid(1)), Stock.Months, Stock.Months == 1 ? TEXT("") : TEXT("s"));
				}
			};
			Warn(View.Oil, TEXT("oil"));
			Warn(View.Supplies, TEXT("supply"));
		}
		if (!Warning.IsEmpty())
		{
			CampaignSounds::Play(this, TEXT("siren"), 0.35f);
		}
		for (const FString& Alert : View.Alerts)
		{
			Warning += TEXT(" ") + Alert;
		}
		// ---- (release 2, tc.UI.SmoothMonth; Brian, 16 December 2026: "right now its very choppy, clunky") Where units were
		// handed over to him and nothing else holds the screen, the month opens with one plate on one timer: its heading
		// the date and READY FOR ORDERS, its lines any stock warning and then the units, standing 6 s and 1.5 s a line, 10 s
		// at most. G still goes to each unit in turn (ShowReady). Otherwise the month's line, and the READY plate after it.
		const bool bScreenHeld = Newsreel.bOn || Announcements.Num() > 0 || IsFightingLive() || FaceOff.bVisible || WarPrompt.bVisible || Opening.bVisible || bPageOpen
			|| (bMonthCardDue && (!bEdgeNewsDue || bMonthReportOpens));
		// ---- (release 2, tc.UI.QuietMonths) A month a run passes says so in one line, with how to stop it; the month a
		// run stopped at says the rules' own line, which its card leads with.
		if (QuietRun.bPassing)
		{
			Notify(FString::Printf(TEXT("%s. Running the quiet months: %d of %d at most. Any key stops the run."), *View.Date, QuietRun.Months, QuietRunMost), 4.0);
		}
		else if (bQuietCardOwed && !QuietStopLine.IsEmpty())
		{
			Notify(QuietStopLine + Warning, 14.0);
		}
		// ---- (end release 2)
		else if (ScrambleNote.IsEmpty() && IsSmoothMonthStyle() && bReadyDue && !View.Human.IsEmpty() && !bScreenHeld)
		{
			SayMonthReady(View.Date, Warning.TrimStart());
		}
		// ---- (end release 2)
		else if (ScrambleNote.IsEmpty())
		{
			Notify(View.Human.IsEmpty() ? View.Date : FString::Printf(TEXT("%s. Your orders.%s"), *View.Date, *Warning), Warning.IsEmpty() ? 4.0 : 10.0);
		}
		else
		{
			// (Release 2, the scramble offer; the reviewer, 25 November.) The line under the map holds one sentence at a
			// time: what came of the raid he met this month (the note of TC.battleEnd's or TC.scrambleLeave's answer) is said
			// after the month's first words, not replaced by them, and stands a little longer.
			const FString MonthLine = View.Human.IsEmpty() ? View.Date : FString::Printf(TEXT("%s. Your orders.%s"), *View.Date, *Warning);
			Notify(MonthLine + TEXT(" ") + ScrambleNote, 12.0);
		}
	}
	ScrambleNote.Reset(); // (said, or the war has gone from him: either way it is this month's no longer)
	if (bReadyDue && bScripted)
	{
		SayReady(); // (release 2, new units ready: a picture has the plate at once)
	}
	MonthSaid = Month.Fallen.IsEmpty() && !QuietRun.bPassing ? NoticesSaid : -1; // (the month's own words wait while its report lies open)
}

// ---- (release 2, tc.UI.MomentBanner; Brian, 16 December 2026: "very choppy, clunky, and hard to navigate and get really immersed in it")

void ACampaignPlayerController::ForgetMoments()
{
	MomentBanners.Reset();
	MomentBannerAge = 0.0f;
	MomentBannerLast = FMomentBanner();
	MomentBannerLeft = 0.0;
	ResultCard = FFaceOff(); // (release 2, tc.UI.ResultRibbon)
	ResultWhen.Reset();
	MomentHolders.Reset();
	MomentAtWar.Reset();
}

/**
 * (The Mac's flights of the night of 24 to 25 December 2026: YOUR CABINET ASKS stood on over the map after the question had
 * been answered.) Once no question of his cabinet's is left on the month's list, its banner goes; the one that has just
 * left can no longer be opened by K either.
 */
void ACampaignPlayerController::DropAnsweredBanner()
{
	const FCampaignSession* Session = GetSession();
	if (!Session || Session->GetView().ToDo.ContainsByPredicate([](const FCampaignView::FToDo& Row) { return Row.Screen == TEXT("page:annex"); }))
	{
		return; // (another of its questions is still open)
	}
	const TCHAR* const Asks = TEXT("YOUR CABINET ASKS"); // (ANNEX_CARD in Rules/campaign-bridge.ts)
	const bool bInFront = MomentBanners.Num() > 0 && MomentBanners[0].bTold && MomentBanners[0].Told.Title == Asks;
	MomentBanners.RemoveAll([Asks](const FMomentBanner& Each) { return Each.bTold && Each.Told.Title == Asks; });
	if (bInFront)
	{
		MomentBannerAge = 0.0f;
	}
	if (MomentBannerLast.bTold && MomentBannerLast.Told.Title == Asks)
	{
		MomentBannerLast = FMomentBanner();
		MomentBannerLeft = 0.0;
	}
}

/** Nothing else has the screen: the map is his, the month's tour, film, cards and questions over. */
bool ACampaignPlayerController::IsMomentBannerFree() const
{
	return !IsTableBusy() && !bMonthTurning && !bMonthCardDue && !bMomentOn && !IsFightingLive() && !EndAsk.bVisible && !Scramble.bVisible && !SeaCard.bVisible;
}

const FMomentBanner* ACampaignPlayerController::GetMomentBanner() const
{
	return MomentBanners.Num() > 0 && IsMomentBannerStyle() && IsMomentBannerFree() ? &MomentBanners[0] : nullptr;
}

float ACampaignPlayerController::GetMomentBannerShown() const
{
	return FMath::Clamp(FMath::Min(MomentBannerAge / 0.35f, (MomentBannerStands() - MomentBannerAge) / 0.6f), 0.0f, 1.0f);
}

bool ACampaignPlayerController::IsMomentGoFree() const
{
	const FMomentBanner* Moment = GetMomentBanner();
	return Moment && Map.IsValid() && Map->GetData().Regions.IsValidIndex(Moment->Region) && !CanTakeMeThere() && !CanShowReady();
}

FString ACampaignPlayerController::GetMomentBannerKeys() const
{
	const FMomentBanner* Moment = GetMomentBanner();
	if (!Moment)
	{
		return FString();
	}
	if (Moment->bResult)
	{
		// (release 2, tc.UI.ResultRibbon)
		return IsMomentGoFree() ? TEXT("K  \u00B7  THE BATTLE'S CARD      G  \u00B7  GO THERE      ENTER  \u00B7  CARRY ON") : TEXT("K  \u00B7  THE BATTLE'S CARD      ENTER  \u00B7  CARRY ON");
	}
	const FString Press = Moment->Film.Num() > 0 ? TEXT("K  \u00B7  PLAY THE NEWSREEL")
		: Moment->bTold ? TEXT("K  \u00B7  THE FULL CARD")
		: Moment->Year.bValid ? TEXT("K  \u00B7  THE YEAR'S CARD")
		: TEXT("K  \u00B7  THE MONTH'S REPORT");
	return IsMomentGoFree() ? Press + TEXT("      G  \u00B7  GO THERE") : Press;
}

void ACampaignPlayerController::TickMoments(float DeltaTime)
{
	if (MomentBanners.Num() == 0)
	{
		return;
	}
	if (!IsMomentBannerStyle())
	{
		ForgetMoments();
		return;
	}
	// (release 2, tc.UI.ResultRibbon) A battle's result not read before the month was ended is not told in the next:
	// DISPATCHES has it.
	if (MomentBanners[0].bResult)
	{
		const FCampaignSession* Teller = GetSession();
		if (bMonthTurning || !Teller || Teller->GetView().Date != ResultWhen)
		{
			MomentBanners.RemoveAt(0);
			MomentBannerAge = 0.0f;
			return;
		}
	}
	if (!IsMomentBannerFree())
	{
		return; // (it waits where it was: its time runs only while it can be seen)
	}
	if (MomentBannerAge <= 0.0f && !MomentBanners[0].bResult) // (a battle's result has had its own sound: AfterFight)
	{
		CampaignSounds::Play(this, MomentBanners[0].Year.bValid ? TEXT("stamp") : MomentBanners[0].bGood ? TEXT("victory") : TEXT("defeat"), 0.3f);
	}
	MomentBannerAge += DeltaTime;
	if (MomentBannerAge >= MomentBannerStands())
	{
		MomentBannerLast = MomentBanners[0];
		MomentBannerLeft = FPlatformTime::Seconds();
		MomentBanners.RemoveAt(0);
		MomentBannerAge = 0.0f;
	}
}

void ACampaignPlayerController::KeyMoment()
{
	FMomentBanner Pressed;
	if (const FMomentBanner* Moment = GetMomentBanner())
	{
		Pressed = *Moment;
		MomentBanners.RemoveAt(0); // (told: the next comes once its film or its card is over)
		MomentBannerAge = 0.0f;
	}
	else if (IsMomentBannerStyle() && IsMomentBannerFree() && MomentBannerLeft > 0.0 && FPlatformTime::Seconds() - MomentBannerLeft < 2.0)
	{
		Pressed = MomentBannerLast; // (pressed just as it left: he meant the banner, not the newsreels' switch)
	}
	else
	{
		ToggleNewsreels();
		return;
	}
	MomentBannerLeft = 0.0;
	if (Pressed.bResult)
	{
		// (release 2, tc.UI.ResultRibbon) The battle's whole card, as it stood when the battle had been fought: CONTINUE on it.
		if (ResultCard.bResolved && !IsCardUp())
		{
			FaceOff = ResultCard;
			FaceOff.bVisible = true;
			FaceOffSince = FPlatformTime::Seconds();
		}
	}
	else if (Pressed.Film.Num() > 0)
	{
		PlayNewsreel(LastReelDate, Pressed.Film);
	}
	else if (Pressed.bTold)
	{
		Announce(Pressed.Told);
	}
	else if (Pressed.Year.bValid)
	{
		PlayYearCard(Pressed.Year);
	}
	else
	{
		OpenPage(TEXT("reports"));
	}
}

void ACampaignPlayerController::GoToMoment()
{
	const FMomentBanner* Moment = GetMomentBanner();
	ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn());
	if (!Moment || !Eye || !Map.IsValid() || !Map->GetData().Regions.IsValidIndex(Moment->Region))
	{
		return;
	}
	const FVector2D At = Map->GetData().Regions[Moment->Region].Center;
	Eye->GoTo(Map->MapToWorld(At.X, At.Y), FMath::Clamp(Eye->GetZoom(), 0.4f, 0.6f), false);
}

/**
 * The month's big moments, from what the rules sent for it and from what changed hands since he ended it: the countries
 * fallen or free, the declarations of war, the countries out of the war, the capitals taken, and a new year. The
 * weightiest three stand; the rest are in the month's news, as all of them are.
 */
void ACampaignPlayerController::GatherMoments()
{
	const FCampaignSession* Session = GetSession();
	MomentBanners.Reset();
	MomentBannerAge = 0.0f;
	if (!Session || !Map.IsValid())
	{
		return;
	}
	const FCampaignView& View = Session->GetView();
	const FCampaignMapData& Data = Map->GetData();
	const TArray<FString>& Great = CardWhyBook().Great;
	auto NameOf = [&Data](const FString& Tag)
	{
		const FCampaignNation* Nation = Data.FindNation(Tag);
		return Nation ? Nation->Name : FString();
	};
	auto CapitalOf = [&Data](const FString& Tag)
	{
		for (const FCampaignRegion& Region : Data.Regions)
		{
			if (Region.bCapital && !Tag.IsEmpty() && Region.Home == Tag)
			{
				return Region.Id;
			}
		}
		return static_cast<int32>(INDEX_NONE);
	};
	// (one line: the news' first sentence; the rest is on the card, in the film and in the news)
	auto FirstOf = [](const FString& Words)
	{
		const int32 Stop = Words.Find(TEXT(". "), ESearchCase::CaseSensitive, ESearchDir::FromStart, 24);
		return Stop != INDEX_NONE ? Words.Left(Stop + 1) : Words;
	};
	auto Side = [&View](int32 RegionId)
	{
		const FString Standing = View.RegionStanding.IsValidIndex(RegionId) ? View.RegionStanding[RegionId] : FString();
		return Standing == TEXT("own") || Standing == TEXT("ally");
	};
	TArray<FMomentBanner> Found;
	TArray<FString> Counted; // the countries that have their banner already
	auto Add = [&Found, &Counted, &Data](const FString& Tag, const FString& Head, const FString& Line, int32 RegionId, int32 Rank) -> FMomentBanner&
	{
		FMomentBanner& Made = Found.AddDefaulted_GetRef();
		Made.Tag = Tag;
		Made.Head = Head;
		Made.Line = Line;
		Made.Region = RegionId;
		Made.Place = Data.Regions.IsValidIndex(RegionId) ? Data.Regions[RegionId].Name : FString();
		Made.Rank = Rank;
		Counted.Add(Tag);
		return Made;
	};
	auto FilmOf = [this](FMomentBanner& Made, const FString& Title, const FString& Words)
	{
		for (const FNewsCard& Card : Month.Reel)
		{
			// (a declaration's film can be cut short: it begins as the news does)
			if (Card.Title == Title && Card.Tag == Made.Tag && (Words.IsEmpty() || Words.StartsWith(Card.Text.Left(40))))
			{
				Made.Film.Add(Card);
				return;
			}
		}
	};

	// The countries fallen, and the countries free again: the rules' own cards.
	for (const FAnnouncement& Told : Month.Announcements)
	{
		if (Told.bEnding || Told.Kicker == TEXT("A WARNING"))
		{
			continue; // (a campaign's ending has its card before the month's; a warning is his staff's, on the month's card)
		}
		FMomentBanner& Made = Add(Told.Tag, Told.Title, FirstOf(Told.Text), Data.Regions.IsValidIndex(Told.Region) ? Told.Region : CapitalOf(Told.Tag), Great.Contains(Told.Tag) ? 0 : 2);
		Made.bGood = Told.bGood;
		Made.bTold = true;
		Made.Told = Told;
		FilmOf(Made, Told.Title, FString());
	}

	// The declarations of war. A country new to the war is named for it; between two that were in it already, the war is.
	TArray<FString> Entered;
	for (const FString& Tag : View.Blackout)
	{
		if (!MomentAtWar.Contains(Tag))
		{
			Entered.Add(Tag);
		}
	}
	const FString HisName = NameOf(View.Human);
	FString AllWars;
	for (const FNewsCard& War : Month.Wars)
	{
		AllWars += War.Text + TEXT(" ");
		FString Of = Entered.Contains(War.Tag) ? War.Tag : FString();
		for (int32 Index = 0; Of.IsEmpty() && Index < Entered.Num(); ++Index)
		{
			const FString Name = NameOf(Entered[Index]);
			Of = !Name.IsEmpty() && War.Text.Contains(Name) ? Entered[Index] : FString();
		}
		const bool bNew = !Of.IsEmpty();
		if (!bNew && War.Title.IsEmpty() && !War.Text.Contains(TEXT(" declares war on ")))
		{
			continue; // (a league founded, a side joined: news, not a war)
		}
		const FString Whose = bNew ? Of : War.Tag;
		if (Whose.IsEmpty() || Counted.Contains(Whose))
		{
			continue;
		}
		const bool bHis = !HisName.IsEmpty() && (Whose == View.Human || War.Text.Contains(HisName));
		const FString Head = !War.Title.IsEmpty() ? War.Title.ToUpper() : bNew ? HeadThe(NameOf(Whose)).ToUpper() + TEXT(" ENTERS THE WAR") : FString(TEXT("WAR IS DECLARED"));
		FMomentBanner& Made = Add(Whose, Head, FirstOf(War.Text), CapitalOf(Whose), bHis ? 1 : Great.Contains(Whose) || Great.Contains(War.Tag) ? 3 : 5);
		// (its film is told under the declaring country's flag)
		Made.Tag = War.Tag;
		FilmOf(Made, War.Title.IsEmpty() ? FString(TEXT("WAR IS DECLARED")) : War.Title.ToUpper(), War.Text);
		Made.Tag = Whose;
	}
	// A country in the war with no declaration of its own among the news.
	for (const FString& Tag : Entered)
	{
		const FString Name = NameOf(Tag);
		if (!Name.IsEmpty() && !Counted.Contains(Tag) && !AllWars.Contains(Name) && MomentAtWar.Num() > 0)
		{
			Add(Tag, HeadThe(Name).ToUpper() + TEXT(" ENTERS THE WAR"), HeadThe(Name) + TEXT(" is now at war."), CapitalOf(Tag), Tag == View.Human ? 1 : Great.Contains(Tag) ? 3 : 5);
		}
	}
	// A country out of the war that did not fall: it has made its peace.
	for (const FString& Tag : MomentAtWar)
	{
		const FString Name = NameOf(Tag);
		if (Name.IsEmpty() || View.Blackout.Contains(Tag) || Counted.Contains(Tag) || Tag == Month.Fallen)
		{
			continue;
		}
		FString Words = HeadThe(Name) + TEXT(" is at peace.");
		for (const FNewsCard& Event : Month.Events)
		{
			if (Event.Text.Contains(Name) && Event.Text.Contains(TEXT("peace")))
			{
				Words = FirstOf(Event.Text);
				break;
			}
		}
		Add(Tag, HeadThe(Name).ToUpper() + TEXT(" LEAVES THE WAR"), Words, CapitalOf(Tag), Tag == View.Human ? 1 : Great.Contains(Tag) ? 3 : 4).bGood = true;
	}

	// The capitals that changed hands since he ended the month, where the country itself is still in the war.
	for (const FCampaignRegion& Region : Data.Regions)
	{
		if (!Region.bCapital || !MomentHolders.IsValidIndex(Region.Id) || !View.RegionHolder.IsValidIndex(Region.Id))
		{
			continue;
		}
		const FString& Was = MomentHolders[Region.Id];
		const FString& Now = View.RegionHolder[Region.Id];
		if (Was.IsEmpty() || Now.IsEmpty() || Was == Now || Counted.Contains(Region.Home))
		{
			continue;
		}
		const bool bHome = Now == Region.Home;
		const FString Victor = HeadThe(NameOf(Now));
		const FString Country = WithThe(NameOf(Region.Home));
		const FString Line = bHome ? FString::Printf(TEXT("The capital is in the hands of %s again."), *Country) : FString::Printf(TEXT("%s holds the capital of %s."), *Victor, *Country);
		const bool bNear = Region.Home == View.Human || Was == View.Human;
		FMomentBanner& Made = Add(bHome ? Region.Home : Now, Region.Name.ToUpper() + (bHome ? TEXT(" IS FREE") : TEXT(" HAS FALLEN")), Line, Region.Id, bNear ? 0 : Great.Contains(Region.Home) ? 1 : 3);
		Made.bGood = Side(Region.Id);
		for (const FNewsCard& Card : Month.Reel)
		{
			if (Card.Region == Region.Id)
			{
				Made.Film.Add(Card);
				break;
			}
		}
	}

	// And the year, as a January opens (the title card of each year is switched off in OPTIONS with the opening flights).
	if (Month.Year.bValid && bBriefings)
	{
		FMomentBanner& Made = Add(View.Human, Month.Year.Title.IsEmpty() ? Month.Year.Year : Month.Year.Year + TEXT("  \u00B7  ") + Month.Year.Title.ToUpper(),
			Month.Year.Lines.Num() > 0 ? Month.Year.Lines[0] : Month.Year.Kicker, CapitalOf(View.Human), 1);
		Made.bGood = true;
		Made.Year = Month.Year;
	}

	Found.StableSort([](const FMomentBanner& A, const FMomentBanner& B) { return A.Rank < B.Rank; });
	for (int32 Index = 0; Index < Found.Num() && Index < 3; ++Index)
	{
		MomentBanners.Add(Found[Index]);
	}
}
// ---- (end release 2)

void ACampaignPlayerController::Notify(const FString& Text, double Seconds)
{
	++NoticesSaid; // (the playtester's hook: a sentence said again is still an answer)
	NoticeText = Text;
	NoticeUntil = FPlatformTime::Seconds() + Seconds;
	// (Release 2, tc.UI.DispatchLog.) Kept for the DISPATCHES page, switch or no switch, so that a page switched on in
	// the middle of a war has what was said before: the last thirty, and a sentence said twice running once.
	if (!Text.IsEmpty() && (KeptNotices.Num() == 0 || KeptNotices.Last().Text != Text))
	{
		const FCampaignSession* Teller = GetSession();
		FKeptNotice& Kept = KeptNotices.AddDefaulted_GetRef();
		Kept.Text = Text;
		Kept.When = Teller ? Teller->GetView().Date : FString();
		if (KeptNotices.Num() > 30)
		{
			KeptNotices.RemoveAt(0);
		}
	}
}

// (Brian's memorial card, 19 November 2026.) A battleship or a carrier that goes down in a fight the player's side
// was in is named on a small plate low on the screen: where, who she was, and the men lost with her. The names,
// crews and losses are the rules' own record ('hulls'); nothing is said of a ship the rules do not name a class
// for. The plate takes no click and stops no play: it fades in, stands a few seconds and fades out.
void ACampaignPlayerController::Remember(const TArray<FSinking>& Sinkings, bool bHold)
{
	if (!Map.IsValid())
	{
		return;
	}
	// (The names were the rules builder's draft until the historian had checked the roster; the plate was silent in
	// play until then. The historian's corrections were cleared at 20:02Z on 19 November 2026 and the coordinator
	// gave the word: the plate shows. "-TheaterNoMemorial" keeps it away, for a picture that wants the sea clear.)
	static const bool bKeptAway = FParse::Param(FCommandLine::Get(), TEXT("TheaterNoMemorial"));
	if (!bHold && bKeptAway)
	{
		return;
	}
	FMemorialShow Card;
	int32 Zone = INDEX_NONE, Harbour = INDEX_NONE, Extra = 0;
	bool bOneSea = true, bAny = false;
	for (const FSinking& Sinking : Sinkings)
	{
		const FCampaignNation* Nation = Map->GetData().FindNation(Sinking.Nation);
		const FString Whose = Nation && !Nation->Adjective.IsEmpty() ? Nation->Adjective : Sinking.Nation;
		for (const FLostHull& Hull : Sinking.Ships)
		{
			if (Hull.Class != TEXT("bb") && Hull.Class != TEXT("cv"))
			{
				continue;
			}
			bOneSea = bOneSea && (!bAny || (Zone == Sinking.Zone && Harbour == Sinking.Region));
			bAny = true;
			Zone = Sinking.Zone;
			Harbour = Sinking.Region;
			if (Card.Rows.Num() >= 3)
			{
				++Extra;
				continue;
			}
			// (the historian's word for her where the rules give one: Hood was a battlecruiser, not a battleship)
			const FString KindWord = Hull.bPair ? FString(TEXT("light carriers")) : !Hull.Type.IsEmpty() ? Hull.Type : Hull.Class == TEXT("cv") ? FString(TEXT("aircraft carrier")) : FString(TEXT("battleship"));
			const TCHAR* Kind = *KindWord;
			const TCHAR* Her = Hull.bPair ? TEXT("their") : TEXT("her");
			const FString Men = FText::AsNumber(FMath::Max(Hull.Crew, 0)).ToString();
			// (The two directors' single ruling, 19 November 2026: one wording for both sides, and the line ends at "lost".)
			FString Loss;
			if (Hull.Crew > 0 && Hull.Lost >= Hull.Crew)
			{
				Loss = FString::Printf(TEXT("All %s of %s men were lost."), *Men, Her);
			}
			else if (Hull.Crew > 0 && Hull.Lost <= 0)
			{
				Loss = FString::Printf(TEXT("All %s of %s men were saved."), *Men, Her);
			}
			else if (Hull.Crew > 0 && Hull.Lost == 1)
			{
				Loss = FString::Printf(TEXT("One of %s %s men was lost."), Her, *Men);
			}
			else if (Hull.Crew > 0)
			{
				Loss = FString::Printf(TEXT("%s of %s %s men were lost."), *FText::AsNumber(Hull.Lost).ToString(), Her, *Men);
			}
			FMemorialShow::FRow& Row = Card.Rows.AddDefaulted_GetRef();
			if (!Hull.Name.IsEmpty())
			{
				Row.Name = Hull.Name;
				Row.Line = FString::Printf(TEXT("%s %s. %s"), *Whose, Kind, *Loss).TrimEnd();
			}
			else
			{
				// (the record of names has run out: she is still marked, as what she was)
				const bool bVowel = Whose.Len() > 0 && FString(TEXT("AEIOU")).Contains(Whose.Left(1).ToUpper());
				Row.Name = FString::Printf(TEXT("%s %s %s"), bVowel ? TEXT("An") : TEXT("A"), *Whose, Kind);
				Row.Line = Loss;
			}
		}
	}
	if (Card.Rows.Num() == 0)
	{
		return;
	}
	const FString Sea = bOneSea && Map->GetData().Seas.IsValidIndex(Zone) ? Map->GetData().Seas[Zone].Name : FString();
	// (A raid on a harbour sinks ships at their moorings: the bridge gives the province and no sea. They were not
	// lost at sea, and the plate says where they lay.)
	const bool bInHarbour = bOneSea && !Map->GetData().Seas.IsValidIndex(Zone) && Map->GetData().Regions.IsValidIndex(Harbour);
	Card.Heading = bInHarbour ? FString::Printf(TEXT("LOST IN HARBOR  \u00B7  %s"), *Map->GetData().Regions[Harbour].Name.ToUpper())
		: Sea.IsEmpty() ? FString(TEXT("LOST AT SEA")) : FString::Printf(TEXT("LOST AT SEA  \u00B7  %s"), *Sea.ToUpper());
	if (Extra > 0)
	{
		Card.More = Extra == 1 ? FString(TEXT("and one more capital ship")) : FString::Printf(TEXT("and %d more capital ships"), Extra);
	}
	Card.From = FPlatformTime::Seconds();
	// (The art director and the UI director, 19 November 2026: 6.5 seconds for one ship and two more for each further name.)
	Card.Until = Card.From + (bHold ? 3600.0 : 6.5 + 2.0 * (Card.Rows.Num() - 1));
	Memorial = MoveTemp(Card);
	UE_LOG(LogTheater, Display, TEXT("Memorial: %s; %d named, %d more; first: %s (%s)"), *Memorial.Heading, Memorial.Rows.Num(), Extra, *Memorial.Rows[0].Name, *Memorial.Rows[0].Line);
}

float ACampaignPlayerController::GetMemorialShown() const
{
	const double Clock = FPlatformTime::Seconds();
	if (Memorial.Rows.Num() == 0 || Clock >= Memorial.Until)
	{
		return 0.0f;
	}
	return static_cast<float>(FMath::Min(FMath::Clamp((Clock - Memorial.From) / 0.6, 0.0, 1.0), FMath::Clamp((Memorial.Until - Clock) / 1.2, 0.0, 1.0)));
}

FText ACampaignPlayerController::GetDispatches() const
{
	return !bWatching && FPlatformTime::Seconds() < DispatchUntil ? FText::FromString(DispatchText) : FText::GetEmpty();
}

FText ACampaignPlayerController::GetNotice() const
{
	return FPlatformTime::Seconds() < NoticeUntil && !IsMonthNoticeHeld() ? FText::FromString(NoticeText) : FText::GetEmpty();
}

// (Brian's Mac, the night of 25 December 2026: five lines of the month's own note lay over the last rows of its report.)
bool ACampaignPlayerController::IsMonthNoticeHeld() const
{
	return bPageOpen && Page.Month.bValid && MonthSaid >= 0 && MonthSaid == NoticesSaid && FPlatformTime::Seconds() < NoticeUntil;
}

FText ACampaignPlayerController::GetDateText() const
{
	const FCampaignSession* Session = GetSession();
	return FText::FromString(Session ? Session->GetView().Date : FString(TEXT("September 1939")));
}

FText ACampaignPlayerController::GetRulesNote() const
{
	const FCampaignSession* Session = GetSession();
	if (!Session)
	{
		const ACampaignGameMode* Mode = GetMode();
		const bool bReady = Mode && Mode->GetSession() && Mode->GetSession()->IsReady();
		return FText::FromString(bReady ? TEXT("Choose a campaign") : TEXT("The rules did not start"));
	}
	const FCampaignView& View = Session->GetView();
	if (View.Human.IsEmpty())
	{
		return FText::FromString(!View.Fallen.IsEmpty() ? TEXT("Your country has fallen. The war goes on without you.")
			: View.bOpen ? TEXT("Watching a war nobody has seen") : TEXT("Watching history unfold"));
	}
	const FCampaignNation* Nation = Map.IsValid() ? Map->GetData().FindNation(View.Human) : nullptr;
	FString Note = FString::Printf(TEXT("You lead %s"), Nation ? *WithThe(Nation->Name) : *View.Human);
	if (View.bOpen)
	{
		Note += View.Level.IsEmpty() ? FString(TEXT("  \u00B7  free play")) : TEXT("  \u00B7  ") + View.Level;
	}
	if (View.bEve)
	{
		Note += TEXT("  \u00B7  the eve of war: place your army, then end the month");
	}
	if (View.Rules == TEXT("stand-in"))
	{
		Note += TEXT("  \u00B7  stand-in rules: armies march, nothing fights yet");
	}
	return FText::FromString(Note);
}

bool ACampaignPlayerController::IsFrameFolded() const
{
	// (Release 2: the map gets the screen.) A watched war keeps its frame as it was: there is no player's month to fold.
	const FCampaignSession* Session = GetSession();
	return Session && !Session->GetView().Human.IsEmpty() && (SeatTurn == INDEX_NONE || Session->GetView().Turn > SeatTurn);
}

bool ACampaignPlayerController::IsTrayShown() const
{
	// (Release 2: the map gets the screen.) An army in hand, or a fleet, always has its tray. A look at an army that is
	// not in hand used to stand until it was closed, whatever was clicked after it; once the frame folds it stands only
	// while its ground is still the one picked, so that a click elsewhere leaves the bottom of the map clear again.
	if (!Tray.bVisible)
	{
		return false;
	}
	return !Tray.bLook || !IsFrameFolded() || (LookRegion != INDEX_NONE && Map.IsValid() && Map->GetSelectedRegion() == LookRegion);
}

bool ACampaignPlayerController::IsTownBarShown() const
{
	// (the bottom of the screen is the army's or the fleet's while one is in hand or being looked at; from release 2,
	// once the frame folds, a look gives the bottom up when other ground is picked, and that town's plots may take it)
	return TownBar.Plots.Num() > 0 && !IsTrayShown() && Map.IsValid() && Map->GetSelectedRegion() == TownBar.Region && !bWatching && !Newsreel.bOn && !Opening.bVisible
		&& (bTownCardOpen || !IsTownCardStyle()); // (tc.UI.TownCard: the card stands only once it is opened)
}

void ACampaignPlayerController::PickTownPlot(int32 Index)
{
	TownBar.Picked = TownBar.Picked == Index || !TownBar.Plots.IsValidIndex(Index) ? INDEX_NONE : Index;
	++TownBar.Revision;
}

void ACampaignPlayerController::OrderTownBuilding(const FString& Line)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || TownBar.Region == INDEX_NONE)
	{
		return;
	}
	FString Note;
	const int32 Where = TownBar.Region;
	const bool bDone = Session->Act(FString::Printf(TEXT("civic:%d:%s"), Where, *Line), Where, Note);
	if (bDone)
	{
		// The builders are seen to start at once, at the town's edge, and heard.
		ShowWar(Session->GetView(), TArray<FCorpsMove>());
		CampaignSounds::Play(this, TEXT("stamp"), 0.6f);
		CampaignSounds::PlayLater(this, TEXT("hammer"), 0.25f, 0.6f);
		TownBar.Picked = INDEX_NONE;
	}
	RefreshRegionPanel(Where);
	Notify(Note.IsEmpty() ? FString(TEXT("That cannot be built now.")) : Note, 5.0);
}

void ACampaignPlayerController::ActOnTown(const FString& Act)
{
	FCampaignSession* Session = GetSession();
	if (!Session || !Map.IsValid() || TownBar.Region == INDEX_NONE)
	{
		return;
	}
	FString Note;
	const int32 Where = TownBar.Region;
	if (Session->Act(Act, Where, Note))
	{
		CampaignSounds::Play(this, TEXT("stamp"), 0.5f);
		TownBar.Picked = INDEX_NONE;
	}
	RefreshRegionPanel(Where);
	Notify(Note.IsEmpty() ? FString(TEXT("That cannot be queued now.")) : Note, 5.0);
}

void ACampaignPlayerController::RefreshRegionPanel(int32 RegionId)
{
	THEATER_SPEED_SCOPE(RefreshRegionPanel);
	RegionPanel = FRegionPanelInfo();
	RegionPanel.Revision = ++PanelRevision;
	{
		// The town's bar is written afresh with the panel; the plot picked on it is kept while the town is the same.
		const int32 Kept = TownBar.Region == RegionId ? TownBar.Picked : INDEX_NONE;
		if (TownBar.Region != RegionId)
		{
			bTownCardOpen = false; // (tc.UI.TownCard: the card is of one town; another place picked puts it away)
		}
		const int32 Next = TownBar.Revision + 1;
		TownBar = FTownBar();
		TownBar.Revision = Next;
		TownBar.Picked = Kept;
	}
	if (!Map.IsValid() || !Map->GetData().Regions.IsValidIndex(RegionId))
	{
		return;
	}
	const FCampaignMapData& Data = Map->GetData();
	const FCampaignRegion& Region = Data.Regions[RegionId];
	const FCampaignNation* Owner = Data.FindNation(Region.Owner);

	RegionPanel.bVisible = true;
	RegionPanel.Name = FText::FromString(Region.Name);
	RegionPanel.OwnerColor = Owner ? FLinearColor(Owner->Color) : FLinearColor::Gray;
	RegionPanel.OwnerTag = Region.Owner;

	FString OwnerLine = Owner ? Owner->Name : Region.Owner;
	if (const FCampaignSession* Session = GetSession())
	{
		const TArray<FString>& Standing = Session->GetView().RegionStanding;
		const FString Stand = Standing.IsValidIndex(RegionId) ? Standing[RegionId] : FString();
		OwnerLine += Stand == TEXT("own") ? TEXT("  \u00B7  Yours") : Stand == TEXT("ally") ? TEXT("  \u00B7  Ally")
			: Stand == TEXT("enemy") ? TEXT("  \u00B7  Enemy") : Stand == TEXT("neutral") ? TEXT("  \u00B7  Neutral") : TEXT("");
		// A country at peace with the player that he borders, or can reach by sea, is one he could go to war with.
		if (Session->GetView().Declarable.Contains(Region.Owner))
		{
			RegionPanel.DeclareTag = Region.Owner;
			RegionPanel.DiplomacyLine = FText::FromString(FString::Printf(
				TEXT("%s is at peace with you. Drag an army onto its ground, or press the button, and you will be asked whether to declare war."),
				Owner ? *Owner->Name : *Region.Owner));
		}
		// (Brian, 24 November 2026: "its hard to click on an airfield"; the art director's spec, item 3.) The province's
		// airfield is a row of the panel, and a click on it opens the airfield.
		if (const FViewAirfield* Field = Session->GetView().Airfields.FindByPredicate([RegionId](const FViewAirfield& Each) { return Each.Region == RegionId; }))
		{
			FString Row = AirfieldTitle(*Field) + TEXT("  \u00B7  ") + AirfieldStands(*Field);
			if (Field->bShut)
			{
				Row += Field->bMending ? TEXT("  \u00B7  shut, repairing") : TEXT("  \u00B7  shut");
			}
			RegionPanel.FieldRow = FText::FromString(Row);
		}
	}
	if (Region.bCapital)
	{
		OwnerLine += TEXT("  ·  Capital");
	}
	else if (Region.bColony)
	{
		OwnerLine += TEXT("  ·  Overseas territory");
	}
	RegionPanel.OwnerLine = FText::FromString(OwnerLine);

	TArray<FString> Lines;
	Lines.Add(FCampaignMapData::TerrainLabel(Region.Terrain));
	if (Region.Factories > 0)
	{
		Lines.Add(FString::Printf(TEXT("Industry %d"), Region.Factories));
	}
	if (Region.VictoryPoints > 0)
	{
		Lines.Add(FString::Printf(TEXT("Worth %d"), Region.VictoryPoints));
	}
	if (HasHarbour(RegionId)) Lines.Add(TEXT("Port"));
	if (Region.FortLevel > 0) Lines.Add(FString::Printf(TEXT("Fortified, level %d"), Region.FortLevel));
	if (Region.bOil) Lines.Add(TEXT("Oilfields"));
	if (Region.bOre) Lines.Add(TEXT("Iron ore"));
	if (Region.bDepot) Lines.Add(TEXT("Supply depot"));
	RegionPanel.Details = FText::FromString(CampaignText::Phrases(FString::Join(Lines, TEXT("   \u00B7   "))));
	{
		// (tc.UI.TownCard) The figures go into tiles; the line keeps the rest.
		RegionPanel.TileIndustry = Region.Factories;
		RegionPanel.TileWorth = Region.VictoryPoints;
		RegionPanel.TileWorks = Region.FortLevel;
		TArray<FString> Short;
		for (const FString& Line : Lines)
		{
			if (!Line.StartsWith(TEXT("Industry ")) && !Line.StartsWith(TEXT("Worth ")) && !Line.StartsWith(TEXT("Fortified, level ")))
			{
				Short.Add(Line);
			}
		}
		RegionPanel.DetailsShort = FText::FromString(CampaignText::Phrases(FString::Join(Short, TEXT("   \u00B7   "))));
	}

	// Who is standing here.
	TArray<FString> ForceLines;
	for (const AArmyPiece* Piece : Map->GetPieces())
	{
		if (!Piece || Piece->GetRegionId() != RegionId)
		{
			continue;
		}
		const FCampaignNation* Nation = Data.FindNation(Piece->GetNationTag());
		const FString Adjective = Nation && !Nation->Adjective.IsEmpty() ? Nation->Adjective : Piece->GetNationTag();
		FString Header = FString::Printf(TEXT("%s army, %d division%s"), *Adjective, Piece->GetDivisions(), Piece->GetDivisions() == 1 ? TEXT("") : TEXT("s"));
		if (!Piece->GetGeneral().IsEmpty())
		{
			Header += FString::Printf(TEXT(", under %s"), *Piece->GetGeneral());
		}
		ForceLines.Add(Header);
		// The player's own army is read from its cards when it is picked up; another's corps are listed here, a few of them.
		const FCampaignSession* Now = GetSession();
		if (Now && Piece->GetNationTag() == Now->GetView().Human)
		{
			continue;
		}
		int32 Listed = 0, Hidden = 0;
		for (const FViewCorps& Unit : Piece->GetCorps())
		{
			Hidden += Unit.bDim && Unit.bNear ? 1 : 0;
		}
		if (Hidden > 0)
		{
			// Corps in plain view that nobody has identified: their kind and strength are not known.
			ForceLines.Last() = FString::Printf(TEXT("%s army, %d corps: %s"), *Adjective, Piece->GetCorps().Num(),
				Hidden == Piece->GetCorps().Num() ? TEXT("none identified") : *FString::Printf(TEXT("%d not identified"), Hidden));
			ForceLines.Add(TEXT("      A battle, an agent or a reconnaissance flight would show what is there."));
		}
		for (const FViewCorps& Unit : Piece->GetCorps())
		{
			if (Unit.bDim)
			{
				continue;
			}
			if (++Listed > 4)
			{
				ForceLines.Add(FString::Printf(TEXT("      and %d more corps"), Piece->GetCorps().Num() - 4));
				break;
			}
			ForceLines.Add(Unit.Stale > 0
				? FString::Printf(TEXT("      %s  (%s, %d; a report %d month%s old)"), *Unit.Name, *FCampaignMapData::CorpsKindLabel(Unit.Kind), Unit.Divisions, Unit.Stale, Unit.Stale == 1 ? TEXT("") : TEXT("s"))
				: FString::Printf(TEXT("      %s  (%s, %d)"), *Unit.Name, *FCampaignMapData::CorpsKindLabel(Unit.Kind), Unit.Divisions));
		}
	}
	RegionPanel.Forces = FText::FromString(ForceLines.Num() > 0 ? FString::Join(ForceLines, TEXT("\n")) : FString(TEXT("No troops here.")));

	// On the player's own ground: what the province holds, and what can be raised or built there.
	if (FCampaignSession* Session = GetSession())
	{
		const FProvinceInfo Province = Session->Province(RegionId);
		if (Province.bValid)
		{
			// What the province holds and what it is worth: shown for any ground, friend's or enemy's.
			const bool bMine = Session->GetView().RegionHolder.IsValidIndex(RegionId) && Session->GetView().RegionHolder[RegionId] == Session->GetView().Human;
			FString Holdings = Province.Holdings;
			// (the prize line says what the place pays where the rules give one; the plain line is for where they do not)
			if (!Province.Yield.IsEmpty() && Province.PrizeLine.IsEmpty())
			{
				Holdings += bMine ? FString::Printf(TEXT("\nGives your treasury %s"), *Province.Yield) : FString::Printf(TEXT("\nWorth %s to whoever holds it"), *Province.Yield);
			}
			RegionPanel.Holdings = FText::FromString(Holdings);
			// Its chief town, and the prize: what taking the place is worth to the player, or what holding it pays.
			if (!Province.Town.IsEmpty() && Province.Town != Region.Name)
			{
				// (where the province is named for its city, its name has said so already)
				RegionPanel.Details = FText::FromString(CampaignText::Phrases(FString::Printf(TEXT("Chief town %s  \u00B7  %s"), *Province.Town, *RegionPanel.Details.ToString())));
				RegionPanel.DetailsShort = FText::FromString(CampaignText::Phrases(FString::Printf(TEXT("Chief town %s  \u00B7  %s"), *Province.Town, *RegionPanel.DetailsShort.ToString())));
			}
			RegionPanel.TileYield = Province.YieldTotal;
			RegionPanel.Industry = Province.Industry; // (release 2, tc.UI.CardWhy)
			RegionPanel.Prize = FText::FromString(Province.PrizeLine);
			RegionPanel.PrizeTip = FText::FromString(FString::Join(Province.PrizeItems, TEXT("\n")));
			RegionPanel.bPrizeToTake = Province.PrizeKind == TEXT("taken") || Province.PrizeKind == TEXT("restored");
			RegionPanel.LeftWorksTitle = FText::FromString(Province.LeftWorksTitle);
			RegionPanel.LeftWorksText = FText::FromString(Province.LeftWorksText);
			RegionPanel.PocketTitle = FText::FromString(Province.PocketTitle);
			RegionPanel.PocketText = FText::FromString(Province.PocketText);
			RegionPanel.bPocketSpent = Province.bPocketSpent;
			if (Province.SiegeLines.Num() > 0)
			{
				RegionPanel.SiegeTitle = FText::FromString(Province.SiegeBy.IsEmpty() ? FString(TEXT("THE TOWN AS A FORTRESS")) : FString::Printf(TEXT("BESIEGED BY %s"), *Province.SiegeBy.ToUpper()));
				RegionPanel.bSiegeOwn = !Province.SiegeBy.IsEmpty() && Province.bSiegeOwn;
				RegionPanel.SiegeText = FText::FromString(FString::Join(Province.SiegeLines, TEXT("\n")));
			}
			RegionPanel.DirectiveText = FText::FromString(Province.DirectiveLine);
			if (Province.PlacesLines.Num() > 0)
			{
				RegionPanel.PlacesTitle = FText::FromString(Province.PlacesHead.IsEmpty() ? FString(TEXT("PLACES OF THEIR OWN")) : Province.PlacesHead);
				RegionPanel.PlacesText = FText::FromString(FString::Join(Province.PlacesLines, TEXT("\n")));
			}
			// The town's plots: shown on the player's own ground, and elsewhere only where something stands.
			const bool bBuiltOn = Province.Plots.ContainsByPredicate([](const FString& Plot) { return Plot != TEXT("Free plot"); });
			RegionPanel.Plots = Province.bHasPlots && (Province.bPlotsMine || bBuiltOn) ? Province.Plots : TArray<FString>();
			RegionPanel.bPlotsMine = Province.bPlotsMine;
			if (RegionPanel.Plots.Num() > 0 && Province.TownPlots.Num() > 0)
			{
				const FString Holder = Session->GetView().RegionHolder.IsValidIndex(RegionId) ? Session->GetView().RegionHolder[RegionId] : Region.Owner;
				const int32 Count = Province.TownPlots.Num();
				TownBar.Region = RegionId;
				TownBar.Tag = Holder;
				TownBar.bMine = Province.bPlotsMine;
				TownBar.Plots = Province.TownPlots;
				TownBar.Offers = Province.TownOffers;
				TownBar.Best = Province.TownBest;
				TownBar.Queued = Province.TownQueued;
				TownBar.Title = FText::FromString(Province.Town.IsEmpty() ? Region.Name : Province.Town);
				TownBar.Sub = FText::FromString(FString::Printf(TEXT("%s  \u00B7  %d building plot%s, %s"),
					Province.TownKind == TEXT("capital") ? TEXT("The capital") : Province.TownKind == TEXT("city") ? TEXT("A city") : Province.TownKind == TEXT("town") ? TEXT("A town") : TEXT("A village"),
					Count, Count == 1 ? TEXT("") : TEXT("s"), Province.PlotsFree > 0 ? *FString::Printf(TEXT("%d free"), Province.PlotsFree) : TEXT("all taken")));
				if (!TownBar.Plots.IsValidIndex(TownBar.Picked))
				{
					TownBar.Picked = INDEX_NONE;
				}
			}
			RegionPanel.PlotsFree = Province.PlotsFree;
			RegionPanel.PlotsCanBuild = Province.PlotsCanBuild;
		}
		// (ground that is not the player's can still have something to order: a reconnaissance flight over it)
		if (Province.bValid && (Province.bHome || Province.Options.Num() > 0))
		{
			RegionPanel.ProvinceNote = FText::FromString(Province.Note);
			RegionPanel.Options = Province.Options;
			if (!Province.bHome)
			{
				// (The code checker, 17 November.) Ground that is not his home ground. Where he holds it (conquered
				// ground), every order the rules offer is shown, as at home: engineers' jobs, bridges, the railway, what
				// can be wrecked or burnt. Anywhere else, what can be ordered from afar is always shown, and of the rest
				// only what the rules will take now: an enemy's province is not hung with orders nobody can give.
				// (The cabinet's promises have their own page.)
				const FCampaignView& Now = Session->GetView();
				const bool bHeld = Now.RegionHolder.IsValidIndex(RegionId) && Now.RegionHolder[RegionId] == Now.Human;
				RegionPanel.Options.RemoveAll([bHeld](const FProvinceOption& Option)
				{
					if (Option.Action.StartsWith(TEXT("work:promise")))
					{
						return true;
					}
					const bool bFromAfar = Option.Action.StartsWith(TEXT("work:recon")) || Option.Action.StartsWith(TEXT("work:evac")) || Option.Action.StartsWith(TEXT("work:storm"))
						|| Option.Action.StartsWith(TEXT("work:sally")) || Option.Action.StartsWith(TEXT("work:garrison")) || Option.Action.StartsWith(TEXT("work:field:"));
					return !bFromAfar && !bHeld && !Option.bEnabled;
				});
			}
			RegionPanel.Forming = Province.Forming;
			RegionPanel.FormingHead = Province.FormingHead;
			RegionPanel.Glance = Province.Glance;
		}
	}
}
