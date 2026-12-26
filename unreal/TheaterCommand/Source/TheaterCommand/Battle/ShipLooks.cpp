#include "Battle/ShipLooks.h"

#include "Battle/ConvoyLooksCore.h"
#include "Battle/ShipDecks.h"
#include "Battle/ShipOpenings.h"
#include "Battle/ShipScarCore.h"
#include "Battle/ShipTrueSide.h"
#include "Effects/BattleEffects.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "TheaterCommand.h"

namespace ShipLookParts
{
	// The effects kit's newer calls (the effects artist, 20 November 14:39Z), made only where the kit has them. A call
	// whose arguments differ from these is quietly off (no error says so): Begin logs which the kit has, so the Mac's
	// log proves the hand-over (the pre-check, 20 November 15:19Z).
	template <typename TKit>
	constexpr bool HasSteam = requires(TKit* K, int32 I, const FVector& A, const FVector& W, float C, float S, const FString& Kind) { K->Steam(I, A, W, C, S, Kind); K->SteamStop(I); };
	template <typename TKit>
	constexpr bool HasCookOff = requires(TKit* K, const FVector& A, const FVector& U, float C, int32 P, float O, float J) { K->CookOff(A, U, C, P, O, J); };
	template <typename TKit>
	constexpr bool HasBurnOut = requires(TKit* K, const FVector& A, float C, float S, int32 I) { K->Burn(A, C, S, I); K->BurnOut(I, C); };
	// (the effects kit's 08a18f21, cleared 22 November 11:31Z: a fire on anything afloat burns as a ship's fire, never as
	// a burning tank's, however small, low or still; every fire these looks light is on a ship)
	template <typename TKit>
	constexpr bool HasShipFire = requires(TKit* K, const FVector& A, float C, float S, int32 I) { K->Burn(A, C, S, I, true); };
	template <typename TKit>
	constexpr bool HasGlance = requires(TKit* K, const FVector& A, const FVector& I, const FVector& N, float Mm, const FString& G) { K->Glance(A, I, N, Mm, G); };
	// (78f6edf, 21 November: a fire, a leak and a cook-off ride with a ship under way)
	template <typename TKit>
	constexpr bool HasBurnMove = requires(TKit* K, int32 I, const FVector& A, const FVector& V) { K->BurnMove(I, A, V); };
	template <typename TKit>
	constexpr bool HasSteamMove = requires(TKit* K, int32 I, const FVector& A, const FVector& W, const FVector& V) { K->SteamMove(I, A, W, V); };
	template <typename TKit>
	constexpr bool HasCookOffMove = requires(TKit* K, const FVector& A, const FVector& U, float C, int32 P, float O, float J, float F, int32 I) { K->CookOff(A, U, C, P, O, J, F, I); K->CookOffMove(I, A, U, A); };

	// (25 December 2026: the hole a hit leaves smokes on)
	template <typename TKit>
	constexpr bool HasWound = requires(TKit* K, int32 I, const FVector& A, const FVector& V, const FString& Kind) { K->Wound(I, A, Kind); K->WoundMove(I, A, V); K->WoundOut(I); K->WoundFor(Kind); };

	// (and so do the openings about it, Battle/ShipOpenings: rows of their own, "hull_smoke")
	template <typename TKit>
	constexpr bool HasMouth = requires(TKit* K, int32 I, const FVector& A, const typename TKit::FHullMouth& M) { K->HasHullSmoke(); K->HullSmoke(I, M); K->HullSmokeMove(I, A, A, A); K->HullSmokeOut(I); };

	/** Whether the kit can move what a look lit (0 a fire, 1 a leak, 2 a cook-off, 3 a hole that smokes, 4 an opening that does)
	 * with her as she goes. */
	template <typename TKit>
	constexpr bool Rides(uint8 What)
	{
		return What == 0 ? HasBurnMove<TKit> : What == 1 ? HasSteamMove<TKit> : What == 2 ? HasCookOffMove<TKit> : What == 3 ? HasWound<TKit> : HasMouth<TKit>;
	}

	template <typename TKit>
	static void Move(TKit* Kit, uint8 What, int32 Id, const FVector& At, const FVector& Way, const FVector& Velocity)
	{
		if (!Kit)
		{
			return;
		}
		if (What == 0)
		{
			if constexpr (HasBurnMove<TKit>)
			{
				Kit->BurnMove(Id, At, Velocity);
			}
		}
		else if (What == 1)
		{
			if constexpr (HasSteamMove<TKit>)
			{
				Kit->SteamMove(Id, At, Way, Velocity);
			}
		}
		else if (What == 3)
		{
			if constexpr (HasWound<TKit>)
			{
				Kit->WoundMove(Id, At, Velocity);
			}
		}
		else if (What == 4)
		{
			if constexpr (HasMouth<TKit>)
			{
				Kit->HullSmokeMove(Id, At, Way, Velocity);
			}
		}
		else
		{
			if constexpr (HasCookOffMove<TKit>)
			{
				Kit->CookOffMove(Id, At, Way, Velocity);
			}
		}
	}

	/** Kind: the kit's "vent" (a deck vent, a hole in her side) or "funnel" (the escape pipes on a funnel: a tall plume). */
	template <typename TKit>
	static bool Steam(TKit* Kit, int32 Id, const FVector& At, const FVector& Way, float Across, float Seconds, const FString& Kind)
	{
		if constexpr (HasSteam<TKit>)
		{
			if (Kit)
			{
				Kit->Steam(Id, At, Way, Across, Seconds, Kind);
				return true;
			}
		}
		return false;
	}

	template <typename TKit>
	static void SteamStop(TKit* Kit, int32 Id)
	{
		if constexpr (HasSteam<TKit>)
		{
			if (Kit)
			{
				Kit->SteamStop(Id);
			}
		}
	}

	/** How long the hole a hit of Size left smokes at most, seconds (0: not in this kit's recipe). */
	template <typename TKit>
	static double WoundFor(TKit* Kit, const FString& Size)
	{
		if constexpr (HasWound<TKit>)
		{
			return Kit ? Kit->WoundFor(Size) : 0.0;
		}
		return 0.0;
	}

	/** It begins to, and goes on as long as she carries it. */
	template <typename TKit>
	static void Wound(TKit* Kit, int32 Id, const FVector& At, const FString& Size)
	{
		if constexpr (HasWound<TKit>)
		{
			Kit->Wound(Id, At, Size);
		}
	}

	template <typename TKit>
	static void WoundOut(TKit* Kit, int32 Id)
	{
		if constexpr (HasWound<TKit>)
		{
			if (Kit)
			{
				Kit->WoundOut(Id);
			}
		}
	}

	/** Whether the kit draws smoke out of a ship's openings (its recipe may leave it out). */
	template <typename TKit>
	static bool Mouths(TKit* Kit)
	{
		if constexpr (HasMouth<TKit>)
		{
			return Kit && Kit->HasHullSmoke();
		}
		return false;
	}

	/** One of them begins to: At and Way in the world, One's sizes in metres. bFire: near enough to the burst to burn. */
	template <typename TKit>
	static void Mouth(TKit* Kit, int32 Id, const FVector& At, const FVector& Way, const ShipOpenings::Opening& One, double Seconds, bool bFire)
	{
		if constexpr (HasMouth<TKit>)
		{
			typename TKit::FHullMouth Is;
			Is.At = At;
			Is.Way = Way;
			Is.Wide = static_cast<float>(One.Wide);
			Is.High = static_cast<float>(One.High);
			Is.Share = static_cast<float>(One.Share);
			Is.After = static_cast<float>(One.After);
			Is.Seconds = static_cast<float>(Seconds);
			Is.Over = static_cast<float>(One.Over);
			Is.Out = static_cast<float>(One.Out);
			Is.bFire = bFire;
			Kit->HullSmoke(Id, Is);
		}
	}

	template <typename TKit>
	static void MouthOut(TKit* Kit, int32 Id)
	{
		if constexpr (HasMouth<TKit>)
		{
			if (Kit)
			{
				Kit->HullSmokeOut(Id);
			}
		}
	}

