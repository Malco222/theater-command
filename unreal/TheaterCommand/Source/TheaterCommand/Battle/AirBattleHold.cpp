// What the strategy camera holds when nothing is chosen (AIR-SCENE.md item 146, the row flyHoldFight; Battle/AirHold says
// what, and why). 24 December 2026, the Mac's own pictures: Bremen, Midway and Oahu, minutes of cloud with one to three
// specks in it, while the bombers and those after them were elsewhere.
// HoldAim takes the place of the pick of groups in AimEye's strategy camera; the look and the framing are eased by
// AirDesk::Overview as before. With several squadrons in his hand and none followed the camera is as it was. Looks only:
// nothing the rules count reads any of it. Off (-TheaterAirNoHoldFight), nothing here runs.

#include "Battle/AirBattle.h"

#include "Battle/AirBattleState.h"
#include "Battle/AirHold.h"
#include "Battle/LandLive.h"
#include "TheaterCommand.h"

static bool HoldFightOn()
{
	return FLandLive::RuleNow(TEXT("flyHoldFight"));
}

void AAirBattle::HoldRead()
{
	FAirBattleState& S = *State;
	S.bHoldFight = HoldFightOn();
	S.Hold = AirHold();
	S.HoldQuiet = 0.0;
	if (S.bHoldFight)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"The camera keeps to the fight\" (flyHoldFight) on: with nothing chosen it holds one formation or one fight at a time, as near as it fits."));
	}
}

bool AAirBattle::HoldAim(double Real, FVector& OutFocus, double& OutSpan, double& OutAway)
{
	FAirBattleState& S = *State;
	const FVector Asked(S.ZoomWant > 0.0 ? S.ZoomWant : Distance, Yaw, Pitch);
	S.HoldQuiet = Asked.Equals(S.HoldAsked, 1e-6) ? S.HoldQuiet + Real : 0.0;
	S.HoldAsked = Asked;
	S.HeldPlane = -1;
	S.bHeldBox = false;
	if (!S.bHoldFight || !S.Show.Smooth() || !S.bSteadyEye || (S.Watch < 0 && !S.Hand.empty()))
	{
		return false;
	}
	AirHold::Told Told;
	Told.Real = Real;
	Told.QuietFor = S.HoldQuiet;
	Told.MySide = S.Desk.MySideIndex();
	Told.Only = S.Watch;
	Told.Heading = Yaw; // (the scene's turn is the compass's: its X is north, its Y east, World)
	Told.Pitch = Pitch;
	Told.bCut = !bLookSet;
	Told.bDeep = S.bFightView; // (row flyFightView: the one of his squadron with the most of the battle about it)
	Told.bPart = S.bRoam; // (row flyRoam: of a formation in two parts, the larger; of one strewn too wide, one bomber)
	const AirHold::Aim& Held = S.Hold.Step(S.Show.Planes(), S.Show.Groups(), Told);
	if (Held.Keys.empty())
	{
		return false;
	}
	if (Held.bCut)
	{
		bLookSet = false; // (AimEye tells the camera's cut)
		S.bHeldCut = true; // (and PictureStands)
		S.JumpRun = 0;
		UE_LOG(LogTheater, Display, TEXT("Air battle: at air %.1f s the camera goes over to group %d%s, %d aircraft."), S.Show.AirNow(), Held.Group,
			Held.Plane >= 0 ? TEXT(", one aircraft and those about it") : TEXT(""), static_cast<int32>(Held.Keys.size()));
	}
	// (Overview goes by groups: those held one group to it, the rest another, so that one that leaves fades out of the look)
	S.HoldSeen.clear();
	for (const AirShow::PlaneOut& P : S.Show.Planes())
	{
		AirShow::PlaneOut Seen;
		Seen.Key = P.Key;
		Seen.Group = Held.Keys.count(P.Key) ? 1 : 0;
		Seen.At = P.At;
		Seen.Span = P.Span;
		Seen.bShown = P.bShown;
		Seen.bFalling = P.bFalling;
		Seen.bOnGround = P.bOnGround;
		S.HoldSeen.push_back(Seen);
	}
	const AirDesk::Overview::Aim Aim = S.Over.Step(S.HoldSeen, { 1 }, Real, FocusAnchor, !bLookSet, Held.Away);
	OutFocus = FVector(Aim.Focus.X, Aim.Focus.Y, Aim.Focus.Z);
	OutSpan = Aim.Span;
	OutAway = Aim.TypeAway;
	S.HeldPlane = Held.Plane;
	S.bHeldBox = S.bRoam && Held.Plane < 0 && Held.Group >= 0 && S.Watch < 0;
	return Aim.bFound;
}
