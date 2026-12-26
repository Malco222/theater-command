// The battle's moments and the way past its quiet stretches (release 2, the land rule row `nextmoment`; LandMoments.h):
// ALandBattle's part. It reads the moments as the rules send them, offers one (or the skip) to his screen, takes the key
// N, runs the clock while a skip is under way and sends his view to the place it comes to. SLandBattleScreen draws it.

#include "Battle/LandBattle.h"

#include "Battle/LandBattleState.h"
#include "Battle/LandField.h"
#include "Battle/LandLive.h"
#include "Battle/ScreenRestRule.h"
#include "TheaterCommand.h"

#include <algorithm>
#include <string>
#include <vector>

bool ALandBattle::MomentsShown() const
{
	if (!State.IsValid() || !FLandLive::RuleNow(TEXT("nextmoment")))
	{
		return false;
	}
	const FLandBattleState& S = *State;
	return Live.IsValid() && !bLiveBroken && S.General.bOn && !S.NightNow.bNight && S.Rec.Me >= 0 && !S.Rec.bSetup && !S.General.Clipboard.Deploying() && !S.bCard && S.Stalled == 0;
}

void ALandBattle::ScoutTheQuiet()
{
	FLandBattleState& S = *State;
	if (!S.Pass.WantsScout())
	{
		if (S.bScoutOut)
		{
			S.bScoutOut = false;
			S.PassScout.Clear();
			Live->ScoutHome();
		}
		return;
	}
	if (!S.bScoutOut)
	{
		S.bScoutOut = true;
		S.PassScout.Clear();
		Live->ScoutOut();
	}
	if (!S.PassScout.IsOut())
	{
		// (he rides from where the rules stand: first what they had fought by then, which PumpLive is still taking in)
		const double At = Live->ScoutFrom();
		if (At < 0.0 || S.Rec.Fought < At - 1e-6)
		{
			return;
		}
		S.PassScout.Begin(S.Rec, S.Moments);
	}
	// (his report, some milliseconds of it a frame)
	const double Began = FPlatformTime::Seconds();
	std::string Piece, Why;
	bool bHalt = false;
	while ((FPlatformTime::Seconds() - Began) * 1000.0 < 4.0 && Live->TakeScouted(Piece, bHalt))
	{
		if (!S.PassScout.Take(Piece, Why))
		{
			UE_LOG(LogTheater, Warning, TEXT("Land moments: a scout's piece not read (%s): the quiet is run fast"), UTF8_TO_TCHAR(Why.c_str()));
			Live->ScoutHome();
			return;
		}
		// (no moment, and he can see no further: the battle ends there, or asks him something)
		const double At = S.PassScout.Goal(S.Battle) >= 0.0 || !bHalt ? S.PassScout.Goal(S.Battle) : S.PassScout.Seen();
		if (At >= 0.0)
		{
			S.Pass.Goal(At);
			ScoutTheQuiet();
			return;
		}
	}
}

