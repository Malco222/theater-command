#include "Battle/AirBattleScreen.h"

#include "Battle/AirBattle.h"
#include "Battle/AirBattleState.h"
#include "Battle/AirHand.h"
#include "Battle/AirHudWords.h"
#include "Battle/AirShipStay.h"
#include "Battle/AirWings.h"
#include "Battle/LandLive.h"
#include "Battle/ScreenRestRule.h"
#include "Brushes/SlateColorBrush.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace
{
	// The frame's colours (the UI director's: brass, cream, muted, paper, alarm; the desk's leather and ink).
	const FLinearColor Brass = FLinearColor(FColor::FromHex(TEXT("B08D57")));
	const FLinearColor BrightBrass = FLinearColor(FColor::FromHex(TEXT("E0B872")));
	const FLinearColor Cream = FLinearColor(FColor::FromHex(TEXT("EDE6D6")));
	const FLinearColor Muted = FLinearColor(FColor::FromHex(TEXT("A89F8D")));
	const FLinearColor Paper = FLinearColor(FColor::FromHex(TEXT("CDBE9B")));
	const FLinearColor Alarm = FLinearColor(FColor::FromHex(TEXT("E08A6A")));
	const FLinearColor Amber = FLinearColor(FColor::FromHex(TEXT("E0A13C"))); // (the campaign frame's amber)
	const FLinearColor Plate = FLinearColor(0.02f, 0.015f, 0.01f, 0.8f);      // the dark plate under words on the sky (0.6 left amber at 2:1 over a bright cloud)
	const FLinearColor DeskInk = FLinearColor(FColor::FromHex(TEXT("2B2118")));
	const FLinearColor InkSoft = FLinearColor(FColor::FromHex(TEXT("5B4A38")));
	const FLinearColor InkRed = FLinearColor(FColor::FromHex(TEXT("8E2C20")));
	const FLinearColor Leather = FLinearColor(FColor::FromHex(TEXT("2A1C12")));
	const FLinearColor Track = FLinearColor(FColor::FromHex(TEXT("5D4C37")));
	// The tug-of-war bar's two colours, held all battle and never swapped, neither ever red (the UI director, 21 November
	// 14:47Z, "as in the picture"): his the brass gold, the enemy's slate.
	const FLinearColor BarGold = FLinearColor(FColor::FromHex(TEXT("C9A24A")));
	const FLinearColor BarSlate = FLinearColor(FColor::FromHex(TEXT("6F7B88")));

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
				// (the signs the typewriter has no key for, × and ½ among them, from the engine's own face)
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

	FSlateFontInfo SmallCaps()
	{
		return Typed(9.0f, true, 40);
	}

	FString Wide(const std::string& Text)
	{
		return FString(UTF8_TO_TCHAR(Text.c_str()));
	}

	// ---- The plainer screen (release 2, the row "flyClearHud"). ----
	const FLinearColor Ahead = FLinearColor(FColor::FromHex(TEXT("A9C08A"))); // (his side ahead: a quiet green, the land map's leaf)
	constexpr double FootIn = 18.0, FootUnder = 10.0, CardH = 46.0, OrderH = 28.0, ColumnW = 208.0, MapH = 104.0;

	/** An ink with so much of it left (at 1 the same ink). */
	FLinearColor WithLeft(FLinearColor Ink, float Left)
	{
		Ink.A *= Left;
		return Ink;
	}

	/**
	 * The pens of the plainer screen's own parts. The engine is never handed a box with no area, words with no letter or
	 * a line with no length by them (it stops the game: "RenderBatch.NumIndices > 0").
	 */
	struct FAirPens
	{
		const FGeometry& Geometry;
		FSlateWindowElementList& Out;
		int32 Base;
		/** What is left of every ink, 0 to 1 (his screen on its way aside, the row stepback). */
		float Left;
		float Scale;
		TSharedRef<FSlateFontMeasure> Measure;

		FAirPens(const FGeometry& InGeometry, FSlateWindowElementList& InOut, int32 InBase, float InLeft = 1.0f)
			: Geometry(InGeometry), Out(InOut), Base(InBase), Left(InLeft), Scale(FMath::Max(InGeometry.GetAccumulatedLayoutTransform().GetScale(), 0.01f)),
			Measure(FSlateApplication::Get().GetRenderer()->GetFontMeasureService())
		{
		}
		double WideOf(const FString& Words, const FSlateFontInfo& Face) const
		{
			return static_cast<double>(Measure->Measure(Words, Face, Scale).X) / Scale;
		}
		void Fill(double X, double Y, double Wd, double Ht, const FLinearColor& Ink, int32 Layer) const
		{
			static const FSlateColorBrush Whole(FLinearColor::White);
			if (Wd > 0.05 && Ht > 0.05 && Ink.A * Left > 0.004f)
			{
				FSlateDrawElement::MakeBox(Out, Base + Layer, Geometry.ToPaintGeometry(FVector2D(Wd, Ht), FSlateLayoutTransform(FVector2D(X, Y))), &Whole, ESlateDrawEffect::None, WithLeft(Ink, Left));
			}
		}
		/** A box with an edge a unit wide round its inside. */
		void Edged(double X, double Y, double Wd, double Ht, const FLinearColor& Edge, const FLinearColor& Ground, int32 Layer) const
		{
			Fill(X, Y, Wd, Ht, Edge, Layer);
			Fill(X + 1.0, Y + 1.0, Wd - 2.0, Ht - 2.0, Ground, Layer + 1);
		}
		void Write(const FString& Words, double X, double Y, const FSlateFontInfo& Face, const FLinearColor& Ink, int32 Layer) const
		{
			if (!Words.TrimStartAndEnd().IsEmpty() && Ink.A * Left > 0.004f)
			{
				FSlateDrawElement::MakeText(Out, Base + Layer, Geometry.ToPaintGeometry(FVector2D(1400.0, 60.0), FSlateLayoutTransform(FVector2D(X, Y))), Words, Face, ESlateDrawEffect::None, WithLeft(Ink, Left));
			}
		}
		void Line(const TArray<FVector2D>& Points, const FLinearColor& Ink, float Thick, int32 Layer) const
		{
			double Long = 0.0;
			for (int32 K = 1; K < Points.Num(); ++K)
			{
				Long += FVector2D::Distance(Points[K - 1], Points[K]);
			}
			if (Long > 0.5 && Left > 0.004f)
			{
				FSlateDrawElement::MakeLines(Out, Base + Layer, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, WithLeft(Ink, Left), true, Thick);
			}
		}
		/** Words broken at spaces to a width. */
		TArray<FString> Broken(const FString& Text, const FSlateFontInfo& Face, double Room) const
		{
			TArray<FString> Pieces, Lines;
			Text.ParseIntoArray(Pieces, TEXT(" "), true);
			FString Now;
			for (const FString& Piece : Pieces)
			{
				const FString Tried = Now.IsEmpty() ? Piece : Now + TEXT(" ") + Piece;
				if (!Now.IsEmpty() && WideOf(Tried, Face) > Room)
				{
					Lines.Add(Now);
					Now = Piece;
				}
				else
				{
					Now = Tried;
				}
			}
			if (!Now.IsEmpty())
			{
				Lines.Add(Now);
			}
			return Lines;
		}
		/** Words cut short with three points where they are wider than their room. */
		FString Cut(const FString& Words, const FSlateFontInfo& Face, double Room) const
		{
			if (WideOf(Words, Face) <= Room)
			{
				return Words;
			}
			FString Short = Words;
			while (Short.Len() > 1 && WideOf(Short + TEXT("..."), Face) > Room)
			{
				Short.LeftChopInline(1);
			}
			return Short.TrimEnd() + TEXT("...");
		}
		static FSlateFontInfo KeyFace() { return Typed(9.0f, true); }
		/** A button's width with its key's cap at its right (no key: none). */
		double CapWidth(const FString& Label, const FString& Key, const FSlateFontInfo& Face) const
		{
			return WideOf(Label, Face) + 18.0 + (Key.IsEmpty() ? 0.0 : WideOf(Key, KeyFace()) + 9.0 + 7.0);
		}
		/** A button as the land battle's: brass-edged, lit where it is the choice in force, its key in a cap at its right.
		 * Wd over 0: as wide as that, the cap at its right end. Returns its width. */
		double CapButton(const FString& Label, const FString& Key, double X, double Y, double Ht, const FSlateFontInfo& Face, bool bLit, int32 Layer, double Wd = 0.0) const
		{
			const double Own = Wd > 0.0 ? Wd : CapWidth(Label, Key, Face);
			const FLinearColor Ink = bLit ? DeskInk : Cream, Ground = bLit ? Brass : Leather;
			Edged(X, Y, Own, Ht, Brass, Ground, Layer);
			const double WordsY = Y + (Ht - 16.0) * 0.5;
			Write(Label, X + 9.0, WordsY, Face, Ink, Layer + 2);
			if (!Key.IsEmpty())
			{
				const double CapW = WideOf(Key, KeyFace()) + 9.0, CapX = X + Own - 7.0 - CapW, CapY = Y + (Ht - 16.0) * 0.5;
				Edged(CapX, CapY, CapW, 16.0, Ink * FLinearColor(1.0f, 1.0f, 1.0f, 0.7f), Ground, Layer + 2);
				Write(Key, CapX + 4.5, CapY, KeyFace(), Ink, Layer + 4);
			}
			return Own;
		}
		/** An aircraft from above in a few strokes, nose up: a fighter, or a bomber with four engines on a longer wing. */
		void Aircraft(bool bFighter, double X, double Y, double Box, const FLinearColor& Ink, int32 Layer) const
		{
			const double K = Box / 24.0;
			const float Stroke = static_cast<float>(FMath::Max(1.2, 1.7 * K));
			auto P = [&](double Px, double Py) { return FVector2D(X + Px * K, Y + Py * K); };
			if (bFighter)
			{
				Line({ P(12, 3), P(12, 21) }, Ink, Stroke * 1.3f, Layer);
				Line({ P(4, 11), P(20, 11) }, Ink, Stroke * 1.3f, Layer);
				Line({ P(8.5, 20), P(15.5, 20) }, Ink, Stroke, Layer);
				return;
			}
			Line({ P(12, 2), P(12, 22) }, Ink, Stroke * 1.4f, Layer);
			Line({ P(1, 11.5), P(12, 9), P(23, 11.5) }, Ink, Stroke * 1.3f, Layer);
			Line({ P(7.5, 21), P(16.5, 21) }, Ink, Stroke, Layer);
			for (const double At : { 4.5, 8.2, 15.8, 19.5 })
			{
				Line({ P(At, 7.6), P(At, 11.0) }, Ink, Stroke, Layer);
			}
		}
	};

	/** His squadrons in the order of their numbers: those gone keep theirs, so that a number never moves to another. */
	TArray<const AirDesk::Tag*> OwnSquadrons(const FAirBattleState& S)
	{
		TArray<const AirDesk::Tag*> Out;
		for (const AirDesk::Tag& T : S.Words.Tags)
		{
			if (T.bMine)
			{
				Out.Add(&T);
			}
		}
		return Out;
	}

	const AirShow::Group* GroupOf(const FAirBattleState& S, int Id)
	{
		const auto Found = S.Show.Groups().find(Id);
		return Found == S.Show.Groups().end() ? nullptr : &Found->second;
	}

	/** The formation a squadron's mark on the map of the sky stands for: none where it is gone, or has not come up yet. */
	const AirShow::Group* OnMap(const FAirBattleState& S, const AirDesk::Tag& T)
	{
		const AirShow::Group* G = GroupOf(S, T.Id);
		return T.bGone || !G || G->Figures <= 0 || G->Job == "wait" ? nullptr : G;
	}

	bool InHand(const FAirBattleState& S, int Id)
	{
		return std::find(S.Hand.begin(), S.Hand.end(), Id) != S.Hand.end();
	}

	/** How much of a squadron still flies, 0 to 1. */
	double LeftOf(const AirShow::Group* G)
	{
		return G && G->Figures0 > 0 ? FMath::Clamp(static_cast<double>(G->Figures) / G->Figures0, 0.0, 1.0) : 1.0;
	}

	/** (Release 2, the row flyNight) The bomber squadron in hand on a night raid he flies himself, whose orders the bars show;
	 * null in any other battle. */
	const AirShow::Group* NightGroupOf(const FAirBattleState& S)
	{
		if (!S.Desk.ByNight())
		{
			return nullptr;
		}
		for (const int Id : S.Hand)
		{
			const AirShow::Group* G = GroupOf(S, Id);
			if (G && !G->bFighter && G->Side == S.Desk.MySideIndex() && G->Dark.bTold)
			{
				return G;
			}
		}
		return nullptr;
	}

	/** (The same) Every bomber squadron in hand has bombed, or turned back: the flares are no longer a choice. */
	bool NightBombed(const FAirBattleState& S)
	{
		for (const int Id : S.Hand)
		{
			const AirShow::Group* G = GroupOf(S, Id);
			if (G && !G->bFighter && G->Job != "home" && !AirMoments::BombsGone(S.Show.Planes(), Id))
			{
				return false;
			}
		}
		return true;
	}

	/** What a squadron is doing, in a word or two for its card; bWarn: a word he should act on. */
	FString DoingOf(const AirDesk::Tag& T, const AirShow::Group* G, bool bBombsGone, bool& bWarn)
	{
		bWarn = false;
		if (!T.Doing.empty())
		{
			bWarn = T.Doing == "wavering";
			return Wide(T.Doing).ToUpper();
		}
		if (!G)
		{
			return T.bGone ? FString(TEXT("GONE")) : FString();
		}
		if (G->Job == "home" || G->Doing == AirShow::Act::Rout)
		{
			return TEXT("HEADING HOME");
		}
		if (G->bFighter && G->Ammo < 0.25)
		{
			bWarn = true;
			return TEXT("AMMO LOW");
		}
		if (G->Dark.bTold)
		{
			// (release 2, a night raid he flies himself)
			if (G->Dark.Screw > 0.0)
			{
				return TEXT("CORKSCREWING");
			}
			if (G->Dark.Lit >= 0)
			{
				bWarn = true;
				return TEXT("IN THE SEARCHLIGHTS");
			}
			if (G->Dark.Round >= 0.0)
			{
				return TEXT("CIRCLING FOR THE GREEN");
			}
		}
		if (G->Doing == AirShow::Act::Fight)
		{
			return TEXT("FIGHTING");
		}
		if (G->Job == "wait")
		{
			return TEXT("ON THE GROUND");
		}
		if (!G->bFighter)
		{
			return bBombsGone ? TEXT("HEADING HOME") : G->Run > 0.0 ? TEXT("ON THE BOMB RUN") : TEXT("FLYING IN");
		}
		if (G->Job == "escort")
		{
			return G->Role == "close" ? TEXT("BESIDE THE BOMBERS") : G->Role == "top" ? TEXT("ABOVE THE BOMBERS") : TEXT("AHEAD OF THE BOMBERS");
		}
		return G->Job == "hunt" || G->Job == "intercept" ? TEXT("HUNTING") : G->Job == "strafe" ? TEXT("STRAFING") : TEXT("PATROLLING");
	}

	/** A squadron's name for a card or a plate: capitals, made shorter where it does not fit so that what tells it from its
	 * neighbors stays (AirHudWords::ShorterNames). */
	FString CardName(const FAirPens& Pen, const std::string& Of, double Room, FSlateFontInfo& Face)
	{
		const FSlateFontInfo Full = Face;
		FString Name = Wide(Of).ToUpper();
		if (Pen.WideOf(Name, Face) <= Room)
		{
			return Name;
		}
		Face = Typed(8.0f, true);
		if (Pen.WideOf(Name, Face) <= Room)
		{
			return Name;
		}
		for (const AirHudWords::ShortName& Short : AirHudWords::ShorterNames(Of))
		{
			Name = Wide(Short.Text).ToUpper();
			if (Short.bCode && Pen.WideOf(Name, Full) <= Room)
			{
				Face = Full;
				return Name;
			}
			if (Pen.WideOf(Name, Face) <= Room)
			{
				return Name;
			}
		}
		return Pen.Cut(Name, Face, Room);
	}

	/** His cards (release 2, the row flyWingCards: Battle/AirWings): his squadrons in the order of their numbers, each as its
	 * card says it, and the cards they stand on. With the row off, or few squadrons, a card is a squadron. */
	struct FWings
	{
		TArray<const AirDesk::Tag*> Tags;
		std::vector<AirWings::Squadron> His;
		std::vector<AirWings::Wing> Cards;
		int32 Num() const { return static_cast<int32>(Cards.size()); }
		const AirWings::Wing& At(int32 K) const { return Cards[static_cast<size_t>(K)]; }
		/** The squadrons of card K still in the battle (none: no such card). */
		std::vector<int> Up(int32 K) const { return K >= 0 && K < Num() ? AirWings::Flying(His, At(K)) : std::vector<int>(); }
		/** The card a squadron stands on, from 0 (-1: none). */
		int32 CardOf(const AirDesk::Tag* Tag) const
		{
			const int32 Place = Tags.IndexOfByKey(Tag);
			for (int32 K = 0; K < Num() && Place >= 0; ++K)
			{
				if (std::find(At(K).Of.begin(), At(K).Of.end(), Place) != At(K).Of.end())
				{
					return K;
				}
			}
			return -1;
		}
	};
	FWings WingsOf(const FAirBattleState& S, bool bShare)
	{
		FWings Out;
		Out.Tags = OwnSquadrons(S);
		for (const AirDesk::Tag* T : Out.Tags)
		{
			AirWings::Squadron One;
			One.Id = T->Id;
			One.Name = T->Name;
			One.bFighter = T->bFighter;
			One.bGone = T->bGone;
			One.Aircraft = FCString::Atoi(*Wide(T->Count));
			One.Doing = std::string(TCHAR_TO_UTF8(*DoingOf(*T, GroupOf(S, T->Id), !T->bFighter && AirMoments::BombsGone(S.Show.Planes(), T->Id), One.bWarn)));
			Out.His.push_back(One);
		}
		Out.Cards = AirWings::Cards(Out.His, bShare);
		return Out;
	}

	/** All of these in his hand (and at least one). */
	bool AllInHand(const FAirBattleState& S, const std::vector<int>& Ids)
	{
		return !Ids.empty() && std::all_of(Ids.begin(), Ids.end(), [&S](int Id) { return InHand(S, Id); });
	}

	/** The keys that move the view while they are held, a bit each: left, right, nearer, farther. */
	uint32 ViewBit(const FKey& Key)
	{
		return Key == EKeys::A || Key == EKeys::Q || Key == EKeys::Left ? 1u : Key == EKeys::D || Key == EKeys::E || Key == EKeys::Right ? 2u
			: Key == EKeys::W || Key == EKeys::Up ? 4u : Key == EKeys::S || Key == EKeys::Down ? 8u : 0u;
	}
}

void SAirBattleScreen::Construct(const FArguments& Args)
{
	Battle = Args._Battle;
	bClear = AAirBattle::ClearHudOn();
	bSkyZoom = bClear && FLandLive::RuleNow(TEXT("flySkyZoom"));
	bAllFighters = AAirBattle::AllFightersOn();
	bWingCards = AAirBattle::WingCardsOn();
	bNextMoment = AAirBattle::NextMomentOn();
	bStepBack = bClear && ScreenRest::RuleOn();
	SetVisibility(EVisibility::Visible);
}

FVector2D SAirBattleScreen::ToPixels(const FGeometry& Geometry, const FVector2D& Local) const
{
	const FAirBattleState* S = Battle.IsValid() ? Battle->GetState() : nullptr;
	const FVector2D Size = Geometry.GetLocalSize();
	if (!S || Size.X <= 0.0 || Size.Y <= 0.0)
	{
		return Local;
	}
	return FVector2D(Local.X * S->ViewportPixels.X / Size.X, Local.Y * S->ViewportPixels.Y / Size.Y);
}

FVector2D SAirBattleScreen::ToLocal(const FGeometry& Geometry, const FVector2D& Pixels) const
{
	const FAirBattleState* S = Battle.IsValid() ? Battle->GetState() : nullptr;
	const FVector2D Size = Geometry.GetLocalSize();
	if (!S || S->ViewportPixels.X <= 0.0 || S->ViewportPixels.Y <= 0.0)
	{
		return Pixels;
	}
	return FVector2D(Pixels.X * Size.X / S->ViewportPixels.X, Pixels.Y * Size.Y / S->ViewportPixels.Y);
}

const SAirBattleScreen::FButton* SAirBattleScreen::ButtonAt(const FVector2D& Local) const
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

