// Unreal's objects, actors, pictures and files as the campaign's screens use them, written for the drawing tool. An object is a
// plain C++ object here: nothing collects it, nothing is drawn in 3D. What the game gives a mesh, a light or a sound is kept or let go.
#pragma once
#include "CoreMinimal.h"
#include "SlateBase.h"
#define UCLASS(...)
#define USTRUCT(...)
#define UENUM(...)
#define UFUNCTION(...)
#define UPROPERTY(...)
#define UPARAM(...)
#define UMETA(...)
#define UINTERFACE(...)
#define THEATERCOMMAND_API
#define PROCEDURALMESHCOMPONENT_API
#define PURE_VIRTUAL(...) ;
#define TC_JOIN2(a, b, c) a##b##c
#define TC_JOIN(a, b, c) TC_JOIN2(a, b, c)
#define GENERATED_BODY(...) TC_JOIN(TC_FILE, _, __LINE__) // (each "X.generated.h" says for its lines what stands above the class: gen.py)
#define GENERATED_UCLASS_BODY(...) GENERATED_BODY()
#define GENERATED_USTRUCT_BODY(...)
struct FTransform
{
	FQuat Q;
	FVector T = FVector(0, 0, 0), S = FVector(1, 1, 1);
	static const FTransform Identity;
	FTransform() {}
	FTransform(const FQuat& A, const FVector& B = FVector(0, 0, 0), const FVector& C = FVector(1, 1, 1)) : Q(A), T(B), S(C) {}
	explicit FTransform(const FVector& B) : T(B) {}
	explicit FTransform(const FRotator& R) : Q(R.Quaternion()) {}
	FTransform(const FRotator& R, const FVector& B, const FVector& C = FVector(1, 1, 1)) : Q(R.Quaternion()), T(B), S(C) {}
	FVector TransformPosition(const FVector& P) const { return Q.RotateVector(P * S) + T; }
	FVector TransformVector(const FVector& P) const { return Q.RotateVector(P * S); }
	FVector TransformVectorNoScale(const FVector& P) const { return Q.RotateVector(P); }
	FVector InverseTransformPosition(const FVector& P) const {
		const FVector R = Q.UnrotateVector(P - T);
		return FVector(R.X / S.X, R.Y / S.Y, R.Z / S.Z);
	}
	FVector InverseTransformVector(const FVector& P) const {
		const FVector R = Q.UnrotateVector(P);
		return FVector(R.X / S.X, R.Y / S.Y, R.Z / S.Z);
	}
	FVector InverseTransformVectorNoScale(const FVector& P) const { return Q.UnrotateVector(P); }
	FTransform operator*(const FTransform& O) const { return FTransform(O.Q * Q, O.TransformPosition(T), S * O.S); }
	FVector GetLocation() const { return T; }
	FVector GetTranslation() const { return T; }
	FQuat GetRotation() const { return Q; }
	FVector GetScale3D() const { return S; }
	FRotator Rotator() const { return Q.Rotator(); }
	void SetLocation(const FVector& V) { T = V; }
	void SetTranslation(const FVector& V) { T = V; }
	void SetRotation(const FQuat& V) { Q = V; }
	void SetScale3D(const FVector& V) { S = V; }
};
inline const FTransform FTransform::Identity;
struct FBoxSphereBounds
{
	FVector Origin = FVector(0, 0, 0), BoxExtent = FVector(0, 0, 0);
	double SphereRadius = 0;
	FBoxSphereBounds() {}
	FBoxSphereBounds(const FVector& O, const FVector& B, double R) : Origin(O), BoxExtent(B), SphereRadius(R) {}
	explicit FBoxSphereBounds(const FBox& B) : Origin(B.GetCenter()), BoxExtent(B.GetExtent()), SphereRadius(B.GetExtent().Size()) {}
	FBox GetBox() const { return FBox(Origin - BoxExtent, Origin + BoxExtent); }
};
struct FAttachmentTransformRules
{
	static const FAttachmentTransformRules KeepRelativeTransform, KeepWorldTransform, SnapToTargetNotIncludingScale, SnapToTargetIncludingScale;
};
inline const FAttachmentTransformRules FAttachmentTransformRules::KeepRelativeTransform, FAttachmentTransformRules::KeepWorldTransform,
	FAttachmentTransformRules::SnapToTargetNotIncludingScale, FAttachmentTransformRules::SnapToTargetIncludingScale;
