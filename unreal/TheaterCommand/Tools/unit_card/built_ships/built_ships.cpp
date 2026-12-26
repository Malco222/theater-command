// The warships of the unit cards with no engine: the game's own Campaign/CampaignShips.cpp and Campaign/CampaignMiniatureParts.h,
// built with the shapes that cut_shapes.py takes out of Campaign/CampaignMiniatures.cpp, on the stand-ins of this folder.

#include "built_ships.h"

#include "Campaign/CampaignMiniatureParts.h"

using MiniatureParts::FPlacing;

namespace
{
	const BuiltShips::Shape* OnDeck = nullptr;
}

#include "ship_shapes.inc"

int32 FMiniatureMesh::Add(const FVector& Position, const FVector& Normal, const FColor& Colour)
{
	Normals.Add(Normal);
	Colors.Add(Colour);
	return Vertices.Add(Position);
}

void FMiniatureMesh::Box(const FVector& Center, const FVector& Size, const FLinearColor& Colour)
{
	const FVector H = Size * 0.5;
	const FColor Paint = Colour.ToFColor(true);
	for (int32 Axis = 0; Axis < 3; ++Axis)
	{
		for (const double Side : { -1.0, 1.0 })
		{
			const FVector Out = Axis == 0 ? FVector(H.X * Side, 0.0, 0.0) : Axis == 1 ? FVector(0.0, H.Y * Side, 0.0) : FVector(0.0, 0.0, H.Z * Side);
			const FVector U = Axis == 0 ? FVector(0.0, H.Y, 0.0) : FVector(H.X, 0.0, 0.0), V = Axis == 2 ? FVector(0.0, H.Y, 0.0) : FVector(0.0, 0.0, H.Z);
			Quad(Center + Out - U - V, Center + Out + U - V, Center + Out + U + V, Center + Out - U + V, Out, Paint);
		}
	}
}

void FMiniatureMesh::Marking(const FVector& Where, double Radius, const FString&, const FVector& Facing)
{
	Disc(Where, Facing, Radius, FLinearColor(FColor(176, 32, 32)), 32);
}

bool FMiniatureMesh::Vehicle(const FString&, const FVector& Where, double Metre, double, bool)
{
	if (!OnDeck) return false;
	const uint32_t First = static_cast<uint32_t>(Vertices.Num());
	const auto At = [](const std::vector<double>& From, size_t K) { return FVector(-From[K * 3], -From[K * 3 + 1], From[K * 3 + 2]); };
	for (size_t K = 0; K < OnDeck->At.size() / 3; ++K)
	{
		const uint8_t* const Ink = &OnDeck->Colour[K * 4];
		Add(Where + At(OnDeck->At, K) * Metre, At(OnDeck->Out, K), FColor(Ink[0], Ink[1], Ink[2]));
	}
	for (const uint32_t Corner : OnDeck->Corners) Triangles.Add(static_cast<int32>(First + Corner));
	return true;
}

FString& MiniatureParts::NationWanted()
{
	static FString Tag;
	return Tag;
}

std::vector<std::string> BuiltShips::Names()
{
	std::vector<std::string> Out;
	for (const MiniatureParts::FModel& Each : MiniatureParts::ShipModels()) Out.push_back(Each.Name);
	return Out;
}

bool BuiltShips::Make(const std::string& Name, const std::string& Nation, const Shape& Aircraft, Shape& Out)
{
	for (const MiniatureParts::FModel& Each : MiniatureParts::ShipModels())
	{
		if (Name != Each.Name) continue;
		MiniatureParts::NationWanted() = FString(Nation.c_str());
		OnDeck = &Aircraft;
		FMiniatureMesh Made;
		Each.Build(Made);
		OnDeck = nullptr;
		Out = Shape();
		for (int32 K = 0; K < Made.Vertices.Num(); ++K)
		{
			for (const double V : { Made.Vertices[K].X, Made.Vertices[K].Y, Made.Vertices[K].Z }) Out.At.push_back(V);
			for (const double V : { Made.Normals[K].X, Made.Normals[K].Y, Made.Normals[K].Z }) Out.Out.push_back(V);
			for (const uint8_t V : { Made.Colors[K].R, Made.Colors[K].G, Made.Colors[K].B, Made.Colors[K].A }) Out.Colour.push_back(V);
		}
		for (const int32 Corner : Made.Triangles) Out.Corners.push_back(static_cast<uint32_t>(Corner));
		return !Out.Corners.empty();
	}
	return false;
}