	/** Id: 0 or more for one that can ride with her (where the kit takes one); under 0, none. */
	template <typename TKit>
	static bool CookOff(TKit* Kit, const FVector& At, float Across, int32 Pops, float Over, float Jet, int32 Id = -1)
	{
		if constexpr (HasCookOffMove<TKit>)
		{
			if (Kit)
			{
				Kit->CookOff(At, FVector::UpVector, Across, Pops, Over, Jet, -1.0f, Id);
				return true;
			}
		}
		else if constexpr (HasCookOff<TKit>)
		{
			if (Kit)
			{
				Kit->CookOff(At, FVector::UpVector, Across, Pops, Over, Jet);
				return true;
			}
		}
		return false;
	}

	/** A fire with an id, so that it can be beaten out on cue; false where the kit has none (a plain Burn then). */
	template <typename TKit>
	static bool BurnWithId(TKit* Kit, const FVector& At, float Across, float Seconds, int32 Id)
	{
		if constexpr (HasBurnOut<TKit>)
		{
			if (Kit)
			{
				Kit->Burn(At, Across, Seconds, Id, true); // (true: a ship's deck fire, never a burning tank's look: the kit's 08a18f21)
				return true;
			}
		}
		return false;
	}

	template <typename TKit>
	static void BurnOut(TKit* Kit, int32 Id, float Over, const TCHAR* How = TEXT("water"))
	{
		if constexpr (HasBurnOut<TKit>)
		{
			if (Kit)
			{
				Kit->BurnOut(Id, Over, How);
			}
		}
	}

	/** Calibre: the table's glance dial ("gun203": a cruiser's 203 mm shell), as the kit's number in millimetres. */
	template <typename TKit>
	static bool Glance(TKit* Kit, const FVector& At, const FVector& Incoming, const FVector& Normal, const FString& Calibre)
	{
		if constexpr (HasGlance<TKit>)
		{
			const float Mm = FCString::Atof(*Calibre.RightChop(3));
			if (Kit && Calibre.StartsWith(TEXT("gun")) && Mm > 0.0f)
			{
				Kit->Glance(At, Incoming, Normal, Mm, FString(TEXT("water")));
				return true;
			}
		}
		return false;
	}

	/** The table's family for the air battle's class ("ag", the old battleship Utah, is a battleship). */
	static std::string FamilyOf(const FString& Class)
	{
		return Class == TEXT("ag") ? std::string("bb") : std::string(TCHAR_TO_UTF8(*Class));
	}

	/** The table's weapon for the air battle's strike: a dive bomber's bomb, a level bomber's heavy one, a torpedo; and
	 * the fleet action's shells, by the table's own names ("shell_heavy", "shell_medium", "shell_light"). */
	static std::string WeaponOf(const FString& Strike)
	{
		if (Strike == TEXT("shell_heavy") || Strike == TEXT("shell_medium") || Strike == TEXT("shell_light"))
		{
			return std::string(TCHAR_TO_UTF8(*Strike));
		}
		return Strike == TEXT("torpedo") ? std::string("torpedo") : Strike == TEXT("dive") ? std::string("bomb") : Strike == TEXT("level") ? std::string("bomb_heavy") : std::string("bomb");
	}

	/** The table's family for a hit's look (ConvoyLook::HitLookFamily, which Tools/convoy_looks checks): a merchant ("mv",
	 * the convoy battle's) struck by a shell, a boat's deck gun's, takes the table's transports' and merchants' ("ap": a
	 * gun hit's fire, splinters and smoke), which has no "mv"; her torpedo and bomb hits, and any other ship's hit, FamilyOf's,
	 * as before. Her end keeps FamilyOf's: a merchant's way down is the sea show's own (broken, shelled, settling), not
	 * the table's. */
	static std::string HitFamilyOf(const FString& Class, const FString& Strike)
	{
		return ConvoyLook::HitLookFamily(FamilyOf(Class), WeaponOf(Strike));
	}

	/** How far along her a place lies, as a share of her length from amidships (minus toward the bow, her model's -X). */
	static double AlongOf(const FString& At, uint32 Mix)
	{
		if (At == TEXT("bow")) return -0.44;
		if (At == TEXT("fore")) return -0.27;
		if (At == TEXT("turret_fore")) return -0.31;
		if (At == TEXT("bridge")) return -0.12;
		if (At == TEXT("funnel")) return 0.04;
		if (At == TEXT("aft")) return 0.27;
		if (At == TEXT("turret_aft")) return 0.31;
		if (At == TEXT("stern")) return 0.44;
		if (At == TEXT("deck") || At == TEXT("hangar"))
		{
			// (anywhere along her deck, fixed by the step: never the same spot twice running)
			return -0.4 + 0.8 * static_cast<double>(Mix % 1000u) / 999.0;
		}
		return 0.0; // mid, waterline
	}

	/** How high above her waterline a place lies (metres). */
	static double HeightOf(const FString& At, double High)
	{
		const double Deck = FMath::Min(High * 0.3, 9.0);
		if (At == TEXT("bridge")) return FMath::Min(High * 0.5, 16.0);
		if (At == TEXT("funnel")) return FMath::Min(High * 0.55, 18.0);
		if (At == TEXT("turret_fore") || At == TEXT("turret_aft")) return Deck + 1.5;
		if (At == TEXT("waterline")) return 0.5;
		return Deck;
	}

	/** Her place X metres along her for what a look has there, in her own frame: on her real plating (Battle/ShipDecks, from
	 * the model she is drawn with), and only where that is not known at the height it was put before, Up. */
	static FVector Placed(const FShipLie& Lie, ShipDecks::Look What, double X, double Across, double Hand, const FVector& Before)
	{
		ShipDecks::Place Found;
		if (Lie.Decks && ShipDecks::For(*Lie.Decks, What, X, Across, 0.04 * Lie.Long, Hand, Found))
		{
			return FVector(Found.X, Found.Y, Found.Z);
		}
		return Before;
	}

	/** Her hull's turn as she is drawn, for a place X metres along her: a ship broken in two has two. */
	static FQuat TurnOf(const FShipLie& Lie, double X)
	{
		const bool bFore = Lie.bBroken && X < Lie.CutAt;
		return FRotator(bFore ? Lie.ForePitch : Lie.Pitch, Lie.Yaw, bFore ? Lie.ForeRoll : Lie.Roll).Quaternion();
	}

	/** And how far that part of her has moved from where the whole ship lies, scene units (none but where a magazine tore her). */
	static FVector OffOf(const FShipLie& Lie, double X)
	{
		return !Lie.bBroken ? FVector::ZeroVector : X < Lie.CutAt ? Lie.ForeOff : Lie.RestOff;
	}
}

bool FShipLooks::Begin(uint64 Seed)
{
	End();
	const FString Path = FPaths::ProjectContentDir() / TEXT("Data/Battle/fates.json");
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *Path))
	{
		UE_LOG(LogTheater, Warning, TEXT("Ship looks: no %s; hits keep their plain look."), *Path);
		return false;
	}
	TUniquePtr<Fates::Table> Loaded = MakeUnique<Fates::Table>();
	std::string Why;
	if (!Loaded->Load(std::string(TCHAR_TO_UTF8(*Text)), Why))
	{
		UE_LOG(LogTheater, Warning, TEXT("Ship looks: %s does not read (%s); hits keep their plain look."), *Path, UTF8_TO_TCHAR(Why.c_str()));
		return false;
	}
	Table = MoveTemp(Loaded);
	Picker = MakeUnique<Fates::Director>(*Table, Seed);
	// (a ship out of the fight draws from a picker of its own, never the hits' and ends': each draw moves a picker's count and
	// memory on, so one shared would change every look drawn after it, on every ship, under -TheaterSeaLimpLooks=1)
	OutPicker = MakeUnique<Fates::Director>(*Table, Seed ^ 0x6A09E667F3BCC909ull);
	UE_LOG(LogTheater, Log, TEXT("Ship looks: %d looks read."), static_cast<int32>(Table->Ways().size()));
	auto Has = [](bool bHas) { return bHas ? TEXT("yes") : TEXT("no"); };
	UE_LOG(LogTheater, Log, TEXT("Ship looks: the effects kit has steam %s, cook-off %s, a fire beaten out %s, a ship's own fire %s, a glancing shot %s; riding a ship under way: fires %s, steam %s, cook-offs %s."),
		Has(ShipLookParts::HasSteam<FBattleEffects>), Has(ShipLookParts::HasCookOff<FBattleEffects>), Has(ShipLookParts::HasBurnOut<FBattleEffects>), Has(ShipLookParts::HasShipFire<FBattleEffects>),
		Has(ShipLookParts::HasGlance<FBattleEffects>), Has(ShipLookParts::HasBurnMove<FBattleEffects>), Has(ShipLookParts::HasSteamMove<FBattleEffects>), Has(ShipLookParts::HasCookOffMove<FBattleEffects>));
	return true;
}

