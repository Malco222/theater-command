#pragma once

// The engine's and the map's names that Campaign/CampaignPlainLand.cpp uses, stood in for by as little as laid_test.cpp needs. The
// strings and the lists are those of the campaign map's cloud preview (CoreMinimal.h of its stand-in headers); this adds the paints
// with what they have been told, meshes that wear one, and the map's actor with the members that file reads. What that file
// declares in the actor's own header is cut out of it (run.sh), so a word changed there is changed here.
#include "CoreMinimal.h"

#include "Campaign/CampaignGround.h"
#include "Campaign/PlainLand.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

#define UPROPERTY(...)
#define ANSI_TO_TCHAR(Text) (Text)

struct UObject
{
	std::string Called;
	virtual ~UObject() = default;
};
inline FString GetNameSafe(const UObject* One) { return One ? FString(One->Called) : FString("None"); }

/** Pointers as Unreal's: from and to a plain one without a word, and .Get(). */
template <class T>
class TObjectPtr
{
	T* P = nullptr;

public:
	TObjectPtr() = default;
	TObjectPtr(T* In) : P(In) {}
	T* Get() const { return P; }
	T* operator->() const { return P; }
	T& operator*() const { return *P; }
	operator T*() const { return P; }
};

struct UTexture2D : UObject {};
struct UMaterialInterface : UObject {};

struct UMaterialInstanceDynamic : UMaterialInterface
{
	TObjectPtr<UMaterialInterface> Parent;
	std::map<std::string, float> Numbers;
	std::map<std::string, FLinearColor> Colours;
	std::map<std::string, UTexture2D*> Pictures;
	static std::vector<std::unique_ptr<UMaterialInstanceDynamic>> All;
	static UMaterialInstanceDynamic* Create(UMaterialInterface* Parent, void* /*Outer*/)
	{
		All.push_back(std::make_unique<UMaterialInstanceDynamic>());
		All.back()->Parent = Parent;
		return All.back().get();
	}
	/** (All that the other was told, and nothing that this one was: as the engine's does, whatever parents the two have.) */
	void CopyParameterOverrides(UMaterialInstanceDynamic* From)
	{
		Numbers = From->Numbers;
		Colours = From->Colours;
		Pictures = From->Pictures;
	}
	float K2_GetScalarParameterValue(FName Name) { const auto At = Numbers.find(Name.S); return At == Numbers.end() ? 0.0f : At->second; }
	FLinearColor K2_GetVectorParameterValue(FName Name) { const auto At = Colours.find(Name.S); return At == Colours.end() ? FLinearColor(0.0f, 0.0f, 0.0f, 0.0f) : At->second; }
	UTexture2D* K2_GetTextureParameterValue(FName Name) { const auto At = Pictures.find(Name.S); return At == Pictures.end() ? nullptr : At->second; }
};

struct UProceduralMeshComponent : UObject
{
	UMaterialInterface* Wears = nullptr;
	void SetMaterial(int32 Section, UMaterialInterface* Material) { if (Section == 0) { Wears = Material; } }
};

/** The materials that were made: a path that is not among them loads nothing. */
extern std::map<std::string, UMaterialInterface*> OnDisk;
extern int Loads;
template <class T>
T* LoadObject(void* /*Outer*/, const char* Path)
{
	++Loads;
	const auto At = OnDisk.find(Path);
	return At == OnDisk.end() ? nullptr : At->second;
}

template <>
struct TKeyLess<FName>
{
	struct T { bool operator()(const FName& A, const FName& B) const { return A.S < B.S; } };
};

namespace TheaterSpeed
{
	int32 PlainLand();
}

/** Unreal's lists drop every one that is the same. */
template <class T>
struct TList : TArray<T>
{
	void Remove(const T& One) { this->D.erase(std::remove(this->D.begin(), this->D.end(), One), this->D.end()); }
};

class ACampaignMapActor
{
public:
	struct FLandSheet
	{
		UMaterialInterface* Material = nullptr;
		TMap<uint64, UProceduralMeshComponent*> Tiles;
	};
	struct FFineSheet
	{
		FCampaignGround Paint;
		bool bDressed = false;
		FLandSheet Land;
		UMaterialInstanceDynamic* LandPaint = nullptr;
		TList<UObject*> Kept;
	};
	TMap<int32, TSharedPtr<FFineSheet>> FineSheets;
	TList<TObjectPtr<UObject>> FineKeep;
	FCampaignGround Paint, WorldPaint;
	FLandSheet HomeLand, WorldLand;
	bool bTrueFields = false;
	TObjectPtr<UTexture2D> NoWatersPicture;
	TObjectPtr<UMaterialInstanceDynamic> LandMaterial, WorldLandMaterial;

#include "plain_land_members.inl"
};