double ALandBattle::MomentClock(double From, double To, double Real)
{
	FLandBattleState& S = *State;
	S.MomentHere = -1;
	S.bPassJump = false;
	if (!MomentsShown())
	{
		// (the rules already on their way, which cannot be called back: the clock goes to where they have got to)
		if (S.Pass.IsPassing() && !bLiveBroken)
		{
			S.bPassJump = true;
			To = FMath::Max(To, S.Rec.Fought - 1.0);
		}
		S.Pass.Clear();
		ScoutTheQuiet();
		S.QuietFor = 0.0;
		return To;
	}
	S.Moments.Read(S.Rec);
	// (a fight of his that turns bad is a moment too, release 2, `fares`: LandFares tells the book, and takes it back)
	if (FLandLive::RuleNow(TEXT("fares")))
	{
		S.Fares.Read(S.Rec);
		S.Fares.Tell(S.Moments, S.Rec, To);
	}
	if (!S.Pass.IsOn())
	{
		S.MomentHere = S.Moments.Here(S.Rec, To);
		if (S.MomentHere >= 0)
		{
			// (the unit in his hand, before his eyes: he knows. Not of one among his whole army in hand, key 0)
			const int Unit = S.Moments.All()[static_cast<size_t>(S.MomentHere)].Unit;
			const std::vector<int> Hand = S.General.Clipboard.Chosen();
			double X = 0.0, Y = 0.0;
			FVector2D Pixel;
			if (!S.General.bFilm && Hand.size() <= 3 && std::find(Hand.begin(), Hand.end(), Unit) != Hand.end() && S.Moments.PlaceOf(S.Rec, S.MomentHere, To, X, Y) && PixelOf(X, Y, 0.0, Pixel)
				&& Pixel.X > 0.0 && Pixel.Y > 0.0 && Pixel.X < S.General.ViewW && Pixel.Y < S.General.ViewH)
			{
				S.Moments.See(S.MomentHere, To);
				S.MomentHere = -1;
			}
		}
		S.QuietFor = To > 1.0 && S.AfterUp <= 0.0 && S.Moments.IsQuiet(S.Rec, To) ? S.QuietFor + Real : 0.0;
		return To;
	}

	// The quiet passed over. A clock he stops, or a question, ends it where it stands.
	S.QuietFor = 0.0;
	if (S.Speed <= 0.0 || S.AfterUp > 0.0 || S.General.bAllBackAsk)
	{
		S.Pass.Stop();
	}
	if (S.Pass.Cover() >= LandMoments::Skip::Dark)
	{
		// (a pointer left lying at the screen's edge, or a key held, must not carry off the view under the map)
		S.GeneralIn.EdgeRight = S.GeneralIn.EdgeAhead = S.GeneralIn.PanRight = S.GeneralIn.PanAhead = 0.0;
	}
	const double Began = S.Pass.From();
	ScoutTheQuiet();
	const LandMoments::Skip::Frame Now = S.Pass.Step(Real, From, S.Rec, S.Moments);
	if (Now.PassTo >= 0.0)
	{
		UE_LOG(LogTheater, Display, TEXT("Land moments: the scout found the next moment after %.1f s; the rules go from %.1f s to %.1f s with nobody drawn"), S.Pass.Took(), S.Rec.Fought, Now.PassTo);
		Live->PassTo(Now.PassTo);
	}
	// (its map: the ground laid once a battle, in the first frame nothing of the field shows, and the units as the rules'
	// views come)
	if (S.PassLaid == 0 && S.Pass.Cover() >= LandMoments::Skip::Dark)
	{
		std::string Why;
		S.PassLaid = LandReplay::Build(S.Rec, S.PassMap, Why) ? 1 : -1;
		S.PassViews = S.Rec.Views.size();
		if (S.PassLaid > 0)
		{
			GroundOnMap(S.PassMap);
		}
		else
		{
			UE_LOG(LogTheater, Warning, TEXT("Land moments: no map to pass the quiet on (%s)"), UTF8_TO_TCHAR(Why.c_str()));
		}
	}
	else if (S.PassLaid > 0 && S.PassViews != S.Rec.Views.size())
	{
		LandReplay::Refresh(S.Rec, S.PassMap);
		S.PassViews = S.Rec.Views.size();
	}
	if (Now.bArrived)
	{
		UE_LOG(LogTheater, Display, TEXT("Land moments: from %.0f s to %.0f s passed over in %.1f s%s, the rules at %.1f s; %s"), Began, Now.Battle, S.Pass.Took(), Now.bJumped ? TEXT(" (unseen)") : TEXT(""), S.Rec.Fought,
			Now.Which >= 0 ? UTF8_TO_TCHAR(LandMoments::Plate(S.Moments.All()[static_cast<size_t>(Now.Which)], &S.Rec).c_str()) : TEXT("stopped"));
		GoToMoment(Now.Which);
	}
	if (Now.bJumped)
	{
		// (over all of it in one frame, whatever the clock was set to: the scene plays none of it, and its smoke is that old)
		S.bPassJump = true;
		S.SpeedNow = 1.0;
		S.Lived += (Now.Battle - From) * S.Life;
		return Now.Battle;
	}
	const double Next = S.Speed > 0.0 ? Now.Battle : From;
	S.SpeedNow = Real > 1.0e-6 ? (Next - From) * S.Life / Real : 0.0;
	return Next;
}

