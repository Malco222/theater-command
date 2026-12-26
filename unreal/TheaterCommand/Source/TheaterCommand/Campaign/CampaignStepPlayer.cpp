#include "Campaign/CampaignStepPlayer.h"
#include "Campaign/CampaignCameraPawn.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignPlayerController.h"
#include "Campaign/CampaignSession.h"
#include "Campaign/FilmCritic.h" // film critic: the development facts (-FilmCritic)
#include "Campaign/TheaterSpeed.h"
#include "Campaign/WarTable.h" // war table hook
#include "Battle/AirBattle.h"
#include "Battle/AirBattleScreen.h"
#include "Battle/AirBattleState.h"
#include "Battle/LandBattle.h"
#include "Battle/LandBattleScreen.h"
#include "Battle/LandBattleState.h"
#include "Battle/LandLive.h"
#include "Battle/LandOdds.h"
#include "InputCoreTypes.h"
#include "TheaterCommand.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/HittestGrid.h"
#include "Layout/WidgetPath.h"
#include "Misc/App.h" // (FApp::GetDeltaTime: the engine's own frame length)
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderTimer.h"
#include "RHI.h"
#include "UnrealClient.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	/** A string as JSON writes it. */
	FString Quote(const FString& Text)
	{
		FString Out = TEXT("\"");
		for (const TCHAR Each : Text)
		{
			if (Each == TEXT('"')) { Out += TEXT("\\\""); }
			else if (Each == TEXT('\\')) { Out += TEXT("\\\\"); }
			else if (Each == TEXT('\n')) { Out += TEXT("\\n"); }
			else if (Each == TEXT('\r')) { }
			else if (Each == TEXT('\t')) { Out += TEXT(" "); }
			else if (Each < 32) { Out += TEXT(" "); }
			else { Out.AppendChar(Each); }
		}
		return Out + TEXT("\"");
	}

	/** Words as they are compared: capitals, single spaces, no dots between. */
	FString Plain(const FString& Text)
	{
		FString Out = Text.ToUpper().Replace(TEXT("·"), TEXT(" ")).Replace(TEXT("\n"), TEXT(" "));
		while (Out.ReplaceInline(TEXT("  "), TEXT(" ")) > 0) { }
		return Out.TrimStartAndEnd();
	}

	/** The air battle he flies himself, where one is up: it stands in the map's world while it is (FlyLive spawns it there). */
	AAirBattle* OpenAirBattle(const ACampaignPlayerController& Player)
	{
		if (UWorld* World = Player.GetWorld())
		{
			for (TActorIterator<AAirBattle> It(World); It; ++It)
			{
				if (IsValid(*It) && It->GetState())
				{
					return *It;
				}
			}
		}
		return nullptr;
	}

	/** The land battle he fights himself, where one is up (FIGHT IT YOURSELF spawns it in the map's world). */
	ALandBattle* OpenLandBattle(const ACampaignPlayerController& Player)
	{
		if (UWorld* World = Player.GetWorld())
		{
			for (TActorIterator<ALandBattle> It(World); It; ++It)
			{
				if (IsValid(*It) && It->GetState())
				{
					return *It;
				}
			}
		}
		return nullptr;
	}

	TSharedPtr<SWidget> WidgetOfType(const TSharedRef<SWidget>& Widget, const FName Type)
	{
		if (Widget->GetType() == Type)
		{
			return Widget;
		}
		if (FChildren* Children = Widget->GetChildren())
		{
			for (int32 Index = 0; Index < Children->Num(); ++Index)
			{
				if (TSharedPtr<SWidget> Found = WidgetOfType(Children->GetChildAt(Index), Type))
				{
					return Found;
				}
			}
		}
		return nullptr;
	}

	/** The land battle's screen in the game's window, where it is up. */
	TSharedPtr<SLandBattleScreen> LandScreenUp()
	{
		const TSharedPtr<SWindow> Window = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
		if (!Window.IsValid())
		{
			return nullptr;
		}
		return StaticCastSharedPtr<SLandBattleScreen>(WidgetOfType(Window.ToSharedRef(), FName(TEXT("SLandBattleScreen"))));
	}

	/** The air battle's screen in the game's window, where one is up. */
	TSharedPtr<SAirBattleScreen> AirScreenUp()
	{
		const TSharedPtr<SWindow> Window = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
		if (!Window.IsValid())
		{
			return nullptr;
		}
		return StaticCastSharedPtr<SAirBattleScreen>(WidgetOfType(Window.ToSharedRef(), FName(TEXT("SAirBattleScreen"))));
	}

	/** A key of the plainer air screen (release 2, the row "flyClearHud") by its name in the step file. */
	FKey AirKeyOf(const FString& Low)
	{
		static const FKey Numbers[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
		if (Low.Len() == 1 && Low[0] >= TEXT('1') && Low[0] <= TEXT('9')) { return Numbers[Low[0] - TEXT('1')]; }
		if (Low == TEXT("0")) { return EKeys::Zero; } // (the row "flyAllFighters")
		if (Low == TEXT("tab")) { return EKeys::Tab; }
		if (Low == TEXT("slower")) { return EKeys::Hyphen; }
		if (Low == TEXT("faster")) { return EKeys::Equals; }
		if (Low.Len() == 1 && FString(TEXT("hrlgtfjmbun")).Contains(Low)) { return FKey(FName(*Low.ToUpper())); }
		return EKeys::Invalid;
	}

	/** A land step's key by its name in the step file. */
	FKey LandKeyOf(const FString& Low)
	{
		if (Low == TEXT("esc") || Low == TEXT("escape")) { return EKeys::Escape; }
		if (Low == TEXT("space")) { return EKeys::SpaceBar; }
		if (Low == TEXT("enter") || Low == TEXT("return")) { return EKeys::Enter; }
		if (Low == TEXT("tab")) { return EKeys::Tab; }
		if (Low == TEXT("1")) { return EKeys::One; }
		if (Low == TEXT("2")) { return EKeys::Two; }
		if (Low == TEXT("3")) { return EKeys::Three; }
		if (Low == TEXT("slower")) { return EKeys::Hyphen; }
		if (Low == TEXT("faster")) { return EKeys::Equals; }
		if (Low.StartsWith(TEXT("group ")) && Low.Len() == 7)
		{
			static const FKey Numbers[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
			const int32 Number = Low[6] - TEXT('1');
			return Number >= 0 && Number < 9 ? Numbers[Number] : EKeys::Invalid;
		}
		if (Low == TEXT("up")) { return EKeys::Up; }
		if (Low == TEXT("down")) { return EKeys::Down; }
		if (Low == TEXT("left")) { return EKeys::Left; }
		if (Low == TEXT("right")) { return EKeys::Right; }
		if (Low.Len() == 1 && FChar::IsAlpha(Low[0]))
		{
			return FKey(FName(*Low.ToUpper()));
		}
		return EKeys::Invalid;
	}

	struct FFoundButton
	{
		TSharedPtr<SWidget> Widget;
		FString Words;
		bool bEnabled = true;
		int32 Parent = INDEX_NONE; // (a press's own search only) the found button this one lies inside, if any
	};

	void Lettering(const TSharedRef<SWidget>& Widget, FString& Out)
	{
		static const FName TextType(TEXT("STextBlock"));
		if (!Widget->GetVisibility().IsVisible())
		{
			return;
		}
		if (Widget->GetType() == TextType)
		{
			const FString Words = StaticCastSharedRef<STextBlock>(Widget)->GetText().ToString();
			if (!Words.IsEmpty())
			{
				Out += (Out.IsEmpty() ? TEXT("") : TEXT(" ")) + Words;
			}
			return;
		}
		if (FChildren* Children = Widget->GetChildren())
		{
			for (int32 Index = 0; Index < Children->Num(); ++Index)
			{
				Lettering(Children->GetChildAt(Index), Out);
			}
		}
	}

	/**
	 * (1.5.3) True where a line of the button's own, one not on a button inside it, reads exactly these words (as Plain
	 * gives both): a card's name on the card, though the card holds buttons of its own. A corps that has earned a nickname
	 * shows it on the same line, in quotes after the name (MakeCard), and the name alone still names it.
	 */
	bool HasLine(const TSharedRef<SWidget>& Widget, const FString& Want, bool bTop = true)
	{
		static const FName ButtonType(TEXT("SButton"));
		static const FName TextType(TEXT("STextBlock"));
		if (!Widget->GetVisibility().IsVisible() || (!bTop && Widget->GetType() == ButtonType))
		{
			return false;
		}
		if (Widget->GetType() == TextType)
		{
			const FString Line = Plain(StaticCastSharedRef<STextBlock>(Widget)->GetText().ToString());
			return Line == Want || Line.StartsWith(Want + TEXT(" \u201C"), ESearchCase::CaseSensitive);
		}
		if (FChildren* Children = Widget->GetChildren())
		{
			for (int32 Index = 0; Index < Children->Num(); ++Index)
			{
				if (HasLine(Children->GetChildAt(Index), Want, false))
				{
					return true;
				}
			}
		}
		return false;
	}

	/**
	 * Every button on the screen that can be seen, with the words on it. (1.5.1, the Mac's p7, 25 November 2026: with
	 * bDeep, a press's own search, the buttons inside a button are gathered too, after it: a division's tile on a corps'
	 * card, a button on a page's card. Before, the search stopped at the outermost button, and a press meant for a tile
	 * pressed the card around it. The sweep and the bare table's buttons keep the old, shallow list.)
	 */
	void Gather(const TSharedRef<SWidget>& Widget, bool bEnabledAbove, TArray<FFoundButton>& Out, bool bDeep = false, int32 Parent = INDEX_NONE)
	{
		static const FName ButtonType(TEXT("SButton"));
		if (!Widget->GetVisibility().IsVisible())
		{
			return;
		}
		const bool bEnabled = bEnabledAbove && Widget->IsEnabled();
		if (Widget->GetType() == ButtonType)
		{
			FFoundButton Found;
			Lettering(Widget, Found.Words);
			const FVector2D Size = Widget->GetTickSpaceGeometry().GetLocalSize();
			if (!Found.Words.IsEmpty() && Size.X > 1.0 && Size.Y > 1.0)
			{
				Found.Widget = Widget;
				Found.bEnabled = bEnabled;
				Found.Parent = Parent;
				Parent = Out.Add(Found);
			}
			if (!bDeep)
			{
				return;
			}
		}
		if (FChildren* Children = Widget->GetChildren())
		{
			for (int32 Index = 0; Index < Children->Num(); ++Index)
			{
				Gather(Children->GetChildAt(Index), bEnabled, Out, bDeep, Parent);
			}
		}
	}

	TArray<FFoundButton> ButtonsOnScreen(bool bDeep = false)
	{
		THEATER_SPEED_SCOPE(HarnessFindButton); // (the step player's own work, which a player does not pay for)
		TArray<FFoundButton> Out;
		const TSharedPtr<SWindow> Window = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
		if (Window.IsValid())
		{
			Gather(Window.ToSharedRef(), true, Out, bDeep);
		}
		return Out;
	}

	/** Every button in the window with words on it, drawn or not: those below the foot of a list that scrolls too. */
	void GatherAll(const TSharedRef<SWidget>& Widget, TArray<TSharedRef<SWidget>>& Out)
	{
		static const FName ButtonType(TEXT("SButton"));
		if (!Widget->GetVisibility().IsVisible())
		{
			return;
		}
		if (Widget->GetType() == ButtonType)
		{
			Out.Add(Widget);
		}
		if (FChildren* Children = Widget->GetChildren())
		{
			for (int32 Index = 0; Index < Children->Num(); ++Index)
			{
				GatherAll(Children->GetChildAt(Index), Out);
			}
		}
	}

	/**
	 * Brings into view the first button carrying the words, in the list that scrolls round it. (Release 2, the Mac's pass
	 * 1b, 25 November 2026: a button below the foot of a page or a province panel that scrolls is never drawn, so it has no
	 * size and a press cannot find it: the town row under the PROVINCE tab and a fleet's LAY MINES both read MISSING
	 * though the game had them. A player scrolls with the wheel; a step file says scroll-to first.) Returns 1 where it was
	 * scrolled to, 0 where it was found with no list round it, -1 where no button carries the words.
	 */
	int32 ScrollTo(const FString& Words)
	{
		const TSharedPtr<SWindow> Window = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
		if (!Window.IsValid())
		{
			return -1;
		}
		const FString Want = Plain(Words);
		TArray<TSharedRef<SWidget>> All;
		GatherAll(Window.ToSharedRef(), All);
		static const FName ScrollType(TEXT("SScrollBox"));
		// (Release 2, the Mac's pictures of the unit cards' third three, 11 December 2026: a corps' whole card is a button
		// that carries every word on it, so "scroll-to III CORPS" found II Corps' card, which holds LEND A DIVISION TO III
		// CORPS at its foot, and brought only the card's middle into view.) A button whose words are these and no more goes
		// first; else the innermost of those that carry them, one with no such button inside it, as a press weighs them.
		TArray<TSharedRef<SWidget>> Carrying;
		TSharedPtr<SWidget> Found;
		for (const TSharedRef<SWidget>& Each : All)
		{
			FString Lettered;
			Lettering(Each, Lettered);
			const FString Read = Plain(Lettered);
			if (Lettered.IsEmpty() || !Read.Contains(Want))
			{
				continue;
			}
			if (Read == Want)
			{
				Found = Each;
				break;
			}
			Carrying.Add(Each);
		}
		for (int32 Index = 0; !Found.IsValid() && Index < Carrying.Num(); ++Index)
		{
			bool bHoldsOne = false;
			const SWidget* Outer = &Carrying[Index].Get();
			for (int32 Other = 0; Other < Carrying.Num() && !bHoldsOne; ++Other)
			{
				if (Other == Index)
				{
					continue;
				}
				for (TSharedPtr<SWidget> Up = Carrying[Other]->GetParentWidget(); Up.IsValid() && !bHoldsOne; Up = Up->GetParentWidget())
				{
					bHoldsOne = Up.Get() == Outer;
				}
			}
			if (!bHoldsOne)
			{
				Found = Carrying[Index];
			}
		}
		if (!Found.IsValid())
		{
			return -1;
		}
		for (TSharedPtr<SWidget> Up = Found->GetParentWidget(); Up.IsValid(); Up = Up->GetParentWidget())
		{
			if (Up->GetType() == ScrollType)
			{
				StaticCastSharedPtr<SScrollBox>(Up)->ScrollDescendantIntoView(Found, false, EDescendantScrollDestination::Center);
				return 1;
			}
		}
		return 0;
	}

	/**
	 * True where a press in the middle of the button would reach it: nothing lies over it. Where something does, Over
	 * says what a press there would reach instead: the widget's kind, where in the code it was made, and its words, so
	 * that a replay names the layer and nobody has to guess it (v8425 part C, steps 25 and 31).
	 */
	bool Reachable(const FFoundButton& Button, FString* Over = nullptr, bool* bOffTheScreen = nullptr)
	{
		const TSharedPtr<SWindow> Window = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
		if (!Window.IsValid() || !Button.Widget.IsValid())
		{
			return false;
		}
		const FGeometry& Place = Button.Widget->GetTickSpaceGeometry();
		const FVector2D Middle = Place.LocalToAbsolute(Place.GetLocalSize() * 0.5);
		const TArray<TSharedRef<SWindow>> Windows = { Window.ToSharedRef() };
		const FWidgetPath Under = FSlateApplication::Get().LocateWindowUnderMouse(Middle, Windows, false, 0);
		// What lies at the button's middle, from the window down to the topmost widget.
		TArray<TSharedRef<SWidget>> Path;
		if (Under.IsValid())
		{
			for (int32 Index = 0; Index < Under.Widgets.Num(); ++Index)
			{
				Path.Add(Under.Widgets[Index].Widget);
			}
		}
		if (Path.Num() == 0)
		{
			// (18 November 2026. A picture run's window is 1600 by 1000 whatever the Mac's screen is: Brian's is 1470 by
			// 956 points. The part of the window that hangs off the screen is no part of it to macOS, and a press there
			// "reached nothing" though the button was drawn and nothing lay over it: the plates at the right edge, the
			// sixth row of a list, the foot of a tall card all read as faults of the game. A player's own window is cut
			// to suit his screen, so this is the replay's trouble alone. There the window's own chart of what lies
			// where is asked instead, and the step's note says so.)
			for (const FWidgetAndPointer& Each : Window->GetHittestGrid().GetBubblePath(Middle, 0.0f, false, 0))
			{
				Path.Add(Each.Widget);
			}
			if (bOffTheScreen)
			{
				*bOffTheScreen = Path.Num() > 0;
			}
		}
		for (const TSharedRef<SWidget>& Each : Path)
		{
			if (&Each.Get() == Button.Widget.Get())
			{
				return true;
			}
		}
		if (Over)
		{
			if (Path.Num() == 0)
			{
				*Over = TEXT("nothing in the window takes a press there");
			}
			else
			{
				// The topmost widget at that point, and the two it sits in: enough to find the layer in the code.
				TArray<FString> Said;
				for (int32 Index = Path.Num() - 1; Index >= FMath::Max(0, Path.Num() - 3); --Index)
				{
					const TSharedRef<SWidget> Each = Path[Index];
					FString Words;
					Lettering(Each, Words);
					Said.Add(FString::Printf(TEXT("%s at %s%s"), *Each->GetTypeAsString(), *Each->GetReadableLocation(),
						Words.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" (\"%s\")"), *Words.Left(60))));
				}
				*Over = FString::Join(Said, TEXT(", in "));
			}
		}
		return false;
	}
}

