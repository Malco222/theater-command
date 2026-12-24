// Crews whose hands do the work (release 2, the trial word "crewhands"): the game's own Battle/LandHands played on a
// battle fought now, with the game's own crowd (LandMen), guns (LandKit), team weapons (LandTeamGun) and recording
// reader (LandFeed), and checked, for field guns' crews and for machine gun and mortar teams':
//   - every soldier file has the bones a hand is put to its work by, and its rifle's place on his back;
//   - each fist is on what it holds (a wheel, a round) all the while its man is at his work;
//   - nothing jumps: no fist, no round and no man moves faster than one can, and no fist goes into the ground;
//   - a man is drawn within a step of where the rules have him, and no two of a crew in each other;
//   - a round goes into the breech, a bomb down the tube, for each shot that leaves time for it;
//   - a man hit falls from where he was drawn, and lets go;
//   - nobody but the crews is moved at all, and with the switch off no one is.
// Usage: land_hands_test <Content folder> <battle folder> [--from T] [--to T] [--shot <file.bin> <block> <k> <T>] ...
// (--every N: the battle's teams take every machine gun and mortar there is in turn, from the Nth on, not their own army's)
// (--shot: the gun, her crew and her rounds at battle time T as triangles, for picture.cjs; --old: with the switch off)
// (--scene <file.bin> <T> <x> <y> <r>: every man and vehicle within r metres of a place at battle time T, in the same form)

#include "Battle/Fates.h"
#include "Battle/LandFeed.h"
#include "Battle/LandCrewEye.h"
#include "Battle/LandHands.h"
#include "Battle/LandKit.h"
#include "Battle/LandMen.h"
#include "Battle/LandTeamGun.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

using LandMen::Crowd;
using LandMen::Vec3;
using LandMen::Work;

namespace
{
	int Failures = 0;

	void Fail(const char* Form, ...)
	{
		++Failures;
		if (Failures > 40) return;
		char Buf[400];
		va_list Args;
		va_start(Args, Form);
		std::vsnprintf(Buf, sizeof(Buf), Form, Args);
		va_end(Args);
		std::printf("FAIL: %s\n", Buf);
	}

	bool ReadFile(const std::string& Path, std::string& Out)
	{
		std::ifstream F(Path, std::ios::binary);
		if (!F) return false;
		std::stringstream S;
		S << F.rdbuf();
		Out = S.str();
		return true;
	}

	double HeightAt(double X, double Y) { return 0.7 * std::sin(X / 41.0) * std::cos(Y / 33.0); }

	Vec3 Of(const LandKit::V3& V) { return { static_cast<float>(V.X), static_cast<float>(V.Y), static_cast<float>(V.Z) }; }
	double Apart(const Vec3& A, const Vec3& B) { return std::sqrt(static_cast<double>((A.X - B.X) * (A.X - B.X) + (A.Y - B.Y) * (A.Y - B.Y) + (A.Z - B.Z) * (A.Z - B.Z))); }

	/** Triangles for a picture: each corner its place (metres from the gun), its facing and its colour. */
	struct Soup
	{
		struct Corner { float P[3]; float N[3]; uint8_t C[4]; };
		std::vector<Corner> All;
		double X = 0.0, Y = 0.0, Z = 0.0;
		void Add(const Vec3& P, const Vec3& N, uint8_t R, uint8_t G, uint8_t B, uint8_t Kind)
		{
			All.push_back({ { static_cast<float>(P.X - X), static_cast<float>(P.Y - Y), static_cast<float>(P.Z - Z) }, { N.X, N.Y, N.Z }, { R, G, B, Kind } });
		}
		void Gun(const LandKit::Vehicle& V)
		{
			const LandKit::Model& M = V.Look();
			for (size_t B = 0; B < M.Bodies.size(); ++B)
			{
				const LandKit::Mesh& Me = M.Bodies[B].Near;
				const LandKit::Place& Pl = V.Bodies()[B];
				for (const uint32_t I : Me.Triangles)
				{
					const LandKit::V3 P = Pl.Point(LandKit::V3(Me.Points[I * 3], Me.Points[I * 3 + 1], Me.Points[I * 3 + 2]));
					const LandKit::V3 N = Pl.Way(LandKit::V3(Me.Normals[I * 3], Me.Normals[I * 3 + 1], Me.Normals[I * 3 + 2]));
					Add(Of(P), Of(N), Me.Colours[I * 4], Me.Colours[I * 4 + 1], Me.Colours[I * 4 + 2], 1);
				}
			}
		}
		void Man(Crowd& C, int Which)
		{
			const LandMen::Look& L = C.LookOf(Which, LandMen::Lod::Near);
			std::vector<float> At(static_cast<size_t>(L.Points) * 3), Facing(At.size());
			C.Skin(Which, LandMen::Lod::Near, At.data(), Facing.data());
			for (const uint32_t I : L.Triangles)
			{
				Add({ At[I * 3], At[I * 3 + 1], At[I * 3 + 2] }, { Facing[I * 3], Facing[I * 3 + 1], Facing[I * 3 + 2] }, L.Rgb[I * 3], L.Rgb[I * 3 + 1], L.Rgb[I * 3 + 2], 0);
			}
		}
		void Weapon(const LandKit::Model& M, const std::vector<int>& Which, const LandMen::Xform& On)
		{
			for (const int B : Which)
			{
				const LandKit::Mesh& Me = M.Bodies[static_cast<size_t>(B)].Near;
				const Vec3 Root = Of(M.Bodies[static_cast<size_t>(B)].Pivot);
				for (const uint32_t I : Me.Triangles)
				{
					Add(On.Point({ Me.Points[I * 3] + Root.X, Me.Points[I * 3 + 1] + Root.Y, Me.Points[I * 3 + 2] + Root.Z }), On.Turn({ Me.Normals[I * 3], Me.Normals[I * 3 + 1], Me.Normals[I * 3 + 2] }),
						Me.Colours[I * 4], Me.Colours[I * 4 + 1], Me.Colours[I * 4 + 2], 1);
				}
			}
		}
		void Shell(const LandHands::RoundNow& R, float Long, float Thick, bool bBomb)
		{
			std::vector<float> P, N;
			std::vector<uint8_t> C;
			std::vector<uint32_t> T;
			(bBomb ? LandHands::BombMesh : LandHands::ShellMesh)(Long, Thick, P, N, C, T);
			const LandMen::Xform F = LandHands::RoundFrame(R);
			for (const uint32_t I : T)
			{
				Add(F.Point({ P[I * 3], P[I * 3 + 1], P[I * 3 + 2] }), F.Turn({ N[I * 3], N[I * 3 + 1], N[I * 3 + 2] }), C[I * 3], C[I * 3 + 1], C[I * 3 + 2], 2);
			}
		}
		bool Write(const std::string& Path) const
		{
			std::ofstream F(Path, std::ios::binary);
			F.write(reinterpret_cast<const char*>(All.data()), static_cast<std::streamsize>(All.size() * sizeof(Corner)));
			return static_cast<bool>(F);
		}
	};

