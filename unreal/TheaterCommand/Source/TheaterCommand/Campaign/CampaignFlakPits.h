#pragma once

#include "CoreMinimal.h"
#include "Campaign/CampaignMiniatures.h"
#include "Math/RandomStream.h"
#include "Templates/Function.h"

/**
 * (Release 2, tc.Look.FlakRing; Brian, 24 November 2026: "i also don't see any anti aircraft guns around the cities for
 * flak".) A heavy anti-aircraft gun's pit as the campaign map stands it beside a town: a ring of sandbags with the earth
 * banked up outside it and a way in, the gun on its cross-shaped platform, its crew and its shells. Everything is in
 * metres of the real thing, times S (how many of the world's units one of them is drawn). In three parts, so that the
 * works lie with the town's other buildings, the men are drawn only near by, and a gun can be turned by itself.
 */
namespace FlakPits
{
	/** How large a metre of a pit is drawn, in map units, and how far from its middle its ground reaches, in map units (what a pit keeps from its neighbours). */
	constexpr double Metre = 0.31;
	constexpr double Reach = 1.45;
	/** How high the trunnion stands (metres), and how far from it the barrel's mouth is. */
	constexpr double Pivot = 1.8, Barrel = 6.4;

	inline double Toss(uint32 Seed, uint32 Salt)
	{
		uint32 H = (Seed * 2654435761u) ^ (Salt * 2246822519u);
		H ^= H >> 15; H *= 2246822519u; H ^= H >> 13; H *= 3266489917u; H ^= H >> 16;
		return (H >> 8) / 16777216.0;
	}
	inline FLinearColor Shade(const FLinearColor& Of, double By) { return FLinearColor(Of.R * static_cast<float>(By), Of.G * static_cast<float>(By), Of.B * static_cast<float>(By), Of.A); }
	inline FVector Out(double Degrees, double Far, double Up = 0.0)
	{
		const double Angle = FMath::DegreesToRadians(Degrees);
		return FVector(FMath::Cos(Angle) * Far, FMath::Sin(Angle) * Far, Up);
	}

	/** The dice of one pit of a town, and how high its barrel lies at rest (degrees). */
	inline uint32 SeedOf(int32 Town, int32 Pit) { return static_cast<uint32>(Town * 31 + Pit * 7 + 5); }
	inline double RestHeight(uint32 Seed) { return 52.0 + 20.0 * Toss(Seed, 419u); }

	/** The paint of a gun by its country's vehicles, worn paler where hands and weather have been at it, so that it is seen against the floor of its pit. */
	inline FLinearColor Paint(const FLinearColor& Vehicles)
	{
		const float Grey = 0.33f * (Vehicles.R + Vehicles.G + Vehicles.B);
		return FMath::Lerp(Vehicles, FLinearColor(Grey, Grey, Grey) + FLinearColor(0.055f, 0.050f, 0.040f), 0.45f) * 1.45f;
	}

	/** From when to when the guns fire at a raid, as shares of its flight: they open while it comes in, and send the last after it. */
	constexpr double FiresFrom = 0.25, FiresTo = 0.69;
	/** How a round is loaded and fired: the seconds since this gun last fired. A town's guns load to one time, the town's own, and each fires at its turn round the ring and a little late of it, so that no two ever fire as one. */
	inline double Reload(int32 Town) { return FRandomStream(Town * 613 + 11).FRandRange(1.15f, 1.55f); }
	inline double SinceShot(int32 Town, int32 GunNo, int32 Guns, double Now)
	{
		const double Loads = Reload(Town);
		FRandomStream Own(Town * 613 + GunNo * 97 + 11);
		return FMath::Fmod(Now + Loads * ((GunNo + Own.FRandRange(0.0f, 0.4f)) / FMath::Max(Guns, 1)), Loads);
	}
	/** How far its barrel is thrown back so long after a shot, in metres: hard, and slowly run out again. */
	inline double Kick(double Since) { return Since < 0.0 ? 0.0 : 1.9 * FMath::Exp(-5.0 * Since) * FMath::SmoothStep(0.0, 0.03, Since); }
	/** (Brian, 26 December 2026: "during the day raid why aren't the flak guns not doing shooting animations".) How long, in seconds, a shot's flash is seen, its smoke hangs, the dust it throws up lies round the pit, and its shell is seen to climb. */
	constexpr double FlashLasts = 0.20, SmokeLasts = 3.0, DustLasts = 1.6, ShellLasts = 0.34;