void FShipLooks::End()
{
	Picker.Reset();
	OutPicker.Reset();
	Table.Reset();
	Due.Reset();
	Hulls.Reset();
	Sides.Reset();
	StruckShares.Reset();
	Fires.Reset();
	Ends.Reset();
	ReelAt.Reset();
	Burns.Reset();
	Leaks.Reset();
	LeakStops.Reset();
	CookStops.Reset();
	Riders.Reset();
	Kit = nullptr;
	NextBurn = 0;
	NextCook = 0;
	NextHole = 0;
}

void FShipLooks::Hit(int32 Id, const FString& Class, const FString& Strike, bool bHarbour, double Hurt, double Now, const FString& ColumnRow, double Side)
{
	if (!Picker.IsValid())
	{
		return;
	}
	Fates::Blow Blow;
	Blow.Domain = "sea";
	Blow.Family = ShipLookParts::HitFamilyOf(Class, Strike);
	Blow.Weapon = ShipLookParts::WeaponOf(Strike);
	Blow.Result = "worn";
	Blow.Hurt = FMath::Clamp(Hurt, 0.0, 1.0);
	// (a crew's nerve is not in the air battle's view of a ship: a steady crew, a fire beaten more often than not)
	Blow.Nerve = 0.65;
	Blow.bHarbour = bHarbour;
	Blow.Unit = Id;
	Fates::Fate Look = Picker->Choose(Blow);
	if (Look.Key.empty())
	{
		return;
	}
	if (!ColumnRow.IsEmpty())
	{
		// (the scene's own row for the column the look throws beside her: the fleet action's naval rows, a torpedo's
		// sea_torpedo at Pearl Harbor and Midway too)
		const std::string Row(TCHAR_TO_UTF8(*ColumnRow));
		for (Fates::Beat& Step : Look.Beats)
		{
			if (Step.Do == "column")
			{
				Step.Kind = Row;
			}
		}
	}
	// (the side she was struck on, where the scene gives it: her look turned to it after its draw, so nothing drawn changes)
	ShipTrueSide::Apply(Look, Side);
	if (Ends.Contains(Id))
	{
		// A hit that lands after her end (each strike's own wait: a dive bomber's 16 s after a torpedo has ended her):
		// its burst only, on a ship burning, settled at her berth or going down; her end keeps her pose and her fires.
		Queue(Id, Look, Now, true, Blow.Weapon);
		UE_LOG(LogTheater, Log, TEXT("Ship looks: ship %d, %s after her end, %s (its burst only)."), Id, *Strike, UTF8_TO_TCHAR(Look.Key.c_str()));
		return;
	}
	Hulls.FindOrAdd(Id).Take(Look, Now);
	if (Side != 0.0)
	{
		// (struck on a known side, whether or not her look names one (splinters, a turret hit, a fire fought name none): her
		// side is the side she was struck on, the side her end rolls to; a look that names one is turned to it already)
		Sides.Add(Id, Side < 0.0 ? -1.0 : 1.0);
	}
	else if (Look.Dials.count("side"))
	{
		Sides.Add(Id, Look.Dial("side", 1.0) < 0.0 ? -1.0 : 1.0);
	}
	Queue(Id, Look, Now, false, Blow.Weapon);
	UE_LOG(LogTheater, Log, TEXT("Ship looks: ship %d, %s, %s."), Id, *Strike, UTF8_TO_TCHAR(Look.Key.c_str()));
}

void FShipLooks::Out(int32 Id, const FString& Class, const FString& Strike, bool bHarbour, double Hurt, double Now, double Side)
{
	if (!OutPicker.IsValid() || Ends.Contains(Id))
	{
		return;
	}
	// The table's looks for a ship out of the fight (on "out"), which no hit's blow ("worn") nor her end's ("lost") can draw:
	// burning as she turns away and listing, her bow stove in and down by the head, or wreathed in steam. A merchant's are the
	// transports' (the table has no "mv"), as her shell hits' are.
	const std::string Family = ShipLookParts::FamilyOf(Class);
	Fates::Blow Blow;
	Blow.Domain = "sea";
	Blow.Family = Family == "mv" ? std::string("ap") : Family;
	Blow.Weapon = ShipLookParts::WeaponOf(Strike);
	Blow.Result = "out";
	Blow.Hurt = FMath::Clamp(Hurt, 0.0, 1.0);
	Blow.Nerve = 0.65;
	Blow.bHarbour = bHarbour;
	Blow.Unit = Id;
	// (its own picker, so the hits' and ends' draws stay as they are; that picker has not her side, so she is turned to the
	// side her looks have her on already, as the caller gives it)
	Fates::Fate Look = OutPicker->Choose(Blow);
	if (Look.Key.empty())
	{
		return;
	}
	ShipTrueSide::Apply(Look, Side);
	Hulls.FindOrAdd(Id).Take(Look, Now);
	if (Look.Dials.count("side"))
	{
		Sides.Add(Id, Look.Dial("side", 1.0) < 0.0 ? -1.0 : 1.0);
	}
	Queue(Id, Look, Now);
	UE_LOG(LogTheater, Log, TEXT("Ship looks: ship %d, out of the fight, %s."), Id, UTF8_TO_TCHAR(Look.Key.c_str()));
}

const Fates::Fate* FShipLooks::Sink(int32 Id, const FString& Class, const FString& How, bool bHarbour, double Now)
{
	if (!Picker.IsValid())
	{
		return nullptr;
	}
	Fates::Blow Blow;
	Blow.Domain = "sea";
	Blow.Family = ShipLookParts::FamilyOf(Class);
	Blow.Weapon = "bomb";
	Blow.Result = "lost";
	Blow.How = TCHAR_TO_UTF8(*How);
	Blow.Hurt = 1.0;
	Blow.Nerve = 0.65;
	Blow.bHarbour = bHarbour;
	Blow.Unit = Id;
	// (at sea she goes under, unless her end is to burn: then her fires burn on with the end's own; given way before
	// the pick, so that her earlier looks stop even if the table has no end look for her)
	GiveWay(Id, !bHarbour && How != TEXT("burn"), Now);
	const Fates::Fate Look = Picker->Choose(Blow);
	if (Look.Key.empty())
	{
		return nullptr;
	}
	Queue(Id, Look, Now);
	UE_LOG(LogTheater, Log, TEXT("Ship looks: ship %d, %s, %s."), Id, *How, UTF8_TO_TCHAR(Look.Key.c_str()));
	return &Ends.Add(Id, Look);
}

void FShipLooks::PutOut(int32 Id, double Now)
{
	// (each frame she is down: the fires' burnouts put in the first time kept for the kit to play, so a frame that comes
	// before the stage's next Advance, as a picture run skips, does not take them back and leave her fires lit)
	GiveWay(Id, true, Now, true);
}

void FShipLooks::GiveWay(int32 Id, bool bUnder, double Now, bool bKeepOuts)
{
	// Her end overtakes her earlier looks (the pre-check, 20 November 15:19Z: 13 of the 14 recorded hits come with her
	// end, 12 in the same instant). The burst of the hit itself still shows; what that look had still to come (a fire
	// her crew would beat, steam, a cook-off) gives way to her end. In harbour a fire already burning burns on, her
	// upperworks above the water, as it does on a ship whose end is to burn; a ship going under at sea takes her fires
	// down with her (where the kit can put them out: Burn with an id).
	for (int32 K = Due.Num() - 1; K >= 0; --K)
	{
		const FDue& Step = Due[K];
		if (Step.Ship != Id)
		{
			continue;
		}
		const bool bKept = (IsBurst(Step.Step) && Step.At <= Now + 2.0) || ((!bUnder || bKeepOuts) && Step.Step.Do == "burnout");
		if (!bKept)
		{
			Due.RemoveAt(K, 1, EAllowShrinking::No);
		}
	}
	if (bUnder)
	{
		if (const TArray<int32>* Lit = Burns.Find(Id))
		{
			for (const int32 Burn : *Lit)
			{
				Fates::Beat Out;
				Out.Do = "burnout";
				Out.N = Burn;
				Out.A = 20.0;
				FDue& Later = Due.AddDefaulted_GetRef();
				Later.At = Now;
				Later.Ship = Id;
				Later.Step = Out;
			}
			if (TArray<double>* Until = Fires.Find(Id))
			{
				for (double& Stops : *Until)
				{
					Stops = FMath::Min(Stops, Now + 20.0);
				}
			}
		}
		Burns.Remove(Id);
		StopLeaks(Id);
	}
}

