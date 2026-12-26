#include "Campaign/CampaignMapActor.h"

#include <vector>

#include "Async/ParallelFor.h"
#include "Campaign/BigWorks.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/CampaignWorksBuilder.h"
#include "Campaign/MapSeats.h"
#include "Campaign/MapTowns.h"
#include "Campaign/TheaterSpeed.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProceduralMeshComponent.h"
#include "TheaterCommand.h"

/*
 * (Release 2, THE SHIPYARDS AND THE AIRFIELDS. The faults M1, M2 and M3 of the MacBook Air's pictures of 25 December 2026:
 * a shipyard built across the runways south of London, Kent's airfield out over the sea like a sheet of card, and one
 * north of Rome half inside a hill.)
 *
 * With "tc.Map.TrueSeats" at 1, as it comes, each has a place of its own (Campaign/MapSeats.h, with its cloud test in
 * Tools/true_seats): the shipyard on its province's shore, the airfield on dry and level ground clear of it. Both are built
 * here, in a mesh of their own, and wear the towns' sheet where there is one:
 *   - an airfield lies level at the height of the highest ground under it, and its grass runs down in a bank to the land
 *     round it; its runways are concrete slabs, patched and blackened where the wheels come down.
 *   - a shipyard stands on a quay; its slips run down from it into the water, with a hull in frame, in plate or nearly
 *     ready on each, in their staging.
 * ShowBuildings calls SeatWorks and then StandSeats before it stands the rest of a province's works, which keep off them.
 * A place is found once and kept while the town and its factories stay as they are. "tc.Map.TrueSeats 0", or
 * -TheaterTrueSeats=0, puts both back where they were and as they were. Looks only: no rule reads it.
 */

namespace
{
	TAutoConsoleVariable<int32> CVarTrueSeats(
		TEXT("tc.Map.TrueSeats"), 1,
		TEXT("1: the campaign map's shipyards stand at the water's edge and its airfields on dry, level ground of their own, clear of each other. 0: as before, by one point each. The works are stood again when it is turned (also -TheaterTrueSeats=0)."));

	using EStrip = TheaterMapTowns::EStrip;

	/** A thing's own frame on the table: a place so far along it, across it and up, in its unit. */
	struct FSeatFrame
	{
		FVector At, Along, Across;
		double Unit;
		FSeatFrame(const FVector& InAt, double Turn, double InUnit)
			: At(InAt), Along(FMath::Cos(FMath::DegreesToRadians(Turn)), FMath::Sin(FMath::DegreesToRadians(Turn)), 0.0), Across(-Along.Y, Along.X, 0.0), Unit(InUnit)
		{
		}
		FVector On(double A, double B, double Up) const { return At + (Along * A + Across * B + FVector(0.0, 0.0, Up)) * Unit; }
		FVector Way(double A, double B, double Up) const { return (Along * A + Across * B + FVector(0.0, 0.0, Up)) * Unit; }
	};

