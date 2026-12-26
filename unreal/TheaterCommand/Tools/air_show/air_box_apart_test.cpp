// No two bombers drawn inside each other (Brian's Mac pictures of 11 December 2026, pass 2: bombrun-08-t24s, the lead
// B-17 and a second one overlapping on the bomb run, "wings and tails through each other"). This plays a recorded air
// battle through the game's own flight core as AAirBattle::Tick plays it with every row as Brian's Play build ships it
// (the tight box, each bomber keeping her place, the box closing up, the straggler's fall, the escorts over, the bomb
// run, the pilots' rows, the falls' looks and flak's hits; the slower pace at x1, the pace eased; the bomb run's eye
// moving the show's eye as it does), and every frame measures how close any two bombers' airframes come: each drawn as
// the scene draws her (her model file's own far mesh, about the middle of its points' box, at her heading, pitch and
// bank), the gap between the two the least distance from a point of either's skin to the other's.
//
// Usage: air_box_apart_test <recording.json> [frames: N a second | mac] [show seed, 0 the recording's] [x speed, 1]
//        air_box_apart_test --source <Source/TheaterCommand>   (the row's Unreal side, read as text: it cannot be built here)
// Environment: AIR_APART_ROWS=0 flies the core with the formation and bomb run rows off (as the core is left unset);
// AIR_APART_ROW=0 flies every row as shipped but the one that mends it, "Bombers never drawn through one another"
// (flyBoxApart, Show::SetBoxApart), as Brian's Play build of 11 December had it: the gate fails there;
// AIR_APART_TELL=1 prints each close meeting with what the two were doing; AIR_APART_MODELS=<dir> the model files
// (default: beside the recording, Content/Data/AirBattles -> Content/Models); AIR_APART_CSV=<file> each meeting's
// frames (air s, keys, gap, what each was doing) for the pictures; AIR_APART_TRACE=a,b,from,to (and
// AIR_APART_TRACE_STEP, air s) where two bombers are and what each is about; AIR_APART_MOST, AIR_APART_STRAG_MOST,
// AIR_APART_STRAG_M, AIR_APART_ASIDE_M, AIR_APART_ASIDE_MOST and AIR_APART_ASIDE_LOOK the row's pushes and margins, to
// try others by.
//
// What the row mends, each its own cause (AirShow.h, SetBoxApart, says how): a bomber going down still flying ran up to
// her top speed at the box's height through those ahead (PilotFall's cap) and met those under her as her nose went down
// (FallAside); two stragglers dropping back came to one place (StragAside, StragGiveWay); torpedo aircraft turning for
// home each by the nearer way round turned into each other (the box's places given across it, Band::bHomeLaid, and one
// way round, Band::HomeWay); and a bomber flying off her place, a dive bomber joining or moving up, a torpedo aircraft
// going abreast or away, passed through the others (FlyAside). The tight box's own places are never moved.
//
// The gate (exit 1 when broken): any two bombers flying (not falling, not on the ground), in their places, closing
// up, joining or straggling, their airframes never closer than LeastGapM; and a falling bomber's never closer than it
// to another's, flying or falling (the battle's loss falls as it falls, but never drawn through another: a collision
// is the battle's own, "collide" or "struck"). The real spacing it stands for:
//  - the B-17 Pilot Training Manual (Headquarters AAF, Office of Flying Safety, 1943; "Formation Flying"): a wingman
//    "far enough to the side to ensure 50 feet clearance between the wingtip of the lead airplane and the wing
//    airplane" and "far enough to the rear to ensure 50 feet clearance between the tail of the lead airplane and the
//    nose of the wing airplane"; "maintain this horizontal clearance whenever vertical clearance is less than 50 feet";
//  - the 303rd Bomb Group's formation SOP of 15 October 1944: each flight stepped "approximately 75 feet" up or down
//    from the next; the box's elements 150 feet a stack.
// So two in their places are never nearer than 50 feet (15.2 m) skin to skin, and a bomber moving in the box (a joiner
// coming up her own lane, one moved up from the rear, a cripple dropping back level through her own flight's height)
// passes the others with her flight's own 75 ft step between them. LeastGapM is 25 feet, half the manual's clearance:
// room for a cripple's sag and a joiner's last metres, never a wing or a fin through another.

#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirShow.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

namespace
{
	constexpr double Pi = 3.14159265358979323846;
	constexpr double Feet = 0.3048;
	constexpr double LeastGapM = 25.0 * Feet;
	constexpr double LeastGapCrashM = 20.0 * Feet; // (a falling one's, with the row "flyCrashes")
	constexpr double Cell = 0.4;   // the distance field's cell, metres
	constexpr double Pad = 14.0;   // how far round an airframe its field reaches, metres
	constexpr double Coarse = 0.9; // the cell a skin's points are thinned to when one airframe is looked at in another's field

	using Vec = AirShow::Vec;

	bool ReadText(const std::string& File, std::string& Out)
	{
		std::ifstream In(File, std::ios::binary);
		if (!In) return false;
		std::stringstream S;
		S << In.rdbuf();
		Out = S.str();
		return true;
	}

	/** One model's airframe: its skin's points about the scene's middle (x forward, y right, z up, metres), and a field of
	 * the distance from each cell to the nearest of them. */
	struct Airframe
	{
		bool bMade = false;
		std::vector<Vec> Skin;   // thinned to Coarse
		double Reach = 0.0;      // the farthest point of it from its middle
		Vec Lo;                  // the field's corner
		int Nx = 0, Ny = 0, Nz = 0;
		std::vector<float> Dist; // metres