void FShipLooks::StopLeaks(int32 Id)
{
	// (her steam stops now, where the kit has steam; what is in the air thins on its own)
	if (const TArray<int32>* Open = Leaks.Find(Id))
	{
		for (const int32 Leak : *Open)
		{
			ShipLookParts::SteamStop(Kit, Leak);
		}
	}
	Leaks.Remove(Id);
	Riders.RemoveAll([Id](const FRider& R) { return R.Ship == Id && R.What == 1; });
}

bool FShipLooks::IsBurst(const Fates::Beat& Step)
{
	return Step.Do == "blast" || Step.Do == "column" || Step.Do == "spark" || Step.Do == "glance";
}

void FShipLooks::Queue(int32 Id, const Fates::Fate& Look, double Now, bool bBurstsOnly, const std::string& Weapon)
{
	uint32 Mix = static_cast<uint32>(Fates::NameKey(Look.Key) ^ static_cast<uint64>(Id) * 2654435761ull ^ static_cast<uint64>(Due.Num() + 1) * 40503ull);
	bool bPlaced = false; // (StruckAt: the first of its steps that is seen where the blow landed)
	const Fates::Beat* Burst = nullptr; // (the last of its bursts so far, and its draw)
	uint32 BurstMix = 0;
	for (const Fates::Beat& Step : Look.Beats)
	{
		if (Step.Do == "list" || Step.Do == "right" || Step.Do == "trim" || Step.Do == "settle")
		{
			continue; // (the pose: Hulls, taken at the hit)
		}
		if (bBurstsOnly && (!IsBurst(Step) || Step.T > 2.0))
		{
			continue;
		}
		FDue& D = Due.AddDefaulted_GetRef();
		D.At = Now + Step.T;
		D.Ship = Id;
		D.Step = Step;
		Mix = Mix * 1664525u + 1013904223u;
		D.Mix = Mix >> 8;
		// (what a burst set alight burns where it burst: "deck" is anywhere along her, drawn anew for each step, so the fire of a hit
		// stood up to eighty metres from it, and her crew, who had seen the burst, played their hoses on bare planks)
		if (Burst && Step.Do != "blast" && Step.Do != "column" && Step.At == Burst->At && Step.T <= Burst->T + 2.0)
		{
			D.Mix = BurstMix;
		}
		else if (Step.Do == "blast")
		{
			Burst = &Step;
			BurstMix = D.Mix;
		}
		D.bShell = Weapon.rfind("shell_", 0) == 0;
		D.bTorpedo = Weapon == "torpedo";
		D.bHolds = Look.Key == "ship.armour_holds";
		if (!bPlaced && Step.T <= 1.0 && (Step.Do == "blast" || Step.Do == "column" || Step.Do == "fire"))
		{
			bPlaced = true;
			StruckShares.Add(Id, ShipLookParts::AlongOf(FString(UTF8_TO_TCHAR(Step.At.c_str())), D.Mix));
		}
	}
}

FShipLooks::FTorn FShipLooks::TornOf(const FDue& Item, const FShipLie& Lie, const FVector& Mine, double Side)
{
	FTorn Torn;
	Torn.Hand = Side > 0.0 ? 1.0 : -1.0;
	Torn.bTorpedo = Item.bTorpedo;
	if (!Lie.Decks || Item.bHolds || !(Item.bShell || Item.bTorpedo))
	{
		return Torn;
	}
	// A shell came in over the water: through her side somewhere under where it burst. (a torpedo struck under the sea)
	const double Share = static_cast<double>((Item.Mix >> 5) % 1000u) / 999.0;
	const double X = Item.bTorpedo ? Mine.X : Mine.X + (static_cast<double>((Item.Mix >> 7) % 1000u) / 999.0 - 0.5) * 0.12 * Lie.Long;
	ShipDecks::Place Found;
	if (ShipDecks::Plating(*Lie.Decks, X, Item.bTorpedo ? 0.5 : ShipScarCore::EntryHigh(FMath::Min(Mine.Z, 0.12 * Lie.Long), Share), Side, Found))
	{
		Torn.bHas = true;
		Torn.Mine = FVector(Found.X, Found.Y - ShipScarCore::SideIn * Torn.Hand, Item.bTorpedo ? -ShipScarCore::TorpedoDeep : Found.Z);
	}
	return Torn;
}

void FShipLooks::Mark(const FDue& Item, const FShipLie& Lie, const FVector& Mine, const FVector& Before, double Side)
{
	// (her real decks and sides alone: without them there is no plating to put a hole in)
	if (!bMarks || !Lie.Decks)
	{
		return;
	}
	const FString Do = UTF8_TO_TCHAR(Item.Step.Do.c_str());
	FMark Left;
	Left.Ship = Item.Ship;
	Left.Row = Item.Step.Kind.empty() ? FString(TEXT("bomb250")) : FString(UTF8_TO_TCHAR(Item.Step.Kind.c_str())); // (as Play bursts it)
	Left.bHolds = Item.bHolds;
	Left.Chance = static_cast<double>((Item.Mix >> 3) % 1000u) / 999.0;
	Left.Mine = Mine;
	if (Do == TEXT("blast") || Do == TEXT("spark"))
	{
		Left.Row = Do == TEXT("spark") ? FString(TEXT("light")) : Left.Row;
		Marks.Add(Left);
		const FTorn Torn = TornOf(Item, Lie, Mine, Side);
		if (Do == TEXT("blast") && Torn.bHas)
		{
			Left.What = Torn.bTorpedo ? FMark::EWhat::Torpedo : FMark::EWhat::Side;
			Left.Mine = Torn.Mine;
			Marks.Add(Left);
		}
	}
	else if (Do == TEXT("fire"))
	{
		Left.What = FMark::EWhat::Fire;
		Left.Across = FMath::Clamp(Item.Step.A, 0.05, 0.6) * Lie.Beam;
		Marks.Add(Left);
	}
	else if (Do == TEXT("column") && Item.bTorpedo)
	{
		if (const FTorn Torn = TornOf(Item, Lie, Before, Side); Torn.bHas)
		{
			Left.What = FMark::EWhat::Torpedo;
			Left.Mine = Torn.Mine;
			Marks.Add(Left);
		}
	}
}

void FShipLooks::Advance(double Now, FBattleEffects* Effects, TFunctionRef<bool(int32, FShipLie&)> LieOf)
{
	Kit = Effects;
	if (ShipLookParts::Mouths(Effects))
	{
		Openings();
	}
	int32 Glances = 0; // (a salvo's glances are spread over frames: each is a burst of work for the kit)
	for (int32 K = 0; K < Due.Num();)
	{
		if (Due[K].At > Now || (Due[K].Step.Do == "glance" && Glances >= MostGlancesFrame))
		{
			++K;
			continue;
		}
		Glances += Due[K].Step.Do == "glance" ? 1 : 0;
		const FDue Step = Due[K];
		Due.RemoveAt(K, 1, EAllowShrinking::No);
		FShipLie Lie;
		if (LieOf(Step.Ship, Lie))
		{
			Play(Step, Lie, Effects, Now);
		}
	}
	// What her looks lit rides with her while she is under way (the kit's BurnMove, SteamMove and CookOffMove; the sea
	// scene, 21 November 13:34Z): each frame its place in her own frame is put back into the world where she lies now,
	// its velocity its way from its last place; once more with none when she stops. A ship lying still is never moved.
	for (int32 K = Riders.Num() - 1; K >= 0; --K)
	{
		FRider& Rider = Riders[K];
		FShipLie Lie;
		if (Rider.Until <= Now || !LieOf(Rider.Ship, Lie))
		{
			// (left where it was last, still: the kit would go on leaning its smoke at her last speed)
			if (Rider.bMoving)
			{
				ShipLookParts::Move(Effects, Rider.What, Rider.Id, Rider.Last, Rider.LastWay, FVector::ZeroVector);
			}
			Riders.RemoveAtSwap(K, 1, EAllowShrinking::No);
			continue;
		}
		const double Since = Now - Rider.LastAt;
		if (Since <= 0.0)
		{
			continue;
		}
		FVector At = InWorld(Lie, Rider.Mine);
		const FVector Way = WayInWorld(Lie, Rider.Way);
		const double Over = Lie.Decks ? OverSea(Lie, Rider.Mine) : 1.0;
		if (Over < 0.1)
		{
			// (the sea has reached it. In harbour, where she sits on the bottom upright, her oil burns on over the place, on the
			// water; anywhere else, and under a hull that has rolled over, it is out, and does not hang where her deck was)
			if (Lie.bAtSea || FMath::Abs(Lie.Roll) > 60.0 || Rider.What != 0)
			{
				Drown(Rider, Effects);
				Riders.RemoveAtSwap(K, 1, EAllowShrinking::No);
				continue;
			}
			At += Lie.World.TransformVector(FVector(0.0, 0.0, (0.1 - Over) * Lie.UnitsPerMetre));
		}
		const FVector Velocity = (At - Rider.Last) / Since;
		const bool bMoves = Velocity.SizeSquared() > FMath::Square(0.05 * Lie.UnitsPerMetre);
		if (bMoves || Rider.bMoving || Rider.What >= 3) // (a hole smokes only while the kit is told where it is, on a ship lying still too)
		{
			ShipLookParts::Move(Effects, Rider.What, Rider.Id, At, Way, bMoves ? Velocity : FVector::ZeroVector);
		}
		Rider.bMoving = bMoves;
		Rider.Last = At;
		Rider.LastWay = Way;
		Rider.LastAt = Now;
	}
}

