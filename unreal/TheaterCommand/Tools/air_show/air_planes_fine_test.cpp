// The finer bombers and attack aircraft behind their switch (the Battle rules card's "Finer bombers and attack aircraft",
// row flyPlanesFine, release 2 pass 3, AIR-SCENE.md item 100; Brian, 15 December 2026: "use blender of whatever you need
// to help improving the graphics to make it look even more realistic"). As air_b17_fine_test does for the finer B-17,
// two things are proved here on the game's own standard-C++ cores:
//
// - With the row off, the game reads what it read before: today's He111.json, Stuka.json, Sturmovik.json and Bomber.json
//   the same bytes, every model asked for by its own name, the flight core's shapes (span, length, engines, gunners'
//   stations) the same numbers, and no rivet or seam line of today's four taking the coat's colour.
// - With the row on, the four are the modeller's newer files (He111Fine, StukaFine, SturmovikFine, BomberFine.json, as
//   Tools/planes_fine.py brought and mended them and Tools/plane_shade.py shaded them): a nation's stand-in bomber
//   ("Bomber:SOV") among them, the He 111's, the Stuka's and the plain bomber's engines where their files' sockets put
//   them, each airscrew on an engine of its own, their lines taking the coat's colour, and every far shape light.
//
// The Unreal side (AAirBattle::PlanesFineRead, ModelFor, the close-up copies' bound, the land battle's strikes) cannot be
// built here; what can be checked of it without the engine is checked from its source, as text.
//
// Since 22 December (AIR-SCENE.md item 107) the Lancaster is the fifth: today's Lancaster.json with the row off, to the
// byte, and LancasterFine.json with it on, her four engines on her file's sockets, her underside black in both (she flew
// by night), her far shape thinned by Tools/planes_fine.py to the others' bound.
//
//   air_planes_fine_test <Content/Models> <Source/TheaterCommand>

#include "Battle/AirBombs.h"
#include "Battle/AirFeed.h"
#include "Battle/AirScrew.h"
#include "Battle/AirShow.h"
#include "Battle/AirUnitColours.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

namespace
{
	int Bad = 0;

	void Check(bool bOk, const char* What, const std::string& Detail = std::string())
	{
		std::printf("  %s  %s%s%s\n", bOk ? "ok  " : "FAIL", What, Detail.empty() ? "" : ": ", Detail.c_str());
		if (!bOk) ++Bad;
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		Out.assign(std::istreambuf_iterator<char>(In), std::istreambuf_iterator<char>());
		return true;
	}

	/** FNV-1a, 64 bits, as air_b17_fine_test's. */
	uint64_t Print(const std::string& Bytes)
	{
		uint64_t H = 0xcbf29ce484222325ull;
		for (const char C : Bytes)
		{
			H ^= static_cast<unsigned char>(C);
			H *= 0x100000001b3ull;
		}
		return H;
	}

	std::string Hex(uint64_t V)
	{
		char Out[32];
		std::snprintf(Out, sizeof Out, "%016llx", static_cast<unsigned long long>(V));
		return Out;
	}

	bool Near(double A, double B, double Within) { return std::fabs(A - B) <= Within; }

	size_t Count(const std::string& Text, const std::string& Word)
	{
		size_t N = 0;
		for (size_t At = Text.find(Word); At != std::string::npos; At = Text.find(Word, At + Word.size())) ++N;
		return N;
	}

	bool SameVec(const AirShow::Vec& A, const AirShow::Vec& B) { return A.X == B.X && A.Y == B.Y && A.Z == B.Z; }

