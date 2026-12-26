// The rough air in the scene (AIR-SCENE.md item 204, the row flyRoughAir; Battle/AirRough says what it is, and why).
// Each frame, once the show has been advanced and before its effects are played, RoughStep works out what the gusts, the
// pilots' hands and the bursts close by lay over each aircraft; Draw stands each where RoughLaid says, and PlayEffects
// plays what belongs to an aircraft, her guns, the strikes on her, her smoke, where RoughAt says, so that it stays on her.
// Nothing of the show is changed: the cameras, the marks and the words go on reading where the flight core has her, and
// so she is seen to ride in a picture that stands still.
// Off (-TheaterAirNoRoughAir), nothing here runs.

#include "Battle/AirBattle.h"

#include "Battle/AirBattleState.h"
#include "Battle/AirRough.h"
#include "Battle/LandLive.h"
#include "TheaterCommand.h"

static bool RoughAirOn()
{
	return FLandLive::RuleNow(TEXT("flyRoughAir"));
}

void AAirBattle::RoughRead()
{
	FAirBattleState& S = *State;
	S.bRoughAir = RoughAirOn();
	S.Rough = AirRough();
	if (S.bRoughAir)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"Rough air and close bursts rock the planes\" (flyRoughAir) on."));
	}
}

void AAirBattle::RoughStep()
{
	FAirBattleState& S = *State;
	if (!S.bRoughAir)
	{
		return;
	}
	const int Throws = S.Rough.Throws;
	S.Rough.SetDeck(S.Sky.Base, S.Sky.DeckTop);
	S.Rough.Step(S.Show.Planes(), S.Show.Effects, S.Show.AirNow(), S.Show.Ground);
	if (S.Rough.Throws != Throws)
	{
		UE_LOG(LogTheater, Verbose, TEXT("Air battle: at air %.1f s a burst close by throws %d aircraft (%d so far)."), S.Show.AirNow(), S.Rough.Throws - Throws, S.Rough.Throws);
	}
}

AirRough::Pose AAirBattle::RoughLaid(const AirShow::PlaneOut& P) const
{
	return State->bRoughAir ? State->Rough.Laid(P) : AirRough::Pose{ P.At, P.Heading, P.Pitch, P.Bank };
}

AirShow::Vec AAirBattle::RoughAt(const AirShow::Fx& E) const
{
	return State->bRoughAir ? State->Rough.Carry(E) : E.At;
}
