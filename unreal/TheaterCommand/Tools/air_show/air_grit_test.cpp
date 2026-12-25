// Aircraft that look flown (the Battle rules card's "Aircraft that look flown", row flyPlaneGrit, AIR-SCENE.md item 124;
// Brian, 23 December 2026: "remember i want it to be gritty and dark not pristine unless they are hit"). Battle/AirGrit
// works out, from an aircraft file's own points, the dirt the game lays on each point's paint. Proved here on the game's
// own standard-C++ cores, over every aircraft file in Content/Models:
//
// - what a paint is to the dirt, for every paint name any file uses (a new name must be placed before it ships);
// - with the row off, or a law of noughts, nothing is laid: every mark changes nothing;
// - the marks are the same from one run to the next, within their bounds, and never on glass, men, lamps or blades;
// - a stain is no fainter where the file's own soot is stronger, and a rivet or a seam in a streak is stained with it;
// - undersides, corners and seams are dirtier than open upper skin, and panels stand a little apart in tone;
// - every aircraft comes out darker, none black, and its far shape as dark as its near one (nothing steps at 300 m);
// - each aircraft her own share of it (Brian, the same day: "dont have all the planes the same levels of dirty. i dont
//   want them all to look exactly the same"; and, of shares that went from fresh to very worn, "the bombers look to
//   dirty and mismatched now"): her number gives one of five; a squadron is one paint, share 0 (the dirt every aircraft
//   carried before there were shares, to the byte) its most worn and none dirtier, the freshest lighter by a
//   sixtieth to a seventh of her light; laid at the same strengths a share's dirt comes to share 0's over her coat,
//   and no two shares' streaks lie in the same places;
// - an earned colour is dirtied as the paint it covers;
// - the game's side (Campaign/CampaignMiniatures.cpp, Battle/AirBattle.cpp, the row and its ship line) from its source.
//
//   air_grit_test <Source/TheaterCommand> <Content>
//   air_grit_test --table <Content/Models>                     each file's figures
//   air_grit_test --shares <Content/Models> [Kind ...]         each file's figures under each share of the dirt
//   air_grit_test --dump <Content/Models> <Kind> near|far <out> [soot,film,lines,tone,marks[@share]] [shade strength]
//     writes the mesh's colours as the game paints them (three floats a point, linear light), for the pictures
//   air_grit_test --under <Content/Models> <Kind> near|far <places> <out> <law[@share]>
//     the dirt a marking takes at each place (three doubles in, three floats out), for the pictures' markings
//   (a law's share, after "@": 0 to 4, "1,1,1,1,1@3" or "@3"; none: share 0)

#include "Battle/AirGrit.h"
#include "Battle/AirLooks.h"
#include "Battle/AirUnitColours.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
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

	double Linear(uint8_t V)
	{
		const double C = V / 255.0;
		return C <= 0.04045 ? C / 12.92 : std::pow((C + 0.055) / 1.055, 2.4);
	}
	/** How bright a colour is to the eye, in linear light. */
	double Light(const AirUnitColours::Rgb& C) { return 0.2126 * Linear(C.R) + 0.7152 * Linear(C.G) + 0.0722 * Linear(C.B); }

	bool IsAircraft(const std::string& Text)
	{
		size_t At = Text.find("\"kind\"");
		if (At == std::string::npos) return false;
		At += 6;
		while (At < Text.size() && (Text[At] == ' ' || Text[At] == ':' || Text[At] == '\t')) ++At;
		return Text.compare(At, 10, "\"aircraft\"") == 0;
	}

	/** A mesh's colours as the game paints them with the row on (and the row flyPlaneShade at a strength; under 0, off). */
	std::vector<AirUnitColours::Rgb> Painted(const AirUnitColours::Model& M, bool bFar, const std::vector<AirGrit::Mark>* Grit)
	{
		std::vector<AirUnitColours::Rgb> Out = AirUnitColours::BaseColours(M, bFar);
		if (Grit)
		{
			for (size_t K = 0; K < Out.size() && K < Grit->size(); ++K) Out[K] = AirUnitColours::Gritted(M, Out[K], (*Grit)[K]);
		}
		return Out;
	}

	/** A law as the pictures ask for one: the game's own word (ParseLaw), and after an "@" the share an aircraft flies
	 * with ("1,1,1,1,1@3", "@2": Law::Own, 0 to AirGrit::OwnMany - 1). */
	bool LawAsked(const std::string& Text, AirGrit::Law& L, std::string& Why)
	{
		const size_t At = Text.find('@');
		if (!AirGrit::ParseLaw(Text.substr(0, At), L, Why)) return false;
		if (At == std::string::npos) return true;
		const std::string Own = Text.substr(At + 1);
		if (Own.size() != 1 || Own[0] < '0' || Own[0] >= '0' + AirGrit::OwnMany)
		{
			Why = "the share after @ is not a number from 0 to " + std::to_string(AirGrit::OwnMany - 1) + ": \"" + Own + "\"";
			return false;
		}
		L.Own = Own[0] - '0';
		return true;
	}

	int Dump(int Argc, char** Argv)
	{
		if (Argc < 6)
		{
			std::fprintf(stderr, "air_grit_test --dump <Content/Models> <Kind> near|far <out> [law[@share]] [shade strength]\n");
			return 2;
		}
		const std::string Models = Argv[2], Kind = Argv[3];
		const bool bFar = std::string(Argv[4]) == "far";
		std::string Text, Why;
		AirUnitColours::Model M;
		if (!ReadText(Models + "/" + Kind + ".json", Text) || !AirUnitColours::ReadModel(Text, Kind, M, Why))
		{
			std::fprintf(stderr, "%s does not read: %s\n", Kind.c_str(), Why.c_str());
			return 2;
		}
		AirGrit::Law L;
		bool bGrit = false;
		if (Argc > 6 && std::string(Argv[6]) != "off")
		{
			bGrit = true;
			if (!LawAsked(Argv[6], L, Why))
			{
				std::fprintf(stderr, "%s\n", Why.c_str());
				return 2;
			}
		}
		const double ShadeBy = Argc > 7 ? std::atof(Argv[7]) : 1.0;
		const std::vector<AirGrit::Mark> Grit = bGrit ? AirUnitColours::GritOf(M, bFar, L) : std::vector<AirGrit::Mark>();
		const std::vector<AirUnitColours::Rgb> Colours = Painted(M, bFar, bGrit ? &Grit : nullptr);
		const AirUnitColours::Mesh& Me = bFar ? M.Far : M.Near;
		std::vector<float> Out;
		Out.reserve(Colours.size() * 3);
		for (size_t K = 0; K < Colours.size(); ++K)
		{
			const double Kept = ShadeBy > 0.0 && Me.Shade.size() == Me.Count() ? AirLooks::ShadeKept(Me.Shade[K], ShadeBy) : 1.0;
			Out.push_back(static_cast<float>(Linear(Colours[K].R) * Kept));
			Out.push_back(static_cast<float>(Linear(Colours[K].G) * Kept));
			Out.push_back(static_cast<float>(Linear(Colours[K].B) * Kept));
		}
		std::ofstream File(Argv[5], std::ios::binary);
		File.write(reinterpret_cast<const char*>(Out.data()), static_cast<std::streamsize>(Out.size() * sizeof(float)));
		std::printf("%s %s: %zu points written to %s (%s)\n", Kind.c_str(), bFar ? "far" : "near", Colours.size(), Argv[5], bGrit ? "with the dirt" : "as today");
		return File ? 0 : 2;
	}
	/** --under: the dirt a marking takes at each of a list of places (three doubles a place, the file's metres), three
	 * floats a place: the whole soot, the dirt, the light kept. For the pictures' markings. */
	int UnderAt(int Argc, char** Argv)
	{
		if (Argc < 8)
		{
			std::fprintf(stderr, "air_grit_test --under <Content/Models> <Kind> near|far <places> <out> <law[@share]>\n");
			return 2;
		}
		const std::string Models = Argv[2], Kind = Argv[3];
		const bool bFar = std::string(Argv[4]) == "far";
		std::string Text, Why;
		AirUnitColours::Model M;
		AirGrit::Law L;
		if (!ReadText(Models + "/" + Kind + ".json", Text) || !AirUnitColours::ReadModel(Text, Kind, M, Why) || !LawAsked(Argv[7], L, Why))
		{
			std::fprintf(stderr, "%s: %s\n", Kind.c_str(), Why.c_str());
			return 2;
		}
		std::string Places;
		if (!ReadText(Argv[5], Places) || Places.size() % (3 * sizeof(double)) != 0)
		{
			std::fprintf(stderr, "%s is not three doubles a place\n", Argv[5]);
			return 2;
		}
		const AirGrit::Under Skin = AirUnitColours::UnderOf(M, bFar, AirUnitColours::GritOf(M, bFar, L), L);
		std::vector<float> Out;
		for (size_t K = 0; K + 3 * sizeof(double) <= Places.size(); K += 3 * sizeof(double))
		{
			double At[3];
			std::memcpy(At, Places.data() + K, sizeof(At));
			const AirGrit::Mark G = Skin.At(At[0], At[1], At[2]);
			Out.push_back(G.Soot);
			Out.push_back(G.Dirt);
			Out.push_back(G.Kept);
		}
		std::ofstream File(Argv[6], std::ios::binary);
		File.write(reinterpret_cast<const char*>(Out.data()), static_cast<std::streamsize>(Out.size() * sizeof(float)));
		return File ? 0 : 2;
	}
}


namespace
{
	using AirGrit::Law;
	using AirGrit::Mark;
	using AirGrit::Role;

	struct Loaded
	{
		std::string Kind;
		AirUnitColours::Model M;
		bool bNamed = false; // its file names its paints
	};

	/** Every aircraft file of Content/Models, by name. */
	bool LoadAll(const std::string& Models, std::vector<Loaded>& Out, std::string& Why)
	{
		std::vector<std::string> Names;
		std::error_code Ec;
		for (const auto& Entry : std::filesystem::directory_iterator(Models, Ec))
		{
			if (Entry.path().extension() == ".json") Names.push_back(Entry.path().stem().string());
		}
		std::sort(Names.begin(), Names.end());
		for (const std::string& Kind : Names)
		{
			std::string Text;
			if (!ReadText(Models + "/" + Kind + ".json", Text) || !IsAircraft(Text)) continue;
			Loaded L;
			L.Kind = Kind;
			L.bNamed = Text.find("\"paint_names\"") != std::string::npos;
			if (!AirUnitColours::ReadModel(Text, Kind, L.M, Why))
			{
				Why = Kind + ": " + Why;
				return false;
			}
			Out.push_back(std::move(L));
		}
		return true;
	}

	std::vector<Role> RolesOf(const AirUnitColours::Model& M)
	{
		std::vector<Role> Roles;
		for (const std::string& Name : M.PaintNames) Roles.push_back(AirGrit::RoleOf(Name.c_str()));
		return Roles;
	}
	Role RoleAt(const std::vector<Role>& Roles, int Paint)
	{
		return Paint >= 0 && static_cast<size_t>(Paint) < Roles.size() ? Roles[static_cast<size_t>(Paint)] : Role::Never;
	}
	/** The whole stain at a point: the file's own soot as the game has always laid it, with what the dirt adds. */
	double WholeStain(const Mark& M, int FileSoot)
	{
		const double Own = AirGrit::FileSootMost * std::clamp(FileSoot, 0, 100) / 100.0;
		return Own + (1.0 - Own) * static_cast<double>(M.Soot);
	}