struct FDetachmentTransformRules
{
	static const FDetachmentTransformRules KeepWorldTransform, KeepRelativeTransform;
};
inline const FDetachmentTransformRules FDetachmentTransformRules::KeepWorldTransform, FDetachmentTransformRules::KeepRelativeTransform;
namespace ECollisionEnabled { enum Type { NoCollision, QueryOnly, PhysicsOnly, QueryAndPhysics }; }
namespace EComponentMobility { enum Type { Static, Stationary, Movable }; }
namespace EEndPlayReason { enum Type { Destroyed, LevelTransition, EndPlayInEditor, RemovedFromWorld, Quit }; }
enum ETickingGroup { TG_PrePhysics, TG_StartPhysics, TG_DuringPhysics, TG_EndPhysics, TG_PostPhysics, TG_PostUpdateWork, TG_LastDemotable, TG_NewlySpawned };
enum ELevelTick { LEVELTICK_TimeOnly, LEVELTICK_ViewportsOnly, LEVELTICK_All, LEVELTICK_PauseTick };
struct FActorComponentTickFunction {};
struct FTickFunctionLike
{
	bool bCanEverTick = false, bStartWithTickEnabled = true, bTickEvenWhenPaused = false;
	int TickGroup = 0;
	float TickInterval = 0;
};
class UActorComponent : public UObject
{
public:
	AActor* Owner = nullptr;
	AActor* GetOwner() const { return Owner; }
	virtual void RegisterComponent() { bRegistered = true; }
	virtual void UnregisterComponent() { bRegistered = false; }
	bool bRegistered = false, bAutoActivate = true;
	bool IsRegistered() const { return bRegistered; }
	virtual void OnRegister() {}
	virtual void OnUnregister() {}
	virtual void BeginPlay() {}
	virtual void TickComponent(float, ELevelTick, FActorComponentTickFunction*) {}
	virtual void DestroyComponent(bool = false) { bGone = true; }
	virtual void OnComponentDestroyed(bool) {}
	void SetComponentTickEnabled(bool) {}
	virtual void Activate(bool = false) {}
	virtual void Deactivate() {}
	UWorld* GetWorld() const override;
	void MarkRenderStateDirty() {}
	void MarkRenderDynamicDataDirty() {}
	void MarkRenderTransformDirty() {}
	FTickFunctionLike PrimaryComponentTick;
};
class USceneComponent : public UActorComponent
{
public:
	USceneComponent* Up = nullptr;
	FVector L = FVector(0, 0, 0), S = FVector(1, 1, 1);
	FQuat Q;
	bool bAbsL = false, bAbsR = false, bAbsS = false, bSeen = true, bHiddenInGame = false;
	TArray<USceneComponent*> Below;
	void SetupAttachment(USceneComponent* A, const FName& = FName())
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
	void SetRelativeRotation(const FRotator& R) { Q = R.Quaternion(); }
	void SetRelativeRotation(const FQuat& R) { Q = R; }
	void SetRelativeScale3D(const FVector& V) { S = V; }
	FVector GetRelativeLocation() const { return L; }
	FVector GetRelativeScale3D() const { return S; }
	void SetRelativeLocationAndRotation(const FVector& V, const FRotator& R)
	{
		L = V;
		Q = R.Quaternion();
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
		L = T.T;
		Q = T.Q;
		S = T.S;
	}
	void SetWorldLocation(const FVector& V) { L = V; }
	void SetWorldRotation(const FRotator& R) { Q = R.Quaternion(); }
	void SetWorldRotation(const FQuat& R) { Q = R; }
	void SetWorldScale3D(const FVector& V) { S = V; }
	void SetWorldLocationAndRotation(const FVector& V, const FRotator& R)
	{
		L = V;
		Q = R.Quaternion();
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
	void DetachFromComponent(const FDetachmentTransformRules&) { Up = nullptr; }
	FRotator GetComponentRotation() const { return World().Q.Rotator(); }
	FQuat GetComponentQuat() const { return World().Q; }
	FRotator GetRelativeRotation() const { return Q.Rotator(); }
	FVector GetForwardVector() const { return World().Q.RotateVector(FVector(1, 0, 0)); }
	FVector GetRightVector() const { return World().Q.RotateVector(FVector(0, 1, 0)); }
	FVector GetUpVector() const { return World().Q.RotateVector(FVector(0, 0, 1)); }
	const TArray<USceneComponent*>& GetAttachChildren() const { return Below; }
	int Mobility = 0;
};

enum class ELightUnits : uint8 { Unitless, Candelas, Lumens, EV };
class UMaterialInterface;
class ULightComponent : public USceneComponent
{
public:
	float Intensity = 0, AttenuationRadius = 1000, SpecularScale = 1, SourceRadius = 0, InnerConeAngle = 0, OuterConeAngle = 44;
	FColor LightColor = FColor(255, 255, 255);
	bool CastShadows = true, bAtmosphereSunLight = false, bUseTemperature = false;
	ELightUnits IntensityUnits = ELightUnits::Candelas;
	void SetIntensity(float A) { Intensity = A; }
	void SetLightColor(const FLinearColor& A, bool = true) { LightColor = A.ToFColor(true); }
	void SetAttenuationRadius(float A) { AttenuationRadius = A; }
	void SetSpecularScale(float A) { SpecularScale = A; }
	void SetCastShadows(bool b) { CastShadows = b; }
	template <class... X> void SetDynamicShadowDistanceMovableLight(X...) {}
	template <class... X> void SetSourceAngle(X...) {}
	template <class... X> void SetTemperature(X...) {}
};
class UDirectionalLightComponent : public ULightComponent {};
class UPointLightComponent : public ULightComponent {};
class USpotLightComponent : public UPointLightComponent {};
class USkyLightComponent : public ULightComponent {};
class UExponentialHeightFogComponent : public USceneComponent {};
class USkyAtmosphereComponent : public USceneComponent {};
class UVolumetricCloudComponent : public USceneComponent {};
class UPostProcessComponent : public USceneComponent {};
class UDecalComponent : public USceneComponent {};
class UBoxComponent : public USceneComponent {};
class USpringArmComponent : public USceneComponent
{
public:
	float TargetArmLength = 300, CameraLagSpeed = 10, CameraRotationLagSpeed = 10;
	bool bDoCollisionTest = false, bEnableCameraLag = false, bEnableCameraRotationLag = false, bUsePawnControlRotation = false;
	bool bInheritPitch = true, bInheritYaw = true, bInheritRoll = true;
	inline static const FName SocketName = FName("SpringEndpoint");
	FVector SocketOffset = FVector(0, 0, 0), TargetOffset = FVector(0, 0, 0);
};
enum EAutoExposureMethod { AEM_Histogram, AEM_Basic, AEM_Manual };
struct FPostProcessSettings
{
	bool bOverride_AutoExposureApplyPhysicalCameraExposure = false, bOverride_AutoExposureBias = false, bOverride_AutoExposureMethod = false, bOverride_BloomIntensity = false, bOverride_BloomThreshold = false, bOverride_ColorContrast = false, bOverride_ColorGainHighlights = false, bOverride_ColorGainShadows = false, bOverride_ColorGamma = false, bOverride_ColorSaturation = false, bOverride_DepthOfFieldFocalDistance = false, bOverride_DepthOfFieldFstop = false, bOverride_DepthOfFieldSensorWidth = false, bOverride_FilmGrainIntensity = false, bOverride_FilmToe = false, bOverride_MotionBlurAmount = false, bOverride_VignetteIntensity = false;
	EAutoExposureMethod AutoExposureMethod = AEM_Histogram;
	float AutoExposureApplyPhysicalCameraExposure = 0, AutoExposureBias = 0, BloomIntensity = 0, BloomThreshold = 0, DepthOfFieldFocalDistance = 0, DepthOfFieldFstop = 0, DepthOfFieldSensorWidth = 0, FilmGrainIntensity = 0, FilmToe = 0, MotionBlurAmount = 0, VignetteIntensity = 0;
	FVector4 ColorContrast, ColorGainHighlights, ColorGainShadows, ColorGamma, ColorSaturation;
};
class UCameraComponent : public USceneComponent
{
public:
	float FieldOfView = 90, PostProcessBlendWeight = 1, AspectRatio = 1.777f;
	bool bConstrainAspectRatio = false;
	FPostProcessSettings PostProcessSettings;
	void SetFieldOfView(float A) { FieldOfView = A; }
};
/** A picture: its points as they came from the file (blue, green, red, share), or as the game painted them. */
template <class K, class V> struct TMultiMap
{
	std::vector<TPair<K, V>> All;
	void Add(const K& A, const V& B) { All.push_back({A, B}); }
	void Remove(const K& A)
	{
		std::erase_if(All, [&](const auto& One) { return One.Key == A; });
	}
	void MultiFind(const K& A, TArray<V>& Out) const
	{
		for (const auto& One : All)
			if (One.Key == A) Out.Add(One.Value);
	}
	void Empty() { All.clear(); }
	void Reset() { All.clear(); }
	int32 Num() const { return (int32)All.size(); }
	auto begin() { return All.begin(); }
	auto end() { return All.end(); }
};
struct FTextureResource
{
	virtual ~FTextureResource() {}
};
enum ELockFlags { LOCK_READ_ONLY = 1, LOCK_READ_WRITE = 2 };
struct FBulkData
{
	std::vector<uint8> Held;
	void* Lock(uint32) { return Held.data(); }
	const void* LockReadOnly() const { return Held.data(); }
	void* Realloc(int64 N)
	{
		Held.resize((size_t)N);
		return Held.data();
	}
	void Unlock() const {}
	void RemoveBulkData() { Held.clear(); }
	int64 GetBulkDataSize() const { return (int64)Held.size(); }
};
enum EPixelFormat { PF_Unknown, PF_B8G8R8A8, PF_G8, PF_FloatRGBA, PF_DXT1, PF_DXT5, PF_R8G8B8A8, PF_FloatRGB, PF_R16F, PF_R32_FLOAT };
enum TextureFilter { TF_Nearest, TF_Bilinear, TF_Trilinear, TF_Default };
enum TextureAddress { TA_Wrap, TA_Clamp, TA_Mirror };
enum TextureGroup { TEXTUREGROUP_World, TEXTUREGROUP_UI };
enum TextureCompressionSettings { TC_Default, TC_Normalmap, TC_VectorDisplacementmap, TC_HDR, TC_EditorIcon };
struct FTexture2DMipMap
{
	FBulkData BulkData;
	int32 SizeX = 0, SizeY = 0, SizeZ = 1;
	FTexture2DMipMap(int32 X = 0, int32 Y = 0, int32 Z = 1) : SizeX(X), SizeY(Y), SizeZ(Z) {}
};
/** (Holds its pieces by pointer, as the engine's: taking one more never moves the others.) */
template <class T> struct TIndirectArray
{
	std::vector<std::unique_ptr<T>> V;
	int32 Num() const { return (int32)V.size(); }
	T& operator[](int32 I) const { return *V[(size_t)I]; }
	bool IsValidIndex(int32 I) const { return I >= 0 && I < Num(); }
	int32 Add(T* A)
	{
		V.emplace_back(A);
		return Num() - 1;
	}
	void Empty(int32 = 0) { V.clear(); }
	void Reset(int32 = 0) { V.clear(); }
	T& Last() const { return *V.back(); }
	void RemoveAt(int32 I, int32 N = 1) { V.erase(V.begin() + I, V.begin() + I + N); }
};
struct FTexturePlatformData
{
	int32 SizeX = 0, SizeY = 0;
	EPixelFormat PixelFormat = PF_B8G8R8A8;
	TIndirectArray<FTexture2DMipMap> Mips;
};
class UTexture : public UObject
{
public:
	uint8 SRGB = 1, NeverStream = 0;
	TextureFilter Filter = TF_Default;
	TextureAddress AddressX = TA_Wrap, AddressY = TA_Wrap;
	TextureGroup LODGroup = TEXTUREGROUP_World;
	TextureCompressionSettings CompressionSettings = TC_Default;
	FTextureResource Kept;
	int32 Changes = 0; // (how often its points were given anew: the painter keeps a picture's smaller copies)
	FTextureResource* GetResource() { return &Kept; }
	virtual void UpdateResource() { ++Changes; }
};
struct FUpdateTextureRegion2D
{
	uint32 DestX = 0, DestY = 0;
	int32 SrcX = 0, SrcY = 0;
	uint32 Width = 0, Height = 0;
	FUpdateTextureRegion2D() {}
	FUpdateTextureRegion2D(uint32 a, uint32 b, int32 c, int32 d, uint32 w, uint32 h) : DestX(a), DestY(b), SrcX(c), SrcY(d), Width(w), Height(h) {}
};
class UTexture2D : public UTexture
{
public:
	FTexturePlatformData* Data = nullptr;
	static UTexture2D* CreateTransient(int32 W, int32 H, EPixelFormat F = PF_B8G8R8A8, FName N = FName())
	{
		auto* T = new UTexture2D;
		T->Named = N;
		T->Data = new FTexturePlatformData;
		T->Data->SizeX = W;
		T->Data->SizeY = H;
		T->Data->PixelFormat = F;
		auto* M = new FTexture2DMipMap(W, H);
		M->BulkData.Realloc((int64)W * H * (F == PF_G8 ? 1 : 4));
		T->Data->Mips.Add(M);
		return T;
	}
	FTexturePlatformData* GetPlatformData() const { return Data; }
	void SetPlatformData(FTexturePlatformData* D) { Data = D; }
	int32 GetSizeX() const { return Data ? Data->SizeX : 0; }
	int32 GetSizeY() const { return Data ? Data->SizeY : 0; }
	int32 GetNumMips() const { return Data ? Data->Mips.Num() : 0; }
	EPixelFormat GetPixelFormat() const { return Data ? Data->PixelFormat : PF_Unknown; }
	void UpdateTextureRegions(int32 Level, uint32 N, const FUpdateTextureRegion2D* R, uint32 Pitch, uint32 Bpp, uint8* From,
							  TFunction<void(uint8*, const FUpdateTextureRegion2D*)> Done = nullptr);
	void SetForceMipLevelsToBeResident(float) {}
};
struct FReadSurfaceDataFlags
{
	template <class... X> FReadSurfaceDataFlags(X...) {}
	void SetLinearToGamma(bool) {}
};
struct FRenderTarget
{
	virtual ~FRenderTarget() {}
	bool ReadPixels(TArray<FColor>&, FReadSurfaceDataFlags = {}, FIntRect = FIntRect()) { return false; }
	bool ReadLinearColorPixels(TArray<FLinearColor>&) { return false; }
};
enum ERangeCompressionMode { RCM_UNorm, RCM_SNorm, RCM_MinMax };
struct FTextureRenderTargetResource : FTextureResource, FRenderTarget {};
class UTextureRenderTarget2D : public UTexture
{
public:
	int32 SizeX = 0, SizeY = 0;
	FLinearColor ClearColor;
	FTextureRenderTargetResource* GameThread_GetRenderTargetResource() { return nullptr; }
	template <class... X> void InitCustomFormat(int32 W, int32 H, X...)
	{
		SizeX = W;
		SizeY = H;
	}
	template <class... X> void InitAutoFormat(int32 W, int32 H, X...)
	{
		SizeX = W;
		SizeY = H;
	}
	template <class... X> void UpdateResourceImmediate(X...) {}
};
class UMaterialInterface : public UObject {};
class UMaterial : public UMaterialInterface {};
class UMaterialInstanceDynamic : public UMaterialInterface
{
public:
	static UMaterialInstanceDynamic* Create(UMaterialInterface* A, UObject*, FName = FName())
	{
		auto* M = new UMaterialInstanceDynamic;
		if (A) M->Named = A->Named;
		return M;
	}
	void SetScalarParameterValue(FName, float) {}
	void SetVectorParameterValue(FName, const FLinearColor&) {}
	void SetTextureParameterValue(FName, UTexture*) {}
	void CopyParameterOverrides(UMaterialInterface*) {}
};
class UStaticMesh : public UObject {};
struct FPrimitiveSceneProxy;
struct FRegisterComponentContext;
class UPrimitiveComponent : public USceneComponent
{
public:
	virtual FPrimitiveSceneProxy* CreateSceneProxy() { return nullptr; }
	virtual void CreateRenderState_Concurrent(FRegisterComponentContext*) {}
	virtual FBoxSphereBounds CalcBounds(const FTransform&) const { return {}; }
	virtual int32 GetNumMaterials() const { return Inks.Num(); }
	FBoxSphereBounds Bounds;
	TArray<UMaterialInterface*> Inks;
	template <class... X> void SetCollisionEnabled(X...) {}
	template <class... X> void SetCollisionProfileName(X...) {}
	template <class... X> void SetCollisionResponseToAllChannels(X...) {}
	void SetCastShadow(bool b) { CastShadow = b; }
	virtual void SetMaterial(int32 K, UMaterialInterface* M)
	{
		while (Inks.Num() <= K) Inks.Add(nullptr);
		Inks[K] = M;
	}
	UMaterialInterface* GetMaterial(int32 K) const { return Inks.IsValidIndex(K) ? Inks[K] : nullptr; }
	void SetReceivesDecals(bool) {}
	void SetTranslucentSortPriority(int32) {}
	void SetRenderCustomDepth(bool) {}
	void SetCustomDepthStencilValue(int32) {}
	void SetCullDistance(float) {}
	void SetBoundsScale(float) {}
	void SetGenerateOverlapEvents(bool) {}
	void SetCanEverAffectNavigation(bool) {}
	void SetCustomPrimitiveDataFloat(int32, float) {}
	bool bUseAsOccluder = true, bCastDynamicShadow = true, bAffectDistanceFieldLighting = true, bCastContactShadow = true, bCastFarShadow = false, CastShadow = true;
};
class UMeshComponent : public UPrimitiveComponent {};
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
public:
	int32 NumInstances = 0;
	int32 GetInstanceCount() const { return NumInstances; }
	template <class... X> int32 AddInstance(X&&...) { return NumInstances++; }
	void ClearInstances() { NumInstances = 0; }
};
class USceneCaptureComponent2D : public USceneComponent
{
public:
	UTextureRenderTarget2D* TextureTarget = nullptr;
	void CaptureScene() {}
};
class UFont : public UObject {};
enum EHorizTextAligment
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