FVector FShipLooks::InWorld(const FShipLie& Lie, const FVector& Mine)
{
	return Lie.World.TransformPosition(Lie.Base + ShipLookParts::OffOf(Lie, Mine.X) + ShipLookParts::TurnOf(Lie, Mine.X).RotateVector(Mine) * Lie.UnitsPerMetre);
}

double FShipLooks::OverSea(const FShipLie& Lie, const FVector& Mine)
{
	return (Lie.Base.Z + ShipLookParts::OffOf(Lie, Mine.X).Z - Lie.SeaZ) / FMath::Max(Lie.UnitsPerMetre, 0.001) + ShipLookParts::TurnOf(Lie, Mine.X).RotateVector(Mine).Z;
}

FVector FShipLooks::WayInWorld(const FShipLie& Lie, const FVector& Mine)
{
	return Lie.World.TransformVectorNoScale(ShipLookParts::TurnOf(Lie, 0.0).RotateVector(Mine)).GetSafeNormal();
}

FVector FShipLooks::FireSeat(const FShipLie& Lie, double Share, double Across)
{
	const double X = Share * Lie.Long;
	return ShipLookParts::Placed(Lie, ShipDecks::Look::Fire, X, Across, 1.0, FVector(X, 0.0, ShipLookParts::HeightOf(TEXT("deck"), Lie.High)));
}

void FShipLooks::Light(int32 Id, const FShipLie& Lie, double Share, double Across, double Seconds, double Now, FBattleEffects* Effects, bool bCounts)
{
	const FVector Mine = FireSeat(Lie, Share, Across);
	if (!Effects || (Lie.Decks && Lie.bAtSea && OverSea(Lie, Mine) < 0.1))
	{
		return;
	}
	const int32 Burn = 239000 + (NextBurn++ % 4000);
	if (ShipLookParts::BurnWithId(Effects, InWorld(Lie, Mine), static_cast<float>(Across), static_cast<float>(Seconds), Burn))
	{
		Burns.FindOrAdd(Id).Add(Burn);
		Ride(Id, 0, Burn, Lie, Mine, FVector::UpVector, Now, Now + Seconds + FireSmokeSeconds, bCounts ? Now + Seconds : 0.0, Across);
	}
	else
	{
		Effects->Burn(InWorld(Lie, Mine), static_cast<float>(Across), static_cast<float>(Seconds), -1, true);
	}
	if (bCounts)
	{
		AddFire(Id, Now + Seconds);
	}
}

void FShipLooks::Drown(const FRider& Rider, FBattleEffects* Effects)
{
	if (Rider.bMoving)
	{
		ShipLookParts::Move(Effects, Rider.What, Rider.Id, Rider.Last, Rider.LastWay, FVector::ZeroVector);
	}
	if (Rider.What == 0)
	{
		// (a burst of steam as the water comes over it: the kit's. "sea": put out as by her crew, its embers glowed on for a
		// quarter of a minute, a red patch afloat where her deck had been)
		ShipLookParts::BurnOut(Effects, Rider.Id, 1.5f, TEXT("sea"));
		if (TArray<double>* Until = Fires.Find(Rider.Ship))
		{
			Until->RemoveSingle(Rider.Stops);
		}
		if (TArray<int32>* Lit = Burns.Find(Rider.Ship))
		{
			Lit->RemoveSingle(Rider.Id);
		}
	}
	else if (Rider.What == 1)
	{
		ShipLookParts::SteamStop(Effects, Rider.Id);
	}
	else if (Rider.What == 3)
	{
		ShipLookParts::WoundOut(Effects, Rider.Id);
	}
	else if (Rider.What == 4)
	{
		ShipLookParts::MouthOut(Effects, Rider.Id);
	}
}

const ShipOpenings::Table& FShipLooks::Openings()
{
	static const ShipOpenings::Table All = []
	{
		ShipOpenings::Table Read;
		FString Text;
		std::string Error = "no such file";
		if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/Battle/ship-openings.json"))) && Read.Read(std::string(TCHAR_TO_UTF8(*Text)), Error))
		{
			UE_LOG(LogTheater, Log, TEXT("Ship looks: smoke comes out of ships' openings."));
		}
		else
		{
			UE_LOG(LogTheater, Warning, TEXT("Ship looks: Content/Data/Battle/ship-openings.json not read (%s): only the holes smoke."), UTF8_TO_TCHAR(Error.c_str()));
		}
		return Read;
	}();
	return All;
}

void FShipLooks::Room(uint8 What, int32 Id, int32 Most, FBattleEffects* Effects)
{
	int32 Oldest = INDEX_NONE, Smoking = 0;
	for (int32 K = 0; K < Riders.Num(); ++K)
	{
		if (Riders[K].What == What && (Id == INDEX_NONE || Riders[K].Ship == Id))
		{
			++Smoking;
			Oldest = Oldest == INDEX_NONE || Riders[K].Until < Riders[Oldest].Until ? K : Oldest;
		}
	}
	if (Smoking >= Most)
	{
		Drown(Riders[Oldest], Effects);
		Riders.RemoveAt(Oldest, 1, EAllowShrinking::No);
	}
}