	/** Every number of two shapes the same, bit for bit (bEngines false: all but the engines). */
	bool SameShape(const AirShow::Shape& A, const AirShow::Shape& B, bool bEngines, std::string& Why)
	{
		if (A.Span != B.Span || A.Long != B.Long || A.Body != B.Body || A.bDive != B.bDive) { Why = "span, length, body or dive"; return false; }
		if (A.Stations.size() != B.Stations.size()) { Why = "stations"; return false; }
		for (const auto& [Name, At] : A.Stations)
		{
			const auto It = B.Stations.find(Name);
			if (It == B.Stations.end() || !SameVec(At, It->second)) { Why = "station " + Name; return false; }
		}
		if (bEngines)
		{
			if (A.Engines.size() != B.Engines.size()) { Why = "engines"; return false; }
			for (size_t K = 0; K < A.Engines.size(); ++K)
				if (!SameVec(A.Engines[K], B.Engines[K])) { Why = "engine " + std::to_string(K + 1); return false; }
		}
		return true;
	}

	/** A model file's shape: points, paints and triangles, and its box's middle. */
	struct ShapeRead
	{
		std::vector<AirScrew::Vec3> Points;
		std::vector<int> Paints, Triangles;
		double Middle[3] = { 0.0, 0.0, 0.0 };
	};

	bool ReadShape(const AirFeed::Json& J, const char* Which, ShapeRead& Out)
	{
		const AirFeed::Json& N = J[Which];
		const std::vector<AirFeed::Json>& P = N["points"].Items;
		if (P.empty() || P.size() % 3 != 0) return false;
		double Lo[3] = { 1e9, 1e9, 1e9 }, Hi[3] = { -1e9, -1e9, -1e9 };
		for (size_t K = 0; K + 2 < P.size(); K += 3)
		{
			const AirScrew::Vec3 V{ P[K].Num(), P[K + 1].Num(), P[K + 2].Num() };
			Out.Points.push_back(V);
			const double C[3] = { V.X, V.Y, V.Z };
			for (int I = 0; I < 3; ++I)
			{
				Lo[I] = std::min(Lo[I], C[I]);
				Hi[I] = std::max(Hi[I], C[I]);
			}
		}
		for (int I = 0; I < 3; ++I) Out.Middle[I] = 0.5 * (Lo[I] + Hi[I]);
		for (const AirFeed::Json& V : N["paints"].Items) Out.Paints.push_back(V.Int(0));
		for (const AirFeed::Json& V : N["triangles"].Items) Out.Triangles.push_back(V.Int(0));
		return Out.Paints.size() == Out.Points.size();
	}

	/** Each airscrew's engine as AAirBattle::TakeDiscEngines numbers it: the engine nearest its hub across the span. */
	std::vector<int> EnginesOfScrews(const AirScrew::Found& F, const AirShow::Shape& S)
	{
		std::vector<int> Out;
		for (const AirScrew::Screw& Sc : F.Screws)
		{
			int Best = 1;
			double Off = 1e9;
			for (size_t K = 0; K < S.Engines.size(); ++K)
			{
				const double D = std::fabs(S.Engines[K].Y - Sc.Hub.Y);
				if (D < Off)
				{
					Off = D;
					Best = static_cast<int>(K) + 1;
				}
			}
			Out.push_back(Best);
		}
		return Out;
	}

	/** Today's four and their finer files, pinned: size and FNV-1a. Today's as they stood at fb268aacc (with
	 * Tools/plane_shade.py's shade lists, acfbd3050); the finer ones as Tools/planes_fine.py and Tools/plane_shade.py made
	 * them from the modeller's files of 21 November (their sha256 pinned in planes_fine.py), He111Fine with her belly gunner
	 * (22 December, Tools/plane_crew.py). A change made on purpose fails
	 * these, and is no fault of the row: then set the new size and print here. */
	struct Pin
	{
		const char* File;
		size_t Size;
		uint64_t Hash;
	};
	const Pin Pins[] = {
		{ "He111", 1023441u, 0x61927daadf32f42eull }, { "Stuka", 703628u, 0x44b4174492434893ull },
		{ "Sturmovik", 639092u, 0xc935c41c92a07830ull }, { "Bomber", 936081u, 0x81b951e0be627671ull },
		{ "He111Fine", 5792248u, 0xd9863d3d01e930a8ull }, { "StukaFine", 4123476u, 0x43dccc098fb61c09ull },
		{ "SturmovikFine", 3743219u, 0x983ec3b324443914ull }, { "BomberFine", 4437354u, 0x73090ffd4bfb92b4ull },
		// (the Lancaster, 22 December 2026: today's as it stood at 8b1610ac7)
		{ "Lancaster", 1699488u, 0x7bb57f39aa2b222aull }, { "LancasterFine", 5609472u, 0xf15ec02880161190ull },
	};