	FColor Toned(const FColor& Ink, double Light)
	{
		auto One = [Light](uint8 Part) { return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(static_cast<double>(Part) * Light), 0, 255)); };
		FColor Out = Ink;
		Out.R = One(Ink.R);
		Out.G = One(Ink.G);
		Out.B = One(Ink.B);
		return Out;
	}
	FColor Blend(const FColor& From, const FColor& To, double Much)
	{
		auto One = [Much](uint8 A, uint8 B) { return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(static_cast<double>(A) + (static_cast<double>(B) - static_cast<double>(A)) * Much), 0, 255)); };
		FColor Out = From;
		Out.R = One(From.R, To.R);
		Out.G = One(From.G, To.G);
		Out.B = One(From.B, To.B);
		return Out;
	}

	/** Turns a face just laid from one ink to one for each of its corners. */
	void Shade(FMiniatureMesh& Model, const FColor& A, const FColor& B, const FColor& C, const FColor& D)
	{
		const int32 First = Model.Colors.Num() - 4;
		Model.Colors[First] = A;
		Model.Colors[First + 1] = B;
		Model.Colors[First + 2] = C;
		Model.Colors[First + 3] = D;
	}

	/** A row of concrete slabs from one place to another, no two of one tone, black with rubber a little way in from both its ends. */
	void LayRunway(FWorksBuilder& Set, const FSeatFrame& Frame, const FVector2D& From, const FVector2D& To, double Wide, double Up, FRandomStream& Random, const FColor& Slab, bool bRubber, EStrip Wears)
	{
		const FVector2D Whole = To - From;
		const double Long = FMath::Sqrt(Whole.X * Whole.X + Whole.Y * Whole.Y);
		const FVector2D Way = Whole * (1.0 / Long), Side(-Way.Y * Wide * 0.5, Way.X * Wide * 0.5);
		const int32 Slabs = FMath::Max(FMath::RoundToInt32(Long / 0.26), 2);
		for (int32 K = 0; K < Slabs; ++K)
		{
			const double Start = Long * K / Slabs, End = Long * (K + 1) / Slabs, FromEnd = FMath::Min(Start, Long - End);
			for (int32 Half = 0; Half < 2; ++Half)
			{
				const FVector2D A = From + Way * Start + Side * (Half - 1.0), B = From + Way * End + Side * (Half - 1.0), Over = Side * 1.0;
				// (a slab in seven or so is a patch, newer or blacker than the rest)
				const double Patch = Random.FRand() < 0.14f ? (Random.FRand() < 0.5f ? 0.8 : 1.14) : 1.0;
				const FColor Ink = Toned(Slab, Patch * Random.FRandRange(0.9f, 1.07f));
				Set.Quad(Frame.On(A.X, A.Y, Up), Frame.On(B.X, B.Y, Up), Frame.On(B.X + Over.X, B.Y + Over.Y, Up), Frame.On(A.X + Over.X, A.Y + Over.Y, Up), FVector::UpVector, Ink, Wears);
				if (bRubber && FromEnd > 0.2 && FromEnd < 1.0)
				{
					// (black along the middle, where the wheels come down)
					const FColor Black = Toned(Ink, 0.62 + 0.3 * FromEnd);
					Shade(Set.Into, Half == 0 ? Ink : Black, Half == 0 ? Ink : Black, Half == 0 ? Black : Ink, Half == 0 ? Black : Ink);
				}
			}
		}
	}

	/** A hangar: a round roof on low walls, in the dull bands of its camouflage, open toward the runway (the way of -across). */
	void StandHangar(FWorksBuilder& Set, const FSeatFrame& Frame, double A, double B, FRandomStream& Random)
	{
		constexpr int32 Bays = 6;
		const double Half = 0.35, Deep = 0.275, Wall = 0.1, Rise = 0.17;
		const FColor Bands[3] = { Set.Paint(TEXT("5A5E4C"), 0.9f), Set.Paint(TEXT("4A4739"), 0.9f), Set.Paint(TEXT("6B6049"), 0.9f) };
		const FColor Front = Set.Paint(TEXT("66645A"), 0.85f), Dark = Set.Paint(TEXT("1D1C1A")), Leaf = Set.Paint(TEXT("56594E"), 0.85f);
		auto Arch = [&](int32 K, double Out) -> FVector
		{
			const double Angle = PI * (1.0 - static_cast<double>(K) / Bays);
			return Frame.On(A + Half * FMath::Cos(Angle), B + Out, Wall + Rise * FMath::Sin(Angle));
		};
		const int32 First = FMath::FloorToInt32(Random.FRand() * 3.0f);
		for (int32 K = 0; K < Bays; ++K)
		{
			const FVector P = Arch(K, -Deep), Q = Arch(K + 1, -Deep), R = Arch(K + 1, Deep), S = Arch(K, Deep), Half1 = (P + S) * 0.5, Half2 = (Q + R) * 0.5;
			const double Angle = PI * (1.0 - (K + 0.5) / Bays);
			const FVector Out = Frame.Along * (FMath::Cos(Angle) * Rise) + FVector(0.0, 0.0, FMath::Sin(Angle) * Half);
			Set.Quad(P, Q, Half2, Half1, Out, Bands[(First + K / 2) % 3]);
			Set.Quad(Half1, Half2, R, S, Out, Bands[(First + K / 2 + (K % 2 == 0 ? 1 : 2)) % 3]);
			// (its two ends, down to the ground)
			for (const double End : { -Deep, Deep })
			{
				const double X0 = Half * FMath::Cos(PI * (1.0 - static_cast<double>(K) / Bays)), X1 = Half * FMath::Cos(PI * (1.0 - static_cast<double>(K + 1) / Bays));
				Set.Quad(Frame.On(A + X0, B + End, 0.0), Frame.On(A + X1, B + End, 0.0), Arch(K + 1, End), Arch(K, End), Frame.Across * End, Front);
			}
		}
		for (const double Side : { -1.0, 1.0 })
		{
			Set.Quad(Frame.On(A + Side * Half, B - Deep, 0.0), Frame.On(A + Side * Half, B + Deep, 0.0), Frame.On(A + Side * Half, B + Deep, Wall), Frame.On(A + Side * Half, B - Deep, Wall), Frame.Along * Side, Leaf);
		}
		// (its doors stand open: the dark inside, and a leaf run back to either side)
		const double Open = 0.17 + 0.07 * Random.FRand();
		Set.Quad(Frame.On(A - Open, B - Deep - 0.006, 0.0), Frame.On(A + Open, B - Deep - 0.006, 0.0), Frame.On(A + Open, B - Deep - 0.006, 0.17), Frame.On(A - Open, B - Deep - 0.006, 0.17), -Frame.Across, Dark);
		for (const double Side : { -1.0, 1.0 })
		{
			const double Near = FMath::Min(Side * Open, Side * 0.31), Far = FMath::Max(Side * Open, Side * 0.31);
			Set.Solid(Frame.On(A + Near, B - Deep - 0.03, 0.0), Frame.Way(Far - Near, 0.0, 0.0), Frame.Way(0.0, 0.03, 0.0), Frame.Way(0.0, 0.0, 0.17), Leaf);
		}
	}

	/** A lorry or a fuel bowser, no more than a cab and what it carries. */
	void StandLorry(FWorksBuilder& Set, const FSeatFrame& Frame, double A, double B, double Turned, bool bBowser)
	{
		const FSeatFrame Own(Frame.On(A, B, 0.0), FMath::RadiansToDegrees(FMath::Atan2(Frame.Along.Y, Frame.Along.X)) + Turned, Frame.Unit);
		const FColor Drab = Set.Paint(TEXT("4B4C38")), Load = Set.Paint(bBowser ? TEXT("5E5F55") : TEXT("5A5138"));
		Set.Solid(Own.On(0.03, -0.028, 0.012), Own.Way(0.045, 0.0, 0.0), Own.Way(0.0, 0.056, 0.0), Own.Way(0.0, 0.0, 0.056), Drab);
		Set.Solid(Own.On(-0.09, -0.03, 0.016), Own.Way(0.115, 0.0, 0.0), Own.Way(0.0, 0.06, 0.0), Own.Way(0.0, 0.0, bBowser ? 0.05 : 0.066), Load);
	}

	/**
	 * An airfield, by its size: a landing ground is a mown strip with a hut and a windsock; an airfield has a runway and
	 * hangars; an air base a second runway, a track round it and a control tower; and the greatest a third runway. Its
	 * grass lies level with Frame's place; Below says how high the land is at a place on the table. Flat takes the ground of
	 * it, Set what stands there.
	 */
	void LayAirfield(FWorksBuilder& Flat, FWorksBuilder& Set, const FSeatFrame& Frame, int32 Size, const FColor& Grass, int32 Seed, TFunctionRef<double(const FVector&)> Below)
	{
		FRandomStream Random(Seed * 131 + 7);
		const double Long = TheaterMapSeats::FieldLong(Size), Wide = TheaterMapSeats::FieldWide(Size);
		const double HalfLong = Long * 0.53, HalfWide = Wide * 0.55;
		const FColor Earth = Set.Paint(TEXT("6A5A42"), 0.8f), Concrete = Set.Paint(TEXT("A5A49A"), 0.95f), Old = Set.Paint(TEXT("7E7C74"), 0.9f), Cinder = Set.Paint(TEXT("4F4A42"), 0.85f);
		// ---- The grass: a rounded, ragged field, worn to the earth in places, with a bank down to the land.
		constexpr int32 Longs = 18, Wides = 12;
		const double Phase = Random.FRandRange(0.0f, 6.0f);
		auto Worn = [Phase](double A, double B) { return 0.5 + 0.28 * FMath::Sin(2.3 * A + Phase) * FMath::Cos(3.1 * B - Phase) + 0.22 * FMath::Sin(4.7 * A - 3.9 * B + 2.0 * Phase); };
		int32 Points[Longs + 1][Wides + 1];
		for (int32 I = 0; I <= Longs; ++I)
		{
			for (int32 J = 0; J <= Wides; ++J)
			{
				const double U = 2.0 * I / Longs - 1.0, V = 2.0 * J / Wides - 1.0, Out = FMath::Max(FMath::Abs(U), FMath::Abs(V));
				const double Round = Out > 1.0e-6 ? Out / FMath::Pow(FMath::Pow(FMath::Abs(U), 3.2) + FMath::Pow(FMath::Abs(V), 3.2), 1.0 / 3.2) : 1.0;
				// (its rim uneven, but for the corners, which are nearly straight as they are)
				const bool bCorner = (I == 0 || I == Longs) && (J == 0 || J == Wides);
				const double Ragged = bCorner ? 1.03 : Out > 0.99 ? Random.FRandRange(0.97f, 1.02f) : 1.0;
				const double A = U * Round * Ragged * HalfLong, B = V * Round * Ragged * HalfWide;
				// (most where men and machines go: before the hangars and along the parked aircraft)
				const double Trodden = FMath::Clamp(1.1 * (Worn(A, B) - 0.66) + (Out < 0.9 && FMath::Abs(V) > 0.35 ? 0.1 : 0.0), 0.0, 0.45);
				// (and mown in long bands, one lighter, one darker)
				Points[I][J] = Flat.Point(Frame.On(A, B, 0.0), FVector::UpVector, Toned(Blend(Grass, Earth, Trodden), (J % 2 == 0 ? 0.92 : 1.05) * Random.FRandRange(0.9f, 1.08f)));
			}
		}
		for (int32 I = 0; I < Longs; ++I)
		{
			for (int32 J = 0; J < Wides; ++J)
			{
				Flat.Between(Points[I][J], Points[I + 1][J], Points[I + 1][J + 1]);
				Flat.Between(Points[I][J], Points[I + 1][J + 1], Points[I][J + 1]);
			}
		}
		{
			TArray<int32> Rim, Lip, Waist, Feet; // (round the edge of the field: its own points, the bank's upper ones, those half way down, and its feet)
			for (int32 I = 0; I < Longs; ++I) { Rim.Add(Points[I][0]); }
			for (int32 J = 0; J < Wides; ++J) { Rim.Add(Points[Longs][J]); }
			for (int32 I = Longs; I > 0; --I) { Rim.Add(Points[I][Wides]); }
			for (int32 J = Wides; J > 0; --J) { Rim.Add(Points[0][J]); }
			const int32 Around = Rim.Num();
			TArray<double> Drops; // (how far the land lies under each place of it)
			auto Outward = [&Frame](const FVector& Edge) { return FVector(Edge.X - Frame.At.X, Edge.Y - Frame.At.Y, 0.0).GetSafeNormal(); };
			for (const int32 Each : Rim)
			{
				const FVector Edge = Flat.Into.Vertices[Each];
				Drops.Add(FMath::Clamp(Edge.Z - Below(Edge + Outward(Edge) * 6.0), 0.0, 22.0));
			}
			for (int32 Pass = 0; Pass < 5; ++Pass)
			{
				// (evened along the rim, so that no two of its feet change places)
				const TArray<double> Uneven = Drops;
				for (int32 K = 0; K < Around; ++K)
				{
					Drops[K] = (Uneven[(K + Around - 1) % Around] + 2.0 * Uneven[K] + Uneven[(K + 1) % Around]) * 0.25;
				}
			}
			for (int32 K = 0; K < Around; ++K)
			{
				// (twice as far out as it is high, and a little more; its foot uneven)
				const FVector Edge = Flat.Into.Vertices[Rim[K]], Out = Outward(Edge);
				const double Away = (2.5 + 1.9 * Drops[K]) * Random.FRandRange(0.92f, 1.1f);
				FVector Foot = Edge + Out * Away;
				Foot.Z = FMath::Min(Below(Foot), Edge.Z) - 0.6;
				// (of the field's own colour, turning to the land's; half as steep to the light as it is, as grass is)
				const FVector Facing = (Out * (Edge.Z - Foot.Z) + FVector(0.0, 0.0, Away)).GetSafeNormal() + FVector::UpVector * 0.8;
				const double Tone = 0.8 + 0.36 * Worn(0.6 * Edge.X / Frame.Unit, 0.6 * Edge.Y / Frame.Unit);
				Lip.Add(Flat.Point(Edge, Facing, Toned(Grass, 0.98)));
				Waist.Add(Flat.Point(FMath::Lerp(Edge, Foot, 0.5), Facing, Toned(Blend(Grass, Earth, 0.15), Tone * Random.FRandRange(0.92f, 1.06f))));
				Feet.Add(Flat.Point(Foot, Facing, Toned(Blend(Grass, Earth, 0.3), 0.9 * Tone)));
			}
			for (int32 K = 0; K < Around; ++K)
			{
				const int32 Next = (K + 1) % Around;
				Flat.Between(Lip[K], Waist[K], Waist[Next]);
				Flat.Between(Lip[K], Waist[Next], Lip[Next]);
				Flat.Between(Waist[K], Feet[K], Feet[Next]);
				Flat.Between(Waist[K], Feet[Next], Waist[Next]);
			}
		}
		// ---- The runways, the way round and the standings.
		const int32 Hangars = Size;
		const double HangarAt = Wide * 0.5 - 0.3, Standing = -(Wide * 0.5 - 0.42), Apron = HangarAt - 0.43;
		if (Size == 1)
		{
			LayRunway(Flat, Frame, FVector2D(-(HalfLong - 0.2), 0.0), FVector2D(HalfLong - 0.2, 0.0), 0.3, 0.014, Random, Toned(Blend(Grass, Set.Paint(TEXT("8A8660"), 0.8f), 0.55), 1.0), false, EStrip::Garden);
		}
		else
		{
			// (the earth the aircraft stand on, and the concrete before the hangars with its two ways to the runway)
			LayRunway(Flat, Frame, FVector2D(-0.31 * (Size + 1), Standing), FVector2D(0.31 * (Size + 1), Standing), 0.5, 0.012, Random, Blend(Earth, Cinder, 0.45), false, EStrip::Stone);
			const double Reach = 0.425 * Hangars + 0.05;
			LayRunway(Flat, Frame, FVector2D(-Reach, Apron + 0.2), FVector2D(Reach, Apron + 0.2), 0.42, 0.012, Random, Old, false, EStrip::Stone);
			for (const double Side : { -1.0, 1.0 })
			{
				LayRunway(Flat, Frame, FVector2D(Side * (Reach - 0.12), Apron), FVector2D(Side * (Reach - 0.12), 0.1), 0.15, 0.012, Random, Old, false, EStrip::Stone);
			}
			if (Size >= 3)
			{
				// (the track round the field, but for where the hangars stand)
				constexpr int32 Bends = 30;
				auto Track = [&](int32 K, double Share) -> FVector
				{
					const double Angle = UE_DOUBLE_TWO_PI * K / Bends, C = FMath::Cos(Angle), S = FMath::Sin(Angle);
					return Frame.On((C < 0.0 ? -1.0 : 1.0) * FMath::Pow(FMath::Abs(C), 0.56) * HalfLong * Share, (S < 0.0 ? -1.0 : 1.0) * FMath::Pow(FMath::Abs(S), 0.56) * HalfWide * Share, 0.015);
				};
				for (int32 K = 0; K < Bends; ++K)
				{
					const FVector Middle = (Track(K, 0.86) + Track(K + 1, 0.86)) * 0.5 - Frame.At;
					if (FVector::DotProduct(Middle, Frame.Across) > 0.0 && FMath::Abs(FVector::DotProduct(Middle, Frame.Along)) < (Reach + 0.12) * Frame.Unit)
					{
						continue;
					}
					Flat.Quad(Track(K, 0.9), Track(K + 1, 0.9), Track(K + 1, 0.82), Track(K, 0.82), FVector::UpVector, Toned(Cinder, Random.FRandRange(0.9f, 1.15f)));
				}
				// (the second and the third runway: from beside the hangars out to the far corners, across the first)
				for (int32 Other = 0; Other < Size - 2; ++Other)
				{
					const double Side = Other == 0 ? 1.0 : -1.0, High = Apron - 0.06, Low = -(Wide * 0.5 - 0.17);
					LayRunway(Flat, Frame, FVector2D(Side * 0.1, High), FVector2D(Side * (0.1 + 1.08 * (High - Low)), Low), 0.25, 0.028 + 0.014 * Other, Random, Toned(Concrete, 0.93), true, EStrip::Stone);
				}
			}
			LayRunway(Flat, Frame, FVector2D(-(HalfLong - 0.18), 0.0), FVector2D(HalfLong - 0.18, 0.0), 0.3, 0.058, Random, Concrete, true, EStrip::Stone);
		}
		// ---- What stands on it.
		const FColor Timber = Set.Paint(TEXT("5C4A34"), 0.85f), Felt = Set.Paint(TEXT("3A3632"), 0.85f);
		for (int32 Hangar = 0; Hangar < Hangars; ++Hangar)
		{
			const double A = (Hangar - (Hangars - 1) * 0.5) * 0.85;
			if (Size > 1)
			{
				StandHangar(Set, Frame, A, HangarAt, Random);
				continue;
			}
			// (a landing ground's: a long hut under a felt roof)
			const double Half = 0.21, Deep = 0.12, Wall = 0.1, Ridge = 0.17;
			Set.Solid(Frame.On(A - Half, HangarAt - Deep, 0.0), Frame.Way(2.0 * Half, 0.0, 0.0), Frame.Way(0.0, 2.0 * Deep, 0.0), Frame.Way(0.0, 0.0, Wall), Timber, false);
			for (const double Side : { -1.0, 1.0 })
			{
				Set.Quad(Frame.On(A - Half - 0.02, HangarAt + Side * (Deep + 0.02), Wall), Frame.On(A + Half + 0.02, HangarAt + Side * (Deep + 0.02), Wall), Frame.On(A + Half + 0.02, HangarAt, Ridge), Frame.On(A - Half - 0.02, HangarAt, Ridge), Frame.Across * (Side * (Ridge - Wall)) + FVector(0.0, 0.0, Deep), Felt, EStrip::Slates);
				const FVector Top = Frame.On(A + Side * Half, HangarAt, Ridge);
				Set.Quad(Frame.On(A + Side * Half, HangarAt - Deep, Wall), Frame.On(A + Side * Half, HangarAt + Deep, Wall), Top, Top, Frame.Along * Side, Timber);
			}
		}
		if (Size >= 3)
		{
			// The control tower: two storeys, a glazed watch room and a mast.
			const double A = -(Long * 0.5 - 0.42), B = HangarAt - 0.02;
			const FColor Plaster = Set.Paint(TEXT("8E8776"), 0.8f), Glass = Set.Paint(TEXT("4E5E62"), 0.8f);
			Set.Solid(Frame.On(A - 0.14, B - 0.12, 0.0), Frame.Way(0.28, 0.0, 0.0), Frame.Way(0.0, 0.24, 0.0), Frame.Way(0.0, 0.0, 0.3), Plaster, true, EStrip::House, EStrip::Flat);
			Set.Solid(Frame.On(A - 0.09, B - 0.09, 0.3), Frame.Way(0.18, 0.0, 0.0), Frame.Way(0.0, 0.18, 0.0), Frame.Way(0.0, 0.0, 0.09), Glass, false);
			Set.Solid(Frame.On(A - 0.11, B - 0.11, 0.39), Frame.Way(0.22, 0.0, 0.0), Frame.Way(0.0, 0.22, 0.0), Frame.Way(0.0, 0.0, 0.025), Felt);
			Set.Solid(Frame.On(A + 0.05, B + 0.05, 0.41), Frame.Way(0.014, 0.0, 0.0), Frame.Way(0.0, 0.014, 0.0), Frame.Way(0.0, 0.0, 0.26), Felt);
		}
		if (Size >= 2)
		{
			for (int32 K = 0; K < Size; ++K)
			{
				StandLorry(Set, Frame, (K - (Size - 1) * 0.5) * 0.85 + 0.42 * (Random.FRand() - 0.2), Apron + 0.1 + 0.14 * Random.FRand(), 25.0 * (Random.FRand() - 0.5) + (K % 2 ? 90.0 : 0.0), K % 2 == 0);
			}
		}
		// (the windsock, by the end of the strip)
		{
			const double A = HalfLong * 0.8, B = -HalfWide * 0.62;
			const FColor Sock = Set.Paint(TEXT("B8632A"), 0.9f);
			Set.Solid(Frame.On(A, B, 0.0), Frame.Way(0.018, 0.0, 0.0), Frame.Way(0.0, 0.018, 0.0), Frame.Way(0.0, 0.0, 0.34), Timber);
			Set.Solid(Frame.On(A, B - 0.02, 0.27), Frame.Way(0.2, 0.05, -0.05), Frame.Way(-0.012, 0.048, 0.0), Frame.Way(0.0, 0.0, 0.05), Sock);
		}
	}

	/** Where the head and the foot of a shipyard's slips lie along it, and half its breadth, in its unit. */
	constexpr double SlipHead = -1.12, SlipFoot = 1.2;
	constexpr double YardHalf(int32 Slips) { return Slips * 0.31 + 0.44; }

	/**
	 * A shipyard: a quay at Frame's height with its plating shed, slips that run down from it to the water (Sea, on the
	 * table), a hull on each in its staging, and a crane. Foot is as low as the land under it lies, and High how high the
	 * heads of its slips stand over the quay (in its unit), for the slips to clear the shore under them.
	 */
	void LayShipyard(FWorksBuilder& Set, const FSeatFrame& Frame, int32 Slips, double Sea, double Foot, double High, int32 Seed)
	{
		FRandomStream Random(Seed * 97 + 11);
		const double Unit = Frame.Unit, Half = YardHalf(Slips), Back = -TheaterMapSeats::YardBack / TheaterMapSeats::Unit, Front = 0.12;
		const FColor Quay = Set.Paint(TEXT("8E8F8A"), 0.85f), Stone = Set.Paint(TEXT("6A6963"), 0.8f), Ramp = Set.Paint(TEXT("9A988E"), 0.85f), Weed = Set.Paint(TEXT("4C5142"), 0.85f);
		const FColor RedLead = Set.Paint(TEXT("7E3A28"), 0.85f), Plate = Set.Paint(TEXT("6F787C"), 0.9f), Frames = Set.Paint(TEXT("6E4433"), 0.85f), Deck = Set.Paint(TEXT("6E5C42"), 0.8f);
		const FColor Pole = Set.Paint(TEXT("6B5738"), 0.85f), Girder = Set.Paint(TEXT("3F4448"), 0.9f), Brick = Set.Paint(TEXT("8A5444"), 0.8f), Slate = Set.Paint(TEXT("565452"), 0.75f), Dark = Set.Paint(TEXT("1F1D1B")), Hold = Set.Paint(TEXT("3D2A22"));
		// ---- The quay, its wall down to the water; a pier runs out from it to either side of every slip.
		const double Low = (Sea - Frame.At.Z) / Unit - 0.05, From = SlipHead, To = SlipFoot, Wet = 0.72; // (the foot of a slip lies under the water)
		const double Down = FMath::Max((Frame.At.Z - FMath::Min(Foot, Sea)) / Unit, 0.0) + 0.12;
		// (its paving, no two pieces of one tone)
		auto Pave = [&](double A0, double A1, double B0, double B1)
		{
			Set.Solid(Frame.On(A0, B0, -Down), Frame.Way(A1 - A0, 0.0, 0.0), Frame.Way(0.0, B1 - B0, 0.0), Frame.Way(0.0, 0.0, Down), Quay, false);
			const int32 Longs = FMath::Max(FMath::RoundToInt32((A1 - A0) / 0.45), 1), Wides = FMath::Max(FMath::RoundToInt32((B1 - B0) / 0.5), 1);
			for (int32 I = 0; I < Longs * Wides; ++I)
			{
				const double L = (A1 - A0) / Longs, W = (B1 - B0) / Wides, A = A0 + L * (I / Wides), B = B0 + W * (I % Wides);
				Set.Quad(Frame.On(A, B, 0.0), Frame.On(A + L, B, 0.0), Frame.On(A + L, B + W, 0.0), Frame.On(A, B + W, 0.0), FVector::UpVector, Toned(Quay, Random.FRandRange(0.8f, 1.06f)), EStrip::Paving);
			}
		};
		Pave(Back, From, -Half, Half);
		for (int32 Pier = 0; Pier <= Slips; ++Pier)
		{
			const double B = (Pier - Slips * 0.5) * 0.62;
			Pave(From, Front, Pier == 0 ? -Half : B - 0.08, Pier == Slips ? Half : B + 0.08);
		}
		// ---- The slips and what is built on them.
		auto Lie = [&](double A) { return High + (Low - High) * FMath::Clamp((A - From) / (To - From), 0.0, 1.0); };
		for (int32 Slip = 0; Slip < Slips; ++Slip)
		{
			const double B = (Slip - (Slips - 1) * 0.5) * 0.62;
			Set.Solid(Frame.On(From, B - 0.23, Lie(From) - 0.3), Frame.Way(Wet - From, 0.0, Lie(Wet) - Lie(From)), Frame.Way(0.0, 0.46, 0.0), Frame.Way(0.0, 0.0, 0.3), Ramp);
			Set.Solid(Frame.On(Wet, B - 0.23, Lie(Wet) - 0.16), Frame.Way(To - Wet, 0.0, Lie(To) - Lie(Wet)), Frame.Way(0.0, 0.46, 0.0), Frame.Way(0.0, 0.0, 0.16), Weed);
			// (how far she is: 2 nearly ready to run down, 1 plated to her waterline, 0 in frame. A yard has some of each.)
			const int32 Stage = Slips == 1 ? 1 + (Seed & 1) : (Slip + Seed) % 3;
			// Her hull by its cross-sections, stern to the water: how far along, and her half breadth there.
			static const double Stations[7][2] = { { -1.0, 0.004 }, { -0.86, 0.07 }, { -0.6, 0.128 }, { -0.2, 0.15 }, { 0.25, 0.148 }, { 0.5, 0.12 }, { 0.6, 0.08 } };
			auto Side = [&](int32 K, double Hand, double Up, double Fuller) -> FVector
			{
				const double Sheer = Up > 0.2 ? 0.05 * FMath::Square(FMath::Max(-Stations[K][0] - 0.4, 0.0) / 0.6) : 0.0; // (her bow stands up)
				return Frame.On(Stations[K][0], B + Hand * Stations[K][1] * Fuller, Lie(Stations[K][0]) + 0.035 + Up + Sheer);
			};
			for (int32 K = 0; K < 6; ++K)
			{
				for (const double Hand : { -1.0, 1.0 })
				{
					const FVector Out = Frame.Across * Hand;
					Set.Quad(Side(K, Hand, 0.0, 0.55), Side(K + 1, Hand, 0.0, 0.55), Side(K + 1, Hand, 0.14, 1.0), Side(K, Hand, 0.14, 1.0), Out, Stage == 0 ? Toned(Frames, 0.8) : Toned(RedLead, Random.FRandRange(0.82f, 1.08f)));
					if (Stage == 2 || (Stage == 1 && K >= 2 && K < 5))
					{
						Set.Quad(Side(K, Hand, 0.14, 1.0), Side(K + 1, Hand, 0.14, 1.0), Side(K + 1, Hand, 0.27, 1.02), Side(K, Hand, 0.27, 1.02), Out, Toned(Stage == 2 ? Plate : RedLead, Random.FRandRange(0.8f, 1.08f)));
					}
				}
				const double Decked = Stage == 2 ? 0.27 : 0.12;
				Set.Quad(Side(K, -1.0, Decked, 0.98), Side(K + 1, -1.0, Decked, 0.98), Side(K + 1, 1.0, Decked, 0.98), Side(K, 1.0, Decked, 0.98), FVector::UpVector, Stage == 2 ? Toned(Deck, Random.FRandRange(0.85f, 1.1f)) : Toned(Hold, Random.FRandRange(0.7f, 1.2f)));
			}
			Set.Quad(Side(6, -1.0, 0.0, 0.55), Side(6, 1.0, 0.0, 0.55), Side(6, 1.0, Stage == 2 ? 0.27 : 0.14, 1.0), Side(6, -1.0, Stage == 2 ? 0.27 : 0.14, 1.0), Frame.Along, Stage == 2 ? Plate : RedLead);
			if (Stage < 2)
			{
				// (her frames, standing up out of the plating)
				for (double A = -0.82; A < 0.56; A += 0.115)
				{
					int32 K = 0;
					while (K < 5 && Stations[K + 1][0] < A)
					{
						++K;
					}
					const double Beam = FMath::Lerp(Stations[K][1], Stations[K + 1][1], (A - Stations[K][0]) / (Stations[K + 1][0] - Stations[K][0]));
					for (const double Hand : { -1.0, 1.0 })
					{
						Set.Solid(Frame.On(A, B + Hand * Beam - 0.009, Lie(A) + 0.15), Frame.Way(0.022, 0.0, 0.0), Frame.Way(0.0, 0.018, 0.0), Frame.Way(0.0, 0.0, 0.15), Frames);
					}
				}
			}
			else
			{
				// (her bridge, a funnel, and hatches: she wants her masts and guns yet)
				const double Up = 0.035 + 0.27;
				Set.Solid(Frame.On(-0.42, B - 0.085, Lie(-0.42) + Up), Frame.Way(0.24, 0.0, 0.0), Frame.Way(0.0, 0.17, 0.0), Frame.Way(0.0, 0.0, 0.1), Plate);
				Set.Solid(Frame.On(-0.38, B - 0.06, Lie(-0.38) + Up + 0.1), Frame.Way(0.12, 0.0, 0.0), Frame.Way(0.0, 0.12, 0.0), Frame.Way(0.0, 0.0, 0.08), Toned(Plate, 0.85));
				Set.Solid(Frame.On(-0.08, B - 0.05, Lie(-0.08) + Up), Frame.Way(0.34, 0.0, 0.0), Frame.Way(0.0, 0.1, 0.0), Frame.Way(0.0, 0.0, 0.05), Toned(Plate, 0.9));
				Set.Round(Frame.On(0.02, B, Lie(0.02) + Up + 0.04), 0.036, 0.034, 0.15, Toned(RedLead, 0.9), Dark, 7, false);
			}
			// (her staging: poles to either side, two rows of planks between them)
			for (const double Hand : { -1.0, 1.0 })
			{
				const double Off = B + Hand * 0.205;
				for (int32 K = 0; K < 7; ++K)
				{
					const double A = -0.95 + 0.25 * K;
					Set.Solid(Frame.On(A, Off - 0.008, Lie(A)), Frame.Way(0.016, 0.0, 0.0), Frame.Way(0.0, 0.016, 0.0), Frame.Way(0.0, 0.0, 0.36 + 0.05 * Random.FRand()), Toned(Pole, Random.FRandRange(0.8f, 1.1f)), false);
				}
				for (const double Up : { 0.15, 0.29 })
				{
					const double A0 = -0.95 + 0.25 * FMath::FloorToInt32(Random.FRand() * 2.0f), A1 = 0.55 - 0.25 * FMath::FloorToInt32(Random.FRand() * 2.0f);
					Set.Solid(Frame.On(A0, Off - 0.02, Lie(A0) + Up), Frame.Way(A1 - A0, 0.0, Lie(A1) - Lie(A0)), Frame.Way(0.0, 0.04, 0.0), Frame.Way(0.0, 0.0, 0.012), Pole);
				}
			}
		}
		// ---- The plating shed across the head of the slips, two roofs side by side, and its stack.
		{
			const double A0 = Back + 0.06, A1 = Back + 0.76, Wall = 0.3, Ridge = 0.45, W = Half - 0.1;
			Set.Solid(Frame.On(A0, -W, 0.0), Frame.Way(A1 - A0, 0.0, 0.0), Frame.Way(0.0, 2.0 * W, 0.0), Frame.Way(0.0, 0.0, Wall), Brick, false, EStrip::Works);
			for (int32 Span = 0; Span < 2; ++Span)
			{
				const double S0 = A0 + (A1 - A0) * 0.5 * Span, S1 = S0 + (A1 - A0) * 0.5, M = 0.5 * (S0 + S1);
				Set.Quad(Frame.On(S0, -W, Wall), Frame.On(S0, W, Wall), Frame.On(M, W, Ridge), Frame.On(M, -W, Ridge), Frame.Along * -(Ridge - Wall) + FVector(0.0, 0.0, M - S0), Slate, EStrip::Slates);
				Set.Quad(Frame.On(S1, -W, Wall), Frame.On(S1, W, Wall), Frame.On(M, W, Ridge), Frame.On(M, -W, Ridge), Frame.Along * (Ridge - Wall) + FVector(0.0, 0.0, S1 - M), Toned(Slate, 0.9), EStrip::Slates);
				for (const double Hand : { -1.0, 1.0 })
				{
					const FVector Top = Frame.On(M, Hand * W, Ridge);
					Set.Quad(Frame.On(S0, Hand * W, Wall), Frame.On(S1, Hand * W, Wall), Top, Top, Frame.Across * Hand, Brick);
				}
			}
			for (int32 Slip = 0; Slip < Slips; ++Slip)
			{
				// (a tall door to each slip)
				const double B = (Slip - (Slips - 1) * 0.5) * 0.62;
				Set.Quad(Frame.On(A1 + 0.006, B - 0.13, 0.0), Frame.On(A1 + 0.006, B + 0.13, 0.0), Frame.On(A1 + 0.006, B + 0.13, 0.24), Frame.On(A1 + 0.006, B - 0.13, 0.24), Frame.Along, Dark);
			}
			Set.Round(Frame.On(A0 + 0.12, W - 0.14, 0.0), 0.055, 0.042, 0.95, Brick, Toned(Brick, 0.45), 8, false);
		}
		// ---- The crane: a tower on the quay beside the slips, with its long arm out over them; and stacked plate and timber.
		{
			const double A = -0.42, B = Half - 0.1, Tall = 0.92;
			for (const double X : { -0.055, 0.055 })
			{
				for (const double Y : { -0.055, 0.055 })
				{
					Set.Solid(Frame.On(A + X - 0.01, B + Y - 0.01, 0.0), Frame.Way(-X * 0.5, -Y * 0.5, 0.0) + Frame.Way(0.02, 0.0, 0.0), Frame.Way(0.0, 0.02, 0.0), Frame.Way(-X * 0.4, -Y * 0.4, Tall), Girder, false);
				}
			}
			Set.Solid(Frame.On(A - 0.06, B - 0.05, Tall), Frame.Way(0.12, 0.0, 0.0), Frame.Way(0.0, 0.1, 0.0), Frame.Way(0.0, 0.0, 0.1), Toned(Girder, 1.25));
			const FVector Heel = Frame.On(A - 0.02, B + 0.2, Tall + 0.05), Arm = Frame.Way(0.32, -(1.05 + 0.2 * Slips), 0.12);
			Set.Solid(Heel, Arm, Frame.Way(0.035, 0.0, 0.0), Frame.Way(0.0, 0.0, 0.05), Girder);
			Set.Solid(Frame.On(A - 0.05, B + 0.14, Tall - 0.02), Frame.Way(0.1, 0.0, 0.0), Frame.Way(0.0, 0.1, 0.0), Frame.Way(0.0, 0.0, 0.1), Stone);
			const FVector Tip = Heel + Arm * 0.93;
			Set.Solid(Tip + Frame.Way(0.012, 0.0, -0.42), Frame.Way(0.008, 0.0, 0.0), Frame.Way(0.0, 0.008, 0.0), Frame.Way(0.0, 0.0, 0.42), Dark, false);
			Set.Solid(Tip + Frame.Way(-0.06, -0.05, -0.45), Frame.Way(0.15, 0.0, 0.0), Frame.Way(0.0, 0.1, 0.0), Frame.Way(0.0, 0.0, 0.03), Toned(RedLead, 0.9));
			for (int32 K = 0; K < 4; ++K)
			{
				const double X = -1.2 + 0.24 * K, Y = -Half + 0.05 + 0.03 * Random.FRand();
				Set.Solid(Frame.On(X, Y, 0.0), Frame.Way(0.17, 0.0, 0.0), Frame.Way(0.0, 0.11, 0.0), Frame.Way(0.0, 0.0, 0.035 + 0.05 * Random.FRand()), K % 2 ? Pole : Toned(RedLead, 0.75));
			}
		}
	}
}

