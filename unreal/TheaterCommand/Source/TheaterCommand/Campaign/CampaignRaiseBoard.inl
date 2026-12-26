// (Release 2, Quick building; Brian, 24 December 2026, 13:02Z to 13:21Z: "I'm still confused on how we build vehicles bombers
// fighters ships beyond just infantry", "I want the player to be able to build what they want based on how they want to
// attack or defend", "I want to put a big emphasis on this part of the game, so it's fun and easy to know what is required
// to build these more advanced units", "some of the larger cities should be able to make multiple units at one time".)
//
// THE BUILD SCREEN's UNITS and ON ORDER sides, read inside the class SCampaignOverlay (CampaignHUD.cpp, before
// LayOutPage; LayOutHomeFront turns here while the rules hand over a raise board). Every unit is on one page at once,
// each with its own country's picture, its price, its turns and the signs of what it needs, ticked or crossed; the one
// picked stands large at the side with its checklist in words, one press to put right what is missing, and BUILD; and
// along the foot every factory city with a place for each factory: a picture where something is being built, a sign
// where the place is free. The rules decide everything shown (raiseboard.ts); nothing is worked out here.

/** The BUILD screen's own brushes and buttons, in the UI kit's colours, made once. The page's other buttons are the town card's. */
struct FRaiseLook
{
	FSlateRoundedBoxBrush TagBrass, TagDark, TagAmber, Corner, Panel, Plate, Hair, SlotBusy, SlotFree, SlotGoing, Met, Missing, BarBehind, BarAhead;
	FButtonStyle Chip, ChipOn, Card, CardOn, CardLocked, Plus, City, CityOn, Bare;
	FRaiseLook()
		: TagBrass(FLinearColor(FColor::FromHex(TEXT("E0B872"))), 3.0f)
		, TagDark(FLinearColor(FColor::FromHex(TEXT("0E0B08"))).CopyWithNewOpacity(0.86f), 3.0f, FLinearColor(FColor::FromHex(TEXT("8A6B3B"))), 1.0f)
		, TagAmber(FLinearColor(FColor::FromHex(TEXT("E0A13C"))), 3.0f)
		, Corner(FLinearColor(FColor::FromHex(TEXT("0E0B08"))).CopyWithNewOpacity(0.82f), 4.0f, FLinearColor(FColor::FromHex(TEXT("6E675B"))), 1.0f)
		, Panel(FLinearColor(FColor::FromHex(TEXT("1B150F"))), 5.0f, FLinearColor(FColor::FromHex(TEXT("8A6B3B"))), 1.0f)
		, Plate(FLinearColor(FColor::FromHex(TEXT("120E0A"))).CopyWithNewOpacity(0.9f), 0.0f)
		, Hair(FLinearColor(FColor::FromHex(TEXT("4B3D2D"))), 0.0f)
		, SlotBusy(FLinearColor(FColor::FromHex(TEXT("0E0B08"))), 3.0f, FLinearColor(FColor::FromHex(TEXT("E0B872"))), 1.0f)
		, SlotFree(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f), 3.0f, FLinearColor(FColor::FromHex(TEXT("5C4A35"))), 1.0f)
		, SlotGoing(FLinearColor(FColor::FromHex(TEXT("2D241A"))), 3.0f, FLinearColor(FColor::FromHex(TEXT("8A6B3B"))), 1.0f)
		, Met(FLinearColor(FColor::FromHex(TEXT("2F4A2C"))), 9.0f)
		, Missing(FLinearColor(FColor::FromHex(TEXT("5A2A1E"))), 9.0f)
		, BarBehind(FLinearColor(FColor::FromHex(TEXT("5B8A55"))), 2.0f)
		, BarAhead(FLinearColor(FColor::FromHex(TEXT("8A6B3B"))), 2.0f)
	{
		const FLinearColor Desk(FColor::FromHex(TEXT("211A13"))), Lit(FColor::FromHex(TEXT("2D241A"))), Edge(FColor::FromHex(TEXT("4B3D2D"))), Brass700(FColor::FromHex(TEXT("8A6B3B")));
		const FLinearColor Brass300(FColor::FromHex(TEXT("E0B872"))), Brass200(FColor::FromHex(TEXT("ECC884"))), Ground(FColor::FromHex(TEXT("17120D")));
		auto Make = [](float Round, const FLinearColor& Fill, const FLinearColor& Hover, const FLinearColor& Outline, float Width, const FLinearColor& HoverOutline)
		{
			FButtonStyle Style;
			Style.SetNormal(FSlateRoundedBoxBrush(Fill, Round, Outline, Width));
			Style.SetHovered(FSlateRoundedBoxBrush(Hover, Round, HoverOutline, Width));
			Style.SetPressed(FSlateRoundedBoxBrush(Hover, Round, HoverOutline, Width + 0.5f));
			Style.SetDisabled(FSlateRoundedBoxBrush(Fill, Round, Outline, Width));
			Style.SetNormalPadding(FMargin(0.0f));
			Style.SetPressedPadding(FMargin(0.0f, 1.0f, 0.0f, -1.0f));
			return Style;
		};
		Chip = Make(16.0f, Desk, Lit, Brass700, 1.0f, Brass300);
		ChipOn = Make(16.0f, Brass300, Brass200, Brass300, 1.0f, Brass200);
		Card = Make(4.0f, Desk, Lit, Edge, 1.0f, Brass700);
		CardOn = Make(4.0f, Lit, Lit, Brass300, 2.0f, Brass300);
		CardLocked = Make(4.0f, Ground, Desk, Edge.CopyWithNewOpacity(0.7f), 1.0f, Brass700);
		Plus = Make(4.0f, Brass300, Brass200, Brass300, 1.0f, Brass200);
		City = Make(4.0f, Desk, Lit, Edge, 1.0f, Brass700);
		CityOn = Make(4.0f, Lit, Lit, Brass300, 2.0f, Brass300);
		const FLinearColor Clear(0.0f, 0.0f, 0.0f, 0.0f);
		Bare = Make(3.0f, Clear, Clear, Clear, 1.0f, Brass300);
	}
};

static const FRaiseLook& RaiseLook()
{
	static const FRaiseLook Look;
	return Look;
}

/** The sign of a need, of a way of fighting, or of what a city's place builds: one of SLineIcon's kinds. */
static int32 RaiseSign(const FString& Kind)
{
	static const TMap<FString, int32> Signs = {
		{ TEXT("works"), 41 }, { TEXT("tech"), 42 }, { TEXT("yard"), 43 }, { TEXT("town"), 31 }, { TEXT("line"), 11 }, { TEXT("men"), 18 }, { TEXT("money"), 12 }, { TEXT("rifles"), 52 },
		{ TEXT("friend"), 3 }, { TEXT("field"), 46 }, { TEXT("limit"), 10 }, { TEXT("other"), 10 },
		{ TEXT("break"), 48 }, { TEXT("hold"), 47 }, { TEXT("sky"), 46 }, { TEXT("sea"), 49 }, { TEXT("shore"), 50 },
		{ TEXT("foot"), 18 }, { TEXT("slip"), 43 }, { TEXT("new"), 41 } };
	const int32* Sign = Signs.Find(Kind);
	return Sign ? *Sign : 10;
}

/** One of those signs drawn. A factory's is the very picture the map hangs beside a town's name (Campaign/FactorySign.h), so that a card's need and the place on the map are one sign. */
static TSharedRef<SWidget> RaiseIcon(int32 Sign, float Size, float Weight, const FLinearColor& Ink)
{
	const FSlateBrush* const Works = Sign == 41 ? TheaterFactorySign::Brush() : nullptr;
	if (Works)
	{
		return SNew(SBox).WidthOverride(Size).HeightOverride(Size)[SNew(SImage).Image(Works).ColorAndOpacity(Ink)];
	}
	return SNew(SLineIcon).Kind(Sign).Size(Size).Weight(Weight).Ink(Ink);
}

/**
 * The studio's model for a unit, in its own country's dress: the tank, the gun and the lorry it has by now, its fighter and
 * its bomber, its ships; and the crews with the country's own machine gun, mortar and anti-tank gun ("Team:GER:HmgMG34").
 * The mountain troops and the paratroopers are its own men too, each at something of his own, so that no two of the foot
 * soldiers' cards show the same picture. bOwn: one of the country's own special formations (the Guards, the Marines,
 * Hungary's rapid corps), which stands on the screen beside its kin and must not be the same picture either (the Mac's
 * pictures of 25 December 2026): its machine gunner going forward, and half-tracks where its kin ride in lorries.
 */
static FString RaiseModel(const FString& Tag, const FString& Id, bool bOwn = false)
{
	if (bOwn && (Id == TEXT("inf") || Id == TEXT("mtn") || Id == TEXT("para"))) { return FString(TEXT("Chosen:")) + Tag; }
	if (bOwn && Id == TEXT("mot")) { return FString(TEXT("Hanomag:")) + Tag; }
	if (Id == TEXT("ftr")) { return FMiniatureMesh::MainFighterOf(Tag); }
	if (Id == TEXT("bmr")) { return FMiniatureMesh::MainBomberOf(Tag); }
	if (Id == TEXT("bb")) { return FString(TEXT("Battleship:")) + Tag; }
	if (Id == TEXT("cv")) { return FString(TEXT("Carrier:")) + Tag; }
	if (Id == TEXT("ca")) { return FString(TEXT("Cruiser:")) + Tag; }
	if (Id == TEXT("dd")) { return FString(TEXT("Destroyer:")) + Tag; }
	if (Id == TEXT("ss")) { return FString(TEXT("Submarine:")) + Tag; }
	if (Id == TEXT("tp")) { return FString(TEXT("Ships/Troopship:")) + Tag; } // (the sea battle's own liner turned trooper)
	if (Id == TEXT("mtn")) { return FString(TEXT("Alpine:")) + Tag; }
	if (Id == TEXT("para")) { return FString(TEXT("Airborne:")) + Tag; }
	return ACampaignMapActor::ModelFor(Tag, Id);
}

/** Is what stands on order one of the country's own formations? It comes with its kind and its name alone ("inf", "I Guards Corps"; "Marine corps"), so its card's name is looked for in that ("Guards", "Marines"). */
static bool RaiseIsOwn(const FRaiseScreen& Screen, const FString& Id, const FString& Name)
{
	for (const FRaiseUnit& Unit : Screen.Units)
	{
		if (!Unit.bOwn || Unit.Id != Id)
		{
			continue;
		}
		TArray<FString> Words;
		Unit.Name.ParseIntoArray(Words, TEXT(" "));
		for (const FString& Word : Words)
		{
			if (Word.Len() >= 3 && Word != TEXT("troops") && Word != TEXT("division") && Name.Contains(Word.Left(4)))
			{
				return true;
			}
		}
	}
	return false;
}

static FString RaiseTurns(int32 Count)
{
	return Count == 1 ? FString(TEXT("1 turn")) : FString::Printf(TEXT("%d turns"), Count);
}

/** What a unit costs: money, or for China's corps rifles from its store ("21,300 rifles"). */
static FString RaisePrice(const FRaiseUnit& Unit)
{
	return Unit.Pays.IsEmpty() ? Cash(Unit.Cost) : Unit.Pays;
}

/** The shape of the studio's pictures, 552 by 336 (ACampaignMapActor::GetPortrait): how high one is for its width. */
static constexpr float RaiseShape = 336.0f / 552.0f;

/**
 * A unit's picture at a size, the larger one of the studio's two so that it is sharp on the Mac's screen; dimmed while the
 * unit is out of reach. It keeps its shape: in a place of another shape it fills the place and what stands over is cut
 * off, off its sides alike, off its height by Lift (0 all of it below, 1 all of it above). Until 25 December 2026 it was
 * pressed into the place instead, and the Mac's pictures showed the panel's guns and tanks a sixth too low.
 * Raised: so much more goes off its top, and where that is more than stands over, the place's foot stays bare by the
 * rest: for a place whose foot lies behind a name.
 */
TSharedRef<SWidget> RaisePicture(const FString& Tag, const FString& Id, float Wide, float High, bool bDim, bool bOwn, float Lift = 0.5f, float Raised = 0.0f)
{
	const TSharedPtr<FSlateBrush> Taken = Id.IsEmpty() ? TSharedPtr<FSlateBrush>() : PortraitOf(RaiseModel(Tag, Id, bOwn), true);
	const FVector2D Full(FMath::Max(Wide, High / RaiseShape), FMath::Max(High, Wide * RaiseShape));
	const float Beside = (static_cast<float>(Full.X) - Wide) * 0.5f, Over = static_cast<float>(Full.Y) - High, Above = Over * Lift + Raised;
	TSharedRef<SWidget> Drawn = Taken.IsValid()
		? StaticCastSharedRef<SWidget>(SNew(SPortrait).Picture(Taken).Size(Full))
		: StaticCastSharedRef<SWidget>(SNew(SSpacer).Size(Full));
	return SNew(SBox).WidthOverride(Wide).HeightOverride(High).Clipping(EWidgetClipping::ClipToBounds)
		[
			SNew(SBorder).BorderImage(&NoBrush).Padding(FMargin(-Beside, -Above, -Beside, Above - Over)).ColorAndOpacity(bDim ? FLinearColor(0.42f, 0.41f, 0.40f, 1.0f) : FLinearColor::White)[Drawn]
		];
}

/** How wide a line of words is in a face, in the page's own measure. */
static float RaiseWide(const FString& Words, const FSlateFontInfo& Face)
{
	return static_cast<float>(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Words, Face).X);
}

/**
 * Words that must stay on one line in a narrow card: drawn smaller where they would not fit, never cut. Spare is the share
 * of their width kept free behind them, where a button or the rim of the card follows: small letters are set to whole
 * points of the screen, so a line drawn smaller comes out up to a twentieth wider than it was measured.
 */
static TSharedRef<SWidget> RaiseFit(const FString& Words, const FSlateFontInfo& Face, const FLinearColor& Ink, float Spare = 0.0f)
{
	const float Behind = Spare > 0.0f ? Spare * RaiseWide(Words, Face) : 0.0f;
	return SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Left).VAlign(VAlign_Center)
		[
			SNew(SBox).Padding(FMargin(0.0f, 0.0f, Behind, 0.0f))[SNew(STextBlock).Text(FText::FromString(Words)).Font(Face).ColorAndOpacity(Ink)]
		];
}