		double At(const Vec& P) const
		{
			const double Fx = (P.X - Lo.X) / Cell, Fy = (P.Y - Lo.Y) / Cell, Fz = (P.Z - Lo.Z) / Cell;
			if (Fx < 0.0 || Fy < 0.0 || Fz < 0.0 || Fx > Nx - 1 || Fy > Ny - 1 || Fz > Nz - 1) return Pad;
			const int I = static_cast<int>(Fx + 0.5), J = static_cast<int>(Fy + 0.5), K = static_cast<int>(Fz + 0.5);
			return Dist[(static_cast<size_t>(K) * Ny + J) * Nx + I];
		}
	};

	/** The squared distance transform of one line (Felzenszwalb and Huttenlocher, "Distance Transforms of Sampled
	 * Functions", 2012). */
	void Line(const std::vector<double>& F, std::vector<double>& Out)
	{
		const int N = static_cast<int>(F.size());
		std::vector<int> V(N);
		std::vector<double> Z(N + 1);
		int Kk = 0;
		V[0] = 0;
		Z[0] = -1e30;
		Z[1] = 1e30;
		for (int Q = 1; Q < N; ++Q)
		{
			double S = ((F[Q] + Q * Q) - (F[V[Kk]] + V[Kk] * V[Kk])) / (2.0 * Q - 2.0 * V[Kk]);
			while (S <= Z[Kk])
			{
				--Kk;
				S = ((F[Q] + Q * Q) - (F[V[Kk]] + V[Kk] * V[Kk])) / (2.0 * Q - 2.0 * V[Kk]);
			}
			++Kk;
			V[Kk] = Q;
			Z[Kk] = S;
			Z[Kk + 1] = 1e30;
		}
		Kk = 0;
		Out.assign(N, 0.0);
		for (int Q = 0; Q < N; ++Q)
		{
			while (Z[Kk + 1] < Q) ++Kk;
			Out[Q] = (Q - V[Kk]) * (Q - V[Kk]) + F[V[Kk]];
		}
	}

	/** A model file's airframe, from its far mesh (the near mesh's points' box for its middle, as AAirBattle::ShapeFor
	 * centres it). The airscrews' blur discs, the bombs and the bay's doors are left out; the blades are in. */
	bool MakeAirframe(const std::string& File, Airframe& A)
	{
		std::string Text;
		if (!ReadText(File, Text)) return false;
		AirFeed::Json M;
		std::string Why;
		if (!AirFeed::Parse(Text, M, Why)) return false;
		const AirFeed::Json& Near = M["near"];
		const AirFeed::Json& Far = M["far"].IsObject() ? M["far"] : Near;
		auto Box = [](const AirFeed::Json& Mesh, Vec& BLo, Vec& BHi)
		{
			const AirFeed::Json& Pts = Mesh["points"];
			BLo = Vec(1e9, 1e9, 1e9);
			BHi = Vec(-1e9, -1e9, -1e9);
			for (size_t I = 0; I + 2 < Pts.Count(); I += 3)
			{
				const Vec P(Pts.At(I).Num(), Pts.At(I + 1).Num(), Pts.At(I + 2).Num());
				BLo = Vec(std::min(BLo.X, P.X), std::min(BLo.Y, P.Y), std::min(BLo.Z, P.Z));
				BHi = Vec(std::max(BHi.X, P.X), std::max(BHi.Y, P.Y), std::max(BHi.Z, P.Z));
			}
		};
		Vec NLo, NHi;
		Box(Near.IsObject() ? Near : Far, NLo, NHi);
		const Vec Mid = (NLo + NHi) * 0.5;
		const AirFeed::Json& Pts = Far["points"];
		const AirFeed::Json& Tris = Far["triangles"];
		const AirFeed::Json& PartOf = Far["part"];
		const AirFeed::Json& Parts = M["parts"];
		std::vector<bool> Left(Parts.Count(), false);
		for (size_t K = 0; K < Parts.Count(); ++K)
		{
			const std::string Name = Parts.At(K)["name"].Str("");
			Left[K] = Name.find(".blur") != std::string::npos || Name == "bombs" || Name.rfind("bay.", 0) == 0;
		}
		std::vector<Vec> Dense;
		auto Point = [&](size_t I) { return Vec(Pts.At(3 * I).Num(), Pts.At(3 * I + 1).Num(), Pts.At(3 * I + 2).Num()) - Mid; };
		for (size_t T = 0; T + 2 < Tris.Count(); T += 3)
		{
			const size_t Ia = static_cast<size_t>(Tris.At(T).Num()), Ib = static_cast<size_t>(Tris.At(T + 1).Num()), Ic = static_cast<size_t>(Tris.At(T + 2).Num());
			const size_t Part = static_cast<size_t>(PartOf.At(Ia).Num(-1.0));
			if (Part < Left.size() && Left[Part]) continue;
			const Vec Pa = Point(Ia), Pb = Point(Ib), Pc = Point(Ic);
			const double Lab = std::sqrt((Pb - Pa).Dot(Pb - Pa)), Lac = std::sqrt((Pc - Pa).Dot(Pc - Pa));
			const int Steps = std::max(1, static_cast<int>(std::ceil(std::max(Lab, Lac) / (Cell * 0.5))));
			for (int U = 0; U <= Steps; ++U)
				for (int W = 0; U + W <= Steps; ++W)
				{
					const double Su = static_cast<double>(U) / Steps, Sw = static_cast<double>(W) / Steps;
					Dense.push_back(Pa + (Pb - Pa) * Su + (Pc - Pa) * Sw);
				}
		}
		if (Dense.empty()) return false;
		Vec Lo(1e9, 1e9, 1e9), Hi(-1e9, -1e9, -1e9);
		for (const Vec& P : Dense)
		{
			Lo = Vec(std::min(Lo.X, P.X), std::min(Lo.Y, P.Y), std::min(Lo.Z, P.Z));
			Hi = Vec(std::max(Hi.X, P.X), std::max(Hi.Y, P.Y), std::max(Hi.Z, P.Z));
			A.Reach = std::max(A.Reach, std::sqrt(P.Dot(P)));
		}
		A.Lo = Lo - Vec(Pad, Pad, Pad);
		A.Nx = static_cast<int>(std::ceil((Hi.X - Lo.X + 2.0 * Pad) / Cell)) + 1;
		A.Ny = static_cast<int>(std::ceil((Hi.Y - Lo.Y + 2.0 * Pad) / Cell)) + 1;
		A.Nz = static_cast<int>(std::ceil((Hi.Z - Lo.Z + 2.0 * Pad) / Cell)) + 1;
		const size_t N = static_cast<size_t>(A.Nx) * A.Ny * A.Nz;
		std::vector<double> Sq(N, 1e20);
		std::set<std::tuple<int, int, int>> Thin;
		for (const Vec& P : Dense)
		{
			const int I = static_cast<int>(std::lround((P.X - A.Lo.X) / Cell)), J = static_cast<int>(std::lround((P.Y - A.Lo.Y) / Cell)), K = static_cast<int>(std::lround((P.Z - A.Lo.Z) / Cell));
			Sq[(static_cast<size_t>(K) * A.Ny + J) * A.Nx + I] = 0.0;
			if (Thin.insert({ static_cast<int>(std::floor(P.X / Coarse)), static_cast<int>(std::floor(P.Y / Coarse)), static_cast<int>(std::floor(P.Z / Coarse)) }).second) A.Skin.push_back(P);
		}
		// (the squared distance in cells, one axis after another)
		std::vector<double> F, G;
		for (int K = 0; K < A.Nz; ++K)
			for (int J = 0; J < A.Ny; ++J)
			{
				F.assign(A.Nx, 0.0);
				for (int I = 0; I < A.Nx; ++I) F[I] = Sq[(static_cast<size_t>(K) * A.Ny + J) * A.Nx + I];
				Line(F, G);
				for (int I = 0; I < A.Nx; ++I) Sq[(static_cast<size_t>(K) * A.Ny + J) * A.Nx + I] = G[I];
			}
		for (int K = 0; K < A.Nz; ++K)
			for (int I = 0; I < A.Nx; ++I)
			{
				F.assign(A.Ny, 0.0);
				for (int J = 0; J < A.Ny; ++J) F[J] = Sq[(static_cast<size_t>(K) * A.Ny + J) * A.Nx + I];
				Line(F, G);
				for (int J = 0; J < A.Ny; ++J) Sq[(static_cast<size_t>(K) * A.Ny + J) * A.Nx + I] = G[J];
			}
		for (int J = 0; J < A.Ny; ++J)
			for (int I = 0; I < A.Nx; ++I)
			{
				F.assign(A.Nz, 0.0);
				for (int K = 0; K < A.Nz; ++K) F[K] = Sq[(static_cast<size_t>(K) * A.Ny + J) * A.Nx + I];
				Line(F, G);
				for (int K = 0; K < A.Nz; ++K) Sq[(static_cast<size_t>(K) * A.Ny + J) * A.Nx + I] = G[K];
			}
		A.Dist.resize(N);
		for (size_t I = 0; I < N; ++I) A.Dist[I] = static_cast<float>(std::min(Pad, std::sqrt(Sq[I]) * Cell));
		A.bMade = true;
		return true;
	}

