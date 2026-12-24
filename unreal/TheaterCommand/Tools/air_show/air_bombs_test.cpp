// The bombs and torpedoes that fall in the battle in the air, measured (Battle/AirBombs.h; the row "flyBombLook";
// Brian, 16 December 2026: "make the bombs look realistic").
//
// What is checked, for every kind and both its shapes:
// - it is the size its maker's drawing gives: its length, its body's width and the width across its tail;
// - every triangle has an area, names points the shape has, and is counter-clockwise seen from the side its points
//   face (the game's Face orders them for the engine by the same facings);
// - every facing is a unit vector, and the body's facings point out from its long axis;
// - it is not more than the game may draw of them: a near shape under 560 triangles, a far one under 150;
// - the far shape is the near one's size, so that the change from one to the other does not jump.
// And: which bomb each aircraft lets go (a B-17 the American 500 lb, a Lancaster the British 1,000 lb, a Kate the 800 kg
// or her torpedo); how a bomb rocks as it leaves and steadies (Sway), and that an He 111's leaves tail first.
//
// With --models <Content/Models>: the load still hanging in every aircraft file that has a part "bombs" or "torpedo"
// (Battle/AirBombRacks.h, AIR-SCENE.md item 106): as many as she lets go, each a real bomb of her own kind, between her
// doors' ends and inside her back, none in another, the lowest leaving first; a store slung outside where the file's own
// hangs; the triangles bounded. With --hang <folder> as well: each load written as JSON for Tools/bomb_look.py.
// With --dump <folder>: each kind's two shapes written as JSON (points, facings, paints, triangles) for Blender
// (Tools/bomb_look.py), and a table of the kinds.
// With --source <Source/TheaterCommand>: the row's Unreal side as well, read as text (it cannot be built here): the row
// on the Battle rules card, off there and shipped on; read once as the battle opens; the real shapes drawn only with it
// on, and the plain rod kept for off.
//
//   g++ -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I Source/TheaterCommand Tools/air_show/air_bombs_test.cpp -o air_bombs_test

#include "Battle/AirBombRacks.h"
#include "Battle/AirBombs.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

namespace
{
	int Passed = 0, Failed = 0;

	void Check(bool bOk, const std::string& What)
	{
		if (bOk) ++Passed;
		else
		{
			++Failed;
			std::printf("FAIL  %s\n", What.c_str());
		}
	}

	struct Measure
	{
		double MinX = 1e9, MaxX = -1e9, Across = 0.0, BodyAcross = 0.0;
		int BadWinding = 0, BadFacing = 0, BadIndex = 0, NoArea = 0, InwardBody = 0;
	};

	Measure MeasureOf(const AirBombs::Shape& S, const AirBombs::Plan& P)
	{
		using namespace AirBombs::Making;
		Measure M;
		const int Count = S.Count();
		for (int K = 0; K < Count; ++K)
		{
			const V3 At = PointOf(S, K), F = FacingOf(S, K);
			M.MinX = std::min(M.MinX, At.X);
			M.MaxX = std::max(M.MaxX, At.X);
			const double Out = std::hypot(At.Y, At.Z);
			// (across its tail: over its fins' tips or its box's corners, behind its body's base)
			if (At.X < -P.Long * 0.5 + P.Long * 0.3) M.Across = std::max(M.Across, Out * 2.0);
			// (its body: the widest it is along its parallel part)
			const double NoseBase = P.Long * 0.5 - P.Fuze - P.Nose;
			if (At.X < NoseBase + 1e-6 && At.X > NoseBase - P.Parallel - 1e-6 && std::abs(F.X) < 0.2 && Out < P.Body * 0.5 + 0.004)
			{
				M.BodyAcross = std::max(M.BodyAcross, Out * 2.0);
				if (At.Y * F.Y + At.Z * F.Z < 0.0) ++M.InwardBody;
			}
			if (std::abs(Dot(F, F) - 1.0) > 1e-6) ++M.BadFacing;
		}
		for (size_t K = 0; K + 2 < S.Triangles.size(); K += 3)
		{
			const int A = S.Triangles[K], B = S.Triangles[K + 1], C = S.Triangles[K + 2];
			if (A < 0 || B < 0 || C < 0 || A >= Count || B >= Count || C >= Count)
			{
				++M.BadIndex;
				continue;
			}
			const V3 Flat = Cross(PointOf(S, B) - PointOf(S, A), PointOf(S, C) - PointOf(S, A));
			if (Dot(Flat, Flat) < 1e-18) ++M.NoArea;
			if (Dot(Flat, FacingOf(S, A) + FacingOf(S, B) + FacingOf(S, C)) <= 0.0) ++M.BadWinding;
		}
		return M;
	}