bool ACampaignMapActor::TrueSeatsWanted()
{
	static const int32 Said = []
	{
		int32 Word = -1;
		return !FParse::Value(FCommandLine::Get(), TEXT("TheaterTrueSeats="), Word) ? -1 : Word;
	}();
	return Said >= 0 ? Said != 0 : CVarTrueSeats.GetValueOnGameThread() != 0;
}

bool ACampaignMapActor::SeatsTurned() const
{
	return LastWorks.Num() > 0 && SeatsStoodFor != (TrueSeatsWanted() ? (bLandLaid ? 2 : 1) : 0);
}

double ACampaignMapActor::OffSeats(int32 RegionId, const FVector2D& Spot) const
{
	double Off = 1.0e9;
	if (const FIntPoint* const Own = SeatGroundsOf.Find(RegionId))
	{
		for (int32 K = 0; K < Own->Y; ++K)
		{
			Off = FMath::Min(Off, SeatGrounds[Own->X + K].Off(Spot));
		}
	}
	return Off;
}

double ACampaignMapActor::FSeatGround::Off(const FVector2D& Spot) const
{
	const TheaterMapSeats::FWay Way(Turn);
	const FVector2D From = Spot - Middle;
	return TheaterBigWorks::OffYard(From.X * Way.AlongX + From.Y * Way.AlongY, From.X * Way.AcrossX + From.Y * Way.AcrossY, HalfLong, HalfWide);
}