	/** What a mesh's dirt comes to (for the table and the checks). */
	struct Figures
	{
		size_t Points = 0, Coat = 0, Lines = 0, Bits = 0, Never = 0, Sooted = 0;
		double CleanLight = 0.0, DirtyLight = 0.0; // the coat's mean light, as today and with the dirt
		double OwnStain = 0.0, WholeStain = 0.0;   // over the coat's points the file soots: the file's own, and with the dirt
		double DirtUp = 0.0, DirtDown = 0.0;       // the coat's mean film on what faces the sky and the ground
		double KeptLow = 1.0, KeptHigh = 0.0;
		double Darkest = 1.0;                      // the least share of its light a coat point keeps
		double Black = 0.0;                        // the share of the coat's points under a twentieth of their light
		double Shine = 0.0;                        // the coat's mean share of shine kept
		double SideLeft = 0.0, SideRight = 0.0;    // the light lost by the coat's skin that faces sideways, each side of her
		bool bNeverTouched = true, bInBounds = true;
		/** The cleaner side's loss over the dirtier's: 1 when both sides are as dirty, 0 when one is clean. */
		double SidesEven() const { return std::max(SideLeft, SideRight) > 0.0 ? std::min(SideLeft, SideRight) / std::max(SideLeft, SideRight) : 1.0; }
		double Ratio() const { return CleanLight > 0.0 ? DirtyLight / CleanLight : 1.0; }
	};
	Figures FiguresOf(const AirUnitColours::Model& M, bool bFar, const Law& L)
	{
		Figures F;
		const AirUnitColours::Mesh& Me = bFar ? M.Far : M.Near;
		const std::vector<Role> Roles = RolesOf(M);
		const std::vector<Mark> Grit = AirUnitColours::GritOf(M, bFar, L);
		const std::vector<AirUnitColours::Rgb> Clean = AirUnitColours::BaseColours(M, bFar);
		const std::vector<AirUnitColours::Rgb> Dirty = Painted(M, bFar, &Grit);
		F.Points = Me.Count();
		size_t Up = 0, Down = 0, Left = 0, Right = 0;
		for (size_t K = 0; K < Me.Count() && K < Grit.size(); ++K)
		{
			const Role Is = RoleAt(Roles, Me.Paints[K]);
			const Mark& G = Grit[K];
			if (!(G.Soot >= 0.0f && G.Soot <= 0.95f && G.Dirt >= 0.0f && G.Dirt <= static_cast<float>(AirGrit::DirtMost) && G.Kept >= static_cast<float>(AirGrit::KeptLeast) && G.Kept <= 1.0f)) F.bInBounds = false;
			if (Is == Role::Never)
			{
				++F.Never;
				if (!G.Clean() || Clean[K] != Dirty[K]) F.bNeverTouched = false;
				continue;
			}
			if (Is == Role::Seam || Is == Role::Rivet) ++F.Lines;
			if (Is == Role::Bit) ++F.Bits;
			if (Is != Role::Coat) continue;
			++F.Coat;
			const double Was = Light(Clean[K]), Now = Light(Dirty[K]);
			F.CleanLight += Was;
			F.DirtyLight += Now;
			if (Was > 0.0)
			{
				F.Darkest = std::min(F.Darkest, Now / Was);
				if (Now < 0.05 * Was) F.Black += 1.0;
			}
			const int Soot = Me.Soot.size() == Me.Count() ? Me.Soot[K] : 0;
			if (Soot > 0)
			{
				++F.Sooted;
				F.OwnStain += AirGrit::FileSootMost * std::min(Soot, 100) / 100.0;
				F.WholeStain += WholeStain(G, Soot);
			}
			const double FacingZ = Me.Facings.size() == Me.Points.size() ? Me.Facings[K * 3 + 2] : 0.0;
			if (FacingZ > 0.6) { F.DirtUp += G.Dirt; ++Up; }
			if (FacingZ < -0.6) { F.DirtDown += G.Dirt; ++Down; }
			const double FacingY = Me.Facings.size() == Me.Points.size() ? Me.Facings[K * 3 + 1] : 0.0;
			if (Was > 0.0 && std::fabs(FacingY) > 0.6)
			{
				if (Me.Points[K * 3 + 1] < 0.0) { F.SideLeft += 1.0 - Now / Was; ++Left; }
				else { F.SideRight += 1.0 - Now / Was; ++Right; }
			}
			F.KeptLow = std::min(F.KeptLow, static_cast<double>(G.Kept));
			F.KeptHigh = std::max(F.KeptHigh, static_cast<double>(G.Kept));
			F.Shine += AirGrit::ShineKept(G, Soot);
		}
		if (F.Coat > 0)
		{
			F.CleanLight /= static_cast<double>(F.Coat);
			F.DirtyLight /= static_cast<double>(F.Coat);
			F.Black /= static_cast<double>(F.Coat);
			F.Shine /= static_cast<double>(F.Coat);
		}
		if (F.Sooted > 0)
		{
			F.OwnStain /= static_cast<double>(F.Sooted);
			F.WholeStain /= static_cast<double>(F.Sooted);
		}
		if (Up > 0) F.DirtUp /= static_cast<double>(Up);
		if (Down > 0) F.DirtDown /= static_cast<double>(Down);
		if (Left > 0) F.SideLeft /= static_cast<double>(Left);
		if (Right > 0) F.SideRight /= static_cast<double>(Right);
		return F;
	}

	int Table(int Argc, char** Argv)
	{
		if (Argc < 3)
		{
			std::fprintf(stderr, "air_grit_test --table <Content/Models>\n");
			return 2;
		}
		std::vector<Loaded> All;
		std::string Why;
		if (!LoadAll(Argv[2], All, Why))
		{
			std::fprintf(stderr, "%s\n", Why.c_str());
			return 2;
		}
		std::printf("%-15s %-4s %7s %6s %6s %6s %6s  %5s %5s  %6s %6s  %5s %5s  %5s %5s %5s %5s\n", "file", "mesh", "points", "coat", "lines", "bits", "never",
			"light", "kept", "stain", "to", "up", "down", "least", "black", "shine", "marks");
		for (const Loaded& One : All)
		{
			for (const bool bFar : { false, true })
			{
				const Figures F = FiguresOf(One.M, bFar, Law());
				const std::vector<Mark> Grit = AirUnitColours::GritOf(One.M, bFar, Law());
				const AirGrit::Under Skin = AirUnitColours::UnderOf(One.M, bFar, Grit, Law());
				int Found = 0;
				for (const AirUnitColours::MarkPlace& P : One.M.Marks)
				{
					if (!P.Quad.empty()) continue;
					if (!Skin.At(P.At[0], P.At[1], P.At[2]).Clean()) ++Found;
				}
				std::printf("%-15s %-4s %7zu %6zu %6zu %6zu %6zu  %5.3f %5.2f  %6.3f %6.3f  %5.3f %5.3f  %5.2f %5.3f %5.2f %2d/%zu%s\n", One.Kind.c_str(), bFar ? "far" : "near", F.Points, F.Coat, F.Lines, F.Bits, F.Never,
					F.CleanLight, F.Ratio(), F.OwnStain, F.WholeStain, F.DirtUp, F.DirtDown, F.Darkest, F.Black, F.Shine, Found, One.M.Marks.size(), One.bNamed ? "" : "  (plain names)");
			}
		}
		return 0;
	}

	size_t Count(const std::string& Text, const std::string& What)
	{
		size_t N = 0;
		for (size_t At = Text.find(What); At != std::string::npos; At = Text.find(What, At + 1)) ++N;
		return N;
	}
	/** How far two shares' films go together over a mesh's coat, -1 to 1: 1 the same streaks at another strength, about
	 * 0 streaks that lie in places of their own (what the two have in common, a dirtier belly and corners, is left). */
	double FilmTogether(const AirUnitColours::Model& M, bool bFar, const std::vector<Mark>& A, const std::vector<Mark>& B)
	{
		const AirUnitColours::Mesh& Me = bFar ? M.Far : M.Near;
		const std::vector<Role> Roles = RolesOf(M);
		double N = 0.0, SA = 0.0, SB = 0.0, SAA = 0.0, SBB = 0.0, SAB = 0.0;
		for (size_t K = 0; K < Me.Count() && K < A.size() && K < B.size(); ++K)
		{
			if (RoleAt(Roles, Me.Paints[K]) != Role::Coat) continue;
			const double VA = A[K].Dirt, VB = B[K].Dirt;
			N += 1.0;
			SA += VA;
			SB += VB;
			SAA += VA * VA;
			SBB += VB * VB;
			SAB += VA * VB;
		}
		const double Var = (SAA - SA * SA / std::max(N, 1.0)) * (SBB - SB * SB / std::max(N, 1.0));
		return N > 1.0 && Var > 0.0 ? (SAB - SA * SB / N) / std::sqrt(Var) : 1.0;
	}

	/** What a shape's marks come to over her coat: the film a point carries and the light a point loses, each as the
	 * mean of her coat's points (what Lay evens a share by; OwnShares). */
	struct Came
	{
		double Dirt = 0.0, Lost = 0.0;
	};
	Came CameTo(const AirUnitColours::Model& M, bool bFar, const std::vector<Mark>& Marks)
	{
		Came Out;
		const AirUnitColours::Mesh& Me = bFar ? M.Far : M.Near;
		const std::vector<Role> Roles = RolesOf(M);
		size_t Coat = 0;
		for (size_t K = 0; K < Me.Count() && K < Marks.size(); ++K)
		{
			if (RoleAt(Roles, Me.Paints[K]) != Role::Coat) continue;
			Out.Dirt += Marks[K].Dirt;
			Out.Lost += 1.0 - Marks[K].Kept;
			++Coat;
		}
		if (Coat > 0)
		{
			Out.Dirt /= static_cast<double>(Coat);
			Out.Lost /= static_cast<double>(Coat);
		}
		return Out;
	}

