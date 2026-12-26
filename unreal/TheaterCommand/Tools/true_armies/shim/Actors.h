// The stand-ins for objects, components, meshes and materials: they keep what the game gives them, so that a test can look at it.
#pragma once
#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
#define UCLASS(...)
#define USTRUCT(...)
#define UENUM(...)
#define UFUNCTION(...)
#define UPROPERTY(...)
#define GENERATED_BODY(...)                                                                                                                                    \
public:                                                                                                                                                        \
	using Super = AActor;
#define UPARAM(...)
#define THEATERCOMMAND_API
#define PURE_VIRTUAL(...) ;
#define PROCEDURALMESHCOMPONENT_API
struct FObjectInitializer
{
	static const FObjectInitializer& Get()
	{
		static FObjectInitializer I;
		return I;
	}
};
class UWorld;
class AActor;
class UActorComponent;
enum
{
	NAME_None
};
struct FGCObject
{
};
class UObject
{
public:
	virtual ~UObject() {}
	UObject* Outer = nullptr;
	FName Named;
	UObject* GetOuter() const { return Outer; }
	virtual UWorld* GetWorld() const { return nullptr; }
	FString GetName() const { return FString(Named.S); }
	FName GetFName() const { return Named; }
	void MarkAsGarbage() {}
	void AddToRoot() {}
	virtual void BeginDestroy() {}
	bool bGone = false;
	void Rename(...) {}
};
template <class T> struct TObjectPtr
{
	T* P = nullptr;
	TObjectPtr() {}
	TObjectPtr(T* A) : P(A) {}
	TObjectPtr(std::nullptr_t) {}
	template <class U> TObjectPtr(const TObjectPtr<U>& O) : P(O.P) {}
	T* Get() const { return P; }
	operator T*() const { return P; }
	T* operator->() const { return P; }
	T& operator*() const { return *P; }
};
template <class T> struct TWeakObjectPtr
{
	T* P = nullptr;
	TWeakObjectPtr() {}
	TWeakObjectPtr(T* A) : P(A) {}
	TWeakObjectPtr(const TObjectPtr<T>& A) : P(A.P) {}
	T* Get() const { return P && !P->bGone ? P : nullptr; }
	bool IsValid() const { return Get() != nullptr; }
	T* operator->() const { return P; }
	explicit operator bool() const { return IsValid(); }
	void Reset() { P = nullptr; }
	bool operator==(const TWeakObjectPtr& O) const { return P == O.P; }
	bool operator<(const TWeakObjectPtr& O) const { return P < O.P; }
};
template <class T> struct TSubclassOf
{
	T* P = nullptr;
};
template <class T> bool IsValid(T* P) { return P && !P->bGone; }
struct FTransform
{
	FQuat Q;
	FVector T = FVector(0, 0, 0), S = FVector(1, 1, 1);
	static const FTransform Identity;
	FTransform() {}
	FTransform(const FQuat& A, const FVector& B = FVector(0, 0, 0), const FVector& C = FVector(1, 1, 1)) : Q(A), T(B), S(C) {}
	explicit FTransform(const FVector& B) : T(B) {}
	FTransform(const FRotator& R, const FVector& B, const FVector& C = FVector(1, 1, 1)) : Q(R), T(B), S(C) {}
	FVector TransformPosition(const FVector& P) const { return Q.RotateVector(P * S) + T; }
	FVector TransformVector(const FVector& P) const { return Q.RotateVector(P * S); }
	FVector TransformVectorNoScale(const FVector& P) const { return Q.RotateVector(P); }
	FVector InverseTransformPosition(const FVector& P) const
	{
		const FVector R = Q.UnrotateVector(P - T);
		return FVector(R.X / S.X, R.Y / S.Y, R.Z / S.Z);
	}
	FVector InverseTransformVectorNoScale(const FVector& P) const { return Q.UnrotateVector(P); }
	FVector InverseTransformVector(const FVector& P) const
	{
		const FVector R = Q.UnrotateVector(P);
		return FVector(R.X / S.X, R.Y / S.Y, R.Z / S.Z);
	}
	FTransform operator*(const FTransform& O) const { return FTransform(O.Q * Q, O.TransformPosition(T), S * O.S); }
	FVector GetLocation() const { return T; }
	FQuat GetRotation() const { return Q; }
	FVector GetScale3D() const { return S; }
};
inline const FTransform FTransform::Identity;
struct FAttachmentTransformRules
{
	static const FAttachmentTransformRules KeepRelativeTransform, KeepWorldTransform, SnapToTargetNotIncludingScale;
};
inline const FAttachmentTransformRules FAttachmentTransformRules::KeepRelativeTransform, FAttachmentTransformRules::KeepWorldTransform,
	FAttachmentTransformRules::SnapToTargetNotIncludingScale;
