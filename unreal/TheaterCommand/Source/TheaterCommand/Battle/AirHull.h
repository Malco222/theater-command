#pragma once

#include "Async/Future.h"
#include "Battle/AirHullPack.h"
#include "CoreMinimal.h"

class UMaterialInterface;
class UStaticMesh;

/**
 * The meshes of an aircraft drawn close to with painted pictures on her skin (the row "flyB17New", AIR-SCENE.md item 120):
 * Battle/AirHullPack's groups and the paint laid over them, as meshes the engine keeps, each with its three levels, one
 * set a battle for every aircraft that wears them. Battle/AirBattleHull.inl hangs them on her.
 */
namespace AirHull
{
	/** M_AirHull's and M_AirHullInk's "HullEdition" (Tools/build_content.py, build_air_hull): one built before this build's
	 * nodes holds another. */
	constexpr float Edition = 1.0f;

	/** From how far off, metres, each level is drawn (at the usual 50 degree lens; a long lens keeps the finer longer). */
	constexpr double LevelFromM[AirHullPack::Levels] = { 0.0, 24.0, 75.0 };

	/** Her file as read, and her skin sorted for laying paint on it. Kept for the run: the paint's threads read it. */
	struct FPack
	{
		AirHullPack::Hull Hull;
		AirHullPack::Skin Skin;
	};
	using FPackRef = TSharedPtr<const FPack, ESPMode::ThreadSafe>;

	/** Content/Models/Hull/B17New.hull, read the first time it is asked for; null, and why, where it cannot be. */
	FPackRef Read(FString& Why);

	/** The battle's shape of her in the engine's units: a place on it from her file's metres (nose toward -X, her right
	 * hand at -Y, about Middle), and back. */
	struct FFrame
	{
		FVector Middle = FVector::ZeroVector;
		double U = 100.0;

		FVector Way(const AirHullPack::V3& V) const { return FVector(-V.X, -V.Y, V.Z); }
		AirHullPack::V3 WayBack(const FVector& V) const { return { -V.X, -V.Y, V.Z }; }
		FVector Place(const AirHullPack::V3& P) const { return Way(P) * U - Middle; }
		AirHullPack::V3 PlaceBack(const FVector& P) const { return WayBack((P + Middle) / U); }
	};

	/** These groups of her as one mesh in Frame, on her inks (sheet A, sheet B, glass). Null where nothing was laid. */
	UStaticMesh* MeshOf(UObject* Owner, const TArray<const AirHullPack::Group*>& Groups, const FFrame& Frame, const TArray<UMaterialInterface*>& Inks);

	/** The paint of one of the battle's shapes of her (her stars and number, a group's colours), laid on her skin on a
	 * thread of the pool; read it only once Done is ready. */
	struct FLaying
	{
		TFuture<void> Done;
		AirHullPack::Ink Ink;
		double Ms = 0.0;
		/** The mesh of it, once made (kept by the battle), or that there is none to make. */
		TWeakObjectPtr<UStaticMesh> Mesh;
		bool bMade = false;
	};

	/** Triangles of paint: a place, a facing and a colour a corner, in Frame, three corners a triangle. */
	struct FPaint
	{
		TArray<FVector> Points, Facings;
		TArray<FColor> Colours;
	};
	/** A group's colours, and over them the markings, bottom coat first and each triangle facing its own way, laid on her. */
	TSharedPtr<FLaying, ESPMode::ThreadSafe> Lay(const FPackRef& Pack, const FFrame& Frame, FPaint&& Earned, FPaint&& Marks);

	/** That paint as a mesh over her body's, lifted off it a little more at each level and for each coat under it, and measured as her body is, so
	 * that both change level together. */
	UStaticMesh* InkMeshOf(UObject* Owner, const AirHullPack::Ink& Ink, const FFrame& Frame, const TArray<UMaterialInterface*>& Inks, const UStaticMesh* Body);
}
