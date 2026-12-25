#pragma once

#include "CoreMinimal.h"
#include "Battle/LandClothPack.h"
#include "Templates/SharedPointer.h"
#include "UObject/ObjectPtr.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include <utility>
#include <vector>

class AActor;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UObject;
class USceneComponent;
class UStaticMesh;
class UTexture2D;

/**
 * The ground battle's men dressed in real cloth, each his own person (release 2, the Options row "clothmen"; Brian, 22
 * December 2026: "the soldier graphics dont look good", "i want each person to feel like their own person and not unified
 * group running with the same look and feel"). LandMen says who each man is and how he stands (Crowd::SetCloth); this
 * draws him, near and far alike.
 *
 * A dressed file (LandMen::Cloth) has four sizes, by a man's height in the picture's lines (LandClothPack::LevelOf). At
 * each, one mesh at rest and one instanced component for all the men of a set (one file, one army's colours); the heads
 * apart at the two nearer, one a face; a helmet of another finish on the men's ink, as FLandVat's. Every man is an
 * instance: his place and eight numbers (LandClothPack::Numbers). M_LandCloth and M_LandClothFar (Tools/build_content.py)
 * run Battle/LandClothChip.inl where the points are placed: each point rides two of his bones, read from the "Bones"
 * picture, a line a man, sent only when he is posed; the pieces of kit he has not got shrink to nothing; his cloth and
 * his face take his own tones. Nothing is skinned on the cores, and both his place and his limbs a frame before are the
 * card's to know, so the picture's smoothing follows his arms and legs (the near men's edges were ragged for want of it).
 *
 * The places are kept packed and given back as FLandVat does (its notes: GS7, the place a frame before).
 */
class FLandCloth
{
public:
	/**
	 * Owner: the scene (the components are its, on Parent). Near, Far: M_LandCloth and M_LandClothFar. Ink: the men's ink,
	 * whose settings they take, and on which the other helmets are drawn. Keep: an array of the scene's that holds what
	 * is made here from the collector.
	 */
	FLandCloth(AActor* InOwner, USceneComponent* InParent, UMaterialInterface* InNear, UMaterialInterface* InFar, UMaterialInterface* InInk,
		double InUnitsPerMetre, TArray<TObjectPtr<UObject>>& InKeep);

	/** Whether a dressed file's pictures are all in the game (asked before its army is dressed: without them it is not). */
	static bool HasPictures(const LandMen::Cloth& File);

	/** The field on them: its soil (linear) on boots and hems, the rain on them and the snow, 0 to 1. */
	void SetWeather(const FLinearColor& InSoil, float InRain, float InSnow);

	/** Makes what the crowd's dressed men need and is not made yet (at the start, and as a live battle's men come). bAgain:
	 * the crowd was made again (a live reset). False: a set could not be made (its men cannot be drawn here). */
	bool Grow(const LandMen::Crowd& Men, bool bAgain = false);

	/**
	 * Man Man, dressed, drawn here this frame, Pixels of the picture's lines tall: Body is where his own axes stand (in
	 * Parent's frame: BankedAt of his WorldFrame, grown in the mass shot). bShade: near enough to cast a shadow. False: he
	 * cannot be drawn here.
	 */
	bool Place(const LandMen::Crowd& Men, int32 Man, const FTransform& Body, double Pixels, bool bShade);
	/** (Speed, tc.Speed.PictureSizes) The share of the window's pixels the picture is drawn in, for Place's two finer
	 * sizes (LandClothPack::LevelOf): 1, as it comes, is the window's own measure. Set each frame before the men are placed. */
	void SetDrawnShare(double InShare) { DrawnShare = InShare > 0.0 && InShare < 1.0 ? InShare : 1.0; }
	/** The size he is drawn at, 0 near to 3 far; -1: not drawn here. */
	int32 LevelNow(int32 Man) const { return Drawn.IsValidIndex(Man) ? Drawn[Man].Level : -1; }
	/** Gives man Man's instances back (none: nothing). */
	void Out(int32 Man);
	/** Everyone's. */
	void OutAll();
	/** The men looked at so far (Grow): fewer than the crowd's, and it is to be asked again. */
	int32 Known() const { return GrownTo; }
	/** At the frame's end: the bones posed this frame and the instances moved are sent; the men who stopped made still. */
	void Send();