/** A line begun with a capital, as every line of a list is: "A shipyard" for the rules' "a shipyard". */
static FString RaiseBegun(FString Words)
{
	if (!Words.IsEmpty())
	{
		Words[0] = FChar::ToUpper(Words[0]);
	}
	return Words;
}

/** A tick in green or a cross in the kit's soft red. (Never drawn under the size asked: the pen keeps its width on the screen, so a sign made smaller runs together into a blot. The Mac, 24 December 2026.) */
static TSharedRef<SWidget> RaiseMark(bool bOk, float Across)
{
	return SNew(SLineIcon).Kind(bOk ? 7 : 44).Size(bOk ? Across : Across + 2.0f).Weight(2.2f).Ink(bOk ? Gain : Alarm);
}

/**
 * The scale the page is drawn at, to measure its parts by. A line's height is rounded to whole dots of the screen, so twenty
 * lines measured at another scale came out a dozen too short, and the panel's list ran that far under its foot.
 */
float RaiseMeasure() const
{
	for (const TSharedPtr<SWidget>& Drawn : { StaticCastSharedPtr<SWidget>(HomeBody), StaticCastSharedPtr<SWidget>(ScreenRoot) })
	{
		if (Drawn.IsValid() && Drawn->GetTickSpaceGeometry().Scale > 0.1f)
		{
			return Drawn->GetTickSpaceGeometry().Scale;
		}
	}
	return 1.0f;
}

/**
 * Words on as many lines as they need at a width that is known. The panel at the side uses these and no text that finds
 * its own width: such a one learns it only when it is drawn, and the panel measures its list before that (RaiseDetail).
 */
static TSharedRef<SWidget> RaiseWords(const FString& Words, const FSlateFontInfo& Face, const FLinearColor& Ink, float Wide)
{
	return SNew(STextBlock).Text(FText::FromString(Words)).Font(Face).ColorAndOpacity(Ink).WrapTextAt(Wide);
}

/** How far away a unit is that he lacks something for: "5 TURNS AWAY"; or why no number of turns brings it, in the rules' words ("NO COAST", "NO PLANS"). */
static FString RaiseFarOff(const FRaiseUnit& Unit)
{
	return Unit.Away > 0 && Unit.Away < 100 ? FString::Printf(TEXT("%s AWAY"), *RaiseTurns(Unit.Away).ToUpper()) : Unit.Tag.IsEmpty() ? FString(TEXT("NOT YET")) : Unit.Tag.ToUpper();
}

/** A month said short where there is little room: "Sep 1940" for "September 1940". Names of four letters stay whole, as in the rules' own words ("June 1940"). */
static FString RaiseMonth(const FString& Month)
{
	return Month.Len() > 9 ? Month.Left(3) + Month.Right(5) : Month;
}

/** Is his staff at work on this unit (release 2, wish.ts)? */
static bool RaiseComes(const FRaiseUnit& Unit)
{
	return Unit.Wish.bValid && Unit.Wish.bOn;
}

/** One stretch of a bar on its track, from and to as shares of the track's length; Mid parts it in two inks, what is behind and what is ahead. */
TSharedRef<SWidget> RaiseBar(float From, float Mid, float To, const FSlateBrush* Behind, const FSlateBrush* Ahead, float High)
{
	const FRaiseLook& Look = RaiseLook();
	const float Start = FMath::Clamp(From, 0.0f, 1.0f), End = FMath::Clamp(To, Start, 1.0f), Part = FMath::Clamp(Mid, Start, End);
	TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox);
	const float Lengths[] = { Start, Part - Start, End - Part, 1.0f - End };
	const FSlateBrush* const Inks[] = { nullptr, Behind, Ahead, nullptr };
	for (int32 Index = 0; Index < 4; ++Index)
	{
		if (Lengths[Index] > 0.001f)
		{
			Line->AddSlot().FillWidth(Lengths[Index])[Inks[Index] ? StaticCastSharedRef<SWidget>(SNew(SImage).Image(Inks[Index])) : StaticCastSharedRef<SWidget>(SNew(SSpacer).Size(FVector2D(1.0, 1.0)))];
		}
	}
	return SNew(SBox).HeightOverride(High)
		[
			SNew(SOverlay)
			+ SOverlay::Slot()[SNew(SImage).Image(&Look.Hair)]
			+ SOverlay::Slot()[Line]
		];
}

/** What stands on a unit's picture: how far off it is, what it is saving for, how many of it are in the force beside it (Mine), or that it suits the way he wants to fight. */
TSharedRef<SWidget> RaiseTag(const FRaiseUnit& Unit, const FString& Plan, float Letters = 7.5f, int32 Mine = 0)
{
	const FRaiseLook& Look = RaiseLook();
	const FLinearColor OnBrass(FColor::FromHex(TEXT("1E1608")));
	FString Words;
	const FSlateBrush* Under = &Look.TagDark;
	FLinearColor Ink = Cream;
	if (RaiseComes(Unit)) // (his staff is at work on it: the month it is here)
	{
		const bool bDated = !Unit.Wish.Ready.IsEmpty();
		Words = bDated ? FString::Printf(TEXT("COMING %s"), *RaiseMonth(Unit.Wish.Ready).ToUpper()) : FString(TEXT("HELD UP"));
		Under = bDated ? &Look.TagBrass : &Look.TagAmber;
		Ink = OnBrass;
	}
	else if (Unit.State == TEXT("locked"))
	{
		Words = RaiseFarOff(Unit);
	}
	else if (Unit.State == TEXT("poor"))
	{
		Words = Unit.Save > 0 ? FString::Printf(TEXT("SAVE %s"), *RaiseTurns(Unit.Save).ToUpper()) : FString(TEXT("TOO DEAR"));
		Under = &Look.TagAmber;
		Ink = OnBrass;
	}
	else if (Unit.State == TEXT("busy"))
	{
		Words = TEXT("ALL BUSY");
	}
	else if (Mine > 0)
	{
		Words = FString::Printf(TEXT("%d IN YOUR FORCE"), Mine);
		Under = &Look.TagBrass;
		Ink = OnBrass;
	}
	else if (!Plan.IsEmpty() && Unit.Plans.Contains(Plan))
	{
		Words = TEXT("GOOD PICK");
		Under = &Look.TagBrass;
		Ink = OnBrass;
	}
	if (Words.IsEmpty())
	{
		return SNullWidget::NullWidget;
	}
	return SNew(SBorder).BorderImage(Under).Padding(FMargin(6.0f, 2.0f, 6.0f, 1.0f))
		[
			SNew(STextBlock).Text(FText::FromString(Words)).Font(Typed(Letters, true, 30)).ColorAndOpacity(Ink)
		];
}

/**
 * The signs of what a unit needs, each with its number and its tick or cross, at one size on every card. Men and money
 * only where they are what is missing. Where they would not all fit, what is missing stands before what is there, and the
 * panel at the side names the rest.
 */
TSharedRef<SWidget> RaiseNeedSigns(const FRaiseUnit& Unit, float Room)
{
	const FSlateFontInfo Number = Serif(TEXT("Regular"), 10.5f);
	const float Sign = 14.0f, Mark = 13.0f, Tight = 3.0f, Apart = 9.0f;
	TArray<bool> Shown;
	Shown.Init(false, Unit.Needs.Num());
	float Used = -Apart;
	for (int32 Pass = 0; Pass < 3; ++Pass) // (first what is missing, then the price where it is not there yet, then what he has)
	{
		for (int32 Index = 0; Index < Unit.Needs.Num(); ++Index)
		{
			const FRaiseNeed& Need = Unit.Needs[Index];
			const bool bMoney = Need.Kind == TEXT("money");
			if (Pass != (Need.bOk ? 2 : bMoney ? 1 : 0) || (Need.bOk && (bMoney || Need.Kind == TEXT("men"))))
			{
				continue;
			}
			const float Wide = Apart + Sign + (Need.Count > 0 ? Tight + RaiseWide(FString::FromInt(Need.Count), Number) : 0.0f) + Tight + (Need.bOk ? Mark : Mark + 2.0f);
			if (Used + Wide <= Room)
			{
				Used += Wide;
				Shown[Index] = true;
			}
		}
	}
	TSharedRef<SHorizontalBox> Signs = SNew(SHorizontalBox);
	bool bFirst = true;
	for (int32 Index = 0; Index < Unit.Needs.Num(); ++Index)
	{
		if (!Shown[Index])
		{
			continue;
		}
		const FRaiseNeed& Need = Unit.Needs[Index];
		TSharedRef<SHorizontalBox> Each = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[RaiseIcon(RaiseSign(Need.Kind), Sign, 1.3f, Need.bOk ? Brass : Cream)];
		if (Need.Count > 0)
		{
			Each->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(Tight, 0.0f, 0.0f, 0.0f)
			[
				SNew(STextBlock).Text(FText::AsNumber(Need.Count)).Font(Number).ColorAndOpacity(Need.bOk ? Muted : Cream)
			];
		}
		Each->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(Tight, 0.0f, 0.0f, 0.0f)[RaiseMark(Need.bOk, Mark)];
		Signs->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(bFirst ? 0.0f : Apart, 0.0f, 0.0f, 0.0f)[Each];
		bFirst = false;
	}
	return Signs;
}

/**
 * One unit: its picture, its name, its price and its turns, and the signs of what it needs. A press anywhere on it shows it
 * large at the side; the brass plus on its corner orders one at once. bAim: its plus is what the guided start points at.
 */
TSharedRef<SWidget> RaiseCard(const FRaiseUnit& Unit, const FString& Tag, const FString& Plan, float Wide, bool bOn, bool bAim, int32 Mine = 0)
{
	const FRaiseLook& Look = RaiseLook();
	const FLinearColor OnBrass(FColor::FromHex(TEXT("1E1608"))), Amber(FColor::FromHex(TEXT("E0A13C")));
	const bool bLocked = Unit.State == TEXT("locked"), bReady = Unit.State == TEXT("ready"), bPoor = Unit.State == TEXT("poor"), bComes = RaiseComes(Unit);
	const float PictureWide = Wide - 4.0f, PictureHigh = FMath::RoundToFloat(PictureWide * RaiseShape);
	const float Side = 7.0f, Room = PictureWide - Side * 2.0f; // (what the words have between the card's edges)
	const FString Key = Unit.Key;
	// (A name too long for the card is said shorter before it is drawn small: "Machine guns" for "Machine gun crews".)
	const FSlateFontInfo NameFace = Serif(TEXT("Bold"), 12.0f);
	FString Name = Unit.Name;
	if (Name.EndsWith(TEXT(" crews")) && RaiseWide(Name, NameFace) > Room * 1.1f)
	{
		Name = Name.LeftChop(6) + TEXT("s");
	}
	// (The price and the turns stand in words and never touch: on the Mac of 24 December the hourglass between them lay
	// on the price's last figure, and on Greece's eight narrow cards on the whole of it. One size for all cards of a row.)
	const float Letters = Room < 104.0f ? 10.0f : 11.0f;
	const FString Price = RaisePrice(Unit), Turns = RaiseTurns(Unit.Turns);
	const FSlateFontInfo PriceFace = Serif(TEXT("Bold"), Letters);
	const FLinearColor PriceInk = bPoor ? Amber : bLocked ? Brass : BrightBrass;

	TSharedRef<SWidget> CornerPiece = SNullWidget::NullWidget;
	if (bReady)
	{
		TSharedRef<SWidget> Plus = SNew(SBox).WidthOverride(24.0f).HeightOverride(24.0f)
			[
				SNew(SButton).ButtonStyle(&Look.Plus).ContentPadding(FMargin(0.0f)).IsFocusable(false).HAlign(HAlign_Center).VAlign(VAlign_Center)
				.ToolTipText(FText::FromString(FString::Printf(TEXT("Order one now: %s, %s, built in %s, ready %s."), *Unit.Name, *RaisePrice(Unit), *Unit.Where, *Unit.Ready)))
				.OnClicked_Lambda([this, Key]() { if (Controller.IsValid()) { Controller->OrderRaise(Key, 1); } return FReply::Handled(); })
				[
					SNew(SLineIcon).Kind(51).Size(14.0f).Weight(2.2f).Ink(OnBrass)
				]
			];
		CornerPiece = bAim ? Aimed(TEXT("order"), Plus) : Plus;
	}
	else if (bComes || !bPoor)
	{
		CornerPiece = SNew(SBox).WidthOverride(24.0f).HeightOverride(24.0f).Visibility(EVisibility::HitTestInvisible)
			[
				SNew(SBorder).BorderImage(&Look.Corner).Padding(FMargin(0.0f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
				[
					SNew(SLineIcon).Kind(bComes ? 19 : bLocked ? 45 : 11).Size(14.0f).Weight(1.4f).Ink(bComes ? BrightBrass : Muted) // (the staff's case where it is at work on it)
				]
			];
	}

	TSharedRef<SWidget> Words = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).HeightOverride(20.0f)[RaiseFit(Name, NameFace, bLocked && !bComes ? Muted : Cream)]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 1.0f, 0.0f, 0.0f)
		[
			SNew(SBox).HeightOverride(18.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SLineIcon).Kind(Unit.Pays.IsEmpty() ? 12 : 52).Size(Letters + 1.0f).Weight(1.3f).Ink(bPoor ? Amber : Brass)]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(3.0f, 0.0f, 0.0f, 0.0f)
				[
					// (rifles, beside their own sign, stand as the bare figure: the word would not fit beside the turns)
					SNew(STextBlock).Text(FText::FromString(Unit.Pays.IsEmpty() ? Price : Price.Left(Price.Find(TEXT(" "))))).Font(PriceFace).ColorAndOpacity(PriceInk)
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(5.0f, 0.0f, 0.0f, 0.0f)
				[
					RaiseFit(Turns, Serif(TEXT("Regular"), Letters), Unit.bFaster && !bLocked ? Gain : bLocked ? Muted : Cream)
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 4.0f)[SNew(SBox).HeightOverride(1.0f)[SNew(SImage).Image(&Look.Hair)]]
		+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(16.0f).HAlign(HAlign_Left)[RaiseNeedSigns(Unit, Room)]];

	return SNew(SBox).WidthOverride(Wide)
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SButton).ButtonStyle(bOn ? &Look.CardOn : bLocked && !bComes ? &Look.CardLocked : &Look.Card).ContentPadding(FMargin(2.0f, 2.0f, 2.0f, 7.0f)).IsFocusable(false)
				.ToolTipText(FText::FromString(bComes ? FString::Printf(TEXT("Your staff is at work on it. %s."), *Unit.Wish.Step) : Unit.Why.IsEmpty() ? FString::Printf(TEXT("Best for %s."), *Unit.Best) : Unit.Why))
				.OnClicked_Lambda([this, Key]() { if (Controller.IsValid()) { Controller->PickRaiseUnit(Key); } return FReply::Handled(); })
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SOverlay)
						+ SOverlay::Slot()[RaisePicture(Tag, Unit.Id, PictureWide, PictureHigh, bLocked && !bComes, Unit.bOwn)]
						+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(0.0f, 0.0f, 0.0f, bComes ? 4.0f : 0.0f)[RaiseTag(Unit, Plan, 7.5f, Mine)]
						+ SOverlay::Slot().VAlign(VAlign_Bottom)[bComes ? RaiseBar(0.0f, Unit.Wish.Share, 1.0f, &Look.TagBrass, &Look.Corner, 4.0f) : SNullWidget::NullWidget] // (how much of the road to it is behind)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(Side, 5.0f, Side, 0.0f)[Words]
				]
			]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0.0f, 6.0f, 6.0f, 0.0f)[CornerPiece]
		];
}

