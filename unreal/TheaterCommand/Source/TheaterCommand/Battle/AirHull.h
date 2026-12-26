#pragma once

#include "Async/Future.h"
#include "Battle/AirFar.h"
#include "Battle/AirHullKinds.h"
#include "Battle/AirHullOwn.h"
#include "Battle/AirHullPack.h"
#include "Battle/AirHullTear.h"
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
	constexpr float Edition = 3.0f;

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
	/** The same of any other painted aircraft (Battle/AirHullKinds.h), Content/Models/Hull/<Kind>.hull, kept while somebody holds
	 * it: a battle holds its own, and the next one reads its own again. On the game's thread. */
	FPackRef ReadKind(const FString& Kind, FString& Why);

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

	/** These groups of her as one mesh in Frame, on her inks (sheet A, sheet B, glass). Null where nothing was laid. Measured
	 * as Body is, where one is given, so that the two change level together. Half: how far she reaches to one side on the
	 * slant (AirHullOwn::Across; hers, unless another aircraft's is given). */
	UStaticMesh* MeshOf(UObject* Owner, const TArray<const AirHullPack::Group*>& Groups, const FFrame& Frame, const TArray<UMaterialInterface*>& Inks, const UStaticMesh* Body = nullptr, double Half = 24.0);

	/** (tc.Speed.QuickPlanes) An air battle's aircraft handed straight to the drawing buffers (Battle/StraightMesh.h). On any thread. */
	bool Straight();

	/** Paint, or groups of her, filled into the engine's own points and triangles, a level each (AirHull.cpp's), to be made a mesh once. */
	struct FInkFilled;

	/** MeshOf in its two halves: her groups filled, on any thread, and the mesh made of what was filled, on the game's. bCut:
	 * they are cut from her, triangle by triangle, and points that are the same are shared again (the same to see: her torn
	 * parts and ends have 1.1 million points so for 2.9). bAlone: on the calling thread and no other. */
	TSharedPtr<FInkFilled, ESPMode::ThreadSafe> FillOf(const TArray<const AirHullPack::Group*>& Groups, const FFrame& Frame, double Half = 24.0, bool bCut = false, bool bAlone = false);
	UStaticMesh* FilledMeshOf(UObject* Owner, FInkFilled& Filled, const TArray<UMaterialInterface*>& Inks, const UStaticMesh* Body = nullptr);

	/** (the row "flyTornOff") Paint cut for some of her parts together (CutAside), and the mesh of it once that is made; read
	 * Filled only once Done is ready. */
	struct FCutting
	{
		TFuture<void> Done;
		TSharedPtr<FInkFilled, ESPMode::ThreadSafe> Filled;
		double Ms = 0.0;
		/** The mesh of it, once made (kept by the battle; null: no paint on those parts). */
		TWeakObjectPtr<UStaticMesh> Mesh;
		bool bMade = false;
	};

	/** The paint of one of the battle's shapes of her (her stars and number, a group's colours), laid on her skin on a
	 * thread of the painters' (Battle/AirBands.h); read it only once Done is ready. */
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
		/** (the row "flyTornOff") The same paint cut as she tears (AirHullTear::TearInk), laid on the same thread; and what is
		 * put together of it for a wreck, by the parts it has. */
		TUniquePtr<AirHullPack::Ink[]> Cut, CutFar;
		TMap<int32, TSharedPtr<FCutting, ESPMode::ThreadSafe>> Cuttings;
	};

	/** Triangles of paint: a place, a facing and a colour a corner, in Frame, three corners a triangle. */
	struct FPaint
	{
		TArray<FVector> Points, Facings;
		TArray<FColor> Colours;
	};
	/** A group's colours, and over them the markings, bottom coat first and each triangle facing its own way, laid on her. Over:
	 * how many coats laid apart from these the markings go on top of. */
	TSharedPtr<FLaying, ESPMode::ThreadSafe> Lay(const FPackRef& Pack, const FFrame& Frame, FPaint&& Earned, FPaint&& Marks, bool bCut, int32 Over = 0);
	/** What one bomber wears of her own (Battle/AirHullOwn.h), laid on her the same way, over so many coats, U engine units a metre. */
	TSharedPtr<FLaying, ESPMode::ThreadSafe> LayOwn(const FPackRef& Pack, const AirHullOwn::Wear& Wear, int32 Under, double U, bool bCut);

	/** The row "flyTornOff" (AIR-SCENE.md item 123): her body in its parts and what each break shows, cut on every core at
	 * once (the caller waits). */
	TUniquePtr<AirHullTear::Torn> TearApart(const FPackRef& Pack);
	/** That, and each of her parts and torn ends filled for its mesh (the parts first, then what stays and what goes at each
	 * break), on a thread of its own while the battle opens; read it only once Done is ready. Torn is null where she could not be cut. */
	struct FTearing
	{
		TFuture<void> Done;
		TUniquePtr<AirHullTear::Torn> Torn;
		TArray<TSharedPtr<FInkFilled, ESPMode::ThreadSafe>> Pieces;
		double Ms = 0.0;
	};
	TSharedPtr<FTearing, ESPMode::ThreadSafe> TearAside(const FPackRef& Pack, const FFrame& Frame);

	/** A cut laying's paint on these of her parts (a bit each) put together and filled, on a thread of the pool's; U engine units
	 * a metre. The thread holds the laying: a battle may end meanwhile. */
	TSharedPtr<FCutting, ESPMode::ThreadSafe> CutAside(const TSharedPtr<FLaying, ESPMode::ThreadSafe>& Laying, int32 Mask, double U);

	/** A dead engine's soot over her (AirHullTear::Soot), found and filled on a thread of the painters'; read it only once Done
	 * is ready. */
	struct FSooting
	{
		TFuture<void> Done;
		TSharedPtr<FInkFilled, ESPMode::ThreadSafe> Filled;
		double Ms = 0.0;
		TWeakObjectPtr<UStaticMesh> Mesh;
		bool bMade = false;
	};
	/** How far the soot behind an engine has come, by its stage (1 the first; Stages the last): three meshes an engine are
	 * enough, and the eye does not see one take the last one's place. */
	constexpr int32 SootStages = 3;
	constexpr double SootAt[SootStages + 1] = { 0.0, 0.35, 0.7, 1.0 };
	TSharedPtr<FSooting, ESPMode::ThreadSafe> LaySoot(const FPackRef& Pack, int32 Engine, int32 Stage, const FFrame& Frame);

	/** That paint filled, lifted off her a little more at each level and for each coat under it: Near on her first level, Far on the rest. On any thread. bCut: FillOf's. */
	TSharedPtr<FInkFilled, ESPMode::ThreadSafe> FillInk(const AirHullPack::Ink& Near, const AirHullPack::Ink& Far, const FFrame& Frame, bool bCut = false);
	/** (the row "flyFarPaint", Battle/AirFar.h) A painted aircraft past 300 m: her far skin (ReadKind's "Far/<Kind>") at each level
	 * with a shape's paint laid on it, filled on a thread of the painters'; read it only once Done is ready. */
	struct FFarFilled;
	struct FFarLaying
	{
		TFuture<void> Done;
		TSharedPtr<FFarFilled, ESPMode::ThreadSafe> Filled;
		int32 Triangles[AirFar::Levels] = {};
		double Ms = 0.0;
	};
	/** In Frame, as the battle's shape of her stands, whose copies it takes the place of. Half and bTwoSheets: AirFar::Make's. */
	TSharedPtr<FFarLaying, ESPMode::ThreadSafe> LayFar(const FPackRef& Far, const FFrame& Frame, FPaint&& Earned, FPaint&& Marks, double Half, bool bTwoSheets);
	/** One of its levels as a mesh, its slots AirFar::Part's, on those inks (null: nothing was laid). On the game's thread. */
	UStaticMesh* FarMeshOf(UObject* Owner, const FFarLaying& Laid, int32 Level, const TArray<UMaterialInterface*>& Inks);

	/** And as a mesh over her body's, measured as her body is, so that both change level together (null: none was laid). On the game's thread. */
	UStaticMesh* InkMeshOf(UObject* Owner, FInkFilled* Filled, const TArray<UMaterialInterface*>& Inks, const UStaticMesh* Body);
}
