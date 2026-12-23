#pragma once

#include "Async/Future.h"
#include "Battle/AirHullOwn.h"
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

	/** Her finish (Brian, 22 December 2026, of her first flight on the Mac: "they look great but to shiny", "i want it to ne
	 * gritty and realistic"): M_AirHull's "SheenFloor" (no part of her smoother than this: 0 a mirror, 1 chalk), "SheenSpec"
	 * (how much light her paint throws straight back) and "HullTone" (her paint as painted at 1, darker under it), and of
	 * what is laid over her, her stars and letters, the tone and how far her sheets' dirt and seams show through it
	 * ("InkThrough"). -TheaterAirHullLook=floor,spec,tone,marks,through tries others for a run. */
	struct FLook
	{
		float Floor = 0.62f, Spec = 0.12f, Tone = 1.0f, Marks = 0.68f, Through = 1.0f;
	};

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

	/** Paint filled into the engine's own points and triangles, a level each (AirHull.cpp's). */
	struct FInkFilled;

	/** The paint of one of the battle's shapes of her (her stars and number, a group's colours), laid on her skin on a
	 * thread of the pool; read it only once Done is ready. */
	struct FLaying
	{
		TFuture<void> Done;
		/** As it lies on her first level, and coarser for the further ones. */
		AirHullPack::Ink Ink, Far;
		/** Both as the engine's own points and triangles (FillInk's), ready to be made a mesh; let go once it is. */
		TSharedPtr<FInkFilled, ESPMode::ThreadSafe> Filled;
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
	/** What one bomber wears of her own (Battle/AirHullOwn.h), laid on her the same way, over so many coats, U engine units a metre. */
	TSharedPtr<FLaying, ESPMode::ThreadSafe> LayOwn(const FPackRef& Pack, const AirHullOwn::Wear& Wear, int32 Under, double U);

	/** That paint filled, lifted off her a little more at each level and for each coat under it: Near on her first level, Far on the rest. On any thread. */
	TSharedPtr<FInkFilled, ESPMode::ThreadSafe> FillInk(const AirHullPack::Ink& Near, const AirHullPack::Ink& Far, const FFrame& Frame);
	/** And as a mesh over her body's, measured as her body is, so that both change level together (null: none was laid). On the game's thread. */
	UStaticMesh* InkMeshOf(UObject* Owner, const FInkFilled* Filled, const TArray<UMaterialInterface*>& Inks, const UStaticMesh* Body);
}