bool FStepPlayer::Load(const FString& File, const FString& InFolder)
{
	TArray<FString> Lines;
	if (!FFileHelper::LoadFileToStringArray(Lines, *File))
	{
		UE_LOG(LogTheater, Error, TEXT("Steps: the step file could not be read: %s"), *File);
		return false;
	}
	Folder = InFolder;
	StepFolder = FPaths::GetPath(File);
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		const FString Line = Lines[Index].TrimEnd();
		if (Line.TrimStart().IsEmpty() || Line.TrimStart().StartsWith(TEXT("#")))
		{
			continue;
		}
		TArray<FString> Parts;
		Line.ParseIntoArray(Parts, TEXT("\t"), false);
		FStep Step;
		Step.Line = Index + 1;
		Step.Verb = Parts.Num() > 0 ? Parts[0].TrimStartAndEnd().ToLower() : FString();
		Step.Target = Parts.Num() > 1 ? Parts[1].TrimStartAndEnd() : FString();
		Step.Expect = Parts.Num() > 2 ? Parts[2].TrimStartAndEnd() : FString();
		if (!Step.Verb.IsEmpty())
		{
			Steps.Add(Step);
		}
	}
	FFileHelper::SaveStringToFile(FString(), *FPaths::Combine(Folder, TEXT("steps.jsonl")));
	UE_LOG(LogTheater, Display, TEXT("Steps: %d steps to play from %s"), Steps.Num(), *File);
	return Steps.Num() > 0;
}

FStepPlayer::FSeen FStepPlayer::Look(ACampaignPlayerController& Player, int32 RegionId) const
{
	THEATER_SPEED_SCOPE(HarnessLook); // (the step player's own work, which a player does not pay for)
	FSeen Seen;
	Player.DescribeScreen(Seen.Open, Seen.Words, Seen.Hand);
	Seen.Notices = Player.StepNotices();
	if (FCampaignSession* Session = Player.GetSession())
	{
		Seen.Digest = Session->StepDigest(RegionId, Player.StepPicked(), Player.StepFleet(), Seen.Stamp, Seen.Holder);
		// (the game's state with no province named: what "did anything change" is judged by, whichever province a step names)
		Seen.Bare = Seen.Stamp;
		if (RegionId != INDEX_NONE)
		{
			FString NoHolder;
			Session->StepDigest(INDEX_NONE, Player.StepPicked(), Player.StepFleet(), Seen.Bare, NoHolder);
		}
	}
	return Seen;
}

bool FStepPlayer::Press(ACampaignPlayerController& Player, const FString& Words)
{
	if (WarTable::IsOpen(&Player))
	{
		// (war table hook: its places to press are painted, not buttons of their own)
		FString Why;
		if (!WarTable::PressWords(&Player, Words, Why))
		{
			bMissing = true;
			Note = Why;
			return false;
		}
		return true;
	}
	// "WORDS" presses the first button that carries them; "WORDS#2" the second of several alike.
	FString Wanted = Words, Count;
	int32 Which = 1;
	if (Words.Split(TEXT("#"), &Wanted, &Count, ESearchCase::IgnoreCase, ESearchDir::FromEnd) && Count.IsNumeric())
	{
		Which = FMath::Max(1, FCString::Atoi(*Count));
	}
	else
	{
		Wanted = Words;
	}
	const FString Want = Plain(Wanted);
	const TArray<FFoundButton> All = ButtonsOnScreen(true);
	TArray<int32> Matched;
	for (int32 Index = 0; Index < All.Num(); ++Index)
	{
		if (Plain(All[Index].Words) == Want)
		{
			Matched.Add(Index);
		}
	}
	const bool bWhole = Matched.Num() > 0;
	if (!bWhole)
	{
		for (int32 Index = 0; Index < All.Num(); ++Index)
		{
			if (Plain(All[Index].Words).Contains(Want))
			{
				Matched.Add(Index);
			}
		}
	}
	// (1.5.3) The buttons named by the words: where no button's words are these and no more, one with a line of its own
	// (not on a button inside it) that reads exactly them, as Plain gives both, or them and a nickname in quotes after
	// them. II Corps' card is named by "II Corps", and still is once the corps has earned a nickname.
	TArray<int32> ByName;
	if (!bWhole && !Want.IsEmpty())
	{
		for (const int32 Index : Matched)
		{
			if (HasLine(All[Index].Widget.ToSharedRef(), Want))
			{
				ByName.Add(Index);
			}
		}
	}
	// (1.5.1) A button whose words are found only because a button inside it carries them gives way to that inner one:
	// "3rd Infantry" is the division's tile, not the corps' card that holds the tile and has no line of that name of its
	// own. Where no inner button matches, the outer one is pressed, as before.
	// (1.5.3) But a button named by the words keeps the press, and the buttons inside it give way to it instead: after a
	// split, "press II Corps" is II Corps' card, not REJOIN II CORPS DETACHMENT on it. Only a named button and the ones
	// inside it are weighed so. The rest keep their screen order as in 1.5.2, and "#2" counts among them as it did where a
	// named card holds at most one such button, as a corps' card does (it shows one REJOIN): "press II Corps#2" is still
	// REJOIN II CORPS on the detachment's card, which "II Corps" does not name.
	TArray<const FFoundButton*> Alike;
	for (const int32 Index : Matched)
	{
		bool bGivesWay = false;
		for (int32 Up = All[Index].Parent; Up != INDEX_NONE && !bGivesWay; Up = All[Up].Parent)
		{
			bGivesWay = ByName.Contains(Up);
		}
		if (!ByName.Contains(Index))
		{
			for (const int32 Other : Matched)
			{
				for (int32 Up = All[Other].Parent; Up != INDEX_NONE && !bGivesWay; Up = All[Up].Parent)
				{
					bGivesWay = Up == Index;
				}
			}
		}
		if (!bGivesWay)
		{
			Alike.Add(&All[Index]);
		}
	}
	if (!Alike.IsValidIndex(Which - 1))
	{
		bMissing = true;
		Note = FString::Printf(TEXT("no button on the screen carries the words \"%s\""), *Wanted);
		return false;
	}
	const FFoundButton& Button = *Alike[Which - 1];
	{
		// (the budget of "Smooth, easy play": nothing he must press lies beyond the window's edge)
		const TSharedPtr<SWindow> Window = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
		const FGeometry& Place = Button.Widget->GetTickSpaceGeometry();
		const FVector2D From = Place.LocalToAbsolute(FVector2D::ZeroVector), To = Place.LocalToAbsolute(Place.GetLocalSize());
		const FSlateRect Frame = Window.IsValid() ? Window->GetRectInScreen() : FSlateRect();
		OnScreen = Window.IsValid() && From.X >= Frame.Left && From.Y >= Frame.Top && To.X <= Frame.Right && To.Y <= Frame.Bottom ? 1 : 0;
	}
	if (!Button.bEnabled)
	{
		// A button that cannot be pressed says why where the pointer rests on it, or it is mute.
		const TSharedPtr<IToolTip> Tip = Button.Widget->GetToolTip();
		if (Tip.IsValid() && !Tip->IsEmpty())
		{
			bSaidWhy = true;
			Note = TEXT("the button is dim, and says why where the pointer rests on it");
		}
		else
		{
			bMute = true;
			Note = TEXT("the button is dim and says nothing");
		}
		return false;
	}
	FString Over;
	bool bOffTheScreen = false;
	if (!Reachable(Button, &Over, &bOffTheScreen))
	{
		bError = true;
		Note = TEXT("the button is on the screen but something lies over it: a press would not reach it") + (Over.IsEmpty() ? FString() : TEXT(". At its middle: ") + Over);
		return false;
	}
	if (bOffTheScreen)
	{
		Note = TEXT("pressed where the test window hangs off the Mac's screen (the window's own chart was asked)");
	}
	StaticCastSharedPtr<SButton>(Button.Widget)->SimulateClick();
	return true;
}

void FStepPlayer::Sweep(ACampaignPlayerController& Player, const FStep& Step)
{
	// Every button on the open card, page or tray, one at a time: those that stand on the bare table are left
	// alone, and at most six of each kind are pressed.
	TMap<FString, int32> Seen;
	TArray<FStep> Presses;
	int32 Under = 0;
	for (const FFoundButton& Each : ButtonsOnScreen())
	{
		const FString Words = Plain(Each.Words);
		if (FrameButtons.Contains(Words))
		{
			continue;
		}
		// (A button of the table that the open card lies over is left alone too, and counted: the card is meant to
		// cover it. Each was pressed and written down as a fault, a dozen to a card, and the true faults were lost
		// among them. A button named by a step of its own is still tried, and still said to be covered if it is.)
		if (Each.bEnabled && !Reachable(Each))
		{
			++Under;
			continue;
		}
		int32& Count = Seen.FindOrAdd(Words);
		if (++Count > 6)
		{
			continue;
		}
		FStep One;
		One.Line = Step.Line;
		One.Verb = TEXT("press");
		One.Target = Count > 1 ? FString::Printf(TEXT("%s#%d"), *Each.Words, Count) : Each.Words;
		One.bSweep = true;
		Presses.Add(One);
	}
	if (FCampaignSession* Session = Player.GetSession())
	{
		SweepSave = Session->Save();
	}
	SweepContext = Context;
	bSweepDirty = false;
	Steps.Insert(Presses, At + 1);
	Note = FString::Printf(TEXT("%d buttons to press"), Presses.Num()) + (Under > 0 ? FString::Printf(TEXT(" (%d more lie under the open card and are left alone)"), Under) : FString());
}

