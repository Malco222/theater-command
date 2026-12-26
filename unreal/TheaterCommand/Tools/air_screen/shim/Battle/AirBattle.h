#pragma once

// (the stand-in's: the air battle as its screen knows it. What the screen asks for is written down in Done.)
#include "CoreMinimal.h"
#include "ShimSlate.h"

struct FAirBattleState;

class AAirBattle : public UObject
{
public:
	FAirBattleState* State = nullptr;
	std::map<std::wstring, UTexture2D> Cloths;
	std::vector<std::string> Done;
	inline static bool ShimClearHud = false;
	double EyeX = 0.0, EyeY = 0.0, EyeWay = 0.0;
	FString OverShip; // (the words of a ship under the pointer, over=)

	const FAirBattleState* GetState() const { return State; }
	UTexture2D* FlagPicture(const FString& Tag)
	{
		UTexture2D& Cloth = Cloths[Tag.S];
		Cloth.Name = "flag:" + ShimNarrow(Tag.S);
		return &Cloth;
	}
	void HandMoved() {} // (the row flyRoam: his hand is on it; nothing roams in a still picture)
	void Orbit(const FVector2D& By) { Done.push_back("orbit " + std::to_string(By.X) + " " + std::to_string(By.Y)); }
	void Zoom(float Steps) { Done.push_back("zoom " + std::to_string(Steps)); }
	void PickAt(const FVector2D&, bool bAdd) { Done.push_back(bAdd ? "pick and add" : "pick"); }
	void RideAt(const FVector2D&) { Done.push_back("ride at"); }
	void OrderAt(const FVector2D&) { Done.push_back("order at"); }
	void Press(const FString& Button) { Done.push_back("press " + ShimNarrow(Button.S)); }
	void SetSpeed(double Speed) { Done.push_back("speed " + std::to_string(Speed)); }
	static bool ClearHudOn() { return ShimClearHud; }
	bool FirstWordOffered() const; // (air_screen_look.cpp, as the game's)
	void GiveFirstWord();
	void TakeSquadrons(const std::vector<int>& Ids, bool bAdd);
	static bool WingCardsOn();
	void TakeSquadron(int32 Id, bool bAdd) { Done.push_back((bAdd ? "take and add " : "take ") + std::to_string(Id)); }
	static bool AllFightersOn();
	void TakeFighters(); // (air_screen_look.cpp, as the game's)
	static bool NextMomentOn();
	void NextMoment();
	void Watches(double Real, bool bIdle, bool bTouched);
	void LetGoOfHand() { Done.push_back("let go of the hand"); }
	void RideSquadron(int32 Id) { Done.push_back("ride " + std::to_string(Id)); }
	void LockSquadron() { Done.push_back("lock"); }
	void OrderOnBoard(double X, double Y, int32 Target) { Done.push_back("order on the board " + std::to_string(static_cast<int>(X)) + " " + std::to_string(static_cast<int>(Y)) + " " + std::to_string(Target)); }
	bool EyeOnBoard(double& OutX, double& OutY, double& OutHeading) const { OutX = EyeX; OutY = EyeY; OutHeading = EyeWay; return true; }
	FString ShipHint(const FVector2D&) const { return OverShip; }
	void Tell(const FString& Words) { Done.push_back("tell " + ShimNarrow(Words.S)); }
	void Answer(bool bYes) { Done.push_back(bYes ? "answer yes" : "answer no"); }
};
