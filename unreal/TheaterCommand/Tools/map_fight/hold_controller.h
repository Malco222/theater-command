// The player's hands as far as a battle whose result waits (tc.Map.TrueFight) needs them, for hold_test.cpp, and the watch of
// the others' month, for month_test.cpp: the game's own functions (cut out of CampaignPlayerController.cpp by cut.py) are
// compiled against these.
#pragma once
#include "Campaign/CampaignFights.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignSeaFights.h"
#include "Campaign/CampaignView.h"
#include "Campaign/EnemyMoves.h"
#include "Campaign/TheaterSpeed.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

#include <set>
#include <string>

/** A key by its name. */
struct FKey
{
	std::string Name;
	bool operator==(const FKey& Other) const { return Name == Other.Name; }
	bool IsAxis1D() const { return Name == "MouseWheelAxis"; }
	bool IsAxis2D() const { return false; }
	bool IsAxis3D() const { return false; }
	bool IsGamepadKey() const { return Name == "Gamepad_FaceButton_Bottom"; }
	bool IsTouch() const { return false; }
	bool IsMouseButton() const { return Name == "LeftMouseButton" || Name == "RightMouseButton" || Name == "MouseScrollUp"; }
	bool IsModifierKey() const { return Name.find("Shift") != std::string::npos || Name.find("Control") != std::string::npos || Name.find("Alt") != std::string::npos || Name.find("Command") != std::string::npos; }
};
namespace EKeys
{
	inline const FKey W{ "W" }, A{ "A" }, S{ "S" }, D{ "D" }, Up{ "Up" }, Down{ "Down" }, Left{ "Left" }, Right{ "Right" }, Q{ "Q" }, E{ "E" }, Equals{ "Equals" }, Hyphen{ "Hyphen" }, Add{ "Add" }, Subtract{ "Subtract" },
		LeftShift{ "LeftShift" }, RightShift{ "RightShift" }, LeftControl{ "LeftControl" }, RightControl{ "RightControl" }, LeftAlt{ "LeftAlt" }, RightAlt{ "RightAlt" }, LeftCommand{ "LeftCommand" }, RightCommand{ "RightCommand" },
		AnyKey{ "AnyKey" }, LeftMouseButton{ "LeftMouseButton" }, RightMouseButton{ "RightMouseButton" }, Enter{ "Enter" }, Escape{ "Escape" }, SpaceBar{ "SpaceBar" }, K{ "K" }, MouseScrollUp{ "MouseScrollUp" };
	inline void GetAllKeys(TArray<FKey>& Out)
	{
		for (const FKey& Key : { W, A, S, D, Up, Down, Left, Right, Q, E, Equals, Hyphen, Add, Subtract, LeftShift, RightShift, LeftControl, RightControl, LeftAlt, RightAlt, LeftCommand, RightCommand, AnyKey, LeftMouseButton, RightMouseButton, Enter, Escape, SpaceBar, K, MouseScrollUp }) { Out.Add(Key); }
	}
}

/** The eye: where it is sent, and how it goes there (CampaignCameraPawn.cpp's Tick). */
class ACampaignCameraPawn : public AActor
{
public:
	float MinDistance = 750.0f, MaxDistance = 30000.0f, Glide = 0.0f, Zoom = 0.62f, TargetZoom = 0.62f;
	FVector Focus = FVector::ZeroVector, TargetFocus = FVector::ZeroVector;
	uint32 Moves = 0;
	void SetGlide(float Speed) { Glide = FMath::Max(Speed, 0.0f); }
	void GoTo(const FVector& To, float InZoom) { TargetFocus = To; TargetZoom = InZoom; ++Moves; }
	uint32 GetMoves() const { return Moves; }
	const FVector& GetFocus() const { return TargetFocus; }
	float GetZoom() const { return TargetZoom; }
	float GetDistance() const { return MinDistance * FMath::Pow(MaxDistance / MinDistance, Zoom); }
	void Step(double Seconds)
	{
		const double Share = FMath::Clamp(Seconds * (Glide > 0.0f ? Glide : 9.0f), 0.0, 1.0);
		Focus = Focus + (TargetFocus - Focus) * Share;
		Zoom += (TargetZoom - Zoom) * static_cast<float>(Share);
	}
};

/** The rules' answers, as far as they are read here: the war as it stands. */
class FCampaignSession
{
public:
	FCampaignView View;
	const FCampaignView& GetView() const { return View; }
};

/** The attack's card, as far as it is looked at here. */
struct FFaceOff
{
	bool bVisible = false, bResolved = false;
	int32 Region = INDEX_NONE;
};

// (tc.Speed.RestSpread, where the sources have it: off as it comes, and what it does is Tools/rest_spread's to prove)
inline TAutoConsoleVariable<int32> CVarRestSpread(TEXT("tc.Speed.RestSpread"), 0, TEXT(""));