	struct Want
	{
		std::string File;
		int Block = 0, K = 0;
		double T = 0.0;
		bool bDone = false;
	};

	/** A team weapon's file as the scene reads it. */
	struct TeamKind
	{
		LandKit::Model Look;
		LandTeamGun::Kind Kind;
		LandHands::TeamPlan Plan;
	};

	/** One gun, or one team's weapon, and her crew as the scene keeps them. */
	struct Served
	{
		int Gun = -1;                       // LandKit's vehicle
		int Track = -1;                     // hers in the recording
		LandHands::ServedGun Field;
		const TeamKind* Kind = nullptr;     // a team's weapon: hers
		LandTeamGun::Gun Weapon;
		LandHands::ServedTeam Team;
		int Block = 0, K = 0;
		std::string Name;
		LandHands::Roll& Hers() { return Kind ? Team.Hers : Field.Hers; }
		const std::vector<int>& Men() const { return Kind ? Team.Hers.Men : Field.Hers.Men; } // her crew in the crowd
		const std::vector<int>& Tracks() const { return Kind ? Team.Hers.Tracks : Field.Hers.Tracks; } // and in the recording
		const std::vector<LandHands::Doing>& Works() const { return Kind ? Team.Crew.Works() : Field.Crew.Works(); }
		const std::vector<LandHands::RoundNow>& Shown() const { return Kind ? Team.Crew.Rounds() : Field.Crew.Rounds(); }
		// Last frame, for what moves.
		std::vector<Vec3> Fists[2];
		std::vector<bool> Had;
		std::vector<int> Still;             // frames he has stood where he is
		std::vector<LandHands::RoundNow> Rounds;
		bool bLast = false;
		double WasX = 0.0, WasY = 0.0;
		int Shots = 0, Loads = 0, Chances = 0;
		double LastShot = -1e9;
	};

	/** What the checks found: [0] of the field guns' crews, [1] of the teams'. */
	struct Tally
	{
		double Held = 0.0, Off3 = 0.0, WorstHeld = 0.0, Under = 0.0, WorstFast = 0.0, WorstRound = 0.0, WorstAside = 0.0, Close = 0.0, AtWork = 0.0, WorstFall = 0.0, Ms = 0.0;
		long long Fast = 0, RoundFast = 0, Steps = 0;
		int Falls = 0;
		std::map<std::string, double> OffBy, HeldBy;
	};
}

/** The Mac's eye by a crew at work (Battle/LandCrewEye): in every ten seconds of the battle each kind that fights is found,
 * a crew beside her, the eye close before her, and to her other side where it cannot stand on the one. */
static void EyeByCrew(const LandFeed::Recording& Rec)
{
	double End = 0.0;
	for (const LandFeed::Track& Tr : Rec.Tracks)
	{
		if (!Tr.At.empty()) End = std::max(End, Tr.At.back().T);
	}
	for (const std::string Not : { "", "tank", "mg-", "mg-left", "lmg-att-def" })
	{
		if (LandCrewEye::Names(Not)) Fail("the eye by a crew takes \"%s\" for a weapon", Not.c_str());
	}
	for (const std::string What : { "mg", "mortar", "atgun", "gun", "lmg", "mg-att", "mg-def", "lmg-att", "lmg-def" })
	{
		if (!LandCrewEye::Names(What)) Fail("the eye by a crew does not know \"%s\"", What.c_str());
		const bool bAlone = What.rfind("lmg", 0) == 0;
		LandCrewEye::Stand From;
		From.Far = LandCrewEye::FarFor(What);
		int Asked = 0, Seen = 0, Manned = 0;
		double First = -1.0;
		for (double T = 30.0; T < End; T += 10.0)
		{
			++Asked;
			LandEye::World Open;
			LandCrewEye::Post On, Other;
			LandPlay::Vec Eye, Look;
			const std::vector<LandCrewEye::Post> Posts = LandCrewEye::AtWork(Rec, What, T);
			if (!LandCrewEye::Beside(Open, Posts, From, On, Eye, Look)) continue;
			++Seen;
			if (First < 0.0) First = T;
			const LandFeed::Block* Of = Rec.BlockOf(Rec.Tracks[static_cast<size_t>(On.Track)].Block);
			if (What.find("-att") != std::string::npos && (!Of || Of->Side != 0)) Fail("a %s at %.0f s is not the attacker's", What.c_str(), T);
			if (What.find("-def") != std::string::npos && (!Of || Of->Side != 1)) Fail("a %s at %.0f s is not the defender's", What.c_str(), T);
			if (On.Crew > 0) ++Manned;
			const double Off = std::hypot(Eye.X - On.X, Eye.Y - On.Y), Ahead = (Eye.X - On.X) * std::sin(On.Facing) + (Eye.Y - On.Y) * std::cos(On.Facing);
			if (std::fabs(Off - From.Far) > 0.01 || Ahead < 0.5 * From.Far) Fail("the eye by a %s at %.0f s stands %.1f m off her, %.1f m before her", What.c_str(), T, Off, Ahead);
			// (a hedge where it stood: on her other side)
			LandEye::World Shut;
			const LandPlay::Vec Was = Eye;
			Shut.Free = [Was](const LandPlay::Vec& At) { return std::hypot(At.X - Was.X, At.Y - Was.Y) > 1.0; };
			if (!LandCrewEye::Beside(Shut, { On }, From, Other, Eye, Look) || std::hypot(Eye.X - Was.X, Eye.Y - Was.Y) < 1.0) Fail("the eye by a %s at %.0f s stays in a hedge", What.c_str(), T);
		}
		std::printf("the eye by a crew at work, %s: found in %d of %d looks, the first at %.0f s, with men beside her in %d\n", What.c_str(), Seen, Asked, First, Manned);
		if (!bAlone && Seen > 0 && Manned * 2 < Seen) Fail("a %s is looked at without her crew in %d of %d", What.c_str(), Seen - Manned, Seen);
		if (Seen == 0 && What != "atgun" && What.find('-') == std::string::npos) Fail("no %s at work in the whole battle", What.c_str());
	}
}