void FStepPlayer::Act(ACampaignPlayerController& Player, const FStep& Step)
{
	FCampaignSession* Session = Player.GetSession();
	const ACampaignMapActor* Map = Player.GetMap();
	bMissing = bMute = bError = bSaidWhy = bMonth = bPan = bLook = bFilm = bWaitSeen = false;
	bMonthWatched = false;
	bAir = bAirDid = bAirHandBack = false;
	AirWait.Reset();
	bLand = bLandDid = bLandHandBack = false;
	LandWait.Reset();
	LandPass.Reset();
	LandHeld = NAME_None;
	bLandPoints = bLandPoints && Step.Verb == TEXT("land-wait"); // (land-click enemy: held there through a wait after it)
	bFingers = bFingersDid = bFingersStayed = false; // (release 2, tc.Map.Trackpad)
	bOptionDid = false;
	FingersRegion = INDEX_NONE;
	OnScreen = -1;
	Note.Reset();
	TargetRegion = INDEX_NONE;
	if (bStaged)
	{
		// (the pointer rested somewhere for the last step: it is lifted)
		Player.StageHover(INDEX_NONE);
		Player.StageGate(FString());
		bStaged = false;
	}
	int32 Region = INDEX_NONE, Sea = INDEX_NONE, Corps = INDEX_NONE, CorpsRegion = INDEX_NONE, Fleet = INDEX_NONE, Group = INDEX_NONE;
	auto Find = [&](const FString& Name)
	{
		// (the name was looked up before the press was timed: asking the rules again here would count against the game)
		if (bFound && Name == FoundName)
		{
			Region = FoundRegion;
			Sea = FoundSea;
			Corps = FoundCorps;
			CorpsRegion = FoundCorpsRegion;
			Fleet = FoundFleet;
			Group = FoundGroup;
			return true;
		}
		return Session && Session->StepFind(Name, Region, Sea, Corps, CorpsRegion, Fleet, Group);
	};
	const FString& Verb = Step.Verb;
	if (Verb == TEXT("start"))
	{
		// "USA 1939-09 seed 25 colonel", "UK 1939-09 seed 4 theatre colonel": after the date, in any order, the dice, a level
		// of difficulty and a depth, each as the opening screen offers them. (1.5.3: a depth was read as a level, matched
		// none, and a run that takes pictures played the full game whatever the line said. A word that is neither is named
		// in the step's note, and left out.)
		TArray<FString> Words;
		Step.Target.ParseIntoArray(Words, TEXT(" "), true);
		FString Year, Month;
		const bool bDated = Words.Num() > 1 && Words[1].Split(TEXT("-"), &Year, &Month);
		const int32 From = bDated ? (FCString::Atoi(*Year) - 1939) * 12 + FCString::Atoi(*Month) - 9 + 1 : 1;
		int32 Seed = 0;
		FString Level, Depth;
		TArray<FString> Neither;
		const FOpening& Offered = Player.GetOpening();
		auto Offers = [](const TArray<FGrandLevel>& List, const FString& Word)
		{
			return List.ContainsByPredicate([&Word](const FGrandLevel& One) { return One.Id.Equals(Word, ESearchCase::IgnoreCase); });
		};
		// (a second word that is no date is read with the rest, so that it is named if it means nothing: before, it was let go)
		for (int32 Index = bDated ? 2 : 1; Index < Words.Num(); ++Index)
		{
			if (Words[Index] == TEXT("seed") && Words.IsValidIndex(Index + 1))
			{
				Seed = FCString::Atoi(*Words[++Index]);
			}
			else if (Offers(Offered.Depths, Words[Index]))
			{
				Depth = Words[Index];
			}
			else if (Offers(Offered.Levels, Words[Index]))
			{
				Level = Words[Index];
			}
			else
			{
				Neither.Add(TEXT("\"") + Words[Index] + TEXT("\""));
			}
		}
		if (Words.Num() == 0 || !Player.BeginGrandFor(Words[0], From, Seed, Level, Depth))
		{
			bMissing = true;
			Note = TEXT("no such campaign could be begun");
		}
		if (Neither.Num() > 0)
		{
			auto Ids = [](const TArray<FGrandLevel>& List)
			{
				TArray<FString> Out;
				for (const FGrandLevel& One : List)
				{
					Out.Add(One.Id);
				}
				return FString::Join(Out, TEXT(", "));
			};
			Note += (Note.IsEmpty() ? FString() : FString(TEXT("; "))) + FString::Printf(TEXT("left out, as neither a level nor a depth: %s (the levels: %s; the depths: %s)"),
				*FString::Join(Neither, TEXT(", ")), *Ids(Offered.Levels), *Ids(Offered.Depths));
		}
		Context.Reset();
	}
	else if (Verb == TEXT("snapshot"))
	{
		if (Session)
		{
			Saves.Add(Step.Target, Session->Save());
		}
		// (the buttons of the bare table are noted the first time the game is kept: a sweep leaves them alone)
		if (FrameButtons.Num() == 0)
		{
			for (const FFoundButton& Each : ButtonsOnScreen())
			{
				FrameButtons.AddUnique(Plain(Each.Words));
			}
		}
	}
	else if (Verb == TEXT("restore"))
	{
		const FString* Kept = Saves.Find(Step.Target);
		if (!Kept || !Player.RestoreCampaign(*Kept))
		{
			bMissing = true;
			Note = TEXT("nothing was kept under that name");
		}
		Context.Reset();
	}
	else if (Verb == TEXT("load"))
	{
		// A saved game, by its file: a full path, or a name beside the step file. (The save is the rules' own text, the
		// same in the browser game and here.)
		FString Text;
		const FString Path = FPaths::IsRelative(Step.Target) ? FPaths::Combine(StepFolder, Step.Target) : Step.Target;
		if (!FFileHelper::LoadFileToString(Text, *Path) || !Player.RestoreCampaign(Text))
		{
			bMissing = true;
			Note = TEXT("no saved game could be opened from that file");
		}
		Context.Reset();
	}
	else if (Verb == TEXT("select-province") || Verb == TEXT("check-province"))
	{
		if (!Find(Step.Target) || Region == INDEX_NONE)
		{
			bMissing = true;
			Note = TEXT("no province of that name");
		}
		else
		{
			TargetRegion = Region;
			if (Verb == TEXT("select-province") && !Player.IsTableBusy())
			{
				// A press on the flag of his own army there picks it up (or, where it takes no orders, shows it);
				// anywhere else it is a click on the ground.
				const FString Me = Player.GetPlayerTag();
				const bool bMine = Session && Session->GetView().Corps.ContainsByPredicate([Region, &Me](const FViewCorps& Each) { return Each.Region == Region && Each.Nation == Me; });
				if (!Player.PickUpArmyIn(Region))
				{
					if (bMine)
					{
						Player.LookAtArmy(Region, Me);
						Player.SelectRegion(Region);
					}
					else
					{
						Player.ClickRegion(Region);
					}
				}
			}
			else if (Verb == TEXT("select-province"))
			{
				Note = TEXT("a card or a page lies over the table: the click does not reach it");
			}
		}
	}
	else if (Verb == TEXT("rest-select-province"))
	{
		// (Speed, tc.Speed.HandAhead.) A press on the flag of his own army there as a hand makes it: the pointer comes
		// to rest on the flag, and the press follows a quarter of a second after. A run's steps move no pointer, so the
		// rest is said here; the army is in hand well before the step is judged. With the switch off it is a plain press.
		if (!Find(Step.Target) || Region == INDEX_NONE)
		{
			bMissing = true;
			Note = TEXT("no province of that name");
		}
		else
		{
			TargetRegion = Region;
			if (!Player.IsTableBusy())
			{
				Player.PickUpRested(Region);
			}
			else
			{
				Note = TEXT("a card or a page lies over the table: the click does not reach it");
			}
		}
	}
	else if (Verb == TEXT("select-unit"))
	{
		if (!Find(Step.Target) || (Corps == INDEX_NONE && Fleet == INDEX_NONE && Group == INDEX_NONE))
		{
			bMissing = true;
			Note = TEXT("no corps, fleet or air group of that name");
		}
		else if (Corps != INDEX_NONE)
		{
			TargetRegion = CorpsRegion;
			if (!Player.PickUpArmyIn(CorpsRegion))
			{
				Player.LookAtArmy(CorpsRegion, Player.GetPlayerTag());
				Player.SelectRegion(CorpsRegion);
			}
		}
		else if (Fleet != INDEX_NONE)
		{
			if (!Player.PickUpFleet(Fleet))
			{
				// (release 2: a name can now be another country's fleet, for order-unit; it is not picked up, and the step
				// is MISSING as a name that answered nothing was)
				bMissing = true;
				Note = TEXT("no fleet of the player's of that name: another country's fleet is not picked up");
			}
		}
		else
		{
			Player.OpenPage(FString::Printf(TEXT("group:%d"), Group));
		}
	}
	else if (Verb == TEXT("click-fleet"))
	{
		// (Release 2, row shipanswers) A left click on a fleet's figure, his own or another country's: "select-unit" picks up
		// his own alone, and never passes the click that looks at a foreign fleet.
		if (!Find(Step.Target) || Fleet == INDEX_NONE)
		{
			bMissing = true;
			Note = TEXT("no fleet of that name");
		}
		else if (!Player.ClickOnFleetFigure(Fleet))
		{
			bMissing = true;
			Note = Player.IsTableBusy() ? TEXT("a card lies over the table: the click does not reach that fleet's figure") : TEXT("that fleet has no figure on the table");
		}
	}
	else if (Verb == TEXT("also-select-unit"))
	{
		// (Release 2, tc.UI.GroupOrder) Shift and a click on another of his armies, with one in hand: it is in hand as
		// well, or let go again. MISSING with the switch off, with no army in hand, or where none of his stands there.
		if (!Find(Step.Target) || Corps == INDEX_NONE)
		{
			bMissing = true;
			Note = TEXT("no corps of that name");
		}
		else
		{
			TargetRegion = CorpsRegion;
			if (!ACampaignPlayerController::IsGroupOrderStyle() || !Player.JoinHand(CorpsRegion))
			{
				bMissing = true;
				Note = TEXT("no army is in hand to join, none of the player's stands in the field there, or tc.UI.GroupOrder is off");
			}
		}
	}
	else if (Verb == TEXT("order-province"))
	{
		if (!Find(Step.Target) || Region == INDEX_NONE)
		{
			bMissing = true;
			Note = TEXT("no province of that name");
		}
		else
		{
			TargetRegion = Region;
			if (!Player.IsTableBusy())
			{
				Player.RightClickOn(Region, INDEX_NONE, true);
			}
			else
			{
				Note = TEXT("a card or a page lies over the table: the click does not reach it");
			}
		}
	}
	else if (Verb == TEXT("order-unit"))
	{
		// A right-click on the figure of an army seen on the table (an enemy's, for an attack), with what is in hand.
		int32 Aimed = INDEX_NONE, Ground = INDEX_NONE;
		const bool bNamed = Find(Step.Target);
		if (bNamed && Corps == INDEX_NONE && Fleet != INDEX_NONE)
		{
			// (Release 2; Brian, 26 November 2026 03:51Z) Or on a fleet's figure, with a fleet in hand: an enemy's opens the
			// attack card, one of a country at peace asks whether he means war, an ally's is only sea.
			if (!Player.RightClickOnFleetFigure(Fleet))
			{
				bMissing = true;
				Note = Player.IsTableBusy() ? TEXT("a card lies over the table: the click does not reach that fleet's figure")
					: TEXT("that fleet has no figure on the table, or no other fleet is in hand");
			}
			else if (Player.IsTableBusy())
			{
				Note = TEXT("the order went to that fleet's figure; a card lies over the table");
			}
		}
		else if (!bNamed || Corps == INDEX_NONE)
		{
			bMissing = true;
			Note = TEXT("no corps of that name");
		}
		else if (!Player.RightClickOnFigure(Corps, Aimed, Ground))
		{
			bMissing = true;
			Note = TEXT("that corps has no figure on the table");
		}
		else
		{
			TargetRegion = CorpsRegion;
			auto Named = [Map](int32 Id) { return Map && Map->GetData().Regions.IsValidIndex(Id) ? Map->GetData().Regions[Id].Name : FString(TEXT("no province")); };
			Note = FString::Printf(TEXT("the figure stands in %s; the ground behind the pointer is %s; the order went to %s%s"), *Named(CorpsRegion), *Named(Ground), *Named(Aimed),
				Player.IsTableBusy() && Aimed == INDEX_NONE ? TEXT(" (a card lay over the table)") : TEXT(""));
		}
	}
	else if (Verb == TEXT("ask-war"))
	{
		// The WAR button on that country's row in the Foreign Office (a row may lie below the fold of its list): the
		// question's card opens, as the button opens it. DECLARE WAR on the card is pressed by its words.
		const FCampaignNation* Asked = nullptr;
		if (Map)
		{
			for (const auto& Pair : Map->GetData().Nations)
			{
				const FCampaignNation& Each = Pair.Value;
				if (Each.Name.Equals(Step.Target, ESearchCase::IgnoreCase) || Each.Tag.Equals(Step.Target, ESearchCase::IgnoreCase))
				{
					Asked = &Each;
				}
			}
		}
		if (!Asked)
		{
			bMissing = true;
			Note = TEXT("no country of that name");
		}
		else
		{
			Player.AskWarOn(Asked->Tag);
		}
	}
	else if (Verb == TEXT("order-sea") || Verb == TEXT("select-sea"))
	{
		if (!Find(Step.Target) || Sea == INDEX_NONE)
		{
			bMissing = true;
			Note = TEXT("no sea of that name");
		}
		else if (Verb == TEXT("select-sea"))
		{
			// (on this table a fleet is sent with a right-click, as an army is: a left click on open water picks nothing up)
			Note = TEXT("a left click on a sea gives no order on the 3D table: a fleet is sent with a right-click");
		}
		else if (!Player.IsTableBusy())
		{
			Player.RightClickOn(INDEX_NONE, Sea, true);
		}
	}
	else if (Verb == TEXT("point-at") || Verb == TEXT("click-mark"))
	{
		// "airfield Washington", "gate Panama Canal", "agent Stockholm" (release 2: a click on his agent standing in that
		// province takes him up, as a press on his piece or the flag over it does), or a province's name
		FString Kind, Name;
		if (!Step.Target.Split(TEXT(" "), &Kind, &Name) || (Kind != TEXT("airfield") && Kind != TEXT("gate") && Kind != TEXT("agent")))
		{
			Kind.Reset();
			Name = Step.Target;
		}
		const bool bClick = Verb == TEXT("click-mark");
		if (Kind == TEXT("gate"))
		{
			if (!bClick)
			{
				Player.StageGate(Name);
				bStaged = true;
			}
			else if (Player.IsTableBusy())
			{
				Note = TEXT("a card or a page lies over the table: the click does not reach it");
			}
			else if (!Player.ClickGate(Name))
			{
				bMissing = true;
				Note = TEXT("no gate of that name");
			}
		}
		else if (!Find(Name) || Region == INDEX_NONE)
		{
			bMissing = true;
			Note = TEXT("no such place");
		}
		else
		{
			TargetRegion = Region;
			if (!bClick)
			{
				Player.StageHover(Region, Kind == TEXT("airfield"));
				bStaged = true;
				// (release 2, tc.Map.Trackpad: the pointer of the wheel and the fingers rests where the place stands now)
				FVector2D Spot;
				if (SpotOf(Player, Region, Spot))
				{
					PointerSpot = Spot;
					bPointerSpot = true;
					PointerRegion = Region;
				}
			}
			else if (Player.IsTableBusy())
			{
				Note = TEXT("a card or a page lies over the table: the click does not reach it");
			}
			else if (Kind == TEXT("airfield"))
			{
				Player.ClickAirfield(Region);
			}
			else if (Kind == TEXT("agent"))
			{
				if (!Player.PickUpAgentIn(Region))
				{
					bMissing = true;
					Note = TEXT("no agent of yours stands there");
				}
			}
			else
			{
				Player.ClickRegion(Region);
			}
		}
	}
	else if (Verb == TEXT("pan-zoom") || Verb == TEXT("look-at"))
	{
		// "Paris near", "Norfolk middle", "Ruhr far": ten seconds of pan and zoom there, for the frame rate
		// ("look-at" goes there and stays: its picture is of that place, taken once its fine ground stands)
		FString Name = Step.Target, Height;
		int32 Cut = INDEX_NONE;
		if (Step.Target.FindLastChar(TEXT(' '), Cut))
		{
			Height = Step.Target.Mid(Cut + 1).ToLower();
			if (Height == TEXT("near") || Height == TEXT("middle") || Height == TEXT("far"))
			{
				Name = Step.Target.Left(Cut);
			}
		}
		ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(Player.GetPawn());
		if (!Find(Name) || Region == INDEX_NONE || !Map || !Eye || !Map->GetData().Regions.IsValidIndex(Region))
		{
			bMissing = true;
			Note = TEXT("no such place");
		}
		else
		{
			TargetRegion = Region;
			const FVector2D Spot = Map->GetData().Regions[Region].Center;
			Eye->GoTo(Map->MapToWorld(Spot.X, Spot.Y), Height == TEXT("near") ? 0.2f : Height == TEXT("far") ? 0.8f : 0.45f, true);
			bPan = Verb == TEXT("pan-zoom");
			bLook = !bPan;
		}
	}
	else if (Verb == TEXT("open-page"))
	{
		const FString Page = Step.Target.ToLower();
		if (Page == TEXT("build")) { Player.OpenArsenal(); }
		else if (Page == TEXT("research")) { Player.OpenResearch(); }
		else if (Page == TEXT("air")) { Player.OpenPage(TEXT("raids")); }
		else if (Page == TEXT("navy")) { Player.OpenForces(); }
		else if (Page == TEXT("powers")) { Player.OpenDiplomacy(); }
		else if (Page == TEXT("staff")) { Player.OpenStaff(); }
		else if (Page == TEXT("ledger")) { Player.OpenLedger(); }
		else if (Page == TEXT("buildboard")) { Player.OpenBuildBoard(INDEX_NONE); } // (release 2, tc.UI.Boards: the top bar's BUILD, the capital's board)
		else if (Page == TEXT("builddoor")) { Player.OpenBuildDoor(); } // (release 2, tc.UI.BuildDoor: the top bar's one BUILD door, whose button carries no words)
		else if (Page == TEXT("guide")) { Player.OpenHowToPlay(); } // (release 2: the Guide's typed page, "How to play")
		else if (Page == TEXT("lessons")) { Player.OpenGuide(); } // (the guided start: the Guide's own list of lessons and staff notes, which draws its rows itself, so that no button of it can be pressed by its words: see "guide" below)
		else if (Page == TEXT("dispatches")) { Player.OpenDispatches(); } // (release 2, tc.UI.DispatchLog: what the notice line has said lately)
		else if (Page == TEXT("arms")) { if (!Player.ShowArmsLesson()) { bMissing = true; Note = TEXT("nothing to say on tanks and planes: the BUILD door is off, or the scenario buys neither"); } } // (release 2, tc.UI.BuildDoor)
		else if (Page.StartsWith(TEXT("buildboard ")))
		{
			// "buildboard Nancy": that town's BUILD board, for a town past the strip's first nine chips (release 2, 10
			// December 2026: the rail ideas' pictures)
			const FString Name = Step.Target.Mid(11).TrimStartAndEnd();
			if (Find(Name) && Region != INDEX_NONE) { Player.OpenBuildBoard(Region); }
			else { bMissing = true; Note = TEXT("no province of that name"); }
		}
		else if (Page == TEXT("news") || Page == TEXT("battles")) { Player.OpenReports(); }
		else if (Page == TEXT("generals")) { Player.OpenGenerals(); }
		else if (Page == TEXT("honours")) { Player.OpenRoll(); }
		else if (Page == TEXT("region")) { Note = TEXT("the province's card is the table's own panel here: it opens with a click on the province"); }
		else { Player.OpenPage(Page); }
	}
	else if (Verb == TEXT("research"))
	{
		// (release 2, labgoals.ts: the brass button of one card of the research chart, by the technology's name. The chart is
		// drawn, not built of buttons, so press cannot find it. "look Tank arm" only chooses the card, for its picture.)
		const bool bOnly = Step.Target.StartsWith(TEXT("look "));
		const FString Name = bOnly ? Step.Target.Mid(5).TrimStartAndEnd() : Step.Target;
		const FTechNode* Card = Player.GetResearch().Nodes.FindByPredicate([&Name](const FTechNode& Node) { return Node.Name.Equals(Name, ESearchCase::IgnoreCase); });
		if (!Card)
		{
			bMissing = true;
			Note = TEXT("the research chart is not open, or has no card of that name");
		}
		else
		{
			const FString Id = Card->Id;
			const bool bStop = Card->State == TEXT("work") && Card->bStop, bCan = Card->bCan;
			Note = bStop ? FString(TEXT("STOP")) : !Card->Go.IsEmpty() ? Card->Go : FString::Printf(TEXT("RESEARCH, %d MONTHS"), Card->Months);
			Player.StagedChartChoice = Id;
			if (!bOnly && bStop) { Player.StopTech(Id); }
			else if (!bOnly && bCan) { Player.StartTech(Id); }
			else if (!bOnly) { bMissing = true; Note = TEXT("its button cannot be pressed: ") + Card->Why; }
		}
	}
	else if (Verb == TEXT("agent-card"))
	{
		// (release 2, spycraft.ts: a chip on the card of the agent in hand, by its words: ROAD, NIGHT DROP, a cover such as
		// DIPLOMAT, OFTEN or RARELY. The card is drawn, not built of buttons, so press cannot find them.)
		if (!Player.PressAgentCraft(Step.Target))
		{
			bMissing = true;
			Note = TEXT("no agent in hand, or no chip with those words on the card that can be pressed");
		}
	}
	else if (Verb == TEXT("guide"))
	{
		// (the guided start) A press on the Guide's list, by what it does: on, off, back:<id> (a row that waits), again:<id> (SHOW ME AGAIN).
		Player.PressGuide(Step.Target);
	}
	else if (Verb == TEXT("note"))
	{
		// (the guided start) A press on the staff note on the desk, by what it does: later, close, off.
		Player.PressLesson(Step.Target);
	}
	else if (Verb == TEXT("press"))
	{
		// (release 2, the scramble offer: LEAVE IT TO THE STAFF on a SCRAMBLE card runs the month on from there, so its step
		// waits for the month and answers its screens as END THE MONTH's does; SCRAMBLE opens a battle, an air step below)
		// (the row seacommand: the card where his fleet has met the enemy is answered the same way)
		const bool bOfferUp = Player.GetScramble().bVisible || Player.GetSeaCard().bVisible;
		Press(Player, Step.Target);
		bMonth = bMonth || (bOfferUp && !Player.GetScramble().bVisible && !Player.GetSeaCard().bVisible && !Player.IsFightingLive());
	}
	else if (Verb == TEXT("scroll-to"))
	{
		// (release 2: a button below the foot of a list that scrolls is brought into view, for the next step's press)
		const int32 Scrolled = ScrollTo(Step.Target);
		if (Scrolled < 0)
		{
			bMissing = true;
			Note = FString::Printf(TEXT("no button in the window carries the words \"%s\", drawn or not"), *Step.Target);
		}
		else if (Scrolled == 0)
		{
			Note = TEXT("found with no list that scrolls round it: nothing to do");
		}
	}
	else if (Verb == TEXT("click-army"))
	{
		// (Release 2, row armyanswers) "select-unit" puts an army in hand without the press on its flag, which is what is heard.
		if (!Find(Step.Target) || (Corps == INDEX_NONE && Region == INDEX_NONE))
		{
			bMissing = true;
			Note = TEXT("no corps or place of that name");
		}
		else
		{
			TargetRegion = Corps != INDEX_NONE ? CorpsRegion : Region;
			if (!Player.ClickOnArmyFigure(TargetRegion))
			{
				bMissing = true;
				Note = Player.IsTableBusy() ? TEXT("a card lies over the table: the click does not reach that army's flag") : TEXT("no army of the player's there that takes orders");
			}
		}
	}
	else if (Verb == TEXT("click-airfield"))
	{
		if (!Find(Step.Target) || Region == INDEX_NONE)
		{
			bMissing = true;
			Note = TEXT("no such place");
		}
		else
		{
			TargetRegion = Region;
			if (!Player.ClickOnAirfield(Region))
			{
				bMissing = true;
				Note = Player.IsTableBusy() ? TEXT("a card lies over the table: the click does not reach that airfield") : TEXT("no airfield there, or an army is in hand");
			}
		}
	}
	else if (Verb == TEXT("press-option"))
	{
		// (Release 2, row shipanswers) The button on a row of the OPTIONS page, found by the row's title: the button itself
		// reads only ON or OFF, as its neighbours do, so "press" cannot tell one from another. The page must be open.
		const FString Want = Plain(Step.Target);
		auto Named = [&Player, &Want]() -> TOptional<FGameOption>
		{
			for (const FGameOption& Option : Player.GetOptions())
			{
				if (!Want.IsEmpty() && Plain(Option.Name.ToString()).Contains(Want))
				{
					return Option;
				}
			}
			return TOptional<FGameOption>();
		};
		const TOptional<FGameOption> Row = Named();
		if (!Player.GetOpening().bVisible || Player.GetOpening().Tab != 2)
		{
			bMissing = true;
			Note = TEXT("the OPTIONS page is not open");
		}
		else if (!Row.IsSet())
		{
			bMissing = true;
			Note = TEXT("no row of that title on the OPTIONS page");
		}
		else
		{
			Player.PressOption(Row->Id);
			const TOptional<FGameOption> Now = Named();
			const FString Read = Row->State.ToString(), Reads = Now.IsSet() ? Now->State.ToString() : FString(TEXT("nothing"));
			bOptionDid = Read != Reads;
			Note = FString::Printf(TEXT("\"%s\" read %s and now reads %s"), *Row->Name.ToString(), *Read, *Reads);
		}
	}
	else if (Verb == TEXT("press-each"))
	{
		Sweep(Player, Step);
	}
	else if (Verb == TEXT("close"))
	{
		Player.PressEscape();
	}
	else if (Verb == TEXT("key"))
	{
		// A key of the keyboard, by the hand that key is bound to.
		const FString Key = Step.Target.ToLower();
		if (Key == TEXT("tab")) { Player.PressTab(); }
		else if (Key == TEXT("enter") || Key == TEXT("return")) { bMonth = !Player.IsTableBusy() && !Player.GetEndAsk().bVisible && !Player.IsResultUp(); Player.PressEnter(); } // (release 2, tc.UI.ResultRibbon: with a battle's result on the ribbon, Enter puts it away and ends no month)
		else if (Key == TEXT("esc") || Key == TEXT("escape")) { Player.PressEscape(); }
		else if (Key == TEXT("space")) { Player.PressSpace(); }
		else if (Key == TEXT("t")) { Player.ToggleDayNight(); }
		else if (Key == TEXT("r")) { Player.OpenReports(); }
		else if (Key == TEXT("k")) { Player.KeyMoment(); bFilm = Player.GetNewsreel().bOn; } // (release 2, tc.UI.MomentBanner: the banner's film or card; the picture is taken while the film runs)
		else if (Key == TEXT("g")) { Player.PressGo(); } // (release 2: SHOW ME, TAKE ME THERE, or the banner's place)
		else if (Key == TEXT("j")) { Player.OpenDispatches(); } // (release 2, tc.UI.DispatchLog: the page of what the notice line has said lately; nothing with the switch off)
		else if (Key == TEXT("1"))
		{
			// (release 2, tc.UI.BuildDoor: the key 1 as its binding gives it, OpenScreen1: the BUILD door with the switch on, else the arsenal)
			if (ACampaignPlayerController::IsBuildDoorStyle()) { Player.ToggleBuildDoor(); }
			else if (Player.IsArsenalOpen()) { Player.CloseArsenal(); }
			else { Player.OpenArsenal(); }
		}
		else if (Key == TEXT("y")) { Player.ToggleWealth(); } // (release 2: the map views on the Y key, timed for the secret map's budget)
		else if (Key == TEXT("e") || Key == TEXT("q"))
		{
			// (release 2, screen pieces: turns the view an eighth of the way round, E to the right and Q to the left,
			// so a picture can show the compass; the hand on the keys is not pressed, the eye is turned as a held key would)
			if (ACampaignCameraPawn* Turned = Cast<ACampaignCameraPawn>(Player.GetPawn()))
			{
				Turned->RotateBy(Key == TEXT("e") ? 45.0f : -45.0f);
			}
		}
		else
		{
			bMissing = true;
			Note = TEXT("the hook does not press this key yet");
		}
	}
	else if (Verb == TEXT("end-month"))
	{
		bMonth = true;
		Player.EndMonth();
		// (Speed, 25 December 2026: "end-month	watched". The month's tour is left to play, as it does for a player who
		// watches it: a hurried month skips the watch a second in, so the stops of the tour near him, the frames that lay
		// the war at each and the eye's travel between them were in no flight. Its questions and screens are answered as ever.)
		bMonthWatched = Step.Target.Equals(TEXT("watched"), ESearchCase::IgnoreCase);
		Context.Reset();
	}
	else if (Verb == TEXT("set"))
	{
		// (Speed, 25 December 2026: "set	tc.Speed.PiecesSpread=3". One of the game's own switches is set between two steps,
		// so that one sitting plays the same months with it and without: TheaterSpeed::SetByStep. A switch set is the
		// step's doing, as an option pressed is.)
		bOptionDid = TheaterSpeed::SetByStep(Step.Target, Note);
		bMissing = !bOptionDid;
	}
	else if (Verb == TEXT("air-key") || Verb == TEXT("air-wait"))
	{
		ActAir(Player, Step);
	}
	else if (Verb == TEXT("land-key") || Verb == TEXT("land-click") || Verb == TEXT("land-wait"))
	{
		ActLand(Player, Step);
	}
	else if (Verb == TEXT("wheel") || Verb == TEXT("gesture"))
	{
		ActFingers(Player, Step, INDEX_NONE); // (release 2, tc.Map.Trackpad)
	}
	else if (Verb == TEXT("double-click"))
	{
		if (!Find(Step.Target) || Region == INDEX_NONE)
		{
			bMissing = true;
			Note = TEXT("no such place");
		}
		else
		{
			TargetRegion = Region;
			ActFingers(Player, Step, Region);
		}
	}
	else
	{
		bMissing = true;
		Note = TEXT("the 3D table does not know this verb");
	}
	// (a press that opened his own air battle, FLY IT YOURSELF, is settled as an air step: the raid keeps the table busy
	// until it is handed back, so the picture is taken a second in, in the opening flyover, and the next line follows)
	if (Verb == TEXT("press") && !bAir && Player.IsFightingLive())
	{
		AirOpen = OpenAirBattle(Player);
		bAir = AirOpen.IsValid();
		AirSettle = 1.1f;
	}
	// The steps that open a card or put something in hand are remembered: a sweep plays them again after it restores.
	if (!Step.bReplay && !Step.bSweep)
	{
		if (Verb == TEXT("select-province") || Verb == TEXT("select-unit") || Verb == TEXT("open-page"))
		{
			FStep Again = Step;
			Again.bReplay = true;
			Context.Add(Again);
			if (Context.Num() > 3)
			{
				Context.RemoveAt(0);
			}
		}
		else if (Verb != TEXT("press-each") && Verb != TEXT("point-at") && Verb != TEXT("check-province") && Verb != TEXT("snapshot") && Verb != TEXT("scroll-to"))
		{
			Context.Reset();
		}
	}
}