void ACampaignMapActor::SeatRounds(int32 RegionId, TArray<TPair<FVector2D, double>>& Out) const
{
	if (const FIntPoint* const Own = SeatGroundsOf.Find(RegionId))
	{
		for (int32 K = 0; K < Own->Y; ++K)
		{
			const FSeatGround& Each = SeatGrounds[Own->X + K];
			const TheaterMapSeats::FWay Way(Each.Turn);
			const double Ends = FMath::Max(Each.HalfLong - Each.HalfWide, 0.0);
			for (const double Along : { -1.0, 0.0, 1.0 })
			{
				Out.Emplace(Each.Middle + FVector2D(Way.AlongX, Way.AlongY) * (Along * Ends), Each.HalfWide * 1.1);
			}
		}
	}
}

TArray<ACampaignMapActor::FSeatGround> ACampaignMapActor::SeatGroundsNear(const FBox2D& Stretch) const
{
	TArray<FSeatGround> Out;
	for (const FSeatGround& Each : SeatGrounds)
	{
		const double Reach = Each.HalfLong + Each.HalfWide + 1.0;
		if (Each.Middle.X > Stretch.Min.X - Reach && Each.Middle.X < Stretch.Max.X + Reach && Each.Middle.Y > Stretch.Min.Y - Reach && Each.Middle.Y < Stretch.Max.Y + Reach)
		{
			Out.Add(Each);
		}
	}
	return Out;
}