/**
 * Is a whole row of units beyond a country that has no coast? Its heading says so and what would change it, and its cards
 * stay out: in Hungary six ships marked NO COAST took a third of the page, and pushed the factory cities off it.
 */
static bool RaiseShut(const FRaiseScreen& Screen, const FString& Group)
{
	bool bAny = false;
	for (const FRaiseUnit& Unit : Screen.Units)
	{
		if (Unit.Group == Group)
		{
			if (Unit.Tag != TEXT("no coast"))
			{
				return false;
			}
			bAny = true;
		}
	}
	return bAny;
}

/** A row of units under its heading. */
TSharedRef<SWidget> RaiseRow(const FRaiseScreen& Screen, const FRaiseChoice& Group, const FString& Tag, const FString& Plan, const FString& PickedKey, float Wide, int32 Across, bool& bAimed)
{
	TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox);
	TSharedPtr<SHorizontalBox> Line;
	int32 Placed = 0;
	const FRaiseForce* const Force = Plan.IsEmpty() ? nullptr : Screen.Forces.FindByPredicate([&Plan](const FRaiseForce& Each) { return Each.Plan == Plan && !Each.bOn; }); // (release 2, forces.ts)
	const bool bShut = RaiseShut(Screen, Group.Id);
	for (const FRaiseUnit& Unit : Screen.Units)
	{
		if (Unit.Group != Group.Id || bShut)
		{
			continue;
		}
		if (Placed % Across == 0)
		{
			Lines->AddSlot().AutoHeight().Padding(0.0f, Placed == 0 ? 0.0f : 8.0f, 0.0f, 0.0f)[SAssignNew(Line, SHorizontalBox)];
		}
		const bool bAim = !bAimed && Unit.State == TEXT("ready");
		bAimed |= bAim;
		const FRaiseForceRow* const InForce = Force ? Force->Rows.FindByPredicate([&Unit](const FRaiseForceRow& Each) { return Each.Key == Unit.Key; }) : nullptr;
		Line->AddSlot().AutoWidth().VAlign(VAlign_Top).Padding(Placed % Across == 0 ? 0.0f : 8.0f, 0.0f, 0.0f, 0.0f)[RaiseCard(Unit, Tag, Plan, Wide, Unit.Key == PickedKey, bAim, InForce ? InForce->Count : 0)];
		++Placed;
	}
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 5.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(STextBlock).Text(FText::FromString(Group.Label)).Font(SmallCaps()).ColorAndOpacity(BrightBrass)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.0f, 0.0f, 0.0f, 0.0f)[SNew(STextBlock).Text(FText::FromString(Group.Hint)).Font(Serif(TEXT("Italic"), 10.5f)).ColorAndOpacity(Muted)]
		]
		+ SVerticalBox::Slot().AutoHeight()[Lines];
}

/** How wide the words of a line of the checklist are: the panel's 270 between its edges, less the tick, the sign and the room behind each. */
static constexpr float RaisePanelWide = 270.0f, RaiseNeedWide = RaisePanelWide - 26.0f - 25.0f;

/** The press that puts a missing need right: its words, and what it costs and takes. Brass where it can be pressed now. */
TSharedRef<SWidget> RaiseFixButton(const FRaiseNeed& Need, bool bLarge)
{
	const FTownLook& Town = TownLook();
	const FLinearColor OnBrass(FColor::FromHex(TEXT("1E1608")));
	return SNew(SButton).ButtonStyle(Need.bCan ? &Town.Build : &Town.Quiet).ContentPadding(bLarge ? FMargin(10.0f, 7.0f) : FMargin(9.0f, 5.0f)).IsFocusable(false).IsEnabled(Need.bCan)
		.ToolTipText(FText::FromString(Need.bCan ? FString::Printf(TEXT("%s: %s."), *Need.Fix, *Need.Terms) : Need.WhyNot))
		.OnClicked_Lambda([this, Act = Need.Act]() { if (Controller.IsValid()) { Controller->PressPage(Act); } return FReply::Handled(); })
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(bLarge ? HAlign_Center : HAlign_Left)
			[
				bLarge
					? RaiseFit(Need.Fix, Serif(TEXT("Bold"), 13.5f), Need.bCan ? OnBrass : Muted)
					: RaiseWords(Need.Fix, Serif(TEXT("Bold"), 11.5f), Need.bCan ? OnBrass : Muted, RaiseNeedWide - 18.0f)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(bLarge ? HAlign_Center : HAlign_Left)[SNew(STextBlock).Text(FText::FromString(Need.Terms)).Font(Typed(9.0f)).ColorAndOpacity(Need.bCan ? OnBrass : Faint)]
		];
}

/**
 * One line of the checklist: tick or cross, its sign, what is needed and what he has; and under a missing one the press that
 * puts it right, unless that stands large at the panel's foot (bAtFoot). What he has stands beside a need that is met, at the
 * line's end, wherever both fit: with a line of its own each, four things he has already took the room of what he can still do.
 */
TSharedRef<SWidget> RaiseNeedLine(const FRaiseNeed& Need, bool bAtFoot)
{
	const FRaiseLook& Look = RaiseLook();
	const FSlateFontInfo TextFace = Serif(TEXT("Regular"), 12.0f), TailFace = Serif(TEXT("Italic"), 10.5f);
	const bool bBeside = Need.bOk && !Need.Tail.IsEmpty() && RaiseWide(RaiseBegun(Need.Text), TextFace) + RaiseWide(Need.Tail, TailFace) + 10.0f <= RaiseNeedWide;
	TSharedRef<SHorizontalBox> First = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)[RaiseWords(RaiseBegun(Need.Text), TextFace, Cream, RaiseNeedWide)];
	if (bBeside)
	{
		First->AddSlot().AutoWidth().VAlign(VAlign_Center)[SNew(STextBlock).Text(FText::FromString(Need.Tail)).Font(TailFace).ColorAndOpacity(Muted)];
	}
	TSharedRef<SVerticalBox> Words = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[First];
	if (!Need.Tail.IsEmpty() && !bBeside)
	{
		Words->AddSlot().AutoHeight()
		[
			RaiseWords(Need.Tail, TailFace, Need.bOk ? Muted : Alarm, RaiseNeedWide)
		];
	}
	if (!Need.Fix.IsEmpty() && !bAtFoot)
	{
		// (brass where it can be pressed now, quiet with its reason under it where it cannot)
		Words->AddSlot().AutoHeight().HAlign(HAlign_Fill).Padding(0.0f, 4.0f, 0.0f, 2.0f)[RaiseFixButton(Need, false)];
		if (!Need.bCan && !Need.Under.IsEmpty())
		{
			Words->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 2.0f)[RaiseWords(Need.Under, Serif(TEXT("Italic"), 10.5f), Muted, RaiseNeedWide)];
		}
	}
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0.0f, 1.0f, 8.0f, 0.0f)
		[
			SNew(SBox).WidthOverride(18.0f).HeightOverride(18.0f)
			[
				SNew(SBorder).BorderImage(Need.bOk ? &Look.Met : &Look.Missing).Padding(FMargin(0.0f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
				[
					SNew(SLineIcon).Kind(Need.bOk ? 7 : 44).Size(10.0f).Weight(1.8f).Ink(Cream)
				]
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0.0f, 1.0f, 8.0f, 0.0f)[RaiseIcon(RaiseSign(Need.Kind), 17.0f, 1.4f, Need.bOk ? Brass : Cream)]
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Top)[Words];
}

/** Whether a line of the list is no need at all but something he can still do: men of a seasoned corps lent to it, or one that is forming had a turn sooner (campaign-bridge.ts, extra). */
static bool RaiseIsOffer(const FRaiseNeed& Need)
{
	return Need.bOk && !Need.Fix.IsEmpty() && (Need.Act.StartsWith(TEXT("raise:vet:")) || Need.Act.StartsWith(TEXT("raise:rush:")));
}

/** The one offer that comes before the needs: corps he has that turn into the unit he looks at, while the men for new ones are missing (campaign-bridge.ts, tanksFrom). */
static bool RaiseIsSooner(const FRaiseNeed& Need)
{
	return Need.bOk && !Need.Fix.IsEmpty() && Need.Act.StartsWith(TEXT("retrain:"));
}

/** Such an offer: its sign, what it is, what it changes, and its press. No tick, since nothing is asked of him. */
TSharedRef<SWidget> RaiseOfferLine(const FRaiseNeed& Offer)
{
	const float Wide = RaisePanelWide - 25.0f;
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0.0f, 1.0f, 8.0f, 0.0f)[RaiseIcon(RaiseSign(Offer.Kind), 17.0f, 1.4f, BrightBrass)]
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Top)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[RaiseWords(Offer.Text, Serif(TEXT("Regular"), 12.0f), Cream, Wide)]
			+ SVerticalBox::Slot().AutoHeight()[RaiseWords(Offer.Tail, Serif(TEXT("Italic"), 10.5f), Muted, Wide)]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Fill).Padding(0.0f, 4.0f, 0.0f, 0.0f)[RaiseFixButton(Offer, false)]
		];
}

/** All that he has already in one tick, where the list would not fit under the picture: "1 factory, Tank arm research, 15,000 men, 3,300 in the treasury: all there". */
TSharedRef<SWidget> RaiseAllMet(const TArray<FRaiseNeed>& Needs)
{
	FString Has;
	int32 Count = 0;
	for (const FRaiseNeed& Need : Needs)
	{
		if (Need.bOk && Need.Fix.IsEmpty())
		{
			Has += (Has.IsEmpty() ? FString() : FString(TEXT(", "))) + Need.Text;
			++Count;
		}
	}
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0.0f, 1.0f, 8.0f, 0.0f)[RaiseMark(true, 17.0f)]
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Top)[RaiseWords(FString::Printf(TEXT("%s: %s"), *RaiseBegun(Has), Count > 2 ? TEXT("all there") : Count == 2 ? TEXT("both there") : TEXT("there")), Serif(TEXT("Regular"), 11.5f), Cream, RaisePanelWide - 25.0f)];
}

/**
 * The road to a unit he cannot order yet (release 2, wish.ts): each step with the month it is done, and under it its bar on
 * the road's whole length, so that he sees at a glance what comes first, what runs side by side and what takes longest.
 * Green is behind, bright brass is as far as the step under way has come, dark brass is still to come; the unit's own
 * building stands in bright brass at the end of a road not begun, as what it all leads to.
 */
TSharedRef<SWidget> RaiseRoad(const FRaiseUnit& Unit)
{
	const FRaiseWish& Wish = Unit.Wish;
	const int32 BuiltBy = Unit.Group == TEXT("sea") ? 43 : Unit.Group == TEXT("foot") ? 18 : 41; // (the slip, the drill ground or the factory it comes out of)
	const FRaiseLook& Look = RaiseLook();
	const FSlateFontInfo DateFace = Serif(TEXT("Regular"), 11.0f);
	TSharedRef<SVerticalBox> Steps = SNew(SVerticalBox);
	for (const FRaiseStep& Step : Wish.Road)
	{
		const FString When = RaiseMonth(Step.When);
		const float WhenWide = RaiseWide(When, DateFace) + 10.0f, SignWide = 25.0f;
		const bool bLast = Step.Kind == TEXT("build");
		const FLinearColor Ink = Step.bDone ? Muted : Step.bNow || !Wish.bOn ? Cream : Muted;
		Steps->AddSlot().AutoHeight().Padding(0.0f, 7.0f, 0.0f, 0.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0.0f, 1.0f, 8.0f, 0.0f)
				[
					Step.bDone ? RaiseMark(true, 17.0f) : RaiseIcon(bLast ? BuiltBy : RaiseSign(Step.Kind), 17.0f, 1.4f, Step.bNow || (bLast && !Wish.bOn) ? BrightBrass : Brass)
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Top)
				[
					RaiseWords(Step.Text, Serif(Step.bNow ? TEXT("Bold") : TEXT("Regular"), 12.0f), Ink, RaisePanelWide - SignWide - WhenWide)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(10.0f, 1.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock).Text(FText::FromString(When)).Font(DateFace).ColorAndOpacity(Step.bNow ? BrightBrass : Muted)
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 3.0f, 0.0f, 0.0f)
			[
				RaiseBar(Step.From, Step.bDone ? Step.To : Step.bNow ? Wish.Now : bLast && !Wish.bOn ? Step.To : Step.From, FMath::Max(Step.To, Step.From + 0.02f), Step.bDone ? &Look.BarBehind : &Look.TagBrass, &Look.BarAhead, 5.0f)
			]
		];
	}
	return Steps;
}