	/** --shares: each aircraft's coat under each share of the dirt (AirGrit::Shares): the light it keeps close and far,
	 * its darkest point, its shine, how even its two sides are and how far its film goes with share 0's. */
	int SharesTable(int Argc, char** Argv)
	{
		if (Argc < 3)
		{
			std::fprintf(stderr, "air_grit_test --shares <Content/Models> [@soot,film,lines,tone,marks | @shipped] [Kind ...]\n");
			return 2;
		}
		std::vector<Loaded> All;
		std::string Why;
		if (!LoadAll(Argv[2], All, Why))
		{
			std::fprintf(stderr, "%s\n", Why.c_str());
			return 2;
		}
		// (the strengths the shares are laid at: as built, unless "@0.7,0.7" or "@shipped" asks another)
		Law At;
		int From = 3;
		if (Argc > 3 && Argv[3][0] == '@')
		{
			From = 4;
			if (std::string(Argv[3]) == "@shipped") At = AirGrit::Shipped();
			else if (!AirGrit::ParseLaw(Argv[3] + 1, At, Why))
			{
				std::fprintf(stderr, "%s\n", Why.c_str());
				return 2;
			}
		}
		std::printf("%-15s %5s  %5s %5s  %5s %6s %5s  %5s %5s\n", "file", "share", "kept", "far", "least", "black", "shine", "sides", "with0");
		for (const Loaded& One : All)
		{
			bool bAsked = Argc == From;
			for (int K = From; K < Argc; ++K) bAsked = bAsked || One.Kind == Argv[K];
			if (!bAsked) continue;
			const std::vector<Mark> First = AirUnitColours::GritOf(One.M, false, At);
			for (int Own = 0; Own < AirGrit::OwnMany; ++Own)
			{
				Law L = At;
				L.Own = Own;
				const Figures Near = FiguresOf(One.M, false, L), Far = FiguresOf(One.M, true, L);
				std::printf("%-15s %5d  %5.2f %5.2f  %5.2f %6.4f %5.2f  %5.2f %5.2f\n", One.Kind.c_str(), Own, Near.Ratio(), Far.Ratio(), std::min(Near.Darkest, Far.Darkest), std::max(Near.Black, Far.Black), Near.Shine,
					std::min(Near.SidesEven(), Far.SidesEven()), FilmTogether(One.M, false, First, AirUnitColours::GritOf(One.M, false, L)));
			}
		}
		return 0;
	}

	std::string Listed(const std::vector<std::string>& Names)
	{
		std::string Out;
		for (const std::string& N : Names) Out += (Out.empty() ? "" : ", ") + N;
		return Out;
	}
	bool Same(const std::vector<Mark>& A, const std::vector<Mark>& B)
	{
		return A.size() == B.size() && (A.empty() || std::memcmp(A.data(), B.data(), A.size() * sizeof(Mark)) == 0);
	}

	/** A made-up shape for the laws' own checks: points wherever asked, each with a paint of the plain build's
	 * (0 the coat, 5 glass, 7 steel, 10 a line; 18 a rivet, added here). */
	struct Made
	{
		std::vector<double> Points, Facings;
		std::vector<int> Paints, Soot, Wear;
		std::vector<float> Shade;
		std::vector<Role> Roles;
		Made()
		{
			for (const std::string& Name : AirGrit::PlainNames()) Roles.push_back(AirGrit::RoleOf(Name.c_str()));
			Roles.push_back(AirGrit::RoleOf("rivet"));
		}
		size_t Add(double X, double Y, double Z, int Paint, int FileSoot = 0, double FacingZ = 0.0, int Worn = 0, float Shaded = 1.0f)
		{
			Points.insert(Points.end(), { X, Y, Z });
			Facings.insert(Facings.end(), { FacingZ == 0.0 ? 0.0 : 0.0, FacingZ == 0.0 ? 1.0 : 0.0, FacingZ });
			Paints.push_back(Paint);
			Soot.push_back(FileSoot);
			Wear.push_back(Worn);
			Shade.push_back(Shaded);
			return Paints.size() - 1;
		}
		AirGrit::Shape Shape() const
		{
			AirGrit::Shape S;
			S.Points = Points.data();
			S.Facings = Facings.data();
			S.Paints = Paints.data();
			S.Soot = Soot.data();
			S.Wear = Wear.data();
			S.Shade = Shade.data();
			S.Count = Paints.size();
			return S;
		}
		std::vector<Mark> Lay(const Law& L = Law()) const { return AirGrit::Lay(Shape(), Roles, L); }
	};
	constexpr int PCoat = 0, PGlass = 5, PSteel = 7, PLine = 10, PRivet = 18;
	/** Share 0's marks on every aircraft file, close and far, as one number (OwnShares): what the dirt was on 23 December
	 * 2026 before there were shares. It moves when the dirt itself or an aircraft's file is changed: then it is set again
	 * here, with the change that moved it. (6a3d20807503b9d6 until eleven files' crews were set inside their skin that day,
	 * Tools/men_inside.py, AIR-SCENE.md item 126: over the files before, the same dirt still gives it; 1ba728b8ab53f1b3 until the SM.79's new
	 * cabin of 24 December, item 132: with her file before, the same dirt still gives that; 0c58fa393badbe03 until the eight aircraft
	 * of the small countries that day, Battle/NationKit.h: without their files, the same dirt still gives that.) */
	constexpr uint64_t Share0Sum = 0xf5db6f846ff4a5c9ull;

	void PaintsPlaced(const std::vector<Loaded>& All)
	{
		std::printf("What each paint is to the dirt\n");
		const std::vector<std::string>& Plain = AirGrit::PlainNames();
		const Role Want[18] = { Role::Coat, Role::Coat, Role::Coat, Role::Coat, Role::Coat, Role::Never, Role::Coat, Role::Bit, Role::Never,
			Role::Never, Role::Seam, Role::Never, Role::Never, Role::Bit, Role::Bit, Role::Coat, Role::Coat, Role::Never };
		bool bPlain = Plain.size() == 18;
		for (size_t K = 0; K < Plain.size() && K < 18; ++K) bPlain = bPlain && AirGrit::RoleOf(Plain[K].c_str()) == Want[K] && AirGrit::Placed(Plain[K].c_str());
		Check(bPlain, "the plain build's eighteen paints: the coat's eight take the dirt as skin, its scribed line as a seam, steel, legs and bombs as fittings; glass, tyres, blades, soot, engines and glints never");
		Check(AirGrit::RoleOf(nullptr) == Role::Never && AirGrit::RoleOf("no such paint") == Role::Never && !AirGrit::Placed("no such paint") && !AirGrit::Placed(nullptr)
				&& AirGrit::RoleOf("rivet") == Role::Rivet && AirGrit::RoleOf("seam_under") == Role::Seam && AirGrit::RoleOf("glass") == Role::Never && AirGrit::Placed("glass"),
			"a name not known is never dirtied, and is told apart from one placed as never");
		std::set<std::string> Unplaced;
		std::vector<std::string> NoCoat, OddNames;
		size_t Named = 0;
		for (const Loaded& One : All)
		{
			if (One.bNamed) ++Named;
			else if (One.M.PaintNames != Plain) OddNames.push_back(One.Kind);
			for (const std::string& Name : One.M.PaintNames)
			{
				if (!AirGrit::Placed(Name.c_str())) Unplaced.insert(One.Kind + ":" + Name);
			}
			for (const bool bFar : { false, true })
			{
				const Figures F = FiguresOf(One.M, bFar, Law());
				if (F.Coat * 10 < F.Points || F.Coat < 1000 || F.Never == 0) NoCoat.push_back(One.Kind + (bFar ? " far" : " near"));
			}
		}
		Check(All.size() >= 41, "every aircraft file of Content/Models is read", std::to_string(All.size()) + " files, " + std::to_string(Named) + " naming their paints");
		Check(Unplaced.empty(), "every paint name of every aircraft file has its place (a new paint is placed in Battle/AirGrit.cpp before it ships)", Listed(std::vector<std::string>(Unplaced.begin(), Unplaced.end())));
		Check(OddNames.empty(), "a file that names no paints is read by the plain build's eighteen", Listed(OddNames));
		Check(NoCoat.empty(), "on every shape the coat is a tenth of the points and more, a thousand at least, and some points are never dirtied (glass, men, blades)", Listed(NoCoat));
		// (the aircraft the row leaves alone: the new B-17 of the row flyB17New, who carries her dirt on painted sheets of her
		// own; the Mac update manager, 23 December 2026: on the joined tree she goes through the same build of the
		// miniatures, and her far shape and her marks would be dirtied twice)
		Check(AirGrit::OwnPaint("Hull/B17New:USA") && AirGrit::OwnPaint("Hull/B17New") && AirGrit::OwnPaint("B17New:USA") && AirGrit::OwnPaint("B17New")
				&& !AirGrit::OwnPaint("B17Fine:USA") && !AirGrit::OwnPaint("B17:USA") && !AirGrit::OwnPaint("B17NewFine:USA") && !AirGrit::OwnPaint("MustangBare:USA")
				&& !AirGrit::OwnPaint("Fighter:GER") && !AirGrit::OwnPaint("") && !AirGrit::OwnPaint(":USA") && !AirGrit::OwnPaint("Mustang:Hull/B17New"),
			"the new B-17 is left alone, by her file's name with or without her nation after it (Hull/B17New, B17New); the older B-17s and every other name are not");
		std::vector<std::string> Own;
		for (const Loaded& One : All)
		{
			if (AirGrit::OwnPaint(One.Kind) || AirGrit::OwnPaint(One.Kind + ":USA")) Own.push_back(One.Kind);
		}
		Check(Own.empty(), "none of this folder's aircraft files is left out of the dirt", Listed(Own));
	}

	void LawsRead()
	{
		std::printf("The strengths\n");
		Law L;
		std::string Why;
		bool bOk = AirGrit::ParseLaw("", L, Why) && L == Law();
		bOk = bOk && AirGrit::ParseLaw("1.3,,0.5", L, Why) && L.Soot == 1.3 && L.Film == 1.0 && L.Lines == 0.5 && L.Tone == 1.0 && L.Marks == 1.0;
		bOk = bOk && AirGrit::ParseLaw(" 0 , 2 ,,, 0.25", L, Why) && L.Soot == 0.0 && L.Film == 2.0 && L.Lines == 0.5 && L.Marks == 0.25;
		Check(bOk, "-TheaterAirPlaneGritLook= reads soot,film,lines,tone,marks, each optional");
		Law Kept = L;
		const bool bRefused = !AirGrit::ParseLaw("1,2.5", L, Why) && L == Kept && Why.find("film") != std::string::npos && !AirGrit::ParseLaw("x", L, Why) && L == Kept
			&& !AirGrit::ParseLaw("1,1,-0.1", L, Why) && L == Kept && Why.find("lines") != std::string::npos && !AirGrit::ParseLaw("nan", L, Why) && L == Kept;
		Check(bRefused, "a strength that is not a number from 0 to 2 is refused, says which, and changes nothing");
		std::set<int> Keys;
		for (int A = 0; A < 3; ++A) for (int B = 0; B < 3; ++B) for (int C = 0; C < 3; ++C) for (int D = 0; D < 3; ++D) for (int E = 0; E < 3; ++E)
		{
			Law One;
			One.Soot = A;
			One.Film = B;
			One.Lines = C;
			One.Tone = D;
			One.Marks = E;
			Keys.insert(AirGrit::KeyOf(One));
		}
		Law Near;
		Near.Film = 1.05;
		Check(Keys.size() == 243 && AirGrit::KeyOf(Law()) == 57928100 && AirGrit::KeyOf(Near) != AirGrit::KeyOf(Law()),
			"strengths that differ by a twentieth give a shape a key of its own (as built: |grit57928100)", std::to_string(AirGrit::KeyOf(Law())));
	}