bool ACampaignMapActor::SeatHidesWord(int32 RegionId, const FVector2D& Spot, double HalfLong, double Tall) const
{
	auto On = [this, &Spot, HalfLong, Tall](int32 Id)
	{
		const FIntPoint* const Own = SeatGroundsOf.Find(Id);
		for (int32 K = 0; Own && K < Own->Y; ++K)
		{
			const FSeatGround& Each = SeatGrounds[Own->X + K];
			const TheaterMapSeats::FWay Way(Each.Turn);
			const double Wide = FMath::Abs(Way.AlongX) * Each.HalfLong + FMath::Abs(Way.AcrossX) * Each.HalfWide, Deep = FMath::Abs(Way.AlongY) * Each.HalfLong + FMath::Abs(Way.AcrossY) * Each.HalfWide;
			if (TheaterBigWorks::HidesWord(Spot.X - Each.Middle.X, Spot.Y - Each.Middle.Y, 0.9 * Wide, 0.9 * Deep, HalfLong, Tall, 1.0))
			{
				return true;
			}
		}
		return false;
	};
	return On(RegionId) || (Data.Regions.IsValidIndex(RegionId) && Data.Regions[RegionId].Neighbors.ContainsByPredicate(On));
}

ACampaignMapActor::FFieldRow ACampaignMapActor::FieldRowOf(int32 RegionId) const
{
	FFieldRow Row;
	const FVector2D* const Spot = AirfieldSpots.Find(RegionId);
	const FVector2D* const Lie = AirfieldLie.Find(RegionId);
	if (!Spot || !Lie)
	{
		return Row;
	}
	Row.Wide = 1.5 + 0.3 * Lie->Y;
	const FVector2D* const Level = AirfieldLevels.Find(RegionId);
	if (!Level)
	{
		Row.At = SurfacePoint(Spot->X, Spot->Y, 0.02);
		return Row;
	}
	// On a field laid smaller for want of room its aircraft are smaller too, but not so small that they are lost; as many as
	// it is long enough for. (They stand 0.08 of a field's unit above the place they are measured from: here, on the worn
	// earth just over its grass.)
	const double Share = Level->Y;
	Row.Scale = FMath::Max(Share, 0.62);
	Row.Wide = 2.0 * ((Row.Wide * 0.5 - 0.42) * Share / Row.Scale + 0.42);
	Row.Most = FMath::Clamp(FMath::FloorToInt32((2.9 + 0.45 * Lie->Y) * 0.94 * Share / (0.62 * Row.Scale)), 1, 6);
	Row.At = MapToWorld(Spot->X, Spot->Y, Level->X) - FVector(0.0, 0.0, 0.066 * UnitScale * TheaterMapSeats::FieldUnit * Row.Scale);
	return Row;
}

