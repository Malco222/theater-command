// Aircraft glass seen through (release 2 pass 4, 22 December 2026; the Battle rules card's row flyGlass, Battle/AirGlass,
// AIR-SCENE.md item 112). Usage:
//   air_glass_test <Content/Models> <Source/TheaterCommand>
//   G1 every aircraft file: one with a crew behind its glass opens, one without keeps its painted glass; its panes are
//      exactly the triangles whose three corners are glass or glint, none of them lined; every lined triangle a wall
//      with its back to a pane near it; no man, fitting or marking lined; every whole piece of a man left facing out; the
//      glasses of their goggles found (and no dial), and clear of their cups once brought out;
//   G2 what is left as it was: a file without names, points past the file's own, no men, no inside, short lists;
//   G3 the launch word's numbers (-TheaterAirGlassLook);
//   G4 the look (AirGlass::Look): the share between nothing and all, clear looked at squarely, a mirror along its face,
//      the sun's glint where it mirrors the sun alone and none by night, veil and mirror 0 leaving nothing;
//      its tint from afar (a Lancaster's glass from 45 m, bare wire on Brian's Mac of 23 December 2026): as it was
//      within 12 m, more with every metre to 60 m, the same from there on, and switched off by its own number;
//   G5 the Unreal side read from its source: the row shipped OFF, read once, and nothing keyed, taken, inked or lit
//      with it off.
//   air_glass_test --grid              AirGlass::Look on a fixed grid, for air_glass_material.py
//   air_glass_test --taken <file>      a file's panes ("p" lines) lined triangles ("l") and men's turned ("t"), and the points of their goggles'
//                                     glasses ("g"), for a ray check or a picture
#include "Battle/AirGlass.h"
#include "Battle/AirScrew.h"
#include "Battle/LandJson.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	int Bad = 0;

	void Check(bool bOk, const std::string& What, const std::string& Got = "")
	{
		if (!bOk) ++Bad;
		std::printf("  %s %s%s%s\n", bOk ? "ok  " : "FAIL", What.c_str(), Got.empty() ? "" : ": ", Got.c_str());
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		std::stringstream Buf;
		Buf << In.rdbuf();
		Out = Buf.str();
		return true;
	}

	int Count(const std::string& Text, const std::string& What)
	{
		int N = 0;
		for (size_t At = Text.find(What); At != std::string::npos; At = Text.find(What, At + 1)) ++N;
		return N;
	}

	/** The numbers of the first list called Name after From. */
	std::vector<double> ListAt(const std::string& Text, const std::string& Name, size_t From)
	{
		std::vector<double> Out;
		size_t At = Text.find("\"" + Name + "\"", From);
		At = At == std::string::npos ? At : Text.find('[', At);
		if (At == std::string::npos) return Out;
		const char* P = Text.c_str() + At + 1;
		while (*P && *P != ']')
		{
			char* End = nullptr;
			const double V = std::strtod(P, &End);
			if (End == P) { ++P; continue; }
			Out.push_back(V);
			P = End;
		}
		return Out;
	}

	struct Craft
	{
		std::string Text;
		std::vector<int> Paints, Triangles;
		std::vector<double> Points, Facings;
	};

	bool Load(const std::string& Path, Craft& Out)
	{
		if (!ReadText(Path, Out.Text)) return false;
		const size_t Near = Out.Text.find("\"near\"");
		if (Near == std::string::npos) return false;
		Out.Paints = AirScrew::NearPaints(Out.Text);
		Out.Points = ListAt(Out.Text, "points", Near);
		Out.Facings = ListAt(Out.Text, "facings", Near);
		for (const double V : ListAt(Out.Text, "triangles", Near)) Out.Triangles.push_back(static_cast<int>(V));
		return Out.Paints.size() * 3 == Out.Points.size() && Out.Points.size() == Out.Facings.size() && !Out.Triangles.empty() && Out.Triangles.size() % 3 == 0;
	}

	void Grid()
	{
		const double D = 3.14159265358979323846 / 180.0;
		AirGlass::Tune Tunes[2];
		Tunes[1].Veil = 0.4;
		Tunes[1].Face = 0.2;
		Tunes[1].Rim = 0.6;
		Tunes[1].Far = 0.9;
		// (how far from the eye: close up, inside the growing veil, and past it)
		const double Aways[5] = { 0.0, 9.0, 31.5, 60.0, 240.0 };
		const AirSheen::Rgb Albedo{ 0.12, 0.2, 0.31 }, Sky{ 0.156, 0.183, 0.223 }, Below{ 0.2, 0.21, 0.24 };
		for (const AirGlass::Tune& T : Tunes)
			for (const double Sun : { 0.0, 0.5, 4.0 })
				for (const double Up : { 10.0, 35.0, 60.0 })
					for (int NUp = -80; NUp <= 80; NUp += 40)
						for (int NRound = 0; NRound < 360; NRound += 45)
							for (int EUp = -60; EUp <= 60; EUp += 30)
								for (int ERound = 0; ERound < 360; ERound += 60)
								{
									auto Way = [D](double U, double R) { return AirSheen::Vec3{ std::cos(U * D) * std::cos(R * D), std::cos(U * D) * std::sin(R * D), std::sin(U * D) }; };
									const AirSheen::Vec3 S = Way(Up, 0), N = Way(NUp, NRound);
									AirSheen::Vec3 E = Way(EUp, ERound);
									if (EUp == 0) // (the eye where the sun is mirrored to)
									{
										const double K = 2.0 * (N.X * S.X + N.Y * S.Y + N.Z * S.Z);
										E = AirSheen::Vec3{ N.X * K - S.X, N.Y * K - S.Y, N.Z * K - S.Z };
									}
									const double AwayM = Aways[((NUp + 80) / 40 + NRound / 45 + ERound / 60 + (EUp + 60) / 30) % 5];
									const AirGlass::Seen G = AirGlass::Look(Albedo, N, E, S, Sun, Sky, Below, T, AwayM);
									const double Row[] = { T.Veil, T.Face, T.Rim, Sun, S.X, S.Y, S.Z, N.X, N.Y, N.Z, E.X, E.Y, E.Z, Albedo.R, Albedo.G, Albedo.B, Sky.R, Sky.G, Sky.B, Below.R, Below.G, Below.B, G.Light.R, G.Light.G, G.Light.B, G.Share, T.Far, AwayM };
									for (const double V : Row) std::printf("%.17g ", V);
									std::printf("\n");
								}
	}
}