/** The one press down that road: MAKE IT HAPPEN in brass with its promise under it, or the quiet press that calls his staff off. */
TSharedRef<SWidget> RaiseWishButton(const FRaiseWish& Wish)
{
	const FTownLook& Town = TownLook();
	const FLinearColor OnBrass(FColor::FromHex(TEXT("1E1608")));
	const bool bBrass = Wish.bCan && !Wish.bOn;
	TSharedRef<SVerticalBox> Words = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			RaiseFit(Wish.Label.ToUpper(), Font(TEXT("Bold"), Wish.bOn ? 10 : 13, Wish.bOn ? 120 : 160), bBrass ? OnBrass : Wish.bCan ? Cream : Muted)
		];
	if (!Wish.Terms.IsEmpty())
	{
		Words->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 2.0f, 0.0f, 0.0f)[RaiseFit(Wish.Terms, Serif(TEXT("Regular"), 11.5f), bBrass ? OnBrass : Muted)];
	}
	return SNew(SButton).ButtonStyle(bBrass ? &Town.Build : &Town.Quiet).ContentPadding(FMargin(10.0f, Wish.bOn ? 7.0f : 8.0f)).IsFocusable(false).IsEnabled(Wish.bCan).HAlign(HAlign_Fill)
		.ToolTipText(FText::FromString(!Wish.bCan ? Wish.WhyNot : Wish.bOn ? FString(TEXT("Your staff takes no further step. What is begun or ordered goes on.")) : FString(TEXT("Your staff takes every step on this road, each in the first turn it can. You can call it off at any time."))))
		.OnClicked_Lambda([this, Act = Wish.Act]() { if (Controller.IsValid()) { Controller->PressPage(Act); } return FReply::Handled(); })
		[
			Words
		];
}

/**
 * The unit picked, large: its picture, what it is best for and what beats it, its checklist, where it is built, and BUILD.
 * Tall is the panel's whole height. The list and the foot are measured first and the picture takes what they leave, so
 * that the list stands whole: on the Mac of 25 December 2026 the picture had its height first, and in four units of ten,
 * of all 65 countries' at the war's start, the list ran out of sight under the foot.
 */
TSharedRef<SWidget> RaiseDetail(const FRaiseScreen& Screen, const FRaiseUnit& Unit, const FString& Tag, const FString& Plan, float Tall)
{
	const FRaiseLook& Look = RaiseLook();
	const FTownLook& Town = TownLook();
	const FLinearColor OnBrass(FColor::FromHex(TEXT("1E1608")));
	const bool bReady = Unit.State == TEXT("ready");
	const float Across = 298.0f;
	const FString Key = Unit.Key;
	// (Release 2, wish.ts) Where one press brings a unit he cannot order yet, the road to it stands in the checklist's place,
	// and that press at the foot.
	const bool bRoad = Unit.Wish.bValid && !bReady;
	auto Heading = [](const TCHAR* Words) -> TSharedRef<SWidget> { return SNew(STextBlock).Text(FText::FromString(Words)).Font(SmallCaps()).ColorAndOpacity(Brass); };
	// (the longer of the two leads and a gap: 64 was a hair too few on the Mac, "Best forpunching")
	const float LeadWide = RaiseWide(TEXT("Best for"), Serif(TEXT("Bold"), 11.5f)) + 8.0f;
	auto Told = [LeadWide](const TCHAR* Lead, const FLinearColor& Ink, const FString& Rest) -> TSharedRef<SWidget>
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top)[SNew(SBox).WidthOverride(LeadWide)[SNew(STextBlock).Text(FText::FromString(Lead)).Font(Serif(TEXT("Bold"), 11.5f)).ColorAndOpacity(Ink)]]
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Top)[RaiseWords(Rest, Serif(TEXT("Regular"), 11.5f), Cream, RaisePanelWide - LeadWide)];
	};

	// The road's heading, how long it is, and under it what he has already or that his staff is at work.
	auto RoadHead = [&Unit]() -> TSharedRef<SWidget>
	{
		const FRaiseWish& Wish = Unit.Wish;
		const FString Long = Wish.Turns > 0 && Wish.Turns < 100 ? RaiseTurns(Wish.Turns) : FString();
		TSharedRef<SVerticalBox> Head = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)[RaiseFit(Wish.Title.ToUpper(), SmallCaps(), Brass)]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.0f, 0.0f, 0.0f, 0.0f)[SNew(STextBlock).Text(FText::FromString(Long)).Font(Serif(TEXT("Bold"), 12.0f)).ColorAndOpacity(BrightBrass)]
			];
		const FString Said = !Wish.bOn ? Wish.Has : Wish.Ready.IsEmpty() ? FString(TEXT("Your staff is at work on it.")) : FString::Printf(TEXT("Your staff is at work on it: here in %s."), *Wish.Ready);
		if (!Said.IsEmpty())
		{
			Head->AddSlot().AutoHeight().Padding(0.0f, 1.0f, 0.0f, 0.0f)[RaiseWords(Said, Serif(TEXT("Italic"), 11.0f), Wish.bOn ? BrightBrass : Gain, RaisePanelWide)];
		}
		return Head;
	};

	// What is missing stands before what is there, and the first step that can be taken now stands as the one brass button
	// at the panel's foot, where BUILD stands for a unit that can be had: on the Mac of 24 December "Research Tank arm" lay
	// at the end of the list, half of it out of sight.
	const FRaiseNeed* Step = bReady ? nullptr : Unit.Needs.FindByPredicate([](const FRaiseNeed& Each) { return !Each.bOk && Each.bCan && !Each.Fix.IsEmpty(); });
	// What he can do besides, though nothing is missing, stands under a heading of its own (the screens' look of 26 December
	// 2026: "Build it round them" stood as a fifth need with a green tick, half of its press under the panel's foot).
	auto ListNeeds = [this, &Unit, Step, bRoad, &Heading](bool bFold) -> TSharedRef<SWidget>
	{
		TSharedRef<SVerticalBox> Needs = SNew(SVerticalBox);
		for (const bool bOk : { false, true })
		{
			if (bOk && bFold)
			{
				Needs->AddSlot().AutoHeight().Padding(0.0f, 5.0f, 0.0f, 0.0f)[RaiseAllMet(Unit.Needs)];
			}
			for (const FRaiseNeed& Need : Unit.Needs)
			{
				// (on the road's side only what no one but the player can give: a wider call-up of his people)
				if (Need.bOk == bOk && !RaiseIsOffer(Need) && !RaiseIsSooner(Need) && (!bRoad || (Need.Kind == TEXT("men") && !Need.Fix.IsEmpty())) && !(bOk && bFold && Need.Fix.IsEmpty()))
				{
					Needs->AddSlot().AutoHeight().Padding(0.0f, 5.0f, 0.0f, 0.0f)[RaiseNeedLine(Need, &Need == Step && !bRoad)];
				}
			}
		}
		bool bFirst = true;
		for (const FRaiseNeed& Offer : Unit.Needs)
		{
			if (RaiseIsOffer(Offer))
			{
				if (bFirst)
				{
					Needs->AddSlot().AutoHeight().Padding(0.0f, 11.0f, 0.0f, 0.0f)[Heading(TEXT("YOU CAN ALSO"))];
				}
				Needs->AddSlot().AutoHeight().Padding(0.0f, bFirst ? 4.0f : 9.0f, 0.0f, 0.0f)[RaiseOfferLine(Offer)];
				bFirst = false;
			}
		}
		return Needs;
	};

	// Where it is built: the city picked along the foot, or the one the rules would choose, and how to choose another.
	TSharedRef<SHorizontalBox> Where = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
		[
			RaiseFit(Unit.Where.IsEmpty() ? FString(TEXT("No city can yet")) : FString::Printf(TEXT("%s  \u00B7  %s"), *Unit.Where, *RaiseTurns(Unit.Turns)), Serif(TEXT("Bold"), 13.0f), Unit.Where.IsEmpty() ? Muted : Cream)
		];
	if (Screen.Picked != INDEX_NONE)
	{
		Where->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8.0f, 0.0f, 0.0f, 0.0f)
		[
			SNew(SButton).ButtonStyle(&Town.Quiet).ContentPadding(FMargin(8.0f, 3.0f)).IsFocusable(false)
			.ToolTipText(FText::FromString(TEXT("The city that has it ready soonest is chosen for you.")))
			.OnClicked_Lambda([this, City = Screen.Picked]() { if (Controller.IsValid()) { Controller->PickRaiseCity(City); } return FReply::Handled(); })
			[
				SNew(STextBlock).Text(FText::FromString(TEXT("BEST CITY"))).Font(Typed(8.5f, true, 30)).ColorAndOpacity(BrightBrass)
			]
		];
	}

	// BUILD, and two or three at a press where the treasury and the free factories have room for them.
	TSharedRef<SWidget> Order = SNullWidget::NullWidget;
	if (bReady)
	{
		TSharedRef<SHorizontalBox> Presses = SNew(SHorizontalBox);
		for (int32 Count = 1; Count <= FMath::Clamp(Unit.Most, 1, 3); ++Count)
		{
			TSharedRef<SWidget> Press = SNew(SButton).ButtonStyle(Count == 1 ? &Town.Build : &Town.Seg).ContentPadding(FMargin(Count == 1 ? 10.0f : 12.0f, 9.0f)).IsFocusable(false).HAlign(HAlign_Center).VAlign(VAlign_Center)
				.ToolTipText(FText::FromString(!Unit.Pays.IsEmpty() ? FString::Printf(TEXT("%s for each, taken from the store of rifles now."), *Unit.Pays) : Count == 1 ? FString::Printf(TEXT("%s, taken from the treasury now."), *Cash(Unit.Cost)) : FString::Printf(TEXT("%d of them for %s, each in a free place of its own."), Count, *Cash(Unit.Cost * Count))))
				.OnClicked_Lambda([this, Key, Count]() { if (Controller.IsValid()) { Controller->OrderRaise(Key, Count); } return FReply::Handled(); })
				[
					Count == 1
						? RaiseFit(FString::Printf(TEXT("BUILD  \u00B7  %s"), *RaisePrice(Unit)), Font(TEXT("Bold"), 12, 160), OnBrass)
						: StaticCastSharedRef<SWidget>(SNew(STextBlock).Text(FText::FromString(FString::Printf(TEXT("\u00D7%d"), Count))).Font(Font(TEXT("Bold"), 12, 60)).ColorAndOpacity(Cream))
				];
			if (Count == 1)
			{
				Presses->AddSlot().FillWidth(1.0f)[Press];
			}
			else
			{
				Presses->AddSlot().AutoWidth().Padding(7.0f, 0.0f, 0.0f, 0.0f)[Press];
			}
		}
		Order = Presses;
	}
	else if (bRoad)
	{
		// (Where his staff has its hands full, the first step stays a press of his own, with the reason under it.)
		Order = Step && !Unit.Wish.bOn && !Unit.Wish.bCan ? RaiseFixButton(*Step, true) : RaiseWishButton(Unit.Wish);
	}
	else
	{
		const FString Reason = Unit.State == TEXT("poor") && Unit.Save > 0 ? FString::Printf(TEXT("%s OF SAVING AWAY"), *RaiseTurns(Unit.Save).ToUpper())
			: Unit.State == TEXT("busy") ? FString(TEXT("EVERY PLACE IS BUSY")) : Unit.State == TEXT("wait") ? FString(TEXT("NOT YOUR TURN")) : RaiseFarOff(Unit);
		TSharedRef<SWidget> Reached = SNew(SButton).ButtonStyle(&Town.Quiet).ContentPadding(FMargin(10.0f, 9.0f)).IsFocusable(false).IsEnabled(false).HAlign(HAlign_Center).ToolTipText(FText::FromString(Unit.Why))
			[
				RaiseFit(Reason, Font(TEXT("Bold"), 11, 120), Muted)
			];
		// (Where a step can be taken, that press stands alone here, and how far off the unit is stands on its picture, as on its card.)
		Order = Step ? RaiseFixButton(*Step, true) : Reached;
	}

	// (Why it cannot be had is the list's to say, line by line, and is not said again under it.)
	FString After = bReady ? FString::Printf(TEXT("Ready %s."), *Unit.Ready) : Unit.State == TEXT("wait") ? Unit.Why : FString();
	if (bRoad)
	{
		After = Unit.Wish.Under;
	}
	else if (RaiseComes(Unit) && !Unit.Wish.Ready.IsEmpty())
	{
		After += FString::Printf(TEXT(" Your staff has one on its way already: here in %s."), *Unit.Wish.Ready);
	}
	if (Unit.bFaster && !Unit.Where.IsEmpty())
	{
		After += FString::Printf(TEXT("%s%s has so many factories that it builds one turn faster."), After.IsEmpty() ? TEXT("") : TEXT(" "), *Unit.Where);
	}
	if (!Unit.Note.IsEmpty())
	{
		After += (After.IsEmpty() ? FString() : FString(TEXT(" "))) + Unit.Note;
	}

	// (What the corps he has can become stands before the road to a new one: in the Soviet war of January 1945 it lay under a
	// road of eleven turns, out of sight, and the tanks were one turn away.)
	const FRaiseNeed* Sooner = Unit.Needs.FindByPredicate([](const FRaiseNeed& Each) { return RaiseIsSooner(Each); });
	auto List = [&](bool bFold) -> TSharedRef<SWidget>
	{
		TSharedRef<SVerticalBox> Whole = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Told(TEXT("Best for"), BrightBrass, Unit.Best)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 0.0f)[Told(TEXT("Beware"), Alarm, Unit.Beware)];
		if (Sooner)
		{
			Whole->AddSlot().AutoHeight().Padding(0.0f, 11.0f, 0.0f, 0.0f)[Heading(TEXT("SOONER, WITH MEN YOU HAVE"))];
			Whole->AddSlot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)[RaiseOfferLine(*Sooner)];
		}
		Whole->AddSlot().AutoHeight().Padding(0.0f, 11.0f, 0.0f, 0.0f)[bRoad ? RoadHead() : Heading(TEXT("WHAT IT NEEDS"))];
		if (bRoad)
		{
			Whole->AddSlot().AutoHeight()[RaiseRoad(Unit)];
		}
		Whole->AddSlot().AutoHeight()[ListNeeds(bFold)];
		return Whole;
	};
	TSharedRef<SVerticalBox> Foot = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 7.0f)[SNew(SBox).HeightOverride(1.0f)[SNew(SImage).Image(&Look.Hair)]]
		+ SVerticalBox::Slot().AutoHeight()[Heading(TEXT("BUILT IN"))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 1.0f, 0.0f, 7.0f)[Where]
		+ SVerticalBox::Slot().AutoHeight()[Order];
	if (!After.IsEmpty())
	{
		Foot->AddSlot().AutoHeight().Padding(0.0f, 7.0f, 0.0f, 0.0f)[RaiseWords(After, Serif(TEXT("Italic"), 10.5f), Muted, RaisePanelWide)];
	}

	// The picture's height: what the list and the foot leave of the panel, up to its own shape. Under the least of it
	// (a list longer than any of the 65 countries' but ten) the list scrolls as it did.
	// Before that, what he has already is folded into one tick, so that what is missing and what he can do stay in sight.
	const FMargin ChecksIn(14.0f, 9.0f, 14.0f, 8.0f), FootIn(14.0f, 0.0f, 14.0f, 12.0f);
	const float Least = 96.0f;
	Foot->SlatePrepass(RaiseMeasure());
	auto LeftBy = [&](const TSharedRef<SWidget>& Of) -> float
	{
		Of->SlatePrepass(RaiseMeasure());
		return Tall - 2.0f - static_cast<float>(Of->GetDesiredSize().Y + Foot->GetDesiredSize().Y) - ChecksIn.Top - ChecksIn.Bottom - FootIn.Bottom;
	};
	TSharedRef<SWidget> Checks = List(false);
	float Left = LeftBy(Checks);
	if (Left < Least && !bRoad && Unit.Needs.ContainsByPredicate([](const FRaiseNeed& Each) { return Each.bOk && Each.Fix.IsEmpty(); }))
	{
		Checks = List(true);
		Left = LeftBy(Checks);
	}
	const float High = FMath::Clamp(FMath::FloorToFloat(Left), Least, FMath::RoundToFloat(Across * RaiseShape));

	// (Her name lies over the picture's lowest quarter, and tracks, keels and wheels stood behind it. So the picture is
	// raised by the sky that is empty over her, and where it must be cut lower she keeps her turret or her fin before
	// her tracks. Measured on the studio's large pictures of 190 machines, 25 December 2026: above the name stands all
	// of a tank, where a fourteenth was hidden. A ship lies whole from the picture's upper left to its lower right, a
	// little higher than the room over the name: under a thirtieth of her stern or of her bow is lost, not an eighth.
	// A man keeps his head first.)
	const bool bFoot = Unit.Group == TEXT("foot"), bAloft = Unit.Group == TEXT("air"), bAfloat = Unit.Group == TEXT("sea");
	const float Lift = bFoot ? 0.08f : bAloft ? 0.4f : bAfloat ? 0.75f : 0.6f, Raised = bFoot ? 8.0f : bAloft ? 10.0f : bAfloat ? 18.0f : 20.0f;

	TSharedRef<SWidget> Head = SNew(SOverlay)
		+ SOverlay::Slot()[RaisePicture(Tag, Unit.Id, Across, High, false, Unit.bOwn, Lift, Raised)]
		// (at the right: every ship's stern lies in the left corner, and half of what the sign covered there was ship; the
		// right corner is sea, sky or field, but for some aircraft's wing)
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0.0f, 10.0f, 10.0f, 0.0f)[Step || bReady || bRoad ? RaiseTag(Unit, Plan, 9.5f) : SNullWidget::NullWidget]
		+ SOverlay::Slot().VAlign(VAlign_Bottom)
		[
			SNew(SBorder).BorderImage(&Look.Plate).Padding(FMargin(14.0f, 4.0f, 12.0f, 6.0f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)
				[
					SNew(SBox).MaxDesiredWidth(172.0f)[RaiseFit(Unit.Name, Serif(TEXT("Bold"), 19.0f), Cream)]
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Bottom).Padding(9.0f, 0.0f, 0.0f, 3.0f)
				[
					RaiseFit(Unit.Size, Serif(TEXT("Regular"), 11.5f), Muted)
				]
			]
		];

	return SNew(SBorder).BorderImage(&Look.Panel).Padding(FMargin(1.0f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Head]
			+ SVerticalBox::Slot().FillHeight(1.0f)
			[
				SAssignNew(RaiseDetailScroll, SScrollBox).ScrollBarThickness(FVector2D(4.0, 4.0)) + SScrollBox::Slot().Padding(ChecksIn)[Checks]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(FootIn)[Foot]
		];
}

