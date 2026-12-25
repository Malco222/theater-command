#pragma once

#include "CoreMinimal.h"
#include "Battle/CardGround.h"

/** What a machine on a unit's card stands before, in the engine's terms (Battle/CardGround; Campaign/CampaignCardGround.cpp). */
namespace CardStudio
{
	/** A model's, whatever the switches say: a sky for what flies, a sea for a ship, a field for any other machine; none for a man,
	 * a town's work or a raid's target, which have grounds of their own. Game thread. */
	CardGround::Place PlaceFor(const FString& Model);
	/** The same with the switches read: none where the studio's black stands. Game thread. */
	CardGround::Place PlaceNow(const FString& Model);
	/** The mud or water close round a machine as she stands on the stage: her points from the stage's middle, her ground GroundZ from
	 * it. Any thread. */
	CardGround::Sheet UnderOf(CardGround::Place Of, const TArray<FVector>& Points, const TArray<int32>& Triangles, double Radius, double GroundZ);
}
