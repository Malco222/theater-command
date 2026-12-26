// (Release 2) A battle of your own (Brian, 24 November 2026 18:36Z): "an option on the screen just to do an air, land, sea
// battle. You pick the two sides. One you play and the other is the computer. You then pick the units you want for the
// battle or the computer can pick their own. Both sides have a certain treasury budget they have to fit in."
//
// The opening screen's fourth door. The rules (Rules/custom-bridge.ts) price both armies from the campaign's own list,
// pick the computer's army, check both, and make the battle on a war of its own holding only the two armies, so that no
// campaign is touched and the units decide it, never a nation's flag or the calendar. The battle is the 3D game's own:
// the land rules' field (ALandBattle, as FIGHT IT YOURSELF opens it), the air battle (AAirBattle, as FLY IT YOURSELF does)
// or the sea battle he commands (ASeaBattle, as COMMAND THE FLEET does). Only battlefields whose look passed the art
// director and the Mac are offered (FieldLookPassed). The sea is open where a fleet can be commanded (the row seacommand,
// ASeaBattle::CommandOn) and shown locked where not.

#include "Campaign/CampaignPlayerController.h"
#include "Campaign/CampaignGameMode.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignSession.h"
#include "Campaign/CampaignSounds.h"
#include "Release2Ship.h"
#include "TheaterCommand.h"
#include "Battle/AirBattle.h"
#include "Battle/LandBattle.h"
#include "Battle/SeaBattle.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace CustomBattle
{
	/** The rules, loaded: a battle of your own needs no war running (FCampaignSession::CallBattle's IsOwnBattle). */
	FCampaignSession* RulesOf(ACampaignGameMode* Mode)
	{
		FCampaignSession* Rules = Mode ? Mode->GetSession() : nullptr;
		return Rules && Rules->IsReady() ? Rules : nullptr;
	}

	/** The rules' level of a land battle ("Decisive victory"), read as the attacker reads it, as his side reads it. */
	FString LevelFor(const FString& Level, bool bAttacks)
	{
		if (bAttacks)
		{
			return Level;
		}
		static const TMap<FString, FString> Flip = {
			{ TEXT("Heroic victory"), TEXT("Crushing defeat") }, { TEXT("Decisive victory"), TEXT("Decisive defeat") },
			{ TEXT("Close victory"), TEXT("Close defeat") }, { TEXT("Pyrrhic victory"), TEXT("Close defeat") },
			{ TEXT("Close defeat"), TEXT("Close victory") }, { TEXT("Decisive defeat"), TEXT("Decisive victory") },
			{ TEXT("Crushing defeat"), TEXT("Heroic victory") },
		};
		const FString* Mirrored = Flip.Find(Level);
		return Mirrored ? *Mirrored : Level;
	}

	FString Written(const TSharedRef<FJsonObject>& Object)
	{
		FString Out;
		const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
		FJsonSerializer::Serialize(Object, Writer);
		return Out;
	}

	TSharedPtr<FJsonObject> Read(const FString& Text)
	{
		TSharedPtr<FJsonObject> Out;
		if (Text.IsEmpty() || Text == TEXT("null"))
		{
			return nullptr;
		}
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		return FJsonSerializer::Deserialize(Reader, Out) && Out.IsValid() ? Out : nullptr;
	}

	/** One of the rules' calls for a battle of your own; its answer read, or null. */
	TSharedPtr<FJsonObject> Ask(FCampaignSession* Rules, const TCHAR* Function, const FString& Arguments)
	{
		FString Reply, Error;
		if (!Rules || !Rules->CallBattle(Function, Arguments, Reply, Error))
		{
			UE_LOG(LogTheater, Warning, TEXT("A battle of your own: TC.%s failed: %s"), Function, *Error);
			return nullptr;
		}
		return Read(Reply);
	}

	/** Why the rules would not make the battle (TC.customWhy), in their words. */
	FString WhyNot(FCampaignSession* Rules)
	{
		FString Reply, Error;
		if (Rules && Rules->CallBattle(TEXT("customWhy"), TEXT("[]"), Reply, Error))
		{
			FString Why;
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Reply);
			TSharedPtr<FJsonValue> Value;
			if (FJsonSerializer::Deserialize(Reader, Value) && Value.IsValid() && Value->TryGetString(Why) && !Why.IsEmpty())
			{
				return Why;
			}
		}
		return TEXT("This battle cannot be fought as it stands.");
	}

	const TArray<TSharedPtr<FJsonValue>>& ArrayOf(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field)
	{
		static const TArray<TSharedPtr<FJsonValue>> None;
		const TArray<TSharedPtr<FJsonValue>>* Out = nullptr;
		return Object.IsValid() && Object->TryGetArrayField(Field, Out) && Out ? *Out : None;
	}

	TSharedPtr<FJsonObject> ObjectOf(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field)
	{
		const TSharedPtr<FJsonObject>* Out = nullptr;
		return Object.IsValid() && Object->TryGetObjectField(Field, Out) && Out ? *Out : nullptr;
	}

	FString StringOf(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field)
	{
		FString Out;
		return Object.IsValid() && Object->TryGetStringField(Field, Out) ? Out : FString();
	}

	int32 NumberOf(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field, int32 Default = 0)
	{
		double Out = 0.0;
		return Object.IsValid() && Object->TryGetNumberField(Field, Out) ? FMath::RoundToInt(Out) : Default;
	}

	/** The rules' month (turn 1 is September 1939) of a year and a month, as custom-bridge.ts turnOf counts it. */
	int32 TurnOf(int32 Year, int32 Month)
	{
		const int32 T = (Year - 1939) * 12 + (Month - 1) - 7;
		return T < 1 ? T + 12 : T;
	}

	/** The province of the map by its name, or INDEX_NONE. */
	int32 RegionNamed(const FCampaignMapData& Data, const FString& Name)
	{
		for (int32 Index = 0; Index < Data.Regions.Num(); ++Index)
		{
			if (Data.Regions[Index].Name.Equals(Name, ESearchCase::IgnoreCase))
			{
				return Index;
			}
		}
		return INDEX_NONE;
	}

	/** Whether a nation can lead a side: at sea one with ships to sail, on land and in the air all but those the rules offer
	 * for the sea alone. (With the sea shut the rules name neither, and every nation can.) */
	bool CanLead(const TArray<TSharedPtr<FJsonValue>>& Nations, int32 Index, bool bSea)
	{
		const TSharedPtr<FJsonObject> Nation = Nations.IsValidIndex(Index) ? Nations[Index]->AsObject() : nullptr;
		return bSea ? ArrayOf(Nation, TEXT("ships")).Num() > 0 : StringOf(Nation, TEXT("only")) != TEXT("sea");
	}

	/** The next nation from this one, on (1) or back (-1), that can lead and is not the other side's; this one where there is none. */
	int32 NextNation(const TArray<TSharedPtr<FJsonValue>>& Nations, int32 From, int32 Step, int32 Other, bool bSea)
	{
		int32 Next = From;
		for (int32 Tries = 0; Tries < Nations.Num(); ++Tries)
		{
			Next = (Next + Step + Nations.Num()) % Nations.Num();
			if (Next != Other && CanLead(Nations, Next, bSea))
			{
				return Next;
			}
		}
		return From;
	}

	/** Whether a nation can sail this kind of ship ("bb", "cv", "ca", "dd"). */
	bool CanSail(const TArray<TSharedPtr<FJsonValue>>& Nations, int32 Index, const FString& Kind)
	{
		const TSharedPtr<FJsonObject> Nation = Nations.IsValidIndex(Index) ? Nations[Index]->AsObject() : nullptr;
		for (const TSharedPtr<FJsonValue>& Value : ArrayOf(Nation, TEXT("ships")))
		{
			FString Known;
			if (Value.IsValid() && Value->TryGetString(Known) && Known == Kind)
			{
				return true;
			}
		}
		return false;
	}

	/** A kind of ship as the game's models name it, with whose she is: "Battleship:UK", as the fleet's own cards have it. */
	FString ShipModel(const FString& Kind, const FString& Nation)
	{
		const TCHAR* Class = Kind == TEXT("bb") ? TEXT("Battleship:") : Kind == TEXT("cv") ? TEXT("Carrier:") : Kind == TEXT("ca") ? TEXT("Cruiser:") : TEXT("Destroyer:");
		return FString(Class) + Nation;
	}

	/** "18,800": the treasury's money, the rules' price a hundred times over, as the rules' own words give it. */
	FString Money(int32 Units)
	{
		return FText::AsNumber(static_cast<int64>(Units) * 100).ToString();
	}

	/** Whether a battle at sea can be fought by night: a fleet can be commanded, and the row seanights is on. */
	bool NightsOn()
	{
		return ASeaBattle::CommandOn() && Release2Ship::Ships(Release2Ship::EKind::CampaignRule, TEXT("seanightsrule"));
	}
}