void FShipLooks::Smoke(int32 Id, const FShipLie& Lie, const FVector& Mine, const FString& Size, uint32 Mix, const FTorn& Torn, double Now, FBattleEffects* Effects)
{
	const double For = ShipLookParts::WoundFor(Effects, Size);
	if (!(For > 0.0))
	{
		return;
	}
	const bool bColumn = Size == TEXT("torpedo"), bMouths = Lie.Model && ShipLookParts::Mouths(Effects) && !Openings().Empty();
	// (a torpedo's hole is in her side at the water's edge: where the kit can draw that, it smokes out along her plating, below)
	if (!(bColumn && bMouths && Torn.bHas))
	{
		// (the newest holes smoke: one more than she or the scene has room for puts out the oldest, whose smoke drifts off as it was)
		const int32 Hole = 320000 + (NextHole++ % 1000);
		ShipLookParts::Wound(Effects, Hole, InWorld(Lie, Mine), Size);
		Room(3, Id, MostHoles, Effects);
		Room(3, INDEX_NONE, MostHolesAll, Effects);
		Ride(Id, 3, Hole, Lie, Mine, FVector::UpVector, Now, Now + For);
	}
	if (!bMouths)
	{
		return;
	}
	ShipOpenings::Blow By;
	const FVector& At = bColumn && Torn.bHas ? Torn.Mine : Mine;
	By.X = At.X;
	By.Y = At.Y;
	By.Z = At.Z;
	By.Row = TCHAR_TO_UTF8(*Size);
	By.Seed = Mix;
	std::vector<ShipOpenings::Opening> Smokes = Openings().Struck(std::string(TCHAR_TO_UTF8(**Lie.Model)), By);
	std::erase_if(Smokes, [](const ShipOpenings::Opening& One) { return One.What == ShipOpenings::Kind::Hole; }); // (that is the kit's Wound)
	if (Torn.bHas)
	{
		// (the torn hole in her side, a torpedo's by what of it stands over the sea)
		const double Chance = static_cast<double>((Mix >> 3) % 1000u) / 999.0;
		const double Radius = Torn.bTorpedo ? ShipScarCore::TorpedoOf(Chance).Hole : ShipScarCore::EntryOf(ShipScarCore::BurstOf(TCHAR_TO_UTF8(*Size), false, Chance)).Hole;
		if (Radius > 0.3)
		{
			ShipOpenings::Opening One;
			One.X = Torn.Mine.X;
			One.Y = Torn.Mine.Y;
			One.Z = Torn.bTorpedo ? 0.5 * (Radius - ShipScarCore::TorpedoDeep) : Torn.Mine.Z;
			One.WayY = Torn.Hand;
			One.WayZ = 0.0;
			One.Wide = 1.6 * Radius;
			One.High = Torn.bTorpedo ? FMath::Max(0.6, Radius - ShipScarCore::TorpedoDeep) : 1.6 * Radius;
			One.Over = FMath::Max(0.0, Mine.Z - One.Z);
			One.After = Torn.bTorpedo ? 1.2 : 0.2; // (a torpedo's once its water has fallen away)
			Smokes.insert(Smokes.begin(), One);
		}
	}
	for (const ShipOpenings::Opening& One : Smokes)
	{
		const FVector Place(One.X, One.Y, One.Z), Way(One.WayX, One.WayY, One.WayZ);
		// (the thinner it comes, the sooner it is over)
		const double Seconds = For * (0.55 + 0.45 * One.Share);
		const int32 Its = 330000 + (NextMouth++ % 1000);
		ShipLookParts::Mouth(Effects, Its, InWorld(Lie, Place), WayInWorld(Lie, Way), One, Seconds, FVector::Dist(Place, At) < 8.0);
		Room(4, Id, MostMouths, Effects);
		Room(4, INDEX_NONE, MostMouthsAll, Effects);
		Ride(Id, 4, Its, Lie, Place, Way, Now, Now + One.After + Seconds);
	}
}

void FShipLooks::TurretOut(int32 Id, const FShipLie& Lie, const FVector& Mine, const FVector& Way, const FString& Kind, double Across, double Seconds, double Now, FBattleEffects* Effects)
{
	if (!Effects)
	{
		return;
	}
	const FVector Place = InWorld(Lie, Mine);
	if (!Kind.IsEmpty())
	{
		Effects->ShellOfSize(Place, Kind, TEXT("town"), true, FVector::ZeroVector, Lie.Goes);
		Bits(Lie, Effects, Place, Kind, FVector::ZeroVector);
	}
	if (!(Seconds > 0.0) || !ShipLookParts::Mouths(Effects))
	{
		return;
	}
	// (out of the roof and a little forward, as it comes past the guns' own ports: a turret's one way out)
	ShipOpenings::Opening One;
	One.Wide = 1.3 * Across;
	One.High = Across;
	One.After = Kind.IsEmpty() ? 0.0 : 0.25;
	const FVector Out = (FVector(Way.X, Way.Y, 0.0).GetSafeNormal() * 0.35 + FVector::UpVector).GetSafeNormal();
	const int32 Its = 330000 + (NextMouth++ % 1000);
	// (Mine is as high as the highest thing on that roof, a periscope or a rangefinder's hood: the hole is a little lower)
	const FVector Hole = Mine - FVector(0.0, 0.0, 0.35 * Across);
	ShipLookParts::Mouth(Effects, Its, InWorld(Lie, Hole), WayInWorld(Lie, Out), One, Seconds, true);
	Room(4, Id, MostMouths, Effects);
	Room(4, INDEX_NONE, MostMouthsAll, Effects);
	Ride(Id, 4, Its, Lie, Hole, Out, Now, Now + One.After + Seconds);
}

void FShipLooks::Ride(int32 Ship, uint8 What, int32 Id, const FShipLie& Lie, const FVector& Mine, const FVector& Way, double Now, double Until, double Stops, double Across)
{
	if (!ShipLookParts::Rides<FBattleEffects>(What))
	{
		return;
	}
	Riders.RemoveAll([What, Id](const FRider& R) { return R.What == What && R.Id == Id; });
	FRider& Rider = Riders.AddDefaulted_GetRef();
	Rider.Ship = Ship;
	Rider.What = What;
	Rider.Id = Id;
	Rider.Mine = Mine;
	Rider.Way = Way;
	Rider.Until = Until;
	Rider.Stops = Stops;
	Rider.Across = Across;
	Rider.Last = InWorld(Lie, Mine);
	Rider.LastWay = WayInWorld(Lie, Way);
	Rider.LastAt = Now;
}

void FShipLooks::Bits(const FShipLie& Lie, FBattleEffects* Effects, const FVector& WorldAt, const FString& Kind, const FVector& Outboard)
{
	if (!Effects)
	{
		return;
	}
	// (her bow is toward her model's -X)
	const FVector Bow = Lie.World.TransformVectorNoScale(FRotator(0.0, Lie.Yaw, 0.0).RotateVector(-FVector::ForwardVector));
	Effects->ShipBits(WorldAt, Kind, Lie.World.TransformPosition(FVector(Lie.Base.X, Lie.Base.Y, Lie.SeaZ)), Bow, static_cast<float>(Lie.Long), static_cast<float>(Lie.Beam), Outboard, Lie.Goes);
}

