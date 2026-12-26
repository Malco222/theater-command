// What the tests of a fight on the map share: the game's own map with an army in every province, and the count of faults.
#pragma once
#include "Campaign/ArmyPiece.h"
#include "Campaign/CampaignFights.h"
#include "Campaign/CampaignMapActor.h"
#include "HAL/PlatformTime.h"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace
{
	int64 Checks = 0, Faults = 0;
	std::map<std::string, int32> Said;
	void Check(bool bHolds, const char* Fault, const std::string& Where = std::string())
	{
		++Checks;
		if (!bHolds)
		{
			++Faults;
			if (Said[Fault]++ < 4) { std::printf("  FAULT: %s: %s\n", Fault, Where.c_str()); }
		}
	}
	double Asked(const char* Name, double Else)
	{
		FString Value;
		return FParse::Value(FCommandLine::Get(), Name, Value) ? std::atof(*Value) : Else;
	}
	bool Whole(const FVector& A) { return std::isfinite(A.X) && std::isfinite(A.Y) && std::isfinite(A.Z); }
	double Middle(std::vector<double> Of, double Share)
	{
		if (Of.empty()) { return 0.0; }
		std::sort(Of.begin(), Of.end());
		return Of[static_cast<size_t>(Share * (Of.size() - 1))];
	}

	/** An army in every province, of eight kinds in turn. */
	void RaiseArmies(ACampaignMapActor& Map)
	{
		static const std::vector<std::vector<const char*>> Kinds = { { "arm", "mot", "inf" }, { "inf", "inf" }, { "arm", "arm", "mot", "inf" }, { "mtn", "inf" }, { "cav", "inf" }, { "mot", "inf" }, { "inf" }, { "art", "inf", "arm" } };
		int32 NextId = 1;
		for (const FCampaignRegion& Region : Map.Data.Regions)
		{
			const FCampaignNation* Nation = Map.Data.FindNation(Region.Owner);
			if (!Nation) { continue; }
			TArray<FViewCorps> Corps;
			for (const char* Kind : Kinds[(Region.Id * 7) % Kinds.size()])
			{
				FViewCorps One;
				One.Id = NextId++;
				One.Nation = Region.Owner;
				One.Kind = Kind;
				One.Name = TEXT("Corps");
				One.Divisions = 3;
				One.Men = 40000;
				One.Region = Region.Id;
				Corps.Add(One);
			}
			AArmyPiece* Army = Map.W->SpawnActor<AArmyPiece>();
			Army->SetArmy(&Map, *Nation, Region.Id, Corps);
			Army->SetRestLocation(Map.ArmySpot(Region.Id, 0, 1));
			Army->SetStandard(1.0f, 0.0f);
			Map.Pieces.Add(Army);
		}
	}
	/** Whether there is any sea beside a province at all. */
	[[maybe_unused]] bool IsCoast(ACampaignMapActor& Map, const FCampaignRegion& Of)
	{
		for (const TArray<FVector2D>& Ring : Of.Polygons)
		{
			for (int32 K = 0; K < Ring.Num(); ++K)
			{
				for (int32 J = 0; J < 8; ++J)
				{
					const FVector2D At = Ring[K] + FVector2D(std::cos(J * 0.785398), std::sin(J * 0.785398)) * 6.0;
					if (Map.Data.bWorld ? Map.ChartSeaAt(FVector2D(Map.WrapX(At.X), At.Y)) : Map.GroundAt(At.X, At.Y) <= 0.0f && Map.Data.FindRegionAt(At.X, At.Y) == INDEX_NONE)
					{
						return true;
					}
				}
			}
		}
		return false;
	}
	TArray<FBattleUnit> UnitsOf(const TArray<FViewCorps>& Corps)
	{
		TArray<FBattleUnit> Out;
		for (const FViewCorps& Unit : Corps)
		{
			FBattleUnit One;
			One.Nation = Unit.Nation;
			One.Kind = Unit.Kind;
			Out.Add(One);
		}
		return Out;
	}

	/** The map, with an army in every province, seen from a height. */
	ACampaignMapActor* LayMap(double Eye)
	{
		static UMaterialInstanceDynamic Paint;
		ACampaignMapActor* Map = new ACampaignMapActor;
		Map->W = new UWorld;
		FString Error;
		if (!Map->Data.Load(Error))
		{
			std::printf("the map does not load: %s\n", *Error);
			return nullptr;
		}
		const FCampaignMapData& Data = Map->Data;
		Map->Terrain.Build(Data);
		if (Data.bWorld) { Map->WorldTerrain.BuildOver(Data, Data.WorldMinX, Data.WorldMinY, Data.WorldWidth, Data.WorldHeight, 6.0, true); }
		Map->PieceMaterial = &Paint;
		Map->Root = NewObject<USceneComponent>(Map);
		for (const FCampaignRegion& Region : Data.Regions) { Map->CampHolders.Add(Region.Owner); }
		Map->LastAskedDistance = static_cast<float>(Eye);
		RaiseArmies(*Map);
		return Map;
	}
}
