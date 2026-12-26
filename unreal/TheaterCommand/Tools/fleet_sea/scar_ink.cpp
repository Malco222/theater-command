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

	void Plate(const float (&At)[3], const float (&Face)[3], const float (&Foot)[3], float (&Paint)[3], float (&Finish)[2], float (&Lean)[3], int Kind, int Piece, const ShipPlateCore::Four& Plates, const ShipPlateCore::Four& Strakes)
	{
		using Chip::float3;
		Chip::ShipPlateFns Ink;
		float3 Ends, Bends;
		const float Of = static_cast<float>(Piece);
		const float3 Out = Ink.Plated(float3(At[0] + 5.3f * Of, At[1], At[2]), float3(Face[0], Face[1], Face[2]), float3(Foot[0], Foot[1], Foot[2]), float3(Paint[0], Paint[1], Paint[2]), static_cast<float>(Kind), Of, 0.37f,
			Plates.X, Plates.Y, Plates.Z, Plates.W, Strakes.X, Strakes.Y, Strakes.Z, Strakes.W, Ends, Bends);
		Paint[0] = Out.x;
		Paint[1] = Out.y;
		Paint[2] = Out.z;
		Finish[0] = Ends.x;
		Finish[1] = Ends.y;
		Lean[0] = Bends.x;
		Lean[1] = Bends.y;
		Lean[2] = Bends.z;
	}

	void Sea(const float (&At)[3], const float (&Face)[3], const float (&Sun)[3], float (&Paint)[3], float (&Finish)[2], float (&Gives)[3], int Kind, float Pixel, float HalfLong, const ShipSeaCore::Four& Light, const ShipSeaCore::Four& Glow, float Now)
	{
		using Chip::float3;
		Chip::ShipSeaFns Ink;
		const float3 P(At[0], At[1], At[2]), N(Face[0], Face[1], Face[2]), S(Sun[0], Sun[1], Sun[2]);
		const float Near = Ink.Near(Pixel);
		Gives[0] = Gives[1] = Gives[2] = 0.0f;
		if (Near <= 0.0f || Kind == 0) { return; }
		float3 Left;
		const float3 Out = Ink.Soaked(float3(Paint[0], Paint[1], Paint[2]), Near * Ink.Wet(P, static_cast<float>(Kind), HalfLong, Now, Pixel), float3(Finish[0], Finish[1], 0.0f), Left);
		const float On = Near * Ink.Thrown(P, N, S, static_cast<float>(Kind), Glow.W, Light.W, Now, Pixel), Down = Near * Ink.Glows(P, N, static_cast<float>(Kind), Glow.W, Light.W);
		Paint[0] = Out.x;
		Paint[1] = Out.y;
		Paint[2] = Out.z;
		Finish[0] = Left.x;
		Finish[1] = Left.y;
		Gives[0] = Light.X * On + Glow.X * Down;
		Gives[1] = Light.Y * On + Glow.Y * Down;
		Gives[2] = Light.Z * On + Glow.Z * Down;
	}
}