int32 SAirBattleScreen::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& Style, bool bParentEnabled) const
{
	Buttons.Reset();
	FirstWordAt = FSlateRect(0.0f, 0.0f, 0.0f, 0.0f);
	const FAirBattleState* State = Battle.IsValid() ? Battle->GetState() : nullptr;
	if (!State)
	{
		return LayerId;
	}
	const FAirBattleState& S = *State;
	const AirDesk::Words& W = S.Words;
	static const FSlateColorBrush Solid(FLinearColor::White);
	const FVector2D Size = Geometry.GetLocalSize();
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	// (measured at the scale the words are drawn at, as the engine's own text blocks measure: each letter's advance is
	// whole pixels at that scale, some 5 per cent wider at 1600 by 900 than at the scale of 1)
	const float TextScale = FMath::Max(Geometry.GetAccumulatedLayoutTransform().GetScale(), 0.01f);
	auto WideOf = [&Measure, TextScale](const FString& Words, const FSlateFontInfo& Face) { return static_cast<double>(Measure->Measure(Words, Face, TextScale).X) / TextScale; };
	// (what is left of the inks: all of them, but where his screen steps aside while he only watches, the row stepback)
	float Shade = 1.0f;
	auto Fill = [&](double X, double Y, double Wd, double Ht, const FLinearColor& Ink, int32 Layer)
	{
		if (Shade > 0.0f)
		{
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + Layer, Geometry.ToPaintGeometry(FVector2D(Wd, Ht), FSlateLayoutTransform(FVector2D(X, Y))), &Solid, ESlateDrawEffect::None, WithLeft(Ink, Shade));
		}
	};
	auto Write = [&](const FString& Words, double X, double Y, const FSlateFontInfo& Face, const FLinearColor& Ink, int32 Layer)
	{
		if (Shade > 0.0f)
		{
			FSlateDrawElement::MakeText(OutDrawElements, LayerId + Layer, Geometry.ToPaintGeometry(FVector2D(1400.0, 60.0), FSlateLayoutTransform(FVector2D(X, Y))), Words, Face, ESlateDrawEffect::None, WithLeft(Ink, Shade));
		}
	};
	auto Centred = [&](const FString& Words, double Middle, double Y, const FSlateFontInfo& Face, const FLinearColor& Ink, int32 Layer)
	{
		Write(Words, Middle - WideOf(Words, Face) * 0.5, Y, Face, Ink, Layer);
	};
	auto Line = [&](const TArray<FVector2D>& Points, const FLinearColor& Ink, float Thick, int32 Layer)
	{
		if (Shade > 0.0f)
		{
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId + Layer, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, WithLeft(Ink, Shade), true, Thick);
		}
	};
	// Words broken at spaces to fit a width (a single word longer than the width stands on its own line).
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
	// A line of words on the sky, on a dark plate so that it reads over any cloud; returns how far right it reaches.
	auto OnPlate = [&](const FString& Words, double X, double Y, const FSlateFontInfo& Face, const FLinearColor& Ink, double High, int32 Layer) -> double
	{
		const double Wd = WideOf(Words, Face) + 12.0;
		Fill(X - 6.0, Y - 2.0, Wd, High, Plate, Layer);
		Write(Words, X, Y, Face, Ink, Layer + 1);
		return X - 6.0 + Wd;
	};
	// A button of the strip: a brass-edged plate, lit where it is the choice in force; dimmed where it cannot be given.
	auto Button = [&](const FString& Label, const FString& Action, double X, double Y, bool bLit, bool bLive, int32 Layer) -> double
	{
		const FSlateFontInfo Face = Typed(10.0f, true, 30);
		const double Wd = WideOf(Label, Face) + 22.0, Ht = 26.0;
		Fill(X, Y, Wd, Ht, bLive ? Brass : Track, Layer);
		Fill(X + 1.0, Y + 1.0, Wd - 2.0, Ht - 2.0, bLit ? FLinearColor(Brass.R, Brass.G, Brass.B, 1.0f) : Leather, Layer + 1);
		Write(Label, X + 11.0, Y + 5.0, Face, bLit ? DeskInk : bLive ? Cream : Muted, Layer + 2);
		if (bLive)
		{
			Buttons.Add({ FSlateRect(static_cast<float>(X), static_cast<float>(Y), static_cast<float>(X + Wd), static_cast<float>(Y + Ht)), Action });
		}
		return X + Wd + 6.0;
	};

	// ---- (1.5.1) The opening held: all black with the raid's title while the scene just made is taken in behind it
	// (AAirBattle::WarmTick), then eased off over the flyover's first half second. ----
	const float CurtainA = static_cast<float>(FMath::Clamp(S.Curtain, 0.0, 1.0));
	auto Curtain = [&](int32 Layer)
	{
		Fill(0.0, 0.0, Size.X, Size.Y, FLinearColor(0.0f, 0.0f, 0.0f, CurtainA), Layer);
		Centred(Wide(W.AimTarget), Size.X * 0.5, Size.Y * 0.5 - 26.0, Serif(TEXT("Bold"), 20.0f), FLinearColor(Cream.R, Cream.G, Cream.B, Cream.A * CurtainA), Layer + 1);
		Centred(Wide(S.ClockTag), Size.X * 0.5, Size.Y * 0.5 + 12.0, Typed(13.0f, true, 30), FLinearColor(Muted.R, Muted.G, Muted.B, Muted.A * CurtainA), Layer + 1);
	};
	if (CurtainA >= 0.999f || (CurtainA > 0.0f && S.FlyBars <= 0.0))
	{
		Curtain(0);
		return LayerId + 2;
	}

	// ---- The flyover before the battle (Brian's, approved 19 November 2026): the picture in a film's frame, black above
	// and below, the raid's aim as its title and how to take command; nothing else until the frame has drawn back. ----
	if (S.FlyBars > 0.0)
	{
		const double Band = FMath::RoundToDouble(Size.Y * 0.11 * FMath::Clamp(S.FlyBars, 0.0, 1.0));
		Fill(0.0, 0.0, Size.X, Band, FLinearColor::Black, 0);
		Fill(0.0, Size.Y - Band, Size.X, Band, FLinearColor::Black, 0);
		if (S.FlyBars >= 0.999)
		{
			Centred(Wide(W.AimTarget), Size.X * 0.5, Size.Y - Band + Band * 0.18, Serif(TEXT("Bold"), 20.0f), Cream, 1);
			// (the art director on build 1750: the line under the title 1.3 times its first size, its capitals some 21
			// pixels at the Mac's 1786; like every word on this screen it grows with the window)
			Centred(Wide(S.ClockTag), Size.X * 0.5, Size.Y - Band + Band * 0.58, Typed(13.0f, true, 30), Muted, 1);
			PaintFirstWord(Geometry, OutDrawElements, LayerId, S, Size.Y - Band);
		}
		if (S.bStraightIn && S.Cut.Cover() > 0.0)
		{
			// (the row "flyStraightIn": the film's last quarter second, going dark; ended in its first half second, never
			// lighter than the opening's own black still is)
			Fill(0.0, 0.0, Size.X, Size.Y, FLinearColor(0.0f, 0.0f, 0.0f, FMath::Max(CurtainA, static_cast<float>(FMath::Clamp(S.Cut.Cover(), 0.0, 1.0)))), 2);
			return LayerId + 3;
		}
		if (CurtainA > 0.0f)
		{
			Curtain(2);
			return LayerId + 4;
		}
		return LayerId + 2;
	}

	// ---- (release 2, the row "flyTimeCut"; Brian, 22 December 2026: "the bombers are still flying to fast past the
	// clouds") The clock's own fast run behind a black, as a film cuts: the raid's title and the minutes that pass
	// (AirDesk::TimeCut, AAirBattle::Tick). Whole, nothing else is drawn; coming down or lifting, it lies over the
	// picture and under the screen's own furniture. ----
	const float CutA = S.bTimeCut ? static_cast<float>(FMath::Clamp(S.Cut.Cover(), 0.0, 1.0)) : 0.0f;
	if (CutA > 0.0f)
	{
		Fill(0.0, 0.0, Size.X, Size.Y, FLinearColor(0.0f, 0.0f, 0.0f, CutA), 0);
		if (!S.Cut.Straight()) // (the row "flyStraightIn": no title, no words, no count)
		{
			Centred(Wide(W.AimTarget), Size.X * 0.5, Size.Y * 0.5 - 26.0, Serif(TEXT("Bold"), 20.0f), FLinearColor(Cream.R, Cream.G, Cream.B, Cream.A * CutA), 1);
			Centred(Wide(S.Cut.Says()), Size.X * 0.5, Size.Y * 0.5 + 12.0, Typed(13.0f, true, 30), FLinearColor(Muted.R, Muted.G, Muted.B, Muted.A * CutA), 1);
		}
		if (CutA >= 0.999f)
		{
			return LayerId + 2;
		}
	}

	// (he only watches, the row stepback: all that follows steps aside but what matters most now, with its key; the staff's
	// question and the result's card have all their ink again)
	Shade = Stays();
	if (Shade <= 0.0f && Rest.Telling() > 0.0)
	{
		// (the first time in a battle: how to have it back, where the cards stood)
		const FString Said = TEXT("MOVE THE MOUSE TO BRING YOUR SCREEN BACK");
		const FSlateFontInfo SaidFace = Typed(11.0f, true, 30);
		const double Wd = WideOf(Said, SaidFace), X = (Size.X - Wd) * 0.5, SaidY = Size.Y - 46.0;
		Shade = static_cast<float>(Rest.Telling());
		Fill(X - 14.0, SaidY - 5.0, Wd + 28.0, 28.0, Plate, 6);
		Write(Said, X, SaidY, SaidFace, Cream, 7);
		Shade = 0.0f;
	}

	// ---- The top bar (land's form, b384): the sides, the chance, the tug-of-war bar, the bars, the clock. ----
	const double BarH = 66.0;
	Fill(0.0, 0.0, Size.X, BarH, Leather, 0);
	Fill(0.0, BarH, Size.X, 1.0, Brass, 1);
	if (bClear)
	{
		PaintTop(Geometry, OutDrawElements, LayerId, S);
	}
	else
	{
		Write(Wide(W.MySide), 22.0, 9.0, Serif(TEXT("Bold"), 17.0f), Cream, 2);
		Write(TEXT("YOURS"), 22.0, 36.0, SmallCaps(), Brass, 2);
		Write(Wide(W.Chance), 22.0 + 96.0, 38.0, Typed(10.0f), Muted, 2);
		{
			const FString Theirs = Wide(W.TheirSide);
			const FSlateFontInfo Face = Serif(TEXT("Bold"), 17.0f);
			Write(Theirs, Size.X - 22.0 - WideOf(Theirs, Face), 9.0, Face, Paper, 2);
			const FString Clock = Wide(W.Clock);
			const FSlateFontInfo ClockFace = Typed(16.0f, true);
			Write(Clock, Size.X - 22.0 - WideOf(Clock, ClockFace), 36.0, ClockFace, Cream, 2);
		}
	}
	{
		// THE TUG-OF-WAR BAR (Brian, 21 November 05:55Z: "have each sides flag on either end of the bar and then have it be
		// like a tug of war in real time so you can see which side is winning"; the UI director's ruling, 14:47Z: "the
		// battle bar is the release 1 card's bar, moving"). His colour runs from his flag on the left, the enemy's from
		// theirs on the right, and they meet at the knot with the card's small gap, so the side that is winning holds
		// more of the bar. A pale mark at the middle; no ticks, no handle, no words. The flags are the card's own, 27 by
		// 18, 8 clear of the bar.
		const double Mid = Size.X * 0.5, BW = 380.0, BX = Mid - BW * 0.5, BY = bClear ? 9.0 : 12.0;
		const double Meet = BX + BW * FMath::Clamp(W.Knot, 0.02, 0.98), Gap = 3.0;
		Fill(BX, BY, FMath::Max(0.0, Meet - Gap * 0.5 - BX), 10.0, BarGold, 3);
		Fill(Meet + Gap * 0.5, BY, FMath::Max(0.0, BX + BW - Meet - Gap * 0.5), 10.0, BarSlate, 3);
		Fill(Mid - 1.0, BY - 3.0, 2.0, 16.0, Cream * FLinearColor(1.0f, 1.0f, 1.0f, 0.6f), 4);
		auto FlagOf = [this](const std::string& Nat) -> const FSlateBrush*
		{
			const FString Tag = Wide(Nat);
			if (Tag.IsEmpty() || !Battle.IsValid())
			{
				return nullptr;
			}
			if (const TSharedPtr<FSlateBrush>* Found = FlagBrushes.Find(Tag))
			{
				return Found->Get();
			}
			UTexture2D* Picture = Battle->FlagPicture(Tag);
			if (!Picture)
			{
				return nullptr; // (no table yet: asked again next frame)
			}
			TSharedPtr<FSlateBrush> Brush = MakeShared<FSlateBrush>();
			Brush->SetResourceObject(Picture);
			Brush->ImageSize = FVector2D(96.0f, 64.0f);
			Brush->DrawAs = ESlateBrushDrawType::Image;
			FlagBrushes.Add(Tag, Brush);
			return Brush.Get();
		};
		auto DrawFlag = [&](const std::string& Nat, double X)
		{
			const FVector2D FlagSize(27.0, 18.0), At(X, BY + 5.0 - 9.0);
			if (const FSlateBrush* Brush = FlagOf(Nat))
			{
				if (Shade > 0.0f)
				{
					FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 3, Geometry.ToPaintGeometry(FlagSize, FSlateLayoutTransform(At)), Brush, ESlateDrawEffect::None, WithLeft(FLinearColor::White, Shade));
				}
			}
			else
			{
				Fill(At.X, At.Y, FlagSize.X, FlagSize.Y, Track, 3); // (a plain chip, as the card's for a side with no flag)
			}
		};
		DrawFlag(W.MyNat, BX - 8.0 - 27.0);
		DrawFlag(W.TheirNat, BX + BW + 8.0);
		// HOW NEAR TO BREAKING OFF: one bar a side, no numbers; his own amber past three quarters.
		// (the plainer screen: its words between the two bars, in the bars' own colours, as the land battle's)
		// (each bar as long as those words leave it)
		// (and gone with the fight: once everybody is on the way home, nobody is left to break off; nor there before it, or
		// over a fleet with no fighter up, where the words stood between two empty bars from the first second to the last)
		if (!bClear || (!S.Desk.Head().bWinding && FMath::Max(W.MyBar, W.TheirBar) > 0.02))
		{
			const FString Breaks = bClear ? TEXT("WHO BREAKS OFF FIRST") : TEXT("HOW NEAR TO BREAKING OFF");
			const double HY = bClear ? BY + 19.0 : BY + 22.0, HalfW = bClear ? 0.5 * (BW - WideOf(Breaks, SmallCaps())) - 8.0 : 150.0;
			Centred(Breaks, Mid, bClear ? HY - 5.0 : HY + 8.0, SmallCaps(), Muted, 2);
			Fill(BX, HY, HalfW, 6.0, Track, 2);
			Fill(BX + HalfW * (1.0 - FMath::Clamp(W.MyBar, 0.0, 1.0)), HY, HalfW * FMath::Clamp(W.MyBar, 0.0, 1.0), 6.0, W.MyBar >= 0.75 ? Amber : bClear ? BarGold : Cream, 3);
			Fill(BX + BW - HalfW, HY, HalfW, 6.0, Track, 2);
			Fill(BX + BW - HalfW, HY, HalfW * FMath::Clamp(W.TheirBar, 0.0, 1.0), 6.0, bClear ? BarSlate : Paper, 3);
		}
	}

	// ---- The field's top left: the clock's tag, the kicker, the aim slip, the near line; each on a plate or slip so
	// that it reads over any sky. ----
	// (the plainer screen has the aim, the countdown and how it stands on one plate under the bar instead)
	const FSlateRect Stands = bClear && !S.bCard ? PaintMoment(Geometry, OutDrawElements, LayerId, S, PaintStanding(Geometry, OutDrawElements, LayerId, S)) : FSlateRect();
	double Y = BarH + 12.0;
	double PanelRight = 22.0;
	if (!S.ClockTag.empty() && !(bClear && S.bOver)) // (the last are home: nothing runs fast any more)
	{
		// (the clock's own fast run: in words, for the pace's button says x1, and muted: in gold capitals it read as a button)
		const FString Tag = Wide(bClear ? AirHudWords::FastSays(S.ClockTag) : S.ClockTag);
		const FLinearColor TagInk = Tag == Wide(S.ClockTag) ? BrightBrass : Muted;
		const FSlateFontInfo TagFace = Typed(10.0f, true, 30);
		// (beside the plate in the middle: on two lines where it would run into it)
		const double Beside = Stands.Left - 8.0 - 22.0;
		const TArray<FString> TagLines = bClear && Beside > 120.0 && WideOf(Tag, TagFace) + 6.0 > Beside ? Wrap(Tag, TagFace, Beside - 6.0) : TArray<FString>{ Tag };
		for (const FString& Each : TagLines)
		{
			// (the plainer screen: its edge over the news' edge)
			PanelRight = FMath::Max(PanelRight, OnPlate(Each, bClear ? 24.0 : 22.0, Y, TagFace, TagInk, 19.0, 2));
			Y += 19.0;
		}
		Y += 3.0;
	}
	// (release 2, the Battle rules card's "Countdown to the target", row flyRaidClock: AirDesk::RaidClock's line, "OVER THE
	// TARGET IN 4:12", "BOMBS AWAY", "LEAVING THE TARGET AREA IN 1:05", a size up from the clock's tag; empty with the
	// row off, and nothing drawn)
	if (!W.RunLine.empty() && !bClear)
	{
		PanelRight = FMath::Max(PanelRight, OnPlate(Wide(W.RunLine), 22.0, Y, Typed(12.0f, true, 30), Cream, 22.0, 2));
		Y += 26.0;
	}
	if (!W.Kicker.empty() && !bClear)
	{
		PanelRight = FMath::Max(PanelRight, OnPlate(Wide(W.Kicker), 22.0, Y, SmallCaps(), Muted, 17.0, 2));
		Y += 20.0;
	}
	if (!bClear)
	{
		// THE AIM (b397): what the raid is for, how it stands, the aircraft lost; on a slip of paper as wide as its
		// longest line (up to a third of the screen, then the words go onto a second line).
		const FSlateFontInfo TargetFace = Serif(TEXT("Bold"), 13.0f), StateFace = Typed(9.5f);
		const FString Target = Wide(W.AimTarget), Standing = Wide(W.AimState), Lost = Wide(W.AimLost);
		const double MostSlip = FMath::Max(330.0, FMath::Min(560.0, Size.X * 0.36));
		const double Longest = FMath::Max3(WideOf(Target, TargetFace), WideOf(Standing, StateFace), WideOf(Lost, StateFace));
		const double SlipW = FMath::Clamp(Longest + 22.0, 330.0, MostSlip);
		const TArray<FString> TargetLines = Wrap(Target, TargetFace, SlipW - 22.0);
		const TArray<FString> StateLines = Wrap(Standing, StateFace, SlipW - 22.0);
		const TArray<FString> LostLines = Wrap(Lost, StateFace, SlipW - 22.0);
		const double SlipH = 21.0 + 21.0 * TargetLines.Num() + 2.0 + 16.0 * (StateLines.Num() + LostLines.Num()) + 8.0;
		Fill(22.0, Y, SlipW, SlipH, Paper, 2);
		Write(TEXT("THE AIM"), 32.0, Y + 7.0, SmallCaps(), InkSoft, 3);
		double SlipY = Y + 21.0;
		for (const FString& Each : TargetLines)
		{
			Write(Each, 32.0, SlipY, TargetFace, DeskInk, 3);
			SlipY += 21.0;
		}
		SlipY += 2.0;
		for (const FString& Each : StateLines)
		{
			Write(Each, 32.0, SlipY, StateFace, DeskInk, 3);
			SlipY += 16.0;
		}
		for (const FString& Each : LostLines)
		{
			Write(Each, 32.0, SlipY, StateFace, InkSoft, 3);
			SlipY += 16.0;
		}
		PanelRight = FMath::Max(PanelRight, 22.0 + SlipW);
		Y += SlipH + 10.0;
	}
	if (!W.NearLine.empty() && !bClear)
	{
		// (amber, as the UI director's handoff has it: a warning that stays, not an alarm)
		PanelRight = FMath::Max(PanelRight, OnPlate(Wide(W.NearLine), 22.0, Y, Typed(11.0f, true), Amber, 20.0, 2));
		Y += 24.0;
	}

	// ---- The chase view (Brian, 21 November 2026 05:52Z: "click on the squadron and then it goes to a view of one of the
	// planes from behind so you can watch it. you can then move from one plane to the next"): top right, on a plate,
	// the squadron ridden and which of its aircraft, and the steps to the next aircraft and the next squadron. A view,
	// not an order: the steps work in a recorded battle too. ----
	double RideL = 0.0, RideT = 0.0, RideR = 0.0, RideB = 0.0;
	if (S.bClose)
	{
		const int Group = S.RiddenGroup();
		const AirDesk::Tag* Ridden = Group >= 0 ? S.TagOf(Group) : nullptr;
		if (Ridden)
		{
			const FSlateFontInfo NameFace = Serif(TEXT("Bold"), 13.0f), CountFace = Typed(9.5f), ButtonFace = Typed(10.0f, true, 30);
			// (his own choice, or the group in hand, is kept to; else the view moves with the fight every ten seconds)
			const bool bChosen = S.RideGroup >= 0 || !S.Hand.empty();
			const FString Kicker = bChosen ? FString(TEXT("RIDING WITH")) : FString(TEXT("RIDING WITH \u00B7 THE VIEW FOLLOWS THE FIGHT"));
			const FString Name = Wide(Ridden->Name);
			FString Count = Wide(AirDesk::RideCount(S.Show.Planes(), Group, S.Subject.Plane, Ridden->Strength));
			if (!Ridden->Doing.empty())
			{
				Count += (Count.IsEmpty() ? TEXT("") : TEXT(" \u00B7 ")) + Wide(Ridden->Doing);
			}
			const FString Hint = bClear ? TEXT("ARROW KEYS STEP TOO") : TEXT("ARROW KEYS STEP TOO \u00B7 ESC: STRATEGY VIEW");
			const FString Labels[4] = { TEXT("\u2039 AIRCRAFT"), TEXT("AIRCRAFT \u203A"), TEXT("\u2039 SQUADRON"), TEXT("SQUADRON \u203A") };
			const FString Actions[4] = { TEXT("ride:prev"), TEXT("ride:next"), TEXT("ride:up"), TEXT("ride:down") };
			double Pair = 0.0;
			for (int32 K = 0; K < 4; K += 2)
			{
				Pair = FMath::Max(Pair, WideOf(Labels[K], ButtonFace) + 22.0 + 6.0 + WideOf(Labels[K + 1], ButtonFace) + 22.0);
			}
			const double Inner = FMath::Max(FMath::Max(WideOf(Kicker, SmallCaps()), WideOf(Hint, SmallCaps())),
				FMath::Max(FMath::Max(WideOf(Name, NameFace), WideOf(Count, CountFace)), Pair));
			const double PW = Inner + 24.0, PH = 158.0;
			RideR = Size.X - 22.0;
			RideL = RideR - PW;
			RideT = bClear && RideL < Stands.Right + 8.0 ? Stands.Bottom + 6.0 : BarH + 12.0; // (as the camera's plate below)
			RideB = RideT + PH;
			// (the plate near solid and the count line in paper: on the Mac's release 2 check a fighter showed through the
			// plate in Bremen 05c, and the count line read at 3.4 to 3.8 to 1)
			Fill(RideL, RideT, PW, PH, FLinearColor(Plate.R, Plate.G, Plate.B, 0.92f), 6);
			Fill(RideL, RideT, PW, 1.0, Brass, 7);
			Write(Kicker, RideL + 12.0, RideT + 9.0, SmallCaps(), BrightBrass, 7);
			Write(Name, RideL + 12.0, RideT + 23.0, NameFace, Ridden->bMine ? Cream : Paper, 7);
			Write(Count, RideL + 12.0, RideT + 46.0, CountFace, Paper, 7);
			double BX = RideL + 12.0;
			BX = Button(Labels[0], Actions[0], BX, RideT + 66.0, false, true, 7);
			Button(Labels[1], Actions[1], BX, RideT + 66.0, false, true, 7);
			BX = RideL + 12.0;
			BX = Button(Labels[2], Actions[2], BX, RideT + 98.0, false, true, 7);
			Button(Labels[3], Actions[3], BX, RideT + 98.0, false, true, 7);
			Write(Hint, RideL + 12.0, RideT + 136.0, SmallCaps(), Muted, 7);
		}
	}
	// ---- The camera's plates (11 December 2026, the camera helper; Brian's items 25 and 13). Flying with an aircraft (the
	// row "flyLockOn"): top right, where the chase view's plate stands, what it is and how to turn round it and let go,
	// and its label under it as it flies. Following a squadron in the strategy view (the row "flyFollowKeep"): one line
	// there, which and how to let go. Kept clear of the tags as the chase view's plate is. Off, neither is ever set. ----
	if (!S.bCard && !S.bClose && S.LockKey >= 0)
	{
		const FSlateFontInfo NameFace = Serif(TEXT("Bold"), 13.0f), LabelFace = Typed(9.5f);
		const bool bShip = AirShipStay::IdOf(S.LockKey) >= 0;
		const FString Kicker = bShip ? TEXT("STAYING WITH") : TEXT("FLYING WITH");
		const FString Name = Wide(S.LockLabel);
		const FString Hint = bShip ? TEXT("DRAG TO LOOK ROUND HER \u00B7 ESC TO LET GO") : bClear ? TEXT("DRAG TO LOOK ROUND IT \u00B7 ESC TO LET GO") : TEXT("DRAG TO TURN ROUND IT \u00B7 WHEEL TO ZOOM \u00B7 CLICK THE SKY OR PRESS ESC TO LET GO");
		const double Inner = FMath::Max(FMath::Max(WideOf(Kicker, SmallCaps()), WideOf(Hint, SmallCaps())), WideOf(Name, NameFace));
		const double PW = Inner + 24.0, PH = 68.0;
		RideR = Size.X - 22.0;
		RideL = RideR - PW;
		RideT = bClear && RideL < Stands.Right + 8.0 ? Stands.Bottom + 6.0 : BarH + 12.0; // (under the raid's two lines where they would meet)
		RideB = RideT + PH;
		Fill(RideL, RideT, PW, PH, FLinearColor(Plate.R, Plate.G, Plate.B, 0.92f), 6);
		Fill(RideL, RideT, PW, 1.0, Brass, 7);
		Write(Kicker, RideL + 12.0, RideT + 9.0, SmallCaps(), BrightBrass, 7);
		Write(Name, RideL + 12.0, RideT + 23.0, NameFace, Cream, 7);
		Write(Hint, RideL + 12.0, RideT + 48.0, SmallCaps(), Muted, 7);
		if (S.LockLabelAt.X >= 0.0 && !Name.IsEmpty())
		{
			const FVector2D At = ToLocal(Geometry, S.LockLabelAt);
			OnPlate(Name, At.X - WideOf(Name, LabelFace) * 0.5, At.Y + 4.0, LabelFace, Paper, 18.0, 4);
		}
	}
	else if (!S.bCard && !S.bClose && S.Watch >= 0)
	{
		if (const AirDesk::Tag* Watched = S.TagOf(S.Watch))
		{
			const FString FollowLine = TEXT("FOLLOWING ") + Wide(Watched->Name).ToUpper() + TEXT(" \u00B7 ESC TO LET GO");
			const double FollowWd = WideOf(FollowLine, SmallCaps());
			RideR = Size.X - 22.0;
			RideL = RideR - FollowWd - 12.0;
			RideT = bClear && RideL < Stands.Right + 8.0 ? Stands.Bottom + 6.0 : BarH + 12.0;
			RideB = RideT + 20.0;
			OnPlate(FollowLine, RideL + 6.0, RideT + 2.0, SmallCaps(), Watched->bMine ? BrightBrass : Paper, 20.0, 6);
		}
	}

	// ---- The dispatches' place: bottom left, newest last, fading as they age. In the close view they keep clear of the
	// ridden aircraft (the Mac's release 2 check: they covered it in Bremen, Midway and Oahu 03 and 05): their lines
	// broken to the room left of it; else laid on the right of it; else raised over it. ----
	struct FSentLine
	{
		FString Text;
		float Fade = 1.0f;
		bool bMine = false;
		double X = 0.0, Y = 0.0, Wd = 0.0;
	};
	TArray<FSentLine> SentLines;
	double SentL = 0.0, SentT = 0.0, SentR = 0.0, SentB = 0.0;
	double RiddenL = 0.0, RiddenT = 0.0, RiddenR = 0.0, RiddenB = 0.0;
	const bool bRidden = S.bClose && S.bRiddenOn && !S.bCard;
	if (bRidden)
	{
		const FVector2D Min = ToLocal(Geometry, S.RiddenMin), Max = ToLocal(Geometry, S.RiddenMax);
		RiddenL = Min.X - 10.0;
		RiddenT = Min.Y - 10.0;
		RiddenR = Max.X + 10.0;
		RiddenB = Max.Y + 10.0;
	}
	if (bClear && !S.bCard)
	{
		// (the plainer screen: at the top left under the bar, the newest at the top, four at the most, those of a kind
		// gathered into one; no wider than the room beside the plate in the middle, nor over the aircraft ridden)
		const FSlateFontInfo Face = Typed(10.0f);
		const std::vector<AirHudWords::Told> Told = AirHudWords::Newest(W.Heard, 4);
		double Room = Stands.Left - 18.0 - 14.0, SentY = PanelRight > 22.0 ? Y : BarH + 7.0;
		if (Room < 280.0)
		{
			// (a narrow window: under the plate, with room of their own)
			Room = FMath::Max(280.0, Size.X * 0.4);
			SentY = FMath::Max(SentY, Stands.Bottom + 6.0);
		}
		if (bRidden && RiddenL < 18.0 + Room && RiddenT < SentY + 160.0)
		{
			Room = FMath::Max(220.0, RiddenL - 18.0);
		}
		SentL = Size.X;
		SentT = SentY;
		for (size_t K = Told.size(); K-- > 0;)
		{
			const AirHudWords::Told& One = Told[K];
			const AirDesk::Tag* Of = S.TagOf(One.Unit);
			const float Fade = static_cast<float>(FMath::Clamp(1.0 - (One.Age - AirHudWords::Feed::Stays) / AirHudWords::Feed::Fades, 0.0, 1.0));
			for (const FString& Piece : Wrap(Wide(AirHudWords::LineOf(One, Of ? Of->Name : std::string())), Face, Room - 12.0))
			{
				FSentLine Sent;
				Sent.Text = Piece;
				Sent.Fade = Fade;
				Sent.bMine = One.bMine;
				Sent.Wd = WideOf(Piece, Face) + 12.0;
				Sent.X = 18.0;
				Sent.Y = SentY + 2.0;
				SentY += 20.0;
				SentL = FMath::Min(SentL, Sent.X);
				SentR = FMath::Max(SentR, Sent.X + Sent.Wd);
				SentLines.Add(MoveTemp(Sent));
			}
			SentY += 3.0;
		}
		SentB = SentY;
	}
	else if (!bClear)
	{
		const FSlateFontInfo Face = Typed(10.0f);
		struct FSaid
		{
			FString Text;
			float Fade = 1.0f;
			bool bMine = false;
		};
		TArray<FSaid> Live;
		for (const AirDesk::Dispatch& D : W.Dispatches)
		{
			const float Fade = static_cast<float>(FMath::Clamp(1.0 - (D.Age - 10.0) / 4.0, 0.0, 1.0));
			if (Fade > 0.0f)
			{
				Live.Add({ Wide(D.Text), Fade, D.bMine });
			}
		}
		// (riding, the last four only, and never narrower than 34 characters of its type: beside the aircraft ridden it
		// broke into a column of a few words a line, the art director on 2b177386's frames, 22 November 04:16Z)
		if (bRidden && Live.Num() > 4)
		{
			Live.RemoveAt(0, Live.Num() - 4);
		}
		const double LeastRoom = WideOf(TEXT("the quick brown fox jumps over a la"), Face) + 12.0;
		// (the lines broken to a width, the newest's top at Newest, against the left edge or the right; the box they fill)
		auto LayOut = [&](double Room, double Newest, bool bRight)
		{
			SentLines.Reset();
			for (const FSaid& One : Live)
			{
				for (const FString& Piece : Wrap(One.Text, Face, Room - 12.0))
				{
					FSentLine Sent;
					Sent.Text = Piece;
					Sent.Fade = One.Fade;
					Sent.bMine = One.bMine;
					Sent.Wd = WideOf(Piece, Face) + 12.0;
					Sent.X = bRight ? Size.X - 18.0 - Sent.Wd : 18.0;
					SentLines.Add(MoveTemp(Sent));
				}
			}
			SentL = Size.X;
			SentR = 0.0;
			double Y = Newest - 20.0 * (SentLines.Num() - 1);
			SentT = Y - 2.0;
			for (FSentLine& Sent : SentLines)
			{
				Sent.Y = Y;
				Y += 20.0;
				SentL = FMath::Min(SentL, Sent.X);
				SentR = FMath::Max(SentR, Sent.X + Sent.Wd);
			}
			SentB = Newest + 17.0;
		};
		auto Covers = [&]()
		{
			return bRidden && SentLines.Num() > 0 && SentL < RiddenR && RiddenL < SentR && SentT < RiddenB && RiddenT < SentB;
		};
		const double Newest = Size.Y - 90.0;
		LayOut(Size.X * 0.5, Newest, false);
		if (Covers() && RiddenL - 18.0 >= LeastRoom)
		{
			LayOut(RiddenL - 18.0, Newest, false);
		}
		if (Covers() && Size.X - 18.0 - RiddenR >= LeastRoom)
		{
			LayOut(Size.X - 18.0 - RiddenR, Newest, true);
		}
		if (Covers())
		{
			// (over it, the oldest lines let go until the rest fit under the top bar's panels)
			const double Over = FMath::Max(Size.X * 0.4, LeastRoom);
			LayOut(Over, RiddenT - 17.0, false);
			while (SentLines.Num() > 0 && SentT < BarH + 170.0)
			{
				Live.RemoveAt(0);
				LayOut(Over, RiddenT - 17.0, false);
			}
		}
	}

	// ---- A tag over each formation: his own in cream, the enemy's in muted paper (never red); in hand, brass. Groups
	// never stack (b384(d)): tags that would touch gather into one block, which shows the two that matter most (his
	// groups in hand, then his own, then the largest) and a line for the rest. No block covers the top bar, the aim
	// slip, the dispatches or the orders strip; one moved out of their way keeps a thin line to its formation. ----
	// (the plainer screen's foot is laid out here, so that no tag stands on it)
	const FFoot Desk = bClear && !S.bCard ? PaintFoot(Geometry, OutDrawElements, LayerId, S) : FFoot();
	S.TagBoxes.clear();
	// (none under the after card: their lines ran through its panels on the Mac's release 2 check)
	if (!S.bCard)
	{
		const FSlateFontInfo NameFace = Typed(10.0f, true), UnderFace = Typed(9.0f), MoreFace = Typed(8.5f, true);
		const double TagH = 30.0, TagGap = 3.0, MoreH = 16.0, Margin = 4.0;
		struct FTagRect
		{
			double L = 0.0, T = 0.0, R = 0.0, B = 0.0;
			bool Touches(const FTagRect& Other, double Room) const
			{
				return L < Other.R + Room && Other.L < R + Room && T < Other.B + Room && Other.T < B + Room;
			}
		};
		// The places no tag may cover: the aim panel and the dispatches (the bar and the strip bound the field).
		TArray<FTagRect> Kept;
		Kept.Add({ 16.0, BarH, PanelRight + 2.0, Y });
		if (RideR > RideL)
		{
			Kept.Add({ RideL - 4.0, RideT, RideR + 4.0, RideB + 4.0 });
		}
		if (SentLines.Num() > 0)
		{
			Kept.Add({ SentL, SentT, SentR, SentB });
		}
		if (bRidden)
		{
			Kept.Add({ RiddenL, RiddenT, RiddenR, RiddenB });
		}
		if (bClear)
		{
			Kept.Add({ Stands.Left, Stands.Top, Stands.Right, Stands.Bottom });
			Kept.Add({ Desk.ColumnLeft, Desk.ColumnTop, Size.X, Size.Y });
		}
		const double FieldT = BarH + 1.0 + Margin, FieldB = (bClear ? Desk.Top : Size.Y - 54.0) - Margin;
		// (the plainer screen shows three of a block where the older shows two, and a sign or a number before each name)
		const int32 MostShown = bClear ? 3 : 2;
		const double SignW = bClear ? 19.0 : 0.0;
		const FWings Numbered = bClear ? WingsOf(S, bWingCards) : FWings();

		struct FTagOne
		{
			const AirDesk::Tag* Tag = nullptr;
			FVector2D At = FVector2D::ZeroVector; // over its formation (local units)
			double Rank = 0.0;                    // the lower, the sooner shown
			double Wd = 0.0;
			FString Name, Under;
			bool bHand = false;
			int32 Card = -1;                      // (the plainer screen) the card it stands on
		};
		TArray<FTagOne> Ones;
		for (const AirDesk::Tag& T : W.Tags)
		{
			const auto Found = S.TagAt.find(T.Id);
			if (Found == S.TagAt.end())
			{
				continue;
			}
			FTagOne One;
			One.Tag = &T;
			One.At = ToLocal(Geometry, Found->second);
			const auto InHand = std::find(S.Hand.begin(), S.Hand.end(), T.Id);
			One.bHand = InHand != S.Hand.end();
			const double Aircraft = FMath::Clamp(static_cast<double>(FCString::Atoi(*Wide(T.Count))), 0.0, 999.0);
			One.Rank = One.bHand ? static_cast<double>(InHand - S.Hand.begin()) : (T.bMine ? 1000.0 : 2000.0) + (999.0 - Aircraft);
			One.Name = Wide(T.Name);
			// (what it is doing comes before the ace it flies with, whose rank, name and victories beside it made a label a third
			// of the screen wide: the film critic, 26 December 2026)
			One.Under = T.Doing.empty() ? Wide(T.Count) : (bClear ? FString::Printf(TEXT("%d aircraft"), T.Strength) : Wide(T.Count)) + TEXT(", ") + Wide(T.Doing);
			One.Wd = FMath::Max(WideOf(One.Name, NameFace), WideOf(One.Under, UnderFace)) + 12.0 + SignW;
			One.Card = T.bMine ? Numbered.CardOf(&T) : -1;
			Ones.Add(MoveTemp(One));
		}

		// One line of a block: a squadron, or those of one formation that stand in the block together (the row flyWingCards).
		struct FTagLine
		{
			TArray<int32> Of; // into Ones
			FString Name, Under;
			double Wd = 0.0;
		};
		struct FTagBlock
		{
			TArray<int32> Members; // into Ones, the one that matters most first
			TArray<FTagLine> Lines;
			FTagRect Box;
			bool bMoved = false;
		};
		auto LinesOf = [&](FTagBlock& Block)
		{
			Block.Lines.Reset();
			for (const int32 K : Block.Members)
			{
				const FTagOne& One = Ones[K];
				const bool bWhole = One.Card >= 0 && Numbered.At(One.Card).Whole();
				FTagLine* With = bWhole ? Block.Lines.FindByPredicate([&](const FTagLine& Each) { return Ones[Each.Of[0]].Card == One.Card; }) : nullptr;
				if (!With)
				{
					Block.Lines.Add({ { K }, One.Name, One.Under, One.Wd });
					continue;
				}
				With->Of.Add(K);
				int32 Aircraft = 0;
				for (const int32 Each : With->Of)
				{
					Aircraft += FCString::Atoi(*Wide(Ones[Each].Tag->Count));
				}
				With->Name = Wide(Numbered.At(One.Card).Name);
				// (its card at the foot counts them all: where some of its squadrons fly elsewhere the label says how many are
				// here, so that one division never has two numbers; the film critic, 26 December 2026)
				const int32 All = static_cast<int32>(Numbered.Up(One.Card).size());
				With->Under = All > With->Of.Num() ? FString::Printf(TEXT("%d of %d squadrons here, %d aircraft"), With->Of.Num(), All, Aircraft) : FString::Printf(TEXT("%d squadrons, %d aircraft"), With->Of.Num(), Aircraft);
				With->Wd = FMath::Max(WideOf(With->Name, NameFace), WideOf(With->Under, UnderFace)) + 12.0 + SignW;
			}
		};
		// A block stands on its first tag's formation, then steps out of the kept places and inside the field.
		auto Lay = [&](FTagBlock& Block)
		{
			Block.Members.Sort([&Ones](int32 First, int32 Second) { return Ones[First].Rank < Ones[Second].Rank; });
			LinesOf(Block);
			// (the bombers he is there to stop are never among those folded away: the largest of them takes the last line shown)
			const int32 Raider = !bClear ? INDEX_NONE : Block.Lines.IndexOfByPredicate([&Ones](const FTagLine& Each) { return !Ones[Each.Of[0]].Tag->bMine && !Ones[Each.Of[0]].Tag->bFighter; });
			if (Raider >= MostShown)
			{
				Block.Lines.Swap(MostShown - 1, Raider);
			}
			const FTagOne& Head = Ones[Block.Members[0]];
			const int32 Shown = FMath::Min(MostShown, Block.Lines.Num());
			const int32 Folded = Block.Lines.Num() - Shown;
			double Wd = 0.0;
			for (int32 K = 0; K < Shown; ++K)
			{
				Wd = FMath::Max(Wd, Block.Lines[K].Wd);
			}
			if (Folded > 0)
			{
				Wd = FMath::Max(Wd, WideOf(FString::Printf(TEXT("+%d %s"), Folded, bClear ? TEXT("more") : TEXT("more groups")), MoreFace) + 12.0);
			}
			const double High = Shown * TagH + (Shown - 1) * TagGap + (Folded > 0 ? TagGap + MoreH : 0.0);
			FTagRect Box{ Head.At.X - Wd * 0.5, Head.At.Y - High, Head.At.X + Wd * 0.5, Head.At.Y };
			auto Shift = [&Box](double Dx, double Dy) { Box.L += Dx; Box.R += Dx; Box.T += Dy; Box.B += Dy; };
			auto Inside = [&Box, &Shift, &Size, FieldT, FieldB]()
			{
				Shift(FMath::Max(0.0, 4.0 - Box.L) - FMath::Max(0.0, Box.R - (Size.X - 4.0)), FMath::Max(0.0, FieldT - Box.T) - FMath::Max(0.0, Box.B - FieldB));
			};
			Inside();
			for (int32 Pass = 0; Pass < 2; ++Pass)
			{
				for (const FTagRect& Keep : Kept)
				{
					if (!Box.Touches(Keep, Margin))
					{
						continue;
					}
					// (the smallest step that clears it and stays on the field: down, up, right or left)
					const double Steps[4][2] = { { 0.0, Keep.B + Margin - Box.T }, { 0.0, Keep.T - Margin - Box.B }, { Keep.R + Margin - Box.L, 0.0 }, { Keep.L - Margin - Box.R, 0.0 } };
					double BestStep = 1e18;
					int32 BestWay = -1;
					for (int32 Way = 0; Way < 4; ++Way)
					{
						const FTagRect Tried{ Box.L + Steps[Way][0], Box.T + Steps[Way][1], Box.R + Steps[Way][0], Box.B + Steps[Way][1] };
						const double Step = FMath::Abs(Steps[Way][0]) + FMath::Abs(Steps[Way][1]);
						if (Tried.L >= 4.0 && Tried.R <= Size.X - 4.0 && Tried.T >= FieldT && Tried.B <= FieldB && Step < BestStep)
						{
							BestStep = Step;
							BestWay = Way;
						}
					}
					if (BestWay >= 0)
					{
						Shift(Steps[BestWay][0], Steps[BestWay][1]);
					}
				}
			}
			auto Covers = [&Kept, Margin](const FTagRect& One) { return Kept.ContainsByPredicate([&One, Margin](const FTagRect& Keep) { return One.Touches(Keep, Margin - 0.5); }); };
			if (bClear && Covers(Box))
			{
				// (pushed from one kept place onto the next: the nearest spot beside any of them that is clear of all)
				double Nearest = 1e18;
				FTagRect Best = Box;
				for (const FTagRect& Keep : Kept)
				{
					const double Steps[4][2] = { { 0.0, Keep.B + Margin - Box.T }, { 0.0, Keep.T - Margin - Box.B }, { Keep.R + Margin - Box.L, 0.0 }, { Keep.L - Margin - Box.R, 0.0 } };
					for (const double (&Step)[2] : Steps)
					{
						const FTagRect Tried{ Box.L + Step[0], Box.T + Step[1], Box.R + Step[0], Box.B + Step[1] };
						const double Far = FMath::Abs(Step[0]) + FMath::Abs(Step[1]);
						if (Far < Nearest && Tried.L >= 4.0 && Tried.R <= Size.X - 4.0 && Tried.T >= FieldT && Tried.B <= FieldB && !Covers(Tried))
						{
							Nearest = Far;
							Best = Tried;
						}
					}
				}
				Box = Best;
			}
			Block.bMoved = FMath::Abs((Box.L + Box.R) * 0.5 - Head.At.X) > 1.0 || FMath::Abs(Box.B - Head.At.Y) > 1.0;
			Block.Box = Box;
		};
		TArray<FTagBlock> Blocks;
		for (int32 K = 0; K < Ones.Num(); ++K)
		{
			FTagBlock& Block = Blocks.AddDefaulted_GetRef();
			Block.Members.Add(K);
			Lay(Block);
		}
		// Blocks that touch become one, laid again on the one that matters most, until none touch.
		for (bool bJoined = true; bJoined;)
		{
			bJoined = false;
			for (int32 First = 0; First < Blocks.Num() && !bJoined; ++First)
			{
				for (int32 Second = First + 1; Second < Blocks.Num() && !bJoined; ++Second)
				{
					// (each with its stalk, the 10 under it: a stalk must not cross the next block down)
					auto WithStalk = [](const FTagRect& Rect) { FTagRect Out = Rect; Out.B += 10.0; return Out; };
					if (WithStalk(Blocks[First].Box).Touches(WithStalk(Blocks[Second].Box), 2.0))
					{
						Blocks[First].Members.Append(Blocks[Second].Members);
						Blocks.RemoveAt(Second);
						Lay(Blocks[First]);
						bJoined = true;
					}
				}
			}
		}
		auto Publish = [&](int Id, double Left, double Top, double Right, double Bottom)
		{
			FAirBattleState::FTagBox Drawn;
			Drawn.Id = Id;
			Drawn.Min = ToPixels(Geometry, FVector2D(Left, Top));
			Drawn.Max = ToPixels(Geometry, FVector2D(Right, Bottom));
			S.TagBoxes.push_back(Drawn);
		};
		// How much of a line can be seen, from its start: 1, or as far as the first kept place or the foot it runs under.
		auto InSight = [&](const FVector2D& From, const FVector2D& To)
		{
			TArray<FTagRect> Over = Kept;
			Over.Add({ 0.0, Desk.Top, Size.X, Size.Y });
			double Seen = 1.0;
			for (const FTagRect& Each : Over)
			{
				double In = 0.0, Out = 1.0;
				auto Within = [&In, &Out](double Start, double Step, double Low, double High)
				{
					if (FMath::Abs(Step) < 1e-6)
					{
						Out = Start < Low || Start > High ? -1.0 : Out;
						return;
					}
					const double One = (Low - Start) / Step, Two = (High - Start) / Step;
					In = FMath::Max(In, FMath::Min(One, Two));
					Out = FMath::Min(Out, FMath::Max(One, Two));
				};
				Within(From.X, To.X - From.X, Each.L, Each.R);
				Within(From.Y, To.Y - From.Y, Each.T, Each.B);
				Seen = In <= Out ? FMath::Min(Seen, In) : Seen;
			}
			return Seen;
		};
		for (const FTagBlock& Block : Blocks)
		{
			const FTagOne& Head = Ones[Block.Members[0]];
			const FLinearColor HeadInk = Head.bHand ? BrightBrass : Head.Tag->bMine ? Cream : Paper * FLinearColor(0.85f, 0.85f, 0.85f, 1.0f);
			// The stalk down to the formation; from a block moved out of the way, a thin line to where it flies.
			FVector2D Foot((Block.Box.L + Block.Box.R) * 0.5, Block.Box.B);
			if (Block.bMoved)
			{
				// (from the edge that faces the formation, never back up through the block; none when it flies under it)
				const FVector2D Aim(Head.At.X, Head.At.Y + 10.0);
				if (Aim.Y < Block.Box.T)
				{
					Foot.Y = Block.Box.T;
				}
				else if (Aim.Y <= Block.Box.B)
				{
					Foot = FVector2D(Aim.X < Block.Box.L ? Block.Box.L : Block.Box.R, Aim.Y);
				}
				const bool bAimInside = Aim.X >= Block.Box.L && Aim.X <= Block.Box.R && Aim.Y >= Block.Box.T && Aim.Y <= Block.Box.B;
				// (on the plainer screen it ends where it would run on under a plate, a card or the map: over a squadron that
				// flies behind the foot it shone through the orders on the Mac)
				const double Whole = bClear ? InSight(Foot, Aim) : 1.0;
				if (!bAimInside && (Whole >= 1.0 || Whole * (Aim - Foot).Size() >= 2.0))
				{
					Line({ Foot, Foot + (Aim - Foot) * Whole }, HeadInk * FLinearColor(1.0f, 1.0f, 1.0f, 0.45f), 1.0f, 4);
				}
			}
			else
			{
				Line({ Foot, FVector2D(Foot.X, Foot.Y + 10.0) }, HeadInk * FLinearColor(1.0f, 1.0f, 1.0f, 0.7f), 1.0f, 4);
			}
			const double Wd = Block.Box.R - Block.Box.L;
			double Top = Block.Box.T;
			const int32 Shown = FMath::Min(MostShown, Block.Lines.Num());
			for (int32 K = 0; K < Shown; ++K)
			{
				const FTagLine& Said = Block.Lines[K];
				const FTagOne& One = Ones[Said.Of[0]];
				const FLinearColor Ink = One.bHand ? BrightBrass : One.Tag->bMine ? Cream : Paper * FLinearColor(0.85f, 0.85f, 0.85f, 1.0f);
				if (bClear)
				{
					// (his on paper with the number of its card, the enemy's on slate with an aircraft's sign, as the land
					// battle's plates; how much of it still flies along the foot)
					const FAirPens Pen(Geometry, OutDrawElements, LayerId, Shade);
					const bool bMine = One.Tag->bMine;
					const FLinearColor Words = bMine ? DeskInk : Cream;
					if (One.bHand)
					{
						Fill(Block.Box.L - 2.0, Top - 2.0, Wd + 4.0, TagH + 4.0, BrightBrass, 4);
					}
					Fill(Block.Box.L, Top, Wd, TagH, bMine ? Paper : BarSlate, 5);
					const int32 Number = One.Card + 1;
					if (Number > 0 && Number <= 9)
					{
						Fill(Block.Box.L + 4.0, Top + 6.0, 15.0, 15.0, DeskInk, 6);
						Pen.Write(FString::FromInt(Number), Block.Box.L + 7.6, Top + 5.0, Typed(9.5f, true), BrightBrass, 7);
					}
					else
					{
						Pen.Aircraft(One.Tag->bFighter, Block.Box.L + 3.0, Top + 5.0, 17.0, Words, 6);
					}
					Write(Said.Name, Block.Box.L + 6.0 + SignW, Top + 0.5, NameFace, Words, 6);
					Write(Said.Under, Block.Box.L + 6.0 + SignW, Top + 13.0, UnderFace, Words, 6);
					double Left = 0.0;
					for (const int32 Each : Said.Of)
					{
						Left += LeftOf(GroupOf(S, Ones[Each].Tag->Id)) / Said.Of.Num();
					}
					Pen.Fill(Block.Box.L, Top + TagH - 3.0, Wd, 3.0, Leather, 6);
					Pen.Fill(Block.Box.L, Top + TagH - 3.0, Wd * Left, 3.0, bMine ? BarGold : Cream, 7);
					Publish(One.Tag->Id, Block.Box.L, Top, Block.Box.R, Top + TagH);
					for (int32 Each = 1; Each < Said.Of.Num(); ++Each)
					{
						S.TagBoxes.back().With.push_back(Ones[Said.Of[Each]].Tag->Id);
					}
					Top += TagH + TagGap;
					continue;
				}
				Fill(Block.Box.L, Top, Wd, TagH, FLinearColor(0.02f, 0.015f, 0.01f, 0.7f), 4);
				if (One.bHand)
				{
					Fill(Block.Box.L, Top + TagH - 1.0, Wd, 2.0, BrightBrass, 5);
				}
				Write(One.Name, Block.Box.L + 6.0, Top + 1.0, NameFace, Ink, 5);
				Write(One.Under, Block.Box.L + 6.0, Top + 15.0, UnderFace, Paper, 5); // (in paper: muted read at 3.4 to 1, the Mac's release 2 check)
				Publish(One.Tag->Id, Block.Box.L, Top, Block.Box.R, Top + TagH);
				Top += TagH + TagGap;
			}
			if (Block.Lines.Num() > Shown)
			{
				Fill(Block.Box.L, Top, Wd, MoreH, FLinearColor(0.02f, 0.015f, 0.01f, 0.55f), 4);
				Write(FString::Printf(TEXT("+%d %s"), Block.Lines.Num() - Shown, bClear ? TEXT("more") : TEXT("more groups")), Block.Box.L + 6.0, Top + 1.0, MoreFace, Muted, 5);
				Publish(Head.Tag->Id, Block.Box.L, Top, Block.Box.R, Top + MoreH);
			}
		}
	}

	// ---- The dispatches, where their place was found (above). Their plates as dark as the tags' (at 0.5 the oldest line
	// nearly vanished over white cloud in Oahu 04, the Mac's release 2 check). ----
	{
		const FSlateFontInfo Face = Typed(10.0f);
		for (const FSentLine& Sent : SentLines)
		{
			const FLinearColor Ink = (Sent.bMine ? Cream : Paper) * FLinearColor(1.0f, 1.0f, 1.0f, Sent.Fade);
			Fill(Sent.X, Sent.Y - 2.0, Sent.Wd, 19.0, FLinearColor(0.02f, 0.015f, 0.01f, 0.75f * Sent.Fade), 2);
			Write(Sent.Text, Sent.X + 6.0, Sent.Y, Face, Ink, 3);
		}
	}
	if (!S.Note.empty())
	{
		const FString Said = Wide(S.Note);
		const FSlateFontInfo SaidFace = Typed(10.5f, true);
		OnPlate(Said, Size.X * 0.5 - WideOf(Said, SaidFace) * 0.5, bClear && !S.bCard ? Desk.Top - 24.0 : Size.Y - 92.0, SaidFace, Alarm, 20.0, 6);
	}

	// ---- The orders strip (b384(e)): only what the groups in hand can take; the speed; the close view. ----
	const bool bLive = !S.bReplay;
	if (!bClear)
	{
		const double SY = Size.Y - 44.0;
		Fill(0.0, SY - 10.0, Size.X, 54.0, FLinearColor(Leather.R, Leather.G, Leather.B, 0.92f), 1);
		Fill(0.0, SY - 10.0, Size.X, 1.0, Brass, 2);
		double X = 22.0;
		const bool bAny = !S.Hand.empty();
		const bool bBombers = S.HandHas(false), bFighters = S.HandHas(true);
		X = Button(TEXT("HOLD"), TEXT("hold"), X, SY, false, bLive && bAny, 3);
		X = Button(TEXT("BREAK OFF"), TEXT("breakoff"), X, SY, false, bLive && bAny, 3);
		if (bBombers || bFighters)
		{
			X += 10.0;
			Write(TEXT("HEIGHT"), X, SY + 7.0, SmallCaps(), Muted, 3);
			X += 58.0;
			X = Button(TEXT("LOW"), TEXT("low"), X, SY, false, bLive, 3);
			X = Button(TEXT("MIDDLE"), TEXT("middle"), X, SY, false, bLive, 3);
			X = Button(TEXT("HIGH"), TEXT("high"), X, SY, false, bLive, 3);
		}
		if (bBombers)
		{
			X += 10.0;
			X = Button(TEXT("JETTISON THE BOMBS"), TEXT("jettison"), X, SY, false, bLive, 3);
			// (release 2, the row flyNight: Brian, 25 December 2026, "Fly the night raid"; which flares, and the corkscrew)
			if (const AirShow::Group* Night = NightGroupOf(S))
			{
				X += 10.0;
				if (!NightBombed(S))
				{
					X = Button(TEXT("BOMB ON THE RED"), TEXT("flares:red"), X, SY, !Night->Dark.bGreen, bLive, 3);
					X = Button(TEXT("WAIT FOR THE GREEN"), TEXT("flares:green"), X, SY, Night->Dark.bGreen, bLive, 3);
				}
				X = Button(TEXT("CORKSCREW"), TEXT("corkscrew"), X, SY, Night->Dark.Screw > 0.0, bLive && Night->Dark.Rest <= 0.0, 3);
			}
		}
		if (bFighters)
		{
			X += 10.0;
			// (release 2, the scramble offer: read for the defender, he has no bombers of his own for his fighters to stay
			// close to or range ahead of, so only HUNT is offered; the rules would refuse the escort's orders)
			if (!S.Desk.DefendRead())
			{
				X = Button(TEXT("STAY CLOSE"), TEXT("close"), X, SY, false, bLive, 3);
				X = Button(TEXT("RANGE AHEAD"), TEXT("ahead"), X, SY, false, bLive, 3);
			}
			X = Button(TEXT("HUNT"), TEXT("hunt"), X, SY, false, bLive, 3);
			// (release 2, a raid on troops: Brian, 24 November 2026, "if a bomber group is bombing troops instead of a factory
			// or town and they get intercepted than i want that playable"; his fighter groups sent down the column's road.
			// Only over the enemy's column: not his own, where he defends it)
			if (S.Desk.CanStrafe())
			{
				X = Button(TEXT("STRAFE THE COLUMN"), TEXT("strafe"), X, SY, false, bLive, 3);
			}
		}
		X += 10.0;
		Button(S.bClose ? TEXT("STRATEGY VIEW") : TEXT("CLOSE VIEW"), TEXT("ride"), X, SY, S.bClose, true, 3);
		// The right: the speeds, BREAK OFF ALL and HAND IT TO THE STAFF (the one button that ends his part).
		const FSlateFontInfo Face = Typed(10.0f, true, 30);
		struct FSpeed { const TCHAR* Label; double Speed; const TCHAR* Action; };
		const FSpeed Speeds[] = { { TEXT("HELD"), 0.0, TEXT("speed:0") }, { TEXT("×½"), 0.5, TEXT("speed:0.5") }, { TEXT("×1"), 1.0, TEXT("speed:1") },
			{ TEXT("×2"), 2.0, TEXT("speed:2") }, { TEXT("×4"), 4.0, TEXT("speed:4") } };
		double RightW = WideOf(TEXT("HAND IT TO THE STAFF"), Face) + 22.0 + 6.0 + WideOf(TEXT("BREAK OFF ALL"), Face) + 22.0 + 18.0;
		for (const FSpeed& Each : Speeds)
		{
			RightW += WideOf(Each.Label, Face) + 28.0;
		}
		double RX = Size.X - 22.0 - RightW;
		for (const FSpeed& Each : Speeds)
		{
			RX = Button(Each.Label, Each.Action, RX, SY, FMath::IsNearlyEqual(S.Clock.Speed, Each.Speed), true, 3);
		}
		RX += 12.0;
		RX = Button(TEXT("BREAK OFF ALL"), TEXT("breakoffall"), RX, SY, false, bLive, 3);
		Button(TEXT("HAND IT TO THE STAFF"), TEXT("staff"), RX, SY, false, bLive, 3);
	}

	if (bClear)
	{
		PaintHint(Geometry, OutDrawElements, LayerId, S);
	}

	Shade = 1.0f;
	// ---- The staff's question, asked once, in place; the clock stands while it does. ----
	if (S.Question != 0)
	{
		// (as the land battle's question looks and answers: a title on paper, the lit button first, which fights on (N, Esc or
		// Enter), and the other's key Y; three battles asked it in three ways, the screens' tester, 26 December 2026)
		const FString Question = Wide(S.Question == 1 ? S.Desk.StaffQuestion() : AirDesk::Desk::BreakOffAllQuestion());
		const int32 Ends = Question.Find(TEXT("?")) + 1;
		const FSlateFontInfo HeadFace = Serif(TEXT("Bold"), 17.0f), AskFace = Typed(10.0f);
		const double QW = FMath::Min(520.0, FMath::Max(300.0, Size.X - 40.0));
		const TArray<FString> Asked = Wrap(Question.Mid(Ends).TrimStart(), AskFace, QW - 44.0);
		const double QH = 22.0 + 30.0 + 18.0 * Asked.Num() + 16.0 + 26.0 + 22.0, QX = (Size.X - QW) * 0.5, QY = FMath::Max(BarH + 20.0, (Size.Y - QH) * 0.5);
		Fill(QX - 1.0, QY - 1.0, QW + 2.0, QH + 2.0, Brass, 10);
		Fill(QX, QY, QW, QH, Paper, 11);
		double QLine = QY + 18.0;
		Write(Question.Left(Ends), QX + 22.0, QLine, HeadFace, DeskInk, 12);
		QLine += 34.0;
		for (const FString& Each : Asked)
		{
			Write(Each, QX + 22.0, QLine, AskFace, DeskInk, 12);
			QLine += 18.0;
		}
		QLine += 16.0;
		const double Next = Button(TEXT("KEEP FIGHTING  N"), TEXT("no"), QX + 22.0, QLine, true, true, 12);
		Button(S.Question == 1 ? TEXT("HAND TO THE STAFF  Y") : TEXT("ALL BREAK OFF  Y"), TEXT("yes"), Next, QLine, false, true, 12);
	}

	// ---- The after card (the UI director, 18:45Z and 18:50Z): RAID RESULT, the title, IN THE AIR, the lines, the stamp,
	// the rows, the reckoning, CONTINUE. ----
	if (S.bCard)
	{
		const AirDesk::Card& C = S.Card;
		// The card is as wide as its longest line (660 at the least, the screen less a margin at the most); a line
		// longer still goes onto the next. Every line is laid out first, so the card is as tall as what it holds.
		const FSlateFontInfo TitleFace = Serif(TEXT("Bold"), 21.0f), LineFace = Typed(10.0f), MineFace = Typed(10.0f, true), ReckonFace = Serif(TEXT("Italic"), 11.0f);
		const FString Stamp = Wide(!C.Stamp.empty() ? C.Stamp : bClear ? AirHudWords::Verdict(C.Level, S.Desk.Head().Ratio) : C.Level);
		const FSlateFontInfo StampFace = Typed(12.0f, true, 60);
		const double SW = WideOf(Stamp, StampFace) + (bClear ? 26.0 : 18.0);
		TArray<FString> Told;
		double Longest = 0.0;
		for (const std::string& L : C.Lines)
		{
			Told.Add(Wide(L));
			Longest = FMath::Max(Longest, WideOf(Told.Last(), LineFace));
		}
		struct FRow
		{
			FString Words;
			bool bMine = false;
			int32 Lost = 0;
		};
		TArray<FRow> Rows;
		double LongestRow = 0.0;
		for (const AirDesk::Card::Row& R : C.Rows)
		{
			Rows.Add({ Wide(AirHudWords::RowName(R.Name)) + TEXT(": ") + Wide(R.Words), R.bMine, R.Lost });
			LongestRow = FMath::Max(LongestRow, WideOf(Rows.Last().Words, R.bMine ? MineFace : LineFace));
		}
		Longest = FMath::Max(Longest, LongestRow);
		const FString Reckoning = Wide(C.Reckoning);
		const FString Title = Wide(C.Title);
		Longest = FMath::Max(Longest, WideOf(Title, TitleFace) + 16.0 + SW);
		const double WidestCard = FMath::Max(660.0, Size.X - 80.0);
		double CW = FMath::Clamp(Longest + 52.0, 660.0, WidestCard);
		double Room = CW - 52.0;
		const TArray<FString> TitleLines = Wrap(Title, TitleFace, Room - 16.0 - SW);
		struct FLaid
		{
			FString Words;
			const FSlateFontInfo* Face = nullptr;
			FLinearColor Ink;
		};
		TArray<FLaid> Laid;
		for (const FString& Each : Told)
		{
			for (const FString& Piece : Wrap(Each, LineFace, Room))
			{
				Laid.Add({ Piece, &LineFace, DeskInk });
			}
		}
		const TArray<FString> ReckonLines = Reckoning.IsEmpty() ? TArray<FString>() : Wrap(Reckoning, ReckonFace, Room);
		// (the row flyOrderWords: one thing to do better after a day that went badly, as the land battle's card has it)
		const TArray<FString> TipLines = bClear && !S.NextTime.empty() ? Wrap(Wide(S.NextTime), LineFace, Room) : TArray<FString>();
		const double TipH = TipLines.Num() > 0 ? 28.0 + 18.0 * TipLines.Num() : 0.0;
		// (the plainer screen: what each side sent up and lost, side by side, as the land battle's card has it)
		const bool bTally = bClear && C.bTally;
		const int32 TallyRows = !bTally ? 0 : (C.Fighters[0].Flew + C.Fighters[1].Flew > 0 ? 1 : 0) + (C.Bombers[0].Flew + C.Bombers[1].Flew > 0 ? 1 : 0);
		const int32 HitShips = TallyRows > 0 ? S.Desk.ShipsHit() : 0;
		const double TallyH = TallyRows > 0 ? 6.0 + 22.0 + 24.0 * (TallyRows + (HitShips > 0 ? 1 : 0)) + 10.0 : 0.0;
		// (the plainer screen: a breath above and below the groups' lines, which ran on from the day's as one text)
		const double Breath = bClear && Rows.Num() > 0 ? 8.0 : 0.0;
		const double Fixed = 18.0 + 16.0 + 28.0 * TitleLines.Num() + 12.0 + 18.0 + 18.0 * ReckonLines.Num() + TipH + 58.0 + TallyH + 2.0 * Breath;
		// The squadrons' own lines, one under the other. The card has to stand in the window with its CONTINUE button,
		// however many flew (a raid of 2,450 aircraft ran 300 off the foot of it): too tall so, his stand at the left and
		// the enemy's at the right; too tall still, those that lost the most stand, with the number of the others; and the
		// last of the day's lines go before the button does.
		const int32 Fits = FMath::Max(3, FMath::FloorToInt32((Size.Y - BarH - 36.0 - Fixed) / 18.0));
		TArray<FLaid> Rolls[2];
		auto LayRows = [&](bool bTwo, int32 Most)
		{
			for (int32 Whose = 0; Whose < 2; ++Whose)
			{
				Rolls[Whose].Reset();
			}
			for (int32 Whose = 0; Whose < 2; ++Whose)
			{
				TArray<int32> Of;
				for (int32 K = 0; K < Rows.Num(); ++K)
				{
					if (Rows[K].bMine == (Whose == 0))
					{
						Of.Add(K);
					}
				}
				const bool bCut = Of.Num() > Most;
				if (bCut)
				{
					Of.StableSort([&Rows](int32 A, int32 B) { return Rows[A].Lost > Rows[B].Lost; });
				}
				const int32 Stand = bCut ? FMath::Max(0, Most - 1) : Of.Num();
				const FSlateFontInfo& Face = Whose == 0 ? MineFace : LineFace;
				const FLinearColor Ink = Whose == 0 ? DeskInk : InkSoft;
				TArray<FLaid>& To = Rolls[bTwo ? Whose : 0];
				for (int32 K = 0; K < Stand; ++K)
				{
					for (const FString& Piece : Wrap(Rows[Of[K]].Words, Face, bTwo ? (Room - 24.0) * 0.5 : Room))
					{
						To.Add({ Piece, &Face, Ink });
					}
				}
				if (bCut)
				{
					int32 Lost = 0;
					for (int32 K = Stand; K < Of.Num(); ++K)
					{
						Lost += Rows[Of[K]].Lost;
					}
					To.Add({ Lost > 0 ? FString::Printf(TEXT("and %d more, which lost %d"), Of.Num() - Stand, Lost) : FString::Printf(TEXT("and %d more, which lost none"), Of.Num() - Stand), &LineFace, InkSoft });
				}
			}
		};
		auto RowsHigh = [&]() { return FMath::Max(Rolls[0].Num(), Rolls[1].Num()); };
		LayRows(false, Rows.Num());
		if (Laid.Num() + RowsHigh() > Fits)
		{
			CW = FMath::Clamp(2.0 * LongestRow + 24.0 + 52.0, CW, WidestCard);
			Room = CW - 52.0;
			for (int32 Most = Rows.Num(); Most >= 2; --Most)
			{
				LayRows(true, Most);
				if (Laid.Num() + RowsHigh() <= Fits)
				{
					break;
				}
			}
			if (Laid.Num() + RowsHigh() > Fits)
			{
				Laid.SetNum(FMath::Max(1, Fits - RowsHigh()));
				Laid.Last().Words += TEXT(" ...");
			}
		}
		const double CH = Fixed + 18.0 * (Laid.Num() + RowsHigh());
		const double CX = (Size.X - CW) * 0.5, CY = FMath::Max(BarH + 20.0, (Size.Y - CH) * 0.5);
		Fill(0.0, 0.0, Size.X, Size.Y, FLinearColor(0.0f, 0.0f, 0.0f, 0.35f), 20);
		Fill(CX, CY, CW, CH, Paper, 21);
		double CY2 = CY + 18.0;
		Write(Wide(C.Kicker), CX + 26.0, CY2, SmallCaps(), InkSoft, 22);
		CY2 += 16.0;
		for (const FString& Piece : TitleLines)
		{
			Write(Piece, CX + 26.0, CY2, TitleFace, DeskInk, 22);
			CY2 += 28.0;
		}
		if (bClear)
		{
			// (the clerk's ink in the brass seal of the land battle's card: a victory stood here in alarm red)
			const double SX = CX + CW - 26.0 - SW, SY = CY + 18.0, SH = 32.0;
			Fill(SX, SY, SW, SH, Brass, 22);
			Fill(SX + 2.0, SY + 2.0, SW - 4.0, SH - 4.0, Paper, 23);
			Fill(SX + 4.0, SY + 4.0, SW - 8.0, SH - 8.0, Brass, 23);
			Fill(SX + 5.0, SY + 5.0, SW - 10.0, SH - 10.0, Paper, 24);
			Write(Stamp, SX + 13.0, SY + 6.0, StampFace, DeskInk, 25);
		}
		else
		{
			Fill(CX + CW - 26.0 - SW, CY + 18.0, SW, 26.0, InkRed, 22);
			Fill(CX + CW - 26.0 - SW + 2.0, CY + 20.0, SW - 4.0, 22.0, Paper, 23);
			Write(Stamp, CX + CW - 26.0 - SW + 9.0, CY + 22.0, StampFace, InkRed, 24);
		}
		CY2 += 12.0;
		if (TallyRows > 0)
		{
			const FSlateFontInfo FigureFace = Typed(11.0f, true);
			const FLinearColor Gone(DeskInk.R, DeskInk.G, DeskInk.B, 0.22f);
			const double LabelW = 130.0, ColGap = 24.0, ColW = (Room - LabelW - ColGap) * 0.5;
			const double Cols[2] = { CX + 26.0 + LabelW, CX + 26.0 + LabelW + ColW + ColGap };
			CY2 += 6.0;
			Write(TEXT("YOU"), Cols[0], CY2, SmallCaps(), InkSoft, 22);
			Write(TEXT("THE ENEMY"), Cols[1], CY2, SmallCaps(), InkSoft, 22);
			CY2 += 22.0;
			for (int32 Kind = 0; Kind < 2; ++Kind)
			{
				const AirDesk::Card::Count* const Of = Kind == 0 ? C.Fighters : C.Bombers;
				if (Of[0].Flew + Of[1].Flew <= 0)
				{
					continue;
				}
				// (the bar clear of the figures before it, also of a thousand-bomber raid's: "172 of 2,510")
				const double BarAt = FMath::Max(C.Bombers[0].Flew, C.Bombers[1].Flew) >= 1000 || FMath::Max(C.Fighters[0].Flew, C.Fighters[1].Flew) >= 1000 ? 124.0 : 100.0;
				Write(Kind == 0 ? TEXT("FIGHTERS LOST") : TEXT("BOMBERS LOST"), CX + 26.0, CY2 + 1.0, SmallCaps(), InkSoft, 22);
				for (int32 Side = 0; Side < 2; ++Side)
				{
					if (Of[Side].Flew <= 0)
					{
						// (aircraft burned on their field by a raid on it never flew: 51 bombers of Lorraine's stood as "none here")
						Write(Of[Side].Lost > 0 ? FString::Printf(TEXT("%d on the ground"), Of[Side].Lost) : FString(TEXT("none here")), Cols[Side], CY2, LineFace, InkSoft, 22);
						continue;
					}
					const FString Figure = FString::FormatAsNumber(Of[Side].Lost);
					Write(Figure, Cols[Side], CY2 - 1.0, FigureFace, DeskInk, 22);
					Write(TEXT("of ") + FString::FormatAsNumber(Of[Side].Flew), Cols[Side] + FMath::Max(34.0, WideOf(Figure, FigureFace) + 8.0), CY2, LineFace, InkSoft, 22);
					const double BarX = Cols[Side] + BarAt, BarW = FMath::Max(0.0, ColW - BarAt), Share = FMath::Clamp(static_cast<double>(Of[Side].Lost) / Of[Side].Flew, 0.0, 1.0);
					Fill(BarX, CY2 + 4.0, BarW, 9.0, Gone, 22);
					// (filled as far as the loss goes, as the land battle's card has it: the row says LOST)
					Fill(BarX, CY2 + 4.0, BarW * Share, 9.0, Side == 0 ? Brass : BarSlate, 23);
				}
				CY2 += 24.0;
			}
			if (HitShips > 0)
			{
				// (what the bombs did to the fleet under them, in the column of the side whose ships they are)
				const double ShipsX = Cols[S.Desk.MySideIndex() == 0 ? 1 : 0];
				const int32 Sunk = S.Desk.ShipsSunk();
				const FString Figure = FString::FromInt(HitShips);
				Write(TEXT("SHIPS HIT"), CX + 26.0, CY2 + 1.0, SmallCaps(), InkSoft, 22);
				Write(Figure, ShipsX, CY2 - 1.0, FigureFace, DeskInk, 22);
				if (Sunk > 0)
				{
					// (those lost to fire are burnt out, not sunk: the picture behind the card still shows them afloat)
					const int32 Ablaze = FMath::Clamp(S.Desk.ShipsAblaze(), 0, Sunk), Down = Sunk - Ablaze;
					FString Lost = Down > 0 ? FString::Printf(TEXT("%d sunk"), Down) : FString();
					if (Ablaze > 0)
					{
						Lost += FString(Lost.IsEmpty() ? TEXT("") : TEXT(", ")) + FString::Printf(TEXT("%d burnt out"), Ablaze);
					}
					Write(Lost, ShipsX + FMath::Max(34.0, WideOf(Figure, FigureFace) + 8.0), CY2, LineFace, DeskInk, 22);
				}
				CY2 += 24.0;
			}
			CY2 += 10.0;
		}
		Write(TEXT("IN THE AIR"), CX + 26.0, CY2, SmallCaps(), InkSoft, 22);
		CY2 += 18.0;
		for (const FLaid& Each : Laid)
		{
			Write(Each.Words, CX + 26.0, CY2, *Each.Face, Each.Ink, 22);
			CY2 += 18.0;
		}
		CY2 += Breath;
		for (int32 Whose = 0; Whose < 2; ++Whose)
		{
			const double At = CX + 26.0 + (Whose == 1 ? (Room + 24.0) * 0.5 : 0.0);
			for (int32 K = 0; K < Rolls[Whose].Num(); ++K)
			{
				Write(Rolls[Whose][K].Words, At, CY2 + 18.0 * K, *Rolls[Whose][K].Face, Rolls[Whose][K].Ink, 22);
			}
		}
		CY2 += 18.0 * RowsHigh() + Breath;
		for (const FString& Piece : ReckonLines)
		{
			Write(Piece, CX + 26.0, CY2, ReckonFace, InkSoft, 22);
			CY2 += 18.0;
		}
		if (TipLines.Num() > 0)
		{
			CY2 += 10.0;
			Write(TEXT("NEXT TIME"), CX + 26.0, CY2, SmallCaps(), InkSoft, 22);
			CY2 += 18.0;
			for (const FString& Piece : TipLines)
			{
				Write(Piece, CX + 26.0, CY2, LineFace, DeskInk, 22);
				CY2 += 18.0;
			}
		}
		if (bClear)
		{
			// (its right edge on the words' own and its key in a cap, as the land battle's)
			const FAirPens Pen(Geometry, OutDrawElements, LayerId);
			const FSlateFontInfo Face = Typed(10.0f, true, 30);
			const double Wd = Pen.CapWidth(TEXT("CONTINUE"), TEXT("ENTER"), Face), BX = CX + CW - 26.0 - Wd, BY = CY + CH - 40.0;
			Pen.CapButton(TEXT("CONTINUE"), TEXT("ENTER"), BX, BY, 26.0, Face, true, 25);
			Buttons.Add({ FSlateRect(static_cast<float>(BX), static_cast<float>(BY), static_cast<float>(BX + Wd), static_cast<float>(BY + 26.0)), TEXT("continue") });
		}
		else
		{
			Button(TEXT("CONTINUE"), TEXT("continue"), CX + CW - 26.0 - 110.0, CY + CH - 40.0, true, true, 25);
		}
	}
	return LayerId + 26;
}