	/** Her frame: forward, right and up in the board's axes (x east, y north, z up), from her heading (clockwise from
	 * north), pitch (nose up) and bank (right wing down), degrees. */
	struct Frame
	{
		Vec F, R, U, At;
		Vec ToWorld(const Vec& P) const { return At + F * P.X + R * P.Y + U * P.Z; }
		Vec ToOwn(const Vec& W) const { const Vec D = W - At; return Vec(D.Dot(F), D.Dot(R), D.Dot(U)); }
	};
	Frame FrameOf(const AirShow::PlaneOut& P)
	{
		const double H = P.Heading * Pi / 180.0, Pt = P.Pitch * Pi / 180.0, B = P.Bank * Pi / 180.0;
		Frame Fr;
		Fr.F = Vec(std::sin(H) * std::cos(Pt), std::cos(H) * std::cos(Pt), std::sin(Pt));
		const Vec R0(std::cos(H), -std::sin(H), 0.0);
		const Vec U0 = R0.Cross(Fr.F);
		Fr.R = R0 * std::cos(B) - U0 * std::sin(B);
		Fr.U = U0 * std::cos(B) + R0 * std::sin(B);
		Fr.At = P.At;
		return Fr;
	}

	/** The gap between two airframes, skin to skin (metres; Pad or more is "far"), each's thinned skin in the other's
	 * field. */
	double GapOf(const Airframe& A, const Frame& Fa, const Airframe& B, const Frame& Fb)
	{
		double Least = Pad;
		for (const Vec& P : B.Skin) Least = std::min(Least, A.At(Fa.ToOwn(Fb.ToWorld(P))));
		for (const Vec& P : A.Skin) Least = std::min(Least, B.At(Fb.ToOwn(Fa.ToWorld(P))));
		// (the thinned skin lies up to half a coarse cell's diagonal from the skin it stands for)
		return std::max(-1.0, Least - 0.5 * Coarse * std::sqrt(3.0) * 0.5);
	}

	/** What the show says each aircraft is about (Show::Describe's line), by key. */
	std::map<int, std::string> Doings(const AirShow::Show& S)
	{
		std::map<int, std::string> Out;
		std::istringstream Lines(S.Describe());
		for (std::string L; std::getline(Lines, L);)
			if (!L.empty() && L[0] != '#') Out[std::atoi(L.c_str())] = L;
		return Out;
	}

	struct Meeting
	{
		int A = 0, B = 0;
		double From = 0.0, To = 0.0, Least = 1e9, At = 0.0;
		bool bFalling = false;
		std::string What;
	};

	size_t Count(const std::string& Text, const std::string& Words)
	{
		size_t N = 0;
		for (size_t At = Text.find(Words); At != std::string::npos; At = Text.find(Words, At + Words.size())) ++N;
		return N;
	}

