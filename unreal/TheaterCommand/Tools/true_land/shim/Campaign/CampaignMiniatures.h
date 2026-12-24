#pragma once

#include "../engine.h"

// The table's little models as far as the bridges build them: boxes and rods, laid as Campaign/CampaignMiniatures.cpp lays them.
struct FMiniatureMesh
{
	TArray<FVector> Vertices, Normals;
	TArray<int32> Triangles;
	TArray<FColor> Colors;

	void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Out, const FColor& Paint)
	{
		const int32 First = Vertices.Num();
		Vertices.Append({ A, B, C, D });
		for (int32 K = 0; K < 4; ++K) { Normals.Add(Out.GetSafeNormal()); Colors.Add(Paint); }
		Triangles.Append({ First, First + 1, First + 2, First, First + 2, First + 3 });
	}
	/** Turn is the engine's yaw (from north, X, toward east, Y), Tip its pitch (north end up), in degrees. */
	void Box(const FVector& Center, const FVector& Size, const FLinearColor& Colour, double Turn = 0.0, double Tip = 0.0)
	{
		const double T = FMath::DegreesToRadians(Turn), P = FMath::DegreesToRadians(Tip);
		const FVector X = FVector(std::cos(P) * std::cos(T), std::cos(P) * std::sin(T), std::sin(P)) * (Size.X * 0.5);
		const FVector Y = FVector(-std::sin(T), std::cos(T), 0.0) * (Size.Y * 0.5);
		const FVector Z = FVector(-std::sin(P) * std::cos(T), -std::sin(P) * std::sin(T), std::cos(P)) * (Size.Z * 0.5);
		const FColor Paint = Colour.ToFColor(true);
		const FVector XB = X * -1.0, YB = Y * -1.0, ZB = Z * -1.0;
		Quad(Center + X + YB + ZB, Center + X + Y + ZB, Center + X + Y + Z, Center + X + YB + Z, X, Paint);
		Quad(Center + XB + YB + ZB, Center + XB + Y + ZB, Center + XB + Y + Z, Center + XB + YB + Z, XB, Paint);
		Quad(Center + XB + Y + ZB, Center + X + Y + ZB, Center + X + Y + Z, Center + XB + Y + Z, Y, Paint);
		Quad(Center + XB + YB + ZB, Center + X + YB + ZB, Center + X + YB + Z, Center + XB + YB + Z, YB, Paint);
		Quad(Center + XB + YB + Z, Center + X + YB + Z, Center + X + Y + Z, Center + XB + Y + Z, Z, Paint);
		Quad(Center + XB + YB + ZB, Center + X + YB + ZB, Center + X + Y + ZB, Center + XB + Y + ZB, ZB, Paint);
	}
	void Rod(const FVector& From, const FVector& To, double Radius, const FLinearColor& Colour, int32 Sides)
	{
		const FVector Axis = (To - From).GetSafeNormal();
		const FVector Side = (Axis ^ (std::fabs(Axis.Z) > 0.7 ? FVector(1.0, 0.0, 0.0) : FVector(0.0, 0.0, 1.0))).GetSafeNormal(), Other = Axis ^ Side;
		const FColor Paint = Colour.ToFColor(true);
		for (int32 K = 0; K < Sides; ++K)
		{
			auto Out = [&](int32 At) { const double Angle = 2.0 * UE_DOUBLE_PI * At / Sides; return Side * std::cos(Angle) + Other * std::sin(Angle); };
			Quad(From + Out(K) * Radius, From + Out(K + 1) * Radius, To + Out(K + 1) * Radius, To + Out(K) * Radius, Out(K) + Out(K + 1), Paint);
		}
	}
};