void SAirBattleScreen::Do(const FString& Action)
{
	if (Action == TEXT("cards"))
	{
		// (the squadron cards' next page, where three rows cannot hold them all; the painting brings it round to the first)
		++CardPage;
		return;
	}
	if (!Battle.IsValid())
	{
		return;
	}
	if (Action.StartsWith(TEXT("group:")))
	{
		Battle->TakeSquadron(FCString::Atoi(*Action.Mid(6)), false);
	}
	else if (Action.StartsWith(TEXT("wing:")))
	{
		TakeCard(FCString::Atoi(*Action.Mid(5)), false);
	}
	else if (Action == TEXT("fighters"))
	{
		Battle->TakeFighters();
	}
	else if (Action == TEXT("pace:slower") || Action == TEXT("pace:faster"))
	{
		StepPace(Action == TEXT("pace:faster"));
	}
	else if (Action == TEXT("moment"))
	{
		Battle->NextMoment();
	}
	else if (Action == TEXT("map"))
	{
		bMapFolded = !bMapFolded;
	}
	else if (Action == TEXT("lock"))
	{
		Battle->LockSquadron();
	}
	else if (Action.StartsWith(TEXT("speed:")))
	{
		const double Speed = FCString::Atod(*Action.Mid(6));
		if (Speed > 0.0)
		{
			SpeedBefore = Speed;
		}
		Battle->SetSpeed(Speed);
	}
	else if (Action == TEXT("yes") || Action == TEXT("no"))
	{
		Battle->Answer(Action == TEXT("yes"));
	}
	else
	{
		Battle->Press(Action);
	}
}

