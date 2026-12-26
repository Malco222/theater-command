#pragma once

#include "CoreMinimal.h"

#include "Async/ParallelFor.h"
#include "Campaign/CampaignGround.h"
#include "Campaign/CampaignMapData.h"
#include "Campaign/CampaignTerrain.h"

/**
 * The last touches on the paint of the world's coarse sheet: it is made to meet itself where the world comes round,
 * and its sea to take the colour of the map's own sea along the edge of the map's box. (They stood in
 * ACampaignMapActor::BuildWorld until 25 December 2026, word for word. They are here since the sheet may also be painted
 * before the table asks for it, on a thread of its own: GroundAhead.h, tc.Speed.GroundAhead.)
 */
namespace WorldJoin
{
	/**
	 * A picture or a field that runs right round the world is made to meet itself at the seam: along each row the
	 * two ends are brought to the value half way between them, and the correction dies away over Reach points in
	 * from each end. What is laid by noise (the swell, the grit, the tooth of the slopes) does not otherwise come
	 * round to where it started, and would show as a line down the middle of the Atlantic.
	 */
	inline void MeetAtSeam(TArray<FColor>& Pixels, int32 Wide, int32 High, int32 Reach, bool bAlphaToo)
	{
		if (Wide < Reach * 2 + 2 || Pixels.Num() < Wide * High)
		{
			return;
		}
		for (int32 J = 0; J < High; ++J)
		{
			FColor* Row = Pixels.GetData() + J * Wide;
			const FColor West = Row[0], East = Row[Wide - 1];
			const float Half[4] = { (East.R - West.R) * 0.5f, (East.G - West.G) * 0.5f, (East.B - West.B) * 0.5f, (East.A - West.A) * 0.5f };
			for (int32 K = 0; K < Reach; ++K)
			{
				const float Much = FMath::Square(1.0f - static_cast<float>(K) / Reach);
				auto Shift = [Much](uint8 Was, float By) { return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(Was + By * Much), 0, 255)); };
				FColor& A = Row[K];
				FColor& B = Row[Wide - 1 - K];
				A = FColor(Shift(A.R, Half[0]), Shift(A.G, Half[1]), Shift(A.B, Half[2]), bAlphaToo ? Shift(A.A, Half[3]) : A.A);
				B = FColor(Shift(B.R, -Half[0]), Shift(B.G, -Half[1]), Shift(B.B, -Half[2]), bAlphaToo ? Shift(B.A, -Half[3]) : B.A);
			}
		}
	}

	/** Both touches on a world's sheet just painted. Of the map's own paint only its sea is read: Water, WaterNX, WaterNY and WaterStep. */
	inline void Finish(const FCampaignMapData& Data, const FCampaignGround& Paint, const FCampaignTerrain& WorldTerrain, FCampaignGround& WorldPaint)
	{
		// (the world runs right round: its pictures are made to meet themselves at the seam)
		MeetAtSeam(WorldPaint.Ground, WorldPaint.NX, WorldPaint.NY, 16, true);
		MeetAtSeam(WorldPaint.Tint, WorldPaint.NX, WorldPaint.NY, 16, true);
		MeetAtSeam(WorldPaint.Relief, WorldPaint.NX, WorldPaint.NY, 16, true);
		MeetAtSeam(WorldPaint.Masks, WorldPaint.NX, WorldPaint.NY, 16, true);
		MeetAtSeam(WorldPaint.Cover, WorldPaint.NX, WorldPaint.NY, 16, true);
		MeetAtSeam(WorldPaint.Water, WorldPaint.WaterNX, WorldPaint.WaterNY, 16, true);
		MeetAtSeam(WorldPaint.Surf, WorldPaint.WaterNX, WorldPaint.WaterNY, 16, true);
		if (Paint.WaterNX > 1 && Paint.WaterNY > 1)
		{
			// Along the map's own box the world's sea takes the colour of the map's sea at that edge, dying away over
			// some forty units, so that no line shows in the water where the map's sheet ends.
			const double Reach = 42.0;
			ParallelFor(WorldPaint.WaterNY, [&](int32 J)
			{
				for (int32 I = 0; I < WorldPaint.WaterNX; ++I)
				{
					const double X = WorldTerrain.OriginX + I * WorldPaint.WaterStep, Y = WorldTerrain.OriginY + J * WorldPaint.WaterStep;
					const double EdgeX = FMath::Clamp(X, 0.0, Data.Width), EdgeY = FMath::Clamp(Y, 0.0, Data.Height);
					const double Away = FVector2D::Distance(FVector2D(X, Y), FVector2D(EdgeX, EdgeY));
					if (Away <= 0.0 || Away >= Reach)
					{
						continue; // inside the box (the map's own sea lies there) or too far off to matter
					}
					const int32 EI = FMath::Clamp(FMath::RoundToInt32(EdgeX / Paint.WaterStep), 0, Paint.WaterNX - 1), EJ = FMath::Clamp(FMath::RoundToInt32(EdgeY / Paint.WaterStep), 0, Paint.WaterNY - 1);
					const FColor& Edge = Paint.Water[EJ * Paint.WaterNX + EI];
					FColor& Here = WorldPaint.Water[J * WorldPaint.WaterNX + I];
					const float Much = 1.0f - FMath::SmoothStep(0.0f, static_cast<float>(Reach), static_cast<float>(Away));
					Here = FColor(static_cast<uint8>(FMath::Lerp(static_cast<float>(Here.R), static_cast<float>(Edge.R), Much)),
						static_cast<uint8>(FMath::Lerp(static_cast<float>(Here.G), static_cast<float>(Edge.G), Much)),
						static_cast<uint8>(FMath::Lerp(static_cast<float>(Here.B), static_cast<float>(Edge.B), Much)), Here.A);
				}
			});
		}
	}
}