/**
 * A whole force for the way he wants to fight (release 2, forces.ts), in the place of the one unit at the side: its three
 * dearest arms in one picture, why these belong together, each unit with what it does for the others, how many of it and
 * the month the last of them is here, and one press for all of it. He adds and takes away with + and -, puts another unit
 * in the place of one, and a press on a unit's picture opens that unit's own card. While his staff is building it, the
 * same panel says how far each is. Tall is the panel's whole height, shared out as in RaiseDetail.
 */
TSharedRef<SWidget> RaiseForcePanel(const FRaiseForce& Force, const FString& Tag, float Tall)
{
	const FRaiseLook& Look = RaiseLook();
	const FTownLook& Town = TownLook();
	const FLinearColor OnBrass(FColor::FromHex(TEXT("1E1608"))), Amber(FColor::FromHex(TEXT("E0A13C")));
	const float Across = 298.0f, PicWide = 62.0f, PicHigh = 42.0f, TextWide = RaisePanelWide - PicWide - 10.0f;
	auto Small = [&Force](const FString& Words, const FLinearColor& Ink) -> TSharedRef<SWidget> { return RaiseFit(Words, Force.bOn ? Serif(TEXT("Regular"), 10.5f) : Typed(9.0f), Ink, 0.06f); }; // (a price and a month as typed; what is being done for it as said)

	// One more or one fewer.
	auto Step = [this, &Town](bool bMore, const FString& Act) -> TSharedRef<SWidget>
	{
		return SNew(SBox).WidthOverride(24.0f).HeightOverride(22.0f)
			[
				SNew(SButton).ButtonStyle(&Town.Quiet).ContentPadding(FMargin(0.0f)).IsFocusable(false).IsEnabled(!Act.IsEmpty()).HAlign(HAlign_Center).VAlign(VAlign_Center)
				.ToolTipText(FText::FromString(bMore ? TEXT("One more") : TEXT("One fewer")))
				.OnClicked_Lambda([this, Act]() { if (Controller.IsValid()) { Controller->DraftForce(Act); } return FReply::Handled(); })
				[
					SNew(STextBlock).Text(FText::FromString(bMore ? TEXT("+") : TEXT("\u2212"))).Font(Font(TEXT("Bold"), 13)).ColorAndOpacity(Act.IsEmpty() ? Faint : BrightBrass)
				]
			];
	};

	TSharedRef<SVerticalBox> Units = SNew(SVerticalBox);
	for (const FRaiseForceRow& Row : Force.Rows)
	{
		const bool bNone = Row.Count == 0;
		TSharedRef<SHorizontalBox> First = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(0.0f, 0.0f, 6.0f, 0.0f)[RaiseFit(Row.Name, Serif(TEXT("Bold"), 13.0f), bNone ? Muted : Cream, 0.06f)];
		if (Force.bOn)
		{
			First->AddSlot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(FText::FromString(Row.Here >= Row.Count ? FString(TEXT("here")) : Row.Count > 1 ? FString::Printf(TEXT("%d of %d here"), Row.Here, Row.Count) : Row.Ready)).Font(Serif(TEXT("Bold"), 11.0f)).ColorAndOpacity(Row.Here >= Row.Count ? Gain : BrightBrass)
			];
		}
		else
		{
			First->AddSlot().AutoWidth().VAlign(VAlign_Center)[Step(false, Row.Less)];
			First->AddSlot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(22.0f).HAlign(HAlign_Center)[SNew(STextBlock).Text(FText::AsNumber(Row.Count)).Font(Serif(TEXT("Bold"), 14.0f)).ColorAndOpacity(bNone ? Faint : Cream)]];
			First->AddSlot().AutoWidth().VAlign(VAlign_Center)[Step(true, Row.More)];
		}
		TSharedRef<SVerticalBox> Words = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[First]
			+ SVerticalBox::Slot().AutoHeight()[RaiseFit(Row.Why, Serif(TEXT("Italic"), 10.5f), bNone ? Faint : Muted)];
		if (Force.bOn)
		{
			if (Row.Here < Row.Count)
			{
				Words->AddSlot().AutoHeight().Padding(0.0f, 1.0f, 0.0f, 0.0f)[Small(Row.Count > 1 && !Row.Ready.IsEmpty() ? FString::Printf(TEXT("%s  \u00B7  %s"), *Row.Step, *Row.Ready) : Row.Step, Row.State == TEXT("never") ? Alarm : BrightBrass)];
			}
		}
		else if (!bNone)
		{
			Words->AddSlot().AutoHeight().Padding(0.0f, 1.0f, 0.0f, 0.0f)
			[
				Small(Row.State == TEXT("never") ? FString::Printf(TEXT("%s  \u00B7  no date yet"), *Cash(Row.Cost)) : FString::Printf(TEXT("%s  \u00B7  %s%s"), *Cash(Row.Cost), Row.Ready.Contains(TEXT(" to ")) ? TEXT("") : TEXT("here "), *Row.Ready), Row.State == TEXT("never") ? Alarm : Row.State == TEXT("now") ? Gain : Brass)
			];
		}
		if (!Row.SwapAct.IsEmpty() && !Force.bOn && !bNone)
		{
			Words->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0.0f, 2.0f, 0.0f, 0.0f)
			[
				SNew(SButton).ButtonStyle(&Look.Bare).ContentPadding(FMargin(0.0f, 0.0f)).IsFocusable(false).ToolTipText(FText::FromString(FString::Printf(TEXT("Put %s in this place in the force."), *Row.Swap)))
				.OnClicked_Lambda([this, Act = Row.SwapAct]() { if (Controller.IsValid()) { Controller->DraftForce(Act); } return FReply::Handled(); })
				[
					// (with the month it would be here where he cannot order it today, as every unit of the force has its month)
					RaiseFit(Row.SwapWhen.IsEmpty() ? FString::Printf(TEXT("or take %s"), *Row.Swap) : FString::Printf(TEXT("or take %s, %s"), *Row.Swap, *Row.SwapWhen), Serif(TEXT("Regular"), 10.5f), BrightBrass, 0.06f)
				]
			];
		}
		Units->AddSlot().AutoHeight().Padding(0.0f, 8.0f, 0.0f, 0.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0.0f, 1.0f, 10.0f, 0.0f)
			[
				SNew(SButton).ButtonStyle(&Look.Bare).ContentPadding(FMargin(0.0f)).IsFocusable(false).ToolTipText(FText::FromString(TEXT("Press to see what this unit is good for and what it needs.")))
				.OnClicked_Lambda([this, Key = Row.Key]() { if (Controller.IsValid() && !Key.IsEmpty()) { Controller->PickRaiseUnit(Key); } return FReply::Handled(); })
				[
					RaisePicture(Tag, Row.Id, PicWide, PicHigh, bNone, Row.bOwn)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top)[SNew(SBox).WidthOverride(TextWide)[Words]]
		];
	}
	for (const TPair<FString, int32>& Work : Force.Works)
	{
		// (what has to go up for it first, its price in the sum below)
		Units->AddSlot().AutoHeight().Padding(0.0f, 9.0f, 0.0f, 0.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).HAlign(HAlign_Center).Padding(0.0f, 0.0f, 10.0f, 0.0f)[SNew(SBox).WidthOverride(PicWide).HAlign(HAlign_Center)[RaiseIcon(Work.Key.Contains(TEXT("yard")) ? 43 : 41, 19.0f, 1.4f, Brass)]]
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)[RaiseFit(FString::Printf(TEXT("First: %s"), *(Work.Key.Left(1).ToLower() + Work.Key.Mid(1))), Serif(TEXT("Regular"), 11.5f), Cream)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6.0f, 0.0f, 0.0f, 0.0f)[SNew(STextBlock).Text(FText::FromString(Cash(Work.Value))).Font(Typed(9.0f)).ColorAndOpacity(Brass)]
		];
	}

	// Its name, and why these units for the land that lies ahead.
	TSharedRef<SHorizontalBox> Named = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)[RaiseFit(Force.Name, Serif(TEXT("Bold"), 19.0f), Cream)];
	if (!Force.Reset.IsEmpty())
	{
		Named->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8.0f, 0.0f, 0.0f, 0.0f)
		[
			SNew(SButton).ButtonStyle(&Town.Quiet).ContentPadding(FMargin(8.0f, 3.0f)).IsFocusable(false).ToolTipText(FText::FromString(TEXT("The units your staff would choose.")))
			.OnClicked_Lambda([this, Act = Force.Reset]() { if (Controller.IsValid()) { Controller->DraftForce(Act); } return FReply::Handled(); })
			[
				SNew(STextBlock).Text(FText::FromString(TEXT("STAFF'S CHOICE"))).Font(Typed(8.5f, true, 30)).ColorAndOpacity(BrightBrass)
			]
		];
	}
	TSharedRef<SVerticalBox> Checks = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Named]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 1.0f, 0.0f, 2.0f)[RaiseWords(Force.Say, Serif(TEXT("Italic"), 11.5f), BrightBrass, RaisePanelWide)];
	if (Force.bOn)
	{
		Checks->AddSlot().AutoHeight().Padding(0.0f, 5.0f, 0.0f, 0.0f)[RaiseBar(0.0f, Force.Share, FMath::Max(Force.Share, 0.03f), &Look.TagBrass, &Look.BarAhead, 5.0f)];
	}
	Checks->AddSlot().AutoHeight()[Units];

	// The day all of it is here, and the one press.
	const bool bBrass = Force.bCan && !Force.bOn;
	const FString When = Force.Ready.IsEmpty() ? FString() : FString::Printf(TEXT("%s (%s)"), *RaiseMonth(Force.Ready), *RaiseTurns(Force.Turns));
	TSharedRef<SVerticalBox> Label = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[RaiseFit(Force.Label.ToUpper(), Font(TEXT("Bold"), Force.bOn ? 10 : 13, Force.bOn ? 120 : 150), bBrass ? OnBrass : Force.bCan ? Cream : Muted)];
	if (!Force.bOn && Force.Count > 0)
	{
		Label->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 2.0f, 0.0f, 0.0f)
		[
			RaiseFit(When.IsEmpty() ? FString::Printf(TEXT("%s in all, no date yet"), *Cash(Force.Total)) : FString::Printf(TEXT("%s in all, here %s"), *Cash(Force.Total), *When), Serif(TEXT("Regular"), 11.5f), bBrass ? OnBrass : Muted)
		];
	}
	TSharedRef<SVerticalBox> Foot = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)[SNew(SBox).HeightOverride(1.0f)[SNew(SImage).Image(&Look.Hair)]];
	if (Force.bOn)
	{
		Foot->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 7.0f)[RaiseFit(When.IsEmpty() ? FString(TEXT("No date for all of it yet")) : FString::Printf(TEXT("All of it here %s"), *When), Serif(TEXT("Bold"), 13.0f), When.IsEmpty() ? Amber : Cream)];
	}
	Foot->AddSlot().AutoHeight()
	[
		SNew(SButton).ButtonStyle(bBrass ? &Town.Build : &Town.Quiet).ContentPadding(FMargin(10.0f, Force.bOn ? 7.0f : 8.0f)).IsFocusable(false).IsEnabled(Force.bCan).HAlign(HAlign_Fill)
		.ToolTipText(FText::FromString(!Force.bCan ? Force.WhyNot : Force.bOn ? FString(TEXT("Your staff orders nothing more for it. What is ordered still comes.")) : FString(TEXT("Your staff does the research, builds the factories, puts the money by and orders each unit, all in the first turn it can. You can call it off at any time."))))
		.OnClicked_Lambda([this, Act = Force.Act]() { if (Controller.IsValid()) { Controller->PressPage(Act); } return FReply::Handled(); })
		[
			Label
		]
	];
	if (!Force.CallAct.IsEmpty())
	{
		// (men are what holds it up: the call-up is his to order, and it is said what it is worth)
		Foot->AddSlot().AutoHeight().Padding(0.0f, 7.0f, 0.0f, 0.0f)
		[
			SNew(SButton).ButtonStyle(&Town.Quiet).ContentPadding(FMargin(10.0f, 5.0f)).IsFocusable(false).IsEnabled(Force.bCall).HAlign(HAlign_Fill).ToolTipText(FText::FromString(Force.bCall ? Force.CallTerms : Force.CallWhy))
			.OnClicked_Lambda([this, Act = Force.CallAct]() { if (Controller.IsValid()) { Controller->PressPage(Act); } return FReply::Handled(); })
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[RaiseFit(Force.CallLabel, Serif(TEXT("Bold"), 12.0f), Force.bCall ? Cream : Muted)]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[RaiseFit(Force.CallTerms, Serif(TEXT("Regular"), 10.5f), Force.bCall ? BrightBrass : Faint)]
			]
		];
	}
	if (!Force.Under.IsEmpty())
	{
		Foot->AddSlot().AutoHeight().Padding(0.0f, 7.0f, 0.0f, 0.0f)[RaiseWords(Force.Under, Serif(TEXT("Italic"), 10.5f), Muted, RaisePanelWide)];
	}

	// The picture over it all: the dearest arm large, and beside it the next two, one over the other.
	const FMargin ChecksIn(14.0f, 9.0f, 14.0f, 8.0f), FootIn(14.0f, 0.0f, 14.0f, 12.0f);
	Checks->SlatePrepass(RaiseMeasure());
	Foot->SlatePrepass(RaiseMeasure());
	const float High = FMath::Clamp(FMath::FloorToFloat(Tall - 2.0f - static_cast<float>(Checks->GetDesiredSize().Y + Foot->GetDesiredSize().Y) - ChecksIn.Top - ChecksIn.Bottom - FootIn.Bottom), 84.0f, 180.0f);
	TArray<const FRaiseForceRow*> Arms;
	for (const FRaiseForceRow& Row : Force.Rows)
	{
		if (Row.Count > 0)
		{
			Arms.Add(&Row);
		}
	}
	auto Lift = [](const FString& Id) { return Id == TEXT("inf") || Id == TEXT("mtn") || Id == TEXT("para") || Id == TEXT("mg") || Id == TEXT("at") || Id == TEXT("mor") || Id == TEXT("eng") ? 0.2f : 0.5f; };
	TSharedRef<SHorizontalBox> Head = SNew(SHorizontalBox);
	if (Arms.Num() == 1)
	{
		Head->AddSlot().AutoWidth()[RaisePicture(Tag, Arms[0]->Id, Across, High, false, Arms[0]->bOwn, Lift(Arms[0]->Id))];
	}
	else if (Arms.Num() == 2)
	{
		const float Half = FMath::FloorToFloat((Across - 2.0f) * 0.5f);
		Head->AddSlot().AutoWidth()[RaisePicture(Tag, Arms[0]->Id, Half, High, false, Arms[0]->bOwn, Lift(Arms[0]->Id))];
		Head->AddSlot().AutoWidth().Padding(2.0f, 0.0f, 0.0f, 0.0f)[RaisePicture(Tag, Arms[1]->Id, Across - 2.0f - Half, High, false, Arms[1]->bOwn, Lift(Arms[1]->Id))];
	}
	else if (Arms.Num() > 2)
	{
		const float Large = FMath::RoundToFloat(Across * 0.63f), Beside = Across - 2.0f - Large, Over = FMath::FloorToFloat((High - 2.0f) * 0.5f);
		Head->AddSlot().AutoWidth()[RaisePicture(Tag, Arms[0]->Id, Large, High, false, Arms[0]->bOwn, Lift(Arms[0]->Id))];
		Head->AddSlot().AutoWidth().Padding(2.0f, 0.0f, 0.0f, 0.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[RaisePicture(Tag, Arms[1]->Id, Beside, Over, false, Arms[1]->bOwn, Lift(Arms[1]->Id))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 0.0f)[RaisePicture(Tag, Arms[2]->Id, Beside, High - 2.0f - Over, false, Arms[2]->bOwn, Lift(Arms[2]->Id))]
		];
	}

	return SNew(SBorder).BorderImage(&Look.Panel).Padding(FMargin(1.0f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Head]
			+ SVerticalBox::Slot().FillHeight(1.0f)
			[
				SAssignNew(RaiseDetailScroll, SScrollBox).ScrollBarThickness(FVector2D(4.0, 4.0)) + SScrollBox::Slot().Padding(ChecksIn)[Checks]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(FootIn)[Foot]
		];
}