void FStepPlayer::ActAir(ACampaignPlayerController& Player, const FStep& Step)
{
	// The screen's keys are played on the battle as SAirBattleScreen::OnKeyDown plays them.
	bAir = true;
	AirSettle = 0.3f;
	AirOpen = OpenAirBattle(Player);
	AAirBattle* Battle = AirOpen.Get();
	const FAirBattleState* S = Battle ? Battle->GetState() : nullptr;
	const FString What = Step.Target.TrimStartAndEnd().ToLower();
	if (!S)
	{
		Note = TEXT("no air battle is up");
		return;
	}
	if (Step.Verb == TEXT("air-wait"))
	{
		const bool bReal = What.EndsWith(TEXT("s")) && What.LeftChop(1).IsNumeric();
		if (What == TEXT("flyover") || What == TEXT("card") || (What.IsNumeric() && FCString::Atod(*What) >= 0.0) || bReal)
		{
			AirWait = What;
		}
		else
		{
			bMissing = true;
			Note = TEXT("air-wait takes battle seconds (212), real seconds (20s), flyover or card");
		}
		return;
	}
	if (S->bFlying && What == TEXT("u") && Battle->FirstWordOffered())
	{
		// (as on the keyboard, the row flyFirstOrders: the film's one button, and the film runs on)
		Battle->GiveFirstWord();
		bAirDid = true;
		Note = TEXT("his word in the film: the fighters go high");
		return;
	}
	if (S->bFlying)
	{
		// (as on the keyboard: any key during the flyover takes command, and does nothing else)
		Battle->Press(TEXT("skip"));
		bAirDid = true;
		AirSettle = 1.5f;
		Note = What == TEXT("skip") ? FString(TEXT("the flyover skipped")) : FString(TEXT("pressed during the flyover: it only skips it, as any key does"));
		return;
	}
	if (What == TEXT("skip"))
	{
		Note = TEXT("no flyover is running");
		return;
	}
	const bool bClose = S->bClose;
	const int32 Plane = S->Subject.Plane, Group = S->RideGroup;
	const double Speed = S->Clock.Speed;
	if (What == TEXT("continue") || What == TEXT("return") || What == TEXT("enter"))
	{
		if (S->bCard)
		{
			// (release 2, the scramble offer: an enemy raid he met himself hands the month back, which runs on from there;
			// the step waits for it and answers its screens as END THE MONTH's step does)
			bMonth = bMonth || S->bScramble;
			Battle->Press(TEXT("continue"));
			bAirDid = true;
			bAirHandBack = true; // (the battle is handed back to the map: the step waits, as any, for the table to be still)
			AirSettle = 1.1f;
		}
		else if (S->Question != 0)
		{
			Battle->Answer(false);
			bAirDid = true;
			Note = TEXT("KEEP FIGHTING (the question's default)");
		}
		else
		{
			Note = TEXT("no after card is up");
		}
	}
	else if (What == TEXT("escape") || What == TEXT("esc"))
	{
		if (S->Question != 0) { Battle->Answer(false); bAirDid = true; }
		else if (S->bClose && !S->bCard) { Battle->Press(TEXT("ride")); bAirDid = true; AirSettle = 1.5f; }
		else { Note = TEXT("nothing for Esc to close"); }
	}
	else if (What == TEXT("chase") || What == TEXT("c"))
	{
		Battle->Press(TEXT("ride"));
		bAirDid = S->bClose != bClose;
		AirSettle = 1.5f; // (the eye glides to the squadron's leader)
		Note = S->bClose ? TEXT("the chase view") : TEXT("the strategy view");
	}
	else if (What == TEXT("next") || What == TEXT("prev") || What == TEXT("up") || What == TEXT("down")
		|| What == TEXT("right") || What == TEXT("left"))
	{
		if (!S->bClose || S->bCard)
		{
			Note = TEXT("the arrows step only in the chase view");
		}
		else
		{
			const FString Way = What == TEXT("right") ? FString(TEXT("next")) : What == TEXT("left") ? FString(TEXT("prev")) : What;
			Battle->Press(TEXT("ride:") + Way);
			bAirDid = S->Subject.Plane != Plane || S->RideGroup != Group;
			AirSettle = 1.5f;
			if (!bAirDid)
			{
				Note = TEXT("no other aircraft or squadron that way");
			}
		}
	}
	else if (What == TEXT("pause") || What == TEXT("play") || What == TEXT("space"))
	{
		const bool bHold = What == TEXT("pause") || (What == TEXT("space") && Speed > 0.0);
		if (bHold && Speed > 0.0)
		{
			AirSpeedBefore = Speed;
			Battle->SetSpeed(0.0);
		}
		else if (!bHold && Speed <= 0.0)
		{
			Battle->SetSpeed(AirSpeedBefore > 0.0 ? AirSpeedBefore : 1.0);
		}
		bAirDid = S->Clock.Speed != Speed;
		if (!bAirDid)
		{
			Note = bHold ? TEXT("already held") : TEXT("already running");
		}
	}
	else if (What.StartsWith(TEXT("x")) && What.Mid(1).IsNumeric())
	{
		const double Want = FCString::Atod(*What.Mid(1));
		if (Want == 0.5 || Want == 1.0 || Want == 2.0 || Want == 4.0)
		{
			AirSpeedBefore = Want;
			Battle->SetSpeed(Want);
			bAirDid = S->Clock.Speed != Speed;
			if (!bAirDid)
			{
				Note = TEXT("already at that speed");
			}
		}
		else
		{
			bMissing = true;
			Note = TEXT("the battle runs at x0.5, x1, x2 or x4");
		}
	}
	else if (AAirBattle::ClearHudOn() && What == TEXT("attack"))
	{
		// (as a right click on the first of the enemy's squadrons still up, on the small map of the sky)
		const AirDesk::Tag* Enemy = nullptr;
		for (const AirDesk::Tag& Tag : S->Words.Tags)
		{
			Enemy = !Enemy && !Tag.bMine && !Tag.bGone ? &Tag : Enemy;
		}
		if (S->Hand.empty() || !Enemy)
		{
			Note = Enemy ? TEXT("no squadron is in hand to send") : TEXT("no squadron of the enemy's is up");
			return;
		}
		Battle->OrderOnBoard(0.0, 0.0, Enemy->Id);
		bAirDid = true;
		AirSettle = 0.8f;
		Note = FString::Printf(TEXT("sent at squadron %d of the enemy's; the screen says: %s"), Enemy->Id, UTF8_TO_TCHAR(S->Note.c_str()));
	}
	else if (const FKey Key = AAirBattle::ClearHudOn() ? AirKeyOf(What) : FKey(); Key.IsValid())
	{
		// The plainer screen's other keys, sent through Slate so that the screen's own handler takes them.
		const TSharedPtr<SAirBattleScreen> Screen = AirScreenUp();
		if (!Screen.IsValid())
		{
			Note = TEXT("the battle's screen is not in the window");
			return;
		}
		FSlateApplication& App = FSlateApplication::Get();
		if (!Screen->HasKeyboardFocus())
		{
			App.SetKeyboardFocus(Screen.ToSharedRef(), EFocusCause::SetDirectly);
		}
		const FModifierKeysState Mods = App.GetModifierKeys();
		App.ProcessKeyDownEvent(FKeyEvent(Key, Mods, 0u, false, 0u, 0u));
		App.ProcessKeyUpEvent(FKeyEvent(Key, Mods, 0u, false, 0u, 0u));
		bAirDid = true;
		AirSettle = 0.8f;
		Note = FString::Printf(TEXT("%d squadrons in hand; the screen says: %s"), static_cast<int32>(S->Hand.size()), UTF8_TO_TCHAR(S->Note.c_str()));
	}
	else
	{
		bMissing = true;
		Note = TEXT("the hook does not press this key of the air battle yet");
	}
}

