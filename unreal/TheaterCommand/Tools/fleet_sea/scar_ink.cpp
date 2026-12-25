#include "scar_ink.h"

#include "../ship_grit/chip.h"

namespace ScarInk
{
	void Lay(const float (&At)[3], const float (&Face)[3], float (&Paint)[3], float (&Finish)[2], int Kind, float Pixel, int Piece, const std::vector<ShipScarCore::Four>& Scars)
	{
		using Chip::float3;
		Chip::ShipGritFns Ink;
		const float3 P(At[0], At[1], At[2]), N(Face[0], Face[1], Face[2]);
		float3 Met(0.0f, 0.0f, 1000.0f), Left;
		for (const ShipScarCore::Four& Scar : Scars)
		{
			Met = Ink.Struck(P, N, static_cast<float>(Piece), float3(Scar.X, Scar.Y, Scar.Z), Scar.W, Met);
		}
		const float3 Out = Ink.Scarred(P, N, float3(Paint[0], Paint[1], Paint[2]), static_cast<float>(Kind), Pixel, Met, float3(Finish[0], Finish[1], 0.0f), Left);
		Paint[0] = Out.x;
		Paint[1] = Out.y;
		Paint[2] = Out.z;
		Finish[0] = Left.x;
		Finish[1] = Left.y;
	}
}