/** A force his staff is building, on the ON ORDER side: how much of it is here, the day all of it is, and each kind of unit with its picture and what is being done for it. */
TSharedRef<SWidget> RaiseForceOrder(const FRaiseForce& Force, const FString& Tag)
{
	const FRaiseLook& Look = RaiseLook();
	TSharedRef<SHorizontalBox> Head = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(STextBlock).Text(FText::FromString(Force.Name)).Font(Serif(TEXT("Bold"), 16.0f)).ColorAndOpacity(Cream)]
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(14.0f, 2.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock).Text(FText::FromString(FString::Printf(TEXT("%d of %d here  \u00B7  %s"), Force.Here, Force.Count, Force.Ready.IsEmpty() ? TEXT("no date for all of it yet") : *FString::Printf(TEXT("all of it %s, in %s"), *Force.Ready, *RaiseTurns(Force.Turns))))).Font(Serif(TEXT("Regular"), 12.0f)).ColorAndOpacity(BrightBrass)
		];
	if (!Force.Act.IsEmpty() && Force.Open > 0)
	{
		Head->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(12.0f, 0.0f, 0.0f, 0.0f)
		[
			OfficeButton(TEXT("STOP"), Cream, true, TEXT("Your staff orders nothing more for it. What is ordered still comes."), [this, Act = Force.Act]() { if (Controller.IsValid()) { Controller->PressPage(Act); } })
		];
	}
	TSharedRef<SHorizontalBox> Kinds = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < Force.Rows.Num(); ++Index)
	{
		const FRaiseForceRow& Row = Force.Rows[Index];
		const bool bHere = Row.Here >= Row.Count;
		Kinds->AddSlot().AutoWidth().Padding(Index == 0 ? 0.0f : 14.0f, 0.0f, 0.0f, 0.0f)
		[
			SNew(SBox).WidthOverride(168.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SOverlay)
					+ SOverlay::Slot()[RaisePicture(Tag, Row.Id, 168.0f, 84.0f, false, Row.bOwn)]
					+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0.0f, 0.0f, 6.0f, 6.0f)
					[
						SNew(SBorder).BorderImage(&Look.Corner).Padding(FMargin(7.0f, 2.0f))
						[
							bHere ? RaiseMark(true, 14.0f) : StaticCastSharedRef<SWidget>(SNew(STextBlock).Text(FText::FromString(FString::Printf(TEXT("%d of %d"), Row.Here, Row.Count))).Font(Typed(9.0f, true)).ColorAndOpacity(BrightBrass))
						]
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)[RaiseFit(Row.Name, Serif(TEXT("Bold"), 13.0f), Cream)]
				+ SVerticalBox::Slot().AutoHeight()[RaiseWords(bHere ? FString(TEXT("Here")) : Row.Step, Serif(TEXT("Italic"), 10.5f), bHere ? Gain : Row.State == TEXT("never") ? Alarm : Muted, 166.0f)]
			]
		];
	}
	return SNew(SBorder).BorderImage(&TownLook().Tile).Padding(FMargin(14.0f, 10.0f, 12.0f, 12.0f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Head]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 7.0f, 0.0f, 10.0f)[RaiseBar(0.0f, Force.Share, FMath::Max(Force.Share, 0.03f), &Look.TagBrass, &Look.BarAhead, 5.0f)]
			+ SVerticalBox::Slot().AutoHeight()[Kinds]
		];
}

/** One place of a city: what is being built on it with the turns it has left, or its sign where it is free. An order of this turn is taken back with a press. */
TSharedRef<SWidget> RaisePlace(const FRaiseScreen& Screen, const FRaiseSlot& Place, const FString& Tag)
{
	const FRaiseLook& Look = RaiseLook();
	const FLinearColor OnBrass(FColor::FromHex(TEXT("1E1608")));
	const float Across = 38.0f, High = 34.0f;
	if (Place.Name.IsEmpty())
	{
		const TCHAR* Free = Place.Slot == TEXT("foot") ? TEXT("Free: it can train a unit on foot.") : Place.Slot == TEXT("slip") ? TEXT("A free slip: it can build a ship.") : TEXT("A free factory: it can build a vehicle, guns or aircraft.");
		return SNew(SBox).WidthOverride(Across).HeightOverride(High).ToolTipText(FText::FromString(Free))
			[
				SNew(SBorder).BorderImage(&Look.SlotFree).Padding(FMargin(0.0f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
				[
					RaiseIcon(RaiseSign(Place.Slot), 17.0f, 1.2f, Faint)
				]
			];
	}
	const bool bGoing = Place.Slot == TEXT("new"); // (a factory or a shipyard going up: a place to come)
	TSharedRef<SWidget> Inside = bGoing
		? StaticCastSharedRef<SWidget>(SNew(SBox).WidthOverride(Across - 2.0f).HeightOverride(High - 2.0f).HAlign(HAlign_Center).VAlign(VAlign_Center)[RaiseIcon(Place.Name.Contains(TEXT("yard")) ? 43 : 41, 17.0f, 1.2f, BrightBrass)])
		: RaisePicture(Tag, Place.Id, Across - 2.0f, High - 2.0f, false, RaiseIsOwn(Screen, Place.Id, Place.Name));
	const FString Tip = FString::Printf(TEXT("%s: ready in %s.%s"), *Place.Name, *RaiseTurns(Place.Left), Place.Act.IsEmpty() ? TEXT("") : TEXT(" Press to take the order back; the money is returned."));
	return SNew(SBox).WidthOverride(Across).HeightOverride(High)
		[
			SNew(SButton).ButtonStyle(&Look.Bare).ContentPadding(FMargin(0.0f)).IsFocusable(false).ToolTipText(FText::FromString(Tip))
			.OnClicked_Lambda([this, Act = Place.Act]() { if (Controller.IsValid() && !Act.IsEmpty()) { Controller->PressPage(Act); } return FReply::Handled(); })
			[
				SNew(SBorder).BorderImage(bGoing ? &Look.SlotGoing : &Look.SlotBusy).Padding(FMargin(1.0f))
				[
					SNew(SOverlay)
					+ SOverlay::Slot()[Inside]
					+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)
					[
						SNew(SBorder).BorderImage(&Look.TagBrass).Padding(FMargin(4.0f, 0.0f, 4.0f, 0.0f))[SNew(STextBlock).Text(FText::AsNumber(Place.Left)).Font(Typed(8.0f, true)).ColorAndOpacity(OnBrass)]
					]
				]
			]
		];
}

/** Along the foot: every city that builds, with a place for each factory and slip. A press on a city builds there; another press lets the rules choose again. */
TSharedRef<SWidget> RaiseCities(const FRaiseScreen& Screen, const FString& Tag, TFunction<void()> ShowAll)
{
	const FRaiseLook& Look = RaiseLook();
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	int32 Free = 0;
	for (const FRaiseCity& City : Screen.Cities)
	{
		Free += City.Free;
		const bool bOn = City.Region == Screen.Picked;
		TSharedRef<SHorizontalBox> PlaceRow = SNew(SHorizontalBox);
		for (int32 Index = 0; Index < City.Slots.Num(); ++Index)
		{
			PlaceRow->AddSlot().AutoWidth().Padding(Index == 0 ? 0.0f : 4.0f, 0.0f, 0.0f, 0.0f)[RaisePlace(Screen, City.Slots[Index], Tag)];
		}
		FString Holds = City.Works > 0 ? (City.Works == 1 ? FString(TEXT("1 factory")) : FString::Printf(TEXT("%d factories"), City.Works)) : FString();
		if (City.Yard > 0)
		{
			Holds += FString::Printf(TEXT("%sshipyard %d"), Holds.IsEmpty() ? TEXT("") : TEXT(", "), City.Yard);
		}
		if (Holds.IsEmpty())
		{
			Holds = TEXT("no factory yet");
		}
		const FString Tip = FString::Printf(TEXT("%s%s%s"), bOn ? TEXT("Press again and the best city is chosen for each unit.") : *FString::Printf(TEXT("Press to build in %s."), *City.Name),
			City.bFaster ? TEXT(" With this many factories, what they build is ready one turn sooner.") : TEXT(""), City.bCaptured ? TEXT(" Captured: its factories work for you now.") : TEXT(""));
		Row->AddSlot().AutoWidth().Padding(0.0f, 0.0f, 8.0f, 0.0f)
		[
			SNew(SButton).ButtonStyle(bOn ? &Look.CityOn : &Look.City).ContentPadding(FMargin(10.0f, 5.0f, 10.0f, 8.0f)).IsFocusable(false).ToolTipText(FText::FromString(Tip))
			.OnClicked_Lambda([this, Region = City.Region]() { if (Controller.IsValid()) { Controller->PickRaiseCity(Region); } return FReply::Handled(); })
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)[SNew(STextBlock).Text(FText::FromString(City.Name)).Font(Serif(TEXT("Bold"), 12.0f)).ColorAndOpacity(Cream)]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(7.0f, 0.0f, 0.0f, 1.0f)[SNew(STextBlock).Text(FText::FromString(Holds)).Font(Typed(8.5f)).ColorAndOpacity(City.bCaptured ? BrightBrass : Muted)]
				]
				+ SVerticalBox::Slot().AutoHeight()[PlaceRow]
			]
		];
	}
	if (Screen.Cities.Num() == 0)
	{
		Row->AddSlot().AutoWidth()[HomeWords(TEXT("You hold no city that can build. A factory can go up in most towns: see CITIES."), Faint)];
	}
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 5.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(STextBlock).Text(FText::FromString(TEXT("YOUR FACTORY CITIES"))).Font(SmallCaps()).ColorAndOpacity(BrightBrass)]
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(10.0f, 0.0f, 0.0f, 0.0f)
			[
				SNew(STextBlock).Font(Serif(TEXT("Italic"), 10.5f)).ColorAndOpacity(Muted)
				.Text(FText::FromString(Free > 0 ? FString::Printf(TEXT("each factory builds one unit at a time, so big cities build several at once  \u00B7  %d %s free"), Free, Free == 1 ? TEXT("place") : TEXT("places")) : FString(TEXT("each factory builds one unit at a time  \u00B7  every place is busy"))))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				// (the same way as CITIES at the head, here where he looks at his cities: a button by its shape, as BEST CITY is)
				SNew(SButton).ButtonStyle(&TownLook().Quiet).ContentPadding(FMargin(8.0f, 2.0f)).IsFocusable(false).ToolTipText(FText::FromString(TEXT("Put up factories, markets, barracks and other buildings in your towns.")))
				.OnClicked_Lambda([ShowAll]() { ShowAll(); return FReply::Handled(); })
				[
					SNew(STextBlock).Text(FText::FromString(TEXT("BUILD UP YOUR CITIES"))).Font(Typed(8.5f, true, 30)).ColorAndOpacity(BrightBrass)
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SAssignNew(RaiseCityScroll, SScrollBox).Orientation(Orient_Horizontal).ScrollBarThickness(FVector2D(4.0, 4.0)) + SScrollBox::Slot()[Row]
		];
}