bool FStepPlayer::AirWaiting() const
{
	const AAirBattle* Battle = AirOpen.Get();
	const FAirBattleState* S = Battle ? Battle->GetState() : nullptr;
	if (!S || AirWait.IsEmpty())
	{
		return false; // (handed back, or nothing asked: nothing left to wait for)
	}
	if (AirWait == TEXT("card"))
	{
		return !S->bCard;
	}
	if (AirWait == TEXT("flyover"))
	{
		return S->bFlying || !S->bFlyTried;
	}
	if (AirWait.EndsWith(TEXT("s")))
	{
		// (real seconds from this step; 1.5.1: not ended while the raid's opening is held behind its black frame, so that
		// a still asked for a second into the flyover is not a black one)
		return !S->bCard && (S->bWarming || S->Curtain > 0.0 || Clock < FCString::Atof(*AirWait.LeftChop(1)));
	}
	return !S->bCard && S->BattleT < FCString::Atod(*AirWait);
}

float FStepPlayer::AirWaitMost() const
{
	// (the row off, or a run that keeps x1 at real time: 15 minutes, as before)
	const AAirBattle* Battle = AirOpen.Get();
	const FAirBattleState* S = Battle ? Battle->GetState() : nullptr;
	return S && S->Clock.RealPace() ? 1800.0f : 900.0f;
}

FString FStepPlayer::AirNow() const
{
	const AAirBattle* Battle = AirOpen.Get();
	const FAirBattleState* S = Battle ? Battle->GetState() : nullptr;
	if (!S)
	{
		return TEXT("the air battle handed back");
	}
	return FString::Printf(TEXT("battle %.0f s, x%g%s%s%s%s"), S->BattleT, S->Clock.Speed, S->bFlying ? TEXT(", the flyover") : TEXT(""),
		S->bClose ? TEXT(", the chase view") : TEXT(""), S->bOver ? TEXT(", over") : TEXT(""), S->bCard ? TEXT(", the after card up") : TEXT(""));
}

void FStepPlayer::ActLand(ACampaignPlayerController& Player, const FStep& Step)
{
	// His keys and clicks on the land battle he fights himself, sent through Slate so the battle screen's own handlers
	// take them (release 1.5's ALL FALL BACK checks, the release lead 23 November 19:11Z).
	bLand = true;
	LandSettle = 0.8f;
	LandOpen = OpenLandBattle(Player);
	LandBefore = LandLook();
	const FString Low = Step.Target.TrimStartAndEnd().ToLower();
	if (!LandBefore.bThere)
	{
		Note = TEXT("no land battle is up");
		return;
	}
	if (Step.Verb == TEXT("land-wait"))
	{
		const bool bReal = Low.EndsWith(TEXT("s")) && Low.LeftChop(1).IsNumeric();
		if (Low == TEXT("card") || Low == TEXT("contact") || Low == TEXT("begun") || Low == TEXT("broken") || Low == TEXT("opening") || (Low.IsNumeric() && FCString::Atod(*Low) >= 0.0) || bReal)
		{
			LandWait = Low;
		}
		else
		{
			bMissing = true;
			Note = TEXT("land-wait takes battle seconds (150), real seconds (20s), begun, contact, opening, broken or card");
		}
		return;
	}
	const TSharedPtr<SLandBattleScreen> Screen = LandScreenUp();
	if (!Screen.IsValid())
	{
		Note = TEXT("the battle's screen is not in the window");
		return;
	}
	if (Step.Verb == TEXT("land-key"))
	{
		LandKey(*Screen, Low);
	}
	else
	{
		LandClick(*Screen, Low);
	}
}

void FStepPlayer::LandKey(SLandBattleScreen& Screen, const FString& Low)
{
	// With the groups on the number keys (release 2, the battle rule `groups`) 1 to 3 no longer set the pace. In a step
	// file they still mean it, x1, x2 and x4, as every file written before the groups does, and still begin a battle whose
	// army is being placed. (A group's own key is "group 1" to "group 9"; over the film the keys set the pace themselves.)
	const double PaceMeant = Low == TEXT("1") ? 1.0 : Low == TEXT("2") ? 2.0 : Low == TEXT("3") ? 4.0 : 0.0;
	ALandBattle* Fought = LandOpen.Get();
	const FLandBattleState* Held = Fought ? Fought->GetState() : nullptr;
	if (PaceMeant > 0.0 && Held && Held->General.bOn && !Held->General.bFilm && !Held->General.bAllBackAsk && !Held->bCard && !Held->NightNow.bNight
		&& FLandLive::RuleNow(TEXT("groups")))
	{
		if (Held->General.Clipboard.Deploying())
		{
			Fought->GeneralDo(TEXT("begin"));
		}
		Screen.Do(FString::Printf(TEXT("speed:%g"), PaceMeant));
		Note = TEXT("the pace set (the number keys hold the groups); ");
		return;
	}
	const FKey Key = LandKeyOf(Low);
	if (!Key.IsValid())
	{
		bMissing = true;
		Note = TEXT("land-key takes L, Esc, H, G, R, F, X, K, T, B, Tab, C, V, W A S D, Q E, the arrows, Space, Enter, 1 to 3 (the pace), slower, faster, any other letter the battle knows, group 1 to group 9");
		return;
	}
	FSlateApplication& App = FSlateApplication::Get();
	if (!Screen.HasKeyboardFocus())
	{
		// (the keys go where the focus is: had it strayed, the screen is given it back, as a click on it would, and the
		// note says so)
		Note = TEXT("the battle screen had not the keyboard's focus: given it; ");
		App.SetKeyboardFocus(Screen.AsShared(), EFocusCause::SetDirectly);
	}
	const FModifierKeysState Mods = App.GetModifierKeys();
	App.ProcessKeyDownEvent(FKeyEvent(Key, Mods, 0u, false, 0u, 0u));
	const bool bView = Key == EKeys::W || Key == EKeys::A || Key == EKeys::S || Key == EKeys::D || Key == EKeys::Q || Key == EKeys::E
		|| Key == EKeys::Up || Key == EKeys::Down || Key == EKeys::Left || Key == EKeys::Right;
	if (bView)
	{
		// (held a second, as a hand holds it, and let up before the picture)
		LandHeld = Key.GetFName();
		LandSettle = 1.2f;
	}
	else
	{
		App.ProcessKeyUpEvent(FKeyEvent(Key, Mods, 0u, false, 0u, 0u));
	}
	if (Key == EKeys::Enter && LandBefore.bCard)
	{
		bLandHandBack = true; // (CONTINUE: the battle is handed back to the map, and the step waits for the table)
		LandSettle = 1.1f;
	}
}

void FStepPlayer::LandClick(SLandBattleScreen& Screen, const FString& Low)
{
	const FVector2D Size = Screen.GetTickSpaceGeometry().GetLocalSize();
	const FVector2D Middle(Size.X * 0.5, Size.Y * 0.5);
	if (Low == TEXT("field"))
	{
		LandMouse(Screen, EKeys::LeftMouseButton, Middle, Middle);
		return;
	}
	if (Low == TEXT("field-right"))
	{
		LandMouse(Screen, EKeys::RightMouseButton, Middle, Middle);
		return;
	}
	if (Low == TEXT("drag"))
	{
		LandMouse(Screen, EKeys::LeftMouseButton, Middle - FVector2D(160.0, 80.0), Middle + FVector2D(160.0, 80.0));
		return;
	}
	if (Low == TEXT("enemy"))
	{
		// (pointed at and not pressed, and held there until the picture: the enemy's card, and what an attack would cost)
		LandPointed = INDEX_NONE;
		bLandPoints = LandPoint(Screen);
		LandSettle = 2.0f;
		if (!bLandPoints)
		{
			bMissing = true;
			Note = TEXT("no enemy unit's name to point at; ");
		}
		return;
	}
	// A button by its words: what it does, in the order it is looked for (ALL FALL BACK is the question's own where it is
	// up, else the bar's).
	TArray<FString> Wanted;
	if (Low == TEXT("all fall back")) { Wanted = { TEXT("general:allback:yes"), TEXT("general:allback") }; }
	else if (Low == TEXT("keep fighting")) { Wanted = { TEXT("general:allback:no") }; }
	else if (Low == TEXT("film")) { Wanted = { TEXT("general:film") }; }
	else if (Low == TEXT("pursue") || Low == TEXT("chase them")) { Wanted = { TEXT("general:pursue") }; }
	else if (Low == TEXT("end the battle") || Low == TEXT("skip to the result")) { Wanted = { TEXT("general:skipchase"), TEXT("general:endbattle") }; }
	else if (Low == TEXT("continue")) { Wanted = { TEXT("continue") }; }
	else if (Low.StartsWith(TEXT("action:"))) { Wanted = { Low.Mid(7).TrimStartAndEnd() }; }
	else
	{
		bMissing = true;
		Note = TEXT("land-click takes field, field-right, drag, enemy, ALL FALL BACK, KEEP FIGHTING, FILM, CHASE THEM, END THE BATTLE, SKIP TO THE RESULT, CONTINUE or action:<what a button does>");
		return;
	}
	for (const FString& Action : Wanted)
	{
		for (int32 K = Screen.Buttons.Num() - 1; K >= 0; --K)
		{
			if (Screen.Buttons[K].Action == Action)
			{
				const FSlateRect& Rect = Screen.Buttons[K].Rect;
				const FVector2D Center((Rect.Left + Rect.Right) * 0.5, (Rect.Top + Rect.Bottom) * 0.5);
				if (Action == TEXT("continue"))
				{
					bLandHandBack = true;
					LandSettle = 1.1f;
				}
				Note = FString::Printf(TEXT("clicked %s; "), *Action);
				LandMouse(Screen, EKeys::LeftMouseButton, Center, Center);
				return;
			}
		}
	}
	Note = TEXT("no button on the battle screen does that; ");
}