void ACampaignPlayerController::LoadCustomOffer()
{
	FCampaignSession* Rules = CustomBattle::RulesOf(GetMode());
	// (the sea asked for only where a fleet can be commanded: else the offer is the one it has always been)
	Custom.bOfferSea = ASeaBattle::CommandOn();
	Custom.bOfferNight = CustomBattle::NightsOn();
	Custom.Offer = CustomBattle::Ask(Rules, TEXT("customOffer"), Custom.bOfferNight ? TEXT("[{\"sea\":true,\"night\":true}]") : Custom.bOfferSea ? TEXT("[{\"sea\":true}]") : TEXT("[]"));
	if (!Custom.Offer.IsValid())
	{
		return;
	}
	const TArray<TSharedPtr<FJsonValue>>& Nations = CustomBattle::ArrayOf(Custom.Offer, TEXT("nations"));
	// His side the first great power, the computer's the next. Both start trained alike with the same kit, a fair fight
	// (units decide, never the flag): he raises or lowers either side himself.
	Custom.Nat[0] = 0;
	Custom.Nat[1] = Nations.Num() > 1 ? 1 : 0;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		Custom.Train[Side] = 1; // ("Trained")
		Custom.Kit[Side] = CustomBattle::NumberOf(Custom.Offer, TEXT("kit"), 3);
	}
	Custom.Size = CustomBattle::StringOf(Custom.Offer, TEXT("size"));
	if (Custom.Size.IsEmpty())
	{
		Custom.Size = TEXT("battle");
	}
}