double ACampaignMapActor::WoodAt(double X, double Y) const
{
	const int32 I = FMath::RoundToInt32(X / Terrain.Cell), J = FMath::RoundToInt32(Y / Terrain.Cell);
	return I >= 0 && J >= 0 && I < Terrain.NX && J < Terrain.NY && Paint.Ground.IsValidIndex(Terrain.Index(I, J)) ? Paint.Ground[Terrain.Index(I, J)].A / 255.0 : 0.0;
}

ACampaignMapActor::FWorksSeats ACampaignMapActor::SeatOf(int32 RegionId, bool bShips, int32 Planes) const
{
	using namespace TheaterMapSeats;
	const FCampaignRegion& Region = Data.Regions[RegionId];
	const FVector2D Middle = Region.Center;
	const double Roofs = TownRadius(RegionId), Spread = TownSpread(RegionId);
	// ---- What already stands round the town: the armies, the towns next door, the public buildings, the quay, the wells.
	std::vector<FPlace> Places;
	std::vector<FBlock> Yards;
	std::vector<FLine> Lines;
	auto Keep = [&Places](const FVector2D& At, double Radius, double Cost) { Places.push_back(FPlace{ At.X, At.Y, Radius, Cost }); };
	auto KeepYard = [this, &Yards](int32 Id)
	{
		const FBigWorksYard* const Works = BigWorksYards.Find(Id);
		if (Works && Works->bStands)
		{
			Yards.push_back(FBlock{ Works->Middle.X, Works->Middle.Y, Works->HalfWide, Works->HalfDeep, 120.0 });
		}
	};
	{
		const FVector2D First = WorldToMap(ArmySpot(RegionId, 0));
		Keep(First, 7.0, 220.0);
		Keep(WorldToMap(ArmySpot(RegionId, 1, 2)), 7.0, 60.0);
		Places.push_back(TheaterBigWorks::BehindFlag(First.X, First.Y));
	}
	KeepYard(RegionId);
	for (const int32 Next : Region.Neighbors)
	{
		if (Data.Regions.IsValidIndex(Next) && FVector2D::DistSquared(Data.Regions[Next].Center, Middle) < 90.0 * 90.0)
		{
			Keep(WorldToMap(ArmySpot(Next, 0)), 6.6, 90.0);
			Keep(Data.Regions[Next].Center, TownRadius(Next) + 1.0, 200.0);
			KeepYard(Next);
		}
	}
	{
		const double Turned = FMath::DegreesToRadians(CivicTurn(RegionId)), Near = CivicNear(RegionId);
		for (const double East : { 1.0, 8.5, 16.0 })
		{
			for (const double South : { 0.0, 7.2 })
			{
				const FVector2D Plot(East, Near + South);
				Keep(Middle + FVector2D(Plot.X * FMath::Cos(Turned) - Plot.Y * FMath::Sin(Turned), Plot.X * FMath::Sin(Turned) + Plot.Y * FMath::Cos(Turned)), 3.4, 45.0);
			}
		}
	}
	if (const FVector2D* const Quay = TownQuays.Find(RegionId))
	{
		Keep(*Quay, 3.6, 70.0);
	}
	if (Region.bOil)
	{
		Keep(Middle + FVector2D(-4.2 * Spread, -2.6 * Spread - 0.5), 2.2, 100.0);
	}
	// ---- The rivers as they are drawn, and the railways out of the town.
	const double Look = Roofs + 50.0;
	for (int32 RiverNo = 0; RiverNo < RiverPaths.Num(); ++RiverNo)
	{
		const TArray<FVector2D>& Drawn = RiverPaths[RiverNo];
		const double Half = RiverBroad.IsValidIndex(RiverNo) ? RiverBroad[RiverNo] : 0.425;
		for (int32 Bend = 0; Bend + 1 < Drawn.Num(); Bend += 2)
		{
			const FVector2D& From = Drawn[Bend];
			const FVector2D& To = Drawn[FMath::Min(Bend + 2, Drawn.Num() - 1)];
			if (FVector2D::DistSquared(From, Middle) < Look * Look)
			{
				Lines.push_back(FLine{ From.X, From.Y, To.X, To.Y, Half + 0.4, 30.0 }); // (a shipyard may lie by a river's mouth)
			}
		}
	}
	const size_t Rivers = Lines.size();
	for (const FLandRail& Rail : Land.Rails)
	{
		if (Rail.A == RegionId || Rail.B == RegionId)
		{
			Lines.push_back(FLine{ Middle.X, Middle.Y, Rail.At.X, Rail.At.Y, 0.6, 45.0 });
		}
	}
	auto Ground = [this](double X, double Y)
	{
		FGround Here;
		Here.High = GroundAt(X, Y);
		Here.Wood = WoodAt(X, Y);
		return Here;
	};
	auto Own = [this, RegionId](double X, double Y) { return Data.FindRegionAt(X, Y) == RegionId; };
	FWorksSeats Out;
	// ---- The shipyard first: a shore is harder to find than a field.
	if (bShips)
	{
		const FYard Yard = SeatYard(Middle.X, Middle.Y, Roofs, Places, Yards, Lines, Ground, Own);
		Out.bYard = Out.bShore = Yard.bStands;
		Out.Yard = FVector2D(Yard.X, Yard.Y);
		Out.YardTurn = Yard.Turn;
		Out.YardLevel = Yard.Base;
		Out.YardFoot = Yard.Foot;
		// (no shore in reach, on a sea too small for the map or behind a neighbour's land: on dry ground beside the town)
		for (double Bearing = 95.0; Bearing < 455.0 && !Out.bYard; Bearing += 30.0)
		{
			const double Rad = FMath::DegreesToRadians(Bearing);
			const FVector2D Way(FMath::Sin(Rad), -FMath::Cos(Rad));
			const FVector2D Spot = Middle + Way * (Roofs + 5.0);
			if (Own(Spot.X, Spot.Y) && Ground(Spot.X, Spot.Y).Dry() && OffBigWorks(RegionId, Spot) > 4.5)
			{
				Out.bYard = true;
				Out.Yard = Spot;
				Out.YardTurn = Bearing;
				Out.YardLevel = Out.YardFoot = Ground(Spot.X, Spot.Y).High;
			}
		}
		if (Out.bYard)
		{
			const FWay Way(Out.YardTurn);
			Lines.push_back(FLine{ Out.Yard.X - Way.AlongX * YardBack, Out.Yard.Y - Way.AlongY * YardBack, Out.Yard.X + Way.AlongX * YardAhead, Out.Yard.Y + Way.AlongY * YardAhead, YardHalfWide + 0.6, 150.0 });
		}
	}
	// ---- The airfield, with room for the largest it may grow to; where there is none, for what it is now.
	if (Planes > 0)
	{
		for (size_t K = 0; K < Rivers; ++K)
		{
			Lines[K].Cost = 90.0;
		}
		FAirfieldSeat Field = SeatField(Middle.X, Middle.Y, Roofs, 4, Places, Yards, Lines, Ground, Own);
		if (Planes < 4 && (Field.Share < 1.0 || Field.Cost > 45.0))
		{
			const FAirfieldSeat Smaller = SeatField(Middle.X, Middle.Y, Roofs, Planes, Places, Yards, Lines, Ground, Own);
			Field = Smaller.Cost + 8.0 < Field.Cost ? Smaller : Field;
		}
		Out.bField = Field.bStands;
		Out.Field = FVector2D(Field.X, Field.Y);
		Out.FieldTurn = Field.Turn;
		Out.FieldShare = Field.Share;
	}
	return Out;
}