bool FStepPlayer::LandPoint(SLandBattleScreen& Screen)
{
	const ALandBattle* Battle = LandOpen.Get();
	const FLandBattleState* S = Battle ? Battle->GetState() : nullptr;
	if (!S)
	{
		return false;
	}
	// The enemy unit whose name stands nearest the middle, where the pointer finds that name and no button or other name
	// over it; the one pointed at already, as long as it can be had.
	const FGeometry Geometry = Screen.GetTickSpaceGeometry();
	const FVector2D Middle = Geometry.GetLocalSize() * 0.5;
	double Nearest = TNumericLimits<double>::Max();
	FVector2D Spot = Middle;
	int32 Foe = INDEX_NONE;
	for (const SLandBattleScreen::FTagBox& Box : Screen.TagBoxes)
	{
		const LandCommand::Tag* Tag = S->General.Clipboard.TagOf(Box.Block);
		const FVector2D Center((Box.Rect.Left + Box.Rect.Right) * 0.5, (Box.Rect.Top + Box.Rect.Bottom) * 0.5);
		if (!Tag || Tag->bMine || Screen.ButtonAt(Center) || Screen.TagUnder(Center) != Box.Block)
		{
			continue;
		}
		const double Far = Box.Block == LandPointed ? -1.0 : FVector2D::Distance(Center, Middle);
		if (Far < Nearest)
		{
			Nearest = Far;
			Spot = Center;
			Foe = Box.Block;
		}
	}
	LandPointed = Foe;
	if (Foe == INDEX_NONE)
	{
		return false;
	}
	const FVector2D Point = Geometry.LocalToAbsolute(Spot);
	SWidget& Widget = Screen; // (its own handler: Slate gives a move to whatever window lies under the point on the Mac)
	Widget.OnMouseMove(Geometry, FPointerEvent(0u, 0u, Point, Point, TSet<FKey>(), EKeys::Invalid, 0.0f, FSlateApplication::Get().GetModifierKeys()));
	return true;
}

void FStepPlayer::LandMouse(SLandBattleScreen& Screen, const FKey& Button, const FVector2D& FromLocal, const FVector2D& ToLocal)
{
	FSlateApplication& App = FSlateApplication::Get();
	const FGeometry Geometry = Screen.GetTickSpaceGeometry();
	const FVector2D From = Geometry.LocalToAbsolute(FromLocal), To = Geometry.LocalToAbsolute(ToLocal);
	// Slate finds what lies under a point on the Mac's screen; a picture run's 1600 by 1000 window can hang off a smaller
	// screen, and a point there reaches nothing (the press steps' note of 18 November). There the screen's own handlers are
	// given the same events directly, and the note says so.
	const TSharedPtr<SWindow> Window = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
	auto Reaches = [&](const FVector2D& Point)
	{
		if (!Window.IsValid())
		{
			return false;
		}
		const TArray<TSharedRef<SWindow>> Windows = { Window.ToSharedRef() };
		const FWidgetPath Under = App.LocateWindowUnderMouse(Point, Windows, false, 0);
		for (int32 Index = 0; Under.IsValid() && Index < Under.Widgets.Num(); ++Index)
		{
			if (&Under.Widgets[Index].Widget.Get() == static_cast<SWidget*>(&Screen))
			{
				return true;
			}
		}
		return false;
	};
	const bool bRouted = Reaches(From) && Reaches(To);
	const FModifierKeysState Mods = App.GetModifierKeys();
	TSet<FKey> Down;
	Down.Add(Button);
	TArray<FPointerEvent> Events;
	Events.Add(FPointerEvent(0u, 0u, From, From, TSet<FKey>(), EKeys::Invalid, 0.0f, Mods)); // over the point
	Events.Add(FPointerEvent(0u, 0u, From, From, Down, Button, 0.0f, Mods)); // pressed
	FVector2D Last = From;
	const int32 Moves = FVector2D::Distance(From, To) > 1.0 ? 8 : 0;
	for (int32 K = 1; K <= Moves; ++K)
	{
		const FVector2D Spot = From + (To - From) * (static_cast<double>(K) / Moves);
		Events.Add(FPointerEvent(0u, 0u, Spot, Last, Down, EKeys::Invalid, 0.0f, Mods)); // dragged
		Last = Spot;
	}
	Events.Add(FPointerEvent(0u, 0u, To, Last, TSet<FKey>(), Button, 0.0f, Mods)); // let up
	SWidget& Widget = Screen;
	for (int32 K = 0; K < Events.Num(); ++K)
	{
		const FPointerEvent& Each = Events[K];
		const bool bDown = K == 1, bUp = K == Events.Num() - 1;
		if (bRouted)
		{
			if (bDown) { App.ProcessMouseButtonDownEvent(nullptr, Each); }
			else if (bUp) { App.ProcessMouseButtonUpEvent(Each); }
			else { App.ProcessMouseMoveEvent(Each); }
		}
		else
		{
			if (bDown) { Widget.OnMouseButtonDown(Geometry, Each); }
			else if (bUp) { Widget.OnMouseButtonUp(Geometry, Each); }
			else { Widget.OnMouseMove(Geometry, Each); }
		}
	}
	if (!bRouted)
	{
		Note += TEXT("Slate found no window at that point (the window hangs off the screen?): the screen's own handlers were given the events; ");
	}
}

FStepPlayer::FLandSeen FStepPlayer::LandLook() const
{
	FLandSeen Seen;
	const ALandBattle* Battle = LandOpen.Get();
	const FLandBattleState* S = Battle ? Battle->GetState() : nullptr;
	if (!S)
	{
		return Seen;
	}
	Seen.bThere = true;
	Seen.bAsk = S->General.bAllBackAsk;
	Seen.bBack = S->General.bAllBack;
	Seen.bFilm = S->General.bFilm;
	Seen.bCard = S->bCard;
	Seen.bNight = S->NightNow.bNight;
	Seen.bSetup = S->General.Clipboard.Deploying();
	Seen.Battle = S->Battle;
	Seen.Speed = S->Speed;
	Seen.Ping = S->General.PingAt;
	const std::vector<int> Chosen = S->General.Clipboard.Chosen();
	Seen.Hand = static_cast<int32>(Chosen.size());
	for (const int Id : Chosen)
	{
		Seen.Held += FString::Printf(TEXT("%d,"), Id);
	}
	Seen.Eye[0] = S->Pose.Eye.X; Seen.Eye[1] = S->Pose.Eye.Y; Seen.Eye[2] = S->Pose.Eye.Z;
	Seen.LookAt[0] = S->Pose.Look.X; Seen.LookAt[1] = S->Pose.Look.Y; Seen.LookAt[2] = S->Pose.Look.Z;
	Seen.Armed = UTF8_TO_TCHAR(S->General.Armed.c_str());
	Seen.Said = UTF8_TO_TCHAR(S->Note.c_str());
	if (const LandCommand::Tag* Foe = bLandPoints ? S->General.Clipboard.TagOf(LandPointed) : nullptr)
	{
		// (release 2, `odds`: what his screen says an attack on it would cost)
		const LandOdds::Read* Odds = S->General.Odds.Now();
		Seen.bOdds = Odds != nullptr;
		Seen.Pointed = UTF8_TO_TCHAR(Foe->Name.c_str());
		if (Odds)
		{
			Seen.Pointed += FString::Printf(TEXT(", ATTACK: %s (%s %s)"), UTF8_TO_TCHAR(LandOdds::Head(*Odds)), UTF8_TO_TCHAR(LandOdds::Trade(*Odds).c_str()), UTF8_TO_TCHAR(LandOdds::Others(*Odds).c_str()));
		}
	}
	return Seen;
}

bool FStepPlayer::LandWaiting() const
{
	const ALandBattle* Battle = LandOpen.Get();
	const FLandBattleState* S = Battle ? Battle->GetState() : nullptr;
	if (!S || LandWait.IsEmpty())
	{
		return false; // (handed back, or nothing asked: nothing left to wait for)
	}
	if (S->bOpening)
	{
		return true; // (tc.Speed.BattleCard: the field still behind the opening's title card)
	}
	if (LandWait == TEXT("card"))
	{
		return !S->bCard;
	}
	if (LandWait == TEXT("begun"))
	{
		return !S->bCard && (S->NightNow.bNight || S->General.Clipboard.Deploying());
	}
	if (LandWait == TEXT("contact"))
	{
		return !S->bCard && S->Rec.Contact < 0.0;
	}
	if (LandWait == TEXT("broken"))
	{
		// (release 2, `pursue`: an army has broken, as his screen shows it; where he won, the question PURSUE or END is up
		// and takes a press, which it does not in its first half second)
		const bool bShown = S->Rec.After != 0 && S->Battle >= S->Rec.AfterAt - 1e-6;
		return !S->bCard && !(S->AfterUp > 0.5 || (bShown && S->Rec.After == 2));
	}
	if (LandWait == TEXT("opening"))
	{
		// (release 2, `opening`: his chief of staff's sign is up; it comes when he has thought one through, so at no set time.
		// Once an army has broken there is none to come)
		return !S->bCard && S->Rec.After == 0 && !(Battle->OpeningsShown() && S->Opening.Up(S->Battle));
	}
	if (LandWait.EndsWith(TEXT("s")))
	{
		return !S->bCard && Clock < FCString::Atof(*LandWait.LeftChop(1)); // (real seconds from this step)
	}
	return !S->bCard && S->Battle < FCString::Atod(*LandWait);
}

FString FStepPlayer::LandNow(const FLandSeen& Now) const
{
	if (!Now.bThere)
	{
		return TEXT("the land battle handed back");
	}
	const FLandSeen& Was = LandBefore;
	TArray<FString> Bits;
	Bits.Add(Now.bNight ? FString(TEXT("the night before")) : Now.bSetup ? FString(TEXT("placing (not begun)")) : FString::Printf(TEXT("battle %.0f s"), Now.Battle));
	Bits.Add(Now.Speed <= 0.0 ? FString(TEXT("paused")) : FString::Printf(TEXT("x%g"), Now.Speed));
	Bits.Add(Now.bAsk ? TEXT("QUESTION UP") : TEXT("no question"));
	if (Now.bBack) { Bits.Add(TEXT("FALLING BACK")); }
	if (Now.bFilm) { Bits.Add(TEXT("the film")); }
	if (Now.bCard) { Bits.Add(TEXT("the after card up")); }
	// What the step changed.
	if (Was.bThere)
	{
		if (Now.bAsk != Was.bAsk) { Bits.Add(Now.bAsk ? TEXT("the question came up") : TEXT("the question closed")); }
		if (Now.bBack != Was.bBack) { Bits.Add(TEXT("ALL FALL BACK given")); }
		if (Now.Ping != Was.Ping) { Bits.Add(TEXT("AN ORDER WENT")); }
		if (Now.Hand != Was.Hand) { Bits.Add(FString::Printf(TEXT("hand %d -> %d"), Was.Hand, Now.Hand)); }
		else if (Now.Held != Was.Held) { Bits.Add(TEXT("another unit in hand")); }
		if (Now.Armed != Was.Armed) { Bits.Add(FString::Printf(TEXT("armed '%s' -> '%s'"), *Was.Armed, *Now.Armed)); }
		const double Moved = FMath::Sqrt(FMath::Square(Now.Eye[0] - Was.Eye[0]) + FMath::Square(Now.Eye[1] - Was.Eye[1]) + FMath::Square(Now.Eye[2] - Was.Eye[2]))
			+ FMath::Sqrt(FMath::Square(Now.LookAt[0] - Was.LookAt[0]) + FMath::Square(Now.LookAt[1] - Was.LookAt[1]) + FMath::Square(Now.LookAt[2] - Was.LookAt[2]));
		if (Moved > 0.5) { Bits.Add(FString::Printf(TEXT("view moved %.0f"), Moved)); }
		if (Now.Speed != Was.Speed) { Bits.Add(FString::Printf(TEXT("pace x%g -> x%g"), Was.Speed, Now.Speed)); }
		if (Now.bFilm != Was.bFilm) { Bits.Add(Now.bFilm ? TEXT("the film took the camera") : TEXT("the film gave the camera back")); }
		if (Now.bNight != Was.bNight || Now.bSetup != Was.bSetup) { Bits.Add(TEXT("the battle began")); }
		if (Now.bCard != Was.bCard) { Bits.Add(TEXT("the after card came")); }
	}
	if (!Now.Pointed.IsEmpty()) { Bits.Add(TEXT("pointing at ") + Now.Pointed); }
	if (!Now.Said.IsEmpty()) { Bits.Add(TEXT("note: ") + Now.Said); }
	return FString::Join(Bits, TEXT("; "));
}

bool FStepPlayer::SpotOf(ACampaignPlayerController& Player, int32 Region, FVector2D& OutSpot) const
{
	const ACampaignMapActor* Map = Player.GetMap();
	if (!Map || !Map->GetData().Regions.IsValidIndex(Region))
	{
		return false;
	}
	// (the province's middle, where point-at's slip stands)
	const FVector2D Middle = Map->GetData().Regions[Region].Centroid;
	return Player.ProjectWorldLocationToScreen(Map->MapToWorld(Middle.X, Middle.Y), OutSpot);
}

