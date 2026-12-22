// The real bombs as the flight core hands them to the scene (release 2, 22 December 2026; Brian: "make the bombs look
// realistic"; the Battle rules card's flyBombLook, Battle/AirBombs.h, AIR-SCENE.md item 103). air_bombs_test measures the
// shapes; this flies a recorded air battle through the game's own flight core and reads every bomb and torpedo it lets
// go, as AAirBattle::Draw reads them: each names a real kind, a torpedo a torpedo and a bomb a bomb, the kind its own
// aircraft's (by her model, else her country), the bombs of one stick rocking out of step, and nothing the fight counts
// moved (its size, which decides its blast, as before).
//
// Usage: air_bombs_fly_test <recording.json> [frames a second, 20] [kind that must be seen, ...]
// Exit 1 when a check fails or the raid lets nothing go.

#include "Battle/AirBombs.h"
#include "Battle/AirFeed.h"
#include "Battle/AirShow.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace
{
	int Passed = 0, Failed = 0;
	void Check(bool bGood, const std::string& What)
	{
		if (bGood) ++Passed;
		else
		{
			++Failed;
			std::printf("FAIL: %s\n", What.c_str());
		}
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 2)
	{
		std::fprintf(stderr, "usage: air_bombs_fly_test <recording.json> [frames a second] [kind that must be seen ...]\n");
		return 2;
	}
	std::ifstream In(Argv[1], std::ios::binary);
	std::stringstream Buffer;
	Buffer << In.rdbuf();
	AirFeed::Recording Rec;
	std::string Error;
	if (!In || !AirFeed::ReadRecording(Buffer.str(), Rec, Error) || Rec.Views.size() < 2)
	{
		std::fprintf(stderr, "%s: %s\n", Argv[1], Error.c_str());
		return 2;
	}
	const double Rate = Argc > 2 ? std::max(5.0, std::atof(Argv[2])) : 20.0;
	const std::vector<AirBombs::Kind>& Kinds = AirBombs::Kinds();
	const int Count = static_cast<int>(Kinds.size());

	AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
	AirFeed::Apply(Rec.Board, Show);
	Show.Eye = AirShow::Vec(Rec.Board.TargetX, Rec.Board.TargetY - 6000.0, 5000.0);
	size_t Taken = 0;
	auto TakeNext = [&]()
	{
		const AirFeed::Frame& F = Rec.Views[Taken++];
		Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
	};
	TakeNext();
	TakeNext();
	double T = Rec.Views.front().Head.T;
	const double EndT = Rec.Views.back().Head.T;
	const double Dt = 1.0 / Rate;

	// What each aircraft is (her model and country never change), and what has been seen falling.
	std::map<int, std::pair<std::string, std::string>> Craft;
	std::map<std::pair<std::string, std::string>, long> Seen; // (model, kind) -> frames a bomb of it was in the air
	std::set<std::string> KindsSeen;
	long Frames = 0, BombFrames = 0, Unnamed = 0, WrongSort = 0, WrongKind = 0, NoCraft = 0, BadSway = 0, BadSize = 0, TailFirst = 0;
	long Sticks = 0, InStep = 0;
	while (T < EndT - 1e-9)
	{
		T = std::min(EndT, T + Dt);
		while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) TakeNext();
		Show.Advance(T);
		Show.Effects.clear(); // (the caller plays what has happened and clears it, as the game does)
		++Frames;
		for (const AirShow::PlaneOut& P : Show.Planes()) Craft.emplace(P.Key, std::make_pair(P.Model, P.Nation));
		std::map<int, std::vector<double>> Stick; // (an aircraft's bombs young enough to be rocking still)
		for (const AirShow::Thing& B : Show.Things())
		{
			if (B.Kind != AirShow::ThingKind::Bomb) continue;
			++BombFrames;
			if (B.Sort < 0 || B.Sort >= Count)
			{
				++Unnamed;
				continue;
			}
			const AirBombs::Plan& Is = Kinds[B.Sort].Is;
			if (Is.bTorpedo != B.bTorpedo) ++WrongKind;
			if (!(B.Sway >= 0.0 && B.Sway < 6.2831854)) ++BadSway;
			if (!(B.bTorpedo ? B.Size == 5.5 : (B.Size == 1.8 || B.Size == 2.2))) ++BadSize;
			if (B.bTailFirst) ++TailFirst;
			const auto Hers = Craft.find(B.Key);
			if (Hers == Craft.end())
			{
				++NoCraft;
				continue;
			}
			const AirBombs::Load Due = AirBombs::LoadFor(Hers->second.first, Hers->second.second, B.bTorpedo);
			if (Due.Sort != B.Sort || Due.bTailFirst != B.bTailFirst) ++WrongSort;
			Seen[std::make_pair(Hers->second.first, Is.Name)]++;
			KindsSeen.insert(Is.Name);
			if (B.Age < 1.0 && !B.bTorpedo) Stick[B.Key].push_back(B.Sway);
		}
		for (const auto& [Key, Sways] : Stick)
		{
			if (Sways.size() < 2) continue;
			++Sticks;
			bool bSame = false;
			for (size_t A = 0; A < Sways.size(); ++A)
				for (size_t C = A + 1; C < Sways.size(); ++C) bSame = bSame || std::fabs(Sways[A] - Sways[C]) < 1e-6;
			if (bSame) ++InStep;
		}
	}

	std::printf("%s: %ld frames at %.0f a second; a bomb or torpedo in the air in %ld thing-frames\n", Argv[1], Frames, Rate, BombFrames);
	for (const auto& [What, Much] : Seen) std::printf("  %-16s lets go %-8s (%ld thing-frames)\n", What.first.c_str(), What.second.c_str(), Much);
	Check(BombFrames > 0, "the raid lets bombs or torpedoes go");
	Check(Unnamed == 0, "every bomb and torpedo names a real kind (" + std::to_string(Unnamed) + " thing-frames with none)");
	Check(WrongKind == 0, "a torpedo is a torpedo and a bomb a bomb (" + std::to_string(WrongKind) + " not)");
	Check(NoCraft == 0, "every bomb's aircraft is known (" + std::to_string(NoCraft) + " not)");
	Check(WrongSort == 0, "each is its own aircraft's kind, by her model or her country (" + std::to_string(WrongSort) + " not)");
	Check(BadSway == 0, "each one's own number for its rocking lies in a turn (" + std::to_string(BadSway) + " not)");
	Check(BadSize == 0, "the size that decides its blast is as before: 1.8 or 2.2, a torpedo 5.5 (" + std::to_string(BadSize) + " not)");
	Check(InStep == 0, "no two bombs of a stick rock in step (" + std::to_string(InStep) + " of " + std::to_string(Sticks) + " stick-frames)");
	for (int A = 3; A < Argc; ++A)
	{
		Check(KindsSeen.count(Argv[A]) > 0, std::string("the raid lets go the ") + Argv[A]);
	}
	std::printf("air_bombs_fly_test: %d passed, %d failed (sticks watched %ld, tail-first thing-frames %ld)\n", Passed, Failed, Sticks, TailFirst);
	return Failed == 0 ? 0 : 1;
}
