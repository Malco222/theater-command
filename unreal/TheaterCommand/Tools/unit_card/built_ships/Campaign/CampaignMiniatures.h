#pragma once

#include "CoreMinimal.h"

/**
 * The game's miniature mesh as far as the ships are built with it. The shapes themselves are the game's own: cut out of
 * Campaign/CampaignMiniatures.cpp by run.sh (cut_shapes.py) and built with this in place of the real head.
 */
struct FMiniatureMesh
{
	TArray<FVector> Vertices, Normals;
	TArray<int32> Triangles;
	TArray<FColor> Colors;
	TArray<FVector> FunnelTops;

	void Box(const FVector& Center, const FVector& Size, const FLinearColor& Colour);
	void Pillar(const FVector& Base, double FootRadius, double TopRadius, double Height, const FLinearColor& Colour, int32 Sides = 12);
	void Rod(const FVector& From, const FVector& To, double Radius, const FLinearColor& Colour, int32 Sides = 6);
	void Limb(const FVector& From, const FVector& To, double FromRadius, double ToRadius, const FLinearColor& Colour, int32 Sides = 8, bool bEnds = true);
	void Ball(const FVector& Center, const FVector& Size, const FLinearColor& Colour, int32 Rings = 6, int32 Sides = 10);
	void Stack(const FVector& Where, double Scale, double Turn, const TArray<TArray<FVector2D>>& Plans, const TArray<double>& Heights, const FLinearColor& Colour, bool bSmooth);
	void Disc(const FVector& Center, const FVector& Facing, double Radius, const FLinearColor& Colour, int32 Sides = 12);
	void Marking(const FVector& Where, double Radius, const FString& Tag, const FVector& Facing);
	/** An aircraft on her deck: the one built_ships.cpp was given, whatever her name. */
	bool Vehicle(const FString& Name, const FVector& Where, double Metre, double Turn, bool bFine = true);
	static inline bool bDecksPlain = false;
	static void NavyGreys(const FString& Tag, FLinearColor& OutHull, FLinearColor& OutUpper);
	static FString MainFighterOf(const FString& Tag) { return Tag; }

	int32 Add(const FVector& Position, const FVector& Normal, const FColor& Colour);
	void Face(int32 A, int32 B, int32 C, const FVector& Outward);
	void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Outward, const FColor& Colour);
};
