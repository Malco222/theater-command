// Vapor off the wingtips in the scene (AIR-SCENE.md item 219, the row flyTipVapor; Battle/AirTips says what it is, and why).
// Each frame, once the show has been advanced and the gusts are laid over it, every aircraft tells how it flies as it is drawn; one
// that pulls hard enough has its two tips asked for, and AirBattleVapour.cpp lays the ribbons after the bombers' trails, in the
// same mesh and the same draw. So it needs those trails' row (flyGrandTrails) on: without their mesh there is nothing of it.
// Looks only: nothing the rules count reads any of it. Off (-TheaterAirNoTipVapor), nothing here runs.

#include "Battle/AirBattle.h"

#include "Battle/AirBattleState.h"
#include "Battle/LandLive.h"
#include "TheaterCommand.h"

void AAirBattle::TipsRead()
{
	FAirBattleState& S = *State;
	S.bTipVapor = FLandLive::RuleNow(TEXT("flyTipVapor")) && S.GrandTrailsOn == 1;
	S.Wisps.Begin(S.Sky.Sky.CoverLaid(), S.Sky.Base, S.Sky.DeckTop);
	S.WingTips.clear();
	if (S.bTipVapor)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"Vapor off the wingtips\" (flyTipVapor) on: from %.1f g at the deck of cloud (%.0f m), %.1f g at 8,000 m."),
			S.Wisps.FromAt(S.Sky.Base), S.Sky.Base, S.Wisps.FromAt(8000.0));
	}
}

void AAirBattle::TipsFly()
{
	FAirBattleState& S = *State;
	if (!S.bTipVapor)
	{
		return;
	}
	const double Now = S.Show.AirNow();
	for (const AirShow::PlaneOut& P : S.Show.Planes())
	{
		if (!P.bShown || P.bFalling || P.bOnGround)
		{
			continue;
		}
		const AirRough::Pose Drawn = RoughLaid(P);
		if (!S.Wisps.Fly(P.Key, Now, Drawn.At, Drawn.Heading, Drawn.Pitch, Drawn.Bank, P.Speed))
		{
			continue;
		}
		// (where the wing of the model she is drawn from ends; until that is made, where a wing's ends lie)
		AirShow::Vec Tips[2] = { AirShow::Vec(0.13 * P.Span, -0.49 * P.Span, 0.0), AirShow::Vec(0.13 * P.Span, 0.49 * P.Span, 0.0) };
		if (const FPlaneMade* Made = PlaneMade.Find(P.Key))
		{
			const std::string Shape(TCHAR_TO_UTF8(*Made->Shape));
			auto Kept = S.WingTips.find(Shape);
			if (Kept == S.WingTips.end())
			{
				FVector Port, Starboard;
				if (WingTipsOf(Made->Shape, Port, Starboard))
				{
					const auto Own = [Units = UnitsPerMetre](const FVector& V) { return AirShow::Vec(V.X / Units, V.Y / Units, V.Z / Units); };
					Kept = S.WingTips.emplace(Shape, std::make_pair(Own(Port), Own(Starboard))).first;
				}
			}
			if (Kept != S.WingTips.end())
			{
				Tips[0] = Kept->second.first;
				Tips[1] = Kept->second.second;
			}
		}
		S.Wisps.Lay(P.Key, Tips);
	}
	S.Wisps.Step(Now);
}