/** The board's three sides, at the card's head: UNITS, CITIES and ON ORDER. */
void RaiseTabs(const FHomeBoard& Board)
{
	if (!HomeHead.IsValid() || !Controller.IsValid())
	{
		return;
	}
	const FTownLook& Town = TownLook();
	const FLinearColor OnBrass(FColor::FromHex(TEXT("1E1608")));
	const int32 Shown = Controller->GetRaiseDesk().Tab, Under = Board.Orders.Num() + Board.Going + RaiseOnTheWay(Board.Raising); // (as many as the map's tile counts, the towns' buildings among them)
	const FString Names[] = { FString(TEXT("UNITS")), FString(TEXT("CITIES")), Under > 0 ? FString::Printf(TEXT("ON ORDER  \u00B7  %d"), Under) : FString(TEXT("ON ORDER")) };
	const TCHAR* const Tips[] = { TEXT("Every unit you can build, and what each one needs."), TEXT("Your towns: markets, barracks, harbors and the rest."), TEXT("The units and buildings being built now, and when each is ready.") };
	for (int32 Side = 0; Side < 3; ++Side)
	{
		TSharedRef<SWidget> Press = SNew(SButton).ButtonStyle(Side == Shown ? &Town.SegOn : &Town.Quiet).ContentPadding(FMargin(16.0f, 9.0f)).IsFocusable(false)
			.ToolTipText(FText::FromString(Tips[Side]))
			.OnClicked_Lambda([this, Side]() { if (Controller.IsValid()) { Controller->SetRaiseTab(Side); } return FReply::Handled(); })
			[
				SNew(STextBlock).Text(FText::FromString(Names[Side])).Font(Font(TEXT("Bold"), 12, 180)).ColorAndOpacity(Side == Shown ? OnBrass : BrightBrass)
			];
		// (The guided start's note on towns points at the first BUILD of the towns' list: from another side, at the way there.)
		HomeHead->AddSlot().AutoWidth().Padding(Side == 0 ? 0.0f : 8.0f, 0.0f, 0.0f, 0.0f)[Side == 1 && Shown != 1 ? Aimed(TEXT("townbuild"), Press) : Press];
	}
}

/** A tile of the ON ORDER side: a picture, a name, a line or two, how far along it is (no bar where Share is below 0), and a press at its end. */
TSharedRef<SWidget> RaiseOrderTile(const TSharedRef<SWidget>& Picture, const FString& Name, const FString& Line, const FString& Under, float Share, const FString& Label, const FString& Tip, const FString& Act)
{
	const FRaiseLook& Look = RaiseLook();
	TSharedRef<SVerticalBox> Words = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[RaiseFit(Name, Serif(TEXT("Bold"), 13.0f), Cream)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 1.0f, 0.0f, Under.IsEmpty() && Share >= 0.0f ? 5.0f : 0.0f)[RaiseFit(Line, Serif(TEXT("Regular"), 11.0f), Under.IsEmpty() ? Muted : BrightBrass)];
	if (!Under.IsEmpty())
	{
		Words->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 5.0f)[RaiseFit(Under, Serif(TEXT("Italic"), 10.5f), Muted)];
	}
	if (Share >= 0.0f)
	{
		Words->AddSlot().AutoHeight()[RaiseBar(0.0f, FMath::Clamp(Share, 0.03f, 1.0f), FMath::Clamp(Share, 0.03f, 1.0f), &Look.TagBrass, &Look.BarAhead, 4.0f)];
	}
	TSharedRef<SHorizontalBox> Inside = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Picture]
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(12.0f, 0.0f, 0.0f, 0.0f)[Words];
	if (!Act.IsEmpty())
	{
		Inside->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(12.0f, 0.0f, 0.0f, 0.0f)
		[
			OfficeButton(*Label, Cream, true, Tip, [this, Act]() { if (Controller.IsValid()) { Controller->PressPage(Act); } })
		];
	}
	return SNew(SBorder).BorderImage(&TownLook().Tile).Padding(FMargin(6.0f, 6.0f, 12.0f, 6.0f))[Inside];
}

/** Tiles two to a line. */
static TSharedRef<SWidget> RaisePairs(const TArray<TSharedRef<SWidget>>& Tiles)
{
	TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox);
	for (int32 Index = 0; Index < Tiles.Num(); Index += 2)
	{
		Lines->AddSlot().AutoHeight().Padding(0.0f, Index == 0 ? 0.0f : 8.0f, 0.0f, 0.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f)[Tiles[Index]]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(10.0f, 0.0f, 0.0f, 0.0f)[Index + 1 < Tiles.Num() ? Tiles[Index + 1] : SNullWidget::NullWidget]
		];
	}
	return Lines;
}

/** How many units his staff is bringing about that are not on order yet (release 2, wish.ts): those that are stand among the orders. */
static int32 RaiseOnTheWay(const FRaiseScreen& Screen)
{
	int32 Count = 0;
	for (const FRaiseComing& Each : Screen.Coming)
	{
		Count += Each.Order == INDEX_NONE ? 1 : 0;
	}
	for (const FRaiseForce& Each : Screen.UnderWay)
	{
		Count += Each.Open;
	}
	return Count;
}

/** The buildings going up in his towns, the soonest ready first: a dozen with their pictures, and the way to the rest. (America builds in twenty-nine towns at once in July 1944.) */
TSharedRef<SWidget> RaiseTownOrders(const FHomeBoard& Board)
{
	TArray<const FHomeTown*> Going;
	for (const FHomeTown& Town : Board.Towns)
	{
		if (Town.bGoing)
		{
			Going.Add(&Town);
		}
	}
	Going.StableSort([](const FHomeTown& One, const FHomeTown& Other) { return One.GoingMonths < Other.GoingMonths; });
	const int32 Most = 12, Shown = Going.Num() > Most + 1 ? Most : Going.Num();
	TArray<TSharedRef<SWidget>> Tiles;
	for (int32 Index = 0; Index < Shown; ++Index)
	{
		const FHomeTown& Town = *Going[Index];
		const FHomePlot* const Plot = Town.Plots.FindByPredicate([](const FHomePlot& Each) { return Each.State == TEXT("going"); });
		const FString Kind = Plot ? Plot->Line : FString(TEXT("going"));
		FString Line = FString::Printf(TEXT("%s  \u00B7  ready %s"), *Town.Town, *Town.GoingDue);
		if (Town.GoingMonths > 0)
		{
			Line += FString::Printf(TEXT(", in %s"), *RaiseTurns(Town.GoingMonths));
		}
		Tiles.Add(RaiseOrderTile(BoardPicture(BoardFile(TEXT("civic"), Kind), BoardSign(TEXT("civic"), Kind), 74.0f, 45.0f, 1.0f), Town.GoingName, Line, FString(), -1.0f,
			TEXT("TAKE IT BACK"), TEXT("The order is taken back and the money returned. Only in the turn it was placed."), Town.bGoingCancel ? Town.GoingAct : FString()));
	}
	TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[RaisePairs(Tiles)];
	if (Going.Num() > Shown)
	{
		Lines->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0.0f, 9.0f, 0.0f, 0.0f)
		[
			OfficeButton(*FString::Printf(TEXT("SEE ALL %d UNDER CITIES"), Going.Num()), BrightBrass, true, TEXT("Every town where something is going up, with what it is and when it is ready."),
				[this]() { if (Controller.IsValid()) { Controller->SetRaiseTab(1); Controller->SetHomeFilter(1); } })
		];
	}
	return Lines;
}

/** ON ORDER: what his staff is bringing about first, then every unit being built, then the buildings in his towns, the soonest ready first; two to a line, each with its picture. */
TSharedRef<SWidget> RaiseOrders(const FHomeBoard& Board, const FString& Tag)
{
	TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox);
	auto Heading = [](const TCHAR* Words) -> TSharedRef<SWidget> { return SNew(STextBlock).Text(FText::FromString(Words)).Font(SmallCaps()).ColorAndOpacity(BrightBrass); };
	TArray<TSharedRef<SWidget>> Coming, Orders;
	for (const FRaiseComing& Each : Board.Raising.Coming)
	{
		if (Each.Order == INDEX_NONE)
		{
			Coming.Add(RaiseOrderTile(RaisePicture(Tag, Each.Id, 92.0f, 56.0f, false, Each.bOwn), Each.Name,
				Each.Ready.IsEmpty() ? FString(TEXT("Held up")) : FString::Printf(TEXT("Here %s, in %s"), *Each.Ready, *RaiseTurns(Each.Turns)), Each.Step, Each.Share,
				TEXT("STOP"), TEXT("Your staff takes no further step toward it. What it has begun goes on."), Each.Act));
		}
	}
	for (const FHomeOrder& Each : Board.Orders)
	{
		const TSharedRef<SWidget> Picture = Each.Unit.IsEmpty()
			? StaticCastSharedRef<SWidget>(SNew(SBox).WidthOverride(92.0f).HeightOverride(56.0f).HAlign(HAlign_Center).VAlign(VAlign_Center)[RaiseIcon(41, 30.0f, 1.4f, Brass)])
			: Each.Unit.StartsWith(TEXT("work:")) ? BoardPicture(BoardFile(TEXT("works"), Each.Unit.Mid(5)), BoardSign(TEXT("works"), Each.Unit.Mid(5)), 92.0f, 56.0f, 1.0f)
			: RaisePicture(Tag, Each.Unit, 92.0f, 56.0f, false, RaiseIsOwn(Board.Raising, Each.Unit, Each.Name));
		Orders.Add(RaiseOrderTile(Picture, Each.Name,
			Each.Where.IsEmpty() ? FString::Printf(TEXT("Ready %s, in %s"), *Each.Due, *RaiseTurns(Each.Months)) : FString::Printf(TEXT("%s  \u00B7  ready %s, in %s"), *Each.Where, *Each.Due, *RaiseTurns(Each.Months)), FString(), Each.Share,
			TEXT("TAKE IT BACK"), TEXT("The order is taken back and the money returned. Only in the turn it was placed."), Each.bCancel ? Each.Act : FString()));
	}
	if (Coming.Num() > 0 || Board.Raising.UnderWay.Num() > 0)
	{
		Lines->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 6.0f)[Heading(TEXT("YOUR STAFF IS WORKING TOWARD"))];
		for (const FRaiseForce& Each : Board.Raising.UnderWay)
		{
			Lines->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)[RaiseForceOrder(Each, Tag)];
		}
		Lines->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 16.0f)[RaisePairs(Coming)];
	}
	const bool bTowns = Board.Going > 0, bUnits = Coming.Num() > 0 || Board.Raising.UnderWay.Num() > 0 || Orders.Num() > 0;
	if (Orders.Num() > 0 && (bTowns || Coming.Num() > 0 || Board.Raising.UnderWay.Num() > 0))
	{
		Lines->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 6.0f)[Heading(TEXT("BEING BUILT"))];
	}
	Lines->AddSlot().AutoHeight()[RaisePairs(Orders)];
	if (bTowns)
	{
		if (!bUnits)
		{
			Lines->AddSlot().AutoHeight().Padding(2.0f, 2.0f, 0.0f, 0.0f)[HomeWords(TEXT("No unit is on order. Pick one under UNITS and press BUILD."), Muted)];
		}
		Lines->AddSlot().AutoHeight().Padding(0.0f, 16.0f, 0.0f, 6.0f)[Heading(*FString::Printf(TEXT("GOING UP IN YOUR TOWNS  \u00B7  %d"), Board.Going))];
		Lines->AddSlot().AutoHeight()[RaiseTownOrders(Board)];
	}
	else if (!bUnits)
	{
		Lines->AddSlot().AutoHeight().Padding(2.0f, 10.0f, 0.0f, 0.0f)[HomeWords(TEXT("Nothing is being built. Pick a unit under UNITS and press BUILD."), Faint)];
	}
	return SAssignNew(HomeOrdersScroll, SScrollBox) + SScrollBox::Slot().Padding(0.0f, 0.0f, 12.0f, 0.0f)[Lines];
}