	/** The height its floor has to have, for no ground to stand up inside its bags. */
	inline double Level(const FVector& Foot, double S, TFunctionRef<double(const FVector&)> Ground)
	{
		double Floor = Foot.Z;
		// (every 11 degrees round its edge: with half as many a ridge ran in between two of them, 40 cm up through the floor)
		for (int32 K = 0; K < 38; ++K)
		{
			Floor = FMath::Max(Floor, Ground(Foot + Out(K < 32 ? K * 11.25 : K * 60.0, K < 32 ? 3.1 : 1.6) * S));
		}
		return Floor;
	}
	/** Whether a pit would lie on so steep a slope that it stood out of it like a tower. */
	inline bool TooSteep(const FVector& Foot, double S, TFunctionRef<double(const FVector&)> Ground) { return Level(Foot, S, Ground) - Foot.Z > 1.7 * S; }

	/** The earth, the bags, the platform and the shells. Foot: its floor at its middle. Gap: the bearing of the way in, degrees. Ground: how high the ground stands under a place, for the foot of its bank. */
	inline void Works(FMiniatureMesh& Into, const FVector& Foot, double S, double Gap, const FLinearColor& Iron, uint32 Seed, TFunctionRef<double(const FVector&)> Ground)
	{
		const FLinearColor Earth(FColor::FromHex(TEXT("45413A"))), Bag(FColor::FromHex(TEXT("6F6856"))), Floor(FColor::FromHex(TEXT("544C40"))), Crate(FColor::FromHex(TEXT("5A4A32"))), Brass(FColor::FromHex(TEXT("9A7B3C")));
		constexpr int32 Bags = 26;
		// (the ring from one side of the way in round to the other; the bags' tops rise and fall, and no two are of one colour)
		TArray<FVector> Inner, Crest, Lip, Slope, Skirt;
		const double Open = 30.0, Step = (360.0 - Open) / (Bags - 1);
		for (int32 K = 0; K < Bags; ++K)
		{
			const double At = Gap + Open * 0.5 + Step * K, Uneven = Toss(Seed, K + 3u) - 0.5;
			const bool bEnd = K == 0 || K == Bags - 1;
			const double High = bEnd ? 0.5 : 1.12 + (K % 2 ? 0.16 : -0.1) + 0.3 * Uneven;
			Inner.Add(Foot + Out(At, 3.35 + 0.2 * Uneven, 0.0) * S);
			Crest.Add(Foot + Out(At, 3.5 + 0.26 * Uneven, High) * S);
			Lip.Add(Foot + Out(At, 4.15 + 0.5 * Uneven, High - 0.12) * S);
			// (the bank runs down to the ground there is: further out where that falls away, and up into it where it rises)
			FVector Bank = Foot + Out(At, 5.2 + 0.4 * Uneven, bEnd ? 0.25 : 0.62) * S, Toe = Foot + Out(At, 6.5 + 1.5 * (Toss(Seed, K + 71u) - 0.4)) * S;
			Bank.Z = FMath::Max(Bank.Z, Ground(Bank) + 0.15 * S);
			Toe.Z = Ground(Toe) - 0.15 * S;
			Slope.Add(Bank);
			Skirt.Add(Toe);
		}
		for (int32 K = 0; K + 1 < Bags; ++K)
		{
			const FVector Away = Out(Gap + Open * 0.5 + Step * (K + 0.5), 1.0);
			const FColor Sack = Shade(Bag, (K % 3 == 1 ? 0.62 : 0.86) + 0.45 * Toss(Seed, K + 131u)).ToFColor(true), Low = Shade(Bag, 0.36 + 0.24 * Toss(Seed, K + 137u)).ToFColor(true);
			const FColor Bank = Shade(Earth, 0.85 + 0.35 * Toss(Seed, K + 191u)).ToFColor(true), Trod = Shade(Earth, 0.70 + 0.35 * Toss(Seed, K + 193u)).ToFColor(true);
			Into.Quad(Inner[K], Inner[K + 1], Crest[K + 1], Crest[K], -Away + FVector(0.0, 0.0, 0.15), Low);
			Into.Quad(Crest[K], Crest[K + 1], Lip[K + 1], Lip[K], Away * 0.35 + FVector::UpVector + Out(Gap + Step * K + 90.0, K % 2 ? 0.35 : -0.35), Sack);
			Into.Quad(Lip[K], Lip[K + 1], Slope[K + 1], Slope[K], Away * 0.6 + FVector::UpVector, Bank);
			Into.Quad(Slope[K], Slope[K + 1], Skirt[K + 1], Skirt[K], Away * 0.4 + FVector::UpVector, Trod);
		}
		// (the floor, trodden, with the way in worn through the bank)
		Into.Pillar(Foot - FVector(0.0, 0.0, 0.3 * S), 3.45 * S, 3.4 * S, 0.36 * S, Floor, 14);
		{
			const FVector Along = Out(Gap, 1.0), Across = Out(Gap + 90.0, 1.0);
			FVector Left = Foot + (Along * 5.6 - Across * 1.5) * S, Right = Foot + (Along * 5.6 + Across * 1.6) * S;
			Left.Z = Ground(Left) - 0.1 * S;
			Right.Z = Ground(Right) - 0.1 * S;
			Into.Quad(Foot + (Along * 3.0 + Across * 1.0) * S + FVector(0.0, 0.0, 0.05 * S), Foot + (Along * 3.0 - Across * 1.0) * S + FVector(0.0, 0.0, 0.05 * S), Left, Right, FVector::UpVector + Along * 0.2, Shade(Earth, 0.95).ToFColor(true));
		}
		// The platform: four arms, and the column the gun turns on.
		Into.Box(Foot + FVector(0.0, 0.0, 0.22 * S), FVector(5.4, 0.46, 0.3) * S, Shade(Iron, 0.8), Gap + 45.0);
		Into.Box(Foot + FVector(0.0, 0.0, 0.22 * S), FVector(0.46, 5.4, 0.3) * S, Shade(Iron, 0.8), Gap + 45.0);
		Into.Pillar(Foot + FVector(0.0, 0.0, 0.3 * S), 0.72 * S, 0.40 * S, (Pivot - 0.45) * S, Iron, 7);
		// Its shells in their boxes against the bags, and the empty cases thrown out by the way in.
		for (int32 K = 0; K < 3; ++K)
		{
			const double At = Gap + 118.0 + 62.0 * K + 14.0 * Toss(Seed, 211u + K);
			Into.Box(Foot + Out(At, 2.85, 0.32) * S, FVector(0.62, 1.15, 0.55) * S, Shade(Crate, 0.8 + 0.4 * Toss(Seed, 223u + K)), At);
		}
		for (int32 K = 0; K < 4; ++K)
		{
			const FVector At = Foot + Out(Gap + 17.0 + 5.0 * K, 4.6 + 0.75 * (K % 3), 0.32) * S;
			Into.Limb(At, At + Out(360.0 * Toss(Seed, 239u + K), 0.85) * S, 0.12 * S, 0.12 * S, Brass, 4, false);
		}
	}