void FStepPlayer::ActFingers(ACampaignPlayerController& Player, const FStep& Step, int32 Region)
{
	// (Release 2, tc.Map.Trackpad.) The hand on the map, through the controller's own doors: the wheel's WheelAt, the
	// trackpad's TakeTrackpad (which Slate's input pre-processor calls with each gesture of the real fingers), the left
	// button's double click. (Slate's own pre-processor and its look at what lies under the real pointer are not played
	// here: the step's pointer is not the real one.)
	bFingers = true;
	ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(Player.GetPawn());
	if (!Eye || !Player.GetMap())
	{
		bMissing = true;
		Note = TEXT("no table to move");
		return;
	}
	bLook = true; // (the picture waits, as look-at's does, for the eye to settle and the fine ground it comes down to)
	EyeFocusBefore = Eye->GetFocus();
	EyeZoomBefore = Eye->GetZoom();
	EyeYawBefore = Eye->GetYaw();
	EyeTiltBefore = Eye->GetTilt();
	FingersOffBefore = -1.0;
	int32 Wide = 0, High = 0;
	Player.GetViewportSize(Wide, High);
	const FVector2D Middle(Wide * 0.5, High * 0.5);
	const FVector2D Spot = bPointerSpot ? PointerSpot : Middle;
	TArray<FString> Words;
	Step.Target.ToLower().ParseIntoArray(Words, TEXT(" "), true);
	if (Step.Verb == TEXT("wheel"))
	{
		// "in 3" (toward the table), "out 2"
		const bool bOut = Words.Num() > 0 && Words[0] == TEXT("out");
		const bool bWord = Words.Num() > 0 && (bOut || Words[0] == TEXT("in"));
		const int32 Notches = Words.IsValidIndex(bWord ? 1 : 0) ? FMath::Abs(FCString::Atoi(*Words[bWord ? 1 : 0])) : 0;
		if (Notches <= 0)
		{
			bMissing = true;
			Note = TEXT("no notches: \"in 3\" or \"out 2\"");
			return;
		}
		// (the place pointed at should stand under the pointer still, once the eye has settled; its slip shows where)
		FingersRegion = bPointerSpot ? PointerRegion : INDEX_NONE;
		FingersSpot = Spot;
		FVector2D Was;
		if (FingersRegion != INDEX_NONE && SpotOf(Player, FingersRegion, Was))
		{
			FingersOffBefore = FVector2D::Distance(Was, Spot);
			Player.StageHover(FingersRegion);
			bStaged = true;
		}
		for (int32 Each = 0; Each < Notches; ++Each)
		{
			Player.WheelAt(bOut ? 1.0f : -1.0f, &Spot);
		}
		Note = FString::Printf(TEXT("%d notches %s at %.0f, %.0f"), Notches, bOut ? TEXT("out") : TEXT("in"), Spot.X, Spot.Y);
	}
	else if (Step.Verb == TEXT("gesture"))
	{
		// "slide DX DY", "alt-slide DX DY" (points, the way the fingers go), "pinch AMOUNT" (+ apart), "twist DEGREES"
		const FString What = Words.Num() > 0 ? Words[0] : FString();
		auto Number = [&Words](int32 Index) { return Words.IsValidIndex(Index) ? FCString::Atod(*Words[Index]) : 0.0; };
		ETableFingers Kind = ETableFingers::Slide;
		FVector2D Delta = FVector2D::ZeroVector;
		const bool bAlt = What == TEXT("alt-slide");
		if (What == TEXT("slide") || bAlt)
		{
			Delta = FVector2D(Number(1), Number(2));
		}
		else if (What == TEXT("pinch") || What == TEXT("twist"))
		{
			Kind = What == TEXT("pinch") ? ETableFingers::Pinch : ETableFingers::Twist;
			Delta = FVector2D(Number(1), Number(1)); // (as the Mac gives them: the amount in both)
		}
		else
		{
			bMissing = true;
			Note = TEXT("no such gesture: slide DX DY, alt-slide DX DY, pinch AMOUNT or twist DEGREES");
			return;
		}
		if (Delta.IsZero())
		{
			bMissing = true;
			Note = TEXT("the gesture moves nothing: give its amount");
			return;
		}
		// (in twelve small events, as the Mac sends a gesture, each with its share)
		const int32 Parts = 12;
		int32 Taken = 0;
		for (int32 Each = 0; Each < Parts; ++Each)
		{
			Taken += Player.TakeTrackpad(Kind, Delta / static_cast<double>(Parts), bAlt, &Spot) ? 1 : 0;
		}
		Note = Taken == Parts ? FString::Printf(TEXT("%s taken by the table at %.0f, %.0f"), *What, Spot.X, Spot.Y)
			: Taken == 0 ? FString(TEXT("not taken by the table (tc.Map.Trackpad off, OPTIONS' slide set to ZOOMS, or the eye held by a card or a screen): on the Mac the wheel made of it would go on"))
			: FString::Printf(TEXT("%d of its %d events taken"), Taken, Parts);
	}
	else
	{
		// "double-click PLACE": both clicks on the place's middle as it stands on the screen now
		FVector2D Clicked; // (not "At": the step's number is At)
		if (!SpotOf(Player, Region, Clicked) || Clicked.X < 0.0 || Clicked.Y < 0.0 || Clicked.X >= Wide || Clicked.Y >= High)
		{
			bMissing = true;
			Note = TEXT("the place lies off the screen: nothing to double-click");
			return;
		}
		FingersRegion = Region;
		FingersSpot = Middle; // (glided to, the place comes to the middle of the screen)
		FingersOffBefore = FVector2D::Distance(Clicked, Middle);
		FString Why;
		Note = Player.DoubleClickAt(Clicked, Why) ? FString::Printf(TEXT("double-clicked at %.0f, %.0f"), Clicked.X, Clicked.Y) : TEXT("no glide: ") + Why;
	}
}

FString FStepPlayer::FingersNow(ACampaignPlayerController& Player, const FStep& Step)
{
	const ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(Player.GetPawn());
	if (!Eye)
	{
		bFingersDid = bFingersStayed = false;
		return TEXT("no eye");
	}
	const FVector Focus = Eye->GetFocus();
	const double Moved = FVector2D(Focus.X - EyeFocusBefore.X, Focus.Y - EyeFocusBefore.Y).Size();
	bFingersDid = Moved > 1.0 || FMath::Abs(Eye->GetZoom() - EyeZoomBefore) > 0.001f || FMath::Abs(Eye->GetYaw() - EyeYawBefore) > 0.05f
		|| FMath::Abs(Eye->GetTilt() - EyeTiltBefore) > 0.05f;
	FString Says = FString::Printf(TEXT("the eye moved %.0f on the table, zoom %.3f to %.3f, heading %.1f to %.1f, tilt %.1f to %.1f"),
		Moved, EyeZoomBefore, Eye->GetZoom(), EyeYawBefore, Eye->GetYaw(), EyeTiltBefore, Eye->GetTilt());
	bFingersStayed = false;
	const ACampaignMapActor* Map = Player.GetMap();
	FVector2D Now;
	if (FingersRegion != INDEX_NONE && Map && Map->GetData().Regions.IsValidIndex(FingersRegion) && SpotOf(Player, FingersRegion, Now))
	{
		// (within 6 points: 12 of the viewport's pixels on Brian's Mac)
		float Fine = 1.0f;
		const TSharedPtr<SWindow> Window = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
		if (Window.IsValid())
		{
			Fine = FMath::Max(Window->GetDPIScaleFactor(), 1.0f);
		}
		const double Off = FVector2D::Distance(Now, FingersSpot);
		bFingersStayed = Off <= 6.0 * Fine;
		Says += FString::Printf(TEXT("; %s lies %.0f px from %s (%.0f before)"), *Map->GetData().Regions[FingersRegion].Name, Off,
			Step.Verb == TEXT("double-click") ? TEXT("the screen's middle") : TEXT("the pointer"), FingersOffBefore);
	}
	return Says;
}