	/** The flight core's engines for the four before the row was there (AirShow.cpp at fb268aacc). */
	std::vector<AirShow::Vec> EnginesBefore(const std::string& Model)
	{
		if (Model == "He111") return { AirShow::Vec(1.6, -3.4, 0.0), AirShow::Vec(1.6, 3.4, 0.0) };
		if (Model == "Stuka") return { AirShow::Vec(4.6, 0.0, 0.0) };
		if (Model == "Lancaster") return { AirShow::Vec(1.8, -8.9, 0.3), AirShow::Vec(1.8, -4.2, 0.3), AirShow::Vec(1.8, 4.2, 0.3), AirShow::Vec(1.8, 8.9, 0.3) };
		return { AirShow::Vec(1.5, -3.0, 0.0), AirShow::Vec(1.5, 3.0, 0.0) };
	}

	/** Each finer file's engines, from its sockets engine.1, engine.2..., less its near shape's box's middle. */
	std::vector<AirShow::Vec> EnginesOfFile(const AirFeed::Json& J, const ShapeRead& N)
	{
		std::vector<AirShow::Vec> Out;
		for (int E = 1; E <= 8; ++E)
		{
			for (const AirFeed::Json& S : J["sockets"].Items)
			{
				if (S["name"].Str("") != "engine." + std::to_string(E)) continue;
				Out.push_back(AirShow::Vec(S["at"].At(0).Num() - N.Middle[0], S["at"].At(1).Num() - N.Middle[1], S["at"].At(2).Num() - N.Middle[2]));
			}
		}
		return Out;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3)
	{
		std::fprintf(stderr, "usage: air_planes_fine_test <Content/Models> <Source/TheaterCommand>\n");
		return 2;
	}
	const std::string Models = Argv[1], Source = Argv[2];
	const char* const Five[] = { "He111", "Stuka", "Sturmovik", "Bomber", "Lancaster" };
	std::string Why;

	// ---- The files.
	std::printf("The files\n");
	for (const Pin& P : Pins)
	{
		std::string Text;
		const bool bRead = ReadText(Models + "/" + P.File + ".json", Text);
		const std::string What = std::string(P.File) + ".json as pinned here";
		Check(bRead && Text.size() == P.Size && Print(Text) == P.Hash, What.c_str(), std::to_string(Text.size()) + " bytes, " + Hex(Print(Text)));
	}
	Check(!std::filesystem::exists(Models + "/Fine") && !std::filesystem::exists(Models + "/Old/He111.json") && !std::filesystem::exists(Models + "/Old/Bomber.json")
			&& !std::filesystem::exists(Models + "/Old/Lancaster.json"),
		"no other file of the five the readers could take instead");