FString ACampaignPlayerController::CustomSpecJson(bool bWithTheirs) const
{
	const TArray<TSharedPtr<FJsonValue>>& Nations = CustomBattle::ArrayOf(Custom.Offer, TEXT("nations"));
	TSharedRef<FJsonObject> Spec = MakeShared<FJsonObject>();
	Spec->SetStringField(TEXT("domain"), Custom.Domain);
	Spec->SetStringField(TEXT("place"), Custom.Domain == TEXT("sea") ? Custom.SeaPlace : Custom.Domain == TEXT("air") ? Custom.AirPlace : Custom.Place);
	Spec->SetStringField(TEXT("size"), Custom.Size);
	Spec->SetStringField(TEXT("role"), Custom.Role);
	Spec->SetStringField(TEXT("kind"), Custom.Domain == TEXT("sea") && Custom.bOfferNight ? Custom.SeaKind : Custom.Kind);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		TSharedRef<FJsonObject> Out = MakeShared<FJsonObject>();
		const TSharedPtr<FJsonObject> Nation = Nations.IsValidIndex(Custom.Nat[Side]) ? Nations[Custom.Nat[Side]]->AsObject() : nullptr;
		Out->SetStringField(TEXT("nat"), CustomBattle::StringOf(Nation, TEXT("nat")));
		Out->SetNumberField(TEXT("kit"), Custom.Kit[Side]);
		Out->SetNumberField(TEXT("train"), Custom.Train[Side]);
		if (Side == 1 && Custom.bTheyPick && !bWithTheirs)
		{
			// (left to the computer: the rules pick it)
			Out->SetField(TEXT("buys"), MakeShared<FJsonValueNull>());
		}
		else
		{
			TSharedRef<FJsonObject> Buys = MakeShared<FJsonObject>();
			for (const TPair<FString, int32>& Buy : Custom.Buys[Side])
			{
				if (Buy.Value > 0)
				{
					Buys->SetNumberField(Buy.Key, Buy.Value);
				}
			}
			Out->SetObjectField(TEXT("buys"), Buys);
			Out->SetNumberField(TEXT("works"), Custom.Works[Side]);
		}
		Spec->SetObjectField(Side == 0 ? TEXT("me") : TEXT("them"), Out);
	}
	return CustomBattle::Written(Spec);
}

