// Escorts fly over their bombers (Brian, 11 December 2026, after a 3D bomber raid on his Play build: "When the battle
// began, the fighters that were covering the bombers were way out ahead, which seems not realistic. The fighters should
// be flying above the bombers to protect them in a realistic manner, not way out in advance"). The Battle rules card's
// "Escorts fly over their bombers" (FLandLive's rule flyEscortOver; AirShow::Show::SetEscortOver). The battle's escort
// roles are its own and untouched (doctrine.ts escortRoles; sim.ts role()): a lone 1944 American escort is a free sweep,
// which the battle places 7 km ahead of its box from the first second (book.ts SKY.escort.ahead), and off, the scene
// flies it there.
//
// This plays a recorded air battle through the game's own flight core, as a recording plays in the game, and once an
// air second measures each escort group's fighters against the box it escorts (the middle and heading of its bombers):
// how far ahead of it (the median), how far out to a side, how far above; in the approach (until the enemy's nearest
// fighter is within 12 km of the box, Show::SweepOutTo) and after. With the row on it is a check (exit 1 on a failure):
//  - every escort is made at its station as the battle opens (Checks::EscortsMadeOnStation), within 3 km of its box
//    and above it, not where the battle's own place for its group is;
//  - through the approach, every escort group's median is above its box (300 m and more) and no more than 3 km ahead.
// Off, it only reports.
//
// Usage: air_escort_test <recording.json> <row 0|1> [frames a second, 30] [x speed, 1]
#include "Battle/AirShow.h"
#include "Battle/AirFeed.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	struct Seen
	{
		std::string Name, Role, Nation, Model;
		int Box = -1;
		bool bFirst = false;
		double FirstAhead = 0.0, FirstAcross = 0.0, FirstUp = 0.0;
		std::vector<double> Ahead, Across, Up;      // the approach, a median an air second
		std::vector<double> AheadF, AcrossF, UpF;   // after it
	};

	double Median(std::vector<double> V)
	{
		if (V.empty()) return 0.0;
		std::sort(V.begin(), V.end());
		return V[V.size() / 2];
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3)
	{
		std::fprintf(stderr, "usage: air_escort_test <recording.json> <row 0|1> [fps] [speed]\n");
		return 2;
	}
	const std::string Path = Argv[1];
	const bool bRow = std::string(Argv[2]) == "1";
	const double Fps = Argc > 3 ? std::atof(Argv[3]) : 30.0;
	const double Speed = Argc > 4 ? std::atof(Argv[4]) : 1.0;

	std::ifstream In(Path, std::ios::binary);
	if (!In) { std::fprintf(stderr, "cannot read %s\n", Path.c_str()); return 2; }
	std::stringstream Buffer;
	Buffer << In.rdbuf();
	AirFeed::Recording Rec;
	std::string Error;
	if (!AirFeed::ReadRecording(Buffer.str(), Rec, Error)) { std::fprintf(stderr, "%s: %s\n", Path.c_str(), Error.c_str()); return 2; }

	AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
	AirFeed::Apply(Rec.Board, Show);
	Show.SetSmooth(true);
	Show.SetBoxKeep(true);
	Show.SetTightBox(true);
	Show.SetEscortOver(bRow);
	Show.Eye = AirShow::Vec(Rec.Board.TargetX, Rec.Board.TargetY - 6000.0, 5000.0);

	const double Scale = std::max(0.1, Rec.Board.Scale);
	const double Run = (1.0 / Fps) * Speed / Scale;
	size_t Taken = 0;
	auto TakeNext = [&]()
	{
		const AirFeed::Frame& F = Rec.Views[Taken++];
		Show.Take(F.Head.T, F.Groups, F.Events, F.Ships);
	};
	TakeNext();
	double T = Rec.Views.front().Head.T;
	const double EndT = Rec.Views.back().Head.T;
	std::map<int, Seen> Seens;
	double NextRead = 0.0;
	while (T < EndT - 1e-9)
	{
		T = std::min(EndT, T + Run);
		while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) TakeNext();
		Show.Advance(T);
		const double Air = Show.AirNow();
		if (Air < NextRead) continue;
		NextRead = Air + 1.0;
		for (const auto& [Id, G] : Show.Groups())
		{
			if (!G.bFighter || G.With < 0 || G.Doing == AirShow::Act::Down) continue;
			const auto Bx = Show.Groups().find(G.With);
			if (Bx == Show.Groups().end() || Bx->second.bFighter || Bx->second.Side != G.Side) continue;
			// (the box: its bombers' middle and heading, as the eye sees it)
			double Mx = 0.0, My = 0.0, Mz = 0.0, Sx = 0.0, Sy = 0.0;
			int Bombers = 0;
			std::vector<const AirShow::PlaneOut*> Mine;
			double Enemy = 1e12;
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				if (!P.bShown || P.bFalling || P.bOnGround) continue;
				if (P.Group == G.With)
				{
					Mx += P.At.X; My += P.At.Y; Mz += P.At.Z;
					Sx += std::sin(P.Heading * 3.14159265358979 / 180.0);
					Sy += std::cos(P.Heading * 3.14159265358979 / 180.0);
					++Bombers;
				}
				else if (P.Group == Id) Mine.push_back(&P);
			}
			if (Bombers == 0 || Mine.empty()) continue;
			Mx /= Bombers; My /= Bombers; Mz /= Bombers;
			for (const AirShow::PlaneOut& P : Show.Planes())
				if (P.bShown && !P.bFalling && !P.bOnGround && P.bFighter && P.Side != G.Side) Enemy = std::min(Enemy, std::hypot(P.At.X - Mx, P.At.Y - My));
			const double Face = std::atan2(Sx, Sy), Fx = std::sin(Face), Fy = std::cos(Face);
			std::vector<double> A, X, U;
			for (const AirShow::PlaneOut* P : Mine)
			{
				const double Dx = P->At.X - Mx, Dy = P->At.Y - My;
				A.push_back(Dx * Fx + Dy * Fy);
				X.push_back(std::fabs(Dx * Fy - Dy * Fx));
				U.push_back(P->At.Z - Mz);
			}
			Seen& S = Seens[Id];
			if (S.Name.empty()) { S.Name = G.Name; S.Role = G.Role; S.Nation = G.Nation; S.Model = G.Model; S.Box = G.With; }
			if (!S.bFirst)
			{
				S.bFirst = true;
				S.FirstAhead = Median(A); S.FirstAcross = Median(X); S.FirstUp = Median(U);
			}
			const bool bApproach = Enemy > Show.SweepOutTo;
			(bApproach ? S.Ahead : S.AheadF).push_back(Median(A));
			(bApproach ? S.Across : S.AcrossF).push_back(Median(X));
			(bApproach ? S.Up : S.UpF).push_back(Median(U));
		}
	}
	const AirShow::Checks& C = Show.Checked();
	std::printf("%s, \"Escorts fly over their bombers\" (flyEscortOver) %s: battle %.1f s\n", Rec.Key.c_str(), bRow ? "on" : "off", EndT);
	std::printf("  escorts made at their stations %d; a sweep's steps on its station over its box %ld\n", C.EscortsMadeOnStation, C.SweepStationSteps);
	bool bOk = true;
	for (const auto& [Id, S] : Seens)
	{
		std::printf("  group %d %s (%s %s), %s escort of group %d:\n", Id, S.Name.c_str(), S.Model.c_str(), S.Nation.c_str(), S.Role.c_str(), S.Box);
		std::printf("    the first second: %.0f m ahead, %.0f m out, %.0f m above its box (medians)\n", S.FirstAhead, S.FirstAcross, S.FirstUp);
		std::printf("    the approach (%zu air s, the enemy's fighters over %.0f km off): %.0f m ahead, %.0f m out, %.0f m above (medians of the seconds' medians)\n",
			S.Ahead.size(), Show.SweepOutTo / 1000.0, Median(S.Ahead), Median(S.Across), Median(S.Up));
		std::printf("    after it (%zu air s): %.0f m ahead, %.0f m out, %.0f m above\n", S.AheadF.size(), Median(S.AheadF), Median(S.AcrossF), Median(S.UpF));
		if (!bRow) continue;
		const bool bMade = std::hypot(S.FirstAhead, S.FirstAcross) <= 3000.0 && S.FirstUp >= 300.0;
		std::printf("    %s: made at its station, within 3 km of its box and 300 m and more above it\n", bMade ? "pass" : "FAIL");
		bOk = bOk && bMade;
		if (!S.Ahead.empty())
		{
			const bool bOver = Median(S.Up) >= 300.0 && Median(S.Ahead) <= 3000.0;
			std::printf("    %s: through the approach above its box, no more than 3 km ahead of it\n", bOver ? "pass" : "FAIL");
			bOk = bOk && bOver;
		}
	}
	if (bRow && C.EscortsMadeOnStation == 0)
	{
		std::printf("  FAIL: no escort made at its station\n");
		bOk = false;
	}
	std::printf(bOk ? "ALL CHECKS PASSED\n" : "SOME CHECKS FAILED\n");
	return bOk ? 0 : 1;
}