class ACampaignPlayerController : public APlayerController
{
public:
#include "hold_controller.inc"
	TWeakObjectPtr<ACampaignMapActor> Map;
	ACampaignCameraPawn* Eyes = nullptr;
	AActor* GetPawn() const { return Eyes; }
	FRaidLook RaidLook;
	FFightHeld FightHeld;
	FFaceOff FaceOff;
	TArray<int32> SentIn, PickedCorps;
	bool bNoHolding = false, bOwnFight = false, bScripted = false, bWatching = false, bMomentOn = false, bSmoothGlide = false, bPage = false;
	bool bLeftHeld = false, bRightHeld = false, bDragging = false, bTurning = false;
	double MomentGlideUntil = 0.0, BattleMusicUntil = 0.0, KeyShutAt = -1000.0;
	int32 PressGate = INDEX_NONE;
	TWeakObjectPtr<AArmyPiece> WaitingFlag;
	bool IsCardUp() const { return bPage || FaceOff.bVisible; }
	std::set<std::string> Pressed, HeldDown;
	bool WasInputKeyJustPressed(const FKey& Key) const { return Pressed.count(Key.Name) > 0; }
	bool IsInputKeyDown(const FKey& Key) const { return HeldDown.count(Key.Name) > 0; }

	void EndRaidLook();
	void EyeOnRaid();
	bool HoldFight(int32 RegionId, bool bMarch, bool bStorm, bool bSally, const FAttackResult& Result);
	void EyeToFight();
	bool HoldsLandings() const;
	static double ShareLost(const FString& Note, const TCHAR* After, double Unsaid);
	bool HoldLanding(int32 RegionId, const FLandingResult& Result);
	void TellLanding(int32 RegionId, const FLandingResult& Result, bool bSeen); // (hold_test.cpp's too)
	bool HoldSeaFight(const FString& Action, const FString& Note, const FString& Next, const TArray<FSortie>& Sorties, const FActExtras& Extras);
	void AfterPress(const FString& Action, bool bOk, const FString& Note, const FString& Next, const TArray<FSortie>& Sorties, const FActExtras& Extras); // (hold_sea_test.cpp's)
	void ClosePage() { bPage = false; }
	bool bTellsSeaFight = false, bSawSeaFight = false;
	void TickFightHeld();
	void TellHeldFight(bool bAtOnce);
	void TellFight(int32 RegionId, bool bMarch, bool bStorm, bool bSally, const FAttackResult& Result, bool bSeen); // (hold_test.cpp's: what it was told, and when)

	// ---- The watch of the others' month.
	FCampaignSession* Rules = nullptr;
	FCampaignSession* GetSession() const { return Rules; }
	FMonthResult Month;
	FWatchFight WatchFight;
	FWatchBack WatchBack;
	static FString HeadThe(const FString& Name) { return Name; }
	int32 WatchFightDue = INDEX_NONE, WatchIndex = 0, NearShown = 0, NearCount = 0, NearLeftOut = 0, TakeRegion = INDEX_NONE;
	bool bWatchNear = false, bWatchAll = true, bEnemyMoves = true, bAlliesThisWatch = true, bArrowsGrowing = false;
	double WatchNext = 0.0, ArrowsSince = 0.0;
	float WatchReturnZoom = 0.5f;
	FString WatchNation;
	TArray<int32> NearPicked;
	TArray<double> NearPauses;
	TArray<FStepArrow> ArrowsShown;
	TMap<int32, int32> WatchStood;
	static bool IsSmoothMonthStyle();
	bool IsNearStep(const FMonthStep& Step) const;
	bool IsShownNearStep(int32 StepIndex) const;
	int32 NearStopRank(const FMonthStep& Step) const;
	double NearStopPause(const FMonthStep& Step) const;
	void PickNearStops();
	void WatchNextStep();
	void LayWatchedStep(const FMonthStep& Step, bool bFought);
	void PlayWatchedAirAndSea(const FMonthStep& Step);
	bool WatchesFights() const;
	bool HoldWatchedFight(int32 StepIndex);
	void TickWatchedFight();
	bool IsSeenAttack(const FStepArrow& Arrow, const FCampaignView& After) const;
	static double WeightOfAttack(const FStepArrow& Arrow);
	void ClearStepArrows();
	void SkipWatching();
	// (month_test.cpp's)
	void ShowWar(const FCampaignView& View, const TArray<FCorpsMove>& Marches, const void* Taken = nullptr, bool bRestLater = false);
	struct FMonthLaid
	{
		bool bOn = false, bStop = false;
	};
	FMonthLaid MonthLaid;
	int32 RestStop = INDEX_NONE;
	bool SpreadsRest() const { return false; }
	void FinishMonth();
	void Notify(const FString& Text, double Seconds);
	void Remember(const TArray<FSinking>& Sinkings) {}
};

/** The test's own clock, in place of the computer's. */
struct FHoldTime
{
	static double Now;
	static double Seconds() { return Now; }
};
#define FPlatformTime FHoldTime