	void Dump(const AirBombs::Kind& K, const AirBombs::Shape& S, const std::string& Path)
	{
		std::ofstream Out(Path);
		Out << "{\"name\":\"" << K.Is.Name << "\",\"says\":\"" << K.Is.Says << "\",\"long\":" << K.Is.Long << ",\"body\":" << K.Is.Body << ",\"torpedo\":" << (K.Is.bTorpedo ? "true" : "false");
		Out << ",\"points\":[";
		for (size_t I = 0; I < S.Points.size(); ++I) Out << (I ? "," : "") << S.Points[I];
		Out << "],\"facings\":[";
		for (size_t I = 0; I < S.Facings.size(); ++I) Out << (I ? "," : "") << S.Facings[I];
		Out << "],\"paints\":[";
		for (size_t I = 0; I < S.Paints.size(); ++I) Out << (I ? "," : "") << static_cast<int>(S.Paints[I].R) << "," << static_cast<int>(S.Paints[I].G) << "," << static_cast<int>(S.Paints[I].B);
		Out << "],\"triangles\":[";
		for (size_t I = 0; I < S.Triangles.size(); ++I) Out << (I ? "," : "") << S.Triangles[I];
		Out << "]}\n";
	}

	// ---- The load still hanging (Battle/AirBombRacks.h), on every aircraft file ----

	/** What the racks need of a model file, read straight from its text: a JSON value's end, and the few lists wanted. */
	struct Reader
	{
		const std::string& T;
		size_t Skip(size_t At) const
		{
			// (past the value that begins at At)
			int Deep = 0;
			for (; At < T.size(); ++At)
			{
				const char Ch = T[At];
				if (Ch == '"')
				{
					for (++At; At < T.size() && T[At] != '"'; ++At) if (T[At] == '\\') ++At;
				}
				else if (Ch == '[' || Ch == '{') ++Deep;
				else if (Ch == ']' || Ch == '}')
				{
					if (Deep == 0) return At;
					--Deep;
				}
				else if (Ch == ',' && Deep == 0) return At;
			}
			return At;
		}
		/** Where the value of Name begins in the object whose brace is at From; npos for none. */
		size_t Member(size_t From, const char* Name) const
		{
			size_t At = From + 1;
			while (At < T.size() && T[At] != '}')
			{
				At = T.find('"', At);
				if (At == std::string::npos) return At;
				size_t End = At + 1;
				while (End < T.size() && T[End] != '"') End += T[End] == '\\' ? 2 : 1;
				const std::string Key = T.substr(At + 1, End - At - 1);
				size_t Value = T.find(':', End) + 1;
				while (Value < T.size() && std::isspace(static_cast<unsigned char>(T[Value]))) ++Value;
				if (Key == Name) return Value;
				At = Skip(Value);
				if (At < T.size() && T[At] == ',') ++At;
				while (At < T.size() && std::isspace(static_cast<unsigned char>(T[At]))) ++At;
			}
			return std::string::npos;
		}
		std::vector<double> Numbers(size_t At) const
		{
			std::vector<double> Out;
			const char* P = T.c_str() + At + 1;
			while (*P && *P != ']')
			{
				char* Next = nullptr;
				const double V = std::strtod(P, &Next);
				if (Next == P) ++P;
				else
				{
					Out.push_back(V);
					P = Next;
				}
			}
			return Out;
		}
	};

	struct ModelBay
	{
		std::vector<std::string> Parts;
		std::vector<double> Points, Of;
		std::vector<int> Triangles;
	};

	bool ReadModel(const std::string& Path, ModelBay& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		std::stringstream All;
		All << In.rdbuf();
		const std::string Text = All.str();
		if (Text.empty()) return false;
		const Reader R{ Text };
		const size_t Top = Text.find('{'), Parts = R.Member(Top, "parts"), Near = R.Member(Top, "near");
		if (Parts == std::string::npos || Near == std::string::npos) return false;
		for (size_t At = Parts + 1; At < Text.size() && Text[At] != ']';)
		{
			if (Text[At] != '{')
			{
				++At;
				continue;
			}
			const size_t Name = R.Member(At, "name");
			Out.Parts.push_back(Name == std::string::npos ? std::string() : Text.substr(Name + 1, Text.find('"', Name + 1) - Name - 1));
			At = R.Skip(At);
		}
		const size_t Points = R.Member(Near, "points"), Of = R.Member(Near, "part"), Triangles = R.Member(Near, "triangles");
		if (Points == std::string::npos || Of == std::string::npos || Triangles == std::string::npos) return false;
		Out.Points = R.Numbers(Points);
		Out.Of = R.Numbers(Of);
		for (const double V : R.Numbers(Triangles)) Out.Triangles.push_back(static_cast<int>(V));
		return Out.Of.size() * 3 == Out.Points.size();
	}

