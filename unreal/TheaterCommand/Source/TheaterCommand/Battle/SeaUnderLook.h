#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "Battle/SeaUnderFilm.h"
#include "Engine/Scene.h"
#include "UObject/StrongObjectPtr.h"

#include <vector>

class UGameViewportClient;
class UMaterialInstanceDynamic;
class UTexture2D;
class UWorld;

/**
 * UNDER THE SEA AS A FILM SHOWS IT, the engine's side (the owner, 26 December 2026: "views of submarines underwater attacking
 * as well as depth charges"; the row "seaunder", -TheaterSeaUnderFilm=1). M_SeaUnder is laid over the whole picture while the
 * eye is under the water: what stands there keeps its paint and its shape, and the sea lights it (Battle/SeaUnderInk.inl).
 * This keeps its two pictures (Battle/SeaUnderFilm paints them once a battle, on another thread), hands it the numbers of
 * each frame, sets the camera's lens to go with it, and puts away what the engine would draw for nothing: the shadows and the haze
 * on things that are lit afresh, and everything see-through, which would be drawn over the water (spray, smoke, foam
 * and wakes, all of it above the sea's face). FSeaUnder (Battle/SeaUnder) says when; without the material none of it is made and
 * the view keeps November's green haze.
 */
class FSeaUnderLook
{
public:
	FSeaUnderLook() = default;
	~FSeaUnderLook();
	FSeaUnderLook(const FSeaUnderLook&) = delete;
	FSeaUnderLook& operator=(const FSeaUnderLook&) = delete;

	/** As the battle opens; false: this game has no M_SeaUnder. */
	bool Begin();
	/** The eye goes under: the pictures on the chip (waited for, if a dive comes that soon), the lens, what is put away. */
	void GoUnder(UWorld* World, FPostProcessSettings& Lens);
	/** One frame. Facing: the camera's own way. */
	void Tell(const SeaUnderFilm::Numbers& Now, const FVector& Facing, double UnitsPerMetre);
	/** Up again: what was put away is back (the lens is given back by the one who kept it). */
	void ComeUp();

private:
	struct FPainted { std::vector<uint8> Nets, Fuzz; };
	/** A picture of Side points and all its smaller levels, from the points of the first (four bytes each). */
	static UTexture2D* Picture(const TCHAR* Kind, int32 Side, const std::vector<uint8>& Points);
	void TakePictures();
	void PutAway(UWorld* World);

	TStrongObjectPtr<UMaterialInstanceDynamic> Ink;
	TStrongObjectPtr<UTexture2D> Nets, Fuzz, Clouds;
	TFuture<FPainted> Painting;
	TWeakObjectPtr<UGameViewportClient> Window;
	/** The window's show flags that were on and were put out. */
	TArray<int32> PutOut;
};