bool ACampaignMapActor::SeatWorks(const TArray<FIntVector4>& Works)
{
	SeatsStoodFor = TrueSeatsWanted() ? (bLandLaid ? 2 : 1) : 0;
	if (SeatsStoodFor == 0)
	{
		WorksSeats.Reset();
		return false;
	}
	THEATER_SPEED_SCOPE(SeatWorks);
	const double Began = FPlatformTime::Seconds();
	struct FDue
	{
		int32 Region = 0, Planes = 0;
		bool bShips = false;
		uint32 For = 0;
	};
	TArray<FDue> Due;
	for (int32 Id = 0; Id < Works.Num() && Id < Data.Regions.Num(); ++Id)
	{
		const FIntVector4& Built = Works[Id];
		if (Built.Y <= 0 && Built.W <= 0)
		{
			continue;
		}
		FDue One;
		One.Region = Id;
		// (a port's airfield leaves its shore free for the shipyard that may come)
		One.bShips = Built.Y > 0 || Data.Regions[Id].bPort;
		One.Planes = FMath::Clamp(static_cast<int32>(Built.W), 0, 4);
		// What it was found for: found again when any of it is another.
		One.For = HashCombine(GetTypeHash(SeatsStoodFor + 4 * One.Planes + (One.bShips ? 64 : 0)), HashCombine(GetTypeHash(Data.Regions[Id].Center), GetTypeHash(TownRadius(Id))));
		const FBigWorksYard* const Yard = BigWorksYards.Find(Id);
		if (Yard && Yard->bStands)
		{
			One.For = HashCombine(One.For, HashCombine(GetTypeHash(Yard->Middle), HashCombine(GetTypeHash(Yard->HalfWide), GetTypeHash(Yard->HalfDeep))));
		}
		const FWorksSeats* const Kept = WorksSeats.Find(Id);
		if (!Kept || Kept->For != One.For)
		{
			Due.Add(One);
		}
	}
	if (Due.Num() == 0)
	{
		return true;
	}
	TArray<FWorksSeats> Found;
	Found.SetNum(Due.Num());
	TownRadius(Due[0].Region); // (asked on this thread first: the first asking works all the towns out)
	ParallelFor(Due.Num(), [this, &Due, &Found](int32 K)
	{
		Found[K] = SeatOf(Due[K].Region, Due[K].bShips, Due[K].Planes);
		Found[K].For = Due[K].For;
	});
	int32 Inland = 0, NoRoom = 0;
	for (int32 K = 0; K < Due.Num(); ++K)
	{
		WorksSeats.Add(Due[K].Region, Found[K]);
		Inland += Found[K].bYard && !Found[K].bShore ? 1 : 0;
		NoRoom += Due[K].Planes > 0 && !Found[K].bField ? 1 : 0;
	}
	UE_LOG(LogTheater, Log, TEXT("Seats (tc.Map.TrueSeats): %d provinces' shipyards and airfields seated in %.1f ms; %d ports with no shore in reach, %d islands with no room for an airfield"), Due.Num(), (FPlatformTime::Seconds() - Began) * 1000.0, Inland, NoRoom);
	return true;
}

