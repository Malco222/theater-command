#pragma once
#include "CoreMinimal.h"

#include <map>

/** The effects kit as the ships' looks call it: it draws nothing and remembers what it was told (Tools/ship_openings). */
class FBattleEffects
{
public:
	struct FHullMouth
	{
		FVector At, Way;
		float Wide = 0.0f, High = 0.0f, Share = 1.0f, After = 0.0f, Seconds = 50.0f, Over = 0.0f, Out = 0.0f;
		bool bFire = true;
	};
	struct FMoved
	{
		FVector At, Way, Goes;
		int32 Times = 0;
	};
	bool bHullSmoke = true;                  // (its recipe has the row)
	std::map<int32, FHullMouth> Mouths;      // all that ever began, by id
	std::map<int32, FMoved> Moved;           // how each was last moved, and how often
	std::map<int32, int32> Ended;            // those told to go out
	std::map<int32, FVector> Wounds;
	std::vector<std::pair<FString, FVector>> Bursts;

	bool HasHullSmoke() const { return bHullSmoke; }
	void HullSmoke(int32 Id, const FHullMouth& Mouth) { Mouths[Id] = Mouth; Moved.erase(Id); Ended.erase(Id); }
	void HullSmokeMove(int32 Id, const FVector& At, const FVector& Way, const FVector& Goes) { FMoved& Is = Moved[Id]; Is = { At, Way, Goes, Is.Times + 1 }; }
	void HullSmokeOut(int32 Id) { ++Ended[Id]; }

	double WoundFor(const FString& Size) const { return Size == "bomb500" || Size == "torpedo" ? 55.0 : Size == "bomb250" ? 48.0 : Size == "how150" ? 40.0 : 0.0; }
	void Wound(int32 Id, const FVector& At, const FString&) { Wounds[Id] = At; }
	void WoundMove(int32, const FVector&, const FVector&) {}
	void WoundOut(int32) {}

	void ShellOfSize(const FVector& At, const FString& Size, const FString&, bool, const FVector& = FVector(), const FVector& = FVector()) { Bursts.emplace_back(Size, At); }
	void ShipBits(const FVector&, const FString&, const FVector&, const FVector&, float, float, const FVector&, const FVector&) {}
	void Burn(const FVector&, float, float, int32 = -1, bool = false) {}
	void BurnOut(int32, float, const FString& = FString()) {}
	void BurnMove(int32, const FVector&, const FVector&) {}
	void Steam(int32, const FVector&, const FVector&, float, float, const FString&) {}
	void SteamStop(int32) {}
	void SteamMove(int32, const FVector&, const FVector&, const FVector&) {}
	void CookOff(const FVector&, const FVector&, float, int32, float, float, float = -1.0f, int32 = -1) {}
	void CookOffMove(int32, const FVector&, const FVector&, const FVector&) {}
	void Glance(const FVector&, const FVector&, const FVector&, float, const FString&) {}
};
