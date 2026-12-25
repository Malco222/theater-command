#pragma once

#include "Battle/ShipCrew.h"
#include "Battle/ShipCrewCloth.h"
#include "Battle/StraightMesh.h"
#include "CoreMinimal.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#include <atomic>
#include <string>
#include <vector>

class UMaterialInstanceDynamic;

/** One navy's men in cloth: its file read and laid out on the crews' side thread, its inks and meshes made in the game's
 * (Battle/ShipCrewDress.cpp). */
struct FShipCrews::FCloth
{
	std::string File; // ("USA": Content/Models/Soldiers/Cloth/soldier_USA_sailor.json)
	double U = 100.0;
	ShipCrew::Clothed Men;
	StraightMesh::FLevel Body[ShipCrew::Clothed::Levels];
	std::vector<StraightMesh::FLevel> Heads[ShipCrew::Clothed::Levels];
	std::string Error;
	double Seconds = 0.0;
	bool bGood = false;
	std::atomic<bool> bDone{ false };
	// (the game thread's)
	int32 Number = 0;
	bool bTold = false;
	UMaterialInstanceDynamic* Inks[ShipCrew::Clothed::Levels] = {}; // (held by Kept)

	FString Path() const
	{
		return FPaths::ProjectContentDir() / TEXT("Models") / TEXT("Soldiers") / TEXT("Cloth") / FString::Printf(TEXT("soldier_%s_sailor.json"), UTF8_TO_TCHAR(File.c_str()));
	}
};