	void NothingLaid(const std::vector<Loaded>& All)
	{
		std::printf("Off, or strengths of nought\n");
		Law None;
		None.Soot = None.Film = None.Lines = None.Tone = None.Marks = 0.0;
		std::vector<std::string> Laid, Painted2, Skin;
		for (const Loaded& One : All)
		{
			for (const bool bFar : { false, true })
			{
				const std::vector<Mark> Grit = AirUnitColours::GritOf(One.M, bFar, None);
				bool bClean = Grit.size() == (bFar ? One.M.Far : One.M.Near).Count();
				for (const Mark& G : Grit) bClean = bClean && G.Clean();
				if (!bClean) Laid.push_back(One.Kind);
				if (Painted(One.M, bFar, &Grit) != AirUnitColours::BaseColours(One.M, bFar)) Painted2.push_back(One.Kind);
				if (!AirUnitColours::UnderOf(One.M, bFar, AirUnitColours::GritOf(One.M, bFar, Law()), None).Empty()) Skin.push_back(One.Kind);
			}
		}
		Check(Laid.empty(), "strengths of nought lay a clean mark on every point of every shape", Listed(Laid));
		Check(Painted2.empty(), "and every point is painted as today, to the byte", Listed(Painted2));
		Check(Skin.empty(), "with the markings' strength at nought no marking takes any dirt", Listed(Skin));
		float Ink[3] = { 0.8f, 0.31f, 0.02f };
		const float Was[3] = { Ink[0], Ink[1], Ink[2] };
		AirGrit::Paint(Mark(), AirGrit::SootRgb, Ink);
		AirGrit::Dull(None, Ink);
		Check(std::memcmp(Ink, Was, sizeof(Ink)) == 0 && AirGrit::ShineKept(Mark(), 0) == 1.0, "a clean mark and a dulling of nought change no colour, and no shine is lost");
		AirUnitColours::Rgb C{ 200, 120, 40 };
		Check(!All.empty() && AirUnitColours::Gritted(All.front().M, C, Mark()) == C, "a clean mark leaves an earned colour as it is");
	}

	void MarksSound(const std::vector<Loaded>& All)
	{
		std::printf("The marks\n");
		Law Most;
		Most.Soot = Most.Film = Most.Lines = Most.Tone = Most.Marks = AirGrit::LawMost;
		std::vector<std::string> Differ, Out, Touched, Bare;
		for (const Loaded& One : All)
		{
			for (const bool bFar : { false, true })
			{
				const std::string Name = One.Kind + (bFar ? " far" : " near");
				if (!Same(AirUnitColours::GritOf(One.M, bFar, Law()), AirUnitColours::GritOf(One.M, bFar, Law()))) Differ.push_back(Name);
				for (const Law& L : { Law(), Most })
				{
					const Figures F = FiguresOf(One.M, bFar, L);
					if (!F.bInBounds) Out.push_back(Name);
					if (!F.bNeverTouched) Touched.push_back(Name);
				}
				// (every point of the coat has some film and has lost some light)
				const AirUnitColours::Mesh& Me = bFar ? One.M.Far : One.M.Near;
				const std::vector<Role> Roles = RolesOf(One.M);
				const std::vector<Mark> Grit = AirUnitColours::GritOf(One.M, bFar, Law());
				bool bAll = true;
				for (size_t K = 0; K < Me.Count(); ++K)
				{
					if (RoleAt(Roles, Me.Paints[K]) == Role::Coat) bAll = bAll && Grit[K].Dirt > 0.0f && Grit[K].Kept < 1.0f;
				}
				if (!bAll) Bare.push_back(Name);
			}
		}
		Check(Differ.empty(), "worked out twice, a shape's marks are the same to the byte", Listed(Differ));
		Check(Out.empty(), "every mark within its bounds, as built and at twice the strength (soot to 0.95, dirt to 0.72, light kept from 0.70)", Listed(Out));
		Check(Touched.empty(), "glass, men, lamps, tyres, blades, engines and torn metal are never marked and keep their colour to the byte", Listed(Touched));
		Check(Bare.empty(), "no point of any coat is left as new: each has some film and has lost some light", Listed(Bare));
	}

	void Stains(const std::vector<Loaded>& All)
	{
		std::printf("The stains\n");
		{
			// (one place, the file's soot rising)
			Made S;
			const int Rising[] = { 0, 1, 2, 3, 5, 8, 12, 20, 35, 60, 100 };
			for (const int Soot : Rising) S.Add(3.1, 0.4, 0.2, PCoat, Soot);
			const std::vector<Mark> G = S.Lay();
			bool bRising = G[0].Soot == 0.0f;
			for (size_t K = 1; K < G.size(); ++K) bRising = bRising && WholeStain(G[K], Rising[K]) >= WholeStain(G[K - 1], Rising[K - 1]) - 1e-6;
			Check(bRising, "at one place a stain is no fainter where the file's own soot is stronger, and nothing where it has none");
		}
		{
			// (the file's faintest stain, 2 of 100, along twenty metres of skin: in streaks, brought up five times and more)
			Made S;
			for (int K = 0; K < 400; ++K) S.Add(K * 0.05, 0.37, 0.11, PCoat, 2);
			const std::vector<Mark> G = S.Lay();
			double Low = 1.0, High = 0.0;
			for (const Mark& M : G)
			{
				Low = std::min(Low, WholeStain(M, 2));
				High = std::max(High, WholeStain(M, 2));
			}
			const double Own = AirGrit::FileSootMost * 0.02, Full = AirGrit::StainMost * (1.0 - std::exp(-2.0 / AirGrit::StainKnee));
			char Text[160];
			std::snprintf(Text, sizeof(Text), "the file's own lays %.3f of the way to soot; now %.3f between streaks to %.3f at a streak's heart", Own, Low, High);
			Check(Low >= AirGrit::StainLow * Full - 1e-6 && Low <= AirGrit::StainLow * Full + 0.02 && High <= Full + 1e-6 && High >= 0.9 * Full && Low >= 4.5 * Own && High >= 15.0 * Own,
				"a faint stain is brought up to where it is seen, in streaks", Text);
			Made Strong;
			for (int K = 0; K < 400; ++K) Strong.Add(K * 0.05, 0.37, 0.11, PCoat, 100);
			double Most = 0.0, Least = 1.0;
			for (const Mark& M : Strong.Lay())
			{
				Most = std::max(Most, WholeStain(M, 100));
				Least = std::min(Least, WholeStain(M, 100));
			}
			Check(Least >= AirGrit::FileSootMost - 1e-6 && Most <= AirGrit::StainMost + 1e-6 && Most > AirGrit::FileSootMost, "a strong stain is taken a little further and never back");
		}
		{
			// (a rivet, a seam and a fitting in a streak; a rivet out of the skin's reach)
			Made S;
			const size_t Skin = S.Add(0.0, 0.0, 0.0, PCoat, 50);
			const size_t Rivet = S.Add(0.05, 0.0, 0.0, PRivet), Seam = S.Add(0.0, 0.10, 0.0, PLine), Bit = S.Add(0.0, 0.0, 0.10, PSteel), Glass = S.Add(0.02, 0.0, 0.0, PGlass);
			const size_t Away = S.Add(1.0, 0.0, 0.0, PRivet);
			const std::vector<Mark> G = S.Lay();
			const double Whole = WholeStain(G[Skin], 50);
			Check(Whole >= 0.5 * AirGrit::FileSootMost - 1e-6 && std::fabs(G[Rivet].Soot - Whole) < 1e-6 && std::fabs(G[Seam].Soot - Whole) < 1e-6 && std::fabs(G[Bit].Soot - AirGrit::BitShare * Whole) < 1e-6
					&& G[Away].Soot == 0.0f && G[Glass].Clean(),
				"a rivet and a seam in a streak are stained as the skin they lie on, a fitting most of the way, the glass beside them not at all, a rivet out of reach not");
		}
		// (over the real files: the coat's sooted points, the file's own against what is laid)
		std::vector<std::string> Faint;
		size_t Sooted = 0;
		for (const Loaded& One : All)
		{
			for (const bool bFar : { false, true })
			{
				const Figures F = FiguresOf(One.M, bFar, Law());
				if (F.Sooted == 0) continue;
				++Sooted;
				if ((F.WholeStain < 2.0 * F.OwnStain && F.WholeStain < 0.30) || F.WholeStain < 0.15 || F.WholeStain > 0.45) Faint.push_back(One.Kind + (bFar ? " far" : " near"));
			}
		}
		Check(Faint.empty() && Sooted >= 70, "on every shape that carries stains they are laid at least twice as strong as today (or a third of the way to soot, where an old file's were strong already), 0.15 to 0.45 on the average",
			Faint.empty() ? std::to_string(Sooted) + " shapes" : Listed(Faint));
	}

