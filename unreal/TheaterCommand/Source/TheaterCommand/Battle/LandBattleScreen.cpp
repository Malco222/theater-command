#include "Battle/LandBattleScreen.h"
#include "Battle/LandLive.h"

#include "Battle/LandBattle.h"
#include "Battle/LandBattleState.h"
#include "Battle/LandHudWords.h"
#include "Brushes/SlateColorBrush.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "TheaterCommand.h"

namespace
{
	// The frame's colours (the UI director's: brass, cream, muted, paper; the desk's leather and ink), as the air
	// battle's screen; slate, the enemy's side of the bar (her ruling: never red).
	const FLinearColor Brass = FLinearColor(FColor::FromHex(TEXT("B08D57")));
	const FLinearColor BrightBrass = FLinearColor(FColor::FromHex(TEXT("E0B872")));
	const FLinearColor Cream = FLinearColor(FColor::FromHex(TEXT("EDE6D6")));
	const FLinearColor Muted = FLinearColor(FColor::FromHex(TEXT("A89F8D")));
	const FLinearColor Paper = FLinearColor(FColor::FromHex(TEXT("CDBE9B")));
	const FLinearColor Amber = FLinearColor(FColor::FromHex(TEXT("E0A13C")));
	const FLinearColor Slate = FLinearColor(FColor::FromHex(TEXT("6E7B85")));
	const FLinearColor Plate = FLinearColor(0.02f, 0.015f, 0.01f, 0.8f);
	const FLinearColor DeskInk = FLinearColor(FColor::FromHex(TEXT("2B2118")));
	const FLinearColor InkSoft = FLinearColor(FColor::FromHex(TEXT("5B4A38")));
	const FLinearColor Leather = FLinearColor(FColor::FromHex(TEXT("2A1C12")));
	const FLinearColor Track = FLinearColor(FColor::FromHex(TEXT("5D4C37")));
	/** The woods: their edges on the ground while he deploys, and the forest mark of a unit hidden in them (on paper, the
	 * darker). */
	const FLinearColor Leaf = FLinearColor(FColor::FromHex(TEXT("9CC08A")));     // the kit's --gain
	const FLinearColor LeafInk = FLinearColor(FColor::FromHex(TEXT("3F6B36")));  // the kit's --gain-deep
	/** The kit's --alarm-deep: something being lost (men running), the one thing besides a deadline given red. */
	const FLinearColor Alarm = FLinearColor(FColor::FromHex(TEXT("8C2F22")));
	/** A unit that is shaken, his or the enemy's: an orange of its own. In the amber of his other warnings its strength bar
	 * was all but the brass of a steady one's (1.2 to 1; the land testers, 26 December 2026). */
	const FLinearColor ShakenInk = FLinearColor(FColor::FromHex(TEXT("DE6B2C")));
	/** A color of the sentence under the pointer, at the share it still shows. */
	FLinearColor SaidInk(FLinearColor Ink, float Shown)
	{
		Ink.A *= Shown;
		return Ink;
	}
	/** The dispatches strip on his screen: three lines at most, 20 apart (the field notes' home lies under a full one). */
	constexpr int32 GeneralStripLines = 3;
	constexpr double GeneralStripLineH = 20.0;
	/** The water on the map of the field: a dark blue-grey of its own, never slate, which is the enemy's (the UI director,
	 * 26 November 2026). */
	const FLinearColor MapWater = FLinearColor(FColor::FromHex(TEXT("34424C")));

	/** PT Serif from Content/Fonts (SIL OFL 1.1), as the campaign frame's: names and titles. */
	FSlateFontInfo Serif(const TCHAR* Weight, float Size)
	{
		static TSharedPtr<FStandaloneCompositeFont> Face;
		static bool bLooked = false;
		if (!bLooked)
		{
			bLooked = true;
			const FString Own = FPaths::ProjectContentDir() / TEXT("Fonts");
			if (FPaths::FileExists(Own / TEXT("PTSerif-Regular.ttf")) && FPaths::FileExists(Own / TEXT("PTSerif-Bold.ttf")))
			{
				Face = MakeShared<FStandaloneCompositeFont>();
				auto Add = [](FStandaloneCompositeFont& Into, const TCHAR* Name, const FString& File)
				{
					FTypefaceEntry& Entry = Into.DefaultTypeface.Fonts.Emplace_GetRef(FName(Name));
					Entry.Font = FFontData(File, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
				};
				Add(*Face, TEXT("Regular"), Own / TEXT("PTSerif-Regular.ttf"));
				Add(*Face, TEXT("Bold"), Own / TEXT("PTSerif-Bold.ttf"));
				Add(*Face, TEXT("Italic"), FPaths::FileExists(Own / TEXT("PTSerif-Italic.ttf")) ? Own / TEXT("PTSerif-Italic.ttf") : Own / TEXT("PTSerif-Regular.ttf"));
			}
		}
		if (!Face.IsValid())
		{
			return FCoreStyle::GetDefaultFontStyle(FCString::Stricmp(Weight, TEXT("Bold")) == 0 ? TEXT("Bold") : TEXT("Regular"), Size);
		}
		return FSlateFontInfo(Face, Size, FName(Weight));
	}

	/** Courier Prime from Content/Fonts (SIL OFL 1.1): everything a clerk would have typed. */
	FSlateFontInfo Typed(float Size, bool bBold = false, int32 Spacing = 0)
	{
		static TSharedPtr<FStandaloneCompositeFont> Face;
		static bool bLooked = false;
		if (!bLooked)
		{
			bLooked = true;
			const FString Own = FPaths::ProjectContentDir() / TEXT("Fonts");
			if (FPaths::FileExists(Own / TEXT("CourierPrime-Regular.ttf")) && FPaths::FileExists(Own / TEXT("CourierPrime-Bold.ttf")))
			{
				Face = MakeShared<FStandaloneCompositeFont>();
				auto Add = [](FTypeface& Into, const TCHAR* Name, const FString& File)
				{
					FTypefaceEntry& Entry = Into.Fonts.Emplace_GetRef(FName(Name));
					Entry.Font = FFontData(File, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
				};
				Add(Face->DefaultTypeface, TEXT("Regular"), Own / TEXT("CourierPrime-Regular.ttf"));
				Add(Face->DefaultTypeface, TEXT("Bold"), Own / TEXT("CourierPrime-Bold.ttf"));
				const FString Wide = FPaths::EngineContentDir() / TEXT("Slate/Fonts/DroidSansFallback.ttf");
				const FString Plain = FPaths::EngineContentDir() / TEXT("Slate/Fonts/Roboto-Regular.ttf");
				const FString Signs = FPaths::FileExists(Wide) ? Wide : Plain;
				if (FPaths::FileExists(Signs))
				{
					Add(Face->FallbackTypeface.Typeface, TEXT("Regular"), Signs);
					Add(Face->FallbackTypeface.Typeface, TEXT("Bold"), Signs);
				}
			}
		}
		FSlateFontInfo Info = Face.IsValid() ? FSlateFontInfo(Face, Size, FName(bBold ? TEXT("Bold") : TEXT("Regular"))) : FCoreStyle::GetDefaultFontStyle(TEXT("Mono"), Size);
		Info.LetterSpacing = Spacing;
		return Info;
	}

	/** An army's short words for its units' names, for a card or a result too narrow for the whole name. */
	const TCHAR* const ShorterUnitWords[][2] = { { TEXT("MACHINE-GUN"), TEXT("MG") }, { TEXT("PANZERGRENADIER"), TEXT("PZ.GREN.") }, { TEXT("INFANTRY"), TEXT("INF.") },
		{ TEXT("ARMORED"), TEXT("ARMD.") }, { TEXT("ARMOURED"), TEXT("ARMD.") }, { TEXT("ARTILLERY"), TEXT("ARTY.") }, { TEXT("MOTORIZED"), TEXT("MOT.") },
		{ TEXT("MOTORISED"), TEXT("MOT.") }, { TEXT("MOUNTAIN"), TEXT("MTN.") }, { TEXT("DIVISIONS"), TEXT("DIVS.") }, { TEXT("DIVISION"), TEXT("DIV.") }, { TEXT("REGIMENT"), TEXT("REGT.") },
		{ TEXT("BRIGADE"), TEXT("BDE.") }, { TEXT("BATTALION"), TEXT("BN.") } };

	FSlateFontInfo SmallCaps()
	{
		return Typed(9.0f, true, 40);
	}

	FString Wide(const std::string& Text)
	{
		return FString(UTF8_TO_TCHAR(Text.c_str()));
	}

	/**
	 * The plainer battle screen (release 2, the land rule row `clearhud`; Brian, 24 December 2026 12:37Z: "making sure the
	 * gameplay during the battles is easy and fun"). In a battle of his own: what wins it and the time left in the top
	 * bar, every unit's card in view at once along the foot, the clock's buttons under the clock, the camera's in one
	 * block with the map of the field at the bottom right, no word STAFF on every name (his own orders' units stand on
	 * brass instead), the dispatches gathered, and a sentence for the button under the pointer. Off: the screen as it was.
	 */
	bool ClearHud(const FLandBattleState& S)
	{
		return S.General.bOn && FLandLive::RuleNow(TEXT("clearhud"));
	}
	/** The staff map's paper and inks (PaintStaffMap, and the replay map's key). A look's colour laid over the field's paper
	 * here, as the eye sees it, so that bands that meet never darken where they touch. */
	FLinearColor OverInk(const FLinearColor& Under, const FLinearColor& Ink, float Share)
	{
		const FColor A = Under.ToFColor(true), B = Ink.ToFColor(true);
		auto Mix = [Share](uint8 From, uint8 To) { return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(From + (To - From) * Share), 0, 255)); };
		return FLinearColor(FColor(Mix(A.R, B.R), Mix(A.G, B.G), Mix(A.B, B.B), 255));
	}
	FLinearColor FieldPaperInk()
	{
		return FMath::Lerp(Paper, Cream, 0.55f);
	}
	/** Fieldworks, DUG IN: a dark outline dug square as the rules dig them, on plain paper until his side has found who is in
	 * one (LandReplay::Filled: the rules' fog never hides ground, so the outline stands from the first frame), and filled
	 * from then on, a light earth well short of the town's, so a block's NOT YET FOUND outline still reads in one. */
	FLinearColor WorksInk()
	{
		return OverInk(FieldPaperInk(), InkSoft, 0.22f);
	}
	FLinearColor WorksLineInk()
	{
		return DeskInk * FLinearColor(1.0f, 1.0f, 1.0f, 0.65f);
	}
	/** A block whose part has ended: how far its ink fades, and the thin edge round it. */
	constexpr float EndedFade = 0.45f;
	FLinearColor EndedEdgeInk()
	{
		return DeskInk * FLinearColor(1.0f, 1.0f, 1.0f, 0.5f);
	}

	/** Its block of camera buttons at the bottom right: as wide as the map of the field, two buttons a row. */
	constexpr double CameraW = 208.0, CameraRowH = 26.0, CameraGap = 4.0;

	/**
	 * After the break (release 2, the battle rule `pursue`): the question CHASE THEM or END THE BATTLE is up. It holds the
	 * screen as ALL FALL BACK's does, over his map and the film alike: its two buttons answer it, and P for the chase.
	 */
	bool AfterAsking(const FLandBattleState* S)
	{
		return S && S->General.bOn && !S->bCard && S->AfterUp > 0.0;
	}

	/** His own army has broken and falls back, chased (release 2, `pursue`): it takes no order but a way back. */
	bool HisBroke(const FLandBattleState* S)
	{
		return S && S->Rec.bLive && S->Rec.After == 2 && S->Rec.Me >= 0 && S->Rec.AfterWinner != S->Rec.Me && S->Battle >= S->Rec.AfterAt - 1e-6;
	}

	/** He gave ALL FALL BACK and his army is on its way out: it takes no more orders at all. */
	bool HisBack(const FLandBattleState* S)
	{
		return S && S->Rec.bLive && S->Rec.After == 0 && S->Rec.Me >= 0 && S->General.bAllBack;
	}

	/** He won, and his army chases the beaten one (release 2, `pursue`). */
	bool HisChase(const FLandBattleState* S)
	{
		return S && S->Rec.bLive && S->Rec.After == 2 && S->Rec.Me >= 0 && S->Rec.AfterWinner == S->Rec.Me && S->Battle >= S->Rec.AfterAt - 1e-6;
	}

	/** ALL FALL BACK may stand on his screen: not once it is given, not once a battle is decided (his own army broken goes
	 * back already, and one that chases has won), nor once his army is coming apart, when the rules take no such
	 * order any more (the land testers, SCREENS7-2). */
	bool MayAllBack(const FLandBattleState& S)
	{
		return !S.General.bAllBack && !(S.Rec.After > 0 && S.Battle >= S.Rec.AfterAt - 1e-6) && !LandHudWords::ComingApart(S.Rec, S.Battle);
	}

	/** The way past that chase, or past that way out, is offered him (SKIP TO THE RESULT, the plainer screen's): Enter
	 * presses it. (Of a chase of his own too: it takes four to twelve minutes at x1, about as long as the battle;
	 * the land testers, SCREENS7-1.) */
	bool HisLeave(const FLandBattleState* S)
	{
		return (HisBroke(S) || HisBack(S) || HisChase(S)) && ClearHud(*S) && S->General.bOn && !S->bCard && !S->Rec.bOver && S->AfterSent == 0;
	}

	/**
	 * ALL FALL BACK's question is up (release 1.5): until it is answered it holds the screen. Only its two buttons, Y, N
	 * and Esc answer it; the view's own keys, the wheel and the pause still move and stop the clock; no click, drag or order key
	 * reaches the field (the 1.5 pre-check, 23 November 17:34Z: it lit its buttons and caught Esc, and nothing more).
	 */
	bool AllBackAsking(const FLandBattleState* S)
	{
		// (and so does the question after the break)
		return AfterAsking(S) || (S && S->General.bOn && !S->General.bFilm && !S->bCard && S->General.bAllBackAsk && !S->General.bAllBack);
	}

	/**
	 * How far his screen is away while the battle's first shot is filmed (FLandBattleState::ScreenAway): 0 as it is, 1 only
	 * the top bar and one line at the foot. A question, the film, the after card and a quiet stretch passed over have the
	 * screen as ever.
	 */
	double ShotAway(const FLandBattleState* S)
	{
		return S && S->ScreenAway > 0.0 && S->General.bOn && !S->General.bFilm && !S->bCard && S->Stalled == 0 && !S->Pass.IsOn() && !AllBackAsking(S) ? FMath::Min(1.0, S->ScreenAway) : 0.0;
	}

	/** That shot has his view: the first key or button of his ends it, and nothing under the pointer answers till then. */
	bool ShotHasView(const FLandBattleState* S)
	{
		return ShotAway(S) > 0.0 && !S->bScreenTaken;
	}

	/** How far his screen has stepped aside while he only watches (release 2, the row `stepback`; ScreenRest.h): only his own
	 * screen over the field does. */
	double SteppedAside(const FLandBattleState* S)
	{
		return S && S->General.bOn && !S->General.bFilm && !S->bCard ? S->Rest.Away() : 0.0;
	}

	/** LOCK ON lit: his view follows a unit, or keeps up with the fighting (release 2, the row `keepup`). */
	bool LockLit(const FLandBattleState& S)
	{
		return (S.GeneralIn.bFollow && S.GeneralEye.Following() >= 0) || S.KeepUp.IsOn();
	}

	/** An ink with so much of it left (at 1 the same ink). */
	FLinearColor Shaded(const FLinearColor& Ink, float Left)
	{
		return FLinearColor(Ink.R, Ink.G, Ink.B, Ink.A * Left);
	}

	/** The wheel or two fingers while that shot is filmed: they end it once his screen is all away (what still rolls on from
	 * before the battle began does not), and move nothing. */
	void TakeOnSlide(FLandBattleState& S)
	{
		S.bScreenTaken = S.bScreenTaken || S.ScreenAway >= 1.0;
	}

	/** The top bar's height, and the hairline under it: his clock's buttons there answer at any time. */
	constexpr double TopBarFoot = 67.0;

	/** A quiet stretch is being passed over and nothing of the field shows (release 2, `nextmoment`): a key or a click ends it
	 * and does nothing else. */
	bool Passing(const FLandBattleState* S)
	{
		return S && S->Pass.Cover() >= LandMoments::Skip::Dark;
	}

	/** A side's own ground is the field's north: its maps are turned half round, so that it lies at the foot. */
	bool OwnGroundNorth(const LandFeed::Recording& Rec, int Side)
	{
		const double* Own = Side == 1 ? Rec.Ground.ZoneDef : Rec.Ground.ZoneAtt;
		return Own[2] > Own[0] && Own[3] > Own[1] ? 0.5 * (Own[1] + Own[3]) > 0.5 * Rec.Ground.H : Side == 1;
	}

	bool AllBackAnswer(const FString& Action)
	{
		return Action == TEXT("general:allback:yes") || Action == TEXT("general:allback:no") || Action == TEXT("general:pursue") || Action == TEXT("general:endbattle") || Action == TEXT("general:skipchase");
	}

	/** Whether each name on his screen finds room of its own (release 2, the trial word "tagroom"; LandTags.h).
	 * -TheaterLandNoTagRoom: as before, for a picture of the two. */
	bool TagRoomOn()
	{
		FString Trial;
		if (!FParse::Value(FCommandLine::Get(), TEXT("TheaterLandTrial="), Trial, false) || FParse::Param(FCommandLine::Get(), TEXT("TheaterLandNoTagRoom")))
		{
			return false;
		}
		TArray<FString> Words;
		Trial.Replace(TEXT(" "), TEXT("")).ParseIntoArray(Words, TEXT(","), true);
		return Words.ContainsByPredicate([](const FString& Word) { return Word.Equals(TEXT("tagroom"), ESearchCase::IgnoreCase) || Word.Equals(TEXT("all"), ESearchCase::IgnoreCase); });
	}

	/** What may go to the engine's batcher. It stops the game on the render thread ("RenderBatch.NumIndices > 0") when a
	 * batch comes out with no triangle in it, so nothing that can make none is handed over: a box with no area, words
	 * with no ink in them, a line with no length; nor any place that is not a number. The first few of each kind that the
	 * engine would not have left out by itself are written to the log ("LAND SCREEN GUARD"), so a run names what the
	 * screen tried to draw; an empty box and empty words, which the engine drops, are left out in silence. */
	bool DrawnBox(double X, double Y, double Wd, double Ht)
	{
		if (!FMath::IsFinite(X) || !FMath::IsFinite(Y) || !FMath::IsFinite(Wd) || !FMath::IsFinite(Ht))
		{
			static int32 Told = 0;
			if (Told < 8)
			{
				++Told;
				UE_LOG(LogTheater, Display, TEXT("LAND SCREEN GUARD: a box left undrawn, not a number (%f by %f at %f, %f)"), Wd, Ht, X, Y);
			}
			return false;
		}
		return Wd > 0.0 && Ht > 0.0;
	}

	bool DrawnWords(const FString& Words, double X, double Y)
	{
		if (!FMath::IsFinite(X) || !FMath::IsFinite(Y))
		{
			static int32 ToldPlace = 0;
			if (ToldPlace < 8)
			{
				++ToldPlace;
				UE_LOG(LogTheater, Display, TEXT("LAND SCREEN GUARD: words left undrawn, their place not a number (%f, %f), %d letters"), X, Y, Words.Len());
			}
			return false;
		}
		for (int32 K = 0; K < Words.Len(); ++K)
		{
			if (!FChar::IsWhitespace(Words[K]))
			{
				return true;
			}
		}
		if (Words.Len() > 0)
		{
			static int32 ToldBlank = 0;
			if (ToldBlank < 8)
			{
				++ToldBlank;
				UE_LOG(LogTheater, Display, TEXT("LAND SCREEN GUARD: words left undrawn, all white space (%d letters) at %f, %f"), Words.Len(), X, Y);
			}
		}
		return false;
	}

	/** A line's points, less those that are no number and those lying on the point before them (within a hundredth of a
	 * pixel): with fewer than two left there is no line to draw. */
	TArray<FVector2D> DrawnLine(const TArray<FVector2D>& Points)
	{
		TArray<FVector2D> Kept;
		Kept.Reserve(Points.Num());
		for (const FVector2D& P : Points)
		{
			if (!FMath::IsFinite(P.X) || !FMath::IsFinite(P.Y))
			{
				continue;
			}
			if (Kept.Num() > 0 && FVector2D::DistSquared(Kept.Last(), P) <= 1.0e-4)
			{
				continue;
			}
			Kept.Add(P);
		}
		if (Points.Num() >= 2 && Kept.Num() < 2)
		{
			static int32 Told = 0;
			if (Told < 8)
			{
				++Told;
				UE_LOG(LogTheater, Display, TEXT("LAND SCREEN GUARD: a line left undrawn, no length (%d points, %d left; the first at %f, %f)"), Points.Num(), Kept.Num(), Points[0].X, Points[0].Y);
			}
		}
		return Kept;
	}
}

void SLandBattleScreen::Construct(const FArguments& Args)
{
	Battle = Args._Battle;
	bTagRoom = TagRoomOn();
	SetVisibility(EVisibility::Visible);
}

const SLandBattleScreen::FButton* SLandBattleScreen::ButtonAt(const FVector2D& Local) const
{
	for (int32 K = Buttons.Num() - 1; K >= 0; --K)
	{
		if (Buttons[K].Rect.ContainsPoint(Local))
		{
			return &Buttons[K];
		}
	}
	return nullptr;
}

int32 SLandBattleScreen::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& Style, bool bParentEnabled) const
{
	Buttons.Reset();
	const ALandBattle* Scene = Battle.Get();
	const FLandBattleState* State = Scene ? Scene->GetState() : nullptr;
	if (!State)
	{
		return LayerId;
	}
	const FLandBattleState& S = *State;
	// (the night before the attack: no words and no marks while its shots play)
	if (S.NightNow.bNight)
	{
		return LayerId;
	}
	// (a quiet stretch passed over, release 2: the map it is passed on has the screen, his own is away as under the film)
	if (Passing(&S))
	{
		HoverBlock = -1;
		TagBoxes.Reset();
		FoldBoxes.Reset();
		Folds.Reset();
		HoverCorps = -1;
		Tags.Reset();
		TagsAt = TagsFrom = -1.0;
		MapFrame = LandFieldMap::Frame();
		PaintPass(Geometry, OutDrawElements, LayerId);
		return LayerId + 40;
	}
	const LandDesk::Words& W = S.Words;
	// (the battle's first shot filmed: his screen away, or on its way there and back. Shade: what is left of the inks of
	// what lies on the field, from the dispatches on; the top bar and the questions keep theirs)
	const double Away = ShotAway(&S);
	const bool bAway = Away >= 1.0;
	// (he only watches, release 2, the row `stepback`: all of his screen steps aside, the top bar with it; what is happening
	// and what his chief of staff points out, each with its key, stay)
	const float Stays = static_cast<float>(1.0 - SteppedAside(&S));
	ShotSeen = static_cast<float>(1.0 - Away) * Stays;
	float Shade = Stays;
	// (the plainer screen, release 2: its dispatches are gathered, a dozen of a kind in one line)
	const bool bClear = ClearHud(S);
	bDayRead = bDayRead && S.bCard;
	std::vector<LandDesk::Line> Gathered;
	if (bClear && !S.bCard)
	{
		// (what the plate with the key N says is not told beside it as well)
		const bool bPlate = IsGeneral() && Scene->MomentsShown() && S.Rec.After == 0 && !AllBackAsking(&S) && S.MomentHere >= 0 && S.MomentHere < static_cast<int>(S.Moments.All().size());
		Gathered = LandHudWords::Gather(S.Rec, S.Battle, static_cast<size_t>(GeneralStripLines), bPlate ? S.Moments.All()[static_cast<size_t>(S.MomentHere)].Words : std::string());
	}
	const std::vector<LandDesk::Line>& NewsLines = bClear ? Gathered : W.Lines;
	static const FSlateColorBrush Solid(FLinearColor::White);
	const FVector2D Size = Geometry.GetLocalSize();
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const float TextScale = FMath::Max(Geometry.GetAccumulatedLayoutTransform().GetScale(), 0.01f);
	auto WideOf = [&Measure, TextScale](const FString& Words, const FSlateFontInfo& Face) { return static_cast<double>(Measure->Measure(Words, Face, TextScale).X) / TextScale; };
	auto Fill = [&](double X, double Y, double Wd, double Ht, const FLinearColor& Ink, int32 Layer)
	{
		if (Shade > 0.0f && DrawnBox(X, Y, Wd, Ht))
		{
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + Layer, Geometry.ToPaintGeometry(FVector2D(Wd, Ht), FSlateLayoutTransform(FVector2D(X, Y))), &Solid, ESlateDrawEffect::None, Shaded(Ink, Shade));
		}
	};
	auto Write = [&](const FString& Words, double X, double Y, const FSlateFontInfo& Face, const FLinearColor& Ink, int32 Layer)
	{
		if (Shade > 0.0f && DrawnWords(Words, X, Y))
		{
			FSlateDrawElement::MakeText(OutDrawElements, LayerId + Layer, Geometry.ToPaintGeometry(FVector2D(1400.0, 60.0), FSlateLayoutTransform(FVector2D(X, Y))), Words, Face, ESlateDrawEffect::None, Shaded(Ink, Shade));
		}
	};
	auto Centred = [&](const FString& Words, double Middle, double Y, const FSlateFontInfo& Face, const FLinearColor& Ink, int32 Layer)
	{
		Write(Words, Middle - WideOf(Words, Face) * 0.5, Y, Face, Ink, Layer);
	};
	auto Wrap = [&WideOf](const FString& Text, const FSlateFontInfo& Face, double Room) -> TArray<FString>
	{
		TArray<FString> Pieces, Out;
		Text.ParseIntoArray(Pieces, TEXT(" "), true);
		FString Now;
		for (const FString& Piece : Pieces)
		{
			const FString Tried = Now.IsEmpty() ? Piece : Now + TEXT(" ") + Piece;
			if (!Now.IsEmpty() && WideOf(Tried, Face) > Room)
			{
				Out.Add(Now);
				Now = Piece;
			}
			else
			{
				Now = Tried;
			}
		}
		if (!Now.IsEmpty() || Out.Num() == 0)
		{
			Out.Add(Now);
		}
		return Out;
	};
	auto Button = [&](const FString& Label, const FString& Action, double X, double Y, bool bLit, int32 Layer) -> double
	{
		const FSlateFontInfo Face = Typed(10.0f, true, 30);
		const double Wd = WideOf(Label, Face) + 22.0, Ht = 26.0;
		Fill(X, Y, Wd, Ht, Brass, Layer);
		Fill(X + 1.0, Y + 1.0, Wd - 2.0, Ht - 2.0, bLit ? FLinearColor(Brass.R, Brass.G, Brass.B, 1.0f) : Leather, Layer + 1);
		Write(Label, X + 11.0, Y + 5.0, Face, bLit ? DeskInk : Cream, Layer + 2);
		Buttons.Add({ FSlateRect(static_cast<float>(X), static_cast<float>(Y), static_cast<float>(X + Wd), static_cast<float>(Y + Ht)), Action });
		return X + Wd + 6.0;
	};
	// A flag, three by two, with a hairline of brass round it.
	auto Flag = [&](int32 Side, double X, double Y, double Wd, double Ht, int32 Layer)
	{
		if (!bFlagMade[Side])
		{
			if (UTexture2D* Cloth = Scene->FlagOf(Side))
			{
				FlagBrush[Side].SetResourceObject(Cloth);
				FlagBrush[Side].ImageSize = FVector2D(96.0f, 64.0f);
				FlagBrush[Side].DrawAs = ESlateBrushDrawType::Image;
				bFlagMade[Side] = true;
			}
		}
		Fill(X - 1.0, Y - 1.0, Wd + 2.0, Ht + 2.0, Brass, Layer);
		if (Shade <= 0.0f || !DrawnBox(X, Y, Wd, Ht))
		{
			return;
		}
		if (bFlagMade[Side])
		{
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + Layer + 1, Geometry.ToPaintGeometry(FVector2D(Wd, Ht), FSlateLayoutTransform(FVector2D(X, Y))), &FlagBrush[Side], ESlateDrawEffect::None, Shaded(FLinearColor::White, Shade));
		}
		else
		{
			Fill(X, Y, Wd, Ht, Side == W.Own ? Brass : Slate, Layer + 1);
		}
	};

	// ---- The general's screen (a live battle of his own): tags, routes, cards and order bar under the rest, which is
	// laid above it (its layers after his); the dispatches and the note rise above his cards. ----
	const bool bGeneral = IsGeneral();
	double CardsH = 0.0;
	// (his clock's and camera's buttons, compact, in the top bar beside the clock where it has the room: the UI director,
	// 18:26Z; the same widths as drawn below)
	const FSlateFontInfo TopFace = Typed(10.0f, true, 30), TopCapFace = Typed(10.0f, true, 0);
	struct FTop { const TCHAR* Label; const TCHAR* Key; const TCHAR* Action; bool bLit; };
	TArray<FTop> Tops;
	if (bGeneral && !S.bCard)
	{
		const bool bDeploying = S.General.Clipboard.Deploying();
		// (groups on the number keys, release 2: the numbers are his groups' and the pace is on the minus and plus keys,
		// so the pace's buttons lose their number marks and one small muted mark of the two keys stands after them; the
		// UI director, 26 November 2026. A part with no action is that mark: words only, no button.)
		const bool bGroupKeys = FLandLive::RuleNow(TEXT("groups"));
		// (ALL FALL BACK, release 1.5: his whole army back behind the ground it started from, once the battle has begun. In
		// the plainer screen it is the first of the row, which is set from the right: last in it, it left with the battle's
		// worst second, and PAUSE slid under the pointer of him who reached for x4; the land testers, SCREENS8-3)
		const bool bAllBack = !bDeploying && MayAllBack(S);
		if (bClear && bAllBack)
		{
			Tops.Add({ TEXT("ALL FALL BACK"), TEXT("L"), TEXT("general:allback"), false });
		}
		if (!bDeploying)
		{
			// (the clock standing, the same button sets it going: PAUSE lit in brass was all that said so)
			Tops.Add({ S.SpeedNow <= 0.0 ? TEXT("GO ON") : TEXT("PAUSE"), TEXT("SPACE"), S.SpeedNow <= 0.0 ? TEXT("speed:on") : TEXT("speed:0"), S.SpeedNow <= 0.0 });
			Tops.Add({ TEXT("\u00D71"), bGroupKeys ? TEXT("") : TEXT("1"), TEXT("speed:1"), S.SpeedNow > 0.0 && FMath::IsNearlyEqual(S.Speed, 1.0) });
			Tops.Add({ TEXT("\u00D72"), bGroupKeys ? TEXT("") : TEXT("2"), TEXT("speed:2"), S.SpeedNow > 0.0 && FMath::IsNearlyEqual(S.Speed, 2.0) });
			Tops.Add({ TEXT("\u00D74"), bGroupKeys ? TEXT("") : TEXT("3"), TEXT("speed:4"), S.SpeedNow > 0.0 && FMath::IsNearlyEqual(S.Speed, 4.0) });
			if (bGroupKeys)
			{
				// (buttons, as they look: slower and faster)
				Tops.Add({ TEXT("\u2212"), TEXT(""), TEXT("pace:slower"), false });
				Tops.Add({ TEXT("+"), TEXT(""), TEXT("pace:faster"), false });
			}
		}
		// (the plainer screen, release 2: the camera's buttons stand in their own block at the bottom right)
		if (!bClear)
		{
			Tops.Add({ TEXT("FILM"), TEXT("C"), TEXT("general:film"), false });
			// (his view from above in one press, lit while it is on; pressed again, back as it was)
			Tops.Add({ TEXT("TOP VIEW"), TEXT("O"), TEXT("general:topview"), S.GeneralEye.TopView() });
		}
		// (the free view, release 2: the hill view, lit while a low look is on, and the lock-on, lit while his view
		// follows a unit; with the row off neither button is there)
		if (S.bFreeView && !bClear)
		{
			Tops.Add({ TEXT("HILL VIEW"), TEXT("I"), TEXT("general:hillview"), S.GeneralEye.HillView() });
			Tops.Add({ TEXT("LOCK ON"), TEXT("J"), TEXT("general:lockon"), LockLit(S) });
		}
		if (!bClear && bAllBack)
		{
			Tops.Add({ TEXT("ALL FALL BACK"), TEXT("L"), TEXT("general:allback"), S.General.bAllBackAsk });
		}
	}
	auto TopWidth = [&](const FTop& P)
	{
		// (the pace keys' small mark, and a button with no key mark: no cap's room)
		return !P.Action[0] ? WideOf(P.Label, TopFace) + 6.0 : WideOf(P.Label, TopFace) + 18.0 + (P.Key[0] ? WideOf(P.Key, TopCapFace) + 16.0 : 0.0);
	};
	// (ALL FALL BACK keeps its room in the plainer screen's row where it is not offered: without it the row fitted under the
	// clock, and PAUSE and the paces leapt there from the foot in the very second his army came apart, broke or was sent
	// back, just as he reached for them; the land testers, SCREENS7-6)
	const double GoneW = bClear && !S.General.Clipboard.Deploying() && Tops.Num() > 0 && !Tops.ContainsByPredicate([](const FTop& P) { return FCString::Strcmp(P.Action, TEXT("general:allback")) == 0; })
		? TopWidth({ TEXT("ALL FALL BACK"), TEXT("L"), TEXT("general:allback"), false }) + 5.0 : 0.0;
	double TopsW = 0.0;
	for (const FTop& P : Tops)
	{
		TopsW += TopWidth(P) + 5.0;
	}
	// (the plainer screen keeps the clock's buttons under the clock: where the bar is short of room the paces' key marks
	// go first, for the keys still work)
	if (bClear && Size.X - 22.0 - TopsW - GoneW < Size.X * 0.5 + 190.0 + 10.0 + 27.0 + 14.0)
	{
		TopsW = 0.0;
		for (FTop& P : Tops)
		{
			P.Key = P.Label[0] == TEXT('\u00D7') ? TEXT("") : P.Key;
			TopsW += TopWidth(P) + 5.0;
		}
	}
	// (clear of the tug of war and its flags in the middle: 190 either side of the middle, the flag and a margin)
	bControlsOnTop = Tops.Num() > 0 && Size.X - 22.0 - TopsW - GoneW >= Size.X * 0.5 + 190.0 + 10.0 + 27.0 + 14.0;
	// (what is happening, or that nothing is, with its key N; release 2, `nextmoment`: one plate under the top band's middle,
	// a press on it as the key)
	const FSlateFontInfo MomentFace = Typed(11.0f, true, 30);
	FString MomentWords, MomentDoes;
	bool bMomentTrouble = false;
	const bool bMoments = bGeneral && Scene->MomentsShown();
	// (not while his whole army falls back: he can do nothing for the unit it names, and that line has its place)
	if (bMoments && S.Rec.After == 0 && !HisBack(&S) && !AllBackAsking(&S) && !bAway)
	{
		if (S.MomentHere >= 0 && S.MomentHere < static_cast<int>(S.Moments.All().size()))
		{
			const LandMoments::Moment& M = S.Moments.All()[static_cast<size_t>(S.MomentHere)];
			MomentWords = Wide(LandMoments::Plate(M, &S.Rec));
			MomentDoes = TEXT("GO THERE");
			bMomentTrouble = M.What == LandMoments::Kind::Shaken || M.What == LandMoments::Kind::Running || M.What == LandMoments::Kind::Side || M.What == LandMoments::Kind::Losing;
		}
		else if (S.QuietFor > FLandBattleState::QuietSaid)
		{
			// (his guns and theirs fire from the first seconds on: beside their noise "all quiet" was not true)
			MomentWords = LandMoments::Book::OnlyGuns(S.Rec, S.Battle) ? TEXT("ONLY THE GUNS ARE FIRING") : TEXT("ALL QUIET");
			MomentDoes = Wide(S.QuietPass.Says());
		}
	}
	const double MomentCapW = WideOf(TEXT("N"), TopCapFace) + 11.0, MomentDoesW = WideOf(MomentDoes, MomentFace);
	const double MomentW = MomentWords.IsEmpty() ? 0.0 : 14.0 + WideOf(MomentWords, MomentFace) + 18.0 + MomentDoesW + 8.0 + MomentCapW + 10.0;
	const FSlateRect MomentBox(static_cast<float>((Size.X - MomentW) * 0.5), 76.0f, static_cast<float>((Size.X + MomentW) * 0.5), 104.0f);
	// (an opening his chief of staff points out, with its key Y; release 2, `opening`: its own plate under that one's place,
	// where it stays whether that one is up or not, so that it never moves from under his pointer)
	const bool bDecided = S.Rec.bLive && S.Rec.bOver && S.Battle >= S.Rec.End - 1e-6;
	const LandOpening::Read* const Opening = bGeneral && !bAway && !bDecided && Scene->OpeningsShown() ? S.Opening.Up(S.Battle) : nullptr;
	const FSlateFontInfo OpeningWhyFace = Serif(TEXT("Regular"), 13.0f), OpeningTagFace = Typed(9.0f, true, 120);
	const FString OpeningDoes = TEXT("DO IT");
	FString OpeningTag = TEXT("CHIEF OF STAFF");
	FString OpeningWords, OpeningWhy;
	if (Opening)
	{
		const LandFeed::Block* const Unit = S.Rec.BlockOf(Opening->Unit);
		const LandFeed::Block* const Target = S.Rec.BlockOf(Opening->Target);
		const LandFeed::Block* const By = S.Rec.BlockOf(Opening->By);
		if (Unit && Target)
		{
			OpeningWords = Wide(LandOpening::Order(Unit->Short, S.Rec.CallOf(Target->Id)));
			OpeningTag += Opening->Odds.empty() ? FString() : TEXT("  \u00B7  ") + Wide(Opening->Odds);
			OpeningWhy = Wide(LandOpening::Reason(*Opening, By ? By->Short : std::string()));
		}
	}
	const double OpeningCapW = WideOf(TEXT("Y"), TopCapFace) + 11.0, OpeningDoesW = WideOf(OpeningDoes, MomentFace);
	const double OpeningKeyW = 12.0 + OpeningDoesW + 8.0 + OpeningCapW + 12.0;
	const double OpeningW = OpeningWords.IsEmpty() ? 0.0 : 14.0 + FMath::Max(FMath::Max(WideOf(OpeningWords, MomentFace), WideOf(OpeningWhy, OpeningWhyFace)), WideOf(OpeningTag, OpeningTagFace)) + 14.0 + OpeningKeyW;
	constexpr double OpeningTop = 110.0, OpeningH = 64.0;
	const FSlateRect OpeningBox(static_cast<float>((Size.X - OpeningW) * 0.5), static_cast<float>(OpeningTop), static_cast<float>((Size.X + OpeningW) * 0.5), static_cast<float>(OpeningTop + OpeningH));
	// (the dispatches' width: half the screen; beside the plate no wider than leaves the widest of its lines clear, whether
	// one is up or not, so that they never wrap anew as it comes and goes)
	// (once an army has broken the same middle is the pursuit's line's, whatever the rows: on the Mac of 25 December its line
	// was written over the messages; the battle decided, nothing stands there any more, and the message that says why has
	// the room to be read whole)
	const bool bBroken = S.General.bOn && !S.bCard && S.Rec.bLive && !S.Rec.bOver && S.Rec.After > 0 && S.Rec.Me >= 0 && S.Battle >= S.Rec.AfterAt - 1e-6;
	// (his whole army falls back, the plainer screen's: three to four battle minutes with no order left to give)
	const bool bHisBack = ClearHud(S) && S.General.bOn && !S.bCard && !S.Rec.bOver && HisBack(&S);
	const bool bMiddle = !bDecided && (bMoments || bBroken || bHisBack || (bGeneral && Scene->OpeningsShown()));
	const double NewsHalf = FMath::Clamp(Size.X * 0.5, 320.0, 760.0);
	const double NewsRoom = bMiddle ? FMath::Clamp(Size.X * 0.5 - FMath::Max(285.0, MomentW * 0.5) - 42.0, 240.0, NewsHalf) : NewsHalf;
	// (a message's lines; one that would be cut short for want of lines beside the middle says so with three points)
	auto NewsRows = [&](const std::string& Text, const FSlateFontInfo& Face)
	{
		TArray<FString> Rows = Wrap(Wide(Text), Face, NewsRoom);
		if (bGeneral && bMiddle && Rows.Num() > GeneralStripLines)
		{
			Rows.SetNum(GeneralStripLines);
			FString& Last = Rows.Last();
			while (Last.Len() > 1 && WideOf(Last + TEXT("..."), Face) > NewsRoom)
			{
				Last.LeftChopInline(1);
			}
			Last = Last.TrimEnd() + TEXT("...");
		}
		return Rows;
	};
	// (his strip has three rows: the weightiest news has them, LandHudWords::Fit; here once, for the names that keep clear of
	// it and for the drawing further down)
	std::vector<LandDesk::Line> NewsUp = NewsLines;
	if (bGeneral && bClear && !S.bCard)
	{
		std::vector<int> NewsNeeds;
		for (const LandDesk::Line& L : NewsLines)
		{
			NewsNeeds.push_back(NewsRows(L.Text, Typed(10.0f)).Num());
		}
		NewsUp = LandHudWords::Fit(NewsLines, NewsNeeds, GeneralStripLines);
	}
	// The pursuit after a break (release 2, `pursue`): its line in the middle under the title band and the button under it,
	// laid out here so that his units' names keep clear of them and drawn further down.
	const bool bRunning = (bBroken && S.Rec.After == 2) || bHisBack;
	const bool bHisPursuit = bRunning && !bHisBack && S.Rec.AfterWinner == S.Rec.Me;
	const FSlateFontInfo RunFace = Serif(TEXT("Regular"), 13.0f);
	const double RunTop = 66.0 + 10.0, RunLineH = 24.0;
	TArray<FString> RunLines;
	if (bRunning)
	{
		const int32 RunLeft = FMath::Max(0, FMath::CeilToInt32(S.Rec.AfterUntil - S.Battle));
		const FString Till = FString::Printf(TEXT("The chase ends in %d:%02d at the latest."), RunLeft / 60, RunLeft % 60);
		// (the army that pursues stands inside its line, so its first letter goes small: "the German army")
		FString ByName = S.Rec.AfterWinnerName.empty() ? FString(TEXT("the enemy army")) : Wide(S.Rec.AfterWinnerName);
		ByName = ByName.Left(1).ToLower() + ByName.Mid(1);
		// (the plainer screen's title band says already that his army has broken)
		const FString RunWord = bHisBack ? FString(TEXT("The battle ends when your last unit is out."))
			: bHisPursuit ? TEXT("Your army is chasing them. ") + Till
			: bClear ? TEXT("Your men are falling back. ") + Till
			: FString::Printf(TEXT("Your army %s and falls back to your own edge of the field, with %s after it. "), LandHudWords::WasSpent(S.Rec) ? TEXT("can take no more") : TEXT("has broken"), *ByName) + Till;
		const double Clear = bGeneral ? Size.X - 2.0 * (18.0 + NewsRoom + 16.0 + 8.0) - 20.0 : Size.X - 560.0;
		RunLines = Wrap(RunWord, RunFace, FMath::Clamp(Clear, 200.0, 550.0));
	}
	// (of the beaten army's own player it takes him off the field, and the chase goes on without him, at once and to the same
	// end: up to five minutes of it, played at x1, with nothing left to win, and LEAVE THE FIELD told no one that; Enter, as
	// the result card's CONTINUE, HisLeave)
	// (his own chase has the same way past it, SCREENS7-1; END THE CHASE, which let the rest get away, is gone, SCREENS8-2)
	const FString RunEnd = bClear ? TEXT("SKIP TO THE RESULT  ENTER") : bHisPursuit ? TEXT("SKIP TO THE RESULT") : TEXT("LEAVE THE FIELD");
	const double RunEndW = WideOf(RunEnd, Typed(10.0f, true, 30)) + 22.0;
	if (bGeneral)
	{
		// (the keel: one real piece on his screen's lowest layer, made before anything else of it. The engine begins a
		// window's drawing at the first batch made on its lowest layer whatever that batch holds, and leaves the empty
		// ones out only after it (UE 5.8, FSlateBatchData::MergeRenderBatches: FirstRenderBatchIndex is set before the
		// loop that skips them); where that first batch has no triangle the game stops on the render thread,
		// "RenderBatch.NumIndices > 0". His screen's layers 1 to 3 are mostly lines, and a line can come out empty; a
		// box cannot. One pixel under the top bar's corner, all but clear.)
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId, Geometry.ToPaintGeometry(FVector2D(1.0, 1.0), FSlateLayoutTransform(FVector2D(0.0, 0.0))), &Solid, ESlateDrawEffect::None, FLinearColor(0.0f, 0.0f, 0.0f, 0.02f));
		// (the dispatches' plates, for his names to keep clear of: the same lines at the same places as they are drawn
		// further down)
		NewsBoxes.Reset();
		if (bTagRoom && !S.bCard)
		{
			const FSlateFontInfo NewsFace = Typed(10.0f);
			double NewsY = 66.0 + 4.0;
			for (int32 K = static_cast<int32>(NewsUp.size()) - 1; K >= 0 && NewsBoxes.Num() < 3; --K)
			{
				const LandDesk::Line& L = NewsUp[static_cast<size_t>(K)];
				const TArray<FString> Rows = NewsRows(L.Text, NewsFace);
				// (beside the plate they wrap sooner: an older one that would be cut short is left out)
				if (bMiddle && NewsBoxes.Num() > 0 && NewsBoxes.Num() + Rows.Num() > 3)
				{
					break;
				}
				for (const FString& Text : Rows)
				{
					if (NewsBoxes.Num() >= 3)
					{
						break;
					}
					// (one all but faded has let go of its place already)
					const double Wd = L.Age < 0.97 ? WideOf(Text, NewsFace) + 16.0 : 0.0;
					NewsBoxes.Add(FSlateRect(18.0f, static_cast<float>(NewsY), static_cast<float>(18.0 + Wd), static_cast<float>(NewsY + 19.0)));
					NewsY += 20.0;
				}
			}
			if (MomentW > 0.0)
			{
				NewsBoxes.Add(MomentBox);
			}
			if (OpeningW > 0.0)
			{
				NewsBoxes.Add(OpeningBox);
			}
			// (a staff note, where it lay at the last frame: it lay over the name of the very unit it asked him to click)
			if (NoteBox.Right > NoteBox.Left && S.FieldDesk.Showing())
			{
				NewsBoxes.Add(NoteBox);
			}
			// (a question in the middle of the screen lay over half of a unit's name: "INFANTRY" stuck out beside it)
			if (AllBackAsking(&S))
			{
				const double AskW = FMath::Min(520.0, FMath::Max(300.0, Size.X - 40.0)) + 12.0, AskH = AfterAsking(&S) ? 190.0 : 250.0;
				const double AskY = FMath::Max(80.0, (Size.Y - AskH) * 0.5);
				NewsBoxes.Add(FSlateRect(static_cast<float>((Size.X - AskW) * 0.5), static_cast<float>(AskY), static_cast<float>((Size.X + AskW) * 0.5), static_cast<float>(AskY + AskH)));
			}
			if (bRunning)
			{
				double RunW = RunEndW;
				for (const FString& Each : RunLines)
				{
					RunW = FMath::Max(RunW, WideOf(Each, RunFace) + 20.0);
				}
				NewsBoxes.Add(FSlateRect(static_cast<float>((Size.X - RunW) * 0.5), static_cast<float>(RunTop), static_cast<float>((Size.X + RunW) * 0.5),
					static_cast<float>(RunTop + RunLineH * RunLines.Num() + (S.AfterSent == 0 ? 34.0 : 0.0))));
			}
		}
		if (!bAway)
		{
			CardsH = PaintGeneral(Geometry, OutDrawElements, LayerId);
		}
		else
		{
			// (nothing of it to press or to point at; as it comes back its names are laid afresh)
			HoverBlock = -1;
			TagBoxes.Reset();
			FoldBoxes.Reset();
			Folds.Reset();
			HoverCorps = -1;
			Tags.Reset();
			TagsAt = TagsFrom = -1.0;
			MapFrame = LandFieldMap::Frame();
		}
		// (his screen's layers: 0 to 17 its field, bars and cards, 18 to 30 the map of the field, 31 and 32 the plate of
		// the unit under the pointer)
		LayerId += 33;
	}
	else
	{
		// (away from his screen, the film or a card up: no plate left over for when he comes back, till the pointer moves;
		// and no map of the field to press)
		HoverBlock = -1;
		TagBoxes.Reset();
		FoldBoxes.Reset();
		Folds.Reset();
		HoverCorps = -1;
		Tags.Reset();
		TagsAt = TagsFrom = -1.0;
		MapFrame = LandFieldMap::Frame();
	}

	// ---- The top bar: the battle's name and place at the left, the clock at the right, the bar in the middle. ----
	const double BarH = 66.0;
	Fill(0.0, 0.0, Size.X, BarH, Leather, 0);
	Fill(0.0, BarH, Size.X, 1.0, Brass, 1);
	LastTopShare = Size.Y > 0.0 ? FMath::Clamp((BarH + 1.0) / Size.Y, 0.0, 0.5) : 0.0;
	{
		// (a long name on a narrow window, "The hedgerows of Maine" at 1,441 wide, ran under the left flag of the tug of
		// war: written smaller till it ends clear of it, and cut short with three points where the smallest is too long)
		const double NameRoom = Size.X * 0.5 - 190.0 - 10.0 - 27.0 - 12.0 - 22.0;
		FString Name = Wide(W.Title);
		float NameSize = 16.0f;
		while (NameSize > 11.0f && WideOf(Name, Serif(TEXT("Bold"), NameSize)) > NameRoom)
		{
			NameSize -= 1.0f;
		}
		const FSlateFontInfo NameFace = Serif(TEXT("Bold"), NameSize);
		if (WideOf(Name, NameFace) > NameRoom)
		{
			while (Name.Len() > 1 && WideOf(Name + TEXT("..."), NameFace) > NameRoom)
			{
				Name.LeftChopInline(1);
			}
			Name = Name.TrimEnd() + TEXT("...");
		}
		Write(Name, 22.0, 9.0 + 0.7 * (16.0 - NameSize), NameFace, Cream, 2);
	}
	Write(Wide(W.Place.empty() ? W.Date : W.Place + ", " + W.Date), 22.0, 36.0, Typed(10.0f), Muted, 2);
	{
		const FString Clock = Wide(W.Clock);
		const FSlateFontInfo ClockFace = Typed(16.0f, true);
		Write(Clock, Size.X - 22.0 - WideOf(Clock, ClockFace), 12.0, ClockFace, Cream, 2);
		if (bGeneral && !S.bCard && S.SpeedNow <= 0.0 && !S.General.Clipboard.Deploying() && !AfterAsking(&S) && !bDecided)
		{
			// (said in a word beside the clock that stands: a tint on one button was all there was to see; the land testers, 26
			// December 2026)
			const FString Stands = TEXT("PAUSED");
			const FSlateFontInfo StandsFace = Typed(13.0f, true, 60);
			Write(Stands, Size.X - 22.0 - WideOf(Clock, ClockFace) - 14.0 - WideOf(Stands, StandsFace), 14.5, StandsFace, Amber, 2);
		}
		if (bGeneral && bControlsOnTop)
		{
			// (his PAUSE, x1, x2, x4 and FILM under the clock, each with its key's cap; the lit one says the pace, so no
			// small "x1" besides)
			double X = Size.X - 22.0 - TopsW + 5.0;
			const double Y = 36.0, Ht = 24.0;
			for (const FTop& P : Tops)
			{
				const double Wd = TopWidth(P);
				if (!P.Action[0])
				{
					// (the pace keys' mark: small and muted, words only)
					Write(P.Label, X + 1.0, Y + 4.0, TopFace, Muted, 5);
					X += Wd + 5.0;
					continue;
				}
				const FLinearColor Ink = P.bLit ? DeskInk : Cream, Ground = P.bLit ? FLinearColor(Brass.R, Brass.G, Brass.B, 1.0f) : Leather;
				Fill(X, Y, Wd, Ht, Brass, 3);
				Fill(X + 1.0, Y + 1.0, Wd - 2.0, Ht - 2.0, Ground, 4);
				const double LabelW = WideOf(P.Label, TopFace);
				Write(P.Label, X + 9.0, Y + 4.0, TopFace, Ink, 5);
				if (P.Key[0])
				{
					const double CapX = X + 9.0 + LabelW + 7.0, CapW = WideOf(P.Key, TopCapFace) + 9.0;
					Fill(CapX, Y + 4.0, CapW, Ht - 8.0, Ink * FLinearColor(1.0f, 1.0f, 1.0f, 0.7f), 5);
					Fill(CapX + 1.0, Y + 5.0, CapW - 2.0, Ht - 10.0, Ground, 6);
					Write(P.Key, CapX + 4.5, Y + 4.0, TopCapFace, Ink, 7);
				}
				Buttons.Add({ FSlateRect(static_cast<float>(X), static_cast<float>(Y), static_cast<float>(X + Wd), static_cast<float>(Y + Ht)), P.Action });
				X += Wd + 5.0;
			}
		}
		else if (!bGeneral && !S.bCard)
		{
			// (PAUSED, never HELD, which beside a defeat read as "you held"; and with the result's card up no pace at all)
			const FString Pace = S.SpeedNow <= 0.0 ? FString(TEXT("PAUSED")) : FString::Printf(TEXT("x%s"), *FString::SanitizeFloat(S.SpeedNow, 0));
			const FSlateFontInfo PaceFace = SmallCaps();
			Write(Pace, Size.X - 22.0 - WideOf(Pace, PaceFace), 38.0, PaceFace, S.SpeedNow <= 0.0 ? Amber : Muted, 2);
		}
	}
	{
		// The tug of war: his colour from his flag, the enemy's from theirs, meeting at the knot with the card's small
		// gap; a pale mark at the middle (level). No ticks, no words. His flag on the left, whichever side he plays (the
		// desk's knot and bars are read from his side: SCREEN-2).
		const double Mid = Size.X * 0.5, BW = 380.0, BX = Mid - BW * 0.5, BY = bClear ? 9.0 : 12.0, BH = 10.0;
		const double FlagW = 27.0, FlagH = 18.0;
		// (while he only watches and an army is near breaking, or the last minute runs, this middle of the bar stands by itself
		// on a plate of its own: the rest of his screen is away)
		if (const float Keeps = bClear && bGeneral && !S.bCard ? static_cast<float>(S.Rest.Keeps()) : Stays; Keeps > Stays)
		{
			Shade = Keeps * (1.0f - Stays);
			const LandHudWords::Aim Stands = LandHudWords::AimAt(S.Rec, S.Battle, S.General.bAllBack, W.BreakOwn, W.BreakEnemy);
			const double PlateW = FMath::Max(BW + 2.0 * (FlagW + 10.0), WideOf(Wide(Stands.Line()), Typed(11.5f, true, 20))) + 32.0;
			Fill(Mid - PlateW * 0.5, 0.0, PlateW, BarH, Leather, 0);
			Fill(Mid - PlateW * 0.5, BarH, PlateW, 1.0, Brass, 1);
			Shade = Keeps;
		}
		Flag(W.Own, BX - FlagW - 10.0, BY + BH * 0.5 - FlagH * 0.5, FlagW, FlagH, 2);
		Flag(1 - W.Own, BX + BW + 10.0, BY + BH * 0.5 - FlagH * 0.5, FlagW, FlagH, 2);
		const double Knot = BW * FMath::Clamp(W.Knot, 0.0, 1.0);
		const double Gap = 2.0;
		Fill(BX, BY, FMath::Max(0.0, Knot - Gap * 0.5), BH, Brass, 3);
		Fill(BX + Knot + Gap * 0.5, BY, FMath::Max(0.0, BW - Knot - Gap * 0.5), BH, Slate, 3);
		Fill(Mid - 1.0, BY - 3.0, 2.0, BH + 6.0, Cream * FLinearColor(1.0f, 1.0f, 1.0f, 0.6f), 4);
		// HOW NEAR TO BREAKING OFF: one bar a side, no numbers; his own amber past three quarters.
		// (the plainer screen: its words between the two bars, and what wins the battle under them)
		// (a question, as at sea: NEAR BREAKING stood there from the first second, between two empty bars)
		const double HY = bClear ? BY + 19.0 : BY + 22.0, HalfW = bClear ? 114.0 : 150.0;
		Centred(bClear ? TEXT("WHO BREAKS FIRST") : TEXT("HOW NEAR TO BREAKING OFF"), Mid, bClear ? HY - 5.0 : HY + 8.0, SmallCaps(), Muted, 2);
		Fill(BX, HY, HalfW, 6.0, Track, 2);
		Fill(BX + HalfW * (1.0 - FMath::Clamp(W.BreakOwn, 0.0, 1.0)), HY, HalfW * FMath::Clamp(W.BreakOwn, 0.0, 1.0), 6.0, W.BreakOwn >= LandHudWords::NearAt ? Amber : bClear ? Brass : Cream, 3);
		Fill(BX + BW - HalfW, HY, HalfW, 6.0, Track, 2);
		Fill(BX + BW - HalfW, HY, HalfW * FMath::Clamp(W.BreakEnemy, 0.0, 1.0), 6.0, bClear ? Slate : Paper, 3);
		if (bClear)
		{
			const LandHudWords::Aim Now = LandHudWords::AimAt(S.Rec, S.Battle, S.General.bAllBack, W.BreakOwn, W.BreakEnemy);
			// (how it ended a little larger: it is the battle's last word before the card)
			Centred(Wide(Now.Line()), Mid, HY + (Now.Won != 0 ? 11.0 : 13.0), Typed(Now.Won != 0 ? 13.0f : 11.5f, true, 20), Now.bLast || Now.bNear || Now.Won < 0 ? Amber : BrightBrass, 2);
			// (the pointer on the bars: what they say, in two sentences on paper under the bar)
			if (bGeneral && GeneralHeld < 0 && !AfterAsking(&S) && !S.General.bAllBackAsk && HoverAt.Y >= 0.0 && HoverAt.Y < BarH && FMath::Abs(HoverAt.X - Mid) <= BW * 0.5 + 38.0)
			{
				const FSlateFontInfo SaidFace = Serif(TEXT("Regular"), 13.0f);
				const FString Says = TEXT("The wide bar is the battle so far: brass is your army, gray is theirs, and the longer side is doing better. The two thin bars fill as each army nears breaking. When theirs is full they give up the field and you have won. When yours is full, you have lost it.");
				const float Shown = HintShown(Says);
				const TArray<FString> Said = Shown > 0.0f ? Wrap(Says, SaidFace, 520.0) : TArray<FString>();
				double SaidW = 0.0;
				for (const FString& Each : Said)
				{
					SaidW = FMath::Max(SaidW, WideOf(Each, SaidFace));
				}
				const double PX = Mid - SaidW * 0.5 - 12.0, PY = BarH + 8.0, PH = 14.0 + 20.0 * Said.Num();
				if (Said.Num() > 0)
				{
					Fill(PX - 1.0, PY - 1.0, SaidW + 26.0, PH + 2.0, SaidInk(Brass, Shown), 12);
					Fill(PX, PY, SaidW + 24.0, PH, SaidInk(Paper, Shown), 12);
				}
				for (int32 K = 0; K < Said.Num(); ++K)
				{
					Write(Said[K], PX + 12.0, PY + 6.0 + 20.0 * K, SaidFace, SaidInk(DeskInk, Shown), 13);
				}
			}
		}
	}

	// ---- The dispatches: bottom left, the newest last, fading as they age. A long one wraps short of the strip's buttons
	// (the second cut's after card: the breaking line ran off the screen's right edge); none under the after card, which
	// says it all. ----
	Shade = ShotSeen;
	if (!S.bCard && !bAway)
	{
		const FSlateFontInfo Face = Typed(10.0f);
		TArray<TArray<FString>> Pieces;
		int32 Rows = 0;
		for (const LandDesk::Line& L : NewsUp)
		{
			Pieces.Add(NewsRows(L.Text, Face));
			Rows += Pieces.Last().Num();
		}
		double DY = Size.Y - 60.0 - CardsH - 20.0 * Rows;
		if (bGeneral)
		{
			// (his screen: on the desk strip under the title band, one fixed place, the newest at the top, three lines at most,
			// the older fading; the foot is the cards' alone: the UI director, 18:26Z)
			double NY = BarH + 4.0;
			int32 Shown = 0;
			for (int32 K = Pieces.Num() - 1; K >= 0 && Shown < GeneralStripLines; --K)
			{
				if (bMiddle && Shown > 0 && Shown + Pieces[K].Num() > GeneralStripLines)
				{
					break;
				}
				const LandDesk::Line& L = NewsUp[static_cast<size_t>(K)];
				const float Fade = static_cast<float>(FMath::Clamp(1.0 - (L.Age - 0.7) / 0.3, 0.0, 1.0)) * (Shown == 0 ? 1.0f : Shown == 1 ? 0.8f : 0.6f);
				for (const FString& Text : Pieces[K])
				{
					if (Shown >= GeneralStripLines)
					{
						break;
					}
					if (Fade > 0.0f)
					{
						Fill(18.0, NY, WideOf(Text, Face) + 16.0, 19.0, Leather * FLinearColor(1.0f, 1.0f, 1.0f, 0.88f * Fade), 2);
						Write(Text, 26.0, NY + 1.0, Face, (L.Side == W.Own ? Cream : Paper) * FLinearColor(1.0f, 1.0f, 1.0f, Fade), 3);
					}
					NY += GeneralStripLineH;
					++Shown;
				}
			}
			Pieces.Reset();
		}
		for (int32 K = 0; K < Pieces.Num(); ++K)
		{
			const LandDesk::Line& L = NewsUp[static_cast<size_t>(K)];
			const float Fade = static_cast<float>(FMath::Clamp(1.0 - (L.Age - 0.7) / 0.3, 0.0, 1.0));
			for (const FString& Text : Pieces[K])
			{
				if (Fade > 0.0f)
				{
					const FLinearColor Ink = (L.Side == W.Own ? Cream : Paper) * FLinearColor(1.0f, 1.0f, 1.0f, Fade);
					Fill(18.0, DY - 2.0, WideOf(Text, Face) + 12.0, 19.0, FLinearColor(0.02f, 0.015f, 0.01f, 0.5f * Fade), 2);
					Write(Text, 24.0, DY, Face, Ink, 3);
				}
				DY += 20.0;
			}
		}
	}

	// ---- What is happening, or that nothing is (release 2, `nextmoment`): amber where a unit of his is in trouble. This and
	// the next stay where his screen has stepped aside: they are what may need him. ----
	Shade = static_cast<float>(1.0 - Away);
	if (MomentW > 0.0)
	{
		const FLinearColor Edge = bMomentTrouble ? Amber : Brass, Ink = S.MomentHere >= 0 ? Cream : Muted;
		Fill(MomentBox.Left, MomentBox.Top, MomentW, 28.0, Edge, 8);
		Fill(MomentBox.Left + 1.0, MomentBox.Top + 1.0, MomentW - 2.0, 26.0, Leather, 9);
		if (bMomentTrouble)
		{
			Fill(MomentBox.Left + 1.0, MomentBox.Top + 1.0, 4.0, 26.0, Amber, 10);
		}
		Write(MomentWords, MomentBox.Left + 14.0, MomentBox.Top + 5.0, MomentFace, Ink, 10);
		const double CapX = MomentBox.Right - 10.0 - MomentCapW;
		Write(MomentDoes, CapX - 8.0 - MomentDoesW, MomentBox.Top + 5.0, MomentFace, BrightBrass, 10);
		Fill(CapX, MomentBox.Top + 5.0, MomentCapW, 18.0, Ink * FLinearColor(1.0f, 1.0f, 1.0f, 0.7f), 10);
		Fill(CapX + 1.0, MomentBox.Top + 6.0, MomentCapW - 2.0, 16.0, Leather, 11);
		Write(TEXT("N"), CapX + 5.5, MomentBox.Top + 5.0, TopCapFace, Ink, 12);
		Buttons.Add({ MomentBox, TEXT("general:moment") });
	}

	// ---- An opening his chief of staff points out (release 2, `opening`): the order, why, and the key that gives it; a line
	// along its foot runs out with its time. A press on the words shows him the unit first. ----
	if (OpeningW > 0.0)
	{
		const double KeyX = OpeningBox.Right - OpeningKeyW, CapX = OpeningBox.Right - 12.0 - OpeningCapW, CapY = OpeningTop + 23.0;
		Fill(OpeningBox.Left, OpeningTop, OpeningW, OpeningH, BrightBrass, 8);
		Fill(OpeningBox.Left + 1.0, OpeningTop + 1.0, OpeningW - 2.0, OpeningH - 2.0, Leather, 9);
		Fill(KeyX, OpeningTop + 1.0, OpeningKeyW - 1.0, OpeningH - 2.0, Brass * FLinearColor(1.0f, 1.0f, 1.0f, 0.22f), 10);
		Write(OpeningTag, OpeningBox.Left + 14.0, OpeningTop + 5.0, OpeningTagFace, Brass, 10);
		Write(OpeningWords, OpeningBox.Left + 14.0, OpeningTop + 19.0, MomentFace, Cream, 10);
		Write(OpeningWhy, OpeningBox.Left + 14.0, OpeningTop + 38.0, OpeningWhyFace, Paper, 10);
		Write(OpeningDoes, KeyX + 12.0, CapY, MomentFace, BrightBrass, 11);
		Fill(CapX, CapY, OpeningCapW, 18.0, Cream * FLinearColor(1.0f, 1.0f, 1.0f, 0.7f), 11);
		Fill(CapX + 1.0, CapY + 1.0, OpeningCapW - 2.0, 16.0, Leather, 12);
		Write(TEXT("Y"), CapX + 5.5, CapY, TopCapFace, Cream, 13);
		// (never narrower than a pixel: a box of no width is no box)
		Fill(OpeningBox.Left + 1.0, OpeningTop + OpeningH - 3.0, FMath::Max(1.0, (OpeningW - 2.0) * S.Opening.Left(S.Battle)), 2.0, BrightBrass, 12);
		Buttons.Add({ FSlateRect(static_cast<float>(KeyX), OpeningBox.Top, OpeningBox.Right, OpeningBox.Bottom), TEXT("general:opening") });
		Buttons.Add({ FSlateRect(OpeningBox.Left, OpeningBox.Top, static_cast<float>(KeyX), OpeningBox.Bottom), TEXT("general:opening:show") });
	}

	Shade = ShotSeen;

	// ---- A short note in the middle (the shot held, the camera let go). ----
	if (!S.Note.empty() && !bAway)
	{
		const FString Said = Wide(S.Note);
		const FSlateFontInfo SaidFace = Typed(10.5f, true);
		const double X = Size.X * 0.5 - WideOf(Said, SaidFace) * 0.5;
		Fill(X - 6.0, Size.Y - 94.0 - CardsH, WideOf(Said, SaidFace) + 12.0, 20.0, Plate, 6);
		Write(Said, X, Size.Y - 92.0 - CardsH, SaidFace, BrightBrass, 7);
	}

	// ---- The battle's first shot filmed: how he takes over, in the note's place, as his screen goes. ----
	if (Away > 0.0)
	{
		const FString Said = TEXT("PRESS ANY KEY TO TAKE COMMAND");
		const FSlateFontInfo SaidFace = Typed(11.0f, true, 30);
		const double Wd = WideOf(Said, SaidFace), X = (Size.X - Wd) * 0.5, Y = Size.Y - 46.0;
		Shade = static_cast<float>(FMath::Clamp(2.0 * Away - 1.0, 0.0, 1.0)); // (never over his cards)
		Fill(X - 14.0, Y - 5.0, Wd + 28.0, 28.0, Plate, 6);
		Write(Said, X, Y, SaidFace, Cream, 7);
		Shade = ShotSeen;
	}

	// ---- His screen has stepped aside for the first time in this battle: how to have it back, in the same place. ----
	if (Stays <= 0.0f && S.Rest.Telling() > 0.0)
	{
		const FString Said = TEXT("MOVE THE MOUSE TO BRING YOUR SCREEN BACK");
		const FSlateFontInfo SaidFace = Typed(11.0f, true, 30);
		const double Wd = WideOf(Said, SaidFace), X = (Size.X - Wd) * 0.5, Y = Size.Y - 46.0;
		Shade = static_cast<float>(S.Rest.Telling());
		Fill(X - 14.0, Y - 5.0, Wd + 28.0, 28.0, Plate, 6);
		Write(Said, X, Y, SaidFace, Cream, 7);
		Shade = ShotSeen;
	}

	// ---- (Camera specials, release 2, -TheaterLandNickCard) A corps' earned name on the picture while the film holds
	// on its first kill: low on the left, in quotes, old gold on a dark scroll with brass edges, as the map letters it over
	// the flag; up in a quarter second, down as the shot is left. ----
	{
		const FString* Earned = S.Pose.Card >= 0 && !bGeneral ? S.NickOfBlock.Find(S.Pose.Card) : nullptr;
		if (!Earned || Earned->IsEmpty())
		{
			CardUp = -1;
		}
		else
		{
			if (CardUp != S.Pose.Card)
			{
				CardUp = S.Pose.Card;
				CardSince = S.Real;
			}
			const float Up = static_cast<float>(FMath::Clamp((S.Real - CardSince) / 0.25, 0.0, 1.0));
			const FString Said = FString::Printf(TEXT("\u201C%s\u201D"), **Earned);
			const FSlateFontInfo NameFace = Serif(TEXT("Bold"), 22.0f);
			const double Wd = WideOf(Said, NameFace) + 36.0, Ht = 40.0;
			const double X = FMath::Max(24.0, Size.X * 0.07), Y = Size.Y - 150.0 - CardsH - Ht;
			const FLinearColor Fade(1.0f, 1.0f, 1.0f, Up);
			Fill(X, Y, Wd, Ht, Brass * Fade, 8);
			Fill(X + 1.0, Y + 1.0, Wd - 2.0, Ht - 2.0, Leather * FLinearColor(1.0f, 1.0f, 1.0f, 0.92f * Up), 9);
			Fill(X + 4.0, Y + 4.0, Wd - 8.0, 1.0, Brass * FLinearColor(1.0f, 1.0f, 1.0f, 0.6f * Up), 10);
			Fill(X + 4.0, Y + Ht - 5.0, Wd - 8.0, 1.0, Brass * FLinearColor(1.0f, 1.0f, 1.0f, 0.6f * Up), 10);
			Write(Said, X + 18.0, Y + 6.0, NameFace, BrightBrass * Fade, 11);
		}
	}

	// ---- The strip, bottom right: the speeds, a new shot, this shot held (and, the film over a battle of his, the map
	// again). The general's own bar stands there instead while his map is up. ----
	if (!S.bCard && !bGeneral)
	{
		const FSlateFontInfo Face = Typed(10.0f, true, 30);
		const TCHAR* Labels[] = { TEXT("II"), TEXT("\u00D71"), TEXT("\u00D72"), TEXT("\u00D74"), TEXT("NEW SHOT"), TEXT("HOLD SHOT"), TEXT("LEAVE THE FILM  ESC") };
		const TCHAR* Actions[] = { TEXT("speed:0"), TEXT("speed:1"), TEXT("speed:2"), TEXT("speed:4"), TEXT("cut"), TEXT("hold"), TEXT("general:map") };
		const int32 Count = S.General.bOn ? 7 : 6;
		double Whole = 0.0;
		for (int32 K = 0; K < Count; ++K)
		{
			Whole += WideOf(Labels[K], Face) + 28.0;
		}
		double X = Size.X - 22.0 - Whole;
		const double Y = Size.Y - 44.0;
		for (int32 K = 0; K < Count; ++K)
		{
			const bool bLit = (K == 0 && S.SpeedNow <= 0.0) || (K >= 1 && K <= 3 && !S.bOwnSpeed && FMath::IsNearlyEqual(S.Speed, K == 1 ? 1.0 : K == 2 ? 2.0 : 4.0))
				|| (K == 5 && Scene->IsShotHeld());
			X = Button(Labels[K], Actions[K], X, Y, bLit, 8);
		}
	}

	// ---- Field notes (release 2, -TheaterFieldNotes; FieldNotes.h): FIRST COMMAND's staff note carried onto his screen,
	// one at a time, with the art director's look of it (first-hour-look-brief.md: the paper, the clip, the head row,
	// the heading, the sentences, the deed line, DONE, the brass corners). Home: the left edge under the dispatches; the
	// right edge where it would lie on a unit in hand or on the thing it points at. Never over a question or the after
	// card (the desk holds it then). ----
	if (bGeneral && !S.General.bAllBackAsk && !S.bCard && !bAway)
	{
		PaintFieldNote(Geometry, OutDrawElements, LayerId, BarH);
	}

	// ---- The chief of staff's whisper (release 2, -TheaterStaffWhisper; StaffWhisper.h): one quiet line about the unit
	// in his hand, low on the left above his cards, CHIEF OF STAFF in brass before it and QUIET after it; in for a
	// quarter second, out over its last half. The desk holds it under a question or the after card, and takes it away for
	// a staff note. ----
	if (bGeneral && !S.General.bAllBackAsk && !S.bCard && !bAway && S.WhisperDesk.Showing() && S.WhisperDesk.Now().bShown && !S.WhisperDesk.Now().bHeld)
	{
		const StaffWhisper::Up& Whisper = S.WhisperDesk.Now();
		const float Fade = static_cast<float>(FMath::Clamp(FMath::Min(Whisper.Age / 0.25, (StaffWhisper::Desk::Stays - Whisper.Age) / StaffWhisper::Desk::Fades), 0.0, 1.0));
		// (its words at the staff note's own body size, Serif Regular 15 on 22: one staff speaking in one hand)
		const FSlateFontInfo TagFace = Typed(9.0f, true, 120), SaidFace = Serif(TEXT("Regular"), 15.0f), QuietFace = Typed(9.0f, true, 60);
		const FString Head = Wide(S.WhisperDesk.TheWords().Label.empty() ? std::string("CHIEF OF STAFF") : S.WhisperDesk.TheWords().Label);
		const FString Quiet = TEXT("QUIET");
		const double HeadW = WideOf(Head, TagFace), QuietW = WideOf(Quiet, QuietFace);
		const double Room = FMath::Clamp(Size.X - 300.0 - HeadW - QuietW, 240.0, 820.0);
		const TArray<FString> Said = Wrap(Wide(Whisper.Text), SaidFace, Room);
		double SaidW = 0.0;
		for (const FString& Line : Said)
		{
			SaidW = FMath::Max(SaidW, WideOf(Line, SaidFace));
		}
		const double LineH = 22.0, X = 18.0, PlateH = 10.0 + LineH * Said.Num();
		const double Y = Size.Y - CardsH - 10.0 - PlateH;
		const FLinearColor Seen(1.0f, 1.0f, 1.0f, Fade);
		Fill(X, Y, 12.0 + HeadW + 12.0 + SaidW + 16.0 + QuietW + 12.0, PlateH, Plate * FLinearColor(1.0f, 1.0f, 1.0f, Fade), 6);
		Fill(X, Y, 3.0, PlateH, Brass * Seen, 7);
		Write(Head, X + 12.0, Y + 10.0, TagFace, Brass * Seen, 7);
		for (int32 K = 0; K < Said.Num(); ++K)
		{
			Write(Said[K], X + 12.0 + HeadW + 12.0, Y + 5.0 + LineH * K, SaidFace, Cream * Seen, 7);
		}
		const double QX = X + 12.0 + HeadW + 12.0 + SaidW + 16.0;
		Write(Quiet, QX, Y + 10.0, QuietFace, Muted * Seen, 7);
		Buttons.Add({ FSlateRect(static_cast<float>(QX - 6.0), static_cast<float>(Y), static_cast<float>(QX + QuietW + 6.0), static_cast<float>(Y + PlateH)), FString(TEXT("notes:quiet")) });
	}

	Shade = 1.0f; // (the questions and the after card)
	// ---- ALL FALL BACK's question (release 1.5; Brian, 23 November 14:47Z): asked once, in the middle of the screen;
	// ALL FALL BACK (Y) gives the order, KEEP FIGHTING (N or Esc) takes the question away. The lit button is the one that
	// fights on, here as in the air and at sea: here alone it was the retreat (the screens' tester, 26 December 2026). ----
	if (bGeneral && S.General.bAllBackAsk && !S.General.bAllBack && !S.bCard && !AfterAsking(&S))
	{
		const FSlateFontInfo HeadFace = Serif(TEXT("Bold"), 17.0f), LineFace = Typed(10.0f);
		const double QW = FMath::Min(520.0, FMath::Max(300.0, Size.X - 40.0)), Inner = QW - 44.0;
		const TArray<FString> Lines = Wrap(TEXT("Every unit of yours goes back behind the ground it started from, under fire as it goes, and takes no new orders. When the last is out, the battle ends as your retreat. An army too badly hurt breaks on the way."), LineFace, Inner);
		// (what each answer comes to, side by side: it said his army "lives to fight another day", and mostly it did not)
		const LandHudWords::Odds Say = LandHudWords::BackOdds(S.Words.BreakOwn, S.Words.BreakEnemy, S.Rec.Me == 0);
		const FString Ways[][2] = { { TEXT("IF YOU FALL BACK"), Wide(Say.Away) }, { TEXT("IF YOU FIGHT ON"), Wide(Say.Win) } };
		const FSlateFontInfo WayFace = Typed(9.0f), OddsFace = Typed(10.0f, true);
		const double WayW = FMath::Max(WideOf(Ways[0][0], WayFace), WideOf(Ways[1][0], WayFace)) + 14.0;
		const int32 WayRows = Say.Win.empty() ? 1 : 2;
		const double QH = 22.0 + 30.0 + 18.0 * Lines.Num() + 10.0 + 20.0 * WayRows + 16.0 + 26.0 + 22.0;
		const double QX = (Size.X - QW) * 0.5, QY = FMath::Max(BarH + 20.0, (Size.Y - QH) * 0.5);
		Fill(QX - 1.0, QY - 1.0, QW + 2.0, QH + 2.0, Brass, 14);
		Fill(QX, QY, QW, QH, Paper, 15);
		double QLine = QY + 18.0;
		Write(TEXT("Fall back with the whole army?"), QX + 22.0, QLine, HeadFace, DeskInk, 16);
		QLine += 34.0;
		for (const FString& Each : Lines)
		{
			Write(Each, QX + 22.0, QLine, LineFace, DeskInk, 16);
			QLine += 18.0;
		}
		QLine += 10.0;
		for (int32 K = 0; K < WayRows; ++K)
		{
			Write(Ways[K][0], QX + 22.0, QLine + 1.0, WayFace, InkSoft, 16);
			Write(Ways[K][1], QX + 22.0 + WayW, QLine, OddsFace, DeskInk, 16);
			QLine += 20.0;
		}
		QLine += 16.0;
		const double Next = Button(TEXT("KEEP FIGHTING  N"), TEXT("general:allback:no"), QX + 22.0, QLine, true, 16);
		Button(TEXT("ALL FALL BACK  Y"), TEXT("general:allback:yes"), Next, QLine, false, 16);
	}

	// ---- After the break (release 2, the battle rule `pursue`; Brian, 26 November 2026, 03:53Z: "if the enemy retreats, i
	// have the option to continue on with the battle or end it"). The player who won is asked in the middle of the screen,
	// as ALL FALL BACK's question is, once the clock shown has come up to the break, and it stands until he answers. While
	// a pursuit runs, one line under the title band says so and how long it can last, with the button that ends it: his
	// own pursuit or the enemy's, fought out at once. The words were the UI director's (26 November, 13:32Z and 18:12Z;
	// battle-pursue-UI-MARKS.md). Since 26 December END THE BATTLE lets nobody go: his staff leads the chase, fought out at
	// once and unseen (`skipchase`). Over 60 won battles handed to the campaign, ending without it cost the enemy a tenth
	// less, never his own side more, and gave him nothing (the land testers, SCREENS8-2); so Enter may answer it.
	// ----
	if (AfterAsking(&S))
	{
		const FSlateFontInfo HeadFace = Serif(TEXT("Bold"), 17.0f), LineFace = Typed(10.0f);
		const double QW = FMath::Min(520.0, FMath::Max(300.0, Size.X - 40.0)), Inner = QW - 44.0;
		const FString Head = Wide(LandHudWords::BreakHead(S.Rec));
		const TArray<FString> Lines = Wrap(TEXT("Lead the chase yourself, or end the battle now. If you end it, your staff leads the chase and you see the result at once. The clock stands until you choose."), LineFace, Inner);
		const double QH = 22.0 + 30.0 + 18.0 * Lines.Num() + 16.0 + 26.0 + 22.0;
		const double QX = (Size.X - QW) * 0.5, QY = FMath::Max(BarH + 20.0, (Size.Y - QH) * 0.5);
		Fill(QX - 1.0, QY - 1.0, QW + 2.0, QH + 2.0, Brass, 14);
		Fill(QX, QY, QW, QH, Paper, 15);
		double QLine = QY + 18.0;
		Write(Head, QX + 22.0, QLine, HeadFace, DeskInk, 16);
		QLine += 34.0;
		for (const FString& Each : Lines)
		{
			Write(Each, QX + 22.0, QLine, LineFace, DeskInk, 16);
			QLine += 18.0;
		}
		QLine += 16.0;
		const double Next = Button(TEXT("CHASE THEM  P"), TEXT("general:pursue"), QX + 22.0, QLine, true, 16);
		Button(TEXT("END THE BATTLE  ENTER"), TEXT("general:skipchase"), Next, QLine, false, 16);
	}
	else if (bRunning)
	{
		double RunY = RunTop;
		for (const FString& Each : RunLines)
		{
			const double RunW = WideOf(Each, RunFace);
			Fill(Size.X * 0.5 - RunW * 0.5 - 10.0, RunY, RunW + 20.0, RunLineH, Plate, 6);
			Write(Each, Size.X * 0.5 - RunW * 0.5, RunY + 3.0, RunFace, BrightBrass, 7);
			RunY += RunLineH;
		}
		if (S.AfterSent == 0)
		{
			Button(RunEnd, bHisPursuit ? TEXT("general:skipchase") : TEXT("general:endbattle"), (Size.X - RunEndW) * 0.5, RunY + 6.0, false, 8);
		}
	}

	// ---- (SCREEN-4) A live battle that has stopped coming through: the way on, asked in the middle of the screen as ALL
	// FALL BACK's question is (his staff finish it, ENTER; or he leaves it, ESC); where the rules' own result is there,
	// back with it. ----
	if (S.Stalled > 0 && !S.bCard)
	{
		const FSlateFontInfo HeadFace = Serif(TEXT("Bold"), 17.0f), LineFace = Typed(10.0f);
		const double QW = FMath::Min(520.0, FMath::Max(300.0, Size.X - 40.0)), Inner = QW - 44.0;
		const TCHAR* Head = S.Stalled == 2 ? TEXT("The battle is over") : TEXT("Something went wrong in this battle");
		const TCHAR* Said = S.Stalled == 1
			? TEXT("It has not moved for half a minute. Your staff can finish it for you on the odds as they stand, or you can leave it: nothing is lost, and your armies are where they were.")
			: S.Stalled == 2 ? TEXT("Its last moments could not be shown, but its result stands.")
			: TEXT("It has not moved for half a minute and can't be finished. Leave it: nothing is lost, and your armies are where they were.");
		const TArray<FString> Lines = Wrap(Said, LineFace, Inner);
		const double QH = 22.0 + 30.0 + 18.0 * Lines.Num() + 16.0 + 26.0 + 22.0;
		const double QX = (Size.X - QW) * 0.5, QY = FMath::Max(BarH + 20.0, (Size.Y - QH) * 0.5);
		Fill(QX - 1.0, QY - 1.0, QW + 2.0, QH + 2.0, Brass, 14);
		Fill(QX, QY, QW, QH, Paper, 15);
		double QLine = QY + 18.0;
		Write(Head, QX + 22.0, QLine, HeadFace, DeskInk, 16);
		QLine += 34.0;
		for (const FString& Each : Lines)
		{
			Write(Each, QX + 22.0, QLine, LineFace, DeskInk, 16);
			QLine += 18.0;
		}
		QLine += 16.0;
		if (S.Stalled == 1)
		{
			const double Next = Button(TEXT("HAND TO THE STAFF  ENTER"), TEXT("stall:staff"), QX + 22.0, QLine, true, 16);
			Button(TEXT("LEAVE IT  ESC"), TEXT("stall:leave"), Next, QLine, false, 16);
		}
		else
		{
			Button(S.Stalled == 2 ? TEXT("BACK WITH THE RESULT  ENTER") : TEXT("BACK TO THE MAP  ESC"), TEXT("stall:leave"), QX + 22.0, QLine, true, 16);
		}
	}

	// ---- The after card: the result's stamp, the battle's name, its lines, CONTINUE (and, release 2, REPLAY MAP). The
	// replay map, open, lies over it in its place. ----
	const bool bReplayOpen = S.bCard && S.Replay.IsOpen() && Scene->ReplayShown();
	if (bReplayOpen)
	{
		PaintReplay(Geometry, OutDrawElements, LayerId);
	}
	if (S.bCard && !bReplayOpen)
	{
		const FSlateFontInfo TitleFace = Serif(TEXT("Bold"), 21.0f), LineFace = Typed(10.0f);
		const FString Title = Wide(S.Rec.Title);
		// (a column of about 70 characters, centred, a line's space between paragraphs)
		const double Room = WideOf(FString::ChrN(70, TCHAR('n')), LineFace);
		// (the plainer screen, release 2: the day in numbers, his units and one thing to do better, under the verdict)
		if (bClear && !bDayRead)
		{
			const bool bAttacks = FLandLive::RuleNow(TEXT("nexttime"));
			const LandOdds::Ledger::Went Met = [&S](const std::vector<int>& Hand, int Foe, double Since) { return LandHudWords::Met(S.Rec, Hand, Foe, Since); };
			Today = LandHudWords::DayOf(S.Rec, bAttacks ? S.General.Attacks.Sent(Met) : 0, bAttacks ? S.General.Attacks.Bad(Met) : 0);
			bDayRead = true;
		}
		const bool bDay = bClear && Today.bShow;
		// (the verdict as a stamp in the kit's brass, never a box where a close button goes; "Close" read as "shut this",
		// so a close result is a narrow one: the UI director, 18:26Z)
		const FString Stamp = Wide(LandHudWords::Verdict(W.Level, bDay ? Today : LandHudWords::Day()));
		const FSlateFontInfo StampFace = Typed(12.0f, true, 60);
		const double SW = Stamp.IsEmpty() ? 0.0 : WideOf(Stamp, StampFace) + 26.0;
		const double CW = FMath::Min((bDay ? FMath::Max(Room, 700.0) : Room) + 52.0, FMath::Max(360.0, Size.X - 40.0));
		const double Inner = CW - 52.0;
		const TArray<FString> TitleLines = Wrap(Title, TitleFace, Inner);
		TArray<TArray<FString>> Paras;
		int32 LineCount = 0;
		for (const std::string& L : W.After)
		{
			if (bDay && LandHudWords::TellsLossesOnly(L))
			{
				continue;
			}
			Paras.Add(Wrap(Wide(L), LineFace, Inner));
			LineCount += Paras.Last().Num();
		}
		const double StampH = Stamp.IsEmpty() ? 0.0 : 40.0;
		const int32 DayTally = Today.Tanks[0] + Today.Tanks[1] > 0 ? 2 : 1;
		const TArray<FString> BestLines = bDay && !Today.Best.empty() ? Wrap(Wide(Today.Best), LineFace, Inner) : TArray<FString>();
		const TArray<FString> TipLines = bDay && !Today.Tip.empty() ? Wrap(Wide(Today.Tip), LineFace, Inner) : TArray<FString>();
		const double CardH = 18.0 + 16.0 + 28.0 * TitleLines.Num() + 10.0 + StampH + 12.0 + 18.0 + 18.0 * LineCount + 10.0 * FMath::Max(0, Paras.Num() - 1) + 62.0
			+ (!bDay ? 0.0 : 26.0 + 24.0 * DayTally + 12.0 + (BestLines.Num() > 0 ? 4.0 + 18.0 * BestLines.Num() : 0.0) + (TipLines.Num() > 0 ? 28.0 + 18.0 * TipLines.Num() : 0.0) + 8.0);
		// (his units' list as far as the window has the height for it, and a line for the rest: CONTINUE never leaves the screen)
		const double ListRoom = Size.Y - BarH - 24.0 - CardH - 24.0;
		LandHudWords::Roll Listed;
		if (bDay && !Today.Units.empty() && ListRoom >= 21.0)
		{
			Listed = LandHudWords::RollOf(Today, 2 * static_cast<size_t>(ListRoom / 21.0));
			if (!Listed.Rest.empty() && ListRoom >= 42.0)
			{
				Listed = LandHudWords::RollOf(Today, 2 * static_cast<size_t>((ListRoom - 21.0) / 21.0));
			}
		}
		const int32 AllRows = (static_cast<int32>(Listed.Units.size()) + 1) / 2;
		const bool bUnits = AllRows > 0 || !Listed.Rest.empty();
		const double UnitsH = 24.0 + 21.0 * AllRows + (Listed.Rest.empty() ? 0.0 : 21.0);
		const double CH = CardH + (bUnits ? UnitsH : 0.0);
		const double CX = (Size.X - CW) * 0.5, CY = FMath::Max(BarH + 20.0, (Size.Y - CH) * 0.5);
		Fill(0.0, 0.0, Size.X, Size.Y, FLinearColor(0.0f, 0.0f, 0.0f, 0.35f), 20);
		Fill(CX, CY, CW, CH, Paper, 21);
		double CY2 = CY + 18.0;
		Write(TEXT("BATTLE RESULT"), CX + 26.0, CY2, SmallCaps(), InkSoft, 22);
		CY2 += 16.0;
		for (const FString& Piece : TitleLines)
		{
			Write(Piece, CX + 26.0, CY2, TitleFace, DeskInk, 22);
			CY2 += 28.0;
		}
		CY2 += 10.0;
		// (the result in the clerk's ink inside a brass seal's two rings, not red: red is a signal to act, and a result is
		// news that has arrived; the art director on cut 4, by rulings 149(g) and 160)
		if (!Stamp.IsEmpty())
		{
			const double SX = CX + 26.0, SH = 32.0;
			Fill(SX, CY2, SW, SH, Brass, 22);
			Fill(SX + 2.0, CY2 + 2.0, SW - 4.0, SH - 4.0, Paper, 23);
			Fill(SX + 4.0, CY2 + 4.0, SW - 8.0, SH - 8.0, Brass, 23);
			Fill(SX + 5.0, CY2 + 5.0, SW - 10.0, SH - 10.0, Paper, 24);
			Write(Stamp, SX + 13.0, CY2 + 6.0, StampFace, DeskInk, 25);
			CY2 += StampH;
		}
		CY2 += 12.0;
		Write(TEXT("ON THE FIELD"), CX + 26.0, CY2, SmallCaps(), InkSoft, 22);
		CY2 += 18.0;
		for (int32 K = 0; K < Paras.Num(); ++K)
		{
			for (const FString& Each : Paras[K])
			{
				Write(Each, CX + 26.0, CY2, LineFace, DeskInk, 22);
				CY2 += 18.0;
			}
			CY2 += 10.0;
		}
		if (bDay)
		{
			// ---- Both armies, side by side: what each lost, in figures and as a bar filled as far as the loss goes (filled for
			// what was left, 131 of 480 tanks lost looked like three quarters: the MacBook Air's pictures of 25 December). ----
			const FSlateFontInfo LabelFace = Typed(9.5f, true, 30), FigureFace = Typed(11.0f, true);
			const FLinearColor Gone(DeskInk.R, DeskInk.G, DeskInk.B, 0.22f), Cold = Slate;
			const double LabelW = 112.0, ColGap = 24.0, ColW = (Inner - LabelW - ColGap) * 0.5;
			const double Cols[2] = { CX + 26.0 + LabelW, CX + 26.0 + LabelW + ColW + ColGap };
			CY2 += 4.0;
			for (int32 K = 0; K < 2; ++K)
			{
				Flag(K == 0 ? W.Own : 1 - W.Own, Cols[K] + 1.0, CY2 + 1.0, 21.0, 14.0, 22);
				Write(K == 0 ? TEXT("YOU") : TEXT("THE ENEMY"), Cols[K] + 32.0, CY2, LabelFace, InkSoft, 22);
			}
			CY2 += 22.0;
			for (int32 Row = 0; Row < DayTally; ++Row)
			{
				Write(Row == 0 ? TEXT("MEN LOST") : TEXT("TANKS LOST"), CX + 26.0, CY2 + 1.0, LabelFace, InkSoft, 22);
				for (int32 K = 0; K < 2; ++K)
				{
					const int32 Had = Row == 0 ? Today.Men[K] : Today.Tanks[K], LostNow = Row == 0 ? Today.MenLost[K] : Today.TanksLost[K];
					if (Had <= 0)
					{
						Write(TEXT("none here"), Cols[K], CY2, LineFace, InkSoft, 22);
						continue;
					}
					// (the men to the hundred, as the units' plates give them; tanks as they are)
					const int32 Step = Row == 0 && LostNow >= 1000 ? 100 : 1, Of = Row == 0 && Had >= 1000 ? 100 : 1;
					const FString Figure = FText::AsNumber((LostNow + Step / 2) / Step * Step).ToString(), Rest = FString::Printf(TEXT("of %s"), *FText::AsNumber((Had + Of / 2) / Of * Of).ToString());
					Write(Figure, Cols[K], CY2 - 1.0, FigureFace, DeskInk, 22);
					const double At = Cols[K] + FMath::Max(58.0, WideOf(Figure, FigureFace) + 8.0);
					Write(Rest, At, CY2 + 1.0, LineFace, InkSoft, 22);
					// ("210,000 of 1,020,000" is wider than the bars' usual place: its bar begins after it)
					const double BarFrom = FMath::Max(158.0, At - Cols[K] + WideOf(Rest, LineFace) + 10.0);
					const double BarX = Cols[K] + BarFrom, BarW = FMath::Max(0.0, ColW - BarFrom), Share = FMath::Clamp(static_cast<double>(LostNow) / Had, 0.0, 1.0);
					Fill(BarX, CY2 + 4.0, BarW, 9.0, Gone, 22);
					Fill(BarX, CY2 + 4.0, BarW * Share, 9.0, K == 0 ? Brass : Cold, 23);
				}
				CY2 += 24.0;
			}
			CY2 += 12.0;
			// ---- His units, two columns, in his cards' order: the name, what is left of it, how it ended the day. ----
			if (bUnits)
			{
				Write(TEXT("YOUR UNITS"), CX + 26.0, CY2, SmallCaps(), InkSoft, 22);
				CY2 += 18.0;
				const double UnitW = (Inner - ColGap) * 0.5;
				for (int32 K = 0; K < static_cast<int32>(Listed.Units.size()); ++K)
				{
					const LandHudWords::DayUnit& Unit = Today.Units[Listed.Units[static_cast<size_t>(K)]];
					const double UX = CX + 26.0 + (K / AllRows) * (UnitW + ColGap), UY = CY2 + 21.0 * (K % AllRows);
					if (Unit.bBest)
					{
						Fill(UX - 6.0, UY - 2.0, UnitW + 10.0, 20.0, FLinearColor(Brass.R, Brass.G, Brass.B, 0.35f), 22);
					}
					FString Name = Wide(Unit.Name).ToUpper();
					for (const auto& Pair : ShorterUnitWords)
					{
						if (WideOf(Name, LabelFace) > 152.0) Name.ReplaceInline(Pair[0], Pair[1], ESearchCase::CaseSensitive);
					}
					if (WideOf(Name, LabelFace) > 152.0)
					{
						while (Name.Len() > 4 && WideOf(Name + TEXT("..."), LabelFace) > 152.0)
						{
							Name = Name.LeftChop(1);
						}
						Name = Name.TrimEnd() + TEXT("...");
					}
					Write(Name, UX, UY, LabelFace, DeskInk, 23);
					// (what it has left, what this battle cost it, and, fainter, what a corps had lost before it came)
					Fill(UX + 160.0, UY + 4.0, 60.0, 8.0, FLinearColor(DeskInk.R, DeskInk.G, DeskInk.B, 0.08f), 23);
					Fill(UX + 160.0, UY + 4.0, 60.0 * Unit.Came, 8.0, Gone, 23);
					Fill(UX + 160.0, UY + 4.0, 60.0 * Unit.Left, 8.0, Unit.Left < 0.5 * Unit.Came ? Alarm : Brass, 24);
					Write(Wide(Unit.Word), UX + 230.0, UY, Typed(9.5f, Unit.bMarked, 0), Unit.bMarked ? DeskInk : InkSoft, 23);
				}
				CY2 += 21.0 * AllRows;
				if (!Listed.Rest.empty())
				{
					Write(Wide(Listed.Rest), CX + 26.0, CY2 + 1.0, LineFace, InkSoft, 23);
					CY2 += 21.0;
				}
				CY2 += 6.0;
			}
			if (BestLines.Num() > 0)
			{
				CY2 += 4.0;
				for (const FString& Each : BestLines)
				{
					Write(Each, CX + 26.0, CY2, LineFace, DeskInk, 22);
					CY2 += 18.0;
				}
			}
			if (TipLines.Num() > 0)
			{
				CY2 += 10.0;
				Write(TEXT("NEXT TIME"), CX + 26.0, CY2, SmallCaps(), InkSoft, 22);
				CY2 += 18.0;
				for (const FString& Each : TipLines)
				{
					Write(Each, CX + 26.0, CY2, LineFace, DeskInk, 22);
					CY2 += 18.0;
				}
			}
		}
		// (CONTINUE takes Enter, its key's cap shown as the others: the keys rule)
		{
			const FSlateFontInfo Face = Typed(10.0f, true, 30), CapFace = Typed(10.0f, true, 0);
			const FString Label = TEXT("CONTINUE"), Key = TEXT("ENTER");
			const double LabelW = WideOf(Label, Face), CapW = WideOf(Key, CapFace) + 10.0;
			const double Wd = LabelW + 22.0 + CapW + 8.0, Ht = 26.0;
			const double BX = CX + CW - 26.0 - Wd, BY = CY + CH - 44.0;
			Fill(BX, BY, Wd, Ht, Brass, 25);
			Fill(BX + 1.0, BY + 1.0, Wd - 2.0, Ht - 2.0, FLinearColor(Brass.R, Brass.G, Brass.B, 1.0f), 26);
			Write(Label, BX + 11.0, BY + 5.0, Face, DeskInk, 27);
			const double CapX = BX + 11.0 + LabelW + 8.0;
			Fill(CapX, BY + 4.0, CapW, Ht - 8.0, DeskInk * FLinearColor(1.0f, 1.0f, 1.0f, 0.7f), 27);
			Fill(CapX + 1.0, BY + 5.0, CapW - 2.0, Ht - 10.0, FLinearColor(Brass.R, Brass.G, Brass.B, 1.0f), 28);
			Write(Key, CapX + 5.0, BY + 5.0, CapFace, DeskInk, 29);
			Buttons.Add({ FSlateRect(static_cast<float>(BX), static_cast<float>(BY), static_cast<float>(BX + Wd), static_cast<float>(BY + Ht)), FString(TEXT("continue")) });
			// (the replay map, release 2, -TheaterReplayMap: REPLAY MAP and its key M to CONTINUE's left, unlit, where the
			// row is on and the map was laid from the recording)
			if (Scene->ReplayShown())
			{
				const FString MapLabel = TEXT("REPLAY MAP"), MapKey = TEXT("M");
				const double MapLabelW = WideOf(MapLabel, Face), MapCapW = WideOf(MapKey, CapFace) + 10.0;
				const double MapW = MapLabelW + 22.0 + MapCapW + 8.0;
				const double MX = BX - 10.0 - MapW;
				Fill(MX, BY, MapW, Ht, Brass, 25);
				Fill(MX + 1.0, BY + 1.0, MapW - 2.0, Ht - 2.0, Leather, 26);
				Write(MapLabel, MX + 11.0, BY + 5.0, Face, Cream, 27);
				const double MapCapX = MX + 11.0 + MapLabelW + 8.0;
				Fill(MapCapX, BY + 4.0, MapCapW, Ht - 8.0, Cream * FLinearColor(1.0f, 1.0f, 1.0f, 0.7f), 27);
				Fill(MapCapX + 1.0, BY + 5.0, MapCapW - 2.0, Ht - 10.0, Leather, 28);
				Write(MapKey, MapCapX + 5.0, BY + 5.0, CapFace, Cream, 29);
				Buttons.Add({ FSlateRect(static_cast<float>(MX), static_cast<float>(BY), static_cast<float>(MX + MapW), static_cast<float>(BY + Ht)), FString(TEXT("replay:open")) });
			}
		}
	}
	// ---- The plainer screen, release 2: what the button under the pointer does, in a sentence on paper beside it. ----
	if (bClear && bGeneral && GeneralHeld < 0 && !bMapHeld && !AfterAsking(&S))
	{
		const FButton* Under = ButtonAt(HoverAt);
		// (LOCK ON does another thing with no unit in hand where the view can keep up with the fighting, the row `keepup`)
		const bool bKeeps = Under && Under->Action == TEXT("general:lockon") && Scene->KeepUpOffered();
		const bool bEnds = Under && Under->Action == TEXT("general:endbattle"), bLeaves = bEnds && HisBroke(&S), bLeft = bEnds && HisBack(&S);
		const FString Said = Under ? Wide(LandHudWords::HintOf(bKeeps ? std::string("general:lockon:keepup") : bLeaves ? std::string("general:endbattle:lost") : bLeft ? std::string("general:endbattle:back") : std::string(TCHAR_TO_UTF8(*Under->Action)))) : FString();
		const float Shown = HintShown(Said);
		if (!Said.IsEmpty() && Shown > 0.0f)
		{
			const FSlateFontInfo SaidFace = Serif(TEXT("Regular"), 13.0f);
			const TArray<FString> Each = Wrap(Said, SaidFace, 420.0);
			double SaidW = 0.0;
			for (const FString& Line : Each)
			{
				SaidW = FMath::Max(SaidW, WideOf(Line, SaidFace));
			}
			const double PW = SaidW + 20.0, PH = 10.0 + 20.0 * Each.Num();
			// (the camera's block and the map: to the left of them, so that the button's neighbours stay in view)
			const bool bCorner = Under->Rect.Left >= Size.X - 24.0 - CameraW && Under->Rect.Top > BarH && Under->Rect.Bottom < Size.Y - 60.0;
			const double PX = bCorner ? Size.X - 24.0 - CameraW - 8.0 - PW : FMath::Clamp((Under->Rect.Left + Under->Rect.Right) * 0.5 - PW * 0.5, 8.0, FMath::Max(8.0, Size.X - PW - 8.0));
			const double PY = bCorner ? (Under->Rect.Top + Under->Rect.Bottom) * 0.5 - PH * 0.5 : Under->Rect.Top - PH - 8.0 > BarH + 4.0 ? Under->Rect.Top - PH - 8.0 : Under->Rect.Bottom + 8.0;
			Fill(PX - 1.0, PY - 1.0, PW + 2.0, PH + 2.0, SaidInk(Brass, Shown), 33);
			Fill(PX, PY, PW, PH, SaidInk(Paper, Shown), 34);
			for (int32 K = 0; K < Each.Num(); ++K)
			{
				Write(Each[K], PX + 10.0, PY + 4.0 + 20.0 * K, SaidFace, SaidInk(DeskInk, Shown), 35);
			}
		}
	}
	// (a quiet stretch about to be passed over, or just passed, release 2: the dark over it all)
	if (S.Pass.IsOn())
	{
		Fill(0.0, 0.0, Size.X, Size.Y, FLinearColor(0.0f, 0.0f, 0.0f, static_cast<float>(FMath::Clamp(S.Pass.Cover() / LandMoments::Skip::Dark, 0.0, 1.0))), 36);
		return LayerId + 37;
	}
	// (the replay map's buttons reach layer 35)
	return LayerId + 36;
}

// ---- The general's screen (a live battle of his own) ---------------------------------------------------------

float SLandBattleScreen::HintShown(const FString& Says) const
{
	return static_cast<float>(LandHudWords::HintShown(FPlatformTime::Seconds() - RestedFrom, static_cast<size_t>(Says.Len())));
}

bool SLandBattleScreen::IsGeneral() const
{
	const ALandBattle* Scene = Battle.Get();
	const FLandBattleState* S = Scene ? Scene->GetState() : nullptr;
	return S && S->General.bOn && !S->General.bFilm && !S->bCard;
}

FVector2D SLandBattleScreen::ToPixels(const FGeometry& Geometry, const FVector2D& Local) const
{
	const ALandBattle* Scene = Battle.Get();
	const FLandBattleState* S = Scene ? Scene->GetState() : nullptr;
	const FVector2D Size = Geometry.GetLocalSize();
	if (!S || Size.X <= 0.0 || Size.Y <= 0.0 || S->General.ViewW <= 0.0)
	{
		return Local;
	}
	return FVector2D(Local.X * S->General.ViewW / Size.X, Local.Y * S->General.ViewH / Size.Y);
}

FVector2D SLandBattleScreen::ToLocal(const FGeometry& Geometry, const FVector2D& Pixels) const
{
	const ALandBattle* Scene = Battle.Get();
	const FLandBattleState* S = Scene ? Scene->GetState() : nullptr;
	const FVector2D Size = Geometry.GetLocalSize();
	if (!S || S->General.ViewW <= 0.0 || S->General.ViewH <= 0.0)
	{
		return Pixels;
	}
	return FVector2D(Pixels.X * Size.X / S->General.ViewW, Pixels.Y * Size.Y / S->General.ViewH);
}

int32 SLandBattleScreen::TagUnder(const FVector2D& Local) const
{
	for (int32 K = TagBoxes.Num() - 1; K >= 0; --K)
	{
		if (TagBoxes[K].Rect.ContainsPoint(Local))
		{
			return TagBoxes[K].Block;
		}
	}
	return -1;
}

int32 SLandBattleScreen::CorpsUnder(const FVector2D& Local) const
{
	for (int32 K = FoldBoxes.Num() - 1; K >= 0; --K)
	{
		if (FoldBoxes[K].Rect.ContainsPoint(Local))
		{
			return K;
		}
	}
	return -1;
}

int32 SLandBattleScreen::PlateUnder(const FVector2D& Local) const
{
	const int32 Tag = TagUnder(Local);
	const int32 Corps = Tag >= 0 ? -1 : CorpsUnder(Local);
	const FLandBattleState* S = Corps >= 0 && Battle.IsValid() ? Battle->GetState() : nullptr;
	if (!S || FoldBoxes[Corps].Blocks.empty())
	{
		return Tag;
	}
	// (a corps' plate, release 2, the row "corpsnames": an order given on it goes to the unit under it that is nearest
	// those he holds, as they stand on his screen)
	const std::vector<int>& Under = FoldBoxes[Corps].Blocks;
	const LandCommand::General& Clip = S->General.Clipboard;
	double X = 0.0, Y = 0.0;
	int32 Held = 0;
	for (const FLandGeneralShown::Mark& M : S->General.Marks)
	{
		const LandCommand::Tag* T = Clip.TagOf(M.Block);
		if (T && T->bChosen)
		{
			X += M.FootX;
			Y += M.FootY;
			++Held;
		}
	}
	int32 Best = Under[0];
	double Least = -1.0;
	for (const FLandGeneralShown::Mark& M : S->General.Marks)
	{
		if (Held > 0 && std::find(Under.begin(), Under.end(), M.Block) != Under.end())
		{
			const double Far = FMath::Square(M.FootX - X / Held) + FMath::Square(M.FootY - Y / Held);
			if (Least < 0.0 || Far < Least)
			{
				Least = Far;
				Best = M.Block;
			}
		}
	}
	return Best;
}

double SLandBattleScreen::PaintGeneral(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const
{
	TagBoxes.Reset();
	FoldBoxes.Reset();
	const ALandBattle* Scene = Battle.Get();
	const FLandBattleState* State = Scene ? Scene->GetState() : nullptr;
	if (!State)
	{
		return 0.0;
	}
	const FLandBattleState& S = *State;
	const FLandGeneralShown& G = S.General;
	const LandCommand::General& Clip = G.Clipboard;
	static const FSlateColorBrush Solid(FLinearColor::White);
	const FVector2D Size = Geometry.GetLocalSize();
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const float TextScale = FMath::Max(Geometry.GetAccumulatedLayoutTransform().GetScale(), 0.01f);
	auto WideOf = [&Measure, TextScale](const FString& Words, const FSlateFontInfo& Face) { return static_cast<double>(Measure->Measure(Words, Face, TextScale).X) / TextScale; };
	auto Fill = [&](double X, double Y, double Wd, double Ht, const FLinearColor& Ink, int32 Layer)
	{
		if (ShotSeen > 0.0f && DrawnBox(X, Y, Wd, Ht))
		{
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + Layer, Geometry.ToPaintGeometry(FVector2D(Wd, Ht), FSlateLayoutTransform(FVector2D(X, Y))), &Solid, ESlateDrawEffect::None, Shaded(Ink, ShotSeen));
		}
	};
	auto Write = [&](const FString& Words, double X, double Y, const FSlateFontInfo& Face, const FLinearColor& Ink, int32 Layer)
	{
		if (ShotSeen > 0.0f && DrawnWords(Words, X, Y))
		{
			FSlateDrawElement::MakeText(OutDrawElements, LayerId + Layer, Geometry.ToPaintGeometry(FVector2D(1400.0, 60.0), FSlateLayoutTransform(FVector2D(X, Y))), Words, Face, ESlateDrawEffect::None, Shaded(Ink, ShotSeen));
		}
	};
	auto Lines = [&](const TArray<FVector2D>& Points, const FLinearColor& Ink, float Thick, int32 Layer)
	{
		if (ShotSeen <= 0.0f)
		{
			return;
		}
		const TArray<FVector2D> Trimmed = DrawnLine(Points);
		if (Trimmed.Num() >= 2)
		{
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId + Layer, Geometry.ToPaintGeometry(), Trimmed, ESlateDrawEffect::None, Shaded(Ink, ShotSeen), true, Thick);
		}
	};
	auto Local = [&](double Px, double Py) { return ToLocal(Geometry, FVector2D(Px, Py)); };
	// A button of the order bar: its word and, where a key does the same, the key's cap after it (the UI director's
	// floor: nothing under 11 at the reference, 10 as Brian sees it at 1,441).
	const FSlateFontInfo BarFace = Typed(11.0f, true, 30), CapFace = Typed(11.0f, true, 0);
	auto ButtonWidth = [&](const FString& Label, const FString& Key)
	{
		return WideOf(Label, BarFace) + 22.0 + (Key.IsEmpty() ? 0.0 : WideOf(Key, CapFace) + 18.0);
	};
	auto Button = [&](const FString& Label, const FString& Key, const FString& Action, double X, double Y, bool bLit, bool bDim, int32 Layer) -> double
	{
		const double Wd = ButtonWidth(Label, Key), Ht = 28.0;
		const FLinearColor Ink = bLit ? DeskInk : bDim ? Muted : Cream;
		Fill(X, Y, Wd, Ht, bDim ? Track : Brass, Layer);
		Fill(X + 1.0, Y + 1.0, Wd - 2.0, Ht - 2.0, bLit ? FLinearColor(Brass.R, Brass.G, Brass.B, 1.0f) : Leather, Layer + 1);
		const double LabelW = WideOf(Label, BarFace);
		Write(Label, X + 11.0, Y + 5.0, BarFace, Ink, Layer + 2);
		if (!Key.IsEmpty())
		{
			// (the key's cap: a small outlined box with the key's name)
			const double CapX = X + 11.0 + LabelW + 8.0, CapW = WideOf(Key, CapFace) + 10.0;
			Fill(CapX, Y + 4.0, CapW, Ht - 8.0, Ink * FLinearColor(1.0f, 1.0f, 1.0f, 0.7f), Layer + 2);
			Fill(CapX + 1.0, Y + 5.0, CapW - 2.0, Ht - 10.0, bLit ? FLinearColor(Brass.R, Brass.G, Brass.B, 1.0f) : Leather, Layer + 3);
			Write(Key, CapX + 5.0, Y + 5.0, CapFace, Ink, Layer + 4);
		}
		Buttons.Add({ FSlateRect(static_cast<float>(X), static_cast<float>(Y), static_cast<float>(X + Wd), static_cast<float>(Y + Ht)), Action });
		return X + Wd + 6.0;
	};
	// The forest mark, the kit's stroke sign for "hidden in the woods" (the UI director, 22 November 05:22Z): two firs in a
	// 24 box, a 1.6 stroke, no fill; Box the box's side on the screen, from its top left corner (X, Y).
	auto Forest = [&](double X, double Y, double Box, const FLinearColor& Ink, int32 Layer)
	{
		const double K = Box / 24.0;
		const float Stroke = static_cast<float>(FMath::Max(1.2, 1.6 * K));
		auto At = [&](double Px, double Py) { return FVector2D(X + Px * K, Y + Py * K); };
		Lines({ At(9, 3), At(4, 10), At(7, 10), At(3, 16), At(15, 16), At(11, 10), At(14, 10), At(9, 3) }, Ink, Stroke, Layer);
		Lines({ At(9, 16), At(9, 21) }, Ink, Stroke, Layer);
		Lines({ At(17, 7), At(14, 12), At(16, 12), At(13, 17), At(21, 17), At(18, 12), At(20, 12), At(17, 7) }, Ink, Stroke, Layer);
		Lines({ At(17, 17), At(17, 21) }, Ink, Stroke, Layer);
	};
	// (one word, one meaning: the artillery's GUNS, the support teams' own; the UI director, 18:26Z)
	auto KindWord = [](const LandCommand::Tag& T)
	{
		if (T.Team == "mor") return TEXT("MORTARS");
		if (T.Team == "mg") return TEXT("MACHINE-GUNS");
		// (sniper teams, release 2: kind "art" like the other support teams, never the artillery's GUNS)
		if (T.Team == "snp") return TEXT("SNIPERS");
		if (T.Team == "atg") return TEXT("ANTI-TANK GUNS");
		const std::string& Kind = T.Kind;
		return Kind == "inf" ? TEXT("RIFLES") : Kind == "arm" ? TEXT("TANKS") : Kind == "art" ? TEXT("GUNS") : Kind == "mot" ? TEXT("MOTORIZED") : Kind == "eng" ? TEXT("ENGINEERS")
			: Kind == "mtn" ? TEXT("MOUNTAIN") : Kind == "cav" ? TEXT("CAVALRY") : Kind == "fort" ? TEXT("FORT") : TEXT("");
	};
	// How each of his fights is going (release 2, the row `fares`; LandFares.h), while the day is undecided: null where the
	// row is off or the unit is in no fight that can be told of. WINNING takes FIGHTING's place on its card; LOSING, and
	// with the row on SHAKEN too, is an amber chip on its card and its name plate, and its mark on the small map is amber.
	const bool bFares = S.Rec.After == 0 && !S.bCard && !Clip.Deploying() && FLandLive::RuleNow(TEXT("fares"));
	auto FareOf = [&S, bFares, FaresAt = Clip.Now()](const LandCommand::Tag& T) -> const LandFares::Fare*
	{
		return bFares && T.bMine ? S.Fares.Of(T.Block, FaresAt) : nullptr;
	};
	// Its trouble, in a word: none where it has none, or the row is off.
	auto TroubleOf = [bFares, &FareOf](const LandCommand::Tag& T) -> const TCHAR*
	{
		if (!bFares || !T.bMine || T.Says == LandCommand::Chip::Gone)
		{
			return nullptr;
		}
		if (T.State == "wavering")
		{
			return TEXT("SHAKEN");
		}
		const LandFares::Fare* Fare = T.State == "steady" ? FareOf(T) : nullptr;
		return Fare && Fare->Says == LandFares::Word::Losing ? TEXT("LOSING") : nullptr;
	};
	// What it is doing now, in plain words, once the battle runs (the production lead, 22 November 23:10Z: plain feedback
	// on what each unit is doing): the longer words first and a shorter where the card has no room; empty where a chip
	// already says how it stands, or nothing is worth saying. Busy words in the desk's ink, a quiet one in the soft ink.
	auto DoingWords = [bSearches = S.Rec.After == 0](const LandCommand::Tag& T, const TCHAR*& OutShort, bool& bOutBusy) -> const TCHAR*
	{
		OutShort = nullptr;
		bOutBusy = true;
		const std::string& Act = T.Act;
		const std::string& Order = T.OrderKind;
		if (Act == "down" || Act == "rout" || T.State == "routing" || T.State == "gone" || T.State == "withdrawn")
		{
			return nullptr;
		}
		if (Order == "withdraw" && Act != "fight")
		{
			return TEXT("FALLING BACK");
		}
		if (T.State == "wavering")
		{
			return TEXT("SHAKEN");
		}
		if (T.bSearch && Act == "fight")
		{
			OutShort = TEXT("FIRING");
			return TEXT("FIRING INTO COVER");
		}
		if (Act == "fight" && Order == "move")
		{
			// (AI-8: told to move, but an enemy on top of it holds it to fight: it goes on only as the enemy gives it room)
			OutShort = TEXT("PINNED");
			return TEXT("PINNED BY THE ENEMY");
		}
		if (Act == "fight")
		{
			return TEXT("FIGHTING");
		}
		if (Act == "run")
		{
			OutShort = TEXT("HURRYING");
			// (guns, mortars and machine-guns charge nobody)
			return Order != "attack" ? TEXT("AT THE DOUBLE") : T.Kind == "art" || !T.Team.empty() ? TEXT("MOVING UP") : TEXT("CHARGING");
		}
		if (Act == "march")
		{
			return Order != "attack" ? TEXT("MOVING") : T.Kind == "art" || !T.Team.empty() ? TEXT("MOVING UP") : TEXT("ATTACKING");
		}
		if (Act == "turn")
		{
			return TEXT("TURNING");
		}
		bOutBusy = false;
		if (T.bSearch && bSearches)
		{
			// (once an army has broken nobody searches for the enemy any more: the others' cards say RETREAT; the land
			// tester, 26 December 2026, SCREENS3-9)
			// (told to fire into cover, and nobody found there yet: FIRING stood 316 seconds on a battalion that the result
			// said "never fired a shot"; the land testers, 26 December 2026)
			OutShort = TEXT("SEARCHING");
			return TEXT("SEARCHING COVER");
		}
		if (T.bHidden)
		{
			return TEXT("IN AMBUSH");
		}
		return T.OrderIn > 0.5 ? TEXT("AWAITING ORDERS") : TEXT("HOLDING");
	};
	// Who commands it (the UI director, 18:26Z: two ideas, not three words): his staff, or himself; an order on the air
	// is his, with the radio's sign and the time it has left beside it (OutAir, battle seconds; -1 none on the air).
	auto OwnerOf = [](const LandCommand::Tag& T, FString& OutWords, FLinearColor& OutPaper, FLinearColor& OutInk, double& OutAir)
	{
		OutWords.Reset();
		OutAir = -1.0;
		switch (T.Says)
		{
		case LandCommand::Chip::Staff: OutWords = TEXT("STAFF"); OutPaper = Track; OutInk = Cream; break;
		case LandCommand::Chip::Yours: OutWords = TEXT("YOURS"); OutPaper = Brass; OutInk = DeskInk; break;
		// (an order with under half a second left is as good as there: no "0:00" beside it, 22 November 23:15Z)
		case LandCommand::Chip::Radio: OutWords = TEXT("YOURS"); OutPaper = Brass; OutInk = DeskInk; OutAir = T.OrderIn >= 0.5 ? T.OrderIn : -1.0; break;
		default: break;
		}
	};
	// Whether he commands it himself (the plainer screen writes its name on brass).
	auto HisOwn = [](const LandCommand::Tag& T) { return T.Says == LandCommand::Chip::Yours || T.Says == LandCommand::Chip::Radio; };
	// How it stands, where that is news: running, holding until relieved (when help is due; help late, its men break
	// sooner), gone from the field.
	auto StateOf = [ClockNow = Clip.Now(), &TroubleOf](const LandCommand::Tag& T, FString& OutWords, FLinearColor& OutPaper, FLinearColor& OutInk)
	{
		OutWords.Reset();
		// (one word for each end, the result card's own: out in good order, or fled; RUNNING was a beaten unit's word and a
		// hurrying one's, GONE a safe unit's and a lost one's: the screens' tester, 26 December 2026)
		if (!T.bOrderable && T.Says == LandCommand::Chip::Gone) { OutWords = T.State == "withdrawn" ? TEXT("GOT AWAY") : TEXT("FLED"); OutPaper = Track; OutInk = Muted; return; }
		if (T.State == "routing") { OutWords = TEXT("FLEEING"); OutPaper = Alarm; OutInk = Cream; return; }
		if (T.bWaits && !T.bWaitFree)
		{
			const int32 Secs = FMath::Max(0, FMath::CeilToInt32(T.WaitDue - ClockNow));
			OutWords = T.bWaitLate ? FString(TEXT("HELP LATE")) : Secs > 0 ? FString::Printf(TEXT("HELP IN %d:%02d"), Secs / 60, Secs % 60) : FString(TEXT("DUG IN"));
			OutPaper = T.bWaitLate ? Alarm : LeafInk;
			OutInk = Cream;
		}
		else if (const TCHAR* Trouble = TroubleOf(T))
		{
			OutWords = Trouble;
			OutPaper = T.State == "wavering" ? ShakenInk : Amber;
			OutInk = DeskInk;
		}
	};
	// An order's time on the air, in the clock's own style ("0:01", never "1s").
	auto AirWords = [](double Air) { const int32 Secs = FMath::Max(0, FMath::CeilToInt32(Air)); return FString::Printf(TEXT("%d:%02d"), Secs / 60, Secs % 60); };
	// The radio's sign (the kit's stroke style): a mast and its two waves, in a Box-square from (X, Y).
	auto RadioSign = [&](double X, double Y, double Box, const FLinearColor& Ink, int32 Layer)
	{
		const double K = Box / 16.0;
		const float Stroke = static_cast<float>(FMath::Max(1.2, 1.5 * K));
		auto At = [&](double Px, double Py) { return FVector2D(X + Px * K, Y + Py * K); };
		Lines({ At(8, 6), At(8, 15) }, Ink, Stroke, Layer);
		Lines({ At(5, 15), At(11, 15) }, Ink, Stroke, Layer);
		Lines({ At(5, 3), At(3.5, 6), At(5, 9) }, Ink, Stroke, Layer);
		Lines({ At(11, 3), At(12.5, 6), At(11, 9) }, Ink, Stroke, Layer);
		Lines({ At(2.5, 1), At(0.5, 6), At(2.5, 11) }, Ink, Stroke, Layer);
		Lines({ At(13.5, 1), At(15.5, 6), At(13.5, 11) }, Ink, Stroke, Layer);
	};
	// The kit's signs (the UI director's kit/icons.json, a 24 box, a 1.6 stroke, no fill), as polylines: its curves and
	// arcs walked in short steps. Box the box's side on the screen, from its top left corner (X, Y).
	auto Cubic = [](TArray<FVector2D>& Out, FVector2D P0, FVector2D P1, FVector2D P2, FVector2D P3)
	{
		for (int32 I = Out.Num() == 0 ? 0 : 1; I <= 8; ++I)
		{
			const double U = I / 8.0, V = 1.0 - U;
			Out.Add(P0 * (V * V * V) + P1 * (3.0 * V * V * U) + P2 * (3.0 * V * U * U) + P3 * (U * U * U));
		}
	};
	auto Arc = [](TArray<FVector2D>& Out, FVector2D Mid, double Radius, double From, double To)
	{
		for (int32 I = Out.Num() == 0 ? 0 : 1; I <= 12; ++I)
		{
			const double A = From + (To - From) * I / 12.0;
			Out.Add(Mid + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Radius);
		}
	};
	auto KitSign = [&](const TCHAR* Which, double X, double Y, double Box, const FLinearColor& Ink, int32 Layer)
	{
		const double K = Box / 24.0;
		const float Stroke = static_cast<float>(FMath::Max(1.2, 1.6 * K));
		auto P = [&](double Px, double Py) { return FVector2D(X + Px * K, Y + Py * K); };
		auto Path = [&](TArray<FVector2D> Points) { Lines(Points, Ink, Stroke, Layer); };
		auto Dot = [&](double Px, double Py) { Lines({ P(Px - 0.4, Py), P(Px + 0.4, Py) }, Ink, Stroke, Layer); };
		const FString Sign(Which);
		if (Sign == TEXT("hourglass"))
		{
			Path({ P(7, 4), P(17, 4) });
			Path({ P(7, 20), P(17, 20) });
			TArray<FVector2D> L, R;
			Cubic(L, P(8, 4), P(8, 8), P(12, 9), P(12, 12));
			Cubic(L, P(12, 12), P(12, 15), P(8, 16), P(8, 20));
			Cubic(R, P(16, 4), P(16, 8), P(12, 9), P(12, 12));
			Cubic(R, P(12, 12), P(12, 15), P(16, 16), P(16, 20));
			Path(L);
			Path(R);
		}
		else if (Sign == TEXT("infantry"))
		{
			TArray<FVector2D> Dome, Face;
			Arc(Dome, P(12, 12), 6.5 * K, UE_DOUBLE_PI, 2.0 * UE_DOUBLE_PI);
			Path(Dome);
			Path({ P(4, 12), P(20, 12) });
			Cubic(Face, P(8.5, 12), P(8.5, 17), P(10, 20), P(12, 20));
			Cubic(Face, P(12, 20), P(14, 20), P(15.5, 17), P(15.5, 12));
			Path(Face);
		}
		else if (Sign == TEXT("tank"))
		{
			TArray<FVector2D> Tread = { P(5, 14), P(19, 14) };
			Arc(Tread, P(19, 17), 3.0 * K, -0.5 * UE_DOUBLE_PI, 0.5 * UE_DOUBLE_PI);
			Tread.Add(P(5, 20));
			Arc(Tread, P(5, 17), 3.0 * K, 0.5 * UE_DOUBLE_PI, 1.5 * UE_DOUBLE_PI);
			Path(Tread);
			Path({ P(7, 14), P(7, 11), P(15, 11), P(16.5, 14) });
			Path({ P(12, 11), P(12, 8), P(15, 8) });
			Path({ P(15, 9.5), P(21.5, 9.5) });
			Dot(7, 17);
			Dot(11, 17);
			Dot(15, 17);
			Dot(19, 17);
		}
		else if (Sign == TEXT("gun"))
		{
			TArray<FVector2D> Wheel;
			Arc(Wheel, P(8, 16), 4.0 * K, 0.0, 2.0 * UE_DOUBLE_PI);
			Path(Wheel);
			Path({ P(8, 16), P(20, 7) });
			Path({ P(10.5, 12.8), P(5, 20) });
			Path({ P(17.8, 8.6), P(18.9, 10.1) });
		}
		else if (Sign == TEXT("anti-tank"))
		{
			TArray<FVector2D> Wheel;
			Arc(Wheel, P(10.5, 16.8), 3.7 * K, 0.0, 2.0 * UE_DOUBLE_PI);
			Path(Wheel);
			Path({ P(8, 9.6), P(22.4, 9.6) });
			Path({ P(22.4, 7.6), P(22.4, 11.6) });
			Path({ P(10.5, 4.2), P(10.5, 13) });
			Path({ P(8, 9.6), P(2, 20.4) });
		}
		else if (Sign == TEXT("machine-gun"))
		{
			Path({ P(5, 7.8), P(11.2, 7.8), P(11.2, 11.2), P(5, 11.2), P(5, 7.8) });
			Path({ P(11.2, 9.5), P(21.5, 9.5) });
			Path({ P(8.6, 11.2), P(4.6, 20) });
			Path({ P(8.6, 11.2), P(13.4, 20) });
			Path({ P(5, 9.5), P(2.6, 9.5) });
			Path({ P(2.6, 8), P(2.6, 11) });
		}
		else if (Sign == TEXT("mortar"))
		{
			Path({ P(7.7, 18.5), P(14.1, 4.5), P(16.3, 5.5), P(9.9, 19.5), P(7.7, 18.5) });
			Path({ P(4, 20.5), P(13.2, 20.5) });
			Path({ P(13.4, 11.8), P(19.8, 20.5) });
		}
		else if (Sign == TEXT("sniper"))
		{
			// (a scope's reticle: its ring, the cross broken at the middle, the aim dot)
			TArray<FVector2D> Ring;
			Arc(Ring, P(12, 12), 8.0 * K, 0.0, 2.0 * UE_DOUBLE_PI);
			Path(Ring);
			Path({ P(2, 12), P(9, 12) });
			Path({ P(15, 12), P(22, 12) });
			Path({ P(12, 2), P(12, 9) });
			Path({ P(12, 15), P(12, 22) });
			Dot(12, 12);
		}
	};
	// (a unit's kind as the kit signs it, for a card with no room for its word)
	auto KindSign = [](const LandCommand::Tag& T)
	{
		if (T.Team == "mor") return TEXT("mortar");
		if (T.Team == "mg") return TEXT("machine-gun");
		if (T.Team == "at" || T.Team == "atg") return TEXT("anti-tank");
		if (T.Team == "snp") return TEXT("sniper");
		return T.Kind == "arm" ? TEXT("tank") : T.Kind == "art" ? TEXT("gun") : TEXT("infantry");
	};
	// One chip: its paper, its words (and the radio's sign and time first, where an order is on the air), from (X, Y);
	// its width. Measured only, nothing drawn, when bDraw is false.
	const FSlateFontInfo ChipFace = Typed(11.0f, true, 0);
	// A unit's group number (groups on the number keys, release 2): a small square chip in the lit key mark's look, the
	// desk's ink on brass, from its top left corner (X, Y); 16 a side (the UI director, 26 November 2026).
	const FSlateFontInfo TiedFace = Typed(10.0f, true, 0);
	auto TiedChip = [&](int Group, double X, double Y, int32 Layer)
	{
		const FString Digit = FString::FromInt(Group);
		Fill(X, Y, 16.0, 16.0, DeskInk * FLinearColor(1.0f, 1.0f, 1.0f, 0.7f), Layer);
		Fill(X + 1.0, Y + 1.0, 14.0, 14.0, FLinearColor(Brass.R, Brass.G, Brass.B, 1.0f), Layer + 1);
		Write(Digit, X + (16.0 - WideOf(Digit, TiedFace)) * 0.5, Y + 0.5, TiedFace, DeskInk, Layer + 2);
	};
	auto DrawChip = [&](const FString& Words, const FLinearColor& ChipPaper, const FLinearColor& ChipInk, double Air, double X, double Y, double Ht, bool bDraw, int32 Layer) -> double
	{
		const FString Time = Air >= 0.0 ? AirWords(Air) : FString();
		const double SignW = Air >= 0.0 ? 16.0 + WideOf(Time, ChipFace) + 8.0 : 0.0;
		const double Wd = (Words.IsEmpty() ? 0.0 : WideOf(Words, ChipFace) + 10.0) + SignW;
		if (bDraw && Wd > 0.0)
		{
			Fill(X, Y, Wd, Ht, ChipPaper, Layer);
			double WX = X + 5.0;
			if (Air >= 0.0)
			{
				RadioSign(WX, Y + (Ht - 13.0) * 0.5, 13.0, ChipInk, Layer + 1);
				Write(Time, WX + 16.0, Y + (Ht - 17.0) * 0.5, ChipFace, ChipInk, Layer + 1);
				WX += SignW;
			}
			if (!Words.IsEmpty())
			{
				Write(Words, WX, Y + (Ht - 17.0) * 0.5, ChipFace, ChipInk, Layer + 1);
			}
		}
		return Wd;
	};

	// The foot (the UI director, 18:26Z: give the field back): his cards in one row along the bottom, the orders of the
	// unit in hand just above them only while one is in hand. Worked out first, so the tags keep clear of it.
	const bool bHand = !Clip.Chosen().empty();
	// (release 2, each its own Options row, off until passed: groups on the number keys, and drawing up while he places
	// his army; Brian, 26 November 2026)
	const bool bGroupKeys = FLandLive::RuleNow(TEXT("groups"));
	const bool bDrawUp = Clip.Deploying() && FLandLive::RuleNow(TEXT("drawup"));
	const double CardH = 44.0, CardGap = 6.0, RowY = Size.Y - CardH - 10.0;
	const double OrdersY = RowY - 28.0 - 8.0;
	// (the plainer screen, release 2: the cards take the foot's whole width, so that all of a big army's are in view at
	// once; the map of the field stands above them, the camera's buttons on top of it in one block)
	const bool bClear = ClearHud(S);
	// (release 2, its own Options row, off until passed: the map of the field at the bottom right; Brian, 26 November
	// 2026. Open, everything at the right of the foot ends 10 clear of its left edge, the cards' row and the bar above
	// it alike; folded, FIELD MAP stands at the foot row's right end: the UI director, 26 November 2026, 03:51Z. One
	// rule for both sides, 05:35Z: his own ground at the map's foot. The map is turned half round where the ground his
	// side draws up on lies in the field's north half, which today is the defence's; a field that names no such
	// ground turns for the defence.)
	const bool bFieldMap = FLandLive::RuleNow(TEXT("fieldmap")) && S.Rec.Ground.W > 0.0 && S.Rec.Ground.H > 0.0;
	const bool bMapTurned = OwnGroundNorth(S.Rec, Clip.Side());
	MapFrame = bFieldMap && !bMapFolded ? LandFieldMap::Lay(Size.X, bClear ? RowY : Size.Y, S.Rec.Ground.W, S.Rec.Ground.H, bMapTurned) : LandFieldMap::Frame();
	const double FootRight = MapFrame.Valid() && !bClear ? MapFrame.LeftOf() : Size.X - 18.0;
	// (the camera's block: TOP VIEW and FILM, HILL VIEW and LOCK ON where the free view is on, his kept views, and
	// FIELD MAP where the map is folded away; the bar over the cards ends clear of it)
	const double CameraX = Size.X - 18.0 - CameraW;
	const int32 CameraRows = 2 + (S.bFreeView ? 1 : 0) + (bFieldMap && bMapFolded ? 1 : 0);
	const double CameraH = CameraRows * (CameraRowH + CameraGap) - CameraGap;
	const double CameraY = (MapFrame.Valid() ? MapFrame.Y - 7.0 : RowY - 10.0) - CameraH;
	const double BarRight = bClear ? CameraX - 14.0 : FootRight;
	// (at deploy BEGIN THE BATTLE stands where the order bar stands in battle, above the row at its right: the UI director,
	// 20:52Z, so the cards keep the row's whole width)
	const double FieldBottom = (bHand || Clip.Deploying() ? OrdersY : RowY) - 6.0;
	const double FieldTop = 72.0;
	// (the setup step's words, on the desk strip under the title band; with drawing up on, release 2, the UI director's
	// line of 26 November 2026)
	const TCHAR* const SetupWords[] = { bDrawUp ? TEXT("Place your units on your ground (the brass line): drag one, or draw a box round several and drag them as one, or DRAW UP. The clock waits.")
		: TEXT("Drag your units anywhere on your ground (the brass line), then begin the battle. The clock waits."),
		TEXT("Units in the woods, inside the green lines, start hidden from the enemy until it comes close or they open fire.") };
	// (the plainer screen's own: the setup's words cut to the window, and, as the battle begins, who fights it and how an
	// order is given; not while a field note stands, which teaches the same)
	TArray<FString> TopWords;
	int32 TopLeaf = 0;
	const double TopMiddle = Clip.Deploying() ? Size.X * 0.5 : (18.0 + BarRight) * 0.5;
	if (bClear && (Clip.Deploying() || (S.Battle < 20.0 && Clip.Chosen().empty() && !G.bAllBack && S.Rec.After == 0 && !S.FieldDesk.Showing())))
	{
		auto AddWords = [&](const FString& Text)
		{
			const FSlateFontInfo TopFace = Serif(TEXT("Regular"), 13.0f);
			TArray<FString> Pieces;
			Text.ParseIntoArray(Pieces, TEXT(" "), true);
			FString Now;
			for (const FString& Piece : Pieces)
			{
				const FString Tried = Now.IsEmpty() ? Piece : Now + TEXT(" ") + Piece;
				if (!Now.IsEmpty() && WideOf(Tried, TopFace) > (Clip.Deploying() ? Size.X - 120.0 : BarRight - 60.0))
				{
					TopWords.Add(Now);
					Now = Piece;
				}
				else
				{
					Now = Tried;
				}
			}
			TopWords.Add(Now);
		};
		if (Clip.Deploying())
		{
			AddWords(bDrawUp ? TEXT("Drag your units anywhere inside the brass line. Draw a box round several to move them together, or use DRAW UP. The clock waits until you begin.")
				: TEXT("Drag your units anywhere inside the brass line. The clock waits until you begin."));
			TopLeaf = TopWords.Num();
			if (!G.WoodsField.empty())
			{
				AddWords(SetupWords[1]);
			}
		}
		else
		{
			AddWords(TEXT("Your staff is fighting the battle. To take a hand in it, click a unit, then right-click where it should go or whom it should attack."));
			AddWords(bGroupKeys ? TEXT("0 takes your whole line. A name on brass is under your orders, and B gives it back to your staff.") : TEXT("A name on brass is under your orders. B gives it back to your staff."));
		}
	}
	// (the setup's under the top bar; the battle's first word where the orders come up, over the cards)
	const double TopWordsY = Clip.Deploying() ? 76.0 : RowY - 10.0 - 26.0 * TopWords.Num();

	// ---- Each unit's ground from high up: its real frontage washed on the ground in its side's colour, soft, fading as
	// the eye comes down (the art director, 18:29Z: the pin's stem no longer ends over empty ground). Filled a scan line
	// at a time, back and forth in one stroke. ----
	if (G.PrintInk > 0.01)
	{
		for (const FLandGeneralShown::Mark& M : G.Marks)
		{
			const LandCommand::Tag* T = M.bPrint ? Clip.TagOf(M.Block) : nullptr;
			if (!T)
			{
				continue;
			}
			FVector2D Q[4];
			double Low = 1e12, High = -1e12;
			for (int32 K = 0; K < 4; ++K)
			{
				Q[K] = Local(M.Print[K * 2], M.Print[K * 2 + 1]);
				Low = FMath::Min(Low, Q[K].Y);
				High = FMath::Max(High, Q[K].Y);
			}
			if (High - Low < 1.0 || High - Low > Size.Y)
			{
				continue;
			}
			const FLinearColor Ink = (T->bMine ? Brass : Slate) * FLinearColor(1.0f, 1.0f, 1.0f, static_cast<float>(G.PrintInk));
			TArray<FVector2D> Zig;
			bool bRightward = true;
			for (double Row = Low + 1.0; Row < High; Row += 2.0)
			{
				double Left = 1e12, Right = -1e12;
				for (int32 K = 0; K < 4; ++K)
				{
					const FVector2D A = Q[K], B = Q[(K + 1) % 4];
					if ((A.Y <= Row && B.Y > Row) || (B.Y <= Row && A.Y > Row))
					{
						const double Cross = A.X + (Row - A.Y) / (B.Y - A.Y) * (B.X - A.X);
						Left = FMath::Min(Left, Cross);
						Right = FMath::Max(Right, Cross);
					}
				}
				if (Right > Left)
				{
					Zig.Add(FVector2D(bRightward ? Left : Right, Row));
					Zig.Add(FVector2D(bRightward ? Right : Left, Row));
					bRightward = !bRightward;
				}
			}
			Lines(Zig, Ink, 2.0f, 1);
			Lines({ Q[0], Q[1], Q[2], Q[3], Q[0] }, Ink * FLinearColor(1.0f, 1.0f, 1.0f, 0.6f), 3.0f, 1);
		}
	}

	// ---- The woods' edges near his ground, while he deploys: a unit set down inside starts hidden. ----
	// (pieces that go on one from the other are drawn as one line: rounded woods have many short ones)
	TArray<FVector2D> WoodsRun;
	for (size_t K = 0; K + 1 < G.WoodsEdge.size(); K += 2)
	{
		if (K > 0 && G.WoodsEdge[K] != G.WoodsEdge[K - 1])
		{
			Lines(WoodsRun, Leaf * FLinearColor(1.0f, 1.0f, 1.0f, 0.8f), 1.5f, 1);
			WoodsRun.Reset();
		}
		if (WoodsRun.Num() == 0)
		{
			WoodsRun.Add(Local(G.WoodsEdge[K].first, G.WoodsEdge[K].second));
		}
		WoodsRun.Add(Local(G.WoodsEdge[K + 1].first, G.WoodsEdge[K + 1].second));
	}
	Lines(WoodsRun, Leaf * FLinearColor(1.0f, 1.0f, 1.0f, 0.8f), 1.5f, 1);

	// ---- His ground, while he stands his blocks on it: a dashed brass edge along the ground. ----
	if (G.RoomEdge.size() >= 2)
	{
		for (size_t K = 0; K + 1 < G.RoomEdge.size(); K += 2)
		{
			Lines({ Local(G.RoomEdge[K].first, G.RoomEdge[K].second), Local(G.RoomEdge[K + 1].first, G.RoomEdge[K + 1].second) }, BrightBrass * FLinearColor(1.0f, 1.0f, 1.0f, 0.85f), 2.0f, 1);
		}
	}

	// ---- His anti-tank guns while he sets his army out (release 2, the rules' atguns): the ring where tanks come under
	// each battery's fire, the half before the guns bright, the one in hand's heavier. Its word on the one in hand, or on
	// all of them while none is. ----
	const bool bGunInHand = std::any_of(G.GunRings.begin(), G.GunRings.end(), [](const FLandGeneralShown::GunRing& R) { return R.bChosen; });
	for (const FLandGeneralShown::GunRing& R : G.GunRings)
	{
		for (int32 Half = 0; Half < 2; ++Half)
		{
			const float Ink = (Half == 0 ? 0.9f : 0.3f) * (bGunInHand && !R.bChosen ? 0.55f : 1.0f);
			for (const std::vector<std::pair<double, double>>& Run : Half == 0 ? R.Front : R.Rear)
			{
				TArray<FVector2D> Points;
				Points.Reserve(static_cast<int32>(Run.size()));
				for (const std::pair<double, double>& P : Run)
				{
					Points.Add(Local(P.first, P.second));
				}
				Lines(Points, BrightBrass * FLinearColor(1.0f, 1.0f, 1.0f, Ink), Half == 0 && R.bChosen ? 3.0f : 1.5f, 1);
			}
		}
		if (R.bWord && (R.bChosen || !bGunInHand))
		{
			const FString Words = FString::Printf(TEXT("%s %d m"), R.bHidden ? TEXT("HIDDEN: FIRES ON TANKS WITHIN") : TEXT("IN THE OPEN: FIRES ON TANKS WITHIN"), static_cast<int32>(R.Metres + 0.5));
			const FSlateFontInfo Face = Typed(10.0f, true, 30);
			FVector2D At = Local(R.WordX, R.WordY);
			const double PlateW = WideOf(Words, Face) + 10.0;
			if (R.bWordByIt)
			{
				// (under what the pointer says while he holds it, else under its own plate)
				At = R.bHeld ? FVector2D(At.X + 16.0 + PlateW * 0.5, At.Y + 36.0) : FVector2D(At.X, At.Y + 18.0);
				At.Y = FMath::Min(At.Y, Size.Y - 30.0);
			}
			const double PX = FMath::Clamp(At.X - PlateW * 0.5, 8.0, FMath::Max(8.0, Size.X - PlateW - 8.0));
			Fill(PX, At.Y + 4.0, PlateW, 18.0, Plate, 2);
			Write(Words, PX + 5.0, At.Y + 5.0, Face, BrightBrass, 3);
		}
	}

	// ---- The spotter's mark (release 2, -TheaterLandSpotter): looking down on the field, a pale ring on the ground
	// round each of his fighting units; a hidden enemy inside it is seen. Every unit's ring for hidden men on foot; a
	// unit in hand's brighter, with dashed rings farther out for hidden guns and teams and for hidden tanks and
	// motorised units, each with its word: the rules' own kinds (their machine gun and mortar teams count with the
	// guns, their motorised infantry with the tanks). ----
	for (const FLandGeneralShown::SightStroke& R : G.Sights)
	{
		TArray<FVector2D> Points;
		Points.Reserve(static_cast<int32>(R.Points.size()));
		for (const std::pair<double, double>& P : R.Points)
		{
			Points.Add(Local(P.first, P.second));
		}
		const FLinearColor Ink = R.bChosen ? BrightBrass * FLinearColor(1.0f, 1.0f, 1.0f, R.Kind == 0 ? 0.95f : 0.7f) : Cream * FLinearColor(1.0f, 1.0f, 1.0f, 0.45f);
		Lines(Points, Ink, R.bChosen && R.Kind == 0 ? 2.0f : 1.5f, 1);
	}
	// ---- Sound ranging (release 2, the rules' soundranging): the circle an enemy battery is known to stand in, in the
	// enemy's red, closing as it fires, a ring going out from its middle at each shot; and round one of his own in hand,
	// in brass, the circle the enemy has of it. ----
	for (const FLandGeneralShown::RangeRing& R : G.Ranges)
	{
		auto Draw = [&](const std::vector<std::vector<std::pair<double, double>>>& Strokes, const FLinearColor& Ink, float Thick)
		{
			for (const std::vector<std::pair<double, double>>& Stroke : Strokes)
			{
				TArray<FVector2D> Points;
				Points.Reserve(static_cast<int32>(Stroke.size()));
				for (const std::pair<double, double>& P : Stroke)
				{
					Points.Add(Local(P.first, P.second));
				}
				Lines(Points, Ink, Thick, 1);
			}
		};
		const FLinearColor Ink = R.bMine ? BrightBrass : Alarm;
		Draw(R.Circle, Ink * FLinearColor(1.0f, 1.0f, 1.0f, R.bMine ? 0.8f : 0.95f), 2.5f + 1.5f * static_cast<float>(R.Beat));
		Draw(R.Ripple, Ink * FLinearColor(1.0f, 1.0f, 1.0f, 0.7f * static_cast<float>(R.Beat)), 2.0f);
	}
	// (the mark's own lines, drawn under the views' chips at the top right further down: worked out here, so that a
	// ring's word is not written under them. What a ring is, by the rules' kinds; how far off men lying in wait open
	// fire, which is mostly farther than they are seen; who does not wait at all (guns, tanks and the mortar team,
	// which this screen calls MORTARS and the rules count with the guns, so it is named: the machine gun team alone
	// of the teams has a hold of its own; and any block sent to attack or given a target, which as the rules stand
	// makes a hidden machine gun team one of those); what the ring does for one that has fired; and, where smoke is
	// on call, that a screen hides him. The distances are LandSight::Finds, the rules' own, and
	// Tools/land_play/run.sh holds each line to the rules.)
	TArray<FString> SpotterLines;
	const FSlateFontInfo SpotterFace = Typed(10.0f, true, 30);
	double SpotterLeft = Size.X, SpotterBottom = 0.0;
	if (G.bSights)
	{
		const LandSight::Finds Finds;
		SpotterLines.Add(bHand ? TEXT("RINGS: A HIDDEN ENEMY OF THE RING'S KIND IS SEEN INSIDE IT") : TEXT("RINGS: HIDDEN MEN ON FOOT ARE SEEN INSIDE ONE. PICK A UNIT FOR GUNS AND TANKS"));
		SpotterLines.Add(FString::Printf(TEXT("MEN LYING IN WAIT FIRE ON TROOPS IN PLAIN SIGHT WITHIN %d m (MACHINE-GUNS %d m, IN FOREST %d m)"), static_cast<int32>(Finds.Ambush + 0.5), static_cast<int32>(Finds.AmbushMg + 0.5),
			static_cast<int32>(Finds.AmbushForest + 0.5)));
		SpotterLines.Add(TEXT("HIDDEN GUNS, MORTARS AND TANKS, AND ANY SENT TO ATTACK OR GIVEN A TARGET, DO NOT WAIT: FULL RANGE"));
		if (FLandLive::RuleNow(TEXT("atguns")))
		{
			SpotterLines.Add(FString::Printf(TEXT("BUT HIDDEN ANTI-TANK GUNS WAIT FOR TANKS AND TRUCKS WITHIN %d m, MEN ON FOOT WITHIN %d m"), static_cast<int32>(Finds.GunHold + 0.5), static_cast<int32>(Finds.GunHoldFoot + 0.5)));
		}
		SpotterLines.Add(TEXT("ONE THAT HAS FIRED IS PLACED AT ONCE INSIDE ITS RING: YOUR FIRE TELLS ON IT IN FULL"));
		if (FLandLive::RuleNow(TEXT("smoke")))
		{
			SpotterLines.Add(TEXT("NONE IS SEEN THROUGH A SMOKE SCREEN"));
		}
		for (const FString& Line : SpotterLines)
		{
			SpotterLeft = FMath::Min(SpotterLeft, Size.X - 22.0 - WideOf(Line, SpotterFace) - 12.0);
		}
		// (the chips stand at 78, 22 high; the lines from 8 under them, 20 each)
		SpotterBottom = (bClear ? 78.0 : 78.0 + 22.0 + 8.0) + 20.0 * SpotterLines.Num();
	}
	// (the words' plates already set this painting, each as its left, its top and its width: no word is written on
	// another's. From high up a unit's three rings stand closer together on the screen than one word is long.)
	TArray<FVector> WordsAt;
	for (const FLandGeneralShown::SightWord& W : G.SightWords)
	{
		const FVector2D At = Local(W.X, W.Y);
		const FString Words = FString::Printf(TEXT("%s %d m"), W.Kind == 0 ? TEXT("ON FOOT") : W.Kind == 1 ? TEXT("GUNS AND TEAMS") : TEXT("TANKS AND MOTORIZED"), static_cast<int32>(W.Metres + 0.5));
		const FSlateFontInfo Face = Typed(10.0f, true, 30);
		// (kept on the field: hung to the left of its point where the right edge is near, clear of the bar above and
		// the cards below)
		const double PlateW = WideOf(Words, Face) + 10.0;
		const double PX = At.X + 6.0 + PlateW <= Size.X - 8.0 ? At.X + 6.0 : FMath::Max(8.0, At.X - 6.0 - PlateW);
		const double WordLowest = FMath::Max(FieldTop, FieldBottom - 18.0);
		double WordOwn = FMath::Clamp(At.Y - 9.0, FieldTop, WordLowest);
		// (and clear of the views' chips and the mark's own lines at the top right: dropped just under them)
		if (PX + PlateW > SpotterLeft - 4.0 && WordOwn < SpotterBottom + 2.0)
		{
			WordOwn = FMath::Min(SpotterBottom + 4.0, WordLowest);
		}
		// (and clear of the words already set: its own row or, where that is taken, the nearest free row of those hard
		// under or over one of them, or just under the mark's lines. Go -2 its own row, -1 under the lines, then two
		// for each word set.)
		double PY = WordOwn, WordNearest = -1.0;
		for (int32 Go = -2; Go < 2 * WordsAt.Num(); ++Go)
		{
			const double WordRow = FMath::Clamp(Go == -2 ? WordOwn : Go == -1 ? SpotterBottom + 4.0 : WordsAt[Go / 2].Y + (Go % 2 == 0 ? 20.0 : -20.0), FieldTop, WordLowest);
			const double WordMoved = FMath::Abs(WordRow - WordOwn);
			if (WordNearest >= 0.0 && WordMoved >= WordNearest)
			{
				continue;
			}
			bool bWordFree = !(PX + PlateW > SpotterLeft - 4.0 && WordRow < SpotterBottom + 2.0);
			for (const FVector& Set : WordsAt)
			{
				bWordFree = bWordFree && (PX + PlateW + 2.0 <= Set.X || Set.X + Set.Z + 2.0 <= PX || WordRow + 20.0 <= Set.Y || Set.Y + 20.0 <= WordRow);
			}
			if (bWordFree)
			{
				PY = WordRow;
				WordNearest = WordMoved;
			}
		}
		WordsAt.Add(FVector(PX, PY, PlateW));
		Fill(PX, PY, PlateW, 18.0, Plate, 2);
		Write(Words, PX + 5.0, PY + 1.0, Face, BrightBrass, 3);
	}

	// ---- The routes of his orders: brass, bright for those in hand; dashed and faint while still on the air, solid and
	// bright once it has landed. ----
	for (const FLandGeneralShown::Route& R : G.Routes)
	{
		// (no order yet, the way his chief of staff means, release 2 `opening`: dashed as one on the air, and bright, so that
		// it is seen at once)
		const bool bAir = R.bOpening || R.Says == LandCommand::Chip::Radio;
		const FLinearColor Ink = R.bBack ? Muted : R.bOpening ? BrightBrass : bAir ? Brass * FLinearColor(1.0f, 1.0f, 1.0f, 0.5f) : R.bChosen ? BrightBrass : Brass * FLinearColor(1.0f, 1.0f, 1.0f, 0.75f);
		const float Thick = R.bOpening ? 3.0f : R.bChosen ? 2.5f : 1.5f;
		TArray<FVector2D> Points;
		for (const std::pair<double, double>& P : R.Points)
		{
			Points.Add(Local(P.first, P.second));
		}
		if (bAir)
		{
			for (int32 K = 0; K + 1 < Points.Num(); K += 2)
			{
				Lines({ Points[K], Points[K + 1] }, Ink, Thick, 2);
			}
		}
		else
		{
			Lines(Points, Ink, Thick, 2);
		}
		// (an attack's head: two short strokes back from its end)
		if (R.bAttack && Points.Num() >= 2)
		{
			const FVector2D End = Points.Last(), Way = (End - Points[Points.Num() - 2]).GetSafeNormal();
			const FVector2D Side(-Way.Y, Way.X);
			Lines({ End - Way * 12.0 + Side * 7.0, End, End - Way * 12.0 - Side * 7.0 }, Ink, Thick + 0.5f, 2);
		}
	}

	// (the film in a corner's window, release 2, where it is up: under the three news lines at the left and the setup's
	// words, which end at 128; worked out here so the despatch paper can stand under it)
	UTextureRenderTarget2D* const Film = Scene->CornerPicture();
	const double FilmW = FMath::Clamp(Size.X * 0.22, 240.0, 420.0), FilmH = FilmW * 9.0 / 16.0, FilmX = 18.0, FilmY = FieldTop + 3.0 * 20.0 + 8.0;

	// What a corps coming up from next door says of itself on its chip, and the chip's width and height.
	auto ComerSaid = [&](const LandCommand::Neighbour& N, FString& OutName, FString& OutUnder)
	{
		// (his own by name, with its men; the enemy's his staff has word of, only what it is)
		OutName = N.bMine ? (N.Name.empty() ? FString(TEXT("YOUR NEIGHBORS")) : Wide(N.Name).ToUpper())
			: FString::Printf(TEXT("ENEMY %s"), N.Kind == "arm" ? TEXT("TANKS") : N.Kind == "art" ? TEXT("GUNS") : N.Kind == "mot" ? TEXT("MOTORIZED") : TEXT("INFANTRY"));
		const int32 Secs = FMath::Max(0, FMath::CeilToInt32(N.In));
		const FString When = N.In <= 0.5 ? FString(TEXT("ARRIVING")) : FString::Printf(TEXT("IN %d:%02d"), Secs / 60, Secs % 60);
		OutUnder = N.bMine
			? (N.Men > 0 ? FString::Printf(TEXT("COMING UP %s  \u00B7  %s MEN"), *When, *FText::AsNumber(N.Men).ToString()) : FString::Printf(TEXT("COMING UP %s"), *When))
			: FString::Printf(TEXT("REPORTED  \u00B7  %s"), *When);
		return FVector2D(FMath::Max(WideOf(OutName, Typed(11.0f, true, 30)), WideOf(OutUnder, Typed(10.5f, true, 0))) + 16.0, 38.0);
	};

	// ---- Where each name stands: over its unit, or in the nearest free place where another name or a message is there
	// (release 2, "tagroom"; Brian's Mac pictures of 22 December). ----
	std::vector<LandTags::Want> Wants;
	std::vector<LandTags::Box> Taken;
	if (bTagRoom)
	{
		for (const FLandGeneralShown::Comer& C : G.Comers)
		{
			// (the corps coming up, drawn further down: over the place it walks on, or at the margin)
			FString ComerName, ComerUnder;
			const FVector2D At = Local(C.X, C.Y), Chip = ComerSaid(C.What, ComerName, ComerUnder);
			const double CX = At.X - Chip.X * 0.5, CY = C.bThere ? At.Y - Chip.Y - 34.0 : At.Y - Chip.Y * 0.5;
			Taken.push_back({ CX - 1.0, CY - 1.0, CX + Chip.X + 1.0, CY + Chip.Y + 1.0 });
		}
		for (const FSlateRect& News : NewsBoxes)
		{
			if (News.Right > News.Left)
			{
				Taken.push_back({ News.Left, News.Top, News.Right, News.Bottom });
			}
		}
		if (Film)
		{
			Taken.push_back({ FilmX - 2.0, FilmY - 2.0, FilmX + FilmW + 2.0, FilmY + FilmH + 2.0 });
		}
		// (his kept views' chips under the clock, and the spotter's lines under them: as they are drawn further down)
		const double ViewsW = 24.0 * LandGeneralEye::ViewCount + 4.0 * (LandGeneralEye::ViewCount - 1) + WideOf(TEXT("VIEWS"), Typed(10.0f, true, 30)) + 17.0;
		if (!bClear)
		{
			Taken.push_back({ Size.X - 22.0 - ViewsW, 74.0, Size.X - 16.0, 104.0 });
		}
		else
		{
			// (the plainer screen: the camera's block and the map under it, and the words at the top)
			Taken.push_back({ CameraX - 5.0, CameraY - 5.0, Size.X, RowY });
			double TopW = 0.0;
			for (const FString& Each : TopWords)
			{
				TopW = FMath::Max(TopW, WideOf(Each, Serif(TEXT("Regular"), 13.0f)));
			}
			if (TopWords.Num() > 0)
			{
				Taken.push_back({ TopMiddle - TopW * 0.5 - 10.0, TopWordsY, TopMiddle + TopW * 0.5 + 10.0, TopWordsY - 2.0 + 26.0 * TopWords.Num() });
			}
		}
		if (SpotterLines.Num() > 0)
		{
			Taken.push_back({ SpotterLeft, bClear ? 78.0 : 104.0, Size.X - 16.0, SpotterBottom });
		}
		if (Clip.Deploying() && !bClear)
		{
			const FSlateFontInfo SetupFace = Serif(TEXT("Regular"), 13.0f);
			for (int32 K = 0; K < (G.WoodsField.empty() ? 1 : 2); ++K)
			{
				const double SetupW = WideOf(SetupWords[K], SetupFace);
				Taken.push_back({ Size.X * 0.5 - SetupW * 0.5 - 10.0, 76.0 + 26.0 * K, Size.X * 0.5 + SetupW * 0.5 + 10.0, 100.0 + 26.0 * K });
			}
		}
		if (!S.Note.empty())
		{
			// (the short note in the middle, over the foot: OnPaint draws it 94 above his cards, or his orders where they show)
			const double NoteW = WideOf(Wide(S.Note), Typed(10.5f, true)), NoteY = (bHand && !Clip.Deploying() && !G.bAllBack ? OrdersY : RowY) - 94.0;
			Taken.push_back({ Size.X * 0.5 - NoteW * 0.5 - 6.0, NoteY, Size.X * 0.5 + NoteW * 0.5 + 6.0, NoteY + 20.0 });
		}
	}

	// ---- The ring round each block in hand, its stalk and its paper tag. ----
	// (with "tagroom" walked twice: once to measure every name, then, each with its place, to draw them)
	const size_t MarkCount = G.Marks.size();
	size_t Nth = 0;
	// (release 2, the row "corpsnames": in a big battle the units of one corps that lie beyond one edge of his view, or
	// whose names would touch, stand under one plate with the corps' name and their number; LandFold.h)
	const bool bFold = bTagRoom && FLandLive::RuleNow(TEXT("corpsnames"));
	std::vector<LandFold::Unit> FoldUnits;
	struct FCorpsPlate
	{
		FString Name, Count;
		double NameW = 0.0, Wide = 0.0, Str = 0.0, Mor = 1.0;
		bool bHis = true, bKnown = false;
		// (the number key every unit under it is tied to, 0 where none is, they differ, or the row "groups" is off: its
		// chip stands before the corps' name as before a unit's, so a corps he tied still says which key takes it)
		int Group = 0;
	};
	std::vector<FCorpsPlate> CorpsPlates;
	auto MarkOf = [&G](int Block) -> const FLandGeneralShown::Mark*
	{
		for (const FLandGeneralShown::Mark& One : G.Marks)
		{
			if (One.Block == Block)
			{
				return &One;
			}
		}
		return nullptr;
	};
	if (!bFold && !Folds.Last().empty())
	{
		Folds.Reset();
	}
	for (size_t Turn = bTagRoom ? 0 : MarkCount; Turn < 2 * MarkCount; ++Turn)
	{
		const bool bMeasure = Turn < MarkCount;
		if (bTagRoom && Turn == MarkCount)
		{
			// (while his screen comes up its words come one after another, and each moves the names: they take their places
			// at once then, and slide only from the first half second on)
			TagsFrom = TagsFrom < 0.0 || S.Real < TagsFrom ? S.Real : TagsFrom;
			const double Since = S.Real - TagsFrom < 0.5 ? 1.0 : TagsAt >= 0.0 ? FMath::Clamp(S.Real - TagsAt, 0.0, 0.25) : 0.0;
			TagsAt = S.Real;
			if (bFold)
			{
				const std::vector<LandFold::Corps>& Folded = Folds.Fold(FoldUnits, { 8.0, FieldTop, Size.X - 8.0, FieldBottom - 1.0 });
				// (the corps' plates first, then the units still under their own names, in their order)
				std::vector<LandTags::Want> Each;
				for (const LandFold::Corps& C : Folded)
				{
					FCorpsPlate P;
					// (the corps' name without what it is made of: "Seventh Army: LXXXIV Corps (352nd and 716th Divisions)"
					// is LXXXIV CORPS on its plate, and whole on the list under the pointer)
					P.Name = Wide(LandFold::Brief(C.Parent)).ToUpper() + (C.bTeams ? TEXT(" TEAMS") : TEXT(""));
					P.Count = FString::FromInt(static_cast<int32>(C.Blocks.size())) + (C.bRuns ? TEXT(" FLEEING") : TEXT(""));
					P.NameW = WideOf(P.Name, Typed(11.0f, true, 0));
					int32 Known = 0, Seen = 0;
					double Least = 1.0;
					for (const int Block : C.Blocks)
					{
						if (const LandCommand::Tag* One = Clip.TagOf(Block))
						{
							P.Group = !C.bMine || !bGroupKeys ? 0 : Seen == 0 ? One->Group : P.Group == One->Group ? P.Group : 0;
							++Seen;
							P.bHis = P.bHis && HisOwn(*One);
							if (One->bKnown)
							{
								P.Str += FMath::Clamp(One->Str, 0.0, 1.0);
								Least = FMath::Min(Least, One->Mor);
								++Known;
							}
						}
					}
					P.bKnown = Known > 0;
					P.Str = Known > 0 ? P.Str / Known : 0.0;
					P.Mor = Least;
					P.Wide = (P.Group > 0 ? 19.0 : 0.0) + P.NameW + 12.0 + DrawChip(P.Count, C.bRuns ? Alarm : Leather, Cream, -1.0, 0.0, 0.0, 21.0, false, 0);
					CorpsPlates.push_back(P);
					Each.push_back({ C.Id, C.X - P.Wide * 0.5, C.Y - 12.0, P.Wide, 24.0, C.bMine });
				}
				if (!Folded.empty())
				{
					for (const LandTags::Want& One : Wants)
					{
						if (Folds.CorpsOf(One.Block) < 0)
						{
							Each.push_back(One);
						}
					}
					Wants = Each;
					Nth = Folded.size();
				}
			}
			Tags.Lay(Wants, Taken, { 8.0, FieldTop, Size.X - 8.0, FieldBottom - 1.0 }, Since);
		}
		const FLandGeneralShown::Mark& M = G.Marks[Turn % MarkCount];
		const LandCommand::Tag* T = Clip.TagOf(M.Block);
		if (!T)
		{
			continue;
		}
		const FVector2D Top = Local(M.X, M.Y), Foot = Local(M.FootX, M.FootY);
		if (M.bCorners && !bMeasure)
		{
			TArray<FVector2D> Ring;
			for (int32 K = 0; K <= 4; ++K)
			{
				Ring.Add(Local(M.Corners[(K % 4) * 2], M.Corners[(K % 4) * 2 + 1]));
			}
			Lines(Ring, BrightBrass, 2.0f, 3);
		}
		if (!bMeasure && bFold && Folds.CorpsOf(M.Block) >= 0)
		{
			// (under its corps' name, which is drawn after the units' own)
			continue;
		}
		const bool bFoe = !T->bMine;
		const FSlateFontInfo Face = Typed(11.0f, true, 0);
		const FString Name = !T->bKnown ? FString(TEXT("?")) : Wide(T->Short.empty() ? T->Name : T->Short).ToUpper();
		FString OwnerWords, StateWords;
		FLinearColor OwnerPaper = Track, OwnerInk = Cream, StatePaper = Track, StateInk = Cream;
		double Air = -1.0;
		if (!bFoe)
		{
			OwnerOf(*T, OwnerWords, OwnerPaper, OwnerInk, Air);
			StateOf(*T, StateWords, StatePaper, StateInk);
			if (bClear)
			{
				// (the plainer screen: whose it is shows in its paper, not in a word)
				OwnerWords.Reset();
			}
		}
		else if (T->bRanged)
		{
			// (sound ranging: its own fire has placed it so nearly; how nearly the ring on the ground says)
			StateWords = TEXT("ABOUT HERE");
			StatePaper = Slate;
			StateInk = Cream;
		}
		else if (T->bVague && T->bKnown)
		{
			// (found by its fire, its men not yet plain: the historian's check, 22 November)
			StateWords = TEXT("SEEN FIRING");
			StatePaper = Slate;
			StateInk = Cream;
		}
		else if (bClear && T->bKnown && S.Rec.After == 0 && (T->State == "routing" || T->State == "wavering"))
		{
			// (where the enemy gives way, so that he sees where to push: it had the same tag as its steady neighbours; the
			// land testers, 26 December 2026. Not once an army has broken: then they all run, or his own does)
			StateWords = T->State == "routing" ? TEXT("FLEEING") : TEXT("SHAKEN");
			StatePaper = T->State == "routing" ? Alarm : ShakenInk;
			StateInk = T->State == "routing" ? Cream : DeskInk;
		}
		// (his own, hidden in woods from the enemy: the forest mark after its name)
		const bool bWoods = !bFoe && T->bHidden;
		const double TreeW = bWoods ? 20.0 : 0.0;
		const double TH = 21.0;
		const double NameW = WideOf(Name, Face);
		const double OwnerW = DrawChip(OwnerWords, OwnerPaper, OwnerInk, Air, 0.0, 0.0, TH, false, 0);
		const double StateW = DrawChip(StateWords, StatePaper, StateInk, -1.0, 0.0, 0.0, TH, false, 0);
		// (its group's number before its name, release 2: his own units only)
		const double TiedW = !bFoe && bGroupKeys && T->Group > 0 ? 19.0 : 0.0;
		const double TW = TiedW + NameW + 12.0 + TreeW + OwnerW + StateW;
		// (kept inside the field: above the foot, under the top bar, inside the edges; pinned at the edge with a small arrow
		// toward its unit where the unit is off it: the UI director, 18:26Z)
		const double WantX = Top.X - TW * 0.5, WantY = Top.Y - TH;
		if (bMeasure)
		{
			// (its strength's bar under it takes 3 more)
			Wants.push_back({ M.Block, WantX, WantY, TW, TH + 3.0, T->bMine });
			if (bFold)
			{
				// (one that has something to say, or that he can't tell, keeps its own name whatever its corps does; that a
				// unit runs is no news once its whole army has broken)
				const bool bRan = T->State == "routing" && S.Rec.After > 0 && S.Battle >= S.Rec.AfterAt - 1e-6 && T->bMine == (S.Rec.AfterWinner != S.Rec.Me);
				FoldUnits.push_back({ M.Block, T->bMine, T->Parent, !T->Team.empty(), !T->bKnown || (!StateWords.IsEmpty() && !bRan), T->bChosen, WantX, WantY, TW, TH + 3.0, bRan });
			}
			continue;
		}
		double TX = FMath::Clamp(WantX, 8.0, FMath::Max(8.0, Size.X - TW - 8.0));
		double TY = FMath::Clamp(WantY, FieldTop, FMath::Max(FieldTop, FieldBottom - TH - 4.0));
		bool bPinned = FMath::Abs(TX - WantX) > 0.5 || FMath::Abs(TY - WantY) > 0.5;
		FVector2D Tie = Top;
		if (bTagRoom && Nth < Tags.Last().size())
		{
			// (standing aside, its stalk runs from its unit to the edge of it nearest the unit)
			const LandTags::Place& Own = Tags.Last()[Nth++];
			TX = Own.X;
			TY = Own.Y;
			bPinned = Own.bEdge;
			if (Own.bAside)
			{
				Tie = FVector2D(FMath::Clamp(Foot.X, TX + 6.0, FMath::Max(TX + 6.0, TX + TW - 6.0)), Foot.Y < TY ? TY : TY + TH);
			}
		}
		if (!bPinned)
		{
			Lines({ Foot, Tie }, (bFoe ? Slate : Brass) * FLinearColor(1.0f, 1.0f, 1.0f, 0.8f), 1.5f, 3);
			Fill(Foot.X - 2.0, Foot.Y - 2.0, 4.0, 4.0, bFoe ? Slate : Brass, 3);
		}
		else
		{
			// (the arrow: from the tag's edge nearest the unit, the way to it)
			const FVector2D Mid(TX + TW * 0.5, TY + TH * 0.5);
			const FVector2D Way = (Top - Mid).GetSafeNormal();
			if (!Way.IsNearlyZero())
			{
				const double Reach = FMath::Min(FMath::Abs(Way.X) > 1e-6 ? (TW * 0.5) / FMath::Abs(Way.X) : 1e9, FMath::Abs(Way.Y) > 1e-6 ? (TH * 0.5) / FMath::Abs(Way.Y) : 1e9);
				const FVector2D Base = Mid + Way * (Reach + 2.0), Tip = Base + Way * 9.0, Across(-Way.Y, Way.X);
				Lines({ Base + Across * 5.0, Tip, Base - Across * 5.0, Base + Across * 5.0 }, bFoe ? Slate : BrightBrass, 2.0f, 6);
			}
		}
		if (T->bChosen)
		{
			Fill(TX - 2.0, TY - 2.0, TW + 4.0, TH + 4.0 + 4.0, BrightBrass, 4);
		}
		Fill(TX, TY, TW, TH, bFoe ? Slate : bClear && HisOwn(*T) ? Brass : Paper, 5);
		if (TiedW > 0.0)
		{
			TiedChip(T->Group, TX + 4.0, TY + 2.5, 6);
		}
		Write(Name, TX + 6.0 + TiedW, TY + 2.0, Face, bFoe ? Cream : DeskInk, 6);
		if (bWoods)
		{
			Forest(TX + TiedW + NameW + 9.0, TY + 1.5, 18.0, LeafInk, 6);
		}
		const double ChipX = TX + TiedW + NameW + 12.0 + TreeW;
		DrawChip(OwnerWords, OwnerPaper, OwnerInk, Air, ChipX, TY, TH, true, 6);
		DrawChip(StateWords, StatePaper, StateInk, -1.0, ChipX + OwnerW, TY, TH, true, 6);
		// (its strength, a thin bar under the tag: what is left of it)
		if (T->bKnown)
		{
			Fill(TX, TY + TH, TW, 3.0, Leather, 5);
			Fill(TX, TY + TH, TW * FMath::Clamp(T->Str, 0.0, 1.0), 3.0, bFoe ? Cream : T->Mor < 0.4 ? ShakenInk : bClear ? BrightBrass : Brass, 6);
		}
		TagBoxes.Add({ FSlateRect(static_cast<float>(TX - 2.0), static_cast<float>(TY - 2.0), static_cast<float>(TX + TW + 2.0), static_cast<float>(TY + TH + 5.0)), M.Block });
	}

	// ---- The corps' plates (release 2, the row "corpsnames"): the corps' name, how many of its units stand under it, and
	// what is left of them; a pip at each of those on the field, tied to it. The left button on one of his own takes all
	// under it in hand. ----
	for (size_t K = 0; bFold && K < Folds.Last().size() && K < CorpsPlates.size() && K < Tags.Last().size(); ++K)
	{
		const LandFold::Corps& C = Folds.Last()[K];
		const FCorpsPlate& P = CorpsPlates[K];
		const LandTags::Place& Own = Tags.Last()[K];
		const bool bFoe = !C.bMine;
		const double TX = Own.X, TY = Own.Y, TW = P.Wide, TH = 21.0;
		if (!Own.bEdge)
		{
			for (const int Block : C.Blocks)
			{
				if (const FLandGeneralShown::Mark* M = MarkOf(Block))
				{
					const FVector2D Foot = Local(M->FootX, M->FootY);
					const FVector2D Tie(FMath::Clamp(Foot.X, TX + 6.0, FMath::Max(TX + 6.0, TX + TW - 6.0)), Foot.Y < TY ? TY : TY + TH);
					Lines({ Foot, Tie }, (bFoe ? Slate : Brass) * FLinearColor(1.0f, 1.0f, 1.0f, 0.8f), 1.5f, 3);
					Fill(Foot.X - 2.0, Foot.Y - 2.0, 4.0, 4.0, bFoe ? Slate : Brass, 3);
				}
			}
		}
		else
		{
			// (the arrow: from the plate's edge nearest its units, the way to the middle of them)
			const FVector2D Mid(TX + TW * 0.5, TY + TH * 0.5);
			const FVector2D Way = (FVector2D(C.X, C.Y) - Mid).GetSafeNormal();
			if (!Way.IsNearlyZero())
			{
				const double Reach = FMath::Min(FMath::Abs(Way.X) > 1e-6 ? (TW * 0.5) / FMath::Abs(Way.X) : 1e9, FMath::Abs(Way.Y) > 1e-6 ? (TH * 0.5) / FMath::Abs(Way.Y) : 1e9);
				const FVector2D Base = Mid + Way * (Reach + 2.0), Tip = Base + Way * 9.0, Across(-Way.Y, Way.X);
				Lines({ Base + Across * 5.0, Tip, Base - Across * 5.0, Base + Across * 5.0 }, bFoe ? Slate : BrightBrass, 2.0f, 6);
			}
		}
		if (C.bChosen)
		{
			Fill(TX - 2.0, TY - 2.0, TW + 4.0, TH + 4.0 + 4.0, BrightBrass, 4);
		}
		Fill(TX, TY, TW, TH, bFoe ? Slate : bClear && P.bHis ? Brass : Paper, 5);
		const double TiedW = P.Group > 0 ? 19.0 : 0.0;
		if (TiedW > 0.0)
		{
			TiedChip(P.Group, TX + 4.0, TY + 2.5, 6);
		}
		Write(P.Name, TX + 6.0 + TiedW, TY + 2.0, Typed(11.0f, true, 0), bFoe ? Cream : DeskInk, 6);
		DrawChip(P.Count, C.bRuns ? Alarm : Leather, Cream, -1.0, TX + TiedW + P.NameW + 12.0, TY, TH, true, 6);
		if (P.bKnown)
		{
			Fill(TX, TY + TH, TW, 3.0, Leather, 5);
			Fill(TX, TY + TH, TW * P.Str, 3.0, bFoe ? Cream : P.Mor < 0.4 ? ShakenInk : bClear ? BrightBrass : Brass, 6);
		}
		FoldBoxes.Add({ FSlateRect(static_cast<float>(TX - 2.0), static_cast<float>(TY - 2.0), static_cast<float>(TX + TW + 2.0), static_cast<float>(TY + TH + 5.0)), C.bMine, C.Blocks });
	}

	// ---- The corps coming up from next door (neighbours join the fight, release 2): who, where and how soon. ----
	for (const FLandGeneralShown::Comer& C : G.Comers)
	{
		const LandCommand::Neighbour& N = C.What;
		const FVector2D At = Local(C.X, C.Y);
		FString Name, Under;
		const FVector2D Chip = ComerSaid(N, Name, Under);
		const double CW = Chip.X, CH = Chip.Y;
		const bool bSoon = N.In < 30.0;
		const FLinearColor PaperInk = N.bMine ? Paper : Slate, WordInk = N.bMine ? DeskInk : Cream;
		const FLinearColor SoonInk = !bSoon ? WordInk : N.bMine ? Alarm : Amber;
		double CX = At.X - CW * 0.5, CY = At.Y - CH * 0.5;
		if (C.bThere)
		{
			// (over the place it walks on: a stalk down to a ring on the ground there)
			CY = At.Y - CH - 34.0;
			Lines({ FVector2D(At.X, CY + CH), At }, (N.bMine ? Brass : Slate) * FLinearColor(1.0f, 1.0f, 1.0f, 0.85f), 1.5f, 7);
			TArray<FVector2D> Ring;
			for (int32 K = 0; K <= 16; ++K)
			{
				const double A = 2.0 * UE_DOUBLE_PI * K / 16.0;
				Ring.Add(At + FVector2D(FMath::Cos(A) * 10.0, FMath::Sin(A) * 5.5));
			}
			Lines(Ring, N.bMine ? BrightBrass : Cream, 2.0f, 7);
		}
		else
		{
			// (at the screen's margin: an arrow off the chip's edge, the way to it)
			const FVector2D Way(C.WayX, C.WayY), Across(-C.WayY, C.WayX);
			const double Reach = FMath::Min(FMath::Abs(Way.X) > 1e-6 ? CW * 0.5 / FMath::Abs(Way.X) : 1e9, FMath::Abs(Way.Y) > 1e-6 ? CH * 0.5 / FMath::Abs(Way.Y) : 1e9);
			const FVector2D Base = At + Way * (Reach + 3.0), Tip = Base + Way * 14.0;
			Lines({ Base + Across * 8.0, Tip, Base - Across * 8.0, Base + Across * 8.0 }, N.bMine ? BrightBrass : Cream, 2.5f, 7);
		}
		Fill(CX - 1.0, CY - 1.0, CW + 2.0, CH + 2.0, N.bMine ? Brass : Cream * FLinearColor(1.0f, 1.0f, 1.0f, 0.6f), 7);
		Fill(CX, CY, CW, CH, PaperInk, 8);
		Write(Name, CX + 8.0, CY + 3.0, Typed(11.0f, true, 30), WordInk, 9);
		Write(Under, CX + 8.0, CY + 19.0, Typed(10.5f, true, 0), SoonInk, 9);
	}

	// ---- His despatch riders (the rider ahead, release 2): a motorcycle mark where each rides; a click on one reads out his
	// despatch beside him. ----
	for (const FLandGeneralShown::RiderMark& R : G.RiderMarks)
	{
		const FVector2D At = Local(R.X, R.Y);
		const bool bRead = R.Corps == G.RiderRead;
		const FLinearColor Ink = bRead ? BrightBrass : Brass;
		// (two wheels, the frame between, the man on it)
		TArray<FVector2D> Back, Front;
		for (int32 K = 0; K <= 12; ++K)
		{
			const double A = 2.0 * UE_DOUBLE_PI * K / 12.0;
			Back.Add(At + FVector2D(-7.0 + FMath::Cos(A) * 4.5, FMath::Sin(A) * 4.5));
			Front.Add(At + FVector2D(7.0 + FMath::Cos(A) * 4.5, FMath::Sin(A) * 4.5));
		}
		Fill(At.X - 13.0, At.Y - 16.0, 26.0, 23.0, Plate, 6);
		Lines(Back, Ink, 1.5f, 7);
		Lines(Front, Ink, 1.5f, 7);
		Lines({ At + FVector2D(-7.0, 0.0), At + FVector2D(-1.0, -5.0), At + FVector2D(7.0, 0.0) }, Ink, 1.5f, 7);
		Fill(At.X - 2.5, At.Y - 13.0, 5.0, 6.0, Ink, 7);
		if (bRead && !R.Says.empty())
		{
			const FSlateFontInfo Face = Serif(TEXT("Regular"), 13.0f), Head = Typed(10.5f, true, 30);
			const double Room = 340.0;
			TArray<FString> Said;
			{
				TArray<FString> Pieces;
				Wide(R.Says).ParseIntoArray(Pieces, TEXT(" "), true);
				FString Now;
				for (const FString& Piece : Pieces)
				{
					const FString Tried = Now.IsEmpty() ? Piece : Now + TEXT(" ") + Piece;
					if (!Now.IsEmpty() && WideOf(Tried, Face) > Room)
					{
						Said.Add(Now);
						Now = Piece;
					}
					else
					{
						Now = Tried;
					}
				}
				if (!Now.IsEmpty())
				{
					Said.Add(Now);
				}
			}
			const double CW = Room + 20.0, CH = 30.0 + 19.0 * Said.Num();
			// (on the desk strip under the title band, below the news lines, so the foot stays the cards' alone: the UI
			// director, 18:26Z; under the film's window while that is up)
			const double CX = 18.0, CY = Film ? FilmY + FilmH + 12.0 : FieldTop + 3.0 * 20.0 + 8.0;
			Fill(CX - 1.0, CY - 1.0, CW + 2.0, CH + 2.0, Brass, 10);
			Fill(CX, CY, CW, CH, Paper, 10);
			Write(TEXT("DISPATCH RIDER"), CX + 10.0, CY + 6.0, Head, InkSoft, 11);
			for (int32 K = 0; K < Said.Num(); ++K)
			{
				Write(Said[K], CX + 10.0, CY + 24.0 + 19.0 * K, Face, DeskInk, 11);
			}
		}
	}

	// ---- His drag: the box, the line and where each would stand on it, a block carried. ----
	if (G.bBox)
	{
		const FVector2D A = Local(G.Box[0], G.Box[1]), B = Local(G.Box[2], G.Box[3]);
		Fill(FMath::Min(A.X, B.X), FMath::Min(A.Y, B.Y), FMath::Abs(B.X - A.X), FMath::Abs(B.Y - A.Y), Brass * FLinearColor(1.0f, 1.0f, 1.0f, 0.10f), 8);
		Lines({ A, FVector2D(B.X, A.Y), B, FVector2D(A.X, B.Y), A }, BrightBrass, 1.0f, 9);
	}
	if (G.bLine)
	{
		Lines({ Local(G.LineEnds[0], G.LineEnds[1]), Local(G.LineEnds[2], G.LineEnds[3]) }, BrightBrass, 2.0f, 8);
		for (const std::pair<double, double>& P : G.Ghosts)
		{
			const FVector2D At = Local(P.first, P.second);
			Fill(At.X - 5.0, At.Y - 5.0, 10.0, 10.0, Cream, 9);
		}
	}
	if (G.bSmoke)
	{
		// (the smoke's line: grey and broad, as the screen will stand)
		const FVector2D A = Local(G.SmokeEnds[0], G.SmokeEnds[1]), B = Local(G.SmokeEnds[2], G.SmokeEnds[3]);
		Lines({ A, B }, FLinearColor(0.82f, 0.82f, 0.78f, 0.55f), 9.0f, 8);
		Lines({ A, B }, Cream, 1.5f, 9);
	}
	if (G.bGapAt)
	{
		// (where the cutters would go through: the hedge parted, two posts and the way between)
		const FVector2D At = Local(G.GapAtX, G.GapAtY);
		Fill(At.X - 9.0, At.Y - 7.0, 3.0, 14.0, BrightBrass, 9);
		Fill(At.X + 6.0, At.Y - 7.0, 3.0, 14.0, BrightBrass, 9);
		Lines({ FVector2D(At.X - 4.0, At.Y), FVector2D(At.X + 4.0, At.Y) }, Cream, 1.5f, 9);
	}
	if (G.bCarry)
	{
		TArray<FVector2D> Ring;
		for (int32 K = 0; K <= 4; ++K)
		{
			Ring.Add(Local(G.Corners[(K % 4) * 2], G.Corners[(K % 4) * 2 + 1]));
		}
		Lines(Ring, !G.bCarryOk ? Amber : G.bCarryWoods || G.bCarryHouses ? Leaf : Cream, 2.5f, 9);
		// (several carried as one, release 2: the others' grounds where they would be set down, a thinner ring each;
		// amber, all of them, where any one of them cannot stand)
		for (size_t MoreAt = 0; MoreAt + 8 <= G.CarryMore.size(); MoreAt += 8)
		{
			TArray<FVector2D> MoreRing;
			for (int32 K = 0; K <= 4; ++K)
			{
				MoreRing.Add(Local(G.CarryMore[MoreAt + (K % 4) * 2], G.CarryMore[MoreAt + (K % 4) * 2 + 1]));
			}
			Lines(MoreRing, !G.bCarryOk ? Amber : Cream, 1.5f, 9);
		}
	}
	// ---- The mark answering an order: a ring opening out where it went, gone in a second and a bit. ----
	if (G.bPingOn)
	{
		const double Age = FMath::Clamp(G.PingAge / 1.2, 0.0, 1.0);
		const FVector2D At = Local(G.PingX, G.PingY);
		const double Radius = 6.0 + 28.0 * Age;
		const FLinearColor Ink = (G.bPingAttack ? Cream : BrightBrass) * FLinearColor(1.0f, 1.0f, 1.0f, static_cast<float>(1.0 - Age));
		TArray<FVector2D> Ring;
		for (int32 K = 0; K <= 20; ++K)
		{
			const double A = 2.0 * UE_DOUBLE_PI * K / 20.0;
			// (flattened, as a ring lying on the ground looks from above and aside)
			Ring.Add(At + FVector2D(FMath::Cos(A) * Radius, FMath::Sin(A) * Radius * 0.55));
		}
		Lines(Ring, Ink, 2.0f, 9);
		Fill(At.X - 2.0, At.Y - 2.0, 4.0, 4.0, Ink, 9);
	}

	// ---- The film in a corner (release 2, -TheaterLandCorner; Brian, 24 November 20:38Z): the film director's shot in
	// a small window at the left under the news lines while he commands from his own view, in a brass frame; a click on
	// it, or C, gives the film the whole screen. ----
	if (Film)
	{
		if (CornerBrush.GetResourceObject() != Film)
		{
			CornerBrush.SetResourceObject(Film);
			CornerBrush.ImageSize = FVector2D(480.0f, 270.0f);
			CornerBrush.DrawAs = ESlateBrushDrawType::Image;
		}
		const double Wd = FilmW, Ht = FilmH, X = FilmX, Y = FilmY;
		Fill(X - 2.0, Y - 2.0, Wd + 4.0, Ht + 4.0, Brass, 10);
		Fill(X - 1.0, Y - 1.0, Wd + 2.0, Ht + 2.0, DeskInk, 11);
		if (ShotSeen > 0.0f && DrawnBox(X, Y, Wd, Ht))
		{
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 12, Geometry.ToPaintGeometry(FVector2D(Wd, Ht), FSlateLayoutTransform(FVector2D(X, Y))), &CornerBrush, ESlateDrawEffect::IgnoreTextureAlpha, Shaded(FLinearColor::White, ShotSeen));
		}
		// (its name and its key on a small plate at its foot)
		const FSlateFontInfo FilmFace = Typed(10.0f, true, 30);
		const FString FilmWords = TEXT("THE FILM: C FILLS THE SCREEN");
		Fill(X, Y + Ht - 20.0, WideOf(FilmWords, FilmFace) + 14.0, 20.0, Plate, 13);
		Write(FilmWords, X + 7.0, Y + Ht - 18.0, FilmFace, Cream, 14);
		// (its own word, not the FILM buttons' on the bars: the window stands on the field, where only the left
		// button presses it, OnMouseButtonDown)
		Buttons.Add({ FSlateRect(static_cast<float>(X), static_cast<float>(Y), static_cast<float>(X + Wd), static_cast<float>(Y + Ht)), FString(TEXT("window:film")) });
	}

	// ---- His kept views (release 2; Brian, 24 November 20:38Z, saved views): four small chips under the clock, each
	// with its number: lit where he stands at one, plain where one is kept, faint where none is yet. A click flies
	// there (never kept: it is kept, where his own hand's last move brings the view to rest, LandGeneralEye's
	// KeepView); Shift and a click keeps it anew. F1 to F4, or Option with 1 to 4, do the same. ----
	{
		const FSlateFontInfo ViewsFace = Typed(10.0f, true, 30);
		const double ChipW = 24.0, ChipH = 22.0, ChipGap = 4.0;
		const FString ViewsWord = bClear ? TEXT("KEPT VIEWS") : TEXT("VIEWS");
		const double ChipsW = ChipW * LandGeneralEye::ViewCount + ChipGap * (LandGeneralEye::ViewCount - 1), WordW = WideOf(ViewsWord, ViewsFace);
		double X = Size.X - 22.0 - ChipsW;
		const double Y = bClear ? CameraY + CameraRowH + CameraGap + (S.bFreeView ? CameraRowH + CameraGap : 0.0) + 2.0 : 78.0;
		if (bClear)
		{
			// (the plainer screen: the camera's block, its buttons two a row, his kept views under them)
			Fill(CameraX - 5.0, CameraY - 5.0, CameraW + 10.0, CameraH + 10.0, Plate, 10);
			struct FLens { const TCHAR* Label; const TCHAR* Key; const TCHAR* Action; bool bLit; int32 Row, Col; };
			TArray<FLens> Lens;
			Lens.Add({ TEXT("TOP VIEW"), TEXT("O"), TEXT("general:topview"), S.GeneralEye.TopView(), 0, 0 });
			Lens.Add({ TEXT("FILM"), TEXT("C"), TEXT("general:film"), false, 0, 1 });
			if (S.bFreeView)
			{
				Lens.Add({ TEXT("HILL VIEW"), TEXT("I"), TEXT("general:hillview"), S.GeneralEye.HillView(), 1, 0 });
				Lens.Add({ TEXT("LOCK ON"), TEXT("J"), TEXT("general:lockon"), LockLit(S), 1, 1 });
			}
			if (bFieldMap && bMapFolded)
			{
				Lens.Add({ TEXT("FIELD MAP"), TEXT("M"), TEXT("map:fold"), false, CameraRows - 1, 2 });
			}
			const FSlateFontInfo LensFace = Typed(10.0f, true, 0);
			const double FirstW = 108.0;
			for (const FLens& One : Lens)
			{
				const double LX = One.Col == 1 ? CameraX + FirstW + CameraGap : CameraX, LY = CameraY + One.Row * (CameraRowH + CameraGap);
				const double LW = One.Col == 0 ? FirstW : One.Col == 1 ? CameraW - FirstW - CameraGap : CameraW;
				const FLinearColor Ink = One.bLit ? DeskInk : Cream, Ground = One.bLit ? FLinearColor(Brass.R, Brass.G, Brass.B, 1.0f) : Leather;
				Fill(LX, LY, LW, CameraRowH, Brass, 11);
				Fill(LX + 1.0, LY + 1.0, LW - 2.0, CameraRowH - 2.0, Ground, 12);
				const double CapW = WideOf(One.Key, LensFace) + 9.0, CapX = LX + LW - CapW - 5.0;
				Write(One.Label, LX + 6.0, LY + 5.0, LensFace, Ink, 13);
				Fill(CapX, LY + 5.0, CapW, CameraRowH - 10.0, Ink * FLinearColor(1.0f, 1.0f, 1.0f, 0.7f), 13);
				Fill(CapX + 1.0, LY + 6.0, CapW - 2.0, CameraRowH - 12.0, Ground, 14);
				Write(One.Key, CapX + 4.5, LY + 5.0, LensFace, Ink, 15);
				Buttons.Add({ FSlateRect(static_cast<float>(LX), static_cast<float>(LY), static_cast<float>(LX + LW), static_cast<float>(LY + CameraRowH)), One.Action });
			}
			Write(ViewsWord, CameraX + 2.0, Y + 3.0, ViewsFace, Muted, 11);
		}
		else
		{
			Fill(X - WordW - 17.0, Y - 4.0, WordW + 17.0 + ChipsW + 6.0, ChipH + 8.0, Plate, 10);
			Write(ViewsWord, X - WordW - 9.0, Y + 3.0, ViewsFace, Muted, 11);
		}
		for (int32 K = 0; K < LandGeneralEye::ViewCount; ++K)
		{
			const bool bKept = S.GeneralEye.ViewKept(K), bAt = S.GeneralEye.ViewAt() == K;
			const FLinearColor Ink = bAt ? DeskInk : bKept ? Cream : Muted;
			Fill(X, Y, ChipW, ChipH, bKept ? Brass : Track, 11);
			Fill(X + 1.0, Y + 1.0, ChipW - 2.0, ChipH - 2.0, bAt ? FLinearColor(Brass.R, Brass.G, Brass.B, 1.0f) : Leather, 12);
			// (by their own keys: "1" in a box was a unit group's number, and the key 1 answered so)
			const FString Number = bClear ? FString::Printf(TEXT("F%d"), K + 1) : FString::FromInt(K + 1);
			Write(Number, X + (ChipW - WideOf(Number, ChipFace)) * 0.5, Y + 3.0, ChipFace, Ink, 13);
			Buttons.Add({ FSlateRect(static_cast<float>(X), static_cast<float>(Y), static_cast<float>(X + ChipW), static_cast<float>(Y + ChipH)), FString::Printf(TEXT("general:view:%d"), K) });
			X += ChipW + ChipGap;
		}
		// (the spotter's mark's lines, under them, while its rings are up: worked out with the rings' words above)
		for (int32 K = 0; K < SpotterLines.Num(); ++K)
		{
			const double LineW = WideOf(SpotterLines[K], SpotterFace), LineY = (bClear ? 78.0 : Y + ChipH + 8.0) + 20.0 * K;
			Fill(Size.X - 22.0 - LineW - 12.0, LineY, LineW + 18.0, 20.0, Plate, 10);
			Write(SpotterLines[K], Size.X - 22.0 - LineW - 3.0, LineY + 2.0, SpotterFace, K == 0 ? Cream : Muted, 11);
		}
	}

	// ---- What a click would do, by the pointer. ----
	// (not while a question stands in the middle of the screen, where a click gives no order; and on the plainer screen not
	// for a pointer left lying: two seconds after it last moved the words go, but for an order armed and waiting for its place)
	if (G.PointerX != PointerWasX || G.PointerY != PointerWasY || PointerMoved > S.Real)
	{
		PointerWasX = G.PointerX;
		PointerWasY = G.PointerY;
		PointerMoved = S.Real;
	}
	// (what an attack would cost, release 2 `odds`, is a few words to read: it stays longer)
	const LandOdds::Read* Odds = G.Would == "ATTACK" ? G.Odds.Now() : nullptr;
	const bool bPointerRests = bClear && G.Armed.empty() && S.Real - PointerMoved > (Odds ? 8.0 : 2.0);
	constexpr double OddsH = 70.0;
	const FSlateFontInfo OddsFace = Typed(11.0f, true, 30), OddsWhyFace = Serif(TEXT("Regular"), 13.0f);
	auto OddsWide = [&]() -> double
	{
		return 22.0 + FMath::Max(WideOf(TEXT("ATTACK: ") + Wide(LandOdds::Head(*Odds)), OddsFace), FMath::Max(WideOf(Wide(LandOdds::Trade(*Odds)), OddsWhyFace), WideOf(Wide(LandOdds::Others(*Odds)), OddsWhyFace)));
	};
	// (ATTACK: COSTLY, and why in two lines, on a dark plate PW wide, over everything of his screen)
	auto PaintOdds = [&](double PX, double PY, double PW)
	{
		// (green, brass, amber and red, so that the word is known before it is read)
		const FLinearColor Ink = Odds->Says == LandOdds::Word::Good ? Leaf : Odds->Says == LandOdds::Word::Even ? BrightBrass : Odds->Says == LandOdds::Word::Costly ? Amber : FLinearColor(FColor::FromHex(TEXT("E27159")));
		const FString Told = TEXT("ATTACK: ");
		Fill(PX, PY, PW, OddsH, FLinearColor(Plate.R, Plate.G, Plate.B, 0.92f), 31);
		Fill(PX, PY, 3.0, OddsH, Ink, 32);
		Write(Told, PX + 11.0, PY + 6.0, OddsFace, BrightBrass, 32);
		Write(Wide(LandOdds::Head(*Odds)), PX + 11.0 + WideOf(Told, OddsFace), PY + 6.0, OddsFace, Ink, 32);
		Write(Wide(LandOdds::Trade(*Odds)), PX + 11.0, PY + 25.0, OddsWhyFace, Cream, 32);
		Write(Wide(LandOdds::Others(*Odds)), PX + 11.0, PY + 44.0, OddsWhyFace, Muted, 32);
	};
	// (the pointer is on the tag of the very enemy asked about: its card is up, and the chances stand on it)
	auto OddsOn = [&](int32 Block) -> bool { return Odds && Block >= 0 && GeneralHeld < 0 && Block == G.OddsFoe; };
	if (!G.Would.empty() && G.PointerX >= 0.0 && !bPointerRests && !AfterAsking(&S) && !(bClear && G.bAllBackAsk))
	{
		const FVector2D At = Local(G.PointerX, G.PointerY);
		const FString Words = Wide(G.Would);
		const FSlateFontInfo Face = Typed(11.0f, true, 30);
		if (Odds)
		{
			// (on its own plate by the pointer, clear of the reports; on the enemy's card instead where that is up: below)
			if (!OddsOn(HoverBlock))
			{
				std::vector<LandOdds::Box> NewsTaken;
				for (const FSlateRect& News : NewsBoxes)
				{
					if (News.Right > News.Left)
					{
						NewsTaken.push_back({ News.Left, News.Top, News.Right, News.Bottom });
					}
				}
				const LandOdds::Box On = LandOdds::Place(At.X, At.Y, OddsWide(), OddsH, { 8.0, FieldTop, Size.X - 8.0, OrdersY - 8.0 }, NewsTaken);
				PaintOdds(On.Left, On.Top, On.Right - On.Left);
			}
		}
		else
		{
			Fill(At.X + 16.0, At.Y + 16.0, WideOf(Words, Face) + 12.0, 20.0, Plate, 10);
			Write(Words, At.X + 22.0, At.Y + 17.0, Face, BrightBrass, 11);
		}
	}

	// ---- The setup step's word, on the desk strip under the title band: one line in sentence case, then the woods'. ----
	if (TopWords.Num() > 0)
	{
		const FSlateFontInfo Face = Serif(TEXT("Regular"), 13.0f);
		for (int32 K = 0; K < TopWords.Num(); ++K)
		{
			const double WW = WideOf(TopWords[K], Face), SY = TopWordsY + 26.0 * K;
			Fill(TopMiddle - WW * 0.5 - 10.0, SY, WW + 20.0, 24.0, Plate, 10);
			Write(TopWords[K], TopMiddle - WW * 0.5, SY, Face, TopLeaf == 0 || K < TopLeaf ? BrightBrass : Leaf, 11);
		}
	}
	else if (Clip.Deploying())
	{
		TArray<FString> Said = { SetupWords[0] };
		if (!G.WoodsField.empty())
		{
			Said.Add(SetupWords[1]);
		}
		double SY = 76.0;
		const FSlateFontInfo Face = Serif(TEXT("Regular"), 13.0f);
		for (int32 K = 0; K < Said.Num(); ++K)
		{
			const double WW = WideOf(Said[K], Face);
			Fill(Size.X * 0.5 - WW * 0.5 - 10.0, SY, WW + 20.0, 24.0, Plate, 10);
			// (its letters' tails inside its plate: 3 lower they hung out of it)
			Write(Said[K], Size.X * 0.5 - WW * 0.5, SY + (bTagRoom ? 0.0 : 3.0), Face, K == 0 ? BrightBrass : Leaf, 11);
			SY += 26.0;
		}
	}

	// ---- The foot: his units' cards in one row (never wrapping: it scrolls), and at its right end BEGIN THE BATTLE while he
	// deploys, and the clock's and the camera's buttons where the top bar has no room for them. ----
	double RowRight = FootRight;
	{
		struct FPart { const TCHAR* Label; const TCHAR* Key; const TCHAR* Action; bool bLit; };
		TArray<FPart> Ends;
		if (Clip.Deploying())
		{
			Button(TEXT("BEGIN THE BATTLE"), TEXT("SPACE"), TEXT("general:begin"), BarRight - ButtonWidth(TEXT("BEGIN THE BATTLE"), TEXT("SPACE")), OrdersY, true, false, 12);
		}
		if (!bControlsOnTop)
		{
			// (first in the plainer screen's row, as under the clock: SCREENS8-3)
			const bool bAllBack = !Clip.Deploying() && MayAllBack(S);
			if (bClear && bAllBack)
			{
				Ends.Add({ TEXT("ALL FALL BACK"), TEXT("L"), TEXT("general:allback"), false });
			}
			if (!Clip.Deploying())
			{
				// (groups on the number keys, release 2: the pace's buttons lose their number marks and one small muted
				// mark of the minus and plus keys stands after them: a part with no action, words only)
				Ends.Add({ S.SpeedNow <= 0.0 ? TEXT("GO ON") : TEXT("PAUSE"), TEXT("SPACE"), S.SpeedNow <= 0.0 ? TEXT("speed:on") : TEXT("speed:0"), S.SpeedNow <= 0.0 });
				Ends.Add({ TEXT("\u00D71"), bGroupKeys ? TEXT("") : TEXT("1"), TEXT("speed:1"), S.SpeedNow > 0.0 && FMath::IsNearlyEqual(S.Speed, 1.0) });
				Ends.Add({ TEXT("\u00D72"), bGroupKeys ? TEXT("") : TEXT("2"), TEXT("speed:2"), S.SpeedNow > 0.0 && FMath::IsNearlyEqual(S.Speed, 2.0) });
				Ends.Add({ TEXT("\u00D74"), bGroupKeys ? TEXT("") : TEXT("3"), TEXT("speed:4"), S.SpeedNow > 0.0 && FMath::IsNearlyEqual(S.Speed, 4.0) });
				if (bGroupKeys)
				{
					Ends.Add({ TEXT("\u2212"), TEXT(""), TEXT("pace:slower"), false });
					Ends.Add({ TEXT("+"), TEXT(""), TEXT("pace:faster"), false });
				}
			}
			if (!bClear)
			{
				Ends.Add({ TEXT("FILM"), TEXT("C"), TEXT("general:film"), false });
				Ends.Add({ TEXT("TOP VIEW"), TEXT("O"), TEXT("general:topview"), S.GeneralEye.TopView() });
			}
			if (S.bFreeView && !bClear)
			{
				Ends.Add({ TEXT("HILL VIEW"), TEXT("I"), TEXT("general:hillview"), S.GeneralEye.HillView() });
				Ends.Add({ TEXT("LOCK ON"), TEXT("J"), TEXT("general:lockon"), LockLit(S) });
			}
			if (!bClear && bAllBack)
			{
				Ends.Add({ TEXT("ALL FALL BACK"), TEXT("L"), TEXT("general:allback"), false });
			}
		}
		// (the map of the field folded away leaves its button at the row's right end, wherever the clock's buttons stand)
		if (bFieldMap && bMapFolded && !bClear)
		{
			Ends.Add({ TEXT("FIELD MAP"), TEXT("M"), TEXT("map:fold"), false });
		}
		double Whole = 0.0;
		for (const FPart& P : Ends)
		{
			Whole += (P.Action[0] ? ButtonWidth(P.Label, P.Key) : WideOf(P.Label, BarFace)) + 6.0;
		}
		double X = FootRight - Whole + 6.0;
		RowRight = Ends.Num() > 0 ? X - 10.0 : FootRight;
		for (const FPart& P : Ends)
		{
			if (!P.Action[0])
			{
				Write(P.Label, X, RowY + (CardH - 28.0) * 0.5 + 5.0, BarFace, Muted, 14);
				X += WideOf(P.Label, BarFace) + 6.0;
				continue;
			}
			X = Button(P.Label, P.Key, P.Action, X, RowY + (CardH - 28.0) * 0.5, P.bLit, false, 12);
		}
	}
	double CardsH = Size.Y - RowY;
	{
		TArray<const LandCommand::Tag*> Mine;
		for (const LandCommand::Tag& T : Clip.Tags())
		{
			if (T.bMine)
			{
				Mine.Add(&T);
			}
		}
		const int32 Count = Mine.Num();
		const double ArrowW = 28.0;
		double Room = RowRight - 18.0;
		double CW = Count > 0 ? FMath::Clamp((Room - CardGap * (Count - 1)) / Count, bClear ? 92.0 : 112.0, 178.0) : 178.0;
		int32 Fit = FMath::Max(1, static_cast<int32>((Room + CardGap) / (CW + CardGap)));
		int32 First = 0;
		const bool bScroll = Fit < Count;
		if (bScroll)
		{
			Room -= 2.0 * (ArrowW + CardGap);
			Fit = FMath::Max(1, static_cast<int32>((Room + CardGap) / (CW + CardGap)));
			First = FMath::Clamp(CardFirst, 0, Count - Fit);
		}
		// (the plainer screen in a big battle, release 2: at Voronezh, a campaign battle of 68 units drawn in the cloud on
		// 25 December 2026, eight cards are in view, the arrows turned the row one card at a press, sixty presses to its
		// end, and a unit taken in hand on the field kept its card out of sight. An army of more than two rows full is
		// turned a row at a press; and when the units in hand change and none of them has its card in view, the row turns
		// so that it begins with the first of them. Only then: the arrows still turn the row freely while he holds a unit.)
		CardStep = bClear && bScroll && Count > 2 * Fit ? Fit : 1;
		{
			int32 HandFirst = -1, HandCount = 0;
			bool bHandInView = false;
			for (int32 K = 0; K < Count; ++K)
			{
				if (Mine[K]->bChosen)
				{
					HandFirst = HandFirst < 0 ? K : HandFirst;
					++HandCount;
					bHandInView = bHandInView || (K >= First && K < First + Fit);
				}
			}
			const int32 HandMark = HandFirst < 0 ? -1 : Mine[HandFirst]->Block * 1000 + HandCount;
			if (bClear && bScroll && HandMark != CardHand && HandFirst >= 0 && !bHandInView)
			{
				First = FMath::Clamp(HandFirst, 0, Count - Fit);
			}
			CardHand = HandMark;
		}
		CardFirst = First;
		// (the UI director, 20:52Z: line 1 the full name alone, bold at about 13 px as Brian sees it; line 2 the kind word at
		// about 12, and at its right the command chip and at most one mark of how it stands)
		const FSlateFontInfo NameFace = Typed(9.5f, true, 0), SmallNameFace = Typed(8.0f, true, 0), KindFace = Typed(bClear ? 8.7f : 8.8f, false, 0);
		double X = 18.0;
		auto Arrow = [&](bool bBack, double AX, bool bLive)
		{
			Fill(AX, RowY, ArrowW, CardH, bLive ? Brass : Track, 12);
			Fill(AX + 1.0, RowY + 1.0, ArrowW - 2.0, CardH - 2.0, Leather, 13);
			const double MX = AX + ArrowW * 0.5, MY = RowY + CardH * 0.5, D = bBack ? -1.0 : 1.0;
			Lines({ FVector2D(MX - 4.0 * D, MY - 8.0), FVector2D(MX + 4.0 * D, MY), FVector2D(MX - 4.0 * D, MY + 8.0) }, bLive ? BrightBrass : Muted, 2.0f, 14);
			if (bLive)
			{
				Buttons.Add({ FSlateRect(static_cast<float>(AX), static_cast<float>(RowY), static_cast<float>(AX + ArrowW), static_cast<float>(RowY + CardH)), bBack ? FString(TEXT("cards:back")) : FString(TEXT("cards:next")) });
			}
		};
		if (bScroll)
		{
			Arrow(true, X, First > 0);
			X += ArrowW + CardGap;
		}
		// (the plainer screen: one size for the names of the whole row: where one of them needs the smaller letters, all
		// have them)
		bool bSmallNames = false;
		for (int32 K = First; bClear && !bSmallNames && K < FMath::Min(Count, First + Fit); ++K)
		{
			const LandCommand::Tag& T = *Mine[K];
			bSmallNames = WideOf(Wide(T.Short.empty() ? T.Name : T.Short).ToUpper(), NameFace) > CW - 12.0 - (bGroupKeys && T.Group > 0 ? 19.0 : 0.0);
		}
		for (int32 K = First; K < FMath::Min(Count, First + Fit); ++K)
		{
			const LandCommand::Tag& T = *Mine[K];
			const bool bGone = !T.bOrderable;
			if (T.bChosen)
			{
				Fill(X - 2.0, RowY - 2.0, CW + 4.0, CardH + 4.0, BrightBrass, 12);
			}
			Fill(X, RowY, CW, CardH, bGone ? Track : Paper, 13);
			if (bClear && !bGone && HisOwn(T))
			{
				// (the plainer screen: a unit under his own orders has its name on brass)
				Fill(X, RowY, CW, 21.0, Brass, 13);
			}
			// (its group's number, release 2: a small chip at the card's top left, its name after it; a click on the chip
			// takes the whole group in hand)
			const double TiedW = bGroupKeys && T.Group > 0 ? 19.0 : 0.0;
			if (TiedW > 0.0)
			{
				TiedChip(T.Group, X + 4.0, RowY + 3.0, 14);
			}
			// (line 1: its name and who commands it; line 2: its kind and how it stands)
			FString OwnerWords, StateWords;
			FLinearColor OwnerPaper = Track, OwnerInk = Cream, StatePaper = Track, StateInk = Cream;
			double Air = -1.0;
			if (!bGone)
			{
				OwnerOf(T, OwnerWords, OwnerPaper, OwnerInk, Air);
			}
			if (bClear)
			{
				OwnerWords.Reset();
			}
			StateOf(T, StateWords, StatePaper, StateInk);
			const double ChipH = 18.0, LineY = RowY + 22.0;
			// Line 1: its full name. A name wider than the card steps down to about 11 px first, still over the floor; only
			// one too wide at 11 takes the army's short words (the UI director, 20:56Z), and only one too wide even so is cut.
			FString Name = Wide(T.Short.empty() ? T.Name : T.Short).ToUpper();
			FSlateFontInfo LineFace = bSmallNames ? SmallNameFace : NameFace;
			if (WideOf(Name, LineFace) > CW - 12.0 - TiedW)
			{
				LineFace = SmallNameFace;
			}
			if (WideOf(Name, LineFace) > CW - 12.0 - TiedW)
			{
				for (const auto& Pair : ShorterUnitWords)
				{
					if (WideOf(Name, LineFace) <= CW - 12.0 - TiedW)
					{
						break;
					}
					Name.ReplaceInline(Pair[0], Pair[1], ESearchCase::CaseSensitive);
				}
			}
			// (still running out of its card, as "PANZER-REGT. 13" and "3RD BLACKSHIRT LEGION" on the plainer screen's narrow
			// cards: each ran on over the next card's name, and the last card's under the arrow; campaign battles of
			// Germany's and Italy's drawn in the cloud, 25 December 2026. First it takes shorter words still and loses the
			// gaps after them ("PZ.REGT.13", "101ST ABN.", "1ST INF.RGT."); a name too long even so is cut with three dots,
			// its end kept where the end says which it is (a number, the letter of COMBAT COMMAND A, B or R, or a gun team's
			// MGS or MORTARS). A name over its
			// neighbour's is no name for either, and the whole of it stands on the plate that comes up under the pointer.
			// A name that only crowds its card's margin stays as it was.)
			const double NameRoom = CW - 8.0 - TiedW;
			if (WideOf(Name, LineFace) > NameRoom)
			{
				static const TCHAR* const Shortest[][2] = { { TEXT(". "), TEXT(".") }, { TEXT("PANZER-"), TEXT("PZ.") }, { TEXT("AIRBORNE"), TEXT("ABN.") }, { TEXT("REGT."), TEXT("RGT.") }, { TEXT("COMMAND"), TEXT("CMD.") } };
				FString Tried = Name;
				for (const auto& Pair : Shortest)
				{
					if (WideOf(Tried, LineFace) <= NameRoom)
					{
						break;
					}
					Tried.ReplaceInline(Pair[0], Pair[1], ESearchCase::CaseSensitive);
				}
				if (WideOf(Tried, LineFace) <= NameRoom)
				{
					Name = Tried;
				}
				else
				{
					FString Tail;
					int32 Last = Name.Len() - 1;
					while (Last > 0 && Name[Last] != TEXT(' '))
					{
						--Last;
					}
					if (Last > 0 && (!T.Team.empty() || Last == Name.Len() - 2 || (Name[Last + 1] >= TEXT('0') && Name[Last + 1] <= TEXT('9'))))
					{
						Tail = Name.Mid(Last);
						Name = Name.Left(Last);
					}
					while (Name.Len() > 1 && WideOf(Name + TEXT("\u2026") + Tail, LineFace) > NameRoom)
					{
						Name = Name.LeftChop(1);
					}
					Name = Name.TrimEnd() + TEXT("\u2026") + Tail;
				}
			}
			Write(Name, X + 6.0 + TiedW, RowY + 4.0 + (LineFace.Size < NameFace.Size ? 1.0 : 0.0), LineFace, bGone ? Muted : DeskInk, 14);
			// Line 2, from the right: who commands it, then at most one mark of how it stands (gone, running, help late or
			// dug in as a chip; help coming as the hourglass and its time; else hidden in the woods), then its kind.
			double Right = X + CW - 4.0;
			if (bClear && Air < 0.0 && StateWords.IsEmpty())
			{
				// (the plainer screen: its kind's sign at the card's corner, so that the tanks are found at a glance)
				KitSign(KindSign(T), Right - 17.0, LineY, 17.0, bGone ? Muted : InkSoft, 14);
				Right -= 18.0;
			}
			// (the plainer screen's narrow cards: an order's time on the air and the chip of how the unit stands do not both
			// fit on line 2, and the chip ran out of its card over its neighbour's (Volhynia, June 1944: LOSING beside
			// "1:19", drawn in the cloud 25 December 2026). The chip is the news: the time gives way and the radio's sign
			// alone, on a narrow chip of its own, says an order is on its way (LOSING and SHAKEN leave it just room on a
			// card of eight to the page); where even the sign has no room beside the chip, the sign goes too.)
			int32 AirShown = 2;
			if (bClear && Air >= 0.0 && !StateWords.IsEmpty())
			{
				const double StateNeeds = StateWords.StartsWith(TEXT("HELP IN ")) ? 15.0 + WideOf(StateWords.RightChop(8), ChipFace) + 8.0
					: DrawChip(StateWords, StatePaper, StateInk, -1.0, 0.0, 0.0, ChipH, false, 0);
				if (DrawChip(OwnerWords, OwnerPaper, OwnerInk, Air, 0.0, 0.0, ChipH, false, 0) + 4.0 + StateNeeds > Right - (X + 6.0))
				{
					AirShown = 17.0 + 2.0 + StateNeeds <= Right - (X + 4.0) ? 1 : 0;
				}
			}
			if (AirShown == 1)
			{
				Fill(Right - 17.0, LineY, 17.0, ChipH, OwnerPaper, 14);
				RadioSign(Right - 15.0, LineY + (ChipH - 13.0) * 0.5, 13.0, OwnerInk, 15);
				Right -= 19.0;
			}
			else if (AirShown == 2 && (!OwnerWords.IsEmpty() || Air >= 0.0))
			{
				const double OwnerW = DrawChip(OwnerWords, OwnerPaper, OwnerInk, Air, 0.0, 0.0, ChipH, false, 0);
				DrawChip(OwnerWords, OwnerPaper, OwnerInk, Air, Right - OwnerW, LineY, ChipH, true, 14);
				Right -= OwnerW + 4.0;
			}
			if (StateWords.StartsWith(TEXT("HELP IN ")))
			{
				const FString Time = StateWords.RightChop(8);
				const double MarkW = 15.0 + WideOf(Time, ChipFace) + 8.0;
				Fill(Right - MarkW, LineY, MarkW, ChipH, StatePaper, 14);
				KitSign(TEXT("hourglass"), Right - MarkW + 2.0, LineY + 2.0, 14.0, StateInk, 15);
				Write(Time, Right - MarkW + 16.0, LineY + (ChipH - 17.0) * 0.5, ChipFace, StateInk, 15);
				Right -= MarkW + 4.0;
			}
			else if (!StateWords.IsEmpty())
			{
				const double StateW = DrawChip(StateWords, StatePaper, StateInk, -1.0, 0.0, 0.0, ChipH, false, 0);
				DrawChip(StateWords, StatePaper, StateInk, -1.0, Right - StateW, LineY, ChipH, true, 14);
				Right -= StateW + 4.0;
			}
			else if (T.bHidden && !(bClear && T.OrderKind == "withdraw"))
			{
				// (hidden in woods from the enemy: Brian's forest mark on the tile, 22 November 04:19Z. The plainer screen: not
				// on one that falls back through them, which lies in wait for nobody and needs the room for its words)
				Forest(Right - 18.0, LineY, 18.0, LeafInk, 14);
				Right -= 22.0;
			}
			// (once the battle runs, what it is doing; else, or where neither its words nor their short form fit, its kind's
			// word, or where the line has no room for that, the kit's sign: the plate still names it)
			const TCHAR* DoingShort = nullptr;
			bool bBusy = true;
			const TCHAR* Doing = Clip.Deploying() || !StateWords.IsEmpty() || bGone ? nullptr : DoingWords(T, DoingShort, bBusy);
			// (release 2, `fares`: a fight that goes his way says so, in the woods' green)
			FLinearColor DoingInk = bBusy ? DeskInk : InkSoft;
			if (Doing && FCString::Strcmp(Doing, TEXT("FIGHTING")) == 0)
			{
				const LandFares::Fare* Fare = FareOf(T);
				if (Fare && Fare->Says == LandFares::Word::Winning)
				{
					Doing = TEXT("WINNING");
					DoingInk = LeafInk;
				}
			}
			const TCHAR* DoingFits = Doing && WideOf(Doing, KindFace) <= Right - (X + 6.0) ? Doing
				: DoingShort && WideOf(DoingShort, KindFace) <= Right - (X + 6.0) ? DoingShort : nullptr;
			if (bClear && Doing && !DoingFits)
			{
				// (the plainer screen's narrow cards: a shorter word still, rather than none)
				static const TCHAR* const Least[][2] = { { TEXT("FALLING BACK"), TEXT("RETREAT") }, { TEXT("FIRING INTO COVER"), TEXT("FIRING") }, { TEXT("PINNED BY THE ENEMY"), TEXT("PINNED") },
					{ TEXT("AT THE DOUBLE"), TEXT("HURRY") }, { TEXT("CHARGING"), TEXT("CHARGE") }, { TEXT("ATTACKING"), TEXT("ATTACK") }, { TEXT("MOVING UP"), TEXT("MOVING") }, { TEXT("IN AMBUSH"), TEXT("AMBUSH") },
					{ TEXT("AWAITING ORDERS"), TEXT("WAITING") }, { TEXT("FIGHTING"), TEXT("FIGHT") }, { TEXT("WINNING"), TEXT("WINS") } };
				for (const auto& Pair : Least)
				{
					if (FCString::Strcmp(Doing, Pair[0]) == 0 && WideOf(Pair[1], KindFace) <= Right - (X + 6.0))
					{
						DoingFits = Pair[1];
					}
				}
			}
			const FString Kind = KindWord(T);
			if (DoingFits)
			{
				Write(DoingFits, X + 6.0, LineY + 1.0, KindFace, DoingInk, 14);
			}
			else if (WideOf(Kind, KindFace) <= Right - (X + 6.0))
			{
				Write(Kind, X + 6.0, LineY + 1.0, KindFace, InkSoft, 14);
			}
			else if (Right - (X + 6.0) >= 16.0)
			{
				KitSign(KindSign(T), X + 5.0, LineY + 1.0, 16.0, InkSoft, 14);
			}
			Fill(X, RowY + CardH - 3.0, CW, 3.0, Leather, 14);
			Fill(X, RowY + CardH - 3.0, CW * FMath::Clamp(T.Str, 0.0, 1.0), 3.0, T.Mor < 0.4 ? ShakenInk : Brass, 15);
			if (T.bOrderable)
			{
				Buttons.Add({ FSlateRect(static_cast<float>(X), static_cast<float>(RowY), static_cast<float>(X + CW), static_cast<float>(RowY + CardH)), FString::Printf(TEXT("pick:%d"), T.Block) });
				// (the chip's own button, after the card's so that it is the one a press on it finds)
				if (TiedW > 0.0)
				{
					Buttons.Add({ FSlateRect(static_cast<float>(X + 2.0), static_cast<float>(RowY + 1.0), static_cast<float>(X + 22.0), static_cast<float>(RowY + 21.0)), FString::Printf(TEXT("general:group:%d"), T.Group) });
				}
			}
			X += CW + CardGap;
		}
		if (bScroll)
		{
			Arrow(false, X, First + Fit < Count);
		}
	}

	// ---- While he places his army: SEND A PATROL for men on foot in his hand, where he attacks and night patrols are on
	// (release 2; Brian, 22 November 17:33Z), at the left of the bar BEGIN THE BATTLE stands on. ----
	if (bHand && Clip.Deploying() && Clip.Side() == 0 && !Clip.Waiters().empty() && FLandLive::RuleNow(TEXT("patrol")) && FLandLive::RuleNow(TEXT("hide")))
	{
		Button(TEXT("SEND A PATROL TONIGHT"), TEXT(""), TEXT("general:patrol"), 18.0, OrdersY, false, false, 12);
	}

	// ---- While he places his army: DRAW UP (release 2; Brian, 26 November 2026: "i should be able to move my units in a
	// formation before the battle begins during the deployed phase"), on the bar's row between SEND A PATROL TONIGHT and
	// BEGIN THE BATTLE: a small muted label with its key, then LINE, TWO LINES, WEDGE, COLUMN. With units in hand they
	// act on those, with none on all of his; the one last drawn is lit until he drags a unit by hand. Under the pointer
	// a button says what a click would do, in a sentence above the row. Words and places the UI director's (26
	// November 2026, 03:51Z and 04:22Z). ----
	if (bDrawUp)
	{
		struct FDrawn { const TCHAR* Label; const char* Kind; const TCHAR* Action; const TCHAR* Would; };
		static const FDrawn Drawn[] = {
			{ TEXT("LINE"), "line", TEXT("general:drawup:line"), TEXT("Draw up {who} side by side, facing the enemy, {guns} behind.") },
			{ TEXT("TWO LINES"), "two", TEXT("general:drawup:two"), TEXT("Draw up {who} in two lines, one behind the other, {guns} behind.") },
			{ TEXT("WEDGE"), "wedge", TEXT("general:drawup:wedge"), TEXT("Draw up {who} in a wedge, its point toward the enemy, {guns} behind.") },
			{ TEXT("COLUMN"), "column", TEXT("general:drawup:column"), TEXT("Draw up {who} one behind another, {guns} at the rear.") } };
		const FString DrawWord = TEXT("DRAW UP"), DrawKey = TEXT("U"), NoKey = FString();
		const double DrawCapW = WideOf(DrawKey, CapFace) + 10.0;
		const double DrawLabelW = WideOf(DrawWord, BarFace) + 8.0 + DrawCapW + 12.0;
		double DrawW = DrawLabelW - 6.0;
		for (const FDrawn& Form : Drawn)
		{
			DrawW += ButtonWidth(Form.Label, NoKey) + 6.0;
		}
		// (centred between the patrol's button, its room kept whether it shows or not, and BEGIN THE BATTLE)
		const double DrawLeft = 18.0 + ButtonWidth(TEXT("SEND A PATROL TONIGHT"), NoKey) + 14.0;
		const double DrawRight = BarRight - ButtonWidth(TEXT("BEGIN THE BATTLE"), TEXT("SPACE")) - 14.0;
		const double DrawX = FMath::Max(DrawLeft, (DrawLeft + DrawRight - DrawW) * 0.5);
		// (the label and its key's cap on a plate, muted: it names the four, it is not a button)
		Fill(DrawX - 8.0, OrdersY, DrawLabelW - 2.0, 28.0, Plate, 12);
		Write(DrawWord, DrawX, OrdersY + 5.0, BarFace, Muted, 13);
		{
			const double CapX = DrawX + WideOf(DrawWord, BarFace) + 8.0;
			Fill(CapX, OrdersY + 4.0, DrawCapW, 20.0, Muted * FLinearColor(1.0f, 1.0f, 1.0f, 0.7f), 13);
			Fill(CapX + 1.0, OrdersY + 5.0, DrawCapW - 2.0, 18.0, Leather, 14);
			Write(DrawKey, CapX + 5.0, OrdersY + 5.0, CapFace, Muted, 15);
		}
		const FDrawn* OverForm = nullptr;
		double FormX = DrawX + DrawLabelW;
		for (const FDrawn& Form : Drawn)
		{
			const double FormW = ButtonWidth(Form.Label, NoKey);
			if (GeneralHeld < 0 && HoverAt.X >= FormX && HoverAt.X < FormX + FormW && HoverAt.Y >= OrdersY && HoverAt.Y < OrdersY + 28.0)
			{
				OverForm = &Form;
			}
			FormX = Button(Form.Label, NoKey, Form.Action, FormX, OrdersY, G.DrawnUp == Form.Kind, false, 12);
		}
		if (OverForm)
		{
			// ("those in hand", or "your units" with none in hand; "and support teams" only where his army has them)
			bool bTeams = false;
			for (const LandCommand::Tag& Each : Clip.Tags())
			{
				bTeams = bTeams || (Each.bMine && !Each.Team.empty());
			}
			const FString Would = FString(OverForm->Would).Replace(TEXT("{who}"), bHand ? TEXT("those in hand") : TEXT("your units"), ESearchCase::CaseSensitive)
				.Replace(TEXT("{guns}"), bTeams ? TEXT("guns and support teams") : TEXT("guns"), ESearchCase::CaseSensitive);
			const FSlateFontInfo WouldFace = Serif(TEXT("Regular"), 13.0f);
			const double WouldW = WideOf(Would, WouldFace);
			const double WouldX = FMath::Clamp(DrawX + DrawW * 0.5 - WouldW * 0.5, 28.0, FMath::Max(28.0, BarRight - 10.0 - WouldW));
			Fill(WouldX - 10.0, OrdersY - 30.0, WouldW + 20.0, 24.0, Plate, 15);
			Write(Would, WouldX, OrdersY - 27.0, WouldFace, BrightBrass, 16);
		}
	}

	// ---- The orders of the unit in hand, just above the cards, only while one is in hand and only those it can give
	// (the UI director, 18:26Z: none dimmed, CUT A GAP, LAY SMOKE and HOLD TILL RELIEVED only where they can be used). ----
	if (bHand && !Clip.Deploying() && !G.bAllBack)
	{
		struct FPart { const TCHAR* Label; const TCHAR* Key; const TCHAR* Action; bool bLit; };
		TArray<FPart> Parts;
		Parts.Add({ TEXT("AT THE DOUBLE"), TEXT("G"), TEXT("general:double"), G.Armed == "double" });
		// (of a broken army the rules take only a way back, at the double or not: afterCommand in src/battle/land/sim.ts)
		const bool bOnlyBack = HisBroke(&S);
		if (!bOnlyBack)
		{
			Parts.Add({ TEXT("HOLD"), TEXT("H"), TEXT("general:hold"), false });
			Parts.Add({ TEXT("FIRE ON"), TEXT("F"), TEXT("general:fire"), G.Armed == "fire" });
		}
		// (a tank with hedge cutters, a section with smoke left; Brian, 22 November 14:19Z)
		if (!bOnlyBack && Clip.Cutter() >= 0)
		{
			Parts.Add({ TEXT("CUT A GAP"), TEXT("X"), TEXT("general:gap"), G.Armed == "gap" });
		}
		if (!bOnlyBack && !Clip.Smokers().empty())
		{
			Parts.Add({ TEXT("LAY SMOKE"), TEXT("K"), TEXT("general:smoke"), G.Armed == "smoke" });
		}
		Parts.Add({ TEXT("FALL BACK"), TEXT("R"), TEXT("general:fallback"), false });
		// (hold until relieved: while a corps of his is coming up from next door, for the units on foot in hand)
		if (!bOnlyBack && Clip.HelpComing() && !Clip.Waiters().empty())
		{
			Parts.Add({ TEXT("HOLD TILL RELIEVED"), TEXT("T"), TEXT("general:wait"), false });
		}
		Parts.Add({ TEXT("HAND TO THE STAFF"), TEXT("B"), TEXT("general:staff"), false });
		// (the film with the unit in his hand: Ride with this unit)
		Parts.Add({ TEXT("RIDE WITH THEM"), TEXT("V"), TEXT("general:ride"), false });
		// (every order has its key, so a common order is one press with the mouse on the field, 22 November 23:20Z; where
		// the bar would run past the screen, the key marks go and the keys still work)
		double Whole = 0.0;
		for (const FPart& P : Parts)
		{
			Whole += ButtonWidth(P.Label, P.Key) + 6.0;
		}
		if (bClear && Whole > BarRight - 18.0)
		{
			// (a narrow window: shorter words first, for the keys are what he should learn; at 1,280 wide every one of them
			// went at once)
			static const TCHAR* const Brief[][2] = { { TEXT("RIDE WITH THEM"), TEXT("RIDE") }, { TEXT("HAND TO THE STAFF"), TEXT("TO THE STAFF") }, { TEXT("AT THE DOUBLE"), TEXT("DOUBLE") }, { TEXT("HOLD TILL RELIEVED"), TEXT("TILL RELIEVED") } };
			for (const auto& Pair : Brief)
			{
				if (Whole <= BarRight - 18.0)
				{
					break;
				}
				Whole = 0.0;
				for (FPart& P : Parts)
				{
					P.Label = FCString::Strcmp(P.Label, Pair[0]) == 0 ? Pair[1] : P.Label;
					Whole += ButtonWidth(P.Label, P.Key) + 6.0;
				}
			}
		}
		if (Whole > BarRight - 18.0)
		{
			Whole = 0.0;
			for (FPart& P : Parts)
			{
				P.Key = TEXT("");
				Whole += ButtonWidth(P.Label, P.Key) + 6.0;
			}
		}
		double X = FMath::Max(18.0, BarRight - Whole + 6.0);
		if (bClear)
		{
			// (the plainer screen: over the cards from their left end, whose orders they are written first where it fits)
			X = 18.0;
			const LandCommand::Tag* First = Clip.Chosen().size() == 1 ? Clip.TagOf(Clip.Chosen().front()) : nullptr;
			const FString Who = First ? Wide(First->Short.empty() ? First->Name : First->Short).ToUpper() : FString::Printf(TEXT("%d UNITS"), static_cast<int32>(Clip.Chosen().size()));
			const double WhoW = WideOf(Who, BarFace);
			if (WhoW + 22.0 + Whole <= BarRight - 18.0)
			{
				Fill(X, OrdersY, WhoW + 16.0, 28.0, Plate, 12);
				Write(Who, X + 8.0, OrdersY + 5.0, BarFace, BrightBrass, 13);
				X += WhoW + 22.0;
			}
		}
		for (const FPart& P : Parts)
		{
			X = Button(P.Label, P.Key, P.Action, X, OrdersY, P.bLit, false, 12);
		}
		CardsH = Size.Y - OrdersY;
	}

	// ---- The map of the field in the corner (release 2, its own Options row; Brian, 26 November 2026: "its would be
	// helpful to see a small map of the battle on the bottom right to know where everyone is"): the field small on the
	// screen's plate in a brass hairline, its woods, water and buildings, his ground while he places his army, his units
	// at their frontage and facing (those in hand bright, with a cream edge), the enemy the field shows him in slate,
	// and the outline of what his view sees. A click glides his view there and a drag takes it with the pointer; the
	// chevron at its top right, or M, folds it away. The UI director's marks (26 November 2026, 03:51Z); what it shows
	// is the design director's ruling (03:50Z): the player's sight and nothing more (LandCommand::General::OnMap). The
	// field keeps no mark of an enemy gone from sight, so the map has none to show. ----
	if (MapFrame.Valid())
	{
		const double MX = MapFrame.X, MY = MapFrame.Y, MW = MapFrame.W, MH = MapFrame.H;
		const int32 MapLayer = 18;
		const LandFeed::Field& Land = S.Rec.Ground;
		Fill(MX - 1.0, MY - 1.0, MW + 2.0, MH + 2.0, Plate, MapLayer);
		const FLinearColor Hair = Brass * FLinearColor(1.0f, 1.0f, 1.0f, 0.4f);
		Fill(MX - 1.0, MY - 1.0, MW + 2.0, 1.0, Hair, MapLayer + 1);
		Fill(MX - 1.0, MY + MH, MW + 2.0, 1.0, Hair, MapLayer + 1);
		Fill(MX - 1.0, MY, 1.0, MH, Hair, MapLayer + 1);
		Fill(MX + MW, MY, 1.0, MH, Hair, MapLayer + 1);
		Fill(MX, MY, MW, MH, Leather, MapLayer + 1);
		// (its woods, water and buildings as runs of small squares: made anew only where the map's shape or the field
		// under it is another, told by a count over the field's cells each frame, FNV-1a)
		{
			uint64 Told = 14695981039346656037ull;
			auto Tell = [&Told](uint64 Part) { Told = (Told ^ Part) * 1099511628211ull; };
			Tell(static_cast<uint64>(static_cast<int64>(MW * 64.0)));
			Tell(static_cast<uint64>(static_cast<int64>(MH * 64.0)));
			Tell(MapFrame.bTurned ? 1ull : 0ull);
			Tell(static_cast<uint64>(Land.Cols));
			Tell(static_cast<uint64>(Land.Rows));
			Tell(static_cast<uint64>(Land.Grounds.size()));
			Tell(static_cast<uint64>(Land.Ground.size()));
			Tell(static_cast<uint64>(Land.Storeys.size()));
			for (const uint8 Kind : Land.Ground)
			{
				Tell(static_cast<uint64>(Kind));
			}
			for (const uint8 Tall : Land.Storeys)
			{
				Tell(Tall > 0 ? 1ull : 0ull);
			}
			if (Told != MapPaintOf)
			{
				MapPaint = LandFieldMap::Paints(Land, MapFrame);
				MapPaintOf = Told;
			}
		}
		const FLinearColor WoodsInk = LeafInk * FLinearColor(1.0f, 1.0f, 1.0f, 0.6f);
		for (const LandFieldMap::Run& One : MapPaint.Runs)
		{
			double RunX = 0.0, RunY = 0.0, RunW = 0.0, RunH = 0.0;
			LandFieldMap::RunBox(MapPaint, MapFrame, One, RunX, RunY, RunW, RunH);
			if (RunW > 0.0 && RunH > 0.0)
			{
				Fill(RunX, RunY, RunW, RunH, One.What == LandFieldMap::Paint::Water ? MapWater : One.What == LandFieldMap::Paint::Building ? InkSoft : WoodsInk, MapLayer + 2);
			}
		}
		// (his ground while he places his army: the brass line, 1 wide, held to the map's box)
		if (Clip.Deploying())
		{
			const double* Room = Clip.Room();
			if (Room[2] > Room[0] && Room[3] > Room[1])
			{
				double NearX = 0.0, NearY = 0.0, FarX = 0.0, FarY = 0.0;
				MapFrame.ToMap(Room[0], Room[1], NearX, NearY);
				MapFrame.ToMap(Room[2], Room[3], FarX, FarY);
				const double RoomL = FMath::Clamp(FMath::Min(NearX, FarX), MX, MX + MW - 1.0), RoomR = FMath::Clamp(FMath::Max(NearX, FarX), MX + 1.0, MX + MW);
				const double RoomT = FMath::Clamp(FMath::Min(NearY, FarY), MY, MY + MH - 1.0), RoomB = FMath::Clamp(FMath::Max(NearY, FarY), MY + 1.0, MY + MH);
				Fill(RoomL, RoomT, RoomR - RoomL, 1.0, Brass, MapLayer + 3);
				Fill(RoomL, RoomB - 1.0, RoomR - RoomL, 1.0, Brass, MapLayer + 3);
				Fill(RoomL, RoomT + 1.0, 1.0, FMath::Max(0.0, RoomB - RoomT - 2.0), Brass, MapLayer + 3);
				Fill(RoomR - 1.0, RoomT + 1.0, 1.0, FMath::Max(0.0, RoomB - RoomT - 2.0), Brass, MapLayer + 3);
			}
		}
		// (a block's mark: a stroke along its frontage, as thick as it is deep, never smaller than LandFieldMap's least;
		// Edge more all round, for the cream edge under a unit in hand; its ends held to the map's box)
		auto Stroke = [&](double FieldX, double FieldY, double Front, double Depth, double Facing, double Edge, const FLinearColor& Ink, int32 Layer)
		{
			double Ax = 0.0, Ay = 0.0, Bx = 0.0, By = 0.0, Thick = 0.0;
			LandFieldMap::Mark(MapFrame, FieldX, FieldY, Front, Depth, Facing, Ax, Ay, Bx, By, Thick);
			const double Long = FMath::Sqrt((Bx - Ax) * (Bx - Ax) + (By - Ay) * (By - Ay));
			if (Edge > 0.0 && Long > 1e-6)
			{
				const double Ux = (Bx - Ax) / Long, Uy = (By - Ay) / Long;
				Ax -= Ux * Edge;
				Ay -= Uy * Edge;
				Bx += Ux * Edge;
				By += Uy * Edge;
			}
			const FVector2D EndA(FMath::Clamp(Ax, MX, MX + MW), FMath::Clamp(Ay, MY, MY + MH)), EndB(FMath::Clamp(Bx, MX, MX + MW), FMath::Clamp(By, MY, MY + MH));
			Lines({ EndA, EndB }, Ink, static_cast<float>(Thick + 2.0 * Edge), Layer);
		};
		for (const LandCommand::Tag* Each : Clip.OnMap())
		{
			if (!Each->bMine && !(Each->bKnown && !Each->bVague))
			{
				// (an enemy not yet met, or found only by its fire: a hollow slate outline of the least size, level, 1
				// wide, where the field shows it, so that it never reads as a unit he has seen: the UI director, 05:35Z)
				double AtX = 0.0, AtY = 0.0;
				MapFrame.ToMap(Each->X, Each->Y, AtX, AtY);
				const double BoxW = LandFieldMap::MarkLong, BoxH = LandFieldMap::MarkDeep;
				const double BoxX = FMath::Clamp(FMath::RoundToDouble(AtX - 0.5 * BoxW), MX, FMath::Max(MX, MX + MW - BoxW));
				const double BoxY = FMath::Clamp(FMath::RoundToDouble(AtY - 0.5 * BoxH), MY, FMath::Max(MY, MY + MH - BoxH));
				Fill(BoxX, BoxY, BoxW, 1.0, Slate, MapLayer + 4);
				Fill(BoxX, BoxY + BoxH - 1.0, BoxW, 1.0, Slate, MapLayer + 4);
				Fill(BoxX, BoxY + 1.0, 1.0, BoxH - 2.0, Slate, MapLayer + 4);
				Fill(BoxX + BoxW - 1.0, BoxY + 1.0, 1.0, BoxH - 2.0, Slate, MapLayer + 4);
			}
			else if (!Each->bMine)
			{
				// (the enemy he has seen, in slate, at its frontage and facing)
				Stroke(Each->X, Each->Y, Each->W, Each->D, Each->Face, 0.0, Slate, MapLayer + 4);
			}
			else if (!Each->bChosen)
			{
				// (release 2, `fares`: his unit that wavers, or whose fight goes against it, in amber)
				Stroke(Each->X, Each->Y, Each->W, Each->D, Each->Face, 0.0, TroubleOf(*Each) ? Amber : Brass, MapLayer + 5);
			}
			else
			{
				Stroke(Each->X, Each->Y, Each->W, Each->D, Each->Face, 1.0, Cream, MapLayer + 6);
				Stroke(Each->X, Each->Y, Each->W, Each->D, Each->Face, 0.0, BrightBrass, MapLayer + 7);
			}
		}
		// (where he is looking: the ground under his screen's four corners, cut to the map's box, in cream)
		if (G.MapView.size() >= 6)
		{
			std::vector<std::pair<double, double>> Corners;
			for (std::size_t K = 0; K + 1 < G.MapView.size(); K += 2)
			{
				Corners.push_back({ G.MapView[K], G.MapView[K + 1] });
			}
			TArray<FVector2D> Seen;
			for (const std::pair<double, double>& Point : LandFieldMap::Outline(MapFrame, Corners))
			{
				Seen.Add(FVector2D(Point.first, Point.second));
			}
			Lines(Seen, Cream * FLinearColor(1.0f, 1.0f, 1.0f, 0.7f), 1.0f, MapLayer + 8);
		}
		// (the fold's chevron and its key's cap on a small plate at the map's top right)
		const FString FoldKey = TEXT("M");
		const double FoldCapW = WideOf(FoldKey, CapFace) + 10.0;
		const double FoldW = 6.0 + 9.0 + 5.0 + FoldCapW + 3.0, FoldH = 24.0;
		const double FoldX = MX + MW - FoldW - 2.0, FoldY = MY + 2.0;
		Fill(FoldX, FoldY, FoldW, FoldH, Plate, MapLayer + 9);
		Lines({ FVector2D(FoldX + 6.0, FoldY + 9.5), FVector2D(FoldX + 10.5, FoldY + 14.5), FVector2D(FoldX + 15.0, FoldY + 9.5) }, Cream, 1.5f, MapLayer + 10);
		Fill(FoldX + 20.0, FoldY + 2.0, FoldCapW, 20.0, Muted * FLinearColor(1.0f, 1.0f, 1.0f, 0.7f), MapLayer + 10);
		Fill(FoldX + 21.0, FoldY + 3.0, FoldCapW - 2.0, 18.0, Leather, MapLayer + 11);
		Write(FoldKey, FoldX + 25.0, FoldY + 3.0, CapFace, Muted, MapLayer + 12);
		// (the whole map looks where it is pressed; the fold's plate, added after it, is taken first)
		Buttons.Add({ FSlateRect(static_cast<float>(MX), static_cast<float>(MY), static_cast<float>(MX + MW), static_cast<float>(MY + MH)), FString(TEXT("map:look")) });
		Buttons.Add({ FSlateRect(static_cast<float>(FoldX - 2.0), static_cast<float>(MY), static_cast<float>(MX + MW), static_cast<float>(FoldY + FoldH + 2.0)), FString(TEXT("map:fold")) });
	}

	// ---- A corps' plate under the pointer reads out who stands under it (release 2, the row "corpsnames"): each unit's
	// whole name and its real men, and under his own what a click does. On paper, above the plate or beside it, as a
	// unit's own plate is. ----
	if (HoverCorps >= 0 && HoverCorps < FoldBoxes.Num() && HoverBlock < 0 && GeneralHeld < 0 && FoldBoxes[HoverCorps].Rect.ContainsPoint(HoverAt))
	{
		const FFoldBox& Box = FoldBoxes[HoverCorps];
		const FSlateFontInfo NameFace = Typed(11.0f, true, 30), SaidFace = Serif(TEXT("Regular"), 13.0f);
		FString Head;
		TArray<FString> Names, Mens;
		// (each unit's number key before its name, where any of them is tied: a corps tied only in part, or to two keys,
		// carries no chip on its plate and says here which of its units are whose)
		TArray<int32> Keys;
		double NamesW = 0.0, MensW = 0.0, KeysW = 0.0;
		for (const int Block : Box.Blocks)
		{
			const LandCommand::Tag* T = Clip.TagOf(Block);
			if (!T)
			{
				continue;
			}
			Keys.Add(Box.bMine && bGroupKeys ? T->Group : 0);
			KeysW = Keys.Last() > 0 ? 20.0 : KeysW;
			Head = Head.IsEmpty() ? Wide(T->Parent).ToUpper() : Head;
			const int Men = T->Men >= 0 ? T->Men : T->Men0;
			// (about: to the hundred from a thousand up, else to the ten, as on a unit's own plate)
			const int Step = Men >= 1000 ? 100 : 10;
			Names.Add(Wide(T->Name));
			Mens.Add(T->bKnown && Men > 0 ? FString::Printf(TEXT("about %s men"), *FText::AsNumber(FMath::Max(Step, (Men + Step / 2) / Step * Step)).ToString()) : FString());
			NamesW = FMath::Max(NamesW, WideOf(Names.Last(), SaidFace));
			MensW = FMath::Max(MensW, WideOf(Mens.Last(), SaidFace));
		}
		const FString Does = Box.bMine ? FString(TEXT("Click: take them all in hand. Twice: go there.")) : FString();
		const double PW = FMath::Max3(WideOf(Head, NameFace), KeysW + NamesW + (MensW > 0.0 ? 18.0 + MensW : 0.0), WideOf(Does, SaidFace)) + 20.0;
		const double PH = 26.0 + 19.0 * Names.Num() + (Does.IsEmpty() ? 0.0 : 23.0);
		const double BL = Box.Rect.Left, BT = Box.Rect.Top, BR = Box.Rect.Right, BB = Box.Rect.Bottom;
		double PX = (BL + BR) * 0.5 - PW * 0.5, PY = BT - PH - 6.0;
		if (BL < 40.0 || BR > Size.X - 40.0)
		{
			// (a plate at the left or the right edge stands in a column of them: beside it, toward the field, not over
			// its neighbours)
			PX = BL < 40.0 ? BR + 12.0 : BL - PW - 12.0;
			PY = (BT + BB) * 0.5 - PH * 0.5;
		}
		else if (PY < FieldTop)
		{
			// (no room above: under it)
			PY = BB + 6.0;
		}
		PX = FMath::Clamp(PX, 8.0, FMath::Max(8.0, Size.X - PW - 8.0));
		PY = FMath::Clamp(PY, FieldTop, FMath::Max(FieldTop, Size.Y - PH - 8.0));
		if (PX < BR && BL < PX + PW && PY < BB && BT < PY + PH)
		{
			// (pushed back onto its plate by the screen's edge: beside it, on the side with more room)
			PX = FMath::Clamp(Size.X - BR >= BL ? BR + 8.0 : BL - PW - 8.0, 8.0, FMath::Max(8.0, Size.X - PW - 8.0));
		}
		Fill(PX - 1.0, PY - 1.0, PW + 2.0, PH + 2.0, Brass, 31);
		Fill(PX, PY, PW, PH, Paper, 31);
		Write(Head, PX + 10.0, PY + 5.0, NameFace, Box.bMine ? DeskInk : Slate, 32);
		for (int32 K = 0; K < Names.Num(); ++K)
		{
			if (Keys[K] > 0)
			{
				TiedChip(Keys[K], PX + 10.0, PY + 25.0 + 19.0 * K, 32);
			}
			Write(Names[K], PX + 10.0 + KeysW, PY + 24.0 + 19.0 * K, SaidFace, InkSoft, 32);
			Write(Mens[K], PX + PW - 10.0 - WideOf(Mens[K], SaidFace), PY + 24.0 + 19.0 * K, SaidFace, InkSoft, 32);
		}
		if (!Does.IsEmpty())
		{
			Fill(PX + 10.0, PY + 24.0 + 19.0 * Names.Num() + 2.0, PW - 20.0, 1.0, Brass, 32);
			Write(Does, PX + 10.0, PY + 24.0 + 19.0 * Names.Num() + 5.0, SaidFace, DeskInk, 32);
		}
	}

	// ---- The plate of the unit under the pointer: its whole name, what it belongs to, its real men and the drawing ratio
	// (the historian, 22 November 05:50Z, on Brian's 04:14Z rule: what is on the screen reflects the real numbers, the ratio
	// said where it is not full scale). An enemy not met says nothing. On paper, as the map's hover cards, above its tag or
	// beside it, never over it (the UI director, 18:26Z). ----
	const LandCommand::Tag* Over = HoverBlock >= 0 && GeneralHeld < 0 ? Clip.TagOf(HoverBlock) : nullptr;
	FVector2D PlateAt = HoverAt;
	// (or the plate the walk pressed in code holds up, by its tag: -TheaterLandScript has no pointer to hover with)
	for (const FLandGeneralShown::Mark& M : G.Marks)
	{
		if (G.ShowPlate >= 0 && M.Block == G.ShowPlate)
		{
			Over = Clip.TagOf(M.Block);
			PlateAt = Local(M.X, M.Y);
		}
	}
	if (Over && Over->bKnown && (Over->bMine || !Over->bHidden) && !Over->Name.empty())
	{
		const int Men = Over->Men >= 0 ? Over->Men : Over->Men0;
		// (about: to the hundred from a thousand up, else to the ten)
		const int Step = Men >= 1000 ? 100 : 10;
		const int About = FMath::Max(Step, (Men + Step / 2) / Step * Step);
		TArray<FString> Said;
		{
			const FString Many = FText::AsNumber(About).ToString();
			const FString Belongs = Wide(Over->Parent);
			// (its kind first, in words, as its card may show only the kit's sign: the UI director, 20:52Z)
			FString Kind = KindWord(*Over);
			Kind = Kind.IsEmpty() ? Kind : Kind.Left(1) + Kind.RightChop(1).ToLower() + TEXT(": ");
			if (!Belongs.IsEmpty())
			{
				Said.Add(Kind + (Men > 0 ? FString::Printf(TEXT("%s, about %s men."), *Belongs, *Many) : Belongs + TEXT(".")));
			}
			else if (Men > 0)
			{
				Said.Add(Kind.IsEmpty() ? FString::Printf(TEXT("About %s men."), *Many) : Kind + FString::Printf(TEXT("about %s men."), *Many));
			}
		}
		// (sound ranging: what its fire has given away so far, the enemy's and his own)
		if (Over->RingR > 0.0)
		{
			const int32 Within = FMath::RoundToInt32(Over->RingR / 10.0) * 10;
			Said.Add(Over->bMine ? FString::Printf(TEXT("Its fire has told the enemy where it is to within %d m."), Within)
				: FString::Printf(TEXT("Its fire has told us where it is to within %d m."), Within));
			Said.Add(TEXT("Each round it fires tightens the circle."));
		}
		// (his unit, once the battle runs: what it is doing now, the card's words as a sentence)
		if (Over->bMine && !Clip.Deploying())
		{
			const TCHAR* NowShort = nullptr;
			bool bNowBusy = true;
			if (const TCHAR* NowDoing = DoingWords(*Over, NowShort, bNowBusy))
			{
				// (release 2, `fares`: of a unit in a fight, how the fight goes, with whom and against how many)
				const LandFares::Fare* Fare = FareOf(*Over);
				if (!Fare || FCString::Strcmp(NowDoing, TEXT("FIGHTING")) != 0)
				{
					const FString NowSaid(NowDoing);
					Said.Add(TEXT("Now ") + NowSaid.ToLower() + TEXT("."));
				}
				if (Fare)
				{
					Said.Add(Wide(LandFares::Sentence(*Fare, S.Rec.CallOf(Fare->Foe), Over->State == "wavering")));
				}
			}
		}
		// (his unit told to move but held by an enemy on top of it: why it barely moves, and what breaks off, AI-8)
		if (Over->bMine && !Clip.Deploying() && Over->Act == "fight" && Over->OrderKind == "move")
		{
			Said.Add(TEXT("Held in close combat: it moves on only as the enemy gives it room. Fall back (R) breaks off at once, under fire."));
		}
		// (his unit holding till relieved: when help arrives, the card's hourglass in words)
		if (Over->bMine && Over->bWaits && !Over->bWaitFree)
		{
			const int32 Secs = FMath::Max(0, FMath::CeilToInt32(Over->WaitDue - Clip.Now()));
			Said.Add(Over->bWaitLate ? FString(TEXT("Help is late: its men will break sooner.")) : Secs > 0 ? FString::Printf(TEXT("Help arrives in %d:%02d."), Secs / 60, Secs % 60)
				: FString(TEXT("Dug in, waiting for help.")));
		}
		if (bClear && Over->bMine && Over->bOrderable && !Clip.Deploying())
		{
			Said.Add(HisOwn(*Over) ? TEXT("Under your orders. B gives it back to your staff.") : TEXT("Your staff commands it. Give it an order and it is yours."));
		}
		if (Over->Ratio > 0)
		{
			// (never "x20", which reads as a multiplier on the men: the historian)
			Said.Add(Over->Ratio == 1 ? FString(TEXT("Every one of its men is shown.")) : FString::Printf(TEXT("Each soldier you see stands for %d men."), Over->Ratio));
		}
		if (Over->Afv > 0 && Over->Tanks > 0)
		{
			// (SCREEN-3, Brian's rule 4: a tank block's real tanks against the tanks drawn for it, about to the ten from a
			// hundred up, else to the five; a block drawn whole says so)
			const int TankStep = Over->Afv >= 100 ? 10 : 5;
			const int AboutTanks = Over->Afv < 10 ? Over->Afv : FMath::Max(TankStep, (Over->Afv + TankStep / 2) / TankStep * TankStep);
			const int Per = FMath::Max(1, FMath::RoundToInt(static_cast<double>(Over->Afv) / Over->Tanks));
			Said.Add(Per <= 1 ? FString::Printf(TEXT("%d tanks, every one of them shown."), Over->Afv)
				: FString::Printf(TEXT("About %d tanks, shown as %d: one tank stands for about %d."), AboutTanks, Over->Tanks, Per));
		}
		const FString Named = Wide(Over->Name).ToUpper();
		const FSlateFontInfo NameFace = Typed(11.0f, true, 30), SaidFace = Serif(TEXT("Regular"), 13.0f);
		double PW = WideOf(Named, NameFace);
		for (const FString& Line : Said)
		{
			PW = FMath::Max(PW, WideOf(Line, SaidFace));
		}
		PW += 20.0;
		// (what an attack on it would cost, release 2 `odds`, at the card's foot)
		const bool bOdds = OddsOn(Over->Block);
		if (bOdds)
		{
			PW = FMath::Max(PW, OddsWide());
		}
		const double SaidH = 26.0 + 19.0 * Said.Num() + (bOdds ? 4.0 : 0.0), PH = SaidH + (bOdds ? OddsH : 0.0);
		// (its tag as drawn this frame, where it has one; else the pointer)
		const FTagBox* Box = nullptr;
		for (const FTagBox& B : TagBoxes)
		{
			if (B.Block == Over->Block)
			{
				Box = &B;
			}
		}
		double PX = 0.0, PY = 0.0;
		if (bClear && G.ShowPlate < 0 && HoverAt.Y >= RowY)
		{
			// (the plainer screen: the pointer is on its card, so its plate stands over the card, clear of the orders)
			PX = HoverAt.X - PW * 0.5;
			PY = (Clip.Chosen().empty() ? RowY : OrdersY) - PH - 8.0;
		}
		else if (Box)
		{
			const double BL = Box->Rect.Left, BT = Box->Rect.Top, BR = Box->Rect.Right, BB = Box->Rect.Bottom;
			PX = (BL + BR) * 0.5 - PW * 0.5;
			PY = BT - PH - 6.0;
			if (PY < FieldTop)
			{
				// (no room above: beside it, on the side with more room)
				PY = (BT + BB) * 0.5 - PH * 0.5;
				PX = Size.X - BR >= BL ? BR + 8.0 : BL - PW - 8.0;
			}
		}
		else
		{
			PX = PlateAt.X + 16.0;
			PY = PlateAt.Y - PH - 16.0;
		}
		PX = FMath::Clamp(PX, 8.0, FMath::Max(8.0, Size.X - PW - 8.0));
		PY = FMath::Clamp(PY, FieldTop, FMath::Max(FieldTop, Size.Y - PH - 8.0));
		if (bTagRoom)
		{
			// (the reports and the sign of what is happening are drawn over it, and covered its name: it stands under them,
			// and beside its tag where that would lay it on the tag)
			auto OnIt = [&](const FSlateRect& R) -> bool { return R.Right > R.Left && PX < R.Right && R.Left < PX + PW && PY < R.Bottom && R.Top < PY + PH; };
			for (int32 Pass = 0; Pass < NewsBoxes.Num(); ++Pass)
			{
				for (const FSlateRect& News : NewsBoxes)
				{
					PY = OnIt(News) ? News.Bottom + 6.0 : PY;
				}
			}
			if (Box && OnIt(Box->Rect))
			{
				PX = Size.X - Box->Rect.Right >= Box->Rect.Left ? Box->Rect.Right + 8.0 : Box->Rect.Left - PW - 8.0;
				PX = FMath::Clamp(PX, 8.0, FMath::Max(8.0, Size.X - PW - 8.0));
			}
		}
		// (over everything of his screen, the map of the field too: layers 31 and 32)
		Fill(PX - 1.0, PY - 1.0, PW + 2.0, PH + 2.0, Brass, 31);
		Fill(PX, PY, PW, PH, Paper, 31);
		Write(Named, PX + 10.0, PY + 5.0, NameFace, Over->bMine ? DeskInk : Slate, 32);
		for (int32 K = 0; K < Said.Num(); ++K)
		{
			Write(Said[K], PX + 10.0, PY + 24.0 + 19.0 * K, SaidFace, InkSoft, 32);
		}
		if (bOdds)
		{
			PaintOdds(PX, PY + SaidH, PW);
		}
	}
	return CardsH;
}

// ---- Field notes (release 2) ---------------------------------------------------------------------------------

void SLandBattleScreen::PaintFieldNote(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId, double BarH) const
{
	const ALandBattle* Scene = Battle.Get();
	const FLandBattleState* State = Scene ? Scene->GetState() : nullptr;
	if (!State)
	{
		return;
	}
	const FLandBattleState& S = *State;
	const FieldNotes::Up& NoteUp = S.FieldDesk.Now();
	const FieldNotes::Note* N = S.FieldDesk.Current();
	NoteBox = FSlateRect();
	if (!S.FieldDesk.Showing() || !NoteUp.bShown || !N)
	{
		return;
	}
	const bool bClosing = NoteUp.Index < 0;
	static const FSlateColorBrush Solid(FLinearColor::White);
	const FVector2D Size = Geometry.GetLocalSize();
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const float TextScale = FMath::Max(Geometry.GetAccumulatedLayoutTransform().GetScale(), 0.01f);
	auto WideOf = [&Measure, TextScale](const FString& Words, const FSlateFontInfo& Face) { return static_cast<double>(Measure->Measure(Words, Face, TextScale).X) / TextScale; };
	auto Fill = [&](double X, double Y, double Wd, double Ht, const FLinearColor& Ink, int32 Layer)
	{
		if (ShotSeen > 0.0f && DrawnBox(X, Y, Wd, Ht))
		{
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + Layer, Geometry.ToPaintGeometry(FVector2D(Wd, Ht), FSlateLayoutTransform(FVector2D(X, Y))), &Solid, ESlateDrawEffect::None, Shaded(Ink, ShotSeen));
		}
	};
	auto Write = [&](const FString& Words, double X, double Y, const FSlateFontInfo& Face, const FLinearColor& Ink, int32 Layer)
	{
		if (ShotSeen > 0.0f && DrawnWords(Words, X, Y))
		{
			FSlateDrawElement::MakeText(OutDrawElements, LayerId + Layer, Geometry.ToPaintGeometry(FVector2D(1400.0, 60.0), FSlateLayoutTransform(FVector2D(X, Y))), Words, Face, ESlateDrawEffect::None, Shaded(Ink, ShotSeen));
		}
	};
	auto Wrap = [&WideOf](const FString& Text, const FSlateFontInfo& Face, double Room) -> TArray<FString>
	{
		TArray<FString> Pieces, Out;
		Text.ParseIntoArray(Pieces, TEXT(" "), true);
		FString Now;
		for (const FString& Piece : Pieces)
		{
			const FString Tried = Now.IsEmpty() ? Piece : Now + TEXT(" ") + Piece;
			if (!Now.IsEmpty() && WideOf(Tried, Face) > Room)
			{
				Out.Add(Now);
				Now = Piece;
			}
			else
			{
				Now = Tried;
			}
		}
		if (!Now.IsEmpty() || Out.Num() == 0)
		{
			Out.Add(Now);
		}
		return Out;
	};
	auto HandHas = [](const std::vector<int>& Hand, int Block)
	{
		for (const int Each : Hand)
		{
			if (Each == Block)
			{
				return true;
			}
		}
		return false;
	};
	auto Rect = [](double X, double Y, double Wd, double Ht) { return FSlateRect(static_cast<float>(X), static_cast<float>(Y), static_cast<float>(X + Wd), static_cast<float>(Y + Ht)); };

	// The words, measured: 340 wide, 18 above, 16 at the sides, 12 below (the art director's section 1).
	const double NW = FMath::Min(340.0, FMath::Max(240.0, Size.X - 48.0)), Pad = 16.0, Inner = NW - Pad * 2.0;
	const FSlateFontInfo HeadFace = Typed(11.0f, true, 140), CountFace = Typed(11.0f), HeadingFace = Serif(TEXT("Bold"), 18.0f),
		TextFace = Serif(TEXT("Regular"), 15.0f), DeedFace = Typed(11.0f), QuietFace = Typed(9.0f, true, 60);
	const FString Label = Wide(S.FieldDesk.TheWords().Label.empty() ? std::string("STAFF NOTE") : S.FieldDesk.TheWords().Label);
	const FString Count = bClosing ? FString() : FString::Printf(TEXT("%d OF %d"), NoteUp.Number, NoteUp.Of);
	const FString Quiet = bClosing || NoteUp.bStamped ? FString(TEXT("CLOSE")) : FString(TEXT("LATER"));
	const TArray<FString> Heading = Wrap(Wide(N->Heading), HeadingFace, Inner);
	const TArray<FString> Text = Wrap(Wide(N->Text), TextFace, Inner);
	const bool bDeed = !bClosing && !N->Deed.empty();
	// (the deed folds like the sentences above it: on one line it ran off the paper's right edge on the Mac, 24 December
	// 2026. The foot is as high as the DONE stamp needs, which lands there in NOTES OFF's place, never on the deed's words;
	// the note is as high before the stamp as after it, so nothing moves when it lands.)
	constexpr double DeedIn = 28.0, DeedLineH = 18.0, StampH = 30.0;
	const TArray<FString> Deed = bDeed ? Wrap(Wide(N->Deed), DeedFace, Inner - DeedIn) : TArray<FString>();
	const double HeadH = 18.0, DeedH = bDeed ? 1.0 + 10.0 + DeedLineH * Deed.Num() + 4.0 : 0.0, FootH = bClosing ? 0.0 : 26.0; // (the closing note: no foot)
	const double NH = 18.0 + HeadH + 10.0 + 24.0 * Heading.Num() + 6.0 + 22.0 * Text.Num() + 10.0 + DeedH + FootH + 12.0;

	// What it points at (the brass corners), as drawn this frame: a button, the plate that says what is happening, one of his
	// units' tags, the tug of war.
	bool bAim = false;
	FSlateRect AimAt;
	if (!NoteUp.bStamped && !bClosing)
	{
		if (N->Aim == "begin" || N->Aim == "pause" || N->Aim == "moment")
		{
			const FString Want = N->Aim == "begin" ? FString(TEXT("general:begin")) : N->Aim == "pause" ? FString(TEXT("speed:0")) : FString(TEXT("general:moment"));
			for (const FButton& B : Buttons)
			{
				if (B.Action == Want || (N->Aim == "pause" && B.Action == TEXT("speed:on")))
				{
					AimAt = B.Rect;
					bAim = true;
				}
			}
		}
		else if (N->Aim == "tag")
		{
			const LandCommand::General& Clip = S.General.Clipboard;
			const std::vector<int> Hand = Clip.Chosen();
			// (the one in his hand; else one that stands well inside his view, for the first tag of all was often one kept at
			// the picture's edge for a unit out of sight, half under the paper: the hills of Calabria, drawn 26 December
			// 2026. Of several the same one from frame to frame.)
			int Best = -1, Of = -1;
			for (const FTagBox& B : TagBoxes)
			{
				const LandCommand::Tag* T = Clip.TagOf(B.Block);
				if (!T || !T->bMine || !T->bOrderable)
				{
					continue;
				}
				const double MidX = (B.Rect.Left + B.Rect.Right) * 0.5, MidY = (B.Rect.Top + B.Rect.Bottom) * 0.5;
				const bool bInside = MidX > Size.X * 0.3 && MidX < Size.X * 0.88 && MidY > Size.Y * 0.15 && MidY < Size.Y * 0.85;
				const int Rank = HandHas(Hand, B.Block) ? 2 : bInside ? 1 : 0;
				if (Rank > Best || (Rank == Best && B.Block < Of))
				{
					Best = Rank;
					Of = B.Block;
					AimAt = B.Rect;
					bAim = true;
				}
			}
		}
		else if (N->Aim == "bar")
		{
			const double Mid = Size.X * 0.5;
			AimAt = Rect(Mid - 190.0 - 40.0, 6.0, 460.0, 50.0);
			bAim = true;
		}
	}

	// Home: the left edge under the dispatches; the right edge where it would lie on a unit in hand or on what it points
	// at; it chooses when it comes and does not move while he reads (kept by the desk's note: the side is worked out
	// from the first frame's tags and held).
	// (the UI director 28 November 00:08Z: its top a gap below the dispatches strip's last line, y 146 the least; the strip
	// on his screen holds GeneralStripLines at most, so the home under a full strip is the one place, and it never moves)
	const double LeftX = 24.0, RightX = Size.X - 24.0 - NW, NY = FMath::Max(146.0, BarH + 4.0 + GeneralStripLines * GeneralStripLineH + 16.0);
	auto Covers = [&](double X)
	{
		const FSlateRect Sheet = Rect(X, NY - 10.0, NW, NH + 10.0);
		if (bAim && FSlateRect::DoRectanglesIntersect(Sheet, AimAt))
		{
			return true;
		}
		const std::vector<int> Hand = S.General.Clipboard.Chosen();
		for (const FTagBox& B : TagBoxes)
		{
			if (HandHas(Hand, B.Block) && FSlateRect::DoRectanglesIntersect(Sheet, B.Rect))
			{
				return true;
			}
		}
		return false;
	};
	if (NoteShown != NoteUp.Index || NoteSince > S.Real)
	{
		NoteShown = NoteUp.Index;
		NoteSince = S.Real;
		bNoteRight = Covers(LeftX) && !Covers(RightX);
	}
	const double NX = bNoteRight ? RightX : LeftX;
	NoteBox = Rect(NX - 1.0, NY - 10.0, NW + 2.0, NH + 11.0);

	// The paper, its shadow and its clip.
	Fill(NX + 2.0, NY + 4.0, NW, NH, FLinearColor(0.0f, 0.0f, 0.0f, 0.35f), 9);
	Fill(NX - 1.0, NY - 1.0, NW + 2.0, NH + 2.0, Track, 10);
	Fill(NX, NY, NW, NH, Cream, 10);
	Fill(NX + 26.0, NY - 8.0, 44.0, 15.0, Brass, 11);
	Fill(NX + 27.0, NY - 7.0, 42.0, 5.0, BrightBrass, 12);
	// (the paper's body takes the click: nothing under it is ordered through it; a stamped note or the closing note goes)
	Buttons.Add({ Rect(NX, NY - 8.0, NW, NH + 8.0), FString(TEXT("notes:paper")) });

	// The head row: the label, the count, LATER (or CLOSE) at the right over a brass rule.
	double Y = NY + 18.0;
	Write(Label, NX + Pad, Y, HeadFace, DeskInk, 12);
	if (!Count.IsEmpty())
	{
		Write(Count, NX + Pad + WideOf(Label, HeadFace) + 10.0, Y, CountFace, InkSoft, 12);
	}
	{
		const double QW = WideOf(Quiet, HeadFace), QX = NX + NW - Pad - QW;
		Write(Quiet, QX, Y, HeadFace, InkSoft, 12);
		Fill(QX, Y + 16.0, QW, 1.0, Brass, 12);
		Buttons.Add({ Rect(QX - 6.0, Y - 4.0, QW + 12.0, 26.0), bClosing || NoteUp.bStamped ? FString(TEXT("notes:close")) : FString(TEXT("notes:later")) });
	}
	Y += HeadH + 10.0;
	for (const FString& Line : Heading)
	{
		Write(Line, NX + Pad, Y, HeadingFace, DeskInk, 12);
		Y += 24.0;
	}
	Y += 6.0;
	for (const FString& Line : Text)
	{
		Write(Line, NX + Pad, Y, TextFace, DeskInk, 12);
		Y += 22.0;
	}
	Y += 10.0;
	// The deed line: a dashed rule, its box (ticked once done) and its words; DONE stamped at its right.
	if (bDeed)
	{
		for (double DX = 0.0; DX < Inner; DX += 8.0)
		{
			Fill(NX + Pad + DX, Y, FMath::Min(4.0, Inner - DX), 1.0, InkSoft * FLinearColor(1.0f, 1.0f, 1.0f, 0.6f), 12);
		}
		Y += 11.0;
		const double BoxX = NX + Pad, BoxY = Y + 1.0;
		Fill(BoxX, BoxY, 18.0, 18.0, InkSoft, 12);
		Fill(BoxX + 1.5, BoxY + 1.5, 15.0, 15.0, Cream, 13);
		if (NoteUp.bStamped)
		{
			Fill(BoxX + 4.0, BoxY + 4.0, 10.0, 10.0, LeafInk, 13);
		}
		for (const FString& Line : Deed)
		{
			Write(Line, BoxX + DeedIn, Y + 2.0, DeedFace, DeskInk, 12);
			Y += DeedLineH;
		}
		Y += 4.0;
		if (NoteUp.bStamped)
		{
			constexpr float StampPt = 18.0f;
			const FSlateFontInfo StampFace = Serif(TEXT("Bold"), StampPt);
			const FString Done = TEXT("DONE");
			const double SW = WideOf(Done, StampFace) + 20.0, SH = StampH;
			// (lands with a little thump: a touch larger for its first fifth of a second)
			const double Grow = FMath::Clamp(1.0 - NoteUp.StampAge / 0.22, 0.0, 1.0) * 6.0;
			const double SX = NX + NW - Pad - SW - Grow * 0.5, SY = Y + 2.0 - Grow * 0.5;
			Fill(SX, SY, SW + Grow, SH + Grow, LeafInk, 14);
			Fill(SX + 3.0, SY + 3.0, SW + Grow - 6.0, SH + Grow - 6.0, Cream, 15);
			// (its capitals in the middle of its frame: PT Serif Bold's baseline is 1.039 of its size below a line's top and
			// its capitals 0.7 high, a point being a pixel and a third; hung from the top they stood on the frame's foot)
			const double StampPx = StampPt * 4.0 / 3.0;
			Write(Done, SX + 10.0 + Grow * 0.5, SY + (SH + Grow) * 0.5 - (1.039 - 0.35) * StampPx, StampFace, LeafInk, 16);
		}
	}
	// The foot: NOTES OFF, quiet, at the right (no more notes in any battle; the Guide or FIRST COMMAND brings them back);
	// not under the DONE stamp, whose note goes in two seconds anyway, and not on the closing note, where nothing follows
	// (the UI director 28 November 00:08Z: CLOSE alone).
	if (!NoteUp.bStamped && !bClosing)
	{
		const FString Off = TEXT("NOTES OFF");
		const double OW = WideOf(Off, QuietFace), OX = NX + NW - Pad - OW, OY = NY + NH - 12.0 - 14.0;
		Write(Off, OX, OY, QuietFace, InkSoft * FLinearColor(1.0f, 1.0f, 1.0f, 0.8f), 12);
		Buttons.Add({ Rect(OX - 6.0, OY - 4.0, OW + 12.0, 20.0), FString(TEXT("notes:off")) });
	}

	// The brass corners round what it points at: 6 clear of it, breathing out 4 and back in two seconds.
	if (bAim)
	{
		const double Breath = 2.0 + 2.0 * FMath::Sin(S.Real * UE_PI), Clear = 6.0 + Breath;
		const double L = AimAt.Left - Clear, T = AimAt.Top - Clear, R = AimAt.Right + Clear, B = AimAt.Bottom + Clear;
		const double Arm = (R - L) < 60.0 && (B - T) < 60.0 ? 12.0 : 16.0, Th = 3.0;
		const FLinearColor Glow = BrightBrass * FLinearColor(1.0f, 1.0f, 1.0f, 0.3f), Under = FLinearColor(0.02f, 0.015f, 0.01f, 0.6f);
		const double Xs[2] = { L, R - Th }, Ys[2] = { T, B - Th };
		for (int32 CX = 0; CX < 2; ++CX)
		{
			for (int32 CY = 0; CY < 2; ++CY)
			{
				const double AX = CX == 0 ? L : R - Arm, AY = CY == 0 ? T : B - Arm;
				Fill(AX - 1.5, Ys[CY] - 1.5, Arm + 3.0, Th + 3.0, Under, 9);
				Fill(Xs[CX] - 1.5, AY - 1.5, Th + 3.0, Arm + 3.0, Under, 9);
				Fill(AX - 2.5, Ys[CY] - 2.5, Arm + 5.0, Th + 5.0, Glow, 10);
				Fill(Xs[CX] - 2.5, AY - 2.5, Th + 5.0, Arm + 5.0, Glow, 10);
				Fill(AX, Ys[CY], Arm, Th, BrightBrass, 11);
				Fill(Xs[CX], AY, Th, Arm, BrightBrass, 11);
			}
		}
	}
}

void SLandBattleScreen::PaintStaffMap(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId, const LandReplay::Map& M, const LandReplay::Fit& Fit, double T,
	double KnownFrom, float Fade) const
{
	const bool bLive = KnownFrom >= 0.0;
	const FLinearColor Faded(1.0f, 1.0f, 1.0f, Fade);
	const double MapW = M.W * Fit.Scale, MapH = M.H * Fit.Scale;
	static const FSlateColorBrush Solid(FLinearColor::White);
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const float TextScale = FMath::Max(Geometry.GetAccumulatedLayoutTransform().GetScale(), 0.01f);
	auto WideOf = [&Measure, TextScale](const FString& Words, const FSlateFontInfo& Face) { return static_cast<double>(Measure->Measure(Words, Face, TextScale).X) / TextScale; };
	auto Fill = [&](double X, double Y, double Wd, double Ht, const FLinearColor& Ink, int32 Layer)
	{
		if (DrawnBox(X, Y, Wd, Ht))
		{
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + Layer, Geometry.ToPaintGeometry(FVector2D(Wd, Ht), FSlateLayoutTransform(FVector2D(X, Y))), &Solid, ESlateDrawEffect::None, Ink * Faded);
		}
	};
	auto Write = [&](const FString& Words, double X, double Y, const FSlateFontInfo& Face, const FLinearColor& Ink, int32 Layer)
	{
		if (DrawnWords(Words, X, Y))
		{
			FSlateDrawElement::MakeText(OutDrawElements, LayerId + Layer, Geometry.ToPaintGeometry(FVector2D(1400.0, 60.0), FSlateLayoutTransform(FVector2D(X, Y))), Words, Face, ESlateDrawEffect::None, Ink * Faded);
		}
	};
	auto Lines = [&](const TArray<FVector2D>& Points, const FLinearColor& Ink, float Thick, int32 Layer)
	{
		const TArray<FVector2D> Trimmed = DrawnLine(Points);
		if (Trimmed.Num() >= 2)
		{
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId + Layer, Geometry.ToPaintGeometry(), Trimmed, ESlateDrawEffect::None, Ink * Faded, true, Thick);
		}
	};

	// The field: lighter paper, its woods, town and wet ground, the town's name, a hairline round it, north, a scale.
	auto On = [&](double X, double Y)
	{
		const std::pair<double, double> P = Fit.On(X, Y);
		return FVector2D(P.first, P.second);
	};
	auto Path = [&](const std::vector<std::pair<double, double>>& Points)
	{
		TArray<FVector2D> Drawn;
		Drawn.Reserve(static_cast<int32>(Points.size()));
		for (const std::pair<double, double>& Each : Points)
		{
			Drawn.Add(On(Each.first, Each.second));
		}
		return Drawn;
	};
	const FLinearColor FieldPaper = FieldPaperInk();
	const FLinearColor Woods = OverInk(FieldPaper, Leaf, 0.85f), Town = OverInk(FieldPaper, InkSoft, 0.45f);
	// (wet ground pale, with fine level hatching, so that it never reads as the enemy's slate)
	const FLinearColor Wet = FLinearColor(FColor::FromHex(TEXT("C9DADD"))), WetLine = FLinearColor(FColor::FromHex(TEXT("7FA1AA")));
	const FLinearColor Works = WorksInk(), WorksLine = WorksLineInk();
	auto LookInk = [&](LandReplay::Look Kind)
	{
		return Kind == LandReplay::Look::Woods ? Woods : Kind == LandReplay::Look::Town ? Town : Kind == LandReplay::Look::Works ? Works : Wet;
	};
	Fill(Fit.X0, Fit.Y0, MapW, MapH, FieldPaper, 23);
	// (the ground's shapes filled a screen unit's band at a time, laid once for this size of map, then each shape's edge
	// drawn over its bands' ends in its own colour, smooth)
	for (const LandReplay::Patch& P : LandReplay::BandsOf(M, Fit.Scale > 0.0 ? 1.0 / Fit.Scale : 0.0))
	{
		if (P.Of >= 0 && !LandReplay::Filled(M.Shapes[static_cast<size_t>(P.Of)], T))
		{
			continue;
		}
		const FVector2D TopLeft = Fit.bTurned ? On(P.X1, P.Y0) : On(P.X0, P.Y1), BottomRight = Fit.bTurned ? On(P.X0, P.Y1) : On(P.X1, P.Y0);
		Fill(TopLeft.X, TopLeft.Y, BottomRight.X - TopLeft.X, BottomRight.Y - TopLeft.Y, LookInk(P.Kind), 24);
	}
	for (const LandReplay::Shape& Piece : M.Shapes)
	{
		for (const std::vector<std::pair<double, double>>& Ring : Piece.Rings)
		{
			for (const std::vector<std::pair<double, double>>& Inside : LandReplay::Clip(Ring, true, M.W, M.H))
			{
				if (Piece.Kind == LandReplay::Look::Works)
				{
					Lines(Path(Inside), WorksLine, 1.25f, 25);
				}
				else
				{
					Lines(Path(Inside), LookInk(Piece.Kind), 1.0f, 25);
				}
			}
		}
		if (Piece.Kind == LandReplay::Look::Wet && Fit.Scale > 0.0)
		{
			// (one hatch line every 4 pixels down the map, across the shape where it lies)
			double Top = MapH, Foot = 0.0;
			for (const std::pair<double, double>& Each : Piece.Rings.front())
			{
				Top = FMath::Min(Top, On(Each.first, Each.second).Y - Fit.Y0);
				Foot = FMath::Max(Foot, On(Each.first, Each.second).Y - Fit.Y0);
			}
			for (double Y = FMath::CeilToDouble(FMath::Max(0.0, Top) / 4.0) * 4.0; Y < FMath::Min(MapH, Foot); Y += 4.0)
			{
				for (const std::pair<double, double>& Run : LandReplay::Across(Piece, Fit.bTurned ? Y / Fit.Scale : M.H - Y / Fit.Scale))
				{
					const double From = FMath::Max(0.0, Run.first), To = FMath::Min(M.W, Run.second);
					if (To > From)
					{
						Lines({ FVector2D(On(From, 0.0).X, Fit.Y0 + Y), FVector2D(On(To, 0.0).X, Fit.Y0 + Y) }, WetLine, 1.0f, 26);
					}
				}
			}
		}
	}
	// (the scene's lanes, walls and hedgerows, thin, under the blocks: a lane a soft broad band, a wall stone grey, a
	// hedgerow dark green)
	for (const LandReplay::Line& L : M.Lines)
	{
		const TArray<FVector2D> Drawn = Path(L.Points);
		if (L.Kind == LandReplay::Edge::Lane)
		{
			Lines(Drawn, Muted, 2.5f, 26);
		}
		else if (L.Kind == LandReplay::Edge::Wall)
		{
			Lines(Drawn, InkSoft * FLinearColor(1.0f, 1.0f, 1.0f, 0.7f), 1.25f, 27);
		}
		else
		{
			Lines(Drawn, LeafInk * FLinearColor(1.0f, 1.0f, 1.0f, 0.8f), 1.0f, 27);
		}
	}
	// (the buildings the scene stood up, each a small dark block along its long side, two pixels deep at the least, so a
	// farmyard's wall reads round its farm and a village as its houses)
	for (const LandReplay::Building& B : M.Buildings)
	{
		const double Half = 0.5 * B.Long, Dx = Half * FMath::Cos(B.Yaw), Dy = Half * FMath::Sin(B.Yaw);
		const float Deep = static_cast<float>(FMath::Max(2.0, B.Deep * Fit.Scale));
		Lines({ On(B.X - Dx, B.Y - Dy), On(B.X + Dx, B.Y + Dy) }, DeskInk * FLinearColor(1.0f, 1.0f, 1.0f, 0.75f), Deep, 27);
	}
	Lines({ FVector2D(Fit.X0, Fit.Y0), FVector2D(Fit.X0 + MapW, Fit.Y0), FVector2D(Fit.X0 + MapW, Fit.Y0 + MapH), FVector2D(Fit.X0, Fit.Y0 + MapH), FVector2D(Fit.X0, Fit.Y0) }, DeskInk, 1.0f, 27);
	{
		// (north: an arrow up in the top right corner, N under it; on a map turned half round it points down, N over it)
		const double NX = Fit.X0 + MapW - 22.0, NY = Fit.Y0 + 10.0;
		const double Tip = Fit.bTurned ? NY + 36.0 : NY, Tail = Fit.bTurned ? NY + 14.0 : NY + 22.0, Barb = Fit.bTurned ? -7.0 : 7.0;
		Lines({ FVector2D(NX, Tail), FVector2D(NX, Tip) }, DeskInk, 1.5f, 27);
		Lines({ FVector2D(NX - 5.0, Tip + Barb), FVector2D(NX, Tip), FVector2D(NX + 5.0, Tip + Barb) }, DeskInk, 1.5f, 27);
		Write(TEXT("N"), NX - WideOf(TEXT("N"), SmallCaps()) * 0.5, Fit.bTurned ? NY - 2.0 : NY + 24.0, SmallCaps(), DeskInk, 27);
		// (the scale, on a pale plate over the blocks in the map's bottom left corner, down to the frame and in to it,
		// its top edge softened over 3 units: a kilometre, or 500 metres where a kilometre would take more than a third of
		// the map's width)
		const double Metres = 1000.0 * Fit.Scale <= MapW / 3.0 ? 1000.0 : 500.0;
		const double SX = Fit.X0 + 12.0, SY = Fit.Y0 + MapH - 14.0, Long = Metres * Fit.Scale;
		const FString Says = Metres >= 1000.0 ? FString(TEXT("1 KM")) : FString(TEXT("500 M"));
		const double PlateX = Fit.X0 + 0.5, PlateTop = SY - 14.0, PlateW = SX + Long + 6.0 + WideOf(Says, SmallCaps()) + 6.0 - PlateX;
		const float PlateA = 0.9f;
		for (int32 K = 0; K < 3; ++K)
		{
			Fill(PlateX, PlateTop + K, PlateW, 1.0, FieldPaper * FLinearColor(1.0f, 1.0f, 1.0f, PlateA * (K + 1) / 4.0f), 34);
		}
		Fill(PlateX, PlateTop + 3.0, PlateW, Fit.Y0 + MapH - 0.5 - (PlateTop + 3.0), FieldPaper * FLinearColor(1.0f, 1.0f, 1.0f, PlateA), 34);
		Lines({ FVector2D(SX, SY - 4.0), FVector2D(SX, SY), FVector2D(SX + Long, SY), FVector2D(SX + Long, SY - 4.0) }, DeskInk, 1.5f, 35);
		Write(Says, SX + Long + 6.0, SY - 11.0, SmallCaps(), DeskInk, 35);
	}
	if (!M.TownName.empty() && M.TownR > 0.0)
	{
		// (the town's name on a pale plate of the field's paper, so it reads over the town's shading and its roads: the plate
		// 2 units round the capitals' ink, no more, so it covers little; Courier Prime's capitals stand from 0.20 to 0.78 of
		// its size below the line's top. Under the blocks still in the fight, as print lies under the pieces on a map table:
		// on the MacBook Air's pictures of 25 December VINNITSA was printed over a unit that fought in the town, and a
		// unit is what the map is read for. The plate with the ways, the name with the ended blocks' keylines.)
		const FString Name = Wide(M.TownName).ToUpper();
		const FVector2D At = On(M.TownX, M.TownY);
		const double NameW = WideOf(Name, SmallCaps()), Em = SmallCaps().Size * 4.0 / 3.0, LineTop = At.Y - 6.0;
		Fill(At.X - NameW * 0.5 - 2.0, LineTop + 0.2 * Em - 2.0, NameW + 4.0, 0.58 * Em + 4.0, FieldPaper * FLinearColor(1.0f, 1.0f, 1.0f, 0.85f), 28);
		Write(Name, At.X - NameW * 0.5, LineTop, SmallCaps(), DeskInk * FLinearColor(1.0f, 1.0f, 1.0f, 0.75f), 29);
	}

	// The blocks at the battle time shown: the way each went behind it (one that moved far enough),
	// ending under it, no head (the bar is where it went), in its side's ink at one weight; itself as a bar of that ink
	// its frontage long and its depth thick, keylined (one not yet found: its outline only). One whose part has ended
	// faded to 45%, its trace with it, under every bar still in the fight: destroyed, a cross over it; fled off the
	// field, a short stroke out across the map's edge where it ran, an open head beyond; fell back, faded only; gone from
	// the views, a cross. A cross never strikes out a bar still in the fight that stands there later.
	auto InkOf = [&](const LandReplay::Piece& P)
	{
		const bool bBrass = M.Me >= 0 ? P.Side == M.Me : P.Side == 0;
		return bBrass ? Brass : Slate;
	};
	const FLinearColor EndedEdge = EndedEdgeInk();
	for (const LandReplay::Piece& P : M.Pieces)
	{
		const LandReplay::Pose At = LandReplay::PoseAt(P, T);
		if (!At.bThere || (bLive && !At.bSeen))
		{
			continue;
		}
		const bool bEnded = At.Ended != LandReplay::End::None;
		// (an ended block's keyline, bar and mark beneath every live one's)
		const int32 Low = bEnded ? 0 : 3;
		const bool bBrass = M.Me >= 0 ? P.Side == M.Me : P.Side == 0;
		const FLinearColor Ink = InkOf(P) * FLinearColor(1.0f, 1.0f, 1.0f, bEnded ? EndedFade : 1.0f);
		const std::vector<std::pair<double, double>> Way = bLive ? LandReplay::WayKnown(P, KnownFrom, T) : LandReplay::WayTo(P, T);
		if (LandReplay::Length(Way) >= LandReplay::LeastMove)
		{
			// (brass at 0.7 over the paper reads as brass; the enemy's slate at full, so it never reads as a track)
			const float TraceA = bBrass ? 0.7f : 1.0f;
			for (const std::vector<std::pair<double, double>>& Inside : LandReplay::Clip(Way, false, M.W, M.H))
			{
				Lines(Path(Inside), Ink * FLinearColor(1.0f, 1.0f, 1.0f, TraceA), bLive ? 4.0f : 2.0f, 28);
			}
		}
		// (a block that ran off the field is drawn at the edge it crossed; once it has fled, just inside it)
		const LandReplay::Pose Shown = LandReplay::Drawn(M, P, At);
		const std::vector<std::pair<double, double>> C = LandReplay::Corners(P, Shown);
		const FVector2D Middle = On(Shown.X, Shown.Y);
		FVector2D Left = (On(C[0].first, C[0].second) + On(C[3].first, C[3].second)) * 0.5, Right = (On(C[1].first, C[1].second) + On(C[2].first, C[2].second)) * 0.5;
		// (never smaller than 8 by 4 on the screen, so a small field's blocks still read)
		const double Across = FVector2D::Distance(Left, Right);
		if (Across < 8.0)
		{
			const FVector2D Half = Across > 1.0e-6 ? (Right - Left) * (4.0 / Across) : FVector2D(4.0, 0.0);
			Left = Middle - Half;
			Right = Middle + Half;
		}
		const double Deep = FMath::Max(4.0, P.D * Fit.Scale);
		const FVector2D Along = (Right - Left).GetSafeNormal(), Ahead(Along.Y, -Along.X);
		if (bEnded)
		{
			// (one that left stands wholly inside the frame: half of it hung over the bar under the map)
			const FVector2D Half((FMath::Abs(Right.X - Left.X) + FMath::Abs(Ahead.X) * Deep) * 0.5 + 1.0, (FMath::Abs(Right.Y - Left.Y) + FMath::Abs(Ahead.Y) * Deep) * 0.5 + 1.0);
			const FVector2D Centre = (Left + Right) * 0.5;
			const FVector2D In(FMath::Clamp(Centre.X, Fit.X0 + Half.X, FMath::Max(Fit.X0 + Half.X, Fit.X0 + MapW - Half.X)) - Centre.X,
				FMath::Clamp(Centre.Y, Fit.Y0 + Half.Y, FMath::Max(Fit.Y0 + Half.Y, Fit.Y0 + MapH - Half.Y)) - Centre.Y);
			Left = Left + In;
			Right = Right + In;
		}
		const FVector2D A = Left + Ahead * (Deep * 0.5), B = Right + Ahead * (Deep * 0.5), D = Right - Ahead * (Deep * 0.5), E = Left - Ahead * (Deep * 0.5);
		if (At.bSeen && !bEnded)
		{
			// (a thin dark keyline round the bar, so that two sides' bars and the woods under them stay apart)
			Lines({ Left - Along, Right + Along }, DeskInk * FLinearColor(1.0f, 1.0f, 1.0f, 0.85f), static_cast<float>(Deep + 2.0), 29 + Low);
			Lines({ Left, Right }, Ink, static_cast<float>(Deep), 30 + Low);
		}
		else if (At.bSeen)
		{
			// (faded: its ink thin on the ground and a thin edge round it, never the keyline's dark plate under it, which
			// would make it heavier than a bar still in the fight and lose whose it was)
			Lines({ Left, Right }, Ink, static_cast<float>(Deep), 29 + Low);
			Lines({ A, B, D, E, A }, EndedEdge, 1.0f, 30 + Low);
		}
		else
		{
			// (not yet found by his side: the outline of where it stood, its true ground unknown to him then)
			Lines({ A, B, D, E, A }, Ink, 1.5f, 30 + Low);
		}
		if (At.Ended == LandReplay::End::Destroyed || At.Ended == LandReplay::End::Gone)
		{
			Lines({ Middle + FVector2D(-5.0, -5.0), Middle + FVector2D(5.0, 5.0) }, DeskInk, 2.0f, 31);
			Lines({ Middle + FVector2D(-5.0, 5.0), Middle + FVector2D(5.0, -5.0) }, DeskInk, 2.0f, 31);
		}
		else if (At.Ended == LandReplay::End::Fled)
		{
			// (out across the nearest edge of the map: the one it ran off)
			const double ToEdge[4] = { At.X, M.W - At.X, At.Y, M.H - At.Y };
			int32 Nearest = 0;
			for (int32 K = 1; K < 4; ++K)
			{
				Nearest = ToEdge[K] < ToEdge[Nearest] ? K : Nearest;
			}
			if (Fit.bTurned)
			{
				Nearest ^= 1;
			}
			const FVector2D Outward = Nearest == 0 ? FVector2D(-1.0, 0.0) : Nearest == 1 ? FVector2D(1.0, 0.0) : Nearest == 2 ? FVector2D(0.0, 1.0) : FVector2D(0.0, -1.0);
			const FVector2D Edge = Nearest == 0 ? FVector2D(Fit.X0, Middle.Y) : Nearest == 1 ? FVector2D(Fit.X0 + MapW, Middle.Y) : Nearest == 2 ? FVector2D(Middle.X, Fit.Y0 + MapH) : FVector2D(Middle.X, Fit.Y0);
			const FVector2D Side(-Outward.Y, Outward.X), Tip = Edge + Outward * 6.0;
			Lines({ Edge - Outward * 8.0, Tip }, DeskInk, 1.5f, 31);
			Lines({ Tip - Outward * 4.0 + Side * 3.5, Tip, Tip - Outward * 4.0 - Side * 3.5 }, DeskInk, 1.5f, 31);
		}
	}
}

void SLandBattleScreen::PaintReplay(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const
{
	const ALandBattle* Scene = Battle.Get();
	const FLandBattleState* State = Scene ? Scene->GetState() : nullptr;
	if (!State || State->ReplayLaid <= 0)
	{
		return;
	}
	const FLandBattleState& S = *State;
	const LandReplay::Map& M = S.ReplayMap;
	static const FSlateColorBrush Solid(FLinearColor::White);
	const FVector2D Size = Geometry.GetLocalSize();
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const float TextScale = FMath::Max(Geometry.GetAccumulatedLayoutTransform().GetScale(), 0.01f);
	auto WideOf = [&Measure, TextScale](const FString& Words, const FSlateFontInfo& Face) { return static_cast<double>(Measure->Measure(Words, Face, TextScale).X) / TextScale; };
	auto Fill = [&](double X, double Y, double Wd, double Ht, const FLinearColor& Ink, int32 Layer)
	{
		if (DrawnBox(X, Y, Wd, Ht))
		{
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + Layer, Geometry.ToPaintGeometry(FVector2D(Wd, Ht), FSlateLayoutTransform(FVector2D(X, Y))), &Solid, ESlateDrawEffect::None, Ink);
		}
	};
	auto Write = [&](const FString& Words, double X, double Y, const FSlateFontInfo& Face, const FLinearColor& Ink, int32 Layer)
	{
		if (DrawnWords(Words, X, Y))
		{
			FSlateDrawElement::MakeText(OutDrawElements, LayerId + Layer, Geometry.ToPaintGeometry(FVector2D(1400.0, 60.0), FSlateLayoutTransform(FVector2D(X, Y))), Words, Face, ESlateDrawEffect::None, Ink);
		}
	};
	auto Lines = [&](const TArray<FVector2D>& Points, const FLinearColor& Ink, float Thick, int32 Layer)
	{
		const TArray<FVector2D> Trimmed = DrawnLine(Points);
		if (Trimmed.Num() >= 2)
		{
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId + Layer, Geometry.ToPaintGeometry(), Trimmed, ESlateDrawEffect::None, Ink, true, Thick);
		}
	};
	// A button with its key's cap after it, as the after card's CONTINUE: its width first, for laying them from the right.
	// Lit brass (AGAIN once the 20 seconds are played), plain leather (CLOSE), or muted: lit with no fill, its brass edge
	// and its words and cap at full strength on the paper (AGAIN while they play: a press still, never one shut).
	enum class Press { Muted, Plain, Lit };
	const FSlateFontInfo KeyFace = Typed(10.0f, true, 30), KeyCapFace = Typed(10.0f, true, 0);
	auto KeyWidth = [&](const FString& Label, const FString& Key) { return WideOf(Label, KeyFace) + 22.0 + WideOf(Key, KeyCapFace) + 10.0 + 8.0; };
	auto KeyButton = [&](const FString& Label, const FString& Key, const FString& Action, double X, double Y, Press Look)
	{
		const double LabelW = WideOf(Label, KeyFace), CapW = WideOf(Key, KeyCapFace) + 10.0;
		const double Wd = LabelW + 22.0 + CapW + 8.0, Ht = 26.0;
		const FLinearColor Face = Look == Press::Lit ? FLinearColor(Brass.R, Brass.G, Brass.B, 1.0f) : Look == Press::Plain ? Leather : Paper;
		const FLinearColor Ink = Look == Press::Plain ? Cream : DeskInk;
		Fill(X, Y, Wd, Ht, Brass, 31);
		Fill(X + 1.0, Y + 1.0, Wd - 2.0, Ht - 2.0, Face, 32);
		Write(Label, X + 11.0, Y + 5.0, KeyFace, Ink, 33);
		const double CapX = X + 11.0 + LabelW + 8.0;
		Fill(CapX, Y + 4.0, CapW, Ht - 8.0, Ink * FLinearColor(1.0f, 1.0f, 1.0f, 0.7f), 33);
		Fill(CapX + 1.0, Y + 5.0, CapW - 2.0, Ht - 10.0, Face, 34);
		Write(Key, CapX + 5.0, Y + 5.0, KeyCapFace, Ink, 35);
		Buttons.Add({ FSlateRect(static_cast<float>(X), static_cast<float>(Y), static_cast<float>(X + Wd), static_cast<float>(Y + Ht)), Action });
	};

	// The panel: the map as large as the screen allows, its head (REPLAY MAP and the battle's name) above, its clock,
	// key and buttons below; paper, with a brass edge, over the dimmed battle, and clear of the top bar, whose title and
	// flags it cut through (the MacBook Air's pictures of 25 December).
	const double Pad = 26.0, HeadH = 62.0, FootH = 84.0, Roof = 67.0 + 12.0;
	const double MostW = FMath::Max(320.0, FMath::Min(Size.X - 40.0, 1400.0)), MostH = FMath::Max(240.0, Size.Y - Roof - 12.0);
	LandReplay::Fit Fit;
	Fit.Into(M.W, M.H, 0.0, 0.0, MostW - 2.0 * Pad, FMath::Max(120.0, MostH - HeadH - FootH));
	const double MapW = M.W * Fit.Scale, MapH = M.H * Fit.Scale;
	const double PW = FMath::Min(MostW, FMath::Max(MapW + 2.0 * Pad, 620.0)), PH = HeadH + MapH + FootH;
	const double PX = (Size.X - PW) * 0.5, PY = Roof + FMath::Max(0.0, (Size.Y - 12.0 - Roof - PH) * 0.5);
	Fit.Into(M.W, M.H, PX + (PW - MapW) * 0.5, PY + HeadH, MapW, MapH);
	Fill(0.0, 0.0, Size.X, Size.Y, FLinearColor(0.0f, 0.0f, 0.0f, 0.55f), 20);
	Fill(PX - 1.0, PY - 1.0, PW + 2.0, PH + 2.0, Brass, 21);
	Fill(PX, PY, PW, PH, Paper, 22);
	Write(TEXT("REPLAY MAP"), PX + Pad, PY + 16.0, SmallCaps(), InkSoft, 23);
	Write(Wide(M.Title), PX + Pad, PY + 30.0, Serif(TEXT("Bold"), 17.0f), DeskInk, 23);

	// (the battle time the 20 seconds have reached)
	const double T = S.Replay.BattleAt(M);
	PaintStaffMap(Geometry, OutDrawElements, LayerId, M, Fit, T, -1.0, 1.0f);
	const FLinearColor Works = WorksInk(), WorksLine = WorksLineInk(), EndedEdge = EndedEdgeInk();

	// The foot: the battle's clock and how far through it the map is, the key to its marks, AGAIN and CLOSE.
	const double FY = Fit.Y0 + MapH + 14.0, Left = Fit.X0, Wd = MapW;
	const double Share = M.T1 > M.T0 ? FMath::Clamp((T - M.T0) / (M.T1 - M.T0), 0.0, 1.0) : 1.0;
	Fill(Left, FY, Wd, 4.0, Track * FLinearColor(1.0f, 1.0f, 1.0f, 0.45f), 30);
	Fill(Left, FY, Wd * Share, 4.0, Brass, 31);
	const FSlateFontInfo FootFace = Typed(10.0f, true, 20);
	Write(FString(TEXT("BATTLE TIME ")) + Wide(LandReplay::Clock(T - M.T0)) + TEXT(" OF ") + Wide(LandReplay::Clock(M.T1 - M.T0)), Left, FY + 12.0, FootFace, DeskInk, 31);
	{
		// The key, one vocabulary for this map: the brass bars' nations (his own first), the slate bars' nations, never
		// YOURS and THE ENEMY; DUG IN where the field has fieldworks; each end this map has (DESTROYED, FLED, FELL BACK,
		// GONE); NOT YET FOUND last; a second row where one would run past the map's width.
		enum class Swatched { Bar, Outline, Cross, Fled, Faded, Dug };
		double KX = Left, KY = FY + 38.0;
		auto Swatch = [&](Swatched Mark, const FLinearColor& Ink, const FString& Words)
		{
			const double MarkW = Mark == Swatched::Fled ? 30.0 : 24.0;
			if (KX > Left && KX + MarkW + WideOf(Words, SmallCaps()) > Left + Wd)
			{
				KX = Left;
				KY += 18.0;
			}
			switch (Mark)
			{
			case Swatched::Cross:
				Lines({ FVector2D(KX + 4.0, KY + 2.0), FVector2D(KX + 14.0, KY + 12.0) }, DeskInk, 2.0f, 31);
				Lines({ FVector2D(KX + 4.0, KY + 12.0), FVector2D(KX + 14.0, KY + 2.0) }, DeskInk, 2.0f, 31);
				break;
			case Swatched::Outline:
				Lines({ FVector2D(KX, KY + 3.0), FVector2D(KX + 18.0, KY + 3.0), FVector2D(KX + 18.0, KY + 11.0), FVector2D(KX, KY + 11.0), FVector2D(KX, KY + 3.0) }, Ink, 1.5f, 31);
				break;
			case Swatched::Fled:
				// (a faded bar, and the stroke out across an edge with its open head)
				Fill(KX, KY + 3.0, 12.0, 8.0, Ink, 31);
				Lines({ FVector2D(KX, KY + 3.0), FVector2D(KX + 12.0, KY + 3.0), FVector2D(KX + 12.0, KY + 11.0), FVector2D(KX, KY + 11.0), FVector2D(KX, KY + 3.0) }, EndedEdge, 1.0f, 32);
				Lines({ FVector2D(KX + 15.0, KY + 1.0), FVector2D(KX + 15.0, KY + 13.0) }, DeskInk, 1.0f, 31);
				Lines({ FVector2D(KX + 11.0, KY + 7.0), FVector2D(KX + 24.0, KY + 7.0) }, DeskInk, 1.5f, 31);
				Lines({ FVector2D(KX + 20.0, KY + 3.5), FVector2D(KX + 24.0, KY + 7.0), FVector2D(KX + 20.0, KY + 10.5) }, DeskInk, 1.5f, 31);
				break;
			case Swatched::Dug:
				Fill(KX, KY + 2.0, 18.0, 10.0, Works, 31);
				Lines({ FVector2D(KX, KY + 2.0), FVector2D(KX + 18.0, KY + 2.0), FVector2D(KX + 18.0, KY + 12.0), FVector2D(KX, KY + 12.0), FVector2D(KX, KY + 2.0) }, WorksLine, 1.25f, 32);
				break;
			case Swatched::Faded:
				Fill(KX, KY + 3.0, 18.0, 8.0, Ink, 31);
				Lines({ FVector2D(KX, KY + 3.0), FVector2D(KX + 18.0, KY + 3.0), FVector2D(KX + 18.0, KY + 11.0), FVector2D(KX, KY + 11.0), FVector2D(KX, KY + 3.0) }, EndedEdge, 1.0f, 32);
				break;
			case Swatched::Bar:
				Fill(KX - 1.0, KY + 2.0, 20.0, 10.0, DeskInk * FLinearColor(1.0f, 1.0f, 1.0f, 0.85f), 31);
				Fill(KX, KY + 3.0, 18.0, 8.0, Ink, 32);
				break;
			}
			Write(Words, KX + MarkW, KY, SmallCaps(), DeskInk, 31);
			KX += MarkW + WideOf(Words, SmallCaps()) + 18.0;
		};
		Swatch(Swatched::Bar, Brass, Wide(LandReplay::Listed(M.Nations[0])).ToUpper());
		Swatch(Swatched::Bar, Slate, Wide(LandReplay::Listed(M.Nations[1])).ToUpper());
		if (M.bWorks)
		{
			Swatch(Swatched::Dug, DeskInk, TEXT("DUG IN"));
		}
		// (each end only where this map has one: the rules' gone is a block that broke and ran off the field, its men with
		// it, never one destroyed; withdrawn, one that fell back out of the fight)
		const FLinearColor Faded = Slate * FLinearColor(1.0f, 1.0f, 1.0f, EndedFade);
		if (M.bDestroyed)
		{
			Swatch(Swatched::Cross, DeskInk, TEXT("DESTROYED"));
		}
		if (M.bFled)
		{
			Swatch(Swatched::Fled, Faded, TEXT("FLED"));
		}
		if (M.bFellBack)
		{
			Swatch(Swatched::Faded, Faded, TEXT("FELL BACK"));
		}
		if (M.bGone)
		{
			Swatch(Swatched::Cross, DeskInk, TEXT("GONE"));
		}
		// (only where some block stands on this map before it was found: a battle fought in the open has none)
		if (M.bUnfound)
		{
			Swatch(Swatched::Outline, Slate, TEXT("NOT YET FOUND"));
		}
	}
	const FString Again = TEXT("AGAIN"), Space = TEXT("SPACE"), Close = TEXT("CLOSE"), Esc = TEXT("ESC");
	const double CloseX = Left + Wd - KeyWidth(Close, Esc), AgainX = CloseX - 10.0 - KeyWidth(Again, Space);
	KeyButton(Again, Space, TEXT("replay:again"), AgainX, FY + 14.0, S.Replay.IsDone() ? Press::Lit : Press::Muted);
	KeyButton(Close, Esc, TEXT("replay:close"), CloseX, FY + 14.0, Press::Plain);
}

void SLandBattleScreen::PaintPass(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const
{
	const ALandBattle* Scene = Battle.Get();
	const FLandBattleState* State = Scene ? Scene->GetState() : nullptr;
	if (!State)
	{
		return;
	}
	const FLandBattleState& S = *State;
	// (the battle time the map shows: its own while it runs over what was fought unseen, `quickpass`)
	const double At = S.Pass.MapAt(S.Battle);
	// (the second half of the cover: the map up out of the dark)
	const float Up = static_cast<float>(FMath::Clamp((S.Pass.Cover() - LandMoments::Skip::Dark) / (1.0 - LandMoments::Skip::Dark), 0.0, 1.0));
	const FLinearColor Risen(1.0f, 1.0f, 1.0f, Up);
	static const FSlateColorBrush Solid(FLinearColor::White);
	const FVector2D Size = Geometry.GetLocalSize();
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const float TextScale = FMath::Max(Geometry.GetAccumulatedLayoutTransform().GetScale(), 0.01f);
	auto WideOf = [&Measure, TextScale](const FString& Words, const FSlateFontInfo& Face) { return static_cast<double>(Measure->Measure(Words, Face, TextScale).X) / TextScale; };
	auto Fill = [&](double X, double Y, double Wd, double Ht, const FLinearColor& Ink, int32 Layer)
	{
		if (DrawnBox(X, Y, Wd, Ht))
		{
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + Layer, Geometry.ToPaintGeometry(FVector2D(Wd, Ht), FSlateLayoutTransform(FVector2D(X, Y))), &Solid, ESlateDrawEffect::None, Ink);
		}
	};
	auto Write = [&](const FString& Words, double X, double Y, const FSlateFontInfo& Face, const FLinearColor& Ink, int32 Layer)
	{
		if (DrawnWords(Words, X, Y))
		{
			FSlateDrawElement::MakeText(OutDrawElements, LayerId + Layer, Geometry.ToPaintGeometry(FVector2D(1400.0, 60.0), FSlateLayoutTransform(FVector2D(X, Y))), Words, Face, ESlateDrawEffect::None, Ink * Risen);
		}
	};

	// The dark, and on it a sheet of paper to the screen's edges: the heading, the map, and under it how far the day has
	// gone, whose bars are whose, and how to stop.
	Fill(0.0, 0.0, Size.X, Size.Y, FLinearColor(0.0f, 0.0f, 0.0f, 1.0f), 0);
	const double Edge = 14.0, HeadH = 66.0, FootH = 62.0;
	Fill(Edge, Edge, Size.X - 2.0 * Edge, Size.Y - 2.0 * Edge, Brass * Risen, 1);
	Fill(Edge + 1.0, Edge + 1.0, Size.X - 2.0 * Edge - 2.0, Size.Y - 2.0 * Edge - 2.0, Paper * Risen, 2);
	const FString Heading = Wide(LandMoments::Heading(S.Rec, S.Moments, S.Pass, At));
	float HeadSize = 26.0f;
	while (HeadSize > 14.0f && WideOf(Heading, Serif(TEXT("Bold"), HeadSize)) > Size.X - 2.0 * Edge - 60.0)
	{
		HeadSize -= 1.0f;
	}
	const FSlateFontInfo HeadFace = Serif(TEXT("Bold"), HeadSize);
	Write(Heading, (Size.X - WideOf(Heading, HeadFace)) * 0.5, Edge + 14.0 + 0.7 * (26.0 - HeadSize), HeadFace, DeskInk, 3);

	const LandReplay::Map& M = S.PassMap;
	LandReplay::Fit Fit;
	const double BoxX = Edge + 30.0, BoxY = Edge + HeadH, BoxW = FMath::Max(120.0, Size.X - 2.0 * BoxX), BoxH = FMath::Max(80.0, Size.Y - 2.0 * Edge - HeadH - FootH);
	const bool bMap = S.PassLaid > 0;
	if (bMap)
	{
		Fit.Into(M.W, M.H, BoxX, BoxY, BoxW, BoxH);
		Fit.bTurned = OwnGroundNorth(S.Rec, S.General.Clipboard.Side());
		// (its own layers begin at 23)
		PaintStaffMap(Geometry, OutDrawElements, LayerId - 19, M, Fit, At, S.Pass.From(), Up);
	}
	// (the place it has come to: a ring that closes on it)
	double AtX = 0.0, AtY = 0.0;
	if (bMap && S.Pass.IsArriving() && S.Moments.PlaceOf(S.Rec, S.Pass.CameTo(), S.Battle, AtX, AtY))
	{
		const std::pair<double, double> On = Fit.On(AtX, AtY);
		const double Closed = FMath::Clamp(S.Pass.Arrived() / 0.45, 0.0, 1.0), Wide1 = 26.0 + 130.0 * (1.0 - Closed) * (1.0 - Closed);
		TArray<FVector2D> Ring;
		for (int32 K = 0; K <= 48; ++K)
		{
			const double Turn = 2.0 * UE_DOUBLE_PI * K / 48.0;
			Ring.Add(FVector2D(On.first + Wide1 * FMath::Cos(Turn), On.second + Wide1 * FMath::Sin(Turn)));
		}
		const TArray<FVector2D> Round = DrawnLine(Ring);
		if (Round.Num() >= 2)
		{
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 17, Geometry.ToPaintGeometry(), Round, ESlateDrawEffect::None, DeskInk * FLinearColor(1.0f, 1.0f, 1.0f, 0.75f * Up), true, 6.0f);
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 18, Geometry.ToPaintGeometry(), Round, ESlateDrawEffect::None, Amber * Risen, true, 3.0f);
		}
	}

	// The foot: what wins and the time left; how far the day has gone, the stretch passed over bright; the bars' owners; and
	// how to stop.
	const double Left = bMap ? Fit.X0 : BoxX, Wd = bMap ? M.W * Fit.Scale : BoxW, FY = Size.Y - Edge - FootH + 14.0;
	const double Day = S.Rec.Limit > 0.0 ? S.Rec.Limit : FMath::Max(1.0, S.Battle);
	const double From = Wd * FMath::Clamp(S.Pass.From() / Day, 0.0, 1.0), Now = Wd * FMath::Clamp(At / Day, 0.0, 1.0);
	Fill(Left, FY, Wd, 4.0, Track * FLinearColor(1.0f, 1.0f, 1.0f, 0.45f * Up), 14);
	Fill(Left, FY, From, 4.0, Track * Risen, 15);
	Fill(Left + From, FY, Now - From, 4.0, Amber * Risen, 15);
	const FSlateFontInfo FootFace = Typed(10.5f, true, 20);
	const double FootY = FY + 12.0;
	const FString Aim = Wide(LandHudWords::AimAt(S.Rec, At, S.General.bAllBack).Line());
	Write(Aim, Left, FootY, FootFace, DeskInk, 14);
	double KeyX = Left + WideOf(Aim, FootFace) + 34.0;
	const FString Owners[2] = { TEXT("YOURS"), TEXT("THE ENEMY YOU CAN SEE") };
	for (int32 K = 0; K < 2; ++K)
	{
		Fill(KeyX - 1.0, FootY + 3.0, 20.0, 10.0, DeskInk * FLinearColor(1.0f, 1.0f, 1.0f, 0.85f * Up), 14);
		Fill(KeyX, FootY + 4.0, 18.0, 8.0, (K == 0 ? Brass : Slate) * Risen, 15);
		Write(Owners[K], KeyX + 26.0, FootY, FootFace, DeskInk, 14);
		KeyX += 26.0 + WideOf(Owners[K], FootFace) + 26.0;
	}
	const FString Stop = S.Pass.IsArriving() || S.Pass.IsPassing() ? FString() : FString(TEXT("ANY KEY STOPS HERE"));
	Write(Stop, Left + Wd - WideOf(Stop, FootFace), FootY, FootFace, InkSoft, 14);
}

bool SLandBattleScreen::PressDrawn(const FString& Action)
{
	for (const FButton& Shown : Buttons)
	{
		if (Shown.Action == Action)
		{
			Do(Action);
			return true;
		}
	}
	return false;
}

double SLandBattleScreen::PaceStepped(double SpeedNow, int32 Step) const
{
	const double PaceNow = SpeedNow > 0.0 ? SpeedNow : SpeedBefore > 0.0 ? SpeedBefore : 1.0;
	return Step > 0 ? (PaceNow < 1.5 ? 2.0 : 4.0) : (PaceNow > 3.0 ? 2.0 : 1.0);
}

void SLandBattleScreen::Do(const FString& Action)
{
	ALandBattle* Scene = Battle.Get();
	if (!Scene)
	{
		return;
	}
	if (Action == TEXT("speed:on"))
	{
		// (GO ON, where PAUSE stands while the clock runs: at the pace it had)
		Scene->SetSpeed(SpeedBefore > 0.0 ? SpeedBefore : 1.0);
	}
	else if (Action.StartsWith(TEXT("speed:")))
	{
		const double Speed = FCString::Atod(*Action.Mid(6));
		const FLandBattleState* const Now = Scene->GetState();
		if (Speed > 0.0 || (Now && Now->SpeedNow > 0.0))
		{
			SpeedBefore = Speed > 0.0 ? Speed : Now->SpeedNow;
		}
		Scene->SetSpeed(Speed);
	}
	else if (Action == TEXT("pace:slower") || Action == TEXT("pace:faster"))
	{
		// (a step through x1, x2 and x4, as the minus and plus keys)
		if (const FLandBattleState* const Now = Scene->GetState())
		{
			Do(FString::Printf(TEXT("speed:%g"), PaceStepped(Now->SpeedNow, Action == TEXT("pace:faster") ? 1 : -1)));
		}
	}
	else if (Action == TEXT("window:film"))
	{
		// (the film's window on the field, pressed: as the FILM button)
		Scene->GeneralDo(FString(TEXT("film")));
	}
	else if (Action.StartsWith(TEXT("general:view:")))
	{
		// (a kept view's chip: flown to; with Shift, kept anew, LandGeneralEye's KeepView)
		Scene->GeneralDo((FSlateApplication::Get().GetModifierKeys().IsShiftDown() ? FString(TEXT("keepview:")) : FString(TEXT("view:"))) + Action.Mid(13));
	}
	else if (Action.StartsWith(TEXT("general:group:")))
	{
		// (a group's chip on a card, release 2: its units taken in hand; with Shift, added to those in hand)
		Scene->GeneralDo((FSlateApplication::Get().GetModifierKeys().IsShiftDown() ? FString(TEXT("addgroup:")) : FString(TEXT("group:"))) + Action.Mid(14));
	}
	else if (Action == TEXT("map:fold"))
	{
		// (the map of the field folded away or brought back: its chevron, the FIELD MAP button, or M)
		bMapFolded = !bMapFolded;
	}
	else if (Action == TEXT("map:look"))
	{
		// (his view glided to the place on the field's map under the pointer, held to the field while he drags off its
		// box; the walk's press, with no pointer on the map, looks at the field's middle)
		if (MapFrame.Valid())
		{
			double FieldX = MapFrame.FieldW * 0.5, FieldY = MapFrame.FieldH * 0.5;
			if (bMapHeld || MapFrame.Holds(HoverAt.X, HoverAt.Y))
			{
				MapFrame.ToField(HoverAt.X, HoverAt.Y, FieldX, FieldY);
			}
			Scene->GeneralMapLook(FieldX, FieldY);
		}
	}
	else if (Action.StartsWith(TEXT("general:")))
	{
		Scene->GeneralDo(Action.Mid(8));
	}
	else if (Action.StartsWith(TEXT("notes:")))
	{
		// (field notes: LATER, NOTES OFF, or a click on a stamped note or the closing note, which sends it; the whisper's
		// QUIET)
		const FString Word = Action.Mid(6);
		Scene->FieldNotesDo(Word == TEXT("paper") ? FString(TEXT("close")) : Word);
	}
	else if (Action == TEXT("cards:next") || Action == TEXT("cards:back"))
	{
		// (the card row scrolled a card at a time, or a row at a time on the plainer screen where the army fills more than
		// two rows (CardStep, set by the painting); the painting keeps it in range)
		CardFirst = FMath::Max(0, CardFirst + (Action == TEXT("cards:next") ? CardStep : -CardStep));
	}
	else if (Action.StartsWith(TEXT("pick:")))
	{
		// (a unit's card: picked up, or added to those in hand with Shift)
		if (FLandBattleState* S = Scene->EditState())
		{
			S->General.Clipboard.Pick(FCString::Atoi(*Action.Mid(5)), FSlateApplication::Get().GetModifierKeys().IsShiftDown());
		}
	}
	else
	{
		Scene->Press(Action);
	}
}

void SLandBattleScreen::Touched()
{
	if (FLandBattleState* S = Battle.IsValid() ? Battle->EditState() : nullptr)
	{
		S->bRestTouched = true;
	}
}

FCursorReply SLandBattleScreen::OnCursorQuery(const FGeometry& Geometry, const FPointerEvent& Event) const
{
	// (the pointer goes with his screen, and comes back as it moves)
	return Battle.IsValid() && SteppedAside(Battle->GetState()) >= 1.0 ? FCursorReply::Cursor(EMouseCursor::None) : SLeafWidget::OnCursorQuery(Geometry, Event);
}

FReply SLandBattleScreen::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	// (a click while the night before the attack plays: on to the dawn)
	if (ALandBattle* Night = Battle.Get())
	{
		const FLandBattleState* NightState = Night->GetState();
		if (NightState && NightState->NightNow.bNight)
		{
			Night->Press(TEXT("night"));
			return FReply::Handled();
		}
	}
	// (a quiet stretch being passed over, release 2: a click ends it, and reaches nothing else)
	if (Battle.IsValid() && Passing(Battle->GetState()))
	{
		Battle->GeneralDo(TEXT("moment"));
		return FReply::Handled();
	}
	const FVector2D Local = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	// (his screen has stepped aside while he only watched, release 2, the row `stepback`: a click brings it back and does
	// nothing else, for he cannot see what he would press)
	Touched();
	if (Battle.IsValid() && SteppedAside(Battle->GetState()) >= 0.5)
	{
		return FReply::Handled();
	}
	// (the battle's first shot filmed: a click ends it, and besides that only presses a button of the top bar)
	if (Battle.IsValid() && ShotHasView(Battle->GetState()))
	{
		Battle->GeneralDo(TEXT("takeview"));
		if (const FButton* Hit = Local.Y < TopBarFoot ? ButtonAt(Local) : nullptr)
		{
			Do(Hit->Action);
		}
		return FReply::Handled();
	}
	RestedFrom = -1.0e9; // (he has done what the sentence under the pointer told him he can)
	if (AllBackAsking(Battle.IsValid() ? Battle->GetState() : nullptr))
	{
		// (ALL FALL BACK's question up: only its two buttons answer, even where another button lies under the box; a
		// click anywhere else reaches nothing)
		for (int32 K = Buttons.Num() - 1; K >= 0; --K)
		{
			if (AllBackAnswer(Buttons[K].Action) && Buttons[K].Rect.ContainsPoint(Local))
			{
				Do(Buttons[K].Action);
				break;
			}
		}
		return FReply::Handled();
	}
	if (const FLandBattleState* Asked = Battle.IsValid() ? Battle->GetState() : nullptr; Asked && Asked->Stalled > 0 && !Asked->bCard)
	{
		// (SCREEN-4: the question of a battle that has stopped coming through: only its buttons answer)
		for (int32 K = Buttons.Num() - 1; K >= 0; --K)
		{
			if (Buttons[K].Action.StartsWith(TEXT("stall:")) && Buttons[K].Rect.ContainsPoint(Local))
			{
				Do(Buttons[K].Action);
				break;
			}
		}
		return FReply::Handled();
	}
	if (const FButton* Hit = ButtonAt(Local))
	{
		// (the map of the field, release 2: the left button looks there and, held, takes his view with the pointer; no
		// other button does anything on it, so an order's click over the map gives nothing)
		if (Hit->Action == TEXT("map:look"))
		{
			if (Event.GetEffectingButton() == EKeys::LeftMouseButton && GeneralHeld < 0 && !bSliding)
			{
				HoverAt = Local;
				bMapHeld = true;
				Do(Hit->Action);
				return HasMouseCapture() ? FReply::Handled() : FReply::Handled().CaptureMouse(SharedThis(this));
			}
			return FReply::Handled();
		}
		// (the film's window, the views' chips and the map's fold stand on the field: only the left button presses them,
		// so an order given with the right button over one does not start the film, fly the view or fold the map)
		const bool bOnField = Hit->Action == TEXT("window:film") || Hit->Action.StartsWith(TEXT("general:view:")) || Hit->Action == TEXT("map:fold");
		if (!bOnField || Event.GetEffectingButton() == EKeys::LeftMouseButton)
		{
			Do(Hit->Action);
		}
		return FReply::Handled();
	}
	if (IsGeneral())
	{
		// His map: the left button picks up and boxes, the right gives orders and draws lines; both his, not the camera's.
		const FKey Which = Event.GetEffectingButton();
		const int32 Button = Which == EKeys::LeftMouseButton ? 0 : Which == EKeys::RightMouseButton ? 1 : -1;
		// (not while he holds the map of the field: one hold at a time)
		if (Button >= 0 && GeneralHeld < 0 && !bMapHeld)
		{
			// (a corps' plate, release 2, the row "corpsnames": the left button on one of his own takes all that stand
			// under it in hand, with Shift beside those he holds)
			const int32 Corps = Button == 0 ? CorpsUnder(Local) : -1;
			if (Corps >= 0 && FoldBoxes[Corps].bMine && TagUnder(Local) < 0)
			{
				FString Word = Event.IsShiftDown() ? TEXT("takemore:") : TEXT("take:");
				for (const int Block : FoldBoxes[Corps].Blocks)
				{
					Word += FString::Printf(TEXT("%d,"), Block);
				}
				Battle->GeneralDo(Word);
				return FReply::Handled();
			}
			GeneralHeld = Button;
			Battle->GeneralPress(ToPixels(Geometry, Local), Button, Event.IsShiftDown(), PlateUnder(Local));
			// (capture asked again while it is held would release it first, and its loss let this press go: the 3D
			// pre-check, 22 November 05:29Z)
			return HasMouseCapture() ? FReply::Handled() : FReply::Handled().CaptureMouse(SharedThis(this));
		}
		if (Which == EKeys::MiddleMouseButton && GeneralHeld < 0)
		{
			// (the middle button drags the ground under it, as a two-finger slide)
			bSliding = true;
			return HasMouseCapture() ? FReply::Handled() : FReply::Handled().CaptureMouse(SharedThis(this));
		}
		return FReply::Handled();
	}
	if (Event.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bDragging = true;
		return FReply::Handled().CaptureMouse(SharedThis(this));
	}
	return FReply::Unhandled();
}

FReply SLandBattleScreen::OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (bMapHeld && Event.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		// (his hold on the map of the field let go: the view stays where he took it)
		bMapHeld = false;
		return GeneralHeld >= 0 || bSliding ? FReply::Handled() : FReply::Handled().ReleaseMouseCapture();
	}
	if (bSliding && Event.GetEffectingButton() == EKeys::MiddleMouseButton)
	{
		bSliding = false;
		return GeneralHeld >= 0 ? FReply::Handled() : FReply::Handled().ReleaseMouseCapture();
	}
	if (GeneralHeld >= 0)
	{
		const FKey Which = Event.GetEffectingButton();
		const int32 Button = Which == EKeys::LeftMouseButton ? 0 : Which == EKeys::RightMouseButton ? 1 : -1;
		if (Button != GeneralHeld)
		{
			return FReply::Handled();
		}
		GeneralHeld = -1;
		if (Battle.IsValid() && AllBackAsking(Battle->GetState()))
		{
			// (a drag begun before ALL FALL BACK's question came up is let go where it was, nothing given)
			Battle->GeneralDo(TEXT("letgo"));
		}
		else if (Battle.IsValid())
		{
			const FVector2D Local = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
			Battle->GeneralRelease(ToPixels(Geometry, Local), Button, Event.IsShiftDown(), PlateUnder(Local));
		}
		// (the middle button still sliding keeps the capture)
		return bSliding ? FReply::Handled() : FReply::Handled().ReleaseMouseCapture();
	}
	if (Event.GetEffectingButton() != EKeys::LeftMouseButton || !bDragging)
	{
		return FReply::Unhandled();
	}
	bDragging = false;
	return FReply::Handled().ReleaseMouseCapture();
}

void SLandBattleScreen::OnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent)
{
	// (the window lost the pointer mid-drag: his drag is let go where it was, nothing given)
	if (GeneralHeld >= 0 && Battle.IsValid())
	{
		Battle->GeneralDo(TEXT("letgo"));
	}
	GeneralHeld = -1;
	bDragging = false;
	bSliding = false;
	bMapHeld = false;
}

FReply SLandBattleScreen::OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event)
{
	// The second press of a double click is a press like any other (his clicks count their own seconds: a second click
	// where an order went sends them at the double, one on open ground glides the view there); a unit's card clicked
	// twice is also followed by the view.
	if (IsGeneral() && Event.GetEffectingButton() == EKeys::LeftMouseButton && !Passing(Battle.IsValid() ? Battle->GetState() : nullptr) && !AllBackAsking(Battle.IsValid() ? Battle->GetState() : nullptr)
		&& !ShotHasView(Battle.IsValid() ? Battle->GetState() : nullptr))
	{
		const FVector2D Local = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
		const FButton* Hit = ButtonAt(Local);
		if (Hit && Hit->Action.StartsWith(TEXT("pick:")) && Battle.IsValid())
		{
			Battle->GeneralDo(TEXT("follow:") + Hit->Action.Mid(5));
		}
		// (one of his own corps' plates clicked twice, release 2, the row "corpsnames": the view glides to that corps, where
		// its units have their own names again; the press itself takes them in hand, as the first did)
		const int32 Corps = Hit || TagUnder(Local) >= 0 ? -1 : CorpsUnder(Local);
		if (Corps >= 0 && FoldBoxes[Corps].bMine && !FoldBoxes[Corps].Blocks.empty() && Battle.IsValid())
		{
			Battle->GeneralDo(FString::Printf(TEXT("follow:%d"), FoldBoxes[Corps].Blocks[0]));
		}
	}
	return OnMouseButtonDown(Geometry, Event);
}

FReply SLandBattleScreen::OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event)
{
	FLandBattleState* S = IsGeneral() && Battle.IsValid() ? Battle->EditState() : nullptr;
	if (!S)
	{
		return FReply::Unhandled();
	}
	if (ShotHasView(S))
	{
		TakeOnSlide(*S);
		return FReply::Handled();
	}
	Touched();
	// (a notch nearer on the wheel turned away from him)
	S->GeneralIn.Zoom += Event.GetWheelDelta();
	return FReply::Handled();
}

FReply SLandBattleScreen::OnTouchGesture(const FGeometry& Geometry, const FPointerEvent& Event)
{
	FLandBattleState* S = IsGeneral() && Battle.IsValid() ? Battle->EditState() : nullptr;
	if (!S)
	{
		return FReply::Unhandled();
	}
	if (ShotHasView(S))
	{
		TakeOnSlide(*S);
		return FReply::Handled();
	}
	Touched();
	// A trackpad: two fingers sliding drag the ground under them (the view goes the other way); a pinch zooms (about
	// a notch a tenth of the fingers' spread); a twist turns the view. Handled here, the slide is not also a wheel.
	// With Option (Alt) held the slide tilts and turns the view instead: fingers up look further down on the field (a
	// slide the screen's height, 120 degrees), across turns it (the screen's width, 180 degrees).
	const FVector2D Size = Geometry.GetLocalSize();
	const FVector2D Delta = Event.GetGestureDelta();
	switch (Event.GetGestureType())
	{
	case EGestureEvent::Scroll:
		if (Size.X > 0.0 && Size.Y > 0.0 && (Event.IsAltDown() || FSlateApplication::Get().GetModifierKeys().IsAltDown()))
		{
			S->GeneralIn.Tilt -= Delta.Y / Size.Y * 120.0;
			S->GeneralIn.Turn -= Delta.X / Size.X * 180.0;
		}
		else if (Size.X > 0.0 && Size.Y > 0.0)
		{
			S->GeneralIn.SlideRight -= Delta.X / Size.X;
			S->GeneralIn.SlideAhead += Delta.Y / Size.Y;
		}
		return FReply::Handled();
	case EGestureEvent::Magnify:
		S->GeneralIn.Zoom += Delta.X * 10.0;
		return FReply::Handled();
	case EGestureEvent::Rotate:
		S->GeneralIn.Turn += Delta.X;
		return FReply::Handled();
	default:
		return FReply::Unhandled();
	}
}

void SLandBattleScreen::OnMouseLeave(const FPointerEvent& Event)
{
	SLeafWidget::OnMouseLeave(Event);
	HoverBlock = -1;
	HoverCorps = -1;
	if (FLandBattleState* S = Battle.IsValid() ? Battle->EditState() : nullptr)
	{
		S->GeneralIn.EdgeRight = S->GeneralIn.EdgeAhead = 0.0;
	}
}

void SLandBattleScreen::HandViewKeys()
{
	FLandBattleState* S = Battle.IsValid() ? Battle->EditState() : nullptr;
	if (!S)
	{
		return;
	}
	auto On = [this](uint32 Bit) { return (ViewKeys & Bit) != 0 ? 1.0 : 0.0; };
	S->GeneralIn.PanRight = On(2u) - On(1u);
	S->GeneralIn.PanAhead = On(4u) - On(8u);
	S->GeneralTurnHeld = On(32u) - On(16u);
	S->GeneralTiltHeld = On(64u) - On(128u);
}

void SLandBattleScreen::OnFocusLost(const FFocusEvent& Event)
{
	SLeafWidget::OnFocusLost(Event);
	ViewKeys = 0;
	HandViewKeys();
}

FReply SLandBattleScreen::OnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	const uint32 Bit = Key == EKeys::A || Key == EKeys::Left ? 1u : Key == EKeys::D || Key == EKeys::Right ? 2u : Key == EKeys::W || Key == EKeys::Up ? 4u
		: Key == EKeys::S || Key == EKeys::Down ? 8u : Key == EKeys::Q ? 16u : Key == EKeys::E ? 32u : 0u;
	if (Bit == 0u)
	{
		return FReply::Unhandled();
	}
	// (W or S let go ends its tilt too, Shift or not: held with Shift it tilted the view, 64 and 128)
	ViewKeys &= ~(Bit | (Bit == 4u || Bit == 8u ? Bit << 4 : 0u));
	HandViewKeys();
	return FReply::Handled();
}

FReply SLandBattleScreen::OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!Battle.IsValid())
	{
		return FReply::Unhandled();
	}
	if (IsGeneral())
	{
		const FVector2D Local = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
		const FVector2D Size = Geometry.GetLocalSize();
		// (the engine calls this for a mouse that lies still too, whenever what is under it is drawn anew)
		if (FVector2D::Distance(Local, RestedAt) > 1.5)
		{
			RestedAt = Local;
			RestedFrom = FPlatformTime::Seconds();
			Touched();
		}
		if (FLandBattleState* S = Battle->EditState())
		{
			LandGeneralEye::Input& In = S->GeneralIn;
			// (the pointer goes by the screen's own dots, two to each of this widget's on a Retina screen: its slide is a
			// share of the window in the same dots, or the ground would run off from under it)
			const FVector2D Dots = Geometry.GetAbsoluteSize();
			if (bSliding && Dots.X > 0.0 && Dots.Y > 0.0 && Event.IsAltDown())
			{
				// (the middle drag with Alt (Option) tilts and turns the view, as the trackpad's slide does)
				In.Tilt -= Event.GetCursorDelta().Y / Dots.Y * 120.0;
				In.Turn -= Event.GetCursorDelta().X / Dots.X * 180.0;
			}
			else if (bSliding && Dots.X > 0.0 && Dots.Y > 0.0)
			{
				In.SlideRight -= Event.GetCursorDelta().X / Dots.X;
				In.SlideAhead += Event.GetCursorDelta().Y / Dots.Y;
			}
			// (the pointer at the very edge of the screen moves the view that way; not while he drags a box or a unit, nor
			// while he holds the map of the field)
			const double Edge = 4.0;
			In.EdgeRight = bMapHeld ? 0.0 : Local.X >= Size.X - Edge ? 1.0 : Local.X <= Edge ? -1.0 : 0.0;
			In.EdgeAhead = bMapHeld ? 0.0 : Local.Y <= Edge ? 1.0 : Local.Y >= Size.Y - Edge ? -1.0 : 0.0;
			if (ShotHasView(S))
			{
				In.EdgeRight = In.EdgeAhead = 0.0; // (the battle's first shot filmed: a pointer at the edge is no wish of his)
			}
			In.bLockEdgePan = GeneralHeld >= 0;
		}
		if (bMapHeld)
		{
			// (his hold on the map of the field, release 2: the view goes with the pointer, held to the field; no tag's
			// plate comes up and no word by the pointer meanwhile)
			HoverAt = Local;
			HoverBlock = -1;
			Do(TEXT("map:look"));
			Battle->GeneralMove(FVector2D(-1.0, -1.0), -1);
			return FReply::Handled();
		}
		// (the block under the pointer, a tag or a card, for its plate)
		HoverAt = Local;
		// (a button stands over any tag under it: the film's window and the views' chips are on the field, and a tag
		// behind one is not to be had through it)
		const FButton* Over = ButtonAt(Local);
		const int32 TagHere = Over ? -1 : TagUnder(Local);
		HoverBlock = !Over ? TagHere : Over->Action.StartsWith(TEXT("pick:")) ? FCString::Atoi(*Over->Action.Mid(5)) : -1;
		// (a corps' plate under the pointer reads out who stands under it)
		HoverCorps = Over || TagHere >= 0 ? -1 : CorpsUnder(Local);
		// (over his bar or a card, while ALL FALL BACK's question is up or the battle's first shot is filmed, no word by the
		// pointer and no plate)
		const bool bAsking = AllBackAsking(Battle->GetState()) || ShotHasView(Battle->GetState());
		if (bAsking)
		{
			HoverBlock = -1;
			HoverCorps = -1;
		}
		if (FLandBattleState* Pointed = Battle->EditState())
		{
			Pointed->FieldHover = HoverBlock; // (field notes: a unit pointed at, a tag or a card)
		}
		Battle->GeneralMove(GeneralHeld < 0 && (bAsking || Over) ? FVector2D(-1.0, -1.0) : ToPixels(Geometry, Local), bAsking ? -1 : TagHere);
		return FReply::Handled();
	}
	if (!bDragging)
	{
		return FReply::Unhandled();
	}
	Battle->Look(Event.GetCursorDelta());
	return FReply::Handled();
}

FReply SLandBattleScreen::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	ALandBattle* Scene = Battle.Get();
	const FLandBattleState* S = Scene ? Scene->GetState() : nullptr;
	if (!S)
	{
		return FReply::Unhandled();
	}
	// (tc.Speed.BattleCard: the opening's title card stands before the field; no key reaches what he cannot see)
	if (S->bOpening)
	{
		return FReply::Handled();
	}
	const FKey Key = Event.GetKey();
	Touched();
	// (a key while the night before the attack plays: on to the dawn)
	if (S->NightNow.bNight)
	{
		Scene->Press(TEXT("night"));
		return FReply::Handled();
	}
	// (a quiet stretch being passed over, release 2: any key ends it, where the battle stands)
	if (Passing(S))
	{
		if (!Event.IsRepeat())
		{
			Scene->GeneralDo(TEXT("moment"));
		}
		return FReply::Handled();
	}
	// (the replay map open over the after card, release 2: SPACE plays it again, ESC (or M, or Enter) closes it, back to
	// the card; nothing else reaches the battle under it)
	if (S->bCard && S->Replay.IsOpen() && Scene->ReplayShown())
	{
		if (Key == EKeys::SpaceBar)
		{
			Scene->Press(TEXT("replay:again"));
		}
		else if (Key == EKeys::Escape || Key == EKeys::M || Key == EKeys::Enter)
		{
			Scene->Press(TEXT("replay:close"));
		}
		return FReply::Handled();
	}
	if (Key == EKeys::M && S->bCard && Scene->ReplayShown())
	{
		Scene->Press(TEXT("replay:open"));
		return FReply::Handled();
	}
	if (Key == EKeys::Enter && S->bCard)
	{
		// (a key still held from SKIP TO THE RESULT must not put the card away unread)
		if (!Event.IsRepeat())
		{
			Scene->Press(TEXT("continue"));
		}
		return FReply::Handled();
	}
	// (SCREEN-4: a live battle that has stopped coming through: ENTER his staff finish it, ESC he leaves it; back with the
	// rules' result where it is there. The view's keys and the rest still work under the question)
	if (S->Stalled > 0 && !S->bCard && (Key == EKeys::Enter || Key == EKeys::Escape))
	{
		Scene->Press(Key == EKeys::Enter && S->Stalled == 1 ? TEXT("stall:staff") : TEXT("stall:leave"));
		return FReply::Handled();
	}
	// (after the break, release 2 `pursue`: P pursues, over his map and the film alike, only while the question is up)
	if (Key == EKeys::P && AfterAsking(S))
	{
		if (!Event.IsRepeat())
		{
			Scene->GeneralDo(TEXT("pursue"));
		}
		return FReply::Handled();
	}
	// (and Enter ends the battle there: his staff leads the chase, unseen)
	if (Key == EKeys::Enter && AfterAsking(S))
	{
		if (!Event.IsRepeat())
		{
			Scene->GeneralDo(TEXT("skipchase"));
		}
		return FReply::Handled();
	}
	// (his army beaten and chased, or chasing the beaten one: Enter skips to the result, over his map and the film alike)
	if (Key == EKeys::Enter && HisLeave(S))
	{
		if (!Event.IsRepeat())
		{
			Scene->GeneralDo(HisChase(S) ? TEXT("skipchase") : TEXT("endbattle"));
		}
		return FReply::Handled();
	}
	// (the battle's first shot filmed: a key ends it. SPACE, ENTER and ESC do no more, so that whoever skips a film by habit
	// neither stops the battle nor drops what is in hand; every other key does its own work besides. A key still held from
	// before, and one that only changes others, is no wish of his)
	if (ShotHasView(S))
	{
		if (Event.IsRepeat() || Key.IsModifierKey())
		{
			return FReply::Handled();
		}
		Scene->GeneralDo(TEXT("takeview"));
		if (Key == EKeys::SpaceBar || Key == EKeys::Enter || Key == EKeys::Escape)
		{
			return FReply::Handled();
		}
	}
	if (S->General.bOn && !S->bCard)
	{
		const bool bSetup = S->General.Clipboard.Deploying();
		// His keys. In the setup step any pace begins the battle (the clock waits there).
		auto Pace = [&](double Speed)
		{
			if (bSetup)
			{
				Scene->GeneralDo(TEXT("begin"));
			}
			Do(FString::Printf(TEXT("speed:%g"), Speed));
		};
		uint32 Bit = Key == EKeys::A || Key == EKeys::Left ? 1u : Key == EKeys::D || Key == EKeys::Right ? 2u : Key == EKeys::W || Key == EKeys::Up ? 4u
			: Key == EKeys::S || Key == EKeys::Down ? 8u : Key == EKeys::Q ? 16u : Key == EKeys::E ? 32u : 0u;
		// (Shift with W or S, or the up and down arrows: his view tilted further down or back, not moved)
		if (Event.IsShiftDown() && (Bit == 4u || Bit == 8u))
		{
			Bit <<= 4;
		}
		if (S->General.bAllBackAsk && (Key == EKeys::Escape || (AllBackAsking(S) && Key == EKeys::N)))
		{
			// (ALL FALL BACK's question up: N or Esc keeps fighting)
			Scene->GeneralDo(TEXT("allback:no"));
			return FReply::Handled();
		}
		if (AllBackAsking(S) && !AfterAsking(S) && Key == EKeys::Y && !Event.IsRepeat())
		{
			Scene->GeneralDo(TEXT("allback:yes"));
			return FReply::Handled();
		}
		if (AllBackAsking(S) && Bit == 0u && Key != EKeys::SpaceBar && Key != EKeys::O)
		{
			// (the question up: no order key reaches the field; the view's keys and the pause still work)
			return FReply::Handled();
		}
		// (with the groups on the numbers the pace is on the minus and plus keys, the numeric pad's too: a step slower
		// or faster through x1, x2 and x4, as the pace's own buttons)
		const int32 PaceStep = !FLandLive::RuleNow(TEXT("groups")) ? 0 : Key == EKeys::Hyphen || Key == EKeys::Subtract ? -1 : Key == EKeys::Equals || Key == EKeys::Add ? 1 : 0;
		auto PaceBy = [&](int32 Step) { return PaceStepped(S->SpeedNow, Step); };
		// (N, release 2 `nextmoment`: to what is happening, or on to the next thing that does; over the film the quiet is
		// passed over and its own camera goes on)
		if (Key == EKeys::N && Scene->MomentsShown())
		{
			if (!Event.IsRepeat())
			{
				Scene->GeneralDo(TEXT("moment"));
			}
			return FReply::Handled();
		}
		// (Y, release 2 `opening`: yes to the order his chief of staff points out; with none up it is nobody's key)
		if (Key == EKeys::Y && Scene->OpeningsShown())
		{
			if (!Event.IsRepeat())
			{
				Scene->GeneralDo(TEXT("opening"));
			}
			return FReply::Handled();
		}
		if (S->General.bFilm)
		{
			if (Key == EKeys::Escape || Key == EKeys::C) { Scene->GeneralDo(TEXT("map")); return FReply::Handled(); }
			// (SCREEN-5: the film over his own battle keeps his map's paces, 1, 2 and 3 for x1, x2 and x4, as the strip
			// offers them; 4 stays x4. It does not begin a battle still in its setup step: his map does that)
			if (const double FilmPace = Key == EKeys::One ? 1.0 : Key == EKeys::Two ? 2.0 : Key == EKeys::Three ? 4.0 : 0.0; FilmPace > 0.0)
			{
				Do(FString::Printf(TEXT("speed:%g"), FilmPace));
				return FReply::Handled();
			}
			if (PaceStep != 0)
			{
				if (!bSetup && !Event.IsRepeat())
				{
					Do(FString::Printf(TEXT("speed:%g"), PaceBy(PaceStep)));
				}
				return FReply::Handled();
			}
		}
		else if (Bit != 0u)
		{
			// (his view's keys, held: the scene moves the view while they are down. W or S walks, or with Shift
			// tilts, never both at once: the key repeats, so Shift pressed or let go while it is held switches which)
			if (Bit == 4u || Bit == 64u || Bit == 8u || Bit == 128u)
			{
				const uint32 Pair = Bit == 4u || Bit == 64u ? (4u | 64u) : (8u | 128u);
				ViewKeys &= ~Pair;
			}
			ViewKeys |= Bit;
			HandViewKeys();
			return FReply::Handled();
		}
		else if (const int32 ViewKey = Key == EKeys::F1 ? 0 : Key == EKeys::F2 ? 1 : Key == EKeys::F3 ? 2 : Key == EKeys::F4 ? 3
			: !Event.IsAltDown() ? -1 : Key == EKeys::One ? 0 : Key == EKeys::Two ? 1 : Key == EKeys::Three ? 2 : Key == EKeys::Four ? 3 : -1; ViewKey >= 0)
		{
			// (his kept views: F1 to F4, or Option with 1 to 4 where the Mac keeps the F keys for itself, fly to one;
			// with Shift the view is kept under that number, LandGeneralEye's KeepView)
			if (!Event.IsRepeat())
			{
				Scene->GeneralDo(FString::Printf(TEXT("%s:%d"), Event.IsShiftDown() ? TEXT("keepview") : TEXT("view"), ViewKey));
			}
			return FReply::Handled();
		}
		else if (const int32 GroupKey = !FLandLive::RuleNow(TEXT("groups")) ? 0 : Key == EKeys::One ? 1 : Key == EKeys::Two ? 2 : Key == EKeys::Three ? 3
			: Key == EKeys::Four ? 4 : Key == EKeys::Five ? 5 : Key == EKeys::Six ? 6 : Key == EKeys::Seven ? 7 : Key == EKeys::Eight ? 8 : Key == EKeys::Nine ? 9 : 0; GroupKey > 0)
		{
			// (groups on the number keys, release 2; Brian, 26 November 2026: Cmd on a Mac, Ctrl elsewhere, with a number
			// ties those in hand to it; the number alone takes its units in hand, with Shift adds them to those in hand,
			// and pressed twice quickly glides the view to them. Unreal hands a Mac's Cmd over as Control and its Ctrl
			// as Command, so either is taken. In the setup step and in the fight alike.)
			if (!Event.IsRepeat())
			{
				Scene->GeneralDo(FString::Printf(TEXT("%s:%d"), Event.IsControlDown() || Event.IsCommandDown() ? TEXT("tie") : Event.IsShiftDown() ? TEXT("addgroup") : TEXT("group"), GroupKey));
			}
			return FReply::Handled();
		}
		// (his whole line at one press, as 0 takes all his fighters in the air: in a battle of 68 units that was 68 clicks)
		else if (Key == EKeys::Zero && !Event.IsRepeat() && FLandLive::RuleNow(TEXT("groups"))) { Scene->GeneralDo(TEXT("all")); }
		else if (PaceStep != 0)
		{
			// (not while he places his army: the clock waits there, and SPACE or ENTER begins the battle)
			if (!bSetup && !Event.IsRepeat())
			{
				Pace(PaceBy(PaceStep));
			}
			return FReply::Handled();
		}
		else if (Key == EKeys::SpaceBar)
		{
			if (bSetup)
			{
				Pace(1.0);
			}
			else if (S->SpeedNow > 0.0)
			{
				SpeedBefore = S->SpeedNow;
				Scene->SetSpeed(0.0);
			}
			else
			{
				Scene->SetSpeed(SpeedBefore > 0.0 ? SpeedBefore : 1.0);
			}
			return FReply::Handled();
		}
		else if (Key == EKeys::One) { Pace(1.0); return FReply::Handled(); }
		else if (Key == EKeys::Two) { Pace(2.0); return FReply::Handled(); }
		else if (Key == EKeys::Three) { Pace(4.0); return FReply::Handled(); }
		// (SCREEN-6: no hold or fall back in the setup step, as for every other order key: the bar has neither there)
		else if (Key == EKeys::H && !bSetup) { Scene->GeneralDo(TEXT("hold")); return FReply::Handled(); }
		else if (Key == EKeys::R && !bSetup) { Scene->GeneralDo(TEXT("fallback")); return FReply::Handled(); }
		else if (Key == EKeys::L && !bSetup) { Scene->GeneralDo(TEXT("allback")); return FReply::Handled(); }
		else if (const TCHAR* BarOrder = Key == EKeys::G ? TEXT("general:double") : Key == EKeys::F ? TEXT("general:fire") : Key == EKeys::X ? TEXT("general:gap")
			: Key == EKeys::K ? TEXT("general:smoke") : Key == EKeys::T ? TEXT("general:wait") : Key == EKeys::B ? TEXT("general:staff") : nullptr; BarOrder && !bSetup)
		{
			// (the orders bar's keys: each presses its button where the bar shows it, and does nothing where it does not)
			PressDrawn(BarOrder);
			return FReply::Handled();
		}
		else if (Key == EKeys::Tab) { Scene->GeneralDo(Event.IsShiftDown() ? TEXT("back") : TEXT("next")); return FReply::Handled(); }
		else if (Key == EKeys::Escape) { Scene->GeneralDo(TEXT("clear")); return FReply::Handled(); }
		else if (Key == EKeys::C) { Scene->GeneralDo(TEXT("film")); return FReply::Handled(); }
		else if (Key == EKeys::O) { Scene->GeneralDo(TEXT("topview")); return FReply::Handled(); }
		// (the free view, release 2: I the hill view, J the lock-on on the unit in hand, or off; one press each, a key
		// held does not press again; with the row off the keys are nobody's)
		else if ((Key == EKeys::I || Key == EKeys::J) && S->bFreeView)
		{
			if (!Event.IsRepeat())
			{
				Scene->GeneralDo(Key == EKeys::I ? TEXT("hillview") : TEXT("lockon"));
			}
			return FReply::Handled();
		}
		// (M folds the map of the field away and brings it back, release 2; with its row off the key is nobody's)
		else if (Key == EKeys::M && FLandLive::RuleNow(TEXT("fieldmap")))
		{
			if (!Event.IsRepeat())
			{
				Do(TEXT("map:fold"));
			}
			return FReply::Handled();
		}
		else if (Key == EKeys::V && !bSetup) { Scene->GeneralDo(TEXT("ride")); return FReply::Handled(); }
		else if (Key == EKeys::Enter && bSetup) { Scene->GeneralDo(TEXT("begin")); return FReply::Handled(); }
		// (U, "draw up", while he places his army: each press draws them up in the next of the four, Line first; release 2.
		// The scene does nothing with the row off, or once the battle has begun.)
		else if (Key == EKeys::U && bSetup) { Scene->GeneralDo(TEXT("drawup")); return FReply::Handled(); }
		else
		{
			return FReply::Unhandled();
		}
	}
	if (Key == EKeys::SpaceBar)
	{
		if (S->SpeedNow > 0.0)
		{
			SpeedBefore = S->SpeedNow;
			Scene->SetSpeed(0.0);
		}
		else
		{
			Scene->SetSpeed(SpeedBefore > 0.0 ? SpeedBefore : 1.0);
		}
	}
	else if (Key == EKeys::C) { Do(TEXT("cut")); }
	else if (Key == EKeys::H) { Do(TEXT("hold")); }
	else if (Key == EKeys::One) { Do(TEXT("speed:0.5")); }
	else if (Key == EKeys::Two) { Do(TEXT("speed:1")); }
	else if (Key == EKeys::Three) { Do(TEXT("speed:2")); }
	else if (Key == EKeys::Four) { Do(TEXT("speed:4")); }
	else
	{
		return FReply::Unhandled();
	}
	return FReply::Handled();
}