void ACampaignPlayerController::RefreshCustom()
{
	FCustomPage& P = Opening.Custom;
	P = FCustomPage();
	P.Last = Custom.Last;
	FCampaignSession* Rules = CustomBattle::RulesOf(GetMode());
	if (!Custom.Offer.IsValid() || Custom.bOfferSea != ASeaBattle::CommandOn() || Custom.bOfferNight != CustomBattle::NightsOn())
	{
		LoadCustomOffer();
	}
	if (!Rules || !Custom.Offer.IsValid())
	{
		P.Problem = FText::FromString(TEXT("The rules have not offered a battle of your own yet."));
		++Opening.Revision;
		return;
	}
	P.bReady = true;
	const TSharedPtr<FJsonObject>& O = Custom.Offer;
	const TSharedPtr<FJsonObject> SeaRow = CustomBattle::ObjectOf(O, TEXT("sea"));
	if (SeaRow.IsValid())
	{
		SeaRow->TryGetBoolField(TEXT("open"), P.bSeaOpen);
	}
	if (Custom.Domain == TEXT("sea") && !P.bSeaOpen)
	{
		// (the row was turned off with a battle at sea on the page: back to the land, its army made afresh)
		Custom.Domain = TEXT("land");
		Custom.bPicked = false;
		Custom.bTheyPick = true;
	}
	const bool bAir = Custom.Domain == TEXT("air");
	const bool bSea = Custom.Domain == TEXT("sea");
	P.bSea = bSea;
	const bool bAttack = Custom.Role == TEXT("att");

	auto Chip = [](TArray<FCustomChip>& Into, const FString& Id, const FString& Name, const FString& Tip, bool bOn, bool bLocked = false)
	{
		FCustomChip& C = Into.AddDefaulted_GetRef();
		C.Id = Id;
		C.Name = FText::FromString(Name);
		C.Tip = FText::FromString(Tip);
		C.bOn = bOn;
		C.bLocked = bLocked;
	};

	// The kind of battle: land, air and sea; the sea locked, with why, where a fleet cannot be commanded.
	Chip(P.Domains, TEXT("land"), TEXT("LAND"), TEXT("Armies on a battlefield of the real map, fought in the 3D field."), !bAir && !bSea);
	Chip(P.Domains, TEXT("air"), TEXT("AIR"), TEXT("A raid or a fight for the sky, flown in the 3D air battle."), bAir);
	Chip(P.Domains, TEXT("sea"), TEXT("SEA"), P.bSeaOpen ? FString(TEXT("Fleets on open water, commanded in the 3D sea battle.")) : CustomBattle::StringOf(SeaRow, TEXT("why")), bSea, !P.bSeaOpen);

	// The nations, the kit and the training of each side.
	const TArray<TSharedPtr<FJsonValue>>& Nations = CustomBattle::ArrayOf(O, TEXT("nations"));
	const TArray<TSharedPtr<FJsonValue>>& Kits = CustomBattle::ArrayOf(O, TEXT("kits"));
	const TArray<TSharedPtr<FJsonValue>>& Trainings = CustomBattle::ArrayOf(O, TEXT("training"));
	int32 Year = 0; // (the newer kit's year: the battle is fought then, in its battlefield's month)
	for (int32 Side = 0; Side < 2; ++Side)
	{
		Custom.Nat[Side] = Nations.Num() > 0 ? (Custom.Nat[Side] % Nations.Num() + Nations.Num()) % Nations.Num() : 0;
		if (!CustomBattle::CanLead(Nations, Custom.Nat[Side], bSea))
		{
			Custom.Nat[Side] = CustomBattle::NextNation(Nations, Custom.Nat[Side], 1, Custom.Nat[1 - Side], bSea); // (a country with no coast at sea, or Japan on land)
		}
		Custom.Kit[Side] = FMath::Clamp(Custom.Kit[Side], 1, FMath::Max(1, Kits.Num()));
		Custom.Train[Side] = FMath::Clamp(Custom.Train[Side], 0, FMath::Max(0, Trainings.Num() - 1));
		FCustomSideView& V = Side == 0 ? P.Mine : P.Theirs;
		const TSharedPtr<FJsonObject> Nation = Nations.IsValidIndex(Custom.Nat[Side]) ? Nations[Custom.Nat[Side]]->AsObject() : nullptr;
		V.Nat = CustomBattle::StringOf(Nation, TEXT("nat"));
		V.Name = FText::FromString(CustomBattle::StringOf(Nation, TEXT("name")));
		const FString Hex = CustomBattle::StringOf(Nation, TEXT("color"));
		V.Color = Hex.IsEmpty() ? FLinearColor::Gray : FLinearColor(FColor::FromHex(Hex));
		const TSharedPtr<FJsonObject> Kit = Kits.IsValidIndex(Custom.Kit[Side] - 1) ? Kits[Custom.Kit[Side] - 1]->AsObject() : nullptr;
		V.Kit = FText::FromString(CustomBattle::StringOf(Kit, TEXT("name")));
		const int32 KitYear = CustomBattle::NumberOf(Kit, TEXT("year"), 1943);
		V.KitTip = FText::FromString(bSea
			? FString::Printf(TEXT("Ships, guns and aircraft as the navies had them in %d. Better kit raises the odds; the flag does not."), KitYear)
			: FString::Printf(TEXT("Tanks, guns and aircraft as the armies had them in %d. Better kit raises the odds; the flag does not."), KitYear));
		Year = FMath::Max(Year, CustomBattle::NumberOf(Kit, TEXT("year"), 1943));
		const TSharedPtr<FJsonObject> Training = Trainings.IsValidIndex(Custom.Train[Side]) ? Trainings[Custom.Train[Side]]->AsObject() : nullptr;
		V.Training = FText::FromString(CustomBattle::StringOf(Training, TEXT("name")));
		V.TrainingTip = FText::FromString(CustomBattle::StringOf(Training, TEXT("blurb")));
		V.bComputerPicks = Side == 1 && Custom.bTheyPick;
		V.bAttacks = (Side == 0) == bAttack;
	}

	// (At sea a fleet holds only what its country can sail, and by night no carriers: with another flag over it that cannot,
	// or in the dark, the computer makes that side's fleet again.)
	for (int32 Side = 0; bSea && Side < 2; ++Side)
	{
		for (const TPair<FString, int32>& Buy : Custom.Buys[Side])
		{
			if (Buy.Value > 0 && (!CustomBattle::CanSail(Nations, Custom.Nat[Side], Buy.Key) || (Custom.IsSeaNight() && Buy.Key == TEXT("cv"))))
			{
				if (Side == 0)
				{
					Custom.bPicked = false;
				}
				else
				{
					Custom.bTheyPick = true;
				}
				break;
			}
		}
	}

	// The battlefields: on land only those whose look passed the art director and the Mac's speed check.
	{
		FString& Chosen = bSea ? Custom.SeaPlace : bAir ? Custom.AirPlace : Custom.Place;
		const TArray<TSharedPtr<FJsonValue>>& Places = CustomBattle::ArrayOf(O, bSea ? TEXT("seaPlaces") : bAir ? TEXT("airPlaces") : TEXT("places"));
		const FCampaignMapData* Data = Map.IsValid() ? &Map->GetData() : nullptr;
		bool bFound = false;
		FString First;
		for (const TSharedPtr<FJsonValue>& Value : Places)
		{
			const TSharedPtr<FJsonObject> Place = Value.IsValid() ? Value->AsObject() : nullptr;
			const FString Id = CustomBattle::StringOf(Place, TEXT("id"));
			if (Id.IsEmpty())
			{
				continue;
			}
			if (!bAir && !bSea)
			{
				const int32 Region = Data ? CustomBattle::RegionNamed(*Data, CustomBattle::StringOf(Place, TEXT("region"))) : INDEX_NONE;
				const FString Look = Region != INDEX_NONE ? FieldLookAt(*Data, Region, CustomBattle::TurnOf(Year, CustomBattle::NumberOf(Place, TEXT("month"), 6))) : FString();
				if (Look.IsEmpty() || !FieldLookPassed(Look))
				{
					continue;
				}
			}
			if (First.IsEmpty())
			{
				First = Id;
			}
			const bool bOn = Id == Chosen;
			bFound |= bOn;
			Chip(P.Places, Id, CustomBattle::StringOf(Place, TEXT("name")), CustomBattle::StringOf(Place, TEXT("blurb")), bOn);
			if (bOn)
			{
				P.PlaceBlurb = FText::FromString(CustomBattle::StringOf(Place, TEXT("blurb")));
			}
		}
		if (!bFound && !First.IsEmpty())
		{
			Chosen = First;
			P.Places[0].bOn = true;
			P.PlaceBlurb = P.Places[0].Tip;
		}
		if (P.Places.Num() == 0)
		{
			P.Problem = FText::FromString(TEXT("No battlefield of this kind has passed the art director and the Mac's speed check yet."));
		}
	}

	// The treasury, the sides and the kind of battle: in the air a raid or a fight for the sky, at sea by day or by night.
	for (const TSharedPtr<FJsonValue>& Value : CustomBattle::ArrayOf(O, TEXT("sizes")))
	{
		const TSharedPtr<FJsonObject> Size = Value.IsValid() ? Value->AsObject() : nullptr;
		const FString Id = CustomBattle::StringOf(Size, TEXT("id"));
		const int32 Budget = CustomBattle::NumberOf(Size, bSea ? TEXT("sea") : bAir ? TEXT("air") : TEXT("land"));
		Chip(P.Sizes, Id, FString::Printf(TEXT("%s  ·  %s"), *CustomBattle::StringOf(Size, TEXT("name")).ToUpper(), *CustomBattle::Money(Budget)),
			CustomBattle::StringOf(Size, bSea ? TEXT("seaBlurb") : TEXT("blurb")), Id == Custom.Size);
	}
	Chip(P.Roles, TEXT("att"), bAir ? TEXT("YOU RAID") : TEXT("YOU ATTACK"), bSea ? TEXT("Your fleet goes looking for the computer's.") : bAir ? TEXT("Your aircraft fly to the target; the computer's defend it.") : TEXT("Your army attacks; the computer's holds the ground and may dig in."), bAttack);
	Chip(P.Roles, TEXT("def"), TEXT("YOU DEFEND"), bSea ? TEXT("The computer's fleet comes looking for yours.") : bAir ? TEXT("The computer's aircraft come for the target; yours defend it.") : TEXT("The computer's army attacks; yours holds the ground and may dig in."), !bAttack);
	if (bAir || bSea)
	{
		const FString& Fought = bSea ? Custom.SeaKind : Custom.Kind;
		for (const TSharedPtr<FJsonValue>& Value : CustomBattle::ArrayOf(bSea ? SeaRow : CustomBattle::ObjectOf(O, TEXT("air")), TEXT("kinds")))
		{
			const TSharedPtr<FJsonObject> Kind = Value.IsValid() ? Value->AsObject() : nullptr;
			const FString Id = CustomBattle::StringOf(Kind, TEXT("id"));
			Chip(P.Kinds, Id, CustomBattle::StringOf(Kind, TEXT("name")).ToUpper(), CustomBattle::StringOf(Kind, TEXT("blurb")), Id == Fought);
		}
	}

	// The armies: his made by the computer the first time, so the door opens on a battle ready to fight; the computer's
	// its own pick, made again whenever the battle changes, unless he chooses it himself.
	auto Take = [this](int32 Side, const TSharedPtr<FJsonObject>& Army)
	{
		Custom.Buys[Side].Reset();
		const TSharedPtr<FJsonObject> Buys = CustomBattle::ObjectOf(Army, TEXT("buys"));
		if (Buys.IsValid())
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Buy : Buys->Values)
			{
				double N = 0.0;
				if (Buy.Value.IsValid() && Buy.Value->TryGetNumber(N) && N > 0.0)
				{
					Custom.Buys[Side].Add(Buy.Key, FMath::RoundToInt(N));
				}
			}
		}
		Custom.Works[Side] = CustomBattle::NumberOf(Army, TEXT("works"));
	};
	// (the defence first, as the rules settle it: the attack's pick weighs whether the defence dug in)
	auto PickMine = [&]()
	{
		if (!Custom.bPicked && P.Places.Num() > 0)
		{
			Take(0, CustomBattle::Ask(Rules, TEXT("customArmy"), FString::Printf(TEXT("[%s,\"me\"]"), *CustomSpecJson(true))));
			Custom.bPicked = true;
		}
	};
	auto PickTheirs = [&]()
	{
		if (Custom.bTheyPick && P.Places.Num() > 0)
		{
			Take(1, CustomBattle::Ask(Rules, TEXT("customArmy"), FString::Printf(TEXT("[%s,\"them\"]"), *CustomSpecJson(true))));
		}
	};
	if (bAttack)
	{
		PickTheirs();
		PickMine();
	}
	else
	{
		PickMine();
		PickTheirs();
	}

	// The price list: what each side has of each, and the defence's works.
	{
		const TSharedPtr<FJsonObject> List = bSea ? SeaRow : CustomBattle::ObjectOf(O, bAir ? TEXT("air") : TEXT("land"));
		for (const TSharedPtr<FJsonValue>& Value : CustomBattle::ArrayOf(List, TEXT("buys")))
		{
			const TSharedPtr<FJsonObject> Buy = Value.IsValid() ? Value->AsObject() : nullptr;
			FCustomBuyRow& Row = P.Buys.AddDefaulted_GetRef();
			Row.Kind = CustomBattle::StringOf(Buy, TEXT("kind"));
			Row.Name = FText::FromString(CustomBattle::StringOf(Buy, TEXT("label")));
			Row.Tip = FText::FromString(CustomBattle::StringOf(Buy, TEXT("blurb")));
			Row.Cost = CustomBattle::NumberOf(Buy, TEXT("cost"));
			Row.Mine = Custom.Buys[0].FindRef(Row.Kind);
			Row.Theirs = Custom.Buys[1].FindRef(Row.Kind);
			if (bSea)
			{
				Row.bMineCan = CustomBattle::CanSail(Nations, Custom.Nat[0], Row.Kind);
				Row.bTheirsCan = CustomBattle::CanSail(Nations, Custom.Nat[1], Row.Kind);
				Row.Model = CustomBattle::ShipModel(Row.Kind, Row.bMineCan || !Row.bTheirsCan ? P.Mine.Nat : P.Theirs.Nat);
				if (Custom.IsSeaNight() && Row.Kind == TEXT("cv"))
				{
					Row.bMineCan = Row.bTheirsCan = false; // (nothing flies off a carrier in the dark)
				}
			}
		}
		const TSharedPtr<FJsonObject> Works = CustomBattle::ObjectOf(List, bAir ? TEXT("flak") : TEXT("works"));
		if (Works.IsValid())
		{
			FCustomBuyRow& Row = P.Buys.AddDefaulted_GetRef();
			Row.Kind = TEXT("works");
			Row.Name = FText::FromString(CustomBattle::StringOf(Works, TEXT("label")));
			Row.Tip = FText::FromString(CustomBattle::StringOf(Works, TEXT("blurb")));
			Row.bDefenceOnly = true;
			Row.Mine = bAttack ? 0 : Custom.Works[0];
			Row.Theirs = bAttack ? Custom.Works[1] : 0;
			if (bAir)
			{
				// (the guns in levels, each dearer than the one before: the next level's price)
				const TArray<TSharedPtr<FJsonValue>>& Costs = CustomBattle::ArrayOf(Works, TEXT("costs"));
				Row.Most = CustomBattle::NumberOf(Works, TEXT("most"), Costs.Num());
				const int32 Have = bAttack ? Row.Theirs : Row.Mine;
				Row.Cost = Costs.IsValidIndex(Have) ? FMath::RoundToInt(Costs[Have]->AsNumber()) : 0;
			}
			else
			{
				Row.Most = 1;
				Row.Cost = CustomBattle::NumberOf(Works, TEXT("cost"));
			}
		}
	}

	// The rules' check of both armies: the treasury, the room on the ground, and why it cannot be fought yet.
	if (P.Places.Num() > 0)
	{
		const TSharedPtr<FJsonObject> Check = CustomBattle::Ask(Rules, TEXT("customCheck"), FString::Printf(TEXT("[%s]"), *CustomSpecJson(true)));
		if (!Check.IsValid())
		{
			P.Problem = FText::FromString(TEXT("The rules could not weigh this battle."));
		}
		else
		{
			bool bOk = false;
			Check->TryGetBoolField(TEXT("ok"), bOk);
			P.bCanFight = bOk;
			P.Problem = bOk ? FText::GetEmpty() : FText::FromString(CustomBattle::StringOf(Check, TEXT("why")));
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const TSharedPtr<FJsonObject> S = CustomBattle::ObjectOf(Check, Side == 0 ? TEXT("me") : TEXT("them"));
				FCustomSideView& V = Side == 0 ? P.Mine : P.Theirs;
				V.Spent = CustomBattle::NumberOf(S, TEXT("spent"));
				V.Budget = CustomBattle::NumberOf(S, TEXT("budget"));
				const int32 Count = CustomBattle::NumberOf(S, TEXT("count"));
				const int32 Room = CustomBattle::NumberOf(S, TEXT("room"));
				const int32 Roads = CustomBattle::NumberOf(S, TEXT("roads"));
				V.Room = FText::FromString(bSea ? FString::Printf(TEXT("%d of the %d ships the sea has room for"), Count, Room)
					: bAir ? FString::Printf(TEXT("%d of the %d wings the sky has room for"), Count, Room)
					// (where the roads take fewer than the ground holds, both are told: the rest can only be artillery)
					: Roads > 0 && Roads < Room ? FString::Printf(TEXT("%d corps. Room for %d, and for %d more of artillery"), Count, Roads, Room - Roads)
					: FString::Printf(TEXT("%d of the %d corps the ground has room for"), Count, Room));
			}
		}
	}
	++Opening.Revision;
}