void FShipLooks::Play(const FDue& Item, const FShipLie& Lie, FBattleEffects* Effects, double Now)
{
	if (!Effects)
	{
		return;
	}
	const Fates::Beat& Step = Item.Step;
	const FString Do = UTF8_TO_TCHAR(Step.Do.c_str());
	const FString At = UTF8_TO_TCHAR(Step.At.c_str());
	const FString Kind = UTF8_TO_TCHAR(Step.Kind.c_str());
	const double U = Lie.UnitsPerMetre;
	const FRotator Turned(0.0, Lie.Yaw, 0.0);
	const FVector Along = Turned.RotateVector(FVector::ForwardVector), Abeam = Turned.RotateVector(FVector::RightVector);
	const double Side = SideOf(Item.Ship) != 0.0 ? SideOf(Item.Ship) : ((Item.Mix & 1u) ? 1.0 : -1.0);
	// (a place in her own frame, metres: along her from amidships, plus toward her stern; across, plus to starboard; up
	// from her waterline)
	const FVector Before(ShipLookParts::AlongOf(At, Item.Mix) * Lie.Long, 0.0, ShipLookParts::HeightOf(At, Lie.High));
	// (a burst, a leak or a cook-off: on the deck or the roof that stands there, and never deeper than the sea's face)
	FVector Mine = ShipLookParts::Placed(Lie, ShipDecks::Look::OnDeck, Before.X, 2.0, Side, Before);
	FVector Place = InWorld(Lie, Mine);
	const double Under = Lie.Decks ? FMath::Max(0.0, -OverSea(Lie, Mine)) : 0.0;
	Place += Lie.World.TransformVector(FVector(0.0, 0.0, Under * U));
	if (Do == TEXT("blast"))
	{
		// (a burst on her bridge, funnel or a turret is on steel, where it is put: the kit lays any other burst at the
		// ground under it, which a scene makes her deck)
		const bool bAbove = At == TEXT("bridge") || At == TEXT("funnel") || At.StartsWith(TEXT("turret"));
		Effects->ShellOfSize(Place, Kind.IsEmpty() ? FString(TEXT("bomb250")) : Kind, TEXT("town"), Step.A > 0.5 || bAbove || Lie.bSteel, FVector::ZeroVector, Lie.Goes);
		// (and what it tears off her: AIR-SCENE.md item 171, where the kit has a row for it)
		Bits(Lie, Effects, Place, Kind.IsEmpty() ? FString(TEXT("bomb250")) : Kind, FVector::ZeroVector);
		if (Under <= 0.0)
		{
			Smoke(Item.Ship, Lie, Mine, Kind.IsEmpty() ? FString(TEXT("bomb250")) : Kind, Item.Mix, TornOf(Item, Lie, Mine, Side), Now, Effects);
		}
		Mark(Item, Lie, Mine, Before, Side);
	}
	else if (Do == TEXT("column"))
	{
		// beside her, on the side the look names (b), at the waterline
		const double Toward = Step.B < 0.0 ? -1.0 : Step.B > 0.0 ? 1.0 : Side;
		// (from the sea's face, not her settled waterline: the sea has not moved)
		const FVector Beside = FVector(Lie.Base.X, Lie.Base.Y, Lie.SeaZ) + Along * (ShipLookParts::AlongOf(At, Item.Mix) * Lie.Long * U) + Abeam * ((Lie.Beam * 0.5 + 3.0) * U * Toward);
		// (Inboard: the way to her from it, so a row that leans, sea_torpedo, falls back over her deck; any other row has
		// no lean and draws as it did)
		Effects->ShellOfSize(Lie.World.TransformPosition(Beside), Kind.IsEmpty() ? FString(TEXT("bomb500")) : Kind, TEXT("water"), false,
			Lie.World.TransformVectorNoScale(-Abeam * Toward));
		if (Item.bTorpedo)
		{
			// (a torpedo's: out of her side with the water, from under the edge of her deck)
			const FVector Side_ = Beside - Abeam * (2.0 * U * Toward) + FVector(0.0, 0.0, 0.6 * FMath::Max(Mine.Z, 4.0) * U);
			Bits(Lie, Effects, Lie.World.TransformPosition(Side_), TEXT("torpedo"), Lie.World.TransformVectorNoScale(Abeam * Toward));
			// (and smoke out of the hole in her side, or, where the kit has only the smoke of a hole in a deck, over her deck's edge)
			Smoke(Item.Ship, Lie, FVector(Mine.X, 0.42 * Lie.Beam * Toward, FMath::Max(Mine.Z, 1.0)), TEXT("torpedo"), Item.Mix, TornOf(Item, Lie, Before, Toward), Now, Effects);
		}
		Mark(Item, Lie, Mine, Before, Toward);
	}
	else if (Do == TEXT("fire"))
	{
		if (FiresOn(Item.Ship, Now) >= MostFires || FiresAll(Now) >= MostFiresAll)
		{
			return;
		}
		const float Across = static_cast<float>(FMath::Clamp(Step.A, 0.05, 0.6) * Lie.Beam);
		const float Seconds = static_cast<float>(FMath::Clamp(Step.B, 5.0, 1800.0));
		const bool bBeaten = Step.C > 0.5;
		// Each fire her looks light has an id where the kit takes one: her crew beat it out on cue, and at sea her fires
		// go out as she goes under (Settle). (a beaten fire burns a little past its time, for the crew to end it)
		const int32 Burn = 239000 + (NextBurn++ % 4000);
		// (kind "side": in her side under the deck's edge, on the side she was hit, as out of a carrier's hangar openings)
		const FVector FireMine = Kind == TEXT("side")
			? ShipLookParts::Placed(Lie, ShipDecks::Look::SideFire, Before.X, Across, Side, FVector(Before.X, (Lie.Beam * 0.5 + 1.0) * Side, Before.Z * 0.7))
			: ShipLookParts::Placed(Lie, ShipDecks::Look::Fire, Before.X, Across, Side, Before);
		if (Lie.Decks && Lie.bAtSea && OverSea(Lie, FireMine) < 0.1)
		{
			return; // (under the sea already)
		}
		const FVector FirePlace = InWorld(Lie, FireMine);
		if (ShipLookParts::BurnWithId(Effects, FirePlace, Across, bBeaten ? Seconds + 60.0f : Seconds, Burn))
		{
			Burns.FindOrAdd(Item.Ship).Add(Burn);
			// (its smoke outlasts its flames by the kit's fire.column_s: it rides with her until that is gone too)
			Ride(Item.Ship, 0, Burn, Lie, FireMine, FVector::UpVector, Now, Now + (bBeaten ? Seconds + 60.0 : Seconds) + FireSmokeSeconds, Now + Seconds, Across);
			if (bBeaten)
			{
				Fates::Beat Out;
				Out.Do = "burnout";
				Out.N = Burn;
				Out.A = 20.0 + static_cast<double>(Item.Mix % 30u);
				FDue& Later = Due.AddDefaulted_GetRef();
				Later.At = Now + Seconds;
				Later.Ship = Item.Ship;
				Later.Step = Out;
			}
		}
		else
		{
			Effects->Burn(FirePlace, Across, Seconds, -1, true);
		}
		AddFire(Item.Ship, Now + Seconds);
		Mark(Item, Lie, FireMine, Before, Side);
	}
	else if (Do == TEXT("burnout"))
	{
		ShipLookParts::BurnOut(Effects, Step.N, static_cast<float>(Step.A));
		// (put out over A seconds, its embers glowing up to 20 s after, its smoke gone a minute after the call: the
		// kit's fire.put_out.gone_s. A call that comes after its flames are over, as across a picture run's skip, the
		// kit leaves alone, and its smoke goes on as its own: so does its ride.)
		for (FRider& Rider : Riders)
		{
			if (Rider.What == 0 && Rider.Id == Step.N && Now < Rider.Until - FireSmokeSeconds)
			{
				Rider.Until = FMath::Min(Rider.Until, Now + FMath::Max(Step.A + 22.0, 62.0));
			}
		}
	}
	else if (Do == TEXT("steam"))
	{
		// Straight up from her funnel's escape pipes (the kit's tall "funnel" plume), else from a vent or a hole in her
		// side ("vent"), out of her side where the look says so. One leak per place on her, each its own id: the kit
		// starts a leak afresh when an id comes again.
		LeakStops.RemoveAll([Now](double Stops) { return Stops <= Now; });
		if (LeakStops.Num() >= MostLeaks)
		{
			return;
		}
		const bool bFunnel = Kind != TEXT("side") && At == TEXT("funnel");
		if (bFunnel && Lie.bFunnel && Lie.Decks)
		{
			Mine = Lie.Funnel;
		}
		else if (Kind == TEXT("side"))
		{
			Mine = ShipLookParts::Placed(Lie, ShipDecks::Look::AtSide, Before.X, 2.0, Side, Before);
		}
		if (Lie.Decks && OverSea(Lie, Mine) < 0.1)
		{
			return; // (under the sea)
		}
		Place = InWorld(Lie, Mine);
		const FVector WayMine = Kind == TEXT("side") ? FVector(0.0, Side * 0.8, 0.6).GetSafeNormal() : FVector::UpVector;
		const int32 Leak = 300000 + Item.Ship * 4 + (bFunnel ? 0 : Kind == TEXT("side") ? 1 : 2);
		if (ShipLookParts::Steam(Effects, Leak, Place, WayInWorld(Lie, WayMine), static_cast<float>(FMath::Clamp(Step.A, 0.2, 4.0)), static_cast<float>(FMath::Clamp(Step.B, 2.0, 60.0)), bFunnel ? FString(TEXT("funnel")) : FString(TEXT("vent"))))
		{
			Leaks.FindOrAdd(Item.Ship).AddUnique(Leak);
			LeakStops.Add(Now + FMath::Clamp(Step.B, 2.0, 60.0));
			Ride(Item.Ship, 1, Leak, Lie, Mine, WayMine, Now, Now + FMath::Clamp(Step.B, 2.0, 60.0));
		}
	}
	else if (Do == TEXT("cookoff"))
	{
		CookStops.RemoveAll([Now](double Stops) { return Stops <= Now; });
		if (CookStops.Num() >= MostCookOffs)
		{
			return;
		}
		CookStops.Add(Now + FMath::Clamp(Step.B, 1.0, 120.0));
		const int32 Pops = FMath::Clamp(Step.N, 1, 10);
		const int32 Cook = 310000 + (NextCook++ % 1000);
		if (ShipLookParts::CookOff(Effects, Place, static_cast<float>(FMath::Clamp(Step.A, 0.3, 10.0)), Pops, static_cast<float>(FMath::Clamp(Step.B, 1.0, 120.0)), static_cast<float>(FMath::Clamp(Step.C, 0.0, 10.0)), Cook))
		{
			// (its jet comes after the last pop, and its last embers a few seconds after that)
			Ride(Item.Ship, 2, Cook, Lie, Mine, FVector::UpVector, Now, Now + FMath::Clamp(Step.B, 1.0, 120.0) + FMath::Clamp(Step.C, 0.0, 10.0) + 8.0);
		}
		else
		{
			// A deck park going up plane by plane: small bursts over the look's time, at most four (a stand-in the kit's
			// CookOff replaces; the art director sees it as such, never as the cook-off itself).
			const int32 Bursts = FMath::Min(Pops, 4);
			for (int32 K = 0; K < Bursts; ++K)
			{
				Fates::Beat Pop;
				Pop.Do = "blast";
				Pop.At = Step.At;
				Pop.Kind = "light";
				Pop.A = 1.0;
				FDue& Later = Due.AddDefaulted_GetRef();
				Later.At = Now + Step.B * (K + 0.5) / Bursts;
				Later.Ship = Item.Ship;
				Later.Step = Pop;
				Later.Mix = Item.Mix * 31u + static_cast<uint32>(K);
			}
		}
	}
	else if (Do == TEXT("spark"))
	{
		Effects->ShellOfSize(Place, TEXT("light"), TEXT("town"), true);
		Mark(Item, Lie, Mine, Before, Side);
	}
	else if (Do == TEXT("glance"))
	{
		// (a shell off her armour; a bomb has no glance, its look's burst on her armour is the blast)
		const FVector Normal = (Abeam * Side).GetSafeNormal();
		if (!At.StartsWith(TEXT("turret")) && Lie.Decks)
		{
			Place = InWorld(Lie, ShipLookParts::Placed(Lie, ShipDecks::Look::AtSide, Before.X, 2.0, Side, Before));
		}
		ShipLookParts::Glance(Effects, Place, -Normal + FVector(0.0, 0.0, -0.2), Normal, Kind);
	}
	// ("smoke" and "silence" have no call on the stage: a fire's own smoke stands for the one, and the stage's ships
	// fire no guns the other could stop.)
}