void SAirBattleScreen::TakeCard(int32 K, bool bAdd)
{
	const FAirBattleState* S = Battle.IsValid() ? Battle->GetState() : nullptr;
	const std::vector<int> Up = S ? WingsOf(*S, bWingCards).Up(K) : std::vector<int>();
	if (Up.size() == 1)
	{
		Battle->TakeSquadron(Up.front(), bAdd);
	}
	else if (!Up.empty())
	{
		Battle->TakeSquadrons(Up, bAdd);
	}
}

bool SAirBattleScreen::MayStepBack(const FAirBattleState& S) const
{
	return !S.bFlying && S.FlyBars <= 0.0 && S.Curtain <= 0.0 && S.Cut.Cover() <= 0.0 && !S.bCard && !S.bOver && S.Question == 0 && S.Clock.Speed > 0.0 && !bLeftDown;
}

FCursorReply SAirBattleScreen::OnCursorQuery(const FGeometry& Geometry, const FPointerEvent& Event) const
{
	// (the pointer goes with his screen, and comes back as it moves)
	return Stays() <= 0.0f ? FCursorReply::Cursor(EMouseCursor::None) : SLeafWidget::OnCursorQuery(Geometry, Event);
}

FReply SAirBattleScreen::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Battle.IsValid())
	{
		Battle->HandMoved();
	}
	bTouched = true;
	if (Stays() <= 0.5f)
	{
		return FReply::Handled(); // (his screen has stepped aside: a click brings it back and does nothing he could not see)
	}
	if (Battle.IsValid() && Battle->GetState() && Battle->GetState()->bFlying)
	{
		const FVector2D Film = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
		if (FirstWordAt.Right > FirstWordAt.Left && FirstWordAt.ContainsPoint(Film))
		{
			Battle->GiveFirstWord(); // (the row "flyFirstOrders": the film's one button, and the film runs on)
			return FReply::Handled();
		}
		Battle->Press(TEXT("skip")); // (any click during the flyover takes command)
		return FReply::Handled();
	}
	const FVector2D Local = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	RestedFrom = -1.0e9; // (he has done what the sentence under the pointer told him he can: PaintHint)
	if (bClear && Battle.IsValid() && Battle->GetState() && Battle->GetState()->Question == 0)
	{
		const FButton* Over = ButtonAt(Local);
		const int32 Squadron = Over && Over->Action.StartsWith(TEXT("group:")) ? FCString::Atoi(*Over->Action.Mid(6)) : -1;
		// (a right click on the map of the sky, or on an enemy's mark there, is an order; on a card it is nothing)
		if (Event.GetEffectingButton() == EKeys::RightMouseButton && (SkyMap.Holds(Local) || Over))
		{
			if (SkyMap.Holds(Local) && SkyMap.Scale > 0.0)
			{
				bPointed = bPointed || Battle->GetState()->HandHas(true);
				const AirSkyMap::Spot There = SkyMap.ToBoard(Local.X, Local.Y);
				Battle->OrderOnBoard(There.X, There.Y, Squadron);
			}
			return FReply::Handled();
		}
		if (Over && Over->Action.StartsWith(TEXT("wing:")))
		{
			TakeCard(FCString::Atoi(*Over->Action.Mid(5)), Event.IsShiftDown());
			return FReply::Handled();
		}
		if (Squadron >= 0)
		{
			Battle->TakeSquadron(Squadron, Event.IsShiftDown());
			return FReply::Handled();
		}
		if (!Over && SkyMap.Holds(Local))
		{
			return FReply::Handled(); // (the map's bare sky: no click on what flies behind it)
		}
	}
	if (const FButton* Hit = ButtonAt(Local))
	{
		Do(Hit->Action);
		return FReply::Handled();
	}
	if (!Battle.IsValid())
	{
		return FReply::Unhandled();
	}
	if (Event.GetEffectingButton() == EKeys::RightMouseButton)
	{
		bPointed = bPointed || (Battle->GetState() && Battle->GetState()->HandHas(true));
		Battle->OrderAt(ToPixels(Geometry, Local));
		return FReply::Handled();
	}
	if (Event.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bLeftDown = true;
		bDragging = false;
		PressedAt = Local;
		return FReply::Handled().CaptureMouse(SharedThis(this));
	}
	return FReply::Unhandled();
}