	/** Where Words first stands in Text after From (npos if not). */
	size_t After(const std::string& Text, const std::string& Words, size_t From)
	{
		return From == std::string::npos ? std::string::npos : Text.find(Words, From);
	}

	/**
	 * The row's Unreal side, from its source (it cannot be built here). As air_bomb_run_test --source does, these count
	 * lines of text: they show the lines are there, not that the code behaves, and a harmless reformat breaks them (then
	 * mend the text here). The runs above set the row on the Show directly, so without these a battle that never read the
	 * card, or a row that did not ship on, would pass every check.
	 */
	int SourceChecks(const std::string& Source)
	{
		std::string Rules, Battle, Ship, ShowH;
		const bool bRead = ReadText(Source + "/Battle/LandLive.cpp", Rules) && ReadText(Source + "/Battle/AirBattle.cpp", Battle)
			&& ReadText(Source + "/Release2Ship.cpp", Ship) && ReadText(Source + "/Battle/AirShow.h", ShowH);
		std::printf("\"Bombers never drawn through one another\" (flyBoxApart) on the Unreal side, from its source (%s)\n", Source.c_str());
		int Failed = 0;
		auto Judge = [&Failed](bool bOk, const char* What) { std::printf("%s: %s\n", bOk ? "pass" : "FAIL", What); if (!bOk) ++Failed; };
		Judge(bRead, "LandLive.cpp, AirBattle.cpp, Release2Ship.cpp and AirShow.h read");
		if (!bRead) return 1;
		Judge(Count(Rules, "{ TEXT(\"flyBoxApart\"), TEXT(\"Bombers never drawn through one another\"), ") == 1
				&& Count(Rules, "TEXT(\"TheaterAirNoBoxApart\"), false, TEXT(\"TheaterAirBoxApart\") },") == 1
				&& Count(Rules, "if (RuleKey.StartsWith(TEXT(\"fly\"), ESearchCase::CaseSensitive)") == 1,
			"the row on the Battle rules card once, off unless switched or asked (-TheaterAirBoxApart, -TheaterAirNoBoxApart), never sent to the land rules (its \"fly\" key)");
		Judge(Count(Ship, "{ TEXT(\"flyBoxApart\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flyBoxApart\"), true, ") == 1,
			"the row ships ON (Release2Ship.cpp)");
		Judge(Count(Battle, "RuleNow(TEXT(\"flyBoxApart\"))") == 1 && Count(Battle, "	Show.SetBoxApart(BoxApartOn());") == 1
				&& Count(Battle, "SetBoxApart(") == 1,
			"the air battle reads the row once, in BoxApartRead, and sets it on the Show there only");
		const size_t Replay = Battle.find("bool AAirBattle::BeginReplay("), Live = Battle.find("bool AAirBattle::BeginLiveCall(");
		const size_t FedR = After(Battle, "AirFeed::Apply(S.Board, S.Show);", Replay), ReadR = After(Battle, "	BoxApartRead(S.Show);", Replay);
		const size_t FedL = After(Battle, "AirFeed::Apply(S.Board, S.Show);", Live), ReadL = After(Battle, "	BoxApartRead(S.Show);", Live);
		Judge(Count(Battle, "	BoxApartRead(S.Show);") == 2 && Replay != std::string::npos && Live != std::string::npos && Replay < Live
				&& FedR < ReadR && ReadR < Live && FedL < ReadL,
			"read as each battle opens, a recording's (BeginReplay) and a live one's (BeginLiveCall), after the board is fed to the Show");
		Judge(Count(Battle, "	if (Show.BoxApart())\n") == 1, "said in the log only with the row on (off, the log is as it was, line for line)");
		Judge(Count(ShowH, "bool bBoxApart = false;") == 1, "off in the flight core until the row sets it (every other test and probe as it was)");
		std::printf("%s\n", Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
		return Failed ? 1 : 0;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc == 3 && std::string(Argv[1]) == "--source") return SourceChecks(Argv[2]);
	if (Argc < 2)
	{
		std::fprintf(stderr, "usage: air_box_apart_test <recording.json> [fps|mac] [show seed] [x speed]\n       air_box_apart_test --source <Source/TheaterCommand>\n");
		return 2;
	}
	const std::string Path = Argv[1];
	const std::string FpsKind = Argc > 2 ? Argv[2] : "mac";
	const uint64_t SeedGiven = Argc > 3 ? std::strtoull(Argv[3], nullptr, 10) : 0;
	const double Speed = Argc > 4 ? std::atof(Argv[4]) : 1.0;
	const bool bRows = !(std::getenv("AIR_APART_ROWS") && std::string(std::getenv("AIR_APART_ROWS")) == "0");
	const bool bTell = std::getenv("AIR_APART_TELL") != nullptr;
	std::string Text;
	if (!ReadText(Path, Text)) { std::fprintf(stderr, "cannot read %s\n", Path.c_str()); return 2; }
	AirFeed::Recording Rec;
	std::string Error;
	if (!AirFeed::ReadRecording(Text, Rec, Error)) { std::fprintf(stderr, "%s: %s\n", Path.c_str(), Error.c_str()); return 2; }
	const size_t DataAt = Path.rfind("/Data/AirBattles/");
	const std::string Models = std::getenv("AIR_APART_MODELS") ? std::string(std::getenv("AIR_APART_MODELS")) + "/"
		: DataAt == std::string::npos ? std::string("Content/Models/") : Path.substr(0, DataAt) + "/Models/";

	// The game's own setting up, as BeginReplay does it, every row as the Play build ships it.
	AirShow::SetFineB17(bRows);
	AirShow::Show Show(SeedGiven ? SeedGiven : Rec.Seed ? Rec.Seed : 238);
	// (AIR_APART_LEVEL=high or mixed: drawn at its real height, the row flyHighRaid, all of it or its high squadrons over the rest)
	if (const char* E = std::getenv("AIR_APART_LEVEL"))
	{
		AirFeed::RaiseTo(Rec.Board, true, std::string(E) == "mixed" ? AirHeights::Level::Mixed : AirHeights::Level::High);
		AirFeed::RaiseViews(Rec.Board, Rec.Views);
	}
	AirFeed::Apply(Rec.Board, Show);
	Show.SetSmooth(true);
	Show.SetBoxKeep(true);
	if (bRows)
	{
		Show.SetTightBox(true);
		Show.SetBoxClose(true);
		Show.SetStragFall(true);
		Show.SetEscortOver(true);
		Show.SetBombRun(true);
		Show.SetHitRun(true);
		Show.SetGoHome(true);
		Show.SetFallLooks(true);
		Show.SetFlakHits(true);
		Show.SetNoStall(true);
	}
	// (the row that mends it, "Bombers never drawn through one another", flyBoxApart, Show::SetBoxApart: on with the
	// rows as the game ships them; AIR_APART_ROW=0 flies the rest as shipped with it off, as Brian's Play build had it)
	const bool bBoxApart = bRows && !(std::getenv("AIR_APART_ROW") && std::string(std::getenv("AIR_APART_ROW")) == "0");
	Show.SetBoxApart(bBoxApart);
	// (AIR_APART_CRASH=1: with the row "flyCrashes", Show::SetCrashes, on a battle recorded with the rules' 'crash': a bomber
	// that is struck and the one that strikes her are left out, once they have met; everybody else is held to it, those who get
	// out of the way too, and the falling ones to 20 ft, for the row moves a falling bomber aside less than flyBoxApart alone does)
	const bool bCrashes = std::getenv("AIR_APART_CRASH") && std::string(std::getenv("AIR_APART_CRASH")) == "1";
	if (bCrashes) Show.SetCrashes(true);
	// (AIR_APART_MOST, AIR_APART_STRAG_MOST, AIR_APART_STRAG_M: the row's pushes and margin, to try others by)
	if (const char* E = std::getenv("AIR_APART_MOST")) Show.ApartMost = std::atof(E);
	if (const char* E = std::getenv("AIR_APART_STRAG_MOST")) Show.StragAsideMost = std::atof(E);
	if (const char* E = std::getenv("AIR_APART_STRAG_M")) Show.StragApartM = std::atof(E);
	if (const char* E = std::getenv("AIR_APART_ASIDE_M")) Show.AsideApartM = std::atof(E);
	if (const char* E = std::getenv("AIR_APART_ASIDE_MOST")) Show.AsideMost = std::atof(E);
	if (const char* E = std::getenv("AIR_APART_ASIDE_LOOK")) Show.AsideLookS = std::atof(E);
	const std::shared_ptr<const AirGround::BoardLand> Land =
		Rec.Board.StageKey.empty() ? std::make_shared<const AirGround::BoardLand>(Rec.Board.Land) : std::shared_ptr<const AirGround::BoardLand>();
	if (Land && !Land->IsEmpty()) Show.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
	Show.Eye = Vec(Rec.Board.TargetX, Rec.Board.TargetY - 6000.0, 5000.0);
	AirDesk::Desk Desk;
	Desk.Begin(Rec.Board, Rec.Views.front().Head.Me);
	const int Mine = Desk.MySideIndex();
	AirDesk::Clock Clock;
	Clock.Speed = Speed;
	Clock.SetRealPace(bRows);
	AirDesk::PaceEase Ease;
	AirDesk::BombEye Eye;
	const double Scale = std::max(0.1, Rec.Board.Scale);
	std::mt19937_64 Dice(SeedGiven ? SeedGiven : 1211);
	auto NextReal = [&]()
	{
		if (FpsKind == "mac")
		{
			// (Brian's Mac in a busy box, 11 December: about 38 to 45 frames a second, lows of 27 to 30, a hitch now and then)
			std::uniform_real_distribution<double> U(0.0, 1.0);
			if (U(Dice) < 1.0 / 75.0) return 0.080 + 0.040 * U(Dice);
			const double Q = U(Dice);
			return Q < 0.2 ? 1.0 / 48.0 : Q < 0.75 ? 1.0 / 40.0 : Q < 0.95 ? 1.0 / 33.0 : 1.0 / 28.0;
		}
		const double N = std::atof(FpsKind.c_str());
		return 1.0 / (N > 0.0 ? N : 40.0);
	};

	std::map<std::string, Airframe> Frames;
	std::map<std::string, std::string> Named = { { "B-17", "B17" }, { "B5N", "Kate" }, { "G4M", "Betty" }, { "G3M", "Nell" }, { "SM.79", "SM79" }, { "Pe-2", "Pe2" }, { "LeO 451", "LeO451" }, { "D3A", "Val" }, { "SBD", "Dauntless" }, { "TBD", "Devastator" }, { "TBF", "Avenger" } };
	auto FrameFor = [&](const std::string& Model) -> const Airframe&
	{
		auto It = Frames.find(Model);
		if (It != Frames.end()) return It->second;
		Airframe& A = Frames[Model];
		const auto Nm = Named.find(Model);
		const std::string Kind = Nm == Named.end() ? Model : Nm->second;
		const std::string File = Models + AirShow::FileOf(Kind, AirShow::FineB17()) + ".json";
		if (!MakeAirframe(File, A)) std::fprintf(stderr, "(no airframe for %s from %s: left out)\n", Model.c_str(), File.c_str());
		else std::printf("(%s's airframe from %s: %zu skin points, %.1f m from her middle at most)\n", Model.c_str(), File.c_str(), A.Skin.size(), A.Reach);
		return A;
	};

	std::FILE* Csv = std::getenv("AIR_APART_CSV") ? std::fopen(std::getenv("AIR_APART_CSV"), "w") : nullptr;
	if (Csv) std::fprintf(Csv, "air,a,b,gap,falling,eye,ax,ay,az,ah,ap,ab,bx,by,bz,bh,bp,bb,what_a,what_b\n");

	// (AIR_APART_SNAP=<file> with AIR_APART_SNAP_AT=t,t,...: every bomber's skin points in the board's axes at the first
	// frame at or after each air time given, for the pictures: air,key,group,model,falling,x,y,z)
	std::FILE* SnapFile = std::getenv("AIR_APART_SNAP") ? std::fopen(std::getenv("AIR_APART_SNAP"), "w") : nullptr;
	std::vector<double> SnapAt;
	size_t SnapNext = 0;
	if (SnapFile)
	{
		std::fprintf(SnapFile, "air,key,group,model,falling,x,y,z\n");
		std::istringstream Times(std::getenv("AIR_APART_SNAP_AT") ? std::getenv("AIR_APART_SNAP_AT") : "");
		for (std::string Word; std::getline(Times, Word, ',');)
			if (!Word.empty()) SnapAt.push_back(std::atof(Word.c_str()));
		std::sort(SnapAt.begin(), SnapAt.end());
	}

	size_t Taken = 0;
	auto TakeNext = [&]()
	{
		const AirFeed::Frame& F = Rec.Views[Taken++];
		Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
		Desk.Take(F);
	};
	double T = Rec.Views.front().Head.T;
	const double EndT = Rec.Views.back().Head.T;
	while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) TakeNext();
	Show.Advance(T);
	Show.Effects.clear();