class UTextRenderComponent : public UPrimitiveComponent
{
public:
	FText Words;
	float WorldSize = 1;
	void SetText(const FText& T) { Words = T; }
	template <class... X> void SetHorizontalAlignment(X...) {}
	template <class... X> void SetVerticalAlignment(X...) {}
	void SetWorldSize(float V) { WorldSize = V; }
	void SetTextRenderColor(const FColor&) {}
	void SetTextMaterial(UMaterialInterface*) {}
	void SetFont(UFont*) {}
	FVector GetTextLocalSize() const { return FVector(0, WorldSize * Words.ToString().Len() * 0.6, WorldSize); }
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

/** Sounds: said, never played. */
class USoundBase : public UObject
{
public:
	float GetDuration() const { return 1; }
	bool bLooping = false;
};
class USoundWave : public USoundBase {};
class USoundWaveProcedural : public USoundWave {};
class USoundAttenuation : public UObject {};
class USoundConcurrency : public UObject {};
class USoundClass : public UObject {};
class USoundMix : public UObject {};
class USoundSubmix : public UObject {};
class USoundEffectSubmixPreset : public UObject {};
class UAudioComponent : public USceneComponent
{
public:
	USoundBase* Sound = nullptr;
	bool bPlays = false, bAutoDestroy = false, bIsUISound = false, bAllowSpatialization = false, bOverrideAttenuation = false;
	void SetSound(USoundBase* S) { Sound = S; }
	void Play(float = 0) { bPlays = true; }
	void Stop() { bPlays = false; }
	void FadeOut(float, float) { bPlays = false; }
	void FadeIn(float, float = 1, float = 0) { bPlays = true; }
	void AdjustVolume(float, float) {}
	bool IsPlaying() const { return bPlays; }
	void SetVolumeMultiplier(float) {}
	void SetPitchMultiplier(float) {}
	void SetPaused(bool) {}
	void SetUISound(bool) {}
	float VolumeMultiplier = 1, PitchMultiplier = 1;
};
struct FActorSpawnParameters
{
	AActor* Owner = nullptr;
	FName Name;
	int32 SpawnCollisionHandlingOverride = 0;
};
class AActor : public UObject
{
public:
	USceneComponent* RootComponent = nullptr;
	UWorld* W = nullptr;
	bool bHid = false, bTicks = true;
	FRotator Turned;
	TArray<UActorComponent*> Comps;
	TArray<FName> Tags;
	FTickFunctionLike PrimaryActorTick;
	AActor() {}
	explicit AActor(const FObjectInitializer&) {}
	template <class T> T* CreateDefaultSubobject(FName N)
	{
		T* C = new T;
		C->Named = N;
		C->Owner = this;
		C->Outer = this;
		Comps.Add(C);
		return C;
	}
	virtual void Tick(float) {}
	virtual void BeginPlay() {}
	virtual void EndPlay(const EEndPlayReason::Type) {}
	virtual void Destroyed() {}
	UWorld* GetWorld() const override { return W; }
	bool Destroy(bool = false, bool = true)
	{
		if (!bGone) EndPlay(EEndPlayReason::Destroyed);
		bGone = true;
		return true;
	}
	void SetActorTickEnabled(bool b) { bTicks = b; }
	bool IsActorTickEnabled() const { return bTicks; }
	void SetActorTickInterval(float) {}
	USceneComponent* GetRootComponent() const { return RootComponent; }
	bool SetRootComponent(USceneComponent* C)
	{
		RootComponent = C;
		return true;
	}
	FVector GetActorLocation() const { return RootComponent ? RootComponent->L : FVector(0, 0, 0); }
	bool SetActorLocation(const FVector& V)
	{
		if (RootComponent) RootComponent->L = V;
		return true;
	}
	FRotator GetActorRotation() const { return Turned; }
	bool SetActorRotation(const FRotator& A)
	{
		Turned = A;
		if (RootComponent) RootComponent->Q = A.Quaternion();
		return true;
	}
	bool SetActorRotation(const FQuat& A) { return SetActorRotation(A.Rotator()); }
	template <class R> bool SetActorLocationAndRotation(const FVector& V, const R& A)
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
	FTransform GetTransform() const { return GetActorTransform(); }
	FTransform ActorToWorld() const { return GetActorTransform(); }
	void SetActorTransform(const FTransform& T)
	{
		SetActorLocation(T.T);
		SetActorRotation(T.Q);
		SetActorScale3D(T.S);
	}
	virtual void SetActorHiddenInGame(bool b) { bHid = b; }
	bool IsHidden() const { return bHid; }
	bool IsActorBeingDestroyed() const { return bGone; }
	void SetActorEnableCollision(bool) {}
	FVector GetActorForwardVector() const { return GetActorQuat().RotateVector(FVector(1, 0, 0)); }
	template <class... X> void AttachToActor(X...) {}
	template <class T> T* FindComponentByClass() const
	{
		for (UActorComponent* C : Comps)
			if (T* A = dynamic_cast<T*>(C)) return A;
		return nullptr;
	}
	template <class T> void GetComponents(TArray<T*>& Out) const
	{
		Out.Reset();
		for (UActorComponent* C : Comps)
			if (T* A = dynamic_cast<T*>(C)) Out.Add(A);
	}
};
class ACameraActor : public AActor
{
public:
	UCameraComponent* Lens = nullptr;
	UCameraComponent* GetCameraComponent()
	{
		if (!Lens) Lens = CreateDefaultSubobject<UCameraComponent>(FName(TEXT("Lens")));
		return Lens;
	}
};
namespace EAutoReceiveInput
{
	enum Type { Disabled, Player0 };
}
class APawn : public AActor
{
public:
	class AController* Controller = nullptr;
	virtual void SetupPlayerInputComponent(class UInputComponent*) {}
	class AController* GetController() const { return Controller; }
	int AutoPossessPlayer = 0;
};
class ADefaultPawn : public APawn {};
class AController : public AActor
{
public:
	APawn* Pawn = nullptr;
	APawn* GetPawn() const { return Pawn; }
	template <class T> T* GetPawn() const { return dynamic_cast<T*>(Pawn); }
};
class APlayerController;
class AHUD : public AActor
{
public:
	APlayerController* PlayerOwner = nullptr;
	APlayerController* GetOwningPlayerController() const { return PlayerOwner; }
	APlayerController* GetOwningPlayer() const { return PlayerOwner; }
	virtual void DrawHUD() {}
	bool bShowHUD = true;
};
class APlayerCameraManager : public AActor
{
public:
	APlayerController* Of = nullptr;
	FVector GetCameraLocation() const;
	FRotator GetCameraRotation() const;
	float GetFOVAngle() const;
	template <class... X> void StartCameraFade(X...) {}
	template <class... X> void SetManualCameraFade(X...) {}
	template <class... X> void StopCameraFade(X...) {}
};
enum EInputEvent { IE_Pressed, IE_Released, IE_Repeat, IE_DoubleClick, IE_Axis };
class UInputComponent : public UActorComponent
{
public:
	struct FOne
	{
		FKey Key;
		EInputEvent When;
		std::function<void()> Do;
	};
	std::vector<FOne> All;
	struct FBound
	{
		bool bConsumeInput = true, bExecuteWhenPaused = false;
	};
	template <class T, class U> FBound& BindKey(const FKey& K, EInputEvent When, T* Who, void (U::*What)())
	{
		All.push_back({K, When, [Who, What] { (Who->*What)(); }});
		static FBound B;
		return B;
	}
	template <class T, class U> FBound& BindKey(const FKey& K, EInputEvent When, T* Who, void (U::*What)(FKey))
	{
		All.push_back({K, When, [Who, What, K] { (Who->*What)(K); }});
		static FBound B;
		return B;
	}
};
enum class EMouseLockMode : uint8 { DoNotLock, LockOnCapture, LockAlways, LockInFullscreen };
enum class EMouseCaptureMode : uint8 { NoCapture, CapturePermanently, CapturePermanently_IncludingInitialMouseDown, CaptureDuringMouseDown, CaptureDuringRightMouseDown };
struct FInputModeDataBase
{
	virtual ~FInputModeDataBase() {}
};
struct FInputModeGameAndUI : FInputModeDataBase
{
	template <class... X> FInputModeGameAndUI& SetWidgetToFocus(X...) { return *this; }
	FInputModeGameAndUI& SetLockMouseToViewportBehavior(EMouseLockMode) { return *this; }
	FInputModeGameAndUI& SetHideCursorDuringCapture(bool) { return *this; }
};
struct FInputModeUIOnly : FInputModeDataBase {};
struct FInputModeGameOnly : FInputModeDataBase {};
/** The player's own hand: where the pointer is, which keys are down, which were pressed since the last frame, and what the eye sees. */
class APlayerController : public AController
{
public:
	TObjectPtr<APlayerCameraManager> PlayerCameraManager;
	TObjectPtr<UInputComponent> InputComponent;
	AHUD* MyHUD = nullptr;
	bool bShowMouseCursor = false, bEnableClickEvents = false, bEnableMouseOverEvents = false;
	int DefaultMouseCursor = 0, CurrentMouseCursor = 0;
	AActor* ViewTarget = nullptr;
	FSlateVec Pointer = {-1, -1};
	std::vector<FKey> Down, Fresh, Let;
	APlayerController()
	{
		PlayerCameraManager = new APlayerCameraManager;
		PlayerCameraManager->Of = this;
	}
	virtual void SetupInputComponent()
	{
		if (!InputComponent) InputComponent = new UInputComponent;
	}
	virtual void PlayerTick(float) {}
	AHUD* GetHUD() const { return MyHUD; }
	template <class T> T* GetHUD() const { return dynamic_cast<T*>(MyHUD); }
	void SetInputMode(const FInputModeDataBase&) {}
	AActor* GetViewTarget() const { return ViewTarget; }
	template <class... X> void SetViewTarget(AActor* A, X...) { ViewTarget = A; }
	template <class... X> void SetViewTargetWithBlend(AActor* A, X...) { ViewTarget = A; }
	bool GetMousePosition(float& X, float& Y) const;
	bool GetMousePosition(double& X, double& Y) const;
	void GetViewportSize(int32& X, int32& Y) const;
	void SetMouseLocation(int32 X, int32 Y) { Pointer = {(double)X, (double)Y}; }
	bool IsInputKeyDown(const FKey& K) const;
	bool WasInputKeyJustPressed(const FKey& K) const;
	bool WasInputKeyJustReleased(const FKey& K) const;
	float GetInputAnalogKeyState(const FKey&) const { return 0; }
	float GetInputKeyTimeDown(const FKey&) const { return 0; }
	void GetInputMouseDelta(float& X, float& Y) const { X = Y = 0; }
	void FlushPressedKeys() { Down.clear(); }
	bool DeprojectScreenPositionToWorld(float X, float Y, FVector& From, FVector& Way) const;
	bool DeprojectMousePositionToWorld(FVector& From, FVector& Way) const;
	bool ProjectWorldLocationToScreen(const FVector& At, FVector2D& Out, bool = false) const;
	FString ConsoleCommand(const FString&, bool = true) { return FString(); }
	void SetPause(bool) {}
	bool IsPaused() const { return false; }
	bool IsLocalController() const { return true; }
	void SetIgnoreMoveInput(bool) {}
	void EnableInput(APlayerController*) {}
	void DisableInput(APlayerController*) {}
};
class AGameModeBase : public AActor
{
public:
	TSubclassOf<APawn> DefaultPawnClass;
	TSubclassOf<APlayerController> PlayerControllerClass;
	TSubclassOf<AHUD> HUDClass;
	virtual void StartPlay() {}
	virtual void InitGame(const FString&, const FString&, FString&) {}
	virtual void PostLogin(APlayerController*) {}
	virtual void RestartPlayer(AController*) {}
};
struct FTimerHandle
{
	int32 Of = 0;
	bool IsValid() const { return Of != 0; }
	void Invalidate() { Of = 0; }
};
struct FTimerManager
{
	struct FOne
	{
		int32 Of;
		double At, Every;
		std::function<void()> Do;
	};
	std::vector<FOne> All;
	int32 Given = 0;
	double Now = 0;
	template <class F> void SetTimer(FTimerHandle& H, F&& Do, float After, bool bLoop = false, float First = -1)
	{
		ClearTimer(H);
		H.Of = ++Given;
		All.push_back({H.Of, Now + (First >= 0 ? First : After), bLoop ? After : 0.0f, [Do]() { Do(); }});
	}
	template <class T> void SetTimer(FTimerHandle& H, T* Who, void (T::*What)(), float After, bool bLoop = false, float First = -1)
	{
		SetTimer(H, [Who, What] { (Who->*What)(); }, After, bLoop, First);
	}
	template <class F> void SetTimerForNextTick(F&& Do)
	{
		FTimerHandle H;
		SetTimer(H, Do, 0);
	}
	void ClearTimer(FTimerHandle& H)
	{
		std::erase_if(All, [&](const FOne& A) { return A.Of == H.Of; });
		H.Of = 0;
	}
	bool IsTimerActive(const FTimerHandle& H) const
	{
		for (const FOne& A : All)
			if (A.Of == H.Of) return true;
		return false;
	}
	void Tick(double Seconds)
	{
		Now += Seconds;
		for (size_t I = 0; I < All.size();)
		{
			if (All[I].At > Now)
			{
				++I;
				continue;
			}
			FOne One = All[I];
			if (One.Every > 0) All[I++].At += One.Every;
			else All.erase(All.begin() + (long)I);
			One.Do();
		}
	}
};
class UWorld : public UObject
{
public:
	double Now = 0;
	float Step = 1.0f / 60;
	APlayerController* Hand = nullptr;
	AGameModeBase* Mode = nullptr;
	FTimerManager Timers;
	FTimerManager& GetTimerManager() { return Timers; }
	APlayerController* GetFirstPlayerController() const { return Hand; }
	template <class T> T* GetFirstPlayerController() const { return dynamic_cast<T*>(Hand); }
	AGameModeBase* GetAuthGameMode() const { return Mode; }
	template <class T> T* GetAuthGameMode() const { return dynamic_cast<T*>(Mode); }
	double GetTimeSeconds() const { return Now; }
	double GetRealTimeSeconds() const { return Now; }
	double GetUnpausedTimeSeconds() const { return Now; }
	float GetDeltaSeconds() const { return Step; }
	bool IsGameWorld() const { return true; }
	bool bIsTearingDown = false;
	class UGameViewportClient* GetGameViewport() const;
	std::vector<AActor*> Actors, Unbegun;
	/** (Its BeginPlay comes when the world begins, or at once after that, as in the engine.) */
	bool bBegun = false;
	template <class T> T* Enter(T* A)
	{
		A->W = this;
		Actors.push_back(A);
		if (bBegun) A->BeginPlay();
		else Unbegun.push_back(A);
		return A;
	}
	template <class T, class... X> T* SpawnActor(const FVector& At, const FRotator& Facing, X...)
	{
		T* A = new T;
		A->SetActorLocationAndRotation(At, Facing);
		return Enter(A);
	}
	template <class T> T* SpawnActor() { return Enter(new T); }
	template <class T> T* SpawnActor(UClass*, const FVector& At, const FRotator& Facing) { return SpawnActor<T>(At, Facing); }
	template <class... X> bool LineTraceSingleByChannel(X&&...) const { return false; }
};
template <class T> struct TActorIterator
{
	std::vector<T*> Found;
	size_t At = 0;
	explicit TActorIterator(const UWorld* W)
	{
		if (W)
			for (AActor* A : W->Actors)
				if (T* B = dynamic_cast<T*>(A); B && !B->bGone) Found.push_back(B);
	}
	explicit operator bool() const { return At < Found.size(); }
	TActorIterator& operator++()
	{
		++At;
		return *this;
	}
	T* operator*() const { return Found[At]; }
	T* operator->() const { return Found[At]; }
};
template <class... X> struct FTold
{
	std::vector<std::pair<int32, std::function<void(X...)>>> To;
	int32 Given = 0;
	template <class T> FDelegateHandle AddUObject(T* Who, void (T::*What)(X...)) { return AddLambda([Who, What](X... A) { (Who->*What)(A...); }); }
	template <class T> FDelegateHandle AddRaw(T* Who, void (T::*What)(X...)) { return AddUObject(Who, What); }
	template <class F> FDelegateHandle AddLambda(F&& Do)
	{
		To.push_back({++Given, std::function<void(X...)>(Do)});
		FDelegateHandle H;
		H.Id = Given;
		return H;
	}
	void Remove(const FDelegateHandle& Which)
	{
		std::erase_if(To, [&](const auto& One) { return One.first == (int32)Which.Id; });
	}
	void Broadcast(X... A)
	{
		for (size_t I = 0; I < To.size(); ++I) To[I].second(A...);
	}
};
struct FWorldDelegates
{
	inline static FTold<UWorld*, ELevelTick, float> OnWorldPostActorTick, OnWorldTickStart, OnWorldPreActorTick;
	inline static FTold<UWorld*, bool, bool> OnWorldCleanup;
};
struct FCoreDelegates
{
	inline static FTold<> OnBeginFrame, OnEndFrame, OnPreExit, ApplicationWillTerminateDelegate, ApplicationWillEnterBackgroundDelegate;
	static FTold<>& GetApplicationWillTerminateDelegate() { return ApplicationWillTerminateDelegate; }
};
/** Where the game's picture lies, and what was laid over it. */
class SWidget;
class SViewport;
class SWindow;
struct FViewport
{
	FIntPoint GetSizeXY() const;
};
class UGameViewportClient : public UObject
{
public:
	FViewport Own;
	FViewport* Viewport = &Own;
	FViewport* GetGameViewport() { return Viewport; }
	TSharedPtr<SWindow> GetWindow() const;
	TSharedPtr<SViewport> GetGameViewportWidget() const;
	void GetViewportSize(FVector2D& Out) const;
	bool GetMousePosition(FVector2D& Out) const;
	void AddViewportWidgetContent(TSharedRef<SWidget> What, int32 Order = 0);
	void RemoveViewportWidgetContent(TSharedRef<SWidget> What);
	FTold<int32, int32, const TArray<FColor>&> Shot;
	auto& OnScreenshotCaptured() { return Shot; }
	bool bDisableWorldRendering = false;
	void SetCaptureMouseOnClick(EMouseCaptureMode) {}
};
namespace EWindowMode { enum Type { Fullscreen, WindowedFullscreen, Windowed }; }
inline bool GAreScreenMessagesEnabled = false;
class UGameUserSettings : public UObject
{
public:
	float GetFrameRateLimit() const { return 60; }
	void SetFrameRateLimit(float) {}
	void ApplySettings(bool) {}
	void ApplyNonResolutionSettings() {}
	void ApplyResolutionSettings(bool) {}
	void SetScreenResolution(FIntPoint) {}
	void SetFullscreenMode(EWindowMode::Type) {}
	FIntPoint GetDesktopResolution() const { return FIntPoint(2560, 1664); }
	static UGameUserSettings* GetGameUserSettings() { return nullptr; }
};
class UEngine : public UObject
{
public:
	UGameViewportClient* GameViewport = nullptr;
	UFont* GetLargeFont() { return nullptr; }
	UGameUserSettings* GetGameUserSettings() { return nullptr; }
	template <class... X> bool Exec(X...) { return false; }
	template <class... X> void AddOnScreenDebugMessage(X...) {}
	template <class... X> void SetMaxFPS(X...) {}
	float GetMaxFPS() const { return 60; }
	bool IsEditor() const { return false; }
};
extern UEngine* GEngine;
inline bool GIsEditor = false;
extern uint64 GFrameCounter;
inline uint32 GGameThreadTime = 0, GRenderThreadTime = 0, GRHIThreadTime = 0;
inline uint32 RHIGetGPUFrameCycles(uint32 = 0) { return 0; }
inline void CollectGarbage(int, bool = true) {}
inline void FlushRenderingCommands() {}
enum { RF_NoFlags = 0, RF_Public = 1, RF_Standalone = 2, RF_Transient = 4 };
#define GARBAGE_COLLECTION_KEEPFLAGS 0
inline UWorld* UActorComponent::GetWorld() const { return Owner ? Owner->GetWorld() : nullptr; }
template <class T> T* NewObject(UObject* Outer = nullptr, FName N = FName(), int = 0)
{
	T* C = new T;
	C->Outer = Outer;
	C->Named = N;
	if constexpr (std::is_base_of_v<UActorComponent, T>)
		if (AActor* A = dynamic_cast<AActor*>(Outer))
		{
			C->Owner = A;
			A->Comps.Add(C);
		}
	return C;
}
template <class T> T* NewObject(UObject* Outer, UClass*, FName N = FName(), int = 0) { return NewObject<T>(Outer, N); }
inline UObject* GetTransientPackage() { return nullptr; }
template <class... X> FName MakeUniqueObjectName(UObject*, X&&...) { return FName(); }
enum { LOAD_None = 0, LOAD_NoWarn = 1, LOAD_Quiet = 2 };
/** (The game's packed assets are Unreal's own files: none is read here. What asks for one has a way without.) */
template <class T> T* LoadObject(UObject*, const TCHAR*, const TCHAR* = nullptr, uint32 = 0) { return nullptr; }
template <class T> T* FindObject(UObject*, const TCHAR*) { return nullptr; }
template <class T> T* GetDefault()
{
	static T D;
	return &D;
}
template <class T> T* GetMutableDefault() { return GetDefault<T>(); }
struct FStreamableHandle
{
	bool HasLoadCompleted() const { return true; }
	void CancelHandle() {}
	void WaitUntilComplete(float = 0) {}
};
struct UGameplayStatics
{
	template <class... X> static UAudioComponent* SpawnSound2D(X&&...) { return nullptr; }
	template <class... X> static UAudioComponent* CreateSound2D(X&&...) { return nullptr; }
	template <class... X> static UAudioComponent* SpawnSoundAtLocation(X&&...) { return nullptr; }
	template <class... X> static void PlaySound2D(X&&...) {}
	template <class... X> static void PlaySoundAtLocation(X&&...) {}
	template <class... X> static void SetGlobalTimeDilation(X&&...) {}
	template <class... X> static void SetGamePaused(X&&...) {}
	static APlayerController* GetPlayerController(const UObject* A, int32) { return A && A->GetWorld() ? A->GetWorld()->GetFirstPlayerController() : nullptr; }
};
struct UKismetSystemLibrary
{
	template <class... X> static void QuitGame(X&&...);
};
namespace EQuitPreference { enum Type { Quit, Background }; }
/** Picture files: PNG and JPEG, read by this machine's own libraries. */
enum class ERawImageFormat { G8, BGRA8, RGBA16F, RGBA32F };
enum class EGammaSpace : uint8 { Linear, Pow22, sRGB };
struct FImageView
{
	void* RawData = nullptr;
	int32 SizeX = 0, SizeY = 0, NumSlices = 1;
	ERawImageFormat Format = ERawImageFormat::BGRA8;
	EGammaSpace GammaSpace = EGammaSpace::sRGB;
	FImageView() {}
	TArrayView<FColor> AsBGRA8() const { return TArrayView<FColor>((FColor*)RawData, SizeX * SizeY); }
	FImageView(const FColor* P, int32 W, int32 H, EGammaSpace G = EGammaSpace::sRGB) : RawData((void*)P), SizeX(W), SizeY(H), GammaSpace(G) {}
};
struct FImage
{
	TArray<uint8> RawData;
	int32 SizeX = 0, SizeY = 0, NumSlices = 1;
	ERawImageFormat Format = ERawImageFormat::BGRA8;
	EGammaSpace GammaSpace = EGammaSpace::sRGB;
	void Init(int32 W, int32 H, ERawImageFormat F, EGammaSpace G)
	{
		SizeX = W;
		SizeY = H;
		Format = F;
		GammaSpace = G;
		RawData.SetNum(W * H * 4);
	}
	void CopyTo(FImage& Out, ERawImageFormat F, EGammaSpace G) const;
	void ChangeFormat(ERawImageFormat F, EGammaSpace G);
	void ResizeTo(FImage& Out, int32 W, int32 H, ERawImageFormat F, EGammaSpace G) const;
	TArrayView<FColor> AsBGRA8() { return TArrayView<FColor>((FColor*)RawData.GetData(), SizeX * SizeY); }
	TArrayView<const FColor> AsBGRA8() const { return TArrayView<const FColor>((const FColor*)RawData.GetData(), SizeX * SizeY); }
};
struct FImageUtils
{
	static bool LoadImage(const TCHAR* File, FImage& Out);
	static bool DecompressImage(const void* Data, int64 Size, FImage& Out);
	static UTexture2D* ImportFileAsTexture2D(const FString& File);
	static UTexture2D* ImportBufferAsTexture2D(const TArray<uint8>& Buffer);
	static UTexture2D* CreateTexture2DFromImage(const FImage& From);
	static bool SaveImageByExtension(const TCHAR* File, const FImageView& From, int32 = 0);
	static void CropAndScaleImage(...) {}
};
struct FScreenshotRequest
{
	inline static FString Asked;
	static void RequestScreenshot(const FString& Name, bool, bool, bool = false) { Asked = Name; }
	static bool IsScreenshotRequested() { return !Asked.IsEmpty(); }
	static const FString& GetFilename() { return Asked; }
	static void Reset() { Asked = FString(); }
};
template <class... X> void ENQUEUE_NOTHING(X&&...) {}
#define ENQUEUE_RENDER_COMMAND(Name) ENQUEUE_NOTHING