namespace ECollisionEnabled
{
enum Type
{
	NoCollision,
	QueryOnly,
	QueryAndPhysics
};
}
namespace EComponentMobility
{
enum Type
{
	Static,
	Stationary,
	Movable
};
}
namespace EEndPlayReason
{
enum Type
{
	Destroyed
};
}
class UActorComponent : public UObject
{
public:
	AActor* Owner = nullptr;
	AActor* GetOwner() const { return Owner; }
	virtual void RegisterComponent() { bRegistered = true; }
	bool bRegistered = false;
	bool IsRegistered() const { return bRegistered; }
	virtual void DestroyComponent(bool = false) { bGone = true; }
	void SetComponentTickEnabled(bool) {}
	UWorld* GetWorld() const override;
	void MarkRenderStateDirty() {}
	virtual void OnComponentDestroyed(bool) {}
	struct
	{
		bool bCanEverTick = false, bStartWithTickEnabled = false;
	} PrimaryComponentTick;
};
class USceneComponent : public UActorComponent
{
public:
	USceneComponent* Up = nullptr;
	FVector L = FVector(0, 0, 0), S = FVector(1, 1, 1);
	FQuat Q;
	bool bAbsL = false, bAbsR = false, bAbsS = false, bSeen = true, bHiddenInGame = false;
	TArray<USceneComponent*> Below;
	void SetupAttachment(USceneComponent* A)
	{
		Up = A;
		if (A) A->Below.Add(this);
	}
	void AttachToComponent(USceneComponent* A, const FAttachmentTransformRules&) { SetupAttachment(A); }
	USceneComponent* GetAttachParent() const { return Up; }
	void SetUsingAbsoluteLocation(bool b) { bAbsL = b; }
	void SetUsingAbsoluteRotation(bool b) { bAbsR = b; }
	void SetUsingAbsoluteScale(bool b) { bAbsS = b; }
	void SetAbsolute(bool a, bool b, bool c)
	{
		bAbsL = a;
		bAbsR = b;
		bAbsS = c;
	}
	void SetRelativeLocation(const FVector& V) { L = V; }
	void SetRelativeRotation(const FRotator& R) { Q = FQuat(R); }
	void SetRelativeRotation(const FQuat& R) { Q = R; }
	void SetRelativeScale3D(const FVector& V) { S = V; }
	FVector GetRelativeLocation() const { return L; }
	FVector GetRelativeScale3D() const { return S; }
	void SetRelativeLocationAndRotation(const FVector& V, const FRotator& R)
	{
		L = V;
		Q = FQuat(R);
	}
	void SetRelativeLocationAndRotation(const FVector& V, const FQuat& R)
	{
		L = V;
		Q = R;
	}
	void SetRelativeTransform(const FTransform& T)
	{
		L = T.T;
		Q = T.Q;
		S = T.S;
	}
	FTransform GetRelativeTransform() const { return FTransform(Q, L, S); }
	FTransform World() const
	{
		const FTransform Mine(Q, L, S);
		if (!Up) return Mine;
		const FTransform P = Up->World();
		FTransform O = Mine * P;
		if (bAbsL) O.T = L;
		if (bAbsR) O.Q = Q;
		if (bAbsS) O.S = S;
		return O;
	}
	const FTransform GetComponentTransform() const { return World(); }
	FVector GetComponentLocation() const { return World().T; }
	FVector GetComponentScale() const { return World().S; }
	void SetWorldTransform(const FTransform& T)
	{
		check(!Up || (bAbsL && bAbsR && bAbsS));
		L = T.T;
		Q = T.Q;
		S = T.S;
	}
	void SetWorldLocation(const FVector& V) { L = V; }
	void SetWorldRotation(const FRotator& R) { Q = FQuat(R); }
	void SetWorldRotation(const FQuat& R) { Q = R; }
	void SetWorldScale3D(const FVector& V) { S = V; }
	void SetWorldLocationAndRotation(const FVector& V, const FRotator& R)
	{
		L = V;
		Q = FQuat(R);
	}
	void SetVisibility(bool b, bool bAll = false)
	{
		bSeen = b;
		if (bAll)
			for (USceneComponent* C : Below) C->SetVisibility(b, true);
	}
	bool IsVisible() const { return bSeen; }
	bool GetVisibleFlag() const { return bSeen; }
	void SetHiddenInGame(bool b, bool = false) { bHiddenInGame = b; }
	void SetMobility(int) {}
};
enum class ELightUnits : uint8
{
	Unitless,
	Candelas,
	Lumens,
	EV
};
class UPointLightComponent : public USceneComponent
{
public:
	float Intensity = 0.0f, AttenuationRadius = 1000.0f, SpecularScale = 1.0f;
	FLinearColor Colour = FLinearColor::White;
	ELightUnits IntensityUnits = ELightUnits::Candelas;
	bool bUseInverseSquaredFalloff = true, bCastShadows = true;
	void SetIntensity(float A) { Intensity = A; }
	void SetLightColor(const FLinearColor& C, bool = true) { Colour = C; }
	void SetAttenuationRadius(float A) { AttenuationRadius = A; }
	void SetSpecularScale(float A) { SpecularScale = A; }
	void SetCastShadows(bool b) { bCastShadows = b; }
};
class UMaterialInterface : public UObject
{
public:
	FString Is;
};
class UMaterial : public UMaterialInterface
{
};
class UTexture : public UObject
{
};
class UTexture2D;
class UTextureRenderTarget2D;
class UMaterialInstanceDynamic : public UMaterialInterface
{
public:
	static UMaterialInstanceDynamic* Create(UMaterialInterface* A, UObject*, FName = FName())
	{
		auto* M = new UMaterialInstanceDynamic;
		if (A) M->Is = A->Is;
		return M;
	}
	void SetScalarParameterValue(FName, float) {}
	void SetVectorParameterValue(FName, const FLinearColor&) {}
	void SetTextureParameterValue(FName, UTexture*) {}
	void CopyParameterOverrides(UMaterialInterface*) {}
};
struct FPrimitiveSceneProxy;
struct FRegisterComponentContext;
class UPrimitiveComponent : public USceneComponent
{
public:
	virtual FPrimitiveSceneProxy* CreateSceneProxy() { return nullptr; }
	virtual void CreateRenderState_Concurrent(FRegisterComponentContext*) {}
	bool bShade = true;
	TArray<UMaterialInterface*> Inks;
	void SetCollisionEnabled(int) {}
	void SetCastShadow(bool b) { CastShadow = bShade = b; }
	virtual void SetMaterial(int32 K, UMaterialInterface* M)
	{
		while (Inks.Num() <= K) Inks.Add(nullptr);
		Inks[K] = M;
	}
	UMaterialInterface* GetMaterial(int32 K) const { return Inks.IsValidIndex(K) ? Inks[K] : nullptr; }
	void SetReceivesDecals(bool) {}
	void SetTranslucentSortPriority(int32) {}
	void SetRenderCustomDepth(bool) {}
	void SetCullDistance(float) {}
	void SetBoundsScale(float) {}
	void SetAffectDistanceFieldLighting(bool) {}
	void SetVisibleInRayTracing(bool) {}
	void SetGenerateOverlapEvents(bool) {}
	void SetCanEverAffectNavigation(bool) {}
	bool bUseAsOccluder = true, bCastDynamicShadow = true, bAffectDistanceFieldLighting = true, bCastContactShadow = true, bCastFarShadow = false,
		 CastShadow = true;
};
class UMeshComponent : public UPrimitiveComponent
{
};
class UStaticMesh : public UObject
{
public:
	FString Shape;
};
class UStaticMeshComponent : public UMeshComponent
{
public:
	UStaticMesh* M = nullptr;
	bool SetStaticMesh(UStaticMesh* A)
	{
		M = A;
		return true;
	}
	UStaticMesh* GetStaticMesh() const { return M; }
};
class UInstancedStaticMeshComponent : public UStaticMeshComponent
{
};
struct FText
{
	FString S;
	static FText FromString(const FString& A) { return FText{A}; }
	static FText AsNumber(int32 V) { return FText{FString::FromInt(V)}; }
	static FText GetEmpty() { return FText(); }
	FString ToString() const { return S; }
};
enum
{
	EHTA_Left,
	EHTA_Center,
	EHTA_Right
};
enum
{
	EVRTA_TextTop,
	EVRTA_TextCenter,
	EVRTA_TextBottom
};
class UFont : public UObject
{
};
class UTextRenderComponent : public UPrimitiveComponent
{
public:
	FText Words;
	float Size = 1;
	FColor Ink = FColor(255, 255, 255);
	void SetText(const FText& T) { Words = T; }
	void SetHorizontalAlignment(int) {}
	void SetVerticalAlignment(int) {}
	void SetWorldSize(float V) { Size = V; }
	void SetTextRenderColor(const FColor& C) { Ink = C; }
	void SetTextMaterial(UMaterialInterface* M) { SetMaterial(0, M); }
	void SetFont(UFont*) {}
	void SetXScale(float) {}
	void SetYScale(float) {}
	void SetHorizSpacingAdjust(float) {}
	FVector GetTextLocalSize() const { return FVector(0, Size * Words.S.Len() * 0.6, Size); }
	FVector GetTextWorldSize() const { return GetTextLocalSize(); }
};
struct FProcMeshTangent
{
	FVector TangentX = FVector(1, 0, 0);
	bool bFlipTangentY = false;
	FProcMeshTangent() {}
	FProcMeshTangent(float X, float Y, float Z) : TangentX(X, Y, Z) {}
	FProcMeshTangent(const FVector& V, bool b) : TangentX(V), bFlipTangentY(b) {}
};
struct FProcMeshVertex
{
	FVector Position, Normal;
	FProcMeshTangent Tangent;
	FColor Color;
	FVector2D UV0, UV1, UV2, UV3;
};
struct FProcMeshSection
{
	FBox SectionLocalBox;
	TArray<FProcMeshVertex> ProcVertexBuffer;
	TArray<uint32> ProcIndexBuffer;
	bool bSectionVisible = true;
};
class UProceduralMeshComponent : public UMeshComponent
{
public:
	TArray<FProcMeshSection> Sec;
	explicit UProceduralMeshComponent(const FObjectInitializer& = FObjectInitializer::Get()) {}
	void CreateMeshSection(int32 K, const TArray<FVector>& V, const TArray<int32>& T, const TArray<FVector>& N, const TArray<FVector2D>& U,
						   const TArray<FColor>& C, const TArray<FProcMeshTangent>&, bool)
	{
		while (Sec.Num() <= K) Sec.Add(FProcMeshSection());
		FProcMeshSection& Z = Sec[K];
		Z = FProcMeshSection();
		Z.ProcVertexBuffer.SetNum(V.Num());
		for (int32 I = 0; I < V.Num(); ++I)
		{
			auto& P = Z.ProcVertexBuffer[I];
			P.Position = V[I];
			P.Normal = I < N.Num() ? N[I] : FVector(0, 0, 1);
			P.Color = I < C.Num() ? C[I] : FColor(255, 255, 255);
			P.UV0 = I < U.Num() ? U[I] : FVector2D(0, 0);
			Z.SectionLocalBox += V[I];
		}
		for (int32 I : T) Z.ProcIndexBuffer.Add((uint32)I);
	}
	void CreateMeshSection(int32 K, const TArray<FVector>& V, const TArray<int32>& T, const TArray<FVector>& N, const TArray<FVector2D>& U,
						   const TArray<FVector2D>&, const TArray<FVector2D>&, const TArray<FVector2D>&, const TArray<FColor>& C,
						   const TArray<FProcMeshTangent>& G, bool b)
	{
		CreateMeshSection(K, V, T, N, U, C, G, b);
	}
	void CreateMeshSection_LinearColor(int32 K, const TArray<FVector>& V, const TArray<int32>& T, const TArray<FVector>& N, const TArray<FVector2D>& U,
									   const TArray<FVector2D>&, const TArray<FVector2D>&, const TArray<FVector2D>&, const TArray<FLinearColor>& C,
									   const TArray<FProcMeshTangent>& G, bool b)
	{
		CreateMeshSection_LinearColor(K, V, T, N, U, C, G, b);
	}
	struct
	{
		FVector Origin = FVector(0, 0, 0), BoxExtent = FVector(0, 0, 0);
		double SphereRadius = 0;
	} Bounds;
	static void* StaticClass() { return nullptr; }
	void CreateMeshSection_LinearColor(int32 K, const TArray<FVector>& V, const TArray<int32>& T, const TArray<FVector>& N, const TArray<FVector2D>& U,
									   const TArray<FLinearColor>& C, const TArray<FProcMeshTangent>& G, bool b, bool = false)
	{
		TArray<FColor> D;
		for (const FLinearColor& X : C) D.Add(X.ToFColor(false));
		CreateMeshSection(K, V, T, N, U, D, G, b);
	}
	int32 Changes = 0; // (how often a section's points were moved in place)
	void UpdateMeshSection(int32 K, const TArray<FVector>& V, const TArray<FVector>&, const TArray<FVector2D>& U, const TArray<FColor>& C,
						   const TArray<FProcMeshTangent>&)
	{
		if (!Sec.IsValidIndex(K) || V.Num() != Sec[K].ProcVertexBuffer.Num()) return; // (as the engine: it changes no count)
		++Changes;
		Sec[K].SectionLocalBox = FBox();
		for (int32 I = 0; I < V.Num(); ++I)
		{
			Sec[K].ProcVertexBuffer[I].Position = V[I];
			if (C.Num() == V.Num()) Sec[K].ProcVertexBuffer[I].Color = C[I];
			if (U.Num() == V.Num()) Sec[K].ProcVertexBuffer[I].UV0 = U[I];
			Sec[K].SectionLocalBox += V[I];
		}
	}
	void ClearMeshSection(int32 K)
	{
		if (Sec.IsValidIndex(K)) Sec[K] = FProcMeshSection();
	}
	void ClearAllMeshSections() { Sec.Reset(); }
	int32 GetNumSections() const { return Sec.Num(); }
	FProcMeshSection* GetProcMeshSection(int32 K) { return Sec.IsValidIndex(K) ? &Sec[K] : nullptr; }
	void SetMeshSectionVisible(int32 K, bool b)
	{
		if (Sec.IsValidIndex(K)) Sec[K].bSectionVisible = b;
	}
	bool bUseAsyncCooking = false, bUseComplexAsSimpleCollision = false;
};
struct FPrimitiveSceneProxy;
struct FRegisterComponentContext;
class AActor : public UObject
{
public:
	USceneComponent* RootComponent = nullptr;
	UWorld* W = nullptr;
	bool bHid = false, bTicks = true;
	TArray<UActorComponent*> Comps;
	struct
	{
		bool bCanEverTick = false, bStartWithTickEnabled = true;
		int TickGroup = 0;
	} PrimaryActorTick;
	AActor() {}
	explicit AActor(const FObjectInitializer&) {}
	template <class T> T* CreateDefaultSubobject(const char* N)
	{
		T* C = new T;
		C->Named = FName(N);
		C->Owner = this;
		C->Outer = this;
		Comps.Add(C);
		return C;
	}
	virtual void Tick(float) {}
	virtual void BeginPlay() {}
	virtual void EndPlay(const EEndPlayReason::Type) {}
	UWorld* GetWorld() const override { return W; }
	bool Destroy(bool = false)
	{
		bGone = true;
		return true;
	}
	void SetActorTickEnabled(bool b) { bTicks = b; }
	bool IsActorTickEnabled() const { return bTicks; }
	USceneComponent* GetRootComponent() const { return RootComponent; }
	void SetRootComponent(USceneComponent* C) { RootComponent = C; }
	FVector GetActorLocation() const { return RootComponent ? RootComponent->L : FVector(0, 0, 0); }
	bool SetActorLocation(const FVector& V)
	{
		if (RootComponent) RootComponent->L = V;
		return true;
	}
	FRotator R;
	FRotator GetActorRotation() const { return R; }
	bool SetActorRotation(const FRotator& A)
	{
		R = A;
		if (RootComponent) RootComponent->Q = FQuat(A);
		return true;
	}
	bool SetActorRotation(const FQuat& A)
	{
		if (RootComponent) RootComponent->Q = A;
		return true;
	}
	bool SetActorLocationAndRotation(const FVector& V, const FRotator& A)
	{
		SetActorLocation(V);
		return SetActorRotation(A);
	}
	bool SetActorLocationAndRotation(const FVector& V, const FQuat& A)
	{
		SetActorLocation(V);
		return SetActorRotation(A);
	}
	FQuat GetActorQuat() const { return RootComponent ? RootComponent->Q : FQuat(); }
	void SetActorScale3D(const FVector& V)
	{
		if (RootComponent) RootComponent->S = V;
	}
	FVector GetActorScale3D() const { return RootComponent ? RootComponent->S : FVector(1, 1, 1); }
	FTransform GetActorTransform() const { return RootComponent ? RootComponent->World() : FTransform(); }
	const FTransform ActorToWorld() const { return GetActorTransform(); }
	void SetActorHiddenInGame(bool b) { bHid = b; }
	bool IsHidden() const { return bHid; }
	bool IsActorBeingDestroyed() const { return bGone; }
	void SetActorEnableCollision(bool) {}
	FVector GetActorForwardVector() const { return GetActorQuat().RotateVector(FVector(1, 0, 0)); }
	void SetActorTransform(const FTransform& T)
	{
		SetActorLocation(T.T);
		SetActorRotation(T.Q);
		SetActorScale3D(T.S);
	}
};
struct FActorSpawnParameters
{
	AActor* Owner = nullptr;
};
/** Where the picture is taken from: a test sets it. */
/** The actors of one kind that stand in the world: here none but the map, which nothing asks for this way. */
template <class T> struct TActorIterator
{
	explicit TActorIterator(UWorld*) {}
	explicit operator bool() const { return false; }
	TActorIterator& operator++() { return *this; }
	T* operator*() const { return nullptr; }
	T* operator->() const { return nullptr; }
};
class APlayerCameraManager : public AActor
{
public:
	FVector From = FVector(0, 0, 0);
	FRotator Looks;
	float Lens = 90;
	FVector GetCameraLocation() const { return From; }
	FRotator GetCameraRotation() const { return Looks; }
	float GetFOVAngle() const { return Lens; }
};
class APlayerController : public AActor
{
public:
	TObjectPtr<APlayerCameraManager> PlayerCameraManager;
};
class UWorld : public UObject
{
public:
	double Now = 0;
	APlayerController* Viewer = nullptr;
	APlayerController* GetFirstPlayerController() const { return Viewer; }
	double GetTimeSeconds() const { return Now; }
	double GetRealTimeSeconds() const { return Now; }
	float GetDeltaSeconds() const { return 1.0f / 60; }
	TArray<AActor*> Actors;
	template <class T> T* SpawnActor()
	{
		T* A = new T;
		A->W = this;
		Actors.Add(A);
		return A;
	}
	template <class T> T* SpawnActor(const FVector& At, const FRotator& Facing)
	{
		T* A = SpawnActor<T>();
		A->SetActorLocationAndRotation(At, Facing);
		return A;
	}
};
inline UWorld* UActorComponent::GetWorld() const { return Owner ? Owner->GetWorld() : nullptr; }
template <class T> T* NewObject(UObject* Outer, FName N = FName())
{
	T* C = new T;
	C->Outer = Outer;
	C->Named = N;
	if constexpr (std::is_base_of_v<UActorComponent, T>)
	{
		if (AActor* A = dynamic_cast<AActor*>(Outer))
		{
			C->Owner = A;
			A->Comps.Add(C);
		}
	}
	return C;
}
template <class T, class U> T* Cast(U* P) { return dynamic_cast<T*>(P); }
template <class T, class U> T* Cast(const TObjectPtr<U>& P) { return dynamic_cast<T*>(P.P); }
inline FName MakeUniqueObjectName(UObject*, void*, FName N) { return N; }
enum { LOAD_NoWarn = 1, LOAD_Quiet = 2 };
template <class T> T* LoadObject(UObject*, const TCHAR* N, const TCHAR* = nullptr, uint32 = 0)
{
	T* O = new T;
	O->Named = FName(N);
	return O;
}
template <class T> T* GetDefault()
{
	static T D;
	return &D;
}
struct FIntRect
{
	FIntPoint Min, Max;
	FIntRect() {}
	FIntRect(FIntPoint A, FIntPoint B) : Min(A), Max(B) {}
	FIntRect(int32 a, int32 b, int32 c, int32 d) : Min(a, b), Max(c, d) {}
};
struct FVector4
{
	double X = 0, Y = 0, Z = 0, W = 1;
	FVector4() {}
	FVector4(double a, double b, double c, double d) : X(a), Y(b), Z(c), W(d) {}
	FVector4(const FVector& V, double d) : X(V.X), Y(V.Y), Z(V.Z), W(d) {}
	explicit operator FVector() const { return FVector(X, Y, Z); }
};
struct FDateTime
{
	int64 T = 0;
	static FDateTime MinValue() { return FDateTime(); }
	static FDateTime Now() { return FDateTime(); }
	bool operator==(const FDateTime& O) const { return T == O.T; }
	bool operator!=(const FDateTime& O) const { return T != O.T; }
	int64 GetTicks() const { return T; }
};
struct FTimerHandle
{
};
struct FDelegateHandle
{
	int32 Of = 0;
	bool IsValid() const { return Of != 0; }
	void Reset() { Of = 0; }
};
enum ELevelTick
{
	LEVELTICK_All
};
struct FWorldDelegates
{
	/** (Said by a test itself, at the end of each of its frames.) */
	struct FTold
	{
		std::vector<std::pair<int32, std::function<void(UWorld*, ELevelTick, float)>>> To;
		int32 Given;
		template <class T> FDelegateHandle AddUObject(T* Who, void (T::*What)(UWorld*, ELevelTick, float))
		{
			To.push_back({++Given, [Who, What](UWorld* Ticked, ELevelTick Kind, float Seconds) { (Who->*What)(Ticked, Kind, Seconds); }});
			return FDelegateHandle{Given};
		}
		void Remove(const FDelegateHandle& Which)
		{
			std::erase_if(To, [&](const auto& One) { return One.first == Which.Of; });
		}
		void Broadcast(UWorld* Ticked, ELevelTick Kind, float Seconds)
		{
			for (auto& One : To) One.second(Ticked, Kind, Seconds);
		}
	};
	inline static FTold OnWorldPostActorTick{{}, 0};
};
struct FStreamableHandle;
struct FGuid
{
};
namespace UE
{
namespace Tasks
{
template <class T> struct TTask
{
	bool IsValid() const { return false; }
	void Wait() {}
	bool IsCompleted() const { return true; }
};
} // namespace Tasks
} // namespace UE
struct FMargin
{
	float L = 0, T = 0, R = 0, B = 0;
	FMargin() {}
	FMargin(float A) {}
	FMargin(float A, float B) {}
	FMargin(float A, float B, float C, float D) {}
};
