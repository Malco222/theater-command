#pragma once
#include "CoreMinimal.h"
// (a picture that only remembers what it was made with: its name, its kind, and every level's bytes. Every one ever made is in GPictures, in order.)
enum { LOCK_READ_WRITE }; enum { PF_B8G8R8A8 }; enum { TF_Nearest, TF_Trilinear, TF_Default }; enum { TEXTUREGROUP_None, TEXTUREGROUP_World }; enum { TA_Wrap, TA_Clamp }; enum { TC_Default, TC_VectorDisplacementmap };
struct FBulk { std::vector<uint8> B; void Lock(int) {} void Unlock() {} void* Realloc(int64 N) { B.resize((size_t)N); return B.data(); } };
struct FTexture2DMipMap { int32 X, Y; FBulk BulkData; FTexture2DMipMap(int32 InX, int32 InY, int32) : X(InX), Y(InY) {} };
struct FMips { std::vector<std::unique_ptr<FTexture2DMipMap>> V; bool IsValidIndex(int32 I) const { return I >= 0 && I < (int32)V.size(); } void Add(FTexture2DMipMap* M) { V.emplace_back(M); } FTexture2DMipMap& operator[](int32 I) { return *V[I]; } int32 Num() const { return (int32)V.size(); } };
struct FTexturePlatformData { FMips Mips; };
struct FUpdateTextureRegion2D { int32 A, B, C, D, W, H; FUpdateTextureRegion2D(int32 a, int32 b, int32 c, int32 d, int32 w, int32 h) : A(a), B(b), C(c), D(d), W(w), H(h) {} };
struct UTexture2D
{
	std::string Name; int32 X = 0, Y = 0, SRGB = 0, Filter = 0, LODGroup = 0, AddressX = 0, AddressY = 0, CompressionSettings = 0; bool NeverStream = false; int32 Sent = 0;
	FTexturePlatformData Data;
	static UTexture2D* CreateTransient(int32 W, int32 H, int, const FName& N);
	FTexturePlatformData* GetPlatformData() { return &Data; } void* GetResource() { return this; } int32 GetSizeX() const { return X; } int32 GetSizeY() const { return Y; } void UpdateResource() { ++Sent; }
	template <class... A> void UpdateTextureRegions(A&&...) {}
};
extern std::vector<UTexture2D*> GPictures;