void ACampaignPlayerController::PressCustom(const FString& What)
{
	if (Custom.bOpen)
	{
		return; // (one battle at a time)
	}
	TArray<FString> Part;
	What.ParseIntoArray(Part, TEXT(":"), false);
	if (Part.Num() == 0)
	{
		return;
	}
	const FString& Verb = Part[0];
	const int32 Side = Part.Num() > 1 && Part[1] == TEXT("them") ? 1 : 0;
	const int32 Step = Part.Num() > 2 && Part.Last().StartsWith(TEXT("-")) ? -1 : 1;
	const TArray<TSharedPtr<FJsonValue>>& Nations = CustomBattle::ArrayOf(Custom.Offer, TEXT("nations"));
	// (An army the computer made for him is made again for another battlefield, treasury, side, kind or kit, as the
	// computer's own is: made for the hedgerows it was too big for the hills, and FIGHT THE BATTLE went gray at one press.)
	if (!Custom.bOwnHand && (Verb == TEXT("place") || Verb == TEXT("size") || Verb == TEXT("role") || Verb == TEXT("kind") || Verb == TEXT("nat") || Verb == TEXT("kit") || Verb == TEXT("train")))
	{
		Custom.bPicked = false;
	}
	if (Verb == TEXT("domain") && Part.Num() > 1)
	{
		if (Part[1] == TEXT("land") || Part[1] == TEXT("air") || (Part[1] == TEXT("sea") && Opening.Custom.bSeaOpen))
		{
			if (Custom.Domain != Part[1])
			{
				// (another price list: his army is made again by the computer, which he can then change)
				Custom.Domain = Part[1];
				Custom.bPicked = false;
				Custom.bOwnHand = false;
				Custom.Works[0] = Custom.Works[1] = 0;
				Custom.Buys[1].Reset();
			}
		}
		else
		{
			return; // (the sea is locked: its chip says why)
		}
	}
	else if (Verb == TEXT("place") && Part.Num() > 1)
	{
		(Custom.Domain == TEXT("sea") ? Custom.SeaPlace : Custom.Domain == TEXT("air") ? Custom.AirPlace : Custom.Place) = Part[1];
	}
	else if (Verb == TEXT("size") && Part.Num() > 1)
	{
		Custom.Size = Part[1];
	}
	else if (Verb == TEXT("role") && Part.Num() > 1)
	{
		Custom.Role = Part[1] == TEXT("def") ? TEXT("def") : TEXT("att");
		// (works are the defence's alone: they go with the side that no longer defends)
		Custom.Works[Custom.Role == TEXT("att") ? 0 : 1] = 0;
	}
	else if (Verb == TEXT("kind") && Part.Num() > 1)
	{
		if (Part[1] == TEXT("day") || Part[1] == TEXT("night"))
		{
			Custom.SeaKind = Part[1];
		}
		else
		{
			Custom.Kind = Part[1] == TEXT("superiority") ? TEXT("superiority") : TEXT("bomb");
		}
	}
	else if (Verb == TEXT("nat") && Nations.Num() > 1)
	{
		// (the next nation that is not the other side's, and can fight this kind of battle; the training and kit stay as he
		// set them: the flag changes nothing else)
		Custom.Nat[Side] = CustomBattle::NextNation(Nations, Custom.Nat[Side], Step, Custom.Nat[1 - Side], Custom.Domain == TEXT("sea"));
	}
	else if (Verb == TEXT("kit"))
	{
		Custom.Kit[Side] += Step;
	}
	else if (Verb == TEXT("train"))
	{
		Custom.Train[Side] += Step;
	}
	else if (Verb == TEXT("buy") && Part.Num() > 2)
	{
		const FString Kind = Part[2];
		if (Custom.Domain == TEXT("sea") && Step > 0 && (!CustomBattle::CanSail(Nations, Custom.Nat[Side], Kind) || (Custom.IsSeaNight() && Kind == TEXT("cv"))))
		{
			return; // (a kind of ship this navy has none of, or a carrier by night: its cell is a dash)
		}
		if (Side == 1)
		{
			Custom.bTheyPick = false; // (he is choosing the computer's army now)
		}
		else
		{
			Custom.bOwnHand = true;
		}
		if (Kind == TEXT("works"))
		{
			Custom.Works[Side] = FMath::Clamp(Custom.Works[Side] + Step, 0, Custom.Domain == TEXT("air") ? 3 : 1);
		}
		else
		{
			int32& N = Custom.Buys[Side].FindOrAdd(Kind);
			N = FMath::Clamp(N + Step, 0, 20);
		}
	}
	else if (Verb == TEXT("pick"))
	{
		if (Side == 0)
		{
			Custom.bPicked = false; // (made again by the computer on the refresh)
			Custom.bOwnHand = false;
		}
		else
		{
			Custom.bTheyPick = !Custom.bTheyPick;
		}
	}
	else if (Verb == TEXT("clear"))
	{
		Custom.Buys[Side].Reset();
		Custom.Works[Side] = 0;
		Custom.bPicked = true;
		if (Side == 1)
		{
			Custom.bTheyPick = false;
		}
		else
		{
			Custom.bOwnHand = true;
		}
	}
	else if (Verb == TEXT("fight"))
	{
		FightCustom();
		return;
	}
	CampaignSounds::Play(this, TEXT("click"), 0.35f);
	RefreshCustom();
}