	void Film()
	{
		std::printf("The film, the seams and the panels\n");
		{
			Made S;
			const size_t Side = S.Add(2.0, 0.3, 0.1, PCoat), Down = S.Add(2.0, 0.3, 0.1, PCoat, 0, -1.0), Up = S.Add(2.0, 0.3, 0.1, PCoat, 0, 1.0);
			const size_t Corner = S.Add(2.0, 0.3, 0.1, PCoat, 0, 0.0, 0, 0.7f), Walked = S.Add(2.0, 0.3, 0.1, PCoat, 0, 1.0, 100), WornSide = S.Add(2.0, 0.3, 0.1, PCoat, 0, 0.0, 100);
			const size_t Seam = S.Add(2.0, 0.3, 0.1, PLine), Rivet = S.Add(2.0, 0.3, 0.1, PRivet), Bit = S.Add(2.0, 0.3, 0.1, PSteel);
			const std::vector<Mark> G = S.Lay();
			Check(G[Side].Dirt > 0.0f && G[Down].Dirt > G[Side].Dirt && G[Up].Dirt == G[Side].Dirt && G[Corner].Dirt > G[Side].Dirt && G[Walked].Dirt > G[Up].Dirt && G[WornSide].Dirt == G[Side].Dirt,
				"at one place the film is thicker on what faces the ground, in a corner, and where crews walk on worn paint");
			Check(G[Seam].Dirt > G[Rivet].Dirt && G[Rivet].Dirt > G[Side].Dirt && G[Bit].Dirt < G[Side].Dirt && G[Bit].Dirt > 0.0f,
				"where dirt has gathered in the lines a seam holds the most, a rivet more than the skin round it, a fitting less");
			Check(G[Seam].Kept == G[Side].Kept && G[Bit].Kept > G[Side].Kept - 1e-6f && G[Bit].Kept < 1.0f, "a seam keeps its panel's light; a fitting loses a little and is of no panel");
		}
		{
			// (streaks run fore and aft: the film changes far more from side to side than along her)
			double Along = 0.0, Across = 0.0;
			double Low = 1.0, High = 0.0, Mean = 0.0;
			size_t N = 0;
			for (int Line = 0; Line < 12; ++Line)
			{
				Made A, B;
				for (int K = 0; K < 200; ++K)
				{
					A.Add(K * 0.05, Line * 0.83 + 0.1, 0.2, PCoat);
					B.Add(Line * 0.83 + 0.1, K * 0.05, 0.2, PCoat);
				}
				const std::vector<Mark> GA = A.Lay(), GB = B.Lay();
				for (size_t K = 1; K < GA.size(); ++K)
				{
					Along += std::fabs(GA[K].Dirt - GA[K - 1].Dirt);
					Across += std::fabs(GB[K].Dirt - GB[K - 1].Dirt);
				}
				for (const Mark& M : GA)
				{
					Low = std::min(Low, static_cast<double>(M.Dirt));
					High = std::max(High, static_cast<double>(M.Dirt));
					Mean += M.Dirt;
					++N;
				}
			}
			Mean /= static_cast<double>(N);
			char Text[160];
			std::snprintf(Text, sizeof(Text), "from %.2f to %.2f of the way to the grime, %.2f on the average; %.1f times as uneven across as along", Low, High, Mean, Across / Along);
			// (eight times: dirt runs back with the air, so a fin a metre and a bit from front to back is streaked along its
			// chord and not blotched across it; with streaks 1.8 m long this was 6.7 and the fins were patched)
			Check(Across > 8.0 * Along && Low < 0.16 && Low > 0.08 && High > 0.50 && High <= AirGrit::DirtMost && Mean > 0.25 && Mean < 0.42, "the film lies in long streaks fore and aft, clean skin between them", Text);
		}
		{
			// (the dirt in a line is not laid evenly from end to end, which reads as a grid drawn on a pale skin: it
			// fades out in places and gathers in others)
			Made S;
			const int Places = 600;
			std::vector<std::pair<size_t, size_t>> Pairs;
			for (int K = 0; K < Places; ++K)
			{
				const double X = K * 0.11, Y = 0.3 + (K % 7) * 0.9, Z = 0.1 + (K % 5) * 0.7;
				const size_t Skin = S.Add(X, Y, Z, PCoat);
				Pairs.emplace_back(Skin, S.Add(X, Y, Z, PLine));
			}
			const std::vector<Mark> G = S.Lay();
			int None = 0, Gathered = 0;
			double Most = 0.0, Sum = 0.0;
			for (const std::pair<size_t, size_t>& Pair : Pairs)
			{
				const double Extra = static_cast<double>(G[Pair.second].Dirt) - static_cast<double>(G[Pair.first].Dirt);
				if (Extra < 0.01) ++None;
				if (Extra > 1.3 * AirGrit::SeamDirt) ++Gathered;
				Most = std::max(Most, Extra);
				Sum += Extra;
			}
			char Text[160];
			std::snprintf(Text, sizeof(Text), "of %d places along seams %d carry no more dirt than the skin, %d much more; %.2f on the average, %.2f at the most", Places, None, Gathered, Sum / Places, Most);
			Check(None * 100 >= Places * 3 && None * 100 <= Places * 35 && Gathered * 100 >= Places * 5 && Most <= AirGrit::BlotMost * AirGrit::SeamDirt + 1e-6
					&& Sum / Places > 0.4 * AirGrit::SeamDirt && Sum / Places < 1.1 * AirGrit::SeamDirt && AirGrit::SeamDirt <= 0.20 && AirGrit::RivetDirt <= 0.08,
				"the dirt in a seam is light, fades out in places and gathers in others: no grid drawn on a pale skin", Text);
		}
		{
			// (panels: one tone a panel, a spread of tones across them)
			Made S;
			const size_t A = S.Add(0.10, 0.10, 0.10, PCoat), B = S.Add(0.60, 0.50, 0.40, PCoat);
			for (int K = 0; K < 400; ++K) S.Add(K * 0.19, 0.1, 0.1, PCoat);
			const std::vector<Mark> G = S.Lay();
			std::set<float> Tones;
			float Low = 1.0f, High = 0.0f;
			for (size_t K = 2; K < G.size(); ++K)
			{
				Tones.insert(G[K].Kept);
				Low = std::min(Low, G[K].Kept);
				High = std::max(High, G[K].Kept);
			}
			char Text[120];
			std::snprintf(Text, sizeof(Text), "%zu tones over 76 m of skin, light kept from %.2f to %.2f", Tones.size(), Low, High);
			Check(G[A].Kept == G[B].Kept && Tones.size() >= 60 && Tones.size() <= 110 && High <= 1.0f - static_cast<float>(AirGrit::ToneDull) + 1e-6f && High - Low > 0.18f && Low >= static_cast<float>(AirGrit::KeptLeast),
				"a panel is of one tone and the panels stand up to a fifth apart", Text);
		}
	}

	void EveryAircraft(const std::vector<Loaded>& All)
	{
		std::printf("Every aircraft, close and far\n");
		std::vector<std::string> Light2, Black, Apart, Shine;
		double Least = 1.0, Most = 0.0;
		for (const Loaded& One : All)
		{
			const Figures Near = FiguresOf(One.M, false, Law()), Far = FiguresOf(One.M, true, Law());
			for (const Figures* F : { &Near, &Far })
			{
				const bool bNight = F->CleanLight < 0.08; // (a night bomber's black has little left to lose)
				if (F->Ratio() < (bNight ? 0.60 : 0.40) || F->Ratio() > (bNight ? 0.93 : 0.60)) Light2.push_back(One.Kind);
				if (F->Black > 0.0 || F->Darkest < 0.08) Black.push_back(One.Kind);
				if (F->Shine < 0.40 || F->Shine > 0.70) Shine.push_back(One.Kind);
				if (!bNight)
				{
					Least = std::min(Least, F->Ratio());
					Most = std::max(Most, F->Ratio());
				}
			}
			if (std::fabs(Near.Ratio() - Far.Ratio()) > 0.08) Apart.push_back(One.Kind);
		}
		char Text[160];
		std::snprintf(Text, sizeof(Text), "day finishes keep %.2f to %.2f of their coat's light", Least, Most);
		Check(Light2.empty(), "every aircraft's coat is darker by about half (a night bomber's black by a quarter at most), none by more than six tenths", Light2.empty() ? Text : Listed(Light2));
		Check(Black.empty(), "no point of any coat goes black: the darkest keeps a twelfth of its light and more", Listed(Black));
		Check(Apart.empty(), "her far shape is as dark as her near one (nothing steps as she crosses 300 m)", Listed(Apart));
		Check(Shine.empty(), "dirt is matt: a coat keeps four to seven tenths of its shine on the average", Listed(Shine));
		const bool bShine = AirGrit::ShineKept(Mark(), 100) > 0.27 && AirGrit::ShineKept(Mark(), 100) < 0.29 && AirGrit::ShineKept(Mark{ 0.95f, 0.72f, 0.7f }, 100) == AirGrit::ShineLeast
			&& AirGrit::ShineKept(Mark{ 0.0f, 0.3f, 0.9f }, 0) < AirGrit::ShineKept(Mark{ 0.0f, 0.1f, 0.9f }, 0) && AirGrit::ShineKept(Mark{ 0.3f, 0.0f, 1.0f }, 0) < AirGrit::ShineKept(Mark{ 0.1f, 0.0f, 1.0f }, 0);
		Check(bShine, "the more soot and grime on a point the less of its shine it keeps, never under a twelfth");
	}

