#pragma once

#include "Battle/ShipCrewFleet.h"
#include "Battle/ShipDecks.h"
#include "CoreMinimal.h"
#include "UObject/ObjectPtr.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include <memory>
#include <utility>
#include <vector>

class AActor;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UObject;
class USceneComponent;
class UStaticMesh;

/**
 * The living crews of a stage's ships, drawn (the row "deckcrew", Battle/DECK-CREW.md; Brian, 25 December 2026: "What about
 * soldiers on deck", "Should they be jumping off if going down?"). Who they are, what each does and which of them are drawn
 * how finely is ShipCrew::Fleet's (plain C++, tested in the cloud); this turns its picture of a frame into Unreal's.
 *
 * They are drawn as the ground battle's far soldiers are (Battle/LandVat): a navy's men are one body whose every pose is in one
 * picture on the card, and each look at each size (near, far, a speck) is one instanced component on M_LandCrowd, its men each
 * a place and nine numbers. A navy's body is read and posed on a thread beside the game the first time a ship of hers is
 * laid; its pictures and its meshes are then handed over one a frame, so that no frame waits for them. Until a look has its
 * mesh at the size asked its men are drawn at another size it has, and until then not at all.
 *
 * Everything lies in the frame of the component it hangs on (the stage's root), in Unreal's units there.
 */
class FShipCrews
{
public:
	/** Kept: an array of the stage's that holds what is made here from the collector. bWhites: summer in warm water. bAtOnce:
	 * everything read and made in the frame that asks for it (a picture run). bOwnWater: her men jump and swim of themselves
	 * (the air battles: nobody else there shows men in the water). */
	FShipCrews(AActor* InOwner, USceneComponent* InParent, double InUnitsPerMetre, bool bInWhites, bool bInAtOnce, bool bOwnWater,
		TArray<TObjectPtr<UObject>>& InKept);
	~FShipCrews();
	FShipCrews(const FShipCrews&) = delete;
	FShipCrews& operator=(const FShipCrews&) = delete;

	/** Whether the men can be drawn at all: their ink is built and their files are there. Without, ships keep their still figures. */
	bool IsReady() const { return CrowdInk != nullptr && PlainInk != nullptr; }

	/** The still figures of a finer ship that her living crew stands in for, once one of hers is laid: runs of her near form's
	 * points (the first, how many), and how many points that form has. None where she has no crew. */
	bool Figures(const FString& FineName, std::vector<std::pair<uint32_t, uint32_t>>& OutRuns, uint32_t& OutNearPoints) const;
	/** Gives ship Id a crew. Class and Nation: the stage's. Manned: guns whose men the scene shows itself (a boat's or a merchant's
	 * deck gun in the sea battle: Battle/DeckCrewCore), by their mounts' places on her, metres ahead of amidships, to starboard
	 * and up: nobody of hers serves those. False: she has none, and keeps her still figures. */
	bool Lay(int32 Id, const FString& FineName, const ShipDecks::Grid& Decks, const FString& Class, const FString& Nation, const TArray<FVector>& Manned);

	/** What her model gives a crew: every man's post and her rails (kept as long as this is). Null where none of hers is laid. */
	const ShipCrew::Plan* PlanOf(const FString& FineName) const
	{
		const FFile* File = Files.Find(FineName);
		return File ? File->Her.get() : nullptr;
	}

	/** Who is aboard and what befell them; a frame is Begin, Sees and Lies for each ship, and then Draw here for its End. */
	ShipCrew::Fleet& Men() { return Fleet; }
	void Draw();
	/** Where men of hers have gone into the sea since this was last asked, in the frame of the component it hangs on (bOwnWater). */
	void TakeSplashes(std::vector<ShipCrew::Place>& Out);
	/** Every ship's crew gone, and nothing of theirs drawn. */
	void Clear();

private:
	struct FBody;
	struct FFile
	{
		std::shared_ptr<const ShipCrew::Plan> Her; // (null: no such file, or it does not read)
		std::vector<std::pair<uint32_t, uint32_t>> Runs;
		uint32_t NearPoints = 0;
	};
	/** One look of one kind at one size. */
	struct FPart
	{
		TWeakObjectPtr<UInstancedStaticMeshComponent> Copies;
		bool bTried = false;
		TArray<const ShipCrew::Drawn*> Now; // (this frame's men)
	};

	static int32 PartKey(int32 Of, int32 Look, int32 Size) { return (Of * 64 + Look) * 4 + Size; }
	FBody* BodyOf(int32 Kind);
	/** At most Most pictures and meshes made of what is read by now, those of Wanted first. */
	void MakeSome(int32 Most, const TArray<int32>& Wanted);
	/** One look at one size, or first the picture of its poses. False: nothing to be made of it now. */
	bool MakeOne(int32 Key);
	bool MakePicture(FBody& Of, int32 Size);
	bool MakePart(FBody& Of, int32 Key, FPart& Part);
	UInstancedStaticMeshComponent* AddCopies(UStaticMesh* Mesh, UMaterialInterface* Ink, bool bShadow, int32 PerMan);
	/** The places in At and Before (and in Carried, PerMan numbers apiece) sent as all the instances Copies has. */
	void Send(UInstancedStaticMeshComponent* Copies, int32 PerMan);
	void DrawRods(int32 Which, const std::vector<ShipCrew::Rod>& Rods);
	FTransform TransformOf(const ShipCrew::Stance& Man) const;

	TWeakObjectPtr<AActor> Owner;
	TWeakObjectPtr<USceneComponent> Parent;
	double U = 100.0;
	bool bWhites = false, bAtOnce = false;
	TArray<TObjectPtr<UObject>>& Kept;
	UMaterialInterface* CrowdInk = nullptr;       // (held by Kept)
	UMaterialInstanceDynamic* PlainInk = nullptr; // (held by Kept)
	ShipCrew::Fleet Fleet;
	ShipCrew::Picture Shown;
	TMap<FString, FFile> Files;
	TMap<FString, TUniquePtr<FBody>> Bodies;
	TMap<int32, FPart> Parts;
	TWeakObjectPtr<UInstancedStaticMeshComponent> Rods[3]; // hoses, ropes, water
	/** One component's places and numbers on their way to it (kept: no array made a frame). */
	TArray<FTransform> At, Before;
	TArray<float> Carried;
	/** Whether every look of every kind has been made, or tried, at every size. */
	bool bAllMade = false;
	double PictureBytes = 0.0;
};