	// ---- Which file each model is read from.
	std::printf("Which file each model is read from (AirShow::FinePlaneFileOf, which AAirBattle::ModelFor asks)\n");
	{
		int Files = 0, MovedOff = 0, MovedOn = 0;
		std::string List;
		for (const auto& Entry : std::filesystem::directory_iterator(Models))
		{
			if (Entry.path().extension() != ".json") continue;
			const std::string Kind = Entry.path().stem().string();
			++Files;
			MovedOff += AirShow::FinePlaneFileOf(Kind, false) != Kind ? 1 : 0;
			const std::string To = AirShow::FinePlaneFileOf(Kind, true);
			if (To != Kind)
			{
				++MovedOn;
				List += " " + Kind + "->" + To;
			}
		}
		Check(MovedOff == 0, "row off: every model its own file", std::to_string(Files) + " files");
		bool bFive = true;
		for (const char* F : Five) bFive = bFive && AirShow::FinePlaneFileOf(F, true) == std::string(F) + "Fine" && std::filesystem::exists(Models + "/" + F + "Fine.json");
		Check(MovedOn == 5 && bFive, "row on: the five, and only they, to their finer files", std::to_string(Files) + " files; moved:" + List);
		Check(AirShow::FinePlaneFileOf("Bomber:SOV", true) == "BomberFine" && AirShow::FinePlaneFileOf("Bomber:SOV", false) == "Bomber:SOV"
				&& AirShow::FinePlaneFileOf("B17", true) == "B17" && AirShow::FinePlaneFileOf("He111Fine", true) == "He111Fine" && AirShow::FinePlaneFileOf("He 111", true) == "He 111",
			"a nation's stand-in bomber to the finer plain bomber on, as it was off; the B-17's and every other name its own");
		Check(AirShow::IsFinePlaneShape("He111Fine:GER") && AirShow::IsFinePlaneShape("BomberFine:SOV@19.8|SB") && AirShow::IsFinePlaneShape("StukaFine:GER|shade100")
				&& AirShow::IsFinePlaneShape("SturmovikFine:SOV") && AirShow::IsFinePlaneShape("LancasterFine:UK|shade100") && !AirShow::IsFinePlaneShape("Lancaster:UK") && !AirShow::IsFinePlaneShape("He111:GER") && !AirShow::IsFinePlaneShape("Bomber:SOV") && !AirShow::IsFinePlaneShape("B17Fine:USA"),
			"the close-up bound counts the five finer files' shapes and no other (the finer B-17 her own bound)");
	}

	// ---- The flight core's shapes.
	std::printf("The flight core's shapes (AirShow::ShapeOf)\n");
	{
		// Every model's shape the same, row off and on, but the He 111's, the Stuka's, the plain bomber's and the Lancaster's engines.
		AirShow::SetFinePlanes(false);
		std::vector<std::string> Kinds;
		for (const auto& Entry : std::filesystem::directory_iterator(Models))
			if (Entry.path().extension() == ".json") Kinds.push_back(Entry.path().stem().string());
		for (const char* Extra : { "Bomber:SOV", "Bomber:POL", "SB", "Ki21", "Dive:GER", "Torpedo:FRA" }) Kinds.push_back(Extra);
		std::sort(Kinds.begin(), Kinds.end());
		std::vector<AirShow::Shape> Off;
		for (const std::string& K : Kinds) Off.push_back(AirShow::ShapeOf(K, false));
		AirShow::SetFinePlanes(true);
		int Same = 0, Engines = 0, Other = 0;
		std::string Moved;
		for (size_t K = 0; K < Kinds.size(); ++K)
		{
			const AirShow::Shape On = AirShow::ShapeOf(Kinds[K], false);
			const bool bMoves = Kinds[K] == "He111" || Kinds[K] == "Lancaster" || Kinds[K] == "Stuka" || Kinds[K] == "Bomber" || Kinds[K].rfind("Bomber:", 0) == 0;
			if (SameShape(On, Off[K], true, Why)) ++Same;
			else if (bMoves && SameShape(On, Off[K], false, Why)) { ++Engines; Moved += " " + Kinds[K]; }
			else { ++Other; Moved += " " + Kinds[K] + "(" + Why + ")"; }
		}
		Check(Other == 0 && Engines == 6, "row on: only the He 111's, the Stuka's, the Lancaster's and the plain bomber's engines move (a stand-in's with them); spans, lengths and stations the same",
			std::to_string(Same) + " the same;" + Moved);
		AirShow::SetFinePlanes(false);
		bool bBack = true;
		for (size_t K = 0; K < Kinds.size(); ++K) bBack = bBack && SameShape(AirShow::ShapeOf(Kinds[K], false), Off[K], true, Why);
		Check(bBack, "row off again: every shape as before");
		for (const char* F : { "He111", "Stuka", "Bomber", "Lancaster" })
		{
			const std::vector<AirShow::Vec> Was = EnginesBefore(F), Is = AirShow::ShapeOf(F, false).Engines;
			bool bSame = Was.size() == Is.size();
			for (size_t K = 0; bSame && K < Was.size(); ++K) bSame = SameVec(Was[K], Is[K]);
			const std::string What = std::string("row off: the ") + F + "'s engines the base's, bit for bit";
			Check(bSame, What.c_str());
		}
	}

