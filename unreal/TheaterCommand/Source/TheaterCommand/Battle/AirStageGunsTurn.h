#pragma once

#include "Battle/AirStage.h"

#include "Battle/ShipGunMounts.h"
#include "Battle/ShipSideGuns.h"

class UShipFineComponent;

/** A ship's guns that turn, as they are laid (AAirStage::SetGunsTurn, SetSideGuns): for the stage's own files about them,
 * Battle/AirStageGuns.cpp, AirStageSideGuns.cpp and AirStageGunsOut.cpp. */
struct AAirStage::FGunsTurn
{
	struct FGun
	{
		ShipGunMounts::Lay Lay;
		int32 Place = -1;    // its place among her light guns (ShipGunPlaces), or -1: her model has no such socket
		bool bSide = false;  // it is one of her second battery, along her sides
		bool bMay = false;   // it may turn (TurnGuns' choice)
		TObjectPtr<UShipFineComponent> Base = nullptr, Barrels = nullptr; // what it is drawn with; none: part of her hull
		ShipSideGuns::Gun Side; // (bSide) what it fires at
	};
	TSharedPtr<ShipGunMounts::File, ESPMode::ThreadSafe> File;
	TArray<FGun> Guns;               // as File's At
	int32 Out = 0, SidesOut = 0;     // how many of the light ones have pieces of their own, and of those along her sides
	std::vector<ShipSideGuns::Seen> About; // the ships her side guns may fire at now (SideGunsOn)

	const ShipGunMounts::Mount& Of(int32 K) const { return File->At(static_cast<size_t>(K)); }
	/** Whether any of her light guns, or of those along her sides, may turn. */
	bool AnyMay(bool bSides) const;
};
