#include "Battle/HeavyWeather.h"

#include "Battle/AirStage.h"
#include "Battle/HullSeaScene.h"
#include "Battle/SeaDeluge.h"
#include "Battle/SeaShow.h"
#include "Battle/ShipIce.h"
#include "Effects/BattleEffects.h"
#include "TheaterCommand.h"

namespace HeavyWeatherParts
{
	/** A board point as the scene's world (ASeaBattle::World: X up the board, the board's north; Y across it, east). */
	static FVector World(double X, double Y, double Z, double Units)
	{
		return FVector(Y * Units, X * Units, Z * Units);
	}

	/** The scene's bOnWater held while a spurt beside her stem is laid, so it goes on the sea and never on her deck; let
	 * go for one laid on her forecastle, so the kit's ground there is her deck (the stage's DeckUnder). */
	struct FHoldWater
	{
		bool& Flag;
		bool bWas;
		FHoldWater(bool& InFlag, bool bOn) : Flag(InFlag), bWas(InFlag) { Flag = bOn; }
		~FHoldWater() { Flag = bWas; }
		FHoldWater(const FHoldWater&) = delete;
		FHoldWater& operator=(const FHoldWater&) = delete;
	};

	/** A ship of the show as SeaDeluge asks for her, as long as she is drawn. */
	static SeaDeluge::Ship Lying(const SeaShow::ShipOut& S, const TMap<int32, double>& DrawnLong)
	{
		SeaDeluge::Ship Her;
		const double* Drawn = DrawnLong.Find(S.Key);
		Her.X = S.At.X;
		Her.Y = S.At.Y;
		Her.Heading = FMath::DegreesToRadians(S.Heading);
		Her.Speed = S.Speed;
		Her.Long = Drawn ? *Drawn : S.Long;
		Her.Beam = S.Beam;
		return Her;
	}

	/** Metres from the eye's ground point: further off no splash on a deck is seen (Deluge). */
	static constexpr double DelugeFarM = 4000.0;
}

void FHeavyWeather::Open(TUniquePtr<FHeavyWeather>& Held, bool bSpray, bool bGale, uint64 Seed)
{
	Held.Reset();
	if (!bSpray)
	{
		return;
	}
	Held = MakeUnique<FHeavyWeather>();
	FleetSpray::Settings Given;
	Given.bGale = bGale;
	Given.Seed = Seed;
	Held->Core = FleetSpray::Spray(Given);
	UE_LOG(LogTheater, Display, TEXT("Sea spray: bow sheets on (-TheaterSeaSpray=1); Beaufort 7 and over (green seas, spindrift) %s."),
		bGale ? TEXT("with the gale") : TEXT("held back: the wind held to 13.8 m/s without the gale (-TheaterSeaGale)"));
}

void FHeavyWeather::Ship(TUniquePtr<FHeavyWeather>& Held, FBattleEffects* Kit, const SeaShow::Show& Show, const SeaShow::ShipOut& Ship, double UnitsPerMetre, double Now,
                         bool bSkip, bool& bOnWater, const TMap<int32, double>& DrawnLong, FHullSeaScene* Waves)
{
	(void)Ship;
	if (!Held || !Kit)
	{
		return;
	}
	if (Now != Held->SteppedAt)
	{
		Held->SteppedAt = Now;
		Held->Step(Kit, Show, UnitsPerMetre > 0.0 ? UnitsPerMetre : 100.0, Now, bSkip, bOnWater, DrawnLong, Waves);
	}
}

void FHeavyWeather::Step(FBattleEffects* Kit, const SeaShow::Show& Show, double UnitsPerMetre, double Now, bool bSkip, bool& bOnWater, const TMap<int32, double>& DrawnLong, FHullSeaScene* Waves)
{
	using namespace HeavyWeatherParts;
	// Every ship of the show as the spray sees her: today's table ride (step 5's look ride drops in here), the still face
	// at her stem (the drawn water, SeaNear, once the scene draws the swell).
	Hulls.clear();
	for (const SeaShow::ShipOut& S : Show.Ships())
	{
		FleetSpray::Hull& H = Hulls.emplace_back();
		H.Key = S.Key;
		H.Class = S.Class;
		const double* Drawn = DrawnLong.Find(S.Key);
		H.Long = Drawn ? *Drawn : S.Long; // (her stem is where the stage has it)
		H.Beam = S.Beam;
		H.X = S.At.X;
		H.Y = S.At.Y;
		H.Heading = FMath::DegreesToRadians(S.Heading);
		H.Speed = S.Speed;
		H.Heave = S.Heave - S.Dived;
		H.Pitch = S.SeaPitch;
		H.WaterAtStem = S.StemSea;
		H.bTableRide = !Show.Ridden() || S.Class == "ss"; // (carried by the waves, the row hullsea: how often she meets them is in her pitch)
		H.bThrows = S.bShown && (S.Doing == SeaShow::Fate::Line || S.Doing == SeaShow::Fate::Limping) && (S.Class != "ss" || S.Dive.empty() || S.Dive == "surfaced");
	}
	FleetSpray::Wind W;
	W.U = Show.WindSpeed();
	W.From = Show.WindFrom();
	W.bGale = Core.Set().bGale;
	// (the filmed sheet where the kit has its film of water, else the kit's low spurts)
	Core.SetSprayRow(Kit->HasFilmWater());
	Core.Step(Now, Hulls, Show.Eye.X, Show.Eye.Y, W, bSkip, Calls);
	bHitsGiven = Waves == nullptr;
	if (Waves)
	{
		Waves->TakeHits(Hits);
		Struck.clear();
		for (const HullSea::Hit& Is : Hits)
		{
			Struck.push_back(FleetSpray::Blow{ Is.Key, Is.Hand, Is.X, Is.Y, Is.Z, Is.OutX, Is.OutY, Is.Along, Is.Strength, Is.Rise });
		}
		Core.Sides(Now, Hulls, Struck, bSkip, Calls);
	}
	const double U = UnitsPerMetre;
	for (const FleetSpray::Call& C : Calls)
	{
		const FVector At = World(C.X, C.Y, C.Z, U);
		const FVector Way = World(C.WayX, C.WayY, C.WayZ, 1.0).GetSafeNormal();
		switch (C.Kit)
		{
		case FleetSpray::Row::Sheet:
			Kit->BowSpray(At, Way, World(C.GoesX, C.GoesY, 0.0, U), static_cast<float>(C.Top));
			break;
		case FleetSpray::Row::Side:
			Kit->SideSpray(At, Way, World(C.GoesX, C.GoesY, 0.0, U), static_cast<float>(C.Top));
			break;
		case FleetSpray::Row::SeaSpurt:
		{
			FHoldWater Hold(bOnWater, true);
			Kit->Skip(At, Way.IsNearlyZero() ? FVector::ForwardVector : Way, TEXT("water"));
			break;
		}
		case FleetSpray::Row::DeckSpurt:
		{
			FHoldWater Hold(bOnWater, false);
			Kit->Skip(At, Way.IsNearlyZero() ? FVector::ForwardVector : Way, TEXT("water"));
			break;
		}
		}
	}
}

