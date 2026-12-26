// Battle stations without the engine (Battle/ShipCrewStations, Battle/ShipCrewCore; the rows "crewstations" and
// "flyCrewStations"): every ship's men at ease, the gong, and every one of them to his post; struck and lost on the way there; a
// ship first seen long after it. Holds that whoever is off watch has floor under him and nothing of hers through him, that nobody
// leaps or stays behind, and that a crew nobody calls cruises on.
//
// Usage: battle_stations_test Content/Models/Ships/Fine [NAME ...]
#include "Battle/ShipCrewCore.h"
#include "Battle/ShipCrewFleet.h"
#include "Battle/ShipFineCore.h"
#include "steel.h"

#include <zlib.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace ShipCrew;

namespace
{
	int Wrong = 0, Asked = 0;
	std::map<std::string, int> Said;
	void Hold(bool bTrue, const std::string& Ship, const std::string& What)
	{
		++Asked;
		if (bTrue) return;
		++Wrong;
		if (Said[Ship + What.substr(0, 24)]++ < 2) std::printf("WRONG  %s: %s\n", Ship.c_str(), What.c_str());
	}
	std::string Text(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		return std::string((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
	}
	bool Mesh(const std::string& Path, ShipFineCore::Mesh& Out)
	{
		const std::string Packed = Text(Path);
		uint32_t Long = 0;
		const size_t Head = Packed.empty() ? 0 : ShipFineCore::PackedHead(reinterpret_cast<const uint8_t*>(Packed.data()), Packed.size(), Long);
		if (Head == 0) return false;
		std::vector<uint8_t> Raw(Long);
		uLongf Got = Long;
		return uncompress(Raw.data(), &Got, reinterpret_cast<const uint8_t*>(Packed.data()) + Head, Packed.size() - Head) == Z_OK && ShipFineCore::Read(Raw.data(), Raw.size(), Out);
	}

	constexpr Place Up { 0.0, 0.0, 1.0 };
	constexpr double Dt = 1.0 / 30.0;

	double Off(const Place& A, const Place& B) { return std::sqrt(std::pow(A.X - B.X, 2) + std::pow(A.Y - B.Y, 2) + std::pow(A.Z - B.Z, 2)); }
	std::string At(const Man& M, size_t K, double T)
	{
		char Line[120];
		std::snprintf(Line, sizeof(Line), " (man %zu, post %d, stage %zu, at %.1f %.1f %.1f, %.1f s)", K, M.Post, M.Stage, M.At.X, M.At.Y, M.At.Z, T);
		return Line;
	}

	/** One step, and nobody further on than a man can come in it. */
	void Go(const std::string& Ship, Crew& C, double T, std::vector<Man>& Was)
	{
		Was = C.Men();
		C.Step(T, false, Up);
		for (size_t K = 0; K < Was.size(); ++K)
		{
			const Man& M = C.Men()[K];
			if (Was[K].Seed != M.Seed || Was[K].State == Man::Is::Away || M.State == Man::Is::Away) continue;
			const double Far = Off(M.At, Was[K].At);
			Hold(std::isfinite(M.At.X + M.At.Y + M.At.Z + M.Facing), Ship, "no number for a man" + At(M, K, T));
			Hold(Far < 7.5 * Dt + 0.02, Ship, "a leap of " + std::to_string(Far) + " m" + At(M, K, T));
			int A = -1, B = -1;
			float S = -1.f;
			Shown(M, A, B, S);
			Hold(A >= 0 && B >= 0 && A < AllPoses() && B < AllPoses() && S >= 0.f && S <= 1.f, Ship, "no pose for a man" + At(M, K, T));
		}
	}
	int Many(const Crew& C, Man::Is Which)
	{
		return static_cast<int>(std::count_if(C.Men().begin(), C.Men().end(), [Which](const Man& M) { return M.State == Which; }));
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 2) return 2;
	const std::string Folder = Argv[1];
	std::vector<std::string> Ships(Argv + 2, Argv + Argc);
	if (Ships.empty())
	{
		for (const auto& E : std::filesystem::directory_iterator(Folder + "/../Stations")) Ships.push_back(E.path().stem().string());
		std::sort(Ships.begin(), Ships.end());
	}
	long Men = 0, Ease = 0, Below = 0, Steps = 0;
	double Cost = 0.0, Worst = 0.0, Longest = 0.0;
	long Seen = 0, Cut = 0, Meets = 0;
	for (const std::string& Name : Ships)
	{
		ShipFineCore::Mesh Her, Mid;
		Plan P;
		std::string Error;
		if (!Mesh(Folder + "/" + Name + ".near.shp", Her) || !Mesh(Folder + "/" + Name + ".mid.shp", Mid))
		{
			Hold(false, Name, "no model");
			continue;
		}
		const ShipDecks::Grid Decks = ShipDecks::Of(Mid.At.data(), Mid.Points, Mid.Index.data(), Mid.Index.size());
		if (!ReadPlan(Text(Folder + "/../Crew/" + Name + ".json"), Decks, P, Error) || !ReadStations(Text(Folder + "/../Stations/" + Name + ".json"), P.NearPoints, P.Posts.size(), P.Gong, Error))
		{
			Hold(false, Name, Error + ": run ways again");
			continue;
		}
		{
			Stations Other;
			Hold(!ReadStations(Text(Folder + "/../Stations/" + Name + ".json"), P.NearPoints + 1, P.Posts.size(), Other, Error) && !Other.Good(), Name, "stations of another crew file are read");
		}
		std::vector<std::pair<uint32_t, uint32_t>> Figures;
		for (const Post& M : P.Posts) Figures.emplace_back(M.FirstPoint, M.Points);
		ShipFineCore::LeaveOut(Her, Figures);
		const ShipCrewSteel::Steel Hers(Her);
		const bool bBoat = Name.rfind("Submarine", 0) == 0;
		// (whoever walks a beat goes round her guns and her gear)
		int Paced = 0, InHer = 0;
		for (const Way& Beat : P.Beats)
		{
			for (size_t K = 1; K < Beat.size(); ++K)
			{
				const Place &A = Beat[K - 1], &B = Beat[K];
				const int Bits = 1 + static_cast<int>(Off(A, B) / 0.1);
				for (int S = 0; S < Bits; ++S, ++Paced)
				{
					const double W = static_cast<double>(S) / Bits;
					InHer += Hers.Touches({ A.X + (B.X - A.X) * W, A.Y + (B.Y - A.Y) * W, A.Z + (B.Z - A.Z) * W }, 0.10) ? 1 : 0;
				}
			}
		}
		Hold(InHer * 100 <= Paced, Name, std::to_string(InHer) + " of " + std::to_string(Paced) + " steps of the beats lie in her steel");

		// At ease, twenty seconds of it: only the watch at its posts, and the others where a man can sit or stand.
		Crew C;
		C.Begin(P, 11u, 0.0, true);
		std::vector<Man> Was;
		const int Posts = static_cast<int>(P.Posts.size()), Watch = Many(C, Man::Is::AtPost), Rest = Many(C, Man::Is::AtEase), Down = Many(C, Man::Is::Away);
		Hold(C.Cruises() && Watch + Rest + Down == Posts, Name, "men lost before the gong");
		// (some have no way to their posts but the one they came by, on a turret's roof or in a tub without a gap: always there)
		const int Stay = static_cast<int>(std::count_if(P.Gong.Of.begin(), P.Gong.Of.end(), [](const std::array<int, 2>& K) { return K[0] < 0 && K[1] < 0; }));
		if (!bBoat) Hold(Watch - Stay < 0.6 * (Posts - Stay) && Rest >= 0.1 * Posts, Name, std::to_string(Watch) + " of " + std::to_string(Posts) + " men on watch, " + std::to_string(Stay) + " of them always, " + std::to_string(Rest) + " at ease");
		int Gunned = 0, Guns = 0;
		for (size_t N = 1; N < P.AtGuns.size(); ++N)
		{
			Guns += P.AtGuns[N] > 0 ? 1 : 0;
			Gunned += P.AtGuns[N] > 0 && C.At(static_cast<int>(N)) == P.AtGuns[N] ? 1 : 0;
		}
		if (Guns >= 6) Hold(Gunned >= 1 && Gunned < Guns, Name, std::to_string(Gunned) + " of " + std::to_string(Guns) + " light guns manned before the gong");
		int Poor = 0;
		for (size_t K = 0; K < C.Men().size(); ++K)
		{
			const Man& M = C.Men()[K];
			if (M.State != Man::Is::AtEase) continue;
			double Z = 0.0;
			const bool bFloor = Hers.Floor(M.At, Z) && std::fabs(Z - M.At.Z) < 0.15;
			const bool bTouches = Hers.Touches(M.At, 0.10);
			Poor += bFloor && !bTouches ? 0 : 1;
			if (std::getenv("BS_SAY") && (!bFloor || bTouches)) std::printf("  poor %s %s, floor %d %.2f touches %d%s\n", Name.c_str(), NameOf(M.Now), bFloor, Z - M.At.Z, bTouches, At(M, K, 0.0).c_str());
			for (size_t Q = 0; Q < K; ++Q)
			{
				const Man& O = C.Men()[Q];
				if (O.State == Man::Is::AtEase) Hold(Off(O.At, M.At) > 0.45, Name, "two men at ease in one place" + At(M, K, 0.0));
			}
		}
		Hold(Poor <= 1 + Rest / 20, Name, std::to_string(Poor) + " of " + std::to_string(Rest) + " men at ease in her steel or over none");
		double T = 0.0;
		for (int K = 0; K < 600; ++K) Go(Name, C, T += Dt, Was);
		Hold(C.Cruises() && Many(C, Man::Is::AtEase) == Rest, Name, "men go to their posts and nobody has called them");

		// The gong: all of them, and how long it takes.
		C.Call();
		const double Rang = T;
		std::vector<double> Came;
		int Through = 0, Ran = 0;
		std::vector<Runner> None;
		long Climbed = 0, Tight = 0, Stood = 0, Inside = 0;
		for (int K = 0; K < 120 * 30 && (K < 30 || C.Runs()); ++K)
		{
			const auto T0 = std::chrono::steady_clock::now();
			Go(Name, C, T += Dt, Was);
			const double Took = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - T0).count();
			Cost += Took;
			Worst = std::max(Worst, Took);
			++Steps;
			for (size_t Q = 0; Q < C.Men().size(); ++Q)
			{
				const Man& M = C.Men()[Q];
				if (M.State == Man::Is::AtPost && Was[Q].State == Man::Is::Called)
				{
					Came.push_back(T - Rang);
					const Post& To = P.Posts[static_cast<size_t>(M.Post)];
					Hold(Off(M.At, To.At) < 0.35, Name, "a man has come to a place that is not his post" + At(M, Q, T));
					Hold(!M.bCap, Name, "a man at his gun without his helmet" + At(M, Q, T));
				}
				if (M.State == Man::Is::Called) Hold(M.Now != Move::Climb, Name, "a man climbs as if there were no rungs" + At(M, Q, T));
				// (every fifth step: the men on one ladder a man's height apart, and those who wait for it beside one another)
				if (K % 5 == 0 && M.State == Man::Is::Called && M.Stage > 0)
				{
					Climbed += M.bLadder ? 1 : 0;
					Stood += M.bLadder ? 0 : 1;
					bool bTight = false, bInside = false;
					for (size_t O = 0; O < C.Men().size(); ++O)
					{
						const Man& N = C.Men()[O];
						if (O == Q || N.State != Man::Is::Called || N.Stage == 0 || N.bLadder != M.bLadder) continue;
						const double Flat = std::hypot(N.At.X - M.At.X, N.At.Y - M.At.Y), Over = std::fabs(N.At.Z - M.At.Z);
						bTight = bTight || (M.bLadder && Flat < 0.45 && Over < 1.35);
						bInside = bInside || (!M.bLadder && Flat < 0.30 && Over < 0.5 && N.Now == Move::Stand && M.Now == Move::Stand);
					}
					Tight += bTight ? 1 : 0;
					Inside += bInside ? 1 : 0;
				}
				// (every fifth step: on his feet nothing of hers goes through his chest)
				if (K % 5 != 0 || M.State != Man::Is::Called || M.bLadder || M.Stage == 0 || M.Stage >= P.Gong.Berths[static_cast<size_t>(M.Berth)].Way.size()) continue;
				if (P.Gong.Berths[static_cast<size_t>(M.Berth)].Way[M.Stage].How != Stretch::By::Foot) continue;
				++Ran;
				Through += Hers.Touches(M.At, 0.06) ? 1 : 0;
				for (size_t O = 0; O < Q; ++O)
				{
					if (C.Men()[O].State == Man::Is::Called && C.Men()[O].Stage > 0 && Off(C.Men()[O].At, M.At) < 0.22) { ++Meets; break; }
				}
			}
		}
		Hold(!C.Runs() && Many(C, Man::Is::Called) == 0 && Many(C, Man::Is::AtPost) == Posts, Name, std::to_string(Posts - Many(C, Man::Is::AtPost)) + " men never come to their posts");
		for (size_t K = 0; K < C.Men().size(); ++K)
		{
			if (C.Men()[K].State == Man::Is::Called) Hold(false, Name, "still on his way" + At(C.Men()[K], K, T));
		}
		std::sort(Came.begin(), Came.end());
		Hold(static_cast<int>(Came.size()) == Rest + Down, Name, "men at their posts who were never on their way there");
		if (!Came.empty()) Hold(Came.back() < 75.0, Name, "the last man comes after " + std::to_string(Came.back()) + " s");
		Hold(Through <= 3 + Ran / 25, Name, std::to_string(Through) + " of " + std::to_string(Ran) + " times a man runs through her steel");
		// (over a rim the next man starts when the one before him is four fifths over it, Crew::Clears: one such pair is told four
		// times, and on a submarine's few steps that is all there is)
		Hold(Tight * 20 <= Climbed + 80, Name, std::to_string(Tight) + " of " + std::to_string(Climbed) + " times a man on a ladder has another at his heels");
		Hold(Inside * 50 <= Stood + 100, Name, std::to_string(Inside) + " of " + std::to_string(Stood) + " times a man waits inside another");
		std::printf("     %-16s %3d men: %3d on watch, %3d at ease, %3d below; half at their posts after %4.1f s, all but one in ten %4.1f, the last %4.1f; steel %.1f %%\n", Name.c_str(), Posts, Watch, Rest, Down,
			Came.empty() ? 0.0 : Came[Came.size() / 2], Came.empty() ? 0.0 : Came[Came.size() * 9 / 10], Came.empty() ? 0.0 : Came.back(), Ran > 0 ? 100.0 * Through / Ran : 0.0);
		Longest = std::max(Longest, Came.empty() ? 0.0 : Came.back());
		Men += Posts;
		Ease += Rest;
		Below += Down;
		Seen += Ran;
		Cut += Through;

		// Struck at ease, and again on the way: it rings by itself, a party goes to the fire, and all who live are at their posts
		// in the end.
		{
			Crew S;
			S.Begin(P, 23u, 0.0, true);
			double Now = 0.0;
			for (int K = 0; K < 30; ++K) Go(Name, S, Now += Dt, Was);
			S.Strike(0.12, 1, 3.0);
			Hold(!S.Cruises(), Name, "she is struck and nobody goes to his post");
			for (int K = 0; K < 170 * 30; ++K)
			{
				if (K == 240) S.Strike(-0.2, -1, 2.0);
				Go(Name, S, Now += Dt, Was);
			}
			const int Dead = Many(S, Man::Is::Dead), There = Many(S, Man::Is::AtPost);
			Hold(There + Dead + Many(S, Man::Is::OnBeat) >= static_cast<int>(S.Men().size()) - 1, Name, std::to_string(S.Men().size() - static_cast<size_t>(There + Dead + Many(S, Man::Is::OnBeat))) + " men neither at their posts nor dead");
		}
		// Lost four seconds after the gong: they turn round for the rail, and those still below come up to it.
		{
			Crew S;
			S.Begin(P, 24u, 0.0, true);
			S.Call();
			double Now = 0.0;
			for (int K = 0; K < 120; ++K) Go(Name, S, Now += Dt, Was);
			S.Lose(1, false);
			for (int K = 0; K < 70 * 30; ++K) Go(Name, S, Now += Dt, Was);
			Crew O;
			O.Begin(P, 24u, 0.0);
			O.Lose(1, false);
			for (int K = 1; K <= 70 * 30; ++K) O.Step(K * Dt, false, Up);
			const int Mine = Many(S, Man::Is::AtRail) + Many(S, Man::Is::OnRope), Theirs = Many(O, Man::Is::AtRail) + Many(O, Man::Is::OnRope);
			if (!bBoat) Hold(Mine >= 0.55 * Theirs, Name, std::to_string(Mine) + " men at the rail, " + std::to_string(Theirs) + " from their posts");
			Hold(Many(S, Man::Is::AtEase) == 0, Name, "men sit on while she goes down");
		}
		// One of her guns opens fire, and nobody has rung.
		{
			Crew S;
			S.Begin(P, 25u, 0.0, true);
			S.Step(Dt, true, Up);
			Hold(!S.Cruises(), Name, "her guns fire and nobody goes to his post");
		}
		// The fleet: a crew seen at the gong runs, one first seen a minute after it is at its posts, and with it off she has no
		// other looks, no ladders and nobody away from his post.
		for (const bool bOn : { true, false })
		{
			Fleet F;
			F.bStations = bOn;
			const int Of = F.KindOf("USA", P.bCarrier, false);
			const size_t Looks = LooksOf("USA", P.bCarrier, false).size();
			Hold(F.Kinds()[static_cast<size_t>(Of)].Looks.size() == Looks + (bOn ? static_cast<size_t>(std::count_if(F.Kinds()[static_cast<size_t>(Of)].Capped.begin(), F.Kinds()[static_cast<size_t>(Of)].Capped.end(), [](int K) { return K >= 0; })) : 0), Name, "a navy's looks miscounted");
			const auto Shared = std::make_shared<const Plan>(P);
			F.Lay(1, Shared, Of, 5u);
			F.Lay(2, Shared, Of, 5u);
			Happening Rings;
			Rings.What = Happening::Is::Stations;
			Rings.At = 101.0;
			Eye From;
			From.At = { 0.0, -120.0, 40.0 };
			From.Ahead = { 0.0, 0.95, -0.31 };
			From.Wide = 1.3;
			Lying Lies;
			Picture Out;
			std::vector<Runner> Runners;
			int Most = 0;
			for (double Now = 100.0; Now < 112.0; Now += 0.05)
			{
				if (bOn && Now >= 101.0 && Rings.Hard > 0.0)
				{
					F.Tell(1, Rings);
					F.Tell(2, Rings);
					Rings.Hard = 0.0;
				}
				F.Begin(Now, From);
				if (F.Sees(1, { 0.0, 0.0, 0.0 })) F.Lies(1, Lies);
				F.End(Out);
				Hold(F.Running(1, Runners), Name, "a crew in sight, and nobody knows who runs");
				Most = std::max(Most, static_cast<int>(Runners.size()));
			}
			const size_t Thought = static_cast<size_t>(std::count_if(P.Gong.Ladders.begin(), P.Gong.Ladders.end(), [](const Ladder& L) { return L.bThought; }));
			if (bOn && !bBoat) Hold(Most >= std::max(2, Posts / 10), Name, "at most " + std::to_string(Most) + " men on their way at once");
			if (!bOn) Hold(Most == 0, Name, "men run, and there is no gong");
			Hold(bOn ? Out.Ladders.size() >= 2 * Thought : Out.Ladders.empty() && Out.Doors.empty(), Name, "her ladders");
			// (where a man steps off a ladder onto a deck his hands are on two bars over its head: Move::Crest)
			for (size_t K = 0; bOn && K < P.Gong.Ladders.size(); ++K)
			{
				const Ladder& L = P.Gong.Ladders[K];
				if (L.bRim || (!L.bThought && L.Top >= L.Head + 0.45)) continue;
				for (const double Side : { -0.25, 0.25 })
				{
					const Place Hand { L.Foot.X - Side * L.OutY, L.Foot.Y + Side * L.OutX, L.Head + 0.85 };
					Hold(std::any_of(Out.Ladders.begin(), Out.Ladders.end(), [&Hand](const Rod& R)
					{
						return std::hypot(R.From.X - Hand.X, R.From.Y - Hand.Y) < 0.03 && std::hypot(R.To.X - Hand.X, R.To.Y - Hand.Y) < 0.03 && std::min(R.From.Z, R.To.Z) < Hand.Z && std::max(R.From.Z, R.To.Z) > Hand.Z;
					}), Name, "no bar for his hand over the head of ladder " + std::to_string(K));
				}
			}
			F.Begin(170.0, From);
			if (F.Sees(2, { 0.0, 0.0, 0.0 })) F.Lies(2, Lies);
			F.End(Out);
			Hold(F.Running(2, Runners) && Runners.empty(), Name, "she is seen a minute after the gong and her men still run");
			int Served = 0;
			for (size_t N = 1; N < P.AtGuns.size(); ++N) Served += F.Serves(2, static_cast<int>(N)) == P.AtGuns[N] ? 1 : 0;
			Hold(Served == static_cast<int>(P.AtGuns.size()) - 1, Name, "a minute after the gong not all of her guns are manned");
		}
	}
	std::printf("battle_stations_test: %zu ships, %ld men (%ld at ease, %ld below before the gong), the last at his post after %.0f s; %.1f %% of the way in her steel, %.2f %% in another man; a step %.0f microseconds a ship, %.0f the worst; %d asked, %s\n", Ships.size(), Men, Ease, Below, Longest,
		Seen > 0 ? 100.0 * static_cast<double>(Cut) / static_cast<double>(Seen) : 0.0, Seen > 0 ? 100.0 * static_cast<double>(Meets) / static_cast<double>(Seen) : 0.0, Steps > 0 ? Cost / static_cast<double>(Steps) : 0.0, Worst, Asked, Wrong == 0 ? "all held" : (std::to_string(Wrong) + " WRONG").c_str());
	return Wrong == 0 ? 0 : 1;
}
