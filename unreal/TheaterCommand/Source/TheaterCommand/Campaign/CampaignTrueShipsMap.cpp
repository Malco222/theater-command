#include "Campaign/ArmyPiece.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/TheaterSpeed.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TheaterCommand.h"

/*
 * (Release 2, tc.Map.TrueShips.) When the campaign map's fleets come into the sea battles' own ships: Campaign/CampaignTrueShips.cpp
 * says what such a ship is. A ship's file is one to three and a half megabytes, a tenth of a second of one thread and more; so the
 * files of every fleet in sight are read on threads of their own from the moment the war is laid, the plain ships stand until all
 * are there, and then one fleet a frame is made again.
 */

void ACampaignMapActor::AskTrueShips(const FCampaignView& View)
{
	TrueShipsAsked.Reset();
	if (!FMiniatureMesh::TrueShipsWanted())
	{
		return;
	}
	for (const FViewFleet& Fleet : View.Fleets)
	{
		if (!Fleet.bReport)
		{
			AArmyPiece::NameShipFiles(Fleet, TrueShipsAsked);
		}
	}
	bFleetsUndressed = !FMiniatureMesh::TrueShipsRead(TrueShipsAsked);
}

void ACampaignMapActor::ChooseWakes()
{
	const bool bWanted = FMiniatureMesh::bWindSea && WakeInk && FMiniatureMesh::TrueShipsWanted();
	if (bWanted && !LaceWakeInk)
	{
		if (UMaterialInterface* Torn = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_WakeTrue.M_WakeTrue"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			LaceWakeInk = UMaterialInstanceDynamic::Create(Torn, this);
			LaceWakeInk->CopyParameterOverrides(WakeInk); // (it takes M_Wake's numbers: the sea's own foam, the table's west edge, the hour)
		}
		else
		{
			UE_LOG(LogTheater, Warning, TEXT("M_WakeTrue is missing, so the true ships throw the old wakes. Run Tools/build_content.sh to create it."));
		}
	}
	bLaceWakes = bWanted && LaceWakeInk;
	FMiniatureMesh::bLaceWake = bLaceWakes;
}

void ACampaignMapActor::DressFleets()
{
	const bool bWanted = FMiniatureMesh::TrueShipsWanted();
	if (bWanted != bTrueShipsWere) // (turned on or off while the war stands there; and the first frame with it on)
	{
		bTrueShipsWere = bWanted;
		bFleetsUndressed = true;
		ChooseWakes();
		TrueShipsAsked.Reset();
		for (const TPair<int32, TObjectPtr<AArmyPiece>>& Each : FleetPieces)
		{
			if (bWanted && Each.Value)
			{
				Each.Value->NameShipFiles(TrueShipsAsked);
			}
		}
	}
	if (!bFleetsUndressed || !FMiniatureMesh::TrueShipsRead(TrueShipsAsked))
	{
		return;
	}
	THEATER_SPEED_SCOPE(KeepPieces);
	bool bLater = false;
	for (const TPair<int32, TObjectPtr<AArmyPiece>>& Each : FleetPieces)
	{
		if (Each.Value && Each.Value->DressFleet(this, bLater))
		{
			return; // (the next in the next frame)
		}
	}
	bFleetsUndressed = bLater;
}
