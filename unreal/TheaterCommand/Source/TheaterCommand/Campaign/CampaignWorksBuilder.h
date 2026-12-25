#pragma once

#include "CoreMinimal.h"

#include "Campaign/CampaignMiniatures.h"
#include "Campaign/MapTowns.h"

// (Release 2.) What the works that stand outside a town are built with: its factories (CampaignBigWorks.cpp), its shipyard
// and its airfield (CampaignTrueSeats.cpp). With tc.Map.TrueTowns they wear the towns' own painted sheet.

/** Quads and boxes set straight into a model, no more points than are seen. */
struct FWorksBuilder
{
	FMiniatureMesh& Into;
	double Size; // the unit its measures are in, in the table's own
	float Light;

	using EStrip = TheaterMapTowns::EStrip;

	/** The colour written, and (tc.Map.TrueTowns) how much of its light it keeps under the soot. */
	FColor Paint(const TCHAR* Hex, float Left = 1.0f) const
	{
		const FLinearColor Clean(FColor::FromHex(Hex));
		const FLinearColor Drawn = Left < 1.0f ? Into.Sooted(Clean, Left) : Clean;
		FLinearColor Lit = Drawn * Light;
		Lit.A = 1.0f;
		return Lit.GetClamped().ToFColor(true);
	}
	/** A place on the sheet's plain stone, for what is neither wall nor roof. */
	FVector2D Bare(double Along, double Down) const
	{
		return FVector2D(Along / (TheaterMapTowns::Spans * Size), TheaterMapTowns::DownAt(EStrip::Stone, Down));
	}
	/** A point that faces share, on an even spot of the sheet's stone, so that its colour alone is seen: ground, which is shaded from point to point. */
	int32 Point(const FVector& At, const FVector& Facing, const FColor& Ink)
	{
		Into.Normals.Add(Facing.GetSafeNormal());
		Into.Colors.Add(Ink);
		if (Into.bTrim)
		{
			Into.Trim.Add(FVector2D(1321.5 / TheaterMapTowns::Wide, TheaterMapTowns::DownAt(EStrip::Stone, 0.5)));
		}
		return Into.Vertices.Add(At);
	}
	/** A face between three such points, seen from the side they face. */
	void Between(int32 A, int32 B, int32 C)
	{
		const bool bAsGiven = FVector::DotProduct(FVector::CrossProduct(Into.Vertices[B] - Into.Vertices[A], Into.Vertices[C] - Into.Vertices[A]), Into.Normals[A]) < 0.0;
		Into.Triangles.Add(A);
		Into.Triangles.Add(bAsGiven ? B : C);
		Into.Triangles.Add(bAsGiven ? C : B);
	}
	/** A face by its four corners, the first two its lower edge; and what of the sheet it wears, Top of the strip's height left out over it (a wall broken off). */
	void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Outward, const FColor& Ink, EStrip Wears = EStrip::Stone, double Top = 0.0)
	{
		const FVector Facing = Outward.GetSafeNormal();
		const int32 First = Into.Vertices.Num();
		for (const FVector& Each : { A, B, C, D })
		{
			Into.Vertices.Add(Each);
			Into.Normals.Add(Facing);
			Into.Colors.Add(Ink);
		}
		if (Into.bTrim)
		{
			namespace Sheet = TheaterMapTowns;
			const double Long = (B - A).Size() / Size, Deep = (C - B).Size() / Size;
			const double Start = Sheet::Throw(static_cast<uint32>(FMath::FloorToInt32(A.X * 0.5)) + 70000u, static_cast<uint32>(FMath::FloorToInt32(A.Y * 0.5)) + 70000u);
			double Left = Start, Run = Long / Sheet::Spans, Foot = 1.0;
			if (Wears == EStrip::Works)
			{
				// (as many whole windows as are as broad as they were painted, and at least one)
				const Sheet::FStrip Strip = Sheet::StripOf(Wears);
				Left = static_cast<double>(FMath::FloorToInt32(Start * Sheet::Bays)) / Sheet::Bays;
				Run = static_cast<double>(FMath::Max(1, FMath::RoundToInt32(Long / FMath::Max(Deep, 0.05) * (1.0 - Top) * Strip.Deep * Sheet::Bays / Sheet::Wide))) / Sheet::Bays;
			}
			else if (Wears == EStrip::Stone)
			{
				Foot = FMath::Clamp(Deep / 0.4, 0.1, 1.0);
			}
			const double Upper = Sheet::DownAt(Wears, Top), Lower = Sheet::DownAt(Wears, Foot);
			Into.Trim.Add(FVector2D(Left, Lower));
			Into.Trim.Add(FVector2D(Left + Run, Lower));
			Into.Trim.Add(FVector2D(Left + Run, Upper));
			Into.Trim.Add(FVector2D(Left, Upper));
		}
		// (wound as the engine wants it: its front is the side the corners run round clockwise)
		const bool bAsGiven = FVector::DotProduct(FVector::CrossProduct(B - A, C - A), Facing) < 0.0;
		for (const int32 Corner : { 0, bAsGiven ? 1 : 2, bAsGiven ? 2 : 1, 0, bAsGiven ? 2 : 3, bAsGiven ? 3 : 2 })
		{
			Into.Triangles.Add(First + Corner);
		}
	}
	/**
	 * A block by its foot corner and its three edges on the table: End along it, Side across it, Rise up. (End may run
	 * downhill: a slipway.) Its four sides, which wear Sides where they are broad enough for it, and its top.
	 */
	void Solid(const FVector& Foot, const FVector& End, const FVector& Side, const FVector& Rise, const FColor& Ink, bool bTop = true, EStrip Sides = EStrip::Stone, EStrip Lid = EStrip::Stone, double Top = 0.0)
	{
		const bool bHigh = Rise.Size() > 0.12 * Size;
		const EStrip AlongSide = Side.Size() > 0.25 * Size && bHigh ? Sides : EStrip::Stone, AlongEnd = End.Size() > 0.25 * Size && bHigh ? Sides : EStrip::Stone;
		Quad(Foot, Foot + Side, Foot + Side + Rise, Foot + Rise, -End, Ink, AlongSide, Top);
		Quad(Foot + End, Foot + End + Side, Foot + End + Side + Rise, Foot + End + Rise, End, Ink, AlongSide, Top);
		Quad(Foot, Foot + End, Foot + End + Rise, Foot + Rise, -Side, Ink, AlongEnd, Top);
		Quad(Foot + Side, Foot + Side + End, Foot + Side + End + Rise, Foot + Side + Rise, Side, Ink, AlongEnd, Top);
		if (bTop)
		{
			Quad(Foot + Rise, Foot + Rise + End, Foot + Rise + End + Side, Foot + Rise + Side, Upward(End, Side), Ink, Lid);
		}
	}
	/** Which way is up from a surface that two edges lie in. */
	static FVector Upward(const FVector& One, const FVector& Other)
	{
		const FVector Out = FVector::CrossProduct(One, Other);
		return Out.Z < 0.0 ? -Out : Out;
	}
	/** A block standing square to the map: from its south-west foot corner, so far north, east and up (in the yard's unit). */
	void Block(const FVector& Foot, double North, double East, double Up, const FColor& Ink, bool bTop = true, EStrip Sides = EStrip::Stone, EStrip Lid = EStrip::Stone, double Top = 0.0)
	{
		Solid(Foot, FVector(North * Size, 0.0, 0.0), FVector(0.0, East * Size, 0.0), FVector(0.0, 0.0, Up * Size), Ink, bTop, Sides, Lid, Top);
	}
	/** A round stack or a ring of it: sides alone, and a lid where it is asked for; its upper end in an ink of its own (blackened by its smoke). */
	void Round(const FVector& Foot, double FootOut, double TopOut, double Up, const FColor& Ink, const FColor& TopInk, int32 Sides, bool bLid)
	{
		const FVector Top = Foot + FVector(0.0, 0.0, Up * Size);
		const int32 First = Into.Vertices.Num();
		for (int32 K = 0; K <= Sides; ++K)
		{
			const double Angle = UE_DOUBLE_TWO_PI * K / Sides;
			const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
			Into.Vertices.Add(Foot + Out * (FootOut * Size));
			Into.Vertices.Add(Top + Out * (TopOut * Size));
			for (const FColor& Each : { Ink, TopInk })
			{
				Into.Normals.Add(Out);
				Into.Colors.Add(Each);
			}
			if (Into.bTrim)
			{
				const double Along = UE_DOUBLE_TWO_PI * FootOut * Size * K / Sides + Foot.X + Foot.Y;
				Into.Trim.Add(Bare(Along, 1.0));
				Into.Trim.Add(Bare(Along, 0.0));
			}
		}
		for (int32 K = 0; K < Sides; ++K)
		{
			const int32 A = First + 2 * K, B = A + 1, C = A + 2, D = A + 3;
			const bool bAsGiven = FVector::DotProduct(FVector::CrossProduct(Into.Vertices[B] - Into.Vertices[A], Into.Vertices[C] - Into.Vertices[A]), Into.Normals[A]) < 0.0;
			for (const int32 Corner : { A, bAsGiven ? B : C, bAsGiven ? C : B, C, bAsGiven ? B : D, bAsGiven ? D : B })
			{
				Into.Triangles.Add(Corner);
			}
		}
		if (bLid)
		{
			const int32 Middle = Into.Vertices.Add(Top);
			Into.Normals.Add(FVector::UpVector);
			Into.Colors.Add(Ink);
			for (int32 K = 0; K <= Sides; ++K)
			{
				const FVector Rim = Into.Vertices[First + 2 * K + 1];
				Into.Vertices.Add(Rim);
				Into.Normals.Add(FVector::UpVector);
				Into.Colors.Add(Ink);
			}
			for (int32 K = 0; K < Sides + 2 && Into.bTrim; ++K)
			{
				Into.Trim.Add(Bare(Foot.X + Foot.Y, 0.5));
			}
			for (int32 K = 0; K < Sides; ++K)
			{
				const int32 A = Middle + 1 + K, B = A + 1;
				const bool bAsGiven = FVector::CrossProduct(Into.Vertices[A] - Top, Into.Vertices[B] - Top).Z < 0.0;
				Into.Triangles.Add(Middle);
				Into.Triangles.Add(bAsGiven ? A : B);
				Into.Triangles.Add(bAsGiven ? B : A);
			}
		}
	}
};