int32 ACampaignMapActor::StandSeats(const TArray<FIntVector4>& Works, bool bOn)
{
	const TArray<FSeatGround> Before = MoveTemp(SeatGrounds);
	SeatGrounds.Reset();
	SeatGroundsOf.Reset();
	AirfieldLevels.Reset();
	// (the fields' grass and runways by themselves: they throw no shadow, and are the most of it)
	FMiniatureMesh Model, Lying;
	Model.bTrim = Lying.bTrim = TownMaterial != nullptr; // (tc.Map.TrueTowns: they wear the towns' sheet)
	int32 Count = 0;
	for (int32 Id = 0; bOn && Id < Works.Num() && Id < Data.Regions.Num(); ++Id)
	{
		const FIntVector4& Built = Works[Id];
		const FWorksSeats* const Seats = Built.Y > 0 || Built.W > 0 ? WorksSeats.Find(Id) : nullptr;
		if (!Seats)
		{
			continue;
		}
		const double Unit = UnitScale * TheaterMapSeats::Unit;
		const int32 First = SeatGrounds.Num();
		if (Built.Y > 0 && Seats->bYard)
		{
			FWorksBuilder Set{ Model, Unit, 1.0f };
			const int32 Slips = FMath::Clamp(static_cast<int32>(Built.Y), 1, 3);
			const TheaterMapSeats::FWay Way(Seats->YardTurn);
			const FVector2D Off = Seats->Yard + FVector2D(Way.AlongX, Way.AlongY) * TheaterMapSeats::YardAhead;
			// (its slips end in the water; where there is none, on the ground)
			const double Sea = MapToWorld(Off.X, Off.Y, Seats->bShore ? 0.0 : FMath::Min(FMath::Max(static_cast<double>(GroundAt(Off.X, Off.Y)), 0.0), Seats->YardLevel)).Z;
			const FSeatFrame Frame(MapToWorld(Seats->Yard.X, Seats->Yard.Y, Seats->YardLevel + 0.06), Seats->YardTurn, Unit);
			// (the slips run straight from the quay down to the water: so high at their heads that the shore under them stays under)
			double High = 0.035;
			for (int32 K = 0; K <= 8; ++K)
			{
				const double A = SlipHead + 0.2 * K, Left = (SlipFoot - A) / (SlipFoot - SlipHead), Low = (Sea - Frame.At.Z) / Unit - 0.05;
				for (int32 Slip = 0; Slip < 2 * Slips; ++Slip)
				{
					const FVector2D Under = WorldToMap(Frame.On(A, (Slip / 2 - (Slips - 1) * 0.5) * 0.62 + (Slip % 2 ? 0.2 : -0.2), 0.0));
					const double Shore = (MapToWorld(Under.X, Under.Y, GroundAt(Under.X, Under.Y) + 0.05).Z - Frame.At.Z) / Unit;
					High = FMath::Max(High, Low + (Shore - Low) / Left);
				}
			}
			LayShipyard(Set, Frame, Slips, Sea, MapToWorld(0.0, 0.0, Seats->YardFoot).Z, FMath::Min(High, 0.4), Id);
			const double Ahead = 0.5 * (TheaterMapSeats::YardAhead - TheaterMapSeats::YardBack);
			FSeatGround& Ground = SeatGrounds.AddDefaulted_GetRef();
			Ground.Region = Id;
			Ground.Middle = Seats->Yard + FVector2D(Way.AlongX, Way.AlongY) * Ahead;
			Ground.Turn = Seats->YardTurn;
			Ground.HalfLong = 0.5 * (TheaterMapSeats::YardAhead + TheaterMapSeats::YardBack);
			Ground.HalfWide = YardHalf(Slips) * TheaterMapSeats::Unit;
			++Count;
		}
		if (Built.W > 0 && Seats->bField)
		{
			// (one with nobody flying from it is built smaller, so that it is not a greater thing than the town beside it)
			const int32 Size = FMath::Clamp(static_cast<int32>(Built.W), 1, 4);
			const double Share = Seats->FieldShare * (bAirfieldsKnown && !AirfieldsUsed.Contains(Id) ? 0.62 : 1.0);
			const double Field = UnitScale * TheaterMapSeats::FieldUnit * Share;
			const double HalfLong = TheaterMapSeats::FieldHalfLong(Size) * Share, HalfWide = TheaterMapSeats::FieldHalfWide(Size) * Share;
			// Level with the highest ground under what is laid.
			const TheaterMapSeats::FLie Lie = TheaterMapSeats::LieOf(Seats->Field.X, Seats->Field.Y, TheaterMapSeats::FWay(Seats->FieldTurn), HalfLong, HalfWide, 1 << 20,
				[this](double X, double Y) { TheaterMapSeats::FGround Here; Here.High = GroundAt(X, Y); return Here; }, [](double, double) { return true; });
			const double Level = FMath::Max(Lie.Highest, 0.0) + 0.05;
			AirfieldSpots.Add(Id, Seats->Field);
			AirfieldLie.Add(Id, FVector2D(Seats->FieldTurn, Size));
			AirfieldLevels.Add(Id, FVector2D(Level, Share));
			FLinearColor Turf = FLinearColor(FColor::FromHex(TEXT("6C825A"))) * 0.95f;
			if (const FCampaignNation* const Holder = Data.FindNation(Data.Regions[Id].Owner))
			{
				Turf = FMath::Lerp(Turf, FLinearColor(Holder->Color) * 0.9f, 0.22f);
			}
			if (bTrueFields)
			{
				// (on the darker farmland of tc.Map.TrueFields that turf shone like a lawn: worn grass, as brown and as dark as the pastures round it)
				Turf = FMath::Lerp(Turf, FLinearColor(FColor::FromHex(TEXT("5E5A3C"))), 0.45f) * 0.58f;
			}
			Turf.A = 1.0f;
			const float Worn = bTrueFields ? 0.66f : 1.0f; // (and its concrete and its sheds as weathered)
			FWorksBuilder Set{ Model, Unit, Worn }, Flat{ Lying, Unit, Worn };
			LayAirfield(Flat, Set, FSeatFrame(MapToWorld(Seats->Field.X, Seats->Field.Y, Level), Seats->FieldTurn, Field), Size, Turf.ToFColor(true), Id, [this](const FVector& At)
			{
				const FVector2D Spot = WorldToMap(At);
				return MapToWorld(Spot.X, Spot.Y, FMath::Max(static_cast<double>(GroundAt(Spot.X, Spot.Y)), -0.15)).Z;
			});
			FSeatGround& Ground = SeatGrounds.AddDefaulted_GetRef();
			Ground.Region = Id;
			Ground.Middle = Seats->Field;
			Ground.Turn = Seats->FieldTurn;
			// (its whole size, whoever flies from it, so that the woods and the names stay as they are when that changes)
			Ground.HalfLong = TheaterMapSeats::FieldHalfLong(Size) * Seats->FieldShare;
			Ground.HalfWide = TheaterMapSeats::FieldHalfWide(Size) * Seats->FieldShare;
			++Count;
		}
		if (SeatGrounds.Num() > First)
		{
			SeatGroundsOf.Add(Id, FIntPoint(First, SeatGrounds.Num() - First));
		}
	}
	for (const bool bLying : { true, false })
	{
		UProceduralMeshComponent* const Mesh = bLying ? SeatsFlatMesh : SeatsMesh;
		const FMiniatureMesh& Of = bLying ? Lying : Model;
		if (!Mesh)
		{
			continue;
		}
		Mesh->ClearAllMeshSections();
		if (Of.Vertices.Num() > 0)
		{
			Mesh->CreateMeshSection(0, Of.Vertices, Of.Triangles, Of.Normals, Of.Trim, Of.Colors, TArray<FProcMeshTangent>(), false); // (Trim: empty with tc.Map.TrueTowns off)
			Mesh->SetMaterial(0, Of.bTrim ? TownMaterial : SceneryMaterial);
		}
		SeamLaidAgain(Mesh); // (seam-2: its twin over the chart's seam is laid again)
	}
	if (Count > 0)
	{
		UE_LOG(LogTheater, Log, TEXT("Seats (tc.Map.TrueSeats): %d shipyards and airfields stand, in %d points and %d of their ground"), Count, Model.Vertices.Num(), Lying.Vertices.Num());
	}
	// ---- The trees and the names make way for what came, and take back what went.
	TArray<FSeatGround> Changed;
	for (const FSeatGround& Each : SeatGrounds)
	{
		if (!Before.Contains(Each))
		{
			Changed.Add(Each);
		}
	}
	const int32 Came = Changed.Num();
	for (const FSeatGround& Each : Before)
	{
		if (!SeatGrounds.Contains(Each))
		{
			Changed.Add(Each);
		}
	}
	ClearSeatTrees(Changed);
	Changed.SetNum(Came);
	const bool bOnWord = MapWords.ContainsByPredicate([this, &Changed](const FMapWord& Word)
	{
		const FVector2D At = (Word.From + Word.To) * 0.5;
		const double HalfLong = 0.5 * FVector2D::Distance(Word.From, Word.To);
		return Word.bRegion && !Word.bOverRoofs && Changed.ContainsByPredicate([&At, HalfLong](const FSeatGround& Each) { return Each.Off(At) < HalfLong + 1.0; });
	});
	if (bOnWord)
	{
		BuildWords(); // (the provinces' names lie clear of them)
	}
	return Count;
}

void ACampaignMapActor::ClearSeatTrees(const TArray<FSeatGround>& Changed)
{
	if (TreeSquare <= 0.0 || TreeSquareOf.Num() == 0)
	{
		return; // (no woods yet: a whole planting asks for the seats itself)
	}
	const double Side = TreeSquare / UnitScale;
	TSet<FIntPoint> Squares;
	for (const FSeatGround& Each : Changed)
	{
		// (only where there is a wood to clear, or was)
		const TheaterMapSeats::FWay Way(Each.Turn);
		for (int32 I = -2; I <= 2; ++I)
		{
			for (int32 J = -1; J <= 1; ++J)
			{
				const FVector2D At = Each.Middle + FVector2D(Way.AlongX, Way.AlongY) * (0.5 * I * (Each.HalfLong + 1.0)) + FVector2D(Way.AcrossX, Way.AcrossY) * (J * (Each.HalfWide + 1.0));
				if (WoodAt(At.X, At.Y) > 0.2)
				{
					Squares.Add(FIntPoint(FMath::FloorToInt32(At.X / Side), FMath::FloorToInt32(At.Y / Side)));
				}
			}
		}
	}
	if (Squares.Num() == 0)
	{
		return;
	}
	if (TheaterSpeed::TreesSpread() <= 0.0)
	{
		BuildTrees(&Squares);
		return;
	}
	for (int32 K = 0; K < TreeSquareOf.Num(); ++K)
	{
		if (Squares.Contains(TreeSquareOf[K]))
		{
			TreesDue.AddUnique(K); // (a few a frame, those in sight first: PlantTreesDue)
		}
	}
}
// ---- (end release 2)
