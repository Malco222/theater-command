#pragma once

#include "Battle/BattleSoundtrack.h"
#include "Campaign/MapAir.h"
#include "CoreMinimal.h"
#include "Async/Future.h"

class ACampaignMapActor;

/** What the ear over the campaign map has noted of the ground round it: ACampaignMapActor::HearAround fills it, a little each frame. */
struct FMapEar
{
	enum class EGround : uint8 { Unasked, Water, Open, Sand, Snow, Hidden };
	EGround Ground[MapAir::Points] = {};
	bool bWet[MapAir::Points] = {};
	int32 NextPoint = 0, NextLook = 0;
	double Town = 0.0, Harbour = 0.0, Front = 0.0, Camp = 0.0, Sky = 0.0;
};

/**
 * The campaign map's background played through the engine (release 2, the row mapair, -TheaterMapAir; off, and nothing
 * of it is made, until asked for). What is heard where is worked out in the plain core (MapAir.h); here are the loops'
 * files read on another thread the first time the map is up, and the sound begun, held and put away.
 *
 * It is silent whenever the map is not what the player sees (the opening page, the newsreel, a battle or a raid with
 * its own camera), and by itself when nobody has told it anything for a second and a half.
 */
class FCampaignMapAir
{
public:
	~FCampaignMapAir() { Close(); }

	/** Once a frame: where the camera looks and from how far, and whether the map is what the player sees and the effects are on. */
	void Tick(UObject* WorldContext, const ACampaignMapActor& Map, const FVector& Focus, float Distance, bool bHeard, double Real);
	void Close();

private:
	struct FMade;
	void Send();
	TFuture<TSharedPtr<FMade, ESPMode::ThreadSafe>> Reading;
	TSharedPtr<FMade, ESPMode::ThreadSafe> Made;
	FBattleStream Stream;
	FMapEar Ear;
	bool bWanted = false, bSent = false, bFailed = false;
	double AskAt = 0.0, Lived = 0.0, LogAt = 20.0, SilentFor = 0.0;
};