	/** Each aircraft her own share of the dirt (Brian, 23 December 2026: "dont have all the planes the same levels of
	 * dirty. i dont want them all to look exactly the same"). */
	void OwnShares(const std::vector<Loaded>& All)
	{
		std::printf("Each aircraft her own share of it\n");
		// Which share an aircraft flies with.
		{
			bool bOk = true;
			for (int Many = -1; Many <= AirGrit::OwnMany + 2; ++Many)
			{
				const int Of = std::clamp(Many, 1, AirGrit::OwnMany);
				for (int Key = -40; Key < 400; ++Key)
				{
					const int Own = AirGrit::OwnOf(Key, Many);
					bOk = bOk && Own >= 0 && Own < Of && (Of == 1 || Own != AirGrit::OwnOf(Key + 1, Many));
					std::set<int> Row;
					for (int K = 0; K < Of; ++K) Row.insert(AirGrit::OwnOf(Key + K, Many));
					bOk = bOk && static_cast<int>(Row.size()) == Of;
				}
			}
			Check(bOk && AirGrit::OwnOf(7) == AirGrit::OwnOf(7, AirGrit::OwnMany) && AirGrit::OwnOf(0) == 0,
				"an aircraft's number gives her share: two numbered one after the other never the same, any five in a row all five; asked for one share, every aircraft flies share 0");
		}
		// A share is a shape of its own, and share 0 the shape the type had before there were shares.
		{
			std::set<int> Keys;
			for (int Own = 0; Own < AirGrit::OwnMany; ++Own)
			{
				for (int A = 0; A < 3; ++A) for (int B = 0; B < 3; ++B) for (int C = 0; C < 3; ++C) for (int D = 0; D < 3; ++D) for (int E = 0; E < 3; ++E)
				{
					Law One;
					One.Soot = A;
					One.Film = B;
					One.Lines = C;
					One.Tone = D;
					One.Marks = E;
					One.Own = Own;
					Keys.insert(AirGrit::KeyOf(One));
				}
			}
			Law Most, Past, Under0, Third;
			Most.Soot = Most.Film = Most.Lines = Most.Tone = Most.Marks = AirGrit::LawMost;
			Most.Own = AirGrit::OwnMany - 1;
			Past.Own = AirGrit::OwnMany;
			Under0.Own = -1;
			Third.Own = 3;
			Check(Keys.size() == 243u * AirGrit::OwnMany && AirGrit::KeyOf(Most) > 0 && AirGrit::KeyOf(Law()) == 57928100 && AirGrit::KeyOf(Third) == 57928100 + 3 * 115856201
					&& AirGrit::KeyOf(Past) == AirGrit::KeyOf(Law()) && AirGrit::KeyOf(Under0) == AirGrit::KeyOf(Law()) && !(Third == Law()),
				"each share gives a shape a key of its own, share 0 the key it had before (|grit57928100); a share out of range is share 0", std::to_string(AirGrit::KeyOf(Third)));
		}
		// The shares as they are laid, and share 0 as built.
		{
			Law Asked;
			Asked.Soot = 0.5;
			Asked.Film = 1.5;
			Asked.Marks = 0.25;
			bool bOk = AirGrit::Shared(Asked) == Asked;
			for (int Own = 0; Own < AirGrit::OwnMany; ++Own)
			{
				Asked.Own = Own;
				const Law Is = AirGrit::Shared(Asked);
				const AirGrit::Share& By = AirGrit::Shares[Own];
				bOk = bOk && Is.Soot == 0.5 * By.Soot && Is.Film == 1.5 * By.Film && Is.Lines == By.Lines && Is.Tone == By.Tone && Is.Marks == 0.25 && Is.Own == Own;
				bOk = bOk && By.Soot >= 0.5 && By.Film >= 0.5 && By.Lines >= 0.5 && By.Tone >= 0.5 && By.Soot <= 1.0 && By.Film <= 1.0 && By.Lines <= 1.0 && By.Tone <= 1.0;
			}
			const AirGrit::Share& First = AirGrit::Shares[0];
			Check(bOk && First.Soot == 1.0 && First.Film == 1.0 && First.Lines == 1.0 && First.Tone == 1.0,
				"a share lays the strengths asked by its own, none under half (no aircraft is clean) and none over 1 (none is dirtier than the type as built); share 0 by 1: as built");
		}
		// Every aircraft under every share.
		std::vector<std::string> Changed, Unsound, Black, Apart, Lopsided, Alike, Level, Uneven;
		uint64_t Sum0 = 1469598103934665603ull; // (FNV-1a over share 0's marks, every aircraft close and far, in the files' order)
		double KeptLow[AirGrit::OwnMany], KeptHigh[AirGrit::OwnMany], Together = 0.0, Sides = 1.0, Step = 0.0, Darkest = 1.0, BlackMost = 0.0;
		double MoveLeast = 1.0, MoveMost = 0.0, NightMost = 0.0, DarkerMost = 0.0, EvenMost = 0.0;
		for (int Own = 0; Own < AirGrit::OwnMany; ++Own)
		{
			KeptLow[Own] = 1.0;
			KeptHigh[Own] = 0.0;
		}
		for (const Loaded& One : All)
		{
			std::vector<std::vector<Mark>> NearMarks;
			double Kept[AirGrit::OwnMany] = {};
			Came First; // (what share 0's marks come to, for the shares laid at its strengths)
			bool bNight = false;
			for (int Own = 0; Own < AirGrit::OwnMany; ++Own)
			{
				Law L;
				L.Own = Own;
				const std::vector<Mark> NearGrit = AirUnitColours::GritOf(One.M, false, L), FarGrit = AirUnitColours::GritOf(One.M, true, L);
				if (!Same(NearGrit, AirUnitColours::GritOf(One.M, false, L))) Changed.push_back(One.Kind);
				if (Own == 0)
				{
					for (const std::vector<Mark>* Marks : { &NearGrit, &FarGrit })
					{
						const unsigned char* Bytes = reinterpret_cast<const unsigned char*>(Marks->data());
						for (size_t K = 0; K < Marks->size() * sizeof(Mark); ++K) Sum0 = (Sum0 ^ Bytes[K]) * 1099511628211ull;
					}
				}
				const Figures Near = FiguresOf(One.M, false, L), Far = FiguresOf(One.M, true, L);
				bNight = bNight || (Own == 0 && Near.CleanLight < 0.08);
				for (const Figures* F : { &Near, &Far })
				{
					if (!F->bInBounds || !F->bNeverTouched) Unsound.push_back(One.Kind);
					// (no share is laid more strongly than share 0: none has a point much darker than the type's as built)
					if (F->Black > 0.001 || F->Darkest < 0.06) Black.push_back(One.Kind + " " + std::to_string(Own));
					Darkest = std::min(Darkest, F->Darkest);
					BlackMost = std::max(BlackMost, F->Black);
					if (F->SidesEven() < 0.75) Lopsided.push_back(One.Kind + " " + std::to_string(Own));
					Sides = std::min(Sides, F->SidesEven());
				}
				if (std::fabs(Near.Ratio() - Far.Ratio()) > 0.09) Apart.push_back(One.Kind + " " + std::to_string(Own));
				Step = std::max(Step, std::fabs(Near.Ratio() - Far.Ratio()));
				Kept[Own] = Near.Ratio();
				if (Own == 0) First = CameTo(One.M, false, NearGrit);
				if (Own > 0)
				{
					// (evened: laid at share 0's strengths, by one over her own, the film and the light lost come over her
					// coat to share 0's, whose streaks, patches and panels lie elsewhere. Point for point, not by her paint's
					// colours: on a camouflaged aircraft a dark panel on her pale underside still costs her more light than
					// one on her dark back, which is the few hundredths left between two shares' levels)
					const AirGrit::Share& By = AirGrit::Shares[Own];
					Law Level1;
					Level1.Own = Own;
					Level1.Soot = 1.0 / By.Soot;
					Level1.Film = 1.0 / By.Film;
					Level1.Lines = 1.0 / By.Lines;
					Level1.Tone = 1.0 / By.Tone;
					const Came Hers = CameTo(One.M, false, AirUnitColours::GritOf(One.M, false, Level1));
					const double Off = std::max(First.Dirt > 0.0 ? std::fabs(Hers.Dirt / First.Dirt - 1.0) : 0.0, First.Lost > 0.0 ? std::fabs(Hers.Lost / First.Lost - 1.0) : 0.0);
					EvenMost = std::max(EvenMost, Off);
					// (not to the last hundredth: where a film is thickest it is cut off at DirtMost, more of one share's than another's)
					if (Off > 0.03) Uneven.push_back(One.Kind + " " + std::to_string(Own) + " (film " + std::to_string(First.Dirt > 0.0 ? Hers.Dirt / First.Dirt : 1.0) + ", light lost " + std::to_string(First.Lost > 0.0 ? Hers.Lost / First.Lost : 1.0) + ")");
					// (her streaks lie in places of their own: against every share before hers)
					for (const std::vector<Mark>& Before : NearMarks)
					{
						const double With = FilmTogether(One.M, false, Before, NearGrit);
						Together = std::max(Together, With);
						if (With > 0.5) Alike.push_back(One.Kind + " " + std::to_string(Own));
					}
				}
				NearMarks.push_back(NearGrit);
			}
			// (one squadron, one paint: share 0, the type as built, is the most worn of her shares and share 1 the freshest,
			// and from the one to the other her light moves a little and no more; a night bomber's black has little light
			// to lose and hers hardly moves)
			double Low = Kept[0], High = Kept[0];
			for (int Own = 1; Own < AirGrit::OwnMany; ++Own)
			{
				Low = std::min(Low, Kept[Own]);
				High = std::max(High, Kept[Own]);
			}
			const double Move = High / Low - 1.0;
			DarkerMost = std::max(DarkerMost, Kept[0] - Low);
			const bool bEnds = Kept[0] - Low <= 0.015 && (bNight || High - Kept[1] <= 0.005);
			if (!bEnds || (bNight ? Move > 0.06 : (Move < 0.015 || Move > 0.15))) Level.push_back(One.Kind);
			if (bNight) NightMost = std::max(NightMost, Move);
			if (!bNight)
			{
				MoveLeast = std::min(MoveLeast, Move);
				MoveMost = std::max(MoveMost, Move);
				for (int Own = 0; Own < AirGrit::OwnMany; ++Own)
				{
					KeptLow[Own] = std::min(KeptLow[Own], Kept[Own]);
					KeptHigh[Own] = std::max(KeptHigh[Own], Kept[Own]);
				}
			}
		}
		char Text[480];
		std::snprintf(Text, sizeof(Text), "%016llx", static_cast<unsigned long long>(Sum0));
		Check(Changed.empty() && Sum0 == Share0Sum, "a share laid twice is the same to the byte, and share 0 is the dirt every aircraft carried before there were shares, to the byte", Changed.empty() ? Text : Listed(Changed));
		std::snprintf(Text, sizeof(Text), "day finishes keep, of their coat's light: share 0 %.2f to %.2f, share 3 %.2f to %.2f, share 2 %.2f to %.2f, share 4 %.2f to %.2f, share 1 %.2f to %.2f; the freshest of a type is lighter than her most worn by %.3f to %.3f of her light (a night bomber's by %.3f at most); no share darker than share 0 by more than %.3f",
			KeptLow[0], KeptHigh[0], KeptLow[3], KeptHigh[3], KeptLow[2], KeptHigh[2], KeptLow[4], KeptHigh[4], KeptLow[1], KeptHigh[1], MoveLeast, MoveMost, NightMost, DarkerMost);
		Check(Level.empty(), "one squadron, one paint: share 0 (the type as built) is the most worn of a type's shares and share 1 the freshest, lighter by a sixtieth to a seventh of her light (a night bomber's shares within a sixteenth)", Level.empty() ? Text : Listed(Level));
		std::snprintf(Text, sizeof(Text), "laid at share 0's strengths a share's film and the light she loses come to share 0's within %.3f of them", EvenMost);
		Check(Uneven.empty(), "a share is evened: at the same strengths her film and the light she loses come to share 0's over her coat, and only where they lie is her own", Uneven.empty() ? Text : Listed(Uneven));
		std::snprintf(Text, sizeof(Text), "the darkest point keeps %.2f; at most %.4f of a coat's points under a twentieth", Darkest, BlackMost);
		Check(Unsound.empty() && Black.empty(), "under every share her marks are sound, what is never touched is not, and no skin goes black", Unsound.empty() && Black.empty() ? Text : Listed(Unsound) + Listed(Black));
		std::snprintf(Text, sizeof(Text), "the most two shares' films go together %.2f of 1; the least even sides %.2f; the most near and far are apart %.2f", Together, Sides, Step);
		Check(Alike.empty(), "no two shares' streaks lie in the same places on any aircraft", Alike.empty() ? Text : Listed(Alike));
		Check(Lopsided.empty() && Apart.empty(), "under every share no side of her is much cleaner than her other, and her far shape is as dark as her near one", Lopsided.empty() && Apart.empty() ? Text : Listed(Lopsided) + Listed(Apart));
		// The strengths the row flies with: a step under the dirt as built.
		{
			const Law Ship = AirGrit::Shipped();
			bool bOnGrid = true;
			for (const double V : { Ship.Soot, Ship.Film, Ship.Lines, Ship.Tone })
			{
				bOnGrid = bOnGrid && V >= 0.5 && V <= 1.0 && std::fabs(V * 20.0 - std::round(V * 20.0)) < 1e-9;
			}
			Check(bOnGrid && Ship.Soot < 1.0 && Ship.Film < 1.0 && Ship.Marks == 1.0 && Ship.Own == 0 && AirGrit::KeyOf(Ship) != AirGrit::KeyOf(Law()),
				"the row's shipped strengths: stains and film under the dirt as built, none under half, each a number a shape's key tells apart; a Law() is still the dirt as built");
			std::vector<std::string> NoLighter, StillOne, Sound;
			double ShipGainLow = 1.0, ShipGainHigh = 0.0, ShipNightLow = 1.0, ShipNightHigh = 0.0, ShipWornLow = 1.0, ShipWornHigh = 0.0, ShipMove = 0.0, ShipDarkest = 1.0, ShipStep = 0.0, ShipSides = 1.0;
			for (const Loaded& One : All)
			{
				bool bNight = false;
				double Low = 1.0, High = 0.0, Worn = 0.0;
				for (int Own = 0; Own < AirGrit::OwnMany; ++Own)
				{
					Law Built, L = Ship;
					Built.Own = Own;
					L.Own = Own;
					const Figures Was = FiguresOf(One.M, false, Built), Near = FiguresOf(One.M, false, L), Far = FiguresOf(One.M, true, L);
					bNight = bNight || (Own == 0 && Was.CleanLight < 0.08);
					const double Gain = Near.Ratio() - Was.Ratio();
					// (every share of every aircraft is lighter than the same share as built: a tenth of her coat's light
					// and more by day, and never darker by night, where black has little left to lose)
					if (bNight ? (Gain < 0.0 || Gain > 0.12) : (Gain < 0.06 || Gain > 0.18)) NoLighter.push_back(One.Kind + " " + std::to_string(Own));
					(bNight ? ShipNightLow : ShipGainLow) = std::min(bNight ? ShipNightLow : ShipGainLow, Gain);
					(bNight ? ShipNightHigh : ShipGainHigh) = std::max(bNight ? ShipNightHigh : ShipGainHigh, Gain);
					for (const Figures* F : { &Near, &Far })
					{
						if (!F->bInBounds || !F->bNeverTouched || F->Black > 0.001 || F->Darkest < 0.10 || F->SidesEven() < 0.75) Sound.push_back(One.Kind + " " + std::to_string(Own));
						ShipDarkest = std::min(ShipDarkest, F->Darkest);
						ShipSides = std::min(ShipSides, F->SidesEven());
					}
					if (std::fabs(Near.Ratio() - Far.Ratio()) > 0.09) Sound.push_back(One.Kind + " " + std::to_string(Own) + " far");
					ShipStep = std::max(ShipStep, std::fabs(Near.Ratio() - Far.Ratio()));
					Low = std::min(Low, Near.Ratio());
					High = std::max(High, Near.Ratio());
					if (Own == 0) Worn = Near.Ratio();
				}
				// (still one squadron, one paint: share 0 the most worn, the freshest a little lighter and no more; and
				// still an aircraft that looks flown: by day her most worn has lost a quarter of her coat's light)
				const double Move = High / Low - 1.0;
				if (Worn - Low > 0.015 || Move > 0.15 || (!bNight && Worn > 0.72)) StillOne.push_back(One.Kind);
				ShipMove = std::max(ShipMove, Move);
				if (!bNight)
				{
					ShipWornLow = std::min(ShipWornLow, Worn);
					ShipWornHigh = std::max(ShipWornHigh, Worn);
				}
			}
			char ShipText[480];
			std::snprintf(ShipText, sizeof(ShipText), "at %.2f, %.2f, %.2f, %.2f every share keeps more of her coat's light than as built: by %.2f to %.2f by day, %.2f to %.2f on a night bomber; a day finish's most worn keeps %.2f to %.2f; her shares within %.3f of one another; the darkest point keeps %.2f; near and far within %.2f; the least even sides %.2f",
				Ship.Soot, Ship.Film, Ship.Lines, Ship.Tone, ShipGainLow, ShipGainHigh, ShipNightLow, ShipNightHigh, ShipWornLow, ShipWornHigh, ShipMove, ShipDarkest, ShipStep, ShipSides);
			Check(NoLighter.empty(), "shipped, every share of every aircraft is lighter than the same share as built: a step cleaner, not a clean aircraft", NoLighter.empty() ? ShipText : Listed(NoLighter));
			Check(StillOne.empty() && Sound.empty(), "shipped, a type's shares are still one paint with share 0 the most worn, her marks sound, no skin black, her sides and her far shape as even as built",
				StillOne.empty() && Sound.empty() ? ShipText : Listed(StillOne) + Listed(Sound));
		}
		// A share out of range is laid as share 0.
		{
			const Loaded& One = All.front();
			Law Past, Under0;
			Past.Own = AirGrit::OwnMany;
			Under0.Own = -3;
			Check(Same(AirUnitColours::GritOf(One.M, false, Past), AirUnitColours::GritOf(One.M, false, Law())) && Same(AirUnitColours::GritOf(One.M, true, Under0), AirUnitColours::GritOf(One.M, true, Law())),
				"a share out of range is laid as share 0");
		}
	}