void ACampaignPlayerController::FightCustom()
{
	FCampaignSession* Rules = CustomBattle::RulesOf(GetMode());
	UWorld* Here = GetWorld();
	if (!Rules || !Here || !Opening.Custom.bCanFight || TActorIterator<ALandBattle>(Here) || TActorIterator<AAirBattle>(Here) || TActorIterator<ASeaBattle>(Here))
	{
		return;
	}
	TSharedRef<FJsonObject> Spec = MakeShared<FJsonObject>();
	{
		TSharedPtr<FJsonObject> Made = CustomBattle::Read(CustomSpecJson(true));
		if (!Made.IsValid())
		{
			return;
		}
		Spec = Made.ToSharedRef();
	}
	// (a new battle each time: its own dice)
	Spec->SetNumberField(TEXT("seed"), NewSeed());
	const FString SpecText = CustomBattle::Written(Spec);
	const FString Domain = Custom.Domain;
	const TWeakObjectPtr<ACampaignPlayerController> Self(this);
	Custom.Last = FText::GetEmpty();
	CampaignSounds::Play(this, TEXT("stamp"), 0.6f);

	if (Domain == TEXT("air"))
	{
		AAirBattle* Sky = Here->SpawnActor<AAirBattle>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (!Sky)
		{
			return;
		}
		Sky->HandBack = [Self](const FString& EndJson)
		{
			if (ACampaignPlayerController* Me = Self.Get())
			{
				Me->CustomHandBack(TEXT("air"), EndJson);
			}
		};
		// (held as his own raid is, so every guard on the map behind it holds too: IsAnswering's keys, END THE MONTH)
		Custom.bOpen = true;
		LiveRaid = Sky;
		if (!Sky->BeginLiveCall(Rules, TEXT("customAirStart"), FString::Printf(TEXT("[%s]"), *SpecText)))
		{
			Sky->HandBack = nullptr;
			Sky->Destroy();
			LiveRaid.Reset();
			Custom.bOpen = false;
			Opening.Custom.Problem = FText::FromString(CustomBattle::WhyNot(Rules));
			Opening.Custom.bCanFight = false;
			++Opening.Revision;
			return;
		}
		UE_LOG(LogTheater, Display, TEXT("A battle of your own: the air battle opened (%s)"), *SpecText);
		return;
	}
	if (Domain == TEXT("sea"))
	{
		ASeaBattle* Fleets = Here->SpawnActor<ASeaBattle>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (!Fleets)
		{
			return;
		}
		Fleets->HandBack = [Self](const FString& EndJson)
		{
			if (ACampaignPlayerController* Me = Self.Get())
			{
				Me->CustomHandBack(TEXT("sea"), EndJson);
			}
		};
		// (held as a month's action is, as the air's is as his own raid)
		Custom.bOpen = true;
		LiveSea = Fleets;
		if (!Fleets->BeginLiveCall(Rules, TEXT("customSeaStart"), FString::Printf(TEXT("[%s]"), *SpecText)))
		{
			Fleets->HandBack = nullptr;
			Fleets->Destroy();
			LiveSea.Reset();
			Custom.bOpen = false;
			Opening.Custom.Problem = FText::FromString(CustomBattle::WhyNot(Rules));
			Opening.Custom.bCanFight = false;
			++Opening.Revision;
			return;
		}
		UE_LOG(LogTheater, Display, TEXT("A battle of your own: the sea battle opened (%s)"), *SpecText);
		return;
	}

	// On land: the look made on the war of its own, the place on the earth added for the land rules' sky and ground, as
	// FIGHT IT YOURSELF adds it.
	FString LookText, Error;
	if (!Rules->CallBattle(TEXT("customLook"), FString::Printf(TEXT("[%s]"), *SpecText), LookText, Error))
	{
		UE_LOG(LogTheater, Warning, TEXT("A battle of your own: TC.customLook failed: %s"), *Error);
	}
	const TSharedPtr<FJsonObject> Look = CustomBattle::Read(LookText);
	if (!Look.IsValid() || !CustomBattle::ObjectOf(Look, TEXT("ticket")).IsValid())
	{
		Opening.Custom.Problem = FText::FromString(CustomBattle::WhyNot(Rules));
		Opening.Custom.bCanFight = false;
		++Opening.Revision;
		return;
	}
	if (Map.IsValid())
	{
		FString RegionName;
		for (const TSharedPtr<FJsonValue>& Value : CustomBattle::ArrayOf(Custom.Offer, TEXT("places")))
		{
			const TSharedPtr<FJsonObject> Place = Value.IsValid() ? Value->AsObject() : nullptr;
			if (CustomBattle::StringOf(Place, TEXT("id")) == Custom.Place)
			{
				RegionName = CustomBattle::StringOf(Place, TEXT("region"));
			}
		}
		const FCampaignMapData& Data = Map->GetData();
		const int32 Region = CustomBattle::RegionNamed(Data, RegionName);
		if (Data.Regions.IsValidIndex(Region))
		{
			const FVector2D At = Data.Regions[Region].Center;
			double Lon = Data.LongitudeAt(At.X);
			while (Lon > 180.0) Lon -= 360.0;
			while (Lon < -180.0) Lon += 360.0;
			TSharedPtr<FJsonObject> Live = CustomBattle::ObjectOf(Look, TEXT("live"));
			if (!Live.IsValid())
			{
				Live = MakeShared<FJsonObject>();
			}
			TArray<TSharedPtr<FJsonValue>> LatLon;
			LatLon.Add(MakeShared<FJsonValueNumber>(FMath::RoundToDouble(Data.LatitudeAt(At.Y) * 100.0) / 100.0));
			LatLon.Add(MakeShared<FJsonValueNumber>(FMath::RoundToDouble(Lon * 100.0) / 100.0));
			Live->SetArrayField(TEXT("latLon"), LatLon);
			Look->SetObjectField(TEXT("live"), Live);
			LookText = CustomBattle::Written(Look.ToSharedRef());
		}
	}
	ALandBattle* Field = Here->SpawnActor<ALandBattle>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!Field)
	{
		return;
	}
	Field->HandBack = [Self](const FString& ResultJson)
	{
		if (ACampaignPlayerController* Me = Self.Get())
		{
			Me->CustomHandBack(TEXT("land"), ResultJson);
		}
	};
	// (held as his own battle is, so every guard on the map behind it holds too: IsAnswering's keys, END THE MONTH)
	Custom.bOpen = true;
	LiveBattle = Field;
	UE_LOG(LogTheater, Display, TEXT("A battle of your own: the land battle opened (%s)"), *SpecText);
	Field->LiveTicketWhenReady(LookText, Custom.Role, true);
}