	/** One of the crew. Facing in degrees; Doing: 0 stands, 1 holds a shell before him, 2 an arm up, 3 glasses at his eyes, 4 kneels. */
	inline void Man(FMiniatureMesh& Into, const FVector& Foot, double S, double Facing, const TArray<FLinearColor>& Kit, int32 Doing)
	{
		auto Wears = [&Kit](int32 K, const TCHAR* Else) { return Kit.IsValidIndex(K) ? Kit[K] : FLinearColor(FColor::FromHex(Else)); };
		const FLinearColor Tunic = Wears(0, TEXT("807A56")), Trousers = Wears(1, TEXT("6E6A50")), Helmet = Wears(5, TEXT("4B4F45")), Skin(FColor::FromHex(TEXT("B98A6A")));
		const FVector Ahead = Out(Facing, 1.0), Side = Out(Facing + 90.0, 1.0), Up(0.0, 0.0, 1.0);
		auto At = [&](double Forward, double Right, double High) { return Foot + (Ahead * Forward + Side * Right + Up * High) * S; };
		const double Low = Doing == 4 ? 0.42 : 0.0; // (kneeling, the whole of him is lower)
		const double Hip = 0.92 - Low, Neck = 1.5 - Low;
		Into.Limb(At(Low > 0.0 ? -0.35 : 0.05, -0.17, 0.0), At(0.0, -0.12, Hip), 0.12 * S, 0.14 * S, Trousers, 4, false);
		Into.Limb(At(Low > 0.0 ? 0.3 : -0.1, 0.17, 0.0), At(0.0, 0.12, Hip), 0.12 * S, 0.14 * S, Trousers, 4, false);
		Into.Limb(At(0.0, 0.0, Hip - 0.08), At(0.05, 0.0, Neck), 0.23 * S, 0.27 * S, Tunic, 5, true);
		Into.Ball(At(0.08, 0.0, Neck + 0.17), FVector(0.27, 0.27, 0.3) * S, Skin, 3, 5);
		Into.Pillar(At(0.06, 0.0, Neck + 0.2), 0.24 * S, 0.09 * S, 0.19 * S, Helmet, 6);
		for (const double Hand : { -1.0, 1.0 })
		{
			const bool bHigh = Doing == 2 && Hand > 0.0;
			const FVector Reaches = Doing == 1 ? At(0.52, 0.16 * Hand, Neck - 0.32) : bHigh ? At(0.2, 0.34, Neck + 0.62) : Doing == 3 ? At(0.24, 0.12 * Hand, Neck + 0.2) : Doing == 4 ? At(0.5, 0.2 * Hand, Neck - 0.4) : At(0.12, 0.32 * Hand, Neck - 0.62);
			Into.Limb(At(0.03, 0.27 * Hand, Neck - 0.1), Reaches, 0.09 * S, 0.075 * S, Tunic, 4, false);
		}
		if (Doing == 1)
		{
			Into.Limb(At(0.52, -0.5, Neck - 0.36), At(0.52, 0.3, Neck - 0.28), 0.11 * S, 0.11 * S, FLinearColor(FColor::FromHex(TEXT("9A7B3C"))), 5, false);
			Into.Limb(At(0.52, 0.3, Neck - 0.28), At(0.52, 0.62, Neck - 0.25), 0.10 * S, 0.01 * S, FLinearColor(FColor::FromHex(TEXT("4A4B45"))), 5, false);
		}
	}