/** The Mac's eye by a vehicle or a section on the move: found where the ground slopes under its way and not on level
 * ground, the eye square off the way she goes, nothing between it and her. */
static void EyeOnTheMove(const LandFeed::Recording& Rec)
{
	double End = 0.0;
	for (const LandFeed::Track& Tr : Rec.Tracks)
	{
		if (!Tr.At.empty()) End = std::max(End, Tr.At.back().T);
	}
	LandEye::World Level, Rolling;
	Level.Height = [](double, double) { return 3.0; };
	Rolling.Height = [](double X, double Y) { return 1.2 * std::sin(X / 9.0) * std::cos(Y / 8.0); };
	for (const std::string What : { "drive", "march", "drive-att", "march-def" })
	{
		if (!LandCrewEye::Names(What)) Fail("the eye on the move does not know \"%s\"", What.c_str());
		LandCrewEye::Stand From;
		From.Far = LandCrewEye::FarFor(What);
		int Asked = 0, Seen = 0;
		double First = -1.0, Least = 1e9;
		for (double T = 20.0; T < End; T += 5.0)
		{
			++Asked;
			LandCrewEye::Post On;
			LandPlay::Vec Eye, Look;
			const std::vector<LandCrewEye::Post> Posts = LandCrewEye::AtWork(Rec, What, T);
			if (LandCrewEye::Beside(Level, Posts, From, On, Eye, Look)) Fail("the eye by a %s at %.0f s takes level ground for a slope", What.c_str(), T);
			if (!LandCrewEye::Beside(Rolling, Posts, From, On, Eye, Look)) continue;
			++Seen;
			if (First < 0.0) First = T;
			Least = std::min(Least, std::fabs(LandCrewEye::SlopeUnder(Rolling, On)));
			const LandFeed::Track& Tr = Rec.Tracks[static_cast<size_t>(On.Track)];
			const LandFeed::Block* Of = Rec.BlockOf(Tr.Block);
			if (What.find("-att") != std::string::npos && (!Of || Of->Side != 0)) Fail("a %s at %.0f s is not the attacker's", What.c_str(), T);
			if (What.find("-def") != std::string::npos && (!Of || Of->Side != 1)) Fail("a %s at %.0f s is not the defender's", What.c_str(), T);
			if (LandFeed::SpotAt(Tr, T).V < 1.0) Fail("the %s looked at from %.0f s stands still", What.c_str(), T);
			// (off the place she comes to: before her now, and as far to her side as asked)
			const double Dx = Eye.X - On.X, Dy = Eye.Y - On.Y, Side = std::fabs(Dx * std::cos(On.Facing) - Dy * std::sin(On.Facing));
			if (Side < 0.88 * From.Far || Side > From.Far + 0.01) Fail("the eye by a %s at %.0f s stands %.1f m to her side", What.c_str(), T, Side);
			LandEye::World Shut = Rolling;
			const LandPlay::Vec Was = Eye;
			Shut.Open = [Was](const LandPlay::Vec& A, const LandPlay::Vec&) { return std::hypot(A.X - Was.X, A.Y - Was.Y) > 1.0; };
			if (!LandCrewEye::Beside(Shut, { On }, From, On, Eye, Look) || std::hypot(Eye.X - Was.X, Eye.Y - Was.Y) < 1.0) Fail("the eye by a %s at %.0f s looks through a hedge", What.c_str(), T);
		}
		std::printf("the eye by one on the move, %s: found in %d of %d looks, the first at %.0f s, the ground under her climbing or falling %.0f in a hundred at the least\n", What.c_str(), Seen, Asked, First, Seen ? 100.0 * Least : 0.0);
		if (Seen == 0 && What.find('-') == std::string::npos) Fail("no %s over a slope in the whole battle", What.c_str());
		if (Seen > 0 && Least < LandCrewEye::Steep) Fail("a %s on ground that climbs %.1f in a hundred", What.c_str(), 100.0 * Least);
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3)
	{
		std::printf("usage: land_hands_test <Content folder> <battle folder> [--from T] [--to T] [--old] [--every N] [--shot file block k T] ...\n");
		return 2;
	}
	const std::string Content = Argv[1], Folder = Argv[2];
	double From = 0.0, To = 1e9;
	bool bOld = false;
	int Every = -1;
	std::vector<Want> Wants;
	struct SceneAt { std::string File; double T, X, Y, R; bool bDone = false; };
	std::vector<SceneAt> Scenes;
	for (int I = 3; I < Argc; ++I)
	{
		const std::string A = Argv[I];
		if (A == "--from" && I + 1 < Argc) From = std::atof(Argv[++I]);
		else if (A == "--to" && I + 1 < Argc) To = std::atof(Argv[++I]);
		else if (A == "--old") bOld = true;
		else if (A == "--every" && I + 1 < Argc) Every = std::max(0, std::atoi(Argv[++I]));
		else if (A == "--scene" && I + 5 < Argc)
		{
			Scenes.push_back({ Argv[I + 1], std::atof(Argv[I + 2]), std::atof(Argv[I + 3]), std::atof(Argv[I + 4]), std::atof(Argv[I + 5]) });
			I += 5;
		}
		else if (A == "--shot" && I + 4 < Argc)
		{
			Wants.push_back({ Argv[I + 1], std::atoi(Argv[I + 2]), std::atoi(Argv[I + 3]), std::atof(Argv[I + 4]) });
			I += 4;
		}
	}

	std::string Whole, ArmiesText, FatesText, Error;
	if (!ReadFile(Folder + "/whole.json", Whole) || !ReadFile(Content + "/Data/LandBattles/armies.json", ArmiesText) || !ReadFile(Content + "/Data/Battle/fates.json", FatesText))
	{
		std::printf("FAIL: cannot read %s/whole.json, armies.json or fates.json\n", Folder.c_str());
		return 2;
	}

	// ---- Every soldier file: the bones, the rifle on his back.
	std::map<std::string, std::shared_ptr<const LandMen::Soldier>> Files;
	for (const auto& E : std::filesystem::directory_iterator(Content + "/Models/Soldiers"))
	{
		const std::string Name = E.path().stem().string();
		if (E.path().extension() != ".json" || Name.rfind("soldier_", 0) != 0) continue;
		// (men who never serve a gun: no rifle to sling, or a tank's crew)
		if (Name.find("_gore") != std::string::npos || Name.find("_sailor") != std::string::npos || Name.find("_tanker") != std::string::npos || Name.find("_panzer") != std::string::npos) continue;
		std::string Text;
		auto S = std::make_shared<LandMen::Soldier>();
		if (!ReadFile(E.path().string(), Text) || !S->Load(Text, Error)) { std::printf("FAIL: %s: %s\n", Name.c_str(), Error.c_str()); return 1; }
		if (!S->Reach.bAll || !S->bSlung) Fail("%s has no bones to reach with, or no place for his rifle", Name.c_str());
		Files[Name.substr(8)] = S;
	}
	Crowd C;
	C.SetLife(2.0);
	for (const auto& KV : Files) C.AddSoldier(KV.first, KV.second);
	if (!C.ReadArmies(ArmiesText, Error)) { std::printf("FAIL: armies.json: %s\n", Error.c_str()); return 1; }
	const LandMen::GroundFn Ground = [](double X, double Y)
	{
		LandMen::Ground G;
		G.Height = static_cast<float>(HeightAt(X, Y));
		const double Dx = (HeightAt(X + 0.5, Y) - HeightAt(X - 0.5, Y)), Dy = (HeightAt(X, Y + 0.5) - HeightAt(X, Y - 0.5)), L = std::sqrt(Dx * Dx + Dy * Dy + 1.0);
		G.Normal = { static_cast<float>(-Dx / L), static_cast<float>(-Dy / L), static_cast<float>(1.0 / L) };
		return G;
	};
	if (!C.Build(Whole, Ground, Error)) { std::printf("FAIL: the crowd: %s\n", Error.c_str()); return 1; }
	C.SetEye(0.0, 0.0, 0.0);
	C.SetThrift(false);

	LandFeed::Recording Rec;
	if (!LandFeed::ReadRecording(Whole, Rec, Error)) { std::printf("FAIL: the recording: %s\n", Error.c_str()); return 1; }

	EyeByCrew(Rec);
	EyeOnTheMove(Rec);

	LandKit::Battle Kit;
	Kit.Life = 2.0;
	Fates::Table Table;
	if (!Table.Load(FatesText, Error)) { std::printf("FAIL: fates.json: %s\n", Error.c_str()); return 1; }
	const LandKit::Battle::ReadFn Read = [&Content](const std::string& File, std::string& Out) { return ReadFile(Content + "/Models/Battle/" + File, Out); };
	const LandKit::GroundFn Hills = [&Ground](double X, double Y, double& OutZ, LandKit::V3& OutNormal)
	{
		const LandMen::Ground G = Ground(X, Y);
		OutZ = static_cast<double>(G.Height);
		OutNormal = LandKit::V3(static_cast<double>(G.Normal.X), static_cast<double>(G.Normal.Y), static_cast<double>(G.Normal.Z));
	};
	if (!Kit.Load(Whole, Read, Hills, &Table, 7, Error)) { std::printf("FAIL: the vehicles: %s\n", Error.c_str()); return 1; }

	// ---- Her crew, as the scene gathers them.
	std::vector<Served> Guns;
	std::vector<LandKit::Vehicle>& All = Kit.Vehicles();
	std::map<int, int> OfCrew;
	for (size_t V = 0; V < All.size(); ++V)
	{
		const LandKit::TrackWords& W = All[V].Words();
		if (W.Role != "gun") continue;
		Served G;
		G.Gun = static_cast<int>(V);
		G.Track = Rec.TrackIndexOf(W.Block, W.K);
		G.Block = W.Block;
		G.K = W.K;
		G.Name = All[V].Look().Name;
		G.Hers().Meet(Rec, C, W.Block, W.K, 1, "crew");
		for (const int Man : G.Men()) OfCrew[Man] = static_cast<int>(Guns.size());
		if (G.Men().empty()) continue;
		LandHands::GunPlan Plan;
		if (!Plan.Read(All[V].Look())) Fail("%s has no wheels or breech", All[V].Look().Name.c_str());
		G.Fists[0].resize(G.Men().size());
		G.Fists[1].resize(G.Men().size());
		G.Had.assign(G.Men().size(), false);
		G.Still.assign(G.Men().size(), 0);
		Guns.push_back(std::move(G));
	}
	const size_t FieldGuns = Guns.size();
	std::map<std::string, TeamKind> Kinds;
	const std::vector<std::string> All16 = { "HmgMG42", "HmgMG34", "HmgM1919", "HmgM1917", "HmgVickers", "HmgMaxim", "HmgType92", "HmgBreda37", "HmgHotchkiss",
		"MortarGER", "MortarUSA", "MortarUK", "MortarSOV", "MortarJAP", "MortarITA", "MortarFRA" };
	size_t NextHmg = static_cast<size_t>(std::max(0, Every)), NextMortar = NextHmg;
	for (size_t I = 0; I < Rec.Tracks.size(); ++I)
	{
		const LandFeed::Track& Tr = Rec.Tracks[I];
		if (Tr.J != 0 || (Tr.Role != "hmg" && Tr.Role != "mortar")) continue;
		const LandFeed::Block* Block = Rec.BlockOf(Tr.Block);
		std::string File = Block ? LandTeamGun::FileFor(Block->Army, Tr.Role, 1943, 7) : std::string();
		if (Every >= 0) File = Tr.Role == "hmg" ? All16[NextHmg++ % 9] : All16[9 + NextMortar++ % 7];
		if (File.empty()) { Fail("no weapon for %s", Tr.Role.c_str()); continue; }
		if (Kinds.find(File) == Kinds.end())
		{
			TeamKind& New = Kinds[File];
			std::string Text;
			if (!ReadFile(Content + "/Models/Battle/" + File + ".json", Text) || !New.Look.Load(Text, LandKit::Dress(), Error) || !New.Kind.Read(New.Look, Error)) { std::printf("FAIL: %s: %s\n", File.c_str(), Error.c_str()); return 1; }
			New.Kind.File = File;
			if (!New.Plan.Read(New.Kind, New.Look)) Fail("%s lacks what her crew hold", File.c_str());
		}
		Served G;
		G.Kind = &Kinds[File];
		G.Track = static_cast<int>(I);
		G.Block = Tr.Block;
		G.K = Tr.K;
		G.Name = File;
		G.Weapon.Phase = 0.0;
		G.Hers().Meet(Rec, C, Tr.Block, Tr.K, 0, "");
		for (const int Man : G.Men())
		{
			if (bOld) C.Serve(Man, G.Kind->Kind.bKneels ? 2 : 1);
		}
		if (G.Men().empty()) continue;
		G.Fists[0].resize(G.Men().size());
		G.Fists[1].resize(G.Men().size());
		G.Had.assign(G.Men().size(), false);
		G.Still.assign(G.Men().size(), 0);
		Guns.push_back(std::move(G));
	}
	// (every weapon there is has what its crew hold, met here or not)
	for (const std::string& File : All16)
	{
		std::string Text;
		TeamKind Any;
		if (!ReadFile(Content + "/Models/Battle/" + File + ".json", Text) || !Any.Look.Load(Text, LandKit::Dress(), Error) || !Any.Kind.Read(Any.Look, Error) || !Any.Plan.Read(Any.Kind, Any.Look)) Fail("%s lacks what her crew hold (%s)", File.c_str(), Error.c_str());
	}
	std::printf("%zu soldier files, %d men, %zu guns with crews, %zu team weapons\n", Files.size(), C.Count(), FieldGuns, Guns.size() - FieldGuns);
	if (Guns.empty()) { std::printf("FAIL: no gun with a crew in this battle\n"); return 1; }
	if (!bOld) C.SetHands(LandHands::Put);

	// ---- The battle, 30 frames of life a second.
	To = std::min(To, Rec.End);
	constexpr double Dt = 1.0 / 30.0;
	const LandHands::HeightFn Height = [](double X, double Y) { return HeightAt(X, Y); };
	Tally Found[2];
	std::map<int, Vec3> DrawnAt;
	for (double T = From; T <= To; T += Dt / 2.0)
	{
		Kit.Update(T);
		for (Served& G : Guns)
		{
			if (bOld && !G.Kind) continue;
			if (G.Kind)
			{
				// Her gunner's pose and aim are the rules', his place where the rules have him (the scene's MakeTeamGuns).
				const LandFeed::Track& Tr = Rec.Tracks[static_cast<size_t>(G.Track)];
				const LandFeed::Change* Does = LandFeed::ChangeAt(Tr, T);
				const LandFeed::Spot Spot = LandFeed::SpotAt(Tr, T);
				LandTeamGun::Crew Hand;
				float F = 0.f;
				C.RulesPlaceOf(G.Men()[0], Hand.X, Hand.Y, F);
				Hand.Facing = static_cast<double>(F);
				Hand.Way = Spot.Way;
				Hand.Pose = Does ? Does->Pose : std::string("idle");
				Hand.bAim = Does && Does->bAim;
				Hand.AimX = Does ? Does->AimX : 0.0;
				Hand.AimY = Does ? Does->AimY : 0.0;
				Hand.bDown = !C.Able(G.Men()[0]);
				Hand.bShown = C.Visible(G.Men()[0]);
				const LandMen::Xform Frame = C.WorldFrame(G.Men()[0]);
				Hand.Frame = &Frame;
				G.Weapon.Step(G.Kind->Kind, Hand, T, Dt / 2.0, Height);
				const auto Next = std::upper_bound(Tr.Shots.begin(), Tr.Shots.end(), T);
				const bool bShot = Next != Tr.Shots.begin() && T - *std::prev(Next) < Dt / 2.0 + 1e-9;
				if (bOld) continue;
				const auto Start = std::chrono::steady_clock::now();
				if (!G.Team.Step(G.Kind->Plan, G.Kind->Kind, G.Weapon, G.Track, Rec, C, { T, 2.0, Dt }, Height)) { Fail("%s: nobody serves her", G.Name.c_str()); break; }
				const std::vector<LandHands::CrewNow>& Crew = G.Team.Seen;
				const int Two = G.Team.Crew.Two();
				Found[1].Ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
				++Found[1].Steps;
				if (bShot && G.Kind->Kind.bMortar)
				{
					if ((T - G.LastShot) * 2.0 > 4.0 && T - From > 3.0 && Crew[0].bAble && Two > 0 && Crew[static_cast<size_t>(Two)].bWorks) ++G.Chances;
					++G.Shots;
					G.LastShot = T;
				}
				continue;
			}
			const LandKit::Vehicle& V = All[static_cast<size_t>(G.Gun)];
			const auto Start = std::chrono::steady_clock::now();
			if (!G.Field.Step(V, G.Track, Rec, C, { T, 2.0, Dt }, Height)) { Fail("%s has no wheels, breech or muzzle", V.Look().Name.c_str()); break; }
			const std::vector<LandHands::CrewNow>& Crew = G.Field.Seen;
			Found[0].Ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
			++Found[0].Steps;
			if (V.SinceShot(T) < Dt / 2.0 + 1e-9)
			{
				if ((T - G.LastShot) * 2.0 > 5.0 && Crew[0].bAble && Crew[0].bWorks && Crew.size() > 1 && Crew[1].bAble && Crew[1].bWorks) ++G.Chances;
				++G.Shots;
				G.LastShot = T;
			}
		}
		C.Update(T);

		// ---- What it looks like.
		for (Served& G : Guns)
		{
			const bool bFirst = !G.bLast;
			Tally& Of = Found[G.Kind ? 1 : 0];
			for (size_t I = 0; I < G.Men().size() && !bOld; ++I)
			{
				const int Man = G.Men()[I];
				double X = 0.0, Y = 0.0, Z = 0.0;
				float F = 0.f;
				C.PlaceOf(Man, X, Y, Z, F);
				const Vec3 Drawn { static_cast<float>(X), static_cast<float>(Y), static_cast<float>(Z) };
				if (!C.Able(Man) || !C.Visible(Man))
				{
					if (G.Had[I])
					{
						++Of.Falls;
						Of.WorstFall = std::max(Of.WorstFall, Apart(Drawn, DrawnAt[Man]));
					}
					G.Had[I] = false;
					continue;
				}
				G.Still[I] = G.Had[I] && Apart(Drawn, DrawnAt[Man]) < 0.004 ? G.Still[I] + 1 : 0;
				DrawnAt[Man] = Drawn;
				double Rx = 0.0, Ry = 0.0;
				float Rf = 0.f;
				C.RulesPlaceOf(Man, Rx, Ry, Rf);
				Of.WorstAside = std::max(Of.WorstAside, std::hypot(X - Rx, Y - Ry));
				const LandHands::Doing& O = G.Works()[I];
				const LandMen::Soldier& S = *C.SoldierOf(Man);
				const LandMen::Xform* World = C.FramesOf(Man);
				for (int Side = 0; Side < 2; ++Side)
				{
					const Vec3 Fist = LandHands::FistOf(S, World, Side);
					const Work::Hand& H = Side == 0 ? O.Do.Left : O.Do.Right;
					const double Sunk = HeightAt(static_cast<double>(Fist.X), static_cast<double>(Fist.Y)) - static_cast<double>(Fist.Z);
					if (H.W > 0.25f && Sunk > Of.Under)
					{
						Of.Under = Sunk;
						if (Sunk > 0.02 && std::getenv("LAND_HANDS_SAY")) std::printf("  sunk %.3f: %s %d/%d man %zu side %d w %.2f on %d t %.2f\n", Sunk, G.Name.c_str(), G.Block, G.K, I, Side, static_cast<double>(H.W), static_cast<int>(H.On), T);
					}
					if (O.bHas && !bFirst && H.W > 0.999f && H.On == Work::Field)
					{
						const double D = Apart(Fist, H.At);
						Of.Held += Dt;
						Of.HeldBy[G.Name] += Dt;
						if (D > 0.03) Of.Off3 += Dt, Of.OffBy[G.Name + " " + std::to_string(G.Block) + "/" + std::to_string(G.K) + " man " + std::to_string(I) + (Side == 0 ? " left" : " right")] += Dt;
						if (D > Of.WorstHeld && std::getenv("LAND_HANDS_SAY")) std::printf("  reach %.3f: %s %d/%d man %zu side %d t %.2f\n", D, G.Name.c_str(), G.Block, G.K, I, Side, T);
						Of.WorstHeld = std::max(Of.WorstHeld, D);
					}
					// (his hands on his helmet go with his head as his own clip ducks it; one less than half on its work swings as
					// his clip swings it: a gunner who stops for half a second between two runs drops and gets up in a third of
					// a second, his fists at 23 m/s with no work given them at all)
					if (G.Had[I] && !bFirst && H.W > 0.5f && H.On != Work::Helmet)
					{
						const double Speed = Apart(Fist, G.Fists[Side][I]) / Dt;
						// (as he comes up and kneels his clips swing his arms about as fast; at his work no hand goes over 6.5, a
						// loader's as he goes over with a breech that swings. One who holds her on his shoulder and gets up from his
						// belly to run swings her up with him: 17 m/s for two frames)
						if (Speed > (H.On == Work::Body ? 20.0 : H.W > 0.999f && G.Still[I] >= 15 ? 6.5 : 13.5))
						{
							++Of.Fast;
							if (Speed > Of.WorstFast && std::getenv("LAND_HANDS_SAY")) std::printf("  fast %.1f m/s: %s %d/%d man %zu side %d t %.2f\n", Speed, G.Name.c_str(), G.Block, G.K, I, Side, T);
						}
						Of.WorstFast = std::max(Of.WorstFast, Speed);
					}
					G.Fists[Side][I] = Fist;
				}
				if (O.bHas) Of.AtWork += Dt;
				G.Had[I] = true;
				for (size_t K = 0; K < I; ++K)
				{
					if (!C.Able(G.Men()[K]) || !C.Visible(G.Men()[K])) continue;
					// (men running up to the gun pass each other closely, as they do without their work)
					if (Apart(Drawn, DrawnAt[G.Men()[K]]) >= 0.42 || G.Still[I] < 15 || G.Still[K] < 15) continue;
					// (two the rules have so close are none of the hands' doing)
					double Bx = 0.0, By = 0.0;
					C.RulesPlaceOf(G.Men()[K], Bx, By, Rf);
					if (std::hypot(Rx - Bx, Ry - By) < 0.42) continue;
					Of.Close += Dt;
					if (std::getenv("LAND_HANDS_SAY"))
					{
						const LandFeed::Spot At = LandFeed::SpotAt(Rec.Tracks[static_cast<size_t>(G.Track)], T);
						const double Sn = std::sin(At.F), Cs = std::cos(At.F);
						std::printf("  close: %s %d/%d men %zu and %zu t %.2f, from her:", G.Name.c_str(), G.Block, G.K, K, I, T);
						for (const size_t N : { K, I })
						{
							double Px = 0.0, Py = 0.0;
							C.RulesPlaceOf(G.Men()[N], Px, Py, Rf);
							const LandMen::Vec3& D = DrawnAt[G.Men()[N]];
							const auto Own = [&](double Ex, double Ey) { std::printf(" %.2f %.2f", (Ex - At.X) * Sn + (Ey - At.Y) * Cs, (Ex - At.X) * Cs - (Ey - At.Y) * Sn); };
							std::printf(" | rules'");
							Own(Px, Py);
							std::printf(" drawn");
							Own(static_cast<double>(D.X), static_cast<double>(D.Y));
						}
						std::printf("\n");
					}
				}
			}
			const std::vector<LandHands::RoundNow>& Rounds = G.Shown();
			const LandFeed::Spot Spot = LandFeed::SpotAt(Rec.Tracks[static_cast<size_t>(G.Track)], T);
			if (!bFirst && Rounds.size() == G.Rounds.size())
			{
				for (size_t I = 0; I < Rounds.size(); ++I)
				{
					// (the pile is laid anew beside him where the gun has been turned far round)
					if (!Rounds[I].bHeld || !G.Rounds[I].bHeld) continue;
					const double Speed = Apart(Rounds[I].At, G.Rounds[I].At) / Dt;
					// (a round handed on is the next man's from that frame, and one gone home makes room for the pile's)
					if (Speed > 10.0 && std::hypot(Spot.X - G.WasX, Spot.Y - G.WasY) < 0.5)
					{
						++Of.RoundFast;
						if (std::getenv("LAND_HANDS_SAY")) std::printf("  round %zu %.1f m/s: %s %d/%d t %.2f\n", I, Speed, G.Name.c_str(), G.Block, G.K, T);
					}
					Of.WorstRound = std::max(Of.WorstRound, Speed);
				}
			}
			G.Loads = G.Kind ? G.Team.Crew.Loaded() : G.Field.Crew.Loaded();
			G.Rounds = Rounds;
			G.WasX = Spot.X;
			G.WasY = Spot.Y;
			G.bLast = T > From + Dt * 0.6;
		}
		if (const char* Follow = std::getenv("LAND_HANDS_FOLLOW"))
		{
			// (one man's hands, a line a frame: "block k man from to")
			int B = 0, K = 0, I = 0;
			double T0 = 0.0, T1 = 0.0;
			if (std::sscanf(Follow, "%d %d %d %lf %lf", &B, &K, &I, &T0, &T1) == 5 && T >= T0 && T <= T1)
			{
				for (const Served& G : Guns)
				{
					if (G.Block != B || G.K != K) continue;
					const LandHands::Doing& O = G.Works()[static_cast<size_t>(I)];
					const LandFeed::Change* Does = LandFeed::ChangeAt(Rec.Tracks[static_cast<size_t>(G.Tracks()[static_cast<size_t>(I)])], T);
					std::printf("  t %.3f since %.2f %s off %.2f %.2f turn %.2f sling %.2f", T, G.Kind ? (T - G.LastShot) * 2.0 : All[static_cast<size_t>(G.Gun)].SinceShot(T) * 2.0, Does ? Does->Pose.c_str() : "-", O.Do.OffX, O.Do.OffY, static_cast<double>(O.Do.Turn), static_cast<double>(O.Do.Sling));
					for (int Side = 0; Side < 2; ++Side)
					{
						const Work::Hand& H = Side == 0 ? O.Do.Left : O.Do.Right;
						const Vec3 F = LandHands::FistOf(*C.SoldierOf(G.Men()[static_cast<size_t>(I)]), C.FramesOf(G.Men()[static_cast<size_t>(I)]), Side);
						std::printf(" | on %d w %.2f at %.2f %.2f %.2f fist %.2f %.2f %.2f", static_cast<int>(H.On), static_cast<double>(H.W), static_cast<double>(H.At.X), static_cast<double>(H.At.Y), static_cast<double>(H.At.Z), static_cast<double>(F.X), static_cast<double>(F.Y), static_cast<double>(F.Z));
					}
					std::printf("\n");
				}
			}
		}
		for (SceneAt& W : Scenes)
		{
			if (W.bDone || T + Dt / 2.0 <= W.T) continue;
			W.bDone = true;
			Soup Out;
			Out.X = W.X; Out.Y = W.Y; Out.Z = HeightAt(W.X, W.Y);
			int Men = 0, Cars = 0;
			for (int Man = 0; Man < C.Count(); ++Man)
			{
				double X = 0.0, Y = 0.0; float F = 0.f;
				C.RulesPlaceOf(Man, X, Y, F);
				if (!C.Visible(Man) || std::hypot(X - W.X, Y - W.Y) > W.R) continue;
				Out.Man(C, Man); ++Men;
			}
			for (const LandKit::Vehicle& V : All)
			{
				if (V.Bodies().empty()) continue;
				const LandKit::V3 P = V.Bodies()[0].Point(LandKit::V3(0, 0, 0));
				if (std::hypot(P.X - W.X, P.Y - W.Y) > W.R) continue;
				Out.Gun(V); ++Cars;
			}
			std::printf("scene %s t %.1f: %d men, %d vehicles, %zu triangles\n", W.File.c_str(), T, Men, Cars, Out.All.size() / 3);
			if (!Out.Write(W.File)) Fail("cannot write %s", W.File.c_str());
		}
		for (Want& W : Wants)
		{
			if (W.bDone || T + Dt / 2.0 <= W.T) continue;
			W.bDone = true;
			for (Served& G : Guns)
			{
				if (G.Block != W.Block || G.K != W.K) continue;
				Soup Out;
				const LandFeed::Spot Spot = LandFeed::SpotAt(Rec.Tracks[static_cast<size_t>(G.Track)], T);
				Out.X = Spot.X;
				Out.Y = Spot.Y;
				Out.Z = HeightAt(Spot.X, Spot.Y);
				if (!G.Kind) Out.Gun(All[static_cast<size_t>(G.Gun)]);
				else
				{
					if (G.Weapon.MountShown()) Out.Weapon(G.Kind->Look, G.Kind->Kind.Mount, G.Weapon.MountFrame());
					if (G.Weapon.TurnedShown()) Out.Weapon(G.Kind->Look, G.Kind->Kind.Turned, G.Weapon.TurnedFrame(G.Kind->Kind));
					if (G.Weapon.SwungShown()) Out.Weapon(G.Kind->Look, G.Kind->Kind.Swung, G.Weapon.SwungFrame(G.Kind->Kind));
				}
				for (const int Man : G.Men())
				{
					if (C.Visible(Man)) Out.Man(C, Man);
				}
				if (!bOld)
				{
					for (const LandHands::RoundNow& R : G.Shown()) Out.Shell(R, G.Kind ? G.Kind->Plan.Long : G.Field.Plan.Long, G.Kind ? G.Kind->Plan.Thick : G.Field.Plan.Thick, G.Kind != nullptr);
				}
				std::printf("shot %s: %s %d/%d t %.2f since %.2f facing %.4f, %zu triangles\n", W.File.c_str(), G.Name.c_str(), W.Block, W.K, T, G.Kind ? (T - G.LastShot) * 2.0 : All[static_cast<size_t>(G.Gun)].SinceShot(T) * 2.0, G.Kind ? G.Weapon.Facing : All[static_cast<size_t>(G.Gun)].Heading, Out.All.size() / 3);
				if (!Out.Write(W.File)) Fail("cannot write %s", W.File.c_str());
			}
		}
	}
	if (bOld) return Failures ? 1 : 0;

	for (int Of = 0; Of < 2; ++Of)
	{
		const Tally& F = Found[Of];
		int Shots = 0, Loads = 0, Chances = 0;
		for (const Served& G : Guns)
		{
			if ((G.Kind != nullptr) != (Of == 1)) continue;
			Shots += G.Shots;
			Loads += G.Loads;
			Chances += G.Chances;
		}
		const char* Whose = Of == 0 ? "field guns" : "teams";
		std::printf("%s: at work %.0f man seconds; hands on their work %.0f hand seconds, over 3 cm off it %.1f, worst %.3f m\n", Whose, F.AtWork, F.Held, F.Off3, F.WorstHeld);
		std::printf("  fastest hand %.1f m/s (%lld frames too fast), fastest round %.1f m/s (%lld jumps), deepest hand %.3f m under the ground\n", F.WorstFast, F.Fast, F.WorstRound, F.RoundFast, F.Under);
		std::printf("  farthest from the rules' place %.2f m, crew within 0.42 m of each other %.1f s, %d falls, farthest from where drawn %.3f m\n", F.WorstAside, F.Close, F.Falls, F.WorstFall);
		std::printf("  %d shots, %d rounds loaded, %d shots with time for one; planning %.4f ms a gun a frame\n", Shots, Loads, Chances, F.Steps ? F.Ms / static_cast<double>(F.Steps) : 0.0);
		std::string Each;
		for (const auto& KV : F.HeldBy) Each += (Each.empty() ? "" : ", ") + KV.first + " " + std::to_string(std::lround(KV.second));
		std::printf("  hand seconds at each: %s\n", Each.c_str());
		for (const auto& KV : F.OffBy)
		{
			if (KV.second > 2.0) std::printf("  off its work: %s hand %.1f s\n", KV.first.c_str(), KV.second);
		}
		if (F.Held < 30.0) Fail("%s: hands hardly ever at work (%.0f s)", Whose, F.Held);
		if (F.Off3 > F.Held * 0.01) Fail("%s: hands off their work %.1f s of %.0f", Whose, F.Off3, F.Held);
		if (F.Fast > 0) Fail("%s: a hand jumped (%.1f m/s)", Whose, F.WorstFast);
		if (F.RoundFast > 0) Fail("%s: a round jumped (%.1f m/s)", Whose, F.WorstRound);
		if (F.Under > 0.03) Fail("%s: a hand %.3f m in the ground", Whose, F.Under);
		if (F.WorstAside > 2.5) Fail("%s: a man drawn %.2f m from the rules' place", Whose, F.WorstAside);
		if (F.Close > 1.0) Fail("%s: two of a crew in each other for %.1f s", Whose, F.Close);
		if (F.WorstFall > 0.15) Fail("%s: a man fell %.2f m from where he was drawn", Whose, F.WorstFall);
		if (Loads < Chances * 8 / 10) Fail("%s: %d rounds loaded for %d shots that left time", Whose, Loads, Chances);
	}
	std::printf(Failures ? "%d FAILED\n" : "hands ok\n", Failures);
	return Failures ? 1 : 0;
}