	/** For the log: the men at each size, the lines of bones sent, since the last asked. */
	FString Told();

private:
	/** A man's pieces: his body, his head (where the faces are kept apart), a helmet of another finish. */
	enum EPiece : int32 { Body, Head, Hat, Pieces };
	struct FPart
	{
		TWeakObjectPtr<UInstancedStaticMeshComponent> Copies;
		/** Who has each place, Man * Pieces + piece, in order: kept packed, places past the last removed at Send. */
		TArray<int32> Holder;
		/** (a helmet: its middle at rest, metres in his own axes) */
		FVector Middle = FVector::ZeroVector;
		bool bOwn = false;
		bool bDirty = false;
	};
	struct FPlace
	{
		int32 Part = -1, Slot = -1;
		FTransform At = FTransform::Identity, Before = FTransform::Identity;
		/** The frame he was last sent moving in; 0: still. */
		uint32 Moved = 0;
	};
	struct FMan
	{
		FPlace On[Pieces];
		float Data[LandClothPack::Numbers] = {};
		LandClothPack::Gone Gone;
		int32 Level = -1;
		uint32 Seen = 0;
		/** (Speed, tc.Speed.PlainMen: of the farthest size and wearing his set's plainer body) */
		bool bPlain = false;
	};

	/** (a set's part: its body or a face's head at a level, bShade apart at the far one; or a helmet's finish) */
	static int64 PartId(int32 Set, int32 Piece, int32 Which, int32 Level, bool bShade)
	{
		return (static_cast<int64>(Set) << 40) | (static_cast<int64>(Piece) << 32) | (static_cast<int64>(Which & 0xFFFFFF) << 8) | static_cast<int64>(Level * 2 + (bShade ? 1 : 0));
	}
	/** (tc.Speed.StraightCloth) What Grow is about to make, worked out and filled over the cores first: MakeSet and MakeHat
	 * then take each mesh from Ready and only finish it; one that is not there is made the old way. */
	void MakeReady(const LandMen::Crowd& Men);
	struct FReady;
	TSharedPtr<FReady> Ready;
	bool MakeSet(const LandMen::Crowd& Men, int32 Set);
	bool MakeHat(const LandMen::Crowd& Men, int32 Set, int32 Finish);
	UMaterialInstanceDynamic* InkFor(const LandMen::Cloth& File, int32 Level);
	void MakeBones(int32 Men);
	int32 AddPart(UStaticMesh* Mesh, UMaterialInterface* PartInk, bool bShade, bool bOwn);
	void Put(int32 Man, int32 Piece, int32 Wanted, const FTransform& At, bool bNumbers);
	void Drop(int32 Man, int32 Piece);
	void SetPlace(UInstancedStaticMeshComponent* Copies, int32 Slot, const FTransform& At, const FTransform& Before);
	void SendBones();

	TWeakObjectPtr<AActor> Owner;
	TWeakObjectPtr<USceneComponent> Parent;
	TWeakObjectPtr<UMaterialInterface> NearInk, FarInk, Ink;
	double U = 100.0;
	TArray<TObjectPtr<UObject>>* Keep = nullptr;
	TArray<FPart> Parts;
	TMap<int64, int32> PartOf;
	/** The inks made, by picture (the far one by none), to hand each the bones' picture and the weather. */
	TMap<FString, TWeakObjectPtr<UMaterialInstanceDynamic>> Inks;
	TArray<FMan> Drawn;
	/** The bones' picture, what it holds (Wide texels a line) and the lines written since it was last sent. */
	TWeakObjectPtr<UTexture2D> Bones;
	int32 Lines = 0;
	std::vector<float> Cells;
	std::vector<uint8_t> Marked;
	std::vector<std::pair<int, int>> ToSend;
	uint32 Frame = 1;
	TArray<int32> MovingNow, MovingBefore;
	TArray<FTransform> OneAt, OneBefore;
	int32 SetsMade = 0, GrownTo = 0;
	TSet<int32> SetsLost;
	TSet<int64> HatsTried;
	FLinearColor Soil = FLinearColor(0.165f, 0.125f, 0.075f);
	float Rain = 0.0f, Snow = 0.0f;
	int64 ToldFrames = 0, ToldLines = 0, ToldRuns = 0, ToldAt[LandMen::Cloth::Levels] = {};
	double DrawnShare = 1.0; // (SetDrawnShare)
	/** (Speed, tc.Speed.PlainMen, Battle/LandClothPlain.h: the switch as last asked, in Grow and in Send; the sets that
	 * have a plainer far body; the men placed in one since Told) */
	int32 PlainNow = 0, PlainSets = 0;
	int64 ToldPlain = 0;
};