	// ---- Each finer file.
	std::printf("Each finer file: engines, airscrews, lines, triangles\n");
	for (const char* F : Five)
	{
		const std::string Kind = std::string(F) + "Fine";
		std::string Text;
		AirFeed::Json J;
		ShapeRead N, Fa;
		Why.clear();
		const bool bRead = ReadText(Models + "/" + Kind + ".json", Text) && AirFeed::Parse(Text, J, Why) && ReadShape(J, "near", N) && ReadShape(J, "far", Fa);
		Check(bRead, (Kind + ".json read").c_str(), Why);
		if (!bRead) continue;
		AirShow::SetFinePlanes(true);
		const AirShow::Shape On = AirShow::ShapeOf(F, false);
		AirShow::SetFinePlanes(false);
		const std::vector<AirShow::Vec> Want = EnginesOfFile(J, N);
		std::string Line;
		bool bAll = !Want.empty();
		if (std::string(F) == "Sturmovik")
		{
			// (the Sturmovik flies only over the land battle, LandAir, which draws her and asks no engines of ShapeOf: her
			// row-off shape, the plain twin's, is kept; her one engine is in her file for the land battle's fires)
			bAll = Want.size() == 1;
			char Each[96];
			std::snprintf(Each, sizeof Each, "her socket engine.1 less her box's middle %.2f %.2f %.2f", Want.empty() ? 0.0 : Want[0].X, Want.empty() ? 0.0 : Want[0].Y, Want.empty() ? 0.0 : Want[0].Z);
			Line = Each;
			Check(bAll, "SturmovikFine: one engine socket, in her nose", Line);
		}
		else
		{
			bAll = bAll && Want.size() == On.Engines.size();
			for (size_t E = 0; bAll && E < Want.size(); ++E)
			{
				char Each[160];
				std::snprintf(Each, sizeof Each, " %zu: %.2f %.2f %.2f (socket less middle %.3f %.3f %.3f);", E + 1, On.Engines[E].X, On.Engines[E].Y, On.Engines[E].Z, Want[E].X, Want[E].Y, Want[E].Z);
				Line += Each;
				bAll = bAll && Near(On.Engines[E].X, Want[E].X, 0.01) && Near(On.Engines[E].Y, Want[E].Y, 0.01) && Near(On.Engines[E].Z, Want[E].Z, 0.01);
			}
			Check(bAll, (Kind + ": row on, each engine at her file's socket less her box's middle, within a centimetre").c_str(), Line);
		}
		// Each airscrew found, on an engine of its own.
		const AirScrew::PaintsAre Are = AirScrew::PaintKinds(Text);
		std::vector<bool> Blade(N.Points.size(), false);
		for (size_t K = 0; K < Blade.size(); ++K) Blade[K] = Are.IsBlade(N.Paints[K]);
		const AirScrew::Found Screws = AirScrew::Find(N.Points, Blade, N.Triangles);
		const size_t Want_ = std::string(F) == "Lancaster" ? 4u : std::string(F) == "He111" || std::string(F) == "Bomber" ? 2u : 1u;
		const std::vector<int> Mine = EnginesOfScrews(Screws, std::string(F) == "Sturmovik" ? AirShow::Shape{} : On);
		const bool bScrews = Screws.Screws.size() == Want_ && (std::string(F) == "Sturmovik" || std::set<int>(Mine.begin(), Mine.end()).size() == Want_);
		Check(bScrews, (Kind + ": her airscrews found, each on an engine of its own").c_str(), std::to_string(Screws.Screws.size()) + " found");
		Check(AirUnitColours::LinesTakeCoat(Kind) && !AirUnitColours::LinesTakeCoat(F), (Kind + ": her rivet and seam lines take the coat's colour; today's file's never").c_str());
		// Triangles: her far shape light, and a full formation's worst case (each within the close-up bound near, the rest far).
		const size_t NearT = N.Triangles.size() / 3, FarT = Fa.Triangles.size() / 3;
		const int Formation = std::string(F) == "He111" ? 27 : std::string(F) == "Stuka" ? 30 : std::string(F) == "Sturmovik" ? 12 : std::string(F) == "Lancaster" ? 120 : 27;
		const size_t Worst = static_cast<size_t>(std::min(Formation, 8)) * NearT + static_cast<size_t>(std::max(0, Formation - 8)) * FarT;
		char Tri[200];
		std::snprintf(Tri, sizeof Tri, "near %zu, far %zu; %d in formation, 8 near and the rest far: %zu triangles", NearT, FarT, Formation, Worst);
		Check(FarT <= 12000u && NearT <= 80000u, (Kind + ": far shape at most 12,000 triangles, near at most 80,000").c_str(), Tri);
		if (std::string(F) != "Lancaster") continue;
		// The Lancaster: a night bomber in both files, so her earned colours are toned for the night with the row off and on
		// alike; two bay doors and a load to hide; the British 1,000 lb by either name; three turrets, eight guns.
		AirUnitColours::Model Then, Now;
		std::string Old;
		Check(ReadText(Models + "/Lancaster.json", Old) && AirUnitColours::ReadModel(Old, "Lancaster", Then, Why) && AirUnitColours::ReadModel(Text, Kind, Now, Why) && Then.bBlackUnder && Now.bBlackUnder && !Now.bFighter,
			"LancasterFine: her underside black, as today's file's is, a bomber's role", Why);
		int Doors = 0, Load = 0, Turrets = 0, Muzzles = 0;
		for (const AirFeed::Json& P : J["parts"].Items)
		{
			const std::string Part = P["name"].Str("");
			Doors += Part == "bay.port" || Part == "bay.starboard" ? 1 : 0;
			Load += Part == "bombs" ? 1 : 0;
			Turrets += Part.rfind("turret.", 0) == 0 && Part.find(".guns") == std::string::npos ? 1 : 0;
		}
		for (const AirFeed::Json& P : J["sockets"].Items) Muzzles += P["name"].Str("").rfind("turret.", 0) == 0 ? 1 : 0;
		Check(Doors == 2 && Load == 1 && Turrets == 3 && Muzzles == 8, "LancasterFine: two bay doors, her load, three turrets (nose, mid-upper, tail) of eight guns",
			std::to_string(Doors) + ", " + std::to_string(Load) + ", " + std::to_string(Turrets) + ", " + std::to_string(Muzzles));
		Check(AirBombs::LoadFor("LancasterFine", "UK", false).Sort == AirBombs::LoadFor("Lancaster", "UK", false).Sort && AirBombs::LoadFor("Lancaster", "UK", false).Sort == AirBombs::KindNamed("gb-1000"),
			"the British 1,000 lb by either file's name");
	}