void ALandBattle::GoToMoment(int32 Which)
{
	FLandBattleState& S = *State;
	double X = 0.0, Y = 0.0;
	// (the film chooses its own shots: only his own view is taken there)
	if (Which < 0 || S.General.bFilm || !S.Moments.PlaceOf(S.Rec, Which, S.Battle, X, Y))
	{
		return;
	}
	const LandMoments::Moment& M = S.Moments.All()[static_cast<size_t>(Which)];
	if (M.bMine)
	{
		S.General.Armed.clear();
		S.General.Clipboard.Pick(M.Unit, false);
	}
	S.GeneralIn.GoBlock = M.Unit;
	S.GeneralIn.bFollow = false;
}

void ALandBattle::NextMoment(bool bHis)
{
	if (!MomentsShown())
	{
		return;
	}
	FLandBattleState& S = *State;
	if (S.Pass.IsOn())
	{
		S.Pass.Stop();
		return;
	}
	if (S.Rec.bOver && S.Battle >= S.Rec.End - 1e-6)
	{
		return; // (the battle is decided: its card comes in a moment)
	}
	S.FieldMoments += bHis || ScreenRest::QuietPassOn() ? 1 : 0; // (field notes: the key used, or the quiet skipped before his eyes while he only watched)
	auto Say = [&S](const std::string& Words)
	{
		S.Note = Words;
		S.NoteAge = 0.0;
	};
	S.Moments.Read(S.Rec);
	const int Here = S.Moments.Here(S.Rec, S.Battle);
	const int Ahead = Here >= 0 ? -1 : S.Moments.Next(S.Battle);
	const bool bSoon = Ahead >= 0 && S.Moments.All()[static_cast<size_t>(Ahead)].T - S.Battle <= LandMoments::Book::Soon;
	const int Which = Here >= 0 ? Here : bSoon ? S.Moments.BestFrom(Ahead, LandMoments::Skip::Before) : -1;
	double X = 0.0, Y = 0.0;
	if (Which >= 0 && S.Moments.PlaceOf(S.Rec, Which, S.Battle, X, Y))
	{
		// (seen at the pace of life; a clock he has stopped stays stopped)
		if (S.Speed > 1.0)
		{
			SetSpeed(1.0);
		}
		S.Moments.See(Which, FMath::Max(S.Battle, S.Moments.All()[static_cast<size_t>(Which)].T));
		if (!S.General.bFilm)
		{
			Say(Here >= 0 ? LandMoments::Plate(S.Moments.All()[static_cast<size_t>(Which)], &S.Rec) : std::string("WATCH HERE: SOMETHING IS ABOUT TO HAPPEN"));
		}
		GoToMoment(Which);
		return;
	}
	if (S.AfterUp <= 0.0 && !S.General.bAllBackAsk && S.Moments.IsQuiet(S.Rec, S.Battle))
	{
		SetSpeed(1.0);
		GeneralDo(TEXT("letgo"));
		S.Pass.Start(S.Battle, FLandLive::RuleNow(TEXT("quickpass")));
		return;
	}
	if (S.General.bFilm)
	{
		return;
	}
	// Nothing new, and the fight goes on: his unit that has the hardest of it, another at each press.
	const std::vector<int> Hand = S.General.Clipboard.Chosen();
	const int Hard = S.Moments.Hardest(S.Rec, S.Battle, Hand.size() == 1 ? Hand.front() : -1);
	const LandFeed::Block* Block = Hard >= 0 ? S.Rec.BlockOf(Hard) : nullptr;
	if (Block)
	{
		S.General.Armed.clear();
		S.General.Clipboard.Pick(Hard, false);
		S.GeneralIn.GoBlock = Hard;
		S.GeneralIn.bFollow = false;
		LandMoments::Moment Told;
		Told.Words = LandMoments::NameIs(Block) + " in the fight.";
		Say(LandMoments::Plate(Told, &S.Rec));
	}
	else
	{
		Say("NOTHING NEW FOR NOW");
	}
}