FReply SAirBattleScreen::OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Battle.IsValid())
	{
		Battle->HandMoved();
	}
	// (the second press of a double click comes here in place of OnMouseButtonDown)
	bTouched = true;
	if (!Battle.IsValid() || Event.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return FReply::Unhandled();
	}
	const FAirBattleState* S = Battle->GetState();
	if (S && S->bFlying)
	{
		Battle->Press(TEXT("skip"));
		return FReply::Handled();
	}
	const FVector2D Local = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	if (const FButton* Hit = ButtonAt(Local))
	{
		// (the chase view's steps pressed quickly twice step twice; any other button is pressed once, as before: a
		// second press of HAND IT OVER must never be read as an answer to a question no longer asked)
		if (Hit->Action.StartsWith(TEXT("ride:")))
		{
			Do(Hit->Action);
		}
		else if (Hit->Action.StartsWith(TEXT("group:")))
		{
			Battle->RideSquadron(FCString::Atoi(*Hit->Action.Mid(6))); // (the plainer screen: a card or a mark on the map)
		}
		else if (S && Hit->Action.StartsWith(TEXT("wing:")))
		{
			// (a formation's card: behind the one of its squadrons he looks at, else its first)
			const std::vector<int> Up = WingsOf(*S, bWingCards).Up(FCString::Atoi(*Hit->Action.Mid(5)));
			if (!Up.empty())
			{
				Battle->RideSquadron(std::find(Up.begin(), Up.end(), S->Watch) != Up.end() ? S->Watch : Up.front());
			}
		}
		return FReply::Handled();
	}
	if (bClear && SkyMap.Holds(Local))
	{
		return FReply::Handled();
	}
	// The chase view: a double click on a squadron's tag, his or the enemy's, rides behind its leader.
	Battle->RideAt(ToPixels(Geometry, Local));
	return FReply::Handled();
}

FReply SAirBattleScreen::OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Event.GetEffectingButton() != EKeys::LeftMouseButton || !bLeftDown)
	{
		return FReply::Unhandled();
	}
	bLeftDown = false;
	if (!bDragging && Battle.IsValid())
	{
		Battle->PickAt(ToPixels(Geometry, Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition())), Event.IsShiftDown());
	}
	bDragging = false;
	return FReply::Handled().ReleaseMouseCapture();
}

FReply SAirBattleScreen::OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	// (the row "flyRoam": a hand on the mouse, not one that lies still or trembles: the engine calls this for that too)
	const FVector2D Pointer = Event.GetScreenSpacePosition();
	if (Battle.IsValid() && FVector2D::Distance(Pointer, HandAt) > 3.0)
	{
		HandAt = Pointer;
		Battle->HandMoved();
	}
	if (bClear)
	{
		HoverAt = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
		// (the engine calls this for a mouse that lies still too, whenever what is under it is drawn anew)
		if (FVector2D::Distance(HoverAt, RestedAt) > 1.5)
		{
			RestedAt = HoverAt;
			RestedFrom = FPlatformTime::Seconds();
			bTouched = true;
		}
	}
	if (!bLeftDown || !Battle.IsValid())
	{
		return FReply::Unhandled();
	}
	const FVector2D Local = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	if (!bDragging && FVector2D::Distance(Local, PressedAt) > 4.0)
	{
		bDragging = true;
	}
	if (bDragging)
	{
		Battle->Orbit(Event.GetCursorDelta());
	}
	return FReply::Handled();
}

FReply SAirBattleScreen::OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event)
{
	bTouched = true;
	if (Battle.IsValid())
	{
		Battle->HandMoved();
		Battle->Zoom(Event.GetWheelDelta());
	}
	return FReply::Handled();
}

FReply SAirBattleScreen::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	bTouched = true;
	if (!Battle.IsValid())
	{
		return FReply::Unhandled();
	}
	Battle->HandMoved();
	const FAirBattleState* S = Battle->GetState();
	const FKey Key = Event.GetKey();
	if (S && S->bFlying)
	{
		// (any key pressed during the flyover takes command; a key still held from before it began only repeats, and
		// keeps the film: the cloud pre-check's note on round 5)
		// (the row "flyFirstOrders": U is the word the film asks for, and takes last time's back; else nothing once given; the film runs on)
		if (Key == EKeys::U && S->bFirstOrders && (S->First.Given() || Battle->FirstWordOffered()))
		{
			Battle->GiveFirstWord();
		}
		else if (!Event.IsRepeat())
		{
			Battle->Press(TEXT("skip"));
		}
		return FReply::Handled();
	}
	if (Key == EKeys::Escape)
	{
		if (S && S->Question != 0)
		{
			Battle->Answer(false);
		}
		else if (S && S->bClose && !S->bCard)
		{
			Battle->Press(TEXT("ride")); // (out of the close view, back to the strategy view)
		}
		// (the rows "flyLockOn" and "flyFollowKeep": let go of the aircraft flown with, else of the squadron followed; off,
		// neither is ever set)
		else if (S && S->LockKey >= 0 && !S->bCard)
		{
			Battle->Press(TEXT("unlock"));
		}
		else if (S && S->Watch >= 0 && !S->bCard)
		{
			Battle->Press(TEXT("unwatch"));
			if (bClear)
			{
				Battle->LetGoOfHand();
			}
		}
		else if (bClear && S && !S->Hand.empty() && !S->bCard)
		{
			Battle->LetGoOfHand();
		}
		return FReply::Handled();
	}
	if (S && S->bClose && !S->bCard && (Key == EKeys::Left || Key == EKeys::Right || Key == EKeys::Up || Key == EKeys::Down))
	{
		// The chase view's steps: left and right along the squadron, up and down to the last or next squadron.
		Battle->Press(Key == EKeys::Left ? TEXT("ride:prev") : Key == EKeys::Right ? TEXT("ride:next") : Key == EKeys::Up ? TEXT("ride:up") : TEXT("ride:down"));
		return FReply::Handled();
	}
	if (S && S->Question != 0 && (Key == EKeys::Y || Key == EKeys::N))
	{
		Battle->Answer(Key == EKeys::Y); // (the question's own keys, the same in the land and the sea battle)
		return FReply::Handled();
	}
	if (Key == EKeys::Enter && S && (S->bCard || S->Question != 0))
	{
		if (S->bCard)
		{
			Battle->Press(TEXT("continue"));
		}
		else
		{
			Battle->Answer(false); // (KEEP FIGHTING is the default)
		}
		return FReply::Handled();
	}
	if (bClear && S && !S->bCard)
	{
		if (const uint32 Bit = ViewBit(Key))
		{
			ViewKeys |= Bit;
			return FReply::Handled();
		}
		if (ClearKey(Event, *S))
		{
			return FReply::Handled();
		}
	}
	if (Key == EKeys::H) { Battle->Press(TEXT("hold")); }
	else if (Key == EKeys::R) { Battle->Press(TEXT("breakoff")); }
	else if (Key == EKeys::C) { Battle->Press(TEXT("ride")); }
	else if (Key == EKeys::SpaceBar)
	{
		if (S && S->Clock.Speed > 0.0)
		{
			SpeedBefore = S->Clock.Speed;
			Battle->SetSpeed(0.0);
		}
		else
		{
			Battle->SetSpeed(SpeedBefore > 0.0 ? SpeedBefore : 1.0);
		}
	}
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

// ---- The plainer screen's parts (release 2, the row "flyClearHud"). -------------------------------------------------