	// ---- The Unreal side, from its source (text: it shows the lines are there, not that they behave; the Mac's run with
	// -TheaterAirNoPlanesFine against the base is the proof).
	std::printf("The Unreal side, from its source (%s)\n", Source.c_str());
	std::string Battle, BattleH, StateH, Land, Rules, Ship;
	const bool bSource = ReadText(Source + "/Battle/AirBattle.cpp", Battle) && ReadText(Source + "/Battle/AirBattle.h", BattleH) && ReadText(Source + "/Battle/AirBattleState.h", StateH)
		&& ReadText(Source + "/Battle/LandBattleAir.cpp", Land) && ReadText(Source + "/Battle/LandLive.cpp", Rules) && ReadText(Source + "/Release2Ship.cpp", Ship);
	Check(bSource, "the source read");
	if (bSource)
	{
		Check(Count(Battle, "PlanesFineRead();") == 2 && Count(Battle, "B17FineRead();") == 2, "the row read as each battle begins (a recording's and a live one's), beside the finer B-17's");
		Check(Count(Battle, "State->PlanesFineOn = FLandLive::RuleNow(TEXT(\"flyPlanesFine\")) ? 1 : 0;") == 1 && Count(Battle, "AirShow::SetFinePlanes(State->PlanesFineOn == 1);") == 1,
			"read from the card's row into the battle's state and the flight core");
		Check(Count(Battle, "const bool bPlanesFine = State && State->PlanesFineOn == 1;") == 1 && Count(Battle, "AirShow::FinePlaneFileOf(AirParts::Narrow(Name), true)") == 1
				&& Count(Battle, "(bPlanesFine ? TEXT(\"|planes\") : TEXT(\"\"))") == 1,
			"ModelFor names the finer files while the row is on, and only then (its answers kept apart)");
		Check(Count(Battle, "bPlanesFine ? TEXT(\"BomberFine:\") : TEXT(\"Bomber:\")") == 1 && Count(Battle, "Name.StartsWith(TEXT(\"BomberFine:\"))") == 2,
			"a nation's stand-in the finer plain bomber, sized to the battle's span as the stand-in always was");
		Check(Count(Battle, "if (Made.bPlanesFine && !Made.bNearMade)") == 1 && Count(Battle, "Made.bPlanesFine = AirShow::IsFinePlaneShape(AirParts::Narrow(ShapeKey));") == 1
				&& Count(Battle, "TEXT(\"TheaterAirPlanesFineNear=\")") == 1 && Count(Battle, "if (!Made.bFine || Made.bNearMade)") == 1,
			"their close-up copies bounded apart (-TheaterAirPlanesFineNear=N), the finer B-17's bound as it was");
		Check(Count(Battle, "TEXT(\"He111Fine\"), TEXT(\"StukaFine\"), TEXT(\"SturmovikFine\"), TEXT(\"BomberFine\"), TEXT(\"LancasterFine\") };") == 1, "the row off, with a warning, if any of the five files is missing");
		for (const char* F : Five)
		{
			const std::string Named = std::string(F) + ".json";
			Check(Count(Battle, Named) == 0 && Count(Land, Named) == 0, ("nothing in the battles names " + Named).c_str());
		}
		Check(Count(BattleH, "bool bPlanesFine = false;") == 1 && Count(StateH, "int PlanesFineOn = -1;") == 1, "the aircraft's flag and the battle's state");
		Check(Count(Land, "AirShow::FinePlaneFileOf(Model, FLandLive::RuleNow(TEXT(\"flyPlanesFine\")))") == 1 && Count(Land, "*AirWide(Drawn), *AirWide(Nat), Span") == 1,
			"the land battle's strikes draw the finer files' far forms while the row is on, kept apart");
		Check(Count(Rules, "TEXT(\"flyPlanesFine\"), TEXT(\"Finer bombers and attack aircraft\")") == 1 && Count(Rules, "TEXT(\"TheaterAirNoPlanesFine\"), false, TEXT(\"TheaterAirPlanesFine\")") == 1,
			"the row on the card, its key \"fly\" so never sent to the land rules");
		Check(Count(Ship, "{ TEXT(\"flyPlanesFine\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flyPlanesFine\"), true,") == 1, "shipped on in release 2 (Release2Ship.cpp)");
	}

	std::printf(Bad ? "planes fine: %d failed\n" : "planes fine: all checks pass\n", Bad);
	return Bad ? 1 : 0;
}
