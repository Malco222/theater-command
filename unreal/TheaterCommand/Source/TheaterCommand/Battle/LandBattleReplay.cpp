// The replay map after a land battle (release 2, -TheaterReplayMap; LandReplay.h): ALandBattle's part. Once the after
// card is up it lays the map from the battle's own recording (every view the rules sent), plays its 20 real seconds
// while it is open, and takes the after card's REPLAY MAP and the map's AGAIN and CLOSE. SLandBattleScreen draws it.

#include "Battle/LandBattle.h"

#include "Battle/LandBattleState.h"
#include "Battle/LandField.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TheaterCommand.h"

namespace
{
	/** The ship list's row (read once: the screen asks every frame). */
	bool ReplayMapOn()
	{
		static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("TheaterReplayMap"));
		return bOn;
	}
}

void ALandBattle::GroundOnMap(LandReplay::Map& Out) const
{
	const LandField::Ground* Laid = State.IsValid() ? State->Field.get() : nullptr;
	if (!Laid)
	{
		return;
	}
	// (the hedgerows, walls and lanes the scene laid: a lane's bank and a garden's hedge drawn as hedgerows; a wood's edge
	// is its patch's, and the far strips lie beyond the field)
	for (const LandField::HedgeLine& H : Laid->Hedges())
	{
		if (H.Kind == 0 || H.Kind == 1 || H.Kind == 3)
		{
			LandReplay::AddLine(Out, H.Points, LandReplay::Edge::Hedge);
		}
		else if (H.Kind == 4)
		{
			LandReplay::AddLine(Out, H.Points, LandReplay::Edge::Wall);
		}
	}
	for (const std::vector<std::pair<double, double>>& Lane : Laid->Lanes())
	{
		LandReplay::AddLine(Out, Lane, LandReplay::Edge::Lane);
	}
	// (the houses, the church and the farms' buildings the scene stood up, so a farmyard's wall reads round its farm)
	for (const LandField::HouseFoot& H : Laid->HouseFeet())
	{
		LandReplay::AddBuilding(Out, H.X, H.Y, H.Yaw, H.Long, H.Deep);
	}
}

void ALandBattle::TickReplay(double Real)
{
	if (!State.IsValid())
	{
		return;
	}
	FLandBattleState& S = *State;
	if (!S.bCard)
	{
		return;
	}
	if (S.ReplayLaid == 0 && ReplayMapOn())
	{
		std::string Why;
		S.ReplayLaid = LandReplay::Build(S.Rec, S.ReplayMap, Why) ? 1 : -1;
		if (S.ReplayLaid > 0)
		{
			GroundOnMap(S.ReplayMap);
			// (each end as the last frame shows it; and for his own battle under fog, what his side had found at the last
			// second of play, which the last frame shows)
			size_t Ends[5] = { 0, 0, 0, 0, 0 }, Traced = 0;
			for (const LandReplay::Piece& P : S.ReplayMap.Pieces)
			{
				if (LandReplay::Length(LandReplay::WayTo(P, S.ReplayMap.T1)) >= LandReplay::LeastMove)
				{
					++Traced;
				}
				++Ends[static_cast<int>(LandReplay::PoseAt(P, S.ReplayMap.T1).Ended)];
			}
			const FString Found = S.ReplayMap.Found >= 0
				? FString::Printf(TEXT(" Found %d of %d at %s, the last second of play."), S.ReplayMap.Found, S.ReplayMap.Enemies, UTF8_TO_TCHAR(LandReplay::Clock(S.ReplayMap.PlayEnd - S.ReplayMap.T0).c_str()))
				: FString(TEXT(" A film: every unit seen."));
			UE_LOG(LogTheater, Display, TEXT("Replay map: laid, %d units, %d destroyed, %d fled, %d fell back, %d gone.%s"),
				static_cast<int32>(S.ReplayMap.Pieces.size()), static_cast<int32>(Ends[static_cast<int>(LandReplay::End::Destroyed)]), static_cast<int32>(Ends[static_cast<int>(LandReplay::End::Fled)]),
				static_cast<int32>(Ends[static_cast<int>(LandReplay::End::FellBack)]), static_cast<int32>(Ends[static_cast<int>(LandReplay::End::Gone)]), *Found);
			size_t Rings = 0, Points = 0;
			for (const LandReplay::Shape& Each : S.ReplayMap.Shapes)
			{
				Rings += Each.Rings.size();
			}
			for (const LandReplay::Line& L : S.ReplayMap.Lines)
			{
				Points += L.Points.size();
			}
			UE_LOG(LogTheater, Display, TEXT("Replay map: %d units moved far enough to leave a trace; %d shapes of woods, built, wet and dug ground (%d rings); %d hedgerows, walls and lanes (%d points); %d buildings; %.0f s of battle"),
				static_cast<int32>(Traced), static_cast<int32>(S.ReplayMap.Shapes.size()), static_cast<int32>(Rings), static_cast<int32>(S.ReplayMap.Lines.size()), static_cast<int32>(Points),
				static_cast<int32>(S.ReplayMap.Buildings.size()), S.ReplayMap.T1 - S.ReplayMap.T0);
		}
		else
		{
			UE_LOG(LogTheater, Warning, TEXT("Replay map: not laid (%s): no REPLAY MAP on the after card"), UTF8_TO_TCHAR(Why.c_str()));
		}
	}
	S.Replay.Tick(Real);
}

bool ALandBattle::ReplayShown() const
{
	return State.IsValid() && State->bCard && State->ReplayLaid > 0 && ReplayMapOn();
}

void ALandBattle::ReplayDo(const FString& Word)
{
	if (!ReplayShown())
	{
		return;
	}
	FLandBattleState& S = *State;
	if (Word == TEXT("open"))
	{
		S.Replay.Open();
		UE_LOG(LogTheater, Display, TEXT("Replay map: opened"));
	}
	else if (Word == TEXT("again"))
	{
		if (S.Replay.IsOpen())
		{
			S.Replay.Again();
			UE_LOG(LogTheater, Display, TEXT("Replay map: again from the start"));
		}
	}
	else if (Word == TEXT("close"))
	{
		if (S.Replay.IsOpen())
		{
			S.Replay.Close();
			UE_LOG(LogTheater, Display, TEXT("Replay map: closed, back to the after card"));
		}
	}
}
