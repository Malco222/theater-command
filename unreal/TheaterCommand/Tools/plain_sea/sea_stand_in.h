#pragma once

// The engine's names that AAirStage's sea uses, stood in for by as little as sea_laid_test.cpp needs: Tools/sea_waves/marks_shim.h
// has the vectors, the lists and the procedural mesh; this adds the paints, an actor's place in the world, weak pointers and
// object pointers that convert as the engine's do (so that what is ambiguous there is ambiguous here).

#include <map>
#include <memory>
#include <string>

#define UMaterialInterface FMarksPaint
#define UMaterialInstanceDynamic FMarksInk
#define TObjectPtr TMarksObjectPtr
#define FString FMarksString
#define FMath FMarksMath
#include "../sea_waves/marks_shim.h"
#undef UMaterialInterface
#undef UMaterialInstanceDynamic
#undef TObjectPtr
#undef FString
#undef FMath

struct FMath : FMarksMath
{
	using FMarksMath::Max;
	using FMarksMath::Min;
	static double Max(double A, float B) { return A >= B ? A : B; }
	static double RadiansToDegrees(double A) { return A * (180.0 / UE_DOUBLE_PI); }
	/** Some smooth, repeatable noise in the engine's place. */
	static float PerlinNoise2D(const FVector2D& At) { return static_cast<float>(0.6 * std::sin(2.1 * At.X + 0.7 * At.Y) * std::cos(1.3 * At.Y - 0.4 * At.X)); }
};

struct FLinearColor
{
	float R = 0.0f, G = 0.0f, B = 0.0f, A = 1.0f;
	FLinearColor() = default;
	FLinearColor(float InR, float InG, float InB, float InA = 1.0f) : R(InR), G(InG), B(InB), A(InA) {}
	FLinearColor(const FColor& From) : R(Light(From.R)), G(Light(From.G)), B(Light(From.B)), A(static_cast<float>(From.A) / 255.0f) {}
	FColor ToFColor(bool /*bSRGB*/) const { return FColor(Byte(R), Byte(G), Byte(B), static_cast<uint8>(A * 255.0f + 0.5f)); }
	bool operator==(const FLinearColor& O) const { return R == O.R && G == O.G && B == O.B && A == O.A; }

private:
	static float Light(uint8 Of) { return std::pow(static_cast<float>(Of) / 255.0f, 2.2f); }
	static uint8 Byte(float Of) { return static_cast<uint8>(std::pow(std::clamp(Of, 0.0f, 1.0f), 1.0f / 2.2f) * 255.0f + 0.5f); }
};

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
template <class T>
class TWeakObjectPtr
{
	T* P = nullptr;

public:
	TWeakObjectPtr() = default;
	TWeakObjectPtr(T* In) : P(In) {}
	T* Get() const;
};

struct FString
{
	std::string S;
	FString() = default;
	FString(const char* Text) : S(Text) {}
	const char* operator*() const { return S.c_str(); }
	bool operator==(const char* Text) const { return S == Text; }
	template <class... G>
	static FString Printf(const char* Format, G... Given)
	{
		char Text[512];
		std::snprintf(Text, sizeof(Text), Format, Given...);
		return FString(Text);
	}
};
#define ANSI_TO_TCHAR(x) (x)

class UTexture2D
{
public:
	int32 Side = 1;
	int32 GetSizeX() const { return Side; }
};

/** A paint as build_content.py makes it, by its name. */
class UMaterialInterface : public FMarksPaint
{
public:
	virtual ~UMaterialInterface() = default;
	std::string Name;
	virtual UMaterialInterface* GetBaseMaterial() { return this; }
	FString GetName() const { return FString(Name.c_str()); }
};
/** What has been made on this Mac (LoadObject). */
inline std::map<std::string, std::unique_ptr<UMaterialInterface>> PaintsMade;
enum { LOAD_NoWarn = 1, LOAD_Quiet = 2 };
template <class T>
T* LoadObject(void*, const char* Path, void*, int)
{
	const auto Found = PaintsMade.find(Path);
	return Found == PaintsMade.end() ? nullptr : Found->second.get();
}

class UMaterialInstanceDynamic : public UMaterialInterface
{
public:
	TObjectPtr<UMaterialInterface> Parent;
	std::map<std::string, float> Scalars;
	std::map<std::string, FLinearColor> Vectors;
	std::map<std::string, UTexture2D*> Textures;
	int Copied = 0;
	UMaterialInterface* GetBaseMaterial() override { return Parent; }
	static UMaterialInstanceDynamic* Create(UMaterialInterface* On, void*)
	{
		static std::vector<std::unique_ptr<UMaterialInstanceDynamic>> All;
		All.push_back(std::make_unique<UMaterialInstanceDynamic>());
		All.back()->Parent = On;
		return All.back().get();
	}
	void CopyParameterOverrides(UMaterialInstanceDynamic* From)
	{
		++Copied;
		Scalars = From->Scalars;
		Vectors = From->Vectors;
		Textures = From->Textures;
	}
	float K2_GetScalarParameterValue(const char* Of) const
	{
		const auto Found = Scalars.find(Of);
		return Found == Scalars.end() ? 0.0f : Found->second;
	}
	void SetScalarParameterValue(const char* Of, float To) { Scalars[Of] = To; }
	void SetTextureParameterValue(const char* Of, UTexture2D* To) { Textures[Of] = To; }
};

struct USceneComponent
{
};
enum class ECollisionEnabled
{
	NoCollision
};
class UTheaterStillMesh : public UProceduralMeshComponent
{
public:
	bool bUseAsyncCooking = true, bShown = true, bThere = false, bGone = false;
	static inline std::vector<std::unique_ptr<UTheaterStillMesh>> All;
	static UTheaterStillMesh* Make(void*, const char* Kind)
	{
		if (std::string(Kind) != "StageSea") MarksShim::Fail("a sheet of the sea by another name (tc.Speed.ProbeHide=StageSea finds them by it)");
		All.push_back(std::make_unique<UTheaterStillMesh>());
		return All.back().get();
	}
	void SetupAttachment(USceneComponent*) {}
	void SetCollisionEnabled(ECollisionEnabled) {}
	void SetCastShadow(bool bCasts)
	{
		if (bCasts) MarksShim::Fail("the sea casts a shadow");
	}
	void RegisterComponent() { bThere = true; }
	bool IsVisible() const { return bShown; }
	void SetVisibility(bool bTo) { bShown = bTo; }
};
template <>
inline UTheaterStillMesh* TWeakObjectPtr<UTheaterStillMesh>::Get() const { return P && !P->bGone ? P : nullptr; }

/** An actor's place: turned about the upright, one size each way. */
struct FTransform
{
	FVector At;
	double Yaw = 0.0, Size = 1.0;
	FVector TransformPosition(const FVector& P) const
	{
		const double C = std::cos(Yaw), S = std::sin(Yaw);
		return FVector(P.X * C - P.Y * S, P.X * S + P.Y * C, P.Z) * Size + At;
	}
	FVector InverseTransformPosition(const FVector& W) const
	{
		const double C = std::cos(Yaw), S = std::sin(Yaw);
		const FVector P = (W - At) / Size;
		return FVector(P.X * C + P.Y * S, P.Y * C - P.X * S, P.Z);
	}
};

struct FBattleEffects
{
	void SetLampShine(float) {}
};

namespace TheaterSpeed
{
	inline int32 Switch = 0;
	inline int32 PlainSea() { return Switch; }
}