	/** Every bomb of a load clear of every other: no point of one inside another's body, nor its tail in another's. */
	int Clashes(const AirBombs::HungLoad& Load, const AirBombs::Kind& K)
	{
		using namespace AirBombs::Making;
		const AirBombs::Plan& P = K.Is;
		const double Front = P.Long * 0.5 - P.Fuze - P.Nose, Back = Front - P.Parallel;
		int Bad = 0;
		for (size_t A = 0; A < Load.At.size(); ++A)
		{
			for (size_t B = 0; B < Load.At.size(); ++B)
			{
				if (A == B || !Load.At[A].bSeen || !Load.At[B].bSeen) continue;
				const double C = std::cos(Load.At[B].NoseUp), S = std::sin(Load.At[B].NoseUp);
				bool bIn = false;
				for (int Pt = Load.First[A]; Pt < Load.First[A + 1]; ++Pt)
				{
					const V3 Off = PointOf(Load.Is, Pt) - Load.At[B].At;
					const V3 Own{ Off.X * C + Off.Z * S, Off.Y, Off.Z * C - Off.X * S };
					if (Own.X < Front && Own.X > Back && std::hypot(Own.Y, Own.Z) < P.Body * 0.5 - 0.012) bIn = true;
				}
				const V3 Gap = Load.At[A].At - Load.At[B].At;
				const double Wide = AirBombs::AcrossOf(P) - 0.004;
				const bool bUp = Load.At[A].NoseUp > 1.0;
				if (std::abs(Gap.X) < (bUp ? Wide : P.Shroud) && std::abs(Gap.Y) < Wide && std::abs(Gap.Z) < (bUp ? P.Long : Wide)) bIn = true;
				Bad += bIn ? 1 : 0;
			}
		}
		return Bad;
	}