void FHeavyWeather::Ice(AAirStage* Stage, const SeaShow::Field& Board, double WindU, double WindFrom, double BeginT)
{
	const ShipIce::Frost Frost = ShipIce::FrostOf(Board.Lat, Board.Lon, Board.Month, WindU, WindFrom, BeginT);
	if (Stage)
	{
		Stage->SetFrost(Frost);
	}
	UE_LOG(LogTheater, Display, TEXT("%s"), UTF8_TO_TCHAR(ShipIce::Line(Frost, Board.Month).c_str()));
}

void FHeavyWeather::HitsOf(TUniquePtr<FHeavyWeather>& Held, double Now, std::vector<HullSea::Hit>& Out)
{
	Out.clear();
	if (Held && Held->SteppedAt == Now && !Held->bHitsGiven)
	{
		Out = Held->Hits;
		Held->bHitsGiven = true;
	}
}

void FHeavyWeather::Beside(FBattleEffects* Kit, const SeaShow::Show& Show, const char* Row, double X, double Y, double UnitsPerMetre, const TMap<int32, double>& DrawnLong)
{
	using namespace HeavyWeatherParts;
	const double High = Kit && Kit->HasFilmWater() ? SeaDeluge::HighOf(Row) : 0.0;
	if (!(High > 0.0))
	{
		return;
	}
	double Least = 1e9, OutX = 0.0, OutY = 0.0;
	for (const SeaShow::ShipOut& S : Show.Ships())
	{
		double WayX = 0.0, WayY = 0.0, Clear = 0.0;
		if (S.bShown && S.Dived <= 0.5 && S.Doing != SeaShow::Fate::Gone && SeaDeluge::Beside(X, Y, High, Lying(S, DrawnLong), WayX, WayY, Clear) && Clear < Least)
		{
			Least = Clear;
			OutX = WayX;
			OutY = WayY;
		}
	}
	if (Least < 1e8)
	{
		Kit->StandsBeside(World(X, Y, 0.0, UnitsPerMetre), World(OutX, OutY, 0.0, 1.0), static_cast<float>(Least));
	}
}

void FHeavyWeather::Deluge(FBattleEffects* Kit, const AAirStage* Stage, const SeaShow::Show& Show, const char* Row, double X, double Y, double UnitsPerMetre,
                           const TMap<int32, double>& DrawnLong, bool bFilmed, std::vector<SeaDeluge::Fall>* Told)
{
	using namespace HeavyWeatherParts;
	const double High = Kit && Stage && Kit->HasFilmFling() ? SeaDeluge::HighOf(Row) : 0.0;
	if (!(High > 0.0) || (!bFilmed && FMath::Square(X - Show.Eye.X) + FMath::Square(Y - Show.Eye.Y) > FMath::Square(DelugeFarM)))
	{
		return;
	}
	for (const SeaShow::ShipOut& S : Show.Ships())
	{
		if (!S.bShown || S.Dived > 0.5 || S.Doing == SeaShow::Fate::Sinking || S.Doing == SeaShow::Fate::Gone)
		{
			continue;
		}
		const SeaDeluge::Ship Her = Lying(S, DrawnLong);
		const FVector Goes = World(S.Speed * FMath::Sin(Her.Heading), S.Speed * FMath::Cos(Her.Heading), 0.0, UnitsPerMetre);
		const uint64 Seed = static_cast<uint64>(static_cast<int64>(X * 16.0)) * 73856093ull ^ static_cast<uint64>(static_cast<int64>(Y * 16.0)) * 19349663ull ^ static_cast<uint64>(S.Key);
		for (const SeaDeluge::Fall& F : SeaDeluge::Over(X, Y, High, Her, Seed))
		{
			FVector Deck;
			if (Stage->DeckUnder(World(F.X, F.Y, 0.0, UnitsPerMetre), Deck, F.Across()))
			{
				Kit->WaterAboard(Deck, Goes, static_cast<float>(F.After), static_cast<float>(F.High));
				if (Told)
				{
					Told->push_back(F);
				}
			}
		}
	}
}

void FHeavyWeather::Say(const TUniquePtr<FHeavyWeather>& Held)
{
	if (Held)
	{
		UE_LOG(LogTheater, Display, TEXT("%s"), UTF8_TO_TCHAR(Held->Core.Line().c_str()));
	}
}
