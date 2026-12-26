#pragma once

// (the stand-in's: the battle as its screen knows it. What the screen asks for is written down in Done.)
#include "CoreMinimal.h"
#include "ShimSlate.h"

struct FLandBattleState;

class ALandBattle : public UObject
{
public:
	FLandBattleState* State = nullptr;
	UTexture2D Cloth[2];
	std::vector<std::string> Done;
	bool bReplay = false;

	const FLandBattleState* GetState() const { return State; }
	FLandBattleState* EditState() { return State; }
	UTexture2D* FlagOf(int32 Side) const { return Cloth[Side].Name.empty() ? nullptr : const_cast<UTexture2D*>(&Cloth[Side]); }
	UTextureRenderTarget2D* CornerPicture() const { return nullptr; }
	bool IsShotHeld() const { return false; }
	bool ReplayShown() const { return bReplay; }
	bool bMoments = false;
	bool MomentsShown() const { return bMoments; }
	bool bOpenings = false;
	bool OpeningsShown() const { return bOpenings; }
	bool bKeepUp = false;
	bool KeepUpOffered() const { return bKeepUp; }
	void GeneralMapLook(double, double) { Done.push_back("maplook"); }
	void GeneralPress(const FVector2D&, int32, bool, int32) { Done.push_back("press"); }
	void GeneralMove(const FVector2D&, int32) {}
	void GeneralRelease(const FVector2D&, int32, bool, int32) { Done.push_back("release"); }
	void GeneralDo(const FString& Word); // (land_screen_look.cpp)
	void FieldNotesDo(const FString& Word) { Done.push_back("note:" + ShimNarrow(Word.S)); }
	void SetSpeed(double Speed) { Done.push_back("speed:" + std::to_string(Speed)); }
	void Press(const FString& Button) { Done.push_back("button:" + ShimNarrow(Button.S)); }
	void Look(const FVector2D&) {}
};