void SAirBattleScreen::PaintTop(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 LayerId, const FAirBattleState& S) const
{
	const FAirPens Pen(Geometry, Out, LayerId, Stays());
	const FVector2D Size = Geometry.GetLocalSize();
	const double NameRoom = Size.X * 0.5 - 190.0 - 8.0 - 27.0 - 14.0 - 22.0;
	float NameSize = 16.0f;
	const FString Name = Wide(S.Words.Title);
	while (NameSize > 11.0f && Pen.WideOf(Name, Serif(TEXT("Bold"), NameSize)) > NameRoom)
	{
		NameSize -= 1.0f;
	}
	const FSlateFontInfo NameFace = Serif(TEXT("Bold"), NameSize);
	Pen.Write(Pen.Cut(Name, NameFace, NameRoom), 22.0, 9.0 + 0.7 * (16.0 - NameSize), NameFace, Cream, 2);
	{
		// (under it his chance, in words; a raid with no card has the chance now alone)
		const bool bRaider = S.Desk.MySideIndex() == 0;
		const double Card = S.Board.CardChance > 0.0 ? (bRaider ? S.Board.CardChance : 1.0 - S.Board.CardChance) : -1.0;
		const double Raiders = S.Desk.Head().Chance, ChanceNow = S.Desk.DefendRead() ? 1.0 - Raiders : Raiders;
		const FSlateFontInfo SubFace = Typed(9.5f);
		const FString Full = Wide(AirHudWords::ChanceLine(Card, ChanceNow));
		FString Fits = Pen.WideOf(Full, SubFace) <= NameRoom ? Full : Wide(AirHudWords::ChanceLine(-1.0, ChanceNow));
		if (Pen.WideOf(Fits, SubFace) > NameRoom)
		{
			Fits = Wide(AirHudWords::ChanceLine(-1.0, ChanceNow, true));
		}
		// (fighters against fighters, and the raid on its way home: there is nothing left to have a chance of. It said "about
		// 76%" over a sky without an enemy in it)
		const bool bFought = AirHudWords::ForTheSky(S.Board.PlaceKind) && !S.Board.bFields && S.Desk.Head().bWinding;
		Pen.Write(Pen.Cut(S.bOver ? FString(TEXT("The battle is over")) : bFought ? FString(TEXT("The fighting is over")) : Fits, SubFace, NameRoom), 22.0, 37.0, SubFace, Muted, 2);
	}
	const FString Clock = Wide(S.Words.Clock);
	const FSlateFontInfo ClockFace = Typed(16.0f, true);
	Pen.Write(Clock, Size.X - 22.0 - Pen.WideOf(Clock, ClockFace), 8.0, ClockFace, Cream, 2);
	if (S.bCard || S.bOver)
	{
		// (over: the pace and the orders do nothing any more, so they are gone with it, seconds before the card)
		return;
	}
	struct FTop
	{
		const TCHAR* Label;
		const TCHAR* Key;
		const TCHAR* Action;
		bool bLit;
	};
	TArray<FTop> Tops;
	Tops.Add({ TEXT("PAUSE"), TEXT("SPACE"), TEXT("speed:0"), S.Clock.Speed <= 0.0 });
	Tops.Add({ TEXT("\u00D7\u00BD"), TEXT(""), TEXT("speed:0.5"), FMath::IsNearlyEqual(S.Clock.Speed, 0.5) });
	Tops.Add({ TEXT("\u00D71"), TEXT(""), TEXT("speed:1"), FMath::IsNearlyEqual(S.Clock.Speed, 1.0) });
	Tops.Add({ TEXT("\u00D72"), TEXT(""), TEXT("speed:2"), FMath::IsNearlyEqual(S.Clock.Speed, 2.0) });
	Tops.Add({ TEXT("\u00D74"), TEXT(""), TEXT("speed:4"), FMath::IsNearlyEqual(S.Clock.Speed, 4.0) });
	Tops.Add({ TEXT("\u2212"), TEXT(""), TEXT("pace:slower"), false });
	Tops.Add({ TEXT("+"), TEXT(""), TEXT("pace:faster"), false });
	if (!S.bReplay)
	{
		// (all of them out of the fight already: its words stay in their place, so that nothing moves under the pointer, and
		// are no button)
		Tops.Add({ TEXT("ALL BREAK OFF"), TEXT("L"), S.Words.bAllHome ? TEXT("") : TEXT("breakoffall"), false });
	}
	const FSlateFontInfo Face = Typed(9.5f, true, 20);
	double Whole = -5.0;
	for (const FTop& Each : Tops)
	{
		Whole += Pen.CapWidth(Each.Label, Each.Key, Face) + 5.0;
	}
	double X = Size.X - 22.0 - Whole;
	for (const FTop& Each : Tops)
	{
		if (!Each.Action[0])
		{
			Pen.Write(Each.Label, X + 9.0, 40.0, Face, Muted, 5);
			X += Pen.CapWidth(Each.Label, Each.Key, Face) + 5.0;
			continue;
		}
		const double Wd = Pen.CapButton(Each.Label, Each.Key, X, 36.0, 24.0, Face, Each.bLit, 3);
		Buttons.Add({ FSlateRect(static_cast<float>(X), 36.0f, static_cast<float>(X + Wd), 60.0f), Each.Action });
		X += Wd + 5.0;
	}
}

FSlateRect SAirBattleScreen::PaintStanding(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 LayerId, const FAirBattleState& S) const
{
	const FAirPens Pen(Geometry, Out, LayerId, S.Words.NearLine.empty() ? Stays() : static_cast<float>(Rest.Keeps()));
	const FVector2D Size = Geometry.GetLocalSize();
	const bool bRaider = S.Desk.MySideIndex() == 0;
	const AirDesk::RaidClock::Part Now = S.Desk.Countdown().Now();
	// (the bombs gone and down, or every bomber turned back: what is left to do. A raid on troops goes on while its
	// fighters are still going down on them, so there the rules' own word that it winds up is waited for; and his clock's
	// THE BOMBS ARE FALLING is not said beside an aim that has done with them)
	AirHudWords::Stage At = AirHudWords::Stage::Coming;
	const bool bWaits = S.Desk.StillFalling() || (S.Board.PlaceKind == "ground" && !S.Desk.Head().bWinding) || (!bRaider && Now == AirDesk::RaidClock::Part::BombsAway);
	const AirDesk::RaidClock::Home Home = S.Desk.Countdown().GoingHome();
	if (!bWaits && Home != AirDesk::RaidClock::Home::No)
	{
		At = !bRaider && S.Words.bAllHome ? AirHudWords::Stage::Over : Home == AirDesk::RaidClock::Home::Bombed ? AirHudWords::Stage::Bombed : AirHudWords::Stage::TurnedBack;
	}
	const bool bBombsGone = At != AirHudWords::Stage::Coming;
	if (AirHudWords::ForTheSky(S.Board.PlaceKind) && !S.Board.bFieldsAlone)
	{
		// (a fight for the sky goes on when its bombs are gone; it is over once the raid is on its way home and nobody fights)
		const bool bWinding = S.Desk.Head().bWinding;
		At = bWinding && S.Words.bAllHome ? AirHudWords::Stage::Over : bWinding && !bRaider ? AirHudWords::Stage::TurnedBack : AirHudWords::Stage::Coming;
	}
	const AirHudWords::Aim Goal = AirHudWords::AimAt(S.Board, S.Desk.MySideIndex(), S.Desk.CanStrafe(), bRaider ? S.Words.RunLine : S.Words.TheirLine, At);
	const bool bToFall = Now == AirDesk::RaidClock::Part::ToTarget || Now == AirDesk::RaidClock::Part::OnRun;
	// (over: who won, by the side the card will name, for the seconds before it)
	const int32 Won = !S.bOver ? -1 : S.Desk.Winner() == "att" ? 0 : S.Desk.Winner() == "def" ? 1 : -1;
	const double Raiders = S.Desk.Head().Chance, MyChance = S.Desk.MySideIndex() == 0 ? Raiders : S.Desk.DefendRead() ? 1.0 - Raiders : -1.0;
	const AirHudWords::Standing Stands = AirHudWords::StandingOf(S.Board, S.Desk.Head(), S.Desk.MySideIndex(), S.Words.TheirSide, bToFall,
		S.Desk.ShipsHit(), S.Desk.ShipsSunk(), Won, S.Desk.StillFalling(), S.Desk.ShipsAblaze(), MyChance, bBombsGone, At == AirHudWords::Stage::Over);
	const FSlateFontInfo GoalFace = Typed(Won < 0 ? 11.0f : 13.0f, true, 20), WordFace = Typed(10.0f, true, 20), WhyFace = Typed(10.0f);
	const FString GoalLine = Won < 0 ? Wide(Goal.Line()) : FString(Stands.Way > 0 ? TEXT("YOU WON THE AIR BATTLE") : TEXT("YOU LOST THE AIR BATTLE")), Word = Won < 0 ? Wide(Stands.Word) : FString();
	FString Why = Wide(Stands.Why);
	if (S.Board.PlaceKind == "ground" && !S.Words.AimState.empty())
	{
		Why += (Why.IsEmpty() ? TEXT("") : TEXT("  \u00B7  ")) + Wide(S.Words.AimState); // (a raid on troops: what the column has lost)
	}
	const double WordW = Pen.WideOf(Word, WordFace), Between = Why.IsEmpty() || Word.IsEmpty() ? 0.0 : 14.0;
	const double StandW = WordW + Between + Pen.WideOf(Why, WhyFace);
	const FString Near = Wide(S.Words.NearLine); // (his raid near breaking off, and why: a line of its own, amber)
	const double NearW = Pen.WideOf(Near, WordFace);
	const double Wd = FMath::Max3(Pen.WideOf(GoalLine, GoalFace), StandW, NearW) + 28.0, Ht = Near.IsEmpty() ? 46.0 : 65.0;
	const double X = (Size.X - Wd) * 0.5, Y = 66.0 + 7.0;
	Pen.Fill(X, Y, Wd, Ht, Plate, 5);
	Pen.Write(GoalLine, (Size.X - Pen.WideOf(GoalLine, GoalFace)) * 0.5, Y + (Won < 0 ? 5.0 : 3.0), GoalFace, Won < 0 ? BrightBrass : Stands.Way > 0 ? Ahead : Amber, 6);
	const double WX = (Size.X - StandW) * 0.5;
	Pen.Write(Word, WX, Y + 25.0, WordFace, Stands.Way > 0 ? Ahead : Stands.Way < 0 ? Amber : Muted, 6);
	Pen.Write(Why, WX + WordW + Between, Y + 25.0, WhyFace, Cream, 6);
	Pen.Write(Near, (Size.X - NearW) * 0.5, Y + 44.0, WordFace, Amber, 6);
	return FSlateRect(static_cast<float>(X), static_cast<float>(Y), static_cast<float>(X + Wd), static_cast<float>(Y + Ht));
}

FSlateRect SAirBattleScreen::PaintMoment(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 LayerId, const FAirBattleState& S, const FSlateRect& Under) const
{
	if (!bNextMoment)
	{
		return Under;
	}
	// (its room is kept for it whether it is up or not: the messages at the left and the words at the right do not wrap anew
	// or hop as it comes and goes)
	const double Width = Geometry.GetLocalSize().X, Most = 560.0;
	const FSlateRect Room(FMath::Min(Under.Left, static_cast<float>((Width - Most) * 0.5)), Under.Top, FMath::Max(Under.Right, static_cast<float>((Width + Most) * 0.5)), Under.Bottom + 33.0f);
	const AirMoments::Moment* M = !S.bFlying && S.Question == 0 ? S.Moments.Offered() : nullptr;
	const bool bQuiet = !M && !S.bFlying && S.Question == 0 && S.Moments.Quiet();
	if (!M && !bQuiet)
	{
		return Room;
	}
	const FAirPens Pen(Geometry, Out, LayerId);
	const FSlateFontInfo Face = Typed(10.0f, true, 20);
	const FString Key = TEXT("N"), Does = bQuiet ? Wide(S.QuietPass.Says()) : FString(TEXT("GO THERE"));
	const double CapW = Pen.WideOf(Key, FAirPens::KeyFace()) + 11.0, DoesW = Pen.WideOf(Does, Face), Beside = 14.0 + 18.0 + DoesW + 8.0 + CapW + 10.0;
	FString Name;
	if (const AirDesk::Tag* Of = M ? S.TagOf(M->Group) : nullptr; Of && Of->bMine)
	{
		FSlateFontInfo NameFace = Face;
		Name = CardName(Pen, Of->Name, 190.0, NameFace);
	}
	const FString Words = M ? Wide(AirMoments::Says(*M, std::string(TCHAR_TO_UTF8(*Name)))) : Wide(S.Moments.QuietSays());
	const bool bTrouble = M && M->bTrouble;
	const double Wd = Pen.WideOf(Words, Face) + Beside, Ht = 28.0, X = (Width - Wd) * 0.5, Y = Under.Bottom + 5.0;
	Pen.Edged(X, Y, Wd, Ht, bTrouble ? Amber : Brass, Leather, 5);
	if (bTrouble)
	{
		Pen.Fill(X + 1.0, Y + 1.0, 4.0, Ht - 2.0, Amber, 7);
	}
	Pen.Write(Words, X + 14.0, Y + 6.0, Face, Cream, 7);
	const double CapX = X + Wd - 10.0 - CapW;
	Pen.Write(Does, CapX - 8.0 - DoesW, Y + 6.0, Face, BrightBrass, 7);
	Pen.Edged(CapX, Y + 5.0, CapW, 18.0, Cream * FLinearColor(1.0f, 1.0f, 1.0f, 0.7f), Leather, 7);
	Pen.Write(Key, CapX + 5.5, Y + 6.0, FAirPens::KeyFace(), Cream, 9);
	Buttons.Add({ FSlateRect(static_cast<float>(X), static_cast<float>(Y), static_cast<float>(X + Wd), static_cast<float>(Y + Ht)), TEXT("moment") });
	return Room;
}

void SAirBattleScreen::PaintFirstWord(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 LayerId, const FAirBattleState& S, double BandTop) const
{
	const bool bGiven = S.bFirstOrders && S.First.Given();
	if (!Battle.IsValid() || !(bGiven || Battle->FirstWordOffered()))
	{
		return;
	}
	const FAirPens Pen(Geometry, Out, LayerId);
	const FVector2D Size = Geometry.GetLocalSize();
	const FString Label = Wide(AirFirstOrders::FilmAsks(S.First)), Says = Wide(AirFirstOrders::FilmSays(S.First));
	const FSlateFontInfo Face = Typed(12.0f, true), SaysFace = Serif(TEXT("Regular"), 13.0f);
	const double Wd = Pen.CapWidth(Label, TEXT("U"), Face) + 14.0, Ht = 32.0, SaysW = Pen.WideOf(Says, SaysFace);
	// (over the picture's lower edge, in the middle, where the film's own words stand under it)
	const double X = FMath::RoundToDouble((Size.X - Wd) * 0.5), Y = FMath::RoundToDouble(BandTop - 66.0);
	Pen.Fill((Size.X - SaysW) * 0.5 - 10.0, Y + Ht + 3.0, SaysW + 20.0, 23.0, FLinearColor(0.0f, 0.0f, 0.0f, 0.55f), 1);
	Pen.Write(Says, (Size.X - SaysW) * 0.5, Y + Ht + 5.0, SaysFace, Cream, 2);
	Pen.CapButton(Label, TEXT("U"), X, Y, Ht, Face, bGiven, 1, Wd);
	if (!bGiven || S.First.Waits())
	{
		FirstWordAt = FSlateRect(static_cast<float>(X), static_cast<float>(Y), static_cast<float>(X + Wd), static_cast<float>(Y + Ht));
	}
}