int main(int Argc, char** Argv)
{
	if (Argc == 2 && std::string(Argv[1]) == "--grid")
	{
		Grid();
		return 0;
	}
	if (Argc == 3 && std::string(Argv[1]) == "--taken")
	{
		Craft Made;
		if (!Load(Argv[2], Made)) return 1;
		const AirGlass::Opened Got = AirGlass::Open(AirGlass::PaintsOf(Made.Text), Made.Paints, Made.Points, Made.Facings, Made.Triangles);
		for (const int T : Got.Panes) std::printf("p %d\n", T);
		for (const int T : Got.Lining) std::printf("l %d\n", T);
		for (const int T : Got.Turned) std::printf("t %d\n", T);
		for (const int P : Got.Lenses) std::printf("g %d\n", P);
		return 0;
	}
	if (Argc != 3)
	{
		std::printf("usage: air_glass_test <Content/Models> <Source/TheaterCommand>\n");
		return 2;
	}
	const std::string Models = Argv[1], Source = Argv[2];

	std::printf("G1 the aircraft files: glass triangles see-through, wall triangles drawn facing in as well\n");
	const char* Crewed[] = { "B17Fine", "Betty", "Bf109", "BomberFine", "C202", "CarrierFighter", "D520", "Dauntless", "DauntlessFine", "Devastator", "Fighter", "Fw190", "He111Fine", "Hellcat", "Hurricane", "Kate", "KateFine",
		"LancasterFine", "LeO451", "Me262", "Mustang", "MustangBare", "Nell", "Pe2", "SM79", "Spitfire", "StukaFine", "SturmovikFine", "Val", "ValFine", "Warhawk", "Wellington", "Wildcat", "Yak", "Zero" };
	for (const char* Name : Crewed)
	{
		Craft Made;
		if (!Load(Models + "/" + Name + ".json", Made))
		{
			Check(false, std::string(Name) + " read");
			continue;
		}
		const AirGlass::Paints Are = AirGlass::PaintsOf(Made.Text);
		const AirGlass::Opened Got = AirGlass::Open(Are, Made.Paints, Made.Points, Made.Facings, Made.Triangles);
		// (counted here by the names alone, another way than the law's)
		size_t AllGlass = 0, Mixed = 0, Wrong = 0, Far = 0;
		const std::set<int> Panes(Got.Panes.begin(), Got.Panes.end());
		std::vector<std::vector<double>> Mids;
		for (int T = 0; T < static_cast<int>(Made.Triangles.size() / 3); ++T)
		{
			int Glass = 0;
			std::vector<double> Mid(3, 0.0);
			for (int C = 0; C < 3; ++C)
			{
				const int P = Made.Triangles[static_cast<size_t>(T * 3 + C)];
				Glass += Are.At(Made.Paints[static_cast<size_t>(P)]) == AirGlass::Sort::Pane ? 1 : 0;
				for (int A = 0; A < 3; ++A) Mid[static_cast<size_t>(A)] += Made.Points[static_cast<size_t>(P * 3 + A)] / 3.0;
			}
			AllGlass += Glass == 3 ? 1 : 0;
			Mixed += Glass > 0 && Glass < 3 ? 1 : 0;
			Wrong += (Glass == 3) != (Panes.count(T) == 1) ? 1 : 0;
			if (Glass == 3) Mids.push_back(Mid);
		}
		for (const int T : Got.Lining)
		{
			std::vector<double> Mid(3, 0.0);
			for (int C = 0; C < 3; ++C)
			{
				const int P = Made.Triangles[static_cast<size_t>(T * 3 + C)];
				Wrong += Are.At(Made.Paints[static_cast<size_t>(P)]) == AirGlass::Sort::Wall ? 0 : 1;
				for (int A = 0; A < 3; ++A) Mid[static_cast<size_t>(A)] += Made.Points[static_cast<size_t>(P * 3 + A)] / 3.0;
			}
			bool bNear = false;
			for (size_t K = 0; K < Mids.size() && !bNear; ++K)
				bNear = std::hypot(Mid[0] - Mids[K][0], Mid[1] - Mids[K][1], Mid[2] - Mids[K][2]) < AirGlass::LinedWithinM;
			Far += bNear ? 0 : 1;
		}
		const bool bRising = std::is_sorted(Got.Panes.begin(), Got.Panes.end()) && std::is_sorted(Got.Lining.begin(), Got.Lining.end()) && Panes.size() == Got.Panes.size();
		Check(Got.bOpen && AllGlass > 0 && AllGlass == Got.Panes.size() && Mixed == 0 && Wrong == 0 && Far == 0 && bRising && !Got.Lining.empty(),
			std::string(Name) + ": opened", std::to_string(Got.Panes.size()) + " glass, " + std::to_string(Got.Lining.size()) + " lined, of " + std::to_string(Made.Triangles.size() / 3));
		// (turned as the game turns them, a second reading finds none left inside out, and only men were touched)
		size_t NotMen = 0;
		Craft After = Made;
		for (const int T : Got.Turned)
		{
			std::swap(After.Triangles[static_cast<size_t>(T * 3 + 1)], After.Triangles[static_cast<size_t>(T * 3 + 2)]);
			NotMen += Are.At(Made.Paints[static_cast<size_t>(Made.Triangles[static_cast<size_t>(T * 3)])]) == AirGlass::Sort::Man ? 0 : 1;
		}
		for (const int P : Got.TurnedPoints)
			for (int A = 0; A < 3; ++A) After.Facings[static_cast<size_t>(P * 3 + A)] *= -1.0;
		// (and the same read from places a hair off, as the game's sums give them back)
		Craft Hair = Made;
		for (size_t K = 0; K < Hair.Points.size(); ++K) Hair.Points[K] += (K % 3 == 0 ? 1.0 : -1.0) * 1.0e-9;
		const AirGlass::Opened Off = AirGlass::Open(Are, Hair.Paints, Hair.Points, Hair.Facings, Hair.Triangles);
		// (every file's men are right side out in the file itself: the three of 19 November's men always were, and the rest are
		// turned in their files by Tools/planes_fine.py and Tools/plane_crew.py since 22 December 2026, before their shade is
		// baked, so the law finds none to turn in any of them; what it does with a man laid inside out is G2's ball of a man, below)
		const bool bRight = true;
		const AirGlass::Opened Again = AirGlass::Open(Are, After.Paints, After.Points, After.Facings, After.Triangles);
		Check(NotMen == 0 && Got.Turned.empty() == bRight && Off.Turned == Got.Turned && Off.Panes == Got.Panes && Again.Turned.empty() && Again.Panes == Got.Panes && Again.Lining == Got.Lining,
			std::string(Name) + ": her men right side out", std::to_string(Got.Turned.size()) + " triangles of theirs turned");
		// (their goggles: a cup's end reaches past its glass by how much, as the file has it and once the glass is brought out;
		// the files hold whole millimetres, and a glass was laid one over its cup)
		const std::vector<std::string> Names = [&] { std::vector<std::string> Out; const size_t K = Made.Text.find("\"paint_names\""), B = Made.Text.find('[', K), E = Made.Text.find(']', B);
			for (size_t At = B; (At = Made.Text.find('"', At)) < E;) { const size_t To = Made.Text.find('"', At + 1); Out.push_back(Made.Text.substr(At + 1, To - At - 1)); At = To + 1; } return Out; }();
		double Past = -1.0;
		size_t NotLens = 0;
		for (const int P : Got.Lenses) NotLens += Names[static_cast<size_t>(Made.Paints[static_cast<size_t>(P)])] == "lens" ? 0 : 1;
		for (size_t G = 0; G + 15 <= Got.Lenses.size(); G += 15) // (a glass is fifteen points, one after another)
		{
			double Mid[3] = { 0.0, 0.0, 0.0 }, Way[3] = { 0.0, 0.0, 0.0 }, Least = 1.0;
			for (size_t K = 0; K < 15; ++K)
				for (size_t A = 0; A < 3; ++A) { Mid[A] += Made.Points[static_cast<size_t>(Got.Lenses[G + K]) * 3 + A] / 15.0; Way[A] += Made.Facings[static_cast<size_t>(Got.Lenses[G + K]) * 3 + A]; }
			const double Long = std::hypot(Way[0], Way[1], Way[2]);
			auto Over = [&](size_t P, double& Side) { double Up = 0.0, All = 0.0; for (size_t A = 0; A < 3; ++A) { const double D = Made.Points[P * 3 + A] - Mid[A]; Up += D * Way[A] / Long; All += D * D; } Side = std::sqrt(std::max(0.0, All - Up * Up)); return Up; };
			double Side = 0.0, Cup = -1.0;
			for (size_t K = 0; K < 15; ++K) Least = std::min(Least, Over(static_cast<size_t>(Got.Lenses[G + K]), Side));
			for (size_t Q = 0; Q < Made.Paints.size(); ++Q)
			{
				if (Names[static_cast<size_t>(Made.Paints[Q])] != "goggles") continue;
				const double Up = Over(Q, Side);
				if (Side < 0.0245 && std::fabs(Up) < 0.004) Cup = std::max(Cup, Up); // (the end of its own cup, not the other's)
			}
			Past = std::max(Past, Cup > -0.5 ? Cup - Least : 1.0); // (no cup under it: left behind when its man was moved, as in four files on 23 December 2026)
		}
		const bool bOld = std::set<std::string>{ "Dauntless", "Fighter", "Kate", "Val", "Yak" }.count(Name) == 1; // (their men wear goggles with no glasses in them)
		Check(NotLens == 0 && Got.Lenses == Off.Lenses && std::is_sorted(Got.Lenses.begin(), Got.Lenses.end()) && (bOld ? Got.Lenses.empty() : !Got.Lenses.empty() && Got.Lenses.size() % 30 == 0 && Past < AirGlass::LensLiftM - 0.0002),
			std::string(Name) + ": the glasses of her men's goggles clear of their cups", std::to_string(Got.Lenses.size() / 30) + " men, a cup's end at most " + std::to_string(Past * 1000.0) + " mm past its glass before");
	}

	std::printf("G2 what is left as it was\n");
	for (const char* Name : { "B17", "Bomber", "He111", "Lancaster", "Stuka", "Sturmovik" })
	{
		Craft Made;
		const bool bRead = Load(Models + "/" + Name + ".json", Made);
		const AirGlass::Opened Got = AirGlass::Open(AirGlass::PaintsOf(Made.Text), Made.Paints, Made.Points, Made.Facings, Made.Triangles);
		Check(bRead && !Got.bOpen && Got.Panes.empty() && Got.Lining.empty(), std::string(Name) + " (an older file, nobody in it) keeps its painted glass");
	}
	{
		// One pane over a floor, a wall behind it with its back to it, a man between.
		const std::string Text = "{\"paint_names\":[\"glass\",\"upper\",\"suit\",\"inside\"],\"colours\":[\"#6f8799\",\"#445544\",\"#806040\",\"#506478\"]}";
		const AirGlass::Paints Are = AirGlass::PaintsOf(Text);
		const std::vector<double> P = { 0, 0, 1, 1, 0, 1, 0, 1, 1, 0, 0, 0.5, 1, 0, 0.5, 0, 1, 0.5, 0.2, 0.2, 0.7, 0.3, 0.2, 0.7, 0.2, 0.3, 0.7, 0, 0, 0.6, 1, 0, 0.6, 0, 1, 0.6 };
		std::vector<double> F;
		for (const double Z : { 1.0, 1.0, 1.0, -1.0, -1.0, -1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0 }) F.insert(F.end(), { 0.0, 0.0, Z });
		const std::vector<int> Paint = { 0, 0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 3 }, T = { 0, 1, 2, 3, 5, 4, 6, 7, 8, 9, 10, 11 };
		const AirGlass::Opened Got = AirGlass::Open(Are, Paint, P, F, T);
		Check(Got.bOpen && Got.Panes == std::vector<int>{ 0 } && Got.Lining == std::vector<int>{ 1 }, "a pane, its far wall lined, its floor that faces it and its man not");
		Check(Are.Lining[0] == 64 && Are.Lining[1] == 80 && Are.Lining[2] == 96, "the lining the file's inside paint, eight tenths of it");
		std::vector<int> Turned = T;
		std::swap(Turned[3], Turned[4]);
		Check(AirGlass::Open(Are, Paint, P, F, Turned).Lining == Got.Lining, "wound either way the same");
		std::vector<int> NoMan = Paint, NoInside = Paint, MixedPane = Paint;
		for (int K = 0; K < 3; ++K) { NoMan[static_cast<size_t>(6 + K)] = 1; NoInside[static_cast<size_t>(9 + K)] = 1; }
		MixedPane[0] = 1;
		Check(!AirGlass::Open(Are, NoMan, P, F, T).bOpen && !AirGlass::Open(Are, NoInside, P, F, T).bOpen, "nobody in it, or no inside: painted");
		Check(!AirGlass::Open(Are, MixedPane, P, F, T).bOpen, "a triangle not glass at all three corners is not a pane");
		std::vector<int> Marked = T;
		std::vector<double> P2 = P, F2 = F;
		P2.insert(P2.end(), P.begin(), P.begin() + 9);
		F2.insert(F2.end(), F.begin(), F.begin() + 9);
		Marked.insert(Marked.end(), { 12, 13, 14 });
		const AirGlass::Opened With = AirGlass::Open(Are, Paint, P2, F2, Marked);
		Check(With.Panes == Got.Panes && With.Lining == Got.Lining, "a marking laid after the file's own points stays paint");
		Check(!AirGlass::Open(Are, Paint, std::vector<double>(P.begin(), P.end() - 3), F, T).bOpen && !AirGlass::Open(AirGlass::PaintsOf("{}"), Paint, P, F, T).bOpen, "short lists, or a file without names: painted");
	}

	{
		// A man's ball (a globe of 8 by 12) facing out, then in, then with half of it gone.
		const AirGlass::Paints Are = AirGlass::PaintsOf("{\"paint_names\":[\"glass\",\"skin\",\"inside\"],\"colours\":[\"#6f8799\",\"#c59b7c\",\"#506478\"]}");
		std::vector<double> P = { 0, 0, 2, 1, 0, 2, 0, 1, 2, 0, 0, -2, 1, 0, -2, 0, 1, -2 }, F;
		for (int K = 0; K < 6; ++K) F.insert(F.end(), { 0.0, 0.0, 1.0 });
		std::vector<int> Paint = { 0, 0, 0, 2, 2, 2 }, T = { 0, 1, 2, 3, 4, 5 };
		const double Pi = 3.14159265358979323846;
		for (int I = 0; I <= 8; ++I)
			for (int J = 0; J < 12; ++J)
			{
				const double Up = Pi * I / 8, Round = 2 * Pi * J / 12;
				for (const double V : { std::sin(Up) * std::cos(Round), std::sin(Up) * std::sin(Round), std::cos(Up) }) { P.push_back(0.1 * V); F.push_back(V); }
				Paint.push_back(1);
			}
		for (int I = 0; I < 8; ++I)
			for (int J = 0; J < 12; ++J)
			{
				const int A = 6 + I * 12 + J, B = 6 + I * 12 + (J + 1) % 12;
				if (I > 0) T.insert(T.end(), { A, A + 12, B });
				if (I < 7) T.insert(T.end(), { B, A + 12, B + 12 });
			}
		std::vector<double> In = F;
		for (size_t K = 18; K < In.size(); ++K) In[K] *= -1.0;
		const AirGlass::Opened OutWard = AirGlass::Open(Are, Paint, P, F, T), InWard = AirGlass::Open(Are, Paint, P, In, T);
		Check(OutWard.bOpen && OutWard.Turned.empty() && InWard.Turned.size() == 168 && InWard.TurnedPoints.size() >= 84 && InWard.TurnedPoints.front() >= 6, "a man's ball facing out left, one facing in turned whole");
		const std::vector<int> Few(T.begin(), T.begin() + 6 + 3 * (AirGlass::TurnedLeast - 1));
		Check(AirGlass::Open(Are, Paint, P, In, Few).Turned.empty(), "a scrap of one left as it is");
	}

	std::printf("G3 the launch word's numbers\n");
	{
		AirGlass::Tune T;
		std::string Why;
		Check(AirGlass::ParseLook("0.3,,0.5,2", T, Why) && T.Veil == 0.3 && T.Face == 0.08 && T.Rim == 0.5 && T.Glint == 2.0 && T.Far == 0.80, "each one optional");
		Check(AirGlass::ParseLook(",,,,0.16", T, Why) && T.Veil == 0.3 && T.Glint == 2.0 && T.Far == 0.16, "the fifth its tint from afar");
		Check(!AirGlass::ParseLook("7,-1,x,9,3,1", T, Why) && T.Veil == 1.0 && T.Face == 0.0 && T.Rim == 0.5 && T.Glint == 4.0 && T.Far == 1.0 && !Why.empty(), "clamped, said", Why);
		// (the types whose glass stays painted: named whole, in the game's list or the run's)
		Check(std::string(AirGlass::StillPainted).empty(), "no type keeps painted glass as shipped");
		Check(!AirGlass::StaysPainted("Betty:JAP", "") && AirGlass::StaysPainted("Betty:JAP", "Betty") && AirGlass::StaysPainted("Betty", "Nell, Betty ,SM79") && AirGlass::StaysPainted("SM79:ITA", "Nell,Betty,SM79"),
			"a type named in -TheaterAirGlassNot keeps hers");
		Check(!AirGlass::StaysPainted("BomberFine:USA", "Bomber") && !AirGlass::StaysPainted("Bomber:USA", "BomberFine") && !AirGlass::StaysPainted("Betty:JAP", "JAP,Bett, ,,") && !AirGlass::StaysPainted(":JAP", " ,") && !AirGlass::StaysPainted("", ""),
			"and no other, by a part of a name or an empty one");
	}

	std::printf("G4 the look\n");
	{
		const AirSheen::Rgb Albedo{ 0.15, 0.23, 0.31 };
		AirSheen::Rgb Sky, Below;
		AirSheen::FillOf(7.0, 1.0, AirSheen::UnderOf(0.77, false), 0.77, false, false, AirSheen::FillTune(), Sky, Below);
		const AirGlass::Tune T;
		const AirSheen::Vec3 Ahead{ 1, 0, 0 };
		const double D = 3.14159265358979323846 / 180.0;
		const AirSheen::Vec3 HighSun{ 0, std::sin(30 * D), std::cos(30 * D) };
		const AirGlass::Seen Square = AirGlass::Look(Albedo, Ahead, Ahead, HighSun, AirGlass::GlintLight, Sky, Below, T);
		Check(std::fabs(Square.Share - (0.08 + 0.92 * 0.16)) < 1e-12, "looked at squarely it lets about four fifths through", std::to_string(1.0 - Square.Share));
		double Last = 0.0;
		bool bRising = true;
		for (int Slant = 0; Slant <= 90; Slant += 5)
		{
			const double Share = AirGlass::Look(Albedo, Ahead, { std::cos(Slant * D), std::sin(Slant * D), 0 }, HighSun, 0.0, Sky, Below, T).Share;
			bRising = bRising && Share >= Last && Share <= 1.0;
			Last = Share;
		}
		Check(bRising && Last > 0.8, "and less and less toward its rim", std::to_string(1.0 - Last) + " let through along its face");
		const AirGlass::Seen Glint = AirGlass::Look(Albedo, Ahead, Ahead, Ahead, AirGlass::GlintLight, Sky, Below, T);
		const AirGlass::Seen Night = AirGlass::Look(Albedo, Ahead, Ahead, Ahead, 0.0, Sky, Below, T);
		const AirGlass::Seen Aside = AirGlass::Look(Albedo, Ahead, Ahead, { std::cos(15 * D), std::sin(15 * D), 0 }, AirGlass::GlintLight, Sky, Below, T);
		Check(Glint.Share == 1.0 && Glint.Light.G > 3.5 && Night.Share < 0.3 && Night.Light.G < 0.3, "the sun mirrored to the eye a bright spot; no spot by night");
		Check(Aside.Light.G * Aside.Share < Night.Light.G * Night.Share + 0.01, "and none of it 15 degrees away");
		AirGlass::Tune Clear;
		Clear.Veil = Clear.Face = Clear.Rim = 0.0;
		Check(AirGlass::Look(Albedo, Ahead, { 0.6, 0.8, 0 }, HighSun, 0.0, Sky, Below, Clear).Share == 0.0, "veil and mirror 0: nothing there");
		// (from afar, Brian's Mac of 23 December 2026: a Lancaster's greenhouse and turret from 45 m, cages of bare wire)
		const double ToM = AirGlass::VeilFromM + 1.0 / AirGlass::VeilPerM;
		auto ShareAt = [&](double AwayM, const AirGlass::Tune& With) { return AirGlass::Look(Albedo, Ahead, Ahead, HighSun, 0.0, Sky, Below, With, AwayM).Share; };
		Check(AirGlass::Edition == 1.0 && AirGlass::VeilFromM == 12.0 && std::fabs(ToM - 60.0) < 1e-9 && T.Far == 0.80, "its tint from afar: 0.80 from 60 m, growing from 12 m (the material's edition still 1: an older asset is taken, and said)");
		Check(ShareAt(0.0, T) == Square.Share && ShareAt(8.0, T) == Square.Share && ShareAt(AirGlass::VeilFromM, T) == Square.Share, "close up as it was: the cockpit seen into at 8 m and at 12");
		bool bGrows = true;
		for (double M = AirGlass::VeilFromM; M < ToM; M += 3.0)
		{
			bGrows = bGrows && ShareAt(M + 3.0, T) > ShareAt(M, T);
		}
		Check(bGrows && ShareAt(24.0, T) < 0.40 && ShareAt(45.0, T) > 0.55 && ShareAt(45.0, T) < 0.70, "more of it with every metre out: under two fifths at 24 m, at 45 m three fifths of what is behind it", std::to_string(ShareAt(24.0, T)) + " and " + std::to_string(ShareAt(45.0, T)));
		Check(std::fabs(ShareAt(ToM, T) - (0.08 + 0.92 * 0.80)) < 1e-12 && ShareAt(300.0, T) == ShareAt(ToM, T) && ShareAt(5000.0, T) == ShareAt(ToM, T), "and from 60 m on four fifths: near the painted glass of the far shape that takes over at 300 m", std::to_string(ShareAt(300.0, T)));
		AirGlass::Tune Same;
		Same.Far = Same.Veil;
		Check(ShareAt(45.0, Same) == Square.Share && ShareAt(300.0, Same) == Square.Share, "far set to the veil: the same glass at any distance, as before");
	}

	std::printf("G5 the game's side, read from its source\n");
	{
		std::string Live, Ship, State, Battle, Head;
		Check(ReadText(Source + "/Battle/LandLive.cpp", Live) && ReadText(Source + "/Release2Ship.cpp", Ship) && ReadText(Source + "/Battle/AirBattleState.h", State)
				&& ReadText(Source + "/Battle/AirBattle.cpp", Battle) && ReadText(Source + "/Battle/AirBattle.h", Head), "the source read");
		Check(Count(Live, "{ TEXT(\"flyGlass\"), TEXT(\"See-through glass: the crews in their aircraft\"),") == 1 && Count(Live, "TEXT(\"TheaterAirNoGlass\"), false, TEXT(\"TheaterAirGlass\") },") == 1, "its row on the Battle rules card and its two launch words");
		Check(Count(Ship, "{ TEXT(\"flyGlass\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flyGlass\"), true,") == 1, "shipped ON (Release2Ship.cpp): Brian's ask of 23 December 2026, on the Mac update's word after its timed raid and stills");
		Check(Count(State, "int GlassOn = -1;") == 1 && Count(Battle, "FLandLive::RuleNow(TEXT(\"flyGlass\"))") == 1 && Count(Battle, "if (S.GlassOn < 0)") == 1, "read once a battle into the state");
		Check(Count(Battle, "GlassInk = nullptr;") == 1 && Count(Battle, "GlassInk = PaneMade;") == 1 && Count(Battle, "if (S.GlassOn == 1)\n\t{\n\t\tUMaterialInterface* PaneBase") == 1
				&& Count(Battle, "M_AirGlass.M_AirGlass") == 1, "its material asked for with the row on alone");
		Check(Count(Battle, "GetScalarParameterValue(TEXT(\"GlassEdition\")) - static_cast<float>(AirGlass::Edition)") == 1 && Count(Battle, "S.GlassOn = 0;") == 1, "missing or older: said, and the row off");
		Check(Count(Battle, "PaneMade->SetScalarParameterValue(TEXT(\"GlassVeilFar\"), static_cast<float>(PaneLook.Far));") == 1
				&& Count(Battle, "if (PaneMade->K2_GetScalarParameterValue(TEXT(\"GlassVeilFar\")) < 0.001f)") == 1 && Count(Battle, "TC_REBUILD=M_AirGlass") == 2,
			"its tint from afar given to the material with the rest; a material built before it said once, and taken as it is");
		Check(Count(Battle, "const bool bGlass = State && State->GlassOn == 1 && GlassInk && !AirGlass::StaysPainted(TCHAR_TO_UTF8(*Name), State->GlassNot);") == 1 && Count(Battle, "if (bGlass)\n\t{\n\t\tShapeKey += TEXT(\"|glass\");") == 1
				&& Count(Battle, "TakePanes(") == 2 && Count(Battle, "if (bGlass && AirParts::TakePanes(") == 1, "off: no shape keyed or opened");
		Check(Count(Battle, "AirGlass::LiningInsetM * U * Fit") == 1 && Count(Battle, "Shape.Points[Corner] - Shape.Normals[Corner] * Inset") == 1 && Count(Battle, "Into.Triangles.Append({ Three[0], Three[2], Three[1] });") == 1,
			"the lining turned to face in, a little inside its wall");
		Check(Count(Battle, "for (const int Triangle : Found.Turned)") == 1 && Count(Battle, "for (const int Point : Found.TurnedPoints)") == 1 && Count(Battle, "Shape.Points[K] / (U * Fit) + Middle / U;") == 1,
			"her men put right side out in the file's own metres");
		Check(Count(Battle, "Shape.Points[Point] += Shape.Normals[Point] * (AirGlass::LensLiftM * U * Fit);") == 1 && Count(Battle, "* AirGlass::LensKept);") == 3, "their goggles' glasses brought out and smoked as they are read");
		Check(Count(Battle, "if (GlassInk && Near->Panes.Triangles.Num() > 0)") == 1 && Count(Battle, "CreateMeshSection(7,") == 1 && Count(Battle, "CreateMeshSection(8,") == 1
				&& Count(Battle, "Made->bGlass = true;") == 1 && Count(Battle, "if (Made->bGlass)") == 1 && Count(Head, "bool bGlass = false;") == 1, "off: no section made, shown or hidden");
		Check(Count(Battle, "if (!State.IsValid() || State->GlassOn != 1 || !GlassInk)") == 1 && Count(Battle, "if (GlassInk)\n") == 1, "off: no light set, no shader warmed");
		Check(Count(Battle, "Shapes.Add(ShapeKey + TEXT(\"|far\"), MoveTemp(Away));") == 1
				&& Battle.find("if (bGlass && AirParts::TakePanes(") > Battle.find("Shapes.Add(ShapeKey + TEXT(\"|far\"), MoveTemp(Away));"), "opened only where there is a far shape too, whose glass stays painted");
	}

	std::printf("air_glass_test: %d failed\n", Bad);
	return Bad == 0 ? 0 : 1;
}
