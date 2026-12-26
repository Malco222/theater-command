// Which way the strategy camera looks at a fight between fighters (AIR-SCENE.md item 210, the row flyFightView; Battle/AirView
// says how, and why). 26 December 2026, the Mac's own pictures: a fighter squadron followed over the Rhineland, two aircraft
// and a deck of cloud, in a battle of hundreds.
// AimEye asks FightViewLook for a turn and a tilt to lay over the player's own (Yaw and Pitch), and nothing else changes: what
// the camera holds is AirHold's, how near it stands and how it is eased AirDesk::Overview's. His own turn is never written while
// the camera goes round (the films of a moment take a changed Yaw for his hand on the camera); his first drag takes what
// was laid over it into it, so the picture goes on from where it stands. And once the look is eased, FightViewKeep moves it
// so far that the fighter held stays in the picture. Looks only: nothing the rules count reads any of it.
// Off (-TheaterAirNoFightView), nothing here runs.

#include "Battle/AirBattle.h"

#include "Battle/AirBattleState.h"
#include "Battle/AirView.h"
#include "Battle/LandLive.h"
#include "TheaterCommand.h"

static bool FightViewOn()
{
	return FLandLive::RuleNow(TEXT("flyFightView"));
}

void AAirBattle::FightViewRead()
{
	FAirBattleState& S = *State;
	S.bFightView = FightViewOn();
	S.View = AirView();
	S.ViewTurn = AirView::Turn();
	S.HeldPlane = -1;
	S.bViewHand = false;
	if (S.bFightView)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"The camera looks into the fight\" (flyFightView) on: a fighter is seen from the side with the most of the battle behind her, until his hand turns the camera."));
	}
}

void AAirBattle::FightViewLook(double Real, const AirShow::Vec& Focus, double Away, double& Heading, double& Down)
{
	FAirBattleState& S = *State;
	if (!S.bFightView)
	{
		return;
	}
	AirView::Told Told;
	Told.Real = Real;
	Told.Plane = S.HeldPlane;
	Told.bBox = S.bHeldBox; // (row flyRoam: a formation, begun on from the side with the most of the fight about it)
	Told.Side = S.Desk.MySideIndex();
	Told.bCut = !bLookSet;
	Told.bHand = S.bViewHand;
	S.bViewHand = false;
	Told.Yaw = Yaw; // (the scene's turn is the compass's: its X is north, its Y east, World)
	Told.Pitch = Pitch;
	Told.Away = Away;
	Told.Look = Focus;
	for (const AirShow::Ship& Ship : S.Show.Ships())
	{
		if (!Ship.bSunk)
		{
			Told.Ships.push_back(Ship.At);
		}
	}
	const FVector Sun = TowardSun(); // (the scene's X is the board's Y, its Y the board's X: World)
	Told.Sun = AirShow::Vec(Sun.Y, Sun.X, Sun.Z);
	const int Rounds = S.View.Rounds;
	S.ViewTurn = S.View.Step(S.Show.Planes(), Told);
	if (S.View.Rounds != Rounds)
	{
		UE_LOG(LogTheater, Verbose, TEXT("Air battle: at air %.1f s the camera goes round aircraft %d, to where more of the battle is behind her."), S.Show.AirNow(), S.HeldPlane);
	}
	Heading += S.ViewTurn.Yaw;
	Down = FMath::Clamp(Down + S.ViewTurn.Pitch, -80.0, 10.0);
}

AirShow::Vec AAirBattle::FightViewKeep(double Real, const AirShow::Vec& Look, double Away, double Heading, double Down)
{
	FAirBattleState& S = *State;
	if (!S.bFightView)
	{
		return Look;
	}
	AirView::Told Told;
	Told.Real = Real;
	Told.Plane = S.HeldPlane;
	Told.bCut = !bLookSet;
	Told.Yaw = Heading;
	Told.Pitch = Down;
	Told.Away = Away;
	Told.Look = Look;
	return Look + S.View.Keep(S.Show.Planes(), Told);
}

void AAirBattle::FightViewTaken()
{
	FAirBattleState& S = *State;
	if (!S.bFightView)
	{
		return;
	}
	Yaw += S.ViewTurn.Yaw;
	Pitch = FMath::Clamp(Pitch + S.ViewTurn.Pitch, -80.0, 10.0);
	S.ViewTurn = AirView::Turn();
	S.bViewHand = true;
}