SAirBattleScreen::FFoot SAirBattleScreen::PaintFoot(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 LayerId, const FAirBattleState& S) const
{
	const FAirPens Pen(Geometry, Out, LayerId, Stays());
	const FVector2D Size = Geometry.GetLocalSize();
	const bool bLive = !S.bReplay && !S.bOver;
	const FSlateFontInfo Face = Typed(10.0f, true, 20);
	auto Press = [this](double X, double Y, double Wd, double Ht, const FString& Action)
	{
		Buttons.Add({ FSlateRect(static_cast<float>(X), static_cast<float>(Y), static_cast<float>(X + Wd), static_cast<float>(Y + Ht)), Action });
	};
	FFoot Foot;

	// ---- The column at the right, from the foot up: the staff, the map of the sky, the views. In the film view only the
	// way out of it. ----
	const double CX = Size.X - FootIn - ColumnW, Half = (ColumnW - 4.0) * 0.5, RowH = 26.0;
	double CY = Size.Y - FootUnder;
	SkyMap = FSkyMap();
	if (!S.bClose)
	{
		if (bLive)
		{
			CY -= RowH;
			Pen.CapButton(TEXT("HAND TO THE STAFF"), TEXT("B"), CX, CY, RowH, Typed(9.5f, true), false, 7, ColumnW);
			Press(CX, CY, ColumnW, RowH, TEXT("staff"));
			CY -= 4.0;
		}
		if (bMapFolded)
		{
			CY -= RowH;
			Pen.CapButton(TEXT("MAP OF THE SKY"), TEXT("M"), CX, CY, RowH, Typed(9.5f, true), false, 7, ColumnW);
			Press(CX, CY, ColumnW, RowH, TEXT("map"));
		}
		else
		{
			CY -= MapH;
			static_cast<AirSkyMap::Frame&>(SkyMap) = SkyMapNow(S, CX, CY, ColumnW, MapH);
			PaintSkyMap(Geometry, Out, LayerId, S);
		}
		CY -= 4.0;
	}
	CY -= RowH;
	{
		const double FilmX = S.bLockOn && !S.bClose ? CX : CX + (S.bClose ? 0.0 : Half + 4.0);
		const double FilmW = S.bClose ? ColumnW : Half;
		Pen.CapButton(S.bClose ? TEXT("LEAVE THE FILM") : TEXT("FILM"), S.bClose ? TEXT("ESC") : TEXT("C"), FilmX, CY, RowH, Face, S.bClose, 7, FilmW);
		Press(FilmX, CY, FilmW, RowH, TEXT("ride"));
		if (S.bLockOn && !S.bClose)
		{
			Pen.CapButton(TEXT("LOCK ON"), TEXT("J"), CX + Half + 4.0, CY, RowH, Face, S.LockKey >= 0, 7, Half);
			Press(CX + Half + 4.0, CY, Half, RowH, TEXT("lock"));
		}
	}
	Pen.Fill(CX - 5.0, CY - 5.0, ColumnW + 10.0, Size.Y - FootUnder - CY + 10.0, FLinearColor(Plate.R, Plate.G, Plate.B, 0.6f), 6);
	Foot.ColumnLeft = CX - 5.0;
	Foot.ColumnTop = CY - 5.0;

	// ---- A card for each of his squadrons: its number, its name, how many still fly and what it is doing. Where there are
	// so many that a card is too narrow for a count and a task side by side, the task has a line of its own; more than one
	// row holds stand in two, and in three where two rows cannot hold them (a late-war raid of 25 groups had cards for 22
	// of them and none for the rest). More than three rows hold: the last place turns the page. ----
	const double Right = CX - 16.0;
	const FWings Mine = WingsOf(S, bWingCards);
	double Top = Size.Y - FootUnder;
	if (!S.bClose && Mine.Num() > 0)
	{
		constexpr double Gap = 6.0, Least = 96.0, Narrow = 132.0;
		const double Room = Right - FootIn;
		const int32 Fit = FMath::Max(1, static_cast<int32>((Room + Gap) / (Least + Gap)));
		const int32 Rows = FMath::Clamp((Mine.Num() + Fit - 1) / Fit, 1, 3), Across = FMath::Min(Fit, (Mine.Num() + Rows - 1) / Rows);
		const double CW = FMath::Clamp((Room - Gap * (Across - 1)) / Across, Least, 260.0);
		const bool bTall = CW < Narrow;
		const double High = CardH + (bTall ? 13.0 : 0.0);
		Top -= Rows * High + (Rows - 1) * Gap;
		// (the pages: every place a card where all of them fit, else the last place is the button that turns the page)
		const int32 Places = Rows * Across, APage = Mine.Num() > Places ? FMath::Max(1, Places - 1) : Places;
		const int32 Pages = FMath::Max(1, (Mine.Num() + APage - 1) / APage);
		CardPage = CardPage % Pages;
		const int32 First = CardPage * APage;
		if (Pages > 1)
		{
			const double X = FootIn + ((Places - 1) % Across) * (CW + Gap), Y = Top + ((Places - 1) / Across) * (High + Gap);
			Pen.Fill(X, Y, CW, High, Leather, 7);
			Pen.Write(TEXT("MORE"), X + 7.0, Y + 4.0, Typed(9.5f, true), BrightBrass, 8);
			// (shorter where the card is narrow: "1 TO 32 OF 61" ran out of it)
			const FSlateFontInfo CountFace = Typed(8.7f);
			const int32 LastOne = FMath::Min(First + APage, Mine.Num());
			FString Counted = FString::Printf(TEXT("%d TO %d OF %d"), First + 1, LastOne, Mine.Num());
			Counted = Pen.WideOf(Counted, CountFace) > CW - 11.0 ? FString::Printf(TEXT("%d-%d OF %d"), First + 1, LastOne, Mine.Num()) : Counted;
			Pen.Write(Pen.Cut(Counted, CountFace, CW - 9.0), X + 7.0, Y + (bTall ? 21.0 : 23.0), CountFace, Cream, 8);
			Press(X, Y, CW, High, TEXT("cards"));
		}
		// (one size for the names of the whole page: where one of them needs the smaller letters, all have them)
		FSlateFontInfo PageFace = Typed(9.5f, true);
		for (int32 K = First; K < FMath::Min(First + APage, Mine.Num()) && PageFace.Size > 9.0f; ++K)
		{
			CardName(Pen, Mine.At(K).Name, CW - 26.0 - 8.0, PageFace);
		}
		for (int32 K = First; K < FMath::Min(First + APage, Mine.Num()); ++K)
		{
			const AirWings::Wing& Card = Mine.At(K);
			const std::vector<int> Up = Mine.Up(K);
			const AirDesk::Tag& T = *Mine.Tags[Card.Of.front()];
			const AirShow::Group* G = GroupOf(S, T.Id);
			const bool bGone = Up.empty();
			const double X = FootIn + ((K - First) % Across) * (CW + Gap), Y = Top + ((K - First) / Across) * (High + Gap);
			const bool bHeld = Card.Whole() ? AllInHand(S, Up) : InHand(S, T.Id);
			if (bHeld)
			{
				Pen.Fill(X - 2.0, Y - 2.0, CW + 4.0, High + 4.0, BrightBrass, 6);
			}
			Pen.Fill(X, Y, CW, High, bGone ? Track : Paper, 7);
			if (K < 9)
			{
				Pen.Fill(X + 5.0, Y + 5.0, 15.0, 15.0, bGone ? Leather : DeskInk, 8);
				Pen.Write(FString::FromInt(K + 1), X + 8.6, Y + 4.0, Typed(9.5f, true), bGone ? Muted : BrightBrass, 9);
			}
			else
			{
				// (no key takes these: the number alone, as its mark on the small map has it)
				Pen.Write(FString::FromInt(K + 1), X + 5.0, Y + 5.5, Typed(8.0f, true), bGone ? Muted : InkSoft, 9);
			}
			FSlateFontInfo NameFace = PageFace;
			const FString Name = CardName(Pen, Card.Name, CW - 26.0 - 8.0, NameFace);
			Pen.Write(Name, X + 26.0, Y + (NameFace.Size < 9.0f ? 5.5 : 4.0), NameFace, bGone ? Muted : DeskInk, 8);
			Pen.Aircraft(T.bFighter, X + CW - 25.0, Y + (bTall ? 19.0 : 21.0), 19.0, bGone ? Muted : InkSoft, 8);
			const AirWings::Doing Does = AirWings::DoingOf(Mine.His, Card);
			const bool bWarn = Does.bWarn;
			// (of a whole formation where its squadrons differ: "5 OF 8 FIGHTING")
			const FString Doing = (Does.Say < Does.All ? FString::Printf(TEXT("%d OF %d "), Does.Say, Does.All) : FString()) + Wide(Does.Word);
			const FSlateFontInfo UnderFace = Typed(8.7f), DoingFace = Typed(8.7f, bWarn);
			const FString Count = bGone ? FString() : FString::FromInt(AirWings::Aircraft(Mine.His, Card)) + (CW >= 200.0 ? TEXT(" AIRCRAFT  ") : TEXT("  "));
			const double CountW = bTall ? 0.0 : Pen.WideOf(Count, UnderFace), DoingRoom = CW - 7.0 - (bTall ? 4.0 : 28.0 + CountW);
			Pen.Write(Count, X + 7.0, Y + (bTall ? 21.0 : 23.0), UnderFace, DeskInk, 8);
			// (shorter where the card is narrow, step by step, so that no word is cut in the middle)
			static const TCHAR* const Fewer[][2] = { { TEXT("BESIDE THE BOMBERS"), TEXT("ESCORTING") }, { TEXT("ABOVE THE BOMBERS"), TEXT("ESCORTING") }, { TEXT("AHEAD OF THE BOMBERS"), TEXT("AHEAD") },
				{ TEXT("ON THE BOMB RUN"), TEXT("BOMB RUN") }, { TEXT("HEADING HOME"), TEXT("GOING HOME") }, { TEXT("ON THE GROUND"), TEXT("WAITING") }, { TEXT("PATROLLING"), TEXT("PATROL") },
				{ TEXT("IN THE SEARCHLIGHTS"), TEXT("LIT UP") }, { TEXT("CIRCLING FOR THE GREEN"), TEXT("CIRCLING") }, { TEXT("CORKSCREWING"), TEXT("DODGING") }, { TEXT("GOING HOME"), TEXT("HOME") },
				{ TEXT("FLYING IN"), TEXT("INBOUND") }, { TEXT("ESCORTING"), TEXT("ESCORT") } };
			FString Word = Wide(Does.Word), Said = Doing;
			for (const auto& Pair : Fewer)
			{
				if (Pen.WideOf(Said, DoingFace) > DoingRoom && Word == Pair[0])
				{
					Word = Pair[1];
					Said = Does.Say < Does.All ? FString::Printf(TEXT("%d/%d "), Does.Say, Does.All) + Word : Word; // ("5/8 FIGHTING")
				}
			}
			if (Does.Say < Does.All && Pen.WideOf(Said, DoingFace) > DoingRoom)
			{
				Said = FString::Printf(TEXT("%d/%d "), Does.Say, Does.All) + Word;
				Said = Pen.WideOf(Said, DoingFace) > DoingRoom ? Word : Said;
			}
			Pen.Write(Pen.Cut(Said, DoingFace, DoingRoom), X + 7.0 + CountW, Y + (bTall ? 37.0 : 23.0), DoingFace, bGone ? Muted : bWarn ? InkRed : InkSoft, 8);
			if (!bGone && !Card.Whole())
			{
				Pen.Fill(X, Y + High - 4.0, CW, 4.0, Leather, 8);
				Pen.Fill(X, Y + High - 4.0, CW * LeftOf(G), 4.0, BarGold, 9);
				Press(X, Y, CW, High, FString::Printf(TEXT("group:%d"), T.Id));
			}
			else if (!bGone)
			{
				// (a piece of the bar for each squadron: how much of it still flies, empty where it is gone)
				const double Piece = (CW + 2.0) / static_cast<double>(Card.Of.size());
				double PX = X;
				for (const int Place : Card.Of)
				{
					const AirDesk::Tag& Each = *Mine.Tags[Place];
					Pen.Fill(PX, Y + High - 4.0, Piece - 2.0, 4.0, Leather, 8);
					Pen.Fill(PX, Y + High - 4.0, Each.bGone ? 0.0 : (Piece - 2.0) * LeftOf(GroupOf(S, Each.Id)), 4.0, BarGold, 9);
					PX += Piece;
				}
				Press(X, Y, CW, High, FString::Printf(TEXT("wing:%d"), K));
			}
		}
		Top -= 8.0;
	}

	// ---- The orders the squadrons in hand can take, and only those: over the cards, from the left, a second row where the
	// first has no room. ----
	struct FOrder
	{
		FString Label, Key, Action;
		bool bLit = false;
		double Wd = 0.0;
	};
	TArray<FOrder> Orders;
	const bool bBombers = S.HandHas(false), bFighters = S.HandHas(true);
	// (nothing in his hand but squadrons out of ammunition: no order would turn them back, so the screen offers none; not
	// where he may strafe a column, for there they still take their orders)
	const FString Spent = bLive && !S.Desk.CanStrafe() ? Wide(AirHand::SpentSays(S.Show.Groups(), S.Desk.MySideIndex(), S.Hand, bAllFighters)) : FString();
	FString Lead;
	if (!bLive)
	{
		Lead = S.bClose || !S.bReplay ? FString() : FString(TEXT("A recorded battle: it plays as it was fought. Click a squadron to watch it."));
	}
	else if (S.Hand.empty())
	{
		// (every squadron of his going home: there is none left to order)
		// (until his first order: that nothing is owed. His pilots fight as well without him, and the words that only asked for
		// orders read to a new player as if they waited for him; the land battle's first line says the same of his staff)
		Lead = S.bClose || S.Words.bAllHome ? FString() : S.bOrderGiven ? FString(TEXT("Click a squadron, or press its number, to give it orders."))
			: FString(TEXT("Your pilots fight by themselves. To lead them, click a squadron or press its number."));
		// (the row "flyAllFighters": and all his fighters at once, where there are several)
		if (bAllFighters && !S.bClose && S.Question == 0 && AirHand::Fighters(S.Show.Groups(), S.Desk.MySideIndex(), false).size() > 1)
		{
			Orders.Add({ TEXT("ALL FIGHTERS"), TEXT("0"), TEXT("fighters"), false });
		}
	}
	else
	{
		const AirDesk::Tag* First = S.TagOf(S.Hand.front());
		const AirShow::Group* G = GroupOf(S, S.Hand.front());
		for (const int Id : S.Hand)
		{
			const AirShow::Group* Each = GroupOf(S, Id);
			if (Each && Each->bFighter)
			{
				G = Each;
				break;
			}
		}
		// (a formation in hand, all of it and no other: its name)
		const int32 Card = Mine.CardOf(First);
		const bool bWhole = Card >= 0 && Mine.At(Card).Whole() && Mine.Up(Card).size() == S.Hand.size() && AllInHand(S, Mine.Up(Card));
		if ((S.Hand.size() == 1 && First) || bWhole)
		{
			FSlateFontInfo NameFace = Typed(10.0f, true);
			Lead = CardName(Pen, bWhole ? Mine.At(Card).Name : First->Name, 210.0, NameFace);
		}
		else
		{
			Lead = FString::Printf(TEXT("%d SQUADRONS"), static_cast<int32>(S.Hand.size()));
		}
		if (bFighters && Spent.IsEmpty())
		{
			const bool bEscort = G && G->Job == "escort";
			// (read for the defender, he has no bombers of his own for his fighters to stay close to or range ahead of)
			if (!S.Desk.DefendRead())
			{
				Orders.Add({ TEXT("STAY CLOSE"), TEXT("G"), TEXT("close"), bEscort && G->Role == "close" });
				Orders.Add({ TEXT("RANGE AHEAD"), TEXT("T"), TEXT("ahead"), bEscort && G->Role != "close" && G->Role != "top" });
			}
			Orders.Add({ TEXT("HUNT"), TEXT("F"), TEXT("hunt"), G && G->Job == "hunt" });
			if (S.Desk.CanStrafe())
			{
				Orders.Add({ TEXT("STRAFE THE COLUMN"), TEXT(""), TEXT("strafe"), G && G->Job == "strafe" });
			}
			Orders.Add({ TEXT("HOLD"), TEXT("H"), TEXT("hold"), false });
		}
		// (release 2, the row flyNight: Brian, 25 December 2026, "Fly the night raid"; which flares, and the corkscrew, first
		// in the row as they are what a night raid is flown by)
		if (const AirShow::Group* Night = NightGroupOf(S))
		{
			if (!NightBombed(S))
			{
				Orders.Add({ TEXT("BOMB ON THE RED"), TEXT(""), TEXT("flares:red"), !Night->Dark.bGreen });
				Orders.Add({ TEXT("WAIT FOR THE GREEN"), TEXT(""), TEXT("flares:green"), Night->Dark.bGreen });
			}
			Orders.Add({ TEXT("CORKSCREW"), TEXT("Z"), TEXT("corkscrew"), Night->Dark.Screw > 0.0 });
		}
		if (Spent.IsEmpty())
		{
			const double Alt = GroupOf(S, S.Hand.front()) ? GroupOf(S, S.Hand.front())->CountAlt : 4500.0;
			Orders.Add({ TEXT("LOW"), TEXT(""), TEXT("low"), Alt < 3150.0 });
			Orders.Add({ TEXT("MIDDLE"), TEXT(""), TEXT("middle"), Alt >= 3150.0 && Alt < 5850.0 });
			Orders.Add({ TEXT("HIGH"), TEXT(""), TEXT("high"), Alt >= 5850.0 });
			if (bBombers)
			{
				Orders.Add({ TEXT("DROP BOMBS NOW"), TEXT(""), TEXT("jettison"), false });
			}
			Orders.Add({ TEXT("BREAK OFF"), TEXT("R"), TEXT("breakoff"), false });
		}
	}
	const double OrderGap = 6.0;
	const bool bNamed = (Orders.Num() > 0 || !Spent.IsEmpty()) && !S.Hand.empty(); // (whose orders these are)
	const FSlateFontInfo LeadFace = bNamed ? Typed(10.0f, true) : Typed(10.0f);
	const double LeadW = Lead.IsEmpty() ? 0.0 : Pen.WideOf(Lead, LeadFace) + 16.0;
	// (the rows: what goes in each, from the first)
	TArray<TArray<FOrder>> Rows;
	double At = FootIn + (LeadW > 0.0 ? LeadW + OrderGap : 0.0);
	for (FOrder& Each : Orders)
	{
		Each.Wd = Pen.CapWidth(Each.Label, Each.Key, Face);
		if (Rows.Num() == 0 || At + Each.Wd > Right)
		{
			if (Rows.Num() > 0)
			{
				At = FootIn;
			}
			Rows.AddDefaulted();
		}
		Rows.Last().Add(Each);
		At += Each.Wd + OrderGap;
	}
	const int32 RowsHigh = FMath::Max(Rows.Num(), Lead.IsEmpty() ? 0 : 1);
	double RowY = Top - RowsHigh * OrderH - FMath::Max(0, RowsHigh - 1) * 4.0;
	if (RowsHigh > 0)
	{
		Top = RowY;
	}
	if (!Lead.IsEmpty())
	{
		Pen.Fill(FootIn, RowY, LeadW, OrderH, Plate, 6);
		Pen.Write(Lead, FootIn + 8.0, RowY + 6.0, LeadFace, bNamed ? BrightBrass : Cream, 7);
	}
	for (int32 K = 0; K < Rows.Num(); ++K)
	{
		double X = FootIn + (K == 0 && LeadW > 0.0 ? LeadW + OrderGap : 0.0);
		for (const FOrder& Each : Rows[K])
		{
			Pen.CapButton(Each.Label, Each.Key, X, RowY, OrderH, Face, Each.bLit, 7);
			Press(X, RowY, Each.Wd, OrderH, Each.Action);
			X += Each.Wd + OrderGap;
		}
		RowY += OrderH + 4.0;
	}
	// (the row flyOrderWords: what the order he just gave with a key does, for as long as it takes to read twice; under the
	// pointer the button says it itself)
	const FString Given = S.bOrderWords && bLive && bFighters && !S.bClose && S.Question == 0 && FPlatformTime::Seconds() - S.OrderedAt < AirHudWords::OrderStands && !ButtonAt(HoverAt)
		? OrderSays(S, S.Ordered) : FString();
	if (!Given.IsEmpty())
	{
		const TArray<FString> Lines = Pen.Broken(Given, Typed(10.0f), Right - FootIn - 16.0);
		double Wd = 0.0;
		for (const FString& Each : Lines)
		{
			Wd = FMath::Max(Wd, Pen.WideOf(Each, Typed(10.0f)));
		}
		const double High = 8.0 + 16.0 * Lines.Num();
		Top -= OrderGap + High;
		Pen.Fill(FootIn, Top, Wd + 16.0, High, Plate, 6);
		for (int32 K = 0; K < Lines.Num(); ++K)
		{
			Pen.Write(Lines[K], FootIn + 8.0, Top + 4.0 + 16.0 * K, Typed(10.0f), Cream, 7);
		}
	}
	// (with fighters in hand, until the player has sent some with the right button once: that it can be done. It gives way
	// to the sentence of a button under the pointer)
	else if (bLive && bFighters && (!bPointed || !Spent.IsEmpty()) && !S.bClose && S.Question == 0 && !ButtonAt(HoverAt))
	{
		const FString Tip = Pen.Cut(Spent.IsEmpty() ? FString(TEXT("Right-click an enemy to attack it, or a place in the sky or on the map to fly there.")) : Spent, Typed(10.0f), Right - FootIn - 16.0);
		Top -= OrderGap + 24.0;
		Pen.Fill(FootIn, Top, Pen.WideOf(Tip, Typed(10.0f)) + 16.0, 24.0, Plate, 6);
		Pen.Write(Tip, FootIn + 8.0, Top + 4.0, Typed(10.0f), Cream, 7);
	}
	Foot.Top = Top - 6.0;
	return Foot;
}

FString SAirBattleScreen::OrderSays(const FAirBattleState& S, const FString& Action) const
{
	// (the rows flyFirstOrders and flyOrderWords: HIGH says whether the fighters in hand would be up in time)
	if ((S.bFirstOrders || S.bOrderWords) && Action == TEXT("high"))
	{
		return Wide(AirFirstOrders::HighSays(AirFirstOrders::Weigh(S.Show.Groups(), S.Desk.MySideIndex(), S.Hand, S.Board.TargetX, S.Board.TargetY, S.Board.Scale).Now));
	}
	return S.bOrderWords ? Wide(AirHudWords::OrderSays(std::string(TCHAR_TO_UTF8(*Action)), S.Desk.DefendRead())) : FString();
}

AirSkyMap::Frame SAirBattleScreen::SkyMapNow(const FAirBattleState& S, double X, double Y, double Wd, double Ht) const
{
	const AirSkyMap::Frame All = AirSkyMap::Whole(X, Y, Wd, Ht, S.Board.H, S.Board.TargetX);
	if (!bSkyZoom)
	{
		return All;
	}
	const double Now = FPlatformTime::Seconds(), Dt = MapLookOf == static_cast<const void*>(&S) ? FMath::Clamp(Now - MapLookAt, 0.0, 0.25) : 0.0;
	if (MapLookOf != static_cast<const void*>(&S))
	{
		MapLookOf = static_cast<const void*>(&S);
		MapLook = AirSkyMap::Frame();
		MapAim = AirSkyMap::Aim();
	}
	MapLookAt = Now;
	// (still under his pointer, for three seconds from its last move: what he is about to press stays where it is)
	if (MapLook.W > 0.0 && All.Holds(HoverAt.X, HoverAt.Y) && Now - RestedFrom < 3.0)
	{
		MapLook.X = X;
		MapLook.Y = Y;
		return MapLook;
	}
	std::vector<AirSkyMap::Formation> Sky;
	for (const AirDesk::Tag& T : S.Words.Tags)
	{
		if (const AirShow::Group* G = OnMap(S, T))
		{
			Sky.push_back({ { G->X, G->Y }, T.bMine });
		}
	}
	MapLook = AirSkyMap::Ease(MapLook, AirSkyMap::Fit(All, Sky, { S.Board.TargetX, S.Board.TargetY }, S.Board.TargetR, MapAim), Dt);
	return MapLook;
}