	void Markings(const std::vector<Loaded>& All)
	{
		std::printf("Her markings\n");
		{
			Made S;
			const size_t Skin = S.Add(0.0, 0.0, 0.0, PCoat, 50);
			S.Add(0.05, 0.0, 0.0, PRivet);
			S.Add(5.0, 0.0, 0.0, PCoat, 0);
			const std::vector<Mark> G = S.Lay();
			const AirGrit::Under U(S.Shape(), S.Roles, G, Law());
			const Mark At = U.At(0.06, 0.01, 0.0), Wide = U.At(0.7, 0.0, 0.0), Off = U.At(2.5, 0.0, 0.0);
			Check(!U.Empty() && std::fabs(At.Soot - WholeStain(G[Skin], 50)) < 1e-6 && At.Dirt == G[Skin].Dirt && At.Kept == G[Skin].Kept && At.Soot >= 0.5f * static_cast<float>(AirGrit::FileSootMost) - 1e-6f,
				"a marking takes the dirt of the coat's nearest point under it (never a rivet's), the file's own soot with it");
			Check(Wide.Soot == At.Soot && Off.Clean(), "on a shape of few points the skin is found up to 0.9 m off; further, the marking is left clean");
			Law Half;
			Half.Marks = 0.5;
			Law Twice;
			Twice.Marks = 2.0;
			const Mark H = AirGrit::Under(S.Shape(), S.Roles, G, Half).At(0.0, 0.0, 0.0), T = AirGrit::Under(S.Shape(), S.Roles, G, Twice).At(0.0, 0.0, 0.0);
			Check(std::fabs(H.Soot - 0.5f * At.Soot) < 1e-6 && std::fabs(H.Dirt - 0.5f * At.Dirt) < 1e-6 && std::fabs((1.0f - H.Kept) - 0.5f * (1.0f - At.Kept)) < 1e-6 && T.Soot == At.Soot && T.Dirt == At.Dirt,
				"at half the markings' strength half of it, and never more than the skin's own");
			float Ink[3] = { 0.9f, 0.9f, 0.9f };
			AirGrit::Dull(Law(), Ink);
			float More[3] = { 0.9f, 0.9f, 0.9f };
			AirGrit::Dull(Twice, More);
			Check(Ink[0] < 0.9f && Ink[0] > 0.7f && Ink[2] < Ink[0] && More[0] < Ink[0], "and is dulled a little more, toward the grime, by its strength");
		}
		// (every disc of every file finds skin under its middle, near and far)
		std::vector<std::string> Lost;
		size_t Discs = 0;
		for (const Loaded& One : All)
		{
			for (const bool bFar : { false, true })
			{
				const AirGrit::Under Skin = AirUnitColours::UnderOf(One.M, bFar, AirUnitColours::GritOf(One.M, bFar, Law()), Law());
				for (const AirUnitColours::MarkPlace& P : One.M.Marks)
				{
					if (!P.Quad.empty()) continue;
					++Discs;
					if (Skin.At(P.At[0], P.At[1], P.At[2]).Clean()) Lost.push_back(One.Kind + (bFar ? " far " : " near ") + P.Tag);
				}
			}
		}
		Check(Lost.empty() && Discs >= 300, "every marking's place on every shape has dirtied skin under it", Lost.empty() ? std::to_string(Discs) + " places" : Listed(Lost));
	}

	void EarnedColours(const std::vector<Loaded>& All, const std::string& Content)
	{
		std::printf("Earned colours\n");
		std::string Text, Why;
		AirUnitColours::Palette P;
		if (!ReadText(Content + "/Data/Air/unit-colours.json", Text) || !AirUnitColours::ReadPalette(Text, P, Why))
		{
			Check(false, "the art director's palette reads", Why);
			return;
		}
		// (a black earned colour is darker than the grime that settles on it: it comes out a little lighter, as dust on black does)
		const double GrimeLight = 0.2126 * AirGrit::GrimeRgb[0] + 0.7152 * AirGrit::GrimeRgb[1] + 0.0722 * AirGrit::GrimeRgb[2];
		const std::pair<const char*, const char*> Wearers[] = { { "Mustang", "USA" }, { "MustangBare", "USA" }, { "Bf109", "GER" }, { "B17Fine", "USA" }, { "Lancaster", "UK" }, { "Zero", "JAP" } };
		std::vector<std::string> Wrong;
		size_t Points = 0, Corners = 0, Darker = 0;
		for (const auto& [Kind, Nation] : Wearers)
		{
			const auto It = std::find_if(All.begin(), All.end(), [K = std::string(Kind)](const Loaded& L) { return L.Kind == K; });
			if (It == All.end())
			{
				Wrong.push_back(std::string(Kind) + " is not read");
				continue;
			}
			const AirUnitColours::Model& M = It->M;
			const AirUnitColours::Found F = AirUnitColours::Find(M);
			AirUnitColours::Look L;
			L.Nation = Nation;
			L.Scheme = 3;
			L.Tier = 3;
			for (const bool bFar : { false, true })
			{
				const std::vector<Mark> Grit = AirUnitColours::GritOf(M, bFar, Law());
				const AirUnitColours::Coat Plain = AirUnitColours::Paint(M, F, bFar, P, L), Off = AirUnitColours::Paint(M, F, bFar, P, L, nullptr), Dirty = AirUnitColours::Paint(M, F, bFar, P, L, &Grit);
				bool bOk = Plain.Points == Off.Points && Plain.Points.size() == Dirty.Points.size() && Plain.Cuts.size() == Dirty.Cuts.size() && Plain.Took == Dirty.Took && !Plain.Points.empty();
				for (size_t K = 0; bOk && K < Plain.Points.size(); ++K)
				{
					const int At = Plain.Points[K].first;
					bOk = Dirty.Points[K].first == At && Dirty.Points[K].second == AirUnitColours::Gritted(M, Plain.Points[K].second, Grit[static_cast<size_t>(At)]);
					++Points;
					if (Light(Dirty.Points[K].second) < std::max(Light(Plain.Points[K].second), GrimeLight)) ++Darker;
				}
				for (size_t K = 0; bOk && K < Plain.Cuts.size(); ++K)
				{
					bOk = Plain.Cuts[K].Corners.size() == Dirty.Cuts[K].Corners.size() && Plain.Cuts[K].Pieces == Dirty.Cuts[K].Pieces;
					for (size_t C = 0; bOk && C < Plain.Cuts[K].Corners.size(); ++C)
					{
						const AirUnitColours::Corner& Was = Plain.Cuts[K].Corners[C];
						const AirUnitColours::Corner& Now = Dirty.Cuts[K].Corners[C];
						bOk = Was.bEarned == Now.bEarned && Was.What == Now.What && (Was.bEarned ? Light(Now.Colour) <= std::max(Light(Was.Colour), GrimeLight) + 1e-3 : Now.Colour == Was.Colour);
						if (Was.bEarned) ++Corners;
					}
				}
				if (!bOk) Wrong.push_back(std::string(Kind) + (bFar ? " far" : " near"));
			}
		}
		Check(Wrong.empty() && Points > 1000 && Darker * 10 > Points * 9, "an earned colour is dirtied as the paint it covers is, point for point; a parted triangle's new corners no brighter (a black one no lighter than the grime on it); the pattern itself unchanged; with no marks given, laid as before",
			Wrong.empty() ? std::to_string(Points) + " points, " + std::to_string(Corners) + " new corners" : Listed(Wrong));
	}