void ACampaignPlayerController::CustomHandBack(const FString& Domain, const FString& ResultJson)
{
	Custom.bOpen = false;
	LiveBattle.Reset();
	LiveRaid.Reset();
	LiveSea.Reset();
	// How it ended, in a line on the door: the rules' own level ("Decisive victory") from his side.
	FString Line;
	const TSharedPtr<FJsonObject> Result = CustomBattle::Read(ResultJson);
	if (Domain == TEXT("air") || Domain == TEXT("sea"))
	{
		const TSharedPtr<FJsonObject> After = CustomBattle::ObjectOf(Result, TEXT("after"));
		const FString Level = CustomBattle::StringOf(After, TEXT("level"));
		TArray<FString> Lines;
		for (const TSharedPtr<FJsonValue>& Value : CustomBattle::ArrayOf(After, TEXT("lines")))
		{
			FString Text;
			if (Value.IsValid() && Value->TryGetString(Text))
			{
				Lines.Add(Text);
			}
		}
		Line = Level.IsEmpty() ? FString::Join(Lines, TEXT(" ")) : FString::Printf(TEXT("%s. %s"), *Level, *FString::Join(Lines, TEXT(" ")));
	}
	else
	{
		const TSharedPtr<FJsonObject> Over = CustomBattle::ObjectOf(Result, TEXT("over"));
		const FString Winner = CustomBattle::StringOf(Over, TEXT("winner"));
		const FString Level = CustomBattle::LevelFor(CustomBattle::StringOf(Over, TEXT("level")), Custom.Role == TEXT("att"));
		if (!Level.IsEmpty())
		{
			Line = FString::Printf(TEXT("%s."), *Level);
		}
		else if (!Winner.IsEmpty())
		{
			Line = Winner == Custom.Role ? TEXT("You won the field.") : TEXT("The computer won the field.");
		}
	}
	Custom.Last = FText::FromString(Line.IsEmpty() ? TEXT("The battle was closed before its end.") : FString::Printf(TEXT("Your last battle: %s"), *Line));
	UE_LOG(LogTheater, Display, TEXT("A battle of your own: handed back (%s): %s"), *Domain, *Custom.Last.ToString());
	// (back at the door he left from: the opening screen is shown again if anything put it away meanwhile)
	if (!Opening.bVisible)
	{
		RefreshOpening(true);
	}
	Opening.Tab = 4; // (the release 2 assembly: page 4, as 3 is 1.5.1's saved wars)
	RefreshCustom();
}