	long FramesRun = 0, PairFrames = 0, Under = 0, UnderFalling = 0, Overlap = 0;
	double EyeFrom = -1.0, EyeTo = -1.0; // (the bomb run's eye on the first box's run, air s, and the bomber it rode)
	double CoreMs = 0.0;                 // (the flight core's own time, Show::Advance, all frames)
	int EyeOn = -1;
	double Least = 1e9, LeastAt = 0.0, LeastFalling = 1e9;
	int LeastA = 0, LeastB = 0;
	std::map<std::string, double> LeastBy; // (by what the two were about: in place, joining, straggling, the run, the rally)
	std::map<std::pair<int, int>, Meeting> Open, OpenFalling, OpenWrecks;
	std::vector<Meeting> Met, MetFalling, MetWrecks;
	long UnderWrecks = 0;
	double LastAir = -1.0;
	while (T < EndT - 1e-9)
	{
		const double Real = NextReal();
		Clock.bStrike = Show.StrikeOn();
		std::string Tag;
		const double Asked = Clock.Step(std::min(0.1, Real), Desk.Head(), Scale, Tag);
		const double Run = bRows ? Ease.Step(Asked, std::min(0.1, Real)) : Asked;
		if (Run <= 0.0 && Desk.Head().bOver) break;
		T = std::min(EndT, T + Run);
		while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) TakeNext();
		const auto Core0 = std::chrono::steady_clock::now();
		Show.Advance(T);
		CoreMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Core0).count();
		Desk.Reach(Show.Shown());
		if (bRows)
		{
			Eye.Watch(Show, Mine);
			if (Eye.Now().What != AirDesk::BombEye::Part::None) Show.Eye = Eye.Now().Eye;
			if (Eye.Now().What == AirDesk::BombEye::Part::Run)
			{
				if (EyeFrom < 0.0) { EyeFrom = Show.AirNow(); EyeOn = Eye.Now().Plane; }
				EyeTo = Show.AirNow();
			}
		}
		Show.Effects.clear();
		++FramesRun;
		const double Air = Show.AirNow();
		if (Air <= LastAir) continue;
		LastAir = Air;
		const AirShow::Checks& Ck = Show.Checked();
		// (AIR_APART_TRACE=a,b,from,to: the two bombers a and b each half air second from air time from to to, where each is
		// and what she is about, to see how a meeting came)
		if (const char* Tr = std::getenv("AIR_APART_TRACE"))
		{
			int Ta = 0, Tb = 0;
			double T0 = 0.0, T1 = 0.0;
			static double NextTrace = -1.0;
			if (std::sscanf(Tr, "%d,%d,%lf,%lf", &Ta, &Tb, &T0, &T1) == 4 && Air >= T0 && Air <= T1 && Air >= NextTrace)
			{
				NextTrace = Air + (std::getenv("AIR_APART_TRACE_STEP") ? std::atof(std::getenv("AIR_APART_TRACE_STEP")) : 0.5);
				const std::map<int, std::string> Now = Doings(Show);
				for (const AirShow::PlaneOut& P : Show.Planes())
					if (P.Key == Ta || P.Key == Tb)
						std::printf("trace %.2f %d at %.1f %.1f %.1f hdg %.0f pitch %.0f bank %.0f: %s\n", Air, P.Key, P.At.X, P.At.Y, P.At.Z, P.Heading, P.Pitch, P.Bank, Now.count(P.Key) ? Now.at(P.Key).substr(0, 60).c_str() : "");
			}
		}
		if (SnapFile && SnapNext < SnapAt.size() && Air >= SnapAt[SnapNext])
		{
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				if (P.bFighter || !P.bShown || P.bOnGround) continue;
				const Airframe& Skinned = FrameFor(P.Model);
				if (!Skinned.bMade) continue;
				const Frame Placed = FrameOf(P);
				for (const Vec& Point : Skinned.Skin)
				{
					const Vec World = Placed.ToWorld(Point);
					std::fprintf(SnapFile, "%.2f,%d,%d,%s,%d,%.2f,%.2f,%.2f\n", Air, P.Key, P.Group, P.Model.c_str(), P.bFalling ? 1 : 0, World.X, World.Y, World.Z);
				}
			}
			while (SnapNext < SnapAt.size() && Air >= SnapAt[SnapNext]) ++SnapNext;
		}
		std::vector<const AirShow::PlaneOut*> Bombers;
		for (const AirShow::PlaneOut& P : Show.Planes())
			if (!P.bFighter && P.bShown && !P.bOnGround) Bombers.push_back(&P);
		std::map<int, std::string> Doing;
		bool bDoings = false;
		for (size_t I = 0; I < Bombers.size(); ++I)
			for (size_t J = I + 1; J < Bombers.size(); ++J)
			{
				const AirShow::PlaneOut& A = *Bombers[I];
				const AirShow::PlaneOut& B = *Bombers[J];
				const Airframe& Fa = FrameFor(A.Model);
				const Airframe& Fb = FrameFor(B.Model);
				if (!Fa.bMade || !Fb.bMade) continue;
				const Vec D = A.At - B.At;
				if (std::sqrt(D.Dot(D)) > Fa.Reach + Fb.Reach + Pad) continue;
				const Frame Wa = FrameOf(A), Wb = FrameOf(B);
				const double Gap = GapOf(Fa, Wa, Fb, Wb);
				++PairFrames;
				const bool bFalling = A.bFalling || B.bFalling;
				if (!bDoings) { Doing = Doings(Show); bDoings = true; }
				if (bFalling)
				{
					LeastFalling = std::min(LeastFalling, Gap);
					if (Gap >= LeastGapM) continue;
					const bool bWrecks = A.bFalling && B.bFalling;
					++(bWrecks ? UnderWrecks : UnderFalling);
					Meeting& M = (bWrecks ? OpenWrecks : OpenFalling)[{ std::min(A.Key, B.Key), std::max(A.Key, B.Key) }];
					if (M.A == 0 || Air - M.To > 2.0)
					{
						if (M.A != 0) (bWrecks ? MetWrecks : MetFalling).push_back(M);
						M = Meeting();
						M.A = std::min(A.Key, B.Key);
						M.B = std::max(A.Key, B.Key);
						M.From = Air;
						M.bFalling = true;
					}
					M.To = Air;
					if (Gap < M.Least)
					{
						M.Least = Gap;
						M.At = Air;
						// (the one flying as the falling one sees her: ahead, right, up; and each's speed and pitch)
						const AirShow::PlaneOut& Fp = A.bFalling ? A : B;
						const AirShow::PlaneOut& Op = A.bFalling ? B : A;
						const Vec Rel = FrameOf(Fp).ToOwn(Op.At);
						char Geo[200];
						std::snprintf(Geo, sizeof Geo, "\n    the other %+.0f m ahead, %+.0f m right, %+.0f m up of the falling one; falling %.0f m/s pitch %.0f bank %.0f, the other %.0f m/s, her doors %.2f", Rel.X, Rel.Y, Rel.Z,
							Fp.Speed, Fp.Pitch, Fp.Bank, Op.Speed, Op.Bay);
						// (and whether the bomb run's eye was on, as the Mac's picture of 11 December had it, and on whom)
						char OnRun[120] = "";
						if (Eye.Now().What != AirDesk::BombEye::Part::None)
							std::snprintf(OnRun, sizeof OnRun, "\n    the bomb run's eye on: %s, riding bomber %d%s", Eye.Now().What == AirDesk::BombEye::Part::Run ? "her run" : "the fall", Eye.Now().Plane,
								Eye.Now().Plane == Op.Key ? " (the one flying)" : Eye.Now().Plane == Fp.Key ? " (the one falling)" : "");
						M.What = "\n    " + Doing[A.Key].substr(0, 90) + "\n    " + Doing[B.Key].substr(0, 90) + Geo + OnRun;
					}
					continue;
				}
				auto Kind = [&](const AirShow::PlaneOut& P)
				{
					const std::string& L = Doing[P.Key];
					if (L.find(" straggle/") != std::string::npos) return std::string("straggling");
					if (Ck.NotInBox.count(P.Key)) return std::string("joining");
					if (P.Bay > 0.0) return std::string("on the run");
					return std::string("in place");
				};
				const std::string Ka = Kind(A), Kb = Kind(B);
				const std::string Pair = Ka < Kb ? Ka + " / " + Kb : Kb + " / " + Ka;
				if (!LeastBy.count(Pair)) LeastBy[Pair] = 1e9;
				LeastBy[Pair] = std::min(LeastBy[Pair], Gap);
				if (Gap < Least) { Least = Gap; LeastAt = Air; LeastA = A.Key; LeastB = B.Key; }
				if (Gap >= LeastGapM) continue;
				++Under;
				Overlap += Gap <= 0.0 ? 1 : 0;
				Meeting& M = Open[{ std::min(A.Key, B.Key), std::max(A.Key, B.Key) }];
				if (M.A == 0 || Air - M.To > 2.0)
				{
					if (M.A != 0) Met.push_back(M);
					M = Meeting();
					M.A = std::min(A.Key, B.Key);
					M.B = std::max(A.Key, B.Key);
					M.From = Air;
				}
				M.To = Air;
				if (Gap < M.Least)
				{
					M.Least = Gap;
					M.At = Air;
					M.What = "\n    " + Doing[A.Key].substr(0, 90) + " (" + Ka + ", bay " + std::to_string(A.Bay).substr(0, 4) + ")\n    " + Doing[B.Key].substr(0, 90) + " (" + Kb + ", bay " +
						std::to_string(B.Bay).substr(0, 4) + ")";
				}
				if (Csv)
					std::fprintf(Csv, "%.2f,%d,%d,%.2f,0,%d,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%s,%s\n", Air, A.Key, B.Key, Gap, Eye.Now().What != AirDesk::BombEye::Part::None ? 1 : 0,
						A.At.X, A.At.Y, A.At.Z, A.Heading, A.Pitch, A.Bank, B.At.X, B.At.Y, B.At.Z, B.Heading, B.Pitch, B.Bank, Ka.c_str(), Kb.c_str());
			}
	}
	for (const auto& [Key, M] : Open) if (M.A != 0) Met.push_back(M);
	for (const auto& [Key, M] : OpenFalling) if (M.A != 0) MetFalling.push_back(M);
	for (const auto& [Key, M] : OpenWrecks) if (M.A != 0) MetWrecks.push_back(M);
	if (bCrashes)
	{
		std::set<std::pair<int, int>> Struck;
		for (const auto& By : Show.Checked().MetBy) Struck.insert({ std::min(By.first, By.second), std::max(By.first, By.second) });
		for (std::vector<Meeting>* Of : { &MetFalling, &MetWrecks })
			Of->erase(std::remove_if(Of->begin(), Of->end(), [&Struck](const Meeting& M) { return M.Least >= LeastGapCrashM || Struck.count({ M.A, M.B }) > 0; }), Of->end());
		std::printf("  the row flyCrashes on: %zu struck by another going down, those pairs left out below (%d with nothing to be seen); %d broke away\n", Struck.size(), Show.Checked().StruckUnmet, Show.Checked().Dodges);
	}
	std::sort(MetWrecks.begin(), MetWrecks.end(), [](const Meeting& X, const Meeting& Y) { return X.From < Y.From; });
	std::sort(MetFalling.begin(), MetFalling.end(), [](const Meeting& X, const Meeting& Y) { return X.From < Y.From; });
	std::sort(Met.begin(), Met.end(), [](const Meeting& X, const Meeting& Y) { return X.From < Y.From; });
	if (Csv) std::fclose(Csv);
	if (SnapFile) std::fclose(SnapFile);
	std::printf("%s, %s frames x%.1f%s, rows %s, flyBoxApart %s: %ld frames to battle %.1f s (air %.0f s)\n", Rec.Key.c_str(), FpsKind.c_str(), Speed,
		SeedGiven ? (", show seed " + std::to_string(SeedGiven)).c_str() : "", bRows ? "as the game ships them" : "off", bBoxApart ? "on" : "off", FramesRun, T, Show.AirNow());
	if (EyeFrom >= 0.0) std::printf("  the bomb run's eye on the run from air %.0f to %.0f s, riding bomber %d\n", EyeFrom, EyeTo, EyeOn);
	std::printf("  bombers' airframes within %.0f m of each other looked at %ld times; the least gap between two flying %.1f m (keys %d and %d, air %.0f s); falling, %.1f m\n",
		Pad, PairFrames, Least >= 1e8 ? Pad : Least, LeastA, LeastB, LeastAt, LeastFalling >= 1e8 ? Pad : LeastFalling);
	for (const auto& [Pair, L] : LeastBy) std::printf("    %-28s the least gap %5.1f m (%3.0f ft)\n", Pair.c_str(), std::min(L, Pad), std::min(L, Pad) / Feet);
	std::map<std::string, int> ByWay;
	for (const Meeting& M : MetFalling)
	{
		const size_t At = M.What.find(" fall/");
		ByWay[At == std::string::npos ? std::string("?") : M.What.substr(At + 6, M.What.find(' ', At + 6) - At - 6)]++;
	}
	std::string Ways;
	for (const auto& [Way, N] : ByWay) Ways += " " + Way + " " + std::to_string(N);
	std::printf("  meetings under %.0f ft skin to skin: %zu (%ld frames, %ld of them through each other); a falling bomber's with one flying: %zu (%ld frames; by her way down:%s)\n", LeastGapM / Feet, Met.size(), Under, Overlap,
		MetFalling.size(), UnderFalling, Ways.empty() ? " none" : Ways.c_str());
	if (bTell)
		for (const Meeting& M : Met)
			std::printf("  air %.1f to %.1f: %d and %d, %.1f m at the least (air %.1f)%s\n", M.From, M.To, M.A, M.B, M.Least, M.At, M.What.c_str());
	if (bTell)
		for (const Meeting& M : MetFalling)
			std::printf("  (falling) air %.1f to %.1f: %d and %d, %.1f m at the least (air %.1f)%s\n", M.From, M.To, M.A, M.B, M.Least, M.At, M.What.c_str());
	if (bTell)
		for (const Meeting& M : MetWrecks)
			std::printf("  (both falling) air %.1f to %.1f: %d and %d, %.1f m at the least (air %.1f)%s\n", M.From, M.To, M.A, M.B, M.Least, M.At, M.What.c_str());
	std::printf("  two falling bombers within %.0f ft of each other: %zu meetings (%ld frames)\n", LeastGapM / Feet, MetWrecks.size(), UnderWrecks);
	const AirShow::Checks& Ck = Show.Checked();
	std::printf("  the flight core's frames: %.3f ms each on the mean (this machine)\n", FramesRun > 0 ? CoreMs / FramesRun : 0.0);
	std::printf("  falls whose speed the height lost held down %d; a falling bomber's steps eased out of another's way %ld; a flying one's way given aside %ld\n", Ck.FallsCapped, Ck.FallAsideSteps, Ck.FlyAsideSteps);
	const bool bOk = Under == 0;
	std::printf("%s: no two flying bombers' airframes closer than %.0f ft (%.1f m), skin to skin\n", bOk ? "pass" : "FAIL", LeastGapM / Feet, LeastGapM);
	// (and no bomber falling drawn within that of one flying, nor two falling within it of each other: with the row that
	// mends it off, Brian's Play build, some are, and run.sh holds that the gate fails there)
	const bool bFallOk = MetFalling.empty() && MetWrecks.empty();
	std::printf("%s: no falling bomber's airframe closer than %.0f ft to another bomber's, flying or falling (%zu and %zu meetings)\n", bFallOk ? "pass" : "FAIL", (bCrashes ? LeastGapCrashM : LeastGapM) / Feet, MetFalling.size(), MetWrecks.size());
	return bOk && bFallOk ? 0 : 1;
}