	void GameSide(const std::string& Src)
	{
		std::printf("The game's side, from its source\n");
		std::string Minis, MinisH, Battle, State, Colours, Live, Ship;
		if (!ReadText(Src + "/Campaign/CampaignMiniatures.cpp", Minis) || !ReadText(Src + "/Campaign/CampaignMiniatures.h", MinisH) || !ReadText(Src + "/Battle/AirBattle.cpp", Battle)
			|| !ReadText(Src + "/Battle/AirBattleState.h", State) || !ReadText(Src + "/Battle/AirBattleUnitColours.cpp", Colours) || !ReadText(Src + "/Battle/LandLive.cpp", Live) || !ReadText(Src + "/Release2Ship.cpp", Ship))
		{
			Check(false, "the game's sources are read");
			return;
		}
		Check(Count(MinisH, "static bool bPlaneGrit;") == 1 && Count(MinisH, "static double PlaneGritBy[5];") == 1 && Count(MinisH, "TArray<float> GritShine;") == 1
				&& Count(Minis, "bool FMiniatureMesh::bPlaneGrit = false;") == 1 && Count(Minis, "double FMiniatureMesh::PlaneGritBy[5] = { 1.0, 1.0, 1.0, 1.0, 1.0 };") == 1,
			"the miniatures: off unless the air battle says so while it builds its aircraft");
		Check(Count(MinisH, "static int32 PlaneGritOwn;") == 1 && Count(Minis, "int32 FMiniatureMesh::PlaneGritOwn = 0;") == 1 && Count(Minis, "GritLaw.Own = PlaneGritOwn;") == 1
				&& Minis.find("GritLaw.Own = PlaneGritOwn;") < Minis.find("+ (bGritNow ? FString::Printf(TEXT(\"|grit%d\"), AirGrit::KeyOf(GritLaw)) : FString())"),
			"the miniatures: share 0 unless the air battle names another, and a share's painted model kept apart by the same key as its strengths");
		Check(Count(Minis, "Raw->GritRoles.Add(static_cast<uint8>(AirGrit::RoleOf(TCHAR_TO_UTF8(*GritName))));") == 1 && Count(Minis, "for (const std::string& GritName : AirGrit::PlainNames())") == 1
				&& Count(Minis, "R.GritRoles") == 0,
			"the miniatures: each paint's place read from the file's own names, the plain build's where it names none; the log's hash of a read model as it was");
		Check(Count(Minis, "const bool bGritNow = bPlaneGrit && Raw->bAircraft && Raw->GritRoles.Num() > 0;") == 1
				&& Count(Minis, "+ (bGritNow ? FString::Printf(TEXT(\"|grit%d\"), AirGrit::KeyOf(GritLaw)) : FString())") == 1,
			"the miniatures: only an aircraft, and the dirtied model kept apart from the clean one by its key");
		const size_t SootAt = Minis.find("Shade = FMath::Lerp(Shade, PlanePaints[11], 0.72f * FMath::Min(Raw->Soot[K], 100) / 100.0f);");
		const size_t GritAt = Minis.find("AirGrit::Paint(GritMarks[static_cast<size_t>(K)], GritSooty, GritInk);");
		const size_t ShadeAt = Minis.find("if (bPlaneShade && Raw->Worn.IsValidIndex(K) && Raw->Worn[K] < 1.0f)");
		Check(SootAt != std::string::npos && GritAt != std::string::npos && ShadeAt != std::string::npos && SootAt < GritAt && GritAt < ShadeAt
				&& Count(Minis, "GritMarks = AirGrit::Lay(GritShape, GritRolesNow, GritLaw);") == 1 && Count(Minis, "if (bGritNow && Raw->Paints.Num() == Raw->Points.Num())") == 1
				&& Count(Minis, "if (GritMarks.size() > static_cast<size_t>(K) && !GritMarks[static_cast<size_t>(K)].Clean())") == 1
				&& Count(Minis, "GritPoints.push_back(-GritPoint.X);") == 1 && Count(Minis, "GritPoints.push_back(-GritPoint.Y);") == 1 && Count(Minis, "GritFacings.push_back(-GritFacing.Y);") == 1
				&& Count(Minis, "GritShape.Shade = Raw->Worn.Num() == GritCount ? Raw->Worn.GetData() : nullptr;") == 1,
			"the miniatures: a point's dirt laid after its file's own soot and before its baked shade, worked out in the file's own axes from the file's own lists");
		Check(Count(Minis, "const AirGrit::Under GritUnder(GritShape, GritRolesNow, GritMarks, GritLaw);") == 1 && Count(Minis, "const AirGrit::Mark GritHere = GritUnder.At(-GritAt.X, -GritAt.Y, GritAt.Z);") == 1
				&& Count(Minis, "for (int32 GritK = Raw->Points.Num(); GritK < Fresh.Vertices.Num() && GritK < Fresh.Colors.Num(); ++GritK)") == 1
				&& Count(Minis, "AirGrit::Paint(GritHere, GritSooty, GritInk);") == 1 && Count(Minis, "AirGrit::Dull(GritLaw, GritInk);") == 1 && Count(Minis, "Fresh.Colors[GritK].A = GritFinish;") == 1
				&& Count(Minis, "if (GritHere.Clean() && GritLaw.Marks <= 0.0)") == 1,
			"the miniatures: every point past the file's own, her markings, takes the dirt of the skin under it and is dulled, its finish kept");
		Check(Count(Minis, "AirGrit::ShineKept(GritMarks[static_cast<size_t>(GritK)], Raw->Soot.IsValidIndex(GritK) ? Raw->Soot[GritK] : 0)") == 1
				&& Count(Minis, "AirGrit::ShineKept(GritUnder.At(-GritAt.X, -GritAt.Y, GritAt.Z), 0)") == 1
				&& Count(Minis, "if (Model.GritShine.Num() > 0 && Model.GritShine.Num() == Model.Vertices.Num() && GritShine.Num() == First)") == 1 && Count(Minis, "GritShine.Append(Model.GritShine);") == 1,
			"the miniatures: the share of her shine each point keeps goes with the model to the mesh it is stamped on");
		Check(Count(State, "int PlaneGritOn = -1;") == 1 && Count(State, "AirGrit::Law PlaneGritLaw = AirGrit::Shipped();") == 1 && Count(Battle, "S.PlaneGritOn = FLandLive::RuleNow(TEXT(\"flyPlaneGrit\")) ? 1 : 0;") == 1
				&& Count(Battle, "FParse::Value(FCommandLine::Get(), TEXT(\"TheaterAirPlaneGritLook=\"), GritAsked, false) && !AirGrit::ParseLaw(TCHAR_TO_UTF8(*GritAsked), S.PlaneGritLaw, GritWhy)") == 1,
			"the battle: the row read once as it opens, at its shipped strengths, the development word's strengths with it");
		Check(Count(Battle, "const bool bGrit = State && State->PlaneGritOn == 1 && !AirGrit::OwnPaint(TCHAR_TO_UTF8(*Name));") == 1 && Count(Battle, "ShapeKey += FString::Printf(TEXT(\"|grit%d\"), AirGrit::KeyOf(GritLaw));") == 1
				&& Count(Battle, "FMiniatureMesh::bPlaneGrit = bGrit;") == 1 && Count(Battle, "FMiniatureMesh::bPlaneGrit = false;") == 1
				&& Count(Battle, "FMiniatureMesh::PlaneGritBy[4] = State->PlaneGritLaw.Marks;") == 1 && Count(Battle, "for (double& GritBy : FMiniatureMesh::PlaneGritBy)") == 1,
			"the battle: a dirtied shape a key of its own, the miniatures told while it is made and put back after; never the new B-17");
		Check(Count(Battle, "SheenMarks, Made.GritShine);") == 2 && Count(Battle, "SheenMarks, Far.GritShine);") == 2
				&& Count(Battle, "const double Dirty = GritShine.IsValidIndex(K) ? static_cast<double>(GritShine[K]) : 1.0;") == 1
				&& Count(Battle, "(bShaded ? AirLooks::ShadeKept(Shade[At], ShadeStrength) : 1.0) * Dirty) : Marks;") == 1 && Count(Battle, "C.U *= static_cast<float>(FMath::Sqrt(Dirty));") == 1,
			"the battle: a glossy or bare metal skin's sheen shallower by her dirt, near and far, her markings' with the skin under them");
		Check(Count(Colours, "S.PlaneGritOn == 1 && !AirGrit::OwnPaint(S.UnitColoursKind) ? AirUnitColours::GritOf(M, bFar, GritLaw) : std::vector<AirGrit::Mark>();") == 1
				&& Count(Colours, "S.UnitColoursLook, GritMarks.empty() ? nullptr : &GritMarks);") == 1,
			"the battle: earned colours given the same marks, none with the row off, none on the new B-17");
		// (each aircraft her own share of the dirt: her number gives it wherever her shape is asked for, made ready or coloured)
		Check(Count(State, "int PlaneGritOwns = AirGrit::OwnShipped;") == 1 && Count(State, "int UnitColoursOwn = 0;") == 1
				&& Count(Battle, "TEXT(\"TheaterAirPlaneGritOwn=\"), GritOwns)") == 1 && Count(Battle, "S.PlaneGritOwns = FMath::Clamp(GritOwns, 1, AirGrit::OwnMany);") == 1
				&& Count(Battle, "AirGrit::Law GritLaw = bGrit ? State->PlaneGritLaw : AirGrit::Law();") == 1 && Count(Battle, "GritLaw.Own = bGrit ? AirGrit::OwnIn(Own) : 0;") == 1
				&& Count(Battle, "FMiniatureMesh::PlaneGritOwn = GritLaw.Own;") == 1 && Count(Battle, "FMiniatureMesh::PlaneGritOwn = 0;") == 1
				&& Count(Battle, "State ? AirGrit::OwnOf(Key, State->PlaneGritOwns) : 0);") == 1 && Count(Battle, "AirGrit::OwnOf(P.Key, S.PlaneGritOwns));") == 1
				&& Count(Battle, "for (int32 Own = 0; Own < S.PlaneGritOwns; ++Own)") == 1
				&& Count(Colours, "S.UnitColoursOwn = AirGrit::OwnOf(Key, S.PlaneGritOwns);") == 1 && Count(Colours, "GritLaw.Own = S.UnitColoursOwn;") == 1,
			"the battle: each aircraft's share from her number: in her shape's key, told to the miniatures and put back, made ready under the black (every share of a side not yet up), and in her earned colours");
		Check(Count(Live, "{ TEXT(\"flyPlaneGrit\"), TEXT(\"Aircraft that look flown\"), TEXT(\"In the battle in the air, every aircraft carries the dirt of a season's flying:") == 1
				&& Count(Live, "TEXT(\"TheaterAirNoPlaneGrit\"), false, TEXT(\"TheaterAirPlaneGrit\") },") == 1 && Count(Live, "\"flyPlaneGrit\"") == 1,
			"the Battle rules card's row: Aircraft that look flown, off in the card, its words for a run");
		Check(Count(Ship, "{ TEXT(\"flyPlaneGrit\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flyPlaneGrit\"), ") == 1 && Count(Ship, "\"flyPlaneGrit\"") == 2,
			"the ship list names the row once");
	}
}

int main(int Argc, char** Argv)
{
	if (Argc > 1 && std::string(Argv[1]) == "--dump") return Dump(Argc, Argv);
	if (Argc > 1 && std::string(Argv[1]) == "--under") return UnderAt(Argc, Argv);
	if (Argc > 1 && std::string(Argv[1]) == "--table") return Table(Argc, Argv);
	if (Argc > 1 && std::string(Argv[1]) == "--shares") return SharesTable(Argc, Argv);
	if (Argc < 3)
	{
		std::fprintf(stderr, "air_grit_test <Source/TheaterCommand> <Content>\n");
		return 2;
	}
	const std::string Src = Argv[1], Content = Argv[2];
	std::vector<Loaded> All;
	std::string Why;
	if (!LoadAll(Content + "/Models", All, Why))
	{
		std::fprintf(stderr, "air_grit_test: %s\n", Why.c_str());
		return 2;
	}
	PaintsPlaced(All);
	LawsRead();
	NothingLaid(All);
	MarksSound(All);
	Stains(All);
	Film();
	EveryAircraft(All);
	OwnShares(All);
	Markings(All);
	EarnedColours(All, Content);
	GameSide(Src);
	std::printf("%s\n", Bad == 0 ? "PASS: aircraft that look flown" : "FAIL: aircraft that look flown");
	return Bad == 0 ? 0 : 1;
}