void FStepPlayer::Log(ACampaignPlayerController& Player, const FStep& Step)
{
	const FSeen After = Look(Player, TargetRegion);
	if (bFingers)
	{
		// (release 2, tc.Map.Trackpad: a step of the hand's moves the eye, which the table's reading does not see)
		const FString Eye = FingersNow(Player, Step);
		Note = Note.IsEmpty() ? Eye : Note + TEXT("; ") + Eye;
	}
	// (an air step is judged on the battle it was given to, which the table's reading does not see)
	const bool bChanged = bAirDid || bLandDid || bFingersDid || bOptionDid || After.Bare != Before.Bare || After.Open != Before.Open || After.Hand != Before.Hand;
	// (the pointer's slip counts as an answer only for a step that points: for a click it only names what is under the pointer)
	const bool bPointing = Step.Verb == TEXT("point-at");
	FString Words = After.Words;
	if (bPointing)
	{
		Words = Player.GetHoverTip().ToString();
	}
	// (a sentence put on the paper line during the step is an answer, though it be the sentence that already stood there)
	const bool bSpoke = After.Notices != Before.Notices;
	const bool bSaid = bSaidWhy || bSpoke || (bPointing ? !Words.IsEmpty() : (!After.Words.IsEmpty() && After.Words != Before.Words));
	const FString Verdict = bError ? TEXT("ERROR") : bMissing ? TEXT("MISSING") : bMute ? TEXT("MUTE") : bChanged ? TEXT("DID") : bSaid ? TEXT("SAID WHY") : TEXT("DEAD");
	// What the step expected of the game.
	FString Pass = TEXT("null");
	const FString Expect = Step.Expect;
	if (Expect == TEXT("does")) { Pass = Verdict == TEXT("DID") ? TEXT("true") : TEXT("false"); }
	// ("says-why": nothing in the game changes and words say why. On this table a click on a place also looks at it, so
	// a card of the place may open beside the words: the game itself must be as it was.)
	else if (Expect == TEXT("says-why")) { Pass = (Verdict == TEXT("SAID WHY") || (bSaid && !bError && !bMissing && After.Bare == Before.Bare)) ? TEXT("true") : TEXT("false"); }
	else if (Expect == TEXT("moves")) { Pass = After.Hand != Before.Hand && After.Bare != Before.Bare ? TEXT("true") : TEXT("false"); }
	else if (Expect.StartsWith(TEXT("holder"))) { Pass = After.Holder == Expect.Mid(6).TrimStartAndEnd() ? TEXT("true") : TEXT("false"); }
	else if (Expect.StartsWith(TEXT("says ")))
	{
		// "says WORDS": the words are somewhere in what he is shown (the line under the map, the card or page on top, the slip of a step that points)
		const FString Shown = Plain(Words + TEXT(" ") + After.Words + TEXT(" ") + After.Open);
		TArray<FString> Each;
		Plain(Expect.Mid(5)).ParseIntoArray(Each, TEXT(" "), true);
		bool bAll = Each.Num() > 0;
		for (const FString& Word : Each) { bAll = bAll && Shown.Contains(Word); }
		Pass = bAll ? TEXT("true") : TEXT("false");
	}
	else if (Expect.StartsWith(TEXT("card")))
	{
		const FString Title = Plain(Expect.Mid(4));
		Pass = !After.Open.IsEmpty() && (Title.IsEmpty() || Plain(After.Open).Contains(Title)) ? TEXT("true") : TEXT("false");
	}
	// ("frames-under SECONDS": no frame of the step lasted longer than that, by the same clock as fps_low: the month-end bar, 0.25 s.
	// On a step that ends the month the game must also have changed, as "does" asked where this word took its place: an
	// end-month that played nothing has no long frame either.)
	else if (Expect.StartsWith(TEXT("frames-under")))
	{
		float Worst = 0.0f;
		for (const float Each : Frames)
		{
			Worst = FMath::Max(Worst, Each);
		}
		for (const float Each : EngineFrames)
		{
			Worst = FMath::Max(Worst, Each); // (the worse of the two clocks: see EngineFrames)
		}
		Pass = (Worst <= FCString::Atof(*Expect.Mid(12).TrimStartAndEnd()) && (!bMonth || After.Bare != Before.Bare)) ? TEXT("true") : TEXT("false");
	}
	// (a land step's expect words are read on the field it was played on: nothing, asks, closed, falls-back, view, paused,
	// running, order, odds, card)
	if (bLand && !LandPass.IsEmpty())
	{
		Pass = LandPass;
	}
	// (release 2, tc.Map.Trackpad: "view", the eye moved; "stays", and the place pointed at is still under the pointer)
	if (bFingers && (Expect == TEXT("view") || Expect == TEXT("stays")))
	{
		Pass = bFingersDid && (Expect == TEXT("view") || bFingersStayed) ? TEXT("true") : TEXT("false");
	}
	++Logged;
	const FString Picture = FString::Printf(TEXT("step-%03d.png"), Logged);
	// How smooth it was: the frames' lengths in order of size give the lowest and the middle frame rate.
	TArray<float> Sorted = Frames;
	Sorted.Sort();
	const float Longest = Sorted.Num() > 0 ? Sorted.Last() : 0.0f, Middle = Sorted.Num() > 0 ? Sorted[Sorted.Num() / 2] : 0.0f;
	// (engine_low: the same lowest frame rate on the engine's own frame lengths; fps_low keeps the tick-to-tick clock it
	// always had, so earlier runs compare like with like. A bar is read on the worse of the two.)
	float EngineLongest = 0.0f;
	for (const float Each : EngineFrames)
	{
		EngineLongest = FMath::Max(EngineLongest, Each);
	}
	const int32 FrameCount = FMath::Max(Frames.Num(), 1);
	FString Came;
	for (const FString& Each : Screens)
	{
		Came += (Came.IsEmpty() ? TEXT("") : TEXT(",")) + Quote(Each);
	}
	const FString Smooth = FString::Printf(TEXT("\"act_ms\":%.0f,\"first_ms\":%s,\"settled_ms\":%s,\"wait_ms\":%.0f,\"fps_low\":%.1f,\"fps_mid\":%.1f,\"engine_low\":%.1f,\"game_ms\":%.1f,\"draw_ms\":%.1f,\"chip_ms\":%.1f,\"on_screen\":%s,\"screens\":[%s]"),
		ActMs, FirstMs < 0.0 ? TEXT("null") : *FString::Printf(TEXT("%.0f"), FirstMs), LastMs < 0.0 ? TEXT("null") : *FString::Printf(TEXT("%.0f"), LastMs), SinceAct * 1000.0,
		Longest > 0.0f ? 1.0f / Longest : 0.0f, Middle > 0.0f ? 1.0f / Middle : 0.0f, EngineLongest > 0.0f ? 1.0f / EngineLongest : 0.0f, GameMs / FrameCount, DrawMs / FrameCount, ChipMs / FrameCount, OnScreen < 0 ? TEXT("null") : OnScreen > 0 ? TEXT("true") : TEXT("false"), *Came);
	const FString Line = FString::Printf(TEXT("{\"n\":%d,\"line\":%d,\"verb\":%s,\"target\":%s,\"expect\":%s,\"hand\":%s,\"open\":%s,\"words\":%s,\"before\":%s,\"after\":%s,\"verdict\":%s,\"said\":%s,\"pass\":%s,\"note\":%s,%s,\"picture\":%s}\n"),
		Logged, Step.Line, *Quote(Step.bSweep ? FString(TEXT("press-each: press")) : Step.Verb), *Quote(Step.Target), *Quote(Step.Expect), *Quote(After.Hand), *Quote(After.Open), *Quote(Words),
		Before.Digest.IsEmpty() ? TEXT("null") : *Before.Digest, After.Digest.IsEmpty() ? TEXT("null") : *After.Digest, *Quote(Verdict), bSaid ? TEXT("true") : TEXT("false"), *Pass, *Quote(Note), *Smooth, *Quote(Picture));
	FFileHelper::SaveStringToFile(Line, *FPaths::Combine(Folder, TEXT("steps.jsonl")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
	FScreenshotRequest::RequestScreenshot(FPaths::Combine(Folder, Picture), true, false);
	if (FilmCritic::On()) { FilmCritic::Still(FPaths::GetBaseFilename(Picture)); } // film critic: the step's picture and its camera
	UE_LOG(LogTheater, Display, TEXT("Steps: %d (line %d) %s %s: %s%s"), Logged, Step.Line, *Step.Verb, *Step.Target, *Verdict, Pass == TEXT("false") ? TEXT("  ** NOT AS EXPECTED **") : TEXT(""));
	// A press of a sweep that did anything: the game is put back as it stood, and the card or the army with it.
	if (Step.bSweep && bChanged)
	{
		bSweepDirty = true;
	}
}

bool FStepPlayer::Tick(ACampaignPlayerController& Player, float DeltaSeconds)
{
	if (!Steps.IsValidIndex(At))
	{
		return false;
	}
	Clock += DeltaSeconds;
	if (bLandPoints)
	{
		// (land-click enemy: held on that unit's name as it moves, and against the Mac's own pointer, till a step that is not a wait)
		if (const TSharedPtr<SLandBattleScreen> Pointing = LandScreenUp())
		{
			LandPoint(*Pointing);
		}
	}
	const FStep Step = Steps[At]; // (a copy: a sweep adds its presses to the list)
	if (Phase == 0)
	{
		// Wait for the table to be still: a month's replay, a newsreel. (An air step is played in the raid, which keeps
		// the table busy until it is handed back: it does not wait.)
		const bool bAirStep = Step.Verb.StartsWith(TEXT("air-")) || Step.Verb.StartsWith(TEXT("land-")); // (a land step too, in the battle he fights)
		// (speed, tc.Speed.SkyAside: and for a changed sky that is still being worked out on another thread, a war's first among them)
		const bool bSkyDue = Player.GetMap() && Player.GetMap()->IsSkyComing();
		if (Clock < 0.25f || (!bAirStep && (Player.IsBusyForSteps() || bSkyDue) && Clock < 45.0f))
		{
			return true;
		}
		if (Step.bSweep && bSweepDirty && !SweepSave.IsEmpty())
		{
			// (the last press changed the game: back to where the sweep began, and its card open again)
			bSweepDirty = false;
			Player.RestoreCampaign(SweepSave);
			Steps.Insert(SweepContext, At);
			Clock = 0.0f;
			return true;
		}
		// The game as it stands before the step, with the holder of the province the step names where its name can be
		// found beforehand. (An order is carried out the moment it is given: a reading taken after it is not "before".)
		int32 Named = INDEX_NONE;
		if (FCampaignSession* Session = Player.GetSession())
		{
			FString Name = Step.Target;
			for (const TCHAR* Lead : { TEXT("airfield "), TEXT("gate ") })
			{
				if (Name.StartsWith(Lead)) { Name = Name.Mid(FCString::Strlen(Lead)); }
			}
			for (const TCHAR* Tail : { TEXT(" near"), TEXT(" middle"), TEXT(" far") })
			{
				if (Name.EndsWith(Tail)) { Name = Name.LeftChop(FCString::Strlen(Tail)); }
			}
			int32 Region = INDEX_NONE, Sea = INDEX_NONE, Corps = INDEX_NONE, CorpsRegion = INDEX_NONE, Fleet = INDEX_NONE, Group = INDEX_NONE;
			const bool bOfUnit = Step.Verb == TEXT("select-unit") || Step.Verb == TEXT("order-unit") || Step.Verb == TEXT("also-select-unit"); // (release 2, tc.UI.GroupOrder)
			bFound = false;
			if (!Name.IsEmpty() && !Step.bReplay && !bAirStep && Step.Verb != TEXT("press") && Step.Verb != TEXT("key") && Step.Verb != TEXT("load") && Step.Verb != TEXT("start") && Step.Verb != TEXT("ask-war")
				&& Step.Verb != TEXT("wheel") && Step.Verb != TEXT("gesture") // (release 2, tc.Map.Trackpad: notches and fingers, no place)
				&& Session->StepFind(Name, Region, Sea, Corps, CorpsRegion, Fleet, Group))
			{
				Named = bOfUnit ? CorpsRegion : Region;
				bFound = true;
				FoundName = Name;
				FoundRegion = Region;
				FoundSea = Sea;
				FoundCorps = Corps;
				FoundCorpsRegion = CorpsRegion;
				FoundFleet = Fleet;
				FoundGroup = Group;
			}
		}
		Before = Look(Player, Named);
		ShownBefore = ShownLast = Before.Open + TEXT("|") + Before.Words + TEXT("|") + Before.Hand;
		// (That reading asked the rules several questions, and its frame is a long one. It is let go by before the
		// press, so that what is timed after the press is the game's own work and not the hook's.)
		Phase = 3;
		Clock = 0.0f;
		LookFrames = 0;
		return true;
	}
	if (Phase == 3)
	{
		if (++LookFrames < 3 || Clock < 0.12f)
		{
			return true;
		}
		const double Began = FPlatformTime::Seconds();
		Act(Player, Step);
		ActMs = (FPlatformTime::Seconds() - Began) * 1000.0;
		if (FilmCritic::On()) { FilmCritic::StepActed(Logged + 1, Step.Verb, Step.bReplay); } // film critic: a film strip after the act (-FilmCriticStrip)
		// (Time is read off the clock from here: the engine caps the length it reports for a frame at 0.4 s. The first
		// frame counted runs from the press itself, so the press's own work is in it.)
		ActBegan = Began;
		LastTickAt = Began;
		FirstMs = LastMs = -1.0;
		SinceAct = 0.0;
		Frames.Reset();
		EngineFrames.Reset();
		Screens.Reset();
		GameMs = DrawMs = ChipMs = 0.0;
		Phase = 1;
		Clock = 0.0f;
		return true;
	}
	if (Phase == 1)
	{
		// How smooth it is while it happens: every frame's length, and when what he is shown first changed and last changed.
		{
			const double NowAt = FPlatformTime::Seconds();
			Frames.Add(static_cast<float>(NowAt - LastTickAt));
			EngineFrames.Add(static_cast<float>(FApp::GetDeltaTime())); // (the engine's length of the frame just ended)
			LastTickAt = NowAt;
			SinceAct = NowAt - ActBegan;
		}
		GameMs += FPlatformTime::ToMilliseconds(GGameThreadTime);
		DrawMs += FPlatformTime::ToMilliseconds(GRenderThreadTime);
		ChipMs += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
		{
			FString Open, Words, Hand;
			Player.DescribeScreen(Open, Words, Hand);
			const FString Shown = Open + TEXT("|") + Words + TEXT("|") + Hand;
			if (Shown != ShownLast)
			{
				LastMs = SinceAct * 1000.0; // (from the press, by the clock)
				if (FirstMs < 0.0 && Shown != ShownBefore)
				{
					FirstMs = LastMs;
				}
				ShownLast = Shown;
			}
			if (bMonth)
			{
				const FString State = Player.StepState();
				if (!State.IsEmpty() && (Screens.Num() == 0 || !Screens.Last().StartsWith(State + TEXT(" @"))))
				{
					Screens.Add(FString::Printf(TEXT("%s @ %.1f s"), *State, SinceAct));
				}
			}
		}
		if (bPan)
		{
			// Ten seconds of pan and zoom: across the table and back, in and out.
			if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(Player.GetPawn()))
			{
				Eye->Pan(FVector2D(FMath::Sin(Clock * 0.63f), 0.5f * FMath::Cos(Clock * 0.41f)), DeltaSeconds);
				if (FMath::FloorToInt32(Clock / 1.25f) != FMath::FloorToInt32((Clock - DeltaSeconds) / 1.25f))
				{
					Eye->ZoomBy(FMath::FloorToInt32(Clock / 1.25f) % 2 == 0 ? 1.0f : -1.0f);
				}
			}
			if (Clock < 10.0f)
			{
				return true;
			}
		}
		if (bLook && Clock < 15.0f)
		{
			// (the place's fine ground is waited for, and a moment more for its towns and trees)
			const ACampaignMapActor* Table = Player.GetMap();
			if (Clock < 2.0f || (Table && Table->AreFineSheetsComing()))
			{
				LookSettled = Clock;
				return true;
			}
			if (Clock < LookSettled + 1.5f)
			{
				return true;
			}
		}
		// Let it happen: a march is flown across the table, a month is played through, a card opens. (An air step: the
		// battle's own clock is waited on, and the table only once the battle is handed back.)
		const float Settle = bMonth ? 2.5f : bAir ? AirSettle : bLand ? LandSettle : 1.1f;
		const bool bBusy = Player.IsBusyForSteps() && (!bAir || bAirHandBack) && (!bLand || bLandHandBack);
		// (release 2, tc.UI.BattlePortraits: a foot soldier's card waits for the battle's man, read aside, to stand in it)
		const bool bMenComing = !bAir && !bLand && Player.GetMap() && Player.GetMap()->AreBattlePortraitsComing();
		// (speed, tc.Speed.SkyAside: a changed sky is worked out on another thread and laid a few frames after the month
		// or the order that changed it; the step waits for it, so that the next step meets the table as it always did)
		const bool bSkyComing = !bAir && !bLand && Player.GetMap() && Player.GetMap()->IsSkyComing();
		if (Clock < Settle || (bBusy && Clock < (bMonth ? 120.0f : bFilm ? 5.5f : 20.0f)) || (bMenComing && Clock < 20.0f) || (bSkyComing && Clock < (bMonth ? 125.0f : 20.0f))
			|| (!AirWait.IsEmpty() && Clock < AirWaitMost() && AirWaiting())
			|| (!LandWait.IsEmpty() && Clock < 900.0f && LandWaiting()))
		{
			// (release 2, tc.UI.WorldMoves) The wait itself is seen once, about half way: step-NNN-waiting.png.
			int32 Moved = 0, Of = 0;
			float Share = 0.0f;
			if (bMonth && !bWaitSeen && Player.GetWorldMoved(Moved, Of, Share) && Share >= 0.5f)
			{
				bWaitSeen = true;
				FScreenshotRequest::RequestScreenshot(FPaths::Combine(Folder, FString::Printf(TEXT("step-%03d-waiting.png"), Logged + 1)), true, false);
			}
			if (bMonth && Clock > 1.0f)
			{
				Player.StepThroughMonth(bMonthWatched); // (the questions and the screens a month's end brings are answered as a player in a hurry would)
			}
			return true;
		}
		if (bAir)
		{
			if (!AirWait.IsEmpty())
			{
				const bool bCame = !AirWaiting() && AirOpen.IsValid();
				bAirDid = bCame;
				Note = bCame ? FString() : AirOpen.IsValid() ? FString(AirWaitMost() > 900.0f ? TEXT("waited 30 minutes: ") : TEXT("waited 15 minutes: ")) : FString(TEXT("the battle ended before it came: "));
			}
			Note = Note.IsEmpty() ? AirNow() : Note + (Note.EndsWith(TEXT(": ")) ? TEXT("") : TEXT("; ")) + AirNow();
		}
		if (bLand)
		{
			if (LandHeld != NAME_None)
			{
				// (the view's key, held through the settle, let up before the picture)
				FSlateApplication::Get().ProcessKeyUpEvent(FKeyEvent(FKey(LandHeld), FSlateApplication::Get().GetModifierKeys(), 0u, false, 0u, 0u));
				LandHeld = NAME_None;
			}
			const FLandSeen Now = LandLook();
			if (!LandWait.IsEmpty())
			{
				const bool bCame = !LandWaiting() && LandOpen.IsValid();
				Note += bCame ? FString() : LandOpen.IsValid() ? FString(TEXT("waited 15 minutes: ")) : FString(TEXT("the battle ended before it came: "));
				bLandDid = bCame;
			}
			else if (Now.bThere && LandBefore.bThere)
			{
				const double Moved = FMath::Abs(Now.Eye[0] - LandBefore.Eye[0]) + FMath::Abs(Now.Eye[1] - LandBefore.Eye[1]) + FMath::Abs(Now.Eye[2] - LandBefore.Eye[2])
					+ FMath::Abs(Now.LookAt[0] - LandBefore.LookAt[0]) + FMath::Abs(Now.LookAt[1] - LandBefore.LookAt[1]) + FMath::Abs(Now.LookAt[2] - LandBefore.LookAt[2]);
				bLandDid = Now.bAsk != LandBefore.bAsk || Now.bBack != LandBefore.bBack || Now.Ping != LandBefore.Ping || Now.Held != LandBefore.Held
					|| Now.Armed != LandBefore.Armed || Now.Speed != LandBefore.Speed || Now.bFilm != LandBefore.bFilm || Now.bCard != LandBefore.bCard
					|| Now.bNight != LandBefore.bNight || Now.bSetup != LandBefore.bSetup || Moved > 0.5 || (bLandPoints && !Now.Pointed.IsEmpty());
				// The step's expect word, read on the field (the table's reading does not see the battle).
				const FString Want = Step.Expect.TrimStartAndEnd().ToLower();
				const bool bQuiet = Now.bAsk == LandBefore.bAsk && Now.bBack == LandBefore.bBack && Now.Ping == LandBefore.Ping && Now.Held == LandBefore.Held
					&& Now.Armed == LandBefore.Armed && Now.bFilm == LandBefore.bFilm;
				// ("nothing": no order, no hand, the question and the fall back as they were, no film, the same pace; the view
				// may drift as it eases, which is not his order)
				if (Want == TEXT("nothing")) { LandPass = bQuiet && Now.Speed == LandBefore.Speed && Now.bCard == LandBefore.bCard ? TEXT("true") : TEXT("false"); }
				else if (Want == TEXT("asks")) { LandPass = Now.bAsk ? TEXT("true") : TEXT("false"); }
				else if (Want == TEXT("closed")) { LandPass = !Now.bAsk && !Now.bBack ? TEXT("true") : TEXT("false"); }
				else if (Want == TEXT("falls-back")) { LandPass = Now.bBack && !Now.bAsk ? TEXT("true") : TEXT("false"); }
				else if (Want == TEXT("view")) { LandPass = Moved > 0.5 && bQuiet ? TEXT("true") : TEXT("false"); }
				else if (Want == TEXT("paused")) { LandPass = Now.Speed <= 0.0 && bQuiet ? TEXT("true") : TEXT("false"); }
				else if (Want == TEXT("running")) { LandPass = Now.Speed > 0.0 && bQuiet ? TEXT("true") : TEXT("false"); }
				else if (Want == TEXT("odds")) { LandPass = Now.bOdds ? TEXT("true") : TEXT("false"); }
				else if (Want == TEXT("order")) { LandPass = Now.Ping != LandBefore.Ping ? TEXT("true") : TEXT("false"); }
			}
			else if (LandBefore.bThere && !Now.bThere)
			{
				bLandDid = true; // (CONTINUE, or Enter on the after card: the battle was handed back to the map)
			}
			if (Step.Expect.TrimStartAndEnd().ToLower() == TEXT("card")) { LandPass = Now.bCard ? TEXT("true") : TEXT("false"); }
			Note += LandNow(Now);
		}
		if (!Step.bReplay)
		{
			Log(Player, Step);
		}
		Phase = 2;
		Clock = 0.0f;
		return true;
	}
	// A moment for the picture to be written, and on.
	if (Clock < (Step.bReplay ? 0.05f : 0.45f))
	{
		return true;
	}
	++At;
	Phase = 0;
	Clock = 0.0f;
	if (!Steps.IsValidIndex(At))
	{
		UE_LOG(LogTheater, Display, TEXT("Steps: all %d played and logged"), Logged);
		return false;
	}
	return true;
}