/**
 * (Release 2, wish.ts) The studio's picture of the unit a piece of news is about, in a brass frame where the flag would
 * stand, laid again only when the news changes: into Place, for Told (null for no news). Called once a frame.
 */
void KeepNewsPicture(const TSharedPtr<SBox>& Place, FString& Shown, const FAnnouncement* Told, float Wide)
{
	const FString Wanted = Told && !Told->Unit.IsEmpty() ? RaiseModel(Told->Tag, Told->Unit, Told->bOwnUnit) : FString();
	if (!Place.IsValid() || Wanted == Shown)
	{
		return;
	}
	Shown = Wanted;
	if (Wanted.IsEmpty())
	{
		Place->SetContent(SNullWidget::NullWidget);
		return;
	}
	Place->SetContent(SNew(SBorder).BorderImage(&RaiseLook().SlotBusy).Padding(FMargin(1.0f))[RaisePicture(Told->Tag, Told->Unit, Wide, FMath::RoundToFloat(Wide * RaiseShape), false, Told->bOwnUnit)]);
}

/** The UNITS side and the ON ORDER side of the board: laid out again at every press, each list where it stood. */
void LayOutRaise(const FOfficePage& Page)
{
	const FHomeBoard& Board = Page.Home;
	const FRaiseScreen& Screen = Board.Raising;
	const auto& Desk = Controller->GetRaiseDesk();
	const FRaiseLook& Look = RaiseLook();
	const FLinearColor OnBrass(FColor::FromHex(TEXT("1E1608"))), Amber(FColor::FromHex(TEXT("E0A13C")));
	const FString Tag = Controller->GetPlayerTag();
	const bool bFresh = RaiseLaidOpening != Controller->GetHomeOpenings();
	const float UnitsAt = !bFresh && RaiseUnitScroll.IsValid() ? RaiseUnitScroll->GetScrollOffset() : 0.0f;
	const float CitiesAt = !bFresh && RaiseCityScroll.IsValid() ? RaiseCityScroll->GetScrollOffset() : 0.0f;
	const float ChecksAt = !bFresh && RaiseDetailScroll.IsValid() && RaiseLaidUnit == Desk.Unit ? RaiseDetailScroll->GetScrollOffset() : 0.0f;
	const float OrdersAt = !bFresh && HomeOrdersScroll.IsValid() ? HomeOrdersScroll->GetScrollOffset() : 0.0f;
	RaiseLaidOpening = Controller->GetHomeOpenings();
	RaiseLaidUnit = Desk.Unit;

	if (Desk.Tab == 2)
	{
		HomeBody->SetContent(RaiseOrders(Board, Tag));
		HomeOrdersScroll->SetScrollOffset(OrdersAt);
		return;
	}

	// (A way of fighting kept from a time it was offered, the sea before the last port fell, counts as none.)
	const FString Plan = Screen.Plans.ContainsByPredicate([&Desk](const FRaiseChoice& Each) { return Each.Id == Desk.Plan; }) ? Desk.Plan : FString();

	// The unit shown large: the one pressed last; with none pressed, the first he can have that suits his way of fighting; and before that the tanks.
	// (Its key without its size: a corps offered as one division today may stand at two when the money is there.)
	auto Same = [](const FString& Key) { FString Kind, Size; return Key.Split(TEXT("@"), &Kind, &Size) ? Kind : Key; };
	const FRaiseUnit* Large = Desk.Unit.IsEmpty() ? nullptr : Screen.Units.FindByPredicate([&Desk](const FRaiseUnit& Each) { return Each.Key == Desk.Unit; });
	if (!Large && !Desk.Unit.IsEmpty())
	{
		Large = Screen.Units.FindByPredicate([&Same, Kept = Same(Desk.Unit)](const FRaiseUnit& Each) { return Same(Each.Key) == Kept; });
	}
	if (!Large && !Plan.IsEmpty())
	{
		Large = Screen.Units.FindByPredicate([&Plan](const FRaiseUnit& Each) { return Each.State == TEXT("ready") && Each.Plans.Contains(Plan); });
	}
	if (!Large)
	{
		Large = Screen.Units.FindByPredicate([](const FRaiseUnit& Each) { return Each.Id == TEXT("arm"); });
	}
	if (!Large && Screen.Units.Num() > 0)
	{
		Large = &Screen.Units[0];
	}

	// (Release 2, forces.ts) With a way of fighting pressed and no unit picked, the whole force that goes with it stands in the panel.
	const FRaiseForce* const Force = Plan.IsEmpty() ? nullptr : Screen.Forces.FindByPredicate([&Plan](const FRaiseForce& Each) { return Each.Plan == Plan; });
	const bool bForce = Force && Desk.Unit.IsEmpty();

	// How he wants to fight: a press lights the units that serve it; another press puts it out.
	TSharedRef<SHorizontalBox> Ways = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 12.0f, 0.0f)
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("How do you want to fight?"))).Font(Serif(TEXT("Regular"), 14.0f)).ColorAndOpacity(Cream)
		];
	for (const FRaiseChoice& Way : Screen.Plans)
	{
		const bool bOn = Way.Id == Plan;
		Ways->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 7.0f, 0.0f)
		[
			SNew(SButton).ButtonStyle(bOn ? &Look.ChipOn : &Look.Chip).ContentPadding(FMargin(12.0f, 6.0f, 14.0f, 6.0f)).IsFocusable(false).ToolTipText(FText::FromString(Way.Hint))
			.OnClicked_Lambda([this, Id = Way.Id]() { if (Controller.IsValid()) { Controller->PickRaisePlan(Id); } return FReply::Handled(); })
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SLineIcon).Kind(RaiseSign(Way.Id)).Size(16.0f).Weight(1.4f).Ink(bOn ? OnBrass : BrightBrass)]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(7.0f, 0.0f, 0.0f, 0.0f)[SNew(STextBlock).Text(FText::FromString(Way.Label)).Font(Serif(bOn ? TEXT("Bold") : TEXT("Regular"), 12.0f)).ColorAndOpacity(bOn ? OnBrass : Cream)]
			]
		];
	}
	// (The question and its answers are drawn smaller before they would run under the buttons at the end of the line.)
	TSharedRef<SHorizontalBox> Top = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Left).VAlign(VAlign_Center)[Ways]
		];
	if (Board.StaffDesks.Num() > 0 && Board.StaffDesks[0].bOn)
	{
		Top->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8.0f, 0.0f, 0.0f, 0.0f)
		[
			OfficeButton(TEXT("STAFF BUILDS TOO"), Muted, true, FString(TEXT("Your staff also orders units each turn. Press to order everything yourself. ")) + Board.StaffDesks[0].Tip, [this, Act = Board.StaffDesks[0].Act]() { if (Controller.IsValid()) { Controller->PressPage(Act); } })
		];
	}
	if (Board.bAgain)
	{
		Top->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8.0f, 0.0f, 0.0f, 0.0f)
		[
			HomeOrderButton(TEXT("ORDER AGAIN"), Board.bAgainOk, Board.bAgainOk ? FString::Printf(TEXT("%s %s in all."), *Board.AgainText, *Cash(Board.AgainCost)) : Board.AgainWhy, [this, Act = Board.AgainAct]() { if (Controller.IsValid()) { Controller->PressPage(Act); } }, true)
		];
	}

	// Every unit: men on foot, then vehicles and aircraft side by side where they fit on one line, then ships.
	const float LeftWide = 988.0f, Apart = 8.0f, PairApart = 26.0f;
	auto CountOf = [&Screen](const TCHAR* Id) { return Screen.Units.FilterByPredicate([Id](const FRaiseUnit& Each) { return Each.Group == Id; }).Num(); };
	const int32 Guns = CountOf(TEXT("guns")), Air = CountOf(TEXT("air")), Most = FMath::Clamp(FMath::Max3(CountOf(TEXT("foot")), RaiseShut(Screen, TEXT("sea")) ? 0 : CountOf(TEXT("sea")), Guns + Air), 6, 8);
	const float CardWide = FMath::FloorToFloat(FMath::Clamp((LeftWide - Apart * (Most - 1) - (PairApart - Apart)) / Most, 112.0f, 138.0f));
	const bool bPair = Guns > 0 && Air > 0 && Guns + Air <= Most;
	const FString LargeKey = Large && !bForce ? Large->Key : FString();
	bool bAimed = false;
	TSharedRef<SVerticalBox> Units = SNew(SVerticalBox);
	for (const FRaiseChoice& Group : Screen.Groups)
	{
		if (CountOf(*Group.Id) == 0 || (bPair && Group.Id == TEXT("air")))
		{
			continue;
		}
		const float Above = Units->NumSlots() == 0 ? 0.0f : 12.0f;
		if (bPair && Group.Id == TEXT("guns"))
		{
			const FRaiseChoice* Sky = Screen.Groups.FindByPredicate([](const FRaiseChoice& Each) { return Each.Id == TEXT("air"); });
			TSharedRef<SHorizontalBox> Pair = SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[RaiseRow(Screen, Group, Tag, Plan, LargeKey, CardWide, Most, bAimed)];
			if (Sky)
			{
				Pair->AddSlot().AutoWidth().Padding(PairApart, 0.0f, 0.0f, 0.0f)[RaiseRow(Screen, *Sky, Tag, Plan, LargeKey, CardWide, Most, bAimed)];
			}
			Units->AddSlot().AutoHeight().Padding(0.0f, Above, 0.0f, 0.0f)[Pair];
			continue;
		}
		Units->AddSlot().AutoHeight().Padding(0.0f, Above, 0.0f, 0.0f)[RaiseRow(Screen, Group, Tag, Plan, LargeKey, CardWide, Most, bAimed)];
	}

	TSharedRef<SVerticalBox> Whole = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Top];
	Top->SlatePrepass(RaiseMeasure());
	float Above = static_cast<float>(Top->GetDesiredSize().Y) + 9.0f; // (what stands over the units and the panel)
	const FRaiseChoice* Now = Screen.Plans.FindByPredicate([&Plan](const FRaiseChoice& Each) { return Each.Id == Plan; });
	// (Where the country has a line of its own to read, that one stands alone: the two together were shrunk to fit the page.
	// The one about its first tanks has no place beside a way of fighting without tanks, such as holding ground.)
	const FString Road = Now && Screen.RoadWays.Num() > 0 && !Screen.RoadWays.Contains(Now->Id) ? FString() : Screen.Road;
	const FString Hint = Now ? Now->Hint : Screen.Forces.Num() > 0 && Road.IsEmpty() ? FString(TEXT("Press one, and a whole force for it stands ready: the units that belong together, built at one press.")) : FString();
	if (!Hint.IsEmpty() || !Road.IsEmpty())
	{
		// (What the way of fighting comes to, in a line, and after it how far off the first tanks are, for a country that has none in reach.)
		TSharedRef<SHorizontalBox> Said = SNew(SHorizontalBox);
		if (!Hint.IsEmpty())
		{
			Said->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 18.0f, 0.0f)[SNew(STextBlock).Text(FText::FromString(Hint)).Font(Serif(TEXT("Italic"), 12.0f)).ColorAndOpacity(BrightBrass)];
		}
		if (!Road.IsEmpty())
		{
			Said->AddSlot().AutoWidth().VAlign(VAlign_Center)[SNew(STextBlock).Text(FText::FromString(Road)).Font(Serif(TEXT("Italic"), 12.0f)).ColorAndOpacity(Amber)];
		}
		Said->SlatePrepass(RaiseMeasure());
		Above += static_cast<float>(Said->GetDesiredSize().Y) + 7.0f;
		Whole->AddSlot().AutoHeight().Padding(0.0f, 7.0f, 0.0f, 0.0f)
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Left).VAlign(VAlign_Center)[Said]
		];
	}
	// The units over the cities at the left, and the panel at the right from top to foot: over the cities alone it was too
	// low for its list. (The page is 767 high on the Mac's pictures of 25 December 2026, and lower where the staff's note
	// is laid in the card: then as it was last drawn.)
	const float Drawn = static_cast<float>(HomeBody->GetTickSpaceGeometry().GetLocalSize().Y);
	const float Tall = (Drawn > 300.0f ? FMath::Min(Drawn, 764.0f) : 764.0f) - Above;
	TSharedRef<SWidget> Side = bForce ? RaiseForcePanel(*Force, Tag, Tall) : Large ? RaiseDetail(Screen, *Large, Tag, Plan, Tall) : SNullWidget::NullWidget;
	if (Force && !bForce)
	{
		// (a unit looked at out of its force: the way back to the force lies on its picture)
		Side = SNew(SOverlay)
			+ SOverlay::Slot()[Side]
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(10.0f, 10.0f, 0.0f, 0.0f)
			[
				SNew(SButton).ButtonStyle(&TownLook().Quiet).ContentPadding(FMargin(9.0f, 4.0f)).IsFocusable(false).ToolTipText(FText::FromString(FString::Printf(TEXT("Back to your %s"), *Force->Name.ToLower())))
				.OnClicked_Lambda([this]() { if (Controller.IsValid()) { Controller->PickRaiseUnit(FString()); } return FReply::Handled(); })
				[
					SNew(STextBlock).Text(FText::FromString(TEXT("‹  THE FORCE"))).Font(Typed(8.5f, true, 30)).ColorAndOpacity(BrightBrass)
				]
			];
	}
	Whole->AddSlot().FillHeight(1.0f).Padding(0.0f, 9.0f, 0.0f, 0.0f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().FillHeight(1.0f)
			[
				SAssignNew(RaiseUnitScroll, SScrollBox) + SScrollBox::Slot().Padding(0.0f, 0.0f, 8.0f, 0.0f)[Units]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 10.0f, 0.0f, 0.0f)
			[
				RaiseCities(Screen, Tag, [this]() { if (Controller.IsValid()) { Controller->SetRaiseTab(1); } })
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(12.0f, 0.0f, 0.0f, 0.0f)
		[
			SNew(SBox).WidthOverride(300.0f)[Side]
		]
	];
	HomeBody->SetContent(Whole);
	RaiseUnitScroll->SetScrollOffset(UnitsAt);
	RaiseCityScroll->SetScrollOffset(CitiesAt);
	if (Large && RaiseDetailScroll.IsValid())
	{
		RaiseDetailScroll->SetScrollOffset(ChecksAt);
	}
}