TArray<FString> FShipLooks::ReelOf(const FString& Class, bool bHarbour) const
{
	TArray<FString> Reel;
	if (!Picker.IsValid())
	{
		return Reel;
	}
	// Each look a ship that survives her hit can show, with the first strike that brings it: "key|strike".
	for (const TCHAR* Strike : { TEXT("torpedo"), TEXT("dive"), TEXT("level") })
	{
		Fates::Blow Blow;
		Blow.Domain = "sea";
		Blow.Family = ShipLookParts::HitFamilyOf(Class, Strike);
		Blow.Weapon = ShipLookParts::WeaponOf(Strike);
		Blow.Result = "worn";
		Blow.Nerve = 0.65;
		Blow.bHarbour = bHarbour;
		for (const std::pair<std::string, double>& Odd : Picker->Odds(Blow))
		{
			const FString Key = UTF8_TO_TCHAR(Odd.first.c_str());
			if (!Reel.ContainsByPredicate([&Key](const FString& Had) { return Had.StartsWith(Key + TEXT("|")); }))
			{
				Reel.Add(Key + TEXT("|") + Strike);
			}
		}
	}
	return Reel;
}

FString FShipLooks::Reel(int32 Id, const FString& Class, const FString& KeyAndStrike, bool bHarbour, double Now)
{
	FString Key, Strike;
	if (!Picker.IsValid() || !KeyAndStrike.Split(TEXT("|"), &Key, &Strike))
	{
		return FString();
	}
	// Each look on a ship the test keeps afloat, one after another: her pose, her fires (where the kit can put them out)
	// and what was still to come cleared first, so that each picture shows one look alone.
	Due.RemoveAll([Id](const FDue& Step) { return Step.Ship == Id; });
	if (const TArray<int32>* Lit = Burns.Find(Id))
	{
		for (const int32 Burn : *Lit)
		{
			Fates::Beat Out;
			Out.Do = "burnout";
			Out.N = Burn;
			Out.A = 3.0;
			FDue& Douse = Due.AddDefaulted_GetRef();
			Douse.At = Now;
			Douse.Ship = Id;
			Douse.Step = Out;
		}
	}
	Burns.Remove(Id);
	Fires.Remove(Id);
	StopLeaks(Id);
	Hulls.Remove(Id);
	Sides.Remove(Id);
	Fates::Blow Blow;
	Blow.Domain = "sea";
	Blow.Family = ShipLookParts::HitFamilyOf(Class, Strike);
	Blow.Weapon = ShipLookParts::WeaponOf(Strike);
	Blow.Result = "worn";
	Blow.Nerve = 0.65;
	Blow.bHarbour = bHarbour;
	Blow.Unit = Id;
	const Fates::Fate Look = Picker->Show(Blow, std::string(TCHAR_TO_UTF8(*Key)));
	if (Look.Key.empty())
	{
		return FString();
	}
	Hulls.FindOrAdd(Id).Take(Look, Now);
	// (the reel's camera stands on the side the look acts on: a look that names no side acts on her starboard side)
	Sides.Add(Id, Look.Dials.count("side") && Look.Dial("side", 1.0) < 0.0 ? -1.0 : 1.0);
	FString Aim = TEXT("mid");
	for (const Fates::Beat& Step : Look.Beats)
	{
		if (!Step.At.empty() && (Step.Do == "blast" || Step.Do == "column" || Step.Do == "fire" || Step.Do == "glance" || Step.Do == "spark" || Step.Do == "steam" || Step.Do == "cookoff"))
		{
			Aim = UTF8_TO_TCHAR(Step.At.c_str());
			break;
		}
	}
	ReelAt.Add(Id, Aim);
	Queue(Id, Look, Now);
	UE_LOG(LogTheater, Display, TEXT("Ship looks reel: ship %d, %s, %s, at %s."), Id, *Strike, *Key, *Aim);
	return Key;
}

void FShipLooks::Cleared()
{
	Due.Reset();
	Fires.Reset();
	Burns.Reset();
	Leaks.Reset();
	LeakStops.Reset();
	CookStops.Reset();
	Riders.Reset();
}

bool FShipLooks::ReelAim(int32 Id, double High, double& OutAlong, double& OutUp, double& OutSide) const
{
	const FString* At = ReelAt.Find(Id);
	if (!At)
	{
		return false;
	}
	// ("deck" and "hangar" fall anywhere along her: the camera takes her middle)
	OutAlong = (*At == TEXT("deck") || *At == TEXT("hangar")) ? 0.0 : ShipLookParts::AlongOf(*At, 0u);
	OutUp = ShipLookParts::HeightOf(*At, High);
	OutSide = SideOf(Id) < 0.0 ? -1.0 : 1.0;
	return true;
}

bool FShipLooks::Pose(int32 Id, double Now, double& OutList, double& OutTrim, double& OutSettle) const
{
	OutList = OutTrim = OutSettle = 0.0;
	const Fates::Hull* Hull = Hulls.Find(Id);
	if (!Hull)
	{
		return false;
	}
	Hull->Pose(Now, OutList, OutTrim, OutSettle);
	return true;
}

double FShipLooks::SideOf(int32 Id) const
{
	const double* Side = Sides.Find(Id);
	return Side ? *Side : 0.0;
}

bool FShipLooks::StruckAt(int32 Id, double& OutShare) const
{
	const double* Share = StruckShares.Find(Id);
	if (Share)
	{
		OutShare = *Share;
	}
	return Share != nullptr;
}

int32 FShipLooks::FiresOn(int32 Id, double Now) const
{
	int32 Burning = 0;
	if (const TArray<double>* Until = Fires.Find(Id))
	{
		for (const double Stops : *Until)
		{
			Burning += Stops > Now ? 1 : 0;
		}
	}
	return Burning;
}

void FShipLooks::FiresAt(int32 Id, double Now, TArray<FVector4>& Out) const
{
	Out.Reset();
	for (const FRider& Rider : Riders)
	{
		// (what smokes on after its flames is no fire any more)
		if (Rider.Ship == Id && Rider.What == 0 && Now < Rider.Until - FireSmokeSeconds)
		{
			Out.Add(FVector4(Rider.Mine.X, Rider.Mine.Y, Rider.Mine.Z, Rider.Across));
		}
	}
}

int32 FShipLooks::FiresAll(double Now) const
{
	int32 Burning = 0;
	for (const TPair<int32, TArray<double>>& Pair : Fires)
	{
		for (const double Stops : Pair.Value)
		{
			Burning += Stops > Now ? 1 : 0;
		}
	}
	return Burning;
}

void FShipLooks::AddFire(int32 Id, double Until)
{
	Fires.FindOrAdd(Id).Add(Until);
}