	void Hang(const std::string& Models, const std::string& HangTo)
	{
		using AirBombs::Making::V3;
		// (what the flight core lets go, AirShow's BombsOf, which air_bombs_fly_test holds these to)
		const std::map<std::string, int> Lets = { { "B17", 12 }, { "B17Fine", 12 }, { "Lancaster", 14 }, { "LancasterFine", 14 }, { "He111", 8 }, { "He111Fine", 8 }, { "Betty", 4 },
			{ "SM79", 5 }, { "SturmovikFine", 4 }, { "Nell", 2 }, { "Blenheim", 2 }, { "Wellington", 9 }, { "Pe2", 4 }, { "LeO451", 6 }, { "Bomber", 6 }, { "BomberFine", 6 } };
		const std::map<std::string, std::string> Whose = { { "Lancaster", "UK" }, { "LancasterFine", "UK" }, { "Wellington", "UK" }, { "He111", "GER" }, { "He111Fine", "GER" }, { "StukaFine", "GER" }, { "Bomber", "GER" },
			{ "BomberFine", "USA" }, { "Betty", "JAP" }, { "Nell", "JAP" }, { "Kate", "JAP" }, { "KateFine", "JAP" }, { "Val", "JAP" }, { "ValFine", "JAP" }, { "SM79", "ITA" }, { "Pe2", "SOV" }, { "SturmovikFine", "SOV" }, { "LeO451", "FRA" }, { "Blenheim", "GRE" } };
		std::vector<std::string> Files;
		for (const auto& Each : std::filesystem::directory_iterator(Models)) if (Each.path().extension() == ".json") Files.push_back(Each.path().stem().string());
		std::sort(Files.begin(), Files.end());
		int Bays = 0, Slung = 0;
		std::printf("\nhanging:   %-14s %-8s %5s %5s %5s %6s %6s  %s\n", "file", "kind", "bombs", "seen", "file's", "drawn", "fine", "the first to leave, and the last");
		for (const std::string& File : Files)
		{
			ModelBay M;
			if (!ReadModel(Models + "/" + File + ".json", M)) continue;
			const auto PartNamed = [&M](const char* Name)
			{
				for (size_t K = 0; K < M.Parts.size(); ++K) if (M.Parts[K] == Name) return static_cast<int>(K);
				return -1;
			};
			for (const bool bTorpedo : { false, true })
			{
				const int Load = PartNamed(bTorpedo ? "torpedo" : "bombs"), Port = PartNamed("bay.port"), Star = PartNamed("bay.starboard");
				if (Load < 0) continue;
				const auto Nation = Whose.find(File);
				const std::string Flag = Nation == Whose.end() ? "USA" : Nation->second;
				// (the battle's own name for her, which a finer file's does not change)
				const size_t Fine = File.find("Fine");
				const AirBombs::Load Carried = AirBombs::LoadFor(File.substr(0, Fine), Flag, bTorpedo);
				const AirBombs::Kind& Real = AirBombs::Kinds()[static_cast<size_t>(Carried.Sort)];
				const auto Counted = Lets.find(File);
				const int Count = bTorpedo || Counted == Lets.end() ? 1 : Counted->second;
				// (a torpedo's bay flies with its doors off: the file's own load clip; the game leaves them out)
				const bool bBay = Port >= 0 && Star >= 0 && !bTorpedo;
				AirBombs::Skin Skin;
				Skin.Points = M.Points;
				AirBombs::Room Room;
				Room.LoadLo = Room.DoorLo = { 1e9, 1e9, 1e9 };
				Room.LoadHi = Room.DoorHi = { -1e9, -1e9, -1e9 };
				const auto Take = [](V3& Lo, V3& Hi, const V3& P)
				{
					Lo = { std::min(Lo.X, P.X), std::min(Lo.Y, P.Y), std::min(Lo.Z, P.Z) };
					Hi = { std::max(Hi.X, P.X), std::max(Hi.Y, P.Y), std::max(Hi.Z, P.Z) };
				};
				std::vector<double> Own;
				for (size_t K = 0; K < M.Of.size(); ++K)
				{
					const int Of = static_cast<int>(M.Of[K]);
					const V3 P{ M.Points[K * 3], M.Points[K * 3 + 1], M.Points[K * 3 + 2] };
					if (Of == Load)
					{
						Take(Room.LoadLo, Room.LoadHi, P);
						Own.insert(Own.end(), { P.X, P.Y, P.Z });
					}
					if (Of == Port || Of == Star) Take(Room.DoorLo, Room.DoorHi, P);
				}
				int FilesOwn = 0;
				const int Other = PartNamed(bTorpedo ? "bombs" : "torpedo");
				for (size_t K = 0; K + 2 < M.Triangles.size(); K += 3)
				{
					const int Of = static_cast<int>(M.Of[static_cast<size_t>(M.Triangles[K])]);
					if (Of == Load) ++FilesOwn;
					else if (Of != Port && Of != Star && Of != Other) Skin.Triangles.insert(Skin.Triangles.end(), { M.Triangles[K], M.Triangles[K + 1], M.Triangles[K + 2] });
				}
				const std::vector<AirBombs::Station> At = bBay ? AirBombs::HangInBay(Real.Is, Count, Carried.bTailFirst, Room, Skin) : AirBombs::HangOutside(Real, Count, Own, Skin);
				const AirBombs::HungLoad Hung = AirBombs::HangUp(Real, At);
				const std::string N = File + (bTorpedo ? "'s torpedo" : "'s load");
				const int Drawn = static_cast<int>(Hung.Is.Triangles.size() / 3);
				if (At.empty())
				{
					std::printf("hanging:   %-14s %-8s left as the file has it (%d triangles)\n", File.c_str(), "-", FilesOwn);
					Check(File == "SturmovikFine", N + ": only the Sturmovik's rockets are left as the file has them");
					continue;
				}
				++(bBay ? Bays : Slung);
				std::printf("hanging:   %-14s %-8s %5d %5d %5d %6d %6s  (%.2f, %.2f, %.2f) (%.2f, %.2f, %.2f)%s\n", File.c_str(), Real.Is.Name.c_str(), static_cast<int>(At.size()), Hung.Seen, FilesOwn, Drawn, Hung.bLighter ? "no" : "yes",
					At.front().At.X, At.front().At.Y, At.front().At.Z, At.back().At.X, At.back().At.Y, At.back().At.Z, At.front().NoseUp > 1.0 ? " nose up" : std::abs(At.front().NoseUp) > 0.01 ? " tilted" : "");
				Check(static_cast<int>(At.size()) == Count, N + ": as many hang as she lets go");
				Check(Hung.Seen >= 1, N + ": some of it can be seen from under her");
				Check(Drawn <= AirBombs::HungMostTriangles && Drawn == Hung.Seen * static_cast<int>((Hung.bLighter ? Real.Far : Real.Near).Triangles.size() / 3), N + ": its triangles are its bombs', and bounded");
				Check(static_cast<int>(Hung.First.size()) == Count + 1 && Hung.First.back() == Hung.Is.Count() && AirBombs::PointsGone(Hung, 0) == 0 && AirBombs::PointsGone(Hung, Count) == Hung.Is.Count() && AirBombs::PointsGone(Hung, Count + 5) == Hung.Is.Count(),
					N + ": each bomb's points go with it, all of them with the last");
				Check(Clashes(Hung, Real) == 0, N + ": no bomb of it stands in another");
				bool bOrder = true, bInside = true, bUnder = true;
				for (size_t K = 0; K < At.size(); ++K)
				{
					if (K > 0 && At[K].At.Z < At[K - 1].At.Z - 0.15) bOrder = false;
					if (!bBay) continue;
					const double Along = At[K].NoseUp > 1.0 ? AirBombs::AcrossOf(Real.Is) : Real.Is.Long, High = At[K].NoseUp > 1.0 ? Real.Is.Long : AirBombs::AcrossOf(Real.Is);
					if (At[K].At.X + 0.5 * Along > Room.DoorHi.X + 0.03 || At[K].At.X - 0.5 * Along < Room.DoorLo.X - 0.03) bInside = false;
					if (At[K].At.Z - 0.5 * High < Room.DoorHi.Z) bInside = false;
					if (At[K].At.Z + 0.5 * High > AirBombs::Above(Skin, Skin.Triangles, At[K].At.X, At[K].At.Y, Room.DoorHi.Z).second) bUnder = false;
				}
				Check(bOrder, N + ": the lowest leave first");
				Check(bInside, N + ": every bomb hangs over her doors, clear of them shut");
				Check(bUnder, N + ": none stands out of her back");
				if (!bBay)
				{
					// (where the file's own hangs: its middle within a hand's breadth, its back under her)
					const V3 Mid{ 0.5 * (Room.LoadLo.X + Room.LoadHi.X), 0.5 * (Room.LoadLo.Y + Room.LoadHi.Y), 0.5 * (Room.LoadLo.Z + Room.LoadHi.Z) };
					const V3 First = At.front().At, Last = At.back().At;
					Check(std::abs(0.5 * (First.X + Last.X) - Mid.X) < 0.05 && std::abs(0.5 * (First.Y + Last.Y) - Mid.Y) < 0.02 && std::abs(First.Z - Mid.Z) < 0.2, N + ": it hangs where the file's own does");
				}
				// (the plain bomber stands in for any country's: every country's bombs hang as well in her)
				if (File == "Bomber" || File == "BomberFine")
				{
					for (const char* Any : { "USA", "UK", "GER", "ITA", "JAP", "SOV", "SWE" })
					{
						const AirBombs::Kind& Theirs = AirBombs::Kinds()[static_cast<size_t>(AirBombs::LoadFor(File, Any, false).Sort)];
						for (const int Many : { 1, 4, 6, 10 })
						{
							const AirBombs::HungLoad Load2 = AirBombs::HangUp(Theirs, AirBombs::HangInBay(Theirs.Is, Many, false, Room, Skin));
							Check(static_cast<int>(Load2.At.size()) == Many && Load2.Seen >= 1 && Clashes(Load2, Theirs) == 0, N + ", " + Any + "'s, " + std::to_string(Many) + " of them: hung whole, none in another");
						}
					}
				}
				if (!HangTo.empty())
				{
					AirBombs::Kind Whole = Real;
					Whole.Is.Name = File + (bTorpedo ? "-torpedo" : "-bombs");
					Dump(Whole, Hung.Is, HangTo + "/" + Whole.Is.Name + ".json");
				}
			}
		}
		if (Files.size() > 30) Check(Bays >= 10 && Slung >= 9, "every bay and every store slung outside is hung with real ones");
	}
}