void SAirBattleScreen::PaintSkyMap(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 LayerId, const FAirBattleState& S) const
{
	const FAirPens Pen(Geometry, Out, LayerId, Stays());
	const FSkyMap& M = SkyMap;
	// (the raid flies from the map's left to the target at its right: the board's north is the map's right, its east down)
	auto Put = [&M](double BoardX, double BoardY)
	{
		const AirSkyMap::Spot At = M.ToMap({ BoardX, BoardY });
		return FVector2D(At.X, At.Y);
	};
	auto Held = [&M](FVector2D P, double In) { return FVector2D(FMath::Clamp(P.X, M.X + In, M.X + M.W - In), FMath::Clamp(P.Y, M.Y + In, M.Y + M.H - In)); };
	Pen.Edged(M.X, M.Y, M.W, M.H, Brass, FLinearColor(FColor::FromHex(TEXT("1F2830"))), 7);
	// The land under it, once a battle and as the map draws closer: along each row of the map where the coast's rings are
	// crossed.
	if (MapLandOf != static_cast<const void*>(&S) || MapLand.Num() == 0 || !AirSkyMap::Alike(MapLandAt, M))
	{
		MapLandOf = static_cast<const void*>(&S);
		MapLandAt = M;
		MapLand.Reset();
		const double Step = 2.0;
		for (double Row = 1.0; Row < M.H - 1.0; Row += Step)
		{
			const double BoardX = M.Middle + (Row + Step * 0.5 - M.H * 0.5) / M.Scale;
			std::vector<double> Cuts;
			for (const auto& Ring : S.Board.Land)
			{
				for (size_t K = 0; K < Ring.size(); ++K)
				{
					const auto& A = Ring[K];
					const auto& B = Ring[(K + 1) % Ring.size()];
					if ((A.first <= BoardX) != (B.first <= BoardX))
					{
						Cuts.push_back((A.second + (B.second - A.second) * (BoardX - A.first) / (B.first - A.first) - M.Left) * M.Scale);
					}
				}
			}
			std::sort(Cuts.begin(), Cuts.end());
			for (size_t K = 0; K + 1 < Cuts.size(); K += 2)
			{
				const double From = FMath::Clamp(Cuts[K], 1.0, M.W - 1.0), To = FMath::Clamp(Cuts[K + 1], 1.0, M.W - 1.0);
				if (To - From > 0.5)
				{
					MapLand.Add(FVector(From, Row, To - From));
				}
			}
		}
		if (MapLand.Num() == 0)
		{
			MapLand.Add(FVector::ZeroVector); // (open sea: looked for once)
		}
	}
	for (const FVector& Run : MapLand)
	{
		Pen.Fill(M.X + Run.X, M.Y + Run.Y, Run.Z, FMath::Min(2.0, M.H - 1.0 - Run.Y), FLinearColor(FColor::FromHex(TEXT("3D3A2B"))), 9);
	}
	// In a sky of many squadrons only those he has a key for, holds or watches have their numbers. The rest are small plates
	// under the target's ring and name: 61 numbers over Berlin hid both and one another (the air tester's find of 26 December
	// 2026).
	int32 OnIt = 0;
	for (const AirDesk::Tag& T : S.Words.Tags)
	{
		OnIt += OnMap(S, T) ? 1 : 0;
	}
	const bool bCrowd = OnIt > 28;
	const int32 RingOn = bCrowd ? 11 : 10;
	// The way in, the target and the reach of its guns.
	const FVector2D Target = Put(S.Board.TargetX, S.Board.TargetY);
	auto Ring = [&](double Radius, const FLinearColor& Ink, float Thick)
	{
		TArray<FVector2D> Points;
		if (bSkyZoom)
		{
			// (closer, a circle can be larger than the map: only its arcs inside, none laid along the edge)
			for (int32 K = 0; K <= 64; ++K)
			{
				const double Turn = 2.0 * UE_DOUBLE_PI * K / 64.0;
				const FVector2D P(Target.X + Radius * FMath::Cos(Turn), Target.Y + Radius * FMath::Sin(Turn));
				if (M.Holds(P))
				{
					Points.Add(P);
				}
				if ((!M.Holds(P) || K == 64) && Points.Num() > 0)
				{
					if (Points.Num() > 1)
					{
						Pen.Line(Points, Ink, Thick, RingOn);
					}
					Points.Reset();
				}
			}
			return;
		}
		for (int32 K = 0; K <= 32; ++K)
		{
			const double Turn = 2.0 * UE_DOUBLE_PI * K / 32.0;
			Points.Add(Held(FVector2D(Target.X + Radius * FMath::Cos(Turn), Target.Y + Radius * FMath::Sin(Turn)), 1.0));
		}
		Pen.Line(Points, Ink, Thick, RingOn);
	};
	const bool bSky = S.Board.PlaceKind == "sky" || S.Board.PlaceKind == "superiority";
	const double WayTo = FMath::Min(Target.X - S.Board.TargetR * M.Scale, M.X + M.W - 2.0);
	if (!bSkyZoom || (WayTo > M.X + 2.0 && FMath::Abs(Target.Y - M.Y - M.H * 0.5) < M.H * 0.5 - 2.0))
	{
		Pen.Line({ FVector2D(M.X + 2.0, Target.Y), FVector2D(WayTo, Target.Y) }, Cream * FLinearColor(1.0f, 1.0f, 1.0f, 0.25f), 1.0f, 10);
	}
	if (!bSky || S.Board.bFields)
	{
		Ring(S.Board.FlakR * M.Scale, Alarm * FLinearColor(1.0f, 1.0f, 1.0f, 0.55f), 1.0f);
	}
	Ring(S.Board.TargetR * M.Scale, Cream * FLinearColor(1.0f, 1.0f, 1.0f, 0.8f), 1.2f);
	// Where he looks.
	double EyeX = 0.0, EyeY = 0.0, Way = 0.0;
	if (Battle.IsValid() && Battle->EyeOnBoard(EyeX, EyeY, Way))
	{
		const FVector2D Eye = Held(Put(EyeX, EyeY), 3.0);
		TArray<FVector2D> View;
		for (const double Side : { -27.0, 0.0, 27.0 })
		{
			const double Turn = FMath::DegreesToRadians(Way + Side);
			View.Add(Side == 0.0 ? Eye : Held(FVector2D(Eye.X + 24.0 * FMath::Cos(Turn), Eye.Y + 24.0 * FMath::Sin(Turn)), 2.0));
		}
		Pen.Line(View, Cream * FLinearColor(1.0f, 1.0f, 1.0f, 0.85f), 1.2f, 12);
	}
	// The squadrons: his with their numbers on brass, the enemy's on slate with an aircraft's sign; each nose a short line
	// the way it flies. Marks that would lie on one another step apart, up and down in turn.
	struct FMark
	{
		const AirDesk::Tag* Tag = nullptr;
		FVector2D At = FVector2D::ZeroVector, Nose = FVector2D::ZeroVector;
		int32 Number = 0;
		double Side = 13.0;
	};
	TArray<FMark> Marks;
	auto Mark = [&](const AirDesk::Tag& T, int32 Number, bool bOneOfMany)
	{
		const AirShow::Group* G = OnMap(S, T);
		if (!G)
		{
			return;
		}
		FMark One;
		One.Tag = &T;
		One.Number = Number;
		One.Side = (bOneOfMany || (bCrowd && !(Number >= 1 && Number <= 9))) && !InHand(S, T.Id) && S.Watch != T.Id ? 7.0 : 13.0;
		const double Step = One.Side + 2.0;
		const FVector2D Place = Held(Put(G->X, G->Y), 8.0);
		auto Free = [&](const FVector2D& At)
		{
			return (At.X < M.X + M.W - 29.0 || At.Y > M.Y + 29.0) // (nor over the map's own key)
				&& !Marks.ContainsByPredicate([&At, &One](const FMark& Was)
				{
					const double Apart = (Was.Side + One.Side) * 0.5 + 2.0;
					return FMath::Abs(Was.At.X - At.X) < Apart && FMath::Abs(Was.At.Y - At.Y) < Apart;
				});
		};
		// (its own column first; where that is full from edge to edge, as over a raid of ten squadrons, the next one behind
		// it, then the next ahead, and so on)
		One.At = Place;
		bool bFound = false;
		for (int32 Column = 0; Column <= 26 && !bFound; ++Column)
		{
			const double Aside = (Column % 2 == 1 ? -Step : Step) * ((Column + 1) / 2);
			for (int32 K = 0; K <= 8 && !bFound; ++K)
			{
				const FVector2D Try = Held(FVector2D(Place.X + Aside, Place.Y + (K % 2 == 1 ? 1.0 : -1.0) * Step * ((K + 1) / 2)), 8.0);
				bFound = Free(Try);
				One.At = bFound ? Try : One.At;
			}
		}
		One.Nose = FVector2D(FMath::Cos(G->Face), FMath::Sin(G->Face));
		if (bSkyZoom && One.Side >= 13.0 && FVector2D::Distance(One.At, Place) > 5.0)
		{
			// (stepped aside for another: a thread to the place it is at)
			Pen.Line({ Place, One.At }, T.bMine ? BarGold : BarSlate, 1.0f, 12);
			Pen.Fill(Place.X - 1.5, Place.Y - 1.5, 3.0, 3.0, T.bMine ? BarGold : BarSlate, 12);
		}
		Marks.Add(One);
	};
	{
		// (each with the number of its card; of a formation's squadrons the first still up is drawn large with it, and the
		// others once they are in hand)
		const FWings Mine = WingsOf(S, bWingCards);
		for (const AirDesk::Tag* T : Mine.Tags)
		{
			const int32 K = Mine.CardOf(T);
			const std::vector<int> Up = Mine.Up(K);
			Mark(*T, K + 1, !Up.empty() && Up.front() != T->Id);
		}
		for (const AirDesk::Tag& T : S.Words.Tags)
		{
			if (!T.bMine)
			{
				Mark(T, 0, false);
			}
		}
	}
	if (!bSkyZoom)
	{
		// The target's name at the map's foot, or at its top (left of the map's own key) where a squadron's mark stands on it.
		const FSlateFontInfo PlaceFace = Typed(8.0f, true, 20);
		const FString Place = Pen.Cut(Wide(AirHudWords::MapPlace(S.Board.PlaceName)).ToUpper(), PlaceFace, M.W - 40.0);
		const double Wd = Pen.WideOf(Place, PlaceFace);
		const double X = FMath::Clamp(Target.X - Wd * 0.5, M.X + 5.0, M.X + M.W - 5.0 - Wd), Foot = M.Y + M.H - 16.0, Top = M.Y + 4.0;
		const double TopX = FMath::Max(M.X + 5.0, FMath::Min(X, M.X + M.W - 24.0 - Wd));
		auto Under = [&Marks, Wd](double From, double Y)
		{
			return Marks.ContainsByPredicate([&](const FMark& One) { return One.At.X > From - 8.0 && One.At.X < From + Wd + 8.0 && One.At.Y > Y - 7.0 && One.At.Y < Y + 19.0; });
		};
		const bool bTop = Under(X, Foot) && !Under(TopX, Top);
		double NameX = bTop ? TopX : X, NameY = bTop ? Top : Foot;
		if (Under(X, Foot) && !bTop)
		{
			// (marks on it at the foot and at the top, as over Midway on the MacBook Air's pictures of 25 December, the third
			// squadron's mark printed on the name: along the foot, then along the top, to the place nearest its own that is
			// clear of every mark, in steps of a mark's half so it does not creep with them; none clear, the foot as before)
			double Least = -1.0;
			for (int32 Row = 0; Row < 2; ++Row)
			{
				const double Y = Row == 0 ? Foot : Top, Home = Row == 0 ? X : TopX, Last = Row == 0 ? M.X + M.W - 5.0 - Wd : M.X + M.W - 24.0 - Wd;
				for (double From = M.X + 5.0; From <= Last + 0.01; From += 7.0)
				{
					const double Off = FMath::Abs(From - Home) + (Row == 1 ? 3.0 : 0.0);
					if (!Under(From, Y) && (Least < 0.0 || Off < Least))
					{
						Least = Off;
						NameX = From;
						NameY = Y;
					}
				}
			}
		}
		Pen.Write(Place, NameX, NameY, PlaceFace, Cream * FLinearColor(1.0f, 1.0f, 1.0f, 0.8f), 11);
	}
	if (bSkyZoom)
	{
		// The target's name: under it, or over it where a mark stands there; off the map, at the edge it lies beyond, with an
		// arrow that way.
		const FSlateFontInfo PlaceFace = Typed(8.0f, true, 20);
		const FString Place = Pen.Cut(Wide(AirHudWords::MapPlace(S.Board.PlaceName)).ToUpper(), PlaceFace, M.W - 60.0);
		const double Wd = Pen.WideOf(Place, PlaceFace);
		const FLinearColor Ink = Cream * FLinearColor(1.0f, 1.0f, 1.0f, 0.8f);
		const bool bRight = Target.X > M.X + M.W, bLeft = Target.X < M.X;
		const double X = bRight ? M.X + M.W - 21.0 - Wd : bLeft ? M.X + 21.0 : FMath::Clamp(Target.X - Wd * 0.5, M.X + 5.0, M.X + M.W - 5.0 - Wd);
		auto Clear = [&](double Y)
		{
			return !Marks.ContainsByPredicate([&](const FMark& One) { return One.At.X > X - 9.0 && One.At.X < X + Wd + 9.0 && One.At.Y > Y - 7.0 && One.At.Y < Y + 19.0; });
		};
		const double Low = M.Y + M.H - 16.0, High = M.Y + 4.0;
		const double Y = !Clear(Low) && Clear(High) && X + Wd < M.X + M.W - 24.0 ? High : Low;
		Pen.Write(Place, X, Y, PlaceFace, Ink, 11);
		if (bRight || bLeft)
		{
			const double Tip = bRight ? M.X + M.W - 5.0 : M.X + 5.0, Back = bRight ? -1.0 : 1.0, Line = Y + 6.5;
			Pen.Line({ FVector2D(Tip + 11.0 * Back, Line), FVector2D(Tip, Line) }, Ink, 1.4f, 11);
			Pen.Line({ FVector2D(Tip + 4.0 * Back, Line - 3.5), FVector2D(Tip, Line), FVector2D(Tip + 4.0 * Back, Line + 3.5) }, Ink, 1.4f, 11);
		}
	}
	for (const FMark& One : Marks)
	{
		const bool bHeld = InHand(S, One.Tag->Id), bMine = One.Tag->bMine;
		if (One.Side < 13.0)
		{
			// (one of a crowd: a small plate and its nose, still to be pressed)
			const double Half = One.Side * 0.5;
			Pen.Line({ One.At, FVector2D(One.At.X + 7.0 * One.Nose.X, One.At.Y + 7.0 * One.Nose.Y) }, bMine ? BarGold : BarSlate, 1.4f, 10);
			Pen.Fill(One.At.X - Half, One.At.Y - Half, One.Side, One.Side, bMine ? BarGold : BarSlate, 10);
			Buttons.Add({ FSlateRect(static_cast<float>(One.At.X - Half - 1.0), static_cast<float>(One.At.Y - Half - 1.0), static_cast<float>(One.At.X + Half + 1.0), static_cast<float>(One.At.Y + Half + 1.0)), FString::Printf(TEXT("group:%d"), One.Tag->Id) });
			continue;
		}
		const double X = One.At.X - 6.5, Y = One.At.Y - 6.5;
		Pen.Line({ One.At, FVector2D(One.At.X + 12.0 * One.Nose.X, One.At.Y + 12.0 * One.Nose.Y) }, bMine ? BarGold : BarSlate, 2.0f, 13);
		if (bHeld || S.Watch == One.Tag->Id)
		{
			Pen.Fill(X - 1.5, Y - 1.5, 16.0, 16.0, Cream, 13);
		}
		Pen.Fill(X, Y, 13.0, 13.0, bMine ? BarGold : BarSlate, 14);
		if (bMine)
		{
			if (One.Number > 9)
			{
				Pen.Write(FString::FromInt(One.Number), X + 0.8, Y + 0.6, Typed(6.6f, true), DeskInk, 15);
			}
			else
			{
				Pen.Write(FString::FromInt(One.Number), X + 3.4, Y - 0.5, Typed(8.5f, true), DeskInk, 15);
			}
		}
		else
		{
			Pen.Aircraft(One.Tag->bFighter, X + 1.0, Y + 1.0, 11.0, Cream, 15);
		}
		Buttons.Add({ FSlateRect(static_cast<float>(X - 1.0), static_cast<float>(Y - 1.0), static_cast<float>(X + 14.0), static_cast<float>(Y + 14.0)), FString::Printf(TEXT("group:%d"), One.Tag->Id) });
	}
	// Folded away with M.
	const FSlateFontInfo KeyFace = FAirPens::KeyFace();
	Pen.Edged(M.X + M.W - 19.0, M.Y + 4.0, 15.0, 15.0, Muted * FLinearColor(1.0f, 1.0f, 1.0f, 0.7f), Leather, 12);
	Pen.Write(TEXT("M"), M.X + M.W - 15.4, M.Y + 3.6, KeyFace, Cream, 14);
	Buttons.Add({ FSlateRect(static_cast<float>(M.X + M.W - 21.0), static_cast<float>(M.Y + 2.0), static_cast<float>(M.X + M.W - 2.0), static_cast<float>(M.Y + 21.0)), TEXT("map") });
}

void SAirBattleScreen::PaintHint(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 LayerId, const FAirBattleState& S) const
{
	if (HoverAt.X < 0.0 || HoverAt.Y < 0.0 || bDragging || S.Question != 0 || S.bCard)
	{
		return;
	}
	const FAirPens Pen(Geometry, Out, LayerId, Stays());
	const FVector2D Size = Geometry.GetLocalSize();
	const FButton* Over = ButtonAt(HoverAt);
	FString Says;
	double Middle = HoverAt.X, Top = 0.0, Under = 0.0;
	bool bShip = false;
	if (Over && Over->Action.StartsWith(TEXT("group:")))
	{
		const AirDesk::Tag* T = S.TagOf(FCString::Atoi(*Over->Action.Mid(6)));
		if (!T)
		{
			return;
		}
		Says = Wide(T->Name) + TEXT(", ") + Wide(T->Count) + TEXT(". ")
			+ (T->bMine ? (S.bReplay ? TEXT("Click to watch it, double click to fly behind it.") : TEXT("Click to take it in hand (Shift adds it), double click to fly behind it."))
				: S.HandHas(true) && !S.bReplay ? TEXT("Right click to send your fighters at it, click to watch it.") : TEXT("Click to watch it, double click to fly behind it."));
	}
	else if (Over && Over->Action.StartsWith(TEXT("wing:")))
	{
		const FWings Mine = WingsOf(S, bWingCards);
		const int32 K = FCString::Atoi(*Over->Action.Mid(5));
		if (Mine.Up(K).empty())
		{
			return;
		}
		Says = Wide(Mine.At(K).Name) + FString::Printf(TEXT(", %d squadrons, %d aircraft. "), static_cast<int32>(Mine.Up(K).size()), AirWings::Aircraft(Mine.His, Mine.At(K)))
			+ (S.bReplay ? TEXT("Click to watch it, again for its next squadron, double click to fly behind it.")
				: TEXT("Click to take all of it in hand (Shift adds it), again to look at its next squadron. For one squadron alone, click its mark on the map."));
	}
	else if (Over)
	{
		// (bombs spread with the height only over a place on land: AirDesk's place, not on ships and not on troops)
		const std::string& Kind = S.Desk.Board().PlaceKind;
		const bool bLandAim = Kind != "fleet" && Kind != "harbour" && Kind != "ground";
		Says = Wide(AirHudWords::HintOf(std::string(TCHAR_TO_UTF8(*Over->Action)), S.Desk.ByNight(), bLandAim && S.HandHas(false)));
		const FString Order = S.HandHas(true) ? OrderSays(S, Over->Action) : FString();
		Says = Order.IsEmpty() ? Says : Order;
	}
	else if (SkyMap.Holds(HoverAt))
	{
		Says = S.HandHas(true) && !S.bReplay ? TEXT("The raid flies from left to right. Right click to send the fighters in hand there.") : TEXT("The raid flies from left to right, to the target ring. The outer ring is the reach of the guns on the ground.");
	}
	else if (HoverAt.Y < 66.0 && FMath::Abs(HoverAt.X - Size.X * 0.5) <= 228.0)
	{
		Says = Wide(AirHudWords::BarSays(S.Board));
	}
	else if (Battle.IsValid() && FPlatformTime::Seconds() - RestedFrom < 13.0)
	{
		Says = Battle->ShipHint(ToPixels(Geometry, HoverAt)); // (a ship under it: what she is, and that a click goes to her)
		bShip = true;
	}
	const float Shown = static_cast<float>(AirHudWords::HintShown(FPlatformTime::Seconds() - RestedFrom, static_cast<size_t>(Says.Len())));
	if (Says.IsEmpty() || Shown <= 0.0f)
	{
		return;
	}
	if (Over)
	{
		Middle = (Over->Rect.Left + Over->Rect.Right) * 0.5;
		Top = Over->Rect.Top;
		Under = Over->Rect.Bottom;
	}
	else
	{
		Top = bShip ? HoverAt.Y - 6.0 : SkyMap.Holds(HoverAt) ? SkyMap.Y : 0.0;
		Under = bShip ? HoverAt.Y + 16.0 : 66.0;
	}
	if (SkyMap.Holds(HoverAt))
	{
		Top = SkyMap.Y; // (beside the map's marks it would hide the marks)
	}
	const FSlateFontInfo Face = Serif(TEXT("Regular"), 12.5f);
	const TArray<FString> Lines = Pen.Broken(Says, Face, 420.0);
	double Wd = 0.0;
	for (const FString& Each : Lines)
	{
		Wd = FMath::Max(Wd, Pen.WideOf(Each, Face));
	}
	Wd += 24.0;
	const double Ht = 13.0 + 19.0 * Lines.Num();
	const double X = FMath::Clamp(Middle - Wd * 0.5, 8.0, FMath::Max(8.0, Size.X - 8.0 - Wd));
	const double Y = Top > Size.Y * 0.5 ? Top - 8.0 - Ht : Under + 9.0;
	const auto Faded = [Shown](FLinearColor Ink) { Ink.A *= Shown; return Ink; };
	Pen.Edged(X, Y, Wd, Ht, Faded(Brass), Faded(Paper), 16);
	for (int32 K = 0; K < Lines.Num(); ++K)
	{
		Pen.Write(Lines[K], X + 12.0, Y + 5.0 + 19.0 * K, Face, Faded(DeskInk), 18);
	}
}

void SAirBattleScreen::StepPace(bool bFaster)
{
	const FAirBattleState* S = Battle.IsValid() ? Battle->GetState() : nullptr;
	if (!S)
	{
		return;
	}
	const double Paces[] = { 0.5, 1.0, 2.0, 4.0 };
	const double Now = S->Clock.Speed > 0.0 ? S->Clock.Speed : SpeedBefore;
	int32 At = 1;
	for (int32 K = 0; K < 4; ++K)
	{
		At = FMath::IsNearlyEqual(Now, Paces[K]) ? K : At;
	}
	SpeedBefore = Paces[FMath::Clamp(At + (bFaster ? 1 : -1), 0, 3)];
	Battle->SetSpeed(SpeedBefore);
}

bool SAirBattleScreen::ClearKey(const FKeyEvent& Event, const FAirBattleState& S)
{
	const FKey Key = Event.GetKey();
	const FWings Mine = WingsOf(S, bWingCards);
	static const FKey Numbers[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	for (int32 K = 0; K < 9; ++K)
	{
		if (Key == Numbers[K])
		{
			TakeCard(K, Event.IsShiftDown());
			return true;
		}
	}
	if (bAllFighters && Key == EKeys::Zero)
	{
		Battle->TakeFighters();
		return true;
	}
	if (bNextMoment && Key == EKeys::N)
	{
		Battle->NextMoment();
		return true;
	}
	if (Key == EKeys::Tab)
	{
		// (the next of his cards with a squadron still in the air, after the one in hand)
		const int32 From = S.Hand.empty() ? -1 : Mine.CardOf(S.TagOf(S.Hand.back()));
		for (int32 K = 1; K <= Mine.Num(); ++K)
		{
			const int32 Next = (From + K) % Mine.Num();
			if (!Mine.Up(Next).empty())
			{
				TakeCard(Next, false);
				break;
			}
		}
		return true;
	}
	if (Key == EKeys::Hyphen || Key == EKeys::Subtract || Key == EKeys::Equals || Key == EKeys::Add)
	{
		StepPace(Key == EKeys::Equals || Key == EKeys::Add);
		return true;
	}
	if (Key == EKeys::M)
	{
		bMapFolded = !bMapFolded;
		return true;
	}
	if (Key == EKeys::J)
	{
		Battle->LockSquadron();
		return true;
	}
	if (Key == EKeys::L || Key == EKeys::B)
	{
		if (!S.bReplay && !S.bOver && S.Question == 0 && !(Key == EKeys::L && S.Words.bAllHome))
		{
			Battle->Press(Key == EKeys::L ? TEXT("breakoffall") : TEXT("staff"));
		}
		return true;
	}
	// (release 2, the row flyNight: on a night raid of his own, all his bombers with none in hand)
	if (Key == EKeys::Z && S.Desk.ByNight())
	{
		if (!S.bReplay && S.Question == 0)
		{
			Battle->Press(TEXT("corkscrew"));
		}
		return true;
	}
	const TCHAR* Order = Key == EKeys::H ? TEXT("hold") : Key == EKeys::R ? TEXT("breakoff") : Key == EKeys::G ? TEXT("close") : Key == EKeys::T ? TEXT("ahead") : Key == EKeys::F ? TEXT("hunt") : nullptr;
	if (Order)
	{
		if (S.bOver)
		{
			return true; // (the battle is over: no order is left to give)
		}
		// (an order the hand cannot take says why, where the old screen's keys did nothing)
		const bool bForAll = Key == EKeys::R;
		if (!S.bReplay && S.Hand.empty())
		{
			Battle->Tell(TEXT("Click a squadron, or press its number, first."));
		}
		else if (!S.bReplay && !bForAll && !S.HandHas(true))
		{
			Battle->Tell(TEXT("Only fighters take that order. Bombers fly their course, or break off."));
		}
		else if ((Key != EKeys::G && Key != EKeys::T) || !S.Desk.DefendRead())
		{
			Battle->Press(Order);
		}
		return true;
	}
	return false;
}

FReply SAirBattleScreen::OnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const uint32 Bit = bClear ? ViewBit(Event.GetKey()) : 0u;
	if (Bit == 0u)
	{
		return SLeafWidget::OnKeyUp(Geometry, Event);
	}
	ViewKeys &= ~Bit;
	return FReply::Handled();
}

void SAirBattleScreen::OnMouseLeave(const FPointerEvent& Event)
{
	SLeafWidget::OnMouseLeave(Event);
	HoverAt = FVector2D(-1.0, -1.0);
}

void SAirBattleScreen::OnFocusLost(const FFocusEvent& Event)
{
	SLeafWidget::OnFocusLost(Event);
	ViewKeys = 0u;
}

void SAirBattleScreen::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SLeafWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	if (const FAirBattleState* Now = Battle.IsValid() ? Battle->GetState() : nullptr)
	{
		const bool bHand = bTouched || ViewKeys != 0u;
		Battle->Watches(InDeltaTime, !bHand && MayStepBack(*Now), bHand);
	}
	if (bStepBack)
	{
		const FAirBattleState* Now = Battle.IsValid() ? Battle->GetState() : nullptr;
		// (his raid, or theirs, near breaking off: the plate that says so stands while the rest is away)
		Rest.Step(InDeltaTime, bTouched || ViewKeys != 0u, Now && MayStepBack(*Now), ScreenRest::Rest::After, Now && !Now->Words.NearLine.empty());
	}
	bTouched = false;
	if (ViewKeys == 0u || !Battle.IsValid())
	{
		return;
	}
	const FAirBattleState* S = Battle->GetState();
	if (!S || S->bFlying || S->bCard)
	{
		return;
	}
	// (a quarter of a turn in a second and a half, as the land battle's Q and E; the wheel's own steps for nearer)
	const float Real = FMath::Min(InDeltaTime, 0.1f);
	const double Turn = ((ViewKeys & 1u) ? 1.0 : 0.0) - ((ViewKeys & 2u) ? 1.0 : 0.0);
	if (Turn != 0.0)
	{
		Battle->Orbit(FVector2D(Turn * 240.0 * Real, 0.0));
	}
	const float Nearer = ((ViewKeys & 4u) ? 1.0f : 0.0f) - ((ViewKeys & 8u) ? 1.0f : 0.0f);
	if (Nearer != 0.0f)
	{
		Battle->Zoom(Nearer * 5.0f * Real);
	}
}