	/** Its crew but for the two who lay it. Bearing: the way the barrel points at rest, degrees. */
	inline void Crew(FMiniatureMesh& Into, const FVector& Foot, double S, double Bearing, const TArray<FLinearColor>& Kit, uint32 Seed)
	{
		const FVector Floor = Foot + FVector(0.0, 0.0, 0.06 * S);
		auto Loose = [Seed](uint32 Salt) { return 16.0 * (Toss(Seed, Salt) - 0.5); };
		// (two who load, behind the breech; one who gives the word; one with glasses, up on the bank)
		Man(Into, Floor + Out(Bearing + 164.0 + Loose(311u), 2.35) * S, S, Bearing - 8.0, Kit, 1);
		Man(Into, Floor + Out(Bearing + 208.0 + Loose(313u), 2.75) * S, S, Bearing + 30.0, Kit, 1);
		Man(Into, Floor + Out(Bearing + 128.0 + Loose(317u), 2.85) * S, S, Bearing + 10.0, Kit, 2);
		Man(Into, Foot + Out(Bearing + 52.0 + 3.0 * Loose(331u), 4.55, 0.92) * S, S, Bearing + 40.0 * (Toss(Seed, 337u) - 0.5), Kit, 3);
	}

	/** The two who lay it, kneeling at its wheels, one either side: they go round with it. About the foot of its trunnion at the origin, the gun toward +X. */
	inline void Layers(FMiniatureMesh& Into, double S, const TArray<FLinearColor>& Kit)
	{
		const FVector Floor(0.0, 0.0, (0.06 - Pivot) * S);
		Man(Into, Floor + Out(84.0, 1.35) * S, S, 276.0, Kit, 4);
		Man(Into, Floor + Out(-84.0, 1.35) * S, S, 84.0, Kit, 4);
	}

	/** The part that turns, about its trunnion at the origin, its bore along +X. */
	inline void Gun(FMiniatureMesh& Into, double S, const FLinearColor& Iron)
	{
		auto At = [S](double X, double Y, double Z) { return FVector(X, Y, Z) * S; };
		const FLinearColor Steel = Shade(Iron, 0.72);
		Into.Limb(At(-0.5, 0.0, 0.0), At(2.7, 0.0, 0.0), 0.31 * S, 0.26 * S, Iron, 7, false);
		Into.Limb(At(2.7, 0.0, 0.0), At(Barrel - 0.25, 0.0, 0.0), 0.21 * S, 0.18 * S, Shade(Iron, 1.08), 7, false);
		Into.Limb(At(Barrel - 0.4, 0.0, 0.0), At(Barrel, 0.0, 0.0), 0.25 * S, 0.24 * S, Steel, 7, true);
		Into.Limb(At(-0.35, 0.0, 0.36), At(2.0, 0.0, 0.33), 0.12 * S, 0.12 * S, Steel, 5, true); // (what takes its recoil, over the barrel and under it)
		Into.Box(At(0.75, 0.0, -0.3), FVector(2.5, 0.42, 0.26) * S, Shade(Iron, 0.85));
		Into.Box(At(-0.85, 0.0, 0.0), FVector(0.85, 0.62, 0.62) * S, Steel);
		Into.Box(At(-1.55, 0.36, -0.1), FVector(1.0, 0.3, 0.1) * S, Shade(Iron, 0.9)); // (the tray a shell is laid on)
		for (const double Side : { -1.0, 1.0 })
		{
			Into.Box(At(0.0, 0.5 * Side, -0.15), FVector(0.7, 0.14, 0.95) * S, Shade(Iron, 0.9)); // (the cheeks it lies between)
		}
	}
}