int main(int Argc, char** Argv)
{
	const std::vector<AirBombs::Kind>& Kinds = AirBombs::Kinds();
	std::string DumpTo;
	for (int K = 1; K + 1 < Argc; ++K) if (std::strcmp(Argv[K], "--dump") == 0) DumpTo = Argv[K + 1];

	Check(Kinds.size() >= 12, "there are the kinds the battles need (twelve or more)");
	std::printf("%-9s %6s %6s %6s  %5s %5s  %s\n", "kind", "long", "body", "tail", "near", "far", "what");
	for (const AirBombs::Kind& K : Kinds)
	{
		const AirBombs::Plan& P = K.Is;
		const std::string N = P.Name;
		const Measure Near = MeasureOf(K.Near, P), Far = MeasureOf(K.Far, P);
		const int NearTris = static_cast<int>(K.Near.Triangles.size() / 3), FarTris = static_cast<int>(K.Far.Triangles.size() / 3);
		std::printf("%-9s %6.2f %6.3f %6.3f  %5d %5d  %s\n", N.c_str(), Near.MaxX - Near.MinX, Near.BodyAcross, Near.Across, NearTris, FarTris, P.Says.c_str());
		Check(P.Parallel > 0.05, N + ": its plan leaves it a parallel body");
		Check(std::abs((Near.MaxX - Near.MinX) - P.Long) < 0.012, N + ": the near shape is as long as its drawing");
		Check(std::abs((Far.MaxX - Far.MinX) - P.Long) < 0.012, N + ": the far shape is as long as its drawing");
		Check(std::abs(Near.MaxX + Near.MinX) < 0.012, N + ": it is drawn about its own middle");
		// (a turned body of twelve sides is its drawing's width at its corners)
		Check(std::abs(Near.BodyAcross - P.Body) < 0.006, N + ": the near shape's body is as wide as its drawing");
		Check(std::abs(Far.BodyAcross - P.Body) < 0.006, N + ": the far shape's body is as wide as its drawing");
		const double Tail = 2.0 * std::max(P.FinReach, P.Wood);
		Check(std::abs(Near.Across - Tail) < 0.02, N + ": the near shape is its drawing's width across its tail");
		Check(std::abs(Far.Across - Tail) < 0.02, N + ": the far shape is its drawing's width across its tail");
		Check(Near.BadIndex == 0 && Far.BadIndex == 0, N + ": every triangle names points it has");
		Check(Near.NoArea == 0 && Far.NoArea == 0, N + ": every triangle has an area");
		Check(Near.BadWinding == 0 && Far.BadWinding == 0, N + ": every triangle is counter-clockwise from the side its points face");
		Check(Near.BadFacing == 0 && Far.BadFacing == 0, N + ": every facing is a unit vector");
		Check(Near.InwardBody == 0 && Far.InwardBody == 0, N + ": its body faces out");
		Check(NearTris > 150 && NearTris <= 560, N + ": the near shape is 150 to 560 triangles");
		Check(FarTris > 40 && FarTris <= 150, N + ": the far shape is 40 to 150 triangles");
		Check(static_cast<int>(K.Near.Points.size()) == K.Near.Count() * 3 && static_cast<int>(K.Near.Facings.size()) == K.Near.Count() * 3, N + ": a point, a facing and a paint each");
		if (!DumpTo.empty())
		{
			Dump(K, K.Near, DumpTo + "/" + N + "-near.json");
			Dump(K, K.Far, DumpTo + "/" + N + "-far.json");
		}
	}

	// The real ones' sizes (metres), as the header's sources give them.
	const auto Is = [&Kinds](const char* Name, double Long, double Body)
	{
		const int At = AirBombs::KindNamed(Name);
		return At >= 0 && std::abs(Kinds[At].Is.Long - Long) < 0.03 && std::abs(Kinds[At].Is.Body - Body) < 0.01;
	};
	Check(Is("us-500", 1.50, 0.36), "the American 500 lb is 1.50 m by 36 cm");
	Check(Is("de-250", 1.64, 0.368), "the SC 250 is 1.64 m by 36.8 cm");
	Check(Is("gb-500", 1.79, 0.328), "the British 500 lb is 1.79 m by 32.8 cm");
	Check(Is("jp-250", 1.70, 0.30), "the Type 99 No. 25 is 1.70 m by 30 cm");
	Check(Is("jp-800", 2.43, 0.409), "the Type 99 No. 80 is 2.43 m by 40.9 cm");
	Check(Is("us-mk13", 4.09, 0.569), "the Mark 13 torpedo is 4.09 m by 56.9 cm");
	Check(Is("jp-91", 5.27, 0.45), "the Type 91 torpedo is 5.27 m by 45 cm");
	{
		// (the American box fin is 18.9 in across its flats: its corners 0.48 x root 2 apart)
		const AirBombs::Plan& P = Kinds[AirBombs::KindNamed("us-500")].Is;
		Check(std::abs(P.FinReach * std::sqrt(2.0) - 0.48) < 0.005 && P.Kind == AirBombs::Tail::Box, "the American 500 lb's box fin is 48 cm across");
		Check(P.Bands.size() == 3 && P.Bands[0].Ink.R > 180 && P.Bands[0].Ink.B < 80 && std::abs(P.Bands[0].Wide - 0.025) < 1e-9, "it wears its 1 in yellow bands");
	}

	// Which bomb each aircraft lets go.
	const auto Lets = [&Kinds](const char* Model, const char* Nation, bool bTorpedo) -> std::string
	{
		const AirBombs::Load L = AirBombs::LoadFor(Model, Nation, bTorpedo);
		return L.Sort >= 0 && L.Sort < static_cast<int>(Kinds.size()) ? Kinds[L.Sort].Is.Name : std::string("none");
	};
	Check(Lets("B17", "USA", false) == "us-500", "a B-17 lets go the American 500 lb");
	Check(Lets("B17Fine", "USA", false) == "us-500", "the finer B-17 the same");
	Check(Lets("Dauntless", "USA", false) == "us-1000", "a Dauntless the 1,000 lb");
	Check(Lets("Lancaster", "UK", false) == "gb-1000", "a Lancaster the British 1,000 lb");
	Check(Lets("Wellington", "UK", false) == "gb-500", "a Wellington the British 500 lb");
	Check(Lets("He111", "GER", false) == "de-250", "an He 111 the SC 250");
	Check(Lets("Stuka", "GER", false) == "de-500", "a Stuka the SC 500");
	Check(Lets("Val", "JAP", false) == "jp-250", "a Val the 250 kg");
	Check(Lets("Kate", "JAP", false) == "jp-800", "a Kate bombing level the 800 kg");
	Check(Lets("Kate", "JAP", true) == "jp-91", "a Kate on a torpedo run the Type 91");
	Check(Lets("Devastator", "USA", true) == "us-mk13", "a Devastator the Mark 13");
	Check(Lets("Sturmovik", "SOV", false) == "su-100", "a Sturmovik the FAB-100");
	Check(Lets("Bomber", "SOV", false) == "su-100", "a plain Soviet bomber the FAB-100");
	Check(Lets("Bomber", "ITA", false) == "it-250", "a plain Italian bomber the Italian 250 kg");
	Check(Lets("LeO451", "FRA", false) == "any-250", "another country's bomber a plain 250 kg");
	Check(Lets("Bomber", "SWE", true) == "torp-18", "another country's torpedo the 18 in");
	Check(Lets("Mustang", "USA", false) == "us-500", "a fighter her nation's bomb");
	Check(AirBombs::LoadFor("He111", "GER", false).bTailFirst && AirBombs::LoadFor("SM79", "ITA", false).bTailFirst, "an He 111's and an SM.79's leave tail first");
	Check(!AirBombs::LoadFor("B17", "USA", false).bTailFirst && !AirBombs::LoadFor("He111", "GER", true).bTailFirst, "a B-17's do not, nor a torpedo");

	// How a bomb rocks as it leaves, and steadies.
	{
		double Most = 0.0, MostLate = 0.0, MostTorpedo = 0.0, Differ = 0.0;
		for (int Seed = 0; Seed < 40; ++Seed)
		{
			for (int Tick = 0; Tick <= 600; ++Tick)
			{
				const double T = Tick * 0.01;
				double Up = 0.0, Side = 0.0, Up2 = 0.0, Side2 = 0.0;
				AirBombs::Sway(T, Seed * 0.61, false, false, Up, Side);
				Most = std::max(Most, std::max(std::abs(Up), std::abs(Side)));
				if (T >= 3.0) MostLate = std::max(MostLate, std::max(std::abs(Up), std::abs(Side)));
				AirBombs::Sway(T, Seed * 0.61 + 2.4, false, false, Up2, Side2);
				Differ = std::max(Differ, std::abs(Up - Up2));
				AirBombs::Sway(T, Seed * 0.61, false, true, Up, Side);
				MostTorpedo = std::max(MostTorpedo, std::max(std::abs(Up), std::abs(Side)));
			}
		}
		const double Deg = 180.0 / AirBombs::Making::Pi;
		std::printf("sway: a bomb rocks at most %.1f deg, %.2f deg after 3 s; a torpedo %.1f deg\n", Most * Deg, MostLate * Deg, MostTorpedo * Deg);
		Check(Most * Deg > 3.0 && Most * Deg < 9.0, "a bomb rocks three to nine degrees as it leaves");
		Check(MostLate * Deg < 0.5, "and is steady within three seconds (under half a degree)");
		Check(MostTorpedo * Deg < 1.5, "a torpedo barely rocks");
		Check(Differ * Deg > 2.0, "two bombs of a stick rock out of step");
		double Up = 0.0, Side = 0.0;
		AirBombs::Sway(0.0, 1.0, true, false, Up, Side);
		Check(Up * Deg > 80.0, "a bomb stowed nose up leaves tail first (its nose 80 degrees or more above its fall)");
		AirBombs::Sway(2.5, 1.0, true, false, Up, Side);
		Check(std::abs(Up) * Deg < 2.0, "and has swung over within two and a half seconds");
		AirBombs::Sway(7.0, 1.0, true, false, Up, Side);
		Check(Up == 0.0 && Side == 0.0, "nothing after six seconds");
		double UpAgain = 0.0, SideAgain = 0.0;
		AirBombs::Sway(0.4, 3.3, false, false, Up, Side);
		AirBombs::Sway(0.4, 3.3, false, false, UpAgain, SideAgain);
		Check(Up == UpAgain && Side == SideAgain, "the same bomb at the same moment stands the same");
	}

	// The load still hanging, on every aircraft file (Battle/AirBombRacks.h).
	std::string ModelsAt, HangTo;
	for (int K = 1; K + 1 < Argc; ++K)
	{
		if (std::strcmp(Argv[K], "--models") == 0) ModelsAt = Argv[K + 1];
		if (std::strcmp(Argv[K], "--hang") == 0) HangTo = Argv[K + 1];
	}
	if (!ModelsAt.empty()) Hang(ModelsAt, HangTo);

	// The game's side, from its source.
	std::string SourceAt;
	for (int K = 1; K + 1 < Argc; ++K) if (std::strcmp(Argv[K], "--source") == 0) SourceAt = Argv[K + 1];
	if (!SourceAt.empty())
	{
		auto Text = [&](const char* Name)
		{
			std::ifstream In(SourceAt + "/" + Name, std::ios::binary);
			std::stringstream All;
			All << In.rdbuf();
			return All.str();
		};
		auto Has = [](const std::string& In, const char* What) { return In.find(What) != std::string::npos; };
		const std::string Rows = Text("Battle/LandLive.cpp"), Ship = Text("Release2Ship.cpp"), Scene = Text("Battle/AirBattle.cpp");
		const std::string Head = Text("Battle/AirBattle.h"), State = Text("Battle/AirBattleState.h"), Core = Text("Battle/AirShow.cpp");
		Check(Has(Rows, "{ TEXT(\"flyBombLook\"), TEXT(\"Bombs as the real ones were\")"), "the Battle rules card has the row \"Bombs as the real ones were\"");
		Check(Has(Rows, "TEXT(\"TheaterAirNoBombLook\"), false, TEXT(\"TheaterAirBombLook\") }"), "the row is off on the card, with a word for a run either way");
		Check(Has(Ship, "{ TEXT(\"flyBombLook\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flyBombLook\"), true,"), "release 2 ships the row on");
		Check(Has(State, "int BombLookOn = -1;"), "the battle keeps the row as read (not yet read until it opens)");
		Check(Has(Scene, "S.BombLookOn = FLandLive::RuleNow(TEXT(\"flyBombLook\")) ? 1 : 0;"), "the row is read once as the battle opens");
		Check(Has(Head, "FPlaneCopies* BombCopiesOf(int32 Sort, bool bLighter);") && Has(Scene, "AAirBattle::FPlaneCopies* AAirBattle::BombCopiesOf(int32 Sort, bool bLighter)"), "the scene makes a real bomb's copies from Battle/AirBombs.h's shape");
		Check(Has(Scene, "FPlaneCopies* RealBomb = S.BombLookOn == 1 && bCopiesOn && T.Sort >= 0"), "a real bomb is drawn only with the row on");
		Check(Has(Scene, "AirBombs::Sway(T.Age, T.Sway, T.bTailFirst, T.bTorpedo, NoseUp, NoseAside);"), "each stands along its fall, turned by its own rocking");
		Check(Has(Scene, "Made.Rod(FVector(-Long * 0.5, 0.0, 0.0), FVector(Long * 0.5, 0.0, 0.0), (bTorpedo ? 0.28 : 0.2) * U, AirParts::Casing, 6);")
			&& Has(Scene, "RealBomb ? RealBomb : bCopiesOn ? BombCopies(T.bTorpedo) : nullptr"), "with the row off every bomb is the plain rod's copy, as before");
		Check(Has(Core, "const std::string OwnType = OwnMachineOf(C.Model);") && Has(Core, "const AirBombs::Load Carried = AirBombs::LoadFor(OwnType.empty() ? C.Model : OwnType, C.Nation, C.bStickTorpedo);"), "the flight core names each bomb's kind by the aircraft that lets it go, as she is drawn");
		// (the load still hanging, item 106)
		Check(Has(Scene, "AirParts::TakeBay(Near, Made, Kind, Middle, Fit, UnitsPerMetre, !bHang ? nullptr : bTorpedo ? TEXT(\"torpedo\") : TEXT(\"bombs\"));")
			&& Has(Scene, "const bool bHang = State && !bFighter && BombLookNow(*State);"), "a store slung outside is lifted out of her shape only with the row on");
		Check(Has(Scene, "if (State && !bFighter && Bayed && Bayed->Racked.Points.Num() > 0 && BombLookNow(*State))"), "a load is hung as real bombs only with the row on");
		Check(Has(Scene, "const int32 Many = bTorpedo ? 1 : AirShow::Show::BombsOf(Flown, Span, false);"), "as many hang as the flight core lets go");
		Check(Has(Scene, "else if ((Near->Doors.Num() == 2 || !Near->Skin.IsEmpty()) && Near->Racked.Triangles.Num() > 0)") && Has(Scene, "if (Mesh->GetNumSections() > 4 && Bay->Hung.IsEmpty())"), "with the row off her file's own load is drawn and hidden as before");
		Check(Has(Scene, "const bool bHangs = P.StickAway < static_cast<int32>(HungNow->Load.At.size()) && (!Loaded->bBay || P.Bay > 0.0);"), "it is seen while her doors are open, or slung outside, until the last has gone");
	}

	std::printf("\nair_bombs_test: %d passed, %d failed\n", Passed, Failed);
	return Failed == 0 ? 0 : 1;
}
